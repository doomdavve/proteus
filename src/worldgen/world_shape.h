#ifndef PROTEUS_WORLD_SHAPE_H
#define PROTEUS_WORLD_SHAPE_H

// The solids that things are made of. Shared by the world_draw,
// world_building, world_village and world_landmark sources only.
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
// The same with only some of its SIDES, where the others are inside a wall. FRONT faces +x or +z.
enum {
    BOX_BACK_X = 1,
    BOX_FRONT_X = 2,
    BOX_BACK_Z = 4,
    BOX_FRONT_Z = 8,
    BOX_TOP = 16,
    BOX_ALL = 31
};
void world_box_sides(WorldDrawing *d, double x, double z, double width, double depth, double y,
    double height, SettleColour colour, unsigned sides);
// A closed panel below TOP, whose corners may go either way round.
void world_slab(WorldDrawing *d, const SurfacePoint top[4], double thickness, SettleColour colour);

#define HOUSE_CHIMNEY 12.0 // Houses this wide have one, 1.1 m above the ridge.

typedef struct {
    double wall, pitch; // A wall of 7 m has two floors. PITCH is the rise per metre of depth.
    SettleColour roof, trim;
    int entry; // The gable with the only door, -1 or +1, whose steps the caller draws. 0 for two.
    bool lean; // Leave out faces that nobody can see.
} HouseStyle;

// In its rectangle's frame, which is set. NAME seeds its windows. Returns the height of the sill.
double world_draw_house(
    WorldDrawing *d, const SettleHouse *house, const char *name, const HouseStyle *style);

// What stands on a village's wharf at (0, Z) of the dock's frame: X across it, Z along.
typedef enum { NO_LANDMARK, LIGHTHOUSE, COD, POT, CORMORANT } Landmark;
void world_draw_landmark(WorldDrawing *d, Landmark landmark, double z, uint32_t seed);
#define LANDMARK_HALF 2.9 // Of the deck that it takes, along the dock.

// Things that move, for the game to draw. In the frame, if there is one.
void world_add_prop(WorldDrawing *d, WorldPropKind kind, SurfacePoint at, double angle, double size,
    SettleColour colour, SettleColour second, uint32_t seed);
void world_add_lantern(WorldDrawing *d, SurfacePoint at, double width);

#endif
