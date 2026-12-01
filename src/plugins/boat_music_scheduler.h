#ifndef PROTEUS_BOAT_MUSIC_SCHEDULER_H
#define PROTEUS_BOAT_MUSIC_SCHEDULER_H

// AM2 host musical scheduler: pure-C 48 kHz integer-frame clock, exact rational tempo arithmetic,
// transition-grid mood switching retaining song position, 50 ms linear Q16 smoothing, bounded
// main-thread request queue, and 3-slot reload / Undo lifecycle with 2.5 s retirement drain.
// Executes no audio device calls, SunVox SDK calls, Lua evaluations during stepping, or file I/O.
#include "plugins/boat_music_package.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    BOAT_MUSIC_SAMPLE_RATE = 48000,
    BOAT_MUSIC_SLOTS = 3,
    BOAT_MUSIC_SMOOTH_FRAMES = 2400, // 50 ms linear control smoothing at 48 kHz.
    BOAT_MUSIC_CONTROL_STEP_FRAMES = 48, // 1 ms control ramp emission step (divides 2400).
    BOAT_MUSIC_RETIRE_FRAMES = 120000, // 2.5 s retiring tail drain at 48 kHz.
    BOAT_MUSIC_QUEUE_MAX = 8,
    BOAT_MUSIC_UNDO_MAX = 8,
    BOAT_MUSIC_TRACKS_PER_PART = 4
};

typedef enum {
    BOAT_MUSIC_EVENT_SLOT_ACTIVATE,
    BOAT_MUSIC_EVENT_SLOT_RETIRE,
    BOAT_MUSIC_EVENT_SLOT_GAIN,
    BOAT_MUSIC_EVENT_SLOT_FREE,
    BOAT_MUSIC_EVENT_MOOD_CHANGED,
    BOAT_MUSIC_EVENT_CONTROL,
    BOAT_MUSIC_EVENT_NOTE_OFF,
    BOAT_MUSIC_EVENT_NOTE_ON
} BoatMusicEventKind;

typedef struct {
    BoatMusicEventKind kind;
    unsigned frame_offset; // Offset within the stepped frame block.
    uint64_t abs_frame; // Global 48 kHz output frame index.
    unsigned slot; // Engine slot index 0..2.
    unsigned part; // Part index (NOTE_ON, NOTE_OFF, CONTROL).
    unsigned track; // Polyphonic voice track 0..polyphony-1 (NOTE_ON, NOTE_OFF).
    unsigned note; // MIDI note 12..127 (NOTE_ON, NOTE_OFF).
    unsigned velocity; // MIDI velocity 1..127 (NOTE_ON).
    unsigned mood; // Mood index (SLOT_ACTIVATE, MOOD_CHANGED).
    unsigned revision; // Active revision number (SLOT_ACTIVATE).
    uint16_t gain_q16; // Part gain (CONTROL) or slot master gain (SLOT_GAIN).
    uint16_t brightness_q16; // Part brightness (CONTROL).
} BoatMusicEvent;

typedef enum {
    BOAT_MUSIC_SLOT_FREE,
    BOAT_MUSIC_SLOT_STAGED,
    BOAT_MUSIC_SLOT_ACTIVE,
    BOAT_MUSIC_SLOT_RETIRING
} BoatMusicSlotState;

typedef struct {
    BoatMusicSlotState state;
    unsigned revision;
    const BoatMusicPackage *package; // NULL when FREE.
    uint64_t retire_remaining_frames; // Remaining drain frames when RETIRING.
    uint64_t generation; // Increments whenever this slot is newly prepared or freed.
    unsigned active_voices; // Held pre-note-off voices on this slot.
    uint16_t slot_gain_q16; // 65535 when ACTIVE, ramps to 0 at end of RETIRING.
} BoatMusicSlotInfo;

typedef struct {
    bool active;
    uint8_t note;
    uint64_t end_tick;
    uint64_t available_frame;
} BoatMusicVoiceState;

typedef struct {
    uint16_t start, target, current;
    unsigned elapsed, duration;
    uint64_t next_emit_frame;
} BoatMusicControlRamp;

