#ifndef PROTEUS_BOAT_NET_CLIENT_H
#define PROTEUS_BOAT_NET_CLIENT_H

#include "net/boat_net_private.h"
#include "net/boat_net_transport.h"
#include "net/boat_prediction.h"
#include "net/boat_remote_view.h"

#define BOAT_NET_PENDING_BIRTHS 64 // Births held until their tick's snapshot or the baseline.
#define BOAT_NET_STALE 0.25 // Seconds without a snapshot before the view is marked stale.
#define BOAT_NET_RESYNC_AFTER 1.0 // Seconds of stall or digest mismatch before a resync request.
#define BOAT_NET_SNAPSHOT_SILENCE 10.0 // Hard ceiling without an applied authoritative state.
// A private (local) session fails after this many resyncs in a row that left it stalled. The
// in-process link is lossless, so one checkpoint repairs a stall within a chunk; three allow for a
// checkpoint superseded by a restart or a second mismatch, and bound the failure at 480 granted
// ticks (four resync intervals) instead of retrying forever.
#define BOAT_NET_LOCAL_RESYNCS 3
#define BOAT_NET_HOLD_INCOMPLETE 0.1 // Seconds a prediction correction waits for missing births.
#define BOAT_NET_MATCH_FEED 6 // Recent deathmatch or race events kept for the feed.
// One definition and one checkpoint can both arrive before Accept: two full page sets plus
// both ends. Bootstrap and control are separate reliable channels, so this ordering is real.
#define BOAT_NET_EARLY_BOOTSTRAP (2 * (BOAT_NET_MAX_CHECKPOINT / BOAT_NET_PAGE_BYTES + 2))

typedef struct {
    const char *name, *token, *build;
    uint32_t first_sequence; // First outgoing sequence on every channel (wrap tests).
    bool predict; // Run a speculative fleet ahead of the mirror with the own commands.
    // Install the world and enter PLAYING, but hold READY until boat_net_client_ready().
    // A windowed client uses this so the authority does not queue reliable spawn/roster
    // traffic while the client is still opening its window and audio device.
    bool defer_ready;
    // BOAT_LOCATION_COUNT owners indexed by location ID, borrowed for the client's lifetime.
    // The room picks the location; an unready entry fails its bootstrap.
    const BoatWorldResources *resources;
    // A private session's own world (a world pack's), used instead of RESOURCES' entry for the
    // location; NULL otherwise. Hosted rooms ignore it.
    const BoatWorldResources *world;
    // AR6: a private session's world, as its authority's (spawn unused). Requires PREDICT; the
    // host drives it with boat_net_client_command/flush/local_service only.
    BoatNetPrivateSession local;
} BoatNetClientConfig;

typedef enum {
    BOAT_NET_CLIENT_CONNECTING,
    BOAT_NET_CLIENT_HANDSHAKE, // Hello sent.
    BOAT_NET_CLIENT_BOOTSTRAP, // Accepted; assembling the world checkpoint.
    BOAT_NET_CLIENT_PLAYING, // Mirror installed; snapshots and births apply.
    BOAT_NET_CLIENT_REJECTED,
    BOAT_NET_CLIENT_CLOSED,
} BoatNetClientPhase;

typedef enum {
    BOAT_NET_RESET_NONE,
    BOAT_NET_RESET_SENT, // Requested; the authority has not yet queued it.
    BOAT_NET_RESET_WAITING, // Queued, waiting for a clear authored spawn.
} BoatNetResetState;

typedef struct {
    uint64_t snapshots, stale_snapshots, births_applied, births_duplicate, births_held;
    uint64_t births_dropped, bootstraps, bootstrap_failures, resyncs, decode_errors;
    uint64_t early_bootstrap; // Bootstrap messages held until Accept on the control channel.
    uint64_t definition_bytes; // Definition bytes that installed successfully.
    uint64_t stale_packets, input_packets, commands, skipped_commands, pings, pongs;
    uint64_t consistent, inconsistent; // Snapshots whose wake digest matched on arrival.
    uint64_t repaired; // Mismatches later cleared by births.
    double max_mismatch; // Longest repaired mismatch, seconds.
    uint64_t snapshot_resyncs; // Resync requests sent because authoritative state stalled.
    uint64_t resets; // Own resets completed (a new life after a request).
    uint64_t
        resets_dropped; // Requests the authority never queued (rate limit), given up after 1 s.
    double max_reset; // Longest time from a reset request to its new life, seconds.
    // Definition revisions (v14): committed here; announcements refused as invalid (the client
    // does not answer READY and will be dropped); ignored as duplicate or stale.
    uint64_t revisions, revisions_invalid, revisions_ignored;
    uint64_t private_states; // Private state messages installed (L2).
    uint64_t recoveries; // Private recover requests sent (L1).
    uint64_t commits; // Private commit requests sent (L1b).
    uint64_t inspections; // Private inspection texts received whole (L1b).
} BoatNetClientStats;

