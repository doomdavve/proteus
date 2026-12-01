#include "plugins/boat_music_scheduler.h"
#include "plugins/boat_plugin_state.h"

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

static const char BANK[]
    = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\",\"wave\":"
      "\"triangle\",\"attack_ms\":16,\"release_ms\":250,\"polyphony\":4}]}";
static const char BANK_DIGEST[]
    = "7b20d32d7a540281186ace3d3f8acb74207ab256dc154fde5fa0977375712b5e";

static const char BANK_ALT[]
    = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\",\"wave\":"
      "\"sine\",\"attack_ms\":16,\"release_ms\":250,\"polyphony\":4}]}";
static const char BANK_ALT_DIGEST[]
    = "72042ef6949476cc859a43c37c83897d16528234cf5a634cc0fb620dc17d41b5";

static bool block_bank_digest(const char *bank_digest, void *user)
{
    const char *blocked = user;
    return !blocked || strcmp(bank_digest, blocked) != 0;
}

static void make_manifest(char *out, size_t cap, const char *bank, const char *digest)
{
    snprintf(out, cap,
        "{\"id\":\"example.scheduler\",\"name\":\"Scheduler Test\",\"api\":1,\"kind\":\"free\","
        "\"entry\":\"main.lua\",\"location\":\"outer\","
        "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1,"
        "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","
        "\"format\":\"proteus.synth-bank.v1\",\"bytes\":%zu,\"sha256\":\"%s\"}]}",
        strlen(bank), digest);
}

static bool decode_source(const char *source, const char *bank, const char *bank_digest,
    BoatMusicPackage *out, BoatPluginDiagnostic *diag)
{
    char manifest[4096];
    make_manifest(manifest, sizeof(manifest), bank, bank_digest);
    BoatPluginBundle bundle = { .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = source,
        .source_size = strlen(source) };
    return boat_music_package_decode(&bundle, bank, strlen(bank), out, diag) == BOAT_PLUGIN_OK;
}

static uint64_t expected_frame_at(const BoatMusicPackage *p, uint64_t tick)
{
    uint64_t den = (uint64_t)p->tempo_milli_bpm * p->ticks_per_quarter;
    return (tick * (uint64_t)BOAT_MUSIC_SAMPLE_RATE * 60000ULL + den / 2) / den;
}

static bool test_rational_tempo_drift(void)
{
    const char *src
        = "return { free={version=1}, music={version=1,cue='drift',bank='instruments',"
          "tempo_milli_bpm=123457,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='calm',moods={"
          "{id='calm',controls={{part='lead',gain=.5,brightness=.5}},"
          "notes={{tick=0,duration=96,part='lead',note=60,velocity=90}}},"
          "{id='bright',controls={{part='lead',gain=.7,brightness=.8}},"
          "notes={{tick=0,duration=96,part='lead',note=64,velocity=90}}}}}}";
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &pkg, &diag));

    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 0x101u, &diag));

    // Step across 100 phrases in 512-frame blocks and verify exact rational frame on every phrase.
    uint64_t phrase_frames[101] = { 0 };
    unsigned phrases_seen = 0;
    BoatMusicEvent events[256];
    while (phrases_seen <= 100) {
        size_t count = 0;
        CHECK(boat_music_scheduler_step(&sched, 512, events, 256, &count, &diag));
        for (size_t i = 0; i < count; i++) {
            if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON) {
                if (phrases_seen <= 100)
                    phrase_frames[phrases_seen] = events[i].abs_frame;
                phrases_seen++;
            }
        }
    }
    CHECK(phrase_frames[0] == 0);
    CHECK(phrase_frames[3] == 1119742ULL); // Matches validate_music_render rational vector.
    for (unsigned p = 0; p <= 100; p++)
        CHECK(phrase_frames[p] == expected_frame_at(&pkg, (uint64_t)p * 1536ULL));

    boat_music_scheduler_shutdown(&sched);
    return true;
}

