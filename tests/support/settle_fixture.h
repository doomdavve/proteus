#ifndef PROTEUS_SETTLE_FIXTURE_H
#define PROTEUS_SETTLE_FIXTURE_H

#include "worldgen/coast_place.h"
#include "worldgen/settle.h"

#include <math.h>
#include <stdlib.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

// The coast of a seed, at 16 m and without hills, with the brief to settle it.
typedef struct {
    Coast coast;
    CoastPlace place;
    double *ground;
    SettleSite sites[SETTLE_SITES];
    SettleBrief brief;
} SettleFixture;

// Free the ground after use.
static inline bool settle_fixture(SettleFixture *f, uint32_t seed)
{
    const CoastGrid grid = { 375, 94, 16 };
    if (coast_candidate(grid, seed, 0, true, &f->coast) != COAST_DONE || !coast_accepted(&f->coast)
        || coast_place(&f->coast, &f->place) != COAST_DONE || f->place.spawn < 0)
        return false;
    const CoastPlace *place = &f->place;
    int side = place->side, ox = place->spawn % side, oy = place->spawn / side;
    if (!(f->ground = malloc((size_t)place->cells * sizeof(*f->ground))))
        return false;
    for (int i = 0; i < place->cells; ++i)
        f->ground[i] = fmax(0, place->height[i] / 1000.0);
    size_t count = 0;
    for (int r = 0; r < COAST_ROLES; ++r) {
        for (int n = 0; n < place->roles[r].count; ++n) {
            CoastSite s = place->roles[r].sites[n];
            if (place->reachable[s.approach])
                f->sites[count++] = (SettleSite) { .role = r,
                    .rank = n,
                    .approach = { (ox - s.approach % side) * 16, (oy - s.approach / side) * 16 },
                    .shore = { (ox - s.x) * 16, (oy - s.y) * 16 } };
        }
    }
    f->brief = (SettleBrief) { .ground = { side, 16, ox, oy, place->height, f->ground },
        .seed = seed,
        .sites = f->sites,
        .site_count = count,
        .quota = { 3, 4, 2, 15 } };
    return true;
}

#endif
