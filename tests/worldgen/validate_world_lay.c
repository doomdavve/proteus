#include "support/world_fixture.h"

#include <stdio.h>
#include <string.h>

enum {
    AROUND = 125 // Cells of the coast on each side of the start. A whole one takes longer.
};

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

static bool on_a_dock(const World *w, SurfacePoint p)
{
    for (size_t n = 0; n < w->dock_count; ++n)
        if (site_rect_holds(settle_dock_rect(w->docks[n]), p.x, p.z, .01))
            return true;
    return false;
}

// The same places with looks and people. PLAIN is BRIEF's world without them.
static int check_dressed(WorldBrief brief, const World *plain)
{
    static BoatVec3 sea_below[4096][3];
    CHECK(!plain->life.prop_count && !plain->life.resident_count && !plain->life.lantern_count);
    CHECK(!world_deck_sea(plain, NULL, 0));
    World *w, *again;
    brief.dressed = true;
    CHECK(world_lay(&brief, &w) == WORLD_DONE);
    if (check_whole(w))
        return 1;
    CHECK(world_lay(&brief, &again) == WORLD_DONE && same_mesh(w, again));
    CHECK(!memcmp(&w->life, &again->life, sizeof(w->life)));
    world_free(again);
    CHECK(w->settled->count == plain->settled->count && w->water_count == plain->water_count);
    CHECK(!same_mesh(w, plain));
    bool looks[7] = { true };
    for (int n = 0; n < w->settled->count; ++n) {
        const Settlement *p = &w->settled->plans[n], *was = &plain->settled->plans[n];
        CHECK(p->house_count == was->house_count && p->dock_count == was->dock_count);
        CHECK(!was->look && (p->role == COAST_VILLAGE) == (p->look > 0) && p->look <= 6);
        if (p->look) {
            CHECK(!looks[p->look]); // Fewer villages than looks, so no two are alike.
            looks[p->look] = true;
        }
    }
    const WorldLife *life = &w->life;
    int kinds[WORLD_PROP_KINDS] = { 0 };
    CHECK(life->prop_count <= WORLD_PROPS && life->resident_count <= WORLD_RESIDENTS);
    for (int n = 0; n < life->prop_count; ++n) {
        const WorldProp *p = &life->props[n];
        CHECK(p->kind >= 0 && p->kind < WORLD_PROP_KINDS && p->size > 0 && p->at.y > 1);
        ++kinds[p->kind];
    }
    const int villages = roles(w, COAST_VILLAGE);
    CHECK(villages > 0 && kinds[WORLD_SMOKE] > 5 * villages && kinds[WORLD_WASHING] >= villages);
    CHECK(kinds[WORLD_FLAG] >= villages && life->resident_count > 6 * villages);
    for (int n = 0; n < life->resident_count; ++n) {
        const WorldResident *r = &life->residents[n];
        CHECK(r->count >= 2 && r->count <= WORLD_WALK && r->period > 2 * r->pause);
        for (int k = 0; k < r->count; ++k) {
            double land = land_map_height(w->land, r->points[k].x, r->points[k].z);
            CHECK(on_a_dock(w, r->points[k]) || fabs(r->points[k].y - land) < .2);
        }
    }
    size_t open = world_deck_sea(w, NULL, 0);
    CHECK(open > 0 && open < 1024 && world_deck_sea(w, sea_below, 4096) == open);
    world_free(w);
    return 0;
}

static int check_world(void)
{
    static SettleFixture f;
    WorldBrief brief;
    CHECK(settle_fixture(&f, 23) && world_brief(&f, AROUND, &brief));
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

    if (check_dressed(brief, w))
        return 1;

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
    brief.face_limit = WORLD_FACES;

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
    world_brief_free(&brief);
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
