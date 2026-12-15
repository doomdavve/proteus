#ifndef PROTEUS_BOAT_WORLD_CHECK_H
#define PROTEUS_BOAT_WORLD_CHECK_H

// G5g: one check that the CPU renderer, the GPU renderer, collision and the life scene agree on a
// generated world. It reads a world and the data built from it, never an accessor, so it serves a
// compiled bake, a run-time snapshot and (G5h) a pack that was just loaded. It allocates nothing,
// reads no file and never waits for time: voyages are sampled at fixed ticks.
#include "core/boat_generated_world.h"
#include "core/boat_work.h"
#include "core/boat_world.h"

#include <stddef.h>
#include <stdint.h>

// "Agreement" means the parts do not contradict each other. It is not the generator's margin:
//                                          this check          the coast-atlas bake targets
//  starts, spawn, places (centre point)    BOAT_START_CLEARANCE (6 m)   18 m for places' fronts and
//                                                              sites (12 m hull radius + 6 m shore)
//  berth hulls                             0 m, 5 x 3 grid     0.3 m to any shore edge
//  travelling hulls (services, traffic)    0 m, 5 x 3 grid     the hull swept on the baked water
//  centrelines beyond the aprons           6 m                 11 m
// A hull that touches the shore without crossing it passes here. The 6 m centreline rule
// (BOAT_WORLD_ROUTE_CLEARANCE) is waived within BOAT_WORLD_APRON_RANGE of a service's first
// position or one of its calls, where docking arcs approach the shore; closed traffic routes are
// held to hulls only. The bake's margins are stated in docs/PROCEDURAL_WORLD_PLAN.md and checked
// only by the bake itself.
#define BOAT_WORLD_ROUTE_CLEARANCE 6.0f
#define BOAT_WORLD_APRON_RANGE 150.0
// Drawn water after the navigation water is sea below solid decks. Each such triangle must be flat
// sea facing up inside the map, and overlap neither navigable water nor (with a pack) terrain by
// more than BOAT_WORLD_DECK_OVERLAP metres; with a pack, a structure stands above its centre.
#define BOAT_WORLD_DECK_TRIANGLES 1024
#define BOAT_WORLD_DECK_OVERLAP .001
#define BOAT_WORLD_PLACES 32 // Places a world may list.
#define BOAT_WORLD_BOUNDS_MARGIN 2.0f // Metres beyond the drawn extent that items may lie.
#define BOAT_WORLD_SAMPLE_TICKS 60 // Voyage sampling interval.
#define BOAT_WORLD_TRAFFIC_STEP 2.0 // Seconds between samples of a closed route.

// What a triangle list holds: how many, where, and a hash of every vertex position in order.
typedef struct {
    size_t triangles;
    BoatVec3 min, max;
    uint64_t hash;
    bool finite;
} BoatWaterFingerprint;

// The first COUNT triangles of MESH (clamped to its size).
BoatWaterFingerprint boat_water_fingerprint(const Mesh3D *mesh, size_t count);
// The same for unindexed sources: three vertices of three floats per triangle, as the GPU keeps
// them. Equal geometry gives equal fingerprints in either form.
BoatWaterFingerprint boat_water_fingerprint_positions(const float *xyz, size_t triangles);

typedef struct {
    const BoatWorldResources *resources; // Ready, for a generated map.
    // The loaded scenery pack's description (boat_scenery_of), or NULL to skip its checks.
    const BoatMapDescription *scenery;
    // The water each renderer draws. The CPU one is boat_water_render_map(map)->mesh; the GPU one
    // is the unindexed source it uploaded, GPU_TRIANGLES triangles. NULL skips the check; with
    // both NULL the deck sea of the world's own water surface is still checked.
    const Mesh3D *cpu_water;
    const float *gpu_water_xyz;
    size_t gpu_water_triangles;
    // Bounds the check, in boat_work.h's units; NULL: no bound. Once it is over the check stops,
    // reports "work" for the item and has not judged the rest.
    BoatWork *work;
} BoatWorldCheckInput;

#define BOAT_WORLD_VIOLATION_TEXT 160
typedef struct {
    const char *check; // Stable name of the failed rule, such as "berth_hull".
    char item[40]; // Which item: an ID or "[index]"; "" for the world.
    char text[BOAT_WORLD_VIOLATION_TEXT]; // The values, with their size.
} BoatWorldViolation;

// Run every check. Returns the number of violations found; writes the first CAPACITY of them to
// OUT (which may be NULL with CAPACITY 0). Zero means the world agrees with itself.
size_t boat_world_check(const BoatWorldCheckInput *input, BoatWorldViolation *out, size_t capacity);

#endif
