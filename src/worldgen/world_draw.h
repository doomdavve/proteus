#ifndef PROTEUS_WORLD_DRAW_H
#define PROTEUS_WORLD_DRAW_H

#include "worldgen/land_map.h"
#include "worldgen/world_mesh.h"

// Glass that lights up by night. It lies in the mesh, so X is reflected.
typedef struct {
    SurfacePoint at, normal;
    double width, height;
    uint32_t seed; // Of its hours, from the building's name.
} WorldWindow;

typedef struct {
    WorldMesh *mesh;
    const SiteGround *ground; // As shaped for building on,
    const LandMap *land; // and as it became.
    const SiteRect
        *frame; // What is drawn stands here, x along the rectangle's own x axis. Or NULL.
    WorldWindow *windows; // Free these.
    size_t window_count, window_room;
} WorldDrawing;

// Memory that runs out sets the failed flag of the mesh.
void world_draw_dock(WorldDrawing *drawing, SettleLine dock);
void world_draw_buildings(WorldDrawing *drawing, const Settlement *plan);
// Its aprons, yards and crates, and the footways.
void world_draw_yards(WorldDrawing *drawing, const Settlement *plan);

#endif
