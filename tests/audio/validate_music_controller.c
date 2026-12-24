// Headless virtual-clock validation for WakeMusicController (no window or audio device).
#include "plugins/boat_music_package.h"
#include "plugins/boat_music_scheduler.h"
#include "wake_velocity/wake_velocity_music_controller.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

typedef struct {
    bool available;
    bool initialized;
    bool fail_init;
    bool fail_start;
    bool fail_stage;
    bool fail_undo;
    bool fail_render;
    unsigned init_calls;
    unsigned shutdown_calls;
    unsigned start_calls;
    unsigned stage_calls;
    unsigned undo_calls;
    unsigned render_calls;
    BoatMusicScheduler scheduler;
    uint64_t phase_frame;
} FakeBackend;

static bool fake_has_backend(void *ctx) { return ((const FakeBackend *)ctx)->available; }

static bool fake_init(void *ctx, const char *sdk_library, char *error, size_t error_capacity)
{
    (void)sdk_library;
    FakeBackend *fb = ctx;
    fb->init_calls++;
    if (fb->fail_init) {
        snprintf(error, error_capacity, "injected fake init failure");
        return false;
    }
    if (!boat_music_scheduler_init(&fb->scheduler)) {
        snprintf(error, error_capacity, "scheduler init failed");
        return false;
    }
    fb->initialized = true;
    fb->phase_frame = 0;
    return true;
}

static void fake_shutdown(void *ctx)
{
    FakeBackend *fb = ctx;
    fb->shutdown_calls++;
    if (fb->initialized) {
        boat_music_scheduler_shutdown(&fb->scheduler);
        fb->initialized = false;
    }
}

static bool fake_start(void *ctx, const BoatMusicPackage *package, unsigned owner_generation,
    uint32_t seed, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    FakeBackend *fb = ctx;
    fb->start_calls++;
    if (fb->fail_start) {
        snprintf(error, error_capacity, "injected fake start failure");
        return false;
    }
    bool ok
        = boat_music_scheduler_start(&fb->scheduler, package, owner_generation, seed, diagnostic);
    if (!ok && diagnostic && diagnostic->message[0])
        snprintf(error, error_capacity, "%s", diagnostic->message);
    fb->phase_frame = 0;
    return ok;
}

static bool fake_stage(void *ctx, const BoatMusicPackage *package, BoatPluginDiagnostic *diagnostic,
    char *error, size_t error_capacity)
{
    FakeBackend *fb = ctx;
    fb->stage_calls++;
    if (fb->fail_stage) {
        snprintf(error, error_capacity, "injected fake stage failure");
        return false;
    }
    bool ok = boat_music_scheduler_stage_package(&fb->scheduler, package, diagnostic);
    if (!ok && diagnostic && diagnostic->message[0])
        snprintf(error, error_capacity, "%s", diagnostic->message);
    return ok;
}

static bool fake_commit(void *ctx, BoatPluginDiagnostic *diagnostic)
{
    FakeBackend *fb = ctx;
    return boat_music_scheduler_commit(&fb->scheduler, diagnostic);
}

static bool fake_undo(
    void *ctx, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    FakeBackend *fb = ctx;
    fb->undo_calls++;
    if (fb->fail_undo) {
        snprintf(error, error_capacity, "injected fake undo failure");
        return false;
    }
    bool ok = boat_music_scheduler_undo(&fb->scheduler, diagnostic);
    if (!ok && diagnostic && diagnostic->message[0])
        snprintf(error, error_capacity, "%s", diagnostic->message);
    return ok;
}

static void fake_discard(void *ctx)
{
    boat_music_scheduler_discard(&((FakeBackend *)ctx)->scheduler);
}

static bool fake_request_mood(void *ctx, const char *cue, const char *mood, unsigned owner_revision,
    unsigned owner_generation, BoatPluginDiagnostic *diagnostic)
{
    return boat_music_scheduler_request_mood(
        &((FakeBackend *)ctx)->scheduler, cue, mood, owner_revision, owner_generation, diagnostic);
}

static bool fake_consume_objective(void *ctx, const BoatPluginObjective *objective,
    unsigned owner_revision, BoatPluginDiagnostic *diagnostic)
{
    return boat_music_scheduler_consume_objective(
        &((FakeBackend *)ctx)->scheduler, objective, owner_revision, diagnostic);
}

