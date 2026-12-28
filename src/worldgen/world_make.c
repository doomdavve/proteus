#include "worldgen/world_make.h"

#include "core/boat_route_math.h"
#include "worldgen/coast_place.h"
#include "worldgen/coast_routes.h"
#include "worldgen/world_ocean.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    CELL = TERRAIN_RANGE_STEP,
    GROUND_STEP = 2 * CELL,
    ROUTE_LAUNCHES = 3,
    FACE_LIMIT = 750000, // The sea around adds some 40,000, and a pack holds 800,000.
    NAMED_BOATHOUSES = 2, // More have no place on the map.
    PLACE_CLEAR = 18,
    HOME_RADIUS = 65,
    LAND_RAYS = 32,
    LAND_REACH = 200,
    LAND_STEP = 8
};

static const SettleColour sea = { 45, 79, 104 };
static const double arrival[COAST_ROLES] = { 75, 70, 70, 60 };
static const double step_ends[MAKE_STEPS] = { .08, .16, .58, .77, .8, 1 }; // Shares of the time.

// One candidate on its way to a world.
typedef struct {
    const WorldOrder *order;
    MadeWorld *made;
    Coast coast;
    CoastPlace place;
    TerrainAtlas *atlas;
    AtlasFields *fields;
    WaterTerrain *terrain;
    SettleColour *land;
    BoulderShore *shore;
    size_t shore_count;
    SettleSite sites[SETTLE_SITES];
    SettleRoute *routes;
    AtlasPoint *route_points;
    SiteRect keep_out[2]; // The player's own water.
    WorldBrief brief;
    double done; // How far the bar has come.
    WorldMakeStatus status; // Not done when the whole work must end.
} Maker;

static CandidateFault fail(Maker *m, WorldMakeStatus status)
{
    m->status = status;
    return CANDIDATE_MADE;
}

// --- the coast -------------------------------------------------------------------------------

static CandidateFault make_coast(Maker *m, int32_t index)
{
    const CoastGrid grid = { TERRAIN_RANGE_SIDE, ATLAS_HALO - 1, CELL };
    CoastStatus status = coast_candidate(grid, m->order->seed, index, true, &m->coast);
    if (status)
        return fail(m, status == COAST_NO_MEMORY ? MAKE_NO_MEMORY : MAKE_BAD_INPUT);
    if (!coast_accepted(&m->coast))
        return CANDIDATE_COAST;
    if (coast_place(&m->coast, &m->place))
        return fail(m, MAKE_NO_MEMORY);
    return m->place.spawn < 0 ? CANDIDATE_NO_RUN : CANDIDATE_MADE;
}

// --- its terrain -----------------------------------------------------------------------------

static void describe_atlas(const Maker *m, TerrainAtlas *a)
{
    const CoastPlace *p = &m->place;
    const CoastControls *c = &m->coast.controls;
    const WorldStyle *style = m->order->style;
    a->seed = m->order->seed;
    a->ox = p->spawn % p->side;
    a->oy = p->spawn / p->side;
    a->grain_deg = c->grain_deg + 90 * p->turns;
    a->wave_m = c->grain_wave_m;
    a->exposure_deg = c->exposure_deg;
    a->village_shelf = style->village_shelf;
    a->relief = style->relief;
    for (int role = 0; role < COAST_ROLES; ++role)
        for (int n = 0; n < p->roles[role].count; ++n)
            a->sites[a->site_count++]
                = (AtlasSite) { role, p->roles[role].sites[n].x, p->roles[role].sites[n].y };
    memcpy(a->elev, p->height, sizeof(a->elev));
}

static bool describe_surface(const Maker *m, SurfaceRecipe *r)
{
    const WorldStyle *style = m->order->style;
    r->shore_step = style->shore_step;
    r->lift = style->shore_lift;
    r->jitter = style->shore_jitter;
    r->shore_count = style->shore_count;
    memcpy(r->shore, style->shore, sizeof(r->shore));
    r->palette_count = style->palette_count;
    r->palette = style->palette;
    for (int n = 0; n < ATLAS_COUNT; ++n)
        r->clearance[n] = (uint16_t)m->place.clear_m[n];
    return m->place.cells == ATLAS_COUNT;
}

