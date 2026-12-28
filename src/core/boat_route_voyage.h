#ifndef PROTEUS_BOAT_ROUTE_VOYAGE_H
#define PROTEUS_BOAT_ROUTE_VOYAGE_H

#include "core/boat_route_harbour.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Plans whole voyages: out of a berth, through open water, and into another berth or out to a point
// and home again. The world bake and the game use the same code. A plan is a list of lines and arcs
// without speeds; boat_route_voyage_path makes a path of it.

typedef enum {
    BOAT_ROUTE_VOYAGE_OK = 0,
    BOAT_ROUTE_VOYAGE_BERTH, // The hull cannot both leave and enter one of the berths.
    BOAT_ROUTE_VOYAGE_WATER, // No open water joins the ends.
    BOAT_ROUTE_VOYAGE_ROUTE, // It does, but no route tried was safe; see BoatRouteTries.
    BOAT_ROUTE_VOYAGE_TURN, // No room to turn round at the far point.
    BOAT_ROUTE_VOYAGE_SEARCHES, // The limit on route searches was reached.
    BOAT_ROUTE_VOYAGE_CAPACITY, // More pieces than the caller's array.
    BOAT_ROUTE_VOYAGE_INVALID,
    BOAT_ROUTE_VOYAGE_MEMORY
} BoatRouteVoyageResult;

// How many attempts failed for each reason.
typedef struct {
    unsigned search; // No water of the clearance, or none that agrees with the headings.
    unsigned corner; // Too tight.
    unsigned hull; // The hull would touch the shore or another hull near an end.
    unsigned shore; // An arc came too close to the shore in open water.
} BoatRouteTries;

typedef struct {
    double clearance; // Metres of room along the route, less near the ends.
    // Route searches left, which are most of the cost; each one is counted down. NULL: no limit.
    int *searches;
    BoatRouteTries *tries; // Added to; may be NULL.
} BoatRouteLimits;

#define BOAT_ROUTE_VOYAGE_CLEARANCE 22.0 // Suits craft of up to 11 metres.

// A route from FROM to TO that leaves and arrives along their headings, on straight water that the
// hull can pass. A harbour apron lets the route closer to the shore near that end.
typedef struct {
    BoatRouteStand from, to;
    bool from_apron, to_apron;
    BoatRouteHull hull;
    BoatRouteIgnore ignore;
} BoatRouteJoin;
BoatRouteVoyageResult boat_route_voyage_join(BoatRouteHarbour *harbour, const BoatRouteJoin *join,
    const BoatRouteLimits *limits, BoatRoundPiece *pieces, size_t capacity, size_t *count);

typedef struct {
    int id; // As it is or would be moored: the craft's own hull there is looked past.
    BoatRouteStand stand;
    BoatRouteHull hull; // Of the craft, or the largest that the berth takes.
} BoatRouteBerth;

// Pieces [0, LEAVE) go out of the berth and [ENTER, COUNT) into one. TURN is the half circle at the
// far point of a round trip, and COUNT for a voyage without one.
typedef struct {
    size_t count, leave, turn, enter;
} BoatRouteVoyage;

// From one berth to another.
BoatRouteVoyageResult boat_route_voyage_leg(BoatRouteHarbour *harbour, const BoatRouteBerth *from,
    const BoatRouteBerth *to, const BoatRouteLimits *limits, BoatRoundPiece *pieces,
    size_t capacity, BoatRouteVoyage *voyage);
// From a berth to open water at FAR, round, and back to the berth.
BoatRouteVoyageResult boat_route_voyage_trip(BoatRouteHarbour *harbour, const BoatRouteBerth *berth,
    BoatRoutePoint far, const BoatRouteLimits *limits, BoatRoundPiece *pieces, size_t capacity,
    BoatRouteVoyage *voyage);

#define BOAT_ROUTE_VOYAGE_DOCK_SPEED 2.2 // Metres per second in and out of a berth.

// Piece N of a voyage with its time and stay, as below, without checking the whole.
bool boat_route_voyage_piece(const BoatRoundPiece *pieces, const BoatRouteVoyage *voyage, size_t n,
    double speed, uint64_t dwell_ticks, BoatRoutePathPiece *out);

// The path of a voyage at SPEED metres per second, slower at the berths and in the turn. It stops
// for DWELL_TICKS after the turn, or at the end when there is none. False as for
// boat_route_round_path.
bool boat_route_voyage_path(const BoatRoundPiece *pieces, const BoatRouteVoyage *voyage,
    double speed, uint64_t dwell_ticks, BoatRoutePath *path);

#endif