static bool test_transition_grid_retains_position(void)
{
    const char *src
        = "return { free={version=1}, music={version=1,cue='grid',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.4,brightness=.3}},"
          "notes={{tick=0,duration=96,part='lead',note=60,velocity=80},"
          "{tick=384,duration=96,part='lead',note=62,velocity=80},"
          "{tick=768,duration=96,part='lead',note=64,velocity=80},"
          "{tick=1152,duration=96,part='lead',note=65,velocity=80}}},"
          "{id='open-water',controls={{part='lead',gain=.8,brightness=.7}},"
          "notes={{tick=0,duration=96,part='lead',note=72,velocity=90},"
          "{tick=384,duration=96,part='lead',note=74,velocity=90},"
          "{tick=768,duration=96,part='lead',note=76,velocity=90},"
          "{tick=1152,duration=96,part='lead',note=77,velocity=90}}}}}}";
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &pkg, &diag));

    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 7u, &diag));

    // Step past bar 1 onset (tick 384 -> 115200 frames at 100 BPM) into bar 1 (~tick 480).
    uint64_t accept_at = expected_frame_at(&pkg, 480);
    size_t count = 0;
    CHECK(boat_music_scheduler_step(&sched, (unsigned)accept_at, NULL, 0, &count, &diag));
    CHECK(boat_music_scheduler_song_tick(&sched) == 480);

    CHECK(boat_music_scheduler_request_mood(&sched, "grid", "open-water", 1, 1, &diag));
    uint64_t join_frame = expected_frame_at(&pkg, 768);
    uint64_t step_to_join = join_frame + 1000 - accept_at;
    BoatMusicEvent events[512];
    CHECK(boat_music_scheduler_step(&sched, (unsigned)step_to_join, events, 512, &count, &diag));

    CHECK(boat_music_scheduler_queued_latency_frames(&sched) == join_frame - accept_at);
    CHECK(boat_music_scheduler_last_transition_latency_frames(&sched) == join_frame - accept_at);
    CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), "open-water"));
    CHECK(!boat_music_scheduler_has_pending_mood(&sched));

    bool saw_change = false, saw_bar2_note = false, saw_bar0_note = false;
    for (size_t i = 0; i < count; i++) {
        if (events[i].kind == BOAT_MUSIC_EVENT_MOOD_CHANGED) {
            CHECK(events[i].abs_frame == join_frame && events[i].mood == 1);
            saw_change = true;
        }
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON) {
            if (events[i].note == 76) {
                CHECK(events[i].abs_frame == join_frame);
                saw_bar2_note = true;
            }
            if (events[i].note == 72)
                saw_bar0_note = true;
        }
    }
    CHECK(saw_change && saw_bar2_note && !saw_bar0_note);

    boat_music_scheduler_shutdown(&sched);
    return true;
}

static bool test_mid_note_switch_and_reversals(void)
{
    // Harbour plays a sustained note at tick 96..576 (crossing grid 384).
    const char *src
        = "return { free={version=1}, music={version=1,cue='held',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.5,brightness=.4}},"
          "notes={{tick=96,duration=480,part='lead',note=60,velocity=85},"
          "{tick=768,duration=96,part='lead',note=62,velocity=85}}},"
          "{id='open-water',controls={{part='lead',gain=.6,brightness=.7}},"
          "notes={{tick=384,duration=192,part='lead',note=67,velocity=90},"
          "{tick=768,duration=96,part='lead',note=69,velocity=90}}}}}}";
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &pkg, &diag));

    // 1. Reversal BEFORE the grid join: request open-water mid-note, then revert to harbour.
    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 11u, &diag));
    BoatMusicEvent events[512];
    size_t count = 0;
    uint64_t f150 = expected_frame_at(&pkg, 150);
    CHECK(boat_music_scheduler_step(&sched, (unsigned)f150, events, 512, &count, &diag));
    bool saw_60_on = false;
    for (size_t i = 0; i < count; i++)
        saw_60_on |= events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON && events[i].note == 60;
    CHECK(saw_60_on);

    CHECK(boat_music_scheduler_request_mood(&sched, "held", "open-water", 1, 1, &diag));
    CHECK(boat_music_scheduler_step(&sched, 512, events, 512, &count, &diag));
    CHECK(boat_music_scheduler_has_pending_mood(&sched));
    // Reverse before boundary by requesting active mood 'harbour'.
    CHECK(boat_music_scheduler_request_mood(&sched, "held", "harbour", 1, 1, &diag));

    uint64_t f650 = expected_frame_at(&pkg, 650);
    CHECK(boat_music_scheduler_step(&sched,
        (unsigned)(f650 - boat_music_scheduler_current_frame(&sched)), events, 512, &count, &diag));
    CHECK(!boat_music_scheduler_has_pending_mood(&sched));
    CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), "harbour"));
    bool saw_60_off = false, saw_67_on = false, saw_change = false;
    for (size_t i = 0; i < count; i++) {
        if (events[i].kind == BOAT_MUSIC_EVENT_MOOD_CHANGED)
            saw_change = true;
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON && events[i].note == 67)
            saw_67_on = true;
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_OFF && events[i].note == 60) {
            CHECK(events[i].abs_frame == expected_frame_at(&pkg, 576));
            saw_60_off = true;
        }
    }
    CHECK(!saw_change && !saw_67_on && saw_60_off);
    boat_music_scheduler_shutdown(&sched);

    // 2. Switch across grid join mid-note, then reverse AFTER the grid join.
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 11u, &diag));
    CHECK(boat_music_scheduler_step(&sched, (unsigned)f150, events, 512, &count, &diag));
    CHECK(boat_music_scheduler_request_mood(&sched, "held", "open-water", 1, 1, &diag));

    uint64_t f480 = expected_frame_at(&pkg, 480);
    CHECK(boat_music_scheduler_step(&sched,
        (unsigned)(f480 - boat_music_scheduler_current_frame(&sched)), events, 512, &count, &diag));
    CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), "open-water"));
    unsigned track_67 = 99;
    bool off_before_576 = false;
    for (size_t i = 0; i < count; i++) {
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_OFF && events[i].note == 60)
            off_before_576 = true;
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON && events[i].note == 67)
            track_67 = events[i].track;
    }
    // Held note 60 is still on track 0, so new open-water note 67 gets track 1!
    CHECK(!off_before_576 && track_67 == 1);

    // Reverse AFTER grid join (at tick 480 -> effective at tick 768).
    CHECK(boat_music_scheduler_request_mood(&sched, "held", "harbour", 1, 1, &diag));
    uint64_t f800 = expected_frame_at(&pkg, 800);
    CHECK(boat_music_scheduler_step(&sched,
        (unsigned)(f800 - boat_music_scheduler_current_frame(&sched)), events, 512, &count, &diag));
    CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), "harbour"));
    bool saw_60_end = false, saw_67_end = false, saw_62_on = false;
    uint64_t f576 = expected_frame_at(&pkg, 576), f768 = expected_frame_at(&pkg, 768);
    for (size_t i = 0; i < count; i++) {
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_OFF && events[i].note == 60) {
            CHECK(events[i].abs_frame == f576 && events[i].track == 0);
            saw_60_end = true;
        }
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_OFF && events[i].note == 67) {
            CHECK(events[i].abs_frame == f576 && events[i].track == 1);
            saw_67_end = true;
        }
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON && events[i].note == 62) {
            CHECK(events[i].abs_frame == f768);
            saw_62_on = true;
        }
    }
    CHECK(saw_60_end && saw_67_end && saw_62_on);
    boat_music_scheduler_shutdown(&sched);
    return true;
}

