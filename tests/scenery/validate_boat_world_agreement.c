/* G5g: the CPU renderer, the GPU renderer, collision and the life scene agree on a generated
 * world. The compiled Skerry Reach (the shipped bake, or a pilot bake configured with
 * PROTEUS_ARCHIPELAGO_BAKE_DIR) must pass boat_world_check with its own scenery pack; then a
 * run-time copy of it is damaged one thing at a time and the check must name each. The GPU half
 * (what a GPU binds) is boat_water_review --check-gpu-world. Virtual clock only. */
#include "core/boat_archipelago.h"
#include "render/boat_water_mesh.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_world_check.h"
#include "support/boat_test_world_check.h"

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

// A run-time copy of the compiled world: every list and the scenery water are its own, the
// collision mesh is shared. Nothing is opened (generation 0), so nothing has to be returned.
typedef struct {
    BoatGeneratedWorld world;
    BoatMapDescription map, surface, scenery;
    BoatSceneDefinition life;
    BoatArchipelagoPlace places[BOAT_WORLD_PLACES + 1];
    BoatGeneratedStart starts[1];
    Vector3 (*moorings)[2];
    BoatArchipelagoWindow *windows;
    BoatArchipelagoLantern *lanterns;
    BoatArchipelagoResident *residents;
    Mesh3D cpu, scenery_mesh; // The drawn water (own vertices) and the pack (own vertices).
    Vector3 *cpu_vertices, *scenery_vertices;
    float *gpu_xyz;
    size_t gpu_triangles;
    BoatWorldDefinition definition;
    BoatWorldResources resources;
} Copy;

static Copy copy;

static void *clone(const void *from, size_t count, size_t size)
{
    void *to = malloc(count ? count * size : 1);
    if (to && count)
        memcpy(to, from, count * size);
    return to;
}

static size_t vertex_count(const Mesh3D *mesh)
{
    size_t count = 0;
    for (size_t i = 0; i < mesh->triangle_count; ++i)
        for (int j = 0; j < 3; ++j)
            count = mesh->triangles[i].vertices[j] + 1 > count ? mesh->triangles[i].vertices[j] + 1
                                                               : count;
    return count;
}

static void copy_destroy(void)
{
    boat_world_resources_destroy(&copy.resources);
    free(copy.moorings);
    free(copy.windows);
    free(copy.lanterns);
    free(copy.residents);
    free(copy.cpu_vertices);
    free(copy.scenery_vertices);
    free(copy.gpu_xyz);
    free((void *)copy.cpu.triangles);
    free((void *)copy.scenery_mesh.triangles);
    memset(&copy, 0, sizeof(copy));
}

static int copy_make(const BoatMapDescription *loaded)
{
    const BoatGeneratedWorld *from = &boat_archipelago_world;
    memset(&copy, 0, sizeof(copy));
    copy.life = *from->life;
    CHECK(from->place_count <= BOAT_WORLD_PLACES);
    memcpy(copy.places, from->places, from->place_count * sizeof(*from->places));
    copy.moorings = clone(from->moorings, from->mooring_count, sizeof(*from->moorings));
    copy.windows = clone(from->windows, from->window_count, sizeof(*from->windows));
    copy.lanterns = clone(from->lanterns, from->lantern_count, sizeof(*from->lanterns));
    copy.residents = clone(from->residents, from->resident_count, sizeof(*from->residents));
    // The drawn water: the compiled surface, unshared so a test can damage it.
    const Mesh3D *surface = boat_archipelago_water_surface.mesh;
    copy.cpu_vertices = clone(surface->vertices, vertex_count(surface), sizeof(Vector3));
    copy.cpu = (Mesh3D) { copy.cpu_vertices,
        clone(surface->triangles, surface->triangle_count, sizeof(Triangle3D)),
        surface->triangle_count };
    // The pack, unshared.
    const Mesh3D *pack = loaded->mesh;
    copy.scenery_vertices = clone(pack->vertices, vertex_count(pack), sizeof(Vector3));
    copy.scenery_mesh = (Mesh3D) { copy.scenery_vertices,
        clone(pack->triangles, pack->triangle_count, sizeof(Triangle3D)), pack->triangle_count };
    copy.scenery = (BoatMapDescription) { .mesh = &copy.scenery_mesh,
        .bridge_first_triangle = loaded->bridge_first_triangle };
    copy.gpu_xyz = test_world_check_flatten(&copy.cpu, &copy.gpu_triangles);
    CHECK(copy.moorings && copy.windows && copy.lanterns && copy.residents && copy.gpu_xyz
        && copy.cpu.triangles && copy.scenery_mesh.triangles);
    copy.world = *from;
    copy.map = boat_archipelago_map;
    copy.map.generated = &copy.world;
    copy.surface = boat_archipelago_water_surface;
    copy.world.map = &copy.map;
    copy.world.water_surface = &copy.surface;
    copy.world.life = &copy.life;
    copy.world.places = copy.places;
    copy.world.moorings = (const Vector3(*)[2])copy.moorings;
    copy.world.windows = copy.windows;
    copy.world.lanterns = copy.lanterns;
    copy.world.residents = copy.residents;
    copy.definition = *boat_location(BOAT_LOCATION_ARCHIPELAGO);
    copy.definition.map = &copy.map;
    CHECK(boat_world_resources_init(&copy.resources, &copy.definition));
    return 0;
}

