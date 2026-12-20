/* G5d: run-time worlds are loaded, played and left in one process. A world at a reused address is
 * a new world everywhere, a borrowed world is never released, and slots are reused. */
#include "core/boat_archipelago.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_outer.h"
#include "raylib.h"
#include "raymath.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_minimap.h"
#include "render/boat_raylib_types.h"
#include "render/boat_view.h"
#include "support/boat_test_generated.h"
#include "support/boat_test_session.h"

#include <stdio.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { WIDTH = 64, HEIGHT = 40, CYCLES = 24, TICKS = 120 };

static BoatCpuView view; // Lives through every cycle, as the application's does.
static BoatWaterMeshCache waters;
static Renderer3D renderer;

static bool same_mesh(const Mesh3D *a, const Mesh3D *b)
{
    if (!a || !b || a->triangle_count != b->triangle_count)
        return false;
    for (size_t i = 0; i < a->triangle_count; ++i)
        for (int j = 0; j < 3; ++j)
            if (!Vector3Equals(boat_vec3_to_rl(a->vertices[a->triangles[i].vertices[j]]),
                    boat_vec3_to_rl(b->vertices[b->triangles[i].vertices[j]])))
                return false;
    return true;
}

static bool draw(BoatCpuView *cpu, const BoatSession *session, BoatColor *pixels)
{
    return boat_draw(&renderer, cpu, pixels, WIDTH, HEIGHT, SESSION_VIEW(session),
        &session->presentation, &session->world, BOAT_CAMERA_DEFAULT);
}