static bool test_smoothing_and_mid_ramp_reversal(void)
{
    const char *src
        = "return { free={version=1}, music={version=1,cue='smooth',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=0.2,brightness=0.2}},"
          "notes={{tick=0,duration=96,part='lead',note=60,velocity=80}}},"
          "{id='open-water',controls={{part='lead',gain=0.8,brightness=0.8}},"
          "notes={{tick=0,duration=96,part='lead',note=64,velocity=80}}}}}}";
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &pkg, &diag));

    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 22u, &diag));

    // Step 512 frames, request open-water, advance right to the grid boundary.
    CHECK(boat_music_scheduler_step(&sched, 512, NULL, 0, NULL, &diag));
    CHECK(boat_music_scheduler_request_mood(&sched, "smooth", "open-water", 1, 1, &diag));
    uint64_t join_frame = expected_frame_at(&pkg, 384);
    CHECK(boat_music_scheduler_step(&sched, (unsigned)(join_frame - 512), NULL, 0, NULL, &diag));

    // Step across the 50 ms (2400-frame) linear ramp in 240-frame blocks (plus 1 frame so
    // half-open [start, end) includes the endpoint frame join_frame + 2400).
    BoatMusicEvent events[256];
    size_t count = 0;
    uint16_t prev_gain = pkg.moods[0].controls[0].gain;
    uint16_t prev_bright = pkg.moods[0].controls[0].brightness;
    unsigned steps = 0;
    for (int b = 0; b < 11; b++) {
        unsigned frames = b < 10 ? 240u : 1u;
        CHECK(boat_music_scheduler_step(&sched, frames, events, 256, &count, &diag));
        for (size_t i = 0; i < count; i++) {
            if (events[i].kind == BOAT_MUSIC_EVENT_CONTROL) {
                CHECK(events[i].gain_q16 >= prev_gain && events[i].brightness_q16 >= prev_bright);
                prev_gain = events[i].gain_q16;
                prev_bright = events[i].brightness_q16;
                steps++;
            }
        }
    }
    CHECK(steps == 50); // 2400 / 48 == 50 smooth steps.
    CHECK(prev_gain == pkg.moods[1].controls[0].gain);
    CHECK(prev_bright == pkg.moods[1].controls[0].brightness);

    // Mid-ramp reversal: start ramp down toward 13107, reverse halfway (1200 frames = 25 ms).
    uint16_t low_gain = pkg.moods[0].controls[0].gain;
    uint16_t high_gain = pkg.moods[1].controls[0].gain;
    CHECK(boat_music_scheduler_set_part_control(&sched, 0, low_gain, low_gain, &diag));
    CHECK(boat_music_scheduler_step(&sched, 1200, events, 256, &count, &diag));
    uint16_t mid_gain = 0, mid_bright = 0;
    CHECK(boat_music_scheduler_part_control(&sched, 0, &mid_gain, &mid_bright));
    CHECK(mid_gain > low_gain && mid_gain < high_gain);
    CHECK(mid_gain >= 32760 && mid_gain <= 32780);

    // Reverse target back to high_gain mid-ramp: no discontinuity at reversal frame.
    CHECK(boat_music_scheduler_set_part_control(&sched, 0, high_gain, high_gain, &diag));
    uint16_t immediate_gain = 0, immediate_bright = 0;
    CHECK(boat_music_scheduler_part_control(&sched, 0, &immediate_gain, &immediate_bright));
    CHECK(immediate_gain == mid_gain && immediate_bright == mid_bright);

    prev_gain = immediate_gain;
    unsigned rev_steps = 0;
    for (int b = 0; b < 51; b++) {
        unsigned frames = b < 50 ? 48u : 1u;
        CHECK(boat_music_scheduler_step(&sched, frames, events, 256, &count, &diag));
        for (size_t i = 0; i < count; i++) {
            if (events[i].kind == BOAT_MUSIC_EVENT_CONTROL) {
                CHECK(events[i].gain_q16 >= prev_gain);
                prev_gain = events[i].gain_q16;
                rev_steps++;
            }
        }
    }
    CHECK(rev_steps == 50 && prev_gain == high_gain);

    boat_music_scheduler_shutdown(&sched);
    return true;
}

