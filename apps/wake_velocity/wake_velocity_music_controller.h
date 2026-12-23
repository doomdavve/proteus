#ifndef PROTEUS_WAKE_VELOCITY_MUSIC_CONTROLLER_H
#define PROTEUS_WAKE_VELOCITY_MUSIC_CONTROLLER_H

// Pure-C adaptive music controller (no raylib window or audio device calls).
// Coordinates soundtrack selection precedence, session/room BoatPluginMusic ownership,
// virtual-clock context hysteresis, live reload/Undo transitions, the default cue, active cue
// retention on failed reload, and thread-safe PCM rendering.

#include "music/boat_music_engine.h"
#include "plugins/boat_music_context.h"
#include "plugins/boat_music_data.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/boat_music_select.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Whose cue plays. Room music wins over session music (a plugin's or world's), then the default.
typedef enum {
    WAKE_MUSIC_OWNER_DEFAULT = 0,
    WAKE_MUSIC_OWNER_SESSION,
    WAKE_MUSIC_OWNER_ROOM,
} WakeMusicOwner;

// Optional backend operations for headless testing without a live SunVox dynamic library.
// Production callers pass NULL to use the default BoatMusicEngine runtime.
typedef struct {
    void *context;
    bool (*has_backend)(void *context);
    bool (*init)(void *context, const char *sdk_library, char *error, size_t error_capacity);
    void (*shutdown)(void *context);
    bool (*start)(void *context, const BoatMusicPackage *package, unsigned owner_generation,
        uint32_t seed, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity);
    bool (*stage_package)(void *context, const BoatMusicPackage *package,
        BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity);
    bool (*commit)(void *context, BoatPluginDiagnostic *diagnostic);
    bool (*undo)(
        void *context, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity);
    void (*discard)(void *context);
    bool (*request_mood)(void *context, const char *cue, const char *mood, unsigned owner_revision,
        unsigned owner_generation, BoatPluginDiagnostic *diagnostic);
    bool (*consume_objective)(void *context, const BoatPluginObjective *objective,
        unsigned owner_revision, BoatPluginDiagnostic *diagnostic);
    bool (*render)(
        void *context, float *stereo_out, unsigned frames, char *error, size_t error_capacity);
    void (*snapshot)(void *context, BoatMusicEngineSnapshot *out);
} WakeMusicBackendOps;

typedef struct {
    unsigned user_choice; // BOAT_MUSIC_* preference.
    bool no_audio;
    bool audio_device_ready;
    const char *sdk_library; // Optional absolute desktop SunVox shared library path.
    uint32_t seed;
    double dwell_seconds; // <= 0 uses BOAT_MUSIC_CONTEXT_DEFAULT_DWELL_MS (0.75 s).
    const WakeMusicBackendOps *backend; // NULL uses BoatMusicEngine.
} WakeMusicControllerConfig;

typedef struct {
    BoatMusicEngine engine;
    WakeMusicBackendOps ops;
    bool initialized;
    bool backend_initialized;
    bool no_audio;
    bool audio_device_ready;
    unsigned user_choice;
    uint32_t seed;
    double dwell_seconds;
    char sdk_library[4096];

    BoatPluginMusic *default_music;
    BoatPluginMusic *session_music;
    BoatPluginMusic *room_music;
    BoatPluginMusic *active_music;
    BoatPluginMusic *staged_music;
    WakeMusicOwner active_owner;
    char previous_digest[65]; // The cue before the active one, which the engine can Undo to.

    uint64_t session_epoch;
    unsigned owner_generation;
    unsigned active_engine_revision;
    unsigned staged_engine_revision;
    bool has_staged_music;
    bool staged_is_undo;

    BoatMusicAdaptiveState adaptive_state;
    bool has_active_cue;
    bool initial_failed_for_current_owner;
    bool adaptive_stream_active;
    bool was_playing_adaptive;
    BoatMusicContextState context_state;
    BoatMusicSelectDecision last_decision;
    char last_error[256];
    unsigned load_failures; // Cues that could not start, stage or keep rendering.

    // Cross-thread audio state shared cleanly with wake_music_controller_render_pcm.
    atomic_bool audio_enabled;
    atomic_bool render_error;
    atomic_uint gain_milli;
    atomic_uint resume_fade_serial;
    float render_gain;
    unsigned last_resume_fade_serial;
    unsigned resume_fade_remaining;
} WakeMusicController;

void wake_music_controller_init(
    WakeMusicController *controller, const WakeMusicControllerConfig *config);
void wake_music_controller_destroy(WakeMusicController *controller);

void wake_music_controller_set_choice(WakeMusicController *controller, unsigned user_choice);
void wake_music_controller_set_audio_device_ready(WakeMusicController *controller, bool ready);

// The bundled cue for when neither a session nor a room has one. Set it after those, so that they
// start at once instead of at the default's next phrase boundary.
void wake_music_controller_set_default_music(
    WakeMusicController *controller, const BoatPluginMusic *music);

// Update the solo/plugin session owner (NULL removes the session music owner).
void wake_music_controller_set_session_music(WakeMusicController *controller,
    const BoatPluginMusic *music, uint64_t owner_epoch, bool is_undo);

// Update the room owner hook (NULL removes room music ownership). Room music takes precedence
// over session music when non-NULL.
void wake_music_controller_set_room_music(
    WakeMusicController *controller, const BoatPluginMusic *music);

// Record a failed plugin-level reload while an active cue is running so selection state
// reflects BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED and retains the active cue.
void wake_music_controller_note_reload_failure(WakeMusicController *controller);

// Forward validated music.request objective commands when adaptive playback is active.
bool wake_music_controller_consume_objective(
    WakeMusicController *controller, const BoatPluginObjective *objective, unsigned owner_revision);

// Advance context hysteresis and apply pending transitions / mood switches on the virtual clock.
BoatMusicSelectDecision wake_music_controller_update(
    WakeMusicController *controller, const BoatMusicContext *context, double dt_seconds);

// Audio-path stereo float32 PCM pull (48 kHz). Safe to call from an audio stream callback.
// Zeroes STEREO_OUT and returns false on backend render error.
bool wake_music_controller_render_pcm(
    WakeMusicController *controller, float *stereo_out, unsigned frames);

// Pure package loudness scaling factor, by the kind of voices it uses.
float wake_music_controller_package_gain(const BoatMusicPackage *package);

// Thread-safe snapshot query for diagnostics and unit tests.
void wake_music_controller_snapshot(WakeMusicController *controller, BoatMusicEngineSnapshot *out);

#endif