// Everything the world in W shows is its own, read through long-lived views and fresh ones.
static int play(TestGenerated *w)
{
    static BoatSession session;
    static BoatColor pixels[WIDTH * HEIGHT], expected[WIDTH * HEIGHT], first[2][WIDTH * HEIGHT];
    static bool seen[2];
    const int kind = w->kind;
    const BoatMapDescription *map = &w->map;
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &w->definition));
    CHECK(boat_world_resources_ready(&resources));
    boat_session_init(&session, &resources, boat_water_gentle());
    CHECK(Vector2Equals(boat_vec2_to_rl(session.boat.position), boat_vec2_to_rl(w->world.spawn)));
    for (int i = 0; i < TICKS; ++i)
        boat_session_step(&session, (BoatInput) { .throttle_rate = 1 });

    // Water and contacts.
    CHECK(boat_map_water(&resources.map, (BoatVec2) { 60, 0 }, 1) == !kind);
    CHECK(boat_map_water(&resources.map, (BoatVec2) { 0, 0 }, 1));
    BoatVec2 normal;
    const BoatVec2 berths[2] = { { 40, -60 }, { -8, 50 } };
    for (int k = 0; k < 2; ++k)
        CHECK(waterfront_harbor_berths_contact_height_scene(
                  w->world.life, berths[k], .1f, -.2f, 1, (BoatWater) { 0 }, 1, &normal)
            == (k == kind));

    // Scenery and its sidecars.
    const BoatMapDescription *full = boat_scenery_of(map);
    CHECK(full && full->mesh->triangle_count == w->full.triangle_count);
    CHECK(same_mesh(full->mesh, &w->full));
    CHECK(boat_water_atlas_of(map) && boat_water_atlas_of(map)->texels[3] == 50 + kind);
    CHECK(boat_ambient_of(map) && boat_ambient_of(map)[6] == 20 + kind);

    // Water meshes and the drawn frame: the long-lived views equal fresh ones.
    BoatWaterMeshCache fresh = { 0 };
    CHECK(same_mesh(boat_water_patch(&waters, map, (BoatVec2) { 0, 0 }),
        boat_water_patch(&fresh, map, (BoatVec2) { 0, 0 })));
    CHECK(same_mesh(boat_water_patch_arcade(&waters, map, (BoatVec2) { 0, 0 }),
        boat_water_patch_arcade(&fresh, map, (BoatVec2) { 0, 0 })));
    CHECK(same_mesh(boat_water_surface(&waters, map, session.world.water, 1),
        boat_water_surface(&fresh, map, session.world.water, 1)));
    boat_water_mesh_cache_destroy(&fresh);
    BoatCpuView own = { 0 };
    CHECK(draw(&own, &session, expected) && draw(&view, &session, pixels));
    CHECK(memcmp(pixels, expected, sizeof(pixels)) == 0);
    boat_cpu_view_destroy(&own);
    if (!seen[kind])
        memcpy(first[kind], pixels, sizeof(pixels));
    seen[kind] = true;
    CHECK(memcmp(first[kind], pixels, sizeof(pixels)) == 0); // The same world each time,
    if (seen[!kind]) // and never the other one.
        CHECK(memcmp(first[!kind], pixels, sizeof(pixels)) != 0);

    // Minimap: its own extent, and its own place marked.
    BoatMinimap chart;
    CHECK(boat_minimap_init(&chart, &w->definition));
    CHECK(chart.layers[BOAT_MINIMAP_CHART].north_west.x == (kind ? -54.0f : -180.0f));
    const BoatImage *image
        = boat_minimap_compose(&chart, BOAT_MINIMAP_CHART, NULL, (BoatVec2) { 10, 0 }, 0);
    CHECK(image);
    const BoatVec2 places[2] = { { 0, 110 }, { 0, -80 } };
    for (int k = 0; k < 2; ++k) {
        BoatVec2 p = boat_minimap_project(&chart, BOAT_MINIMAP_CHART, places[k]);
        bool inside = p.x >= 0 && p.y >= 0 && p.x < image->width && p.y < image->height;
        bool marked = inside
            && ColorIsEqual(
                GetImageColor(boat_image_to_rl(*image), (int)floorf(p.x), (int)floorf(p.y)),
                (Color) { 30, 32, 36, 255 });
        CHECK(marked == (k == kind));
    }
    // Life.
    static WaterfrontSceneFrame frame;
    frame = (WaterfrontSceneFrame) { 0 };
    boat_archipelago_evaluate(boat_generated_world(map), session.world.water, 40, (BoatVec3) { 0 },
        (BoatVec3) { 0 }, NULL, &frame);
    CHECK(frame.gull_count == (kind ? 3 : 2) && frame.scenery_count == 10);
    CHECK(frame.scenery[2].color.r == 10 + kind);
    CHECK(frame.harbor.visible[0] && fabsf(frame.harbor.boats[0].position.x + berths[kind].x) < 1
        && fabsf(frame.harbor.boats[0].position.z - berths[kind].y) < 1);
    CHECK(frame.harbor.line_count >= 2);

    // Borrowed by the session's resources, the view's scenery and the chart: refused, one by one.
    CHECK(!boat_scenery_release(map) && !boat_generated_world_close(&w->world));
    boat_minimap_destroy(&chart);
    CHECK(!boat_scenery_release(map) && !boat_generated_world_close(&w->world));
    boat_cpu_view_release_map(&view);
    CHECK(!boat_scenery_release(map) && !boat_generated_world_close(&w->world));
    // A refusal leaves everything valid: the world plays and draws on.
    CHECK(boat_scenery_of(map) == full && boat_water_atlas_of(map) && boat_ambient_of(map));
    boat_session_step(&session, (BoatInput) { 0 });
    CHECK(draw(&view, &session, pixels));
    boat_session_destroy(&session);
    boat_world_resources_destroy(&resources);
    boat_world_resources_destroy(&resources); // Returning twice takes nobody else's borrow.
    CHECK(!boat_scenery_release(map)); // The view alone still holds it.
    CHECK(!boat_scenery_unload() && boat_scenery_of(map) == full && boat_water_atlas_of(map)
        && boat_ambient_of(map));
    boat_cpu_view_release_map(&view);
    CHECK(!boat_generated_world_close(&w->world)); // The loaded pack itself.
    return 0;
}

static int cycles(void)
{
    TestGenerated *w = malloc(sizeof(*w));
    CHECK(w);
    uint64_t last = 0;
    for (int i = 0; i < CYCLES; ++i) {
        CHECK(test_generated_open(w, i % 2));
        CHECK(w->map.generation > last && w->surface.generation == w->map.generation);
        last = w->map.generation;
        CHECK(!boat_generated_world_open(&w->world, &w->map, &w->surface)); // Already open.
        CHECK(!boat_scenery_of(&w->map) && !boat_water_atlas_of(&w->map)
            && !boat_ambient_of(&w->map));
        CHECK(test_generated_load(w));
        CHECK(play(w) == 0);
        CHECK(boat_scenery_release(&w->map) && boat_scenery_release(&w->map));
        CHECK(boat_generated_borrows(last) == 0);
        CHECK(boat_generated_world_close(&w->world) && !boat_generated_world_close(&w->world));
        // A closed world cannot be borrowed again.
        BoatWorldResources closed;
        CHECK(!boat_world_resources_init(&closed, &w->definition));
        CHECK(!boat_world_resources_ready(&closed) && !test_generated_load(w));
        CHECK(!boat_scenery_of(&w->map));
        test_generated_free(w);
    }
    TEST_ARENA_UNPOISON(w, sizeof(*w));
    free(w);
    puts("world_lifetime_cycles=ok");
    return 0;
}

