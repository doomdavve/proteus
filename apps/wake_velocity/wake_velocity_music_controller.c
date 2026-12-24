#include "wake_velocity/wake_velocity_music_controller.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
    WAKE_MUSIC_GAIN_SLEW_FRAMES = 2400u,
    WAKE_MUSIC_RESUME_FADE_FRAMES = 240u,
};

static bool default_has_backend(void *context)
{
    (void)context;
    return boat_music_engine_has_backend();
}

static bool default_init(void *context, const char *sdk_library, char *error, size_t error_capacity)
{
    return boat_music_engine_init((BoatMusicEngine *)context, sdk_library, error, error_capacity);
}

static void default_shutdown(void *context)
{
    boat_music_engine_shutdown((BoatMusicEngine *)context);
}

static bool default_start(void *context, const BoatMusicPackage *package, unsigned owner_generation,
    uint32_t seed, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    return boat_music_engine_start((BoatMusicEngine *)context, package, owner_generation, seed,
        diagnostic, error, error_capacity);
}

static bool default_stage_package(void *context, const BoatMusicPackage *package,
    BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    return boat_music_engine_stage_package(
        (BoatMusicEngine *)context, package, diagnostic, error, error_capacity);
}

static bool default_commit(void *context, BoatPluginDiagnostic *diagnostic)
{
    return boat_music_engine_commit((BoatMusicEngine *)context, diagnostic);
}

static bool default_undo(
    void *context, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    return boat_music_engine_undo((BoatMusicEngine *)context, diagnostic, error, error_capacity);
}

static void default_discard(void *context)
{
    boat_music_engine_discard((BoatMusicEngine *)context);
}

static bool default_request_mood(void *context, const char *cue, const char *mood,
    unsigned owner_revision, unsigned owner_generation, BoatPluginDiagnostic *diagnostic)
{
    return boat_music_engine_request_mood(
        (BoatMusicEngine *)context, cue, mood, owner_revision, owner_generation, diagnostic);
}

static bool default_consume_objective(void *context, const BoatPluginObjective *objective,
    unsigned owner_revision, BoatPluginDiagnostic *diagnostic)
{
    return boat_music_engine_consume_objective(
        (BoatMusicEngine *)context, objective, owner_revision, diagnostic);
}

static bool default_render(
    void *context, float *stereo_out, unsigned frames, char *error, size_t error_capacity)
{
    return boat_music_engine_render(
        (BoatMusicEngine *)context, stereo_out, frames, error, error_capacity);
}

static void default_snapshot(void *context, BoatMusicEngineSnapshot *out)
{
    boat_music_engine_snapshot((BoatMusicEngine *)context, out);
}

static const BoatPluginMusic *effective_owner(const WakeMusicController *c, WakeMusicOwner *owner)
{
    if (boat_music_is_fixed(c->user_choice)) { // default_music holds the chosen track.
        *owner = WAKE_MUSIC_OWNER_DEFAULT;
        return c->default_music;
    }
    *owner = c->room_music ? WAKE_MUSIC_OWNER_ROOM
        : c->session_music ? WAKE_MUSIC_OWNER_SESSION
                           : WAKE_MUSIC_OWNER_DEFAULT;
    return c->room_music ? c->room_music : c->session_music ? c->session_music : c->default_music;
}

static bool same_music(const BoatPluginMusic *a, const BoatPluginMusic *b)
{
    return a && b && strcmp(a->package.digest, b->package.digest) == 0;
}

static void set_gain_target(WakeMusicController *c, float gain, bool immediate)
{
    if (!isfinite(gain) || gain < 0.0f)
        gain = 1.0f;
    unsigned milli = (unsigned)lroundf(gain * 1000.0f);
    atomic_store_explicit(&c->gain_milli, milli, memory_order_release);
    if (immediate)
        c->render_gain = (float)milli * 0.001f;
}

static void set_error_diag(
    WakeMusicController *c, const BoatPluginDiagnostic *diag, const char *error)
{
    if (error && error[0])
        snprintf(c->last_error, sizeof(c->last_error), "%s", error);
    else if (diag && diag->message[0])
        snprintf(c->last_error, sizeof(c->last_error), "%s", diag->message);
    else
        snprintf(c->last_error, sizeof(c->last_error), "adaptive music error");
}

static void note_load_failure(
    WakeMusicController *c, const BoatPluginDiagnostic *diag, const char *error)
{
    set_error_diag(c, diag, error);
    ++c->load_failures;
}

