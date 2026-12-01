#ifndef PROTEUS_BOAT_ROUTE_PATH_H
#define PROTEUS_BOAT_ROUTE_PATH_H

#include "core/boat_route_arc.h"
#include "core/boat_route_leg.h"

// Capacity of a path in memory (G4b: 96, for a multi-stop ferry run of up to four calls; G4a had 72). Native authors (the
// archipelago bake) may use all of it; the
// room and plugin wire formats and the Lua schema keep their original 1..4 pieces.
#define BOAT_ROUTE_PATH_PIECES 96
#define BOAT_ROUTE_PATH_WIRE_PIECES 4

typedef enum { BOAT_ROUTE_PATH_LINE, BOAT_ROUTE_PATH_ARC } BoatRoutePathKind;

typedef struct {
    BoatRoutePathKind kind;
    union {
        BoatRouteLeg line;
        BoatRouteArc arc;
    } shape;
    uint64_t dwell_ticks;
} BoatRoutePathPiece;

typedef struct {
    unsigned count;
    bool loop;
    BoatRoutePathPiece pieces[BOAT_ROUTE_PATH_PIECES];
} BoatRoutePath;

// Adjacent endpoints and headings must agree within 1 mm and 0.001 radians. A zero dwell
// preserves speed across a join; a positive dwell stops at the endpoint. All pieces share the
// simulation tick. Total includes the final dwell.
bool boat_route_path_validate(const BoatRoutePath *path, uint64_t *total_ticks);
// As boat_route_path_evaluate, for a path this caller has just validated with TOTAL_TICKS.
bool boat_route_path_evaluate_valid(const BoatRoutePath *path, uint64_t total_ticks, uint64_t tick,
    BoatRoutePose *pose, double *yaw_rate);
bool boat_route_path_evaluate(
    const BoatRoutePath *path, uint64_t tick, BoatRoutePose *pose, double *yaw_rate);

#endif
