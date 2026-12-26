#ifndef PROTEUS_WATER_MESH_H
#define PROTEUS_WATER_MESH_H

#include "worldgen/terrain_surface.h"

// Turns the raw faces of a terrain into the indexed mesh of a world: docks are cut from the water,
// and every edge is split where another face has a vertex, because an unsplit edge reads as shore.
// Any grid and size will do. Raw faces are in simulation coordinates. The mesh reflects X and
// rounds to four decimals.

// The terrain before any dock is cut. One serves any number of cuts, which do not change it.
typedef struct WaterTerrain WaterTerrain;

// Copies the faces. NULL without water, for coordinates past 1,000 km or without memory.
WaterTerrain *water_terrain_create(
    const SurfaceFace *water, size_t water_count, const SurfaceFace *land, size_t land_count);
void water_terrain_destroy(WaterTerrain *terrain);

// A convex outline to remove from the water, counterclockwise in X/Z.
typedef struct {
    AtlasPoint corner[4];
} WaterCutter;

// Vertices are in the order in which the faces first use them. Water faces come first.
typedef struct {
    SurfacePoint *vertices;
    uint32_t (*faces)[3];
    uint32_t *land; // The raw land face of each face after the water.
    SurfaceFace *removed; // Water inside the cutters, one cutter after another, not reflected.
    size_t vertex_count, face_count, water_count, removed_count;
} WaterMesh;

// Free the result with water_mesh_free, which also accepts a zeroed mesh. Failure leaves it zeroed.
bool water_mesh_cut(
    const WaterTerrain *terrain, const WaterCutter *cutters, size_t count, WaterMesh *mesh);
void water_mesh_free(WaterMesh *mesh);

#endif