static bool fake_render(
    void *ctx, float *stereo_out, unsigned frames, char *error, size_t error_capacity)
{
    FakeBackend *fb = ctx;
    fb->render_calls++;
    if (fb->fail_render) {
        snprintf(error, error_capacity, "injected fake render failure");
        return false;
    }
    BoatMusicEvent events[256];
    size_t count = 0;
    BoatPluginDiagnostic diag = { 0 };
    if (!boat_music_scheduler_step(&fb->scheduler, frames, events, 256, &count, &diag)) {
        snprintf(error, error_capacity, "%s", diag.message);
        return false;
    }
    unsigned mood = boat_music_scheduler_active_mood(&fb->scheduler);
    float freq = mood == 0 ? 220.0f : mood == 1 ? 330.0f : 440.0f;
    float amp = 0.004f;
    for (unsigned i = 0; i < frames; ++i) {
        float s = amp * sinf(6.2831853f * freq * (float)(fb->phase_frame + i) / 48000.0f);
        stereo_out[i * 2] = s;
        stereo_out[i * 2 + 1] = s;
    }
    fb->phase_frame += frames;
    return true;
}

static void fake_snapshot(void *ctx, BoatMusicEngineSnapshot *out)
{
    FakeBackend *fb = ctx;
    memset(out, 0, sizeof(*out));
    if (!fb->initialized)
        return;
    out->initialized = true;
    out->active = boat_music_scheduler_is_active(&fb->scheduler);
    out->current_frame = boat_music_scheduler_current_frame(&fb->scheduler);
    out->active_slot = boat_music_scheduler_active_slot(&fb->scheduler);
    out->staged_slot = boat_music_scheduler_staged_slot(&fb->scheduler);
    out->active_revision = boat_music_scheduler_active_revision(&fb->scheduler);
    out->owner_generation = boat_music_scheduler_owner_generation(&fb->scheduler);
    out->active_mood = boat_music_scheduler_active_mood(&fb->scheduler);
    out->song_tick = boat_music_scheduler_song_tick(&fb->scheduler);
    out->has_pending_mood = boat_music_scheduler_has_pending_mood(&fb->scheduler);
    out->has_pending_commit = boat_music_scheduler_has_pending_commit(&fb->scheduler);
    out->occupied_slots = boat_music_scheduler_occupied_slots(&fb->scheduler);
    out->retiring_count = boat_music_scheduler_retiring_count(&fb->scheduler);
    out->undo_depth = boat_music_scheduler_undo_depth(&fb->scheduler);
    snprintf(out->active_mood_id, sizeof(out->active_mood_id), "%s",
        boat_music_scheduler_active_mood_id(&fb->scheduler));
    snprintf(out->pending_mood_id, sizeof(out->pending_mood_id), "%s",
        boat_music_scheduler_pending_mood_id(&fb->scheduler));
    for (unsigned s = 0; s < BOAT_MUSIC_SLOTS; ++s)
        out->slots[s] = boat_music_scheduler_slot_info(&fb->scheduler, s);
}

static WakeMusicBackendOps fake_ops(FakeBackend *fb)
{
    return (WakeMusicBackendOps) {
        .context = fb,
        .has_backend = fake_has_backend,
        .init = fake_init,
        .shutdown = fake_shutdown,
        .start = fake_start,
        .stage_package = fake_stage,
        .commit = fake_commit,
        .undo = fake_undo,
        .discard = fake_discard,
        .request_mood = fake_request_mood,
        .consume_objective = fake_consume_objective,
        .render = fake_render,
        .snapshot = fake_snapshot,
    };
}

