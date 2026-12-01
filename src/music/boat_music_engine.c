#include "music/boat_music_engine.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
struct BoatMusicEngineLock {
    int unused;
};

static bool lock_init(BoatMusicEngine *engine)
{
    (void)engine;
    return true;
}

static void lock_destroy(BoatMusicEngine *engine) { (void)engine; }

static void lock_acquire(BoatMusicEngine *engine) { (void)engine; }

static void lock_release(BoatMusicEngine *engine) { (void)engine; }
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define NOGDI
#define NOUSER
#include <windows.h>

struct BoatMusicEngineLock {
    CRITICAL_SECTION cs;
};

static bool lock_init(BoatMusicEngine *engine)
{
    engine->lock = calloc(1, sizeof(*engine->lock));
    if (!engine->lock)
        return false;
    InitializeCriticalSection(&engine->lock->cs);
    return true;
}

static void lock_destroy(BoatMusicEngine *engine)
{
    if (!engine->lock)
        return;
    DeleteCriticalSection(&engine->lock->cs);
    free(engine->lock);
    engine->lock = NULL;
}

static void lock_acquire(BoatMusicEngine *engine) { EnterCriticalSection(&engine->lock->cs); }

static void lock_release(BoatMusicEngine *engine) { LeaveCriticalSection(&engine->lock->cs); }
#else
#include <pthread.h>

struct BoatMusicEngineLock {
    pthread_mutex_t mutex;
};

static bool lock_init(BoatMusicEngine *engine)
{
    engine->lock = calloc(1, sizeof(*engine->lock));
    if (!engine->lock)
        return false;
    if (pthread_mutex_init(&engine->lock->mutex, NULL) != 0) {
        free(engine->lock);
        engine->lock = NULL;
        return false;
    }
    return true;
}

static void lock_destroy(BoatMusicEngine *engine)
{
    if (!engine->lock)
        return;
    pthread_mutex_destroy(&engine->lock->mutex);
    free(engine->lock);
    engine->lock = NULL;
}

static void lock_acquire(BoatMusicEngine *engine) { pthread_mutex_lock(&engine->lock->mutex); }

static void lock_release(BoatMusicEngine *engine) { pthread_mutex_unlock(&engine->lock->mutex); }
#endif

static bool fail_err(char *error, size_t capacity, const char *message)
{
    if (error && capacity)
        snprintf(error, capacity, "%s", message ? message : "unknown music engine error");
    return false;
}

static void fail_diag_msg(
    BoatMusicEngine *engine, const BoatPluginDiagnostic *diag, char *error, size_t error_capacity)
{
    if (error && error_capacity) {
        if (diag && diag->message[0]) {
            boat_music_scheduler_format_diagnostic(
                engine ? &engine->scheduler : NULL, diag, error, error_capacity);
        } else {
            snprintf(error, error_capacity, "music scheduler error");
        }
    }
}

static unsigned open_slot_count(const BoatMusicEngine *engine)
{
    unsigned count = 0;
    for (unsigned s = 0; s < BOAT_MUSIC_SLOTS; ++s) {
        if (engine->slots[s].opened)
            count++;
    }
    return count;
}

static void update_max_slots(BoatMusicEngine *engine)
{
    unsigned open_now = open_slot_count(engine);
    if (open_now > engine->stats.max_concurrent_slots)
        engine->stats.max_concurrent_slots = open_now;
}

static void close_all_slots_locked(BoatMusicEngine *engine)
{
    for (unsigned s = 0; s < BOAT_MUSIC_SLOTS; ++s) {
        if (engine->slots[s].opened) {
            boat_music_sunvox_close_slot((int)s);
            memset(&engine->slots[s], 0, sizeof(engine->slots[s]));
        }
    }
}

