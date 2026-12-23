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
    BOAT_MUSIC_MODE_NONE = 0, // Off, --no-audio or no usable cue: no music plays.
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
    bool retain_active_cue; // True when Auto retains the prior active cue after failed reload.
    bool play_music; // True when music stream/engine should advance and be audible.
    bool pause_music; // True when music playback should pause (paused, unfocused, or no device).
    bool mute_music; // True when music output should be muted (NONE or unfocused).
    bool allow_sfx; // True unless no_audio (Off keeps engine/water SFX active).
} BoatMusicSelectDecision;

// Off and --no-audio always win. Auto plays the controller's cue when it is READY, retains the
// active one on RELOAD_FAILED, and is silent (engine and water stay) without a cue or backend.
BoatMusicSelectDecision boat_music_select_resolve(const BoatMusicSelectInput *input);

#endif
