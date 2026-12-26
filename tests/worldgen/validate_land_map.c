#include "worldgen/cell_index.h"
#include "worldgen/land_map.h"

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

static CellRange diagonal(const void *context, size_t n)
{
    int size = *(const int *)context;
    return (CellRange) { (int)n - 1, (int)n - 1, (int)n - 2 + size, (int)n - 2 + size };
}

static int check_index(void)
{
    CellIndex index;
    int size = 2;
    CHECK(cell_index_create(&index, (CellRange) { 0, 0, 2, 2 }, 5, diagonal, &size));
    CellItems items = cell_index_items(&index, 1, 1);
    CHECK(items.count == 2 && items.item[0] == 1 && items.item[1] == 2);
    items = cell_index_items(&index, 1, 0);
    CHECK(items.count == 1 && items.item[0] == 1);
    CHECK(!cell_index_items(&index, 2, 0).count && !cell_index_items(&index, 3, 3).count);
    CHECK(!cell_index_items(&index, -1, 0).count);
    cell_index_destroy(&index);
    CHECK(!cell_index_create(&index, (CellRange) { 0, 0, -1, 2 }, 5, diagonal, &size));
    CHECK(!cell_index_create(&index, (CellRange) { 0, 0, 1 << 13, 1 << 12 }, 5, diagonal, &size));
    cell_index_destroy(&index);
    return 0;
}

// A slope of 1 in 10 from X -100 to 100 and Z 0 to 100, as two faces, then a flat face 50 m up over
// a part of it and one with no area. Mesh X is reflected.
static int check_land(void)
{
    const SurfacePoint vertices[] = { { 100, 0, 0 }, { -100, 20, 0 }, { -100, 20, 100 },
        { 100, 0, 100 }, { 0, 50, 0 }, { -40, 50, 0 }, { 0, 50, 40 }, { -50, 9, 50 } };
    const uint32_t faces[][3] = { { 0, 1, 2 }, { 0, 2, 3 }, { 4, 5, 6 }, { 1, 1, 7 } };
    LandMap *map = land_map_create(vertices, 8, faces, 4);
    CHECK(map);
    CHECK(fabs(land_map_height(map, -100, 0)) < 1e-9);
    CHECK(fabs(land_map_height(map, 50, 30) - 15) < 1e-9);
    CHECK(fabs(land_map_height(map, 5, 5) - 10.5) < 1e-9); // The first face wins.
    CHECK(isnan(land_map_height(map, 101, 50)) && isnan(land_map_height(map, 0, -1)));
    CHECK(isnan(land_map_height(map, NAN, 0)) && isnan(land_map_height(map, 1e300, 0)));

    double shares[8] = { 0 };
    // Over the shared edge once from each side, and the far edge of the slope from one.
    AtlasPoint a = { -90, 90 }, b = { -90, -10 };
    size_t count = land_map_crossings(map, a, b, shares, 8);
    CHECK(count >= 3);
    for (size_t n = 0; n < count && n < 8; ++n)
        CHECK(fabs(shares[n] - 0.85) < 1e-9 || fabs(shares[n] - 0.9) < 1e-9);
    shares[1] = -1;
    CHECK(land_map_crossings(map, a, b, shares, 1) == count && shares[1] == -1);
    CHECK(!land_map_crossings(map, a, (AtlasPoint) { NAN, 0 }, shares, 8));
    CHECK(
        !land_map_crossings(map, (AtlasPoint) { 500, 500 }, (AtlasPoint) { 600, 500 }, shares, 8));
    land_map_destroy(map);

    CHECK(!land_map_create(vertices, 7, faces, 4) && !land_map_create(vertices, 8, faces, 0));
    const SurfacePoint far[] = { { 0, 0, 0 }, { 9e5, 0, 0 }, { 0, 0, 9e5 }, { INFINITY, 0, 0 } };
    const uint32_t wide[][3] = { { 0, 1, 2 } }, endless[][3] = { { 0, 1, 3 } };
    CHECK(!land_map_create(far, 4, wide, 1) && !land_map_create(far, 4, endless, 1));
    land_map_destroy(NULL);
    return 0;
}

int main(void)
{
    if (check_index() || check_land())
        return EXIT_FAILURE;
    puts("land_map=ok");
    return EXIT_SUCCESS;
}