// Each edge of the land at sea level, for the boulders.
static bool find_shore(Maker *m, const TerrainSurface *surface)
{
    for (int pass = 0; pass < 2; ++pass) {
        size_t count = 0;
        for (uint32_t n = 0; n < surface->land_count; ++n) {
            const SurfacePoint *p = surface->land[n].p;
            for (int k = 0; k < 3; ++k) {
                SurfacePoint a = p[k], b = p[(k + 1) % 3], c = p[(k + 2) % 3];
                if (a.y != 0 || b.y != 0)
                    continue;
                if (pass)
                    m->shore[count] = (BoulderShore) { { a.x, a.y, a.z }, { b.x, b.y, b.z },
                        { c.x, c.y, c.z } };
                ++count;
            }
        }
        m->shore_count = count;
        if (!pass && !(m->shore = malloc((count + 1) * sizeof(*m->shore))))
            return false;
    }
    return true;
}

static CandidateFault make_terrain(Maker *m)
{
    AtlasScratch *scratch = malloc(sizeof(*scratch));
    SurfaceRecipe *recipe = calloc(1, sizeof(*recipe));
    TerrainSurface *surface = calloc(1, sizeof(*surface)); // Large, but little of it is touched.
    m->atlas = calloc(1, sizeof(*m->atlas));
    m->fields = calloc(1, sizeof(*m->fields));
    bool ok = scratch && recipe && surface && m->atlas && m->fields && describe_surface(m, recipe);
    if (ok) {
        describe_atlas(m, m->atlas);
        ok = terrain_atlas_fields(m->atlas, m->fields, scratch)
            && terrain_surface(m->atlas, m->fields, recipe, surface);
    }
    if (ok) {
        m->terrain = water_terrain_create(
            surface->water, surface->water_count, surface->land, surface->land_count);
        m->land = malloc((surface->land_count + 1) * sizeof(*m->land));
        ok = m->terrain && m->land && find_shore(m, surface);
    }
    for (uint32_t n = 0; ok && n < surface->land_count; ++n)
        m->land[n] = (SettleColour) { surface->rgb[n][0], surface->rgb[n][1], surface->rgb[n][2] };
    free(scratch);
    free(recipe);
    free(surface);
    return ok ? CANDIDATE_MADE : fail(m, MAKE_NO_MEMORY);
}

// --- its settlements -------------------------------------------------------------------------

static AtlasPoint cell_at(const Maker *m, int i, int j)
{
    return (AtlasPoint) { (m->atlas->ox - i) * CELL, (m->atlas->oy - j) * CELL };
}

static AtlasPoint number_at(const Maker *m, int32_t cell)
{
    return cell_at(m, cell % ATLAS_SIDE, cell / ATLAS_SIDE);
}

// Where a cell of the coast is once it is turned.
static int32_t turned(const Maker *m, int32_t cell)
{
    int32_t x = cell % ATLAS_SIDE, y = cell / ATLAS_SIDE;
    for (int32_t n = 0; n < m->place.turns; ++n) {
        int32_t before = x;
        x = ATLAS_SIDE - 1 - y;
        y = before;
    }
    return y * ATLAS_SIDE + x;
}

static bool in_crop(int32_t cell)
{
    const int32_t i = cell % ATLAS_SIDE - ATLAS_HALO, j = cell / ATLAS_SIDE - ATLAS_HALO;
    return i >= 0 && j >= 0 && i < TERRAIN_RANGE_SIDE && j < TERRAIN_RANGE_SIDE;
}

// The water that docks must leave free, and the sites that no coarse route gets to.
static bool take_routes(Maker *m, const CoastRoutes *found)
{
    SettleBrief *brief = &m->brief.settle;
    m->routes = calloc((size_t)found->leg_count + 1, sizeof(*m->routes));
    m->route_points = malloc(((size_t)found->cell_count + 1) * sizeof(*m->route_points));
    if (!m->routes || !m->route_points)
        return false;
    int32_t points = 0;
    for (int32_t n = 0; n < found->leg_count; ++n) {
        const CoastLeg *leg = &found->legs[n];
        AtlasPoint front = number_at(m, turned(m, leg->site < 0 ? 0 : leg->site));
        for (size_t s = 0; leg->fault && leg->site >= 0 && s < brief->site_count; ++s)
            if (m->sites[s].approach.x == front.x && m->sites[s].approach.z == front.z)
                m->sites[s].last = true;
        if (leg->count < 2)
            continue;
        m->routes[brief->route_count++] = (SettleRoute) { points, leg->count, leg->hull_m };
        for (int32_t k = 0; k < leg->count; ++k)
            m->route_points[points++] = number_at(m, turned(m, found->cells[leg->first + k]));
    }
    brief->routes = m->routes;
    brief->route_points = m->route_points;
    return true;
}

