#ifndef PROTEUS_WATERFRONT_SLOPES_H
#define PROTEUS_WATERFRONT_SLOPES_H

// Mountain land of the maps that have an ocean perimeter (Lofoten): smoothed normals, how
// wooded each spot is, and where the birches stand. Placement is a function of the map alone.
// No drawing, input or files.

#include "core/boat_map.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    BoatVec3 foot;
    float height; // Metres.
    float spread; // Crown width as a share of the usual width.
    float turn; // Radians about the vertical.
    float tint; // 0..1, from dark to sunlit yellow-green.
} WaterfrontTree;

typedef struct {
    size_t first, end; // The land triangles of the map's mesh.
    BoatVec3 *normals; // Per mesh vertex; zero where no land triangle meets.
    WaterfrontTree *trees;
    size_t tree_count;
} WaterfrontSlopes;

// Leaves SLOPES empty, and succeeds, for a map without mountain land. OCEAN: the map has an ocean
// perimeter. False without memory.
bool waterfront_slopes_init(WaterfrontSlopes *slopes, const BoatMapDescription *map, bool ocean);
void waterfront_slopes_destroy(WaterfrontSlopes *slopes);

// 0..1: how wooded the land is at POINT with smoothed normal NORMAL.
float waterfront_slopes_woods(BoatVec3 point, BoatVec3 normal);

#endif
