/* A1.1/A1.2: explicit map descriptions, caller-owned collision caches and the world resources
 * that bind them. Independent owners initialize, query and destroy without sharing state, the
 * river answers exactly as the process-global cache did before ownership moved, and worlds,
 * fleets and their copies only borrow their owner. */
#include "core/boat.h"
#include "core/boat_fleet.h"
#include "core/boat_map.h"
#include "core/boat_raylib_bridge.h"
#include "core/waterfront_city.h"
#include "room/boat_fleet_bots.h"
#include "support/boat_test_cases.h"
#include "support/boat_test_scenery.h"

#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

// Recorded at 413460d from boat_map_water_contact() before the A1.1 ownership change; re-recorded
// once floating-point contraction was disabled on every platform. Buildings track B3: the query
// grid spans the pack's vertex bounds, which grew by about 2 m at two corners when every building
// went through the kit (roof overhang past the crop); the compiled water is unchanged.
#define RIVER_QUERY_DIGEST UINT64_C(0xa861f6ce13d829ac)
#define RIVER_QUERY_WATER 20330

// Synthetic 10 m square of water in map east/Z, with one raised land triangle after it.
static const BoatVec3 square_vertices[]
    = { { 0, 0, 0 }, { 10, 0, 0 }, { 10, 0, 10 }, { 0, 0, 10 }, { 20, 2, 0 }, { 20, 2, 10 } };
static const Triangle3D square_triangles[] = { { { 0, 2, 1 }, { 255, 255, 255, 255 } },
    { { 0, 3, 2 }, { 255, 255, 255, 255 } }, { { 1, 2, 4 }, { 0, 228, 48, 255 } } };
static const Mesh3D square_mesh = { square_vertices, square_triangles, 3 };
static const BoatMapDescription square = { .mesh = &square_mesh, .bridge_first_triangle = 3 };
// Only raised land: no leading water, so preparation must fail.
static const Mesh3D land_mesh = { square_vertices, square_triangles + 2, 1 };
static const BoatMapDescription land = { .mesh = &land_mesh, .bridge_first_triangle = 1 };
static const Mesh3D empty_mesh = { square_vertices, square_triangles, 0 };
static const BoatMapDescription empty = { .mesh = &empty_mesh };
static const BoatMapDescription missing_mesh = { .mesh = NULL };

static void mix(uint64_t *hash, const void *data, size_t size)
{
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        *hash ^= bytes[i];
        *hash *= UINT64_C(1099511628211);
    }
}

// Clearance/normal answers over the crop's bounds plus a 40 m margin, in simulation X/Z.
static uint64_t river_digest(const BoatMap *map, int *water)
{
    const Mesh3D *mesh = test_scenery(&waterfront_city_river_map)->mesh;
    float lo_x = 1e9f, hi_x = -1e9f, lo_z = 1e9f, hi_z = -1e9f;
    for (size_t i = 0; i < mesh->triangle_count; ++i)
        for (int j = 0; j < 3; ++j) {
            BoatVec3 v = mesh->vertices[mesh->triangles[i].vertices[j]];
            lo_x = fminf(lo_x, -v.x);
            hi_x = fmaxf(hi_x, -v.x);
            lo_z = fminf(lo_z, v.z);
            hi_z = fmaxf(hi_z, v.z);
        }
    const float clearances[] = { 0, .5f, 3, 12 };
    uint64_t hash = UINT64_C(1469598103934665603);
    *water = 0;
    for (int iz = 0; iz <= 160; ++iz)
        for (int ix = 0; ix <= 160; ++ix)
            for (int c = 0; c < 4; ++c) {
                BoatVec2 p = { lo_x - 40 + (hi_x - lo_x + 80) * (float)ix / 160.0f,
                    lo_z - 40 + (hi_z - lo_z + 80) * (float)iz / 160.0f };
                BoatVec2 normal = { 7, 7 };
                bool inside = boat_map_water_contact(map, p, clearances[c], &normal);
                mix(&hash, &inside, sizeof(inside));
                mix(&hash, &normal, sizeof(normal));
                *water += inside;
            }
    return hash;
}