static bool sync_slots_locked(BoatMusicEngine *engine, char *error, size_t error_capacity)
{
    for (unsigned s = 0; s < BOAT_MUSIC_SLOTS; ++s) {
        BoatMusicSlotInfo info = boat_music_scheduler_slot_info(&engine->scheduler, s);
        BoatMusicEngineSlotState *slot_state = &engine->slots[s];
        if (info.generation == slot_state->prepared_generation)
            continue;
        if (slot_state->opened) {
            if (!boat_music_sunvox_close_slot((int)s))
                return fail_err(error, error_capacity, "cannot close retired SunVox slot");
            memset(slot_state, 0, sizeof(*slot_state));
        }
        if (info.state != BOAT_MUSIC_SLOT_FREE && info.package != NULL) {
            if (!boat_music_sunvox_open_slot((int)s))
                return fail_err(error, error_capacity, "cannot open SunVox slot");
            if (!boat_music_sunvox_prepare_slot((int)s, info.package, info.package->default_mood,
                    true, &engine->ref_cache, &slot_state->graph)) {
                boat_music_sunvox_close_slot((int)s);
                memset(slot_state, 0, sizeof(*slot_state));
                return fail_err(
                    error, error_capacity, "cannot prepare SunVox synth graph for slot");
            }
            slot_state->opened = true;
            slot_state->revision = info.revision;
        }
        slot_state->prepared_generation = info.generation;
    }
    update_max_slots(engine);
    return true;
}

static bool render_subblock_locked(BoatMusicEngine *engine, float *out, unsigned frames,
    uint64_t abs_frame, char *error, size_t error_capacity)
{
    if (!frames)
        return true;
    uint32_t sv_t = (uint32_t)((abs_frame * engine->sv_ticks_per_second) / BOAT_MUSIC_SAMPLE_RATE);
    if (!boat_music_sunvox_render(out, frames, sv_t))
        return fail_err(error, error_capacity, "SunVox audio render callback failed");
    return true;
}

static bool dispatch_event_locked(
    BoatMusicEngine *engine, const BoatMusicEvent *ev, char *error, size_t error_capacity)
{
    if (ev->slot >= BOAT_MUSIC_SLOTS)
        return fail_err(error, error_capacity, "music event referenced invalid slot");
    BoatMusicEngineSlotState *slot_state = &engine->slots[ev->slot];
    switch (ev->kind) {
    case BOAT_MUSIC_EVENT_SLOT_ACTIVATE:
        if (!slot_state->opened)
            return fail_err(
                error, error_capacity, "SunVox slot was not prepared before activation");
        slot_state->revision = ev->revision;
        if (!boat_music_sunvox_set_slot_gain((int)ev->slot, &slot_state->graph, 65535))
            return fail_err(error, error_capacity, "cannot initialize active slot master gain");
        update_max_slots(engine);
        return true;
    case BOAT_MUSIC_EVENT_SLOT_RETIRE:
        return true;
    case BOAT_MUSIC_EVENT_SLOT_GAIN:
        if (!slot_state->opened)
            return true;
        if (!boat_music_sunvox_set_slot_gain((int)ev->slot, &slot_state->graph, ev->gain_q16))
            return fail_err(error, error_capacity, "cannot update retiring slot gain");
        return true;
    case BOAT_MUSIC_EVENT_SLOT_FREE:
        if (ev->revision == 0) {
            engine->stats.slot_reclaims++;
            return true;
        }
        engine->stats.retire_completions++;
        if (slot_state->opened && slot_state->revision == ev->revision) {
            if (!boat_music_sunvox_close_slot((int)ev->slot))
                return fail_err(error, error_capacity, "cannot close retired SunVox slot");
            BoatMusicSlotInfo info = boat_music_scheduler_slot_info(&engine->scheduler, ev->slot);
            memset(slot_state, 0, sizeof(*slot_state));
            slot_state->prepared_generation = info.generation;
        }
        return true;
    case BOAT_MUSIC_EVENT_MOOD_CHANGED:
        engine->stats.mood_switches++;
        return true;
    case BOAT_MUSIC_EVENT_CONTROL:
        if (!slot_state->opened)
            return fail_err(error, error_capacity, "CONTROL event on closed SunVox slot");
        if (!boat_music_sunvox_set_part_control(
                (int)ev->slot, &slot_state->graph, ev->part, ev->gain_q16, ev->brightness_q16))
            return fail_err(error, error_capacity, "cannot apply SunVox part controls");
        return true;
    case BOAT_MUSIC_EVENT_NOTE_OFF:
        if (!slot_state->opened)
            return fail_err(error, error_capacity, "NOTE_OFF event on closed SunVox slot");
        if (!boat_music_sunvox_send_note(
                (int)ev->slot, &slot_state->graph, ev->part, ev->track, ev->note, 0, false))
            return fail_err(error, error_capacity, "cannot send SunVox NOTE_OFF");
        return true;
    case BOAT_MUSIC_EVENT_NOTE_ON:
        if (!slot_state->opened)
            return fail_err(error, error_capacity, "NOTE_ON event on closed SunVox slot");
        if (!boat_music_sunvox_send_note((int)ev->slot, &slot_state->graph, ev->part, ev->track,
                ev->note, ev->velocity, true))
            return fail_err(error, error_capacity, "cannot send SunVox NOTE_ON");
        return true;
    }
    return fail_err(error, error_capacity, "unknown scheduler event kind");
}