static BoatPluginMusic *make_test_music(
    const char *id, const char *cue, unsigned transition_ticks, uint8_t tag)
{
    BoatMusicPackage pkg = { 0 };
    snprintf(pkg.id, sizeof(pkg.id), "%s", id);
    snprintf(pkg.name, sizeof(pkg.name), "%s", id);
    snprintf(pkg.cue, sizeof(pkg.cue), "%s", cue);
    snprintf(pkg.bank_id, sizeof(pkg.bank_id), "instruments");
    pkg.tempo_milli_bpm = 100000;
    pkg.beats_per_bar = 4;
    pkg.ticks_per_quarter = 96;
    pkg.phrase_ticks = 1536;
    pkg.transition_ticks = transition_ticks;
    pkg.default_mood = 0;
    pkg.voice_count = 1;
    pkg.part_count = 1;
    pkg.mood_count = 3;
    pkg.note_count = 6;

    snprintf(pkg.voices[0].id, sizeof(pkg.voices[0].id), "keys");
    pkg.voices[0].wave = BOAT_MUSIC_TRIANGLE;
    pkg.voices[0].attack_ms = 16;
    pkg.voices[0].release_ms = 250;
    pkg.voices[0].polyphony = 4;
    snprintf(pkg.parts[0].id, sizeof(pkg.parts[0].id), "melody");
    pkg.parts[0].voice = 0;

    static const char *const MOOD_NAMES[3] = { "harbour", "open-water", "race" };
    for (unsigned m = 0; m < 3; ++m) {
        snprintf(pkg.moods[m].id, sizeof(pkg.moods[m].id), "%s", MOOD_NAMES[m]);
        pkg.moods[m].controls[0]
            = (BoatMusicControl) { .gain = 45000, .brightness = (uint16_t)(16000 + m * 15000) };
        pkg.moods[m].first_note = m * 2;
        pkg.moods[m].note_count = 2;
        pkg.notes[m * 2] = (BoatMusicNote) {
            .tick = 0, .duration = 192, .part = 0, .note = 60 + m * 2, .velocity = 80
        };
        pkg.notes[m * 2 + 1] = (BoatMusicNote) {
            .tick = 384, .duration = 192, .part = 0, .note = 64 + m * 2, .velocity = 80
        };
    }

    char bank[128];
    snprintf(bank, sizeof(bank), "{\"v\":%u}", (unsigned)tag);
    boat_music_sha256_hex(bank, strlen(bank), pkg.bank_digest);
    BoatPluginDiagnostic diag = { 0 };
    if (!boat_music_package_compute_digest(&pkg, bank, strlen(bank), pkg.digest, &diag))
        return NULL;
    return boat_plugin_music_create(&pkg, bank, strlen(bank));
}

static float pcm_peak(const float *pcm, unsigned frames)
{
    float p = 0.0f;
    for (unsigned i = 0; i < frames * 2; ++i)
        p = fmaxf(p, fabsf(pcm[i]));
    return p;
}

static bool test_selection_and_fallbacks(void)
{
    BoatPluginMusic *m1 = make_test_music("pkg.one", "sail", 384, 1);
    CHECK(m1 != NULL);

    // 1. Off keeps SFX active and never initializes adaptive backend.
    FakeBackend fb = { .available = true };
    WakeMusicBackendOps ops = fake_ops(&fb);
    WakeMusicController ctrl;
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_OFF,
            .audio_device_ready = true,
            .backend = &ops,
        });
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    BoatMusicContext ctx = { .focused = true };
    BoatMusicSelectDecision d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && !d.play_music && d.allow_sfx);
    CHECK(fb.init_calls == 0);
    float pcm[1024];
    for (unsigned i = 0; i < 1024; ++i)
        pcm[i] = 1.0f;
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
    CHECK(pcm_peak(pcm, 512) == 0.0f);
    wake_music_controller_destroy(&ctrl);
    fake_shutdown(&fb);

    // 2. --no-audio disables both music and SFX and touches no backend.
    fb = (FakeBackend) { .available = true };
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .no_audio = true,
            .audio_device_ready = false,
            .backend = &ops,
        });
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && !d.allow_sfx && fb.init_calls == 0);
    wake_music_controller_destroy(&ctrl);

    // 3. Auto without a backend is silent, with engine and water left on.
    fb = (FakeBackend) { .available = false };
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .audio_device_ready = true,
            .backend = &ops,
        });
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && d.allow_sfx && fb.init_calls == 0);
    wake_music_controller_destroy(&ctrl);

    // 4. Auto with failed initial prep (init failure & start failure) is silent, reports each
    // failure once and recovers on next valid owner.
    fb = (FakeBackend) { .available = true, .fail_init = true };
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .audio_device_ready = true,
            .backend = &ops,
        });
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && d.allow_sfx);
    CHECK(ctrl.adaptive_state == BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED && ctrl.load_failures == 1);
    CHECK(ctrl.last_error[0]);
    fb.fail_init = false;
    fb.fail_start = true;
    wake_music_controller_set_session_music(&ctrl, m1, 2, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && d.allow_sfx);
    CHECK(ctrl.adaptive_state == BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED && ctrl.load_failures == 2);
    CHECK(ctrl.last_error[0]);
    fb.fail_start = false;
    wake_music_controller_set_session_music(&ctrl, m1, 3, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music);
    wake_music_controller_destroy(&ctrl);
    fake_shutdown(&fb);

    boat_plugin_music_release(m1);
    return true;
}

