// The birches of Lofoten's slopes (render/waterfront_slopes.h): placed the same every time, on open
// wooded land, clear of everything built, and absent from maps without mountain land.
#include "core/boat_math.h"
#include "render/waterfront_slopes.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_world_pack.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int check_map(const BoatMapDescription *map)
{
    WaterfrontSlopes none, slopes, again;
    CHECK(waterfront_slopes_init(&none, map, false) && !none.normals && !none.tree_count);
    CHECK(waterfront_slopes_init(&none, NULL, true) && !none.normals && !none.tree_count);
    CHECK(waterfront_slopes_init(&slopes, map, true) && waterfront_slopes_init(&again, map, true));
    CHECK(slopes.first == boat_map_leading_water(map->mesh)
        && slopes.end == map->bridge_first_triangle);
    CHECK(slopes.tree_count > 5000 && slopes.tree_count < 60000);
    CHECK(slopes.tree_count == again.tree_count
        && !memcmp(slopes.trees, again.trees, slopes.tree_count * sizeof(*slopes.trees)));
    for (size_t t = slopes.first; t < slopes.end; ++t)
        for (int c = 0; c < 3; ++c) {
            float length = boat_vec3_len(slopes.normals[map->mesh->triangles[t].vertices[c]]);
            CHECK(fabsf(length - 1) < 1e-3f);
        }
    for (size_t i = 0; i < slopes.tree_count; ++i) {
        const WaterfrontTree *tree = &slopes.trees[i];
        CHECK(tree->foot.y > 2 && tree->foot.y < 260 && tree->height > 1 && tree->height < 9);
    }
    // No trunk inside the plan bounds of anything built, for one triangle in 97.
    for (size_t t = slopes.end; t < map->mesh->triangle_count; t += 97) {
        const uint32_t *v = map->mesh->triangles[t].vertices;
        const BoatVec3 *p = map->mesh->vertices;
        BoatVec3 low = boat_vec3_min(p[v[0]], boat_vec3_min(p[v[1]], p[v[2]]));
        BoatVec3 high = boat_vec3_max(p[v[0]], boat_vec3_max(p[v[1]], p[v[2]]));
        for (size_t i = 0; i < slopes.tree_count; ++i) {
            BoatVec3 at = slopes.trees[i].foot;
            CHECK(at.x < low.x || at.x > high.x || at.z < low.z || at.z > high.z);
        }
    }
    printf("trees=%zu\n", slopes.tree_count);
    waterfront_slopes_destroy(&slopes);
    waterfront_slopes_destroy(&again);
    CHECK(!slopes.trees && !slopes.normals && !slopes.tree_count);
    return 0;
}

static int check_woods(void)
{
    BoatVec3 up = { 0, 1, 0 }, wall = { 0.9f, 0.436f, 0 };
    float most = 0;
    for (int i = 0; i < 400; ++i) {
        float x = (float)(i % 20) * 37, z = (float)(i / 20) * 41;
        float woods = waterfront_slopes_woods((BoatVec3) { x, 40, z }, up);
        CHECK(woods >= 0 && woods <= 1);
        most = fmaxf(most, woods);
        CHECK(waterfront_slopes_woods((BoatVec3) { x, 40, z }, wall) == 0);
        CHECK(waterfront_slopes_woods((BoatVec3) { x, 1, z }, up) == 0);
        CHECK(waterfront_slopes_woods((BoatVec3) { x, 300, z }, up) == 0);
    }
    CHECK(most > 0.9f);
    return 0;
}

int main(void)
{
    static BoatWorldPack pack;
    CHECK(boat_world_pack_load(&pack, "assets/worlds/lofoten/world.pack", NULL));
    const BoatMapDescription *drawn = boat_scenery_of(&pack.map);
    CHECK(drawn && pack.map.ocean);
    // No peak may lie past the far plane, from the farthest that a boat can get from it.
    const BoatGeneratedGround *g = &pack.world.ground;
    const BoatOceanLimit *limit = pack.map.ocean;
    for (int k = 0; k < 64; ++k) {
        const BoatVec2 p = boat_ocean_point(limit, boat_ocean_length(limit) * (float)k / 64);
        const float x = fmaxf(p.x - g->x0, g->x0 + g->step * (float)g->columns - p.x);
        const float z = fmaxf(p.y - g->z0, g->z0 + g->step * (float)g->rows - p.y);
        CHECK(hypotf(x, z) < pack.definition.far_plane);
    }
    int failed = check_woods() || check_map(drawn);
    CHECK(boat_world_pack_leave(&pack));
    if (failed)
        return 1;
    puts("waterfront_slopes=ok");
    return 0;
}
