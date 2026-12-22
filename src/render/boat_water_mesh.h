#ifndef PROTEUS_BOAT_WATER_MESH_H
#define PROTEUS_BOAT_WATER_MESH_H

#include "core/boat_map.h"
#include "core/boat_types.h"
#include "core/boat_water.h"

// Presentation-side water geometry built from the shared water queries. Physics never reads it.

// Render-only ring outside the crop. Keep it separate from near-water tessellation.
typedef struct {
    BoatVec3 vertices[8];
    Triangle3D triangles[8];
} BoatHorizon;

Mesh3D boat_water_horizon(BoatHorizon *storage, const BoatMapDescription *map);

// Drawing source, including sea underneath solid piers; collision keeps the original map.
const BoatMapDescription *boat_water_render_map(const BoatMapDescription *map);

typedef struct {
    BoatVec3 *vertices;
    Triangle3D *triangles;
    size_t count, capacity;
    Mesh3D mesh; // Points into vertices/triangles.
} BoatWaterMeshSurface;

// One view's water geometry, bound to the map description it last built from (NULL: the
// 240 x 160 m basin). Zero-initialize it; asking for a different description rebinds it and
// rebuilds the map-dependent surfaces on that call. Each view owns its own cache. Never copy an
// initialized cache: its meshes point into its own storage. Borrow it by pointer.
//
// The cache indexes the bound map's water triangles on a square grid (BOAT_WATER_INDEX_CELL), so a
// patch rebuild visits only the triangles near the patch and the CPU surface displaces only the
// triangles in view. Both produce exactly the triangles, in the order, of a full-map pass.
#define BOAT_WATER_INDEX_CELL 256.0f
typedef struct {
    float cell;
    BoatVec2 origin; // World X/Z of cell (0, 0).
    int columns, rows;
    unsigned int *first; // columns * rows + 1 offsets into list.
    unsigned int *list; // Water triangle indices per cell, ascending.
    unsigned int *stamp; // Per triangle: the epoch that last gathered it.
    unsigned int *gathered; // Scratch for one gather.
    size_t count; // Water triangles indexed.
    size_t entries, gathered_capacity;
    unsigned int epoch;
    bool ready;
} BoatWaterIndex;

typedef struct {
    const BoatMapDescription *map;
    uint64_t generation; // MAP's when it was bound; another one at the same address rebinds.
    BoatWaterIndex index;
    BoatWaterMeshSurface rest; // Undisplaced tessellation of the water triangles used so far.
    unsigned int *rest_first, *rest_end; // Per water triangle: its rest range; first is UINT_MAX
                                         // until the triangle is first in view.
    bool rest_ready;
    BoatWaterMeshSurface surface; // CPU reference surface of the bound map: the triangles in view.
    size_t surface_sources; // Water triangles displaced by the last surface call.
    size_t patch_sources[2]; // Water triangles clipped by each patch's last rebuild.
    bool full_scan; // Review only: visit every water triangle, as before the index existed.
    BoatWaterMeshSurface patches[2]; // GPU rest patches: ordinary and arcade (fine) grid.
    BoatVec2 patch_centers[2];
    uint64_t patch_revision; // Counts patch rebuilds, across rebinding; 0 before the first.
} BoatWaterMeshCache;

// Every returned mesh is borrowed from CACHE and stays valid until the next call on the same
// cache, or its destruction; other caches never invalidate it. NULL on allocation failure.

// Tessellated surface of MAP's water; renderer X is reflected from simulation X. CPU reference
// draws the colors and full displaced surface. Each call updates the cache's surface.
const Mesh3D *boat_water_surface(
    BoatWaterMeshCache *cache, const BoatMapDescription *map, BoatWater water, double time);
// As above, but only water inside boxes VISIBLE accepts (min, max in mesh space, padded for the
// wave height) is displaced and returned; NULL VISIBLE keeps everything. Kept triangles retain
// their full-surface order and values.
typedef bool (*BoatWaterMeshVisible)(void *context, BoatVec3 min, BoatVec3 max);
const Mesh3D *boat_water_surface_visible(BoatWaterMeshCache *cache, const BoatMapDescription *map,
    BoatWater water, double time, BoatWaterMeshVisible visible, void *context);
// GPU-only rest topology, clipped to MAP's water. World X/Z, not simulation X.
// Cached on a fixed 1.5 m grid; shifts by 12 m outside the visible displacement radius.
#define BOAT_WATER_PATCH_FULL 48.0f
#define BOAT_WATER_PATCH_RADIUS 80.0f
const Mesh3D *boat_water_patch(
    BoatWaterMeshCache *cache, const BoatMapDescription *map, BoatVec2 world_center);
const Mesh3D *boat_water_patch_arcade(
    BoatWaterMeshCache *cache, const BoatMapDescription *map, BoatVec2 world_center);
// Free the cache's storage and leave it zeroed; safe on a zeroed or destroyed cache.
void boat_water_mesh_cache_destroy(BoatWaterMeshCache *cache);

#endif
