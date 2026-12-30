/* Procedural-world P2: the generated route graph agrees with the actual C collision map,
 * a new map has no invisible river actors, and its scenery/chart stay independently owned. */
#include "core/boat.h"
#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/boat_steering.h"
#include "core/boat_throttle.h"
#include "core/boat_world.h"
#include "core/waterfront_city.h"
#include "core/waterfront_flock.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_outer.h"
#include "platform/boat_image.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_minimap.h"
#include "render/boat_view.h"
#include "render/boat_water_mesh.h"
#include "scenery/boat_scenery.h"
#include "scenery/building_windows.h"
#include "support/boat_test_image.h"

#define Vector2 BoatVec2
#include "../../assets/geometry/archipelago/routes.h"
#undef Vector2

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

static int geometry(void)
{
    const BoatWorldDefinition *location = boat_location_find("archipelago");
    CHECK(location && location->id == BOAT_LOCATION_ARCHIPELAGO);
    CHECK(location == boat_location(BOAT_LOCATION_ARCHIPELAGO));
    CHECK(location->mapped && location->map == &boat_archipelago_map && !location->upstream);
    CHECK(!strcmp(location->title, "SKERRY REACH"));
    CHECK(!waterfront_map_has_river_kit(location->map));
    CHECK(waterfront_map_has_river_kit(&waterfront_outer_map));
    CHECK(waterfront_map_has_river_kit(&waterfront_city_river_map));
    CHECK(!waterfront_kit_ground(location->map) && !waterfront_overhead(location->map));
    CHECK(location->spawn.x == 0 && location->spawn.y == 0);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, location));
    CHECK(boat_world_resources_ready(&resources));
    CHECK(resources.map.water_count > 100 && resources.map.water_count < 100000);
    CHECK(resources.map.water_count == location->map->mesh->triangle_count);
    CHECK(resources.map.shore_count > 20);
    CHECK(boat_map_bytes(&resources.map) < 32 * 1024 * 1024);
    for (int z = 0; z >= -60; --z)
        CHECK(boat_map_water(&resources.map, (BoatVec2) { 0, z }, 3));
    CHECK(!boat_map_water(&resources.map, (BoatVec2) { 10000, 10000 }, 0));
    const BoatArchipelagoPlace *places = boat_archipelago_world.places;
    const size_t place_count = boat_archipelago_world.place_count;
    CHECK(places && place_count >= 4 && place_count <= 64);
    CHECK(!strcmp(places[0].name, "HOME HARBOUR"));
    for (size_t i = 0; i < place_count; ++i) {
        CHECK(places[i].name && *places[i].name);
        CHECK(isfinite(places[i].position.x) && isfinite(places[i].position.y));
        CHECK(isfinite(places[i].radius) && places[i].radius > 0);
        CHECK(boat_map_water(&resources.map, places[i].position, 3));
        CHECK(boat_map_water_contact(&resources.map, places[i].position, 3, NULL)
            == boat_map_water_contact_reference(&resources.map, places[i].position, 3, NULL));
    }
    const size_t route_count
        = sizeof(archipelago_route_offsets) / sizeof(archipelago_route_offsets[0]) - 1;
    CHECK(route_count >= 3);
    size_t checked = 0;
    for (size_t r = 0; r < route_count; ++r) {
        CHECK(archipelago_route_offsets[r + 1] > archipelago_route_offsets[r] + 1);
        for (unsigned i = archipelago_route_offsets[r] + 1; i < archipelago_route_offsets[r + 1];
            ++i) {
            BoatVec2 a = archipelago_route_points[i - 1], b = archipelago_route_points[i];
            int steps = (int)ceilf(boat_vec2_dist(a, b) / 4);
            CHECK(steps > 0);
            for (int k = 0; k <= steps; ++k) {
                BoatVec2 p = boat_vec2_lerp(a, b, (float)k / steps);
                if (!boat_map_water(&resources.map, p, 3)) {
                    fprintf(stderr, "route=%zu segment=%u sample=%d at=%g,%g\n", r, i, k, p.x, p.y);
                    CHECK(false);
                }
                ++checked;
            }
        }
    }
    printf("archipelago_geometry=ok places=%zu routes=%zu samples=%zu triangles=%zu bytes=%zu\n",
        place_count, route_count, checked, resources.map.water_count,
        boat_map_bytes(&resources.map));
    boat_world_resources_destroy(&resources);
    return 0;
}

// Follow both sides of the loop with ordinary helm/throttle inputs and the real integrator.
// This is a navigation smoke check, not an artistic or human handling acceptance test.
static int drive(void)
{
    const unsigned edges[] = { 0, 1, 2, 4, 7, 9, 6, 5, 3, 0 };
    const bool reverse[] = { false, false, false, false, false, true, true, true, true, true };
    BoatVec2 path[64];
    size_t count = 0;
    for (size_t e = 0; e < sizeof(edges) / sizeof(edges[0]); ++e) {
        unsigned start = archipelago_route_offsets[edges[e]];
        unsigned end = archipelago_route_offsets[edges[e] + 1];
        for (unsigned j = 0; j < end - start; ++j) {
            BoatVec2 p = archipelago_route_points[reverse[e] ? end - j - 1 : start + j];
            if (count && boat_vec2_dist(path[count - 1], p) < .01f)
                continue;
            CHECK(count < sizeof(path) / sizeof(path[0]));
            path[count++] = p;
        }
    }
    CHECK(count >= 20);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location(BOAT_LOCATION_ARCHIPELAGO)));
    BoatWorld world;
    boat_world_init(&world, &resources, boat_water_gentle());
    Boat boat;
    boat_reset_location(&boat, resources.definition);
    size_t next = 1;
    float travelled = 0, maximum_error = 0;
    uint64_t tick;
    for (tick = 1; tick <= 240000 && next < count; ++tick) {
        BoatVec2 delta = boat_vec2_sub(path[next], boat.position);
        float distance = boat_vec2_len(delta);
        if (distance < 18) {
            ++next;
            if (next == count)
                break;
            delta = boat_vec2_sub(path[next], boat.position);
            distance = boat_vec2_len(delta);
        }
        float desired = atan2f(delta.x, -delta.y);
        float error = remainderf(desired - boat.heading, 2 * BOAT_PI);
        float wheel = boat_clamp(error * 1.2f - boat.yaw_velocity * 1.4f, -.7f, .7f);
        float speed = boat_vec2_len(boat.velocity);
        float target_speed = fabsf(error) > .35f ? 5 : distance < 70 ? 6 : 10;
        float throttle = boat_clamp(.2f + (target_speed - speed) * .08f, .03f, .6f);
        BoatVec2 before = boat.position;
        boat_step_handling(&boat, &world, boat_tick_seconds(tick),
            (BoatInput) { .steering_rate = boat_steering_rate(boat.wheel, wheel),
                .throttle_rate = boat_throttle_rate(boat.throttle, throttle) },
            &boat_handling_explorer);
        CHECK(isfinite(boat.position.x) && isfinite(boat.position.y));
        CHECK(boat_map_water(&resources.map, boat.position, 3));
        CHECK(boat.motion_state != BOAT_CAPSIZED);
        BoatVec2 leg = boat_vec2_sub(path[next], path[next - 1]);
        float along = boat_clamp(boat_vec2_dot(boat_vec2_sub(boat.position, path[next - 1]), leg)
                / boat_vec2_len_sqr(leg),
            0, 1);
        float departure = boat_vec2_dist(
            boat.position, boat_vec2_add(path[next - 1], boat_vec2_scale(leg, along)));
        maximum_error = fmaxf(maximum_error, departure);
        if (departure >= 40) {
            fprintf(stderr, "drive departure=%g next=%zu tick=%llu position=%g,%g\n", departure,
                next, (unsigned long long)tick, boat.position.x, boat.position.y);
            CHECK(false);
        }
        travelled += boat_vec2_dist(before, boat.position);
    }
    if (next != count)
        fprintf(stderr, "drive timed out next=%zu/%zu position=%g,%g speed=%g\n", next, count,
            boat.position.x, boat.position.y, boat_vec2_len(boat.velocity));
    CHECK(next == count);
    CHECK(boat_vec2_dist(boat.position, resources.definition->spawn) < 18);
    CHECK(travelled > 6000);
    printf("archipelago_drive=ok points=%zu metres=%.1f simulated_seconds=%.2f "
           "maximum_departure=%.2f\n",
        count, travelled, boat_tick_seconds(tick), maximum_error);
    boat_world_resources_destroy(&resources);
    return 0;
}

