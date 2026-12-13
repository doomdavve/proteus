/* A3.1: the baked first outer-river slice, and since A3.5f the river upstream past Hisingsbron.
 * Every waypoint and sampled leg of the A0.3 slice route (dock to the Långedrag old harbour) and of
 * the upstream route (UPSTREAM_ROUTE in tools/prepare_outer_map.py, dock to the river's exit past
 * Hisingsbron) must be water with the survey's 8 m envelope, the indexed queries must equal the
 * exhaustive scan, and points outside the region or over land must not be water. The route is
 * copied from docs/adventure/survey.py (SLICE_ROUTE) in map east/north metres, which the queries
 * take as simulation X = -east, Z = north. */
#include "core/boat_map.h"
#include "core/boat_world.h"
#include "core/waterfront_outer.h"
#include "support/boat_test_scenery.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

#define ENVELOPE 8.0f
#define WATER_TRIANGLES 3731 // The manifest's water_triangles.
#define BRIDGE_TRIANGLES 4388 // The manifest's river_overlay.bridge_triangles.
#define DRESSING_TRIANGLES 67234 // The manifest's dressing.triangles (cranes, masts, marks, trees).
#define LANDMARK_TRIANGLES 2773 // A3.5j: baked landmarks, excluding the runtime lift span.
#define CANAL_BRIDGE_TRIANGLES 7324 // GH2: the manifest's dressing.canal_bridges.triangles.
static const BoatVec2 route[] = { { 12, 60 }, { 24, -70 }, { 15, -180 }, { -250, -500 },
    { -650, -850 }, { -1100, -960 }, { -3300, -1550 }, { -3850, -2400 }, { -3850, -3150 },
    { -3700, -3310 }, { -3620, -3380 } };
#define ROUTE_POINTS ((int)(sizeof(route) / sizeof(route[0])))
static const BoatVec2 upstream[] = { { 12, 60 }, { 24, -70 }, { 15, -180 }, { 400, 40 },
    { 900, 380 }, { 1500, 560 }, { 2000, 750 }, { 2500, 1000 }, { 2800, 1250 }, { 3200, 1650 },
    { 3450, 1950 }, { 3700, 2100 }, { 3950, 2230 } };
#define UPSTREAM_POINTS ((int)(sizeof(upstream) / sizeof(upstream[0])))

static BoatVec2 sim(BoatVec2 east_north) { return (BoatVec2) { -east_north.x, east_north.y }; }

static float unit(void) { return (float)rand() / (float)RAND_MAX; }

// Every waypoint and a sample every 10 m along each leg is water with the envelope.
static bool route_water(const BoatMap *map, const BoatVec2 *points, int count, size_t *legs)
{
    for (int i = 0; i < count; ++i) {
        if (!boat_map_water(map, sim(points[i]), ENVELOPE))
            return false;
        if (i == 0)
            continue;
        BoatVec2 a = points[i - 1], b = points[i];
        int steps = (int)ceilf(hypotf(b.x - a.x, b.y - a.y) / 10.0f);
        for (int s = 1; s < steps; ++s, ++*legs) {
            float t = (float)s / (float)steps;
            BoatVec2 p = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
            if (!boat_map_water(map, sim(p), ENVELOPE))
                return false;
        }
    }
    return true;
}

