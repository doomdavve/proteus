#include "scenery/boat_world_check.h"
#include "core/boat_route_path.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_route.h"
#include "core/waterfront_service.h"
#include "core/waterfront_traffic.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    BoatWorldViolation *out;
    size_t capacity, count;
    BoatWork *work;
    const char *stage; // Which part of the check is spending.
} Report;

// Work units of what costs more than looking at one triangle.
enum {
    LOOK_UNITS = 4, // One triangle or edge a water query may inspect, wherever it is in memory.
    PIECE_UNITS = 32, // Judging or finding one path piece, at both its ends.
    BYTE_UNITS = 1, // Hashing one byte of the route definition.
    MOTION_UNITS = 64, // One hull's pose, contact and names.
    BERTH_UNITS = 64, // One berth's contact envelope.
    NEAR_UNITS = 4, // One triangle against a deck triangle's bounds,
    OVERLAP_UNITS = 32 // and against the triangle itself.
};

static void fail(Report *r, const char *check, const char *item, const char *format, ...)
{
    if (r->count < r->capacity && r->out) {
        BoatWorldViolation *v = &r->out[r->count];
        v->check = check;
        snprintf(v->item, sizeof(v->item), "%s", item ? item : "");
        va_list args;
        va_start(args, format);
        vsnprintf(v->text, sizeof(v->text), format, args);
        va_end(args);
    }
    ++r->count;
}

// Spend UNITS before doing them; false: stop, the budget is over.
static bool spend(Report *r, const char *item, uint64_t units)
{
    return boat_work_spend(r->work, units, r->stage, item);
}

static bool finite3(BoatVec3 v) { return isfinite(v.x) && isfinite(v.y) && isfinite(v.z); }

// ---------------------------------------------------------------------------------------------
// Fingerprints.

static uint64_t hash_float(uint64_t hash, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    for (int i = 0; i < 4; ++i) {
        hash ^= (bits >> (8 * i)) & 0xff;
        hash *= 1099511628211ull;
    }
    return hash;
}

static void fingerprint_add(BoatWaterFingerprint *fp, float x, float y, float z)
{
    fp->hash = hash_float(hash_float(hash_float(fp->hash, x), y), z);
    fp->finite = fp->finite && isfinite(x) && isfinite(y) && isfinite(z);
    fp->min = (BoatVec3) { fminf(fp->min.x, x), fminf(fp->min.y, y), fminf(fp->min.z, z) };
    fp->max = (BoatVec3) { fmaxf(fp->max.x, x), fmaxf(fp->max.y, y), fmaxf(fp->max.z, z) };
}

static BoatWaterFingerprint fingerprint_start(void)
{
    return (BoatWaterFingerprint) { .min = { INFINITY, INFINITY, INFINITY },
        .max = { -INFINITY, -INFINITY, -INFINITY },
        .hash = 14695981039346656037ull,
        .finite = true };
}

BoatWaterFingerprint boat_water_fingerprint(const Mesh3D *mesh, size_t count)
{
    BoatWaterFingerprint fp = fingerprint_start();
    if (!mesh)
        return fp;
    count = count < mesh->triangle_count ? count : mesh->triangle_count;
    for (size_t i = 0; i < count; ++i) {
        for (int j = 0; j < 3; ++j) {
            BoatVec3 v = mesh->vertices[mesh->triangles[i].vertices[j]];
            fingerprint_add(&fp, v.x, v.y, v.z);
        }
        ++fp.triangles;
    }
    return fp;
}

BoatWaterFingerprint boat_water_fingerprint_positions(const float *xyz, size_t triangles)
{
    BoatWaterFingerprint fp = fingerprint_start();
    for (size_t i = 0; xyz && i < triangles; ++i) {
        for (int j = 0; j < 3; ++j)
            fingerprint_add(&fp, xyz[(i * 3 + (size_t)j) * 3], xyz[(i * 3 + (size_t)j) * 3 + 1],
                xyz[(i * 3 + (size_t)j) * 3 + 2]);
        ++fp.triangles;
    }
    return fp;
}

static bool same_bounds(const BoatWaterFingerprint *a, const BoatWaterFingerprint *b)
{
    return a->min.x == b->min.x && a->min.y == b->min.y && a->min.z == b->min.z
        && a->max.x == b->max.x && a->max.y == b->max.y && a->max.z == b->max.z;
}

// Whether WHAT's first triangles equal WANT's: count, bounds and hash.
static void compare_water(Report *r, const char *prefix, const char *what,
    const BoatWaterFingerprint *got, const BoatWaterFingerprint *want)
{
    if (!got->finite)
        fail(r, "water_finite", what, "%s has a vertex that is not finite", prefix);
    if (got->triangles != want->triangles)
        fail(r, "water_count", what, "%s has %zu triangles, collision water %zu (%+lld)", prefix,
            got->triangles, want->triangles,
            (long long)got->triangles - (long long)want->triangles);
    else if (got->finite && want->finite && !same_bounds(got, want))
        fail(r, "water_bounds", what,
            "%s spans (%g,%g,%g)..(%g,%g,%g), collision water (%g,%g,%g)..(%g,%g,%g)", prefix,
            got->min.x, got->min.y, got->min.z, got->max.x, got->max.y, got->max.z, want->min.x,
            want->min.y, want->min.z, want->max.x, want->max.y, want->max.z);
    else if (got->hash != want->hash)
        fail(r, "water_hash", what, "%s vertex hash %016llx, collision water %016llx", prefix,
            (unsigned long long)got->hash, (unsigned long long)want->hash);
}

// ---------------------------------------------------------------------------------------------
// Bounds: the extent of what is drawn, in renderer coordinates (simulation X is reflected).

