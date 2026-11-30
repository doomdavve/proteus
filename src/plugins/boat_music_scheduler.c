#include "plugins/boat_music_scheduler.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t MUSIC_NUM = (uint64_t)BOAT_MUSIC_SAMPLE_RATE * 60000ULL;

static bool fail_diag(BoatMusicScheduler *s, BoatPluginDiagnostic *out, BoatPluginStatus status,
    const char *file, const char *field, const char *format, ...)
{
    BoatPluginDiagnostic d = { .status = status };
    snprintf(d.file, sizeof(d.file), "%s", file ? file : "");
    snprintf(d.field, sizeof(d.field), "%s", field ? field : "");
    va_list args;
    va_start(args, format);
    vsnprintf(d.message, sizeof(d.message), format, args);
    va_end(args);
    if (s)
        s->last_diagnostic = d;
    if (out)
        *out = d;
    return false;
}

static const char *active_pkg_name(const BoatMusicScheduler *s)
{
    if (!s || !s->started)
        return "none";
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++) {
        if (s->slots[i].state == BOAT_MUSIC_SLOT_ACTIVE && s->slots[i].package)
            return s->slots[i].package->id[0] ? s->slots[i].package->id : s->slots[i].package->cue;
    }
    return "none";
}

static uint64_t pkg_den(const BoatMusicPackage *p)
{
    return (uint64_t)p->tempo_milli_bpm * p->ticks_per_quarter;
}

static void tick_advance(uint64_t *frame, uint64_t *rem, uint64_t dt, const BoatMusicPackage *p)
{
    uint64_t den = pkg_den(p);
    while (dt > 0) {
        uint64_t step = dt > 1000000ULL ? 1000000ULL : dt;
        uint64_t total = step * MUSIC_NUM + *rem;
        *frame += total / den;
        *rem = total % den;
        dt -= step;
    }
}

static uint64_t voice_release_frames(const BoatMusicVoice *v)
{
    unsigned raw = (v->release_ms * 256 + 500) / 1000;
    if (!raw)
        raw = 1;
    return ((uint64_t)raw * BOAT_MUSIC_SAMPLE_RATE + 255) / 256;
}

static int find_slot_by_state(const BoatMusicScheduler *s, BoatMusicSlotState state)
{
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++)
        if (s->slots[i].state == state)
            return (int)i;
    return -1;
}

static BoatMusicSlot *active_slot_mut(BoatMusicScheduler *s)
{
    int idx = find_slot_by_state(s, BOAT_MUSIC_SLOT_ACTIVE);
    return idx >= 0 ? &s->slots[idx] : NULL;
}

static const BoatMusicSlot *active_slot_const(const BoatMusicScheduler *s)
{
    int idx = find_slot_by_state(s, BOAT_MUSIC_SLOT_ACTIVE);
    return idx >= 0 ? &s->slots[idx] : NULL;
}

