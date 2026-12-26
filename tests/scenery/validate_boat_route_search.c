// Route search, corner rounding, hull checks and voyage planning on a made-up bay and, given a
// world pack, on the map as the game loads it.
#include "core/boat_route_harbour.h"
#include "core/boat_route_round.h"
#include "core/boat_route_search.h"
#include "core/boat_route_voyage.h"
#include "scenery/boat_world_pack.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { PATH = 4096 };

static BoatRoutePoint path[PATH], line[PATH];
static BoatRoundPiece pieces[2 * PATH];
static const double radii[] = { 60, 40, 28, 20, 14, 10, 7 };
enum { RADII = sizeof(radii) / sizeof(*radii) };

static double span(BoatRoutePoint a, BoatRoutePoint b)
{
    return sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

// A 640 x 480 m bay. A pier of land, 40 m wide, leaves its south side with a gap of GAP metres to
// the north shore. All water is one rectangle less the pier.
static BoatRouteChart *bay(double gap)
{
    const double w = 640, h = 480;
    const BoatRoutePoint a = { 0, 0 }, b = { w, 0 }, c = { w, h }, d = { 0, h };
    const BoatRoutePoint p = { 300, gap }, q = { 340, gap }, r = { 340, h }, s = { 300, h };
    const BoatRoutePoint n = { 300, 0 }, m = { 340, 0 };
    const BoatRoutePoint shore[][2]
        = { { a, b }, { b, c }, { c, r }, { r, q }, { q, p }, { p, s }, { s, d }, { d, a } };
    const BoatRoutePoint water[][3]
        = { { a, n, s }, { a, s, d }, { n, m, q }, { q, p, n }, { m, b, c }, { m, c, r } };
    BoatRouteWater bay = { .max_x = w,
        .max_z = h,
        .shore = shore,
        .shore_count = 8,
        .water = water,
        .water_count = 6,
        .origin = { 100, 240 } };
    return boat_route_chart_create(&bay);
}

static int synthetic(void)
{
    BoatRouteChart *chart = bay(160);
    CHECK(chart);
    CHECK(boat_route_chart_clear(chart, 150, 240) == BOAT_ROUTE_SEARCH_CLEAR_MAX);
    double near_pier = boat_route_chart_clear(chart, 270, 300);
    CHECK(near_pier > 28 && near_pier <= 30);
    CHECK(boat_route_chart_clear(chart, 320, 300) == -1); // On the pier.
    CHECK(boat_route_chart_clear(chart, -500, 0) == -1);
    CHECK(boat_route_chart_clear(chart, NAN, 0) == -1);
    CHECK(boat_route_chart_clear(chart, 1e300, INFINITY) == -1);

    size_t count = 0, again = 0;
    BoatRouteQuery query = { .start = { 120, 400 }, .goal = { 520, 400 }, .clearance = 22 };
    CHECK(boat_route_chart_search(chart, &query, path, PATH, &count) == BOAT_ROUTE_SEARCH_FOUND);
    CHECK(count > 2 && span(path[0], query.start) < 16 && span(path[count - 1], query.goal) < 16);
    for (size_t i = 0; i < count; ++i) {
        CHECK(boat_route_chart_clear(chart, path[i].x, path[i].z) >= 22);
        CHECK(!i || span(path[i - 1], path[i]) < 23);
    }
    size_t kept = boat_route_chart_straighten(chart, path, count, 22, PATH, line);
    CHECK(kept >= 3 && kept < count); // It has to go round the pier.
    CHECK(!memcmp(&line[0], &path[0], sizeof(*path)));
    CHECK(!memcmp(&line[kept - 1], &path[count - 1], sizeof(*path)));
    double found = 0;
    for (size_t i = 1; i < kept; ++i)
        CHECK(boat_route_chart_blocked(chart, &line[i - 1], &line[i], 21, NULL) == -1);
    CHECK(
        boat_route_chart_blocked(chart, &path[0], &path[count - 1], 22, &found) > 0 && found < 22);
    CHECK(boat_route_chart_straighten(chart, path, 1, 22, PATH, line) == 1);
    CHECK(boat_route_chart_straighten(chart, path, 0, 22, PATH, line) == 0);

    // The same question gives the same bytes, whatever was asked in between.
    BoatRouteQuery other = { .start = query.goal,
        .goal = query.start,
        .clearance = 30,
        .avoid = &query.start,
        .avoid_count = 1 };
    BoatRouteSearchResult result = boat_route_chart_search(chart, &other, line, PATH, &again);
    CHECK(result == BOAT_ROUTE_SEARCH_FOUND);
    for (size_t i = 0; i < again; ++i)
        CHECK(span(line[i], query.start) > 15);
    CHECK(boat_route_chart_search(chart, &query, line, PATH, &again) == BOAT_ROUTE_SEARCH_FOUND);
    CHECK(again == count && !memcmp(path, line, count * sizeof(*path)));
    CHECK(boat_route_chart_search(chart, &query, line, 2, &again) == BOAT_ROUTE_SEARCH_CAPACITY);
    CHECK(again == count);

    // Failures: an end on land, an end close to shore without an apron, a query that is not one.
    BoatRouteQuery bad = query;
    bad.start = (BoatRoutePoint) { -4000, 0 };
    CHECK(boat_route_chart_search(chart, &bad, line, PATH, &again) == BOAT_ROUTE_SEARCH_START);
    bad = query;
    bad.goal.z = NAN;
    CHECK(boat_route_chart_search(chart, &bad, line, PATH, &again) == BOAT_ROUTE_SEARCH_GOAL);
    CHECK(boat_route_chart_search(chart, NULL, line, PATH, &again) == BOAT_ROUTE_SEARCH_INVALID);
    boat_route_chart_destroy(chart);

    // A gap by the north shore, inside the 40 m margin that the search lattice leaves out.
    chart = bay(40);
    CHECK(chart);
    CHECK(boat_route_chart_search(chart, &query, path, PATH, &count) == BOAT_ROUTE_SEARCH_NONE);
    query.clearance = 3;
    CHECK(boat_route_chart_search(chart, &query, path, PATH, &count) == BOAT_ROUTE_SEARCH_NONE);
    boat_route_chart_destroy(chart);

    BoatRouteWater empty = { .max_x = 640, .max_z = 480 };
    CHECK(!boat_route_chart_create(&empty) && !boat_route_chart_create(NULL));
    CHECK(!boat_route_chart_create_map(NULL, (BoatRoutePoint) { 0, 0 }));
    boat_route_chart_destroy(NULL);
    return 0;
}

static int rounding(void)
{
    // Right, straight on, left: line, arc, line, line, arc, line.
    const BoatRoutePoint points[]
        = { { 0, 0 }, { 0, -300 }, { 200, -300 }, { 400, -300 }, { 400, -600 } };
    size_t count = 0;
    BoatRoundCorner corner = { 0 };
    CHECK(boat_route_round(points, 5, radii, RADII, pieces, 7, &count, &corner)
        == BOAT_ROUTE_ROUND_OK);
    CHECK(count == 6);
    for (size_t i = 0; i < count; ++i)
        CHECK((pieces[i].kind == BOAT_ROUTE_PATH_ARC) == (i == 1 || i == 4));
    CHECK(pieces[1].radius == 60 && pieces[1].sweep > 0 && pieces[4].sweep < 0);
    CHECK(fabs(pieces[1].start.z + 240) < 1e-9 && fabs(pieces[1].end.x - 60) < 1e-9);
    CHECK(!memcmp(&pieces[0].start, &points[0], sizeof(*points)));
    CHECK(!memcmp(&pieces[5].end, &points[4], sizeof(*points)));

    // The craft drives it: from end to end, near the speed asked for, turning no tighter than 60 m.
    BoatRoutePath route;
    CHECK(boat_route_round_path(pieces, count, 6, &route));
    uint64_t total = 0;
    CHECK(boat_route_path_validate(&route, &total));
    double length = 0;
    for (size_t i = 0; i < count; ++i)
        length += boat_round_piece_length(&pieces[i]);
    CHECK(fabs((double)total / 120 - length / 6) < .1);
    for (uint64_t tick = 0; tick <= total; tick += 30) {
        BoatRoutePose pose;
        double yaw;
        CHECK(boat_route_path_evaluate_valid(&route, total, tick, &pose, &yaw));
        CHECK(pose.speed <= 9.01 && fabs(yaw) <= pose.speed / 60 + 1e-9);
    }

    // A smaller array gets the number it needs; a tight corner is named.
    CHECK(boat_route_round(points, 5, radii, RADII, pieces, 2, &count, NULL)
        == BOAT_ROUTE_ROUND_CAPACITY);
    CHECK(count == 6);
    const BoatRoutePoint tight[] = { { 0, 0 }, { 0, -300 }, { 10, -300 }, { 10, 0 } };
    CHECK(boat_route_round(tight, 4, radii, RADII, pieces, 7, &count, &corner)
        == BOAT_ROUTE_ROUND_CORNER);
    CHECK(corner.point == 1 && corner.room_out == 5 && fabs(corner.turn - 1.570796) < 1e-6);
    CHECK(boat_route_round(tight, 4, NULL, 0, pieces, 7, &count, NULL) == BOAT_ROUTE_ROUND_CORNER);

    const BoatRoutePoint nowhere[] = { { 0, 0 }, { NAN, 1 } };
    const double flat = 0;
    CHECK(boat_route_round(nowhere, 2, radii, RADII, pieces, 7, &count, NULL)
        == BOAT_ROUTE_ROUND_INVALID);
    CHECK(boat_route_round(points, 1, radii, RADII, pieces, 7, &count, NULL)
        == BOAT_ROUTE_ROUND_INVALID);
    CHECK(
        boat_route_round(points, 5, &flat, 1, pieces, 7, &count, NULL) == BOAT_ROUTE_ROUND_INVALID);
    CHECK(
        boat_route_round(points, 5, radii, RADII, pieces, 7, &count, NULL) == BOAT_ROUTE_ROUND_OK);
    CHECK(!boat_route_round_path(pieces, count, 0, &route));
    CHECK(!boat_route_round_path(pieces, 0, 6, &route));
    CHECK(!boat_route_round_path(pieces, BOAT_ROUTE_PATH_PIECES + 1, 6, &route));
    pieces[2].start.x += 1; // Pieces that do not join.
    CHECK(!boat_route_round_path(pieces, count, 6, &route));
    return 0;
}

static const BoatRouteIgnore none = { 0 };

static int mooring(void)
{
    BoatRouteChart *chart = bay(160);
    BoatRouteHarbour *harbour = boat_route_harbour_create(chart);
    CHECK(chart && harbour && !boat_route_harbour_create(NULL));
    CHECK(boat_route_chart_afloat(chart, 299, 300, .9)); // A metre off the pier.
    CHECK(!boat_route_chart_afloat(chart, 299, 300, 1.1));
    CHECK(
        !boat_route_chart_afloat(chart, 320, 300, 0) && !boat_route_chart_afloat(chart, NAN, 0, 0));

    // Alongside the pier, bow north. The side of a 3.7 m wide hull is 1.85 m from its middle.
    const BoatRouteHull hull = { 11, 3.7 };
    const BoatRouteStand berth = { { 297, 400 }, 0 }, close = { { 298.1, 400 }, 0 };
    CHECK(boat_route_harbour_blocker(harbour, &berth, hull, none) == BOAT_ROUTE_HARBOUR_CLEAR);
    CHECK(boat_route_harbour_blocker(harbour, &close, hull, none) == BOAT_ROUTE_HARBOUR_SHORE);

    // A neighbour ahead of it: in the way, unless it is looked past, moves off or leaves.
    const int seven = 7;
    const BoatRouteIgnore neighbour = { &seven, 1 };
    BoatRouteStand ahead = { { 297, 390 }, 0 };
    CHECK(boat_route_harbour_moor(harbour, 7, &ahead, hull));
    CHECK(boat_route_harbour_blocker(harbour, &berth, hull, none) == 7);
    CHECK(boat_route_harbour_blocker(harbour, &berth, hull, neighbour) == BOAT_ROUTE_HARBOUR_CLEAR);
    ahead.at.z = 388.5;
    CHECK(boat_route_harbour_moor(harbour, 7, &ahead, hull));
    CHECK(boat_route_harbour_blocker(harbour, &berth, hull, none) == BOAT_ROUTE_HARBOUR_CLEAR);

    // Straight out is blocked by it, a turn to the open side is not.
    const BoatRoundPiece out = boat_round_line(berth.at, (BoatRoutePoint) { 297, 370 });
    BoatRouteStand where = { 0 };
    CHECK(boat_route_harbour_sweep(harbour, &out, 1, hull, none, &where) == 7);
    CHECK(where.at.z < 400 && where.at.z > 397 && where.heading == 0);
    static BoatRouteDocking leave[BOAT_ROUTE_HARBOUR_DOCKINGS], enter[BOAT_ROUTE_HARBOUR_DOCKINGS];
    size_t leaves = 0, enters = 0;
    ahead.at.z = 370;
    CHECK(boat_route_harbour_moor(harbour, 7, &ahead, hull));
    CHECK(boat_route_harbour_dockings(harbour, &berth, hull, none, leave, &leaves, enter, &enters));
    size_t with = leaves;
    for (size_t i = 0; i < leaves; ++i) {
        CHECK(leave[i].count == 2 && leave[i].pieces[1].sweep < 0); // Left, away from the pier.
        CHECK(!memcmp(&leave[i].pieces[0].start, &berth.at, sizeof(berth.at)));
        BoatRoutePath route;
        CHECK(boat_route_round_path(leave[i].pieces, leave[i].count, 2.2, &route));
    }
    for (size_t i = 0; i < enters; ++i) {
        CHECK(!memcmp(&enter[i].pieces[1].end, &berth.at, sizeof(berth.at)));
        CHECK(fabs(enter[i].pieces[1].end_heading) < 1e-9);
        BoatRoutePath route;
        CHECK(boat_route_round_path(enter[i].pieces, enter[i].count, 2.2, &route));
    }
    boat_route_harbour_leave(harbour, 7);
    boat_route_harbour_leave(harbour, 7);
    CHECK(boat_route_harbour_sweep(harbour, &out, 1, hull, none, NULL) == BOAT_ROUTE_HARBOUR_CLEAR);
    CHECK(boat_route_harbour_dockings(harbour, &berth, hull, none, leave, &leaves, enter, &enters));
    CHECK(leaves >= with + 2 && leave[0].count == 1); // Now straight out as well.

    // Many hulls, bad values.
    for (int i = 0; i < 100; ++i) {
        ahead = (BoatRouteStand) { { 40 + 2.0 * i, 60 }, 0 };
        CHECK(boat_route_harbour_moor(harbour, i, &ahead, (BoatRouteHull) { 6, 1.5 }));
    }
    ahead = (BoatRouteStand) { { 238, 64 }, 0 };
    CHECK(boat_route_harbour_blocker(harbour, &ahead, (BoatRouteHull) { 6, 1.5 }, none) == 99);
    ahead.at.x = NAN;
    CHECK(!boat_route_harbour_moor(harbour, 1, &ahead, hull));
    CHECK(!boat_route_harbour_moor(harbour, -1, &berth, hull));
    CHECK(!boat_route_harbour_moor(harbour, 1, &berth, (BoatRouteHull) { 300, 3 }));
    CHECK(boat_route_harbour_blocker(harbour, &ahead, hull, none) == BOAT_ROUTE_HARBOUR_SHORE);
    CHECK(
        !boat_route_harbour_dockings(harbour, &close, hull, none, leave, &leaves, enter, &enters));
    CHECK(!leaves && !enters);
    boat_route_harbour_destroy(harbour);
    boat_route_harbour_destroy(NULL);
    boat_route_chart_destroy(chart);
    return 0;
}

// The whole voyage as a craft sails it: along water, clear of the hulls at rest but its own.
static int sailed(BoatRouteHarbour *harbour, const BoatRouteVoyage *v, BoatRouteHull hull,
    BoatRouteIgnore own, uint64_t dwell)
{
    CHECK(v->leave > 0 && v->leave < v->enter && v->enter < v->count);
    CHECK(boat_route_harbour_sweep(harbour, pieces, v->count, hull, own, NULL)
        == BOAT_ROUTE_HARBOUR_CLEAR);
    BoatRoutePath path_there, still;
    uint64_t total = 0, moving = 0;
    CHECK(boat_route_voyage_path(pieces, v, 8, dwell, &path_there));
    CHECK(boat_route_voyage_path(pieces, v, 8, 0, &still));
    CHECK(boat_route_path_validate(&path_there, &total));
    CHECK(boat_route_path_validate(&still, &moving) && total == moving + dwell);
    CHECK(path_there.pieces[v->turn < v->count ? v->turn : v->count - 1].dwell_ticks == dwell);
    return 0;
}

static int voyages(void)
{
    BoatRouteChart *chart = bay(160);
    BoatRouteHarbour *harbour = boat_route_harbour_create(chart);
    CHECK(chart && harbour);
    // On either side of the pier, both bow north, with a neighbour behind each.
    const BoatRouteHull hull = { 11, 3.7 };
    const BoatRouteBerth west = { 1, { { 297, 400 }, 0 }, hull },
                         east = { 2, { { 343, 400 }, 0 }, hull };
    const BoatRouteStand behind = { { 297, 430 }, 0 };
    CHECK(boat_route_harbour_moor(harbour, 1, &west.stand, hull));
    CHECK(boat_route_harbour_moor(harbour, 2, &east.stand, hull));
    CHECK(boat_route_harbour_moor(harbour, 3, &behind, hull));
    int searches = 100;
    BoatRouteTries tries = { 0 };
    BoatRouteLimits limits = { BOAT_ROUTE_VOYAGE_CLEARANCE, &searches, &tries };
    BoatRouteVoyage v = { 0 };
    const int own[] = { 1, 2 };
    CHECK(boat_route_voyage_leg(harbour, &west, &east, &limits, pieces, PATH, &v)
        == BOAT_ROUTE_VOYAGE_OK);
    CHECK(!memcmp(&pieces[0].start, &west.stand.at, sizeof(BoatRoutePoint)));
    CHECK(!memcmp(&pieces[v.count - 1].end, &east.stand.at, sizeof(BoatRoutePoint)));
    CHECK(v.turn == v.count && searches < 98 && searches > 0);
    CHECK(!sailed(harbour, &v, hull, (BoatRouteIgnore) { own, 2 }, 2400));
    int used = 100 - searches;
    size_t needed = v.count;

    // The same again within exactly the searches and the room that it takes, and with less.
    searches = used;
    limits.tries = NULL;
    CHECK(boat_route_voyage_leg(harbour, &west, &east, &limits, pieces, needed, &v)
        == BOAT_ROUTE_VOYAGE_OK);
    CHECK(v.count == needed && searches == 0);
    searches = used - 1;
    CHECK(boat_route_voyage_leg(harbour, &west, &east, &limits, pieces, needed, &v)
        == BOAT_ROUTE_VOYAGE_SEARCHES);
    limits.searches = NULL;
    for (size_t room = 0; room < needed; ++room)
        CHECK(boat_route_voyage_leg(harbour, &west, &east, &limits, pieces, room, &v)
            == BOAT_ROUTE_VOYAGE_CAPACITY);

    // Out to the middle of the western water and home.
    CHECK(boat_route_voyage_trip(
              harbour, &west, (BoatRoutePoint) { 130, 200 }, &limits, pieces, PATH, &v)
        == BOAT_ROUTE_VOYAGE_OK);
    CHECK(v.turn > v.leave && v.turn < v.enter && pieces[v.turn].radius == 45);
    CHECK(!memcmp(&pieces[0].start, &pieces[v.count - 1].end, sizeof(BoatRoutePoint)));
    CHECK(!sailed(harbour, &v, hull, (BoatRouteIgnore) { own, 1 }, 600));

    // Why not: no way out, no water, no room to turn, nonsense.
    const BoatRouteBerth ashore = { 4, { { 320, 400 }, 0 }, hull };
    CHECK(boat_route_voyage_leg(harbour, &west, &ashore, &limits, pieces, PATH, &v)
        != BOAT_ROUTE_VOYAGE_OK);
    CHECK(boat_route_voyage_trip(
              harbour, &west, (BoatRoutePoint) { -900, 0 }, &limits, pieces, PATH, &v)
        == BOAT_ROUTE_VOYAGE_WATER);
    CHECK(boat_route_voyage_trip(
              harbour, &west, (BoatRoutePoint) { NAN, 0 }, &limits, pieces, PATH, &v)
        == BOAT_ROUTE_VOYAGE_INVALID);
    CHECK(boat_route_voyage_leg(harbour, &west, &east, NULL, pieces, PATH, &v)
        == BOAT_ROUTE_VOYAGE_INVALID);
    boat_route_harbour_destroy(harbour);
    boat_route_chart_destroy(chart);
    // A gap that is too narrow for the clearance.
    chart = bay(60);
    harbour = boat_route_harbour_create(chart);
    CHECK(harbour);
    CHECK(boat_route_voyage_leg(harbour, &west, &east, &limits, pieces, PATH, &v)
        == BOAT_ROUTE_VOYAGE_WATER);
    boat_route_harbour_destroy(harbour);
    boat_route_chart_destroy(chart);
    return 0;
}

// The berths that a craft can leave and come back to with every other hull at rest: a few in each
// harbour, as most lie between neighbours.
static int berths(const BoatSceneDefinition *scene, const BoatMap *map, BoatRouteChart *chart)
{
    static BoatRouteDocking leave[BOAT_ROUTE_HARBOUR_DOCKINGS], enter[BOAT_ROUTE_HARBOUR_DOCKINGS];
    BoatRouteHarbour *harbour = boat_route_harbour_create(chart);
    CHECK(harbour);
    static BoatRouteBerth ready[BOAT_SCENE_BERTHS];
    unsigned open = 0, ways = 0;
    clock_t began = clock();
    for (unsigned pass = 0; pass < 2; ++pass)
        for (unsigned n = 0; n < scene->berth_count; ++n) {
            const BoatSceneBerth *b = &scene->berths[n];
            BoatModelSpec spec = boat_scene_berth_resolve(b);
            BoatRouteHull hull = { spec.length, spec.beam };
            BoatRouteStand stand = { { b->x, b->z }, b->heading };
            if (!pass) {
                CHECK(b->empty || boat_route_harbour_moor(harbour, (int)n, &stand, hull));
                continue;
            }
            const int self = (int)n;
            size_t leaves, enters;
            if (!boat_route_harbour_dockings(harbour, &stand, hull, (BoatRouteIgnore) { &self, 1 },
                    leave, &leaves, enter, &enters))
                continue;
            ready[open++] = (BoatRouteBerth) { (int)n, stand, hull };
            ways += (unsigned)(leaves + enters);
            for (size_t i = 0; i < leaves + enters; ++i) {
                const BoatRouteDocking *way = i < leaves ? &leave[i] : &enter[i - leaves];
                for (size_t p = 0; p < way->count; ++p)
                    for (int k = 0; k <= 8; ++k) {
                        BoatRoutePoint at = boat_round_piece_at(&way->pieces[p], k / 8.0);
                        CHECK(boat_map_physical_water(map, (BoatVec2) { (float)at.x, (float)at.z },
                            (float)hull.beam / 2 - .2f));
                    }
            }
        }
    double ms = 1e3 * (double)(clock() - began) / CLOCKS_PER_SEC;
    printf("%u of %u berths, %u ways in and out, %.2f ms each\n", open, scene->berth_count, ways,
        ms / scene->berth_count);
    CHECK(open > 10);

    // Between those berths, in both directions.
    const BoatRouteLimits limits = { .clearance = BOAT_ROUTE_VOYAGE_CLEARANCE };
    unsigned legs = 0, planned = 0;
    double worst = 0, sum = 0;
    for (unsigned n = 0; n < open; ++n)
        for (unsigned step = 3; step < open; step += 6) {
            const BoatRouteBerth *from = &ready[n], *to = &ready[(n + step) % open];
            BoatRouteVoyage v;
            began = clock();
            BoatRouteVoyageResult result
                = boat_route_voyage_leg(harbour, from, to, &limits, pieces, 2 * PATH, &v);
            ms = 1e3 * (double)(clock() - began) / CLOCKS_PER_SEC;
            sum += ms;
            worst = ms > worst ? ms : worst;
            ++legs;
            if (result != BOAT_ROUTE_VOYAGE_OK)
                continue;
            ++planned;
            BoatRoutePath sail;
            uint64_t total;
            if (!boat_route_voyage_path(pieces, &v, 8, 0, &sail))
                CHECK(v.count > BOAT_ROUTE_PATH_PIECES);
            else {
                CHECK(boat_route_path_validate(&sail, &total));
                for (uint64_t tick = 0; tick <= total; tick += 60) {
                    BoatRoutePose pose;
                    CHECK(boat_route_path_evaluate_valid(&sail, total, tick, &pose, NULL));
                    CHECK(boat_map_physical_water(
                        map, (BoatVec2) { (float)pose.x, (float)pose.z }, .5f));
                }
            }
        }
    printf("%u of %u legs, mean %.0f ms, worst %.0f ms\n", planned, legs, sum / legs, worst);
    CHECK(planned > legs / 3);
    boat_route_harbour_destroy(harbour);
    return 0;
}

// Every place of the world, from its spawn: the game's own collision map has the last word.
static int world(const char *file)
{
    static BoatWorldPack pack;
    BoatWorldPackFailure failure;
    CHECK(boat_world_pack_load(&pack, file, &failure));
    const BoatMap *map = &pack.resources.map;
    BoatRoutePoint spawn = { pack.world.spawn.x, pack.world.spawn.y };
    clock_t began = clock();
    BoatRouteChart *chart = boat_route_chart_create_map(map, spawn);
    double build_ms = 1e3 * (double)(clock() - began) / CLOCKS_PER_SEC, worst_ms = 0, total_ms = 0;
    CHECK(chart);
    const double clearance = 22;
    int routes = 0, driven = 0;
    for (size_t n = 0; n < pack.world.place_count; ++n) {
        BoatRouteQuery query = { .start = spawn,
            .goal = { pack.world.places[n].position.x, pack.world.places[n].position.y },
            .clearance = clearance,
            .start_apron = 130,
            .goal_apron = 130 };
        size_t count = 0;
        began = clock();
        if (boat_route_chart_search(chart, &query, path, PATH, &count) != BOAT_ROUTE_SEARCH_FOUND)
            continue;
        size_t kept = boat_route_chart_straighten(chart, path, count, clearance, PATH, line);
        double ms = 1e3 * (double)(clock() - began) / CLOCKS_PER_SEC;
        total_ms += ms;
        worst_ms = ms > worst_ms ? ms : worst_ms;
        ++routes;
        for (size_t i = 0; i < count; ++i)
            CHECK(
                boat_map_physical_water(map, (BoatVec2) { (float)path[i].x, (float)path[i].z }, 4));
        for (size_t i = 1; i < kept; ++i) {
            if (boat_route_chart_blocked(chart, &line[i - 1], &line[i], clearance, NULL) >= 0)
                continue; // Neighbouring points in an apron.
            int samples = (int)(span(line[i - 1], line[i]) / 6) + 1;
            for (int k = 0; k <= samples; ++k) {
                double t = (double)k / samples;
                BoatVec2 at = { (float)(line[i - 1].x + (line[i].x - line[i - 1].x) * t),
                    (float)(line[i - 1].z + (line[i].z - line[i - 1].z) * t) };
                CHECK(boat_map_physical_water(map, at, (float)clearance - 4.5f));
            }
        }
        // Rounded, and driven as a craft would: always on water.
        BoatRoutePath route;
        BoatRoundCorner corner;
        size_t parts = 0;
        BoatRouteRoundResult rounded
            = boat_route_round(line, kept, radii, RADII, pieces, 2 * PATH, &parts, &corner);
        if (rounded == BOAT_ROUTE_ROUND_CORNER) {
            printf("%s: corner %zu of %zu, %.0f degrees, room %.0f and %.0f m\n",
                pack.world.places[n].name, corner.point, kept, corner.turn * 57.29578,
                corner.room_in, corner.room_out);
            continue;
        }
        CHECK(rounded == BOAT_ROUTE_ROUND_OK);
        CHECK(boat_route_round_path(pieces, parts, 8, &route));
        uint64_t total = 0;
        CHECK(boat_route_path_validate(&route, &total));
        for (uint64_t tick = 0; tick <= total; tick += 60) {
            BoatRoutePose pose;
            CHECK(boat_route_path_evaluate_valid(&route, total, tick, &pose, NULL));
            CHECK(boat_map_physical_water(map, (BoatVec2) { (float)pose.x, (float)pose.z }, 2));
        }
        ++driven;
    }
    printf("chart %.0f ms, %d of %zu places, %d driven, route mean %.1f ms, worst %.1f ms\n",
        build_ms, routes, pack.world.place_count, driven, routes ? total_ms / routes : 0, worst_ms);
    CHECK(routes >= 5 && driven >= 5);
    if (berths(&pack.life, map, chart))
        return 1;
    boat_route_chart_destroy(chart);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 ? world(argv[1]) : synthetic() || rounding() || mooring() || voyages())
        return 1;
    puts("boat_route_search=ok");
    return 0;
}
