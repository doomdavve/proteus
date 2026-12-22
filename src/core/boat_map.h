#ifndef PROTEUS_BOAT_MAP_H
#define PROTEUS_BOAT_MAP_H

#include "core/boat_work.h"
#include "core/geometry3d.h"

#include <stdbool.h>
#include <stdint.h>

struct BoatGeneratedWorld;

// Optional rounded square in simulation coordinates. The crop extends beyond the rope.
typedef struct {
    BoatVec2 centre;
    float half_width, radius, apron;
} BoatOceanLimit;

// Signed metres inside the rope. A NULL limit leaves the whole plane open.
float boat_ocean_clearance(const BoatOceanLimit *limit, BoatVec2 position, BoatVec2 *inward);
float boat_ocean_length(const BoatOceanLimit *limit);
BoatVec2 boat_ocean_point(const BoatOceanLimit *limit, float metres);

// Read-only map description: process-lifetime, or a run-time world's (generation below). Water
// triangles come first (all three vertices at y = 0), followed by raised land and buildings;
// triangles from bridge_first_triangle on are authored geometry in flat colours, kept out of facade
// texturing and windows: the bridge and its approaches, then in the outer map the A3.5a dressing.
// Coordinates use the map's east axis, reflected relative to simulation X.
typedef struct {
    const Mesh3D *mesh;
    size_t bridge_first_triangle;
    // The generated world this is the navigation water of; NULL for any other map. Read it through
    // boat_generated_world (core/boat_generated_world.h).
    const struct BoatGeneratedWorld *generated;
    // 0 for a description that lives for the whole process (every compiled map). A run-time
    // world's two maps carry the number boat_generated_world_open gave them, never used again.
    uint64_t generation;
    const BoatOceanLimit *ocean;
} BoatMapDescription;

static inline uint64_t boat_map_generation(const BoatMapDescription *map)
{
    return map ? map->generation : 0;
}

typedef struct {
    unsigned int a, b;
} BoatMapEdge;

// Default collision cell, in metres. It divides the 512 m and 1 km tile sizes, so cells nest
// inside tiles that share the grid's zero origin.
#define BOAT_MAP_CELL_SIZE 16.0f

// Uniform candidate grid in map east/Z. Cell (i, j) spans origin + (i, j) * cell_size. Each cell
// lists, in ascending order, the water triangles and shore edges within a small margin of it.
typedef struct {
    float origin_x, origin_z, cell_size;
    int columns, rows;
    unsigned int *water_start, *shore_start; // columns * rows + 1 offsets into the lists below.
    unsigned int *water; // Water triangle indices.
    unsigned int *shore; // Indices into BoatMap.shore.
} BoatMapGrid;

// Caller-owned collision cache prepared from one description, which it borrows. Queries never
// allocate or mutate it. Never shallow-copy an initialized map; borrow it by pointer.
typedef struct {
    const BoatMapDescription *description;
    BoatMapEdge *shore; // Unshared water-triangle edges, sorted by vertex index.
    size_t shore_count, water_count;
    BoatMapGrid grid;
} BoatMap;

// Candidates one query inspected, for review and tests.
typedef struct {
    unsigned int cells, triangles, edges;
} BoatMapQueryCost;

// The importer's leading water triangles: those before the first with a vertex off y = 0.
size_t boat_map_leading_water(const Mesh3D *mesh);
// Fails without allocation for a missing description or mesh, or a mesh without leading water.
// On failure, including allocation failure, the map is left zeroed, which is safe to destroy.
bool boat_map_init(BoatMap *map, const BoatMapDescription *description);
// The same with a chosen positive collision cell size, for comparisons.
bool boat_map_init_cell(BoatMap *map, const BoatMapDescription *description, float cell_size);
// The same, with every step of the build spent from WORK (stage "index"); fails once it is over.
bool boat_map_init_work(
    BoatMap *map, const BoatMapDescription *description, float cell_size, BoatWork *work);
// Safe on a zeroed, failed or already destroyed map.
void boat_map_destroy(BoatMap *map);
bool boat_map_ready(const BoatMap *map);
bool boat_map_is_bridge_triangle(const BoatMapDescription *description, size_t index);
// Positions are simulation X/Z. An unready map has no water.
// Physical water ignores the rope for camera, spray and atlas sampling.
bool boat_map_physical_water(const BoatMap *map, BoatVec2 position, float clearance);
// Navigable water also respects the play limit.
bool boat_map_water(const BoatMap *map, BoatVec2 position, float clearance);
// If the point is too close to shore, return the direction back toward open water.
bool boat_map_water_contact(
    const BoatMap *map, BoatVec2 position, float clearance, BoatVec2 *water_normal);
// boat_map_water_contact, adding the candidates it inspected to COST (may be NULL).
bool boat_map_water_contact_cost(const BoatMap *map, BoatVec2 position, float clearance,
    BoatVec2 *water_normal, BoatMapQueryCost *cost);
// The most candidates boat_map_water may inspect for this query, found without inspecting any.
uint64_t boat_map_water_bound(const BoatMap *map, BoatVec2 position, float clearance);
// The exhaustive scan of every water triangle and shore edge that the indexed queries reproduce
// exactly: the same containment, nearest edge (the first in shore order on a tie), clearance
// comparison and normal. For tests and review only.
bool boat_map_water_contact_reference(
    const BoatMap *map, BoatVec2 position, float clearance, BoatVec2 *water_normal);
// Bytes the map allocated for its shore edges and grid.
size_t boat_map_bytes(const BoatMap *map);
// Margin within which the grid and tiles list an item near a cell or tile, in metres.
#define BOAT_MAP_MARGIN .5f
// Conservative separating-axis test: false only when the convex polygon of COUNT (2 or 3) points
// is farther than MARGIN from the rectangle [LO, HI] on some axis.
bool boat_map_polygon_near_rect(
    const BoatVec2 *points, int count, BoatVec2 lo, BoatVec2 hi, float margin);

#endif
