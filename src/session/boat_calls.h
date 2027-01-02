#ifndef PROTEUS_BOAT_CALLS_H
#define PROTEUS_BOAT_CALLS_H

// Calling at the places of a generated world: physical mooring at visitors' quays (with legacy
// proximity fallback for places without dock/wharf geometry), and letting a package with
// objective.places say who is there. No drawing, input or files.
#include "core/boat.h"
#include "core/boat_explored.h"
#include "core/boat_generated_world.h"
#include "core/boat_quay.h"
#include "core/boat_rocked.h"
#include "plugins/boat_plugin_revision.h"
#include "plugins/boat_plugin_state.h"

#define BOAT_CALLS_PLACES 32
#define BOAT_CALLS_STILL 1.0f // Metres a second or less...
#define BOAT_CALLS_SECONDS 1.0 // ...for this long.
#define BOAT_CALLS_RESCUE_SECONDS 3.0
#define BOAT_CALLS_LEAP .4 // Seconds clear of the water that the package hears of...
#define BOAT_CALLS_SETTLE 1.5 // ...so long after she came down, unless she has gone over by then.
#define BOAT_CALLS_ABOARD "aboard" // The HUD row of what lies in the boat.
#define BOAT_CALLS_BYTES (BOAT_PLUGIN_STATE_BYTES + 4096)
#define BOAT_CALLS_QUAY 25.0f // Metres from where the residents walk that are beside the place.
#define BOAT_CALLS_AWAY 20.0f // Metres outside either that end a call.

typedef enum {
    BOAT_MOOR_FREE, // Sailing freely; not ready to moor.
    BOAT_MOOR_READY, // Slowly alongside a visitor quay within tolerances -> E MOOR.
    BOAT_MOOR_GREETING, // Tied up, engine off, ropes on, greeter walking over.
    BOAT_MOOR_TIED, // Tied up, greeter arrived, talk available until explicit cast-off.
} BoatMoorState;

typedef struct {
    const BoatPluginRevision *revision; // Borrowed; NULL when nobody is there to talk.
    const BoatGeneratedWorld *world; // Borrowed.
    BoatPluginPlace places[BOAT_CALLS_PLACES];
    struct {
        BoatVec2 position; // Simulation X/Z.
        float radius;
    } circles[BOAT_CALLS_PLACES];
    unsigned place_count;
    int homes[BOAT_CAST_PEOPLE]; // Of the package's cast, by index into PLACES, or -1.
    BoatCastView cast;
    // Of those with hours, who and what is in, as bits. They come and go where the player does not
    // see it, but for the first time and after a night ashore.
    uint64_t people_in[(BOAT_CAST_PEOPLE + 63) / 64], things_in[(BOAT_CAST_THINGS + 63) / 64];
    bool hours_kept;
    BoatPlaceStanding standings[BOAT_CALLS_PLACES]; // Of PLACES, by index.
    BoatPluginObjective objective;
    BoatPluginEvent events[BOAT_PLUGIN_EVENTS];
    unsigned event_count;
    int64_t sequence;
    double seconds, still; // Played, and lain still beside NEAR.
    double air, flown; // Seconds and metres since the boat left the water.
    double leap; // Metres of the longest leap yet to be told...
    double down; // ...and seconds since she came down from it.
    bool capsized;
    bool rescue, anchored, returned; // Local story, a safe landing, and waiting to sail again.
    bool call_again; // Explicit request to go ashore after returning.
    BoatVec2 anchor;
    float heading;
    int anchor_place; // Index into PLACES for ANCHOR, or -1.
    double wreck; // Active seconds since capsize.
    char radio[BOAT_PLUGIN_RADIO_TEXT]; // Said, and not yet taken by boat_calls_radio.
    unsigned changes; // Advances when there is something new to keep.
    int near, at; // The place beside the boat and the one called at, or -1.
    bool eager; // Set by the caller after the start: go ashore at once at every call.
    bool open; // The menu is on the screen.
    unsigned selected;
    // LV1: physical visitor quays and mooring state.
    BoatVisitorQuay quays[BOAT_QUAYS_MAX];
    unsigned quay_count;
    BoatMoorState moor;
    int ready_quay, moored_quay; // Indices into QUAYS, or -1.
    BoatVec2 ready_pos, moor_pos;
    float ready_heading, moor_heading;
    double greet_elapsed, greet_duration;
    int greeter_cast; // Index into cast->people when a named person greets, or -1.
    double cast_off_cooldown;
    int cast_off_quay; // Quay index suppressed during brief cast-off cooldown, or -1.
    double throttle_hint; // Seconds left to highlight CAST OFF after throttle while tied up.
    // LV3: world clock persistence (FAV3) and pending overnight rorbu sleep request.
    uint64_t world_tick;
    bool world_tick_set;
    BoatPluginSleep sleep;
} BoatCalls;