// Two worlds and a compiled map side by side: one release leaves the others.
static int neighbours(void)
{
    TestGenerated *a = malloc(sizeof(*a)), *b = malloc(sizeof(*b));
    CHECK(a && b && test_generated_open(a, 0) && test_generated_open(b, 1));
    CHECK(boat_scenery_load_location(
        boat_location(BOAT_LOCATION_ARCHIPELAGO), PROTEUS_SOURCE_DIR "/assets/"));
    CHECK(test_generated_load(a) && test_generated_load(b));
    const BoatMapDescription *compiled = boat_scenery_of(&boat_archipelago_map);
    WaterfrontScenery scenery;
    CHECK(compiled && waterfront_scenery_init(&scenery, &b->map));
    CHECK(boat_scenery_release(&a->map) && boat_generated_world_close(&a->world));
    test_generated_free(a);
    CHECK(boat_scenery_of(&b->map) == scenery.full && same_mesh(scenery.full->mesh, &b->full));
    CHECK(boat_water_atlas_of(&b->map)->texels[3] == 51 && boat_ambient_of(&b->map)[6] == 21);
    CHECK(boat_scenery_of(&boat_archipelago_map) == compiled);
    // A compiled map needs no opening; its pack is kept while a view is bound all the same.
    WaterfrontScenery drawn;
    CHECK(waterfront_scenery_init(&drawn, &boat_archipelago_map));
    CHECK(!boat_scenery_release(&boat_archipelago_map));
    CHECK(boat_scenery_of(&boat_archipelago_map) == compiled);
    waterfront_scenery_destroy(&drawn);
    waterfront_scenery_destroy(&drawn);
    CHECK(boat_scenery_release(&boat_archipelago_map) && !boat_scenery_of(&boat_archipelago_map));
    CHECK(boat_scenery_of(&b->map) == scenery.full);
    waterfront_scenery_destroy(&scenery);
    CHECK(boat_scenery_release(&b->map) && boat_generated_world_close(&b->world));
    TEST_ARENA_UNPOISON(a, sizeof(*a));
    free(a);
    free(b);
    puts("world_lifetime_neighbours=ok");
    return 0;
}

// Every slot and every open world in use, one released, and its place taken again.
static int capacity(void)
{
    enum { SLOTS = BOAT_LOCATION_COUNT + 1 }; // As in the scenery, atlas and ambient tables.
    TestGenerated *w = calloc(SLOTS + 1, sizeof(*w));
    CHECK(w);
    for (int i = 0; i <= SLOTS; ++i)
        test_generated_fill(&w[i], i % 2); // Never opened: the slots alone.
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < SLOTS; ++i)
            CHECK(test_generated_load(&w[i]));
        CHECK(!test_generated_load(&w[SLOTS]) && !boat_scenery_of(&w[SLOTS].map));
        CHECK(boat_scenery_release(&w[round].map));
        CHECK(test_generated_load(&w[SLOTS]));
        CHECK(boat_water_atlas_of(&w[SLOTS].map) && boat_ambient_of(&w[SLOTS].map));
        for (int i = 0; i < SLOTS; ++i)
            CHECK((boat_scenery_of(&w[i].map) != NULL) == (i != round));
        CHECK(boat_scenery_unload() && !boat_scenery_of(&w[SLOTS].map));
    }
    TestGenerated *open = calloc(BOAT_GENERATED_WORLDS + 1, sizeof(*open));
    CHECK(open);
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        CHECK(test_generated_open(&open[i], 0));
    CHECK(!test_generated_open(&open[BOAT_GENERATED_WORLDS], 0));
    CHECK(!open[BOAT_GENERATED_WORLDS].map.generation);
    CHECK(boat_generated_world_close(&open[1].world));
    CHECK(test_generated_open(&open[BOAT_GENERATED_WORLDS], 0));
    for (int i = 0; i <= BOAT_GENERATED_WORLDS; ++i)
        CHECK(boat_generated_world_close(&open[i].world) == (i != 1));
    free(open);
    // Wrong links open nothing.
    BoatMapDescription other = w[0].map;
    CHECK(!boat_generated_world_open(&w[0].world, &other, &w[0].surface)
        && !boat_generated_world_open(&w[0].world, &w[0].map, &other)
        && !boat_generated_world_open(NULL, &w[0].map, &w[0].surface));
    w[0].map.generated = NULL;
    CHECK(!boat_generated_world_open(&w[0].world, &w[0].map, &w[0].surface));
    free(w);
    puts("world_lifetime_capacity=ok");
    return 0;
}

