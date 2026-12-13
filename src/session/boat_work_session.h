#ifndef PROTEUS_BOAT_WORK_SESSION_H
#define PROTEUS_BOAT_WORK_SESSION_H

// The working-harbour session: the simulation of one boat, its work sites and crate, the
// package's job host, save and resume of that state, and the pure automatic-saving watch. It
// draws nothing, reads no input and touches no files (callers own bytes, windows and paths).

#include "core/boat.h"
#include "core/boat_cargo.h"
#include "core/boat_world.h"
#include "plugins/boat_plugin_host.h"
#include "session/boat_sandbox_save.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct BoatWorkSession {
    const BoatWorldResources *resources; // Borrowed; outlives the session.
    BoatWorld world;
    Boat boat;
    BoatSceneWorkSite sites[BOAT_SCENE_WORK_SITES]; // The package's, or the basin reference.
    unsigned site_count;
    BoatCargoSandbox sandbox;
    uint64_t tick;
    // Presentation clock: unwrapped game hours and the active scaled seconds per day. Whole
    // fixed ticks advance it; the save codec owns the bounds and the default is noon / 900 s.
    double lighting_hours, lighting_cycle_seconds;
    bool crane_view, paused;
    bool braking;
    int aim; // 1 pad, 2/3 port/starboard. Motors, never a pose teleport.
    // The site helm guidance points to: after departure the job's guided site, else the next
    // one; N cycles.
    unsigned target;
    unsigned guide; // S1d: the job's work.guide site, or site_count for none.
    const char *notice;
    // A formatted notice; raylib's TextFormat buffers are reused within the next frame.
    char notice_text[64];
    // S1c: the package's job. Native cargo events queue here until an update commits them.
    const BoatPluginRevision *revision; // NULL: no job (the basin reference or no objective).
    BoatPluginObjective objective;
    BoatPluginEvent events[BOAT_PLUGIN_EVENTS];
    unsigned event_count, generation;
    int64_t sequence;
    // Why the last update's batch waits: a build the boat or crate occupies, or a supply whose
    // delivered crate is not set down yet. NULL when the job is not waiting.
    const char *waiting;
    const char *writer; // The program that saves it, recorded as the save's build string.
} BoatWorkSession;

// The session's active crane, and the next visible site after FROM for helm guidance.
const BoatCargoCrane *boat_work_active(const BoatWorkSession *e);
unsigned boat_work_next_site(const BoatWorkSession *e, unsigned from);

// KIND's template: the package's own notice, else the native default; {site} becomes the site's
// name as a sign. boat_work_notice also makes it the session's current notice.
void boat_work_notice_text(
    const BoatWorkSession *e, BoatSceneNotice kind, unsigned site, char *out, size_t capacity);
void boat_work_notice(BoatWorkSession *e, BoatSceneNotice kind, unsigned site);

// The job: suspend it, restart it for a fresh session, move native cargo events into its queue,
// and run the per-tick update (commits at each 12-tick boundary).
void boat_work_job_suspend(BoatWorkSession *e, const char *message);
void boat_work_job_reset(BoatWorkSession *e);
void boat_work_job_queue_events(BoatWorkSession *e);
void boat_work_job_tick(BoatWorkSession *e);

// A fresh session. The world form leaves the job alone; both keep the package's scene.
void boat_work_session_reset_world(BoatWorkSession *e);
void boat_work_session_reset(BoatWorkSession *e);
// A package change's restart: the cargo, sites and job start over at the new definition, while a
// boat that is under way (not moored, mooring or capsized) keeps its pose and motion, stays in the
// helm view, and the presentation clock keeps its hour. Otherwise the same as
// boat_work_session_reset.
void boat_work_session_restart(BoatWorkSession *e);

// One 120 Hz tick of the boat, crane motors and cargo, then the job. Each physical tick also
// advances the daylight clock by exactly one tick, so the caller's paused/focused tick loop owns
// the speed and no frame time enters the clock.
void boat_work_session_tick(
    BoatWorkSession *e, float slew, float reach, float hoist, BoatInput input);