static unsigned find_note_cursor(const BoatMusicPackage *p, unsigned mood_idx, unsigned target_tick)
{
    const BoatMusicMood *mood = &p->moods[mood_idx];
    const BoatMusicNote *notes = p->notes + mood->first_note;
    unsigned lo = 0, hi = mood->note_count;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        if (notes[mid].tick < target_tick)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

static void ramp_init(BoatMusicControlRamp *r, uint16_t value)
{
    *r = (BoatMusicControlRamp) { .start = value,
        .target = value,
        .current = value,
        .elapsed = 0,
        .duration = 0,
        .next_emit_frame = UINT64_MAX };
}

static void ramp_set_target(BoatMusicControlRamp *r, uint16_t target, uint64_t now_frame)
{
    if (r->duration == 0 && r->current == target)
        return;
    if (r->duration > 0 && r->target == target)
        return;
    r->start = r->current;
    r->target = target;
    r->elapsed = 0;
    if (r->start == r->target) {
        r->duration = 0;
        r->next_emit_frame = UINT64_MAX;
        return;
    }
    r->duration = BOAT_MUSIC_SMOOTH_FRAMES;
    r->next_emit_frame = now_frame + BOAT_MUSIC_CONTROL_STEP_FRAMES;
}

static void ramp_advance(BoatMusicControlRamp *r, uint64_t delta)
{
    if (r->duration == 0 || delta == 0)
        return;
    uint64_t elapsed = (uint64_t)r->elapsed + delta;
    if (elapsed >= r->duration) {
        r->current = r->target;
        r->elapsed = 0;
        r->duration = 0;
        return;
    }
    r->elapsed = (unsigned)elapsed;
    int32_t diff = (int32_t)r->target - (int32_t)r->start;
    int32_t half = (int32_t)(r->duration / 2);
    int32_t num = diff * (int32_t)r->elapsed + (diff >= 0 ? half : -half);
    r->current = (uint16_t)((int32_t)r->start + num / (int32_t)r->duration);
}

static void ramp_schedule_next(BoatMusicControlRamp *r, uint64_t now_frame)
{
    if (r->duration == 0) {
        r->next_emit_frame = UINT64_MAX;
        return;
    }
    unsigned remaining = r->duration - r->elapsed;
    unsigned step
        = remaining < BOAT_MUSIC_CONTROL_STEP_FRAMES ? remaining : BOAT_MUSIC_CONTROL_STEP_FRAMES;
    r->next_emit_frame = now_frame + step;
}

static void clear_slot_runtime(BoatMusicSlot *slot)
{
    slot->state = BOAT_MUSIC_SLOT_FREE;
    slot->revision = 0;
    memset(slot->release_frames, 0, sizeof(slot->release_frames));
    memset(slot->voices, 0, sizeof(slot->voices));
    memset(slot->gain_ramps, 0, sizeof(slot->gain_ramps));
    memset(slot->brightness_ramps, 0, sizeof(slot->brightness_ramps));
    slot->active_mood = 0;
    slot->note_cursor = 0;
    slot->next_tick = 0;
    slot->next_tick_frame = 0;
    slot->next_tick_rem = 0;
    slot->needs_activate_event = false;
    slot->retire_start_frame = 0;
    slot->retire_ramp_start = 0;
    slot->retire_end_frame = 0;
    slot->retire_gain_next_frame = UINT64_MAX;
    slot->retire_gain_q16 = 0;
}

static void prepare_slot(BoatMusicSlot *slot, const BoatMusicPackage *pkg, unsigned revision,
    BoatMusicSlotState state, uint64_t start_frame)
{
    BoatMusicPackage *buf = slot->package;
    uint64_t gen = slot->generation + 1;
    clear_slot_runtime(slot);
    slot->package = buf;
    slot->generation = gen;
    *slot->package = *pkg;
    slot->state = state;
    slot->revision = revision;
    slot->active_mood = pkg->default_mood;
    slot->note_cursor = 0;
    slot->next_tick = 0;
    slot->next_tick_frame = start_frame;
    slot->next_tick_rem = pkg_den(pkg) / 2;
    slot->needs_activate_event = true;
    slot->retire_gain_q16 = 65535;
    for (unsigned p = 0; p < pkg->part_count; p++) {
        slot->release_frames[p] = voice_release_frames(&pkg->voices[pkg->parts[p].voice]);
        const BoatMusicControl *ctrl = &pkg->moods[pkg->default_mood].controls[p];
        ramp_init(&slot->gain_ramps[p], ctrl->gain);
        ramp_init(&slot->brightness_ramps[p], ctrl->brightness);
    }
}

static bool valid_digest_hex(const char *hex)
{
    if (!hex || strlen(hex) != 64)
        return false;
    for (unsigned i = 0; i < 64; i++) {
        char c = hex[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    }
    return true;
}

static bool validate_candidate(
    BoatMusicScheduler *s, const BoatMusicPackage *pkg, BoatPluginDiagnostic *diagnostic)
{
    if (!pkg)
        return fail_diag(s, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': missing music package", active_pkg_name(s));
    BoatPluginDiagnostic local = { 0 };
    if (boat_music_package_validate(pkg, &local) != BOAT_PLUGIN_OK) {
        if (s)
            s->last_diagnostic = local;
        if (diagnostic)
            *diagnostic = local;
        return false;
    }
    if (!valid_digest_hex(pkg->digest) || !valid_digest_hex(pkg->bank_digest))
        return fail_diag(s, diagnostic, BOAT_PLUGIN_SCHEMA, "plugin.json", "assets[1].sha256",
            "package '%s': invalid music or bank SHA-256 identity",
            pkg->id[0] ? pkg->id : pkg->cue);
    return true;
}

static void push_history(BoatMusicScheduler *s, const BoatMusicPackage *pkg, unsigned revision)
{
    unsigned idx;
    if (s->history_depth == BOAT_MUSIC_UNDO_MAX + 1) {
        BoatMusicPackage *recycled = s->history[0].package;
        memmove(s->history, s->history + 1, (s->history_depth - 1) * sizeof(s->history[0]));
        idx = s->history_depth - 1;
        s->history[idx].package = recycled;
    } else {
        idx = s->history_depth++;
    }
    BoatMusicHistoryEntry *e = &s->history[idx];
    *e->package = *pkg;
    e->revision = revision;
    memcpy(e->digest, pkg->digest, sizeof(e->digest));
    memcpy(e->bank_digest, pkg->bank_digest, sizeof(e->bank_digest));
    e->has_resource = true;
}

static int acquire_stage_slot(BoatMusicScheduler *s)
{
    int staged = find_slot_by_state(s, BOAT_MUSIC_SLOT_STAGED);
    if (staged >= 0)
        return staged;
    int free_idx = find_slot_by_state(s, BOAT_MUSIC_SLOT_FREE);
    if (free_idx >= 0)
        return free_idx;
    // All 3 slots are busy (1 ACTIVE + 2 RETIRING): reclaim the oldest retiring slot.
    int oldest = -1;
    uint64_t oldest_start = UINT64_MAX;
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++) {
        if (s->slots[i].state == BOAT_MUSIC_SLOT_RETIRING
            && s->slots[i].retire_start_frame <= oldest_start) {
            oldest_start = s->slots[i].retire_start_frame;
            oldest = (int)i;
        }
    }
    if (oldest >= 0 && s->pending_free_count < BOAT_MUSIC_SLOTS) {
        bool already = false;
        for (unsigned i = 0; i < s->pending_free_count; i++)
            already |= s->pending_free_slots[i] == (unsigned)oldest;
        if (!already)
            s->pending_free_slots[s->pending_free_count++] = (unsigned)oldest;
    }
    return oldest;
}

bool boat_music_scheduler_init(BoatMusicScheduler *scheduler)
{
    if (!scheduler)
        return false;
    memset(scheduler, 0, sizeof(*scheduler));
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++) {
        scheduler->slots[i].package = calloc(1, sizeof(BoatMusicPackage));
        if (!scheduler->slots[i].package) {
            boat_music_scheduler_shutdown(scheduler);
            return false;
        }
        clear_slot_runtime(&scheduler->slots[i]);
    }
    for (unsigned i = 0; i < BOAT_MUSIC_UNDO_MAX + 1; i++) {
        scheduler->history[i].package = calloc(1, sizeof(BoatMusicPackage));
        if (!scheduler->history[i].package) {
            boat_music_scheduler_shutdown(scheduler);
            return false;
        }
    }
    scheduler->initialized = true;
    return true;
}

void boat_music_scheduler_shutdown(BoatMusicScheduler *scheduler)
{
    if (!scheduler)
        return;
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++) {
        free(scheduler->slots[i].package);
        scheduler->slots[i].package = NULL;
    }
    for (unsigned i = 0; i < BOAT_MUSIC_UNDO_MAX + 1; i++) {
        free(scheduler->history[i].package);
        scheduler->history[i].package = NULL;
    }
    memset(scheduler, 0, sizeof(*scheduler));
}

void boat_music_scheduler_set_asset_check(
    BoatMusicScheduler *scheduler, BoatMusicAssetCheckFn check, void *user)
{
    if (!scheduler)
        return;
    scheduler->asset_check = check;
    scheduler->asset_check_user = user;
}

