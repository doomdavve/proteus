#ifndef PROTEUS_BOAT_TERRAIN_H
#define PROTEUS_BOAT_TERRAIN_H

#include "core/boat_generated_world.h"
#include "worldgen/terrain_mesh.h"

// Explicit Lofoten v1 sidecar only. Supply the verified identity of the original
// pack. Returns false without modifying OUT on any error or identity mismatch.
bool boat_terrain_load(TerrainPatch *out, const char *path, const BoatGeneratedIdentity *identity);

#endif
