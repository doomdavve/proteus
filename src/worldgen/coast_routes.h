#ifndef PROTEUS_COAST_ROUTES_H
#define PROTEUS_COAST_ROUTES_H

#include "worldgen/coast.h"

// Coarse routes over a coast from one harbour to all the others, to open water and through the
// journey's passages. They show whether the coast works for boats, and where its docks must not
// reach.
typedef enum {
    COAST_LEG_FERRY, // To another village.
    COAST_LEG_LEISURE, // To a marina or boathouses.
    COAST_LEG_FISHING, // To a fishing harbour.
    COAST_LEG_GROUND, // From one to open water.
    COAST_LEG_TRIP // Through the passages.
} CoastLegKind;

typedef enum {
    COAST_LEG_OK,
    COAST_LEG_SITE_SHUT, // No water for the hull before the site.
    COAST_LEG_PINCH, // Too narrow at AT.
    COAST_LEG_POND,
    COAST_LEG_OUTSIDE_CROP, // Only joined beyond the edge of the crop,
    COAST_LEG_BOUNDARY_STRIP, // or in the strip along it.
    COAST_LEG_NO_TURNING_ROOM,
    COAST_LEG_SHARP_BEND,
    COAST_LEG_NO_GROUND,
    COAST_LEG_NO_HARBOUR,
    COAST_LEG_PASSAGES_UNREACHED,
    COAST_LEG_ONE_ISLAND,
    COAST_LEG_TOO_LONG
} CoastLegFault;

typedef struct {
    CoastLegKind kind;
    CoastLegFault fault;
    int32_t role, hull_m;
    int32_t site; // The water cell before it, or -1.
    int32_t start, goal; // Of the route, or -1.
    int32_t at, clear_m; // Where it fails, and the clearance there.
    int32_t length_m, sharp_bends;
    int32_t first, count; // Its cells in CoastRoutes.cells. A leg that fails may have a route too.
    int32_t passages, reached, islands; // Of a trip: gone through, within reach, and touched.
    double detour; // Its length over the straight distance, to two decimals. 0 without.
    bool turning_room;
} CoastLeg;

enum { COAST_LAUNCHES = 3, COAST_LEGS = COAST_ROLES * COAST_SITES + 2 };

typedef struct {
    CoastLeg *legs;
    int32_t *cells;
    int32_t *trip_passages; // Indices into Coast.passages, in the order of the trip.
    int32_t leg_count, cell_count;
    int32_t launch, launch_role; // Role -1 for a launch before no village or marina.
    int32_t tried; // Launches there were to try.
    int32_t reached[COAST_ROLES];
    int32_t score;
    double median_detour;
    bool ok;
} CoastRoutes;

// The first of at most TRIES launches from which everything works, or the best of them. LAUNCH is
// tried first, or the journey's own for -1. SITES replaces the coast's unless NULL. Without any
// launch the result has no legs. Free with coast_routes_free. Failure leaves ROUTES zeroed.
CoastStatus coast_routes(const Coast *coast, const CoastSites sites[COAST_ROLES], int32_t launch,
    int32_t tries, CoastRoutes *routes);
void coast_routes_free(CoastRoutes *routes);

#endif
