#ifndef PROTEUS_TERRAIN_MESH_H
#define PROTEUS_TERRAIN_MESH_H

#include "core/geometry3d.h"
#include "worldgen/terrain_field.h"

// Version 1 mirrors the offline 400 m stamp, plus one cell on each side.
enum {
    TERRAIN_PATCH_SIDE = 53,
    TERRAIN_PATCH_COUNT = TERRAIN_PATCH_SIDE * TERRAIN_PATCH_SIDE,
    TERRAIN_PATCH_FACES = 2 * (TERRAIN_PATCH_SIDE - 1) * (TERRAIN_PATCH_SIDE - 1),
    TERRAIN_RANGE_FACES = 2 * (TERRAIN_RANGE_SIDE - 1) * (TERRAIN_RANGE_SIDE - 1)
};

typedef struct {
    TerrainSeed seed;
    TerrainMountain mountain;
    uint8_t writable[TERRAIN_PATCH_COUNT]; // Rows from (+416,+416) towards -X and -Z, 16 m.
} TerrainPatch;

// Mutable views of a validated pack, before any renderer builds tiles or bounds.
// Triangle range [water_count, bridge_first) is terrain. Ground is rows * columns
// centimetres in simulation coordinates, increasing towards +X and +Z.
typedef struct {
    BoatVec3 *vertices;
    size_t vertex_count;
    Triangle3D *triangles;
    size_t triangle_count, water_count, bridge_first;
    unsigned short *ground;
    int columns, rows;
    float x0, z0, step;
} TerrainMesh;

typedef struct {
    unsigned index;
    uint8_t rgb[3];
} TerrainFaceChange;

typedef struct {
    unsigned vertex[TERRAIN_PATCH_COUNT];
    float baseline[TERRAIN_PATCH_COUNT], output[TERRAIN_PATCH_COUNT];
    TerrainFaceChange faces[TERRAIN_PATCH_FACES];
    size_t face_count;
} TerrainMeshScratch;

// Full range replay needs about 4 MB. Allocate outside the stack.
typedef struct {
    unsigned vertex[TERRAIN_RANGE_COUNT];
    float baseline[TERRAIN_RANGE_COUNT], output[TERRAIN_RANGE_COUNT];
    TerrainFaceChange faces[TERRAIN_RANGE_FACES];
    size_t face_count;
} TerrainRangeScratch;

// Replay once, on the matching original mesh. All buffers are separate and caller-owned.
// Missing or ambiguous samples, sharing with water or structures and invalid incident
// faces fail without writing to the mesh or ground. Scratch contents are discarded.
bool terrain_mesh_apply(
    const TerrainMesh *mesh, const TerrainPatch *patch, TerrainMeshScratch *scratch);
bool terrain_mesh_apply_range(
    const TerrainMesh *mesh, const TerrainRange *range, TerrainRangeScratch *scratch);

#endif
