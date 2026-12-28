#include "worldgen/world_parts.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define JOINT 1.5 // Docks of one wharf start this close to the end of the last,
#define JOINT_BEND 0.93969262078590838405 // and turn less than 20 degrees: its cosine.
#define SLIVER 1e-4 // Square metres.
#define NEAR_FAULT 60.0 // Docks this close to a fault caused it.

enum {
    SITE_FACES = 3000, // A rough cost of one settlement, for trimming only.
    BOATHOUSES_LEAST = 5
};

static AtlasPoint unit(double x, double z)
{
    double length = sqrt(x * x + z * z);
    return (AtlasPoint) { x / length, z / length };
}

static AtlasPoint along(SettleLine d) { return unit(d.b.x - d.a.x, d.b.z - d.a.z); }

static bool joined(SettleLine a, SettleLine b)
{
    AtlasPoint u = along(a), v = along(b);
    double x = b.a.x - a.b.x, z = b.a.z - a.b.z;
    return sqrt(x * x + z * z) < JOINT && u.x * v.x + u.z * v.z > JOINT_BEND;
}

// The deck's edges at a joint of a ribbon of COUNT docks, or at its ends: left, then right.
static void joint(const SettleLine *docks, size_t count, size_t k, AtlasPoint edge[2])
{
    AtlasPoint at = k ? docks[k - 1].b : docks[0].a, d = along(docks[k ? k - 1 : 0]);
    if (k && k < count) {
        AtlasPoint next = along(docks[k]);
        at = (AtlasPoint) { (at.x + docks[k].a.x) / 2, (at.z + docks[k].a.z) / 2 };
        d = unit(d.x + next.x, d.z + next.z);
    }
    const double half = SETTLE_DOCK_HALF;
    edge[0] = (AtlasPoint) { at.x - d.z * half, at.z + d.x * half };
    edge[1] = (AtlasPoint) { at.x + d.z * half, at.z - d.x * half };
}

void world_dock_cutters(const SettleLine *docks, size_t count, bool ribbon, WaterCutter *out)
{
    for (size_t first = 0, end; first < count; first = end) {
        end = first + 1;
        while (ribbon && end < count && joined(docks[end - 1], docks[end]))
            ++end;
        for (size_t k = first; k < end; ++k) {
            AtlasPoint from[2], to[2];
            joint(docks + first, end - first, k - first, from);
            joint(docks + first, end - first, k - first + 1, to);
            out[k] = (WaterCutter) { { from[1], to[1], to[0], from[0] } };
        }
    }
}

// Forget the last try, but not the events.
static void clear(World *w)
{
    world_mesh_free(&w->mesh);
    water_check_free(&w->water);
    water_map_destroy(w->map);
    land_map_destroy(w->land);
    boat_route_chart_destroy(w->chart);
    free(w->removed);
    free(w->drawing.windows);
    w->water = (WaterCheck) { 0 };
    w->map = NULL;
    w->land = NULL;
    w->chart = NULL;
    w->removed = NULL;
    w->removed_count = w->water_count = w->land_end = w->slivers = 0;
    w->drawing = (WorldDrawing) { 0 };
    w->life = (WorldLife) { 0 };
}

static void unsettle(World *w)
{
    settle_free(w->settled);
    free(w->docks);
    w->settled = NULL;
    w->docks = NULL;
    w->dock_count = 0;
}

void world_free(World *w)
{
    if (!w)
        return;
    clear(w);
    unsettle(w);
    free(w);
}

static WorldEvent *add_event(World *w, int attempt, WorldOutcome outcome, const Settlement *plan)
{
    WorldEvent *event = &w->events[w->event_count++];
    *event = (WorldEvent) { .attempt = attempt, .outcome = (int32_t)outcome };
    if (plan) {
        memcpy(event->name, plan->name, sizeof(event->name));
        event->front.role = plan->role;
        event->front.rank = plan->rank;
    }
    return event;
}

