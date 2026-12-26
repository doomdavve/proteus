#include "worldgen/water_map.h"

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

enum { CELLS = 12, WATER = 2 * CELLS * CELLS, LAND = 2 * CELLS };

// Open water of 16 m cells around the origin, with a row of land along its far side.
static SurfaceFace water[WATER], land[LAND];

static void lay(SurfaceFace *faces, int columns, int rows, int z0, double far)
{
    for (int j = 0; j < rows; ++j) {
        for (int i = 0; i < columns; ++i) {
            double x = 16 * (i - CELLS / 2), z = z0 + 16 * j;
            SurfacePoint a = { x, 0, z }, b = { x + 16, 0, z }, c = { x + 16, far, z + 16 },
                         d = { x, far, z + 16 };
            *faces++ = (SurfaceFace) { { a, b, c } };
            *faces++ = (SurfaceFace) { { a, c, d } };
        }
    }
}

static double area(SurfacePoint a, SurfacePoint b, SurfacePoint c)
{
    return ((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x)) / 2;
}

static double water_area(const WaterMesh *mesh)
{
    double sum = 0;
    for (size_t i = 0; i < mesh->water_count; ++i) {
        const uint32_t *f = mesh->faces[i];
        sum -= area(mesh->vertices[f[0]], mesh->vertices[f[1]], mesh->vertices[f[2]]);
    }
    return sum;
}

static WaterCutter dock(double x, double z, double heading, double length)
{
    double c = cos(heading), s = sin(heading), w = 2.1;
    return (WaterCutter) { { { x + w * s, z - w * c },
        { x + w * s + length * c, z - w * c + length * s },
        { x - w * s + length * c, z + w * c + length * s }, { x - w * s, z + w * c } } };
}

static int check_cut(void)
{
    WaterTerrain *terrain = water_terrain_create(water, WATER, land, LAND);
    CHECK(terrain);
    WaterMesh whole, cut, again;
    CHECK(water_mesh_cut(terrain, NULL, 0, &whole));
    CHECK(whole.water_count == WATER && whole.face_count == WATER + LAND);
    CHECK(whole.vertex_count == (CELLS + 1) * (CELLS + 2) && !whole.removed_count);
    const double total = 256.0 * CELLS * CELLS;
    CHECK(water_area(&whole) == total);

    // Two docks that cross, and one outside the water.
    WaterCutter docks[] = { dock(-30, 5, 0.4, 60), dock(-3, -20, 1.9, 50), dock(900, 900, 0, 40) };
    CHECK(water_mesh_cut(terrain, docks, 3, &cut));
    double removed = 0;
    for (size_t i = 0; i < cut.removed_count; ++i)
        removed += area(cut.removed[i].p[0], cut.removed[i].p[1], cut.removed[i].p[2]);
    CHECK(removed > 4.2 * 100 && removed < 4.2 * 110);
    CHECK(fabs(water_area(&cut) + removed - total) < 0.05);
    CHECK(cut.face_count - cut.water_count == LAND);
    for (size_t i = 0; i < LAND; ++i)
        CHECK(cut.land[i] == i);

    // A cut leaves the terrain as it was, and repeats exactly.
    CHECK(water_mesh_cut(terrain, docks, 3, &again));
    CHECK(again.vertex_count == cut.vertex_count && again.face_count == cut.face_count);
    CHECK(!memcmp(again.vertices, cut.vertices, cut.vertex_count * sizeof(*cut.vertices)));
    CHECK(!memcmp(again.faces, cut.faces, cut.face_count * sizeof(*cut.faces)));
    water_mesh_free(&again);
    CHECK(water_mesh_cut(terrain, NULL, 0, &again));
    CHECK(again.vertex_count == whole.vertex_count
        && !memcmp(again.faces, whole.faces, whole.face_count * sizeof(*whole.faces)));
    water_mesh_free(&again);
    water_mesh_free(&cut);
    water_mesh_free(&whole);
    water_terrain_destroy(terrain);
    return 0;
}

