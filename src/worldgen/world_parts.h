#ifndef PROTEUS_WORLD_PARTS_H
#define PROTEUS_WORLD_PARTS_H

// Shared by world_lay.c and world_check.c only.
#include "worldgen/world_lay.h"

// Whether the front of the harbour at the origin is good water, and where the player starts.
void world_check_start(World *world, const SiteGround *ground);
// Take out buildings that the mesh does not carry and boats aground. False if things overlap.
bool world_check_dressing(World *world);
// Fill in the fronts. False without memory.
bool world_check_fronts(World *world, const WorldBrief *brief);

#endif