static bool zeroed(const BoatMap *map)
{
    return !map->description && !map->shore && !map->shore_count && !map->water_count
        && !map->grid.water_start && !map->grid.shore_start && !map->grid.water && !map->grid.shore
        && !map->grid.columns;
}

static int definitions(void)
{
    const BoatWorldDefinition *basin = boat_location(BOAT_LOCATION_BASIN);
    const BoatWorldDefinition *river = test_location(TEST_RIVER);
    CHECK(!basin->mapped && !basin->map);
    CHECK(river->mapped && river->map == &waterfront_city_river_map);
    // The compiled map is the water alone; its scenery pack holds the same water, then the land
    // and the bridge.
    const Mesh3D *water = river->map->mesh;
    CHECK(boat_map_leading_water(water) == water->triangle_count);
    CHECK(river->map->bridge_first_triangle == water->triangle_count);
    const BoatMapDescription *scenery = test_scenery(river->map);
    CHECK(scenery && boat_map_leading_water(scenery->mesh) == water->triangle_count);
    size_t bridge = scenery->bridge_first_triangle;
    CHECK(bridge > water->triangle_count && bridge < scenery->mesh->triangle_count);
    CHECK(!boat_map_is_bridge_triangle(scenery, bridge - 1));
    CHECK(boat_map_is_bridge_triangle(scenery, bridge));
    return 0;
}

static int failures(void)
{
    BoatMap map = { 0 };
    BoatVec2 normal = { 7, 7 };
    boat_map_destroy(&map);
    boat_map_destroy(&map);
    CHECK(zeroed(&map) && !boat_map_ready(&map) && !boat_map_ready(NULL));
    CHECK(!boat_map_water(&map, (BoatVec2) { -5, 5 }, 0));
    CHECK(!boat_map_water_contact(NULL, (BoatVec2) { -5, 5 }, 0, &normal));
    CHECK(normal.x == 7 && normal.y == 7);
    const BoatMapDescription *invalid[] = { NULL, &missing_mesh, &empty, &land };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        // A stale prior value must not survive a failed preparation.
        map = (BoatMap) { &square, NULL, 9, 9, { 0 } };
        CHECK(!boat_map_init(&map, invalid[i]));
        CHECK(zeroed(&map));
        CHECK(!boat_map_water_contact(&map, (BoatVec2) { -5, 5 }, 0, &normal));
        boat_map_destroy(&map);
    }
    return 0;
}

static int synthetic(const BoatMap *map)
{
    CHECK(boat_map_ready(map) && map->description == &square);
    CHECK(map->water_count == 2 && map->shore_count == 4);
    // Simulation X is the reflected map east coordinate.
    CHECK(boat_map_water(map, (BoatVec2) { -5, 5 }, 0));
    CHECK(boat_map_water(map, (BoatVec2) { -5, 5 }, 4.9f));
    CHECK(!boat_map_water(map, (BoatVec2) { -5, 5 }, 5.1f));
    CHECK(!boat_map_water(map, (BoatVec2) { 5, 5 }, 0));
    CHECK(!boat_map_water(map, (BoatVec2) { -15, 5 }, 0)); // Raised land is not water.
    BoatVec2 normal = { 0 };
    CHECK(!boat_map_water_contact(map, (BoatVec2) { -5, 1 }, 2, &normal));
    CHECK(normal.x == 0 && normal.y == 1);
    CHECK(!boat_map_water_contact(map, (BoatVec2) { -1, 5 }, 2, &normal));
    CHECK(normal.x == -1 && normal.y == 0);
    return 0;
}