// The session's daylight clock. SEEK validates HOURS (unwrapped 0..1e9) and PERIOD (1..86400
// seconds per day) and sets both fields together; an invalid pair leaves the clock unchanged.
// HOUR returns the canonical display hour in 0..24. ADVANCE adds TICKS whole fixed ticks at the
// current period and validates the result before mutating; long advances may call it directly.
bool boat_work_lighting_seek(BoatWorkSession *e, double hours, double period);
float boat_work_lighting_hour(const BoatWorkSession *e);
bool boat_work_lighting_advance(BoatWorkSession *e, uint64_t ticks);

// Key actions; each sets the notice.
void boat_work_hook_action(BoatWorkSession *e);
void boat_work_lash_action(BoatWorkSession *e);
void boat_work_moor_action(BoatWorkSession *e);
void boat_work_recover_action(BoatWorkSession *e);
void boat_work_view_action(BoatWorkSession *e);

// Scripts, each running many ticks inline. The committed value of the job's HUD row LABEL (-1
// when there is none); the index of site ID (site_count when absent); lift the crate on the
// moored pad to the deck's AIM target (2 left, 3 right), release and lash it; pose the boat at
// SITE's approach in place of a crossing and moor there by the real path (APPROACH_ONLY stops
// once the berth reads ready); carry the lashed crate to RECEIVER, moor and unload it with that
// site's crane until the native delivery commits (STOP_AT_PENDING stops on the tick the core
// delivery is queued but not yet counted).
int64_t boat_work_hud_value(const BoatWorkSession *e, const char *label);
unsigned boat_work_find_site(const BoatWorkSession *e, const char *id);
bool boat_work_script_load_and_lash(BoatWorkSession *e, int aim);
bool boat_work_script_moor_at(BoatWorkSession *e, unsigned site, bool approach_only);
bool boat_work_script_unload_at(
    BoatWorkSession *e, unsigned receiver, bool approach_only, bool stop_at_pending_delivery);
// The landing delivery: load and lash on the first pad, depart, then unload at "landing".
bool boat_work_script_landing_delivery(BoatWorkSession *e);

// Save and resume, between ticks. SAVE refuses a jobless session. RESUME replaces the session
// or leaves it untouched. LOAD decodes BYTES, compares the identity and resumes: it returns
// false with a short REASON, and fills SUMMARY (when not NULL) on success.
void boat_work_session_identity(const BoatWorkSession *e, BoatSandboxIdentity *id);
bool boat_work_session_save(BoatWorkSession *e, int64_t saved_at, BoatSandboxSave *save);
bool boat_work_session_resume(BoatWorkSession *e, const BoatSandboxSave *save);
bool boat_work_session_load(BoatWorkSession *e, const unsigned char *bytes, size_t size,
    const char **reason, BoatSandboxSummary *summary);

// Automatic saving. A watch is what a frame changes; the frame check feeds the pure policy
// (BoatAutosave) once per frame, after the tick loop, and says whether a write is due now.
typedef struct {
    BoatVec2 position;
    float heading;
    uint64_t progress; // The committed job state, HUD and timers, not its tick.
    unsigned built, load, active;
    double lighting_hours, lighting_cycle_seconds; // Idle light and rate changes still save.
    bool moored, delivered, secured, on_pad, parcel_carried;
    unsigned parcel_load;
    uint16_t receivers;
} BoatWorkWatch;
typedef struct {
    BoatWorkWatch last;
    bool was_paused, was_focused;
} BoatWorkFrameWatch;

// The identity a package revision would save with; WRITER names the saving program.
void boat_work_revision_identity(
    const BoatPluginRevision *revision, const char *writer, BoatSandboxIdentity *identity);

void boat_work_hash_bytes(uint64_t *h, const void *bytes, size_t size);
BoatWorkWatch boat_work_watch(const BoatWorkSession *e);
bool boat_work_frame_due(const BoatWorkSession *e, BoatAutosave *autosave,
    BoatWorkFrameWatch *frame, bool paused, bool focused, bool *show);

#endif
