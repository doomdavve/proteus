#ifndef PROTEUS_BOAT_WORLD_CHECK_H
#define PROTEUS_BOAT_WORLD_CHECK_H

// G5g: one check that the CPU renderer, the GPU renderer, collision and the life scene agree on a
// generated world. It reads a world and the data built from it, never an accessor, so it serves a
// compiled bake, a run-time snapshot and (G5h) a pack that was just loaded. It allocates nothing,
// reads no file and never waits for time: voyages are sampled at fixed ticks.
#include "core/boat_generated_world.h"
#include "core/boat_world.h"

#include <stddef.h>
#include <stdint.h>

// Clearances, in metres, the check asks of the navigable water (collision queries with BoatMap):
//  - starts, spawn and places: BOAT_START_CLEARANCE, the routing radius of player craft. The
//    generator keeps its masks 12 m from shore and its places 18 m (docs/PROCEDURAL_WORLD_PLAN.md).
//  - berth and travelling hulls: 0, every hull outline sample (5 x 3 grid) is water; the generator
//    sweeps hull rectangles against the baked shore.
//  - voyage centrelines: BOAT_WORLD_ROUTE_CLEARANCE, except within BOAT_WORLD_APRON_RANGE of the
//    service's first position or one of its calls, where docking arcs approach the shore. The
//    generator holds 11 m centreline clearance elsewhere and its own validator re-checks 6 m.
#define BOAT_WORLD_ROUTE_CLEARANCE 6.0f
#define BOAT_WORLD_APRON_RANGE 150.0
#define BOAT_WORLD_PLACES 32 // Places a world may list.
#define BOAT_WORLD_BOUNDS_MARGIN 2.0f // Metres beyond the drawn extent that items may lie.
#define BOAT_WORLD_SAMPLE_TICKS 60 // Voyage sampling interval.
#define BOAT_WORLD_TRAFFIC_STEP 2.0 // Seconds between samples of a closed route.

// What a triangle list holds: how many, where, and a hash of every vertex position in order.
typedef struct {
    size_t triangles;
    Vector3 min, max;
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
    // is the unindexed source it uploaded, GPU_TRIANGLES triangles. NULL skips the check.
    const Mesh3D *cpu_water;
    const float *gpu_water_xyz;
    size_t gpu_water_triangles;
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
