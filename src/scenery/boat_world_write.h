#ifndef PROTEUS_BOAT_WORLD_WRITE_H
#define PROTEUS_BOAT_WORLD_WRITE_H

#include "scenery/boat_world_pack.h"
#include "worldgen/world_make.h"

// The world pack (docs/PROCEDURAL_WORLD.md#world-pack-format) of a made world, of *SIZE bytes in
// memory from malloc. NULL without memory or for a world past a limit of the format. The same world
// gives the same bytes. boat_world_pack.h checks and loads them.
unsigned char *boat_world_write(const MadeWorld *made, size_t *size);
// The same, and then loaded and left again to see that the game takes it. NULL with FAILURE when it
// does not. Loading uses the core's tables of open worlds: nothing else may open or leave a world
// meanwhile, on any thread.
unsigned char *boat_world_write_checked(
    const MadeWorld *made, size_t *size, BoatWorldPackFailure *failure);

#endif
