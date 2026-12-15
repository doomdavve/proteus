#include "core/boat_generated_world.h"

#include <math.h>

const BoatGeneratedWorld *boat_generated_world(const BoatMapDescription *map)
{
    const BoatGeneratedWorld *world = map ? map->generated : NULL;
    return world && world->map == map ? world : NULL;
}

static struct {
    uint64_t generation; // 0: free.
    unsigned borrows;
} open_worlds[BOAT_GENERATED_WORLDS];

static int open_index(uint64_t generation)
{
    for (int i = 0; generation && i < BOAT_GENERATED_WORLDS; ++i)
        if (open_worlds[i].generation == generation)
            return i;
    return -1;
}

bool boat_generated_world_open(
    const BoatGeneratedWorld *world, BoatMapDescription *map, BoatMapDescription *surface)
{
    static uint64_t last;
    if (!world || !map || !surface || map == surface || world->map != map
        || world->water_surface != surface || map->generated != world
        || open_index(map->generation) >= 0)
        return false;
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        if (!open_worlds[i].generation) {
            open_worlds[i].generation = map->generation = surface->generation = ++last;
            open_worlds[i].borrows = 0;
            return true;
        }
    return false;
}

bool boat_generated_world_close(const BoatGeneratedWorld *world)
{
    int i = open_index(boat_map_generation(world ? world->map : NULL));
    if (i < 0 || open_worlds[i].borrows)
        return false;
    open_worlds[i].generation = 0;
    return true;
}

bool boat_generated_borrow(uint64_t generation)
{
    int i = open_index(generation);
    if (i >= 0)
        ++open_worlds[i].borrows;
    return i >= 0 || !generation;
}

void boat_generated_return(uint64_t generation)
{
    int i = open_index(generation);
    if (i >= 0 && open_worlds[i].borrows)
        --open_worlds[i].borrows;
}

unsigned boat_generated_borrows(uint64_t generation)
{
    int i = open_index(generation);
    return i >= 0 ? open_worlds[i].borrows : 0;
}

float boat_generated_ground(const BoatGeneratedGround *ground, BoatVec2 position)
{
    float u = (position.x - ground->x0) / ground->step,
          v = (position.y - ground->z0) / ground->step;
    if (!(u >= 0 && v >= 0 && u < ground->columns - 1 && v < ground->rows - 1))
        return 0;
    int x = (int)floorf(u), z = (int)floorf(v);
    float tx = u - x, tz = v - z;
    const unsigned short *a = ground->cm + z * ground->columns + x;
    const unsigned short *b = a + ground->columns;
    return ((a[0] + (a[1] - (float)a[0]) * tx) * (1 - tz) + (b[0] + (b[1] - (float)b[0]) * tx) * tz)
        * .01f;
}