bool boat_music_engine_has_backend(void) { return boat_music_sunvox_available(); }

bool boat_music_engine_init(
    BoatMusicEngine *engine, const char *sdk_library, char *error, size_t error_capacity)
{
    if (!engine)
        return fail_err(error, error_capacity, "missing music engine");
    memset(engine, 0, sizeof(*engine));
    if (!lock_init(engine))
        return fail_err(error, error_capacity, "cannot initialize music engine mutex");
    if (!boat_music_scheduler_init(&engine->scheduler)) {
        lock_destroy(engine);
        memset(engine, 0, sizeof(*engine));
        return fail_err(error, error_capacity, "cannot initialize music scheduler");
    }
    if (!boat_music_sunvox_ref_cache_init(&engine->ref_cache)) {
        boat_music_scheduler_shutdown(&engine->scheduler);
        lock_destroy(engine);
        memset(engine, 0, sizeof(*engine));
        return fail_err(error, error_capacity, "cannot synthesize reference instrument waves");
    }
    if (!boat_music_sunvox_load_mode(sdk_library, BOAT_MUSIC_SUNVOX_MODE_REALTIME,
            &engine->sv_ticks_per_second, error, error_capacity)) {
        boat_music_sunvox_ref_cache_free(&engine->ref_cache);
        boat_music_scheduler_shutdown(&engine->scheduler);
        lock_destroy(engine);
        memset(engine, 0, sizeof(*engine));
        return false;
    }
    engine->initialized = true;
    engine->sdk_loaded = true;
    engine->stats.sample_rate = BOAT_MUSIC_SAMPLE_RATE;
    if (error && error_capacity)
        error[0] = '\0';
    return true;
}

void boat_music_engine_shutdown(BoatMusicEngine *engine)
{
    if (!engine || !engine->initialized)
        return;
    lock_acquire(engine);
    close_all_slots_locked(engine);
    boat_music_scheduler_shutdown(&engine->scheduler);
    if (engine->sdk_loaded) {
        boat_music_sunvox_unload();
        engine->sdk_loaded = false;
    }
    boat_music_sunvox_ref_cache_free(&engine->ref_cache);
    engine->initialized = false;
    lock_release(engine);
    lock_destroy(engine);
    memset(engine, 0, sizeof(*engine));
}

void boat_music_engine_set_asset_check(
    BoatMusicEngine *engine, BoatMusicAssetCheckFn check, void *user)
{
    if (!engine || !engine->initialized)
        return;
    lock_acquire(engine);
    boat_music_scheduler_set_asset_check(&engine->scheduler, check, user);
    lock_release(engine);
}

void boat_music_engine_evict_undo_resource(BoatMusicEngine *engine, const char *bank_digest)
{
    if (!engine || !engine->initialized)
        return;
    lock_acquire(engine);
    boat_music_scheduler_evict_undo_resource(&engine->scheduler, bank_digest);
    lock_release(engine);
}

void boat_music_engine_set_owner_generation(BoatMusicEngine *engine, unsigned owner_generation)
{
    if (!engine || !engine->initialized)
        return;
    lock_acquire(engine);
    boat_music_scheduler_set_owner_generation(&engine->scheduler, owner_generation);
    lock_release(engine);
}