// A refused pack, sidecar, index, scenery or chart holds no slot and no borrow.
static int failures(void)
{
    TestGenerated *w = malloc(sizeof(*w));
    CHECK(w && test_generated_open(w, 0));
    const uint64_t generation = w->map.generation;
    size_t size = 0;
    unsigned char *pack = test_generated_pack(w, &size);
    CHECK(pack);
    for (size_t cut = 0; cut < size; cut += 7)
        CHECK(!boat_scenery_load_bytes(&w->map, pack, cut));
    for (size_t word = 0; word < 8; ++word) {
        pack[4 * word] ^= 1;
        CHECK(!boat_scenery_load_bytes(&w->map, pack, size));
        pack[4 * word] ^= 1;
    }
    CHECK(!boat_scenery_load(&w->map, "/nonexistent/scenery.bin"));
    unsigned char junk[64] = { 0 };
    CHECK(!boat_water_atlas_load_bytes(&w->map, junk, sizeof(junk))
        && !boat_ambient_load_bytes(&w->map, junk, sizeof(junk)));
    CHECK(!boat_scenery_of(&w->map) && !boat_scenery_bytes(&w->map) && !boat_water_atlas_of(&w->map)
        && !boat_ambient_of(&w->map));
    WaterfrontScenery scenery;
    BoatMinimap chart;
    CHECK(!waterfront_scenery_init(&scenery, &w->map) && !scenery.ready);
    waterfront_scenery_destroy(&scenery);
    CHECK(!boat_minimap_init(&chart, &w->definition));
    size_t count = w->water.triangle_count;
    BoatWorldResources resources;
    w->water.triangle_count = 0; // No water to index.
    CHECK(!boat_world_resources_init(&resources, &w->definition));
    w->water.triangle_count = count;
    CHECK(boat_generated_borrows(generation) == 0);
    // The slot is whole again: a good pack loads, and a bad reload leaves it alone.
    CHECK(test_generated_load(w) && same_mesh(boat_scenery_of(&w->map)->mesh, &w->full));
    CHECK(boat_generated_borrows(generation) == 3); // Pack, atlas and ambient.
    free(pack);
    CHECK(boat_scenery_release(&w->map) && boat_generated_world_close(&w->world));
    free(w);
    puts("world_lifetime_failures=ok");
    return 0;
}

// Storage refilled without closing (a host's mistake): the old pack is never shown as the new
// world's, a bound view blocks the load, and the next load replaces it.
static int forgotten(void)
{
    TestGenerated *w = malloc(sizeof(*w));
    CHECK(w && test_generated_open(w, 0) && test_generated_load(w));
    WaterfrontScenery scenery;
    CHECK(waterfront_scenery_init(&scenery, &w->map));
    uint64_t old = w->map.generation;
    CHECK(test_generated_open(w, 1) && w->map.generation != old);
    CHECK(!boat_scenery_of(&w->map) && !boat_water_atlas_of(&w->map) && !boat_ambient_of(&w->map));
    size_t size = 0;
    unsigned char *pack = test_generated_pack(w, &size);
    CHECK(pack && !boat_scenery_load_bytes(&w->map, pack, size)); // SCENERY reads the old one.
    CHECK(!waterfront_scenery_bind(&scenery, &w->map)); // Not loaded: drops the old pack.
    CHECK(boat_scenery_load_bytes(&w->map, pack, size));
    CHECK(same_mesh(boat_scenery_of(&w->map)->mesh, &w->full));
    CHECK(waterfront_scenery_bind(&scenery, &w->map));
    waterfront_scenery_destroy(&scenery);
    free(pack);
    CHECK(test_generated_load(w) && boat_water_atlas_of(&w->map)->texels[3] == 51
        && boat_ambient_of(&w->map)[6] == 21);
    CHECK(boat_generated_borrows(old) == 0);
    CHECK(boat_scenery_release(&w->map) && boat_generated_world_close(&w->world));
    free(w);
    puts("world_lifetime_forgotten=ok");
    return 0;
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    CHECK(cycles() == 0);
    CHECK(neighbours() == 0);
    CHECK(capacity() == 0);
    CHECK(failures() == 0);
    CHECK(forgotten() == 0);
    boat_cpu_view_destroy(&view);
    boat_water_mesh_cache_destroy(&waters);
    renderer3d_destroy(&renderer);
    puts("boat_world_lifetime=ok");
    return 0;
}
