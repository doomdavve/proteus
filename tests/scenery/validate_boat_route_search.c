// Route search and corner rounding on a made-up bay and, given a world pack, on the map as the game
// loads it.
#include "core/boat_route_round.h"
#include "core/boat_route_search.h"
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
    boat_route_chart_destroy(chart);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 ? world(argv[1]) : synthetic() || rounding())
        return 1;
    puts("boat_route_search=ok");
    return 0;
}
