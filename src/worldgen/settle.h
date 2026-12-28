#ifndef PROTEUS_SETTLE_H
#define PROTEUS_SETTLE_H

#include "worldgen/coast.h"
#include "worldgen/site_ground.h"

// Lays out the villages, marinas, fishing harbours and boathouses of a world on its bare coast,
// before there is a mesh: where each building, dock, moored boat and footway goes. Simulation
// coordinates; angles are from +x towards +z. The boat starts at the origin.

enum {
    SETTLE_PLANS = 32,
    SETTLE_HOUSES = 56,
    SETTLE_SHEDS = 11,
    SETTLE_LINES = 16, // Docks.
    SETTLE_PATHS = 80, // A lane, and a footway for each house.
    SETTLE_NAME = 12,
    SETTLE_BERTHS = 16,
    SETTLE_PROPS = 19,
    SETTLE_SITES = COAST_ROLES * COAST_SITES,
    SETTLE_ALL_BERTHS = 128, // BOAT_SCENE_BERTHS.
    SETTLE_FOOTPRINTS = SETTLE_HOUSES + SETTLE_SHEDS + SETTLE_LINES + SETTLE_BERTHS + SETTLE_PROPS
        + 1
};

#define SETTLE_DECK 1.6 // Of every dock above the sea.
#define SETTLE_DOCK_HALF 2.1 // Half the width of every dock.

typedef struct {
    int32_t role, rank; // A CoastRole, and which of its sites, the best being 0.
    AtlasPoint approach, shore;
    bool last; // Settled only if the others do not fill the quota.
    bool excluded; // Failed a later check.
} SettleSite;

// Water that docks must leave free for a hull of HULL_M around the line.
typedef struct {
    int32_t first, count; // In SettleBrief.route_points.
    double hull_m;
} SettleRoute;

typedef struct {
    SiteGround ground;
    uint32_t seed;
    const SettleSite *sites; // Best first within each role.
    size_t site_count;
    const SettleRoute *routes;
    size_t route_count;
    const AtlasPoint *route_points;
    int32_t quota[COAST_ROLES];
} SettleBrief;

typedef struct {
    uint8_t r, g, b;
} SettleColour;

typedef struct {
    AtlasPoint a, b;
} SettleLine;

// Rectangles have their x axis along ANGLE.
typedef struct {
    SiteRect rect;
    double angle;
    double relief; // Of the ground below, as planned and then as the mesh has it.
    AtlasPoint door; // Where its footway ends, if any.
    bool joined;
    SettleColour colour;
} SettleHouse;

typedef struct {
    SiteRect rect;
    double angle, floor, relief;
    bool open_bay, hall;
    SettleColour colour;
} SettleShed;

typedef enum {
    SETTLE_SKIFF,
    SETTLE_RUNABOUT,
    SETTLE_SAILBOAT,
    SETTLE_CRUISER,
    SETTLE_SPEEDBOAT,
    SETTLE_SAILBOAT_7M,
    SETTLE_WORKBOAT,
    SETTLE_BOATS
} SettleBoat;

typedef struct {
    AtlasPoint at, aft, bow; // The hull and its two mooring points on the dock.
    double heading; // As boats use it: 0 is towards -z.
    int32_t boat; // SettleBoat.
    bool visitor; // Free for the player and for services.
    SettleColour hull, trim;
} SettleBerth;

typedef struct {
    SiteRect rect;
    double angle, top;
} SettlePlatform;

typedef struct {
    AtlasPoint at;
    double angle, y;
    int32_t crates; // Stacked on y, or 0 for a workshop yard.
    SettleColour colour;
} SettleProp;

// The wharf of a marina or fishing harbour, for reports.
typedef struct {
    double angle, bend, length; // Inland direction, and how far it strays from a straight line.
    int32_t docks; // 0 without one.
    bool curved; // Turned to follow a bay.
} SettleWharf;

typedef struct {
    char name[SETTLE_NAME];
    int32_t role, rank;
    AtlasPoint centre; // The site's shore.
    int32_t house_count, shed_count, dock_count, berth_count, path_count, prop_count;
    int32_t platform_count;
    int32_t unjoined; // Houses without a footway.
    int32_t look; // Of a dressed village, from 1: see world_dress. 0 is plain.
    SettleHouse houses[SETTLE_HOUSES];
    SettleShed sheds[SETTLE_SHEDS];
    SettleLine docks[SETTLE_LINES];
    SettleBerth berths[SETTLE_BERTHS];
    SettleLine paths[SETTLE_PATHS];
    SettleProp props[SETTLE_PROPS];
    SettlePlatform platform;
    SettleWharf wharf;
} Settlement;

typedef enum { SETTLE_NO_FIT, SETTLE_BLOCKS_ROUTE, SETTLE_FEW_HOUSES } SettleFault;

// Where docks come closest to closing a route.
typedef struct {
    AtlasPoint at;
    double clear_m, need_m, hull_m;
    bool blocked, end; // END: near an end of the route, where only the hull must clear.
} SettleBlock;

typedef struct {
    int32_t role, rank, fault;
    SettleBlock block; // Of SETTLE_BLOCKS_ROUTE.
} SettleDrop;

typedef struct {
    int32_t count, drop_count;
    SettleBlock start; // What the docks of the start's harbour close.
    Settlement plans[SETTLE_PLANS]; // The start's harbour first.
    SettleDrop drops[SETTLE_SITES]; // Sites tried in vain.
} SettleWorld;

typedef enum {
    SETTLE_DONE,
    SETTLE_BAD_INPUT,
    SETTLE_NO_MEMORY,
    SETTLE_NO_START // No village or marina at the origin, or its wharf does not fit.
} SettleStatus;

// Free with settle_free, which accepts NULL. Failure sets *WORLD to NULL.
SettleStatus settle_world(const SettleBrief *brief, SettleWorld **world);
void settle_free(SettleWorld *world);

// The worst that DOCKS do to the routes. Uses only the routes of BRIEF.
SettleBlock settle_blocked(const SettleBrief *brief, const SettleLine *docks, size_t count);

// Everything in PLAN with its own ground or water: buildings, yards, docks and moored boats. OUT
// has room for SETTLE_FOOTPRINTS. Returns their number.
size_t settle_footprints(const Settlement *plan, SiteRect *out);
SiteRect settle_dock_rect(SettleLine dock);
SiteRect settle_hull_rect(const SettleBerth *berth, bool roomy); // ROOMY keeps others off.

// Length and beam, metres.
AtlasPoint settle_boat_size(SettleBoat boat);

#endif