static bool test_queue_and_diagnostics_and_objective(void)
{
    const char *src
        = "return { free={version=1}, music={version=1,cue='harbour-cue',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.5,brightness=.5}},"
          "notes={{tick=0,duration=96,part='lead',note=60,velocity=80}}},"
          "{id='open-water',controls={{part='lead',gain=.6,brightness=.7}},"
          "notes={{tick=0,duration=96,part='lead',note=64,velocity=80}}},"
          "{id='storm',controls={{part='lead',gain=.8,brightness=.9}},"
          "notes={{tick=0,duration=96,part='lead',note=67,velocity=90}}}}}}";
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &pkg, &diag));

    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg, 5, 33u, &diag));
    CHECK(boat_music_scheduler_step(&sched, 512, NULL, 0, NULL, &diag));

    // Invalid cue, mood, stale revision, stale generation leave active playback untouched.
    char formatted[256];
    CHECK(!boat_music_scheduler_request_mood(&sched, "wrong-cue", "open-water", 1, 5, &diag));
    CHECK(diag.status == BOAT_PLUGIN_SCHEMA && !strcmp(diag.file, "main.lua")
        && !strcmp(diag.field, "music.cue"));
    CHECK(boat_music_scheduler_format_diagnostic(&sched, &diag, formatted, sizeof(formatted)) > 0);
    CHECK(strstr(formatted, "example.scheduler/main.lua/music.cue") != NULL);

    CHECK(!boat_music_scheduler_request_mood(&sched, "harbour-cue", "bogus", 1, 5, &diag));
    CHECK(!strcmp(diag.field, "music.mood"));
    CHECK(!boat_music_scheduler_request_mood(&sched, "harbour-cue", "open-water", 99, 5, &diag));
    CHECK(!strcmp(diag.field, "music.owner_revision"));
    CHECK(!boat_music_scheduler_request_mood(&sched, "harbour-cue", "open-water", 1, 4, &diag));
    CHECK(!strcmp(diag.field, "music.owner_generation"));
    CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), "harbour"));
    CHECK(!boat_music_scheduler_has_pending_mood(&sched));

    // Queue replace & cancel.
    CHECK(boat_music_scheduler_request_mood(&sched, "harbour-cue", "open-water", 1, 5, &diag));
    CHECK(boat_music_scheduler_request_mood(&sched, "harbour-cue", "storm", 1, 5, &diag));
    CHECK(boat_music_scheduler_step(&sched, 64, NULL, 0, NULL, &diag));
    CHECK(boat_music_scheduler_has_pending_mood(&sched));
    CHECK(!strcmp(boat_music_scheduler_pending_mood_id(&sched), "storm"));
    CHECK(boat_music_scheduler_request_mood(&sched, "harbour-cue", "harbour", 1, 5, &diag));
    CHECK(boat_music_scheduler_step(&sched, 64, NULL, 0, NULL, &diag));
    CHECK(!boat_music_scheduler_has_pending_mood(&sched));

    // Queue overflow at BOAT_MUSIC_QUEUE_MAX without mutating active cue.
    for (unsigned i = 0; i < BOAT_MUSIC_QUEUE_MAX; i++) {
        const char *m = (i + 1 == BOAT_MUSIC_QUEUE_MAX) ? "open-water" : "storm";
        CHECK(boat_music_scheduler_request_mood(&sched, "harbour-cue", m, 1, 5, &diag));
    }
    CHECK(!boat_music_scheduler_request_mood(&sched, "harbour-cue", "storm", 1, 5, &diag));
    CHECK(diag.status == BOAT_PLUGIN_LIMIT && !strcmp(diag.field, "music.queue"));
    CHECK(boat_music_scheduler_step(&sched, 64, NULL, 0, NULL, &diag));
    CHECK(!strcmp(boat_music_scheduler_pending_mood_id(&sched), "open-water"));
    // Cancel pending so objective step below tests fresh scheduling.
    CHECK(boat_music_scheduler_request_mood(&sched, "harbour-cue", "harbour", 1, 5, &diag));
    CHECK(boat_music_scheduler_step(&sched, 64, NULL, 0, NULL, &diag));
    CHECK(!boat_music_scheduler_has_pending_mood(&sched));

    // Consume validated music.request commands from a real Lua BoatPluginObjective.
    static const char obj_lua[] = "return { init = function(c) return {}, {} end,"
                                  " update = function(c, s) return s, {"
                                  "{ kind = 'music.request', generation = c.generation, cue = "
                                  "'harbour-cue', mood = 'storm' }"
                                  "} end }";
    BoatPluginObjective obj
        = { .state_version = 1, .generation = 5, .rng = 1, .music_control_enabled = true };
    CHECK(boat_plugin_objective_step(
              &obj, obj_lua, strlen(obj_lua), BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &diag)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_objective_step(&obj, obj_lua, strlen(obj_lua), BOAT_PLUGIN_OBJECTIVE_UPDATE,
              12, NULL, 0, NULL, &diag)
        == BOAT_PLUGIN_OK);

    // Reject stale revision and stale generation on consume_objective.
    CHECK(!boat_music_scheduler_consume_objective(&sched, &obj, 99, &diag));
    CHECK(!strcmp(diag.field, "music.owner_revision"));
    BoatPluginObjective stale_gen = obj;
    stale_gen.generation = 4;
    CHECK(!boat_music_scheduler_consume_objective(&sched, &stale_gen, 1, &diag));
    CHECK(!strcmp(diag.field, "commands[1].generation"));
    BoatPluginObjective no_grant = obj;
    no_grant.music_control_enabled = false;
    CHECK(!boat_music_scheduler_consume_objective(&sched, &no_grant, 1, &diag));
    CHECK(!strcmp(diag.field, "commands[1]"));

    CHECK(boat_music_scheduler_consume_objective(&sched, &obj, 1, &diag));
    uint64_t join = expected_frame_at(&pkg, 384);
    CHECK(boat_music_scheduler_step(&sched,
        (unsigned)(join + 64 - boat_music_scheduler_current_frame(&sched)), NULL, 0, NULL, &diag));
    CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), "storm"));

    boat_music_scheduler_shutdown(&sched);
    return true;
}