bool boat_music_engine_start(BoatMusicEngine *engine, const BoatMusicPackage *package,
    unsigned owner_generation, uint32_t seed, BoatPluginDiagnostic *diagnostic, char *error,
    size_t error_capacity)
{
    if (!engine || !engine->initialized)
        return fail_err(error, error_capacity, "music engine is not initialized");
    lock_acquire(engine);
    BoatPluginDiagnostic local = { 0 };
    if (!boat_music_scheduler_start(&engine->scheduler, package, owner_generation, seed, &local)) {
        if (diagnostic)
            *diagnostic = local;
        fail_diag_msg(engine, &local, error, error_capacity);
        lock_release(engine);
        return false;
    }
    close_all_slots_locked(engine);
    memset(&engine->stats, 0, sizeof(engine->stats));
    engine->stats.sample_rate = BOAT_MUSIC_SAMPLE_RATE;
    engine->sum_sq = 0.0;
    engine->last_seen_queued_latency = 0;
    bool ok = sync_slots_locked(engine, error, error_capacity);
    if (!ok) {
        close_all_slots_locked(engine);
        boat_music_scheduler_shutdown(&engine->scheduler);
        boat_music_scheduler_init(&engine->scheduler);
    } else {
        if (diagnostic)
            *diagnostic = local;
        if (error && error_capacity)
            error[0] = '\0';
    }
    lock_release(engine);
    return ok;
}

bool boat_music_engine_stage_package(BoatMusicEngine *engine, const BoatMusicPackage *package,
    BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    if (!engine || !engine->initialized)
        return fail_err(error, error_capacity, "music engine is not initialized");
    lock_acquire(engine);
    BoatPluginDiagnostic local = { 0 };
    bool staged = boat_music_scheduler_stage_package(&engine->scheduler, package, &local);
    if (!staged) {
        sync_slots_locked(engine, NULL, 0);
        if (diagnostic)
            *diagnostic = local;
        fail_diag_msg(engine, &local, error, error_capacity);
        lock_release(engine);
        return false;
    }
    bool synced = sync_slots_locked(engine, error, error_capacity);
    if (!synced) {
        boat_music_scheduler_discard(&engine->scheduler);
        sync_slots_locked(engine, NULL, 0);
        local = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_LIMIT };
        snprintf(local.file, sizeof(local.file), "bank.json");
        snprintf(local.field, sizeof(local.field), "music.slots");
        snprintf(local.message, sizeof(local.message), "%s",
            error && error[0] ? error : "cannot prepare SunVox slot");
    }
    if (diagnostic)
        *diagnostic = local;
    if (synced && error && error_capacity)
        error[0] = '\0';
    lock_release(engine);
    return synced;
}

bool boat_music_engine_stage_bundle(BoatMusicEngine *engine, const BoatPluginBundle *bundle,
    const char *bank, size_t bank_size, BoatPluginDiagnostic *diagnostic, char *error,
    size_t error_capacity)
{
#ifdef __EMSCRIPTEN__
    (void)engine;
    (void)bundle;
    (void)bank;
    (void)bank_size;
    BoatPluginDiagnostic local = { .status = BOAT_PLUGIN_IO };
    snprintf(local.file, sizeof(local.file), "main.lua");
    snprintf(local.field, sizeof(local.field), "music.stage");
    snprintf(local.message, sizeof(local.message), "browser staging decodes in worker");
    if (diagnostic)
        *diagnostic = local;
    return fail_err(error, error_capacity, "browser staging decodes in worker");
#else
    if (!engine || !engine->initialized)
        return fail_err(error, error_capacity, "music engine is not initialized");
    lock_acquire(engine);
    bool active = boat_music_scheduler_is_active(&engine->scheduler);
    lock_release(engine);
    if (!active) {
        BoatPluginDiagnostic local = { .status = BOAT_PLUGIN_SCHEMA };
        snprintf(local.file, sizeof(local.file), "main.lua");
        snprintf(local.field, sizeof(local.field), "music");
        snprintf(local.message, sizeof(local.message), "package 'none': scheduler is not active");
        if (diagnostic)
            *diagnostic = local;
        return fail_err(error, error_capacity, "music scheduler is not active");
    }
    BoatMusicPackage *candidate = calloc(1, sizeof(*candidate));
    if (!candidate)
        return fail_err(error, error_capacity, "out of memory staging music bundle");
    // Decode and run restricted Lua completely off the engine mutex and audio path.
    BoatPluginDiagnostic local = { 0 };
    BoatPluginStatus status = boat_music_package_decode(bundle, bank, bank_size, candidate, &local);
    if (status != BOAT_PLUGIN_OK) {
        free(candidate);
        lock_acquire(engine);
        engine->scheduler.last_diagnostic = local;
        if (!engine->scheduler.commit_pending) {
            boat_music_scheduler_discard(&engine->scheduler);
            sync_slots_locked(engine, NULL, 0);
        }
        fail_diag_msg(engine, &local, error, error_capacity);
        lock_release(engine);
        if (diagnostic)
            *diagnostic = local;
        return false;
    }
    bool ok = boat_music_engine_stage_package(engine, candidate, diagnostic, error, error_capacity);
    free(candidate);
    return ok;
#endif
}