void boat_music_scheduler_evict_undo_resource(
    BoatMusicScheduler *scheduler, const char *bank_digest)
{
    if (!scheduler || !scheduler->initialized || !bank_digest || scheduler->history_depth < 2)
        return;
    for (unsigned i = 0; i + 1 < scheduler->history_depth; i++)
        if (!strcmp(scheduler->history[i].bank_digest, bank_digest))
            scheduler->history[i].has_resource = false;
}

bool boat_music_scheduler_start(BoatMusicScheduler *scheduler, const BoatMusicPackage *package,
    unsigned owner_generation, uint32_t seed, BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->initialized)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "music scheduler is not initialized");
    if (!validate_candidate(scheduler, package, diagnostic))
        return false;
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++)
        clear_slot_runtime(&scheduler->slots[i]);
    for (unsigned i = 0; i < BOAT_MUSIC_UNDO_MAX + 1; i++) {
        scheduler->history[i].revision = 0;
        scheduler->history[i].digest[0] = 0;
        scheduler->history[i].bank_digest[0] = 0;
        scheduler->history[i].has_resource = false;
    }
    scheduler->started = true;
    scheduler->seed = seed;
    scheduler->rng_state = seed ? seed : 1u;
    scheduler->current_frame = 0;
    scheduler->active_revision = 1;
    scheduler->next_revision = 1;
    scheduler->owner_generation = owner_generation;
    scheduler->history_depth = 0;
    scheduler->staged_is_undo = false;
    scheduler->commit_pending = false;
    scheduler->has_pending_mood = false;
    scheduler->pending_mood = 0;
    scheduler->pending_accepted_frame = 0;
    scheduler->pending_boundary_frame = 0;
    scheduler->queued_latency_frames = 0;
    scheduler->last_transition_latency_frames = 0;
    scheduler->queue_count = 0;
    scheduler->pending_free_count = 0;
    prepare_slot(&scheduler->slots[0], package, 1, BOAT_MUSIC_SLOT_ACTIVE, 0);
    push_history(scheduler, package, 1);
    scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = scheduler->last_diagnostic;
    return true;
}

void boat_music_scheduler_set_owner_generation(
    BoatMusicScheduler *scheduler, unsigned owner_generation)
{
    if (scheduler)
        scheduler->owner_generation = owner_generation;
}

bool boat_music_scheduler_stage_package(BoatMusicScheduler *scheduler,
    const BoatMusicPackage *package, BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->initialized || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    if (!validate_candidate(scheduler, package, diagnostic)) {
        if (!scheduler->commit_pending)
            boat_music_scheduler_discard(scheduler);
        return false;
    }
    int slot_idx = acquire_stage_slot(scheduler);
    if (slot_idx < 0)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_LIMIT, "main.lua", "music.slots",
            "package '%s': no slot available for staging", active_pkg_name(scheduler));
    scheduler->commit_pending = false;
    scheduler->staged_is_undo = false;
    prepare_slot(&scheduler->slots[slot_idx], package, ++scheduler->next_revision,
        BOAT_MUSIC_SLOT_STAGED, scheduler->current_frame);
    scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = scheduler->last_diagnostic;
    return true;
}

bool boat_music_scheduler_stage_bundle(BoatMusicScheduler *scheduler,
    const BoatPluginBundle *bundle, const char *bank, size_t bank_size,
    BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->initialized || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    BoatMusicPackage *candidate = calloc(1, sizeof(*candidate));
    if (!candidate)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_MEMORY, "main.lua", "music",
            "package '%s': out of memory staging candidate", active_pkg_name(scheduler));
    BoatPluginDiagnostic local = { 0 };
    BoatPluginStatus status = boat_music_package_decode(bundle, bank, bank_size, candidate, &local);
    if (status != BOAT_PLUGIN_OK) {
        free(candidate);
        scheduler->last_diagnostic = local;
        if (diagnostic)
            *diagnostic = local;
        if (!scheduler->commit_pending)
            boat_music_scheduler_discard(scheduler);
        return false;
    }
    bool ok = boat_music_scheduler_stage_package(scheduler, candidate, diagnostic);
    free(candidate);
    return ok;
}

bool boat_music_scheduler_commit(BoatMusicScheduler *scheduler, BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    if (find_slot_by_state(scheduler, BOAT_MUSIC_SLOT_STAGED) < 0)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music.stage",
            "package '%s': no staged revision to commit", active_pkg_name(scheduler));
    scheduler->commit_pending = true;
    scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = scheduler->last_diagnostic;
    return true;
}

bool boat_music_scheduler_undo(BoatMusicScheduler *scheduler, BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    if (scheduler->history_depth < 2)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "plugin.json", "music.undo",
            "package '%s': no prior music revision retained for Undo", active_pkg_name(scheduler));
    const BoatMusicHistoryEntry *target = &scheduler->history[scheduler->history_depth - 2];
    if (!target->has_resource || !target->package
        || strcmp(target->package->digest, target->digest) != 0
        || strcmp(target->package->bank_digest, target->bank_digest) != 0
        || (scheduler->asset_check
            && !scheduler->asset_check(target->bank_digest, scheduler->asset_check_user)))
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_IO, "bank.json", "assets[1].sha256",
            "package '%s': retained Undo asset '%s' is missing or evicted",
            active_pkg_name(scheduler), target->bank_digest);
    if (!validate_candidate(scheduler, target->package, diagnostic))
        return false;
    int slot_idx = acquire_stage_slot(scheduler);
    if (slot_idx < 0)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_LIMIT, "main.lua", "music.slots",
            "package '%s': no slot available for Undo", active_pkg_name(scheduler));
    scheduler->commit_pending = false;
    scheduler->staged_is_undo = true;
    prepare_slot(&scheduler->slots[slot_idx], target->package, ++scheduler->next_revision,
        BOAT_MUSIC_SLOT_STAGED, scheduler->current_frame);
    scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = scheduler->last_diagnostic;
    return true;
}

void boat_music_scheduler_discard(BoatMusicScheduler *scheduler)
{
    if (!scheduler || !scheduler->initialized)
        return;
    scheduler->commit_pending = false;
    scheduler->staged_is_undo = false;
    int staged = find_slot_by_state(scheduler, BOAT_MUSIC_SLOT_STAGED);
    if (staged >= 0) {
        uint64_t gen = scheduler->slots[staged].generation + 1;
        clear_slot_runtime(&scheduler->slots[staged]);
        scheduler->slots[staged].generation = gen;
    }
}