static bool test_fixed_seed_determinism(void)
{
    const char *src
        = "return { free={version=1}, music={version=1,cue='det',bank='instruments',"
          "tempo_milli_bpm=112345,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.3,brightness=.2}},"
          "notes={{tick=0,duration=192,part='lead',note=60,velocity=80},"
          "{tick=384,duration=192,part='lead',note=62,velocity=80},"
          "{tick=768,duration=192,part='lead',note=64,velocity=80}}},"
          "{id='open-water',controls={{part='lead',gain=.9,brightness=.8}},"
          "notes={{tick=0,duration=96,part='lead',note=72,velocity=90},"
          "{tick=384,duration=96,part='lead',note=74,velocity=90},"
          "{tick=768,duration=96,part='lead',note=76,velocity=90}}}}}}";
    BoatMusicPackage pkg;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &pkg, &diag));

    BoatMusicEvent *log_a = calloc(4096, sizeof(*log_a));
    BoatMusicEvent *log_b = calloc(4096, sizeof(*log_b));
    CHECK(log_a && log_b);
    size_t len_a = 0, len_b = 0;

    // Run A: 512-frame blocks; Run B: 173-frame blocks (different chunking, same request timing).
    for (int run = 0; run < 2; run++) {
        BoatMusicScheduler sched;
        CHECK(boat_music_scheduler_init(&sched));
        CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 0xCAFEBABEu, &diag));
        unsigned block = run == 0 ? 512u : 173u;
        BoatMusicEvent *dest = run == 0 ? log_a : log_b;
        size_t *dest_len = run == 0 ? &len_a : &len_b;
        bool requested = false;
        while (boat_music_scheduler_current_frame(&sched) < 350000ULL) {
            if (!requested && boat_music_scheduler_current_frame(&sched) >= 10000ULL) {
                CHECK(boat_music_scheduler_request_mood(&sched, "det", "open-water", 1, 1, &diag));
                requested = true;
            }
            size_t n = 0;
            CHECK(boat_music_scheduler_step(
                &sched, block, dest + *dest_len, 4096 - *dest_len, &n, &diag));
            *dest_len += n;
        }
        boat_music_scheduler_shutdown(&sched);
    }

    CHECK(len_a > 10 && len_a == len_b);
    for (size_t i = 0; i < len_a; i++) {
        CHECK(log_a[i].kind == log_b[i].kind);
        CHECK(log_a[i].abs_frame == log_b[i].abs_frame);
        CHECK(log_a[i].slot == log_b[i].slot);
        CHECK(log_a[i].part == log_b[i].part);
        CHECK(log_a[i].track == log_b[i].track);
        CHECK(log_a[i].note == log_b[i].note);
        CHECK(log_a[i].velocity == log_b[i].velocity);
        CHECK(log_a[i].gain_q16 == log_b[i].gain_q16);
        CHECK(log_a[i].brightness_q16 == log_b[i].brightness_q16);
    }
    free(log_a);
    free(log_b);
    return true;
}