static int isolation(void)
{
    // A plain water map crossing the old ferry position must not inherit that ferry's contacts.
    static const BoatVec3 vertices[]
        = { { -800, 0, -800 }, { 800, 0, -800 }, { 800, 0, 800 }, { -800, 0, 800 } };
    static const Triangle3D triangles[]
        = { { { 0, 2, 1 }, { 45, 79, 104, 255 } }, { { 0, 3, 2 }, { 45, 79, 104, 255 } } };
    static const Mesh3D mesh = { vertices, triangles, 2 };
    static const BoatMapDescription description = { .mesh = &mesh, .bridge_first_triangle = 2 };
    BoatWorldDefinition location = *boat_location(BOAT_LOCATION_ARCHIPELAGO);
    location.map = &description;
    location.spawn = (BoatVec2) { -237, -376 };
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &location));
    BoatWorld world;
    boat_world_init(&world, &resources, (BoatWater) { 0 });
    CHECK(waterfront_harbor_contact_height_scene(
        NULL, location.spawn, .1f, -1, 2, world.water, 0, NULL));
    Boat boat;
    boat_reset_location(&boat, &location);
    boat.velocity = (BoatVec2) { 0, -8 };
    boat.throttle = .5f;
    for (int tick = 1; tick <= 120; ++tick)
        boat_step(&boat, &world, tick * BOAT_STEP, (BoatInput) { 0 });
    CHECK(boat.position.y < location.spawn.y - 5);
    BoatSceneDefinition scene = { .version = BOAT_SCENE_VERSION };
    CHECK(boat_scene_clear(&boat, &world, &scene, 0, .1f));
    scene.berths_present = true;
    scene.berth_count = 1;
    CHECK(!boat_scene_clear(&boat, &world, &scene, 0, .1f));
    BoatPresentation presentation = { 0 };
    BoatViewState view = { .boat = boat };
    WaterfrontSceneFrame frame;
    boat_scene_frame(&view, &presentation, &world, BOAT_CAMERA_DEFAULT, &frame);
    CHECK(frame.map_only && !frame.boating_basin && frame.player_active);
    CHECK(!frame.harbor.berth_count && !frame.harbor.line_count && !frame.harbor.module_count);
    CHECK(!frame.traffic.vessel_count && !frame.traffic.wake_count && !frame.traffic.lift);
    CHECK(!frame.gull_count && !frame.lamp_count);
    CHECK(frame.bridge.scale.x == 0 && frame.harbor.ferry.scale.x == 0);
    CHECK(world.water.upstream == false);
    boat_world_resources_destroy(&resources);
    puts("archipelago_isolation=ok");
    return 0;
}

static int life(void)
{
    const BoatSceneDefinition *scene = boat_archipelago_world.life;
    WaterfrontRouteDiagnostic route_diagnostic;
    if (!waterfront_route_validate(&scene->traffic, &route_diagnostic)) {
        fprintf(stderr, "%s: %s\n", route_diagnostic.field, route_diagnostic.message);
        CHECK(false);
    }
    WaterfrontFlockDiagnostic flock_diagnostic;
    CHECK(waterfront_flock_validate(&scene->gulls, &flock_diagnostic));
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location(BOAT_LOCATION_ARCHIPELAGO)));
    BoatWorld world;
    boat_world_init(&world, &resources, (BoatWater) { 0 });
    BoatViewState view = { 0 };
    boat_reset_location(&view.boat, resources.definition);
    BoatPresentation presentation = { 0 };
    WaterfrontSceneFrame frame;
    boat_scene_frame(&view, &presentation, &world, BOAT_CAMERA_DEFAULT, &frame);
    CHECK(frame.traffic.vessel_count == 4 && !frame.traffic.lift);
    CHECK(frame.traffic.routes == &scene->traffic);
    CHECK(frame.gull_count == 26 && !frame.lamp_count);
    CHECK(frame.harbor.berth_count == (int)scene->berth_count && frame.harbor.omit_ferry);
    CHECK(frame.harbor.line_count == 2 * (int)scene->berth_count);
    CHECK(frame.harbor.ferry.scale.x == 0);
    size_t moving = 0, stopped = 0;
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i) {
        BoatModelSpec spec = waterfront_traffic_spec_routes(&scene->traffic, (int)i);
        double period = waterfront_route_period(&scene->traffic, (int)i);
        CHECK(period > 0 && period <= 1400);
        for (double t = -period; t <= period; t += 2) {
            WaterfrontVesselMotion motion = waterfront_route_motion(&scene->traffic, (int)i, t);
            BoatVec2 p = { -motion.position.x, motion.position.z };
            float clearance = hypotf(spec.length * .55f, spec.beam * .55f) + .5f;
            if (!boat_map_water(&resources.map, p, clearance)) {
                fprintf(stderr, "traffic=%s time=%g x=%g z=%g\n", scene->traffic.actors[i].id, t,
                    p.x, p.y);
                CHECK(false);
            }
            CHECK(isfinite(motion.heading) && isfinite(motion.yaw_rate));
            float speed = boat_vec3_len(motion.velocity);
            moving += speed > .1f;
            stopped += speed < .01f;
            WaterfrontTrafficContact contact;
            CHECK(waterfront_traffic_contact_height_scene(scene, p, motion.heading, 1.8f, 1.8f,
                .75f, -.2f, 1, (BoatWater) { 0 }, t, &contact));
            CHECK(contact.vessel == (int)i);
            CHECK(!waterfront_traffic_contact_height_scene(scene, p, motion.heading, 1.8f, 1.8f,
                .75f, 100, 110, (BoatWater) { 0 }, t, &contact));
        }
    }
    CHECK(moving > 1000 && stopped > 20);
    const BoatArchipelagoResident *residents = boat_archipelago_world.residents;
    const size_t count = boat_archipelago_world.resident_count;
    CHECK(count >= 4 && count <= 16);
    for (size_t i = 0; i < count; ++i) {
        const BoatArchipelagoResident *r = &residents[i];
        CHECK(r->period > 2 * r->pause && r->pause > 0);
        CHECK(boat_vec3_dist(r->start, r->end) > 2);
        CHECK(r->point_count == 0 || (r->point_count >= 2 && r->point_count <= 24));
        double begin = -r->phase, walk = (r->period - 2 * r->pause) / 2;
        BoatArchipelagoResidentPose home = boat_archipelago_resident_pose(r, begin + 1);
        BoatArchipelagoResidentPose destination
            = boat_archipelago_resident_pose(r, begin + r->pause + walk + 1);
        CHECK(!home.walking && boat_vec3_dist(home.position, r->start) < .001f);
        CHECK(!destination.walking && boat_vec3_dist(destination.position, r->end) < .001f);
        for (int j = -200; j <= 200; ++j) {
            double now = begin + j * r->period / 100;
            BoatArchipelagoResidentPose p = boat_archipelago_resident_pose(r, now);
            BoatArchipelagoResidentPose repeat = boat_archipelago_resident_pose(r, now + r->period);
            CHECK(boat_vec3_dist(p.position, repeat.position) < .001f);
            CHECK(!boat_map_water(&resources.map, (BoatVec2) { p.position.x, p.position.z }, 0));
            CHECK(isfinite(p.heading) && isfinite(p.position.y) && p.position.y > 0);
        }
        BoatArchipelagoResidentPose outward
            = boat_archipelago_resident_pose(r, begin + r->pause + walk * .37);
        BoatArchipelagoResidentPose inward
            = boat_archipelago_resident_pose(r, begin + 2 * r->pause + walk * 1.63);
        CHECK(outward.walking && inward.walking);
        CHECK(boat_vec3_dist(outward.position, inward.position) < .001f);
        CHECK(fabsf(fabsf(remainderf(outward.heading - inward.heading, 2 * BOAT_PI)) - BOAT_PI)
            < .001f);
        CHECK(!boat_archipelago_resident_pose(r, NAN).walking);
    }
    WaterfrontSceneFrame a = { 0 }, b = { 0 }, other = { 0 };
    BoatVec3 player = { 0 };
    boat_archipelago_evaluate(&boat_archipelago_world, (BoatWater) { 0 }, 73, player, player, NULL,
        (BoatStandings) { 0 }, NULL, &a);
    boat_archipelago_evaluate(&boat_archipelago_world, (BoatWater) { 0 }, 5000, player, player,
        NULL, (BoatStandings) { 0 }, NULL, &other);
    boat_archipelago_evaluate(&boat_archipelago_world, (BoatWater) { 0 }, 73, player, player, NULL,
        (BoatStandings) { 0 }, NULL, &b);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0); // Pause or seeking never accumulates actor state.
    CHECK(a.scenery_count > 0 && a.gull_count == 26 && a.traffic.wake_count > 0);
    CHECK(a.scenery_count == b.scenery_count);
    CHECK(memcmp(a.gulls, other.gulls, sizeof(a.gulls)) != 0);
    for (int i = 0; i < a.gull_count; ++i) {
        BoatVec3 p = a.gulls[i][0].position;
        CHECK(p.y >= boat_generated_ground(&boat_archipelago_world.ground, (BoatVec2) { -p.x, p.z })
                + 3.99f);
    }
    boat_world_resources_destroy(&resources);
    printf("archipelago_life=ok vessels=%u gulls=%d residents=%zu moving=%zu stopped=%zu\n",
        scene->traffic.actor_count, a.gull_count, count, moving, stopped);
    return 0;
}

