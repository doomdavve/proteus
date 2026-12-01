// Opt-in native SunVox AM2 PCM verification: virtual 48 kHz frames only, no devices or sleeps.
#include "music/boat_music_engine.h"
#include "plugins/boat_music_package.h"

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

static const char BANK_PRIMARY[]
    = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\",\"wave\":"
      "\"triangle\",\"attack_ms\":16,\"release_ms\":500,\"polyphony\":4}]}";
static const char BANK_PRIMARY_DIGEST[]
    = "5ec10e6209f23395de830a6336d9f8c47e80f207f709747e43221d21ff1f27d8";

static const char BANK_LONG_REL[]
    = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\",\"wave\":"
      "\"sine\",\"attack_ms\":16,\"release_ms\":1500,\"polyphony\":4}]}";
static const char BANK_LONG_REL_DIGEST[]
    = "257592086ceb0b97209ce4b7233d6bcba16bb9c574b108d2ed73021261e85822";

static const char BANK_ALT[]
    = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\",\"wave\":"
      "\"saw\",\"attack_ms\":16,\"release_ms\":250,\"polyphony\":4}]}";
static const char BANK_ALT_DIGEST[]
    = "139a98f2e255736f17d9f7d7057e6189ad957ecebe58a6a03be4fa8b6cf94c4e";

static void make_manifest(char *out, size_t cap, const char *bank, const char *digest)
{
    snprintf(out, cap,
        "{\"id\":\"example.am2render\",\"name\":\"AM2 Render Test\",\"api\":1,\"kind\":\"free\","
        "\"entry\":\"main.lua\",\"location\":\"outer\","
        "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1,"
        "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","
        "\"format\":\"proteus.synth-bank.v1\",\"bytes\":%zu,\"sha256\":\"%s\"}]}",
        strlen(bank), digest);
}

static bool decode_source(const char *source, const char *bank, const char *digest,
    BoatMusicPackage *out, BoatPluginDiagnostic *diag)
{
    char manifest[4096];
    make_manifest(manifest, sizeof(manifest), bank, digest);
    BoatPluginBundle bundle = { .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = source,
        .source_size = strlen(source) };
    return boat_music_package_decode(&bundle, bank, strlen(bank), out, diag) == BOAT_PLUGIN_OK;
}

static uint64_t frame_at_tick(const BoatMusicPackage *p, uint64_t tick)
{
    uint64_t den = (uint64_t)p->tempo_milli_bpm * p->ticks_per_quarter;
    return (tick * (uint64_t)BOAT_MUSIC_SAMPLE_RATE * 60000ULL + den / 2) / den;
}

static double window_rms(const float *pcm, size_t start_frame, size_t end_frame)
{
    if (end_frame <= start_frame)
        return 0.0;
    double sq = 0.0;
    for (size_t f = start_frame; f < end_frame; ++f) {
        double l = pcm[f * 2];
        double r = pcm[f * 2 + 1];
        sq += l * l + r * r;
    }
    return sqrt(sq / ((double)(end_frame - start_frame) * 2.0));
}

static float window_peak(const float *pcm, size_t start_frame, size_t end_frame)
{
    float peak = 0.0f;
    for (size_t i = start_frame * 2; i < end_frame * 2; ++i)
        peak = fmaxf(peak, fabsf(pcm[i]));
    return peak;
}

static float window_max_step(const float *pcm, size_t start_frame, size_t end_frame)
{
    if (end_frame <= start_frame + 1)
        return 0.0f;
    float max_step = 0.0f;
    for (size_t f = start_frame + 1; f < end_frame; ++f) {
        float dl = fabsf(pcm[f * 2] - pcm[(f - 1) * 2]);
        float dr = fabsf(pcm[f * 2 + 1] - pcm[(f - 1) * 2 + 1]);
        max_step = fmaxf(max_step, fmaxf(dl, dr));
    }
    return max_step;
}

static bool verify_pcm_sane(const float *pcm, size_t frames)
{
    float peak = 0.0f;
    for (size_t i = 0; i < frames * 2; ++i) {
        CHECK(isfinite(pcm[i]));
        peak = fmaxf(peak, fabsf(pcm[i]));
    }
    CHECK(peak < 1.0f);
    return true;
}

