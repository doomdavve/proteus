#include "support/settle_fixture.h"
#include "worldgen/world_lay.h"

#include <stdio.h>
#include <string.h>

enum {
    FACE_LIMIT = 5000000, // More than any world here has.
    AROUND = 125 // Cells of the coast on each side of the start. A whole one takes longer.
};

typedef struct {
    WaterTerrain *terrain;
    SettleColour *land;
    double x0, z0, x1, z1;
} Ground;

static const SettleColour sea = { 10, 60, 90 }, grass = { 90, 120, 60 };

// The coast as two triangles to a cell. A cell is land where all its corners are.
static bool terrain(const SettleFixture *f, Ground *out)
{
    const SiteGround *g = &f->brief.ground;
    const int side = g->side, west = (int)g->origin_i - AROUND, north = (int)g->origin_j - AROUND;
    if (west < 1 || north < 1 || west + 2 * AROUND > side - 2 || north + 2 * AROUND > side - 2)
        return false;
    SurfaceFace *faces[2];
    size_t count[2] = { 0 }, room = 8 * AROUND * AROUND;
    uint8_t *dry = calloc((size_t)side * (size_t)side, 1);
    faces[0] = malloc(room * sizeof(**faces));
    faces[1] = malloc(room * sizeof(**faces));
    if (!dry || !faces[0] || !faces[1])
        return false;
    for (int j = 0; j < side - 1; ++j)
        for (int i = 0; i < side - 1; ++i) {
            const int32_t *h = g->height + j * side + i;
            dry[j * side + i] = h[0] > 0 && h[1] > 0 && h[side] > 0 && h[side + 1] > 0;
        }
    for (int j = north; j < north + 2 * AROUND; ++j) {
        for (int i = west; i < west + 2 * AROUND; ++i) {
            SurfacePoint p[4];
            for (int k = 0; k < 4; ++k) {
                int u = i + (k & 1), v = j + (k >> 1), at = v * side + u;
                bool inland = dry[at] && dry[at - 1] && dry[at - side] && dry[at - side - 1];
                p[k] = (SurfacePoint) { (g->origin_i - u) * g->cell, inland ? g->ground[at] : 0,
                    (g->origin_j - v) * g->cell };
            }
            int kind = dry[j * side + i];
            faces[kind][count[kind]++] = (SurfaceFace) { { p[0], p[1], p[3] } };
            faces[kind][count[kind]++] = (SurfaceFace) { { p[0], p[3], p[2] } };
        }
    }
    out->terrain = water_terrain_create(faces[0], count[0], faces[1], count[1]);
    out->land = malloc((count[1] + 1) * sizeof(*out->land));
    for (size_t n = 0; out->land && n < count[1]; ++n)
        out->land[n] = grass;
    out->x0 = out->z0 = -AROUND * g->cell;
    out->x1 = out->z1 = AROUND * g->cell;
    free(faces[0]);
    free(faces[1]);
    free(dry);
    return out->terrain && out->land;
}