// Start with the package REVISION in WORLD, which must outlive CALLS' use. False with DIAGNOSTIC
// when it cannot start; the game goes on without it.
bool boat_calls_start(BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, BoatPluginDiagnostic *diagnostic);
// Resolve and validate physical visitor quays for WORLD's inhabited places. Without this call
// (or for places that have no usable dock/wharf geometry), places use the legacy proximity rules.
unsigned boat_calls_bind_world(BoatCalls *calls, const BoatWorld *world);
// Once after the start or boat_calls_decode: the package tells what the world shows of the player's
// standing, which no record keeps.
void boat_calls_begin(BoatCalls *calls);
// Everything that outlives the session: the package's state, its notebook, its clock and optional
// safe landing. Zero when OUT is too small.
size_t boat_calls_encode(const BoatCalls *calls, unsigned char *out, size_t capacity);
// Take such a record over after boat_calls_start, through the package's migrate when it has a newer
// state version. False, changing nothing, when that cannot be done.
bool boat_calls_decode(BoatCalls *calls, const unsigned char *bytes, size_t size);
// Legacy proximity update (used when boat_calls_bind_world has not been called).
void boat_calls_update(BoatCalls *calls, BoatVec2 position, float speed, BoatMotionState motion,
    const BoatExplored *explored, double seconds);
// Physical mooring + legacy fallback update with full boat pose, handling and world time.
void boat_calls_update_pose(BoatCalls *calls, const Boat *boat, const BoatHandling *handling,
    const BoatWorld *world, const BoatExplored *explored, double seconds, double world_time);
// Test the player's distance to the last convoy poses. At most one boat.near per update: then true.
bool boat_calls_meet(BoatCalls *calls, const Boat *player, const BoatCastAfloat *afloat);
// On a new call or mooring, keep a safe landing. On load or rescue, try it with the requested hull.
// BOAT already holds the reset launch to keep if the quay is no longer clear.
void boat_calls_land(BoatCalls *calls, const Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, double time);
void boat_calls_return(BoatCalls *calls, Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, double time);
// True while physically tied up at a visitor quay (GREETING or TIED).
bool boat_calls_moored(const BoatCalls *calls);
// Write CALLS' mooring pin state into HANDLING (shared by local authority and prediction).
void boat_calls_sync_handling(const BoatCalls *calls, BoatHandling *handling);
// After a successful hull swap, dismiss the talk panel and update the pin and saved landing.
void boat_calls_reseat(BoatCalls *calls, BoatVec2 position, float heading);
// Note that the player pressed throttle while moored (briefly highlights CAST OFF).
void boat_calls_note_throttle(BoatCalls *calls);
// Name of the village ready to moor at or currently moored at (even while greeting/returned).
const char *boat_calls_moor_place(const BoatCalls *calls);
// Frame-borrowed mooring view for CPU and GPU scene evaluators.
BoatMooringView boat_calls_mooring_view(
    const BoatCalls *calls, float hull_length, float hull_beam, float hull_freeboard);
// What lies in the boat, or NULL.
const BoatPluginHud *boat_calls_aboard(const BoatCalls *calls);
// The boat the package wants the player in, or NULL for the player's own.
const BoatSceneWorkBoat *boat_calls_boat(const BoatCalls *calls);
// It cannot be had here: the player stays in the boat ID (NULL or "": the own one), and the
// package hears boat.refused.
void boat_calls_refuse_boat(BoatCalls *calls, const char *id);
// Whom the player's wake has rocked or spared, all in one batch.
void boat_calls_rocked(BoatCalls *calls, const BoatRockedNews *news, unsigned count);
// What each place makes of the player. Borrowed from CALLS, until its next update or input.
BoatStandings boat_calls_standings(const BoatCalls *calls);
// Who and what the package has put into the world. Borrowed as the standings.
BoatCastView boat_calls_cast(const BoatCalls *calls);
// The hour the package wants the light to have; not held: the world's own.
BoatHourWish boat_calls_hour(const BoatCalls *calls);
// Track the world's simulation clock tick for context.hour and FAV3 persistence.
// When MARK_CHANGED is true, bumps CALLS->changes so the next boat_calls_keep writes it.
void boat_calls_set_world_tick(BoatCalls *calls, uint64_t tick, bool mark_changed);
// Pending one-shot day.sleep request from the package: true once, writing OUT, unless an authored
// light hold (hour.held) is active.
bool boat_calls_take_sleep(BoatCalls *calls, BoatPluginSleep *out);
// Advance CURRENT_TICK forward to TARGET_HOUR (e.g. BOAT_MORNING_HOUR), recording it on CALLS.
// Returns false without advancing when an authored light hold (hour.held) is active.
bool boat_calls_advance_morning(
    BoatCalls *calls, uint64_t current_tick, float target_hour, uint64_t *next_tick);
// What the package has for the boat's radio since the last time: true once, with the text in OUT.
bool boat_calls_radio(BoatCalls *calls, char out[BOAT_PLUGIN_RADIO_TEXT]);
// The menu of the place called at, open or not, or NULL.
const BoatPluginQuay *boat_calls_quay(const BoatCalls *calls);
const char *boat_calls_place(const BoatCalls *calls); // Its name, or NULL.
// The package's line NAME in that language, with ARG for {1}. False when it has none that fits.
bool boat_calls_line(
    const BoatCalls *calls, const char *name, const char *arg, char *out, size_t size);
// Why Pip may not steer now, or NULL.
const char *boat_calls_pilot_held(const BoatCalls *calls);
const char *boat_calls_language(const BoatCalls *calls); // That they speak: "en", "sv" and so on.

typedef struct {
    bool toggle, back, up, down, confirm, cast_off;
} BoatCallsInput;
// True when the mooring action or open menu took the input, which then must not steer the boat.
bool boat_calls_input(BoatCalls *calls, BoatCallsInput input);

#endif