static bool render_range(BoatMusicEngine *engine, float *pcm, uint64_t start, uint64_t end)
{
    char error[256] = { 0 };
    CHECK(end >= start);
    CHECK(boat_music_engine_render(
        engine, pcm + start * 2, (unsigned)(end - start), error, sizeof(error)));
    return true;
}

static const char *SWITCH_TEST_LUA
    = "return { free={version=1}, music={version=1,cue='sail',bank='instruments',"
      "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
      "transition_ticks=768,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
      "{id='harbour',controls={{part='lead',gain=0.35,brightness=0.25}},"
      "notes={{tick=0,duration=96,part='lead',note=55,velocity=85},"
      "{tick=96,duration=960,part='lead',note=60,velocity=90},"
      "{tick=1152,duration=192,part='lead',note=62,velocity=85}}},"
      "{id='open-water',controls={{part='lead',gain=0.85,brightness=0.9}},"
      "notes={{tick=0,duration=96,part='lead',note=67,velocity=95},"
      "{tick=96,duration=192,part='lead',note=76,velocity=95},"
      "{tick=768,duration=288,part='lead',note=72,velocity=100},"
      "{tick=1152,duration=192,part='lead',note=74,velocity=95}}}}}}";

// Test 1: Mid-note request & reversal BEFORE transition grid join (768 ticks).
static bool test_reversal_before_grid_join(const char *sdk_library)
{
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(SWITCH_TEST_LUA, BANK_PRIMARY, BANK_PRIMARY_DIGEST, &pkg, &diag));

    uint64_t total_frames = frame_at_tick(&pkg, 1536);
    float *baseline = calloc((size_t)total_frames * 2, sizeof(float));
    float *reversed = calloc((size_t)total_frames * 2, sizeof(float));
    CHECK(baseline && reversed);

    char error[256] = { 0 };
    BoatMusicEngine engine;
    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg, 1, 42u, &diag, error, sizeof(error)));
    CHECK(render_range(&engine, baseline, 0, total_frames));
    BoatMusicEngineStats base_stats = { 0 };
    CHECK(boat_music_engine_stats(&engine, &base_stats));
    CHECK(base_stats.mood_switches == 0 && base_stats.non_finite == 0);
    boat_music_engine_shutdown(&engine);

    // Run 2: request mood change mid-note (tick 384), then reverse before tick 768 (tick 576).
    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg, 1, 42u, &diag, error, sizeof(error)));
    uint64_t f384 = frame_at_tick(&pkg, 384);
    uint64_t f576 = frame_at_tick(&pkg, 576);
    uint64_t f768 = frame_at_tick(&pkg, 768);
    uint64_t f1056 = frame_at_tick(&pkg, 1056);

    CHECK(render_range(&engine, reversed, 0, f384));
    CHECK(boat_music_engine_request_mood(&engine, "sail", "open-water", 1, 1, &diag));
    CHECK(render_range(&engine, reversed, f384, f576));
    BoatMusicEngineSnapshot snap = { 0 };
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.has_pending_mood && !strcmp(snap.pending_mood_id, "open-water"));
    CHECK(!strcmp(snap.active_mood_id, "harbour"));

    CHECK(boat_music_engine_request_mood(&engine, "sail", "harbour", 1, 1, &diag));
    CHECK(render_range(&engine, reversed, f576, total_frames));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(!snap.has_pending_mood && !strcmp(snap.active_mood_id, "harbour"));
    CHECK(snap.stats.mood_switches == 0 && snap.stats.max_queued_frames > 0);
    CHECK(snap.stats.non_finite == 0 && snap.stats.peak > 0.0 && snap.stats.peak < 1.0);
    CHECK(verify_pcm_sane(reversed, (size_t)total_frames));
    CHECK(window_rms(reversed, (size_t)f768, (size_t)f1056) > 0.001);
    CHECK(memcmp(baseline, reversed, (size_t)total_frames * 2 * sizeof(float)) == 0);

    printf("test1 reversal_before_join: frames=%llu peak=%.6f queued_max=%llu\n",
        (unsigned long long)total_frames, snap.stats.peak,
        (unsigned long long)snap.stats.max_queued_frames);

    boat_music_engine_shutdown(&engine);
    free(baseline);
    free(reversed);
    return true;
}

