/* G1b-3: the coast-atlas pilot bake (PROTEUS_ARCHIPELAGO_BAKE_DIR) keeps its voyages honest:
 * hull-clear berths and paths, service validation at every berth pose, one owner per hull,
 * non-overlapping berth reservations, seek consistency, separation between the scheduled craft
 * and a spawn that faces the village. Virtual clock only: ticks are evaluated directly.
 * G5g: hull-in-water for berths and voyage samples, and the 6 m shore clearance of open legs, are
 * rules of scenery/boat_world_check.h (the same function every generated world passes), run here
 * first; this validator keeps the rest of the voyage rules and takes the world it checks. */
#include "core/boat.h"
#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_map.h"
#include "core/boat_scene_definition.h"
#include "core/boat_service.h"
#include "core/boat_world.h"
#include "core/waterfront_flock.h"
#include "core/waterfront_route.h"
#include "core/waterfront_service.h"
#include "scenery/boat_world_check.h"
#include "support/boat_test_world_check.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int voyages(const BoatSceneDefinition *scene)
{
    CHECK(scene->services_present && scene->service_count >= 3 && scene->vessel_count == scene->service_count);
    WaterfrontRouteDiagnostic route_diagnostic;
    if (!waterfront_route_validate(&scene->traffic, &route_diagnostic)) {
        fprintf(stderr, "traffic: %s: %s\n", route_diagnostic.field, route_diagnostic.message);
        return 1;
    }
    WaterfrontFlockDiagnostic flock_diagnostic;
    if (!waterfront_flock_validate(&scene->gulls, &flock_diagnostic)) {
        fprintf(stderr, "gulls: %s\n", flock_diagnostic.message);
        return 1;
    }
    CHECK(scene->gulls.flock_count >= 3);
    BoatServiceDefinition defs[BOAT_SCENE_SERVICES];
    const BoatRoutePath *paths[BOAT_SCENE_SERVICES];
    uint64_t horizon = 0;
    unsigned max_pieces = 0, most_stops = 0;
    for (unsigned i = 0; i < scene->service_count; ++i) {
        const BoatSceneService *s = &scene->services[i];
        const BoatSceneBerth *berth = boat_scene_find_berth(scene, s->berth);
        int route = boat_scene_find_route(scene, s->route);
        const BoatSceneVessel *vessel = boat_scene_find_vessel(scene, s->vessel);
        CHECK(berth && berth->empty && route >= 0 && vessel);
        CHECK(scene->traffic.actors[route].shape == WATERFRONT_ROUTE_OPEN_PATH);
        paths[i] = &scene->traffic.actors[route].open_path;
        defs[i] = boat_scene_service_definition(s);
        most_stops = s->later_count + 1 > most_stops ? s->later_count + 1 : most_stops;
        BoatServiceBerthPose pose = { berth->x, berth->z, berth->heading };
        BoatRoutePose got = { 0 };
        if (boat_service_validate(&defs[i], paths[i], pose, &got) != BOAT_SERVICE_OK) {
            fprintf(stderr, "service %s: path pose (%g,%g,%g) vs berth (%g,%g,%g)\n", s->id, got.x,
                got.z, got.heading, pose.x, pose.z, pose.heading);
            return 1;
        }
        BoatModelSpec hull = boat_scene_vessel_resolve(vessel);
        // Every call of a multi-stop run docks exactly at its own empty berth.
        for (unsigned k = 0; k <= s->later_count; ++k) {
            const BoatSceneBerth *stop = boat_scene_find_berth(scene, boat_scene_service_stop_berth(s, k));
            CHECK(stop && stop->empty);
            BoatModelSpec slot = boat_scene_berth_resolve(stop);
            CHECK(hull.length <= slot.length + .001f && hull.beam <= slot.beam + .001f);
            BoatServiceBerthPose stop_pose = { stop->x, stop->z, stop->heading };
            BoatRoutePose off = { 0 };
            if (k && boat_service_validate_stop(&defs[i], paths[i], k, stop_pose, &off) != BOAT_SERVICE_OK) {
                fprintf(stderr, "service %s stop %u: path pose (%g,%g,%g)\n", s->id, k, off.x, off.z, off.heading);
                return 1;
            }
        }
        max_pieces = paths[i]->count > max_pieces ? paths[i]->count : max_pieces;
        uint64_t total;
        CHECK(boat_route_path_validate(paths[i], &total));
        uint64_t last
            = s->start_tick + (s->runs > 1 ? (uint64_t)(s->runs - 1) * s->repeat_ticks : 0);
        horizon = last + total > horizon ? last + total : horizon;
    }
    // Berth reservations never overlap; a vessel is owned by one service at a time.
    for (unsigned i = 0; i < scene->service_count; ++i)
        for (unsigned j = i + 1; j < scene->service_count; ++j) {
            const BoatSceneService *a = &scene->services[i], *b = &scene->services[j];
            bool overlap
                = boat_service_reservations_overlap(&defs[i], paths[i], &defs[j], paths[j]);
            for (unsigned x = 0; x <= a->later_count; ++x)
                for (unsigned y = 0; y <= b->later_count; ++y)
                    if (!strcmp(boat_scene_service_stop_berth(a, x),
                            boat_scene_service_stop_berth(b, y)))
                        CHECK(!overlap);
        }
    for (uint64_t t = 0; t < horizon; t += 120) {
        for (unsigned v = 0; v < scene->vessel_count; ++v) {
            unsigned present = 0;
            bool resident = false;
            for (unsigned i = 0; i < scene->service_count; ++i) {
                if (strcmp(scene->services[i].vessel, scene->vessels[v].id))
                    continue;
                BoatServiceState state;
                CHECK(boat_service_state(&defs[i], paths[i], t, &state));
                present += state.owner != BOAT_OWNER_ABSENT;
                resident |= scene->services[i].kind == BOAT_SERVICE_RESIDENT;
            }
            // A resident craft is always somewhere (berth or sea); a visitor is absent between runs.
            if (present > 1 || (resident && present != 1)) {
                fprintf(stderr, "vessel %s has %u owners at tick %llu\n", scene->vessels[v].id,
                    present, (unsigned long long)t);
                return 1;
            }
        }
    }
    // Seeks: hulls are a pure function of the time, forward or backward.
    enum { SEEKS = 300 };
    static WaterfrontServiceHull forward[SEEKS][BOAT_SCENE_VESSELS];
    for (int k = 0; k < SEEKS; ++k)
        for (unsigned v = 0; v < scene->vessel_count; ++v) {
            forward[k][v].present = false;
            waterfront_service_hull(scene, v, k * 17.3, &forward[k][v]);
        }
    for (int k = SEEKS - 1; k >= 0; --k)
        for (unsigned v = 0; v < scene->vessel_count; ++v) {
            WaterfrontServiceHull again = { 0 };
            bool present = waterfront_service_hull(scene, v, k * 17.3, &again);
            CHECK(present == forward[k][v].present);
            CHECK(!present
                || (again.position.x == forward[k][v].position.x
                    && again.position.z == forward[k][v].position.z
                    && again.heading == forward[k][v].heading));
        }
    // Separation between the scheduled craft over two periods, all from the one hull query.
    double closest = 1e9;
    uint64_t period = scene->services[0].repeat_ticks;
    CHECK(period > 0);
    for (uint64_t t = 0; t < 2 * period; t += 120) {
        WaterfrontServiceHull hull[BOAT_SCENE_VESSELS];
        bool present[BOAT_SCENE_VESSELS];
        for (unsigned v = 0; v < scene->vessel_count; ++v) {
            hull[v] = (WaterfrontServiceHull) { 0 };
            present[v] = waterfront_service_hull(scene, v, boat_tick_seconds(t), &hull[v]);
            // A resident at rest in its berth is not compared (hull sweeps keep passing craft off it).
            if (present[v] && hull[v].owner != BOAT_OWNER_TRAVELLING
                && scene->services[hull[v].service].kind == BOAT_SERVICE_RESIDENT)
                present[v] = false;
        }
        for (unsigned a = 0; a < scene->vessel_count; ++a)
            for (unsigned b = a + 1; b < scene->vessel_count; ++b) {
                if (!present[a] || !present[b])
                    continue;
                double d = hypot(hull[a].position.x - hull[b].position.x,
                    hull[a].position.z - hull[b].position.z);
                closest = d < closest ? d : closest;
            }
    }
    CHECK(closest > 100);
    CHECK(most_stops >= 2); // The ferry calls at two or more places in one run.
    printf("voyages stops=%u services=%u max_pieces=%u period=%.0fs closest=%.0fm horizon=%.1fh\n",
        most_stops, scene->service_count, max_pieces, boat_tick_seconds(period), closest,
        boat_tick_seconds(horizon) / 3600);
    return 0;
}