static bool test_reload_undo_owner_and_context(void)
{
    BoatPluginMusic *m1 = make_test_music("pkg.music", "sail", 384, 1);
    BoatPluginMusic *m2 = make_test_music("pkg.music", "sail", 384, 2);
    BoatPluginMusic *m3 = make_test_music("pkg.music", "sail", 384, 3);
    BoatPluginMusic *m_room = make_test_music("pkg.room", "room", 384, 4);
    CHECK(m1 && m2 && m3 && m_room);

    FakeBackend fb = { .available = true };
    WakeMusicBackendOps ops = fake_ops(&fb);
    WakeMusicController ctrl;
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .audio_device_ready = true,
            .backend = &ops,
        });
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    BoatMusicContext ctx = {
        .area = BOAT_MUSIC_AREA_HARBOUR, .activity = BOAT_MUSIC_ACTIVITY_IDLE, .focused = true
    };
    BoatMusicSelectDecision d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music);

    // Render initial block and verify audible finite PCM.
    float pcm[1024];
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
    CHECK(pcm_peak(pcm, 512) > 0.01f && pcm_peak(pcm, 512) < 0.95f);

    // Failed reload retains active cue m1.
    fb.fail_stage = true;
    wake_music_controller_set_session_music(&ctrl, m2, 2, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.retain_active_cue);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m1->package.digest));
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
    CHECK(pcm_peak(pcm, 512) > 0.01f);

    // Successful reload stages m2 and switches at next transition boundary (150ms -> < 384 ticks,
    // then advance past 384 ticks at 100 BPM = 115,200 frames).
    fb.fail_stage = false;
    wake_music_controller_set_session_music(&ctrl, m2, 3, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && !d.retain_active_cue);
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m1->package.digest));

    // Advance 120,000 frames (~2.5s) past the 384-tick boundary (~2.4s at 100 BPM) to commit m2.
    for (unsigned step = 0; step < 240; ++step)
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 500));
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m2->package.digest));

    // Immediate Undo before phrase boundary discards uncommitted staged m3 cleanly.
    wake_music_controller_set_session_music(&ctrl, m3, 4, false);
    CHECK(ctrl.has_staged_music);
    wake_music_controller_set_session_music(&ctrl, m2, 5, true);
    CHECK(!ctrl.has_staged_music);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m2->package.digest));

    // Committed Undo switches back from m2 to m1 at next phrase boundary.
    wake_music_controller_set_session_music(&ctrl, m1, 6, true);
    CHECK(ctrl.has_staged_music && ctrl.staged_is_undo);
    for (unsigned step = 0; step < 240; ++step)
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 500));
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m1->package.digest));

    // Pause and focus freeze context dwell and mute/pause audio output.
    BoatMusicContext fast = { .speed_mps = 7.2f,
        .speed_norm = 0.60f,
        .area = BOAT_MUSIC_AREA_OPEN_WATER,
        .activity = BOAT_MUSIC_ACTIVITY_CRUISING,
        .intensity = 0.55f,
        .focused = true };
    d = wake_music_controller_update(&ctrl, &fast, 0.50);
    BoatMusicEngineSnapshot snap = { 0 };
    wake_music_controller_snapshot(&ctrl, &snap);
    CHECK(!snap.has_pending_mood && !strcmp(snap.active_mood_id, "harbour"));

    fast.paused = true;
    d = wake_music_controller_update(&ctrl, &fast, 1.00);
    CHECK(!d.play_music && d.pause_music);
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512) && pcm_peak(pcm, 512) == 0.0f);

    fast.paused = false;
    fast.focused = false;
    d = wake_music_controller_update(&ctrl, &fast, 1.00);
    CHECK(!d.play_music && d.pause_music && d.mute_music);
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512) && pcm_peak(pcm, 512) == 0.0f);

    // Unpause & regain focus, finish remaining 0.30s dwell -> queues open-water, commits at
    // boundary.
    fast.focused = true;
    d = wake_music_controller_update(&ctrl, &fast, 0.30);
    CHECK(d.play_music);
    CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
    wake_music_controller_snapshot(&ctrl, &snap);
    CHECK(snap.has_pending_mood && !strcmp(snap.pending_mood_id, "open-water"));
    for (unsigned step = 0; step < 240; ++step)
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 500));
    wake_music_controller_snapshot(&ctrl, &snap);
    CHECK(!snap.has_pending_mood && !strcmp(snap.active_mood_id, "open-water"));

    // Race context transitions from open-water -> race after dwell and commits at grid.
    BoatMusicContext racing = { .speed_mps = 10.5f,
        .speed_norm = 0.875f,
        .area = BOAT_MUSIC_AREA_RACE,
        .activity = BOAT_MUSIC_ACTIVITY_RACING,
        .intensity = 0.85f,
        .focused = true };
    d = wake_music_controller_update(&ctrl, &racing, 0.80);
    CHECK(d.play_music);
    for (unsigned step = 0; step < 240; ++step)
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 500));
    wake_music_controller_snapshot(&ctrl, &snap);
    CHECK(!snap.has_pending_mood && !strcmp(snap.active_mood_id, "race"));

    // Room music hook overrides session music and falls back cleanly when removed.
    wake_music_controller_set_room_music(&ctrl, m_room);
    for (unsigned step = 0; step < 240; ++step)
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 500));
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m_room->package.digest));

    // Removing both room and session music without a default stops the engine.
    wake_music_controller_set_room_music(&ctrl, NULL);
    wake_music_controller_set_session_music(&ctrl, NULL, 7, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && !ctrl.has_active_cue);

    wake_music_controller_destroy(&ctrl);
    fake_shutdown(&fb);
    boat_plugin_music_release(m_room);
    boat_plugin_music_release(m3);
    boat_plugin_music_release(m2);
    boat_plugin_music_release(m1);
    return true;
}

