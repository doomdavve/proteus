#ifndef PROTEUS_WORLD_MESH_H
#define PROTEUS_WORLD_MESH_H

#include "worldgen/settle.h"
#include "worldgen/water_mesh.h"

// The mesh of a world as things are drawn on it. X is reflected, corners are rounded to four
// decimals, and equal corners share a vertex.
typedef struct {
    SurfacePoint *vertices;
    uint32_t (*faces)[3];
    SettleColour *colours; // One per face.
    size_t vertex_count, face_count;
    size_t vertex_room, face_room;
    uint32_t *table; // Finds a vertex: 1 + its number, 0 when free.
    size_t mask;
    bool failed; // Out of memory. Later faces are ignored.
} WorldMesh;

// Take over the vertices and faces of CUT, water in the colour SEA and land as in LAND, which has
// one for each raw land face. False without memory. Free the mesh with world_mesh_free in any case.
bool world_mesh_start(WorldMesh *mesh, WaterMesh *cut, SettleColour sea, const SettleColour *land);
void world_mesh_free(WorldMesh *mesh);

// Add a face in simulation coordinates. One without area only leaves its vertices.
void world_mesh_add(WorldMesh *mesh, SurfaceFace face, SettleColour colour);

// Remove the marked ones of the first COUNT faces. Returns how many.
size_t world_mesh_remove(WorldMesh *mesh, const uint8_t *marked, size_t count);

#endif
