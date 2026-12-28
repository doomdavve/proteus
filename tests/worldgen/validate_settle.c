#include "worldgen/coast_place.h"
#include "worldgen/settle.h"
#include "worldgen/world_random.h"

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

static int check_random(void)
{
    // Worlds depend on these exact draws.
    WorldRandom r = world_random(5, 1), copy = r, other = world_random(5, 2);
    CHECK(world_draw(&r) == UINT64_C(0x671e8dcd638c5a15)
        && world_draw(&r) == UINT64_C(0x771ac961190524f1));
    CHECK(world_draw(&copy) == UINT64_C(0x671e8dcd638c5a15)
        && world_draw(&other) != UINT64_C(0x671e8dcd638c5a15));
    double sum = 0;
    int counts[5] = { 0 };
    for (int n = 0; n < 50000; ++n) {
        double u = world_between(&r, -1, 3);
        CHECK(u >= -1 && u < 3);
        sum += u;
        int k = world_below(&r, 5);
        CHECK(k >= 0 && k < 5);
        ++counts[k];
    }
    CHECK(fabs(sum / 50000 - 1) < 0.03);
    for (int k = 0; k < 5; ++k)
        CHECK(abs(counts[k] - 10000) < 500);
    return 0;
}

typedef struct {
    SiteRect rect;
    int plan;
    bool dock;
} Thing;

static SiteRect dock_rect(SettleLine d)
{
    double dx = d.b.x - d.a.x, dz = d.b.z - d.a.z, length = sqrt(dx * dx + dz * dz);
    return (SiteRect) { (d.a.x + d.b.x) / 2, (d.a.z + d.b.z) / 2, length / 2, SETTLE_DOCK_HALF,
        dx / length, dz / length };
}

static SiteRect hull_rect(const SettleBerth *b)
{
    AtlasPoint size = settle_boat_size((SettleBoat)b->boat);
    return (
        SiteRect) { b->at.x, b->at.z, size.x / 2, size.z / 2, sin(b->heading), -cos(b->heading) };
}

// Buildings stand on dry land, boats float at a dock and nothing overlaps.
static int check_world(const SettleBrief *brief, const SettleWorld *w)
{
    static Thing things[4096];
    int count = 0, berths = 0;
    const SiteGround *g = &brief->ground;
    for (int n = 0; n < w->count; ++n) {
        const Settlement *p = &w->plans[n];
        for (int k = 0; k < p->house_count; ++k) {
            CHECK(site_dry(g, p->houses[k].rect, 0.9, 3, 0) && p->houses[k].relief <= 3.4);
            things[count++] = (Thing) { p->houses[k].rect, n, false };
        }
        for (int k = 0; k < p->shed_count; ++k) {
            CHECK(site_dry(g, p->sheds[k].rect, 0.1, 3, 0) && p->sheds[k].floor > SETTLE_DECK);
            things[count++] = (Thing) { p->sheds[k].rect, n, false };
        }
        CHECK(p->dock_count > 0 && p->unjoined == p->house_count - p->path_count);
        CHECK(!n || !settle_blocked(brief, p->docks, (size_t)p->dock_count).blocked);
        for (int k = 0; k < p->berth_count; ++k, ++berths) {
            const SettleBerth *b = &p->berths[k];
            SiteRect hull = hull_rect(b);
            CHECK(site_wet(g, hull, 0.02, 1.5, 0));
            things[count++] = (Thing) { hull, n, false };
            // Tied bow and stern to the middle line or edge of one of its own docks.
            double length = 2 * hull.half_x;
            CHECK(
                fabs(atlas_length(b->bow.x - b->aft.x, b->bow.z - b->aft.z) - 0.6 * length) < 1e-6);
            bool tied = false;
            for (int d = 0; d < p->dock_count; ++d)
                tied = tied
                    || site_rect_holds(dock_rect(p->docks[d]), (b->aft.x + b->bow.x) / 2,
                        (b->aft.z + b->bow.z) / 2, 1);
            CHECK(tied);
        }
        for (int k = 0; k < p->dock_count; ++k)
            things[count++] = (Thing) { dock_rect(p->docks[k]), n, true };
    }
    CHECK(berths <= SETTLE_ALL_BERTHS);
    for (int a = 0; a < count; ++a)
        for (int b = a + 1; b < count; ++b)
            CHECK((things[a].dock && things[b].dock && things[a].plan == things[b].plan)
                || !site_rects_overlap(things[a].rect, things[b].rect, -0.05));
    return 0;
}