static BoatWorldCheckInput copy_input(void)
{
    return (BoatWorldCheckInput) { .resources = &copy.resources,
        .scenery = &copy.scenery,
        .cpu_water = &copy.cpu,
        .gpu_water_xyz = copy.gpu_xyz,
        .gpu_water_triangles = copy.gpu_triangles };
}

// Run the check on the damaged copy; it must name CHECK (and ITEM, when not NULL).
static int named(const char *what, const char *check, const char *item)
{
    BoatWorldCheckInput input = copy_input();
    BoatWorldViolation violations[64];
    size_t found = boat_world_check(&input, violations, 64);
    bool hit = false;
    for (size_t i = 0; i < found && i < 64; ++i)
        hit |= !strcmp(violations[i].check, check) && (!item || !strcmp(violations[i].item, item));
    printf("damage %-34s -> %zu violation(s), %s%s%s: %s\n", what, found,
        hit ? "named " : "MISSING ", check, item ? "/" : "", found ? violations[0].text : "none");
    if (!hit)
        test_world_check_print(what, violations, found < 64 ? found : 64);
    return hit ? 0 : 1;
}

static int clean(const char *what)
{
    BoatWorldCheckInput input = copy_input();
    BoatWorldViolation violations[64];
    size_t found = boat_world_check(&input, violations, 64);
    test_world_check_print(what, violations, found < 64 ? found : 64);
    return found != 0;
}

static bool find_dry(Vector2 *at)
{
    for (int x = -1500; x <= 1500; x += 40)
        for (int z = -3000; z <= 3000; z += 40) {
            Vector2 p = { (float)x, (float)z };
            if (!boat_map_water(&copy.resources.map, p, 0)) {
                *at = p;
                return true;
            }
        }
    return false;
}