static void stop_adaptive_engine(WakeMusicController *c)
{
    atomic_store_explicit(&c->audio_enabled, false, memory_order_release);
    if (c->backend_initialized && c->ops.shutdown)
        c->ops.shutdown(c->ops.context);
    c->backend_initialized = false;
    boat_plugin_music_release(c->active_music);
    c->active_music = NULL;
    boat_plugin_music_release(c->staged_music);
    c->staged_music = NULL;
    c->active_owner = WAKE_MUSIC_OWNER_DEFAULT;
    c->previous_digest[0] = '\0';
    c->has_active_cue = false;
    c->has_staged_music = false;
    c->staged_is_undo = false;
    c->active_engine_revision = 0;
    c->staged_engine_revision = 0;
    c->adaptive_state = BOAT_MUSIC_ADAPTIVE_NONE;
    c->initial_failed_for_current_owner = false;
    c->was_playing_adaptive = false;
    atomic_store_explicit(&c->render_error, false, memory_order_release);
    memset(&c->context_state, 0, sizeof(c->context_state));
}

static void sync_committed_revision(WakeMusicController *c)
{
    if (!c->has_active_cue || !c->backend_initialized || !c->ops.snapshot)
        return;
    BoatMusicEngineSnapshot snap = { 0 };
    c->ops.snapshot(c->ops.context, &snap);
    if (!c->has_staged_music)
        return;
    if (!snap.has_pending_commit && snap.active_revision >= c->staged_engine_revision
        && c->staged_engine_revision > 0) {
        if (c->active_music)
            snprintf(c->previous_digest, sizeof(c->previous_digest), "%s",
                c->active_music->package.digest);
        boat_plugin_music_release(c->active_music);
        c->active_music = c->staged_music;
        c->staged_music = NULL;
        c->has_staged_music = false;
        c->staged_is_undo = false;
        c->active_engine_revision = snap.active_revision;
        c->staged_engine_revision = 0;
        if (c->active_music) {
            boat_music_context_set_package(&c->context_state, &c->active_music->package);
            set_gain_target(
                c, wake_music_controller_package_gain(&c->active_music->package), false);
        }
    } else if (!snap.has_pending_commit && snap.staged_slot < 0) {
        boat_plugin_music_release(c->staged_music);
        c->staged_music = NULL;
        c->has_staged_music = false;
        c->staged_is_undo = false;
        c->staged_engine_revision = 0;
    }
}

static bool playback_permitted(const WakeMusicController *c)
{
    return !c->no_audio && c->audio_device_ready && c->user_choice != BOAT_MUSIC_OFF;
}

static bool backend_available(const WakeMusicController *c)
{
    return c->ops.has_backend && c->ops.has_backend(c->ops.context);
}

static void activate_initial_owner(
    WakeMusicController *c, const BoatPluginMusic *music, WakeMusicOwner owner)
{
    char error[256] = { 0 };
    if (!c->backend_initialized) {
        if (!c->ops.init
            || !c->ops.init(
                c->ops.context, c->sdk_library[0] ? c->sdk_library : NULL, error, sizeof(error))) {
            c->adaptive_state = BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED;
            c->initial_failed_for_current_owner = true;
            note_load_failure(c, NULL, error);
            return;
        }
        c->backend_initialized = true;
    }

    BoatPluginDiagnostic diag = { 0 };
    unsigned gen = ++c->owner_generation;
    uint32_t seed = c->seed ? c->seed : 1u;
    if (!c->ops.start
        || !c->ops.start(c->ops.context, &music->package, gen, seed, &diag, error, sizeof(error))) {
        c->adaptive_state = BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED;
        c->initial_failed_for_current_owner = true;
        note_load_failure(c, &diag, error);
        return;
    }

    BoatMusicEngineSnapshot snap = { 0 };
    if (c->ops.snapshot)
        c->ops.snapshot(c->ops.context, &snap);

    boat_plugin_music_release(c->active_music);
    c->active_music = boat_plugin_music_retain((BoatPluginMusic *)music);
    boat_plugin_music_release(c->staged_music);
    c->staged_music = NULL;
    c->active_owner = owner;
    c->has_active_cue = true;
    c->has_staged_music = false;
    c->staged_is_undo = false;
    c->active_engine_revision = snap.active_revision ? snap.active_revision : 1u;
    c->staged_engine_revision = 0;
    c->adaptive_state = BOAT_MUSIC_ADAPTIVE_READY;
    c->initial_failed_for_current_owner = false;
    c->last_error[0] = '\0';
    boat_music_context_init(&c->context_state, &music->package, c->dwell_seconds);
    set_gain_target(c, wake_music_controller_package_gain(&music->package), true);
}

