#ifndef PROTEUS_BOAT_CARGO_VIEW_H
#define PROTEUS_BOAT_CARGO_VIEW_H

#include "core/boat_cargo.h"
#include "core/boat_model.h"
#include "core/boat_water.h"
#include "core/boat_world.h"
#include "render/renderer3d.h"
#include "render/waterfront.h"
#include "render/waterfront_lighting.h"

// Append a vertical landing decal clipped to actual receiver triangles. Start OUT with
// boat_model_begin; do not pass OUT as RECEIVERS. Geometry is caller-owned and bounded.
// REST_WATER optionally displaces only intersecting rest-water triangles with the same
// vertex samples/fade as the GPU near patch. NULL uses receiver vertices exactly (CPU/solids).
// FOCUS is renderer X/Z; fading is irrelevant when REST_WATER is NULL.
// MASK is a diagnostic colour; alpha zero selects darkened receiver albedo instead.
bool boat_cargo_decal(BoatModel *out, const Mesh3D *receivers, BoatVec3 cargo,
    const BoatWater *rest_water, double now, BoatVec2 focus, BoatColor mask);

// What the cargo view reads of a work session; borrowed for one call.
typedef struct {
    const BoatCargoSandbox *sandbox;
    const Boat *boat;
    const BoatWorld *world;
    uint64_t tick;
    bool crane_view; // false: the camera follows the boat (helm).
} BoatCargoView;

// One evaluated mesh for both renderers (sites, boat boxes, crate, straps, berth outlines),
// relative to the first site's berth and returned with the origin added back. The result is the
// number of leading triangles that receive the landing decal (everything before the crate).
size_t boat_cargo_view_scene(const BoatCargoView *v, BoatModel *m);
// The crane or helm camera; mapped locations pull the eye in until the line of sight is clear.
View3D boat_cargo_view_camera(const BoatCargoView *v, const WaterfrontScenery *scenery);
// A small finite water patch around the boat for the non-GPU harness views.
void boat_cargo_view_water(const BoatCargoView *v, BoatModel *m);

// LIGHT with the work solids' and landing decal's ambient floor applied: cpu_ambient becomes at
// least .8 * clamp(window_light) while every other field, including cpu_tint and the sun, is
// unchanged. The floor follows shared occupied/night intensity, so day (window_light 0) is
// bit-identical and night keeps its tint. Returned by value; the argument is not modified.
WaterfrontLighting boat_cargo_view_work_lighting(WaterfrontLighting light);
// COLOR of the flat triangle ABC under LIGHT (from boat_cargo_view_work_lighting): the CPU
// flat-material frame policy, which both GPU renderers use for the work solids.
BoatColor boat_cargo_view_lit(
    const WaterfrontLighting *light, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color);

// The crewed dinghy, with an optional parcel on the forward bench.
void boat_cargo_view_dinghy(BoatModel *m, const Boat *boat, double time, bool parcel);

// The fishing boat carries its parcel on the aft locker.
void boat_cargo_view_fishing(BoatModel *m, const Boat *boat, double time, bool parcel);

// Append WORKBOAT with nobody in it, moored at BOAT's pose, to what M already holds.
void boat_cargo_view_moored(BoatModel *m, const Boat *boat, const BoatCargoWorkboat *workboat);

// The WORKBOAT the player sails in place of their own boat (NULL: none), with a PARCEL tied behind
// the cabin of either, as the whole mesh M in renderer coordinates.
void boat_cargo_view_boat(
    BoatModel *m, const Boat *boat, const BoatCargoWorkboat *workboat, bool parcel);

#endif