static int damage(void)
{
    CHECK(clean("run-time copy") == 0);
    const BoatSceneDefinition *life = copy.world.life;
    size_t nav = copy.map.mesh->triangle_count;
    CHECK(nav > 100 && copy.cpu.triangle_count >= nav);

    // The scenery pack's water, one vertex at a time.
    Vector3 saved = copy.scenery_vertices[copy.scenery_mesh.triangles[nav / 2].vertices[0]];
    copy.scenery_vertices[copy.scenery_mesh.triangles[nav / 2].vertices[0]].x += .5f;
    CHECK(named("scenery water vertex shifted", "water_hash", "scenery") == 0);
    copy.scenery_vertices[copy.scenery_mesh.triangles[nav / 2].vertices[0]] = saved;
    unsigned widest = copy.scenery_mesh.triangles[0].vertices[0];
    for (size_t i = 0; i < nav; ++i)
        for (int j = 0; j < 3; ++j)
            if (copy.scenery_vertices[copy.scenery_mesh.triangles[i].vertices[j]].x
                > copy.scenery_vertices[widest].x)
                widest = copy.scenery_mesh.triangles[i].vertices[j];
    saved = copy.scenery_vertices[widest];
    copy.scenery_vertices[widest].x += 25;
    CHECK(named("scenery water edge moved out", "water_bounds", "scenery") == 0);
    copy.scenery_vertices[widest] = saved;
    unsigned last = copy.scenery_mesh.triangles[nav - 1].vertices[0];
    saved = copy.scenery_vertices[last];
    copy.scenery_vertices[last].y = 1; // The leading water now stops early.
    CHECK(named("scenery water ends early", "water_count", "scenery") == 0);
    copy.scenery_vertices[last] = saved;

    // The water each renderer draws.
    saved = copy.cpu_vertices[copy.cpu.triangles[nav / 3].vertices[1]];
    copy.cpu_vertices[copy.cpu.triangles[nav / 3].vertices[1]].z -= .25f;
    CHECK(named("cpu water vertex shifted", "water_hash", "cpu") == 0);
    copy.cpu_vertices[copy.cpu.triangles[nav / 3].vertices[1]] = saved;
    size_t full = copy.cpu.triangle_count;
    copy.cpu.triangle_count = nav - 2;
    CHECK(named("cpu water loses triangles", "water_count", "cpu") == 0);
    copy.cpu.triangle_count = full;
    float gpu = copy.gpu_xyz[(nav / 2) * 9];
    copy.gpu_xyz[(nav / 2) * 9] += .125f;
    CHECK(named("gpu water float changed", "water_hash", "gpu") == 0);
    copy.gpu_xyz[(nav / 2) * 9] = gpu;
    copy.gpu_triangles = full - 1;
    CHECK(named("gpu water loses a triangle", "water_count", "gpu") == 0);
    copy.gpu_triangles = full;
    gpu = copy.gpu_xyz[1];
    copy.gpu_xyz[1] = NAN;
    CHECK(named("gpu water NaN", "water_finite", "gpu") == 0);
    copy.gpu_xyz[1] = gpu;

    // Starts, spawn and berths.
    Vector2 dry;
    CHECK(find_dry(&dry));
    Vector2 spawn = copy.world.spawn;
    copy.world.spawn = dry;
    CHECK(named("spawn on land", "spawn_water", "spawn") == 0);
    copy.world.spawn = spawn;
    copy.starts[0] = (BoatGeneratedStart) { "ROCK", dry, 0 };
    copy.world.starts = copy.starts;
    copy.world.start_count = 1;
    CHECK(named("start on land", "start", "ROCK") == 0);
    copy.world.start_count = 0;
    copy.world.starts = NULL;
    unsigned berth = 0;
    while (berth < life->berth_count && copy.life.berths[berth].empty)
        ++berth;
    CHECK(berth < life->berth_count);
    BoatSceneBerth home = copy.life.berths[berth];
    copy.life.berths[berth].x = dry.x;
    copy.life.berths[berth].z = dry.y;
    CHECK(named("berth moved onto land", "berth_hull", home.id) == 0);
    copy.life.berths[berth] = home;
    copy.life.berths[berth].x = NAN;
    CHECK(named("berth NaN", "berth_pose", home.id) == 0);
    copy.life.berths[berth] = home;

    // A voyage across land: the first service's open path (a pilot bake), else the first closed
    // route (the shipped bake), moved east or west until its hull is dry.
    bool serviced = copy.life.service_count > 0;
    const char *voyage_check = serviced ? "voyage_hull" : "traffic_hull";
    unsigned moved
        = serviced ? (unsigned)boat_scene_find_route(&copy.life, copy.life.services[0].route) : 0;
    const char *voyage_item = serviced ? copy.life.services[0].id : copy.life.traffic.actors[0].id;
    WaterfrontRouteActor original = copy.life.traffic.actors[moved];
    CHECK(serviced || original.shape == WATERFRONT_ROUTE_POINTS);
    bool crossed = false;
    for (int step = 1; step < 60 && !crossed; ++step) {
        double dx = (step % 2 ? 1 : -1) * 120.0 * ((step + 1) / 2);
        WaterfrontRouteActor *actor = &copy.life.traffic.actors[moved];
        *actor = original;
        for (unsigned i = 0; serviced && i < actor->open_path.count; ++i) {
            BoatRoutePathPiece *piece = &actor->open_path.pieces[i];
            if (piece->kind == BOAT_ROUTE_PATH_LINE) {
                piece->shape.line.start_x += dx;
                piece->shape.line.end_x += dx;
            } else {
                piece->shape.arc.centre_x += dx;
            }
        }
        for (unsigned i = 0; !serviced && i < actor->point_count; ++i)
            actor->points[i].x += (float)dx;
        BoatWorldCheckInput input = copy_input();
        BoatWorldViolation v[64];
        size_t found = boat_world_check(&input, v, 64);
        for (size_t i = 0; i < found && i < 64; ++i)
            crossed |= !strcmp(v[i].check, voyage_check) && !strcmp(v[i].item, voyage_item);
        if (crossed)
            printf("(route %s moved %+.0f m in X)\n", voyage_item, dx);
    }
    CHECK(crossed);
    CHECK(named("voyage across land", voyage_check, voyage_item) == 0);
    copy.life.traffic.actors[moved] = original;

    // Lists.
    if (copy.world.lantern_count) {
        float x = copy.lanterns[0].position.x;
        copy.lanterns[0].position.x = NAN;
        CHECK(named("lantern NaN", "lantern", "[0]") == 0);
        copy.lanterns[0].position.x = x;
    } else
        puts("damage lantern NaN                        -> skipped, this world has no lanterns");
    if (copy.world.window_count > 1) {
        float z = copy.windows[1].position.z;
        copy.windows[1].position.z = 1e7f;
        CHECK(named("window far outside the map", "window", "[1]") == 0);
        copy.windows[1].position.z = z;
    }
    if (copy.world.resident_count) {
        float z = copy.residents[0].end.z;
        copy.residents[0].end.z = INFINITY;
        CHECK(named("resident walks to infinity", "resident", "[0]") == 0);
        copy.residents[0].end.z = z;
    } else
        puts("damage resident walks to infinity         -> skipped, this world has no residents");
    float tie = copy.moorings[0][1].x;
    copy.moorings[0][1].x = 1e6f;
    CHECK(named("mooring far outside the map", "mooring", "[0]") == 0);
    copy.moorings[0][1].x = tie;
    size_t places = copy.world.place_count;
    for (size_t i = places; i <= BOAT_WORLD_PLACES; ++i)
        copy.places[i] = copy.places[0];
    copy.world.place_count = BOAT_WORLD_PLACES + 1;
    CHECK(named("33 places", "cap", "places") == 0);
    copy.world.place_count = places;
    copy.places[0].position = dry;
    CHECK(named("place on land", "place_water", copy.places[0].name) == 0);
    copy.places[0] = boat_archipelago_world.places[0];
    unsigned services = copy.life.service_count;
    copy.life.service_count = BOAT_SCENE_SERVICES + 1;
    CHECK(named("9 services", "cap", "services") == 0);
    copy.life.service_count = services;
    if (serviced) {
        copy.life.services[0].berth[0] = 'X';
        CHECK(named("service names a missing berth", "service_ref", copy.life.services[0].id) == 0);
        copy.life.services[0] = boat_archipelago_world.life->services[0];
    }
    CHECK(clean("run-time copy, repaired") == 0);
    return 0;
}