static bool enqueue_mood(BoatMusicScheduler *s, unsigned mood_idx, const char *file,
    const char *queue_field, BoatPluginDiagnostic *diagnostic)
{
    if (s->queue_count >= BOAT_MUSIC_QUEUE_MAX)
        return fail_diag(s, diagnostic, BOAT_PLUGIN_LIMIT, file, queue_field,
            "package '%s': music control queue is full (%u/%u)", active_pkg_name(s), s->queue_count,
            BOAT_MUSIC_QUEUE_MAX);
    s->queue[s->queue_count++] = (BoatMusicQueuedRequest) {
        .mood = mood_idx,
        .accepted_frame = s->current_frame,
    };
    s->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = s->last_diagnostic;
    return true;
}

bool boat_music_scheduler_request_mood(BoatMusicScheduler *scheduler, const char *cue,
    const char *mood, unsigned owner_revision, unsigned owner_generation,
    BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    const BoatMusicSlot *active = active_slot_const(scheduler);
    const BoatMusicPackage *pkg = active ? active->package : NULL;
    if (!pkg)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': no active cue", active_pkg_name(scheduler));
    if (owner_revision != scheduler->active_revision)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua",
            "music.owner_revision", "package '%s': stale owner revision %u (active %u)",
            active_pkg_name(scheduler), owner_revision, scheduler->active_revision);
    if (owner_generation != scheduler->owner_generation)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua",
            "music.owner_generation", "package '%s': stale owner generation %u (active %u)",
            active_pkg_name(scheduler), owner_generation, scheduler->owner_generation);
    if (!cue || strcmp(cue, pkg->cue) != 0)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music.cue",
            "package '%s': unknown music cue '%s'", active_pkg_name(scheduler), cue ? cue : "");
    unsigned mood_idx = 0;
    while (mood_idx < pkg->mood_count && (!mood || strcmp(pkg->moods[mood_idx].id, mood) != 0))
        mood_idx++;
    if (mood_idx >= pkg->mood_count)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music.mood",
            "package '%s': unknown music mood '%s'", active_pkg_name(scheduler), mood ? mood : "");
    return enqueue_mood(scheduler, mood_idx, "main.lua", "music.queue", diagnostic);
}

bool boat_music_scheduler_consume_objective(BoatMusicScheduler *scheduler,
    const BoatPluginObjective *objective, unsigned owner_revision, BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    const BoatMusicSlot *active = active_slot_const(scheduler);
    const BoatMusicPackage *pkg = active ? active->package : NULL;
    if (!pkg || !objective || objective->command_count > BOAT_PLUGIN_COMMANDS)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "commands",
            "package '%s': invalid objective command batch", active_pkg_name(scheduler));
    const BoatPluginCommand *music_cmd = NULL;
    unsigned music_index = 0;
    for (unsigned i = 0; i < objective->command_count; i++) {
        const BoatPluginCommand *cmd = &objective->commands[i];
        if (!memchr(cmd->kind, 0, sizeof(cmd->kind)))
            return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "commands",
                "package '%s': malformed command kind", active_pkg_name(scheduler));
        if (!strcmp(cmd->kind, "music.request")) {
            music_cmd = cmd;
            music_index = i + 1;
            break;
        }
    }
    if (!music_cmd) {
        scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
        if (diagnostic)
            *diagnostic = scheduler->last_diagnostic;
        return true;
    }
    char path[64];
    snprintf(path, sizeof(path), "commands[%u].generation", music_index);
    if (owner_revision != scheduler->active_revision)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua",
            "music.owner_revision", "package '%s': stale owner revision %u (active %u)",
            active_pkg_name(scheduler), owner_revision, scheduler->active_revision);
    if (objective->generation != scheduler->owner_generation)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", path,
            "package '%s': stale owner generation %u (active %u)", active_pkg_name(scheduler),
            objective->generation, scheduler->owner_generation);
    BoatPluginDiagnostic local = { 0 };
    if (boat_music_package_check_objective(pkg, objective, &local) != BOAT_PLUGIN_OK) {
        scheduler->last_diagnostic = local;
        if (diagnostic)
            *diagnostic = local;
        return false;
    }
    unsigned mood_idx = 0;
    while (mood_idx < pkg->mood_count && strcmp(pkg->moods[mood_idx].id, music_cmd->mood) != 0)
        mood_idx++;
    return enqueue_mood(scheduler, mood_idx, "main.lua", "music.queue", diagnostic);
}

bool boat_music_scheduler_set_part_control(BoatMusicScheduler *scheduler, unsigned part,
    uint16_t gain_q16, uint16_t brightness_q16, BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    BoatMusicSlot *active = active_slot_mut(scheduler);
    if (!active || !active->package || part >= active->package->part_count)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua",
            "music.parts.controls", "package '%s': invalid part index %u",
            active_pkg_name(scheduler), part);
    ramp_set_target(&active->gain_ramps[part], gain_q16, scheduler->current_frame);
    ramp_set_target(&active->brightness_ramps[part], brightness_q16, scheduler->current_frame);
    scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = scheduler->last_diagnostic;
    return true;
}

typedef struct {
    BoatMusicEvent *events;
    size_t capacity;
    size_t written;
    uint64_t block_start;
    BoatMusicScheduler *scheduler;
    BoatPluginDiagnostic *diagnostic;
} StepOut;

static bool emit_event(StepOut *out, const BoatMusicEvent *ev)
{
    if (out->events) {
        if (out->written >= out->capacity)
            return fail_diag(out->scheduler, out->diagnostic, BOAT_PLUGIN_LIMIT, "main.lua",
                "music.events", "package '%s': step event buffer capacity (%zu) exceeded",
                active_pkg_name(out->scheduler), out->capacity);
        out->events[out->written] = *ev;
    }
    out->written++;
    return true;
}

