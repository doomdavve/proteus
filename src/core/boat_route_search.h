#ifndef PROTEUS_BOAT_ROUTE_SEARCH_H
#define PROTEUS_BOAT_ROUTE_SEARCH_H

#include "core/boat_map.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Finds open-water routes for craft: a clearance chart of one body of water, a search over it and
// the straightening of what the search finds. The world bake (tools/route_search.py) and the game
// use the same code. Coordinates are simulation X/Z metres.
//
// A chart is built once per map and answers any number of questions. Questions fill its memos and
// scratch, so a chart belongs to one thread at a time; the answers do not depend on earlier ones.
typedef struct BoatRouteChart BoatRouteChart;

typedef struct {
    double x, z;
} BoatRoutePoint;

typedef struct {
    double min_x, min_z, max_x, max_z;
    const BoatRoutePoint (*shore)[2]; // Edges between water and land.
    size_t shore_count;
    const BoatRoutePoint (*water)[3]; // Triangles of either winding.
    size_t water_count;
    BoatRoutePoint origin; // A point of the body of water that routes stay in.
} BoatRouteWater;

// Metres between the points a search may pass, and the most a clearance can be.
#define BOAT_ROUTE_SEARCH_STEP 16.0
#define BOAT_ROUTE_SEARCH_CLEAR_MAX 60.0

// NULL for invalid input or when memory runs out. WATER is copied.
BoatRouteChart *boat_route_chart_create(const BoatRouteWater *water);
// The chart of a prepared collision map, over the bounds of its water.
BoatRouteChart *boat_route_chart_create_map(const BoatMap *map, BoatRoutePoint origin);
void boat_route_chart_destroy(BoatRouteChart *chart); // NULL is allowed.

// Metres to the nearest shore, a little under the true distance and at most
// BOAT_ROUTE_SEARCH_CLEAR_MAX; -1 on land, off the chart and in other bodies of water.
double boat_route_chart_clear(BoatRouteChart *chart, double x, double z);

// Whether the point is on water, in any body of it, with the shore at least CLEARANCE metres away:
// exact, for clearances of a few metres.
bool boat_route_chart_afloat(const BoatRouteChart *chart, double x, double z, double clearance);

// Samples the segment FROM-TO every 6 metres and returns the number of the first sample with less
// than CLEARANCE metres, storing what it has in FOUND (may be NULL); -1 when there is none.
int boat_route_chart_blocked(BoatRouteChart *chart, const BoatRoutePoint *from,
    const BoatRoutePoint *to, double clearance, double *found);

// The search lattice for CLEARANCE: 1 where a point has that much room. Point (i, j) lies at
// (min_x + 40 + 16 i, min_z + 40 + 16 j) and has the index (i + 1) * (rows + 2) + j + 1; the border
// around them is 0. Valid until the next call with this chart; NULL when memory runs out.
const uint8_t *boat_route_chart_lattice(
    BoatRouteChart *chart, double clearance, int *columns, int *rows);

typedef enum {
    BOAT_ROUTE_SEARCH_FOUND = 0,
    BOAT_ROUTE_SEARCH_NONE, // No water of this clearance joins the ends.
    BOAT_ROUTE_SEARCH_START, // No clear point near the start.
    BOAT_ROUTE_SEARCH_GOAL, // No clear point near the goal.
    BOAT_ROUTE_SEARCH_CAPACITY, // Found, but longer than the caller's array; COUNT has the length.
    BOAT_ROUTE_SEARCH_INVALID,
    BOAT_ROUTE_SEARCH_MEMORY
} BoatRouteSearchResult;

typedef struct {
    BoatRoutePoint start, goal;
    double clearance; // Metres of room along the route.
    // Within this many metres of an end, 4 metres of room is enough (a harbour apron). 0: no apron.
    double start_apron, goal_apron;
    const BoatRoutePoint *avoid; // The route keeps away from the lattice points around these.
    size_t avoid_count;
} BoatRouteQuery;

// A short route as neighbouring lattice points, from the one nearest the start to the one nearest
// the goal. It favours speed: the route may be somewhat longer than the shortest one.
BoatRouteSearchResult boat_route_chart_search(BoatRouteChart *chart, const BoatRouteQuery *query,
    BoatRoutePoint *path, size_t capacity, size_t *count);

// Leaves out the points of PATH that a straight line with CLEARANCE metres of room can pass,
// looking at most REACH points ahead. OUT holds COUNT points. Returns how many remain.
size_t boat_route_chart_straighten(BoatRouteChart *chart, const BoatRoutePoint *path, size_t count,
    double clearance, size_t reach, BoatRoutePoint *out);

#endif