static void apply_owner_change(WakeMusicController *c, bool is_undo)
{
    WakeMusicOwner owner;
    const BoatPluginMusic *desired = effective_owner(c, &owner);

    if (!desired) {
        stop_adaptive_engine(c);
        return;
    }

    if (!playback_permitted(c) || !backend_available(c))
        return;

    if (!c->has_active_cue) {
        if (!c->initial_failed_for_current_owner)
            activate_initial_owner(c, desired, owner);
        // A cue that cannot start leaves the default playing, unless SunVox itself is unusable.
        if (!c->has_active_cue && c->backend_initialized && owner != WAKE_MUSIC_OWNER_DEFAULT
            && c->default_music)
            activate_initial_owner(c, c->default_music, WAKE_MUSIC_OWNER_DEFAULT);
        return;
    }

    sync_committed_revision(c);

    BoatMusicEngineSnapshot snap = { 0 };
    if (c->ops.snapshot)
        c->ops.snapshot(c->ops.context, &snap);

    // Going back before the pending edit crossed its phrase boundary (an immediate Undo, or a room
    // that dropped its cue) just discards it, so the active cue keeps playing uninterrupted.
    if (c->has_staged_music && snap.has_pending_commit && same_music(desired, c->active_music)) {
        if (c->ops.discard)
            c->ops.discard(c->ops.context);
        boat_plugin_music_release(c->staged_music);
        c->staged_music = NULL;
        c->has_staged_music = false;
        c->staged_is_undo = false;
        c->staged_engine_revision = 0;
    }
    if (same_music(desired, c->has_staged_music ? c->staged_music : c->active_music)) {
        c->active_owner = owner;
        c->adaptive_state = BOAT_MUSIC_ADAPTIVE_READY;
        c->last_error[0] = '\0';
        return;
    }

    // The engine's own Undo brings back the revision it played before, which may instead be another
    // owner's cue; anything else is staged like an edit.
    if (is_undo && owner == WAKE_MUSIC_OWNER_SESSION && c->active_owner == owner
        && strcmp(desired->package.digest, c->previous_digest) == 0) {
        BoatPluginDiagnostic diag = { 0 };
        char error[256] = { 0 };
        if (!c->ops.undo || !c->ops.undo(c->ops.context, &diag, error, sizeof(error))) {
            c->adaptive_state = BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED;
            note_load_failure(c, &diag, error);
            return;
        }
        if (c->ops.snapshot)
            c->ops.snapshot(c->ops.context, &snap);
        unsigned staged_rev = (snap.staged_slot >= 0 && snap.staged_slot < BOAT_MUSIC_SLOTS)
            ? snap.slots[snap.staged_slot].revision
            : c->active_engine_revision + 1u;
        if (!c->ops.commit || !c->ops.commit(c->ops.context, &diag)) {
            if (c->ops.discard)
                c->ops.discard(c->ops.context);
            c->adaptive_state = BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED;
            note_load_failure(c, &diag, NULL);
            return;
        }
        boat_plugin_music_release(c->staged_music);
        c->staged_music = boat_plugin_music_retain((BoatPluginMusic *)desired);
        c->has_staged_music = true;
        c->staged_is_undo = true;
        c->staged_engine_revision = staged_rev;
        c->adaptive_state = BOAT_MUSIC_ADAPTIVE_READY;
        c->last_error[0] = '\0';
        return;
    }

    BoatPluginDiagnostic diag = { 0 };
    char error[256] = { 0 };
    if (!c->ops.stage_package
        || !c->ops.stage_package(c->ops.context, &desired->package, &diag, error, sizeof(error))) {
        if (c->ops.discard)
            c->ops.discard(c->ops.context);
        c->adaptive_state = BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED;
        note_load_failure(c, &diag, error);
        return;
    }
    if (c->ops.snapshot)
        c->ops.snapshot(c->ops.context, &snap);
    unsigned staged_rev = (snap.staged_slot >= 0 && snap.staged_slot < BOAT_MUSIC_SLOTS)
        ? snap.slots[snap.staged_slot].revision
        : c->active_engine_revision + 1u;
    if (!c->ops.commit || !c->ops.commit(c->ops.context, &diag)) {
        if (c->ops.discard)
            c->ops.discard(c->ops.context);
        c->adaptive_state = BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED;
        note_load_failure(c, &diag, NULL);
        return;
    }

    boat_plugin_music_release(c->staged_music);
    c->staged_music = boat_plugin_music_retain((BoatPluginMusic *)desired);
    c->active_owner = owner;
    c->has_staged_music = true;
    c->staged_is_undo = false;
    c->staged_engine_revision = staged_rev;
    c->adaptive_state = BOAT_MUSIC_ADAPTIVE_READY;
    c->last_error[0] = '\0';
}

