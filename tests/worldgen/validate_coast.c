/* Coasts from seeds: the same each time, sound in themselves, and refused for a bad grid. */
#include "worldgen/coast.h"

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

int main(void)
{
    static Coast a, b;
    CHECK(coast_candidate(grid, 5, 0, true, &a) == COAST_DONE);
    CHECK(coast_accepted(&a) && a.variants && a.skerries > 0 && !a.detail_withheld);
    if (sound(&a))
        return 1;
    CHECK(a.journey.fault == COAST_JOURNEY_OK && a.path_count > 0);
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