static bool test_room_music_behavior(void)
{
    BoatPluginMusic *m_room = make_test_music("proteus.room-cue", "room-sail", 384, 21);
    CHECK(m_room != NULL);

    // 1. Late joiner starts a fresh local phrase at frame/tick 0 independent of earlier peer.
    FakeBackend fb_early = { .available = true };
    FakeBackend fb_late = { .available = true };
    WakeMusicBackendOps ops_early = fake_ops(&fb_early);
    WakeMusicBackendOps ops_late = fake_ops(&fb_late);
    WakeMusicController early, late;
    wake_music_controller_init(&early,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .audio_device_ready = true,
            .backend = &ops_early,
        });
    wake_music_controller_set_room_music(&early, m_room);
    BoatMusicContext ctx = { .area = BOAT_MUSIC_AREA_HARBOUR, .focused = true };
    BoatMusicSelectDecision d = wake_music_controller_update(&early, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music);
    float pcm[1024];
    for (unsigned step = 0; step < 120; ++step)
        CHECK(wake_music_controller_render_pcm(&early, pcm, 500));
    BoatMusicEngineSnapshot snap_early = { 0 };
    wake_music_controller_snapshot(&early, &snap_early);
    CHECK(snap_early.current_frame == 60000 && snap_early.song_tick > 0);

    wake_music_controller_init(&late,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .audio_device_ready = true,
            .backend = &ops_late,
        });
    wake_music_controller_set_room_music(&late, m_room);
    d = wake_music_controller_update(&late, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music);
    BoatMusicEngineSnapshot snap_late = { 0 };
    wake_music_controller_snapshot(&late, &snap_late);
    CHECK(snap_late.current_frame == 0 && snap_late.song_tick == 0);
    CHECK(wake_music_controller_render_pcm(&late, pcm, 512) && pcm_peak(pcm, 512) > 0.01f);

    // 2. Off overrides room music; Auto restores it cleanly.
    wake_music_controller_set_choice(&late, BOAT_MUSIC_OFF);
    d = wake_music_controller_update(&late, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && !d.play_music && d.allow_sfx);

    wake_music_controller_set_choice(&late, BOAT_MUSIC_AUTO);
    d = wake_music_controller_update(&late, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music);
    CHECK(late.active_music && !strcmp(late.active_music->package.digest, m_room->package.digest));

    // 3. Missing/mismatched room music passes NULL: silence without a default cue.
    wake_music_controller_set_room_music(&late, NULL);
    d = wake_music_controller_update(&late, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && !late.has_active_cue);

    wake_music_controller_destroy(&late);
    wake_music_controller_destroy(&early);
    fake_shutdown(&fb_late);
    fake_shutdown(&fb_early);
    boat_plugin_music_release(m_room);
    return true;
}