static BoatMusicSelectDecision resolve_decision(
    const WakeMusicController *c, bool paused, bool focused)
{
    BoatMusicSelectInput in = {
        .user_choice = c->user_choice,
        .no_audio = c->no_audio,
        .audio_device_ready = c->audio_device_ready,
        .backend_available = backend_available(c),
        .adaptive_state = c->adaptive_state,
        .has_active_cue = c->has_active_cue,
        .paused = paused,
        .focused = focused,
    };
    return boat_music_select_resolve(&in);
}

static float soft_limit_sample(float x)
{
    float ax = fabsf(x);
    if (ax <= 0.72f)
        return x;
    float excess = ax - 0.72f;
    float limited = 0.72f + 0.23f * (excess / (0.23f + excess));
    return x < 0.0f ? -limited : limited;
}

float wake_music_controller_package_gain(const BoatMusicPackage *package)
{
    if (!package || package->part_count == 0)
        return 20.0f;
    unsigned ref_parts = 0;
    for (unsigned p = 0; p < package->part_count && p < BOAT_MUSIC_PARTS_MAX; ++p) {
        unsigned v = package->parts[p].voice;
        if (v < package->voice_count && boat_music_wave_is_boating_ref(package->voices[v].wave))
            ref_parts++;
    }
    if (ref_parts == package->part_count)
        return 24.0f; // A little boat, as loud as its former XM track.
    if (ref_parts > 0)
        return 36.0f;
    return 20.0f;
}

void wake_music_controller_init(
    WakeMusicController *controller, const WakeMusicControllerConfig *config)
{
    if (!controller)
        return;
    memset(controller, 0, sizeof(*controller));
    if (config && config->backend) {
        controller->ops = *config->backend;
    } else {
        controller->ops = (WakeMusicBackendOps) {
            .context = &controller->engine,
            .has_backend = default_has_backend,
            .init = default_init,
            .shutdown = default_shutdown,
            .start = default_start,
            .stage_package = default_stage_package,
            .commit = default_commit,
            .undo = default_undo,
            .discard = default_discard,
            .request_mood = default_request_mood,
            .consume_objective = default_consume_objective,
            .render = default_render,
            .snapshot = default_snapshot,
        };
    }
    controller->initialized = true;
    controller->user_choice
        = config && config->user_choice < BOAT_MUSIC_COUNT ? config->user_choice : BOAT_MUSIC_AUTO;
    controller->no_audio = config ? config->no_audio : false;
    controller->audio_device_ready = config ? config->audio_device_ready : false;
    controller->seed = config && config->seed ? config->seed : 1u;
    controller->dwell_seconds
        = config && isfinite(config->dwell_seconds) && config->dwell_seconds > 0.0
        ? config->dwell_seconds
        : (double)BOAT_MUSIC_CONTEXT_DEFAULT_DWELL_MS / 1000.0;
    if (config && config->sdk_library && config->sdk_library[0])
        snprintf(
            controller->sdk_library, sizeof(controller->sdk_library), "%s", config->sdk_library);
    atomic_init(&controller->audio_enabled, false);
    atomic_init(&controller->render_error, false);
    atomic_init(&controller->gain_milli, 20000u);
    atomic_init(&controller->resume_fade_serial, 0u);
    controller->render_gain = 20.0f;
    controller->last_decision = resolve_decision(controller, false, true);
}

void wake_music_controller_destroy(WakeMusicController *controller)
{
    if (!controller || !controller->initialized)
        return;
    stop_adaptive_engine(controller);
    boat_plugin_music_release(controller->session_music);
    controller->session_music = NULL;
    boat_plugin_music_release(controller->room_music);
    controller->room_music = NULL;
    boat_plugin_music_release(controller->default_music);
    controller->default_music = NULL;
    controller->initialized = false;
    memset(controller, 0, sizeof(*controller));
}