typedef struct {
    BoatVec3 min, max;
    bool any;
} Bounds;

static void bounds_mesh(Bounds *b, const Mesh3D *mesh)
{
    for (size_t i = 0; mesh && i < mesh->triangle_count; ++i)
        for (int j = 0; j < 3; ++j) {
            BoatVec3 v = mesh->vertices[mesh->triangles[i].vertices[j]];
            if (!finite3(v))
                continue;
            b->min = b->any
                ? (BoatVec3) { fminf(b->min.x, v.x), fminf(b->min.y, v.y), fminf(b->min.z, v.z) }
                : v;
            b->max = b->any
                ? (BoatVec3) { fmaxf(b->max.x, v.x), fmaxf(b->max.y, v.y), fmaxf(b->max.z, v.z) }
                : v;
            b->any = true;
        }
}

static bool inside(const Bounds *b, float x, float z)
{
    return !b->any
        || (x >= b->min.x - BOAT_WORLD_BOUNDS_MARGIN && x <= b->max.x + BOAT_WORLD_BOUNDS_MARGIN
            && z >= b->min.z - BOAT_WORLD_BOUNDS_MARGIN
            && z <= b->max.z + BOAT_WORLD_BOUNDS_MARGIN);
}

// A renderer-space point must be finite and over the map.
static void point_in_map(
    Report *r, const char *check, const char *item, const Bounds *b, BoatVec3 p)
{
    if (!finite3(p))
        fail(r, check, item, "(%g,%g,%g) is not finite", p.x, p.y, p.z);
    else if (!inside(b, p.x, p.z))
        fail(r, check, item, "(%g,%g) lies outside the map (%g..%g, %g..%g)", p.x, p.z, b->min.x,
            b->max.x, b->min.z, b->max.z);
}

// ---------------------------------------------------------------------------------------------
// Water queries.

// Spend what boat_map_water would cost at P.
static bool spend_query(
    Report *r, const BoatMap *map, const char *item, BoatVec2 p, float clearance)
{
    return !r->work || spend(r, item, 1 + LOOK_UNITS * boat_map_water_bound(map, p, clearance));
}

// Whether P is water. True also when the budget is over, which then ends the check.
static bool is_water(Report *r, const BoatMap *map, const char *item, BoatVec2 p, float clearance)
{
    if (!spend_query(r, map, item, p, clearance))
        return true;
    return boat_map_water(map, p, clearance);
}

// Hull samples (a 5 x 3 grid) in simulation X/Z for a hull at X,Z with path heading H: forward is
// (sin h, -cos h) and right is (cos h, sin h). Returns the first sample that is not water.
static bool hull_dry(Report *r, const char *item, const BoatMap *map, double x, double z, double h,
    BoatModelSpec spec, BoatVec2 *dry)
{
    double fx = sin(h), fz = -cos(h), rx = cos(h), rz = sin(h);
    for (int i = -2; i <= 2; ++i)
        for (int j = -1; j <= 1; ++j) {
            double a = i * spec.length * .25, b = j * spec.beam * .5;
            BoatVec2 p = { (float)(x + fx * a + rx * b), (float)(z + fz * a + rz * b) };
            if (!is_water(r, map, item, p, 0)) {
                *dry = p;
                return true;
            }
        }
    return false;
}

static void point_in_water(
    Report *r, const char *check, const char *item, const BoatMap *map, BoatVec2 p, float clearance)
{
    if (!isfinite(p.x) || !isfinite(p.y))
        fail(r, check, item, "(%g,%g) is not finite", p.x, p.y);
    else if (!is_water(r, map, item, p, clearance))
        fail(r, check, item, "(%g,%g) is not water with %g m clearance", p.x, p.y, clearance);
}

static void berth_hull(Report *r, const BoatMap *map, const BoatSceneBerth *b)
{
    if (!isfinite(b->x) || !isfinite(b->z) || !isfinite(b->heading)
        || fabsf(b->x) > BOAT_SCENE_HALF_EXTENT || fabsf(b->z) > BOAT_SCENE_HALF_EXTENT) {
        fail(r, "berth_pose", b->id, "pose (%g,%g,%g) is not finite or beyond %g m", b->x, b->z,
            b->heading, BOAT_SCENE_HALF_EXTENT);
        return;
    }
    BoatVec2 dry;
    if (hull_dry(r, b->id, map, b->x, b->z, b->heading, boat_scene_berth_resolve(b), &dry))
        fail(r, "berth_hull", b->id, "hull sample (%g,%g) of pose (%g,%g,%g) is not water", dry.x,
            dry.y, b->x, b->z, b->heading);
}

// ---------------------------------------------------------------------------------------------
// The life scene.

static void caps(Report *r, const BoatGeneratedWorld *world, const BoatSceneDefinition *life)
{
    const struct {
        const char *name;
        size_t count, cap;
    } lists[] = {
        { "berths", life->berth_count, BOAT_SCENE_BERTHS },
        { "parts", life->module_count, BOAT_SCENE_MODULES },
        { "vessels", life->vessel_count, BOAT_SCENE_VESSELS },
        { "services", life->service_count, BOAT_SCENE_SERVICES },
        { "places", world->place_count, BOAT_WORLD_PLACES },
        { "moorings", world->mooring_count, life->berth_count },
    };
    for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); ++i)
        if (lists[i].count > lists[i].cap)
            fail(r, "cap", lists[i].name, "%zu listed, at most %zu (%+lld)", lists[i].count,
                lists[i].cap, (long long)lists[i].count - (long long)lists[i].cap);
    if (world->place_count && !world->places)
        fail(r, "cap", "places", "%zu places without a list", world->place_count);
    if (world->mooring_count && !world->moorings)
        fail(r, "cap", "moorings", "%zu moorings without a list", world->mooring_count);
    if (world->window_count && !world->windows)
        fail(r, "cap", "windows", "%zu windows without a list", world->window_count);
    if (world->lantern_count && !world->lanterns)
        fail(r, "cap", "lanterns", "%zu lanterns without a list", world->lantern_count);
    if (world->resident_count && !world->residents)
        fail(r, "cap", "residents", "%zu residents without a list", world->resident_count);
    if (world->prop_count && !world->props)
        fail(r, "cap", "props", "%zu props without a list", world->prop_count);
}