typedef struct {
    BoatMusicSlotState state;
    unsigned revision;
    uint64_t generation;
    BoatMusicPackage *package;
    uint64_t release_frames[BOAT_MUSIC_PARTS_MAX];
    BoatMusicVoiceState voices[BOAT_MUSIC_PARTS_MAX][BOAT_MUSIC_TRACKS_PER_PART];
    BoatMusicControlRamp gain_ramps[BOAT_MUSIC_PARTS_MAX];
    BoatMusicControlRamp brightness_ramps[BOAT_MUSIC_PARTS_MAX];
    unsigned active_mood;
    unsigned note_cursor;
    uint64_t next_tick;
    uint64_t next_tick_frame;
    uint64_t next_tick_rem;
    bool needs_activate_event;
    uint64_t retire_start_frame;
    uint64_t retire_ramp_start;
    uint64_t retire_end_frame;
    uint64_t retire_gain_next_frame;
    uint16_t retire_gain_q16;
} BoatMusicSlot;

typedef struct {
    unsigned mood;
    uint64_t accepted_frame;
} BoatMusicQueuedRequest;

typedef struct {
    unsigned revision;
    char digest[65];
    char bank_digest[65];
    bool has_resource;
    BoatMusicPackage *package;
} BoatMusicHistoryEntry;

// Optional callback verifying that an immutable retained Undo bank asset is still available.
typedef bool (*BoatMusicAssetCheckFn)(const char *bank_digest, void *user);

typedef struct {
    bool initialized, started;
    uint32_t seed, rng_state;
    uint64_t current_frame;
    unsigned active_revision, next_revision, owner_generation;
    BoatMusicSlot slots[BOAT_MUSIC_SLOTS];
    BoatMusicHistoryEntry history[BOAT_MUSIC_UNDO_MAX + 1];
    unsigned history_depth;
    bool staged_is_undo;
    bool commit_pending;
    bool has_pending_mood;
    unsigned pending_mood;
    uint64_t pending_accepted_frame;
    uint64_t pending_boundary_frame;
    uint64_t queued_latency_frames;
    uint64_t last_transition_latency_frames;
    BoatMusicQueuedRequest queue[BOAT_MUSIC_QUEUE_MAX];
    unsigned queue_count;
    unsigned pending_free_slots[BOAT_MUSIC_SLOTS];
    unsigned pending_free_count;
    BoatMusicAssetCheckFn asset_check;
    void *asset_check_user;
    BoatPluginDiagnostic last_diagnostic;
} BoatMusicScheduler;

// Allocate bounded slot and Undo history buffers. Must be paired with
// boat_music_scheduler_shutdown.
bool boat_music_scheduler_init(BoatMusicScheduler *scheduler);
// Release all retained slot and Undo history buffers.
void boat_music_scheduler_shutdown(BoatMusicScheduler *scheduler);
// Install an optional external bank availability verifier for Undo.
void boat_music_scheduler_set_asset_check(
    BoatMusicScheduler *scheduler, BoatMusicAssetCheckFn check, void *user);
// Mark any retained non-active Undo history entries matching BANK_DIGEST as evicted/missing.
void boat_music_scheduler_evict_undo_resource(
    BoatMusicScheduler *scheduler, const char *bank_digest);

// Validate and activate PACKAGE as revision 1 at frame 0. Failure records diagnostic and leaves
// state unstarted.
bool boat_music_scheduler_start(BoatMusicScheduler *scheduler, const BoatMusicPackage *package,
    unsigned owner_generation, uint32_t seed, BoatPluginDiagnostic *diagnostic);
void boat_music_scheduler_set_owner_generation(
    BoatMusicScheduler *scheduler, unsigned owner_generation);

// Stage a candidate revision off the audio path into a STAGED slot (at most 3 total slots).
// Invalid candidates fail with diagnostics and retain the active cue untouched.
bool boat_music_scheduler_stage_package(BoatMusicScheduler *scheduler,
    const BoatMusicPackage *package, BoatPluginDiagnostic *diagnostic);
bool boat_music_scheduler_stage_bundle(BoatMusicScheduler *scheduler,
    const BoatPluginBundle *bundle, const char *bank, size_t bank_size,
    BoatPluginDiagnostic *diagnostic);