void wake_music_controller_set_choice(WakeMusicController *controller, unsigned user_choice)
{
    if (!controller || !controller->initialized)
        return;
    unsigned next = user_choice < BOAT_MUSIC_COUNT ? user_choice : BOAT_MUSIC_AUTO;
    if (next == controller->user_choice)
        return;
    controller->user_choice = next;
    controller->initial_failed_for_current_owner = false;
    if (playback_permitted(controller)) {
        apply_owner_change(controller, false);
    } else {
        atomic_store_explicit(&controller->audio_enabled, false, memory_order_release);
    }
    controller->last_decision = resolve_decision(controller, false, true);
}

void wake_music_controller_set_audio_device_ready(WakeMusicController *controller, bool ready)
{
    if (!controller || !controller->initialized || controller->audio_device_ready == ready)
        return;
    controller->audio_device_ready = ready;
    if (ready && playback_permitted(controller))
        apply_owner_change(controller, false);
    else if (!ready)
        atomic_store_explicit(&controller->audio_enabled, false, memory_order_release);
}

void wake_music_controller_set_session_music(WakeMusicController *controller,
    const BoatPluginMusic *music, uint64_t owner_epoch, bool is_undo)
{
    if (!controller || !controller->initialized)
        return;
    bool changed
        = (controller->session_music != music) || (controller->session_epoch != owner_epoch);
    BoatPluginMusic *retained = boat_plugin_music_retain((BoatPluginMusic *)music);
    boat_plugin_music_release(controller->session_music);
    controller->session_music = retained;
    controller->session_epoch = owner_epoch;
    if (changed)
        controller->initial_failed_for_current_owner = false;
    if (!controller->room_music)
        apply_owner_change(controller, is_undo);
}

void wake_music_controller_set_room_music(
    WakeMusicController *controller, const BoatPluginMusic *music)
{
    if (!controller || !controller->initialized)
        return;
    bool changed = controller->room_music != music;
    BoatPluginMusic *retained = boat_plugin_music_retain((BoatPluginMusic *)music);
    boat_plugin_music_release(controller->room_music);
    controller->room_music = retained;
    if (changed)
        controller->initial_failed_for_current_owner = false;
    apply_owner_change(controller, false);
}

void wake_music_controller_set_default_music(
    WakeMusicController *controller, const BoatPluginMusic *music)
{
    if (!controller || !controller->initialized)
        return;
    BoatPluginMusic *retained = boat_plugin_music_retain((BoatPluginMusic *)music);
    boat_plugin_music_release(controller->default_music);
    controller->default_music = retained;
    if (boat_music_is_fixed(controller->user_choice)
        || (!controller->room_music && !controller->session_music) || !controller->has_active_cue)
        apply_owner_change(controller, false);
}

void wake_music_controller_note_reload_failure(WakeMusicController *controller)
{
    if (!controller || !controller->initialized)
        return;
    if (controller->has_active_cue)
        controller->adaptive_state = BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED;
}

bool wake_music_controller_consume_objective(
    WakeMusicController *controller, const BoatPluginObjective *objective, unsigned owner_revision)
{
    if (!controller || !controller->initialized || !objective || !controller->has_active_cue
        || !controller->backend_initialized || !controller->ops.consume_objective)
        return false;
    if (controller->last_decision.mode != BOAT_MUSIC_MODE_ADAPTIVE
        || controller->active_owner == WAKE_MUSIC_OWNER_DEFAULT) // The plugin has no cue playing.
        return false;
    BoatPluginDiagnostic diag = { 0 };
    bool ok = controller->ops.consume_objective(
        controller->ops.context, objective, owner_revision, &diag);
    if (!ok)
        set_error_diag(controller, &diag, NULL);
    return ok;
}

