#include "plugins/boat_music_context.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static float clamp01(float value)
{
    if (!isfinite(value) || value <= 0.0f)
        return 0.0f;
    if (value >= 1.0f)
        return 1.0f;
    return value;
}

static char norm_char(char c)
{
    if (c >= 'A' && c <= 'Z')
        return (char)(c - 'A' + 'a');
    return c;
}

static bool id_matches_normalized(const char *id, const char *pattern)
{
    if (!id || !pattern)
        return false;
    const char *a = id;
    const char *b = pattern;
    while (*a || *b) {
        while (*a == '-' || *a == '_' || *a == ' ')
            ++a;
        while (*b == '-' || *b == '_' || *b == ' ')
            ++b;
        if (!*a && !*b)
            return true;
        if (norm_char(*a) != norm_char(*b))
            return false;
        ++a;
        ++b;
    }
    return true;
}

static int find_matching_mood(
    const BoatMusicPackage *package, const char *const *patterns, size_t count)
{
    if (!package)
        return -1;
    for (size_t p = 0; p < count; ++p) {
        for (unsigned m = 0; m < package->mood_count; ++m) {
            if (id_matches_normalized(package->moods[m].id, patterns[p]))
                return (int)m;
        }
    }
    return -1;
}

static unsigned find_calm_mood(const BoatMusicPackage *package)
{
    static const char *const CALM_IDS[]
        = { "harbour", "harbor", "calm", "idle", "dock", "moored", "quiet", "soft" };
    int idx = find_matching_mood(package, CALM_IDS, sizeof(CALM_IDS) / sizeof(CALM_IDS[0]));
    if (idx >= 0)
        return (unsigned)idx;
    if (package && package->default_mood < package->mood_count)
        return package->default_mood;
    return 0;
}

static unsigned resolve_mood_for_tier(
    const BoatMusicPackage *package, const BoatMusicContext *context, unsigned tier)
{
    if (!package || package->mood_count <= 1)
        return 0;
    unsigned calm = find_calm_mood(package);
    if (tier == 0)
        return calm;

    static const char *const WORK_IDS[] = { "work", "working", "cargo" };
    static const char *const OPEN_IDS[]
        = { "openwater", "open", "cruise", "cruising", "active", "drive", "sea", "river" };
    static const char *const RACE_IDS[]
        = { "race", "racing", "sprint", "drive", "intense", "high", "fast", "action", "storm" };
    static const char *const STORM_IDS[]
        = { "storm", "peak", "climax", "sprint", "race", "intense" };

    int idx = -1;
    if (tier >= 3) {
        idx = find_matching_mood(package, STORM_IDS, sizeof(STORM_IDS) / sizeof(STORM_IDS[0]));
        if (idx < 0)
            idx = find_matching_mood(package, RACE_IDS, sizeof(RACE_IDS) / sizeof(RACE_IDS[0]));
        if (idx < 0)
            idx = find_matching_mood(package, OPEN_IDS, sizeof(OPEN_IDS) / sizeof(OPEN_IDS[0]));
    } else if (tier == 2) {
        idx = find_matching_mood(package, RACE_IDS, sizeof(RACE_IDS) / sizeof(RACE_IDS[0]));
        if (idx < 0)
            idx = find_matching_mood(package, OPEN_IDS, sizeof(OPEN_IDS) / sizeof(OPEN_IDS[0]));
    } else {
        if (context
            && (context->area == BOAT_MUSIC_AREA_WORK
                || context->activity == BOAT_MUSIC_ACTIVITY_WORKING))
            idx = find_matching_mood(package, WORK_IDS, sizeof(WORK_IDS) / sizeof(WORK_IDS[0]));
        if (idx < 0)
            idx = find_matching_mood(package, OPEN_IDS, sizeof(OPEN_IDS) / sizeof(OPEN_IDS[0]));
    }
    if (idx >= 0 && (unsigned)idx != calm)
        return (unsigned)idx;

    // Positional fallback across 1..N-1 while avoiding the calm mood slot.
    unsigned target = tier < package->mood_count ? tier : package->mood_count - 1u;
    if (target != calm)
        return target;
    for (unsigned m = package->mood_count; m-- > 0;) {
        if (m != calm)
            return m;
    }
    return 0;
}

static float compute_drive(const BoatMusicContext *context)
{
    float speed_mps
        = (!isfinite(context->speed_mps) || context->speed_mps < 0.0f) ? 0.0f : context->speed_mps;
    float speed_norm = clamp01(context->speed_norm);
    float mps_norm = clamp01(speed_mps / 12.0f);
    float eff_speed = fmaxf(speed_norm, mps_norm);
    float intensity = clamp01(context->intensity);

    float area_drive = 0.0f;
    switch (context->area) {
    case BOAT_MUSIC_AREA_HARBOUR:
        area_drive = 0.0f;
        break;
    case BOAT_MUSIC_AREA_WORK:
        area_drive = 0.50f;
        break;
    case BOAT_MUSIC_AREA_OPEN_WATER:
        area_drive = 0.55f;
        break;
    case BOAT_MUSIC_AREA_RACE:
        area_drive = 0.85f;
        break;
    }

    float activity_drive = 0.0f;
    switch (context->activity) {
    case BOAT_MUSIC_ACTIVITY_IDLE:
        activity_drive = 0.0f;
        break;
    case BOAT_MUSIC_ACTIVITY_CRUISING:
        activity_drive = 0.25f;
        break;
    case BOAT_MUSIC_ACTIVITY_WORKING:
        activity_drive = 0.55f;
        break;
    case BOAT_MUSIC_ACTIVITY_RACING:
        activity_drive = 0.85f;
        break;
    }

    return fmaxf(fmaxf(eff_speed, intensity), fmaxf(area_drive, activity_drive));
}

