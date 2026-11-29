// G4a: multi-stop visitor services: stop ownership at exact ticks, per-stop berth poses, seeks and
// resets (the state is a pure function of the tick), repeats, berth reservations and the scene
// definition's checks. Virtual ticks only.
#include "core/boat_clock.h"
#include "core/boat_location.h"
#include "core/boat_room_definition.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_service.h"

#include <limits.h>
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

#define LEG 4800u // Ticks of each 100 m leg (2.5 m/s).

static BoatRoutePathPiece leg(double z0, double z1, uint64_t dwell)
{
    BoatRoutePathPiece p = { .kind = BOAT_ROUTE_PATH_LINE, .dwell_ticks = dwell };
    p.shape.line = (BoatRouteLeg) { 0, z0, 0, z1, LEG, BOAT_TICK_SECONDS, 6, 4 };
    return p;
}

// Down the line x = 0 heading north (path heading 0): stays of 240, 120 and 360 ticks at z = -200,
// -300 and -400 (pieces 0, 1 and 2).
static BoatRoutePath ferry_path(void)
{
    BoatRoutePath path = { .count = 3 };
    path.pieces[0] = leg(-100, -200, 240);
    path.pieces[1] = leg(-200, -300, 120);
    path.pieces[2] = leg(-300, -400, 360);
    return path;
}

static BoatServiceDefinition ferry(uint64_t start)
{
    return (BoatServiceDefinition) { BOAT_SERVICE_VISITOR, start, 0, 0, 0, 2, { 1, 2 } };
}

static void add_route(BoatSceneDefinition *scene, const char *id, const BoatRoutePath *path)
{
    WaterfrontRouteActor *a = &scene->traffic.actors[scene->traffic.actor_count++];
    uint64_t ticks = 0;
    boat_route_path_validate(path, &ticks);
    memset(a, 0, sizeof(*a));
    strcpy(a->id, id);
    a->shape = WATERFRONT_ROUTE_OPEN_PATH;
    a->recipe = WATERFRONT_CRAFT_RUNABOUT;
    a->retain = 0xff;
    a->speed = 5;
    a->accel = 1;
    a->period = (double)ticks * BOAT_TICK_SECONDS;
    a->open_path = *path;
    scene->traffic_present = true;
}

static void add_service(BoatSceneDefinition *scene, const char *id, const char *vessel,
    const char *berth, const char *route, unsigned dock, uint32_t start)
{
    BoatSceneService *s = &scene->services[scene->service_count++];
    memset(s, 0, sizeof(*s));
    strcpy(s->id, id);
    strcpy(s->vessel, vessel);
    strcpy(s->berth, berth);
    strcpy(s->route, route);
    s->kind = BOAT_SERVICE_VISITOR;
    s->dock_piece = dock;
    s->start_tick = start;
}

static BoatSceneDefinition *base_scene(void)
{
    static BoatSceneDefinition scene;
    memset(&scene, 0, sizeof(scene));
    scene.version = BOAT_SCENE_VERSION;
    scene.entrance_present = true;
    scene.entrance_width = 10;
    scene.berths_present = true;
    scene.berth_count = 3;
    const char *ids[3] = { "quay_a", "quay_b", "quay_c" };
    for (unsigned i = 0; i < 3; ++i) {
        strcpy(scene.berths[i].id, ids[i]);
        scene.berths[i].recipe = BOAT_SCENE_BERTH_RUNABOUT;
        scene.berths[i].z = -200.0f - 100.0f * (float)i;
        scene.berths[i].empty = true;
    }
    scene.services_present = true;
    scene.vessel_count = 2;
    for (unsigned i = 0; i < 2; ++i) {
        strcpy(scene.vessels[i].id, i ? "tender" : "ferry");
        scene.vessels[i].recipe = BOAT_SCENE_BERTH_RUNABOUT;
        strcpy(scene.vessels[i].appearance.name, i ? "TENDER" : "FERRY");
    }
    BoatRoutePath path = ferry_path();
    add_route(&scene, "round", &path);
    add_service(&scene, "calls", "ferry", "quay_a", "round", 0, 120);
    BoatSceneService *s = &scene.services[0];
    s->later_count = 2;
    strcpy(s->later[0].berth, "quay_b");
    s->later[0].dock_piece = 1;
    strcpy(s->later[1].berth, "quay_c");
    s->later[1].dock_piece = 2;
    return &scene;
}

