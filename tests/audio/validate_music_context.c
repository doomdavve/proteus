// Virtual-clock validation for BoatMusicContext hysteresis and semantic mood mapping.
#include "plugins/boat_music_context.h"

#include <math.h>
#include <stdio.h>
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

static BoatMusicPackage make_package(unsigned mood_count, const char *const *ids, unsigned def_mood)
{
    BoatMusicPackage pkg = { 0 };
    snprintf(pkg.id, sizeof(pkg.id), "test.context");
    snprintf(pkg.cue, sizeof(pkg.cue), "sail");
    pkg.tempo_milli_bpm = 100000;
    pkg.beats_per_bar = 4;
    pkg.ticks_per_quarter = 96;
    pkg.phrase_ticks = 1536;
    pkg.transition_ticks = 384;
    pkg.voice_count = 1;
    pkg.part_count = 1;
    pkg.mood_count = mood_count;
    pkg.default_mood = def_mood;
    for (unsigned m = 0; m < mood_count; ++m)
        snprintf(pkg.moods[m].id, sizeof(pkg.moods[m].id), "%s", ids[m]);
    return pkg;
}

static bool test_hysteresis_and_dwell(void)
{
    const char *ids[] = { "harbour", "open-water" };
    BoatMusicPackage pkg = make_package(2, ids, 0);
    BoatMusicContextState state;
    boat_music_context_init(&state, &pkg, 0.75);
    CHECK(state.stable_mood == 0);
    CHECK(!strcmp(state.stable_mood_id, "harbour"));

    // Speed/intensity inside enter/exit deadband [0.32..0.47] never switches from calm.
    BoatMusicContext ctx = {
        .speed_norm = 0.45f,
        .area = BOAT_MUSIC_AREA_HARBOUR,
        .activity = BOAT_MUSIC_ACTIVITY_CRUISING,
        .intensity = 0.44f,
        .focused = true,
    };
    unsigned out_mood = 99;
    char out_id[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
    for (int i = 0; i < 40; ++i) {
        CHECK(
            !boat_music_context_update(&state, &pkg, &ctx, 0.1, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(state.stable_mood == 0);

    // Rapid jitter above and below threshold (0.2 s bursts < 0.75 s dwell) never chatters.
    for (int i = 0; i < 20; ++i) {
        ctx.area = (i % 2 == 0) ? BOAT_MUSIC_AREA_OPEN_WATER : BOAT_MUSIC_AREA_HARBOUR;
        ctx.speed_norm = (i % 2 == 0) ? 0.85f : 0.10f;
        ctx.intensity = (i % 2 == 0) ? 0.80f : 0.05f;
        CHECK(!boat_music_context_update(
            &state, &pkg, &ctx, 0.20, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(state.stable_mood == 0);

    // Sustained open-water requires full dwell (0.75 s) before emitting mood 1 once.
    ctx = (BoatMusicContext) {
        .speed_mps = 8.0f,
        .speed_norm = 0.65f,
        .area = BOAT_MUSIC_AREA_OPEN_WATER,
        .activity = BOAT_MUSIC_ACTIVITY_CRUISING,
        .intensity = 0.55f,
        .focused = true,
    };
    CHECK(!boat_music_context_update(&state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    CHECK(!boat_music_context_update(&state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    CHECK(state.stable_mood == 0);
    CHECK(boat_music_context_update(&state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    CHECK(out_mood == 1 && !strcmp(out_id, "open-water"));
    CHECK(state.stable_mood == 1 && !strcmp(state.stable_mood_id, "open-water"));
    // Repeated updates in steady state emit no duplicate requests.
    for (int i = 0; i < 10; ++i) {
        CHECK(!boat_music_context_update(
            &state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    }

    // Deadband holds open-water when drive dips to 0.35 (above 0.32 exit threshold).
    ctx.area = BOAT_MUSIC_AREA_HARBOUR;
    ctx.speed_mps = 0.0f;
    ctx.speed_norm = 0.35f;
    ctx.intensity = 0.35f;
    for (int i = 0; i < 12; ++i) {
        CHECK(!boat_music_context_update(
            &state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(state.stable_mood == 1);

    // Dropping below exit threshold (<= 0.32) returns to harbour (mood 0) after dwell.
    ctx.speed_norm = 0.15f;
    ctx.intensity = 0.10f;
    ctx.activity = BOAT_MUSIC_ACTIVITY_IDLE;
    CHECK(!boat_music_context_update(&state, &pkg, &ctx, 0.50, &out_mood, out_id, sizeof(out_id)));
    CHECK(boat_music_context_update(&state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    CHECK(out_mood == 0 && !strcmp(out_id, "harbour"));
    CHECK(state.stable_mood == 0);

    // High intensity in harbour also drives mood 1 after dwell.
    ctx.intensity = 0.85f;
    CHECK(!boat_music_context_update(&state, &pkg, &ctx, 0.50, &out_mood, out_id, sizeof(out_id)));
    CHECK(boat_music_context_update(&state, &pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    CHECK(out_mood == 1 && !strcmp(out_id, "open-water"));
    return true;
}

static bool test_one_mood_and_pause_focus(void)
{
    const char *one_id[] = { "harbour" };
    BoatMusicPackage one_pkg = make_package(1, one_id, 0);
    BoatMusicContextState state;
    boat_music_context_init(&state, &one_pkg, 0.5);

    BoatMusicContext ctx = {
        .speed_mps = 14.0f,
        .speed_norm = 1.0f,
        .area = BOAT_MUSIC_AREA_RACE,
        .activity = BOAT_MUSIC_ACTIVITY_RACING,
        .intensity = 1.0f,
        .focused = true,
    };
    unsigned out_mood = 99;
    char out_id[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
    for (int i = 0; i < 20; ++i) {
        CHECK(!boat_music_context_update(
            &state, &one_pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(state.stable_mood == 0);

    // Paused or unfocused suspends dwell progression and never emits mood changes.
    const char *two_ids[] = { "calm", "open_water" };
    BoatMusicPackage two_pkg = make_package(2, two_ids, 0);
    boat_music_context_init(&state, &two_pkg, 1.0);

    ctx.paused = true;
    ctx.focused = true;
    for (int i = 0; i < 20; ++i) {
        CHECK(!boat_music_context_update(
            &state, &two_pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(state.stable_mood == 0);

    ctx.paused = false;
    ctx.focused = false;
    for (int i = 0; i < 20; ++i) {
        CHECK(!boat_music_context_update(
            &state, &two_pkg, &ctx, 0.25, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(state.stable_mood == 0);

    // Once active + focused, 10 x 0.1 s reaches 1.0 s dwell cleanly (handles fp rounding).
    ctx.focused = true;
    for (int i = 0; i < 9; ++i) {
        CHECK(!boat_music_context_update(
            &state, &two_pkg, &ctx, 0.1, &out_mood, out_id, sizeof(out_id)));
    }
    CHECK(
        boat_music_context_update(&state, &two_pkg, &ctx, 0.1, &out_mood, out_id, sizeof(out_id)));
    CHECK(out_mood == 1 && !strcmp(out_id, "open_water"));

    // Sanitize NaN / negative inputs without crashing or emitting bogus changes.
    ctx.speed_mps = -5.0f;
    ctx.speed_norm = NAN;
    ctx.intensity = NAN;
    ctx.area = BOAT_MUSIC_AREA_HARBOUR;
    ctx.activity = BOAT_MUSIC_ACTIVITY_IDLE;
    CHECK(!boat_music_context_update(
        &state, &two_pkg, &ctx, -1.0, &out_mood, out_id, sizeof(out_id)));
    CHECK(
        !boat_music_context_update(&state, &two_pkg, &ctx, 0.5, &out_mood, out_id, sizeof(out_id)));
    CHECK(
        boat_music_context_update(&state, &two_pkg, &ctx, 0.5, &out_mood, out_id, sizeof(out_id)));
    CHECK(out_mood == 0 && !strcmp(out_id, "calm"));
    return true;
}

static bool test_multi_mood_semantic_and_positional(void)
{
    // 3 moods in reversed order verify semantic ID lookup over raw index.
    const char *rev_ids[] = { "storm", "open_water", "calm" };
    BoatMusicPackage rev_pkg = make_package(3, rev_ids, 2);
    BoatMusicContextState state;
    boat_music_context_init(&state, &rev_pkg, 0.5);
    CHECK(state.stable_mood == 2);

    BoatMusicContext ctx = { .area = BOAT_MUSIC_AREA_OPEN_WATER, .focused = true };
    unsigned mood = 99;
    char id[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
    CHECK(boat_music_context_update(&state, &rev_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 1 && !strcmp(id, "open_water"));

    ctx.area = BOAT_MUSIC_AREA_RACE;
    ctx.activity = BOAT_MUSIC_ACTIVITY_RACING;
    ctx.intensity = 0.85f;
    CHECK(boat_music_context_update(&state, &rev_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 0 && !strcmp(id, "storm"));

    ctx.area = BOAT_MUSIC_AREA_HARBOUR;
    ctx.activity = BOAT_MUSIC_ACTIVITY_IDLE;
    ctx.intensity = 0.0f;
    CHECK(boat_music_context_update(&state, &rev_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 2 && !strcmp(id, "calm"));

    // 4 moods with non-semantic IDs fall back gracefully across indices 0..3.
    const char *anon_ids[] = { "m0", "m1", "m2", "m3" };
    BoatMusicPackage anon_pkg = make_package(4, anon_ids, 0);
    boat_music_context_set_package(&state, &anon_pkg);
    CHECK(state.stable_mood == 0);

    ctx.area = BOAT_MUSIC_AREA_OPEN_WATER;
    CHECK(boat_music_context_update(&state, &anon_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 1 && !strcmp(id, "m1"));

    ctx.area = BOAT_MUSIC_AREA_RACE;
    ctx.intensity = 0.85f;
    CHECK(boat_music_context_update(&state, &anon_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 2 && !strcmp(id, "m2"));

    ctx.intensity = 0.96f;
    CHECK(boat_music_context_update(&state, &anon_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 3 && !strcmp(id, "m3"));

    // 2 moods with ["harbour", "work"] in work area selects "work".
    const char *work_ids[] = { "harbour", "work" };
    BoatMusicPackage work_pkg = make_package(2, work_ids, 0);
    boat_music_context_set_package(&state, &work_pkg);
    ctx = (BoatMusicContext) {
        .area = BOAT_MUSIC_AREA_WORK,
        .activity = BOAT_MUSIC_ACTIVITY_WORKING,
        .focused = true,
    };
    CHECK(boat_music_context_update(&state, &work_pkg, &ctx, 0.5, &mood, id, sizeof(id)));
    CHECK(mood == 1 && !strcmp(id, "work"));
    return true;
}

int main(void)
{
    if (!test_hysteresis_and_dwell() || !test_one_mood_and_pause_focus()
        || !test_multi_mood_semantic_and_positional())
        return 1;
    printf("music context: %u checks passed\n", checks);
    return 0;
}