// A pier across the whole water parts it in two. The shore runs round both halves.
static int check_queries(void)
{
    WaterTerrain *terrain = water_terrain_create(water, WATER, NULL, 0);
    WaterCutter pier = dock(-100, 5, 0, 200);
    WaterMesh mesh;
    WaterCheck check;
    CHECK(terrain && water_mesh_cut(terrain, &pier, 1, &mesh));
    const uint32_t (*faces)[3] = (const uint32_t (*)[3])mesh.faces;
    const SurfacePoint *points = mesh.vertices;
    uint8_t *sliver = malloc(mesh.water_count);
    CHECK(sliver && !water_check_slivers(points, faces, mesh.water_count, 1e-4, true, sliver));
    CHECK(water_check(points, mesh.vertex_count, faces, mesh.water_count, &check) == WATER_SOUND);
    CHECK(check.body_count == 2 && check.body_faces[0] + check.body_faces[1] == mesh.water_count);

    WaterMap *map = water_map_create(points, mesh.vertex_count, faces, check.body, mesh.water_count,
        (const uint32_t (*)[2])check.shore, check.shore_count);
    CHECK(map);
    CHECK(water_map_body(map, 7, -40) == 0 && water_map_body(map, 7, 40) == 1);
    CHECK(water_map_body(map, 7, 5) == -1 && water_map_body(map, 97, 0) == -1);
    CHECK(water_map_body(map, NAN, 0) == -1 && water_map_body(map, 1e300, 0) == -1);
    CHECK(fabs(water_map_shore(map, 7, -20, 64) - 22.9) < 1e-3);
    CHECK(water_map_shore(map, 7, -20, 8) == 8 && water_map_shore(map, 500, 0, 1e9) == 64);
    CHECK(fabs(water_map_shore(map, 100, -50, 64) - 4) < 1e-9);
    water_map_destroy(map);
    water_map_destroy(NULL);

    // A missing face leaves a hole with a closed shore. A doubled one crowds its edges.
    water_check_free(&check);
    CHECK(water_check(points, mesh.vertex_count, faces + 1, mesh.water_count - 1, &check)
        == WATER_SOUND);
    water_check_free(&check);
    memcpy(mesh.faces[0], mesh.faces[1], sizeof(*mesh.faces));
    memcpy(mesh.faces[2], mesh.faces[1], sizeof(*mesh.faces));
    CHECK(water_check(points, mesh.vertex_count, faces, 3, &check) == WATER_CROWDED_EDGE);
    CHECK(check.shared == 3);
    water_check_free(&check);
    CHECK(water_check(points, 2, faces, 3, &check) == WATER_BAD_INPUT);
    water_check_free(&check);
    free(sliver);
    water_mesh_free(&mesh);
    water_terrain_destroy(terrain);
    return 0;
}

static int check_rejects(void)
{
    SurfaceFace bad = water[0];
    WaterMesh mesh;
    CHECK(!water_terrain_create(NULL, 0, land, LAND));
    bad.p[1].z = NAN;
    CHECK(!water_terrain_create(&bad, 1, NULL, 0));
    bad.p[1].z = 2e6;
    CHECK(!water_terrain_create(water, WATER, &bad, 1));
    // Too wide to index.
    SurfaceFace wide = { { { -9e5, 0, -9e5 }, { 9e5, 0, -9e5 }, { 0, 0, 9e5 } } };
    CHECK(!water_terrain_create(&wide, 1, NULL, 0));
    WaterTerrain *terrain = water_terrain_create(water, WATER, NULL, 0);
    WaterCutter cutter = dock(INFINITY, 0, 0, 40);
    CHECK(terrain && !water_mesh_cut(terrain, &cutter, 1, &mesh) && !mesh.vertices);
    water_mesh_free(&mesh);
    water_terrain_destroy(terrain);
    water_terrain_destroy(NULL);
    return 0;
}

int main(void)
{
    lay(water, CELLS, CELLS, -16 * CELLS / 2, 0);
    lay(land, CELLS, 1, 16 * CELLS / 2, 5);
    if (check_cut() || check_queries() || check_rejects())
        return EXIT_FAILURE;
    puts("water_mesh=ok");
    return EXIT_SUCCESS;
}