static bool rejects(BoatSceneDefinition *scene, const char *field)
{
    BoatSceneDiagnostic d;
    return !boat_scene_validate(scene, &d) && strstr(d.field, field) != NULL;
}

static int service_level(void)
{
    BoatRoutePath path = ferry_path();
    uint64_t total;
    CHECK(boat_route_path_validate(&path, &total) && total == 3 * LEG + 240 + 120 + 360);
    BoatServiceDefinition def = ferry(1000);
    CHECK(boat_service_stop_count(&def) == 3);
    CHECK(boat_service_stop_piece(&def, 0) == 0 && boat_service_stop_piece(&def, 1) == 1
        && boat_service_stop_piece(&def, 2) == 2 && boat_service_stop_piece(&def, 3) == UINT_MAX);
    // Each call's own berth pose; a stop checked against the wrong berth is a dock fault.
    for (unsigned k = 0; k < 3; ++k) {
        BoatServiceBerthPose berth = { 0, -200.0 - 100.0 * k, 0 };
        CHECK(boat_service_validate_stop(&def, &path, k, berth, NULL) == BOAT_SERVICE_OK);
        BoatServiceBerthPose off = { 0, -200.0 - 100.0 * ((k + 1) % 3), 0 };
        BoatRoutePose got;
        CHECK(boat_service_validate_stop(&def, &path, k, off, &got) == BOAT_SERVICE_FAULT_DOCK);
        CHECK(fabs(got.z - berth.z) < 0.01);
    }
    CHECK(boat_service_validate(&def, &path, (BoatServiceBerthPose) { 0, -200, 0 }, NULL)
        == BOAT_SERVICE_OK);
    CHECK(boat_service_validate_stop(&def, &path, 3, (BoatServiceBerthPose) { 0 }, NULL)
        == BOAT_SERVICE_FAULT_STOPS);
    // Shape faults: not increasing, past the last piece's dwell, a resident's stops, too many.
    BoatServiceDefinition bad = def;
    bad.later_docks[0] = 0;
    CHECK(boat_service_validate(&bad, &path, (BoatServiceBerthPose) { 0, -200, 0 }, NULL)
        == BOAT_SERVICE_FAULT_STOPS);
    bad = def;
    bad.later_docks[1] = 1;
    CHECK(boat_service_validate(&bad, &path, (BoatServiceBerthPose) { 0, -200, 0 }, NULL)
        == BOAT_SERVICE_FAULT_STOPS);
    bad = def;
    bad.kind = BOAT_SERVICE_RESIDENT;
    CHECK(boat_service_validate(&bad, &path, (BoatServiceBerthPose) { 0, -200, 0 }, NULL)
        == BOAT_SERVICE_FAULT_STOPS);
    bad = def;
    bad.later_count = BOAT_SERVICE_MAX_STOPS;
    CHECK(boat_service_validate(&bad, &path, (BoatServiceBerthPose) { 0, -200, 0 }, NULL)
        == BOAT_SERVICE_FAULT_STOPS);
    BoatServiceState s;
    CHECK(!boat_service_state(&bad, &path, 1000, &s));
    bad = def;
    BoatRoutePath no_dwell = path;
    no_dwell.pieces[1].dwell_ticks = 0;
    CHECK(boat_service_validate_stop(&bad, &no_dwell, 1, (BoatServiceBerthPose) { 0, -300, 0 }, NULL)
        == BOAT_SERVICE_FAULT_DWELL);
    CHECK(!boat_service_state(&bad, &no_dwell, 1000, &s)); // Nothing evaluates without every dwell.

    // Ownership at the exact edges of every stay.
    uint64_t begin[3] = { LEG, 2 * LEG + 240, 3 * LEG + 240 + 120 }, dwell[3] = { 240, 120, 360 };
    CHECK(boat_service_state(&def, &path, 999, &s) && s.owner == BOAT_OWNER_ABSENT);
    CHECK(boat_service_state(&def, &path, 1000, &s) && s.owner == BOAT_OWNER_TRAVELLING);
    for (unsigned k = 0; k < 3; ++k) {
        CHECK(boat_service_state(&def, &path, 1000 + begin[k] - 1, &s)
            && s.owner == BOAT_OWNER_TRAVELLING);
        CHECK(boat_service_state(&def, &path, 1000 + begin[k], &s) && s.owner == BOAT_OWNER_MOORED
            && s.stop == k && s.path_tick == begin[k]);
        CHECK(boat_service_state(&def, &path, 1000 + begin[k] + dwell[k] - 1, &s)
            && s.owner == BOAT_OWNER_MOORED && s.stop == k);
        BoatRoutePose pose;
        CHECK(boat_service_pose(&def, &path, 1000 + begin[k] + dwell[k] / 2, &pose, NULL)
            && fabs(pose.z - (-200.0 - 100.0 * k)) < 0.01 && fabs(pose.heading) < 0.001);
    }
    CHECK(boat_service_state(&def, &path, 1000 + begin[1] + 120, &s)
        && s.owner == BOAT_OWNER_TRAVELLING && s.stop == 0);
    CHECK(boat_service_state(&def, &path, 1000 + total - 1, &s) && s.owner == BOAT_OWNER_MOORED
        && s.stop == 2);
    CHECK(boat_service_state(&def, &path, 1000 + total, &s) && s.owner == BOAT_OWNER_ABSENT);

    // Seek and reset: the state is a pure function of the tick, whatever order it is asked in.
    BoatServiceDefinition again = def;
    uint64_t period = total + 600;
    again.repeat_ticks = period;
    again.runs = 3;
    uint64_t seeks[] = { 1000 + 2 * period + begin[2] + 5, 1000, 1000 + period + begin[1] + 7,
        1000 + begin[0] + 1, 1000 + 2 * period + total + 9, 1000 + period + 5, 999 };
    BoatServiceState first[7];
    for (unsigned i = 0; i < 7; ++i)
        CHECK(boat_service_state(&again, &path, seeks[i], &first[i]));
    for (unsigned i = 7; i-- > 0;) {
        BoatServiceState second;
        CHECK(boat_service_state(&again, &path, seeks[i], &second));
        CHECK(second.owner == first[i].owner && second.path_tick == first[i].path_tick
            && second.stop == first[i].stop);
    }
    CHECK(first[0].owner == BOAT_OWNER_MOORED && first[0].stop == 2);
    CHECK(first[2].owner == BOAT_OWNER_MOORED && first[2].stop == 1);
    CHECK(first[4].owner == BOAT_OWNER_ABSENT && first[6].owner == BOAT_OWNER_ABSENT);
    // The same window of the next run stays a stay of the same stop; the gap between runs is empty.
    CHECK(boat_service_state(&again, &path, 1000 + total + 1, &s) && s.owner == BOAT_OWNER_ABSENT);
    uint64_t a0, a1;
    CHECK(boat_service_reservation(&again, &path, &a0, &a1) && a0 == 1000
        && a1 == 1000 + 2 * period + total);
    // Overlap: another visitor window is clear only after the last run ends; compare exactly.
    BoatServiceDefinition other = { BOAT_SERVICE_VISITOR, 1000 + total, 1, 0, 0, 0, { 0 } };
    CHECK(!boat_service_reservations_overlap(&def, &path, &other, &path));
    other.start_tick = 1000 + total - 1;
    CHECK(boat_service_reservations_overlap(&def, &path, &other, &path));
    return 0;
}

