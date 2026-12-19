#include "core/waterfront_service.h"

#include "core/boat_clock.h"
#include "core/saltvik.h"

#include <math.h>
#include <string.h>

uint64_t waterfront_service_tick(double time)
{
    if (!(time > 0))
        return 0;
    double scaled = time * (double)BOAT_TICK_HZ;
    if (!isfinite(scaled) || scaled >= 1.8e19)
        return UINT64_MAX;
    // Below 2^52, tick/120 can round one ULP below its integer on multiplication.
    double whole = floor(fabs(scaled) < 0x1p52 ? nextafter(scaled, INFINITY) : scaled);
    return (uint64_t)whole;
}

int waterfront_service_for_route(const BoatSceneDefinition *scene, unsigned actor)
{
    if (!scene || !scene->services_present || actor >= scene->traffic.actor_count)
        return -1;
    for (unsigned i = 0; i < scene->service_count && i < BOAT_SCENE_SERVICES; ++i)
        if (boat_scene_find_route(scene, scene->services[i].route) == (int)actor)
            return (int)i;
    return -1;
}

unsigned waterfront_service_hull_slots(const BoatSceneDefinition *scene)
{
    if (!scene || !scene->berths_present)
        return 0;
    unsigned n = 0;
    for (unsigned i = 0; i < scene->berth_count && i < BOAT_SCENE_BERTHS; ++i)
        n += !scene->berths[i].empty;
    return scene->services_present ? n + scene->vessel_count : n;
}

// The hull and its historical trail must use the same path and departure time.
// NULL denotes a skipped departure, when the resident stays at the berth.
static const BoatRoutePath *resolve(const BoatSceneDefinition *scene, const BoatSceneService *s,
    int route, uint64_t tick, BoatServiceDefinition *def, BoatRoutePath *scratch)
{
    const BoatRoutePath *path = &scene->traffic.actors[route].open_path;
    *def = boat_scene_service_definition(s);
    if (s != saltvik_service(scene))
        return path;
    uint64_t run = boat_service_run_start(def, tick);
    SaltvikTrip trip = scene->saltvik.slots[(run - SALTVIK_DEPART) / SALTVIK_PERIOD];
    if (trip.ground == SALTVIK_NONE)
        return NULL;
    *def = (BoatServiceDefinition) { .kind = BOAT_SERVICE_RESIDENT, .start_tick = run };
    saltvik_path(scratch, path, trip);
    return scratch;
}

// A segment may cross a continuous piece join, but never any dwell, however short.
bool waterfront_service_interval(
    const BoatSceneDefinition *scene, unsigned service, double earlier, double later)
{
    if (!scene || service >= scene->service_count || later < earlier)
        return false;
    const BoatSceneService *s = &scene->services[service];
    int route = boat_scene_find_route(scene, s->route);
    if (route < 0 || earlier < 0)
        return false;
    uint64_t first = waterfront_service_tick(earlier), last = waterfront_service_tick(later);
    BoatServiceDefinition def;
    BoatRoutePath scratch;
    const BoatRoutePath *path = resolve(scene, s, route, first, &def, &scratch);
    if (!path || path->loop || first < def.start_tick)
        return false;
    uint64_t run = boat_service_run_start(&def, first);
    if (run != boat_service_run_start(&def, last))
        return false; // A segment never spans two runs.
    first -= run;
    last -= run;
    uint64_t at = 0;
    for (unsigned i = 0; i < path->count; ++i) {
        const BoatRoutePathPiece *p = &path->pieces[i];
        at += p->kind == BOAT_ROUTE_PATH_LINE ? p->shape.line.duration_ticks
                                              : p->shape.arc.duration_ticks;
        if (p->dwell_ticks && first < at + p->dwell_ticks && last >= at)
            return false;
        at += p->dwell_ticks;
    }
    return last < at;
}

bool waterfront_service_hull(
    const BoatSceneDefinition *scene, unsigned index, double time, WaterfrontServiceHull *hull)
{
    if (!scene || !hull || !scene->services_present || index >= scene->vessel_count
        || index >= BOAT_SCENE_VESSELS)
        return false;
    const BoatSceneVessel *vessel = &scene->vessels[index];
    uint64_t tick = waterfront_service_tick(time);
    for (unsigned i = 0; i < scene->service_count && i < BOAT_SCENE_SERVICES; ++i) {
        const BoatSceneService *s = &scene->services[i];
        int route = boat_scene_find_route(scene, s->route);
        const BoatSceneBerth *berth = boat_scene_find_berth(scene, s->berth);
        if (strncmp(s->vessel, vessel->id, BOAT_SCENE_TEXT) || route < 0 || !berth)
            continue;
        BoatServiceDefinition def;
        BoatRoutePath scratch;
        const BoatRoutePath *path = resolve(scene, s, route, tick, &def, &scratch);
        BoatServiceState state = { .owner = BOAT_OWNER_MOORED };
        BoatRoutePose pose = { berth->x, berth->z, berth->heading, 0 };
        double yaw = 0;
        if (path && !boat_service_motion(&def, path, tick, &state, &pose, &yaw))
            continue;
        float heading = (float)pose.heading, speed = (float)pose.speed;
        *hull = (WaterfrontServiceHull) { .present = true,
            .owner = state.owner,
            .service = i,
            .berth = state.owner == BOAT_OWNER_MOORED ? boat_scene_service_stop_berth(s, state.stop)
                                                      : s->berth,
            .position = { (float)-pose.x, 0, (float)pose.z },
            .velocity = { -sinf(heading) * speed, 0, -cosf(heading) * speed },
            .heading = heading,
            .yaw_rate = (float)yaw,
            .spec = boat_scene_vessel_resolve(vessel),
            .recipe = vessel->recipe };
        if (state.owner == BOAT_OWNER_MOORED) // Exactly the berth pose; no residual motion.
            hull->velocity = (BoatVec3) { 0 }, hull->yaw_rate = 0;
        return true;
    }
    return false;
}