// Units of judging PATH once. Evaluating it judges it first and then looks for the piece.
static uint64_t path_units(const BoatRoutePath *path)
{
    return (uint64_t)path->count * PIECE_UNITS;
}

// Units of finding where vessel V is: each of its services judges its path for its state and each
// call, for its pose the same again, and evaluates it.
static uint64_t hull_units(const BoatSceneDefinition *life, unsigned v)
{
    uint64_t units = MOTION_UNITS;
    for (unsigned i = 0; i < life->service_count && i < BOAT_SCENE_SERVICES; ++i) {
        const BoatSceneService *s = &life->services[i];
        int route = boat_scene_find_route(life, s->route);
        if (route >= 0 && !strcmp(s->vessel, life->vessels[v].id))
            units += (2 * (2 + (uint64_t)s->later_count) + 2)
                * path_units(&life->traffic.actors[route].open_path);
    }
    return units;
}

// Units of where actor I is: a route of points first hashes the whole definition.
static uint64_t motion_units(const WaterfrontRouteDefinition *routes, unsigned i)
{
    const WaterfrontRouteActor *actor = &routes->actors[i];
    if (actor->shape == WATERFRONT_ROUTE_OPEN_PATH)
        return MOTION_UNITS + 3 * path_units(&actor->open_path);
    if (actor->shape != WATERFRONT_ROUTE_POINTS)
        return MOTION_UNITS + PIECE_UNITS;
    uint64_t bytes = 0;
    for (unsigned k = 0; k < routes->actor_count && k < WATERFRONT_ROUTE_ACTORS; ++k) {
        const WaterfrontRouteActor *a = &routes->actors[k];
        bytes += 128 + 12 * (uint64_t)a->point_count + 32 * (uint64_t)a->stop_count;
        if (a->shape == WATERFRONT_ROUTE_OPEN_PATH)
            bytes += 88 * (uint64_t)a->open_path.count;
    }
    return MOTION_UNITS + bytes * BYTE_UNITS;
}

// Units of one contact query against every hull.
static uint64_t contact_units(const BoatSceneDefinition *life)
{
    uint64_t units = 0;
    for (unsigned i = 0; i < life->traffic.actor_count && i < WATERFRONT_ROUTE_ACTORS; ++i)
        units += motion_units(&life->traffic, i);
    for (unsigned v = 0; v < life->vessel_count && v < BOAT_SCENE_VESSELS; ++v)
        units += hull_units(life, v);
    return units;
}

static void contacts(Report *r, const BoatSceneDefinition *life)
{
    uint64_t solid_units = contact_units(life);
    char item[40];
    BoatWater water = { 0 };
    BoatVec2 normal;
    for (unsigned i = 0; i < life->berth_count; ++i) {
        const BoatSceneBerth *b = &life->berths[i];
        if (b->empty || !isfinite(b->x) || !isfinite(b->z))
            continue;
        if (!spend(r, b->id, (uint64_t)life->berth_count * BERTH_UNITS))
            return;
        if (!waterfront_harbor_berths_contact_height_scene(
                life, (BoatVec2) { b->x, b->z }, .1f, -.2f, 1, water, 1, &normal))
            fail(r, "berth_contact", b->id, "no contact at the hull centre (%g,%g)", b->x, b->z);
    }
    // A vessel is drawn wherever the service evaluator places it, and must be solid there.
    for (unsigned v = 0; life->services_present && v < life->vessel_count && v < BOAT_SCENE_VESSELS;
        ++v) {
        snprintf(item, sizeof(item), "%s", life->vessels[v].id);
        unsigned seen = 0, solid = 0;
        uint64_t find_units = hull_units(life, v);
        for (int k = 0; k < 400 && seen < 6; ++k) {
            WaterfrontServiceHull hull;
            double time = k * 97.0;
            if (!spend(r, item, find_units))
                return;
            if (!waterfront_service_hull(life, v, time, &hull))
                continue;
            ++seen;
            if (!spend(r, item, solid_units))
                return;
            WaterfrontTrafficContact contact;
            solid += waterfront_traffic_contact_height_scene(life,
                (BoatVec2) { -hull.position.x, hull.position.z }, 0, .1f, .1f, .1f, -.2f, 1, water,
                time, &contact);
        }
        if (seen && solid != seen)
            fail(r, "vessel_contact", item, "drawn at %u sampled times, solid at %u", seen, solid);
        if (!seen)
            fail(r, "vessel_contact", item, "never drawn at 400 sampled times");
    }
}

