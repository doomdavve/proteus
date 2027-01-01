#ifndef PROTEUS_BOAT_MINIMAP_INTERNAL_H
#define PROTEUS_BOAT_MINIMAP_INTERNAL_H

// Shared by the paper chart (boat_minimap.c) and the cartoon one (boat_minimap_cartoon.c).
#include "core/boat_generated_world.h"
#include "render/boat_minimap.h"

// Map coordinates are east and north. Marks never cover the frame's trim.
BoatVec2 boat_minimap_project_map(const BoatMinimapLayer *layer, BoatVec2 map);
bool boat_minimap_inside(const BoatMinimapLayer *layer, int x, int y);
void boat_minimap_dot(BoatMinimapLayer *layer, int x, int y, BoatColor color);
void boat_minimap_line(BoatMinimapLayer *layer, BoatVec2 from, BoatVec2 to, BoatColor color);
void boat_minimap_ring(BoatMinimapLayer *layer, int x, int y, int radius, BoatColor color);
// Capitals centred on CENTRE, kept inside the frame.
void boat_minimap_text(BoatMinimapLayer *layer, const char *string, int centre, int top,
    BoatColor color, BoatColor halo);

typedef enum { MINIMAP_LAND, MINIMAP_WATER, MINIMAP_UNCHARTED } MinimapGround;
enum { BOAT_MINIMAP_VOID = 255 }; // Layer shade outside the world sheet.
// Paint LAYER's base from GROUND, a MinimapGround per pixel, and OFFSHORE, metres to land.
bool boat_minimap_cartoon_paint(BoatMinimapLayer *layer, const BoatGeneratedWorld *world,
    const unsigned char *ground, const float *offshore);
// Once LAYER is baked: where each name stands on it, whatever has been found and wherever the boat
// is, so that none moves.
void boat_minimap_cartoon_names(const BoatMinimap *minimap, const BoatMinimapLayer *layer,
    const BoatGeneratedWorld *world, BoatMinimapName names[BOAT_MINIMAP_KINDS]);
// What each place is, judged once.
void boat_minimap_cartoon_places(BoatMinimap *minimap, const BoatGeneratedWorld *world);
// Remember when each place came on the chart, so that it can land there. Call it every frame.
void boat_minimap_cartoon_find(BoatMinimap *minimap, const BoatGeneratedWorld *world);
// Everything on it, for a boat at simulation X/Z POSITION.
void boat_minimap_cartoon_compose(BoatMinimap *minimap, BoatMinimapMode mode,
    const BoatGeneratedWorld *world, BoatVec2 position, float heading);

#endif