// Test 2: Mid-note switch & reversal AFTER transition grid join (768 ticks).
static bool test_switch_and_reversal_after_grid_join(const char *sdk_library)
{
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(SWITCH_TEST_LUA, BANK_PRIMARY, BANK_PRIMARY_DIGEST, &pkg, &diag));

    uint64_t f384 = frame_at_tick(&pkg, 384);
    uint64_t f768 = frame_at_tick(&pkg, 768);
    uint64_t f1056 = frame_at_tick(&pkg, 1056);
    uint64_t f1152 = frame_at_tick(&pkg, 1152);
    uint64_t f1536 = frame_at_tick(&pkg, 1536);
    uint64_t f1920 = frame_at_tick(&pkg, 1536 + 384);
    uint64_t total_frames = frame_at_tick(&pkg, 1536 + 768);

    float *baseline = calloc((size_t)total_frames * 2, sizeof(float));
    float *switched = calloc((size_t)total_frames * 2, sizeof(float));
    CHECK(baseline && switched);

    char error[256] = { 0 };
    BoatMusicEngine engine;
    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg, 1, 99u, &diag, error, sizeof(error)));
    CHECK(render_range(&engine, baseline, 0, total_frames));
    boat_music_engine_shutdown(&engine);

    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg, 1, 99u, &diag, error, sizeof(error)));
    CHECK(render_range(&engine, switched, 0, f384));
    CHECK(boat_music_engine_request_mood(&engine, "sail", "open-water", 1, 1, &diag));
    CHECK(render_range(&engine, switched, f384, f1152));

    BoatMusicEngineSnapshot snap = { 0 };
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(!strcmp(snap.active_mood_id, "open-water"));
    CHECK(snap.song_tick == 1152);
    CHECK(snap.stats.mood_switches == 1);
    CHECK(snap.stats.last_transition_frames == f768 - f384);

    // Pre-join PCM is byte-identical to baseline; post-join diverges with smooth ramp & higher RMS.
    CHECK(memcmp(baseline, switched, (size_t)f768 * 2 * sizeof(float)) == 0);
    CHECK(
        memcmp(baseline + f768 * 2, switched + f768 * 2, (size_t)(f1056 - f768) * 2 * sizeof(float))
        != 0);
    double rms_base_post = window_rms(baseline, (size_t)(f768 + 2400), (size_t)f1056);
    double rms_open_post = window_rms(switched, (size_t)(f768 + 2400), (size_t)f1056);
    CHECK(rms_open_post > rms_base_post * 1.5);
    CHECK(window_max_step(switched, (size_t)(f768 - 256), (size_t)(f768 + 2400 + 256)) < 0.15f);

    // Reverse back to harbour after the join, crossing boundary 1536 (phrase wrap).
    CHECK(boat_music_engine_request_mood(&engine, "sail", "harbour", 1, 1, &diag));
    CHECK(render_range(&engine, switched, f1152, total_frames));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(!strcmp(snap.active_mood_id, "harbour"));
    CHECK(snap.stats.mood_switches == 2);
    CHECK(snap.stats.non_finite == 0 && snap.stats.peak > 0.0 && snap.stats.peak < 1.0);
    CHECK(verify_pcm_sane(switched, (size_t)total_frames));
    CHECK(window_max_step(switched, (size_t)(f1536 - 256), (size_t)(f1536 + 2400 + 256)) < 0.15f);

    double rms_returned = window_rms(switched, (size_t)(f1536 + 2400), (size_t)f1920);
    CHECK(rms_returned > 0.001 && rms_returned < rms_open_post);

    printf("test2 switch_after_join: rms_base=%.6f rms_open=%.6f rms_returned=%.6f switches=%u\n",
        rms_base_post, rms_open_post, rms_returned, snap.stats.mood_switches);

    boat_music_engine_shutdown(&engine);
    free(baseline);
    free(switched);
    return true;
}