static int owners(void)
{
    const BoatWorldDefinition *river = test_location(TEST_RIVER);
    BoatMap a, b, s;
    CHECK(boat_map_init(&a, river->map));
    CHECK(boat_map_init(&s, &square));
    CHECK(boat_map_init(&b, river->map));
    CHECK(a.shore != b.shore && a.water_count == b.water_count && a.shore_count == b.shore_count);
    CHECK(memcmp(a.shore, b.shore, a.shore_count * sizeof(*a.shore)) == 0);
    CHECK(a.water_count != s.water_count);
    // Each owner answers from its own description.
    CHECK(boat_map_water(&a, river->spawn, 2) && !boat_map_water(&s, river->spawn, 0));
    if (synthetic(&s))
        return 1;

    boat_map_destroy(&a);
    CHECK(zeroed(&a) && !boat_map_water(&a, river->spawn, 2));
    int water = 0;
    CHECK(river_digest(&b, &water) == RIVER_QUERY_DIGEST && water == RIVER_QUERY_WATER);
    if (synthetic(&s))
        return 1;

    CHECK(boat_map_init(&a, river->map));
    CHECK(a.shore_count == b.shore_count);
    CHECK(memcmp(a.shore, b.shore, a.shore_count * sizeof(*a.shore)) == 0);
    boat_map_destroy(&s);
    boat_map_destroy(&b);
    CHECK(river_digest(&a, &water) == RIVER_QUERY_DIGEST && water == RIVER_QUERY_WATER);
    CHECK(boat_map_init(&s, &square));
    if (synthetic(&s))
        return 1;
    boat_map_destroy(&a);
    boat_map_destroy(&s);
    return 0;
}

static bool zeroed_resources(const BoatWorldResources *r)
{
    return !r->definition && zeroed(&r->map);
}

static int resources(void)
{
    const BoatWorldDefinition *basin = boat_location(BOAT_LOCATION_BASIN);
    const BoatWorldDefinition *river = test_location(TEST_RIVER);
    BoatWorldResources r = { 0 };
    boat_world_resources_destroy(&r);
    CHECK(zeroed_resources(&r) && !boat_world_resources_ready(&r));
    CHECK(!boat_world_resources_ready(NULL));
    // The basin is a valid empty-map resource.
    CHECK(boat_world_resources_init(&r, basin) && boat_world_resources_ready(&r));
    CHECK(r.definition == basin && zeroed(&r.map));
    boat_world_resources_destroy(&r);
    boat_world_resources_destroy(&r);
    CHECK(zeroed_resources(&r));
    // A mapped flag that disagrees with the description, or a map that cannot be prepared,
    // fails at initialization and leaves no stale fields.
    BoatWorldDefinition unmapped_river = *river, mapped_basin = *basin, land_river = *river;
    unmapped_river.mapped = false;
    mapped_basin.mapped = true;
    land_river.map = &land;
    const BoatWorldDefinition *invalid[] = { NULL, &unmapped_river, &mapped_basin, &land_river };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        r = (BoatWorldResources) { river, { &square, NULL, 9, 9, { 0 } }, 0 };
        CHECK(!boat_world_resources_init(&r, invalid[i]));
        CHECK(zeroed_resources(&r) && !boat_world_resources_ready(&r));
        boat_world_resources_destroy(&r);
    }
    // A mapped owner is ready only with its own description prepared.
    CHECK(boat_world_resources_init(&r, river) && boat_world_resources_ready(&r));
    CHECK(r.map.description == river->map);
    int water = 0;
    uint64_t digest = river_digest(&r.map, &water);
    printf("river_query_digest=%016" PRIx64 " water=%d\n", digest, water);
    CHECK(digest == RIVER_QUERY_DIGEST && water == RIVER_QUERY_WATER);
    BoatWorldResources stale = r;
    stale.map.description = &square;
    CHECK(!boat_world_resources_ready(&stale));
    boat_world_resources_destroy(&r);
    CHECK(zeroed_resources(&r));
    return 0;
}