bool boat_music_engine_commit(BoatMusicEngine *engine, BoatPluginDiagnostic *diagnostic)
{
    if (!engine || !engine->initialized)
        return false;
    lock_acquire(engine);
    bool ok = boat_music_scheduler_commit(&engine->scheduler, diagnostic);
    lock_release(engine);
    return ok;
}

bool boat_music_engine_undo(
    BoatMusicEngine *engine, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    if (!engine || !engine->initialized)
        return fail_err(error, error_capacity, "music engine is not initialized");
    lock_acquire(engine);
    BoatPluginDiagnostic local = { 0 };
    if (!boat_music_scheduler_undo(&engine->scheduler, &local)) {
        if (diagnostic)
            *diagnostic = local;
        fail_diag_msg(engine, &local, error, error_capacity);
        lock_release(engine);
        return false;
    }
    bool synced = sync_slots_locked(engine, error, error_capacity);
    if (!synced) {
        boat_music_scheduler_discard(&engine->scheduler);
        sync_slots_locked(engine, NULL, 0);
        local = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_LIMIT };
        snprintf(local.file, sizeof(local.file), "bank.json");
        snprintf(local.field, sizeof(local.field), "music.undo");
        snprintf(local.message, sizeof(local.message), "%s",
            error && error[0] ? error : "cannot prepare SunVox slot for Undo");
    }
    if (diagnostic)
        *diagnostic = local;
    if (synced && error && error_capacity)
        error[0] = '\0';
    lock_release(engine);
    return synced;
}

void boat_music_engine_discard(BoatMusicEngine *engine)
{
    if (!engine || !engine->initialized)
        return;
    lock_acquire(engine);
    boat_music_scheduler_discard(&engine->scheduler);
    sync_slots_locked(engine, NULL, 0);
    lock_release(engine);
}

bool boat_music_engine_sync_slots(BoatMusicEngine *engine, char *error, size_t error_capacity)
{
    if (!engine || !engine->initialized)
        return fail_err(error, error_capacity, "music engine is not initialized");
    lock_acquire(engine);
    bool ok = sync_slots_locked(engine, error, error_capacity);
    if (ok && error && error_capacity)
        error[0] = '\0';
    lock_release(engine);
    return ok;
}

bool boat_music_engine_request_mood(BoatMusicEngine *engine, const char *cue, const char *mood,
    unsigned owner_revision, unsigned owner_generation, BoatPluginDiagnostic *diagnostic)
{
    if (!engine || !engine->initialized)
        return false;
    lock_acquire(engine);
    bool ok = boat_music_scheduler_request_mood(
        &engine->scheduler, cue, mood, owner_revision, owner_generation, diagnostic);
    lock_release(engine);
    return ok;
}

bool boat_music_engine_consume_objective(BoatMusicEngine *engine,
    const BoatPluginObjective *objective, unsigned owner_revision, BoatPluginDiagnostic *diagnostic)
{
    if (!engine || !engine->initialized)
        return false;
    lock_acquire(engine);
    bool ok = boat_music_scheduler_consume_objective(
        &engine->scheduler, objective, owner_revision, diagnostic);
    lock_release(engine);
    return ok;
}

bool boat_music_engine_set_part_control(BoatMusicEngine *engine, unsigned part, uint16_t gain_q16,
    uint16_t brightness_q16, BoatPluginDiagnostic *diagnostic)
{
    if (!engine || !engine->initialized)
        return false;
    lock_acquire(engine);
    bool ok = boat_music_scheduler_set_part_control(
        &engine->scheduler, part, gain_q16, brightness_q16, diagnostic);
    lock_release(engine);
    return ok;
}