BoatMusicSelectDecision wake_music_controller_update(
    WakeMusicController *controller, const BoatMusicContext *context, double dt_seconds)
{
    BoatMusicSelectDecision empty = {
        .mode = BOAT_MUSIC_MODE_NONE,
        .pause_music = true,
        .mute_music = true,
    };
    if (!controller || !controller->initialized)
        return empty;

    bool paused = context ? context->paused : false;
    bool focused = context ? context->focused : true;

    if (atomic_load_explicit(&controller->render_error, memory_order_acquire)) {
        stop_adaptive_engine(controller);
        note_load_failure(controller, NULL, "SunVox stopped rendering");
        controller->adaptive_state = BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED;
        controller->initial_failed_for_current_owner = true;
    }

    sync_committed_revision(controller);

    BoatMusicSelectDecision decision = resolve_decision(controller, paused, focused);
    bool play_adaptive = decision.mode == BOAT_MUSIC_MODE_ADAPTIVE && decision.play_music
        && controller->has_active_cue;
    if (play_adaptive && !controller->was_playing_adaptive
        && controller->last_decision.mode == BOAT_MUSIC_MODE_ADAPTIVE)
        atomic_fetch_add_explicit(&controller->resume_fade_serial, 1u, memory_order_release);
    controller->was_playing_adaptive = play_adaptive;

    atomic_store_explicit(&controller->audio_enabled, play_adaptive, memory_order_release);

    if (decision.mode == BOAT_MUSIC_MODE_ADAPTIVE && controller->has_active_cue
        && controller->active_music && context) {
        unsigned target_idx = 0;
        char target_mood[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
        if (boat_music_context_update(&controller->context_state,
                &controller->active_music->package, context, dt_seconds, &target_idx, target_mood,
                sizeof(target_mood))) {
            BoatMusicEngineSnapshot snap = { 0 };
            if (controller->ops.snapshot)
                controller->ops.snapshot(controller->ops.context, &snap);
            BoatPluginDiagnostic diag = { 0 };
            if (controller->ops.request_mood
                && !controller->ops.request_mood(controller->ops.context,
                    controller->active_music->package.cue, target_mood, snap.active_revision,
                    snap.owner_generation, &diag)) {
                set_error_diag(controller, &diag, NULL);
            }
        }
    }

    controller->last_decision = decision;
    return decision;
}

bool wake_music_controller_render_pcm(
    WakeMusicController *controller, float *stereo_out, unsigned frames)
{
    if (!stereo_out || !frames)
        return true;
    if (!controller || !controller->initialized
        || !atomic_load_explicit(&controller->audio_enabled, memory_order_acquire)
        || atomic_load_explicit(&controller->render_error, memory_order_acquire)
        || !controller->ops.render) {
        memset(stereo_out, 0, (size_t)frames * 2u * sizeof(float));
        return true;
    }

    unsigned done = 0;
    char error[256] = { 0 };
    while (done < frames) {
        unsigned chunk = frames - done;
        if (chunk > BOAT_MUSIC_ENGINE_CHUNK_FRAMES)
            chunk = BOAT_MUSIC_ENGINE_CHUNK_FRAMES;
        if (!controller->ops.render(controller->ops.context, stereo_out + (size_t)done * 2u, chunk,
                error, sizeof(error))) {
            memset(stereo_out, 0, (size_t)frames * 2u * sizeof(float));
            atomic_store_explicit(&controller->render_error, true, memory_order_release);
            return false;
        }
        done += chunk;
    }

    unsigned fade_serial
        = atomic_load_explicit(&controller->resume_fade_serial, memory_order_acquire);
    if (fade_serial != controller->last_resume_fade_serial) {
        controller->last_resume_fade_serial = fade_serial;
        controller->resume_fade_remaining = WAKE_MUSIC_RESUME_FADE_FRAMES;
    }

    float target_gain
        = (float)atomic_load_explicit(&controller->gain_milli, memory_order_acquire) * 0.001f;
    float gain = controller->render_gain;
    float max_step = fabsf(target_gain - gain) / (float)WAKE_MUSIC_GAIN_SLEW_FRAMES;
    if (max_step < 0.001f && gain != target_gain)
        max_step = 0.001f;

    for (unsigned f = 0; f < frames; ++f) {
        if (gain < target_gain) {
            gain += max_step;
            if (gain > target_gain)
                gain = target_gain;
        } else if (gain > target_gain) {
            gain -= max_step;
            if (gain < target_gain)
                gain = target_gain;
        }

        float env = 1.0f;
        if (controller->resume_fade_remaining > 0) {
            unsigned elapsed = WAKE_MUSIC_RESUME_FADE_FRAMES - controller->resume_fade_remaining;
            env = (float)(elapsed + 1u) / (float)WAKE_MUSIC_RESUME_FADE_FRAMES;
            controller->resume_fade_remaining--;
        }

        float scale = gain * env;
        size_t idx = (size_t)f * 2u;
        stereo_out[idx] = soft_limit_sample(stereo_out[idx] * scale);
        stereo_out[idx + 1u] = soft_limit_sample(stereo_out[idx + 1u] * scale);
    }
    controller->render_gain = gain;
    return true;
}

void wake_music_controller_snapshot(WakeMusicController *controller, BoatMusicEngineSnapshot *out)
{
    if (!out)
        return;
    memset(out, 0, sizeof(*out));
    if (!controller || !controller->initialized || !controller->backend_initialized
        || !controller->ops.snapshot)
        return;
    controller->ops.snapshot(controller->ops.context, out);
}