typedef struct {
    BoatWorld world;
    Boat boat;
} Run;

// Full throttle at POSITION, heading east (simulation +X), weaving gently.
static void run_start(Run *run, const BoatWorldResources *resources, BoatVec2 position)
{
    *run = (Run) { 0 };
    boat_world_init(&run->world, resources, (BoatWater) { 0 });
    boat_reset_location(&run->boat, resources->definition);
    run->boat.position = position;
    run->boat.heading = PI / 2;
}

static void run_step(Run *run, uint64_t tick)
{
    double now = boat_tick_seconds(tick + 1);
    boat_step(&run->boat, &run->world, now,
        (BoatInput) { .steering_rate = tick % 240 < 120 ? .3f : -.3f, .throttle_rate = 1 });
}

static uint64_t boat_digest(const Boat *boat)
{
    uint64_t hash = UINT64_C(1469598103934665603);
    mix(&hash, boat, sizeof(*boat));
    return hash;
}

// Two river owners and a synthetic one step interleaved: each world answers from its own
// borrowed map, and the river runs match a run made alone, bit for bit.
static int worlds(void)
{
    enum { TICKS = 3600 };
    const BoatWorldDefinition *river = test_location(TEST_RIVER);
    BoatWorldDefinition pond_definition = *river;
    pond_definition.map = &square;
    pond_definition.spawn = (BoatVec2) { -5, 5 };
    BoatWorldResources first, second, pond;
    CHECK(boat_world_resources_init(&first, river));
    CHECK(boat_world_resources_init(&second, river));
    CHECK(boat_world_resources_init(&pond, &pond_definition));
    CHECK(first.map.shore != second.map.shore);

    // Start 25 m short of the east bank from the spawn.
    BoatVec2 start = river->spawn;
    while (boat_map_water(&first.map, (BoatVec2) { start.x + 25, start.y }, 0))
        start.x += 1;
    Run alone;
    run_start(&alone, &first, start);
    bool touched_bank = false;
    for (uint64_t t = 0; t < TICKS; ++t) {
        Boat projected = alone.boat;
        projected.position
            = boat_vec2_add(projected.position, boat_vec2_scale(projected.velocity, BOAT_STEP));
        touched_bank |= !boat_hull_clear(&projected, &alone.world, boat_tick_seconds(t + 1));
        run_step(&alone, t);
        CHECK(boat_hull_clear(&alone.boat, &alone.world, boat_tick_seconds(t + 1)));
    }
    // The map shapes the trace even when a rebound carries the boat along another bank.
    CHECK(touched_bank);

    Run a, b, shared, small;
    run_start(&a, &first, start);
    run_start(&b, &second, start);
    run_start(&shared, &first, start);
    run_start(&small, &pond, pond_definition.spawn);
    CHECK(a.world.resources == &first && b.world.resources == &second);
    Run copy = { 0 };
    for (uint64_t t = 0; t < TICKS; ++t) {
        run_step(&small, t);
        run_step(&b, t);
        run_step(&a, t);
        run_step(&shared, t);
        if (t == TICKS / 2)
            copy = a; // A value copy borrows the same owner.
        if (t > TICKS / 2)
            run_step(&copy, t);
    }
    CHECK(copy.world.resources == &first);
    uint64_t expected = boat_digest(&alone.boat);
    CHECK(boat_digest(&a.boat) == expected && boat_digest(&b.boat) == expected);
    CHECK(boat_digest(&shared.boat) == expected && boat_digest(&copy.boat) == expected);
    // The pond's own 10 m shore holds its hull.
    CHECK(fabsf(small.boat.position.x) < 20 && fabsf(small.boat.position.y) < 20);
    printf("interleaved_worlds=ok river_end=%.3f,%.3f pond_end=%.3f,%.3f\n", alone.boat.position.x,
        alone.boat.position.y, small.boat.position.x, small.boat.position.y);

    // Fleets: a checkpoint restored into a fleet on another owner continues identically, and
    // neither the copy nor the restore touches either owner.
    static BoatFleet fleet, other, copied;
    static BoatFleetState checkpoint;
    CHECK(boat_fleet_init(&fleet, &first, (BoatWater) { 0 }, BOAT_OBJECT_LIFE_TICKS, 1.8f));
    CHECK(boat_fleet_init(&other, &second, (BoatWater) { 0 }, BOAT_OBJECT_LIFE_TICKS, 1.8f));
    CHECK(!boat_fleet_init(&copied, NULL, (BoatWater) { 0 }, BOAT_OBJECT_LIFE_TICKS, 1.8f));
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        CHECK(boat_fleet_request_spawn(&fleet, i));
    BoatFleetBots bots = { 0 }, other_bots, copied_bots;
    BoatInput inputs[BOAT_FLEET_SLOTS];
    for (int t = 0; t < 1200; ++t) {
        boat_fleet_bots_drive(&bots, &fleet, inputs);
        CHECK(boat_fleet_step(&fleet, inputs));
    }
    boat_fleet_save(&fleet, &checkpoint);
    boat_fleet_restore(&other, &checkpoint);
    copied = fleet;
    other_bots = copied_bots = bots;
    for (int t = 0; t < 1200; ++t) {
        boat_fleet_bots_drive(&bots, &fleet, inputs);
        CHECK(boat_fleet_step(&fleet, inputs));
        boat_fleet_bots_drive(&other_bots, &other, inputs);
        CHECK(boat_fleet_step(&other, inputs));
        boat_fleet_bots_drive(&copied_bots, &copied, inputs);
        CHECK(boat_fleet_step(&copied, inputs));
    }
    CHECK(other.world.resources == &second && copied.world.resources == &first);
    uint64_t fleet_hash = boat_fleet_hash(&fleet.state);
    CHECK(boat_fleet_hash(&other.state) == fleet_hash);
    CHECK(boat_fleet_hash(&copied.state) == fleet_hash);
    CHECK(boat_world_resources_ready(&first) && boat_world_resources_ready(&second));

    // Releasing the first owner (with the fleets borrowing it) leaves a fleet on the second
    // continuing exactly like one restored onto a fresh owner.
    BoatWorldResources third;
    CHECK(boat_world_resources_init(&third, river));
    static BoatFleet fresh;
    CHECK(boat_fleet_init(&fresh, &third, (BoatWater) { 0 }, BOAT_OBJECT_LIFE_TICKS, 1.8f));
    boat_fleet_save(&other, &checkpoint);
    boat_fleet_restore(&fresh, &checkpoint);
    BoatFleetBots fresh_bots = other_bots;
    boat_world_resources_destroy(&first);
    for (int t = 0; t < 1200; ++t) {
        boat_fleet_bots_drive(&other_bots, &other, inputs);
        CHECK(boat_fleet_step(&other, inputs));
        boat_fleet_bots_drive(&fresh_bots, &fresh, inputs);
        CHECK(boat_fleet_step(&fresh, inputs));
    }
    CHECK(boat_fleet_hash(&other.state) == boat_fleet_hash(&fresh.state));
    CHECK(boat_fleet_hash(&other.state) != fleet_hash);
    puts("fleet_owner_release=ok");

    boat_world_resources_destroy(&pond);
    boat_world_resources_destroy(&second);
    boat_world_resources_destroy(&third);
    return 0;
}

static const TestCase cases[] = {
    TEST_CASE(definitions),
    TEST_CASE(failures),
    SLOW_CASE(owners),
    SLOW_CASE(resources),
    SLOW_CASE(worlds),
};

int main(int argc, char **argv)
{
    int status = test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
    if (status == 0 && argc == 1)
        puts("boat_map=ok");
    return status;
}