static WorldStatus settle(World *w, const WorldBrief *brief, const SettleBrief *sites)
{
    unsettle(w);
    if (brief->layout_count) {
        if (!(w->settled = calloc(1, sizeof(*w->settled))))
            return WORLD_NO_MEMORY;
        w->settled->count = (int32_t)brief->layout_count;
        memcpy(w->settled->plans, brief->layout, brief->layout_count * sizeof(*brief->layout));
        const Settlement *start = &w->settled->plans[0];
        w->settled->start = settle_blocked(sites, start->docks, (size_t)start->dock_count);
    } else {
        static const WorldStatus status[]
            = { WORLD_DONE, WORLD_BAD_INPUT, WORLD_NO_MEMORY, WORLD_NO_HARBOUR };
        SettleStatus settled = settle_world(sites, &w->settled);
        if (settled != SETTLE_DONE)
            return status[settled];
    }
    w->dressed = brief->dressed;
    for (int32_t n = 0, looks = 0; n < w->settled->count && w->dressed; ++n)
        if (w->settled->plans[n].role == COAST_VILLAGE) {
            ++looks;
            world_dress(&w->settled->plans[n], looks, brief->layout_count && looks == 1);
        }
    w->docks = malloc((SETTLE_PLANS * SETTLE_LINES + brief->dock_count) * sizeof(*w->docks));
    if (!w->docks)
        return WORLD_NO_MEMORY;
    for (int32_t n = 0; n < w->settled->count; ++n)
        for (int32_t k = 0; k < w->settled->plans[n].dock_count; ++k)
            w->docks[w->dock_count++] = w->settled->plans[n].docks[k];
    for (size_t n = 0; n < brief->dock_count; ++n)
        w->docks[w->dock_count++] = brief->docks[n];
    return WORLD_DONE;
}

static WaterFault check(World *w)
{
    water_check_free(&w->water);
    w->water = (WaterCheck) { 0 };
    return water_check(w->mesh.vertices, w->mesh.vertex_count, (const uint32_t (*)[3])w->mesh.faces,
        w->water_count, &w->water);
}

static bool drop_slivers(World *w, bool as_float, size_t *dropped)
{
    uint8_t *marked = malloc(w->water_count + 1);
    if (!marked)
        return false;
    water_check_slivers(w->mesh.vertices, (const uint32_t (*)[3])w->mesh.faces, w->water_count,
        SLIVER, as_float, marked);
    *dropped = world_mesh_remove(&w->mesh, marked, w->water_count);
    free(marked);
    w->water_count -= *dropped;
    w->land_end -= *dropped;
    w->slivers += *dropped;
    return true;
}

// Cut the docks and check the water. FAULT is what is wrong with it.
static WorldStatus mesh(World *w, const WorldBrief *brief, bool ribbon, WaterFault *fault)
{
    clear(w);
    WaterCutter *cutters = malloc((w->dock_count + 1) * sizeof(*cutters));
    WaterMesh cut = { 0 };
    if (!cutters)
        return WORLD_NO_MEMORY;
    world_dock_cutters(w->docks, w->dock_count, ribbon, cutters);
    bool ok = water_mesh_cut(brief->terrain, cutters, w->dock_count, &cut);
    free(cutters);
    if (!ok)
        return WORLD_BAD_INPUT;
    ok = world_mesh_start(&w->mesh, &cut, brief->sea, brief->land);
    w->water_count = cut.water_count;
    w->land_end = cut.face_count;
    w->removed = cut.removed;
    w->removed_count = cut.removed_count;
    cut.removed = NULL;
    water_mesh_free(&cut);
    if (!ok)
        return WORLD_NO_MEMORY;
    size_t dropped;
    *fault = check(w);
    if (*fault) { // Piers in a row can leave slivers without area in the water.
        if (!drop_slivers(w, false, &dropped))
            return WORLD_NO_MEMORY;
        *fault = check(w);
    }
    if (*fault)
        return WORLD_DONE;
    // Others are only empty in the 32-bit coordinates of the game.
    if (!drop_slivers(w, true, &dropped))
        return WORLD_NO_MEMORY;
    if (dropped)
        *fault = check(w);
    return WORLD_DONE;
}