int main(void)
{
    CHECK(boat_scenery_load(&boat_archipelago_map, PROTEUS_ARCHIPELAGO_PACK));
    const BoatMapDescription *loaded = boat_scenery_of(&boat_archipelago_map);
    CHECK(loaded);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location(BOAT_LOCATION_ARCHIPELAGO)));
    size_t triangles;
    const Mesh3D *drawn = boat_water_render_map(&boat_archipelago_map)->mesh;
    float *xyz = test_world_check_flatten(drawn, &triangles);
    CHECK(xyz);
    BoatWorldCheckInput input = { .resources = &resources,
        .scenery = loaded,
        .cpu_water = drawn,
        .gpu_water_xyz = xyz,
        .gpu_water_triangles = triangles };
    BoatWorldViolation violations[64];
    size_t found = boat_world_check(&input, violations, 64);
    test_world_check_print("compiled Skerry Reach", violations, found < 64 ? found : 64);
    CHECK(found == 0);
    test_world_check_summary("compiled Skerry Reach", &resources, loaded, drawn);
    free(xyz);
    boat_world_resources_destroy(&resources);

    CHECK(copy_make(loaded) == 0);
    int result = damage();
    copy_destroy();
    if (result)
        return result;
    puts("boat_world_agreement=ok");
    return 0;
}
