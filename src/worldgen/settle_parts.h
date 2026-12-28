#ifndef PROTEUS_SETTLE_PARTS_H
#define PROTEUS_SETTLE_PARTS_H

// Shared by the settle*.c files only.
#include "worldgen/settle.h"
#include "worldgen/world_random.h"

#define SETTLE_RELIEF 3.4 // Most under a house. Its plinth may be 4 m, and the mesh adds some.

enum {
    SETTLE_YARD_X = 22, // The ground of a workshop.
    SETTLE_YARD_Z = 34,
    // Everything a plan puts down.
    SETTLE_OBSTACLES = 2 + SETTLE_PLANS * 128,
    SETTLE_RESERVED = 1 + SETTLE_SITES,
    SETTLE_KNOTS = 10,
    SETTLE_WHARVES = 10,
    SETTLE_REACH = 190, // Of a village from its centre.
    SETTLE_PARCEL = 6, // Between the places tried for houses.
    SETTLE_PARCELS = (2 * (SETTLE_REACH / SETTLE_PARCEL) + 1)
        * (2 * (SETTLE_REACH / SETTLE_PARCEL) + 1)
};

// x points inland along ANGLE and z along the coast.
typedef struct {
    AtlasPoint origin;
    double angle, c, s;
} SettleFrame;

typedef struct {
    double key;
    AtlasPoint at;
} SettleParcel;

// The world being laid out. The plan in progress is plans[count].
typedef struct {
    const SettleBrief *brief;
    SettleWorld *world;
    const SiteShore *shore; // Around the plan in progress.
    SiteFront *fronts;
    size_t front_room;
    SettleParcel *parcels;
    size_t obstacle_count, reserved_count;
    int32_t berths; // In all plans.
    bool failed; // Out of memory.
    SiteObstacle obstacles[SETTLE_OBSTACLES];
    SiteRect reserved[SETTLE_RESERVED];
} Settler;

// What to return to when something does not fit.
typedef struct {
    size_t obstacles;
    int32_t berths;
    int32_t docks, moored; // Of the plan in progress.
} SettleMark;

// A line of docks along the coast, joined at knots (x inland, z along) of FRAME.
typedef struct {
    SettleFrame frame;
    AtlasPoint knots[SETTLE_KNOTS];
    int32_t count;
    bool curved;
} SettleQuay;

// Boats on the two sides of a pier, from the shore outwards.
typedef struct {
    int32_t count[2];
    SettleBoat boats[2][2];
} SettleSlots;

// Boathouses side by side behind a straight wharf.
typedef struct {
    SettleFrame frame;
    double x, z, length; // The wharf's middle line and its first end.
    double depth; // Of the sheds.
} SettleRow;

SettleFrame settle_frame(AtlasPoint origin, double angle);
AtlasPoint settle_at(const SettleFrame *f, double x, double z);
SiteRect settle_rect(AtlasPoint centre, double width, double depth, double angle);
double settle_distance(AtlasPoint a, AtlasPoint b);

static inline Settlement *settle_plan(Settler *s) { return &s->world->plans[s->world->count]; }
SettleMark settle_mark(Settler *s);
void settle_return(Settler *s, SettleMark mark);
void settle_block_out(Settler *s, SiteRect rect, SiteKind kind);
bool settle_clear(const Settler *s, SiteRect rect, double margin);
// Whether a village's DOCK leaves the routes free, so that it looks for another place for it and is
// not given up. The start's harbour closes what it must.
bool settle_open(const Settler *s, SettleLine dock);

// settle_quay.c: docks and the boats at them.
int settle_quays(Settler *s, AtlasPoint anchor, double length, SettleQuay out[SETTLE_WHARVES]);
double settle_quay_x(const SettleQuay *q, double z);
double settle_quay_length(const SettleQuay *q);
bool settle_add_quay(Settler *s, const SettleQuay *q);
bool settle_add_pier(Settler *s, const SettleFrame *f, double x, double z, SettleSlots slots);
bool settle_add_landing(Settler *s, const SettleQuay *q, SettleSlots slots);
void settle_add_alongside(Settler *s, const SettleQuay *q, double z, SettleBoat boat);
// A wharf with COUNT sheds, at most RADIUS from ANCHOR and with TOWARD (or NULL) behind it.
bool settle_add_row(Settler *s, AtlasPoint anchor, int count, double extra, double radius,
    const AtlasPoint *toward, bool fit, bool mixed, WorldRandom *random, SettleRow *row);
SettleQuay settle_row_quay(const SettleRow *row);

// settle_house.c
void settle_add_houses(Settler *s, AtlasPoint centre, int count, WorldRandom *random);
bool settle_add_house(Settler *s, SiteRect rect, double angle, double spacing, SettleColour colour);
void settle_add_paths(Settler *s, const AtlasPoint *roots, int count);

// settle_place.c: whole plans. False when the site holds none.
bool settle_village(Settler *s, const SettleSite *site, int houses, bool large, WorldRandom random);
bool settle_marina(Settler *s, const SettleSite *site, WorldRandom random);
bool settle_fishing(Settler *s, const SettleSite *site, WorldRandom random);
bool settle_boathouses(Settler *s, const SettleSite *site, WorldRandom random);
void settle_paint(Settlement *plan, WorldRandom random);

#endif
