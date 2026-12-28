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

// Things of a dressed village that the wind moves. The values are those of a world pack.
typedef enum { WORLD_SMOKE, WORLD_FLAG, WORLD_WASHING, WORLD_PROP_KINDS } WorldPropKind;

// SIZE is how thick smoke is, how long a flag is or how far a line runs along ANGLE. It hangs from
// AT. In the mesh, like windows; ANGLE is a renderer yaw: 0 is along +z.
typedef struct {
    int32_t kind;
    SurfacePoint at;
    double angle, size;
    SettleColour colour, second;
    uint32_t seed;
} WorldProp;

enum { WORLD_WALK = 24 }; // Points of a resident's walk.

// Someone who walks back and forth. Simulation coordinates, unlike the mesh.
typedef struct {
    SurfacePoint points[WORLD_WALK];
    int32_t count;
    bool carry; // A crate.
    double period, phase, pause; // Seconds. PAUSE is at each end.
    SettleColour coat;
} WorldResident;

typedef struct {
    SurfacePoint at; // In the mesh.
    double width;
} WorldLantern;

enum { WORLD_PROPS = 512, WORLD_RESIDENTS = 128, WORLD_LANTERNS = 16 };

typedef struct {
    WorldProp props[WORLD_PROPS];
    WorldResident residents[WORLD_RESIDENTS];
    WorldLantern lanterns[WORLD_LANTERNS];
    int32_t prop_count, resident_count, lantern_count;
} WorldLife;

typedef struct {
    WorldMesh *mesh;
    const SiteGround *ground; // As shaped for building on,
    const LandMap *land; // and as it became.
    const SiteRect
        *frame; // What is drawn stands here, x along the rectangle's own x axis. Or NULL.
    WorldWindow *windows; // Free these.
    size_t window_count, window_room;
    WorldLife *life; // Filled by dressed villages, up to its limits. Or NULL.
} WorldDrawing;

// Memory that runs out sets the failed flag of the mesh.
void world_draw_dock(WorldDrawing *drawing, SettleLine dock);
void world_draw_buildings(WorldDrawing *drawing, const Settlement *plan);

// --- dressed villages (Settlement.look) ------------------------------------------------------

// Give PLAN the look of its LOOK, from 1. They repeat after the last. Paints its boathouses, and
// its houses unless KEEP_HOUSES.
void world_dress(Settlement *plan, int look, bool keep_houses);
// A timber dock on braced piles, open below: the pack draws sea in its water cut. Its end B lies on
// the wharf, if WHARF.
void world_draw_jetty(WorldDrawing *drawing, SettleLine dock, bool wharf);
// Dock K of a dressed village, with the racks and the landmark of a wharf.
void world_draw_village_dock(WorldDrawing *drawing, const Settlement *plan, int32_t k);
void world_draw_village(WorldDrawing *drawing, const Settlement *plan);
// Who lives there. After everything is drawn.
void world_draw_residents(WorldDrawing *drawing, const Settlement *plan);
// Its aprons, yards and crates, and the footways.
void world_draw_yards(WorldDrawing *drawing, const Settlement *plan);

#endif
