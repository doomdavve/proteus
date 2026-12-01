#ifndef PROTEUS_BOAT_MUSIC_CONTEXT_H
#define PROTEUS_BOAT_MUSIC_CONTEXT_H

// Pure virtual-clock host presentation context and hysteresis mood mapper (proteus_plugin_data).
// Zero Lua, file I/O, or wall-clock dependencies.
#include "plugins/boat_music_data.h"

#include <stdbool.h>
#include <stddef.h>

enum { BOAT_MUSIC_CONTEXT_DEFAULT_DWELL_MS = 750 };

typedef enum {
    BOAT_MUSIC_AREA_HARBOUR = 0,
    BOAT_MUSIC_AREA_OPEN_WATER,
    BOAT_MUSIC_AREA_RACE,
    BOAT_MUSIC_AREA_WORK
} BoatMusicArea;

typedef enum {
    BOAT_MUSIC_ACTIVITY_IDLE = 0,
    BOAT_MUSIC_ACTIVITY_CRUISING,
    BOAT_MUSIC_ACTIVITY_RACING,
    BOAT_MUSIC_ACTIVITY_WORKING
} BoatMusicActivity;

// Documented host gameplay/presentation context sampled on the virtual simulation clock.
typedef struct {
    float speed_mps; // Boat speed through still water in meters/second (>= 0).
    float speed_norm; // Normalized speed in [0, 1] (fallback from speed_mps / 12 m/s if 0).
    BoatMusicArea area;
    BoatMusicActivity activity;
    float intensity; // Normalized gameplay/presentation intensity in [0, 1].
    bool paused; // True when pause/help menu or paused replay halts active gameplay.
    bool focused; // True when the application window/page holds focus.
} BoatMusicContext;

typedef struct {
    double dwell_seconds; // Continuous dwell required before committing a mood switch.
    bool initialized;
    unsigned stable_tier; // Hysteresis-stabilized energy tier 0..3.
    unsigned stable_mood; // Currently committed cue mood index.
    unsigned candidate_mood; // Candidate target mood index currently dwelling.
    unsigned candidate_tier; // Candidate tier for candidate_mood.
    double candidate_elapsed; // Virtual seconds spent continuously at candidate_mood.
    bool paused; // Last observed pause state.
    bool focused; // Last observed focus state.
    float last_drive; // Last computed drive score in [0, 1].
    char stable_mood_id[BOAT_PLUGIN_MUSIC_TEXT];
} BoatMusicContextState;

// Reset STATE for PACKAGE (starting at PACKAGE->default_mood). DWELL_SECONDS <= 0 uses 0.75 s.
void boat_music_context_init(
    BoatMusicContextState *state, const BoatMusicPackage *package, double dwell_seconds);

// Re-anchor STATE on a newly activated cue PACKAGE while preserving DWELL_SECONDS.
void boat_music_context_set_package(BoatMusicContextState *state, const BoatMusicPackage *package);

// Advance STATE by virtual DT_SECONDS using CONTEXT and PACKAGE.
// Returns true ONLY when the stable target mood changes, writing the target mood index
// to *OUT_MOOD_INDEX (if non-NULL) and its mood ID to OUT_MOOD_ID (if non-NULL).
// While paused or unfocused, virtual dwell freezes and no mood switch is emitted.
bool boat_music_context_update(BoatMusicContextState *state, const BoatMusicPackage *package,
    const BoatMusicContext *context, double dt_seconds, unsigned *out_mood_index, char *out_mood_id,
    size_t out_mood_id_capacity);

#endif