static bool same_colour(SettleColour a, SettleColour b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static bool same_mesh(const World *a, const World *b)
{
    const WorldMesh *m = &a->mesh, *n = &b->mesh;
    return m->vertex_count == n->vertex_count && m->face_count == n->face_count
        && !memcmp(m->vertices, n->vertices, m->vertex_count * sizeof(*m->vertices))
        && !memcmp(m->faces, n->faces, m->face_count * sizeof(*m->faces))
        && !memcmp(m->colours, n->colours, m->face_count * sizeof(*m->colours));
}

static int roles(const World *w, int role)
{
    int count = 0;
    for (int n = 0; n < w->settled->count; ++n)
        count += w->settled->plans[n].role == role;
    return count;
}

static const Settlement *find(const World *w, int role, int rank)
{
    for (int n = 0; n < w->settled->count; ++n)
        if (w->settled->plans[n].role == role && w->settled->plans[n].rank == rank)
            return &w->settled->plans[n];
    return NULL;
}

static const WorldEvent *event(const World *w, int outcome)
{
    for (int n = 0; n < w->event_count; ++n)
        if (w->events[n].outcome == outcome)
            return &w->events[n];
    return NULL;
}

static int check_whole(const World *w)
{
    const WorldMesh *m = &w->mesh;
    const WorldEvent *last = &w->events[w->event_count - 1];
    CHECK(!m->failed && last->outcome == WORLD_KEPT && w->front_count == w->settled->count);
    CHECK(w->water_count > 10000 && w->land_end > w->water_count && w->land_end <= m->face_count);
    for (size_t n = 0; n < m->face_count; ++n) {
        const uint32_t *f = m->faces[n];
        CHECK(f[0] < m->vertex_count && f[1] < m->vertex_count && f[2] < m->vertex_count);
        CHECK(f[0] != f[1] && f[1] != f[2] && f[2] != f[0]);
        if (n < w->water_count)
            CHECK(same_colour(m->colours[n], sea) && !m->vertices[f[0]].y);
        else if (n < w->land_end)
            CHECK(same_colour(m->colours[n], grass));
    }
    const int64_t body = water_map_body(w->map, 0, 0);
    CHECK(body >= 0 && !w->start.fault && w->start.found && w->start.run >= 50);
    CHECK(water_map_body(w->map, w->start.at.x, w->start.at.z) == body);
    CHECK(water_map_shore(w->map, w->start.at.x, w->start.at.z, 64) >= 18);
    const Settlement *home = &w->settled->plans[0];
    double ahead = sin(w->start.heading) * (home->centre.x - w->start.at.x)
        - cos(w->start.heading) * (home->centre.z - w->start.at.z);
    CHECK(ahead > 0);

    // The docks are cut from the water and boats lie in it. Buildings stand on the land.
    CHECK(w->removed_count > w->dock_count);
    for (size_t n = 0; n < w->dock_count; ++n) {
        SettleLine d = w->docks[n];
        CHECK(water_map_body(w->map, (d.a.x + d.b.x) / 2, (d.a.z + d.b.z) / 2) < 0);
    }
    CHECK(w->relief > 0 && w->relief <= 4);
    for (int n = 0; n < w->settled->count; ++n) {
        const Settlement *p = &w->settled->plans[n];
        CHECK(p->name[0] && !p->name[SETTLE_NAME - 1]);
        CHECK(w->fronts[n].plan == n && w->fronts[n].role == p->role && !w->fronts[n].fault);
        CHECK(w->fronts[n].measured == (n && p->role != COAST_BOATHOUSE));
        for (int k = 0; k < p->berth_count; ++k)
            CHECK(water_map_body(w->map, p->berths[k].at.x, p->berths[k].at.z) == body);
        for (int k = 0; k < p->house_count; ++k)
            CHECK(!isnan(land_map_height(w->land, p->houses[k].rect.x, p->houses[k].rect.z)));
    }
    CHECK(w->drawing.window_count > 100);
    for (size_t n = 0; n < w->drawing.window_count; ++n) {
        const WorldWindow *v = &w->drawing.windows[n];
        CHECK(v->width > 0 && v->height > 0 && v->at.y > 0);
        CHECK(fabs(v->normal.x * v->normal.x + v->normal.z * v->normal.z - 1) < 1e-9);
    }
    return 0;
}

static int check_world(void)
{
    static SettleFixture f;
    Ground ground;
    CHECK(settle_fixture(&f, 23) && terrain(&f, &ground));
    WorldBrief brief = { .settle = f.brief,
        .x0 = ground.x0,
        .z0 = ground.z0,
        .x1 = ground.x1,
        .z1 = ground.z1,
        .terrain = ground.terrain,
        .land = ground.land,
        .sea = sea,
        .face_limit = FACE_LIMIT };
    size_t near = 0;
    for (size_t n = 0; n < f.brief.site_count; ++n)
        if (hypot(f.sites[n].shore.x, f.sites[n].shore.z) < 1800)
            f.sites[near++] = f.sites[n];
    brief.settle.site_count = near;
    brief.settle.quota[COAST_BOATHOUSE] = 10; // As many as there is room for.
    World *w, *again;
    CHECK(world_lay(&brief, &w) == WORLD_DONE);
    if (check_whole(w))
        return 1;
    CHECK(world_lay(&brief, &again) == WORLD_DONE && same_mesh(w, again));
    CHECK(!memcmp(w->events, again->events, sizeof(w->events)));
    world_free(again);

    // A harbour whose approach is no part of the sea is given up. Other sites may follow.
    const Settlement *harbour = &w->settled->plans[1];
    CHECK(harbour->role != COAST_BOATHOUSE);
    for (size_t n = 0; n < brief.settle.site_count; ++n) {
        SettleSite *site = &f.sites[n], kept = *site;
        if (site->role != harbour->role || site->rank != harbour->rank)
            continue;
        site->approach = (AtlasPoint) { 1e5, 0 };
        CHECK(world_lay(&brief, &again) == WORLD_DONE && again->event_count > w->event_count);
        const WorldEvent *e = event(again, WORLD_SITE_FRONT);
        CHECK(e && e->front.fault == FRONT_CUT_OFF);
        CHECK(e->front.rank == kept.rank && !strcmp(e->name, harbour->name));
        CHECK(!find(again, harbour->role, harbour->rank) && !site->excluded);
        world_free(again);
        *site = kept;
        break;
    }

    // Boathouses go first when there are too many faces.
    brief.face_limit = w->mesh.face_count - 10;
    CHECK(world_lay(&brief, &again) == WORLD_DONE && again->mesh.face_count <= brief.face_limit);
    const WorldEvent *e = event(again, WORLD_TRIMMED);
    CHECK(e && e->over == 10 && e->trim == 1);
    CHECK(roles(w, COAST_BOATHOUSE) == 10 && roles(again, COAST_BOATHOUSE) == 9);
    CHECK(roles(again, COAST_VILLAGE) == roles(w, COAST_VILLAGE));
    world_free(again);
    brief.face_limit = FACE_LIMIT;

    // Settled as it came out, drawn by hand: the same world, and rocks after it.
    const BoulderShore shore = { { -400, 0, -400 }, { -400, 0, 400 }, { -408, 2, -400 } };
    const BoulderStyle rocks = { 10, 0.5, 2, 20, { 110, 108, 100 } };
    static Settlement plans[SETTLE_PLANS + 1];
    memcpy(plans, w->settled->plans, sizeof(w->settled->plans));
    brief.layout = plans;
    brief.layout_count = (size_t)w->settled->count;
    CHECK(world_lay(&brief, &again) == WORLD_DONE && again->mesh.face_count == again->land_end);
    CHECK(world_draw_all(again, &brief) && same_mesh(w, again));
    brief.boulders = &rocks;
    brief.shore = &shore;
    brief.shore_count = 1;
    CHECK(world_draw_boulders(again, &brief) && again->boulders && again->boulder_faces);
    CHECK(again->mesh.face_count == w->mesh.face_count + again->boulder_faces);
    CHECK(again->boulders_drawn == again->boulders);
    brief.boulders = NULL;
    world_free(again);

    // A house on the water is left out. Two in one place are a mistake.
    AtlasPoint dry = { plans[0].houses[0].rect.x, plans[0].houses[0].rect.z };
    plans[0].houses[0].rect.x = plans[0].houses[0].rect.z = 0;
    CHECK(world_lay(&brief, &again) == WORLD_DONE && again->lost_count == 1);
    CHECK(!again->lost[0].plan && !again->lost[0].shed && isnan(again->lost[0].relief));
    CHECK(again->settled->plans[0].house_count == plans[0].house_count - 1);
    world_free(again);
    plans[0].houses[0].rect.x = dry.x;
    plans[0].houses[0].rect.z = dry.z;
    plans[0].houses[1].rect = plans[0].houses[0].rect;
    CHECK(world_lay(&brief, &again) == WORLD_OVERLAP && again);
    world_free(again);
    plans[0].houses[1] = w->settled->plans[0].houses[1];

    // A dock across the start leaves the player no water. A geography may still be made of it.
    const SettleLine across = { { -20, 0 }, { 20, 0 } };
    brief.docks = &across;
    brief.dock_count = 1;
    CHECK(world_lay(&brief, &again) == WORLD_BAD_START && again->start.fault == START_DRY);
    world_free(again);
    brief.any_start = true;
    CHECK(world_lay(&brief, &again) == WORLD_DONE && again->start.fault == START_DRY);
    CHECK(!again->start.found);
    world_free(again);
    brief.dock_count = 0;

    plans[0].path_count = SETTLE_PATHS + 1;
    CHECK(world_lay(&brief, &again) == WORLD_BAD_INPUT && !again);
    plans[0].path_count = 0;
    brief.layout_count = SETTLE_PLANS + 1;
    CHECK(world_lay(&brief, &again) == WORLD_BAD_INPUT && !again);
    brief.layout_count = 0;
    brief.settle.site_count = 0;
    CHECK(world_lay(&brief, &again) == WORLD_NO_HARBOUR && again && !again->event_count);
    world_free(again);

    world_free(w);
    world_free(NULL);
    water_terrain_destroy(ground.terrain);
    free(ground.land);
    free(f.ground);
    coast_place_free(&f.place);
    coast_free(&f.coast);
    return 0;
}

static int check_cutters(void)
{
    // Two docks end to end but half a degree off line, and one elsewhere.
    const SettleLine docks[] = { { { 0, 0 }, { 11.5, 0 } }, { { 10.9, 0.05 }, { 22.4, 0.2 } },
        { { 50, 40 }, { 50, 52 } } };
    WaterCutter cut[3];
    for (int ribbon = 0; ribbon < 2; ++ribbon) {
        world_dock_cutters(docks, 3, ribbon, cut);
        int shared = 0;
        for (int a = 0; a < 4; ++a)
            for (int b = 0; b < 4; ++b)
                shared += !memcmp(&cut[0].corner[a], &cut[1].corner[b], sizeof(AtlasPoint));
        CHECK(shared == 2 * ribbon);
        for (int n = 0; n < 3; ++n) {
            double area = 0;
            for (int k = 0; k < 4; ++k) {
                AtlasPoint p = cut[n].corner[k], q = cut[n].corner[(k + 1) % 4];
                area += (p.x * q.z - q.x * p.z) / 2;
            }
            CHECK(fabs(area - 2 * SETTLE_DOCK_HALF * 2 * settle_dock_rect(docks[n]).half_x) < 3);
        }
    }
    return 0;
}

static int check_mesh(void)
{
    WorldMesh mesh = { 0 };
    WaterMesh none = { 0 };
    CHECK(world_mesh_start(&mesh, &none, sea, NULL));
    const SurfaceFace face = { { { 0, 0, 0 }, { 8, 1, 0 }, { 0, 0, 8.00001 } } };
    const SurfaceFace line = { { { 0, 0, 0 }, { 8, 1, 0 }, { 8, 1, 0.00001 } } };
    world_mesh_add(&mesh, face, sea);
    world_mesh_add(&mesh, line, sea);
    world_mesh_add(&mesh, face, grass);
    CHECK(mesh.vertex_count == 3 && mesh.face_count == 2);
    CHECK(mesh.vertices[1].x == -8 && mesh.vertices[2].z == 8);
    const uint8_t marked[] = { 1 };
    CHECK(world_mesh_remove(&mesh, marked, 1) == 1 && mesh.face_count == 1);
    CHECK(same_colour(mesh.colours[0], grass));
    world_mesh_free(&mesh);
    return 0;
}

int main(void)
{
    if (check_cutters() || check_mesh() || check_world())
        return 1;
    puts("world_lay=ok");
    return 0;
}
