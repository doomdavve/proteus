/* Mountain ranges laid over made-up coasts. */
#include "worldgen/range_place.h"

#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { SIDE = TERRAIN_RANGE_SIDE, N = TERRAIN_RANGE_COUNT, X0 = -4960, Z0 = 320 };

static uint8_t land[N];

static void island(int i, int j, int half_i, int half_j)
{
    for (int y = -half_j; y <= half_j; ++y)
        memset(land + (j + y) * SIDE + i - half_i, 1, (size_t)(2 * half_i + 1));
}

static bool inside(const TerrainRidge *r, TerrainKnot k)
{
    int x = r->along_z ? k.across : k.along, z = r->along_z ? k.along : k.across;
    int i = (x - X0) / 16, j = (z - Z0) / 16;
    return i >= 0 && j >= 0 && i < SIDE && j < SIDE && land[j * SIDE + i];
}

int main(void)
{
    static TerrainRangeShape a, b;
    static float base[N], out[N];
    const RangePlacement place = { 600, 90, 24, 1.7 };
    CHECK(!terrain_range_place(land, X0, Z0, 24, &place, &a)); // Open sea.
    island(90, 80, 60, 22); // A long island, a broad one, a narrow one and a holm.
    island(260, 220, 50, 70);
    island(60, 300, 4, 40);
    island(200, 40, 2, 2);
    CHECK(terrain_range_place(land, X0, Z0, 24, &place, &a));
    CHECK(terrain_range_place(land, X0, Z0, 24, &place, &b) && !memcmp(&a, &b, sizeof(a)));
    CHECK(a.ridge_count > 2 && a.ridge_count <= 24);
    CHECK(a.summit.height > 500 && a.summit.height <= 600);

    int highest = 0, both[2] = { 0, 0 };
    for (int r = 0; r < a.ridge_count; ++r) {
        const TerrainRidge *ridge = &a.ridges[r];
        ++both[ridge->along_z];
        int last = 1;
        for (; ridge->line[last].height; ++last) {
            CHECK(inside(ridge, ridge->line[last]) && ridge->line[last].height <= 600);
            CHECK(ridge->line[last].along % 16 == 0 && ridge->line[last].across % 16 == 0);
            if (ridge->line[last].height > highest)
                highest = ridge->line[last].height;
        }
        CHECK(last > 1);
    }
    CHECK(highest > 400 && both[0] && both[1]); // They follow the long and the tall island.

    // terrain_range takes the shape, raises only land and leaves the narrow places alone.
    for (int k = 0; k < N; ++k)
        base[k] = land[k] ? 10 : 0;
    TerrainField field = { SIDE, SIDE, X0, Z0, 16, 16, base, N, land, N, out, N };
    CHECK(terrain_range(&field, (TerrainSeed) { TERRAIN_RANGE_VERSION, 24 }, &a));
    int high = 0;
    for (int k = 0; k < N; ++k) {
        CHECK(land[k] || !out[k]);
        high += out[k] > 100;
    }
    CHECK(high > 1500 && out[300 * SIDE + 60] == 10 && out[40 * SIDE + 200] == 10);

    // Seeds differ on the same coast, and the number of ridges is a limit.
    CHECK(terrain_range_place(land, X0, Z0, 25, &place, &b) && memcmp(&a, &b, sizeof(a)));
    RangePlacement p = place;
    p.ridges = 2;
    CHECK(terrain_range_place(land, X0, Z0, 24, &p, &b) && b.ridge_count == 2);

    memset(&b, 7, sizeof(b));
    a = b;
    const RangePlacement bad[] = { { 63, 60, 24, 1.7 }, { 656, 90, 24, 1.7 }, { 600, 15, 24, 1.7 },
        { 80, 90, 24, 1.7 }, { 600, 90, 0, 1.7 }, { 600, 90, 129, 1.7 }, { 600, 90, 24, 0.4 },
        { 600, 90, 24, 4.1 } };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        CHECK(!terrain_range_place(land, X0, Z0, 24, &bad[i], &b));
    CHECK(!terrain_range_place(land, X0 + 8, Z0, 24, &place, &b));
    CHECK(!terrain_range_place(NULL, X0, Z0, 24, &place, &b));
    CHECK(!terrain_range_place(land, X0, Z0, 24, NULL, &b));
    land[5] = 2;
    CHECK(!terrain_range_place(land, X0, Z0, 24, &place, &b));
    CHECK(!memcmp(&a, &b, sizeof(a)));
    puts("range_place=ok");
    return 0;
}