static bool plays(const WakeMusicController *ctrl, const BoatPluginMusic *music)
{
    return ctrl->has_active_cue && ctrl->active_music
        && !strcmp(ctrl->active_music->package.digest, music->package.digest);
}

// A fixed track plays instead of every other cue, whatever order they arrive and leave in.
static bool test_fixed_track(void)
{
    BoatPluginMusic *track = make_test_music("proteus.fixed", "fixed", 384, 31);
    BoatPluginMusic *session = make_test_music("proteus.session", "session", 384, 32);
    BoatPluginMusic *room = make_test_music("proteus.room", "room", 384, 33);
    CHECK(track && session && room);
    FakeBackend fake = { .available = true };
    WakeMusicBackendOps ops = fake_ops(&fake);
    WakeMusicController ctrl;
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_ACID_WAKE,
            .audio_device_ready = true,
            .backend = &ops,
        });
    BoatMusicContext ctx = { .area = BOAT_MUSIC_AREA_HARBOUR, .focused = true };
    wake_music_controller_set_session_music(&ctrl, session, 1, false);
    CHECK(!ctrl.has_active_cue); // Nothing else starts while the track is still loading.
    wake_music_controller_set_default_music(&ctrl, track);
    CHECK(wake_music_controller_update(&ctrl, &ctx, 0.016).play_music && plays(&ctrl, track));

    wake_music_controller_set_room_music(&ctrl, room);
    wake_music_controller_set_session_music(&ctrl, room, 2, false);
    CHECK(plays(&ctrl, track) && !ctrl.has_staged_music);
    wake_music_controller_set_room_music(&ctrl, NULL);
    wake_music_controller_set_session_music(&ctrl, NULL, 3, false);
    CHECK(plays(&ctrl, track) && !ctrl.has_staged_music);
    CHECK(wake_music_controller_update(&ctrl, &ctx, 0.016).play_music);

    wake_music_controller_set_choice(&ctrl, BOAT_MUSIC_OFF);
    CHECK(!wake_music_controller_update(&ctrl, &ctx, 0.016).play_music);
    wake_music_controller_destroy(&ctrl);
    fake_shutdown(&fake);
    boat_plugin_music_release(room);
    boat_plugin_music_release(session);
    boat_plugin_music_release(track);
    return true;
}

// Render past the next 384-tick boundary and let the controller see what the engine committed.
static bool cross_boundary(WakeMusicController *ctrl, const BoatMusicContext *context)
{
    float pcm[1000];
    for (unsigned step = 0; step < 240; ++step)
        if (!wake_music_controller_render_pcm(ctrl, pcm, 500))
            return false;
    BoatMusicSelectDecision d = wake_music_controller_update(ctrl, context, 0.016);
    return d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music;
}