// A deathmatch event as received, with the roster names of that moment (leavers keep theirs).
typedef struct {
    BoatNetMatchEvent event;
    uint64_t tick;
    double at; // Local receipt time.
    char victim[BOAT_NET_NAME_BYTES + 1], attacker[BOAT_NET_NAME_BYTES + 1];
} BoatNetFeedEntry;

// A race event as received, with the slot's roster name of that moment.
typedef struct {
    BoatNetRaceEvent event;
    uint64_t tick;
    double at; // Local receipt time.
    char name[BOAT_NET_NAME_BYTES + 1];
} BoatNetRaceFeedEntry;

// Eight in-flight snapshot sets cover bounded page reordering. A completed correction
// supersedes older incomplete sets; a partial newer set cannot starve an older complete one.
#define BOAT_NET_COMBAT_SETS 8
typedef struct {
    uint64_t tick;
    BoatNetSnapshot snapshot;
    bool snapshot_received;
    uint8_t count, received; // Compact pages, 1-3, and the bitmask received for this tick.
    uint16_t size; // Sum of the received compact page bytes.
    uint8_t bytes[BOAT_COMBAT_COMPACT_BYTES];
} BoatNetCombatSet;

// The mirror fleet holds the newest authoritative snapshot, rebuilt from a complete checkpoint
// plus births. With prediction, every snapshot or applied birth batch corrects the speculative
// fleet, which each command advances to its target tick; the caller draws that instead.
typedef struct {
    BoatNetTransport transport;
    BoatNetPrivateSession local; // Config: zero for hosted rooms.
    char name[BOAT_NET_NAME_BYTES + 1], token[BOAT_NET_TOKEN_BYTES + 1];
    char build[BOAT_NET_BUILD_BYTES + 1];
    uint32_t first_sequence;
    const BoatWorldResources *resources; // Borrowed per-location owners (see the config).
    const BoatWorldResources *world; // Config: a private session's own; NULL in hosted rooms.
    bool predict, predict_dirty;
    bool defer_ready; // Config: hold the first READY until the caller is ready to service frames.
    bool ready_pending; // The installed world waits for boat_net_client_ready().
    bool ready_sent; // READY has been sent for this session.
    uint32_t ready_checkpoint; // Checkpoint named by the pending READY.
    BoatNetClientPhase phase;
    double started_at;
    double serviced_at, pong_after; // Exclude RTT samples spanning a local loading stall.
    BoatNetReject reject; // Valid when REJECTED.
    uint8_t leave; // Server's leave reason when CLOSED, zero for a transport close.
    // 1: no handshake/world within 10 s, 2: no server message for 5 s,
    // 3: messages arrive but no authoritative state has applied for 10 s,
    // 4: a private session stayed stalled after BOAT_NET_LOCAL_RESYNCS resyncs.
    uint8_t timed_out;
    unsigned local_resyncs; // Private sessions: resyncs since state last applied cleanly.
    BoatNetAccept accept;
    uint32_t epoch;
    unsigned slot;
    BoatNetRoster roster;
    // The room's package definition, installed before its checkpoint. READY waits for both.
    BoatNetDefinitionBegin definition_begin;
    bool defining, room_valid;
    unsigned definition_pages_received;
    bool definition_page_received[BOAT_NET_MAX_DEFINITION / BOAT_NET_PAGE_BYTES];
    uint8_t definition_assembly[BOAT_NET_MAX_DEFINITION];
    BoatRoomDefinition room;
    uint64_t room_digest; // FNV-1a 64 of the encoded definition.
    uint8_t definition_error; // 1 malformed/oversized, 2 checkpoint rules differ.
    // Definition revisions (v14). REVISION is the running one (from Accept, then each commit).
    // An announcement is assembled, validated and staged; the client answers REVISION_READY and
    // switches when the mirror reaches its commit tick, resetting prediction.
    uint32_t revision, revision_seen; // Running; newest announced (older ones are ignored).
    BoatNetRevisionBegin revision_begin;
    bool revising, revision_staged;
    unsigned revision_pages_received;
    uint8_t revision_assembly[BOAT_NET_MAX_DEFINITION];
    BoatRoomDefinition revision_room; // The staged definition, valid while revision_staged.
    uint64_t revision_digest; // Of the staged definition's bytes.
    // Deathmatch rooms: the authority's scoreboard and events, never predicted.
    bool match_valid;
    BoatNetMatchState match;
    BoatNetMatchState result; // The latest finished round's scoreboard, as first announced.
    BoatNetFeedEntry feed[BOAT_NET_MATCH_FEED];
    uint64_t feed_count; // Events ever received; the newest is (count - 1) % ring size.
    // Race rooms: the authority's phase, clock and rows, and its events, never predicted.
    bool race_valid;
    BoatNetRaceState race;
    BoatNetRaceState race_result; // The latest round's rows as its results phase began.
    bool objective_valid; // An ObjectiveState arrived (free rooms with an objective).
    BoatNetObjectiveState objective; // The newest by revision.
    BoatNetRaceFeedEntry race_feed[BOAT_NET_MATCH_FEED];
    uint64_t race_feed_count;
    uint64_t race_go; // Of the newest snapshot: binds the course source and the hold release.
    // Authoritative mirror: valid once PLAYING.
    BoatFleet fleet;
    BoatNetSlotInput inputs[BOAT_FLEET_SLOTS];
    BoatFleetSlot previous[BOAT_FLEET_SLOTS]; // Slots of the snapshot before the newest.
    uint64_t previous_tick;
    uint64_t wake_digest; // Of the newest snapshot.
    bool wake_consistent;
    double heard_at, snapshot_at, mismatch_since, resync_at;
    BoatNetCombatSet combat_sets[BOAT_NET_COMBAT_SETS];
    // Bootstrap assembly.
    BoatNetWorldBegin begin;
    bool assembling;
    unsigned pages_received;
    bool page_received[BOAT_NET_MAX_CHECKPOINT / BOAT_NET_PAGE_BYTES];
    uint8_t assembly[BOAT_NET_MAX_CHECKPOINT];
    // ENet orders each reliable channel independently. One complete checkpoint can arrive
    // before Accept; keep its wire messages bounded until the session epoch is known.
    BoatNetEvent early_bootstrap[BOAT_NET_EARLY_BOOTSTRAP];
    unsigned early_bootstrap_count;
    BoatNetBirth pending[BOAT_NET_PENDING_BIRTHS];
    unsigned pending_count;
    // Sequencing.
    uint32_t sequence[BOAT_NET_CHANNELS];
    uint32_t received[BOAT_NET_CHANNELS];
    bool received_any[BOAT_NET_CHANNELS];
    // Clock estimate and commands.
    double offset; // Estimated server tick minus local seconds times the tick rate.
    bool offset_valid;
    double rtt, ping_at, input_clock;
    unsigned lead; // Ticks ahead of the estimated server tick.
    uint64_t command_tick; // Target tick of the newest command.
    uint32_t command_life;
    unsigned command_count, commands_since_send;
    BoatNetCommand history[BOAT_NET_MAX_COMMANDS]; // Newest last.
    uint32_t reset_request, requests; // Pending reset request ID, and IDs issued.
    bool resetting; // A sent reset request awaits its new life.
    uint32_t reset_life; // The life that request replaces.
    double reset_at; // When it was sent.
    BoatNetClientStats stats;
    BoatPrediction prediction; // Valid once PLAYING when predicting.
    BoatRemoteHistory remotes; // Recent authoritative boat states, for drawing other boats.
    // L2, private sessions: the newest private state (BOAT_NET_PRIVATE_STATE) and its authority
    // tick; size zero before the first. Opaque bytes for the host's rules codec.
    uint8_t private_state[BOAT_NET_PRIVATE_STATE_BYTES];
    // L1b: the newest whole inspection text and the one being assembled (chunks so far).
    char inspection[BOAT_NET_PRIVATE_INSPECTION_BYTES],
        inspection_part[BOAT_NET_PRIVATE_INSPECTION_BYTES];
    size_t inspection_size, assembled_size;
    unsigned assembled_chunks;
    size_t private_state_size;
    uint64_t private_state_tick;
} BoatNetClient;

