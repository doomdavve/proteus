#ifndef PROTEUS_BOAT_MUSIC_SELECT_H
#define PROTEUS_BOAT_MUSIC_SELECT_H

// Pure soundtrack selection precedence and pause/focus state resolver (no raylib/window).
#include "wake_velocity/boat_music.h"

#include <stdbool.h>

typedef enum {
    BOAT_MUSIC_ADAPTIVE_NONE = 0, // No adaptive package cue present.
    BOAT_MUSIC_ADAPTIVE_READY, // Adaptive cue prepared and active.
    BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED, // Initial cue prep failed with no active cue to retain.
    BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED // Reload/stage failed while an active cue was running.
} BoatMusicAdaptiveState;

typedef enum {
    BOAT_MUSIC_MODE_NONE = 0, // Off or --no-audio: no music stream plays.
    BOAT_MUSIC_MODE_FIXED_XM, // Fixed XM track (fixed_track).
    BOAT_MUSIC_MODE_ADAPTIVE // Live adaptive engine cue.
} BoatMusicMode;

typedef struct {
    unsigned user_choice; // BOAT_MUSIC_* preference (CLI or title.txt).
    bool no_audio; // True under --no-audio (disables music and SFX).
    bool audio_device_ready; // True when audio device/mixer is open.
    bool backend_available; // True when boat_music_engine_has_backend() is true.
    BoatMusicAdaptiveState adaptive_state;
    bool has_active_cue; // True when an adaptive cue is already loaded in the engine.
    bool paused; // True when pause menu, help overlay, or paused replay halts gameplay.
    bool focused; // True when host window/page holds focus.
} BoatMusicSelectInput;

typedef struct {
    BoatMusicMode mode;
    unsigned fixed_track; // Resolved fixed BOAT_MUSIC_* when mode == FIXED_XM, else BOAT_MUSIC_OFF.
    bool retain_active_cue; // True when Auto retains the prior active cue after failed reload.
    bool fallback_to_fixed; // True when Auto fell back to BOAT_MUSIC_LITTLE_BOAT.
    bool play_music; // True when music stream/engine should advance and be audible.
    bool pause_music; // True when music playback should pause (paused, unfocused, or no device).
    bool mute_music; // True when music output should be muted (NONE or unfocused).
    bool allow_sfx; // True unless no_audio (Off keeps engine/water SFX active).
} BoatMusicSelectDecision;

// Resolve soundtrack mode with strict precedence:
//   --no-audio / Off > explicit fixed track (A little boat / Acid Wake) > Auto.
// Auto uses the adaptive cue when backend_available and READY (or retains has_active_cue on
// RELOAD_FAILED), and otherwise falls back cleanly to BOAT_MUSIC_LITTLE_BOAT.
BoatMusicSelectDecision boat_music_select_resolve(const BoatMusicSelectInput *input);

#endif
