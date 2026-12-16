#include "worldgen/terrain_mesh.h"

#include "scenery/boat_scenery.h"
#include "scenery/boat_terrain.h"
#include "scenery/boat_water_atlas.h"
#include "scenery/boat_world_pack.h"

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

static TerrainMeshScratch work;
static TerrainPatch patch = { .seed = { 1, 22 }, .mountain = { 1472, 592, 400, 590 } };

// Two seam faces meet at the summit. The untouched neighbours share both protected
// points with an updated face.
static int seams(void)
{
    enum { N = 28, CENTRE = TERRAIN_PATCH_COUNT / 2 };
    BoatVec3 points[] = { { -1472, 1, 592 }, { -1456, 2, 592 }, { -1472, 2, 576 },
        { -1488, 2, 592 }, { -1456, 2, 576 }, { -1488, 2, 576 } };
    Triangle3D faces[] = { { { 1, 4, 2 }, { 1, 2, 3, 4 } }, { { 0, 1, 2 }, { 1, 2, 3, 4 } },
        { { 0, 2, 3 }, { 1, 2, 3, 4 } }, { { 1, 4, 2 }, { 1, 2, 3, 4 } },
        { { 2, 3, 5 }, { 1, 2, 3, 4 } } };
    unsigned short ground[N * N] = { 0 };
    TerrainMesh mesh = { points, 6, faces, 5, 1, 4, ground, N, N, 1040, 160, 32 };
    patch.writable[CENTRE] = 1;
    patch.mountain.height = 500.125f; // 50012.5 cm ties down to even.
    ground[13 * N + 13] = 60000;

    mesh.columns--;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    mesh.columns++;
    patch.writable[CENTRE] = 2;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    patch.writable[CENTRE] = 1;
    faces[0].vertices[0] = 0;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    faces[0].vertices[0] = 1;
    faces[4].vertices[0] = 0;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    faces[4].vertices[0] = 2;
    faces[4].vertices[2] = 6;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    faces[4].vertices[2] = 5;
    faces[2].vertices[2] = 2;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    faces[2].vertices[2] = 3;
    points[4] = points[0];
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    points[4] = (BoatVec3) { -1456, 2, 576 };
    points[0].x += 0.125f;
    CHECK(!terrain_mesh_apply(&mesh, &patch, &work));
    points[0].x -= 0.125f;
    CHECK(points[0].y == 1 && faces[1].color.r == 1 && ground[14 * N + 14] == 0);

    CHECK(terrain_mesh_apply(&mesh, &patch, &work));
    CHECK(points[0].y == 500.125f && work.face_count == 2);
    for (int i = 1; i < 6; ++i)
        CHECK(points[i].y == 2);
    for (int i = 0; i < 5; ++i)
        CHECK(faces[i].color.r == ((i == 1 || i == 2) ? 109 : 1) && faces[i].color.a == 4);
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            bool near = (i == 13 || i == 14) && (j == 13 || j == 14);
            CHECK(ground[j * N + i] == (i == 13 && j == 13 ? 60000 : near ? 50012 : 0));
        }
    return 0;
}

// The Python fixture supplies one exported sidecar followed by bad inputs.
static int sidecars(int argc, char **argv)
{
    CHECK(argc >= 5);
    static BoatWorldPack pack;
    CHECK(boat_world_pack_load(&pack, argv[2], NULL));
    CHECK(boat_water_atlas_of(&pack.map));
    BoatGeneratedIdentity id = pack.world.identity;
    TerrainPatch actual;
    CHECK(boat_terrain_load(&actual, argv[3], &id));
    CHECK(actual.seed.version == 1 && actual.seed.seed == 22);
    CHECK(actual.mountain.x == 1472 && actual.mountain.z == 592 && actual.mountain.radius == 400
        && actual.mountain.height == 590);
    int count = 0;
    for (int i = 0; i < TERRAIN_PATCH_COUNT; ++i)
        count += actual.writable[i];
    CHECK(count == 1319);
    unsigned char before[sizeof(actual)];
    memcpy(before, &actual, sizeof(actual));
    for (int i = 4; i < argc; ++i) {
        CHECK(!boat_terrain_load(&actual, argv[i], &id));
        CHECK(!memcmp(before, &actual, sizeof(actual)));
    }
    id.seed_set = false;
    CHECK(!boat_terrain_load(&actual, argv[3], &id));
    id = pack.world.identity;
    id.content_sha256[63] ^= 1;
    CHECK(!boat_terrain_load(&actual, argv[3], &id));
    CHECK(!memcmp(before, &actual, sizeof(actual)));
    CHECK(boat_terrain_load(&actual, argv[3], &pack.world.identity));
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

// Optional NG6 fixture. Supply both Lofoten packs with their atlases and the
// bound v1 sidecar. Never mutate the loader's borrowed storage.
static int compare(const char *control, const char *offline, const char *path)
{
    static BoatWorldPack a, b;
    CHECK(boat_world_pack_load(&a, control, NULL));
    CHECK(boat_world_pack_load(&b, offline, NULL));
    CHECK(boat_water_atlas_of(&a.map) && boat_water_atlas_of(&b.map));
    CHECK(!boat_terrain_load(&patch, path, &b.world.identity));
    CHECK(boat_terrain_load(&patch, path, &a.world.identity));
    const BoatGeneratedGround *g = &a.world.ground;
    size_t nv = 392631, nt = a.scenery.triangle_count;
    size_t vb = nv * sizeof(BoatVec3), tb = nt * sizeof(Triangle3D);
    size_t gb = (size_t)g->columns * g->rows * sizeof(*g->cm);
    CHECK(nt == b.scenery.triangle_count && g->columns == b.world.ground.columns
        && g->rows == b.world.ground.rows);
    CHECK((uintptr_t)a.scenery.triangles - (uintptr_t)a.scenery.vertices == vb);
    CHECK((uintptr_t)b.scenery.triangles - (uintptr_t)b.scenery.vertices == vb);
    TerrainMesh mesh = { malloc(vb), nv, malloc(tb), nt, a.water.triangle_count,
        boat_scenery_of(&a.map)->bridge_first_triangle, malloc(gb), g->columns, g->rows, g->x0,
        g->z0, g->step };
    CHECK(mesh.vertices && mesh.triangles && mesh.ground);
    memcpy(mesh.vertices, a.scenery.vertices, vb);
    memcpy(mesh.triangles, a.scenery.triangles, tb);
    memcpy(mesh.ground, g->cm, gb);
    CHECK(terrain_mesh_apply(&mesh, &patch, &work));
    size_t raised = 0, changed = 0;
    for (size_t i = 0; i < nv; ++i)
        raised += mesh.vertices[i].y > a.scenery.vertices[i].y;
    for (size_t i = 0; i < gb / sizeof(*g->cm); ++i)
        changed += mesh.ground[i] != g->cm[i];
    CHECK(raised == 195 && work.face_count == 503 && changed == 67);
    CHECK(memcmp(mesh.vertices, b.scenery.vertices, vb) == 0);
    CHECK(memcmp(mesh.triangles, b.scenery.triangles, tb) == 0);
    CHECK(memcmp(mesh.ground, b.world.ground.cm, gb) == 0);
    free(mesh.vertices);
    free(mesh.triangles);
    free(mesh.ground);
    CHECK(boat_world_pack_leave(&a) && boat_world_pack_leave(&b));
    puts("terrain mesh and ground match offline bake");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 1)
        return seams();
    if (!strcmp(argv[1], "--sidecars"))
        return sidecars(argc, argv);
    CHECK(argc == 4);
    return compare(argv[1], argv[2], argv[3]);
}