bool boat_music_engine_render(
    BoatMusicEngine *engine, float *stereo_out, unsigned frames, char *error, size_t error_capacity)
{
    if (stereo_out && frames)
        memset(stereo_out, 0, (size_t)frames * 2 * sizeof(*stereo_out));
    if (!engine || !engine->initialized)
        return fail_err(error, error_capacity, "music engine is not initialized");
    if (frames == 0) {
        if (error && error_capacity)
            error[0] = '\0';
        return true;
    }
    if (!stereo_out)
        return fail_err(error, error_capacity, "missing stereo output buffer");

    lock_acquire(engine);
    if (!boat_music_scheduler_is_active(&engine->scheduler)) {
        lock_release(engine);
        return fail_err(error, error_capacity, "music scheduler is not active");
    }

    bool ok = true;
    unsigned done = 0;
    while (ok && done < frames) {
        unsigned chunk = frames - done;
        if (chunk > BOAT_MUSIC_ENGINE_CHUNK_FRAMES)
            chunk = BOAT_MUSIC_ENGINE_CHUNK_FRAMES;
        uint64_t chunk_start = boat_music_scheduler_current_frame(&engine->scheduler);
        BoatMusicEvent events[BOAT_MUSIC_ENGINE_EVENT_CAP];
        size_t event_count = 0;
        BoatPluginDiagnostic diag = { 0 };
        if (!boat_music_scheduler_step(&engine->scheduler, chunk, events,
                BOAT_MUSIC_ENGINE_EVENT_CAP, &event_count, &diag)) {
            fail_diag_msg(engine, &diag, error, error_capacity);
            ok = false;
            break;
        }
        bool saw_mood_changed = false;
        unsigned cursor = 0;
        float *chunk_out = stereo_out + (size_t)done * 2;
        for (size_t i = 0; ok && i < event_count;) {
            unsigned target = events[i].frame_offset;
            if (target >= chunk) {
                ok = fail_err(error, error_capacity, "scheduler event offset exceeded chunk");
                break;
            }
            if (target > cursor) {
                ok = render_subblock_locked(engine, chunk_out + (size_t)cursor * 2, target - cursor,
                    chunk_start + cursor, error, error_capacity);
                cursor = target;
            }
            while (ok && i < event_count && events[i].frame_offset == target) {
                if (events[i].kind == BOAT_MUSIC_EVENT_MOOD_CHANGED)
                    saw_mood_changed = true;
                ok = dispatch_event_locked(engine, &events[i], error, error_capacity);
                ++i;
            }
        }
        if (ok && cursor < chunk) {
            ok = render_subblock_locked(engine, chunk_out + (size_t)cursor * 2, chunk - cursor,
                chunk_start + cursor, error, error_capacity);
        }
        uint64_t queued_lat = boat_music_scheduler_queued_latency_frames(&engine->scheduler);
        if (boat_music_scheduler_has_pending_mood(&engine->scheduler) || saw_mood_changed
            || queued_lat != engine->last_seen_queued_latency) {
            engine->last_seen_queued_latency = queued_lat;
            engine->stats.last_queued_frames = queued_lat;
            if (queued_lat > engine->stats.max_queued_frames)
                engine->stats.max_queued_frames = queued_lat;
        }
        if (saw_mood_changed) {
            uint64_t tr = boat_music_scheduler_last_transition_latency_frames(&engine->scheduler);
            engine->stats.last_transition_frames = tr;
            if (tr > engine->stats.max_transition_frames)
                engine->stats.max_transition_frames = tr;
        }
        update_max_slots(engine);
        if (ok) {
            bool chunk_non_finite = false;
            for (unsigned s = 0; s < chunk * 2; ++s) {
                float v = chunk_out[s];
                if (!isfinite(v)) {
                    engine->stats.non_finite++;
                    chunk_non_finite = true;
                    chunk_out[s] = 0.0f;
                    v = 0.0f;
                }
                double av = fabs((double)v);
                if (av > engine->stats.peak)
                    engine->stats.peak = av;
                engine->sum_sq += (double)v * (double)v;
            }
            engine->stats.rendered_frames += chunk;
            engine->stats.rms
                = sqrt(engine->sum_sq / ((double)engine->stats.rendered_frames * 2.0));
            if (chunk_non_finite)
                ok = fail_err(error, error_capacity, "SunVox rendered a nonfinite sample");
        }
        done += chunk;
    }
    if (!ok)
        memset(stereo_out, 0, (size_t)frames * 2 * sizeof(*stereo_out));
    else if (error && error_capacity)
        error[0] = '\0';
    lock_release(engine);
    return ok;
}