static void drain_queue(BoatMusicScheduler *s)
{
    if (!s->queue_count)
        return;
    const BoatMusicSlot *active = active_slot_const(s);
    if (!active || !active->package) {
        s->queue_count = 0;
        return;
    }
    const BoatMusicPackage *pkg = active->package;
    uint64_t g = pkg->transition_ticks;
    uint64_t target_frame = active->next_tick_frame;
    uint64_t rem = active->next_tick_rem;
    if (active->next_tick % g != 0) {
        uint64_t next_grid_tick = ((active->next_tick / g) + 1) * g;
        tick_advance(&target_frame, &rem, next_grid_tick - active->next_tick, pkg);
    }
    for (unsigned i = 0; i < s->queue_count; i++) {
        const BoatMusicQueuedRequest *req = &s->queue[i];
        if (req->mood == active->active_mood) {
            s->has_pending_mood = false;
            s->pending_mood = 0;
            s->pending_accepted_frame = 0;
            s->pending_boundary_frame = 0;
        } else {
            s->has_pending_mood = true;
            s->pending_mood = req->mood;
            s->pending_accepted_frame = req->accepted_frame;
            s->pending_boundary_frame = target_frame;
            s->queued_latency_frames
                = target_frame >= req->accepted_frame ? target_frame - req->accepted_frame : 0;
        }
    }
    s->queue_count = 0;
}

static bool emit_slot_activate_and_controls(
    StepOut *out, BoatMusicSlot *slot, unsigned slot_idx, uint64_t at_frame)
{
    BoatMusicEvent act = { .kind = BOAT_MUSIC_EVENT_SLOT_ACTIVATE,
        .frame_offset = (unsigned)(at_frame - out->block_start),
        .abs_frame = at_frame,
        .slot = slot_idx,
        .mood = slot->active_mood,
        .revision = slot->revision };
    if (!emit_event(out, &act))
        return false;
    for (unsigned p = 0; p < slot->package->part_count; p++) {
        BoatMusicEvent ctrl = { .kind = BOAT_MUSIC_EVENT_CONTROL,
            .frame_offset = (unsigned)(at_frame - out->block_start),
            .abs_frame = at_frame,
            .slot = slot_idx,
            .part = p,
            .gain_q16 = slot->gain_ramps[p].current,
            .brightness_q16 = slot->brightness_ramps[p].current };
        if (!emit_event(out, &ctrl))
            return false;
    }
    slot->needs_activate_event = false;
    return true;
}

static void advance_active_ramps(BoatMusicSlot *active, uint64_t delta)
{
    if (!active || !active->package || delta == 0)
        return;
    for (unsigned p = 0; p < active->package->part_count; p++) {
        ramp_advance(&active->gain_ramps[p], delta);
        ramp_advance(&active->brightness_ramps[p], delta);
    }
}

static uint16_t retiring_gain_at(const BoatMusicSlot *slot, uint64_t frame)
{
    if (frame <= slot->retire_ramp_start)
        return 65535;
    if (frame >= slot->retire_end_frame)
        return 0;
    uint64_t elapsed = frame - slot->retire_ramp_start;
    uint64_t scaled
        = (65535ULL * elapsed + BOAT_MUSIC_SMOOTH_FRAMES / 2) / BOAT_MUSIC_SMOOTH_FRAMES;
    return scaled >= 65535 ? 0 : (uint16_t)(65535u - scaled);
}

static bool retire_active_slot(
    StepOut *out, BoatMusicScheduler *s, BoatMusicSlot *active, unsigned active_idx, uint64_t f)
{
    const BoatMusicPackage *pkg = active->package;
    for (unsigned p = 0; p < pkg->part_count; p++) {
        for (unsigned tr = 0; tr < pkg->voices[pkg->parts[p].voice].polyphony; tr++) {
            BoatMusicVoiceState *v = &active->voices[p][tr];
            if (v->active) {
                BoatMusicEvent off = { .kind = BOAT_MUSIC_EVENT_NOTE_OFF,
                    .frame_offset = (unsigned)(f - out->block_start),
                    .abs_frame = f,
                    .slot = active_idx,
                    .part = p,
                    .track = tr,
                    .note = v->note };
                if (!emit_event(out, &off))
                    return false;
                v->active = false;
                v->available_frame = f + active->release_frames[p];
            }
        }
    }
    BoatMusicEvent ret = { .kind = BOAT_MUSIC_EVENT_SLOT_RETIRE,
        .frame_offset = (unsigned)(f - out->block_start),
        .abs_frame = f,
        .slot = active_idx,
        .revision = active->revision };
    if (!emit_event(out, &ret))
        return false;
    active->state = BOAT_MUSIC_SLOT_RETIRING;
    active->retire_start_frame = f;
    active->retire_ramp_start = f + BOAT_MUSIC_RETIRE_FRAMES - BOAT_MUSIC_SMOOTH_FRAMES;
    active->retire_end_frame = f + BOAT_MUSIC_RETIRE_FRAMES;
    active->retire_gain_next_frame = active->retire_ramp_start + BOAT_MUSIC_CONTROL_STEP_FRAMES;
    active->retire_gain_q16 = 65535;
    (void)s;
    return true;
}

static uint64_t earliest_upcoming_frame(const BoatMusicScheduler *s, uint64_t limit)
{
    uint64_t earliest = limit;
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++) {
        const BoatMusicSlot *slot = &s->slots[i];
        if (slot->state == BOAT_MUSIC_SLOT_ACTIVE && slot->package) {
            if (slot->next_tick_frame < earliest)
                earliest = slot->next_tick_frame;
            for (unsigned p = 0; p < slot->package->part_count; p++) {
                if (slot->gain_ramps[p].next_emit_frame < earliest)
                    earliest = slot->gain_ramps[p].next_emit_frame;
                if (slot->brightness_ramps[p].next_emit_frame < earliest)
                    earliest = slot->brightness_ramps[p].next_emit_frame;
            }
        } else if (slot->state == BOAT_MUSIC_SLOT_RETIRING) {
            if (slot->retire_gain_next_frame < earliest)
                earliest = slot->retire_gain_next_frame;
            if (slot->retire_end_frame < earliest)
                earliest = slot->retire_end_frame;
        }
    }
    return earliest;
}

