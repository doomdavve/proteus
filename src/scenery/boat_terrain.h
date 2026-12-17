#ifndef PROTEUS_BOAT_TERRAIN_H
#define PROTEUS_BOAT_TERRAIN_H

#include "core/boat_generated_world.h"
#include "worldgen/terrain_mesh.h"

// Explicit Lofoten v1 peak or v2 range sidecar. Supply the verified identity of the original
// pack. Returns false without modifying OUT on any error or identity mismatch.
bool boat_terrain_load(TerrainPatch *out, const char *path, const BoatGeneratedIdentity *identity);
bool boat_terrain_range_load(
    TerrainRange *out, const char *path, const BoatGeneratedIdentity *identity);

#endif