static bool describe_world(Maker *m)
{
    const WorldStyle *style = m->order->style;
    const CoastPlace *p = &m->place;
    const TerrainAtlas *a = m->atlas;
    const double x0 = atlas_crop_start(a->ox), z0 = atlas_crop_start(a->oy);
    const double width = (TERRAIN_RANGE_SIDE - 1) * CELL;
    size_t count = 0;
    for (int role = 0; role < COAST_ROLES; ++role) {
        for (int n = 0; n < p->roles[role].count; ++n) {
            const CoastSite *s = &p->roles[role].sites[n];
            if (in_crop(s->approach) && p->reachable[s->approach])
                m->sites[count++] = (SettleSite) { .role = role,
                    .rank = n,
                    .approach = number_at(m, s->approach),
                    .shore = cell_at(m, s->x, s->y) };
        }
    }
    m->keep_out[0] = (SiteRect) { 0, 0, 30, 30, 1, 0 };
    m->keep_out[1] = (SiteRect) { 0, -60, 20, 80, 1, 0 };
    m->brief = (WorldBrief) { .settle
        = { .ground = { ATLAS_SIDE, CELL, a->ox, a->oy, a->elev, m->fields->heights },
            .seed = m->order->seed,
            .sites = m->sites,
            .site_count = count },
        .x0 = x0,
        .z0 = z0,
        .x1 = x0 + width,
        .z1 = z0 + width,
        .terrain = m->terrain,
        .land = m->land,
        .sea = sea,
        .face_limit = FACE_LIMIT,
        .boulders = style->boulders.every_m > 0 ? &style->boulders : NULL,
        .shore = m->shore,
        .shore_count = m->shore_count,
        .keep_out = m->keep_out,
        .keep_out_count = 2,
        .dressed = style->dressed };
    memcpy(m->brief.settle.quota, style->quota, sizeof(style->quota));
    CoastRoutes routes;
    if (coast_routes(&m->coast, NULL, -1, ROUTE_LAUNCHES, &routes))
        return false;
    bool ok = take_routes(m, &routes);
    coast_routes_free(&routes);
    return ok;
}

static void show(const Maker *m, WorldMakeStep step, CandidateFault fault)
{
    if (!m->order->watch)
        return;
    const WorldGlimpse glimpse = { .step = step,
        .candidate = m->made->tried - 1,
        .fault = fault,
        .done = m->done,
        .coast = m->coast.height ? &m->coast : NULL,
        .place = m->place.height ? &m->place : NULL,
        .atlas = m->fields ? m->atlas : NULL,
        .fields = m->fields,
        .brief = m->brief.terrain ? &m->brief : NULL,
        .made = m->made };
    m->order->watch(m->order->context, &glimpse);
}

static CandidateFault settle(Maker *m, WorldCandidate *tried)
{
    if (!describe_world(m))
        return fail(m, MAKE_NO_MEMORY);
    show(m, MAKE_SETTLE, CANDIDATE_MADE);
    WorldStatus status = world_lay(&m->brief, &m->made->world);
    tried->lay = (int32_t)status;
    if (status == WORLD_NO_MEMORY || status == WORLD_BAD_INPUT)
        return fail(m, status == WORLD_BAD_INPUT ? MAKE_BAD_INPUT : MAKE_NO_MEMORY);
    if (status)
        return CANDIDATE_UNSETTLED;
    const WorldStart *start = &m->made->world->start;
    m->made->spawn = start->at;
    m->made->heading = start->heading;
    return start->found ? CANDIDATE_MADE : CANDIDATE_NO_START;
}

// The nearest land in sight. A marina's shore can be a water cell.
static AtlasPoint land_near(const Maker *m, AtlasPoint from)
{
    AtlasPoint best = from;
    int nearest = LAND_REACH + 1;
    for (int k = 0; k < LAND_RAYS; ++k) {
        double angle = k * BOAT_ROUTE_PI / (LAND_RAYS / 2);
        for (int far = LAND_STEP; far < nearest; far += LAND_STEP) {
            AtlasPoint p = { from.x + far * sin(angle), from.z - far * cos(angle) };
            if (site_height(&m->brief.settle.ground, p.x, p.z) > 0) {
                nearest = far;
                best = p;
            }
        }
    }
    return best;
}