void boat_music_engine_snapshot(BoatMusicEngine *engine, BoatMusicEngineSnapshot *out)
{
    if (!out)
        return;
    memset(out, 0, sizeof(*out));
    if (!engine || !engine->initialized)
        return;
    lock_acquire(engine);
    out->initialized = engine->initialized;
    out->active = boat_music_scheduler_is_active(&engine->scheduler);
    out->current_frame = boat_music_scheduler_current_frame(&engine->scheduler);
    out->active_slot = boat_music_scheduler_active_slot(&engine->scheduler);
    out->staged_slot = boat_music_scheduler_staged_slot(&engine->scheduler);
    out->active_revision = boat_music_scheduler_active_revision(&engine->scheduler);
    out->owner_generation = boat_music_scheduler_owner_generation(&engine->scheduler);
    out->active_mood = boat_music_scheduler_active_mood(&engine->scheduler);
    out->song_tick = boat_music_scheduler_song_tick(&engine->scheduler);
    out->abs_tick = boat_music_scheduler_abs_tick(&engine->scheduler);
    out->has_pending_mood = boat_music_scheduler_has_pending_mood(&engine->scheduler);
    out->has_pending_commit = boat_music_scheduler_has_pending_commit(&engine->scheduler);
    out->occupied_slots = boat_music_scheduler_occupied_slots(&engine->scheduler);
    out->retiring_count = boat_music_scheduler_retiring_count(&engine->scheduler);
    out->undo_depth = boat_music_scheduler_undo_depth(&engine->scheduler);
    snprintf(out->active_mood_id, sizeof(out->active_mood_id), "%s",
        boat_music_scheduler_active_mood_id(&engine->scheduler));
    snprintf(out->pending_mood_id, sizeof(out->pending_mood_id), "%s",
        boat_music_scheduler_pending_mood_id(&engine->scheduler));
    for (unsigned s = 0; s < BOAT_MUSIC_SLOTS; ++s)
        out->slots[s] = boat_music_scheduler_slot_info(&engine->scheduler, s);
    out->stats = engine->stats;
    lock_release(engine);
}

bool boat_music_engine_stats(BoatMusicEngine *engine, BoatMusicEngineStats *out)
{
    if (!engine || !engine->initialized || !out)
        return false;
    lock_acquire(engine);
    *out = engine->stats;
    lock_release(engine);
    return true;
}

bool boat_music_engine_slot_info(BoatMusicEngine *engine, unsigned slot, BoatMusicSlotInfo *out)
{
    if (!engine || !engine->initialized || !out || slot >= BOAT_MUSIC_SLOTS)
        return false;
    lock_acquire(engine);
    *out = boat_music_scheduler_slot_info(&engine->scheduler, slot);
    lock_release(engine);
    return true;
}

bool boat_music_engine_part_control(
    BoatMusicEngine *engine, unsigned part, uint16_t *gain_q16, uint16_t *brightness_q16)
{
    if (!engine || !engine->initialized)
        return false;
    lock_acquire(engine);
    bool ok = boat_music_scheduler_part_control(&engine->scheduler, part, gain_q16, brightness_q16);
    lock_release(engine);
    return ok;
}

size_t boat_music_engine_format_diagnostic(
    BoatMusicEngine *engine, const BoatPluginDiagnostic *diagnostic, char *out, size_t capacity)
{
    if (!engine || !engine->initialized)
        return 0;
    lock_acquire(engine);
    size_t n
        = boat_music_scheduler_format_diagnostic(&engine->scheduler, diagnostic, out, capacity);
    lock_release(engine);
    return n;
}