// Test 3: Fixed-seed determinism across two independent runs + real audition fixture render.
static bool test_fixed_seed_determinism(const char *sdk_library, const char *audition_dir)
{
    const char *src2
        = "return { free={version=1}, music={version=1,cue='sail',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=768,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=0.5,brightness=0.5}},"
          "notes={{tick=0,duration=192,part='lead',note=64,velocity=85},"
          "{tick=384,duration=192,part='lead',note=67,velocity=85}}},"
          "{id='open-water',controls={{part='lead',gain=0.8,brightness=0.8}},"
          "notes={{tick=0,duration=192,part='lead',note=71,velocity=90}}}}}}";
    BoatMusicPackage pkg1, pkg2;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(SWITCH_TEST_LUA, BANK_PRIMARY, BANK_PRIMARY_DIGEST, &pkg1, &diag));
    CHECK(decode_source(src2, BANK_ALT, BANK_ALT_DIGEST, &pkg2, &diag));

    const uint64_t total_frames = frame_at_tick(&pkg1, 2304) + BOAT_MUSIC_RETIRE_FRAMES + 4800ULL;
    float *pcm_a = calloc((size_t)total_frames * 2, sizeof(float));
    float *pcm_b = calloc((size_t)total_frames * 2, sizeof(float));
    CHECK(pcm_a && pcm_b);
    BoatMusicEngineStats stats_a = { 0 }, stats_b = { 0 };

    for (int run = 0; run < 2; ++run) {
        float *dst = run == 0 ? pcm_a : pcm_b;
        char error[256] = { 0 };
        BoatMusicEngine engine;
        CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
        CHECK(boat_music_engine_start(&engine, &pkg1, 7, 0xCAFEBABEu, &diag, error, sizeof(error)));

        CHECK(render_range(&engine, dst, 0, 20000));
        CHECK(boat_music_engine_request_mood(&engine, "sail", "open-water", 1, 7, &diag));
        CHECK(render_range(&engine, dst, 20000, 100000));
        CHECK(boat_music_engine_set_part_control(&engine, 0, 42000u, 38000u, &diag));
        CHECK(render_range(&engine, dst, 100000, 280000));
        CHECK(boat_music_engine_request_mood(&engine, "sail", "harbour", 1, 7, &diag));
        CHECK(render_range(&engine, dst, 280000, 470000));
        CHECK(boat_music_engine_stage_package(&engine, &pkg2, &diag, error, sizeof(error)));
        CHECK(boat_music_engine_commit(&engine, &diag));
        CHECK(render_range(&engine, dst, 470000, total_frames));

        if (run == 0)
            CHECK(boat_music_engine_stats(&engine, &stats_a));
        else
            CHECK(boat_music_engine_stats(&engine, &stats_b));
        boat_music_engine_shutdown(&engine);
    }

    CHECK(memcmp(pcm_a, pcm_b, (size_t)total_frames * 2 * sizeof(float)) == 0);
    CHECK(stats_a.mood_switches == 2 && stats_a.retire_completions == 1);
    CHECK(memcmp(&stats_a, &stats_b, sizeof(stats_a)) == 0);
    CHECK(verify_pcm_sane(pcm_a, (size_t)total_frames));
    free(pcm_a);
    free(pcm_b);

    // Also render the shipped Sampler-based audition package across a live mood switch & return.
    if (audition_dir) {
        BoatMusicPackage *shipped = calloc(1, sizeof(*shipped));
        CHECK(shipped);
        CHECK(boat_music_package_read(audition_dir, shipped, &diag) == BOAT_PLUGIN_OK);
        uint64_t ship_frames = frame_at_tick(shipped, 1600);
        float *ship_pcm = calloc((size_t)ship_frames * 2, sizeof(float));
        CHECK(ship_pcm);
        char error[256] = { 0 };
        BoatMusicEngine engine;
        CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
        CHECK(boat_music_engine_start(&engine, shipped, 1, 13u, &diag, error, sizeof(error)));
        uint64_t s200 = frame_at_tick(shipped, 200);
        uint64_t s900 = frame_at_tick(shipped, 900);
        CHECK(render_range(&engine, ship_pcm, 0, s200));
        CHECK(boat_music_engine_request_mood(
            &engine, shipped->cue, shipped->moods[1].id, 1, 1, &diag));
        CHECK(render_range(&engine, ship_pcm, s200, s900));
        CHECK(boat_music_engine_request_mood(
            &engine, shipped->cue, shipped->moods[0].id, 1, 1, &diag));
        CHECK(render_range(&engine, ship_pcm, s900, ship_frames));
        BoatMusicEngineStats ship_stats = { 0 };
        CHECK(boat_music_engine_stats(&engine, &ship_stats));
        CHECK(ship_stats.mood_switches == 2 && ship_stats.non_finite == 0);
        CHECK(ship_stats.peak > 0.001 && ship_stats.peak < 1.0
            && ship_stats.max_concurrent_slots == 1);
        CHECK(verify_pcm_sane(ship_pcm, (size_t)ship_frames));
        printf("test3 determinism+shipped: det_frames=%llu peak=%.6f shipped_peak=%.6f\n",
            (unsigned long long)total_frames, stats_a.peak, ship_stats.peak);
        boat_music_engine_shutdown(&engine);
        free(ship_pcm);
        free(shipped);
    }
    return true;
}