static bool test_reload_retire_rapid_and_undo(void)
{
    const char *src1
        = "return { free={version=1}, music={version=1,cue='boat',bank='instruments',"
          "tempo_milli_bpm=200000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.5,brightness=.5}},"
          "notes={{tick=0,duration=384,part='lead',note=60,velocity=80}}},"
          "{id='open-water',controls={{part='lead',gain=.6,brightness=.6}},"
          "notes={{tick=0,duration=192,part='lead',note=64,velocity=80}}}}}}";
    const char *src2
        = "return { free={version=1}, music={version=1,cue='boat',bank='instruments',"
          "tempo_milli_bpm=200000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.7,brightness=.7}},"
          "notes={{tick=0,duration=192,part='lead',note=67,velocity=90}}},"
          "{id='open-water',controls={{part='lead',gain=.8,brightness=.8}},"
          "notes={{tick=0,duration=192,part='lead',note=71,velocity=90}}}}}}";

    BoatMusicPackage pkg1, pkg2;
    BoatPluginDiagnostic diag;
    CHECK(decode_source(src1, BANK, BANK_DIGEST, &pkg1, &diag));
    CHECK(decode_source(src2, BANK_ALT, BANK_ALT_DIGEST, &pkg2, &diag));

    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    CHECK(boat_music_scheduler_start(&sched, &pkg1, 1, 55u, &diag));

    // Step mid-note (note 60 sounding in slot 0).
    CHECK(boat_music_scheduler_step(&sched, 10000, NULL, 0, NULL, &diag));
    CHECK(boat_music_scheduler_slot_info(&sched, 0).active_voices == 1);

    // Failed reload retains active cue and playback untouched.
    char manifest[4096];
    make_manifest(manifest, sizeof(manifest), BANK_ALT, BANK_ALT_DIGEST);
    BoatPluginBundle bad_bundle = { .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = "syntax error !!!",
        .source_size = strlen("syntax error !!!") };
    CHECK(
        !boat_music_scheduler_stage_bundle(&sched, &bad_bundle, BANK_ALT, strlen(BANK_ALT), &diag));
    CHECK(diag.status == BOAT_PLUGIN_SYNTAX);
    CHECK(boat_music_scheduler_active_revision(&sched) == 1);
    CHECK(boat_music_scheduler_staged_slot(&sched) == -1);

    BoatMusicPackage bad_pkg = pkg2;
    bad_pkg.transition_ticks = 500;
    CHECK(!boat_music_scheduler_stage_package(&sched, &bad_pkg, &diag));
    CHECK(diag.status == BOAT_PLUGIN_SCHEMA && boat_music_scheduler_active_revision(&sched) == 1);

    // Successful reload: stage pkg2 (slot 1), commit, cross grid boundary (57600 frames at 200
    // BPM).
    CHECK(boat_music_scheduler_stage_package(&sched, &pkg2, &diag));
    CHECK(boat_music_scheduler_occupied_slots(&sched) == 2);
    CHECK(boat_music_scheduler_commit(&sched, &diag));

    BoatMusicEvent events[512];
    size_t count = 0;
    uint64_t join = expected_frame_at(&pkg1, 384);
    CHECK(boat_music_scheduler_step(
        &sched, (unsigned)(join - 10000 + 512), events, 512, &count, &diag));
    CHECK(boat_music_scheduler_active_revision(&sched) == 2);
    CHECK(boat_music_scheduler_active_slot(&sched) == 1);
    CHECK(boat_music_scheduler_slot_info(&sched, 0).state == BOAT_MUSIC_SLOT_RETIRING);

    bool saw_slot0_off = false, saw_retire = false, saw_activate = false, saw_slot1_on = false;
    for (size_t i = 0; i < count; i++) {
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_OFF && events[i].slot == 0
            && events[i].abs_frame == join)
            saw_slot0_off = true;
        if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_RETIRE && events[i].slot == 0
            && events[i].abs_frame == join)
            saw_retire = true;
        if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_ACTIVATE && events[i].slot == 1
            && events[i].abs_frame == join)
            saw_activate = true;
        if (events[i].kind == BOAT_MUSIC_EVENT_NOTE_ON && events[i].slot == 1
            && events[i].note == 67 && events[i].abs_frame == join)
            saw_slot1_on = true;
    }
    CHECK(saw_slot0_off && saw_retire && saw_activate && saw_slot1_on);
    CHECK(boat_music_scheduler_slot_info(&sched, 0).active_voices == 0);

    // Step across the 2.5 s (120,000 frame) retirement drain of slot 0.
    CHECK(boat_music_scheduler_step(&sched, 117088, events, 512, &count, &diag));
    CHECK(boat_music_scheduler_slot_info(&sched, 0).state == BOAT_MUSIC_SLOT_RETIRING);
    CHECK(boat_music_scheduler_slot_info(&sched, 0).slot_gain_q16 == 65535);
    CHECK(boat_music_scheduler_step(&sched, 2401, events, 512, &count, &diag));
    bool saw_gain_zero = false, saw_free = false;
    uint16_t prev_retire_gain = 65535;
    for (size_t i = 0; i < count; i++) {
        if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_GAIN && events[i].slot == 0) {
            CHECK(events[i].gain_q16 <= prev_retire_gain);
            prev_retire_gain = events[i].gain_q16;
            if (events[i].gain_q16 == 0)
                saw_gain_zero = true;
        }
        if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_FREE && events[i].slot == 0) {
            CHECK(events[i].abs_frame == join + BOAT_MUSIC_RETIRE_FRAMES);
            saw_free = true;
        }
    }
    CHECK(saw_gain_zero && saw_free);
    CHECK(boat_music_scheduler_slot_info(&sched, 0).state == BOAT_MUSIC_SLOT_FREE);
    CHECK(boat_music_scheduler_occupied_slots(&sched) == 1);

    // Undo reuse: restore pkg1 (BANK_DIGEST) at next grid boundary.
    CHECK(boat_music_scheduler_undo(&sched, &diag));
    CHECK(boat_music_scheduler_commit(&sched, &diag));
    CHECK(boat_music_scheduler_step(&sched, 60000, events, 512, &count, &diag));
    int slot_after_undo = boat_music_scheduler_active_slot(&sched);
    CHECK(slot_after_undo >= 0);
    CHECK(!strcmp(boat_music_scheduler_slot_info(&sched, (unsigned)slot_after_undo).package->digest,
        pkg1.digest));
    unsigned rev_after_undo = boat_music_scheduler_active_revision(&sched);
    CHECK(rev_after_undo == 3); // Monotonic revision prevents stale-request ABA.
    CHECK(boat_music_scheduler_undo_depth(&sched) == 1);
    // Undo when depth == 1 fails cleanly and keeps active cue playing.
    CHECK(!boat_music_scheduler_undo(&sched, &diag));
    CHECK(diag.status == BOAT_PLUGIN_SCHEMA && !strcmp(diag.field, "music.undo"));
    CHECK(boat_music_scheduler_active_revision(&sched) == rev_after_undo);

    // Missing/evicted Undo resource fails visibly and keeps active cue playing.
    CHECK(boat_music_scheduler_stage_package(&sched, &pkg2, &diag));
    CHECK(boat_music_scheduler_commit(&sched, &diag));
    CHECK(boat_music_scheduler_step(&sched, 60000, NULL, 0, NULL, &diag));
    CHECK(boat_music_scheduler_undo_depth(&sched) == 2);
    unsigned rev_before_evict = boat_music_scheduler_active_revision(&sched);
    // Test external asset_check callback denial first, then internal eviction.
    boat_music_scheduler_set_asset_check(&sched, block_bank_digest, (void *)BANK_DIGEST);
    CHECK(!boat_music_scheduler_undo(&sched, &diag));
    CHECK(diag.status == BOAT_PLUGIN_IO && !strcmp(diag.file, "bank.json")
        && !strcmp(diag.field, "assets[1].sha256"));
    CHECK(boat_music_scheduler_active_revision(&sched) == rev_before_evict);
    boat_music_scheduler_set_asset_check(&sched, NULL, NULL);
    boat_music_scheduler_evict_undo_resource(&sched, BANK_DIGEST);
    CHECK(!boat_music_scheduler_undo(&sched, &diag));
    CHECK(diag.status == BOAT_PLUGIN_IO && !strcmp(diag.file, "bank.json")
        && !strcmp(diag.field, "assets[1].sha256"));
    CHECK(boat_music_scheduler_active_revision(&sched) == rev_before_evict);

    // Drain prior retiring slots cleanly before rapid reload balance check.
    CHECK(boat_music_scheduler_step(&sched, BOAT_MUSIC_RETIRE_FRAMES, NULL, 0, NULL, &diag));
    CHECK(boat_music_scheduler_retiring_count(&sched) == 0);

    // Rapid reload cap: 15 reloads at 1.2 s (< 2.5 s) never exceed 3 slots or leak voices.
    unsigned total_retires = 0, total_frees = 0;
    for (unsigned r = 0; r < 15; r++) {
        const BoatMusicPackage *cand = (r % 2 == 0) ? &pkg1 : &pkg2;
        CHECK(boat_music_scheduler_stage_package(&sched, cand, &diag));
        CHECK(boat_music_scheduler_occupied_slots(&sched) <= BOAT_MUSIC_SLOTS);
        CHECK(boat_music_scheduler_commit(&sched, &diag));
        CHECK(boat_music_scheduler_step(&sched, 57600, events, 512, &count, &diag));
        CHECK(boat_music_scheduler_occupied_slots(&sched) <= BOAT_MUSIC_SLOTS);
        for (size_t i = 0; i < count; i++) {
            if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_RETIRE)
                total_retires++;
            if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_FREE)
                total_frees++;
        }
    }
    // Drain 2.5 s after the final rapid reload: every retired slot is cleanly freed.
    CHECK(boat_music_scheduler_step(
        &sched, BOAT_MUSIC_RETIRE_FRAMES + 1000, events, 512, &count, &diag));
    for (size_t i = 0; i < count; i++)
        if (events[i].kind == BOAT_MUSIC_EVENT_SLOT_FREE)
            total_frees++;
    CHECK(total_retires == 15 && total_frees == 15);
    CHECK(boat_music_scheduler_retiring_count(&sched) == 0);
    CHECK(boat_music_scheduler_occupied_slots(&sched) == 1);
    CHECK(boat_music_scheduler_undo_depth(&sched) == BOAT_MUSIC_UNDO_MAX + 1);
    // Exhaust all 8 retained Undos, then verify the 9th reports evicted/unavailable cleanly.
    for (unsigned u = 0; u < BOAT_MUSIC_UNDO_MAX; u++) {
        CHECK(boat_music_scheduler_undo(&sched, &diag));
        CHECK(boat_music_scheduler_commit(&sched, &diag));
        CHECK(boat_music_scheduler_step(&sched, 57600, NULL, 0, NULL, &diag));
    }
    CHECK(boat_music_scheduler_undo_depth(&sched) == 1);
    CHECK(!boat_music_scheduler_undo(&sched, &diag));
    CHECK(diag.status == BOAT_PLUGIN_SCHEMA && !strcmp(diag.field, "music.undo"));

    boat_music_scheduler_shutdown(&sched);
    return true;
}