// Mark the staged candidate committed to install at the next unqueued transition-grid boundary.
bool boat_music_scheduler_commit(BoatMusicScheduler *scheduler, BoatPluginDiagnostic *diagnostic);
// Stage the retained prior revision for Undo without re-evaluating Lua. Missing/evicted resources
// fail visibly with diagnostics and preserve active playback.
bool boat_music_scheduler_undo(BoatMusicScheduler *scheduler, BoatPluginDiagnostic *diagnostic);
// Discard any uncommitted staged candidate.
void boat_music_scheduler_discard(BoatMusicScheduler *scheduler);

// Enqueue a main-thread mood switch request for the active owner/cue. Queue overflow, unknown IDs,
// or stale owner revision/generation fail with diagnostics without mutating active playback.
bool boat_music_scheduler_request_mood(BoatMusicScheduler *scheduler, const char *cue,
    const char *mood, unsigned owner_revision, unsigned owner_generation,
    BoatPluginDiagnostic *diagnostic);
// Validate and enqueue any music.request command emitted in OBJECTIVE for OWNER_REVISION.
bool boat_music_scheduler_consume_objective(BoatMusicScheduler *scheduler,
    const BoatPluginObjective *objective, unsigned owner_revision,
    BoatPluginDiagnostic *diagnostic);
// Update a part's target gain/brightness Q16 controls on the active slot with 50 ms smoothing.
bool boat_music_scheduler_set_part_control(BoatMusicScheduler *scheduler, unsigned part,
    uint16_t gain_q16, uint16_t brightness_q16, BoatPluginDiagnostic *diagnostic);

// Drain queued main-thread mood requests and advance the virtual 48 kHz clock by FRAME_COUNT
// frames, emitting deterministic block-relative events into OUT_EVENTS[0..CAPACITY-1].
// Passing OUT_EVENTS=NULL, CAPACITY=0 advances the clock and counts events in *OUT_COUNT.
bool boat_music_scheduler_step(BoatMusicScheduler *scheduler, unsigned frame_count,
    BoatMusicEvent *out_events, size_t capacity, size_t *out_count,
    BoatPluginDiagnostic *diagnostic);

bool boat_music_scheduler_is_active(const BoatMusicScheduler *scheduler);
uint64_t boat_music_scheduler_current_frame(const BoatMusicScheduler *scheduler);
int boat_music_scheduler_active_slot(const BoatMusicScheduler *scheduler);
int boat_music_scheduler_staged_slot(const BoatMusicScheduler *scheduler);
unsigned boat_music_scheduler_active_revision(const BoatMusicScheduler *scheduler);
unsigned boat_music_scheduler_owner_generation(const BoatMusicScheduler *scheduler);
unsigned boat_music_scheduler_active_mood(const BoatMusicScheduler *scheduler);
const char *boat_music_scheduler_active_mood_id(const BoatMusicScheduler *scheduler);
unsigned boat_music_scheduler_song_tick(const BoatMusicScheduler *scheduler);
uint64_t boat_music_scheduler_abs_tick(const BoatMusicScheduler *scheduler);
bool boat_music_scheduler_has_pending_mood(const BoatMusicScheduler *scheduler);
const char *boat_music_scheduler_pending_mood_id(const BoatMusicScheduler *scheduler);
bool boat_music_scheduler_has_pending_commit(const BoatMusicScheduler *scheduler);
uint64_t boat_music_scheduler_queued_latency_frames(const BoatMusicScheduler *scheduler);
uint64_t boat_music_scheduler_last_transition_latency_frames(const BoatMusicScheduler *scheduler);
bool boat_music_scheduler_part_control(const BoatMusicScheduler *scheduler, unsigned part,
    uint16_t *gain_q16, uint16_t *brightness_q16);
BoatMusicSlotInfo boat_music_scheduler_slot_info(
    const BoatMusicScheduler *scheduler, unsigned slot);
unsigned boat_music_scheduler_occupied_slots(const BoatMusicScheduler *scheduler);
unsigned boat_music_scheduler_retiring_count(const BoatMusicScheduler *scheduler);
unsigned boat_music_scheduler_undo_depth(const BoatMusicScheduler *scheduler);
const BoatPluginDiagnostic *boat_music_scheduler_last_diagnostic(
    const BoatMusicScheduler *scheduler);
size_t boat_music_scheduler_format_diagnostic(const BoatMusicScheduler *scheduler,
    const BoatPluginDiagnostic *diagnostic, char *out, size_t capacity);

#endif
