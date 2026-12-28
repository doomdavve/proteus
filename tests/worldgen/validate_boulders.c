#include "worldgen/boulders.h"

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

enum { EDGES = 500 };

static const BoulderStyle style = { 10, 0.5, 2, 20, { 110, 108, 100 } };

// A straight shore along z at x = 0, with land towards -x that rises RISE per metre.
static void straight(double rise, BoulderShore out[EDGES])
{
    for (int n = 0; n < EDGES; ++n)
        out[n] = (BoulderShore) { { 0, 0, 8 * n }, { 0, 0, 8 * n + 8 }, { -8, 8 * rise, 8 * n } };
}

static int check_faces(const Boulder *r)
{
    BoulderFace f[BOULDER_FACES];
    int count = boulder_faces(r, &style, f), rings = r->radius >= 0.9 ? 3 : 2;
    CHECK(count == 2 * (rings - 1) * r->sides + r->sides - 2 && count <= BOULDER_FACES);
    double low = INFINITY, high = -INFINITY;
    for (int n = 0; n < count; ++n) {
        for (int k = 0; k < 3; ++k) {
            low = fmin(low, f[n].corners[k].y);
            high = fmax(high, f[n].corners[k].y);
        }
    }
    CHECK(low < fmin(r->level, r->ground) && low >= -1.4 && high > r->ground); // Sunk in.
    // All faces wind the same way, seen from inside.
    double y = (low + high) / 2;
    for (int n = 0; n < count; ++n) {
        const BoulderPoint *p = f[n].corners;
        double ux = p[1].x - p[0].x, uy = p[1].y - p[0].y, uz = p[1].z - p[0].z;
        double vx = p[2].x - p[0].x, vy = p[2].y - p[0].y, vz = p[2].z - p[0].z;
        double out = (uy * vz - uz * vy) * (p[0].x - r->x) + (uz * vx - ux * vz) * (p[0].y - y)
            + (ux * vy - uy * vx) * (p[0].z - r->z);
        CHECK(out < 0);
    }
    return 0;
}

int main(void)
{
    static BoulderShore shore[EDGES];
    straight(0.25, shore);
    Boulders a, b;
    CHECK(boulders_place(&style, 7, shore, EDGES, NULL, 0, NULL, 0, &a));
    // Clusters of two on average, 0.1 to 3 of them per 10 m.
    CHECK(a.count > 200 && a.count < 2400);
    size_t wet = 0;
    for (size_t n = 0; n < a.count; ++n) {
        const Boulder *r = &a.rocks[n];
        CHECK(r->radius >= 0.37 && r->radius <= 2 && r->x >= -2 && r->x <= 1.8);
        CHECK(fabs(r->level + 0.25 * r->x) < 1e-9 && r->ground == fmax(-0.35, r->level));
        wet += r->x > 0;
        if (check_faces(r))
            return 1;
    }
    CHECK(wet > a.count / 5 && wet < a.count * 3 / 5);
    CHECK(boulders_place(&style, 7, shore, EDGES, NULL, 0, NULL, 0, &b) && a.count == b.count);
    CHECK(!memcmp(a.rocks, b.rocks, a.count * sizeof(*a.rocks)));
    boulders_free(&b);
    CHECK(boulders_place(&style, 8, shore, EDGES, NULL, 0, NULL, 0, &b));
    CHECK(b.count && memcmp(&a.rocks[0], &b.rocks[0], sizeof(*a.rocks)));
    boulders_free(&b);

    // All that fit, or an even selection.
    static BoulderFace faces[60000];
    size_t drawn, all = boulders_mesh(&a, &style, 60000, faces, &drawn);
    CHECK(drawn == a.count && all > 0);
    size_t some = boulders_mesh(&a, &style, all / 3, faces, &drawn);
    CHECK(some <= all / 3 && drawn > a.count / 4 && drawn < a.count * 2 / 5);
    CHECK(!boulders_mesh(&a, &style, 0, faces, &drawn) && !drawn);

    // They keep 6 m from what stands there. Dropping rocks moves no other.
    const SiteRect house = { 0, 2000, 10, 600, 1, 0 };
    const SettleLine path = { { -5, 400 }, { -5, 900 } };
    CHECK(boulders_place(&style, 7, shore, EDGES, &house, 1, &path, 1, &b));
    CHECK(b.count && b.count < a.count);
    size_t k = 0;
    for (size_t n = 0; n < b.count; ++n) {
        double z = b.rocks[n].z;
        CHECK((z < 1394 || z > 2606) && (z < 400 || z > 900));
        while (k < a.count && memcmp(&a.rocks[k], &b.rocks[n], sizeof(*a.rocks)))
            ++k;
        CHECK(k < a.count);
    }
    boulders_free(&b);

    straight(7.5, shore); // A cliff: only at its foot, in the water.
    CHECK(boulders_place(&style, 7, shore, EDGES, NULL, 0, NULL, 0, &b) && b.count);
    for (size_t n = 0; n < b.count; ++n)
        CHECK(b.rocks[n].x > 0 && b.rocks[n].ground == -0.35);
    boulders_free(&b);

    const BoulderShore flat = { { 0, 0, 0 }, { 0, 0, 90 }, { 0, 0, 40 } };
    CHECK(boulders_place(&style, 7, &flat, 1, NULL, 0, NULL, 0, &b) && !b.count && !b.rocks);
    BoulderStyle bad = style;
    bad.every_m = 0;
    CHECK(!boulders_place(&bad, 7, shore, EDGES, NULL, 0, NULL, 0, &b) && !b.rocks);
    boulders_free(&a);
    puts("boulders=ok");
    return 0;
}