// Test 4: 3-slot reload, Undo, retiring tail drain, and failed staging retention.
static bool test_reload_undo_retire_and_failed_staging(const char *sdk_library)
{
    const char *src1
        = "return { free={version=1}, music={version=1,cue='boat',bank='instruments',"
          "tempo_milli_bpm=200000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=0.6,brightness=0.5}},"
          "notes={{tick=0,duration=384,part='lead',note=60,velocity=95}}},"
          "{id='open-water',controls={{part='lead',gain=0.7,brightness=0.6}},"
          "notes={{tick=0,duration=192,part='lead',note=64,velocity=90}}}}}}";
    const char *src_silent
        = "return { free={version=1}, music={version=1,cue='boat',bank='instruments',"
          "tempo_milli_bpm=200000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=0.0,brightness=0.5}},"
          "notes={{tick=0,duration=192,part='lead',note=67,velocity=90}}},"
          "{id='open-water',controls={{part='lead',gain=0.7,brightness=0.8}},"
          "notes={{tick=0,duration=192,part='lead',note=71,velocity=90}}}}}}";
    const char *src2
        = "return { free={version=1}, music={version=1,cue='boat',bank='instruments',"
          "tempo_milli_bpm=200000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=0.7,brightness=0.7}},"
          "notes={{tick=0,duration=192,part='lead',note=69,velocity=95}}},"
          "{id='open-water',controls={{part='lead',gain=0.8,brightness=0.8}},"
          "notes={{tick=0,duration=192,part='lead',note=72,velocity=95}}}}}}";

    BoatMusicPackage pkg1, pkg_silent, pkg2;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src1, BANK_LONG_REL, BANK_LONG_REL_DIGEST, &pkg1, &diag));
    CHECK(decode_source(src_silent, BANK_ALT, BANK_ALT_DIGEST, &pkg_silent, &diag));
    CHECK(decode_source(src2, BANK_ALT, BANK_ALT_DIGEST, &pkg2, &diag));

    // Baseline 20,000 frames of pkg1 uninterrupted.
    float *base20k = calloc(20000 * 2, sizeof(float));
    float *test_pcm = calloc(250000 * 2, sizeof(float));
    CHECK(base20k && test_pcm);
    char error[256] = { 0 };
    BoatMusicEngine engine;
    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg1, 1, 55u, &diag, error, sizeof(error)));
    CHECK(render_range(&engine, base20k, 0, 20000));
    boat_music_engine_shutdown(&engine);

    // 1. Failed staging retains active PCM byte-for-byte.
    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg1, 1, 55u, &diag, error, sizeof(error)));
    CHECK(render_range(&engine, test_pcm, 0, 10000));

    char manifest[4096];
    make_manifest(manifest, sizeof(manifest), BANK_ALT, BANK_ALT_DIGEST);
    BoatPluginBundle bad_bundle = { .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = "syntax error !!!",
        .source_size = strlen("syntax error !!!") };
    CHECK(!boat_music_engine_stage_bundle(
        &engine, &bad_bundle, BANK_ALT, strlen(BANK_ALT), &diag, error, sizeof(error)));
    CHECK(diag.status == BOAT_PLUGIN_SYNTAX);
    BoatMusicPackage bad_pkg = pkg2;
    bad_pkg.transition_ticks = 500;
    CHECK(!boat_music_engine_stage_package(&engine, &bad_pkg, &diag, error, sizeof(error)));
    CHECK(diag.status == BOAT_PLUGIN_SCHEMA);
    // Stage valid bundle off-audio-path then discard before commit; active playback stays intact.
    BoatMusicEngineSnapshot snap = { 0 };
    BoatPluginBundle good_bundle = { .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = src2,
        .source_size = strlen(src2) };
    CHECK(boat_music_engine_stage_bundle(
        &engine, &good_bundle, BANK_ALT, strlen(BANK_ALT), &diag, error, sizeof(error)));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.occupied_slots == 2 && snap.staged_slot >= 0);
    boat_music_engine_discard(&engine);
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.occupied_slots == 1 && snap.staged_slot == -1);

    CHECK(render_range(&engine, test_pcm, 10000, 20000));
    CHECK(memcmp(base20k, test_pcm, 20000 * 2 * sizeof(float)) == 0);
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 1 && snap.staged_slot == -1);

    // 2. Stage silent rev 3 (rev 2 was discarded), commit across grid join (57,600 frames),
    // verify 2.5 s tail drain.
    CHECK(boat_music_engine_stage_package(&engine, &pkg_silent, &diag, error, sizeof(error)));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.occupied_slots == 2 && snap.active_slot == 0 && snap.staged_slot == 1);
    CHECK(boat_music_engine_commit(&engine, &diag));

    uint64_t join1 = frame_at_tick(&pkg1, 384); // 57,600 frames at 200 BPM.
    CHECK(join1 == 57600ULL);
    CHECK(render_range(&engine, test_pcm, 20000, join1));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 1);

    // Render from join1 through retirement end (120,000 frames) + 4,800 frames post-free silence.
    uint64_t retire_end = join1 + BOAT_MUSIC_RETIRE_FRAMES;
    CHECK(render_range(&engine, test_pcm, join1, join1 + 24000));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 3 && snap.active_slot == 1 && snap.retiring_count == 1);
    CHECK(snap.slots[0].state == BOAT_MUSIC_SLOT_RETIRING);

    CHECK(render_range(&engine, test_pcm, join1 + 24000, retire_end + 4800));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.retiring_count == 0 && snap.occupied_slots == 1);
    CHECK(snap.slots[0].state == BOAT_MUSIC_SLOT_FREE);
    CHECK(snap.stats.retire_completions == 1 && snap.stats.max_concurrent_slots <= 3);

    float early_tail_peak = window_peak(test_pcm, (size_t)join1, (size_t)(join1 + 24000));
    float end_tail_peak = window_peak(test_pcm, (size_t)(retire_end - 480), (size_t)retire_end);
    float post_free_peak = window_peak(test_pcm, (size_t)retire_end, (size_t)(retire_end + 4800));
    CHECK(early_tail_peak > 0.001f);
    CHECK(end_tail_peak < 0.001f && end_tail_peak < early_tail_peak * 0.05f);
    CHECK(post_free_peak < 1e-5f);
    CHECK(verify_pcm_sane(test_pcm, (size_t)(retire_end + 4800)));

    // 3. Undo restores pkg1 cleanly across the next grid boundary; evicted Undo fails cleanly.
    CHECK(boat_music_engine_undo(&engine, &diag, error, sizeof(error)));
    CHECK(boat_music_engine_commit(&engine, &diag));
    float *undo_pcm = calloc(60000 * 2, sizeof(float));
    CHECK(undo_pcm);
    CHECK(boat_music_engine_render(&engine, undo_pcm, 60000, error, sizeof(error)));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 4 && snap.active_slot >= 0);
    CHECK(!strcmp(snap.slots[snap.active_slot].package->digest, pkg1.digest));
    CHECK(window_peak(undo_pcm, 50000, 60000) > 0.001f);
    CHECK(verify_pcm_sane(undo_pcm, 60000));
    free(undo_pcm);

    // Stage/commit pkg2 bundle (audible), test objective mood request, evict BANK_LONG_REL_DIGEST,
    // and verify Undo fails safely.
    CHECK(boat_music_engine_stage_bundle(
        &engine, &good_bundle, BANK_ALT, strlen(BANK_ALT), &diag, error, sizeof(error)));
    CHECK(boat_music_engine_commit(&engine, &diag));
    float *rapid_buf = calloc(60000 * 2, sizeof(float));
    CHECK(rapid_buf);
    CHECK(boat_music_engine_render(&engine, rapid_buf, 60000, error, sizeof(error)));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 5);
    BoatPluginObjective obj = {
        .state_version = 1, .generation = 1, .music_control_enabled = true, .command_count = 1
    };
    snprintf(obj.commands[0].kind, sizeof(obj.commands[0].kind), "music.request");
    snprintf(obj.commands[0].cue, sizeof(obj.commands[0].cue), "boat");
    snprintf(obj.commands[0].mood, sizeof(obj.commands[0].mood), "open-water");
    obj.commands[0].generation = 1;
    CHECK(boat_music_engine_consume_objective(&engine, &obj, 5, &diag));
    CHECK(boat_music_engine_render(&engine, rapid_buf, 60000, error, sizeof(error)));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(!strcmp(snap.active_mood_id, "open-water"));
    uint16_t ctl_gain = 0, ctl_bright = 0;
    CHECK(boat_music_engine_part_control(&engine, 0, &ctl_gain, &ctl_bright));
    CHECK(ctl_gain == pkg2.moods[1].controls[0].gain
        && ctl_bright == pkg2.moods[1].controls[0].brightness);
    boat_music_engine_evict_undo_resource(&engine, BANK_LONG_REL_DIGEST);
    CHECK(!boat_music_engine_undo(&engine, &diag, error, sizeof(error)));
    CHECK(diag.status == BOAT_PLUGIN_IO && !strcmp(diag.field, "assets[1].sha256"));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 5);

    // Drain prior retiring slots, then verify 5 rapid reloads at 57,600 frames (< 2.5 s) cap <= 3.
    float *drain_buf = calloc((size_t)(BOAT_MUSIC_RETIRE_FRAMES + 1024) * 2, sizeof(float));
    CHECK(drain_buf);
    CHECK(boat_music_engine_render(
        &engine, drain_buf, BOAT_MUSIC_RETIRE_FRAMES + 1024, error, sizeof(error)));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.retiring_count == 0 && snap.occupied_slots == 1);
    unsigned base_completions = snap.stats.retire_completions;
    unsigned base_reclaims = snap.stats.slot_reclaims;

    for (unsigned r = 0; r < 5; ++r) {
        const BoatMusicPackage *cand = (r % 2 == 0) ? &pkg1 : &pkg2;
        CHECK(boat_music_engine_stage_package(&engine, cand, &diag, error, sizeof(error)));
        CHECK(boat_music_engine_commit(&engine, &diag));
        CHECK(boat_music_engine_render(&engine, rapid_buf, 57600, error, sizeof(error)));
        CHECK(verify_pcm_sane(rapid_buf, 57600));
        boat_music_engine_snapshot(&engine, &snap);
        CHECK(snap.occupied_slots <= BOAT_MUSIC_SLOTS);
        CHECK(snap.stats.max_concurrent_slots <= BOAT_MUSIC_SLOTS);
    }
    CHECK(boat_music_engine_render(
        &engine, drain_buf, BOAT_MUSIC_RETIRE_FRAMES + 1024, error, sizeof(error)));
    CHECK(verify_pcm_sane(drain_buf, BOAT_MUSIC_RETIRE_FRAMES + 1024));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.retiring_count == 0 && snap.occupied_slots == 1);
    CHECK(snap.stats.max_concurrent_slots <= BOAT_MUSIC_SLOTS);
    unsigned rapid_completions = snap.stats.retire_completions - base_completions;
    unsigned rapid_reclaims = snap.stats.slot_reclaims - base_reclaims;
    CHECK(rapid_reclaims > 0 && rapid_completions + rapid_reclaims == 5);

    printf("test4 reload_undo_retire: early_tail=%.6f end_tail=%.7f post_free=%.7f "
           "max_slots=%u completions=%u reclaims=%u\n",
        early_tail_peak, end_tail_peak, post_free_peak, snap.stats.max_concurrent_slots,
        rapid_completions, rapid_reclaims);

    boat_music_engine_shutdown(&engine);
    free(drain_buf);
    free(rapid_buf);
    free(base20k);
    free(test_pcm);
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s /absolute/path/to/sunvox.dylib [package-directory]\n", argv[0]);
        return 2;
    }
    if (!boat_music_engine_has_backend()) {
        fprintf(stderr, "boat_music_engine_has_backend() returned false in SunVox build\n");
        return 1;
    }
    const char *sdk_library = argv[1];
    const char *audition_dir = argc > 2 ? argv[2] : NULL;
    if (!test_reversal_before_grid_join(sdk_library)
        || !test_switch_and_reversal_after_grid_join(sdk_library)
        || !test_fixed_seed_determinism(sdk_library, audition_dir)
        || !test_reload_undo_retire_and_failed_staging(sdk_library))
        return 1;
    printf("music am2 render: %u checks passed\n", checks);
    return 0;
}
