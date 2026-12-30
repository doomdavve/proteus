#ifndef PROTEUS_BOAT_CALLS_H
#define PROTEUS_BOAT_CALLS_H

// Calling at the places of a generated world: notices a boat that lies still by one, and lets a
// package with objective.places say who is there. No drawing, input or files.
#include "core/boat.h"
#include "core/boat_explored.h"
#include "core/boat_generated_world.h"
#include "core/boat_rocked.h"
#include "plugins/boat_plugin_revision.h"
#include "plugins/boat_plugin_state.h"

#define BOAT_CALLS_PLACES 32
#define BOAT_CALLS_STILL 1.0f // Metres a second or less...
#define BOAT_CALLS_SECONDS 1.0 // ...for this long.
#define BOAT_CALLS_RESCUE_SECONDS 3.0
#define BOAT_CALLS_LEAP .4 // Seconds clear of the water that a parcel notices.
#define BOAT_CALLS_ABOARD "aboard" // The HUD row of what lies in the boat.
#define BOAT_CALLS_BYTES (BOAT_PLUGIN_STATE_BYTES + 4096)
#define BOAT_CALLS_QUAY 25.0f // Metres from where the residents walk that are beside the place.
#define BOAT_CALLS_AWAY 20.0f // Metres outside either that end a call.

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
    BoatPlaceStanding standings[BOAT_CALLS_PLACES]; // Of PLACES, by index.
    BoatPluginObjective objective;
    BoatPluginEvent events[BOAT_PLUGIN_EVENTS];
    unsigned event_count;
    int64_t sequence;
    double seconds, still; // Played, and lain still beside NEAR.
    double air; // Seconds since the boat left the water; negative once told.
    bool capsized;
    bool rescue, anchored, returned; // Local story, a safe landing, and waiting to sail again.
    bool call_again; // Explicit request to go ashore after returning.
    BoatVec2 anchor;
    float heading;
    double wreck; // Active seconds since capsize.
    char radio[BOAT_PLUGIN_RADIO_TEXT]; // Said, and not yet taken by boat_calls_radio.
    unsigned changes; // Advances when there is something new to keep.
    int near, at; // The place beside the boat and the one called at, or -1.
    bool eager; // Set by the caller after the start: go ashore at once at every call.
    bool open; // The menu is on the screen.
    unsigned selected;
} BoatCalls;

// Start with the package REVISION in WORLD, which must outlive CALLS' use. False with DIAGNOSTIC
// when it cannot start; the game goes on without it.
bool boat_calls_start(BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, BoatPluginDiagnostic *diagnostic);
// Once after the start or boat_calls_decode: the package tells what the world shows of the player's
// standing, which no record keeps.
void boat_calls_begin(BoatCalls *calls);
// Everything that outlives the session: the package's state, its notebook, its clock and optional
// safe landing. Zero when OUT is too small.
size_t boat_calls_encode(const BoatCalls *calls, unsigned char *out, size_t capacity);
// Take such a record over after boat_calls_start, through the package's migrate when it has a newer
// state version. False, changing nothing, when that cannot be done.
bool boat_calls_decode(BoatCalls *calls, const unsigned char *bytes, size_t size);
// SECONDS of play with the boat at POSITION. EXPLORED may be NULL: then everything is seen.
void boat_calls_update(BoatCalls *calls, BoatVec2 position, float speed, BoatMotionState motion,
    const BoatExplored *explored, double seconds);
// On a new call, keep a safe landing. On load or rescue, try it with the requested hull.
// BOAT already holds the reset launch to keep if the quay is no longer clear.
void boat_calls_land(BoatCalls *calls, const Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, double time);
void boat_calls_return(BoatCalls *calls, Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, double time);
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
// What the package has for the boat's radio since the last time: true once, with the text in OUT.
bool boat_calls_radio(BoatCalls *calls, char out[BOAT_PLUGIN_RADIO_TEXT]);
// The menu of the place called at, open or not, or NULL.
const BoatPluginQuay *boat_calls_quay(const BoatCalls *calls);
const char *boat_calls_place(const BoatCalls *calls); // Its name, or NULL.
const char *boat_calls_language(const BoatCalls *calls); // That they speak: "en", "sv" and so on.

typedef struct {
    bool toggle, back, up, down, confirm;
} BoatCallsInput;
// True when the open menu took the input, which then must not steer the boat.
bool boat_calls_input(BoatCalls *calls, BoatCallsInput input);

#endif