// The first village and every other harbour that can be reached, with some of the boathouses.
static void name_places(Maker *m)
{
    MadeWorld *made = m->made;
    const World *w = made->world;
    const int64_t body = water_map_body(w->map, 0, 0);
    int boathouses = 0;
    for (int32_t n = 0; n < w->settled->count; ++n) {
        const Settlement *plan = &w->settled->plans[n];
        WorldPlace place = { .radius = HOME_RADIUS };
        if (n) {
            const CoastSite *site = &m->place.roles[plan->role].sites[plan->rank];
            AtlasPoint shore = cell_at(m, site->x, site->y);
            place.at = number_at(m, site->approach);
            if ((plan->role == COAST_BOATHOUSE && ++boathouses > NAMED_BOATHOUSES)
                || water_map_body(w->map, place.at.x, place.at.z) != body
                || water_map_shore(w->map, place.at.x, place.at.z, WATER_MAP_REACH) < PLACE_CLEAR)
                continue;
            if (shore.x == place.at.x && shore.z == place.at.z)
                shore = land_near(m, place.at);
            double degrees
                = atan2(shore.x - place.at.x, -(shore.z - place.at.z)) * (180 / BOAT_ROUTE_PI);
            place.radius = arrival[plan->role];
            place.start = true;
            place.heading = rint(degrees * 100) / 100 * (BOAT_ROUTE_PI / 180);
        }
        memcpy(place.name, plan->name, sizeof(place.name));
        made->places[made->place_count++] = place;
    }
}

// --- its traffic, mountains and sea ----------------------------------------------------------

static CandidateFault add_traffic(Maker *m)
{
    name_places(m);
    TrafficStatus status = world_traffic(m->made->world, &m->brief, NULL, 0, &m->made->traffic);
    if (status)
        return fail(m, status == TRAFFIC_NO_MEMORY ? MAKE_NO_MEMORY : MAKE_BAD_INPUT);
    return CANDIDATE_MADE;
}

static bool take_mesh(Maker *m)
{
    const WorldMesh *from = &m->made->world->mesh;
    const size_t samples = ATLAS_GROUND * ATLAS_GROUND;
    TerrainMesh *to = &m->made->mesh;
    *to = (TerrainMesh) { .vertices = malloc(from->vertex_count * sizeof(*to->vertices)),
        .vertex_count = from->vertex_count,
        .triangles = malloc(from->face_count * sizeof(*to->triangles)),
        .triangle_count = from->face_count,
        .water_count = m->made->world->water_count,
        .bridge_first = m->made->world->land_end,
        .ground = malloc(samples * sizeof(*to->ground)),
        .columns = ATLAS_GROUND,
        .rows = ATLAS_GROUND,
        .x0 = (float)m->brief.x0,
        .z0 = (float)m->brief.z0,
        .step = GROUND_STEP };
    if (!to->vertices || !to->triangles || !to->ground)
        return false;
    for (size_t n = 0; n < from->vertex_count; ++n) {
        SurfacePoint p = from->vertices[n];
        to->vertices[n] = (BoatVec3) { (float)p.x, (float)p.y, (float)p.z };
    }
    for (size_t n = 0; n < from->face_count; ++n) {
        const uint32_t *f = from->faces[n];
        SettleColour c = from->colours[n];
        to->triangles[n] = (Triangle3D) { { f[0], f[1], f[2] }, { c.r, c.g, c.b, 255 } };
    }
    memcpy(to->ground, m->fields->ground, samples * sizeof(*to->ground));
    return true;
}

static CandidateFault add_range(Maker *m)
{
    const RangePlacement *place = &m->order->style->range;
    if (!place->top)
        return CANDIDATE_MADE;
    TerrainRangeShape *shape = calloc(1, sizeof(*shape));
    TerrainRange *range = calloc(1, sizeof(*range));
    TerrainRangeScratch *scratch = malloc(sizeof(*scratch));
    CandidateFault fault = CANDIDATE_NO_RANGE;
    if (!shape || !range || !scratch) {
        fault = fail(m, MAKE_NO_MEMORY);
    } else if (terrain_range_place(m->fields->eligible, (int32_t)m->brief.x0, (int32_t)m->brief.z0,
                   m->order->seed, place, shape)) {
        range->seed = (TerrainSeed) { TERRAIN_RANGE_VERSION, m->order->seed };
        range->shape = shape;
        memcpy(range->writable, m->fields->eligible, sizeof(range->writable));
        if (terrain_mesh_apply_range(&m->made->mesh, range, scratch) && scratch->face_count)
            fault = CANDIDATE_MADE;
    }
    free(shape);
    free(range);
    free(scratch);
    return fault;
}