// The settlement whose docks are nearest the fault, except the start's, or NULL.
static const Settlement *culprit(const World *w, AtlasPoint at)
{
    const Settlement *best = NULL;
    double least = NEAR_FAULT;
    for (int32_t n = 1; n < w->settled->count; ++n) {
        const Settlement *plan = &w->settled->plans[n];
        for (int32_t k = 0; k < plan->dock_count; ++k) {
            double far = atlas_segment_distance(plan->docks[k].a, plan->docks[k].b, at.x, at.z);
            if (far < least) {
                least = far;
                best = plan;
            }
        }
    }
    return best;
}

static WorldStatus check_all(World *w, const WorldBrief *brief)
{
    const uint32_t (*faces)[3] = (const uint32_t (*)[3])w->mesh.faces;
    w->map = water_map_create(w->mesh.vertices, w->mesh.vertex_count, faces, w->water.body,
        w->water_count, (const uint32_t (*)[2])w->water.shore, w->water.shore_count);
    w->land = land_map_create(w->mesh.vertices, w->mesh.vertex_count, faces + w->water_count,
        w->land_end - w->water_count);
    if (!w->map || !w->land)
        return WORLD_NO_MEMORY;
    w->drawing = (WorldDrawing) { .mesh = &w->mesh,
        .ground = &brief->settle.ground,
        .land = w->land,
        .life = w->dressed ? &w->life : NULL };
    world_check_start(w, &brief->settle.ground);
    if (w->start.fault && !brief->any_start)
        return WORLD_BAD_START;
    if (!world_check_dressing(w))
        return w->mesh.failed ? WORLD_NO_MEMORY : WORLD_OVERLAP;
    return world_check_fronts(w, brief) ? WORLD_DONE : WORLD_NO_MEMORY;
}

void world_draw_faces(World *w, const SurfaceFace *faces, const SettleColour *colours, size_t count)
{
    for (size_t n = 0; n < count; ++n)
        world_mesh_add(&w->mesh, faces[n], colours[n]);
}

bool world_draw_boulders(World *w, const WorldBrief *brief)
{
    if (!brief->boulders || w->mesh.failed)
        return !w->mesh.failed;
    size_t plans = (size_t)w->settled->count, rects = brief->keep_out_count, paths = 0;
    size_t room
        = brief->face_limit > w->mesh.face_count ? brief->face_limit - w->mesh.face_count : 0;
    SiteRect *keep_out = malloc((rects + plans * SETTLE_FOOTPRINTS) * sizeof(*keep_out));
    SettleLine *footways = malloc(plans * SETTLE_PATHS * sizeof(*footways));
    BoulderFace *faces = malloc((room + 1) * sizeof(*faces));
    Boulders rocks = { 0 };
    bool ok = keep_out && footways && faces;
    if (ok) {
        if (rects)
            memcpy(keep_out, brief->keep_out, rects * sizeof(*keep_out));
        for (size_t n = 0; n < plans; ++n) {
            const Settlement *plan = &w->settled->plans[n];
            rects += settle_footprints(plan, keep_out + rects);
            for (int32_t k = 0; k < plan->path_count; ++k)
                footways[paths++] = plan->paths[k];
        }
        ok = boulders_place(brief->boulders, brief->settle.seed, brief->shore, brief->shore_count,
            keep_out, rects, footways, paths, &rocks);
    }
    if (ok) {
        size_t before = w->mesh.face_count;
        size_t count = boulders_mesh(&rocks, brief->boulders, room, faces, &w->boulders_drawn);
        for (size_t n = 0; n < count; ++n) {
            const BoulderPoint *p = faces[n].corners;
            world_mesh_add(&w->mesh,
                (SurfaceFace) { { { p[0].x, p[0].y, p[0].z }, { p[1].x, p[1].y, p[1].z },
                    { p[2].x, p[2].y, p[2].z } } },
                faces[n].colour);
        }
        w->boulders = rocks.count;
        w->boulder_faces = w->mesh.face_count - before;
    }
    boulders_free(&rocks);
    free(keep_out);
    free(footways);
    free(faces);
    return ok && !w->mesh.failed;
}

