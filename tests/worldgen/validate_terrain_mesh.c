#include "worldgen/terrain_mesh.h"

#include "scenery/boat_scenery.h"
#include "scenery/boat_terrain.h"
#include "scenery/boat_water_atlas.h"
#include "scenery/boat_world_pack.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { LOFOTEN_VERTICES = 392631 };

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

    // Range replay must also reject a late structure sharing the summit, after
    // both incident terrain faces have already been staged.
    static TerrainRangeScratch scratch;
    static TerrainRange range = { .seed = { 2, 22 }, .shape = &terrain_range_lofoten };
    static unsigned short full[188 * 188];
    range.writable[205 * TERRAIN_RANGE_SIDE + 129] = 1;
    TerrainMesh large = { points, 6, faces, 5, 1, 4, full, 188, 188, -592, -2688, 32 };
    faces[4].vertices[0] = 0;
    CHECK(!terrain_mesh_apply_range(&large, &range, &scratch));
    faces[4].vertices[0] = 2;
    large.x0 += 8; // Off the 16 m grid.
    CHECK(!terrain_mesh_apply_range(&large, &range, &scratch));
    large.x0 -= 8;
    --large.rows;
    CHECK(!terrain_mesh_apply_range(&large, &range, &scratch));
    CHECK(points[0].y == 1 && faces[1].color.r == 1 && !full[102 * 188 + 64]);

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

