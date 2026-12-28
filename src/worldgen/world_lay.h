#ifndef PROTEUS_WORLD_LAY_H
#define PROTEUS_WORLD_LAY_H

#include "core/boat_route_search.h"
#include "worldgen/boulders.h"
#include "worldgen/water_map.h"
#include "worldgen/world_draw.h"

// Makes the finished mesh of a world from its bare terrain: settles it, cuts the docks from the
// water, checks what came out and draws everything. A site that fails is given up and the rest is
// laid again. Simulation coordinates, except in the mesh.

enum { WORLD_TRIES = 7, WORLD_EVENTS = WORLD_TRIES * (SETTLE_PLANS + 2), WORLD_LOST = 128 };

typedef struct {
    SettleBrief settle;
    double x0, z0, x1, z1; // Of the terrain.
    const WaterTerrain *terrain;
    const SettleColour *land; // One for each of its land faces.
    SettleColour sea;
    size_t face_limit; // Boathouses are left out to keep the mesh under this.
    const BoulderStyle *boulders; // Or NULL.
    const BoulderShore *shore; // For the boulders.
    size_t shore_count;
    // Settlements to take as they are. Then nothing is drawn: the caller does it in its own order.
    const Settlement *layout;
    size_t layout_count;
    const SettleLine *docks; // More of them, of no settlement,
    size_t dock_count;
    const SiteRect *keep_out; // and more that boulders keep clear of.
    size_t keep_out_count;
    bool any_start; // Go on where the boat has no good start.
    bool dressed; // Give each village a look of its own and people. A layout's first village keeps
                  // the colours of its houses. DOCKS are timber then.
} WorldBrief;

typedef enum {
    WORLD_DONE,
    WORLD_BAD_INPUT,
    WORLD_NO_MEMORY,
    WORLD_NO_HARBOUR, // SETTLE_NO_START.
    WORLD_UNSOUND, // The water has a fault that no site explains: see the last event.
    WORLD_BAD_START, // See start.fault.
    WORLD_OVERLAP // Things stand in each other.
} WorldStatus;

typedef enum { FRONT_OK, FRONT_CUT_OFF, FRONT_TOO_CLOSE, FRONT_NO_TURNING } FrontFault;

// The water before a settlement's harbour.
typedef struct {
    int32_t plan, role, rank, fault;
    bool measured; // The rest is only for harbours that craft call at.
    double clear_m, turning_m, need_m, hull_m;
} WorldFront;

typedef enum {
    WORLD_RIBBON, // Meshed again with the docks of each wharf cut as one ribbon.
    WORLD_SITE_CUT, // A site's docks spoiled the water.
    WORLD_SITE_FRONT, // A site's harbour failed its check.
    WORLD_TRIMMED, // Too many faces.
    WORLD_KEPT // The end. Its fronts may still have faults.
} WorldOutcome;

typedef struct {
    int32_t attempt, outcome;
    char name[SETTLE_NAME];
    WorldFront front; // Or just the role and rank of the site.
    int32_t water_fault; // WaterFault,
    uint32_t shared; // faces of a crowded edge
    AtlasPoint at; // and where.
    int64_t over; // Faces past the limit,
    int32_t trim; // and boathouses left out since.
} WorldEvent;

typedef struct {
    int32_t plan;
    bool shed;
    double relief; // NaN over water.
} WorldLost;

typedef enum { START_OK, START_DRY, START_POND, START_NEAR_SHORE, START_SHORT } StartFault;

typedef struct {
    int32_t fault;
    double clear_m, run_m; // Of the harbour's front at the origin.
    // Where the player begins: farther out, facing the harbour, with RUN metres ahead.
    bool found;
    AtlasPoint at;
    double heading, run;
} WorldStart;

typedef struct {
    SettleWorld *settled; // As built: without the lost buildings and berths.
    SettleLine *docks;
    size_t dock_count;
    WorldMesh mesh; // Water first, then the land up to land_end, then what is drawn.
    size_t water_count, land_end, slivers;
    WaterCheck water;
    WaterMap *map;
    LandMap *land;
    BoatRouteChart *chart; // Of the water around the origin.
    SurfaceFace *removed; // The water below the docks.
    size_t removed_count;
    WorldDrawing drawing;
    size_t boulders, boulders_drawn, boulder_faces;
    WorldStart start;
    int32_t lost_count, lost_berths;
    double relief; // The most below a building.
    int32_t front_count, event_count;
    WorldLost lost[WORLD_LOST];
    WorldFront fronts[SETTLE_PLANS];
    WorldEvent events[WORLD_EVENTS];
    bool dressed;
    WorldLife life; // Of a dressed world.
} World;

// *WORLD is there after a failure too, for its events, unless memory ran out. Free it with
// world_free, which accepts NULL. It refers to the ground of BRIEF, which must stay.
WorldStatus world_lay(const WorldBrief *brief, World **world);
void world_free(World *world);

// Outlines of the docks to cut. RIBBON joins the docks of a bent wharf at mitred edges, where
// rectangles would leave slivers between them.
void world_dock_cutters(const SettleLine *docks, size_t count, bool ribbon, WaterCutter *out);

// For the caller that draws. world_draw_all does all of it but EXTRA faces: the docks, then the
// settlements and who lives there, then the boulders.
bool world_draw_all(World *world, const WorldBrief *brief);
void world_draw_docks(World *world);
void world_draw_settlements(World *world);
bool world_draw_boulders(World *world, const WorldBrief *brief);
void world_draw_faces(
    World *world, const SurfaceFace *faces, const SettleColour *colours, size_t count);

// The sea below the timber docks, which navigation and collision do without. Writes at most ROOM
// triangles for the mesh, in its winding, and returns how many there are.
size_t world_deck_sea(const World *world, BoatVec3 (*out)[3], size_t room);

#endif