static CandidateFault finish(Maker *m)
{
    if (!take_mesh(m))
        return fail(m, MAKE_NO_MEMORY);
    CandidateFault fault = add_range(m);
    if (fault || m->status || !m->order->style->ocean)
        return fault;
    const World *w = m->made->world;
    const int64_t body = water_map_body(w->map, 0, 0);
    size_t face = 0;
    while (face + 1 < w->water_count && w->water.body[face] != body)
        ++face;
    OceanStatus status
        = world_ocean(&m->made->mesh, &m->brief.settle.ground, m->order->style, face);
    if (status == OCEAN_NO_MEMORY)
        return fail(m, MAKE_NO_MEMORY);
    return status ? CANDIDATE_OCEAN : CANDIDATE_MADE;
}

// --- all of it -------------------------------------------------------------------------------

static void clear_made(MadeWorld *made)
{
    world_free(made->world);
    traffic_free(made->traffic);
    free(made->mesh.vertices);
    free(made->mesh.triangles);
    free(made->mesh.ground);
    made->mesh = (TerrainMesh) { 0 };
    made->world = NULL;
    made->traffic = NULL;
    made->place_count = 0;
}

static void clear(Maker *m)
{
    coast_free(&m->coast);
    coast_place_free(&m->place);
    water_terrain_destroy(m->terrain);
    free(m->atlas);
    free(m->fields);
    free(m->land);
    free(m->shore);
    free(m->routes);
    free(m->route_points);
}

static CandidateFault inspect(Maker *m)
{
    const WorldOrder *order = m->order;
    if (!order->inspect)
        return CANDIDATE_MADE;
    switch (order->inspect(order->context, m->made)) {
    case INSPECT_KEEP:
        return CANDIDATE_MADE;
    case INSPECT_REFUSE:
        return CANDIDATE_REFUSED;
    default:
        return fail(m, MAKE_NO_MEMORY);
    }
}

static CandidateFault run_step(Maker *m, WorldMakeStep step, int32_t index)
{
    switch (step) {
    case MAKE_COAST:
        return make_coast(m, index);
    case MAKE_TERRAIN:
        return make_terrain(m);
    case MAKE_SETTLE:
        return settle(m, &m->made->candidates[index]);
    case MAKE_TRAFFIC:
        return add_traffic(m);
    case MAKE_FINISH:
        return finish(m);
    default:
        return inspect(m);
    }
}

// The bar waits where it is while another candidate catches up.
static CandidateFault try_candidate(Maker *m, int32_t index)
{
    const WorldOrder *order = m->order;
    CandidateFault fault = CANDIDATE_MADE;
    for (int step = 0; step < MAKE_STEPS && !fault && !m->status; ++step) {
        if (order->progress && !order->progress(order->context, (WorldMakeStep)step, m->done))
            return fail(m, MAKE_STOPPED);
        fault = run_step(m, (WorldMakeStep)step, index);
        m->done = fmax(m->done, step_ends[step]);
        if (!m->status)
            show(m, (WorldMakeStep)step, fault);
    }
    return fault;
}

static bool usable(const WorldOrder *order)
{
    const WorldStyle *s = order ? order->style : NULL;
    return s && (s->shore_step == 8 || s->shore_step == 16) && s->shore_count >= 0
        && s->shore_count <= SURFACE_SHORE && s->palette_count > 0
        && s->palette_count <= WORLD_BANDS && s->shore_lift >= 0 && s->shore_jitter >= 0;
}

WorldMakeStatus world_make(const WorldOrder *order, MadeWorld **made)
{
    *made = NULL;
    if (!usable(order))
        return MAKE_BAD_INPUT;
    MadeWorld *out = calloc(1, sizeof(*out));
    Maker *maker = malloc(sizeof(*maker));
    WorldMakeStatus status = out && maker ? MAKE_NO_WORLD : MAKE_NO_MEMORY;
    double done = 0;
    for (int32_t index = 0; index < WORLD_CANDIDATES && status == MAKE_NO_WORLD; ++index) {
        *maker = (Maker) { .order = order, .made = out, .done = done };
        out->seed = order->seed;
        out->tried = index + 1;
        CandidateFault fault = try_candidate(maker, index);
        done = maker->done;
        out->candidates[index].fault = (int32_t)fault;
        if (maker->status)
            status = maker->status;
        else if (!fault)
            status = MAKE_DONE;
        clear(maker);
        if (status != MAKE_DONE)
            clear_made(out);
    }
    free(maker);
    if (status == MAKE_DONE && order->progress)
        order->progress(order->context, MAKE_INSPECT, 1);
    if (status != MAKE_DONE && status != MAKE_NO_WORLD) {
        world_made_free(out);
        out = NULL;
    }
    *made = out;
    return status;
}

void world_made_free(MadeWorld *made)
{
    if (made)
        clear_made(made);
    free(made);
}
