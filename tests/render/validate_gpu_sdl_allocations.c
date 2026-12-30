/* Drawing a steady frame allocates nothing of ours: every upload goes through reused buffers. This
 * program's allocator replaces the C library's for the code linked into it, which is the game's and
 * SDL's, so what Metal and the system allocate for themselves is not counted. Needs a GPU, but no
 * display. */
#include "core/boat.h"
#include "core/boat_location.h"
#include "core/boat_wake_objects.h"
#include "platform/boat_image.h"
#include "platform/sdl_shell.h"
#include "render/boat_presentation.h"
#include "render/boat_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_scene.h"
#include "render/waterfront_lighting.h"

#include <malloc/malloc.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);               \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { WARM_UP = 60, MEASURED = 60 }; // Buffers still grow in the first frames.

static atomic_int allocations;

void *malloc(size_t size)
{
    atomic_fetch_add(&allocations, 1);
    return malloc_zone_malloc(malloc_default_zone(), size);
}

void *calloc(size_t count, size_t size)
{
    atomic_fetch_add(&allocations, 1);
    return malloc_zone_calloc(malloc_default_zone(), count, size);
}

void *realloc(void *old, size_t size)
{
    atomic_fetch_add(&allocations, 1);
    malloc_zone_t *zone = old ? malloc_zone_from_ptr(old) : NULL;
    return malloc_zone_realloc(zone ? zone : malloc_default_zone(), old, size);
}

static int run(ProteusSdlShell *shell, GpuSdlDevice *device, GpuSdlScene *scene)
{
    BoatWorldResources resources = { 0 };
    const BoatWorldDefinition *basin = boat_location(BOAT_LOCATION_BASIN);
    CHECK(basin && boat_world_resources_init(&resources, basin));
    BoatWakeObjects wakes = { 0 };
    CHECK(boat_wake_objects_init(&wakes, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    BoatWater water = boat_water_gentle();
    water.objects = &wakes;
    BoatWorld world = { 0 };
    boat_world_init(&world, &resources, water);
    BoatViewState view = { 0 };
    boat_reset_location(&view.boat, basin);
    BoatPresentation presentation = { 0 };
    boat_presentation_reset(&presentation);
    BoatWaterMeshCache water_cache = { 0 };
    static WaterfrontSceneFrame frame;
    BoatImage image = { 0 };
    GpuSdlSceneStats stats = { 0 };

    int before = 0;
    for (int i = 0; i < WARM_UP + MEASURED; ++i) {
        if (i == WARM_UP) {
            before = atomic_load(&allocations);
        }
        for (int tick = 0; tick < 2; ++tick) {
            boat_wake_objects_advance(&wakes);
            float s = (float)(2 * i + tick) / 120.0f;
            BoatVec2 stern = { -1.5f + 0.4f * sinf(s * 0.7f), -14.0f + s * 4.5f };
            boat_wake_objects_track(&wakes, 0u, stern, 6.5f, 1.0f);
        }
        view.time = i / 60.0;
        boat_presentation_step_flag(&presentation.flag, &view.boat, view.time);
        CHECK(proteus_sdl_shell_poll_events(shell, NULL, NULL));
        CHECK(proteus_sdl_shell_refresh_rate(shell) >= 0);
        const Mesh3D *surface = boat_water_surface(&water_cache, NULL, world.water, view.time);
        CHECK(surface);
        boat_scene_frame(&view, &presentation, &world, BOAT_CAMERA_DEFAULT, &frame);
        frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_SUNSET);
        // No water revision is set, so each frame uploads the water again.
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &frame, surface, &stats));
        // Reading back waits for the GPU, which makes the count the same on every run.
        CHECK(gpu_sdl_device_end_frame_readback(device, &image));
    }
    const int counted = atomic_load(&allocations) - before;
    CHECK(before > 0 && stats.water_draw_calls > 0 && wakes.live > 0);
    if (counted != 0) {
        fprintf(stderr, "%d allocations in %d steady frames\n", counted, MEASURED);
        return 1;
    }
    printf("gpu_sdl_allocations=ok frames=%d warm_up=%d\n", MEASURED, before);
    return 0;
}

int main(void)
{
    ProteusSdlShell shell = { 0 };
    ProteusSdlWindowConfig window
        = { .title = "Allocations", .width = 320, .height = 200, .hidden = true };
    CHECK(proteus_sdl_shell_open(&shell, &window));
    char error[256] = { 0 };
    GpuSdlDevice *device
        = gpu_sdl_device_create(&shell, &(GpuSdlDeviceConfig) { 0 }, error, sizeof(error));
    if (!device) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    GpuSdlScene *scene = gpu_sdl_scene_create(device);
    CHECK(scene);
    int result = run(&shell, device, scene);
    if (result) {
        fprintf(stderr, "device: %s\n", gpu_sdl_device_error(device));
    }
    gpu_sdl_scene_destroy(scene);
    gpu_sdl_device_destroy(device);
    proteus_sdl_shell_close(&shell);
    return result;
}
