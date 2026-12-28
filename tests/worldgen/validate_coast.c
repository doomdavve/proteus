/* Coasts from seeds: the same each time, sound in themselves, and refused for a bad grid. */
#include "worldgen/coast.h"
#include "worldgen/coast_place.h"
#include "worldgen/coast_routes.h"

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

static const CoastGrid grid = { 375, 94, 16 };

// The layout as the rest of a bake relies on it.
static int sound(const Coast *c)
{
    CHECK(c->side == 565 && c->cells == coast_cells(grid));
    int32_t land = 0, inside = 0;
    for (int32_t i = 0; i < c->cells; ++i) {
        CHECK((c->kind[i] == COAST_LAND) == (c->land[i] > 0));
        CHECK((c->kind[i] == COAST_LAND) == (c->height[i] > 0 && c->kind[i] != COAST_BORDER));
        CHECK(c->land[i] <= c->island_count && !c->pass6[i] == !c->open[i]);
        CHECK(!c->pass10[i] || c->pass6[i]);
        int32_t x = i % c->side, y = i / c->side;
        if (x >= 95 && x < 470 && y >= 95 && y < 470) {
            ++inside;
            land += c->kind[i] == COAST_LAND;
        }
    }
    CHECK(land > inside / 4 && land < inside * 3 / 5); // Controls ask for 30 to 52 %.
    for (int32_t n = 0; n < c->passage_count; ++n) {
        const CoastPassage *p = &c->passages[n];
        CHECK(p->width_m >= 40 && p->width_m <= 250 && p->length_m >= 400 && p->count >= 3);
        CHECK(p->banks[0] >= 1 && p->banks[1] <= c->island_count);
        for (int32_t k = 0; k < p->count; ++k)
            CHECK(c->pass6[c->passage_cells[p->first + k]]);
    }
    for (int r = 0; r < COAST_ROLES; ++r)
        for (int32_t n = 0; n < c->roles[r].count; ++n)
            CHECK(c->pass6[c->roles[r].sites[n].approach]);
    return 0;
}

// The boat starts in clear water with a run ahead, and the turn keeps every site before its water.
static int placed(const Coast *c)
{
    static CoastPlace p;
    CHECK(coast_place(c, &p) == COAST_DONE);
    CHECK(p.spawn >= 0 && p.turns >= 0 && p.turns < 4 && p.run >= 10);
    CHECK(p.roles[p.role].sites[p.site].approach == p.spawn && p.reachable[p.spawn]);
    for (int32_t n = 0; n <= p.run; ++n)
        CHECK(p.clear_m[p.spawn + n * p.side] >= 18);
    int32_t joined = 0;
    for (int32_t i = 0; i < p.cells; ++i) {
        joined += p.reachable[i];
        CHECK(!p.reachable[i] || p.height[i] <= 0);
    }
    CHECK(joined == p.reachable_count);
    for (int r = 0; r < COAST_ROLES; ++r) {
        for (int32_t n = 0; n < p.roles[r].count; ++n) {
            const CoastSite *a = &c->roles[r].sites[n], *b = &p.roles[r].sites[n];
            CHECK(a->score == b->score && c->clear_m[a->approach] == p.clear_m[b->approach]);
            CHECK(c->height[a->y * c->side + a->x] == p.height[b->y * p.side + b->x]);
        }
    }
    coast_place_free(&p);
    coast_place_free(&p);
    CHECK(!p.height && coast_place(NULL, &p) == COAST_BAD_INPUT);

    // Without a village or marina there is nowhere to start.
    static Coast none;
    none = *c;
    none.roles[COAST_VILLAGE].count = none.roles[COAST_MARINA].count = 0;
    CHECK(coast_place(&none, &p) == COAST_DONE && p.spawn == -1 && !p.height);
    return 0;
}

// Routes are unbroken, over water clear for their hull.
static int routed(const Coast *c)
{
    CoastRoutes r;
    CHECK(coast_routes(c, NULL, -1, COAST_LAUNCHES, &r) == COAST_DONE);
    CHECK(r.ok && r.tried == 3 && r.leg_count <= COAST_LEGS && r.score > 1700);
    CHECK(r.legs[r.leg_count - 1].kind == COAST_LEG_TRIP && r.legs[r.leg_count - 1].passages >= 2);
    for (int32_t n = 0; n < r.leg_count; ++n) {
        const CoastLeg *leg = &r.legs[n];
        const int32_t *cells = r.cells + leg->first;
        CHECK(leg->fault != COAST_LEG_OK || leg->count > 0);
        CHECK(leg->first + leg->count <= r.cell_count);
        for (int32_t k = 0; k < leg->count; ++k) {
            CHECK((leg->hull_m == 6 ? c->pass6 : c->pass10)[cells[k]]);
            int32_t dx = k ? cells[k] % c->side - cells[k - 1] % c->side : 0;
            int32_t dy = k ? cells[k] / c->side - cells[k - 1] / c->side : 0;
            CHECK(abs(dx) <= 1 && abs(dy) <= 1);
        }
    }
    coast_routes_free(&r);
    coast_routes_free(&r);
    CHECK(coast_routes(c, NULL, 0, 1, &r) == COAST_BAD_INPUT && !r.legs);
    CHECK(coast_routes(c, NULL, -1, 0, &r) == COAST_BAD_INPUT);
    CHECK(coast_routes(c, NULL, c->cells, 1, &r) == COAST_BAD_INPUT);
    return 0;
}

int main(void)
{
    static Coast a, b;
    CHECK(coast_candidate(grid, 5, 0, true, &a) == COAST_DONE);
    CHECK(coast_accepted(&a) && a.variants && a.skerries > 0 && !a.detail_withheld);
    if (sound(&a))
        return 1;
    CHECK(a.journey.fault == COAST_JOURNEY_OK && a.path_count > 0);
    if (placed(&a) || routed(&a))
        return 1;
    CHECK(coast_candidate(grid, 5, 0, true, &b) == COAST_DONE);
    CHECK(!memcmp(a.height, b.height, (size_t)a.cells * sizeof(*a.height)));
    CHECK(!memcmp(a.roles, b.roles, sizeof(a.roles)) && a.path_count == b.path_count);
    coast_free(&b);

    // A rejected coast is described as well.
    CHECK(coast_candidate(grid, 3, 0, true, &b) == COAST_DONE);
    CHECK(!coast_accepted(&b) && !b.variants && !sound(&b));
    coast_free(&b);
    coast_free(&b);
    CHECK(!b.height && !b.cells);

    // Its analysis alone, on the same heights.
    CHECK(coast_analyse(grid, a.height, a.journey.launch, 50, &b) == COAST_DONE);
    CHECK(b.journey.role == -1 && b.journey_ok && b.passage_count == a.passage_count);
    coast_free(&b);

    const CoastGrid bad[]
        = { { 375, 94, 0 }, { 375, 10, 16 }, { 8, 94, 16 }, { 1000, 94, 16 }, { -375, 94, 16 } };
    for (size_t n = 0; n < sizeof(bad) / sizeof(bad[0]); ++n) {
        CHECK(!coast_cells(bad[n]));
        CHECK(coast_candidate(bad[n], 5, 0, true, &b) == COAST_BAD_INPUT && !b.height);
    }
    CHECK(coast_candidate(grid, 5, -1, true, &b) == COAST_BAD_INPUT);
    CHECK(coast_analyse(grid, a.height, a.cells, 50, &b) == COAST_BAD_INPUT);
    CHECK(coast_analyse(grid, a.height, -1, 4000, &b) == COAST_BAD_INPUT);
    coast_free(&a);
    puts("coast=ok");
    return 0;
}