static bool process_retiring_at(StepOut *out, BoatMusicScheduler *s, uint64_t f)
{
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++) {
        BoatMusicSlot *slot = &s->slots[i];
        if (slot->state != BOAT_MUSIC_SLOT_RETIRING)
            continue;
        if (slot->retire_gain_next_frame == f && f <= slot->retire_end_frame) {
            slot->retire_gain_q16 = retiring_gain_at(slot, f);
            BoatMusicEvent g = { .kind = BOAT_MUSIC_EVENT_SLOT_GAIN,
                .frame_offset = (unsigned)(f - out->block_start),
                .abs_frame = f,
                .slot = i,
                .gain_q16 = slot->retire_gain_q16 };
            if (!emit_event(out, &g))
                return false;
            if (f < slot->retire_end_frame) {
                uint64_t rem = slot->retire_end_frame - f;
                uint64_t step
                    = rem < BOAT_MUSIC_CONTROL_STEP_FRAMES ? rem : BOAT_MUSIC_CONTROL_STEP_FRAMES;
                slot->retire_gain_next_frame = f + step;
            } else {
                slot->retire_gain_next_frame = UINT64_MAX;
            }
        }
        if (slot->retire_end_frame == f) {
            BoatMusicEvent fr = { .kind = BOAT_MUSIC_EVENT_SLOT_FREE,
                .frame_offset = (unsigned)(f - out->block_start),
                .abs_frame = f,
                .slot = i,
                .revision = slot->revision };
            if (!emit_event(out, &fr))
                return false;
            BoatMusicPackage *buf = slot->package;
            uint64_t gen = slot->generation + 1;
            clear_slot_runtime(slot);
            slot->package = buf;
            slot->generation = gen;
        }
    }
    return true;
}

static bool process_ramps_at(StepOut *out, BoatMusicSlot *active, unsigned active_idx, uint64_t f)
{
    if (!active || !active->package)
        return true;
    for (unsigned p = 0; p < active->package->part_count; p++) {
        BoatMusicControlRamp *gr = &active->gain_ramps[p];
        BoatMusicControlRamp *br = &active->brightness_ramps[p];
        bool emit_g = gr->next_emit_frame == f;
        bool emit_b = br->next_emit_frame == f;
        if (emit_g || emit_b) {
            BoatMusicEvent ev = { .kind = BOAT_MUSIC_EVENT_CONTROL,
                .frame_offset = (unsigned)(f - out->block_start),
                .abs_frame = f,
                .slot = active_idx,
                .part = p,
                .gain_q16 = gr->current,
                .brightness_q16 = br->current };
            if (!emit_event(out, &ev))
                return false;
            if (emit_g)
                ramp_schedule_next(gr, f);
            if (emit_b)
                ramp_schedule_next(br, f);
        }
    }
    return true;
}

static bool process_active_tick(StepOut *out, BoatMusicScheduler *s, uint64_t f)
{
    int active_idx = find_slot_by_state(s, BOAT_MUSIC_SLOT_ACTIVE);
    if (active_idx < 0)
        return true;
    BoatMusicSlot *active = &s->slots[active_idx];
    if (!active->package || active->next_tick_frame != f)
        return true;
    const BoatMusicPackage *pkg = active->package;

    // 1. Emit note-offs due at this tick before any transition or note-on at the same frame.
    for (unsigned p = 0; p < pkg->part_count; p++) {
        unsigned poly = pkg->voices[pkg->parts[p].voice].polyphony;
        for (unsigned tr = 0; tr < poly; tr++) {
            BoatMusicVoiceState *v = &active->voices[p][tr];
            if (v->active && v->end_tick == active->next_tick) {
                BoatMusicEvent off = { .kind = BOAT_MUSIC_EVENT_NOTE_OFF,
                    .frame_offset = (unsigned)(f - out->block_start),
                    .abs_frame = f,
                    .slot = (unsigned)active_idx,
                    .part = p,
                    .track = tr,
                    .note = v->note };
                if (!emit_event(out, &off))
                    return false;
                v->active = false;
                v->available_frame = f + active->release_frames[p];
            }
        }
    }

    // 2. Apply committed reload/Undo or pending mood change at transition-grid boundaries.
    if (active->next_tick % pkg->transition_ticks == 0) {
        if (s->commit_pending) {
            int staged_idx = find_slot_by_state(s, BOAT_MUSIC_SLOT_STAGED);
            if (staged_idx >= 0) {
                BoatMusicSlot *staged = &s->slots[staged_idx];
                if (!retire_active_slot(out, s, active, (unsigned)active_idx, f))
                    return false;
                staged->state = BOAT_MUSIC_SLOT_ACTIVE;
                staged->next_tick = 0;
                staged->next_tick_frame = f;
                staged->next_tick_rem = pkg_den(staged->package) / 2;
                s->active_revision = staged->revision;
                if (s->staged_is_undo) {
                    if (s->history_depth > 1)
                        s->history_depth--;
                } else {
                    push_history(s, staged->package, staged->revision);
                }
                s->commit_pending = false;
                s->staged_is_undo = false;
                s->has_pending_mood = false;
                s->pending_mood = 0;
                s->pending_accepted_frame = 0;
                s->pending_boundary_frame = 0;
                return emit_slot_activate_and_controls(out, staged, (unsigned)staged_idx, f);
            }
            s->commit_pending = false;
        }
        if (s->has_pending_mood) {
            active->active_mood = s->pending_mood;
            unsigned t_pos = (unsigned)(active->next_tick % pkg->phrase_ticks);
            active->note_cursor = find_note_cursor(pkg, active->active_mood, t_pos);
            s->last_transition_latency_frames
                = f >= s->pending_accepted_frame ? f - s->pending_accepted_frame : 0;
            s->has_pending_mood = false;
            s->pending_mood = 0;
            BoatMusicEvent mc = { .kind = BOAT_MUSIC_EVENT_MOOD_CHANGED,
                .frame_offset = (unsigned)(f - out->block_start),
                .abs_frame = f,
                .slot = (unsigned)active_idx,
                .mood = active->active_mood };
            if (!emit_event(out, &mc))
                return false;
            const BoatMusicMood *new_mood = &pkg->moods[active->active_mood];
            for (unsigned p = 0; p < pkg->part_count; p++) {
                ramp_set_target(&active->gain_ramps[p], new_mood->controls[p].gain, f);
                ramp_set_target(&active->brightness_ramps[p], new_mood->controls[p].brightness, f);
            }
        }
    }

    // 3. Trigger note-ons at the current phrase position.
    unsigned t_pos = (unsigned)(active->next_tick % pkg->phrase_ticks);
    if (t_pos == 0)
        active->note_cursor = 0;
    const BoatMusicMood *mood = &pkg->moods[active->active_mood];
    while (active->note_cursor < mood->note_count) {
        const BoatMusicNote *note = &pkg->notes[mood->first_note + active->note_cursor];
        if (note->tick != t_pos)
            break;
        unsigned poly = pkg->voices[pkg->parts[note->part].voice].polyphony;
        unsigned tr = 0;
        while (tr < poly
            && (active->voices[note->part][tr].active
                || active->voices[note->part][tr].available_frame > f))
            tr++;
        if (tr == poly)
            return fail_diag(s, out->diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua",
                "music.moods.notes", "package '%s': voice polyphony exhausted on part '%s'",
                active_pkg_name(s), pkg->parts[note->part].id);
        active->voices[note->part][tr] = (BoatMusicVoiceState) { .active = true,
            .note = (uint8_t)note->note,
            .end_tick = active->next_tick + note->duration,
            .available_frame = UINT64_MAX };
        BoatMusicEvent on = { .kind = BOAT_MUSIC_EVENT_NOTE_ON,
            .frame_offset = (unsigned)(f - out->block_start),
            .abs_frame = f,
            .slot = (unsigned)active_idx,
            .part = note->part,
            .track = tr,
            .note = note->note,
            .velocity = note->velocity };
        if (!emit_event(out, &on))
            return false;
        active->note_cursor++;
    }

    // 4. Advance rational tick clock by 1 tick with remainder carried across grids/phrases.
    active->next_tick++;
    tick_advance(&active->next_tick_frame, &active->next_tick_rem, 1, pkg);
    return true;
}

