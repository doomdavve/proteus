#ifndef PROTEUS_BOAT_WORLD_WRITE_H
#define PROTEUS_BOAT_WORLD_WRITE_H

#include "worldgen/world_make.h"

// The world pack (docs/PROCEDURAL_WORLD.md#world-pack-format) of a made world, of *SIZE bytes in
// memory from malloc. NULL without memory or for a world past a limit of the format. The same world
// gives the same bytes. boat_world_pack.h checks and loads them.
unsigned char *boat_world_write(const MadeWorld *made, size_t *size);

#endif