static int spawn_faces_village(const BoatMap *map, const BoatGeneratedWorld *world)
{
    float heading = world->spawn_heading;
    Vector2 at = world->spawn;
    CHECK(boat_map_water(map, at, 10));
    Vector2 forward = { sinf(heading), -cosf(heading) };
    int run = 0;
    while (run < 400
        && boat_map_water(map, (Vector2) { at.x + forward.x * run, at.y + forward.y * run }, 4))
        run += 2;
    // The village is dead ahead and the open run reaches at least 60 m (the shore ends it).
    const BoatArchipelagoPlace *places = world->places;
    CHECK(world->place_count > 0);
    Vector2 to = { places[0].position.x - at.x, places[0].position.y - at.y };
    CHECK(to.x * forward.x + to.y * forward.y > 0);
    CHECK(run >= 60);
    return 0;
}

// One world: the shared agreement check first, then this validator's own voyage rules.
static int validate_world(const BoatWorldResources *resources)
{
    const BoatGeneratedWorld *world = resources->map.description->generated;
    CHECK(world);
    BoatWorldViolation violations[32];
    size_t found = boat_world_check(&(BoatWorldCheckInput) { .resources = resources }, violations,
        sizeof(violations) / sizeof(*violations));
    test_world_check_print("pilot", violations, found < 32 ? found : 32);
    CHECK(found == 0);
    CHECK(voyages(world->life) == 0);
    CHECK(spawn_faces_village(&resources->map, world) == 0);
    return 0;
}

int main(void)
{
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location(BOAT_LOCATION_ARCHIPELAGO)));
    int result = validate_world(&resources);
    boat_world_resources_destroy(&resources);
    if (result)
        return result;
    puts("boat_archipelago_pilot=ok");
    return 0;
}