bool boat_music_scheduler_step(BoatMusicScheduler *scheduler, unsigned frame_count,
    BoatMusicEvent *out_events, size_t capacity, size_t *out_count,
    BoatPluginDiagnostic *diagnostic)
{
    if (out_count)
        *out_count = 0;
    if (!scheduler || !scheduler->started)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music",
            "package '%s': scheduler is not active", active_pkg_name(scheduler));
    if (!out_events && capacity > 0)
        return fail_diag(scheduler, diagnostic, BOAT_PLUGIN_SCHEMA, "main.lua", "music.events",
            "package '%s': NULL event buffer with nonzero capacity", active_pkg_name(scheduler));

    uint64_t block_start = scheduler->current_frame;
    uint64_t block_end = block_start + frame_count;
    StepOut out = { .events = out_events,
        .capacity = capacity,
        .written = 0,
        .block_start = block_start,
        .scheduler = scheduler,
        .diagnostic = diagnostic };

    drain_queue(scheduler);
    if (frame_count == 0) {
        if (out_count)
            *out_count = 0;
        return true;
    }

    for (unsigned i = 0; i < scheduler->pending_free_count; i++) {
        BoatMusicEvent fr = { .kind = BOAT_MUSIC_EVENT_SLOT_FREE,
            .frame_offset = 0,
            .abs_frame = block_start,
            .slot = scheduler->pending_free_slots[i] };
        if (!emit_event(&out, &fr))
            return false;
    }
    scheduler->pending_free_count = 0;

    int initial_idx = find_slot_by_state(scheduler, BOAT_MUSIC_SLOT_ACTIVE);
    if (initial_idx >= 0 && scheduler->slots[initial_idx].needs_activate_event) {
        if (!emit_slot_activate_and_controls(
                &out, &scheduler->slots[initial_idx], (unsigned)initial_idx, block_start))
            return false;
    }

    uint64_t cursor = block_start;
    while (cursor < block_end) {
        uint64_t f = earliest_upcoming_frame(scheduler, block_end);
        if (f >= block_end)
            break;
        if (f > cursor) {
            advance_active_ramps(active_slot_mut(scheduler), f - cursor);
            cursor = f;
        }
        if (!process_retiring_at(&out, scheduler, f))
            return false;
        int active_idx = find_slot_by_state(scheduler, BOAT_MUSIC_SLOT_ACTIVE);
        BoatMusicSlot *active = active_idx >= 0 ? &scheduler->slots[active_idx] : NULL;
        bool retiring_now = active && active->package && scheduler->commit_pending
            && active->next_tick_frame == f
            && (active->next_tick % active->package->transition_ticks == 0);
        if (!retiring_now && !process_ramps_at(&out, active, (unsigned)active_idx, f))
            return false;
        if (!process_active_tick(&out, scheduler, f))
            return false;
    }

    if (block_end > cursor)
        advance_active_ramps(active_slot_mut(scheduler), block_end - cursor);
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++)
        if (scheduler->slots[i].state == BOAT_MUSIC_SLOT_RETIRING)
            scheduler->slots[i].retire_gain_q16 = retiring_gain_at(&scheduler->slots[i], block_end);

    scheduler->current_frame = block_end;
    if (out_count)
        *out_count = out.written;
    scheduler->last_diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    if (diagnostic)
        *diagnostic = scheduler->last_diagnostic;
    return true;
}

bool boat_music_scheduler_is_active(const BoatMusicScheduler *scheduler)
{
    return scheduler && scheduler->started && active_slot_const(scheduler) != NULL;
}

uint64_t boat_music_scheduler_current_frame(const BoatMusicScheduler *scheduler)
{
    return scheduler ? scheduler->current_frame : 0;
}

int boat_music_scheduler_active_slot(const BoatMusicScheduler *scheduler)
{
    return scheduler ? find_slot_by_state(scheduler, BOAT_MUSIC_SLOT_ACTIVE) : -1;
}

int boat_music_scheduler_staged_slot(const BoatMusicScheduler *scheduler)
{
    return scheduler ? find_slot_by_state(scheduler, BOAT_MUSIC_SLOT_STAGED) : -1;
}

