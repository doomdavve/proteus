#ifndef PROTEUS_BOAT_ROUTE_HARBOUR_H
#define PROTEUS_BOAT_ROUTE_HARBOUR_H

#include "core/boat_route_round.h"
#include "core/boat_route_search.h"

#include <stdbool.h>
#include <stddef.h>

// Checks whole hulls along planned routes against the shore and the hulls at rest, and finds the
// ways in and out of a berth. The world bake and the game use the same code. A harbour borrows its
// chart, which must outlive it, and like the chart belongs to one thread at a time.
typedef struct BoatRouteHarbour BoatRouteHarbour;

typedef struct {
    double length, beam; // Metres.
} BoatRouteHull;

typedef struct {
    BoatRoutePoint at; // Middle of the hull.
    double heading; // atan2(dx, -dz).
} BoatRouteStand;

// The hulls to look past, by the ID they were moored with: a craft's own berths.
typedef struct {
    const int *ids;
    size_t count;
} BoatRouteIgnore;

BoatRouteHarbour *boat_route_harbour_create(BoatRouteChart *chart); // NULL when memory runs out.
void boat_route_harbour_destroy(BoatRouteHarbour *harbour); // NULL is allowed.

BoatRouteChart *boat_route_harbour_chart(const BoatRouteHarbour *harbour);

// A hull at rest. ID is 0 or more; one that is already moored moves. False for invalid values or
// when memory runs out.
bool boat_route_harbour_moor(
    BoatRouteHarbour *harbour, int id, const BoatRouteStand *stand, BoatRouteHull hull);
void boat_route_harbour_leave(BoatRouteHarbour *harbour, int id); // Unknown IDs are allowed.

#define BOAT_ROUTE_HARBOUR_CLEAR (-1)
#define BOAT_ROUTE_HARBOUR_SHORE (-2) // Also anything that is not a number.

// What a hull at STAND touches: CLEAR, SHORE or the ID of the first moored hull in its way. Hulls
// need 0.1 m between them and 0.15 m to the shore. Moored hulls whose middle is over 45 m away
// along an axis are not looked at, so hulls are at most 40 m long.
int boat_route_harbour_blocker(BoatRouteHarbour *harbour, const BoatRouteStand *stand,
    BoatRouteHull hull, BoatRouteIgnore ignore);

// The blocker of the first blocked place along PIECES, sampled every 2 metres. WHERE (may be NULL)
// gets that place, and is left alone when all is CLEAR.
int boat_route_harbour_sweep(BoatRouteHarbour *harbour, const BoatRoundPiece *pieces, size_t count,
    BoatRouteHull hull, BoatRouteIgnore ignore, BoatRouteStand *where);

// Craft only move forward: they leave a berth bow first and come back bow first along an arc.
typedef struct {
    BoatRoundPiece pieces[2];
    size_t count;
} BoatRouteDocking;

#define BOAT_ROUTE_HARBOUR_DOCKINGS 74

// Every way out of the berth at STAND (from it) and into it (to it) that the hull can sweep,
// gentle turns and long runs first. An arc also has 8 clear metres straight before or after it for
// the route to join. LEAVE and ENTER hold BOAT_ROUTE_HARBOUR_DOCKINGS each. False when there is no
// way out or no way in; the counts are set all the same.
bool boat_route_harbour_dockings(BoatRouteHarbour *harbour, const BoatRouteStand *stand,
    BoatRouteHull hull, BoatRouteIgnore ignore, BoatRouteDocking *leave, size_t *leave_count,
    BoatRouteDocking *enter, size_t *enter_count);

#endif