static float highest(const WaterfrontSceneFrame *frame)
{
    float top = 0;
    for (int i = 0; i < frame->scenery_count; ++i)
        top = fmaxf(top, frame->scenery[i].transform.position.y);
    return top;
}

// Smoke, cloth and people beside the water. Everything follows the clock and the boat alone.
static int village_life(void)
{
    enum { PEOPLE = 1, TIMES = 80 };
    const BoatVec3 at = { 0, 2, 0 }, still = { 0 }, fast = { 0, 0, 20 }, slow = { 0, 0, 1 };
    const BoatVillageProp props[] = {
        { BOAT_PROP_SMOKE, { 4, 8, 0 }, 0, 1, { 250, 250, 250, 255 }, { 230, 230, 230, 255 }, 5 },
        { BOAT_PROP_FLAG, { 8, 9, 0 }, 0, 2.4f, { 1, 2, 3, 255 }, { 4, 5, 6, 255 }, 6 },
        { BOAT_PROP_WASHING, { 12, 3, 0 }, .7f, 6, { 90, 80, 70, 255 }, { 200, 60, 60, 255 }, 7 },
        { BOAT_PROP_KINDS, { 0, 3, 0 }, 0, 1, { 0 }, { 0 }, 8 }, // No such thing.
    };
    // Stands still for the whole test: simulation X runs against the renderer's.
    const BoatArchipelagoResident person[PEOPLE]
        = { { .start = { 0, 2, 20 }, .end = { 1, 2, 20 }, .period = 10000, .pause = 4000 } };
    BoatGeneratedWorld world = boat_archipelago_world;
    const BoatWater calm = { 0 };
    static WaterfrontSceneFrame a, b, idle;
    world.residents = NULL;
    world.lanterns = NULL;
    world.props = props;
    world.prop_count = 4;
    float smoke_top = 0;
    for (int n = 0; n < TIMES; ++n) {
        const double time = n * .37;
        a = b = (WaterfrontSceneFrame) { 0 };
        boat_archipelago_evaluate(
            &world, calm, time, at, still, NULL, (BoatStandings) { 0 }, NULL, &a);
        boat_archipelago_evaluate(
            &world, calm, time, at, still, NULL, (BoatStandings) { 0 }, NULL, &b);
        CHECK(!memcmp(&a, &b, sizeof(a)));
        CHECK(a.scenery_count > 20 && a.scenery_count < 60);
        for (int i = 0; i < a.scenery_count; ++i) {
            BoatVec3 p = a.scenery[i].transform.position;
            CHECK(p.x > -4 && p.x < 26 && p.y > 0 && p.y < 16 && fabsf(p.z) < 12);
        }
        smoke_top = fmaxf(smoke_top, highest(&a));
    }
    CHECK(smoke_top > 10); // Over the flag and well over the chimney.
    a = (WaterfrontSceneFrame) { 0 };
    boat_archipelago_evaluate(
        &world, calm, 3, (BoatVec3) { 900, 0, 0 }, still, NULL, (BoatStandings) { 0 }, NULL, &a);
    CHECK(!a.scenery_count);
    boat_archipelago_evaluate(&world, calm, NAN, at, still, NULL, (BoatStandings) { 0 }, NULL, &a);
    CHECK(!a.scenery_count);

    // People look up at a boat that passes, and hop for a fast one. Not for one that drifts.
    world.props = NULL;
    world.residents = person;
    world.resident_count = PEOPLE;
    const float ground = 2;
    float hop = 0;
    int waves = 0;
    idle = (WaterfrontSceneFrame) { 0 };
    boat_archipelago_evaluate(&world, calm, 0, at, still, NULL, (BoatStandings) { 0 }, NULL, &idle);
    CHECK(idle.scenery_count > 4);
    for (int n = 0; n < TIMES; ++n) {
        const double time = n * .37;
        a = b = (WaterfrontSceneFrame) { 0 };
        boat_archipelago_evaluate(
            &world, calm, time, at, slow, NULL, (BoatStandings) { 0 }, NULL, &a);
        boat_archipelago_evaluate(
            &world, calm, time, at, fast, NULL, (BoatStandings) { 0 }, NULL, &b);
        CHECK(a.scenery_count == idle.scenery_count && b.scenery_count == idle.scenery_count);
        CHECK(!memcmp(a.scenery, idle.scenery, sizeof(a.scenery)));
        float lift = highest(&b) - highest(&idle);
        CHECK(lift > -.05f && lift < 1.5f);
        hop = fmaxf(hop, lift);
        // Turned to the boat, which is towards -z.
        CHECK(fabsf(remainderf(b.scenery[0].transform.rotation.y - BOAT_PI, 2 * BOAT_PI)) < .01f);
        waves += memcmp(b.scenery, idle.scenery, sizeof(b.scenery)) != 0;
        for (int i = 0; i < b.scenery_count; ++i)
            CHECK(b.scenery[i].transform.position.y > ground - .1f);
    }
    CHECK(hop > .2f && waves == TIMES);
    a = (WaterfrontSceneFrame) { 0 };
    boat_archipelago_evaluate(
        &world, calm, 0, (BoatVec3) { 0, 0, -200 }, fast, NULL, (BoatStandings) { 0 }, NULL, &a);
    CHECK(!memcmp(a.scenery, idle.scenery, sizeof(a.scenery))); // Too far off to notice.
    // Those who know the boat see it sooner, and hop at half the speed. A stranger's village next
    // door does not.
    const BoatPlaceStanding known[] = { { .name = "A", .position = { 300, 0 } },
        { .name = "B", .position = { 0, 0 }, .regard = BOAT_PLACE_REGARD } };
    for (int friend = 0; friend < 2; ++friend) {
        const BoatStandings standings = { known, friend ? 2 : 1 };
        a = b = (WaterfrontSceneFrame) { 0 };
        boat_archipelago_evaluate(
            &world, calm, .37, (BoatVec3) { 0, 0, -150 }, fast, NULL, standings, NULL, &a);
        boat_archipelago_evaluate(&world, calm, .37, at, slow, NULL, standings, NULL, &b);
        CHECK((memcmp(a.scenery, idle.scenery, sizeof(a.scenery)) != 0) == friend);
        CHECK((memcmp(b.scenery, idle.scenery, sizeof(b.scenery)) != 0) == friend);
    }
    puts("village_life=ok smoke=ok washing=ok hop=ok");
    return 0;
}