static bool test_default_music(void)
{
    BoatPluginMusic *standard = make_test_music("pkg.default", "home", 384, 30);
    BoatPluginMusic *m1 = make_test_music("pkg.music", "sail", 384, 31);
    BoatPluginMusic *m2 = make_test_music("pkg.music", "sail", 384, 32);
    BoatPluginMusic *room = make_test_music("pkg.room", "room", 384, 33);
    CHECK(standard && m1 && m2 && room);
    FakeBackend fb = { .available = true };
    WakeMusicBackendOps ops = fake_ops(&fb);
    const WakeMusicControllerConfig config
        = { .user_choice = BOAT_MUSIC_AUTO, .audio_device_ready = true, .backend = &ops };
    BoatMusicContext ctx = { .area = BOAT_MUSIC_AREA_HARBOUR, .focused = true };
    WakeMusicController ctrl;

    // 1. Alone it plays at once; a session's cue takes over at a boundary, and a room's over that.
    wake_music_controller_init(&ctrl, &config);
    wake_music_controller_set_default_music(&ctrl, standard);
    BoatMusicSelectDecision d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music && plays(&ctrl, standard));
    CHECK(ctrl.active_owner == WAKE_MUSIC_OWNER_DEFAULT);
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, m1));
    wake_music_controller_set_room_music(&ctrl, room);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, room));
    CHECK(ctrl.active_owner == WAKE_MUSIC_OWNER_ROOM);

    // 2. Each one returns to the next as it goes away, without restarting the engine.
    wake_music_controller_set_room_music(&ctrl, NULL);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, m1));
    wake_music_controller_set_session_music(&ctrl, NULL, 2, false);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, standard));
    CHECK(ctrl.active_owner == WAKE_MUSIC_OWNER_DEFAULT && fb.init_calls == 1);

    // 3. Undo to a revision with music, and on to one without: each time the right cue, although
    // the engine's own previous revision is another owner's.
    wake_music_controller_set_session_music(&ctrl, m2, 3, false);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, m2));
    wake_music_controller_set_session_music(&ctrl, m1, 4, true);
    CHECK(!ctrl.staged_is_undo && cross_boundary(&ctrl, &ctx) && plays(&ctrl, m1));
    wake_music_controller_set_session_music(&ctrl, NULL, 5, true);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, standard));

    // 4. A cue that comes and goes before the boundary leaves the default untouched.
    wake_music_controller_set_room_music(&ctrl, room);
    CHECK(ctrl.has_staged_music);
    wake_music_controller_set_room_music(&ctrl, NULL);
    CHECK(!ctrl.has_staged_music && ctrl.active_owner == WAKE_MUSIC_OWNER_DEFAULT);
    CHECK(cross_boundary(&ctrl, &ctx) && plays(&ctrl, standard));

    // 5. A cue that cannot be staged leaves the default playing.
    fb.fail_stage = true;
    wake_music_controller_set_session_music(&ctrl, m1, 6, false);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.retain_active_cue && d.play_music && plays(&ctrl, standard));
    CHECK(ctrl.load_failures == 1);
    fb.fail_stage = false;
    wake_music_controller_destroy(&ctrl);

    // 6. Set last, as a session does, it does not delay the session's cue.
    wake_music_controller_init(&ctrl, &config);
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    wake_music_controller_set_default_music(&ctrl, standard);
    CHECK(plays(&ctrl, m1) && !ctrl.has_staged_music);
    wake_music_controller_destroy(&ctrl);

    // 7. A session cue that cannot start: the default plays instead.
    wake_music_controller_init(&ctrl, &config);
    fb.fail_start = true;
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    CHECK(!ctrl.has_active_cue && ctrl.load_failures == 1);
    fb.fail_start = false;
    wake_music_controller_set_default_music(&ctrl, standard);
    CHECK(plays(&ctrl, standard) && ctrl.load_failures == 1);
    wake_music_controller_destroy(&ctrl);

    // 8. Without SunVox there is one report and silence, not a second try.
    wake_music_controller_init(&ctrl, &config);
    fb.fail_init = true;
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    wake_music_controller_set_default_music(&ctrl, standard);
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && d.allow_sfx && ctrl.load_failures == 1);
    wake_music_controller_destroy(&ctrl);

    fake_shutdown(&fb);
    boat_plugin_music_release(room);
    boat_plugin_music_release(m2);
    boat_plugin_music_release(m1);
    boat_plugin_music_release(standard);
    return true;
}