static bool test_fixtures_transition_live(const char *audition_dir, const char *example_dir)
{
    const char *dirs[2] = { audition_dir, example_dir };
    for (int d = 0; d < 2; d++) {
        if (!dirs[d])
            continue;
        BoatMusicPackage *pkg = malloc(sizeof(*pkg));
        CHECK(pkg);
        BoatPluginDiagnostic diag;
        CHECK(boat_music_package_read(dirs[d], pkg, &diag) == BOAT_PLUGIN_OK);
        BoatMusicScheduler sched;
        CHECK(boat_music_scheduler_init(&sched));
        CHECK(boat_music_scheduler_start(&sched, pkg, 1, 99u, &diag));
        // Step halfway into the first transition grid, request mood 1, step across the boundary
        // and verify song position continuity and polyphony.
        uint64_t half_grid = expected_frame_at(pkg, pkg->transition_ticks / 2);
        CHECK(boat_music_scheduler_step(&sched, (unsigned)half_grid, NULL, 0, NULL, &diag));
        CHECK(boat_music_scheduler_request_mood(&sched, pkg->cue, pkg->moods[1].id, 1, 1, &diag));
        uint64_t end_phrase = expected_frame_at(pkg, pkg->phrase_ticks);
        CHECK(boat_music_scheduler_step(
            &sched, (unsigned)(end_phrase - half_grid + 2000), NULL, 0, NULL, &diag));
        CHECK(!strcmp(boat_music_scheduler_active_mood_id(&sched), pkg->moods[1].id));
        boat_music_scheduler_shutdown(&sched);
        free(pkg);
    }
    return true;
}

