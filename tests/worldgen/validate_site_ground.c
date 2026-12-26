#include "worldgen/site_ground.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { SIDE = 41 };

// A straight coast at x = 0 with land towards +x, rising 1 in 10, on a 16 m grid around the origin.
static int32_t height[SIDE * SIDE];
static double shaped[SIDE * SIDE];
static const SiteGround ground = { SIDE, 16, 20, 20, height, shaped };

static SiteRect square(double x, double z, double half)
{
    return (SiteRect) { x, z, half, half, 1, 0 };
}

static int check_ground(void)
{
    CHECK(fabs(site_height(&ground, 50, 7) - 4.9995) < 1e-9);
    CHECK(fabs(site_height(&ground, -50, 7) + 5) < 1e-3 && site_surface(&ground, -50, 7) == 0);
    // The outermost cells go on past the grid.
    CHECK(fabs(site_surface(&ground, 1000, -1e4) - 100) < 1e-6);
    CHECK(!isnan(site_height(&ground, 1e9, -1e9)));
    AtlasPoint up = site_uphill(&ground, 3, 50, 10, false);
    CHECK(fabs(up.x - 1) < 1e-12 && fabs(up.z) < 1e-9);
    CHECK(site_dry(&ground, square(20, 0, 8), 0.6, 2, 0));
    CHECK(!site_dry(&ground, square(20, 0, 8), 0.6, 2, 10));
    CHECK(site_wet(&ground, square(-20, 0, 8), 0.03, 2, 0));
    CHECK(!site_wet(&ground, square(0, 0, 8), 0.03, 2, 0));
    double low, high;
    site_relief(&ground, square(20, 0, 8), 2, &low, &high);
    CHECK(fabs(low - 1.2) < 1e-9 && fabs(high - 2.8) < 1e-9);
    return 0;
}

static int check_obstacles(void)
{
    const SiteObstacle all[] = { { square(40, 0, 5), SITE_BUILDING, -1 },
        { square(-20, 0, 5), SITE_DOCK, 3 }, { square(40, 60, 5), SITE_OTHER, -1 } };
    CHECK(site_free(all, 3, square(52, 0, 5), 1.9, -1)
        && !site_free(all, 3, square(52, 0, 5), 2.1, -1));
    CHECK(site_free(all, 3, square(-9.9, 0, 5), 4, -1)
        && !site_free(all, 3, square(-10, 0, 5), 0, -1));
    CHECK(
        site_free(all, 3, square(-10, 0, 5), 0, 3) && !site_free(all, 3, square(-10, 0, 5), 0, 2));
    CHECK(site_free(NULL, 0, square(0, 0, 5), 9, -1));

    AtlasPoint a = { 40, -30 }, b = { 40, 30 }, c = { 48, -30 }, d = { 48, 30 }, steep = { 1e3, 0 };
    CHECK(!site_path_clear(&ground, all, 3, a, b, 0) && site_path_clear(&ground, all, 3, c, d, 0));
    CHECK(!site_path_clear(&ground, all, 3, a, b, 2) && site_path_clear(&ground, all, 3, c, d, 2));
    CHECK(!site_path_clear(&ground, all, 3, c, d, 6));
    CHECK(!site_path_clear(&ground, NULL, 0, a, (AtlasPoint) { -40, 0 }, 0));
    CHECK(site_path_clear(&ground, NULL, 0, a, steep, 0));
    return 0;
}

static int check_fronts(void)
{
    SiteShore *shore = site_shore_create(&ground, 0, 0, 80, 4);
    CHECK(shore && site_shore_covers(shore, 80, -80) && !site_shore_covers(shore, 81, 0));
    CHECK(fabs(site_shore_at(shore, 40, 0) - 38) < 1e-9
        && fabs(site_shore_at(shore, -40, 0) + 42) < 1e-9);
    CHECK(site_shore_least(shore, square(40, 0, 10), 5, 0) < 28.1);
    CHECK(!site_shore_create(&ground, 0, 0, 80, 0) && !site_shore_create(&ground, 0, 0, NAN, 4));

    SiteRect reserved = square(0, 48, 10);
    SiteFrontQuery query = { .length = 40,
        .radius = 60,
        .spread = 3,
        .step = 4,
        .reserved = &reserved,
        .reserved_count = 1,
        .toward = { 50, 0 },
        .facing = true };
    size_t limit = site_front_limit(&query);
    CHECK(limit == 21 * 21 && site_front_samples(&query) == 11);
    SiteFront *fronts = malloc(limit * sizeof(*fronts));
    size_t count = fronts ? site_fronts(&ground, shore, &query, fronts) : 0;
    CHECK(count > 10);
    CHECK(fronts[0].x == 0 && fronts[0].z == 0 && fabs(fronts[0].angle) < 1e-9);
    for (size_t i = 0; i < count; ++i) {
        CHECK(!site_rect_holds(reserved, fronts[i].x, fronts[i].z, 6));
        CHECK(fabs(fronts[i].x + fronts[i].middle) <= 1);
        CHECK(!i || fronts[i - 1].score <= fronts[i].score);
    }
    // No front faces away from a village out at sea.
    query.toward.x = -50;
    CHECK(!site_fronts(&ground, shore, &query, fronts));
    query.length = 16 * SITE_FRONT_SAMPLES;
    CHECK(!site_front_limit(&query) && !site_fronts(&ground, shore, &query, fronts));
    free(fronts);
    site_shore_destroy(shore);
    site_shore_destroy(NULL);
    return 0;
}

int main(void)
{
    for (int j = 0; j < SIDE; ++j) {
        for (int i = 0; i < SIDE; ++i) {
            int x = 16 * (20 - i);
            height[j * SIDE + i] = 100 * x;
            shaped[j * SIDE + i] = fmax(0, 0.1 * x);
        }
    }
    if (check_ground() || check_obstacles() || check_fronts())
        return EXIT_FAILURE;
    puts("site_ground=ok");
    return EXIT_SUCCESS;
}