static int marina_and_clock(void)
{
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location(BOAT_LOCATION_ARCHIPELAGO)));
    BoatWorld world;
    boat_world_init(&world, &resources, (BoatWater) { 0 });
    const BoatSceneDefinition *scene = boat_archipelago_world.life;
    BoatModelSpec fishing = waterfront_route_spec(&scene->traffic, 1);
    CHECK(fishing.mast_height > 6 && fishing.cabin_offset > 0);
    CHECK(boat_model_spec_valid(fishing));
    const Mesh3D *mesh = waterfront_route_mesh(&scene->traffic, 1);
    CHECK(mesh && mesh->triangle_count > 0 && mesh->triangle_count <= BOAT_MODEL_MAX_TRIANGLES);
    Transform3D rest = { .scale = { 1, 1, 1 } };
    float low, high;
    boat_model_vertical_bounds(fishing, rest, &low, &high);
    for (size_t i = 0; i < mesh->triangle_count * 3; ++i) {
        BoatVec3 v = mesh->vertices[i];
        CHECK(isfinite(v.x) && isfinite(v.y) && isfinite(v.z));
        CHECK(v.y >= low && v.y <= high);
        CHECK(fabsf(v.x) <= fishing.beam * .5f + .4f);
        CHECK(fabsf(v.z) <= fishing.length * .5f + .8f);
    }
    WaterfrontVesselMotion motion = waterfront_route_motion(&scene->traffic, 1, 0);
    printf("archipelago_fishing position=%g,%g heading=%g triangles=%zu\n", -motion.position.x,
        motion.position.z, motion.heading * BOAT_RAD2DEG, mesh->triangle_count);
    CHECK(scene->berths_present && scene->berth_count >= 9 && scene->berth_count <= 12);
    WaterfrontSceneFrame frame = { 0 };
    boat_archipelago_evaluate(&boat_archipelago_world, world.water, 0, (BoatVec3) { 0 },
        (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &frame);
    for (unsigned i = 0; i < scene->berth_count; ++i) {
        const BoatSceneBerth *berth = &scene->berths[i];
        BoatModelSpec spec = boat_scene_berth_resolve(berth);
        CHECK(frame.harbor.visible[i]);
        CHECK(fabsf(frame.harbor.boats[i].position.x + berth->x) < .001f);
        CHECK(fabsf(frame.harbor.boats[i].position.z - berth->z) < .001f);
        CHECK(waterfront_harbor_berths_contact_height_scene(
            scene, (BoatVec2) { berth->x, berth->z }, 0, -1, 2, world.water, 0, NULL));
        CHECK(!waterfront_harbor_berths_contact_height_scene(
            scene, (BoatVec2) { berth->x, berth->z }, 0, 20, 22, world.water, 0, NULL));
        // Sample the full conservative contact rectangle, including wave excursion.
        for (int x = -1; x <= 1; ++x)
            for (int z = -1; z <= 1; ++z) {
                BoatVec3 p = boat_model_point(frame.harbor.boats[i],
                    (BoatVec3) { x * (spec.beam * .5f + .45f), 0, z * (spec.length * .5f + .9f) });
                if (!boat_map_water(&resources.map, (BoatVec2) { -p.x, p.z }, .1f))
                    fprintf(stderr, "marina %u corner %d,%d at %g,%g\n", i, x, z, -p.x, p.z);
                CHECK(boat_map_water(&resources.map, (BoatVec2) { -p.x, p.z }, .1f));
            }
    }
    for (int z = 10; z >= -80; --z)
        CHECK(!waterfront_harbor_berths_contact_height_scene(
            scene, (BoatVec2) { 0, z }, 12, -1, 3, world.water, 0, NULL));
    // No imported ferry collision in this local marina.
    CHECK(!waterfront_harbor_berths_contact_height_scene(
        scene, (BoatVec2) { -237, -376 }, 1, -1, 3, world.water, 0, NULL));
    BoatViewState view = { 0 };
    const double times[] = { 0, 540, 900, 1260, 1440, 180, -180, 540 };
    const float hours[] = { 9, 18, 0, 6, 9, 12, 6, 18 };
    for (unsigned i = 0; i < sizeof(times) / sizeof(times[0]); ++i) {
        BoatViewProps props = boat_archipelago_lighting(times[i]);
        view.props = &props;
        float hour;
        double glitter, expected;
        CHECK(boat_view_lighting_clock(&view, &hour, &glitter));
        CHECK(hour == hours[i]);
        CHECK(waterfront_glitter_clock(
            BOAT_START_HOUR + times[i] * 24 / BOAT_DAY_SECONDS, BOAT_DAY_SECONDS, &expected));
        CHECK(fabs(glitter - expected) < 1e-9);
    }
    BoatViewProps invalid = boat_archipelago_lighting(NAN);
    view.props = &invalid;
    float hour;
    double glitter;
    CHECK(!boat_view_lighting_clock(&view, &hour, &glitter));
    // LV3: night quiet factor ramps cleanly at night and thins daytime gulls/residents/washing.
    WaterfrontLighting lday = { 0 }, lnight = { 0 };
    CHECK(waterfront_lighting_hour(12.0f, &lday) && waterfront_lighting_hour(23.0f, &lnight));
    CHECK(boat_archipelago_night_quiet(&lday) == 0.0f
        && boat_archipelago_night_quiet(&lnight) == 1.0f);
    WaterfrontSceneFrame fday = { .lighting = lday }, fnight = { .lighting = lnight };
    boat_archipelago_evaluate(&boat_archipelago_world, world.water, 0, (BoatVec3) { 0 },
        (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &fday);
    boat_archipelago_evaluate(&boat_archipelago_world, world.water, 0, (BoatVec3) { 0 },
        (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &fnight);
    CHECK(fday.gull_count > 0 && fnight.gull_count == 0);
    CHECK(fnight.scenery_count < fday.scenery_count);
    boat_world_resources_destroy(&resources);
    puts("archipelago_marina_and_clock=ok");
    return 0;
}

static int lanterns(void)
{
    const BoatArchipelagoLantern *lamps = boat_archipelago_world.lanterns;
    const size_t count = boat_archipelago_world.lantern_count;
    CHECK(count >= 2 && count <= 8);
    for (size_t i = 0; i < count; ++i) {
        CHECK(lamps[i].width > 2 && lamps[i].width < 6);
        CHECK(lamps[i].position.y > 15);
    }
    const float hours[] = { 12, 17.99f, 18, 23, 0, 5.99f, 6, 12 };
    for (size_t h = 0; h < sizeof(hours) / sizeof(hours[0]); ++h) {
        WaterfrontSceneFrame frame = { 0 };
        CHECK(waterfront_lighting_hour(hours[h], &frame.lighting));
        boat_archipelago_lanterns_evaluate(&boat_archipelago_world, 0, &frame);
        bool night = hours[h] >= 18 || hours[h] < 6;
        CHECK(frame.scenery_count == (night ? (int)count * 4 : 0));
        for (int i = 0; i < frame.scenery_count; ++i)
            CHECK(frame.scenery[i].emissive);
    }
    WaterfrontSceneFrame first = { 0 }, later = { 0 }, repeat = { 0 };
    first.lighting = later.lighting = repeat.lighting
        = waterfront_lighting(WATERFRONT_DAYLIGHT_DUSK);
    boat_archipelago_lanterns_evaluate(&boat_archipelago_world, 0, &first);
    boat_archipelago_lanterns_evaluate(&boat_archipelago_world, 2, &later);
    boat_archipelago_lanterns_evaluate(&boat_archipelago_world, 8, &repeat);
    CHECK(first.scenery_count == (int)count * 4);
    CHECK(first.scenery[0].color.r > later.scenery[0].color.r);
    CHECK(first.scenery[1].color.r < later.scenery[1].color.r);
    CHECK(memcmp(first.scenery, repeat.scenery, sizeof(first.scenery)) == 0);
    repeat.scenery_count = 0;
    boat_archipelago_lanterns_evaluate(&boat_archipelago_world, NAN, &repeat);
    CHECK(repeat.scenery_count == 0);
    puts("archipelago_lanterns=ok dusk_dawn=ok rotating_lens=ok seek=ok");
    return 0;
}

static bool in_triangle(BoatVec2 p, BoatVec2 a, BoatVec2 b, BoatVec2 c)
{
    float area = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
    float u = ((b.y - c.y) * (p.x - c.x) + (c.x - b.x) * (p.y - c.y)) / area;
    float v = ((c.y - a.y) * (p.x - c.x) + (a.x - c.x) * (p.y - c.y)) / area;
    return u > 0 && v > 0 && 1 - u - v > 0;
}

static bool surface_contains(const Mesh3D *mesh, BoatVec3 p)
{
    for (size_t i = 0; i < mesh->triangle_count; ++i) {
        const Triangle3D *t = &mesh->triangles[i];
        BoatVec3 a = mesh->vertices[t->vertices[0]], b = mesh->vertices[t->vertices[1]],
                 c = mesh->vertices[t->vertices[2]];
        if (in_triangle((BoatVec2) { p.x, p.z }, (BoatVec2) { a.x, a.z }, (BoatVec2) { b.x, b.z },
                (BoatVec2) { c.x, c.z }))
            return true;
    }
    return false;
}

static int pier_surface(void)
{
    const BoatMapDescription *surface = boat_water_render_map(&boat_archipelago_map);
    CHECK(surface == &boat_archipelago_water_surface);
    CHECK(surface->mesh->triangle_count > boat_archipelago_map.mesh->triangle_count);
    CHECK(boat_water_render_map(NULL) == NULL);
    CHECK(boat_water_render_map(&waterfront_outer_map) == &waterfront_outer_map);
    size_t samples = 0;
    for (size_t i = boat_archipelago_map.mesh->triangle_count; i < surface->mesh->triangle_count;
        ++i) {
        const Triangle3D *t = &surface->mesh->triangles[i];
        BoatVec3 a = surface->mesh->vertices[t->vertices[0]],
                 b = surface->mesh->vertices[t->vertices[1]],
                 c = surface->mesh->vertices[t->vertices[2]];
        if (boat_vec3_len(boat_vec3_cross(boat_vec3_sub(b, a), boat_vec3_sub(c, a))) < .1f)
            continue;
        BoatVec3 p = boat_vec3_scale(boat_vec3_add(boat_vec3_add(a, b), c), 1.0f / 3);
        CHECK(!surface_contains(boat_archipelago_map.mesh, p));
        BoatWaterMeshCache cache = { 0 };
        const Mesh3D *patch
            = boat_water_patch(&cache, &boat_archipelago_map, (BoatVec2) { p.x, p.z });
        CHECK(patch && surface_contains(patch, p));
        patch = boat_water_patch_arcade(&cache, &boat_archipelago_map, (BoatVec2) { p.x, p.z });
        CHECK(patch && surface_contains(patch, p));
        boat_water_mesh_cache_destroy(&cache);
        ++samples;
    }
    CHECK(samples > 10);
    puts("archipelago_pier_surface=ok collision=solid gpu_patches=covered");
    return 0;
}

static int house_windows(void)
{
    const BoatArchipelagoWindow *windows = boat_archipelago_world.windows;
    const size_t count = boat_archipelago_world.window_count;
    CHECK(count > 40);
    int evening = 0, late = 0;
    const float hours[] = { 12, 18, 21, 3, 6, 12 };
    for (size_t h = 0; h < sizeof(hours) / sizeof(hours[0]); ++h) {
        WaterfrontSceneFrame frame = { 0 };
        CHECK(waterfront_lighting_hour(hours[h], &frame.lighting));
        boat_archipelago_windows_evaluate(&boat_archipelago_world, &frame);
        int emitted = 0;
        for (size_t i = 0; i < count; ++i) {
            const BoatArchipelagoWindow *w = &windows[i];
            float dx = w->position.x, dz = w->position.z;
            if (dx * dx + dz * dz > BUILDING_WINDOW_NEAR_RANGE * BUILDING_WINDOW_NEAR_RANGE)
                continue;
            bool lit = building_window_lit(
                BUILDING_PROFILE_RESIDENTIAL, w->seed, waterfront_window_minute(&frame.lighting));
            BoatColor expected = waterfront_window_tint(
                building_window_glass(w->seed), lit ? 1.0f : 0.0f, &frame.lighting);
            CHECK(emitted + 3 <= frame.scenery_count);
            CHECK(boat_vec3_equals(w->position, frame.scenery[emitted].transform.position));
            CHECK(test_color_equal(expected, frame.scenery[emitted].color));
            CHECK(frame.scenery[emitted].emissive);
            emitted += 3;
            if (hours[h] == 21 && lit)
                ++evening;
            if (hours[h] == 3 && lit)
                ++late;
        }
        CHECK(emitted == frame.scenery_count);
        CHECK(frame.scenery_count + 16 * 16 + 8
            < (int)(sizeof(frame.scenery) / sizeof(frame.scenery[0])));
    }
    CHECK(evening > 0 && late < evening);
    printf(
        "archipelago_house_windows=ok outer_schedule=shared evening=%d late=%d\n", evening, late);
    return 0;
}

static int snapshot(void)
{
    const BoatGeneratedWorld *world = &boat_archipelago_world;
    CHECK(world->map == &boat_archipelago_map
        && world->map == boat_location(BOAT_LOCATION_ARCHIPELAGO)->map);
    CHECK(world->water_surface == &boat_archipelago_water_surface);
    CHECK(world->mooring_count == world->life->berth_count);
    CHECK(
        !world->identity.seed_set && !world->identity.recipe && !world->identity.content_sha256[0]);

    // A second instance, filled at run time from caller-owned arrays.
    unsigned short heights[6];
    for (int i = 0; i < 6; ++i)
        heights[i] = (unsigned short)(i * 100);
    BoatGeneratedWorld loaded
        = { .identity = { .seed_set = true }, .ground = { heights, 3, 2, 10, 20, 4 } };
    CHECK(boat_generated_ground(&loaded.ground, (BoatVec2) { 12, 22 }) == 2);
    CHECK(boat_generated_ground(&loaded.ground, (BoatVec2) { 18, 22 }) == 0);
    CHECK(boat_generated_ground(&loaded.ground, (BoatVec2) { 12, 24 }) == 0);
    CHECK(boat_generated_ground(&loaded.ground, (BoatVec2) { NAN, 22 }) == 0);
    puts("archipelago_snapshot=ok");
    return 0;
}

// Two live worlds over equal water in distinct storage, so only their snapshots differ: B has one
// berth in water A leaves open, every vessel half a period later, another start and generic
// workboats. A plain copy of the water, with no snapshot, is the reference for "no contact".
enum { WORLD_A, WORLD_B, WORLD_PLAIN, WORLD_COUNT };

typedef struct {
    BoatWorldDefinition definition;
    BoatWorldResources resources;
    BoatWorld world;
} TestWorld;

static TestWorld test_worlds[WORLD_COUNT];

static Boat drifting(BoatVec2 position)
{
    return (Boat) { .position = position, .velocity = { 0, -3 } };
}

static Boat stepped(int world, BoatVec2 position, double time)
{
    Boat boat = drifting(position);
    boat_step(&boat, &test_worlds[world].world, time, (BoatInput) { 0 });
    return boat;
}

static bool touched(int world, BoatVec2 position, double time)
{
    Boat boat = stepped(world, position, time);
    Boat open = stepped(WORLD_PLAIN, position, time);
    return memcmp(&boat, &open, sizeof(boat)) != 0;
}

// A hull-clear point on berth BERTH's hull that contacts it, away from any shore.
static bool berth_point(
    const BoatSceneDefinition *life, unsigned berth, const BoatMap *map, BoatVec2 *point)
{
    const BoatSceneBerth *b = &life->berths[berth];
    for (int i = 0; i < 81; ++i) {
        BoatVec2 p = { b->x + (float)(i % 9 - 4), b->z + (float)(i / 9 - 4) };
        BoatVec2 normal;
        if (boat_map_water(map, p, 2.6f)
            && waterfront_harbor_berths_contact_height_scene(
                life, p, .1f, -.2f, 1, (BoatWater) { 0 }, 1, &normal)) {
            *point = p;
            return true;
        }
    }
    return false;
}

static int second_world(void)
{
    const BoatGeneratedWorld *a = &boat_archipelago_world;
    const Mesh3D *source = a->map->mesh;
    size_t vertex_count = 0;
    for (size_t i = 0; i < source->triangle_count; ++i)
        for (int j = 0; j < 3; ++j)
            if (source->triangles[i].vertices[j] >= vertex_count)
                vertex_count = source->triangles[i].vertices[j] + 1;
    BoatVec3 *vertices = malloc(vertex_count * sizeof(*vertices));
    Triangle3D *triangles = malloc(source->triangle_count * sizeof(*triangles));
    BoatSceneDefinition *life = malloc(sizeof(*life));
    CHECK(vertices && triangles && life);
    memcpy(vertices, source->vertices, vertex_count * sizeof(*vertices));
    memcpy(triangles, source->triangles, source->triangle_count * sizeof(*triangles));
    *life = *a->life;
    Mesh3D mesh = { vertices, triangles, source->triangle_count };
    BoatGeneratedWorld b = *a;
    // A copied description still names A's snapshot: it belongs to no world until relinked.
    BoatMapDescription map = *a->map, plain = *a->map, surface = *a->water_surface;
    CHECK(boat_generated_world(a->map) == a && !boat_generated_world(&map));
    CHECK(!boat_generated_world(NULL) && !boat_generated_world(&waterfront_outer_map)
        && !boat_generated_world(a->water_surface));
    map.mesh = plain.mesh = &mesh;
    map.generated = &b;
    plain.generated = NULL;
    b.map = &map;
    b.water_surface = &surface;
    b.life = life;
    b.spawn = (BoatVec2) { a->spawn.x + 12, a->spawn.y - 34 };
    b.spawn_heading = a->spawn_heading + .75f;
    CHECK(boat_generated_world(&map) == &b);

    const BoatMapDescription *maps[WORLD_COUNT] = { a->map, &map, &plain };
    for (int i = 0; i < WORLD_COUNT; ++i) {
        TestWorld *w = &test_worlds[i];
        w->definition = *boat_location(BOAT_LOCATION_ARCHIPELAGO);
        w->definition.map = maps[i];
        CHECK(boat_world_resources_init(&w->resources, &w->definition));
        boat_world_init(&w->world, &w->resources, (BoatWater) { 0 });
    }

    // B's one berth goes to the open water on A's route farthest from A's berths.
    BoatVec2 open = { 0 };
    float best = 0;
    for (size_t i = 0; i < sizeof(archipelago_route_points) / sizeof(archipelago_route_points[0]);
        ++i) {
        BoatVec2 q = archipelago_route_points[i];
        float nearest = 1e9f;
        for (unsigned n = 0; n < a->life->berth_count; ++n)
            nearest = fminf(nearest,
                boat_vec2_dist(q, (BoatVec2) { a->life->berths[n].x, a->life->berths[n].z }));
        if (nearest > best && boat_map_water(&test_worlds[WORLD_A].resources.map, q, 10)) {
            best = nearest;
            open = q;
        }
    }
    CHECK(best > 100);
    life->berth_count = 1;
    life->berths[0].x = open.x;
    life->berths[0].z = open.y;
    // B's own local life, all placed at B's berth: renderer X is the simulation X reflected.
    const BoatVec3 at = { -open.x, 0, open.y };
    const BoatVec3 b_moorings[1][2] = { { { at.x - 2, 1, at.z - 4 }, { at.x + 2, 1, at.z - 4 } } };
    const BoatArchipelagoWindow b_windows[]
        = { { { at.x, 8, at.z + 20 }, { 0, 0, 1 }, 1.2f, 1.6f, 7 },
              { { at.x + 5, 8, at.z + 20 }, { 0, 0, 1 }, 1.2f, 1.6f, 11 } };
    const BoatArchipelagoLantern b_lanterns[] = { { { at.x, 20, at.z + 30 }, 3 } };
    const BoatArchipelagoResident b_residents[] = { { .start = { open.x, 5, open.y + 8 },
        .end = { open.x + 6, 5, open.y + 8 },
        .period = 20,
        .pause = 2,
        .coat = { 1, 2, 3, 255 } } };
    const BoatArchipelagoPlace b_places[] = { { "OUTPOST", { open.x, open.y + 12 }, 30 },
        { "PIER TWO", { open.x + 60, open.y + 12 }, 30 } };
    unsigned short b_heights[4] = { 3000, 3000, 3000, 3000 }; // A 30 m plateau everywhere.
    b.mooring_count = 1;
    b.moorings = b_moorings;
    b.windows = b_windows;
    b.window_count = 2;
    b.lanterns = b_lanterns;
    b.lantern_count = 1;
    b.residents = b_residents;
    b.resident_count = 1;
    b.places = b_places;
    b.place_count = 2;
    b.ground = (BoatGeneratedGround) { b_heights, 2, 2, -100000, -100000, 200000 };
    life->gulls = *waterfront_flock_defaults();
    life->gulls.flock_count = 1;
    life->gulls.flocks[0] = a->life->gulls.flocks[0];
    life->gulls.flocks[0].x = open.x;
    life->gulls.flocks[0].z = open.y;
    life->gulls.flocks[0].count = 3;
    life->gulls.flocks[0].follow_actor = -1;
    for (unsigned i = 0; i < life->traffic.actor_count; ++i)
        life->traffic.actors[i].phase += (float)(life->traffic.actors[i].period * .5);
    CHECK(a->life->traffic.fishing_workboats);
    life->traffic.fishing_workboats = false;

    // Start poses, through copied definitions.
    Boat boat;
    boat_reset_location(&boat, &test_worlds[WORLD_A].definition);
    CHECK(boat_vec2_equals(boat.position, a->spawn) && boat.heading == a->spawn_heading);
    boat_reset_location(&boat, &test_worlds[WORLD_B].definition);
    CHECK(boat_vec2_equals(boat.position, b.spawn) && boat.heading == b.spawn_heading);
    boat_reset_location(&boat, &test_worlds[WORLD_PLAIN].definition);
    CHECK(boat_vec2_equals(boat.position, test_worlds[WORLD_PLAIN].definition.spawn)
        && boat.heading == 0);

    // Berths: each world has only its own.
    const BoatMap *water = &test_worlds[WORLD_A].resources.map;
    BoatVec2 p;
    unsigned checked = 0;
    for (unsigned i = 0; i < a->life->berth_count; ++i)
        if (berth_point(a->life, i, water, &p)) {
            CHECK(touched(WORLD_A, p, 1));
            CHECK(!touched(WORLD_B, p, 1));
            ++checked;
        }
    CHECK(checked > 0);
    CHECK(berth_point(life, 0, water, &p));
    CHECK(touched(WORLD_B, p, 1));
    CHECK(!touched(WORLD_A, p, 1));

    // Vessels: each world has only its own timetable.
    for (unsigned i = 0; i < life->traffic.actor_count; ++i) {
        const WaterfrontRouteDefinition *routes[] = { &a->life->traffic, &life->traffic };
        for (int w = WORLD_A; w <= WORLD_B; ++w)
            for (double t = 1; t < 100; t += 33) {
                WaterfrontVesselMotion m = waterfront_route_motion(routes[w], (int)i, t);
                BoatVec2 hull = { -m.position.x, m.position.z };
                CHECK(touched(w, hull, t));
                WaterfrontTrafficContact other;
                if (!waterfront_traffic_contact_height_scene(
                        w ? a->life : life, hull, 0, 8, 8, 4, -2, 3, (BoatWater) { 0 }, t, &other))
                    CHECK(!touched(!w, hull, t));
            }
    }

    // Both worlds stepped in turn give exactly the boats each gives alone.
    boat_reset_location(&boat, &test_worlds[WORLD_A].definition);
    Boat start[2] = { boat, drifting(boat_vec2_add(p, (BoatVec2) { 0, 12 })) };
    start[WORLD_B].throttle = .6f;
    Boat alone[2], turn[2], unsnapped = start[WORLD_B];
    memcpy(alone, start, sizeof(alone));
    memcpy(turn, start, sizeof(turn));
    for (int w = WORLD_A; w <= WORLD_B; ++w)
        for (unsigned tick = 1; tick <= 360; ++tick)
            boat_step(&alone[w], &test_worlds[w].world, boat_tick_seconds(tick), (BoatInput) { 0 });
    for (unsigned tick = 1; tick <= 360; ++tick) {
        for (int w = WORLD_A; w <= WORLD_B; ++w)
            boat_step(&turn[w], &test_worlds[w].world, boat_tick_seconds(tick), (BoatInput) { 0 });
        boat_step(&unsnapped, &test_worlds[WORLD_PLAIN].world, boat_tick_seconds(tick),
            (BoatInput) { 0 });
    }
    CHECK(memcmp(alone, turn, sizeof(alone)) == 0);
    CHECK(memcmp(&turn[WORLD_B], &unsnapped, sizeof(unsnapped)) != 0); // Met its own berth.

    // Meshes: equal digests, but neither world reads or rebuilds the other's hull.
    BoatSceneDefinition *same = malloc(sizeof(*same));
    CHECK(same);
    *same = *a->life;
    same->traffic.fishing_workboats = false;
    CHECK(waterfront_route_digest(&same->traffic) == waterfront_route_digest(&a->life->traffic));
    const Mesh3D *fishing = waterfront_route_mesh(&a->life->traffic, 1);
    size_t fishing_count = fishing->triangle_count;
    BoatVec3 *kept = malloc(fishing_count * 3 * sizeof(*kept));
    CHECK(kept);
    memcpy(kept, fishing->vertices, fishing_count * 3 * sizeof(*kept));
    const Mesh3D *generic = waterfront_route_mesh(&same->traffic, 1);
    CHECK(generic == waterfront_route_recipe_mesh(WATERFRONT_CRAFT_WORKBOAT));
    CHECK(fishing->triangle_count == fishing_count
        && memcmp(kept, fishing->vertices, fishing_count * 3 * sizeof(*kept)) == 0);
    CHECK(generic->triangle_count != fishing_count
        || memcmp(kept, generic->vertices, fishing_count * 3 * sizeof(*kept)) != 0);
    CHECK(waterfront_route_mesh(&a->life->traffic, 1) == fishing);
    BoatModelSpec a_spec = waterfront_route_spec(&a->life->traffic, 1);
    BoatModelSpec b_spec = waterfront_route_spec(&life->traffic, 1);
    CHECK(a_spec.cabin_offset != b_spec.cabin_offset);
    free(kept);
    free(same);

    // Evaluated life: each world's frame holds its own berths, vessels, gulls, residents and
    // lights, never the other's.
    static WaterfrontSceneFrame fa, fb;
    const BoatWater calm = { 0 };
    fa = (WaterfrontSceneFrame) { 0 };
    fb = (WaterfrontSceneFrame) { 0 };
    boat_archipelago_evaluate(
        a, calm, 40, at, (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &fa);
    boat_archipelago_evaluate(
        &b, calm, 40, at, (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &fb);
    // Berths and ties: B's single berth hull sits on its berth, A's first hull does not.
    CHECK(fb.harbor.berth_count > 0 && fa.harbor.berth_count > fb.harbor.berth_count);
    CHECK(fb.harbor.visible[0] && fabsf(fb.harbor.boats[0].position.x - at.x) < 20
        && fabsf(fb.harbor.boats[0].position.z - at.z) < 20);
    CHECK(fabsf(fa.harbor.boats[0].position.x - at.x) > 50
        || fabsf(fa.harbor.boats[0].position.z - at.z) > 50);
    CHECK(fb.harbor.line_count >= 2);
    for (int i = 0; i < 2; ++i)
        CHECK(fabsf(fb.harbor.lines[i].position.x - at.x) < 20
            && fabsf(fb.harbor.lines[i].position.z - at.z) < 20);
    // Vessels: the half-period timetable puts B's first actor elsewhere at the same time.
    CHECK(fa.traffic.vessel_count > 0 && fb.traffic.vessel_count > 0);
    CHECK(memcmp(&fa.traffic, &fb.traffic, sizeof(fa.traffic)) != 0);
    // Gulls: B's one flock of three, lifted over B's own ground (30 m plateau), near its centre.
    CHECK(fb.gull_count == 3 && fa.gull_count != 3);
    for (int i = 0; i < fb.gull_count; ++i)
        CHECK(fb.gulls[i][0].position.y >= 33.99f && fabsf(fb.gulls[i][0].position.x - at.x) < 400
            && fabsf(fb.gulls[i][0].position.z - at.z) < 400);
    // Residents: B's one walker (ten parts, its coat), where B's route is.
    CHECK(fb.scenery_count == 10);
    for (int i = 0; i < fb.scenery_count; ++i)
        CHECK(fabsf(fb.scenery[i].transform.position.x - at.x) < 10
            && fabsf(fb.scenery[i].transform.position.z - (at.z + 8)) < 10);
    CHECK(test_color_equal(fb.scenery[2].color, b_residents[0].coat));
    // Lights, at night and from a camera at B's windows.
    static WaterfrontSceneFrame lit_a, lit_b;
    lit_a = (WaterfrontSceneFrame) { 0 };
    lit_b = (WaterfrontSceneFrame) { 0 };
    CHECK(waterfront_lighting_hour(21, &lit_a.lighting)
        && waterfront_lighting_hour(21, &lit_b.lighting));
    lit_a.camera.position = lit_b.camera.position = b_windows[0].position;
    boat_archipelago_lanterns_evaluate(a, 0, &lit_a);
    boat_archipelago_lanterns_evaluate(&b, 0, &lit_b);
    CHECK(lit_b.scenery_count == 4 && lit_a.scenery_count == (int)a->lantern_count * 4);
    for (int i = 0; i < 4; ++i)
        CHECK(fabsf(lit_b.scenery[i].transform.position.x - b_lanterns[0].position.x) < 3
            && fabsf(lit_b.scenery[i].transform.position.z - b_lanterns[0].position.z) < 3);
    lit_a.scenery_count = lit_b.scenery_count = 0;
    boat_archipelago_windows_evaluate(a, &lit_a);
    boat_archipelago_windows_evaluate(&b, &lit_b);
    CHECK(lit_b.scenery_count == 6);
    CHECK(boat_vec3_equals(lit_b.scenery[0].transform.position, b_windows[0].position));
    CHECK(boat_vec3_equals(lit_b.scenery[3].transform.position, b_windows[1].position));
    for (int i = 0; i < lit_a.scenery_count; ++i)
        CHECK(!boat_vec3_equals(lit_a.scenery[i].transform.position, b_windows[0].position));
    // Optional lists left empty draw nothing (a runtime snapshot may leave them NULL).
    BoatGeneratedWorld bare = b;
    bare.windows = NULL;
    bare.window_count = 0;
    bare.lanterns = NULL;
    bare.lantern_count = 9;
    bare.residents = NULL;
    bare.resident_count = 0;
    bare.moorings = NULL;
    bare.mooring_count = 0;
    static WaterfrontSceneFrame fe;
    fe = (WaterfrontSceneFrame) { 0 };
    boat_archipelago_evaluate(
        &bare, calm, 40, at, (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &fe);
    CHECK(fe.scenery_count == 0 && fe.harbor.line_count == 0);
    CHECK(waterfront_lighting_hour(21, &fe.lighting));
    boat_archipelago_lanterns_evaluate(&bare, 0, &fe);
    boat_archipelago_windows_evaluate(&bare, &fe);
    CHECK(fe.scenery_count == 0);

    // Rendering: its own water surface, baked shore without the river kit, and local life.
    CHECK(boat_water_render_map(&map) == &surface && boat_water_render_map(&plain) == &plain);
    CHECK(boat_scenery_load(&map, PROTEUS_SOURCE_DIR "/assets/geometry/archipelago/scenery.bin"));
    WaterfrontScenery drawn;
    CHECK(waterfront_scenery_init(&drawn, &map));
    CHECK(drawn.ready && drawn.map == &map && !drawn.count && !drawn.boxes && !drawn.river);
    waterfront_scenery_destroy(&drawn);
    // Chart places come from the world's own snapshot: B's two, never Skerry Reach's.
    BoatMinimap chart;
    CHECK(boat_minimap_init(&chart, &test_worlds[WORLD_B].definition));
    const BoatImage *marked
        = boat_minimap_compose(&chart, BOAT_MINIMAP_CHART, NULL, (BoatVec2) { 0, 0 }, 0);
    CHECK(marked);
    BoatImage marked_copy = { 0 };
    CHECK(boat_image_alloc(&marked_copy, marked->width, marked->height));
    memcpy(marked_copy.pixels, marked->pixels,
        (size_t)marked->width * (size_t)marked->height * sizeof(BoatColor));
    for (size_t i = 0; i < b.place_count; ++i) {
        BoatVec2 p = boat_minimap_project(&chart, BOAT_MINIMAP_CHART, b_places[i].position);
        CHECK(test_color_equal(test_image_pixel(&marked_copy, (int)floorf(p.x), (int)floorf(p.y)),
            (BoatColor) { 30, 32, 36, 255 }));
    }
    unsigned foreign = 0;
    for (size_t i = 0; i < a->place_count; ++i) {
        BoatVec2 p = boat_minimap_project(&chart, BOAT_MINIMAP_CHART, a->places[i].position);
        bool covered = false; // By the house or the name of one of B's own, or by the boat.
        for (size_t k = 0; k <= b.place_count; ++k) {
            BoatVec2 own = boat_minimap_project(&chart, BOAT_MINIMAP_CHART,
                k < b.place_count ? b_places[k].position : (BoatVec2) { 0, 0 });
            covered = covered || (fabsf(p.x - own.x) < 24 && fabsf(p.y - own.y) < 18);
        }
        if (covered)
            continue;
        ++foreign;
        CHECK(!test_color_equal(test_image_pixel(&marked_copy, (int)floorf(p.x), (int)floorf(p.y)),
            (BoatColor) { 30, 32, 36, 255 }));
    }
    CHECK(foreign > 0);
    // Zero places, and a count whose array is NULL, mark nothing.
    const BoatArchipelagoPlace *own_places = b.places;
    const size_t own_count = b.place_count;
    b.places = NULL;
    for (int again = 0; again < 2; ++again) {
        b.place_count = again ? 0 : own_count;
        const BoatImage *bare_chart
            = boat_minimap_compose(&chart, BOAT_MINIMAP_CHART, NULL, (BoatVec2) { 0, 0 }, 0);
        CHECK(bare_chart);
        for (size_t i = 0; i < own_count; ++i) {
            BoatVec2 p = boat_minimap_project(&chart, BOAT_MINIMAP_CHART, own_places[i].position);
            CHECK(
                !test_color_equal(test_image_pixel(bare_chart, (int)floorf(p.x), (int)floorf(p.y)),
                    (BoatColor) { 30, 32, 36, 255 }));
        }
    }
    b.places = own_places;
    b.place_count = own_count;
    boat_image_free(&marked_copy);
    boat_minimap_destroy(&chart);
    CHECK(boat_scenery_release(&map));
    BoatPresentation presentation = { 0 };
    BoatViewState view = { .boat = turn[WORLD_B] };
    static WaterfrontSceneFrame frame;
    boat_scene_frame(
        &view, &presentation, &test_worlds[WORLD_B].world, BOAT_CAMERA_DEFAULT, &frame);
    CHECK(frame.traffic.vessel_count > 0 && frame.gull_count > 0);
    boat_scene_frame(
        &view, &presentation, &test_worlds[WORLD_PLAIN].world, BOAT_CAMERA_DEFAULT, &frame);
    CHECK(!frame.traffic.vessel_count && !frame.gull_count);

    for (int i = 0; i < WORLD_COUNT; ++i)
        boat_world_resources_destroy(&test_worlds[i].resources);
    free(life);
    free(triangles);
    free(vertices);
    printf("archipelago_second_world=ok berths=%u\n", checked);
    return 0;
}

static int scenery(void)
{
    const BoatWorldDefinition *location = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    boat_scenery_unload();
    CHECK(!boat_scenery_of(&waterfront_outer_map));
    CHECK(boat_scenery_load_location(location, PROTEUS_SOURCE_DIR "/assets/"));
    const BoatMapDescription *full = boat_scenery_of(location->map);
    CHECK(full && full->mesh && full != location->map);
    CHECK(full->mesh->triangle_count > location->map->mesh->triangle_count);
    CHECK(boat_map_leading_water(full->mesh) == location->map->mesh->triangle_count);
    for (size_t i = location->map->mesh->triangle_count; i < full->bridge_first_triangle; ++i)
        for (int j = 0; j < 3; ++j) {
            BoatVec3 p = full->mesh->vertices[full->mesh->triangles[i].vertices[j]];
            CHECK(boat_generated_ground(&boat_archipelago_world.ground, (BoatVec2) { -p.x, p.z })
                >= p.y - .02f);
        }
    CHECK(!boat_scenery_of(&waterfront_outer_map));
    CHECK(!boat_scenery_of(&waterfront_city_river_map));
    WaterfrontScenery scenery;
    CHECK(waterfront_scenery_init(&scenery, location->map));
    CHECK(!scenery.river && !scenery.ground);
    CHECK(scenery.ready && scenery.tiles.tiles);
    CHECK(!scenery.count && !scenery.boxes && !scenery.bounds);
    BoatMinimap minimap;
    CHECK(boat_minimap_init(&minimap, location));
    const BoatImage *chart
        = boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, location->spawn, 0);
    CHECK(chart && chart->pixels && chart->width > 0 && chart->height > 0);
    CHECK(boat_minimap_compose(&minimap, BOAT_MINIMAP_CORNER, NULL, location->spawn, 0));
    boat_minimap_destroy(&minimap);
    waterfront_scenery_destroy(&scenery);
    printf("archipelago_scenery=ok triangles=%zu bytes=%zu\n", full->mesh->triangle_count,
        boat_scenery_bytes(location->map));
    boat_scenery_unload();
    return 0;
}

int main(void)
{
    CHECK(geometry() == 0);
    CHECK(drive() == 0);
    CHECK(isolation() == 0);
    CHECK(life() == 0);
    CHECK(village_life() == 0);
    CHECK(marina_and_clock() == 0);
    CHECK(lanterns() == 0);
    CHECK(pier_surface() == 0);
    CHECK(house_windows() == 0);
    CHECK(snapshot() == 0);
    CHECK(second_world() == 0);
    CHECK(scenery() == 0);
    puts("boat_archipelago=ok");
    return 0;
}