static void voyages(Report *r, const BoatMap *map, const BoatSceneDefinition *life)
{
    for (unsigned i = 0;
        life->services_present && i < life->service_count && i < BOAT_SCENE_SERVICES; ++i) {
        const BoatSceneService *s = &life->services[i];
        const BoatSceneBerth *first = boat_scene_find_berth(life, s->berth);
        int route = boat_scene_find_route(life, s->route);
        const BoatSceneVessel *vessel = boat_scene_find_vessel(life, s->vessel);
        if (!first || !vessel || route < 0
            || life->traffic.actors[route].shape != WATERFRONT_ROUTE_OPEN_PATH) {
            fail(r, "service_ref", s->id, "berth '%s', vessel '%s' or open route '%s' is missing",
                s->berth, s->vessel, s->route);
            continue;
        }
        const BoatSceneBerth *calls[BOAT_SERVICE_MAX_STOPS];
        bool known = s->later_count < BOAT_SERVICE_MAX_STOPS;
        for (unsigned k = 0; known && k <= s->later_count; ++k) {
            calls[k] = boat_scene_find_berth(life, boat_scene_service_stop_berth(s, k));
            if (!calls[k]) {
                fail(r, "service_ref", s->id, "stop %u names no berth", k);
                known = false;
            }
        }
        const BoatRoutePath *path = &life->traffic.actors[route].open_path;
        uint64_t total;
        BoatRoutePose start;
        if (!known || !boat_route_path_validate(path, &total)
            || !boat_route_path_evaluate(path, 0, &start, NULL)) {
            fail(r, "service_path", s->id, "route '%s' is not a valid path", s->route);
            continue;
        }
        for (unsigned k = 0; k <= s->later_count; ++k)
            if (!isfinite(calls[k]->x) || !isfinite(calls[k]->z)
                || !is_water(r, map, s->id, (BoatVec2) { calls[k]->x, calls[k]->z }, 0))
                fail(r, "service_stop", s->id, "stop %u berth '%s' (%g,%g) is not water", k,
                    calls[k]->id, calls[k]->x, calls[k]->z);
        BoatModelSpec hull = boat_scene_vessel_resolve(vessel);
        for (uint64_t t = 0; t <= total; t += BOAT_WORLD_SAMPLE_TICKS) {
            BoatRoutePose p;
            BoatVec2 dry;
            if (!spend(r, s->id, 2 * path_units(path)))
                return;
            if (!boat_route_path_evaluate(path, t, &p, NULL)) {
                fail(r, "service_path", s->id, "tick %llu has no pose", (unsigned long long)t);
                break;
            }
            if (!isfinite(p.x) || !isfinite(p.z) || !isfinite(p.heading)) {
                fail(r, "voyage_sample", s->id, "tick %llu pose is not finite",
                    (unsigned long long)t);
                break;
            }
            if (hull_dry(r, s->id, map, p.x, p.z, p.heading, hull, &dry)) {
                fail(r, "voyage_hull", s->id,
                    "tick %llu hull sample (%g,%g) of pose (%g,%g) is dry", (unsigned long long)t,
                    dry.x, dry.y, p.x, p.z);
                break;
            }
            // Away from the aprons the centreline keeps clear of the shore.
            double nearest = hypot(p.x - start.x, p.z - start.z);
            for (unsigned k = 0; k <= s->later_count; ++k) {
                double d = hypot(p.x - calls[k]->x, p.z - calls[k]->z);
                nearest = d < nearest ? d : nearest;
            }
            if (nearest > BOAT_WORLD_APRON_RANGE
                && !is_water(r, map, s->id, (BoatVec2) { (float)p.x, (float)p.z },
                    BOAT_WORLD_ROUTE_CLEARANCE)) {
                fail(r, "voyage_clearance", s->id,
                    "tick %llu (%g,%g) is within %g m of the shore, %.0f m from the nearest call",
                    (unsigned long long)t, p.x, p.z, BOAT_WORLD_ROUTE_CLEARANCE, nearest);
                break;
            }
        }
    }
}

