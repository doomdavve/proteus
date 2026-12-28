#include "core/boat_route_math.h"
#include "worldgen/site_samples.h"
#include "worldgen/world_parts.h"

#include <stdlib.h>

#define HULL_CLEAR 18.0 // From the shore: a 6 m hull and 12 m of water.
#define SAME 0.05 // Clearances count in tenths of a metre.
#define PLINTH_MOST 4.0
#define FENDER 0.3 // Least from a moored hull to the shore and the docks.
#define TURN 42.0 // Beyond the hull, for a 30 m circle with 12 m of water around it.
#define TURN_REACH 160.0 // From a harbour's front.

enum { RUN_LEAST = 60, RUN_MOST = 600, STEP = 8 };

static double shore(const World *w, double x, double z)
{
    return water_map_shore(w->map, x, z, WATER_MAP_REACH);
}

static AtlasPoint nearest_land(const SiteGround *g)
{
    AtlasPoint best = { 0 };
    int least = 208;
    for (int k = 0; k < 32; ++k) {
        double angle = k * BOAT_ROUTE_PI / 16;
        for (int d = STEP; d < least; d += STEP) {
            AtlasPoint p = { d * boat_route_sin(angle), -d * boat_route_cos(angle) };
            if (site_height(g, p.x, p.z) > 0) {
                best = p;
                least = d;
            }
        }
    }
    return best;
}

static void find_start(World *w, const SiteGround *g)
{
    WorldStart *start = &w->start;
    AtlasPoint to = w->settled->plans[0].centre;
    if (to.x == 0 && to.z == 0) // A basin's shore and front share a cell.
        to = nearest_land(g);
    double far = sqrt(to.x * to.x + to.z * to.z);
    if (!(far > 0))
        return;
    double ux = to.x / far, uz = to.z / far;
    int64_t body = water_map_body(w->map, 0, 0);
    for (int back = 150; back >= 50 && !start->found; back -= 20) {
        double x = -ux * back, z = -uz * back;
        bool clear = water_map_body(w->map, x, z) == body && shore(w, x, z) >= HULL_CLEAR;
        for (int t = 0; clear && t <= back; t += 4)
            clear = shore(w, -ux * t, -uz * t) >= 10;
        if (!clear)
            continue;
        int run = back;
        while (run < RUN_MOST && water_map_body(w->map, x + ux * run, z + uz * run) == body
            && shore(w, x + ux * run, z + uz * run) >= 6)
            run += 4;
        start->found = true;
        start->at = (AtlasPoint) { x, z };
        start->heading = atan2(ux, -uz);
        start->run = run;
    }
}

void world_check_start(World *w, const SiteGround *g)
{
    WorldStart *start = &w->start;
    *start = (WorldStart) { 0 };
    int64_t body = water_map_body(w->map, 0, 0);
    if (body < 0) {
        start->fault = START_DRY;
        return;
    }
    for (size_t n = 0; n < w->water.body_count; ++n)
        if (w->water.body_faces[n] > w->water.body_faces[body])
            start->fault = START_POND;
    start->clear_m = shore(w, 0, 0);
    if (!start->fault && start->clear_m < HULL_CLEAR)
        start->fault = START_NEAR_SHORE;
    int run = 0;
    while (run < RUN_MOST && site_height(g, 0, -(run + STEP)) <= 0
        && shore(w, 0, -(run + STEP)) >= HULL_CLEAR)
        run += STEP;
    start->run_m = run;
    if (!start->fault && run < RUN_LEAST)
        start->fault = START_SHORT;
    find_start(w, g);
}

// The relief of the finished land below RECT, NaN where some of it is water.
static double relief(const World *w, SiteRect rect)
{
    double low = INFINITY, high = -INFINITY;
    AtlasPoint p;
    for (SiteSamples s = site_samples(rect, 2, 0); site_next_sample(&s, &p);) {
        double height = land_map_height(w->land, p.x, p.z);
        if (isnan(height))
            return NAN;
        low = fmin(low, height);
        high = fmax(high, height);
    }
    return high - low;
}

static bool carries(World *w, int32_t plan, bool shed, SiteRect rect, double *found)
{
    *found = relief(w, rect);
    if (*found <= PLINTH_MOST) {
        w->relief = fmax(w->relief, *found);
        return true;
    }
    if (w->lost_count < WORLD_LOST)
        w->lost[w->lost_count++] = (WorldLost) { plan, shed, *found };
    return false;
}

static bool afloat(const World *w, const SettleBerth *berth, int64_t body)
{
    AtlasPoint p;
    SiteSamples s = site_samples(settle_hull_rect(berth, false), 1.5, 0);
    while (site_next_sample(&s, &p))
        if (body < 0 || water_map_body(w->map, p.x, p.z) != body
            || water_map_shore(w->map, p.x, p.z, 8) < FENDER)
            return false;
    return true;
}

static bool overlap(const SiteRect *rects, size_t count, double margin)
{
    for (size_t a = 0; a < count; ++a)
        for (size_t b = a + 1; b < count; ++b)
            if (site_rects_overlap(rects[a], rects[b], margin))
                return true;
    return false;
}

