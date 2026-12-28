#ifndef PROTEUS_TRAFFIC_H
#define PROTEUS_TRAFFIC_H

#include "core/boat_route_voyage.h"
#include "worldgen/world_lay.h"

// The boats that sail a finished world by timetable: a ferry between the villages, a fishing boat
// from each fishing harbour to open water and back, and leisure craft from the marinas. Craft with
// no safe voyage are left out with the reason. Nothing here is random.

enum {
    TRAFFIC_CRAFT = 6, // BOAT_SCENE_VESSELS.
    TRAFFIC_CALLS = 4, // BOAT_SERVICE_MAX_STOPS.
    TRAFFIC_ID = 24,
    TRAFFIC_DROPS = 128,
    TRAFFIC_FLOCKS = 4
};

// A berth of the world, by settlement and visitors first.
typedef struct {
    char id[TRAFFIC_ID];
    int32_t settlement, berth;
} TrafficBerth;

// OUT has room for SETTLE_ALL_BERTHS. Returns their number.
size_t traffic_berths(const SettleWorld *settled, TrafficBerth *out);

typedef enum { TRAFFIC_FERRY, TRAFFIC_FISHER, TRAFFIC_LEISURE } TrafficKind;

typedef struct {
    int32_t boat; // SettleBoat.
    SettleColour hull, deck, trim;
} TrafficLook;

// A craft that makes two half circles to port and is home again, on a period of its own.
typedef struct {
    char id[TRAFFIC_ID], vessel[TRAFFIC_ID];
    int32_t settlement;
    BoatRouteStand berth;
    double radius, speed;
    uint64_t dwell_ticks, start_tick, repeat_ticks;
    TrafficLook look;
} TrafficRound;

typedef struct {
    int32_t berth; // A TrafficBerth, or the number of them for the berth of a round.
    int32_t piece; // Of the path, where the craft docks.
} TrafficCall;

typedef struct {
    char id[TRAFFIC_ID], vessel[TRAFFIC_ID];
    int32_t kind, home, target; // Settlements. Only leisure craft have a target.
    BoatRoutePoint far; // The fishing ground or the turning point.
    TrafficLook look;
    int32_t call_count; // The way home included. Others than ferries have their berth here.
    TrafficCall calls[TRAFFIC_CALLS];
    BoatRoutePath path;
    uint64_t total_ticks, start_tick, repeat_ticks, runs;
    double length_m, least_radius_m;
} TrafficCraft;

typedef enum {
    TRAFFIC_NO_SECOND_VILLAGE,
    TRAFFIC_NO_LEG, // A village is left out of the ferry's run for this,
    TRAFFIC_TOO_MANY_PIECES, // or for one of these.
    TRAFFIC_TOUR_TOO_LONG,
    TRAFFIC_NO_VILLAGE_PAIR,
    TRAFFIC_NO_BERTH,
    TRAFFIC_NO_GROUND,
    TRAFFIC_NO_GROUND_ROUTE,
    TRAFFIC_NO_TRIP,
    TRAFFIC_FEWER,
    TRAFFIC_HULL_BLOCKED,
    TRAFFIC_TOO_CLOSE
} TrafficReason;

typedef enum {
    VOYAGE_SAFE, // Or none was tried.
    VOYAGE_APART, // No water with room for the route joins the ends.
    VOYAGE_UNPLANNED, // See RESULT and TRIES.
    VOYAGE_PIECES, // More than a path holds.
    VOYAGE_TOUCHES, // The hull would touch something.
    VOYAGE_LONG // See SECONDS.
} VoyageFault;

typedef struct {
    int32_t fault, result; // BoatRouteVoyageResult.
    BoatRouteTries tries;
    int32_t pieces;
    double seconds;
} TrafficVoyage;

typedef struct {
    int32_t kind, reason;
    int32_t settlement; // Or -1.
    int32_t from, to; // Of the ferry's leg.
    TrafficVoyage voyage; // The last one tried, or the whole run.
    int32_t count; // How many grounds, trips or craft there were.
    int32_t berth, blocker; // BLOCKER is a TrafficBerth or BOAT_ROUTE_HARBOUR_SHORE,
    AtlasPoint at; // and here.
    double metres; // Between the PAIR.
    char pair[2][TRAFFIC_ID];
} TrafficDrop;

typedef struct {
    char id[TRAFFIC_ID];
    double x, z, radius, height;
    int32_t count, follow; // A craft, or -1.
    uint32_t seed;
} TrafficFlock;

typedef struct {
    int32_t berth_count, craft_count, drop_count, flock_count;
    TrafficBerth berths[SETTLE_ALL_BERTHS];
    TrafficCraft crafts[TRAFFIC_CRAFT];
    TrafficDrop drops[TRAFFIC_DROPS];
    TrafficFlock flocks[TRAFFIC_FLOCKS]; // Of gulls.
    uint64_t period_ticks, runs; // Every craft but a round repeats on this.
    double least_m; // The closest that two craft under way come, infinite for fewer than two.
    char least[2][TRAFFIC_ID];
} Traffic;

typedef enum {
    TRAFFIC_DONE,
    TRAFFIC_BAD_INPUT,
    TRAFFIC_NO_MEMORY,
    TRAFFIC_BAD_ROUND // A round touches something, comes near another craft or does not fit in.
} TrafficStatus;

// WORLD is one that world_lay finished with BRIEF. Free the result with traffic_free, which
// accepts NULL. Failure sets *TRAFFIC to NULL.
TrafficStatus world_traffic(const World *world, const WorldBrief *brief, const TrafficRound *rounds,
    size_t round_count, Traffic **traffic);
void traffic_free(Traffic *traffic);

#endif