// Closed and analytic routes (traffic no service owns): every sampled hull is on water and solid
// where it is drawn. Their centrelines have no clearance rule: landing berths are not named.
static void traffic(Report *r, const BoatMap *map, const BoatSceneDefinition *life)
{
    const WaterfrontRouteDefinition *routes = life->traffic_present ? &life->traffic : NULL;
    for (unsigned i = 0; routes && i < routes->actor_count && i < WATERFRONT_ROUTE_ACTORS; ++i) {
        const WaterfrontRouteActor *actor = &routes->actors[i];
        if (waterfront_service_for_route(life, i) >= 0 || actor->shape == WATERFRONT_ROUTE_OPEN_PATH
            || actor->shape == WATERFRONT_ROUTE_OPEN_LEG)
            continue;
        double period = waterfront_traffic_period_routes(routes, (int)i);
        if (!(period > 0) || !isfinite(period)) {
            fail(r, "traffic_period", actor->id, "period %g is not positive and finite", period);
            continue;
        }
        BoatModelSpec hull = waterfront_traffic_spec_routes(routes, (int)i);
        uint64_t sample_units = motion_units(routes, i) + contact_units(life);
        for (double t = 0; t < period; t += BOAT_WORLD_TRAFFIC_STEP) {
            if (!spend(r, actor->id, sample_units))
                return;
            WaterfrontVesselMotion m = waterfront_traffic_motion_routes(routes, (int)i, t);
            BoatVec2 dry;
            // Renderer coordinates mirror simulation X, and the heading with it.
            if (!isfinite(m.position.x) || !isfinite(m.position.z) || !isfinite(m.heading)) {
                fail(r, "traffic_sample", actor->id, "t=%g s pose is not finite", t);
                break;
            }
            if (hull_dry(r, actor->id, map, -m.position.x, m.position.z, -m.heading, hull, &dry)) {
                fail(r, "traffic_hull", actor->id,
                    "t=%g s hull sample (%g,%g) of pose (%g,%g) is dry", t, dry.x, dry.y,
                    -m.position.x, m.position.z);
                break;
            }
            WaterfrontTrafficContact contact;
            if (!waterfront_traffic_contact_height_scene(life,
                    (BoatVec2) { -m.position.x, m.position.z }, 0, .1f, .1f, .1f, -.2f, 1,
                    (BoatWater) { 0 }, t, &contact)) {
                fail(r, "traffic_contact", actor->id, "t=%g s: drawn at (%g,%g) but not solid", t,
                    -m.position.x, m.position.z);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Things placed in the world.

static void placed(Report *r, const BoatGeneratedWorld *world, const BoatMap *map, const Bounds *b)
{
    char item[40];
    for (size_t i = 0; world->places && i < world->place_count && i <= BOAT_WORLD_PLACES; ++i) {
        const BoatArchipelagoPlace *p = &world->places[i];
        snprintf(item, sizeof(item), "%s", p->name ? p->name : "(unnamed)");
        if (!p->name || !*p->name)
            fail(r, "place", item, "place %zu has no name", i);
        if (!isfinite(p->radius) || p->radius <= 0)
            fail(r, "place", item, "radius %g is not positive and finite", p->radius);
        point_in_water(r, "place_water", item, map, p->position, BOAT_START_CLEARANCE);
        point_in_map(r, "place_bounds", item, b, (BoatVec3) { -p->position.x, 0, p->position.y });
    }
    const BoatSceneDefinition *life = world->life;
    for (size_t i = 0; world->moorings && i < world->mooring_count && i < BOAT_SCENE_BERTHS; ++i) {
        snprintf(item, sizeof(item), "[%zu]", i);
        for (int end = 0; end < 2; ++end)
            point_in_map(r, "mooring", item, b, world->moorings[i][end]);
        const BoatSceneBerth *berth = i < life->berth_count ? &life->berths[i] : NULL;
        if (berth && finite3(world->moorings[i][0])
            && hypotf(world->moorings[i][0].x + berth->x, world->moorings[i][0].z - berth->z) > 60)
            fail(r, "mooring", item, "tie (%g,%g) is %.0f m from its berth '%s'",
                world->moorings[i][0].x, world->moorings[i][0].z,
                hypotf(world->moorings[i][0].x + berth->x, world->moorings[i][0].z - berth->z),
                berth->id);
    }
    for (size_t i = 0; world->windows && i < world->window_count; ++i) {
        const BoatArchipelagoWindow *w = &world->windows[i];
        snprintf(item, sizeof(item), "[%zu]", i);
        point_in_map(r, "window", item, b, w->position);
        float length = sqrtf(
            w->normal.x * w->normal.x + w->normal.y * w->normal.y + w->normal.z * w->normal.z);
        if (!finite3(w->normal) || fabsf(length - 1) > .01f)
            fail(r, "window", item, "normal (%g,%g,%g) is not a unit vector", w->normal.x,
                w->normal.y, w->normal.z);
        if (!(w->width > 0) || !(w->height > 0) || !isfinite(w->width) || !isfinite(w->height))
            fail(r, "window", item, "size %gx%g is not positive and finite", w->width, w->height);
    }
    for (size_t i = 0; world->lanterns && i < world->lantern_count; ++i) {
        const BoatArchipelagoLantern *l = &world->lanterns[i];
        snprintf(item, sizeof(item), "[%zu]", i);
        point_in_map(r, "lantern", item, b, l->position);
        if (!(l->width > 0) || !isfinite(l->width))
            fail(r, "lantern", item, "width %g is not positive and finite", l->width);
    }
    for (size_t i = 0; world->props && i < world->prop_count; ++i) {
        const BoatVillageProp *p = &world->props[i];
        snprintf(item, sizeof(item), "[%zu]", i);
        point_in_map(r, "prop", item, b, p->position);
        if (p->kind >= BOAT_PROP_KINDS || !isfinite(p->heading) || !(p->size > 0)
            || !isfinite(p->size))
            fail(r, "prop", item, "kind %u, heading %g or size %g is not valid", p->kind,
                p->heading, p->size);
    }
    for (size_t i = 0; world->residents && i < world->resident_count; ++i) {
        const BoatArchipelagoResident *res = &world->residents[i];
        snprintf(item, sizeof(item), "[%zu]", i);
        if (res->point_count > sizeof(res->points) / sizeof(res->points[0]))
            fail(r, "resident", item, "%u route points, at most %zu", res->point_count,
                sizeof(res->points) / sizeof(res->points[0]));
        if (!(res->period > 0) || !isfinite(res->period) || !isfinite(res->phase)
            || !(res->pause >= 0) || !isfinite(res->pause))
            fail(r, "resident", item, "period %g, phase %g or pause %g is not valid", res->period,
                res->phase, res->pause);
        unsigned count = res->point_count > 24 ? 24 : res->point_count;
        BoatVec3 ends[2] = { res->start, res->end };
        for (int k = 0; k < 2; ++k)
            point_in_map(r, "resident", item, b, (BoatVec3) { -ends[k].x, ends[k].y, ends[k].z });
        for (unsigned k = 0; k < count; ++k)
            point_in_map(r, "resident", item, b,
                (BoatVec3) { -res->points[k].x, res->points[k].y, res->points[k].z });
    }
}

// ---------------------------------------------------------------------------------------------
// Deck sea: the triangles a renderer draws after the navigation water. The generator removes each
// jetty's footprint from the navigation water (it is solid) and appends that same polygon here, so
// sea shows below the deck (tools/generate_archipelago.py, pier_water).

// One drawn source: an indexed mesh, or the unindexed floats a GPU keeps.
typedef struct {
    const char *name;
    const Mesh3D *mesh;
    const float *xyz;
    size_t count;
} Drawn;

static BoatVec3 drawn_vertex(const Drawn *d, size_t triangle, int corner)
{
    if (d->mesh)
        return d->mesh->vertices[d->mesh->triangles[triangle].vertices[corner]];
    const float *v = &d->xyz[(triangle * 3 + (size_t)corner) * 3];
    return (BoatVec3) { v[0], v[1], v[2] };
}

// Horizontal overlap of triangles A and B: how far the one must move to leave the other, in
// metres, at most 0 when they are apart or only touch. A degenerate triangle overlaps nothing.
static double overlap(const BoatVec3 a[3], const BoatVec3 b[3])
{
    double least = INFINITY;
    for (int k = 0; k < 6; ++k) {
        const BoatVec3 *t = k < 3 ? a : b;
        BoatVec3 p = t[k % 3], q = t[(k + 1) % 3];
        double nx = (double)q.z - p.z, nz = (double)p.x - q.x, length = hypot(nx, nz);
        if (!(length > 0))
            return 0;
        double low[2] = { INFINITY, INFINITY }, high[2] = { -INFINITY, -INFINITY };
        for (int j = 0; j < 6; ++j) {
            BoatVec3 v = j < 3 ? a[j] : b[j - 3];
            double d = ((v.x - (double)p.x) * nx + (v.z - (double)p.z) * nz) / length;
            low[j / 3] = fmin(low[j / 3], d);
            high[j / 3] = fmax(high[j / 3], d);
        }
        double depth = fmin(high[0], high[1]) - fmax(low[0], low[1]);
        if (depth <= 0)
            return depth;
        least = fmin(least, depth);
    }
    return least;
}

static bool covers(const BoatVec3 t[3], double x, double z)
{
    int left = 0, right = 0;
    double area = ((double)t[1].x - t[0].x) * ((double)t[2].z - t[0].z)
        - ((double)t[1].z - t[0].z) * ((double)t[2].x - t[0].x);
    if (fabs(area) < 1e-6)
        return false; // A vertical face covers nothing.
    for (int k = 0; k < 3; ++k) {
        BoatVec3 p = t[k], q = t[(k + 1) % 3];
        double side = ((double)q.x - p.x) * (z - p.z) - ((double)q.z - p.z) * (x - p.x);
        left += side > 1e-3;
        right += side < -1e-3;
    }
    return !left || !right;
}

typedef struct {
    float x0, z0, x1, z1;
} Span;

static Span span_of(const BoatVec3 t[3])
{
    return (Span) { fminf(t[0].x, fminf(t[1].x, t[2].x)), fminf(t[0].z, fminf(t[1].z, t[2].z)),
        fmaxf(t[0].x, fmaxf(t[1].x, t[2].x)), fmaxf(t[0].z, fmaxf(t[1].z, t[2].z)) };
}

static Span span_join(Span a, Span b)
{
    return (Span) { fminf(a.x0, b.x0), fminf(a.z0, b.z0), fmaxf(a.x1, b.x1), fmaxf(a.z1, b.z1) };
}

static bool spans_meet(Span a, Span b)
{
    return !(a.x0 > b.x1 || a.x1 < b.x0 || a.z0 > b.z1 || a.z1 < b.z0);
}

// Triangles FROM to TO of MESH, and those of them near a group of deck sea.
typedef struct {
    const Mesh3D *mesh;
    size_t from, to, count;
    uint32_t *near;
} Below;

static void below_triangle(const Below *b, size_t index, BoatVec3 t[3])
{
    for (int j = 0; j < 3; ++j)
        t[j] = b->mesh->vertices[b->mesh->triangles[index].vertices[j]];
}

static bool below_gather(Report *r, const char *item, Below *b, Span span)
{
    b->count = 0;
    if (b->from < b->to && !spend(r, item, (uint64_t)(b->to - b->from) * NEAR_UNITS))
        return false;
    for (size_t k = b->from; k < b->to; ++k) {
        BoatVec3 t[3];
        below_triangle(b, k, t);
        if (spans_meet(span_of(t), span))
            b->near[b->count++] = (uint32_t)k;
    }
    return true;
}

// The docks of a village lie together, so each group of deck sea looks through everything drawn
// only once.
#define DECK_GROUP 160.0f // Metres across, at most.

static void deck_triangle(const Drawn *drawn, size_t index, BoatVec3 t[3], bool *finite)
{
    *finite = true;
    for (int j = 0; j < 3; ++j) {
        t[j] = drawn_vertex(drawn, index, j);
        *finite = *finite && finite3(t[j]);
    }
}

// How many triangles from FIRST make a group, and where they lie.
static size_t deck_group(const Drawn *drawn, size_t first, Span *span)
{
    size_t count = 0;
    bool any = false;
    for (; first + count < drawn->count; ++count) {
        BoatVec3 t[3];
        bool finite;
        deck_triangle(drawn, first + count, t, &finite);
        if (!finite)
            continue;
        Span joined = any ? span_join(*span, span_of(t)) : span_of(t);
        if (any && (joined.x1 - joined.x0 > DECK_GROUP || joined.z1 - joined.z0 > DECK_GROUP))
            break;
        *span = joined;
        any = true;
    }
    return count;
}

static void deck_sea_triangle(Report *r, const char *item, const BoatVec3 t[3],
    const Bounds *extent, const Below *below, int passes)
{
    for (int j = 0; j < 3; ++j)
        if (!inside(extent, t[j].x, t[j].z)) {
            point_in_map(r, "deck_sea_bounds", item, extent, t[j]);
            break;
        }
    // Flat at sea level and facing up, as all water (Z runs against X seen from above).
    double area = ((double)t[1].x - t[0].x) * ((double)t[2].z - t[0].z)
        - ((double)t[1].z - t[0].z) * ((double)t[2].x - t[0].x);
    if (t[0].y != 0 || t[1].y != 0 || t[2].y != 0 || !(area < 0))
        fail(r, "deck_sea_flat", item, "heights %g, %g, %g or winding (%g m2) is not water's",
            t[0].y, t[1].y, t[2].y, area * .5);
    const Span span = span_of(t);
    double cx = ((double)t[0].x + t[1].x + t[2].x) / 3, cz = ((double)t[0].z + t[1].z + t[2].z) / 3;
    // Navigable water (pass 0) is not drawn twice, terrain (1) is not flooded, and an authored
    // structure (2) stands above.
    bool above = passes < 3;
    for (int pass = 0; pass < passes; ++pass) {
        const Below *b = &below[pass];
        if (b->count && !spend(r, item, (uint64_t)b->count * NEAR_UNITS))
            return;
        for (size_t n = 0; n < b->count; ++n) {
            BoatVec3 u[3];
            below_triangle(b, b->near[n], u);
            if (!spans_meet(span_of(u), span))
                continue;
            if (!spend(r, item, OVERLAP_UNITS))
                return;
            if (pass == 2) {
                above = above || (covers(u, cx, cz) && fmaxf(u[0].y, fmaxf(u[1].y, u[2].y)) > 0);
            } else if (overlap(t, u) > BOAT_WORLD_DECK_OVERLAP) {
                fail(r, pass ? "deck_sea_land" : "deck_sea_water", item,
                    "near (%g,%g) it overlaps %s triangle %zu by %g m", cx, cz,
                    pass ? "land" : "navigable water", (size_t)b->near[n], overlap(t, u));
                break;
            }
            if (pass == 2 && above)
                break;
        }
    }
    if (!above)
        fail(r, "deck_sea_cover", item, "no structure stands above (%g,%g)", cx, cz);
}

static void deck_sea(Report *r, const Drawn *drawn, const Mesh3D *water,
    const BoatMapDescription *scenery, size_t leading)
{
    if (drawn->count <= water->triangle_count)
        return;
    size_t extra = drawn->count - water->triangle_count;
    if (extra > BOAT_WORLD_DECK_TRIANGLES) {
        fail(r, "cap", "deck sea", "%zu triangles drawn, at most %d", extra,
            BOAT_WORLD_DECK_TRIANGLES);
        return;
    }
    Bounds extent = { 0 };
    bounds_mesh(&extent, water);
    const Mesh3D *pack = scenery ? scenery->mesh : NULL;
    bounds_mesh(&extent, pack);
    Below below[3] = { { .mesh = water, .to = water->triangle_count } };
    const int passes = pack ? 3 : 1;
    if (pack) {
        size_t bridge = scenery->bridge_first_triangle;
        bridge = bridge < pack->triangle_count ? bridge : pack->triangle_count;
        below[1] = (Below) { .mesh = pack, .from = leading, .to = bridge };
        below[2] = (Below) { .mesh = pack, .from = bridge, .to = pack->triangle_count };
    }
    bool ok = true;
    for (int pass = 0; pass < passes; ++pass) {
        size_t room = below[pass].to > below[pass].from ? below[pass].to - below[pass].from : 0;
        below[pass].near = malloc((room + 1) * sizeof(*below[pass].near));
        ok = ok && below[pass].near;
    }
    if (!ok)
        fail(r, "deck_sea", "memory", "no memory to look below the decks");
    for (size_t first = water->triangle_count, count; ok && first < drawn->count; first += count) {
        char item[40];
        Span span = { 0 };
        snprintf(item, sizeof(item), "%s[%zu]", drawn->name, first - water->triangle_count);
        count = deck_group(drawn, first, &span);
        for (int pass = 0; ok && pass < passes; ++pass)
            ok = below_gather(r, item, &below[pass], span);
        for (size_t n = first; ok && n < first + count; ++n) {
            BoatVec3 t[3];
            bool finite;
            snprintf(item, sizeof(item), "%s[%zu]", drawn->name, n - water->triangle_count);
            deck_triangle(drawn, n, t, &finite);
            if (finite)
                deck_sea_triangle(r, item, t, &extent, below, passes);
            else
                fail(r, "deck_sea_finite", item, "a vertex is not finite");
            ok = !boat_work_over(r->work);
        }
    }
    for (int pass = 0; pass < passes; ++pass)
        free(below[pass].near);
}

// ---------------------------------------------------------------------------------------------

// The budget is over: a violation of its own, after any found before.
static size_t stopped(Report *r)
{
    fail(r, "work", r->work->item, "%s needs more than %llu units of work", r->work->stage,
        (unsigned long long)r->work->limit);
    return r->count;
}

size_t boat_world_check(const BoatWorldCheckInput *in, BoatWorldViolation *out, size_t capacity)
{
    Report report = { out, capacity, 0, in ? in->work : NULL, "deck_sea" };
    Report *r = &report;
    const BoatWorldResources *resources = in ? in->resources : NULL;
    const BoatMapDescription *description
        = resources && boat_world_resources_ready(resources) ? resources->map.description : NULL;
    const BoatGeneratedWorld *world = description ? description->generated : NULL;
    if (!world || !world->life || !description->mesh) {
        fail(r, "world", "", "no ready generated world with a life scene");
        return report.count;
    }
    const BoatMap *map = &resources->map;
    const BoatSceneDefinition *life = world->life;

    // Water: what each renderer draws, and the scenery pack, equals what collision tests.
    BoatWaterFingerprint collision = boat_water_fingerprint(description->mesh, SIZE_MAX);
    if (!collision.finite)
        fail(r, "water_finite", "collision", "collision water has a vertex that is not finite");
    if (in->cpu_water) {
        // The drawn surface is the navigation water, then more sea below decks.
        BoatWaterFingerprint head = boat_water_fingerprint(in->cpu_water, collision.triangles);
        compare_water(r, "cpu_water", "cpu", &head, &collision);
        BoatWaterFingerprint all = boat_water_fingerprint(in->cpu_water, SIZE_MAX);
        if (!all.finite)
            fail(r, "water_finite", "cpu", "drawn water has a vertex that is not finite");
        if (in->gpu_water_xyz) {
            BoatWaterFingerprint gpu
                = boat_water_fingerprint_positions(in->gpu_water_xyz, in->gpu_water_triangles);
            // The GPU draws exactly what the CPU draws, whose head equals collision as above.
            compare_water(r, "gpu_water", "gpu", &gpu, &all);
        }
    } else if (in->gpu_water_xyz) {
        BoatWaterFingerprint head
            = boat_water_fingerprint_positions(in->gpu_water_xyz, collision.triangles);
        compare_water(r, "gpu_water", "gpu", &head, &collision);
        if (in->gpu_water_triangles < collision.triangles)
            fail(r, "water_count", "gpu", "gpu water has %zu triangles, collision water %zu",
                in->gpu_water_triangles, collision.triangles);
    }
    // Everything after it comes from the world's own water surface, in either renderer.
    const Mesh3D *surface = world->water_surface ? world->water_surface->mesh : NULL;
    if (!surface)
        fail(r, "water_surface", "", "the world has no water surface");
    else {
        BoatWaterFingerprint whole = boat_water_fingerprint(surface, SIZE_MAX), got;
        if (in->cpu_water) {
            got = boat_water_fingerprint(in->cpu_water, SIZE_MAX);
            if (got.triangles != whole.triangles || got.hash != whole.hash)
                fail(r, "water_surface", "cpu",
                    "%zu triangles drawn, the world's surface has %zu%s", got.triangles,
                    whole.triangles, got.triangles == whole.triangles ? ", at other places" : "");
        }
        if (in->gpu_water_xyz) {
            got = boat_water_fingerprint_positions(in->gpu_water_xyz, in->gpu_water_triangles);
            if (got.triangles != whole.triangles || got.hash != whole.hash)
                fail(r, "water_surface", "gpu",
                    "%zu triangles drawn, the world's surface has %zu%s", got.triangles,
                    whole.triangles, got.triangles == whole.triangles ? ", at other places" : "");
        }
    }
    size_t leading
        = in->scenery && in->scenery->mesh ? boat_map_leading_water(in->scenery->mesh) : 0;
    if (in->cpu_water)
        deck_sea(r, &(Drawn) { "cpu", in->cpu_water, NULL, in->cpu_water->triangle_count },
            description->mesh, in->scenery, leading);
    else if (in->gpu_water_xyz)
        deck_sea(r, &(Drawn) { "gpu", NULL, in->gpu_water_xyz, in->gpu_water_triangles },
            description->mesh, in->scenery, leading);
    else if (surface)
        deck_sea(r, &(Drawn) { "surface", surface, NULL, surface->triangle_count },
            description->mesh, in->scenery, leading);
    if (boat_work_over(r->work))
        return stopped(r);
    if (in->scenery) {
        BoatWaterFingerprint head = boat_water_fingerprint(in->scenery->mesh, leading);
        compare_water(r, "scenery_water", "scenery", &head, &collision);
        // The pack also keeps each triangle's colour, as its loader does.
        for (size_t i = 0; leading == collision.triangles && i < leading; ++i)
            if (memcmp(&in->scenery->mesh->triangles[i].color,
                    &description->mesh->triangles[i].color, sizeof(BoatColor))) {
                fail(r, "water_colour", "scenery", "triangle %zu has another colour", i);
                break;
            }
    }

    // Starts.
    r->stage = "starts";
    point_in_water(r, "spawn_water", "spawn", &resources->map, world->spawn, BOAT_START_CLEARANCE);
    if (!isfinite(world->spawn_heading))
        fail(r, "spawn_water", "spawn", "heading %g is not finite", world->spawn_heading);
    for (size_t i = 0; world->starts && i < world->start_count; ++i) {
        const BoatGeneratedStart *start = &world->starts[i];
        if (!spend_query(r, map, start->name ? start->name : "(unnamed)", start->position,
                BOAT_START_CLEARANCE))
            return stopped(r);
    }
    BoatStartRefusal refused[16];
    size_t refusals = boat_world_refused_starts(resources, refused, 16);
    for (size_t i = 0; i < refusals && i < 16; ++i)
        fail(r, "start", refused[i].name ? refused[i].name : "(unnamed)", "refused: %s",
            boat_start_reason_text(refused[i].reason));
    if (refusals > 16)
        fail(r, "start", "", "%zu more starts refused", refusals - 16);

    // The life scene.
    caps(r, world, life);
    Bounds bounds = { 0 };
    bounds_mesh(&bounds, in->cpu_water ? in->cpu_water : description->mesh);
    bounds_mesh(&bounds, in->scenery ? in->scenery->mesh : NULL);
    r->stage = "berths";
    for (unsigned i = 0; i < life->berth_count && i < BOAT_SCENE_BERTHS; ++i)
        berth_hull(r, map, &life->berths[i]);
    r->stage = "contacts";
    if (!boat_work_over(r->work))
        contacts(r, life);
    r->stage = "voyages";
    if (!boat_work_over(r->work))
        voyages(r, map, life);
    r->stage = "traffic";
    if (!boat_work_over(r->work))
        traffic(r, map, life);
    r->stage = "places";
    if (!boat_work_over(r->work))
        placed(r, world, map, &bounds);
    return boat_work_over(r->work) ? stopped(r) : report.count;
}
