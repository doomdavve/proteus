#ifndef PROTEUS_TRAFFIC_PARTS_H
#define PROTEUS_TRAFFIC_PARTS_H

// Shared by traffic*.c only.
#include "core/boat_clock.h"
#include "core/boat_route_math.h"
#include "worldgen/traffic.h"

#define TRAFFIC_SECONDS(s) ((uint64_t)(s) * BOAT_TICK_HZ)

typedef struct {
    Traffic *out;
    const World *world;
    const WorldBrief *brief;
    BoatRouteHarbour *harbour;
    int64_t body;
    uint8_t *cells; // The route lattice: 1 where a point has the room, with a border of 0.
    int columns, rows;
    uint8_t *reach[SETTLE_ALL_BERTHS]; // The cells that a route from the berth can get to.
    BoatRoundPiece *pieces[TRAFFIC_CRAFT]; // Of each craft, PATH.count of them.
    BoatRoundPiece *work; // Room for a voyage.
    bool failed; // Out of memory.
} Router;

void traffic_drop(Router *r, TrafficDrop drop);
const SettleBerth *traffic_berth(const Router *r, int32_t berth);
void traffic_remove(Router *r, int32_t craft);

// Give the craft their start ticks, so that they keep apart, and leave out those that cannot.
void traffic_schedule(Router *r);
// Add craft with a period of their own. False if one is in the way.
bool traffic_add_rounds(Router *r, const TrafficRound *rounds, size_t count);

#endif