bool world_check_dressing(World *w)
{
    static const size_t most = SETTLE_PLANS * (SETTLE_HOUSES + SETTLE_SHEDS);
    SiteRect *rects = malloc(most * sizeof(*rects));
    if (!rects) {
        w->mesh.failed = true;
        return false;
    }
    size_t buildings = 0, hulls = 0;
    w->lost_count = w->lost_berths = 0;
    w->relief = 0;
    for (int32_t n = 0; n < w->settled->count; ++n) {
        Settlement *plan = &w->settled->plans[n];
        int32_t kept = 0;
        for (int32_t k = 0; k < plan->house_count; ++k) {
            SettleHouse house = plan->houses[k];
            if (carries(w, n, false, house.rect, &house.relief)) {
                rects[buildings++] = house.rect;
                plan->houses[kept++] = house;
            }
        }
        plan->house_count = kept;
        kept = 0;
        for (int32_t k = 0; k < plan->shed_count; ++k) {
            SettleShed shed = plan->sheds[k];
            if (carries(w, n, true, shed.rect, &shed.relief)) {
                rects[buildings++] = shed.rect;
                plan->sheds[kept++] = shed;
            }
        }
        plan->shed_count = kept;
    }
    bool ok = !overlap(rects, buildings, -1e-6);
    int64_t body = water_map_body(w->map, 0, 0);
    for (int32_t n = 0; n < w->settled->count; ++n) {
        Settlement *plan = &w->settled->plans[n];
        int32_t kept = 0;
        for (int32_t k = 0; k < plan->berth_count; ++k) {
            if (!afloat(w, &plan->berths[k], body)) {
                ++w->lost_berths;
                continue;
            }
            plan->berths[kept++] = plan->berths[k];
            rects[hulls++] = settle_hull_rect(&plan->berths[k], true);
        }
        plan->berth_count = kept;
    }
    ok = ok && !overlap(rects, hulls, 0);
    free(rects);
    return ok;
}

static BoatRouteChart *chart(const World *w, const WorldBrief *brief)
{
    size_t shores = w->water.shore_count;
    BoatRoutePoint(*edges)[2] = malloc(shores * sizeof(*edges));
    BoatRoutePoint(*faces)[3] = malloc(w->water_count * sizeof(*faces));
    BoatRouteChart *made = NULL;
    if (edges && faces) {
        const SurfacePoint *v = w->mesh.vertices;
        for (size_t n = 0; n < 2 * shores; ++n) {
            SurfacePoint p = v[w->water.shore[n / 2][n % 2]];
            edges[n / 2][n % 2] = (BoatRoutePoint) { -p.x, p.z };
        }
        for (size_t n = 0; n < 3 * w->water_count; ++n) {
            SurfacePoint p = v[w->mesh.faces[n / 3][n % 3]];
            faces[n / 3][n % 3] = (BoatRoutePoint) { -p.x, p.z };
        }
        made = boat_route_chart_create(&(BoatRouteWater) { .min_x = brief->x0,
            .min_z = brief->z0,
            .max_x = brief->x1,
            .max_z = brief->z1,
            .shore = (const BoatRoutePoint(*)[2])edges,
            .shore_count = shores,
            .water = (const BoatRoutePoint(*)[3])faces,
            .water_count = w->water_count });
    }
    free(edges);
    free(faces);
    return made;
}

// Metres to shore, or -1 on land and in other waters.
static double room_at(const World *w, BoatRouteChart *chart, double x, double z, int64_t body)
{
    double clear = boat_route_chart_clear(chart, x, z);
    if (clear >= 0)
        return clear;
    x = rint(x); // The chart calls a cell with a bit of shore land. Look closer.
    z = rint(z);
    return water_map_body(w->map, x, z) == body ? fmax(0, shore(w, x, z) - 0.7) : -1;
}

// The most room around AT, looking no further once there is NEED.
static double most_room(
    const World *w, BoatRouteChart *chart, AtlasPoint at, double need, int64_t body)
{
    const int reach = (int)(TURN_REACH / STEP);
    double best = -1;
    for (int j = -reach; j <= reach; ++j) {
        for (int i = -reach; i <= reach; ++i) {
            if (i * i + j * j > reach * reach)
                continue;
            best = fmax(best, room_at(w, chart, at.x + i * STEP, at.z + j * STEP, body));
            if (best >= need)
                return best;
        }
    }
    return best;
}

bool world_check_fronts(World *w, const WorldBrief *brief)
{
    BoatRouteChart *c = chart(w, brief);
    if (!c)
        return false;
    int64_t body = water_map_body(w->map, 0, 0);
    w->front_count = w->settled->count;
    for (int32_t n = 0; n < w->front_count; ++n) {
        const Settlement *plan = &w->settled->plans[n];
        WorldFront *front = &w->fronts[n];
        *front = (WorldFront) { .plan = n, .role = plan->role, .rank = plan->rank };
        const SettleSite *site = NULL;
        for (size_t k = 0; k < brief->settle.site_count; ++k)
            if (brief->settle.sites[k].role == plan->role
                && brief->settle.sites[k].rank == plan->rank)
                site = &brief->settle.sites[k];
        if (!site || body < 0
            || water_map_body(w->map, site->approach.x, site->approach.z) != body) {
            front->fault = FRONT_CUT_OFF;
        } else if (n && plan->role != COAST_BOATHOUSE) {
            front->measured = true;
            front->hull_m = plan->role == COAST_MARINA ? 6 : 10;
            front->need_m = front->hull_m + TURN;
            front->clear_m = shore(w, site->approach.x, site->approach.z);
            front->turning_m = most_room(w, c, site->approach, front->need_m, body);
            if (front->clear_m < HULL_CLEAR - SAME)
                front->fault = FRONT_TOO_CLOSE;
            else if (front->turning_m < front->need_m)
                front->fault = FRONT_NO_TURNING;
        }
    }
    boat_route_chart_destroy(c);
    return true;
}