// Schmitt-trigger tier thresholds:
//   0 <-> 1: enter >= 0.48, exit <= 0.32
//   1 <-> 2: enter >= 0.78, exit <= 0.64
//   2 <-> 3: enter >= 0.92, exit <= 0.82
static unsigned next_tier_with_hysteresis(unsigned stable_tier, float drive)
{
    switch (stable_tier) {
    case 0:
        if (drive >= 0.92f)
            return 3;
        if (drive >= 0.78f)
            return 2;
        if (drive >= 0.48f)
            return 1;
        return 0;
    case 1:
        if (drive <= 0.32f)
            return 0;
        if (drive >= 0.92f)
            return 3;
        if (drive >= 0.78f)
            return 2;
        return 1;
    case 2:
        if (drive <= 0.32f)
            return 0;
        if (drive <= 0.64f)
            return 1;
        if (drive >= 0.92f)
            return 3;
        return 2;
    default:
        if (drive <= 0.32f)
            return 0;
        if (drive <= 0.64f)
            return 1;
        if (drive <= 0.82f)
            return 2;
        return 3;
    }
}

static void anchor_state_on_package(BoatMusicContextState *state, const BoatMusicPackage *package)
{
    unsigned start_mood = 0;
    unsigned start_tier = 0;
    if (package && package->mood_count > 0) {
        start_mood = package->default_mood < package->mood_count ? package->default_mood : 0;
        if (package->mood_count > 1 && start_mood != find_calm_mood(package))
            start_tier = 1;
        snprintf(state->stable_mood_id, sizeof(state->stable_mood_id), "%s",
            package->moods[start_mood].id);
    } else {
        state->stable_mood_id[0] = '\0';
    }
    state->initialized = true;
    state->stable_tier = start_tier;
    state->stable_mood = start_mood;
    state->candidate_mood = start_mood;
    state->candidate_tier = start_tier;
    state->candidate_elapsed = 0.0;
}

void boat_music_context_init(
    BoatMusicContextState *state, const BoatMusicPackage *package, double dwell_seconds)
{
    if (!state)
        return;
    memset(state, 0, sizeof(*state));
    state->dwell_seconds = (!isfinite(dwell_seconds) || dwell_seconds <= 0.0)
        ? (double)BOAT_MUSIC_CONTEXT_DEFAULT_DWELL_MS / 1000.0
        : dwell_seconds;
    state->focused = true;
    anchor_state_on_package(state, package);
}

void boat_music_context_set_package(BoatMusicContextState *state, const BoatMusicPackage *package)
{
    if (!state)
        return;
    if (!state->initialized) {
        boat_music_context_init(state, package, 0.0);
        return;
    }
    anchor_state_on_package(state, package);
}

bool boat_music_context_update(BoatMusicContextState *state, const BoatMusicPackage *package,
    const BoatMusicContext *context, double dt_seconds, unsigned *out_mood_index, char *out_mood_id,
    size_t out_mood_id_capacity)
{
    if (!state || !package || !context || package->mood_count == 0)
        return false;
    if (!state->initialized)
        boat_music_context_init(state, package, 0.0);

    double dt = (!isfinite(dt_seconds) || dt_seconds <= 0.0) ? 0.0 : dt_seconds;
    float drive = compute_drive(context);
    state->last_drive = drive;
    state->paused = context->paused;
    state->focused = context->focused;

    // Pause or unfocused state suspends virtual context progression and suppresses mood chatter.
    if (context->paused || !context->focused)
        return false;

    if (package->mood_count == 1) {
        state->stable_mood = 0;
        state->stable_tier = 0;
        state->candidate_mood = 0;
        state->candidate_tier = 0;
        state->candidate_elapsed = 0.0;
        snprintf(state->stable_mood_id, sizeof(state->stable_mood_id), "%s", package->moods[0].id);
        return false;
    }

    unsigned desired_tier = next_tier_with_hysteresis(state->stable_tier, drive);
    unsigned desired_mood = resolve_mood_for_tier(package, context, desired_tier);

    if (desired_mood == state->stable_mood) {
        state->stable_tier = desired_tier;
        state->candidate_mood = state->stable_mood;
        state->candidate_tier = desired_tier;
        state->candidate_elapsed = 0.0;
        return false;
    }

    if (desired_mood != state->candidate_mood) {
        state->candidate_mood = desired_mood;
        state->candidate_tier = desired_tier;
        state->candidate_elapsed = dt;
    } else {
        state->candidate_tier = desired_tier;
        state->candidate_elapsed += dt;
    }

    if (state->candidate_elapsed + 1e-9 < state->dwell_seconds)
        return false;

    state->stable_mood = desired_mood;
    state->stable_tier = desired_tier;
    state->candidate_mood = desired_mood;
    state->candidate_elapsed = 0.0;
    snprintf(state->stable_mood_id, sizeof(state->stable_mood_id), "%s",
        package->moods[desired_mood].id);

    if (out_mood_index)
        *out_mood_index = desired_mood;
    if (out_mood_id && out_mood_id_capacity)
        snprintf(out_mood_id, out_mood_id_capacity, "%s", state->stable_mood_id);
    return true;
}