// The Python fixture supplies a good sidecar, a well-formed patch outside the mesh and bad inputs.
static int sidecars(int argc, char **argv)
{
    CHECK(argc >= 6);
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
    for (int i = 5; i < argc; ++i) {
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
    id = pack.world.identity;
    BoatVec2 summit = { 1472, 592 };
    float before_height = boat_generated_ground(&pack.world.ground, summit);
    CHECK(boat_world_pack_leave(&pack));
    BoatWorldPackFailure failure;
    for (int i = 4; i <= 5; ++i) {
        CHECK(!boat_world_pack_load_terrain(&pack, argv[2], argv[i], &failure));
        CHECK(failure.stage == BOAT_WORLD_PACK_OPEN);
        CHECK(!strcmp(failure.rule, i == 4 ? "terrain_mesh" : "terrain_patch"));
        CHECK(!pack.arena && !pack.map.generation && !pack.terrain_version);
    }
    CHECK(boat_world_pack_load_terrain(&pack, argv[2], argv[3], NULL));
    CHECK(pack.terrain_version == 1 && boat_water_atlas_of(&pack.map));
    CHECK(!strcmp(pack.world.identity.content_sha256, id.content_sha256));
    CHECK(boat_generated_ground(&pack.world.ground, summit) > before_height);
    uint64_t generation = pack.map.generation;
    CHECK(boat_generated_borrow(generation));
    CHECK(!boat_world_pack_leave(&pack));
    boat_generated_return(generation);
    CHECK(boat_world_pack_leave(&pack) && !boat_generated_borrows(generation));
    CHECK(boat_world_pack_load(&pack, argv[2], NULL));
    CHECK(!pack.terrain_version && boat_water_atlas_of(&pack.map));
    CHECK(boat_generated_ground(&pack.world.ground, summit) == before_height);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

static int compare_range(
    const BoatWorldPack *base, const BoatWorldPack *candidate, const TerrainRange *range)
{
    enum { SIDE = TERRAIN_RANGE_SIDE, COUNT = TERRAIN_RANGE_COUNT };
    static float heights[COUNT], output[COUNT];
    static unsigned ids[COUNT];
    const Mesh3D *a = &base->scenery, *b = &candidate->scenery;
    const BoatGeneratedGround *g = &candidate->world.ground;
    const BoatMapDescription *scene = boat_scenery_of(&candidate->map);
    const BoatMapDescription *original = boat_scenery_of(&base->map);
    CHECK(scene && original && scene->bridge_first_triangle == original->bridge_first_triangle);
    const BoatMap *nav = &candidate->resources.map, *control = &base->resources.map;
    CHECK(nav->water_count == control->water_count && nav->shore_count == control->shore_count);
    CHECK(!memcmp(nav->shore, control->shore, nav->shore_count * sizeof(*nav->shore)));
    CHECK(!boat_world_refused_starts(&candidate->resources, NULL, 0));
    CHECK(a->triangle_count == b->triangle_count
        && candidate->water.triangle_count == base->water.triangle_count);
    CHECK((uintptr_t)a->triangles - (uintptr_t)a->vertices == LOFOTEN_VERTICES * sizeof(BoatVec3));
    CHECK((uintptr_t)b->triangles - (uintptr_t)b->vertices == LOFOTEN_VERTICES * sizeof(BoatVec3));
    CHECK(boat_scene_digest(&base->life) == boat_scene_digest(&candidate->life));
    CHECK(candidate->world.mooring_count == base->world.mooring_count
        && !memcmp(candidate->world.moorings, base->world.moorings,
            base->world.mooring_count * sizeof(*base->world.moorings)));
    CHECK(!strcmp(candidate->world.identity.content_sha256, base->world.identity.content_sha256));

    // Reconstruct from the vertex array, independently of triangle traversal.
    int raised = 0, incident = 0, maxima = 0, perimeter = 0;
    for (unsigned v = 0; v < LOFOTEN_VERTICES; ++v) {
        BoatVec3 p = a->vertices[v], q = b->vertices[v];
        CHECK(p.x == q.x && p.z == q.z && p.y <= q.y);
        float i = (-p.x + 592) / 16, j = (p.z + 2688) / 16;
        int k = (int)j * SIDE + (int)i;
        if (i < 0 || j < 0 || i >= SIDE || j >= SIDE || i != (int)i || j != (int)j
            || !range->writable[k]) {
            CHECK(p.y == q.y);
            continue;
        }
        CHECK(heights[k] == 0 && p.y > 0);
        heights[k] = p.y;
        ids[k] = v;
        raised += q.y > p.y;
    }
    TerrainField field = { SIDE, SIDE, -592, -2688, 16, 16, heights, COUNT, range->writable, COUNT,
        output, COUNT };
    CHECK(terrain_range(&field, range->seed, range->shape));
    for (int k = 0; k < COUNT; ++k) {
        if (!range->writable[k])
            continue;
        CHECK(heights[k] > 0);
        float y = output[k] > heights[k] ? (float)(nearbyint(output[k] * 10000.0) / 10000.0)
                                         : heights[k];
        CHECK(b->vertices[ids[k]].y == y);
    }
    for (size_t t = 0; t < a->triangle_count; ++t) {
        Triangle3D expected = a->triangles[t];
        bool touched = false;
        float xyz[9];
        for (int c = 0; c < 3; ++c) {
            unsigned v = expected.vertices[c];
            BoatVec3 q = b->vertices[v];
            touched |= a->vertices[v].y != q.y;
            xyz[c * 3] = q.x;
            xyz[c * 3 + 1] = q.y;
            xyz[c * 3 + 2] = q.z;
        }
        if (touched) {
            CHECK(t >= base->water.triangle_count && t < scene->bridge_first_triangle);
            uint8_t rgb[3];
            CHECK(terrain_range_color(2, xyz, rgb));
            expected.color = (BoatColor) { rgb[0], rgb[1], rgb[2], expected.color.a };
            ++incident;
        }
        CHECK(!memcmp(&expected, &b->triangles[t], sizeof(expected)));
    }
    // Gather the 3 x 3 neighbourhood at each ground sample, clipping at crop edges.
    CHECK(g->columns == 188 && g->rows == 188 && g->x0 == -592 && g->z0 == -2688 && g->step == 32);
    for (int j = 0; j < g->rows; ++j) {
        for (int i = 0; i < g->columns; ++i) {
            int cell = j * g->columns + i;
            unsigned cm = base->world.ground.cm[cell];
            for (int z = 2 * j - 1; z <= 2 * j + 1; ++z) {
                for (int x = 2 * i - 1; x <= 2 * i + 1; ++x) {
                    if (x < 0 || x >= SIDE || z < 0 || z >= SIDE)
                        continue;
                    int k = z * SIDE + x;
                    unsigned next = (unsigned)nearbyint(output[k] * 100.0);
                    if (output[k] > heights[k] && next > cm)
                        cm = next;
                }
            }
            CHECK(g->cm[cell] == cm);
            if (cm > base->world.ground.cm[cell]) {
                ++maxima;
                perimeter += !i || !j || i == g->columns - 1 || j == g->rows - 1;
            }
        }
    }
    printf("Range raised %d vertices, painted %d faces, raised %d maxima (%d perimeter)\n", raised,
        incident, maxima, perimeter);
    CHECK(raised > 10000 && incident > raised && maxima > 0 && perimeter > 0);
    return 0;
}

static int ranges(int argc, char **argv)
{
    CHECK(argc >= 5);
    static BoatWorldPack pack;
    static TerrainRange actual, before;
    CHECK(boat_world_pack_load(&pack, argv[2], NULL));
    BoatGeneratedIdentity id = pack.world.identity;
    CHECK(boat_terrain_range_load(&actual, argv[3], &id));
    CHECK(actual.seed.version == 2 && actual.seed.seed == 22);
    int count = 0;
    for (int i = 0; i < TERRAIN_RANGE_COUNT; ++i)
        count += actual.writable[i];
    CHECK(count == 35567);
    CHECK(!boat_terrain_load(&patch, argv[3], &id));
    memcpy(&before, &actual, sizeof(actual));
    for (int i = 4; i < argc; ++i) {
        CHECK(!boat_terrain_range_load(&actual, argv[i], &id));
        CHECK(!memcmp(&before, &actual, sizeof(actual)));
    }
    id.seed = 23;
    CHECK(!boat_terrain_range_load(&actual, argv[3], &id));
    id = pack.world.identity;
    id.content_sha256[63] ^= 1;
    CHECK(!boat_terrain_range_load(&actual, argv[3], &id));
    CHECK(!memcmp(&before, &actual, sizeof(actual)));

    static BoatWorldPack candidate;
    BoatWorldPackFailure failure;
    CHECK(!boat_world_pack_load_terrain(&candidate, argv[2], argv[argc - 1], &failure));
    CHECK(failure.stage == BOAT_WORLD_PACK_OPEN && !strcmp(failure.rule, "terrain_patch"));
    CHECK(!candidate.arena && !candidate.map.generation && !candidate.terrain_version);
    CHECK(boat_world_pack_load_terrain(&candidate, argv[2], argv[3], NULL));
    CHECK(candidate.terrain_version == 2 && boat_water_atlas_of(&candidate.map));
    CHECK(!compare_range(&pack, &candidate, &actual));
    CHECK(boat_world_pack_leave(&candidate));
    CHECK(boat_world_pack_load(&candidate, argv[2], NULL));
    CHECK(!candidate.terrain_version && boat_water_atlas_of(&candidate.map));
    CHECK(!memcmp(
        pack.scenery.vertices, candidate.scenery.vertices, LOFOTEN_VERTICES * sizeof(BoatVec3)));
    CHECK(!memcmp(pack.scenery.triangles, candidate.scenery.triangles,
        pack.scenery.triangle_count * sizeof(Triangle3D)));
    CHECK(!memcmp(pack.world.ground.cm, candidate.world.ground.cm,
        (size_t)pack.world.ground.columns * pack.world.ground.rows * sizeof(unsigned short)));
    CHECK(boat_world_pack_leave(&candidate) && boat_world_pack_leave(&pack));
    return 0;
}

// Reject both the original preview and an attempt to rebind it to the shipped pack.
static int stale(int argc, char **argv)
{
    CHECK(argc == 5);
    static BoatWorldPack pack;
    for (int i = 3; i < argc; ++i) {
        BoatWorldPackFailure failure;
        CHECK(!boat_world_pack_load_terrain(&pack, argv[2], argv[i], &failure));
        CHECK(failure.stage == BOAT_WORLD_PACK_OPEN && !strcmp(failure.rule, "terrain_patch"));
        CHECK(!pack.arena && !pack.map.generation && !pack.terrain_version);
    }
    return 0;
}

// Supply both Lofoten packs with their atlases and the v1 or v2 sidecar bound to the control.
static int compare(const char *control, const char *offline, const char *path)
{
    static BoatWorldPack base, a, b;
    CHECK(boat_world_pack_load(&base, control, NULL));
    CHECK(!boat_world_pack_load_terrain(&a, offline, path, NULL));
    CHECK(boat_world_pack_load_terrain(&a, control, path, NULL));
    CHECK(boat_world_pack_load(&b, offline, NULL));
    CHECK(!base.terrain_version && !b.terrain_version);
    CHECK(boat_water_atlas_of(&base.map) && boat_water_atlas_of(&a.map)
        && boat_water_atlas_of(&b.map));
    CHECK(boat_scene_digest(&base.life) == boat_scene_digest(&a.life));
    CHECK(boat_scene_digest(&a.life) == boat_scene_digest(&b.life));
    const BoatGeneratedGround *g = &a.world.ground;
    size_t nv = LOFOTEN_VERTICES, nt = a.scenery.triangle_count;
    size_t vb = nv * sizeof(BoatVec3), tb = nt * sizeof(Triangle3D);
    size_t gb = (size_t)g->columns * g->rows * sizeof(*g->cm);
    const BoatWorldPack *packs[] = { &base, &a, &b };
    for (size_t i = 0; i < 3; ++i) {
        const BoatWorldPack *p = packs[i];
        CHECK((uintptr_t)p->scenery.triangles - (uintptr_t)p->scenery.vertices == vb);
        CHECK(p->scenery.triangle_count == nt && p->water.triangle_count == a.water.triangle_count);
        CHECK(p->world.ground.columns == g->columns && p->world.ground.rows == g->rows);
        CHECK(p->world.ground.x0 == g->x0 && p->world.ground.z0 == g->z0
            && p->world.ground.step == g->step);
        CHECK(p->world.mooring_count == a.world.mooring_count);
        CHECK(!memcmp(p->world.moorings, a.world.moorings,
            a.world.mooring_count * sizeof(*a.world.moorings)));
    }
    size_t raised = 0, changed = 0, coloured = 0;
    for (size_t i = 0; i < nv; ++i)
        raised += a.scenery.vertices[i].y > base.scenery.vertices[i].y;
    for (size_t i = 0; i < nt; ++i)
        coloured
            += memcmp(a.scenery.triangles + i, base.scenery.triangles + i, sizeof(Triangle3D)) != 0;
    for (size_t i = 0; i < gb / sizeof(*g->cm); ++i)
        changed += g->cm[i] != base.world.ground.cm[i];
    if (a.terrain_version == 1) {
        CHECK(raised == 195 && coloured == 503 && changed == 67);
    } else {
        CHECK(a.terrain_version == 2);
        if (raised != 13319 || coloured != 29867 || changed != 4003)
            fprintf(
                stderr, "range: %zu raised, %zu coloured, %zu ground\n", raised, coloured, changed);
        CHECK(raised == 13319 && coloured == 29867 && changed == 4003);
    }
    CHECK(!memcmp(a.scenery.vertices, b.scenery.vertices, vb));
    CHECK(!memcmp(a.scenery.triangles, b.scenery.triangles, tb));
    CHECK(!memcmp(g->cm, b.world.ground.cm, gb));
    CHECK(boat_world_pack_leave(&base) && boat_world_pack_leave(&a) && boat_world_pack_leave(&b));
    puts("terrain mesh and ground match offline bake");
    return 0;
}

// Overlapping clearance discs cover a continuous circuit, including all four corners.
// Sample halfway across the outer 320 m band in simulation coordinates.
static int ocean(const char *path)
{
    static BoatWorldPack pack;
    CHECK(boat_world_pack_load(&pack, path, NULL));
    const BoatMap *map = &pack.resources.map;
    const BoatOceanLimit *limit = pack.map.ocean;
    CHECK(limit && limit->radius == 192 && limit->half_width == 3600);
    // Inspect the underlying bake separately from the play limit.
    enum { X = -1296 + 160, Z = -3392 + 160, SIDE = 7392 - 320 };
    for (int d = 0; d <= SIDE; d += 32) {
        CHECK(boat_map_physical_water(map, (BoatVec2) { X + d, Z }, 159));
        CHECK(boat_map_physical_water(map, (BoatVec2) { X + d, Z + SIDE }, 159));
        CHECK(boat_map_physical_water(map, (BoatVec2) { X, Z + d }, 159));
        CHECK(boat_map_physical_water(map, (BoatVec2) { X + SIDE, Z + d }, 159));
    }
    float length = boat_ocean_length(limit);
    for (int i = 0; i <= 1024; ++i) {
        BoatVec2 p = boat_ocean_point(limit, length * (float)i / 1024);
        BoatVec2 n;
        CHECK(fabsf(boat_ocean_clearance(limit, p, &n)) < .005f);
        CHECK(fabsf(hypotf(n.x, n.y) - 1) < .001f);
        BoatVec2 lane = { p.x + 64 * n.x, p.y + 64 * n.y };
        CHECK(boat_map_water(map, lane, 63));
        CHECK(!boat_map_water(map, lane, 65));
        if (i % 64 == 0 || (n.x && n.y)) {
            BoatVec2 beyond = { p.x - n.x, p.y - n.y }, a, b;
            CHECK(!boat_map_water_contact(map, beyond, 0, &a));
            CHECK(!boat_map_water_contact_reference(map, beyond, 0, &b));
            CHECK(a.x == b.x && a.y == b.y && a.x * n.x + a.y * n.y > .999f);
        }
    }
    CHECK(boat_ocean_clearance(limit, (BoatVec2) { 2400, 3904 }, NULL) == 0);
    CHECK(!boat_map_water(map, (BoatVec2) { 6000, 3904 }, 0));
    CHECK(!boat_map_water(map, (BoatVec2) { 2400, 4400 }, 0));
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 1)
        return seams();
    if (argc == 3 && !strcmp(argv[1], "--ocean"))
        return ocean(argv[2]);
    if (!strcmp(argv[1], "--stale"))
        return stale(argc, argv);
    if (!strcmp(argv[1], "--ranges"))
        return ranges(argc, argv);
    if (!strcmp(argv[1], "--sidecars"))
        return sidecars(argc, argv);
    CHECK(argc == 4);
    return compare(argv[1], argv[2], argv[3]);
}