static const Settlement *find(const SettleWorld *w, int role, int rank)
{
    for (int n = 0; n < w->count; ++n)
        if (w->plans[n].role == role && w->plans[n].rank == rank)
            return &w->plans[n];
    return NULL;
}

static int check_seed(uint32_t seed)
{
    static Coast coast;
    static CoastPlace place;
    const CoastGrid grid = { 375, 94, 16 };
    CHECK(coast_candidate(grid, seed, 0, true, &coast) == COAST_DONE && coast_accepted(&coast));
    CHECK(coast_place(&coast, &place) == COAST_DONE && place.spawn >= 0);
    int side = place.side, ox = place.spawn % side, oy = place.spawn / side;
    double *ground = malloc((size_t)place.cells * sizeof(*ground));
    CHECK(ground);
    for (int i = 0; i < place.cells; ++i)
        ground[i] = fmax(0, place.height[i] / 1000.0);
    static SettleSite sites[SETTLE_SITES];
    size_t count = 0;
    for (int r = 0; r < COAST_ROLES; ++r) {
        for (int n = 0; n < place.roles[r].count; ++n) {
            CoastSite s = place.roles[r].sites[n];
            if (place.reachable[s.approach])
                sites[count++] = (SettleSite) { .role = r,
                    .rank = n,
                    .approach = { (ox - s.approach % side) * 16, (oy - s.approach / side) * 16 },
                    .shore = { (ox - s.x) * 16, (oy - s.y) * 16 } };
        }
    }
    SettleBrief brief = { .ground = { side, 16, ox, oy, place.height, ground },
        .seed = seed,
        .sites = sites,
        .site_count = count,
        .quota = { 3, 4, 2, 15 } };
    SettleWorld *w, *again;
    CHECK(settle_world(&brief, &w) == SETTLE_DONE && w->count >= 15);
    if (check_world(&brief, w))
        return 1;
    const Settlement *start = &w->plans[0];
    CHECK(start->role == place.role && start->rank == place.site && !w->start.blocked);
    int counts[COAST_ROLES] = { 0 };
    for (int n = 0; n < w->count; ++n) {
        const Settlement *p = &w->plans[n];
        ++counts[p->role];
        CHECK(p->role != COAST_VILLAGE || p->house_count >= 24);
        CHECK(p->role != COAST_FISHING || (p->prop_count >= 18 && p->wharf.docks >= 4));
        CHECK(p->role != COAST_MARINA || (p->berth_count >= 3 && p->wharf.length > 45));
    }
    for (int r = 0; r < COAST_ROLES; ++r)
        CHECK(counts[r] >= 1 && counts[r] <= brief.quota[r]);
    CHECK(settle_world(&brief, &again) == SETTLE_DONE && !memcmp(w, again, sizeof(*w)));
    settle_free(again);

    // Another seed settles the same coast differently.
    brief.seed = seed + 1;
    CHECK(settle_world(&brief, &again) == SETTLE_DONE);
    CHECK(memcmp(w->plans[0].houses, again->plans[0].houses, sizeof(w->plans[0].houses)));
    settle_free(again);
    brief.seed = seed;

    // Without the last boathouses' site everything else stays as it was.
    const Settlement *last = &w->plans[w->count - 1];
    CHECK(last->role == COAST_BOATHOUSE);
    for (size_t n = 0; n < count; ++n)
        sites[n].excluded = sites[n].role == last->role && sites[n].rank == last->rank;
    CHECK(settle_world(&brief, &again) == SETTLE_DONE && !find(again, last->role, last->rank));
    CHECK(!memcmp(w->plans, again->plans, (size_t)(w->count - 1) * sizeof(w->plans[0])));
    settle_free(again);
    for (size_t n = 0; n < count; ++n)
        sites[n].excluded = false;

    // A route through the first marina's outermost berth drops that marina.
    const Settlement *marina = &w->plans[1];
    CHECK(marina->role == COAST_MARINA);
    AtlasPoint at = marina->berths[marina->berth_count - 1].at;
    const AtlasPoint line[] = { { at.x - 400, at.z }, { at.x + 400, at.z } };
    const SettleRoute route = { 0, 2, 10 };
    brief.routes = &route;
    brief.route_points = line;
    brief.route_count = 1;
    SettleBlock block = settle_blocked(&brief, marina->docks, (size_t)marina->dock_count);
    CHECK(block.blocked && !block.end && block.clear_m < block.need_m && block.need_m == 16);
    CHECK(settle_world(&brief, &again) == SETTLE_DONE && !find(again, marina->role, marina->rank));
    bool dropped = false;
    for (int n = 0; n < again->drop_count; ++n)
        dropped = dropped
            || (again->drops[n].role == marina->role && again->drops[n].rank == marina->rank
                && again->drops[n].fault == SETTLE_BLOCKS_ROUTE);
    CHECK(dropped);
    settle_free(again);
    brief.route_count = 0;

    // Quotas hold, and the start is settled without one.
    memset(brief.quota, 0, sizeof(brief.quota));
    CHECK(settle_world(&brief, &again) == SETTLE_DONE && again->count == 1);
    CHECK(!memcmp(again->plans, w->plans, sizeof(w->plans[0])));
    settle_free(again);

    brief.quota[COAST_VILLAGE] = SETTLE_PLANS;
    CHECK(settle_world(&brief, &again) == SETTLE_BAD_INPUT && !again);
    brief.quota[COAST_VILLAGE] = 0;
    brief.site_count = 0;
    CHECK(settle_world(&brief, &again) == SETTLE_NO_START && !again);
    brief.site_count = count;
    sites[1] = sites[0];
    CHECK(settle_world(&brief, &again) == SETTLE_BAD_INPUT);
    sites[1].role = COAST_ROLES;
    CHECK(settle_world(&brief, &again) == SETTLE_BAD_INPUT);
    CHECK(settle_world(NULL, &again) == SETTLE_BAD_INPUT);
    settle_free(NULL);
    settle_free(w);
    free(ground);
    coast_place_free(&place);
    coast_free(&coast);
    return 0;
}

// Near its ends a route needs only the hull's own width.
static int check_routes(void)
{
    const AtlasPoint line[] = { { -300, 0 }, { 300, 0 } };
    const SettleRoute route = { 0, 2, 10 };
    const SettleBrief brief = { .routes = &route, .route_points = line, .route_count = 1 };
    const SettleLine near = { { -20, 400 }, { -20, 6 } }, far = { { -20, 400 }, { -20, 60 } };
    const SettleLine end = { { 280, 400 }, { 280, 16 } }, shut = { { 280, 400 }, { 280, 8 } };
    CHECK(settle_blocked(&brief, &near, 1).blocked && !settle_blocked(&brief, &far, 1).blocked);
    CHECK(!settle_blocked(&brief, &end, 1).blocked && settle_blocked(&brief, &shut, 1).end);
    CHECK(!settle_blocked(&brief, NULL, 0).blocked);
    return 0;
}

int main(void)
{
    if (check_random() || check_routes() || check_seed(5) || check_seed(9))
        return 1;
    puts("settle=ok");
    return 0;
}
