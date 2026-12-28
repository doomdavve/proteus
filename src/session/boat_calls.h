#ifndef PROTEUS_BOAT_CALLS_H
#define PROTEUS_BOAT_CALLS_H

// Calling at the places of a generated world: notices a boat that lies still by one, and lets a
// package with objective.places say who is there. No drawing, input or files.
#include "core/boat_explored.h"
#include "core/boat_generated_world.h"
#include "plugins/boat_plugin_revision.h"
#include "plugins/boat_plugin_state.h"

#define BOAT_CALLS_PLACES 32
#define BOAT_CALLS_STILL 1.0f // Metres a second or less...
#define BOAT_CALLS_SECONDS 1.0 // ...for this long.
#define BOAT_CALLS_AWAY 20.0f // Metres outside the place's circle that end a call.

typedef struct {
    const BoatPluginRevision *revision; // Borrowed; NULL when nobody is there to talk.
    BoatPluginPlace places[BOAT_CALLS_PLACES];
    struct {
        BoatVec2 position; // Simulation X/Z.
        float radius;
    } circles[BOAT_CALLS_PLACES];
    unsigned place_count;
    BoatPluginObjective objective;
    BoatPluginEvent events[BOAT_PLUGIN_EVENTS];
    unsigned event_count;
    int64_t sequence;
    double seconds, still; // Played, and lain still beside NEAR.
    int near, at; // The place beside the boat and the one called at, or -1.
    bool eager; // Set by the caller after the start: go ashore at once at every call.
    bool open; // The menu is on the screen.
    unsigned selected;
} BoatCalls;

// Start with the package REVISION in WORLD. False with DIAGNOSTIC when it cannot start; the game
// goes on without it.
bool boat_calls_start(BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, BoatPluginDiagnostic *diagnostic);
// SECONDS of play with the boat at POSITION. EXPLORED may be NULL: then everything is seen.
void boat_calls_update(
    BoatCalls *calls, BoatVec2 position, float speed, const BoatExplored *explored, double seconds);
// The menu of the place called at, open or not, or NULL.
const BoatPluginQuay *boat_calls_quay(const BoatCalls *calls);
const char *boat_calls_place(const BoatCalls *calls); // Its name, or NULL.

typedef struct {
    bool toggle, back, up, down, confirm;
} BoatCallsInput;
// True when the open menu took the input, which then must not steer the boat.
bool boat_calls_input(BoatCalls *calls, BoatCallsInput input);

#endif