void world_draw_docks(World *w)
{
    size_t own = 0;
    for (int32_t n = 0; n < w->settled->count; ++n) {
        const Settlement *plan = &w->settled->plans[n];
        for (int32_t k = 0; k < plan->dock_count; ++k, ++own) {
            if (plan->look)
                world_draw_village_dock(&w->drawing, plan, k);
            else
                world_draw_dock(&w->drawing, plan->docks[k]);
        }
    }
    for (size_t n = own; n < w->dock_count; ++n) {
        if (w->dressed)
            world_draw_jetty(&w->drawing, w->docks[n], false);
        else
            world_draw_dock(&w->drawing, w->docks[n]);
    }
}

void world_draw_settlements(World *w)
{
    for (int32_t n = 0; n < w->settled->count; ++n) {
        world_draw_buildings(&w->drawing, &w->settled->plans[n]);
        world_draw_yards(&w->drawing, &w->settled->plans[n]);
    }
    for (int32_t n = 0; n < w->settled->count && w->dressed; ++n)
        world_draw_residents(&w->drawing, &w->settled->plans[n]);
}

bool world_draw_all(World *w, const WorldBrief *brief)
{
    world_draw_docks(w);
    world_draw_settlements(w);
    return world_draw_boulders(w, brief);
}

static bool below(SettleLine dock, double x, double z)
{
    const double margin = 0.01;
    const SiteRect r = settle_dock_rect(dock);
    double dx = x - r.x, dz = z - r.z;
    return fabs(dx * r.c + dz * r.s) <= r.half_x + margin
        && fabs(dz * r.c - dx * r.s) <= r.half_z + margin;
}

size_t world_deck_sea(const World *w, BoatVec3 (*out)[3], size_t room)
{
    size_t count = 0;
    for (size_t i = 0; i < w->removed_count && w->dressed; ++i) {
        const SurfacePoint *p = w->removed[i].p;
        double x = (p[0].x + p[1].x + p[2].x) / 3, z = (p[0].z + p[1].z + p[2].z) / 3;
        bool open = false;
        size_t own = 0;
        for (int32_t n = 0; n < w->settled->count; ++n) {
            const Settlement *plan = &w->settled->plans[n];
            for (int32_t k = 0; k < plan->dock_count && plan->look && !open; ++k)
                open = below(plan->docks[k], x, z);
            own += (size_t)plan->dock_count;
        }
        for (size_t n = own; n < w->dock_count && !open; ++n)
            open = below(w->docks[n], x, z);
        if (!open)
            continue;
        BoatVec3 t[3];
        for (int k = 0; k < 3; ++k)
            t[k] = (BoatVec3) { (float)(rint(-p[k].x * 1e4) / 1e4), 0,
                (float)(rint(p[k].z * 1e4) / 1e4) };
        // Rounding can empty a sliver or turn it over.
        if (((double)t[1].z - t[0].z) * ((double)t[2].x - t[0].x)
                - ((double)t[1].x - t[0].x) * ((double)t[2].z - t[0].z)
            <= 1e-3)
            continue;
        if (count < room)
            memcpy(out[count], t, sizeof(t));
        ++count;
    }
    return count;
}

static void exclude(SettleSite *sites, size_t count, int32_t role, int32_t rank)
{
    for (size_t n = 0; n < count; ++n)
        if (sites[n].role == role && sites[n].rank == rank)
            sites[n].excluded = true;
}