static int scene_level(void)
{
    BoatSceneDiagnostic d;
    BoatSceneDefinition *scene = base_scene();
    if (!boat_scene_validate(scene, &d)) {
        fprintf(stderr, "base: %s %s\n", d.field, d.message);
        return 1;
    }
    uint64_t digest = boat_scene_digest(scene);
    CHECK(!strcmp(boat_scene_service_stop_berth(&scene->services[0], 0), "quay_a")
        && !strcmp(boat_scene_service_stop_berth(&scene->services[0], 2), "quay_c")
        && !boat_scene_service_stop_berth(&scene->services[0], 3));
    // The moored berth follows the stop (and the hull is one owner at every tick).
    static const char *const expect[3] = { "quay_a", "quay_b", "quay_c" };
    uint64_t begin[3] = { LEG, 2 * LEG + 240, 3 * LEG + 240 + 120 };
    for (unsigned k = 0; k < 3; ++k) {
        WaterfrontServiceHull hull;
        double at = (double)(120 + begin[k] + 3) * BOAT_TICK_SECONDS;
        CHECK(waterfront_service_hull(scene, 0, at, &hull) && hull.owner == BOAT_OWNER_MOORED
            && !strcmp(hull.berth, expect[k]) && fabsf(hull.position.z - (-200.0f - 100.0f * k)) < .01f);
        CHECK(!waterfront_service_hull(scene, 1, at, &hull)); // The other vessel is never drawn.
        at = (double)(120 + begin[k] - 50) * BOAT_TICK_SECONDS;
        CHECK(waterfront_service_hull(scene, 0, at, &hull) && hull.owner == BOAT_OWNER_TRAVELLING);
    }
    CHECK(waterfront_service_for_route(scene, 0) == 0);
    // The room definition carries every later call and the repeat, byte for byte.
    BoatSceneService *calls = &scene->services[0];
    calls->repeat_ticks = 40000;
    calls->runs = 4;
    CHECK(boat_scene_validate(scene, &d));
    static BoatRoomDefinition room, back;
    static uint8_t bytes[BOAT_ROOM_BYTES_MAX];
    room = (BoatRoomDefinition) { .version = BOAT_ROOM_VERSION,
        .mode = BOAT_ROOM_MODE_FREE,
        .location = (unsigned char)boat_location_find("outer")->id,
        .has_scene = true,
        .scene = *scene };
    strcpy(room.id, "t");
    strcpy(room.name, "T");
    BoatRoomDiagnostic rd;
    size_t size = boat_room_definition_encode(&room, bytes, sizeof(bytes));
    CHECK(size > 0 && boat_room_definition_decode(bytes, size, &back, &rd));
    CHECK(boat_scene_digest(&back.scene) == boat_scene_digest(scene));
    CHECK(back.scene.services[0].later_count == 2 && back.scene.services[0].runs == 4
        && back.scene.services[0].repeat_ticks == 40000
        && !strcmp(back.scene.services[0].later[1].berth, "quay_c")
        && back.scene.services[0].later[1].dock_piece == 2);
    calls->repeat_ticks = 0;
    calls->runs = 0;
    digest = boat_scene_digest(scene);
    // Digest sees the later calls; a clean change of one stop's berth or piece is a schedule change.
    BoatSceneDefinition *s = base_scene();
    strcpy(s->services[0].later[1].berth, "quay_b");
    CHECK(boat_scene_digest(s) != digest);
    s = base_scene();
    s->services[0].later_count = 1;
    CHECK(boat_scene_validate(s, &d) && boat_scene_digest(s) != digest);

    // Per-stop checks.
    s = base_scene();
    strcpy(s->services[0].later[1].berth, "nowhere");
    CHECK(rejects(s, "stops"));
    s = base_scene();
    s->berths[2].empty = false; // A static hull holds the third stop.
    CHECK(rejects(s, "stops"));
    s = base_scene();
    s->berths[1].z = -290; // Pose off the path's dock at the second stop.
    CHECK(rejects(s, "route"));
    s = base_scene();
    s->services[0].later[1].dock_piece = 1; // Not increasing.
    CHECK(rejects(s, "stops"));
    s = base_scene();
    s->services[0].kind = BOAT_SERVICE_RESIDENT; // A resident takes no stops.
    CHECK(rejects(s, "stops"));
    s = base_scene();
    s->services[0].later_count = BOAT_SERVICE_MAX_STOPS;
    CHECK(rejects(s, "stops"));

    // Reservations: a second craft may call at the middle berth only when its window is clear of
    // the ferry's whole run; an overlap fails by name, and an adjoining window is fine.
    uint64_t total;
    BoatRoutePath path = ferry_path();
    boat_route_path_validate(&path, &total);
    s = base_scene();
    add_route(s, "second", &path);
    add_service(s, "other", "tender", "quay_b", "second", 1, 120 + (uint32_t)total - 1);
    CHECK(rejects(s, "berth"));
    s = base_scene();
    add_route(s, "second", &path);
    add_service(s, "other", "tender", "quay_b", "second", 1, 120 + (uint32_t)total);
    CHECK(boat_scene_validate(s, &d));
    // The same vessel on overlapping services is refused too.
    s = base_scene();
    add_route(s, "second", &path);
    add_service(s, "other", "ferry", "quay_b", "second", 1, 120 + (uint32_t)total - 1);
    CHECK(!boat_scene_validate(s, &d));
    return 0;
}

int main(void)
{
    int failed = service_level();
    return failed ? failed : scene_level();
}
