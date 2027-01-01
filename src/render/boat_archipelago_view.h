#ifndef PROTEUS_BOAT_ARCHIPELAGO_VIEW_H
#define PROTEUS_BOAT_ARCHIPELAGO_VIEW_H

#include "core/boat_archipelago.h"
#include "core/boat_view_state.h"
#include "render/waterfront_scene.h"

// Morning (09:00) at session time zero; one artistic day per BOAT_DAY_SECONDS (1440 s).
// No retained state: pause and direct/backward seeks follow the displayed simulation time.
BoatViewProps boat_archipelago_lighting(double time);

// How quiet the archipelago villages are at LIGHTING's time of day: 0 by day, 1 at deep night.
// Zero when LIGHTING carries no night clock or dusk phase (e.g. zero-initialized test frames).
float boat_archipelago_night_quiet(const WaterfrontLighting *lighting);

// Append residential panes (WORLD must be non-NULL) with the same glass, occupancy and clock blend
// as Outer.
void boat_archipelago_windows_evaluate(
    const BoatGeneratedWorld *world, WaterfrontSceneFrame *frame);

// Append warm glowing overlays on lit village rorbu/stilt-cabin sashes at dusk and night.
// Discovers sash panes once per loaded scenery generation; emits nothing in daytime.
void boat_archipelago_rorbu_windows_evaluate(
    const BoatGeneratedWorld *world, WaterfrontSceneFrame *frame);

// Append dusk-to-dawn lantern panes after the caller selects the frame lighting.
// A slow rotating brightness pattern suggests a turning lens, without volumetric beams.
void boat_archipelago_lanterns_evaluate(
    const BoatGeneratedWorld *world, double time, WaterfrontSceneFrame *frame);

// The unwrapped hour of the archipelago's own clock at session TIME.
double boat_archipelago_hour(double time);

// The wind of a generated world at HOUR (any day's) in renderer coordinates, metres per second:
// what the villages' smoke, washing and flags show, for the boat's flag too. A light breeze by day,
// next to nothing from 21:00 to 05:00. Zero elsewhere. It moves no boat.
BoatVec3 boat_archipelago_breeze(const BoatWorldDefinition *location, double hour);

// A flag of SIZE metres at TOP of its pole, in renderer coordinates. It streams or hangs in
// FRAME's breeze and the small gusts of boat_flag_wind as far as the boat's simulated flag does.
// COLORS as in BoatCastFlag; an edge in the colour of the field is no edge.
void boat_archipelago_flag(WaterfrontSceneFrame *frame, BoatVec3 top, float size,
    const BoatColor colors[BOAT_CAST_FLAG_COLORS], uint32_t seed, double time);

typedef struct {
    BoatVec3 position; // Simulation coordinates, before renderer reflection.
    float heading;
    bool walking;
} BoatArchipelagoResidentPose;

// Constant-speed return trip with a pause at each destination, stateless under seeks.
BoatArchipelagoResidentPose boat_archipelago_resident_pose(
    const BoatArchipelagoResident *resident, double time);

// Append native local boats, birds and shore residents to the caller's scene snapshot.
// Pure simulation-time evaluation; CPU, GPU, reflections and shadows share these poses.
// WORLD is the snapshot the scene belongs to (boat_generated_world of the map); every list is read
// from it, so a second world draws its own berths, vessels, residents, gulls and lights.
// SALTVIK is the borrowed view at this tick. NULL leaves out the pilot and its props.
// Residents near one of the STANDINGS look up sooner the better it knows the player.
void boat_archipelago_evaluate(const BoatGeneratedWorld *world, BoatWater water, double time,
    BoatVec3 player, BoatVec3 velocity, const Saltvik *saltvik, BoatStandings standings,
    const BoatCastView *cast, WaterfrontSceneFrame *frame);

// Append visitors' quay bollards, hanging fenders, readable blue/white sign, active mooring ropes
// and walking greeter to FRAME (shared by CPU and GPU renderers).
void boat_archipelago_moorings_evaluate(const BoatMooringView *mooring, const BoatCastView *cast,
    const Boat *player_boat, double time, WaterfrontSceneFrame *frame);

#endif
