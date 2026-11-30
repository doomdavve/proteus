#include "core/boat_generated_world.h"

#include <math.h>

const BoatGeneratedWorld *boat_generated_world(const BoatMapDescription *map)
{
    const BoatGeneratedWorld *world = map ? map->generated : NULL;
    return world && world->map == map ? world : NULL;
}

float boat_generated_ground(const BoatGeneratedGround *ground, Vector2 position)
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