static bool test_sound_bank_voices_schedule(void)
{
    static const char *const new_waves[13] = {
        "juno-pad",
        "juno-strings",
        "sh101-bass",
        "synth-pluck",
        "analog-lead",
        "analog-brass",
        "sub-bass",
        "fm-epiano",
        "fm-bell",
        "fm-bass",
        "warm-organ",
        "drum-kit",
        "punch-kick",
    };
    const char *src
        = "return { free={version=1}, music={version=1,cue='bank-check',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='calm',moods={"
          "{id='calm',controls={{part='lead',gain=.5,brightness=.5}},"
          "notes={{tick=0,duration=96,part='lead',note=60,velocity=90}}},"
          "{id='bright',controls={{part='lead',gain=.7,brightness=.8}},"
          "notes={{tick=0,duration=96,part='lead',note=64,velocity=90}}}}}}";
    BoatMusicScheduler sched;
    CHECK(boat_music_scheduler_init(&sched));
    BoatPluginDiagnostic diag;
    for (unsigned i = 0; i < 13; i++) {
        char bank[256], bank_sha[65];
        snprintf(bank, sizeof(bank),
            "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\","
            "\"wave\":\"%s\",\"attack_ms\":20,\"release_ms\":250,\"polyphony\":2}]}",
            new_waves[i]);
        boat_music_sha256_hex(bank, strlen(bank), bank_sha);
        BoatMusicPackage pkg;
        CHECK(decode_source(src, bank, bank_sha, &pkg, &diag));
        CHECK(pkg.voices[0].wave == (BoatMusicWave)(BOAT_MUSIC_JUNO_PAD + i));
        if (i == 0) {
            CHECK(boat_music_scheduler_start(&sched, &pkg, 1, 0x55u, &diag));
        } else {
            CHECK(boat_music_scheduler_stage_package(&sched, &pkg, &diag));
            CHECK(boat_music_scheduler_commit(&sched, &diag));
            CHECK(boat_music_scheduler_step(&sched, 19200, NULL, 0, NULL, &diag));
        }
        BoatMusicEvent events[64];
        size_t count = 0;
        CHECK(boat_music_scheduler_step(&sched, 4096, events, 64, &count, &diag));
    }
    // Invalid wave enum cannot be staged in the scheduler.
    BoatMusicPackage bad_pkg;
    CHECK(decode_source(src, BANK, BANK_DIGEST, &bad_pkg, &diag));
    bad_pkg.voices[0].wave = BOAT_MUSIC_WAVE_COUNT;
    CHECK(!boat_music_scheduler_stage_package(&sched, &bad_pkg, &diag));
    CHECK(diag.status == BOAT_PLUGIN_SCHEMA);
    boat_music_scheduler_shutdown(&sched);
    return true;
}

int main(int argc, char **argv)
{
    const char *audition_dir = argc > 1 ? argv[1] : NULL;
    const char *example_dir = argc > 2 ? argv[2] : NULL;
    if (!test_rational_tempo_drift() || !test_transition_grid_retains_position()
        || !test_mid_note_switch_and_reversals() || !test_smoothing_and_mid_ramp_reversal()
        || !test_queue_and_diagnostics_and_objective() || !test_fixed_seed_determinism()
        || !test_reload_retire_rapid_and_undo() || !test_sound_bank_voices_schedule()
        || !test_fixtures_transition_live(audition_dir, example_dir))
        return 1;
    printf("music scheduler: %u checks passed\n", checks);
    return 0;
}
