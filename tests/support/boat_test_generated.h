#ifndef BOAT_TEST_GENERATED_H
#define BOAT_TEST_GENERATED_H
#include "core/boat_archipelago.h"
#include "core/boat_generated_world.h"
#include "core/boat_location.h"
#include "core/boat_scene_definition.h"
#include "raylib.h"
#include "scenery/boat_ambient.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_water_atlas.h"

#include <stdlib.h>
#include <string.h>

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#define TEST_ARENA_POISON(p, size) ASAN_POISON_MEMORY_REGION(p, size)
#define TEST_ARENA_UNPOISON(p, size) ASAN_UNPOISON_MEMORY_REGION(p, size)
#endif
#endif
#ifndef TEST_ARENA_POISON
#define TEST_ARENA_POISON(p, size) ((void)0)
#define TEST_ARENA_UNPOISON(p, size) ((void)0)
#endif

// A small run-time world whose whole storage is one block. A test keeps the block and fills it
// again after closing, so the next world has exactly the old addresses whatever the allocator
// (or a sanitizer's quarantine) does; between worlds the block is poisoned.
enum { TEST_GENERATED_LAND = 12 };
typedef struct {
    BoatVec3 vertices[4 + 4 * 4];
    Triangle3D triangles[2 + TEST_GENERATED_LAND];
    Mesh3D water, full;
    BoatMapDescription map, surface;
    BoatGeneratedWorld world;
    BoatSceneDefinition life;
    BoatArchipelagoPlace place;
    BoatArchipelagoResident resident;
    BoatVec3 mooring[1][2];
    unsigned short ground[4];
    BoatWorldDefinition definition;
    int kind;
} TestGenerated;

// Two kinds of world: a wide sea (0) and a narrow channel (1), with other land, berth, ground,
// places and walker. Both start the boat within one water patch centre of the origin.
static inline void test_generated_fill(TestGenerated *w, int kind)
{
    TEST_ARENA_UNPOISON(w, sizeof(*w));
    memset(w, 0, sizeof(*w));
    float x = kind ? 24.0f : 150.0f, z = kind ? 110.0f : 150.0f, high = kind ? 9.0f : 4.0f;
    const BoatVec3 sea[4] = { { -x, 0, -z }, { -x, 0, z }, { x, 0, z }, { x, 0, -z } };
    memcpy(w->vertices, sea, sizeof(sea));
    w->triangles[0] = (Triangle3D) { { 0, 1, 2 }, { 67, 151, 180, 255 } };
    w->triangles[1] = (Triangle3D) { { 0, 2, 3 }, { 67, 151, 180, 255 } };
    unsigned int v = 4, t = 2;
    for (int side = 0; side < 4; ++side) { // A raised strip along each shore.
        BoatVec3 a = sea[side], b = sea[(side + 1) % 4];
        float ox = side == 0 ? -30.0f : side == 2 ? 30.0f : 0;
        float oz = side == 1 ? 30.0f : side == 3 ? -30.0f : 0;
        BoatVec3 strip[4] = { { a.x, high, a.z }, { b.x, high, b.z }, { b.x + ox, high, b.z + oz },
            { a.x + ox, high, a.z + oz } };
        memcpy(&w->vertices[v], strip, sizeof(strip));
        BoatColor color
            = kind ? (BoatColor) { 170, 90, 60, 255 } : (BoatColor) { 90, 130, 80, 255 };
        const unsigned int corners[3][3] = { { 0, 2, 1 }, { 0, 3, 2 }, { 0, 1, 2 } };
        for (int i = 0; i < 3; ++i, ++t) {
            for (int j = 0; j < 3; ++j)
                w->triangles[t].vertices[j] = v + corners[i][j];
            w->triangles[t].color = color;
        }
        v += 4;
    }
    w->water = (Mesh3D) { w->vertices, w->triangles, 2 };
    w->full = (Mesh3D) { w->vertices, w->triangles, 2 + TEST_GENERATED_LAND };
    w->kind = kind;
    w->life = *boat_archipelago_world.life;
    w->life.berth_count = 1;
    w->life.berths[0].x = kind ? -8.0f : 40.0f;
    w->life.berths[0].z = kind ? 50.0f : -60.0f;
    w->life.gulls.flock_count = 1;
    w->life.gulls.flocks[0].x = 0;
    w->life.gulls.flocks[0].z = 0;
    w->life.gulls.flocks[0].count = kind ? 3 : 2;
    w->life.gulls.flocks[0].follow_actor = -1;
    for (unsigned i = 0; kind && i < w->life.traffic.actor_count; ++i)
        w->life.traffic.actors[i].phase += (float)(w->life.traffic.actors[i].period * .5);
    w->place = (BoatArchipelagoPlace) { kind ? "CHANNEL" : "SEA", { 0, kind ? -80 : 110 }, 30 };
    w->resident = (BoatArchipelagoResident) { .start = { kind ? 15 : 60, high, 0 },
        .end = { kind ? 15 : 60, high, 6 },
        .period = 20,
        .pause = 2,
        .coat = { (unsigned char)(10 + kind), 2, 3, 255 } };
    w->mooring[0][0] = (BoatVec3) { -w->life.berths[0].x, 1, w->life.berths[0].z };
    w->mooring[0][1] = (BoatVec3) { -w->life.berths[0].x + 3, 1, w->life.berths[0].z };
    for (int i = 0; i < 4; ++i)
        w->ground[i] = (unsigned short)(kind ? 3000 : 600);
    w->map = (BoatMapDescription) {
        .mesh = &w->water, .bridge_first_triangle = 2, .generated = &w->world
    };
    w->surface = (BoatMapDescription) { .mesh = &w->water, .bridge_first_triangle = 2 };
    w->world = (BoatGeneratedWorld) { .map = &w->map,
        .water_surface = &w->surface,
        .life = &w->life,
        .spawn = { kind ? 2.0f : -2.0f, 0 },
        .ground = { w->ground, 2, 2, -10000, -10000, 20000 },
        .places = &w->place,
        .place_count = 1,
        .moorings = w->mooring,
        .mooring_count = 1,
        .residents = &w->resident,
        .resident_count = 1 };
    w->definition = *boat_location(BOAT_LOCATION_ARCHIPELAGO);
    w->definition.map = &w->map;
}