static WorldStatus try_all(World *w, const WorldBrief *brief, SettleSite *sites)
{
    SettleBrief now = brief->settle;
    now.sites = sites;
    const int32_t boathouses = now.quota[COAST_BOATHOUSE];
    int32_t trim = 0;
    for (int attempt = 0;; ++attempt) {
        const bool last = attempt == WORLD_TRIES - 1 || brief->layout_count;
        if (boathouses - trim < now.quota[COAST_BOATHOUSE])
            now.quota[COAST_BOATHOUSE] = (int32_t)fmax(BOATHOUSES_LEAST, boathouses - trim);
        WorldStatus status = settle(w, brief, &now);
        WaterFault fault = WATER_SOUND;
        if (!status)
            status = mesh(w, brief, false, &fault);
        if (!status && fault) {
            add_event(w, attempt, WORLD_RIBBON, NULL);
            status = mesh(w, brief, true, &fault);
        }
        if (status)
            return status;
        if (fault) {
            if (fault == WATER_BAD_INPUT)
                return WORLD_NO_MEMORY;
            SurfacePoint p = w->mesh.vertices[w->water.vertex];
            AtlasPoint at = { -p.x, p.z };
            const Settlement *plan = last ? NULL : culprit(w, at);
            WorldEvent *event = add_event(w, attempt, WORLD_SITE_CUT, plan);
            event->water_fault = (int32_t)fault;
            event->shared = w->water.shared;
            event->at = at;
            if (!plan)
                return WORLD_UNSOUND;
            exclude(sites, now.site_count, plan->role, plan->rank);
            continue;
        }
        if ((status = check_all(w, brief)))
            return status;
        bool failed = false;
        for (int32_t n = 1; n < w->front_count && !last; ++n) {
            const WorldFront *front = &w->fronts[n];
            if (!front->fault)
                continue;
            failed = true;
            add_event(w, attempt, WORLD_SITE_FRONT, &w->settled->plans[n])->front = *front;
            exclude(sites, now.site_count, front->role, front->rank);
        }
        if (failed)
            continue;
        if (!brief->layout_count && !world_draw_all(w, brief))
            return WORLD_NO_MEMORY;
        if (!last && w->mesh.face_count > brief->face_limit) {
            size_t over = w->mesh.face_count - brief->face_limit;
            trim += (int32_t)((over + SITE_FACES - 1) / SITE_FACES);
            WorldEvent *event = add_event(w, attempt, WORLD_TRIMMED, NULL);
            event->over = (int64_t)over;
            event->trim = trim;
            continue;
        }
        add_event(w, attempt, WORLD_KEPT, NULL);
        return WORLD_DONE;
    }
}

static bool usable(const WorldBrief *b)
{
    if (!b || !b->terrain || !b->land || b->settle.site_count > SETTLE_SITES
        || b->layout_count > SETTLE_PLANS || (b->layout_count && !b->layout)
        || (b->dock_count && !b->docks) || (b->keep_out_count && !b->keep_out)
        || (b->shore_count && !b->shore) || !(b->x1 > b->x0 && b->z1 > b->z0))
        return false;
    for (size_t n = 0; n < b->layout_count; ++n) {
        const Settlement *p = &b->layout[n];
        const int32_t counts[][2]
            = { { p->house_count, SETTLE_HOUSES }, { p->shed_count, SETTLE_SHEDS },
                  { p->dock_count, SETTLE_LINES }, { p->berth_count, SETTLE_BERTHS },
                  { p->path_count, SETTLE_PATHS }, { p->prop_count, SETTLE_PROPS },
                  { p->platform_count, 1 }, { p->role, COAST_ROLES - 1 }, { p->look, 0 } };
        for (size_t k = 0; k < sizeof(counts) / sizeof(counts[0]); ++k)
            if (counts[k][0] < 0 || counts[k][0] > counts[k][1])
                return false;
        for (int32_t k = 0; k < p->berth_count; ++k)
            if (p->berths[k].boat < 0 || p->berths[k].boat >= SETTLE_BOATS)
                return false;
        if (memchr(p->name, 0, sizeof(p->name)) == NULL)
            return false;
    }
    return true;
}

WorldStatus world_lay(const WorldBrief *brief, World **world)
{
    *world = NULL;
    if (!usable(brief))
        return WORLD_BAD_INPUT;
    World *w = calloc(1, sizeof(*w));
    SettleSite *sites = malloc((brief->settle.site_count + 1) * sizeof(*sites));
    if (!w || !sites) {
        free(w);
        free(sites);
        return WORLD_NO_MEMORY;
    }
    if (brief->settle.site_count)
        memcpy(sites, brief->settle.sites, brief->settle.site_count * sizeof(*sites));
    WorldStatus status = try_all(w, brief, sites);
    free(sites);
    *world = w;
    return status;
}
