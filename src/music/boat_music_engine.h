#ifndef PROTEUS_BOAT_MUSIC_ENGINE_H
#define PROTEUS_BOAT_MUSIC_ENGINE_H

// Adaptive music live/block engine adapter driven by BoatMusicScheduler.
// Runs the active backend (e.g. SunVox in USER_AUDIO_CALLBACK | AUDIO_FLOAT32 | ONE_THREAD) under
// mutex serialization, or links as a clean fallback stub when no backend is enabled.
// All Lua decoding and slot graph construction run off the audio render path.
#include "music/boat_music_sunvox_graph.h"
#include "plugins/boat_music_scheduler.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { BOAT_MUSIC_ENGINE_CHUNK_FRAMES = 512, BOAT_MUSIC_ENGINE_EVENT_CAP = 1024 };

typedef struct BoatMusicEngineLock BoatMusicEngineLock;

typedef struct {
    unsigned sample_rate;
    double peak;
    double rms;
    uint64_t non_finite;
    uint64_t rendered_frames;
    unsigned max_concurrent_slots;
    unsigned mood_switches;
    uint64_t last_queued_frames;
    uint64_t max_queued_frames;
    uint64_t last_transition_frames;
    uint64_t max_transition_frames;
    unsigned retire_completions;
    unsigned slot_reclaims;
} BoatMusicEngineStats;

typedef struct {
    bool opened;
    unsigned revision;
    uint64_t prepared_generation;
    BoatMusicSunvoxSlotGraph graph;
} BoatMusicEngineSlotState;

typedef struct {
    bool initialized;
    bool active;
    uint64_t current_frame;
    int active_slot;
    int staged_slot;
    unsigned active_revision;
    unsigned owner_generation;
    unsigned active_mood;
    unsigned song_tick;
    uint64_t abs_tick;
    bool has_pending_mood;
    bool has_pending_commit;
    unsigned occupied_slots;
    unsigned retiring_count;
    unsigned undo_depth;
    char active_mood_id[BOAT_PLUGIN_MUSIC_TEXT];
    char pending_mood_id[BOAT_PLUGIN_MUSIC_TEXT];
    BoatMusicSlotInfo slots[BOAT_MUSIC_SLOTS];
    BoatMusicEngineStats stats;
} BoatMusicEngineSnapshot;

typedef struct {
    bool initialized;
    bool sdk_loaded;
    BoatMusicEngineLock *lock;
    uint32_t sv_ticks_per_second;
    BoatMusicSunvoxRefCache ref_cache;
    BoatMusicScheduler scheduler;
    BoatMusicEngineSlotState slots[BOAT_MUSIC_SLOTS];
    BoatMusicEngineStats stats;
    double sum_sq;
    uint64_t last_seen_queued_latency;
} BoatMusicEngine;

// True when this build includes a live adaptive synth backend (e.g. SunVox SDK on desktop).
bool boat_music_engine_has_backend(void);

// Initialize scheduler, synchronization, reference sample cache, and global SunVox instance.
// Calls across engines in a process must be serial (SunVox SDK has one global instance).
bool boat_music_engine_init(
    BoatMusicEngine *engine, const char *sdk_library, char *error, size_t error_capacity);
void boat_music_engine_shutdown(BoatMusicEngine *engine);

void boat_music_engine_set_asset_check(
    BoatMusicEngine *engine, BoatMusicAssetCheckFn check, void *user);
void boat_music_engine_evict_undo_resource(BoatMusicEngine *engine, const char *bank_digest);
void boat_music_engine_set_owner_generation(BoatMusicEngine *engine, unsigned owner_generation);

// Off-audio-path lifecycle and staging operations. Build/prepare SunVox slots when
// BoatMusicSlotInfo.generation changes, leaving the currently active slot untouched.
bool boat_music_engine_start(BoatMusicEngine *engine, const BoatMusicPackage *package,
    unsigned owner_generation, uint32_t seed, BoatPluginDiagnostic *diagnostic, char *error,
    size_t error_capacity);
bool boat_music_engine_stage_package(BoatMusicEngine *engine, const BoatMusicPackage *package,
    BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity);
// Decodes Lua/bundle off the engine mutex before acquiring the lock to stage the SunVox slot.
bool boat_music_engine_stage_bundle(BoatMusicEngine *engine, const BoatPluginBundle *bundle,
    const char *bank, size_t bank_size, BoatPluginDiagnostic *diagnostic, char *error,
    size_t error_capacity);
bool boat_music_engine_commit(BoatMusicEngine *engine, BoatPluginDiagnostic *diagnostic);
bool boat_music_engine_undo(
    BoatMusicEngine *engine, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity);
void boat_music_engine_discard(BoatMusicEngine *engine);
bool boat_music_engine_sync_slots(BoatMusicEngine *engine, char *error, size_t error_capacity);

// Thread-safe control handoff from main/UI/gameplay thread to the scheduler.
bool boat_music_engine_request_mood(BoatMusicEngine *engine, const char *cue, const char *mood,
    unsigned owner_revision, unsigned owner_generation, BoatPluginDiagnostic *diagnostic);
bool boat_music_engine_consume_objective(BoatMusicEngine *engine,
    const BoatPluginObjective *objective, unsigned owner_revision,
    BoatPluginDiagnostic *diagnostic);
bool boat_music_engine_set_part_control(BoatMusicEngine *engine, unsigned part, uint16_t gain_q16,
    uint16_t brightness_q16, BoatPluginDiagnostic *diagnostic);

// Audio-path block renderer (safe for raylib AudioStream callback or deterministic offline blocks).
// Steps BoatMusicScheduler in bounded chunks, dispatches events at exact frame offsets, mixes all
// active/retiring SunVox slots into stereo float32 STEREO_OUT[0..FRAMES*2-1], and zeroes output
// on failure. Executes no Lua, file I/O, or slot graph construction.
bool boat_music_engine_render(BoatMusicEngine *engine, float *stereo_out, unsigned frames,
    char *error, size_t error_capacity);

// Thread-safe telemetry and state queries for UI and tests.
void boat_music_engine_snapshot(BoatMusicEngine *engine, BoatMusicEngineSnapshot *out);
bool boat_music_engine_stats(BoatMusicEngine *engine, BoatMusicEngineStats *out);
bool boat_music_engine_slot_info(BoatMusicEngine *engine, unsigned slot, BoatMusicSlotInfo *out);
bool boat_music_engine_part_control(
    BoatMusicEngine *engine, unsigned part, uint16_t *gain_q16, uint16_t *brightness_q16);
size_t boat_music_engine_format_diagnostic(
    BoatMusicEngine *engine, const BoatPluginDiagnostic *diagnostic, char *out, size_t capacity);

#endif