static inline bool test_generated_open(TestGenerated *w, int kind)
{
    test_generated_fill(w, kind);
    return boat_generated_world_open(&w->world, &w->map, &w->surface);
}

// What a host does after a successful close: the storage is gone.
static inline void test_generated_free(TestGenerated *w)
{
    memset(w, 0xA5, sizeof(*w));
    TEST_ARENA_POISON(w, sizeof(*w));
}

static inline void test_generated_put32(unsigned char *p, uint32_t value)
{
    for (int i = 0; i < 4; ++i)
        p[i] = (unsigned char)(value >> (8 * i));
}

// W's pack (version 1) with room for a caller's damage; free the result.
static inline unsigned char *test_generated_pack(const TestGenerated *w, size_t *size)
{
    size_t raw = sizeof(w->vertices) + sizeof(w->triangles);
    unsigned char *payload = malloc(raw);
    if (!payload)
        return NULL;
    memcpy(payload, w->vertices, sizeof(w->vertices));
    memcpy(payload + sizeof(w->vertices), w->triangles, sizeof(w->triangles));
    int packed = 0;
    unsigned char *stream = CompressData(payload, (int)raw, &packed);
    free(payload);
    unsigned char *file = stream ? malloc(32 + (size_t)packed) : NULL;
    if (file) {
        const uint32_t words[8] = { 0x4E435350, 1, 4 + 4 * 4, 2 + TEST_GENERATED_LAND, 2,
            2 + TEST_GENERATED_LAND, (uint32_t)raw, (uint32_t)packed };
        for (int i = 0; i < 8; ++i)
            test_generated_put32(file + 4 * i, words[i]);
        memcpy(file + 32, stream, (size_t)packed);
        *size = 32 + (size_t)packed;
    }
    MemFree(stream);
    return file;
}

// Load W's pack and a one-value atlas and ambient sidecar, as a host would from its files.
static inline bool test_generated_load(const TestGenerated *w)
{
    size_t size = 0;
    unsigned char *pack = test_generated_pack(w, &size);
    bool ok = pack && boat_scenery_load_bytes(&w->map, pack, size);
    free(pack);
    if (!ok)
        return false;
    unsigned char texels[4 * 4 * 4], corners[(2 + TEST_GENERATED_LAND) * 3] = { 0 };
    for (int i = 0; i < 16; ++i)
        memcpy(
            &texels[4 * i], (unsigned char[]) { 200, 100, 10, (unsigned char)(50 + w->kind) }, 4);
    memset(corners + 6, 20 + w->kind, sizeof(corners) - 6);
    unsigned char file[1024];
    int packed = 0;
    unsigned char *stream = CompressData(texels, sizeof(texels), &packed);
    ok = stream && (size_t)packed + BOAT_WATER_ATLAS_HEADER <= sizeof(file);
    if (ok) {
        boat_water_atlas_header(
            file, 4, 4, -160, -160, 64, boat_water_atlas_key(&w->map), (size_t)packed);
        memcpy(file + BOAT_WATER_ATLAS_HEADER, stream, (size_t)packed);
        ok = boat_water_atlas_load_bytes(&w->map, file, BOAT_WATER_ATLAS_HEADER + (size_t)packed);
    }
    MemFree(stream);
    stream = ok ? CompressData(corners, sizeof(corners), &packed) : NULL;
    ok = stream && (size_t)packed + BOAT_AMBIENT_HEADER <= sizeof(file);
    if (ok) {
        const Mesh3D *mesh = boat_scenery_of(&w->map)->mesh;
        boat_ambient_header(file, mesh->triangle_count, boat_ambient_key(mesh), (size_t)packed);
        memcpy(file + BOAT_AMBIENT_HEADER, stream, (size_t)packed);
        ok = boat_ambient_load_bytes(&w->map, file, BOAT_AMBIENT_HEADER + (size_t)packed);
    }
    MemFree(stream);
    return ok;
}

#endif