void boat_net_client_init(BoatNetClient *client, BoatNetTransport transport,
    const BoatNetClientConfig *config, double now);
// Send the READY held by config.defer_ready. True when the session is ready; false before a
// world is installed (or if it is still joining). Safe to call more than once.
bool boat_net_client_ready(BoatNetClient *client);
// Handle waiting messages and, while playing, generate one command per local 120 Hz tick from
// INPUT (INACTIVE asks the authority to neutralize the controls). False once rejected or closed.
bool boat_net_client_service(BoatNetClient *client, double now, BoatInput input, bool inactive);
// Optional local target controller: converts thrust to ordinary wire rates per predicted tick.
// Requires prediction; INPUT steering and INACTIVE keep their ordinary meanings.
bool boat_net_client_service_thrust(
    BoatNetClient *client, double now, BoatInput input, bool inactive, float thrust_target);
// As above, with optional absolute wheel target; NAN keeps INPUT's steering rate.
bool boat_net_client_service_targets(BoatNetClient *client, double now, BoatInput input,
    bool inactive, float thrust_target, float steering_target);
// AR6 private session (config.local): the host addresses each command to the authority tick it
// will grant. TICK must follow the previous command (or the mirror's tick); the target-derived
// rates come from the predicted boat at TICK - 1, as solo derives them from its boat, at full
// precision. Records and predicts the command; sends nothing. False when the client has no boat,
// the tick is out of order or the prediction is not at TICK - 1.
bool boat_net_client_command(BoatNetClient *client, uint64_t tick, BoatInput input,
    float thrust_target, float steering_target);