int main(void)
{
    BoatMap map;
    CHECK(boat_map_init(&map, &waterfront_outer_map));
    CHECK(boat_map_leading_water(waterfront_outer_map.mesh) == WATER_TRIANGLES);
    CHECK(map.water_count == WATER_TRIANGLES);
    // A3.5i: the compiled map is that water alone. The scenery pack holds the same water, then
    // the rest of the bake.
    CHECK(waterfront_outer_map.mesh->triangle_count == WATER_TRIANGLES);
    CHECK(waterfront_outer_map.bridge_first_triangle == WATER_TRIANGLES);
    const BoatMapDescription *scenery = test_scenery(&waterfront_outer_map);
    CHECK(scenery && boat_map_leading_water(scenery->mesh) == WATER_TRIANGLES);
    // A3.3: the river's bridge triangles start the authored range, which the A3.5a dressing
    // (cranes, masts, marks and trees beyond the crop) and A3.5g's landmarks complete. Since
    // A3.5f the dressing's buildings come before it, with the river's, so the renderers give
    // them windows. GH2's canal bridges close it.
    CHECK(scenery->bridge_first_triangle < scenery->mesh->triangle_count);
    CHECK(scenery->mesh->triangle_count - scenery->bridge_first_triangle
        == BRIDGE_TRIANGLES + DRESSING_TRIANGLES + LANDMARK_TRIANGLES + CANAL_BRIDGE_TRIANGLES);
    CHECK(!boat_map_is_bridge_triangle(scenery, scenery->bridge_first_triangle - 1));
    CHECK(boat_map_is_bridge_triangle(scenery, scenery->bridge_first_triangle));

    // A3.2: the `outer` location binds this map; its spawn and fleet start share the river's
    // frame and lie in navigable water, and a world prepared from it answers collision queries.
    const BoatWorldDefinition *outer = boat_location_find("outer");
    CHECK(outer && outer == boat_location(BOAT_LOCATION_OUTER));
    CHECK(outer->mapped && outer->map == &waterfront_outer_map);
    CHECK(boat_map_water(&map, outer->spawn, 2.5f));
    CHECK(boat_map_water(&map, outer->fleet_spawn, 2.5f));
    BoatWorldResources world;
    CHECK(boat_world_resources_init(&world, outer));
    CHECK(boat_world_resources_ready(&world));
    CHECK(boat_map_water(&world.map, outer->spawn, 2.5f));
    boat_world_resources_destroy(&world);

    // The land is Höjdmodell 2022 terrain everywhere, the river crop included: real relief
    // above the water, never below the 1 m floor on its top surface, with hills that rise tens
    // of metres. The river's bridge (A3.3) reaches its 107.6 m tower tops, the container
    // cranes (A3.5a) their raised booms at the mapped 118 m above the quay, and Karlatornet
    // (A3.5g) 246 m above its ground, with its mast. Water stays at 0.
    const Mesh3D *mesh = scenery->mesh;
    float highest = 0, lowest_top = INFINITY;
    for (size_t i = WATER_TRIANGLES; i < mesh->triangle_count; ++i) {
        const Triangle3D *t = &mesh->triangles[i];
        float y[3] = { mesh->vertices[t->vertices[0]].y, mesh->vertices[t->vertices[1]].y,
            mesh->vertices[t->vertices[2]].y };
        float flo = fminf(y[0], fminf(y[1], y[2])), fhi = fmaxf(y[0], fmaxf(y[1], y[2]));
        highest = fmaxf(highest, fhi);
        if (flo >= .99f) // Land top: every corner at or above the floor.
            lowest_top = fminf(lowest_top, flo);
    }
    CHECK(highest > 250.0f && highest < 260.0f);
    CHECK(lowest_top >= .99f);
    CHECK(mesh->triangle_count > 200000);

    // The river kit stands on the baked ground: real land heights on the dock's shore and both
    // streets, and the river's 3.5 m outside the river crop. Only the outer map has a kit ground.
    CHECK(waterfront_kit_ground(outer->map) == waterfront_outer_ground);
    CHECK(!waterfront_kit_ground(test_location(TEST_RIVER)->map));
    CHECK(!waterfront_kit_ground(NULL));
    static const BoatVec2 kit[] = { { -34.1f, 182 }, { -73.9f, 53.6f }, { 92.7f, 167.2f } };
    for (int i = 0; i < 3; ++i) {
        float ground = waterfront_outer_ground(kit[i].x, kit[i].y);
        CHECK(ground >= 1.0f && ground < 10.0f && ground != 3.5f);
    }
    CHECK(waterfront_outer_ground(-2000, 60) == 3.5f);
    CHECK(waterfront_outer_ground(0, 2000) == 3.5f);
    CHECK(waterfront_outer_ground(-1400, -1500) != 3.5f); // The crop's far corner is covered.

    size_t legs = 0;
    CHECK(route_water(&map, route, ROUTE_POINTS, &legs));
    CHECK(route_water(&map, upstream, UPSTREAM_POINTS, &legs));

    // A3.5g: Hisingsbron's lift towers stand in the river beside the lift span, which stays
    // open water. Its axis runs from the manifest's axis_north to axis_south; the span covers
    // stations 177.6 to 267.6 m and the towers stand 23 m either side of the axis at its ends.
    {
        const BoatVec2 north = { 3381.92f, 2144.23f }, south = { 3626.84f, 1780.81f };
        float length = hypotf(south.x - north.x, south.y - north.y);
        BoatVec2 u = { (south.x - north.x) / length, (south.y - north.y) / length };
        BoatVec2 v = { -u.y, u.x };
        for (int end = 0; end < 2; ++end) {
            float s = end ? 267.6f : 177.6f;
            for (int side = -1; side <= 1; side += 2) {
                BoatVec2 tower = { north.x + u.x * s + v.x * 23.0f * (float)side,
                    north.y + u.y * s + v.y * 23.0f * (float)side };
                CHECK(!boat_map_water(&map, sim(tower), 0));
            }
        }
        BoatVec2 channel = { north.x + u.x * 222.6f, north.y + u.y * 222.6f };
        CHECK(boat_map_water(&map, sim(channel), ENVELOPE));
    }

    // Indexed queries equal the exhaustive scan over the region and its surroundings.
    static const float clearances[3] = { 0, 3, 12 };
    srand(3);
    size_t wet = 0, dry = 0;
    for (int i = 0; i < 20000; ++i) {
        BoatVec2 p = { -6500.0f + 11000.0f * unit(), -4500.0f + 7300.0f * unit() };
        float clearance = clearances[i % 3];
        BoatVec2 na = { 0, 0 }, nb = { 0, 0 };
        bool a = boat_map_water_contact(&map, p, clearance, &na);
        bool b = boat_map_water_contact_reference(&map, p, clearance, &nb);
        CHECK(a == b);
        CHECK(a || (na.x == nb.x && na.y == nb.y));
        a ? ++wet : ++dry;
    }
    CHECK(wet > 100 && dry > 1000);

    // Beyond the region's south-west and north-east corners there is no water, nor beyond the
    // upstream edge where the river leaves it; the quay north of the dock is land.
    CHECK(!boat_map_water(&map, sim((BoatVec2) { -9000, -6000 }), 0));
    CHECK(!boat_map_water(&map, sim((BoatVec2) { 3000, 3000 }), 0));
    CHECK(!boat_map_water(&map, sim((BoatVec2) { 4300, 2350 }), 0));
    CHECK(!boat_map_water(&map, sim((BoatVec2) { 12, 60 + 400 }), 0));

    // GH2: the canal bridges' undersides over renderer X/Z. Open sky over the river spawn, Stora
    // Bommens Bro (the Grodan tour's BOMMEN stop) at its 1.75 m, and no bridges in the basin.
    CHECK(waterfront_overhead(&waterfront_outer_map) == waterfront_outer_overhead);
    CHECK(!waterfront_overhead(boat_location(BOAT_LOCATION_BASIN)->map));
    CHECK(isinf(waterfront_outer_overhead(-outer->spawn.x, outer->spawn.y)));
    CHECK(fabsf(waterfront_outer_overhead(2976.1f, 1006.0f) - 1.75f) < .01f);

    printf("boat_outer_map=ok water=%zu edges=%zu leg_samples=%zu wet=%zu dry=%zu bytes=%zu\n",
        map.water_count, map.shore_count, legs, wet, dry, boat_map_bytes(&map));
    boat_map_destroy(&map);
    return 0;
}
