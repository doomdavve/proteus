#ifndef PROTEUS_SITE_GROUND_H
#define PROTEUS_SITE_GROUND_H

#include "worldgen/terrain_atlas.h"

// Where a coast can hold buildings, docks and footways. Everything is in simulation coordinates and
// belongs to the caller, except a SiteShore. Nothing here draws random numbers or chooses a layout.

// Square height grids in atlas order: both axes run opposite to simulation X/Z, and the origin lies
// at column ORIGIN_I, row ORIGIN_J. Points outside continue the outermost cells. SIDE is at
// least 2.
typedef struct {
    int side;
    double cell, origin_i, origin_j;
    const int32_t *height; // Millimetres. The coast is where this crosses 0.5.
    const double *ground; // Metres, shaped for building on.
} SiteGround;

// Metres above the coast's level, negative in water, and the shaped ground.
double site_height(const SiteGround *ground, double x, double z);
double site_surface(const SiteGround *ground, double x, double z);

// Unit vector towards higher ground, measured REACH metres each way, on the shaped ground if
// SHAPED. (1, 0) where it is level.
AtlasPoint site_uphill(const SiteGround *ground, double x, double z, double reach, bool shaped);

// A rectangle whose own x axis points along (c, s).
typedef struct {
    double x, z, half_x, half_z, c, s;
} SiteRect;

bool site_rects_overlap(SiteRect a, SiteRect b, double margin);
bool site_rect_holds(SiteRect rect, double x, double z, double pad);
bool site_rects_hold(const SiteRect *rects, size_t count, double x, double z, double pad);

// These sample a rectangle, grown by PAD, at most STEP metres apart with its edges and corners.
bool site_dry(const SiteGround *ground, SiteRect rect, double floor, double step, double pad);
bool site_wet(const SiteGround *ground, SiteRect rect, double depth, double step, double pad);
void site_relief(const SiteGround *ground, SiteRect rect, double step, double *low, double *high);

typedef enum { SITE_OTHER, SITE_DOCK, SITE_BUILDING } SiteKind;

typedef struct {
    SiteRect rect;
    int32_t kind, owner;
} SiteObstacle;

// Whether RECT keeps MARGIN from every obstacle. Docks need only 5 cm, and those of OWNER nothing;
// a negative OWNER has none.
bool site_free(
    const SiteObstacle *obstacles, size_t count, SiteRect rect, double margin, int owner);

// Whether a footway can run straight from A to B: on dry land, rising under 30 percent and past
// every building. With a positive WIDTH the whole strip keeps 25 cm from buildings; otherwise the
// centre line between the ends keeps 90 cm.
bool site_path_clear(const SiteGround *ground, const SiteObstacle *obstacles, size_t count,
    AtlasPoint a, AtlasPoint b, double width);

// Signed distance to the coast on a grid: positive on land, negative in water.
typedef struct SiteShore SiteShore;

// Covers RADIUS metres each way around a point. NULL for a bad size or without memory.
SiteShore *site_shore_create(
    const SiteGround *ground, double x, double z, double radius, double step);
void site_shore_destroy(SiteShore *shore);
bool site_shore_covers(const SiteShore *shore, double x, double z);
double site_shore_at(const SiteShore *shore, double x, double z);
double site_shore_least(const SiteShore *shore, SiteRect rect, double step, double pad);

enum { SITE_FRONT_SAMPLES = 64, SITE_FRONT_STEP = 6 };

typedef struct {
    AtlasPoint anchor, toward; // The coast must face away from TOWARD if FACING.
    bool facing, fit; // FIT turns the front to follow a curved coast.
    double length, radius, spread, step;
    const SiteRect *reserved; // Kept 6 m clear of the middle of a front.
    size_t reserved_count;
} SiteFrontQuery;

// A straight run of coast. Its frame has the origin (x, z), x inland along ANGLE and z along the
// coast.
typedef struct {
    double score, x, z, angle;
    double middle; // Of the coast's least and greatest local x.
    double
        coast[SITE_FRONT_SAMPLES]; // Local x of the coast every STEP metres from z = -length / 2.
    uint32_t order;
} SiteFront;

// How many samples a query takes, and the most fronts it can find. 0 for a query out of range.
size_t site_front_samples(const SiteFrontQuery *query);
size_t site_front_limit(const SiteFrontQuery *query);

// Find the runs near the anchor whose coast strays less than SPREAD metres, best first. FRONTS has
// room for site_front_limit. Returns their number.
size_t site_fronts(const SiteGround *ground, const SiteShore *shore, const SiteFrontQuery *query,
    SiteFront *fronts);

#endif