// Send the commands recorded since the last flush as one private batch (at most
// BOAT_NET_MAX_COMMANDS). False when there are too many or the transport refused it.
bool boat_net_client_flush(BoatNetClient *client);
// Handle waiting messages and correct the prediction once. Stall resync, wake-mismatch resync and
// the prediction hold count granted ticks (the newest commanded tick), never elapsed time; there
// is no peer timeout, snapshot-silence close or ping. NOW only bounds startup
// (BOAT_NET_HANDSHAKE_TIMEOUT). False once rejected, closed or timed out joining.
bool boat_net_client_local_service(BoatNetClient *client, double now);
// L1: at the frame boundary TICK (the authority's tick, the prediction's too), ask the authority to
// recover the own boat, and predict POSE: the same recovery the authority's rules adapter makes
// from the voyage state this client last received. False (nothing sent) when the client has no
// boat, the prediction is not at TICK or the transport refused the request.
bool boat_net_client_private_recover(BoatNetClient *client, uint64_t tick, Boat pose);
// L1b, private sessions only: ask the authority's rules adapter for its inspection text; the
// newest whole text is kept in INSPECTION (stats.inspections counts them). False when it could not
// be sent.
bool boat_net_client_private_inspect(BoatNetClient *client);
// L1b, private sessions only: between frames, when the prediction stands at TICK (the authority's
// tick), ask the authority to install REVISION with CHANGE, and predict what the authority's
// adapter will report in PREDICTED (the boat when it moved, the scene when it changed) in the
// mirror and prediction. False when it could not be sent.
bool boat_net_client_private_commit(BoatNetClient *client, uint64_t tick, uint32_t revision,
    uint8_t change, const BoatNetCommitResult *predicted);
// L1: the storm the private world's water carries now, in the mirror and the prediction, as the
// authority's rules adapter reported it in private state.
void boat_net_client_private_storm(BoatNetClient *client, BoatStorm storm);
// Ask the authority for a new life at a safe spawn (menu action or held Backspace).
void boat_net_client_request_reset(BoatNetClient *client);
// Progress of the latest reset request; SECONDS (may be NULL) receives its age.
BoatNetResetState boat_net_client_reset_state(
    const BoatNetClient *client, double now, double *seconds);
// Graceful leave.
void boat_net_client_leave(BoatNetClient *client);
bool boat_net_client_stale(const BoatNetClient *client, double now);
// The client's own slot, or NULL before the baseline or while it has no boat.
const BoatFleetSlot *boat_net_client_own(const BoatNetClient *client);
// Estimated current authoritative tick (fractional), or the mirror's before a clock estimate.
double boat_net_client_server_tick(const BoatNetClient *client, double now);
// The fleet to draw: the speculative one when predicting, else the mirror.
const BoatFleet *boat_net_client_view(const BoatNetClient *client);
// The installed room definition, or NULL before it validates. Read-only for the caller; it
// changes in place when a definition revision commits, so read it each frame.
const BoatRoomDefinition *boat_net_client_room(const BoatNetClient *client);
// The installed definition's revision (the room's first is 1); zero before the Accept.
uint32_t boat_net_client_revision(const BoatNetClient *client);
// Text for a rejection or close, for the console.
const char *boat_net_client_failure(const BoatNetClient *client);

#endif