#ifdef PROTEUS_TEST_SUNVOX_LIBRARY
// The bundled default is audible, unclipped and about as loud as the XM track it replaced, which
// measured 0.0215 RMS over its 32 bars before the game's mix gain (RE4.3a).
static bool test_default_package_level(void)
{
    BoatMusicPackage *package = calloc(1, sizeof(*package));
    BoatPluginDiagnostic diag = { 0 };
    CHECK(package
        && boat_music_package_read("plugins/music-audition", package, &diag) == BOAT_PLUGIN_OK);
    BoatPluginMusic *music = boat_plugin_music_create(package, "bank", 4);
    free(package);
    CHECK(music);
    for (unsigned open_water = 0; open_water < 2; ++open_water) {
        WakeMusicController ctrl;
        wake_music_controller_init(&ctrl,
            &(WakeMusicControllerConfig) {
                .user_choice = BOAT_MUSIC_AUTO,
                .audio_device_ready = true,
                .sdk_library = PROTEUS_TEST_SUNVOX_LIBRARY,
            });
        wake_music_controller_set_default_music(&ctrl, music);
        BoatMusicContext ctx
            = { .area = open_water ? BOAT_MUSIC_AREA_OPEN_WATER : BOAT_MUSIC_AREA_HARBOUR,
                  .activity = open_water ? BOAT_MUSIC_ACTIVITY_CRUISING : BOAT_MUSIC_ACTIVITY_IDLE,
                  .focused = true };
        for (unsigned i = 0; i < 2; ++i) // Past the mood's dwell.
            CHECK(wake_music_controller_update(&ctrl, &ctx, 1.0).play_music);
        // The mood changes within two bars; then one 16-bar chord cycle.
        float pcm[1024];
        for (unsigned i = 0; i < 560; ++i)
            CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
        double energy = 0;
        float peak = 0;
        enum { BLOCKS = 4286 };
        for (unsigned i = 0; i < BLOCKS; ++i) {
            CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
            peak = fmaxf(peak, pcm_peak(pcm, 512));
            for (unsigned k = 0; k < 1024; ++k)
                energy += (double)pcm[k] * pcm[k];
        }
        double rms = sqrt(energy / (BLOCKS * 1024.0));
        CHECK(isfinite(rms) && fabs(20 * log10(rms / 0.0215)) < 3 && peak < 0.72f);
        BoatMusicEngineSnapshot snap;
        wake_music_controller_snapshot(&ctrl, &snap);
        CHECK(!strcmp(snap.active_mood_id, open_water ? "open-water" : "harbour"));
        wake_music_controller_destroy(&ctrl);
    }
    boat_plugin_music_release(music);
    return true;
}

static bool test_live_sunvox_controller(void)
{
    BoatPluginMusic *m1 = make_test_music("pkg.sv1", "sail", 384, 10);
    BoatPluginMusic *m2 = make_test_music("pkg.sv2", "sail", 384, 11);
    CHECK(m1 && m2);

    WakeMusicController ctrl;
    wake_music_controller_init(&ctrl,
        &(WakeMusicControllerConfig) {
            .user_choice = BOAT_MUSIC_AUTO,
            .audio_device_ready = true,
            .sdk_library = PROTEUS_TEST_SUNVOX_LIBRARY,
            .seed = 42u,
        });
    wake_music_controller_set_session_music(&ctrl, m1, 1, false);
    BoatMusicContext ctx = { .area = BOAT_MUSIC_AREA_HARBOUR, .focused = true };
    BoatMusicSelectDecision d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE && d.play_music);

    float pcm[1024];
    float peak = 0.0f;
    for (unsigned i = 0; i < 60; ++i) {
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 512));
        peak = fmaxf(peak, pcm_peak(pcm, 512));
    }
    CHECK(peak > 0.01f && peak < 0.95f);

    wake_music_controller_set_session_music(&ctrl, m2, 2, false);
    for (unsigned i = 0; i < 240; ++i)
        CHECK(wake_music_controller_render_pcm(&ctrl, pcm, 500));
    d = wake_music_controller_update(&ctrl, &ctx, 0.016);
    CHECK(ctrl.active_music && !strcmp(ctrl.active_music->package.digest, m2->package.digest));

    wake_music_controller_destroy(&ctrl);
    boat_plugin_music_release(m2);
    boat_plugin_music_release(m1);
    return true;
}
#endif

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--default-level")) {
#ifdef PROTEUS_TEST_SUNVOX_LIBRARY
        return test_default_package_level() ? 0 : 1;
#else
        return 1;
#endif
    }
    if (!test_selection_and_fallbacks() || !test_reload_undo_owner_and_context()
        || !test_room_music_behavior() || !test_default_music() || !test_fixed_track())
        return 1;
#ifdef PROTEUS_TEST_SUNVOX_LIBRARY
    if (!test_live_sunvox_controller())
        return 1;
#endif
    printf("music controller: %u checks passed\n", checks);
    return 0;
}