unsigned boat_music_scheduler_active_revision(const BoatMusicScheduler *scheduler)
{
    return scheduler ? scheduler->active_revision : 0;
}

unsigned boat_music_scheduler_owner_generation(const BoatMusicScheduler *scheduler)
{
    return scheduler ? scheduler->owner_generation : 0;
}

unsigned boat_music_scheduler_active_mood(const BoatMusicScheduler *scheduler)
{
    const BoatMusicSlot *active = scheduler ? active_slot_const(scheduler) : NULL;
    return active ? active->active_mood : 0;
}

const char *boat_music_scheduler_active_mood_id(const BoatMusicScheduler *scheduler)
{
    const BoatMusicSlot *active = scheduler ? active_slot_const(scheduler) : NULL;
    if (!active || !active->package || active->active_mood >= active->package->mood_count)
        return "";
    return active->package->moods[active->active_mood].id;
}

unsigned boat_music_scheduler_song_tick(const BoatMusicScheduler *scheduler)
{
    const BoatMusicSlot *active = scheduler ? active_slot_const(scheduler) : NULL;
    if (!active || !active->package || !active->package->phrase_ticks)
        return 0;
    return (unsigned)(active->next_tick % active->package->phrase_ticks);
}

uint64_t boat_music_scheduler_abs_tick(const BoatMusicScheduler *scheduler)
{
    const BoatMusicSlot *active = scheduler ? active_slot_const(scheduler) : NULL;
    return active ? active->next_tick : 0;
}

bool boat_music_scheduler_has_pending_mood(const BoatMusicScheduler *scheduler)
{
    return scheduler && scheduler->has_pending_mood;
}

const char *boat_music_scheduler_pending_mood_id(const BoatMusicScheduler *scheduler)
{
    const BoatMusicSlot *active = scheduler ? active_slot_const(scheduler) : NULL;
    if (!scheduler || !scheduler->has_pending_mood || !active || !active->package
        || scheduler->pending_mood >= active->package->mood_count)
        return "";
    return active->package->moods[scheduler->pending_mood].id;
}

bool boat_music_scheduler_has_pending_commit(const BoatMusicScheduler *scheduler)
{
    return scheduler && scheduler->commit_pending;
}

uint64_t boat_music_scheduler_queued_latency_frames(const BoatMusicScheduler *scheduler)
{
    return scheduler ? scheduler->queued_latency_frames : 0;
}

uint64_t boat_music_scheduler_last_transition_latency_frames(const BoatMusicScheduler *scheduler)
{
    return scheduler ? scheduler->last_transition_latency_frames : 0;
}

bool boat_music_scheduler_part_control(const BoatMusicScheduler *scheduler, unsigned part,
    uint16_t *gain_q16, uint16_t *brightness_q16)
{
    const BoatMusicSlot *active = scheduler ? active_slot_const(scheduler) : NULL;
    if (!active || !active->package || part >= active->package->part_count)
        return false;
    if (gain_q16)
        *gain_q16 = active->gain_ramps[part].current;
    if (brightness_q16)
        *brightness_q16 = active->brightness_ramps[part].current;
    return true;
}

BoatMusicSlotInfo boat_music_scheduler_slot_info(const BoatMusicScheduler *scheduler, unsigned slot)
{
    BoatMusicSlotInfo info = { 0 };
    if (!scheduler || slot >= BOAT_MUSIC_SLOTS)
        return info;
    const BoatMusicSlot *s = &scheduler->slots[slot];
    info.state = s->state;
    info.revision = s->revision;
    info.generation = s->generation;
    info.package = s->state == BOAT_MUSIC_SLOT_FREE ? NULL : s->package;
    info.slot_gain_q16 = s->state == BOAT_MUSIC_SLOT_RETIRING ? s->retire_gain_q16
        : s->state == BOAT_MUSIC_SLOT_FREE                    ? 0
                                                              : 65535;
    if (s->state == BOAT_MUSIC_SLOT_RETIRING && s->retire_end_frame > scheduler->current_frame)
        info.retire_remaining_frames = s->retire_end_frame - scheduler->current_frame;
    if (s->package) {
        for (unsigned p = 0; p < s->package->part_count; p++) {
            unsigned poly = s->package->voices[s->package->parts[p].voice].polyphony;
            for (unsigned tr = 0; tr < poly; tr++)
                if (s->voices[p][tr].active)
                    info.active_voices++;
        }
    }
    return info;
}

unsigned boat_music_scheduler_occupied_slots(const BoatMusicScheduler *scheduler)
{
    if (!scheduler)
        return 0;
    unsigned n = 0;
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++)
        if (scheduler->slots[i].state != BOAT_MUSIC_SLOT_FREE)
            n++;
    return n;
}

unsigned boat_music_scheduler_retiring_count(const BoatMusicScheduler *scheduler)
{
    if (!scheduler)
        return 0;
    unsigned n = 0;
    for (unsigned i = 0; i < BOAT_MUSIC_SLOTS; i++)
        if (scheduler->slots[i].state == BOAT_MUSIC_SLOT_RETIRING)
            n++;
    return n;
}

unsigned boat_music_scheduler_undo_depth(const BoatMusicScheduler *scheduler)
{
    return scheduler ? scheduler->history_depth : 0;
}

const BoatPluginDiagnostic *boat_music_scheduler_last_diagnostic(
    const BoatMusicScheduler *scheduler)
{
    return scheduler ? &scheduler->last_diagnostic : NULL;
}

size_t boat_music_scheduler_format_diagnostic(const BoatMusicScheduler *scheduler,
    const BoatPluginDiagnostic *diagnostic, char *out, size_t capacity)
{
    const BoatPluginDiagnostic *d
        = diagnostic ? diagnostic : (scheduler ? &scheduler->last_diagnostic : NULL);
    if (!d || (!out && capacity))
        return 0;
    const char *pkg = active_pkg_name(scheduler);
    const char *file = d->file[0] ? d->file : "main.lua";
    int n = d->field[0] ? snprintf(out, capacity, "%s/%s/%s: %s", pkg, file, d->field, d->message)
                        : snprintf(out, capacity, "%s/%s: %s", pkg, file, d->message);
    return n > 0 ? (size_t)n : 0;
}
