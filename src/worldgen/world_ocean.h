#ifndef PROTEUS_WORLD_OCEAN_H
#define PROTEUS_WORLD_OCEAN_H

#include "worldgen/site_ground.h"
#include "worldgen/terrain_mesh.h"
#include "worldgen/world_style.h"

typedef enum { OCEAN_DONE, OCEAN_NO_MEMORY, OCEAN_UNSOUND, OCEAN_CUT_OFF } OceanStatus;

// Surrounds a square map with 704 m of sea. The land that crosses its edge comes down within the
// first 384 m, following GROUND. Replaces the arrays of MESH, which must come from malloc. The new
// water lies after the old, and the new land after the old land. Faces are coloured from the
// palette of STYLE. SPAWN_FACE is a water face that the sea must join, or it is OCEAN_CUT_OFF.
// Failure leaves a mesh that can only be freed.
OceanStatus world_ocean(
    TerrainMesh *mesh, const SiteGround *ground, const WorldStyle *style, size_t spawn_face);

#endif
