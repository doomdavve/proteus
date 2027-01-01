#ifndef WAKE_PILOT_TRIAL_H
#define WAKE_PILOT_TRIAL_H

// PW1 of docs/PIP_TAKES_THE_WHEEL_PLAN.md, a trial: Pip sails between Saltvika and Grytholmen in
// fast time, or the crossing is cut. It steers through the local authority's scripted helm, one
// command for each tick, so the boat behaves the same at any rate. No drawing, input or files.
#include "core/boat_route_search.h"
#include "session/boat_calls.h"
#include "session/boat_session.h"
#include "wake_velocity/wake_velocity_local.h"

#define WAKE_PILOT_POINTS 256
#define WAKE_PILOT_SECONDS 18.0f // What a crossing should take, by default.
#define WAKE_PILOT_LEAD 2.5f // Seconds at normal speed before time speeds up.

typedef enum { WAKE_PILOT_FAST = 1, WAKE_PILOT_CUT } WakePilotWay;

typedef struct {
    bool open, active;
    BoatRouteChart *chart;
    const BoatWorld *world; // Borrowed, as are the quays.
    const BoatVisitorQuay *ends[2], *to; // Saltvika's and Grytholmen's, and where it is going.
    BoatVec2 track[WAKE_PILOT_POINTS];
    float along[WAKE_PILOT_POINTS]; // Metres to each point.
    unsigned count;
    float done; // Metres along the track; only grows.
    float cruise, wanted; // Metres a second; seconds for a crossing.
    float rate; // Simulated seconds for each real one.
    double tick_ms; // What one tick costs, smoothed.
    BoatLocalScript script;
    // For the report.
    double real, simulated, frame_sum, frame_worst;
    float fastest, peak_roll, length;
    unsigned frames, landings;
} WakePilot;

// Prepare for WORLD. False when either village has no quay or the chart cannot be built.
bool wake_pilot_open(
    WakePilot *pilot, const BoatCalls *calls, const BoatWorld *world, float wanted);
void wake_pilot_close(WakePilot *pilot);
// Whither from POSITION: away from the village that it is near, or else on to the last one.
const BoatVisitorQuay *wake_pilot_bound(const WakePilot *pilot, BoatVec2 position);
// Find the way from BOAT for a hull that cruises at CRUISE m/s. False when there is none.
bool wake_pilot_start(
    WakePilot *pilot, const Boat *boat, const BoatHandling *handling, float cruise, double time);
void wake_pilot_stop(WakePilot *pilot);
float wake_pilot_left(const WakePilot *pilot); // Metres.
// Off the quay it was bound for, where the cut ends too: tying up is the player's.
bool wake_pilot_there(const WakePilot *pilot, const Boat *boat);
// The helm for one tick.
BoatInput wake_pilot_helm(WakePilot *pilot, const Boat *boat);
// Before a frame of SECONDS: the rate to run it at. BUDGET_MS bounds the time spent on ticks.
float wake_pilot_rate(WakePilot *pilot, double seconds, double budget_ms);
// After it: TICKS took PHYSICS_MS.
void wake_pilot_note(
    WakePilot *pilot, const Boat *boat, double seconds, unsigned ticks, double physics_ms);
// A cruising speed for the boat that the player has.
float wake_pilot_cruise(const BoatCalls *calls);

#endif
