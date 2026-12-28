#ifndef PROTEUS_WORLD_SHAPE_H
#define PROTEUS_WORLD_SHAPE_H

// The solids that things are made of. Shared by world_draw.c and world_building.c only.
#include "worldgen/world_draw.h"

#include <math.h>

// Lighter or darker by BY.
static inline SettleColour world_shade(SettleColour c, int by)
{
    int v[] = { c.r + by, c.g + by, c.b + by };
    for (int i = 0; i < 3; ++i)
        v[i] = v[i] < 0 ? 0 : v[i] > 255 ? 255 : v[i];
    return (SettleColour) { (uint8_t)v[0], (uint8_t)v[1], (uint8_t)v[2] };
}

double world_ground(const WorldDrawing *d, double x, double z); // In the frame.

// Corners go clockwise seen from above or outside.
void world_face(WorldDrawing *d, SurfacePoint a, SurfacePoint b, SurfacePoint c, SettleColour);
void world_quad(WorldDrawing *d, SurfacePoint a, SurfacePoint b, SurfacePoint c, SurfacePoint e,
    SettleColour colour);
// Centred on x and z, standing on y.
void world_box(WorldDrawing *d, double x, double z, double width, double depth, double y,
    double height, SettleColour colour);
// A closed panel below TOP, whose corners may go either way round.
void world_slab(WorldDrawing *d, const SurfacePoint top[4], double thickness, SettleColour colour);

#endif
