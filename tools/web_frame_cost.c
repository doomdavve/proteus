// What the renderer costs a browser over time: a boat runs through Gothenburg Harbour, one drawn
// frame per animation frame, and the CPU time and spacing of the frames are printed. GPU time is
// not measured. Built by cmake/Web.cmake; run it with: node tests/web/run_gpu.cjs web_frame_cost
// [WIDTH HEIGHT]
#include "core/boat.h"
#include "core/boat_location.h"
#include "core/boat_wake_objects.h"
#include "core/boat_world.h"
#include "platform/sdl_shell.h"
#include "render/boat_presentation.h"
#include "render/boat_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_scene.h"
#include "render/waterfront_grade.h"
#include "scenery/boat_scenery.h"
#include <emscripten.h>
#include <stdio.h>
#include <stdlib.h>

// clang-format off
EM_ASYNC_JS(void, next_animation_frame, (void), {
    await new Promise(resolve => requestAnimationFrame(resolve));
})
// clang-format on

static double now(void) { return emscripten_get_now(); }
static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            fprintf(stderr, "failed line %d %s\n", __LINE__, #c);                                  \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
enum { N = 480, WARM = 120 };
int main(int argc, char **argv)
{
    int w = argc > 1 ? atoi(argv[1]) : 320, h = argc > 2 ? atoi(argv[2]) : 200;
    static ProteusSdlShell shell;
    char err[256] = { 0 };
    CHECK(proteus_sdl_shell_open(
        &shell, &(ProteusSdlWindowConfig) { .title = "loop", .width = 640, .height = 400 }));
    GpuSdlDevice *d = gpu_sdl_device_create(&shell,
        &(GpuSdlDeviceConfig) { .logical_width = w, .logical_height = h, .present_flip_x = true },
        err, sizeof err);
    if (!d) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    double t0 = now();
    GpuSdlScene *s = gpu_sdl_scene_create(d);
    CHECK(s);
    double t1 = now();
    const BoatWorldDefinition *def = boat_location(BOAT_LOCATION_OUTER);
    CHECK(def);
    CHECK(boat_scenery_load_location(def, "assets/"));
    static WaterfrontScenery scenery;
    CHECK(waterfront_scenery_bind(&scenery, def->map));
    CHECK(gpu_sdl_scene_bind_scenery(s, &scenery));
    double t2 = now();
    printf("loaded pipelines=%.0f map=%.0f\n", t1 - t0, t2 - t1);
    gpu_sdl_scene_set_nordic_enabled(s, true);
    CHECK(gpu_sdl_scene_set_hdr_enabled(s, true));
    gpu_sdl_scene_set_grade(s, waterfront_grade(WATERFRONT_DAYLIGHT_DAY));
    static BoatWorldResources res;
    CHECK(boat_world_resources_init(&res, def));
    static BoatWakeObjects wakes;
    CHECK(boat_wake_objects_init(&wakes, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    BoatWater water = boat_water_gentle();
    water.objects = &wakes;
    static BoatWorld world;
    boat_world_init(&world, &res, water);
    static BoatViewState v;
    boat_reset_location(&v.boat, def);
    v.time = 3;
    static BoatPresentation pres;
    boat_presentation_reset(&pres);
    static BoatWaterMeshCache cache;
    static WaterfrontSceneFrame frame;
    static double cpu[N], gap[N];
    int n = 0;
    double last = 0;
    GpuSdlSceneStats st = { 0 };
    for (int i = 0; i < N + WARM; ++i) {
        next_animation_frame();
        double a = now();
        if (i > WARM)
            gap[n] = a - last;
        last = a;
        ProteusSdlFrameEvents ev;
        proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        v.time += 1.0 / 60;
        v.boat.position.y += 8.0f / 60;
        boat_wake_objects_advance(&wakes);
        boat_wake_objects_advance(&wakes);
        boat_wake_objects_track(&wakes, 0u, v.boat.position, 8.0f, 1.0f);
        boat_presentation_step_flag(&pres.flag, &v.boat, v.time);
        boat_scene_frame(&v, &pres, &world, BOAT_CAMERA_DEFAULT, &frame);
        frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
        const Mesh3D *m = boat_water_patch_arcade(
            &cache, def->map, (BoatVec2) { -v.boat.position.x, v.boat.position.y });
        gpu_sdl_scene_set_water_revision(s, cache.patch_revision);
        CHECK(gpu_sdl_device_begin_frame(d));
        CHECK(gpu_sdl_scene_render(s, &frame, m, &st));
        CHECK(gpu_sdl_device_present(d, true));
        CHECK(gpu_sdl_device_end_frame(d));
        if (i > WARM)
            cpu[n++] = now() - a;
    }
    qsort(cpu, n, sizeof *cpu, cmp);
    qsort(gap, n, sizeof *gap, cmp);
    printf("loop=ok %dx%d frames=%d frame_work_ms p50=%.2f p95=%.2f p99=%.2f max=%.2f | gap_ms "
           "p50=%.2f p95=%.2f p99=%.2f max=%.2f | pipelines=%.0fms map=%.0fms draws=%u tris=%u\n",
        w, h, n, cpu[n / 2], cpu[n * 95 / 100], cpu[n * 99 / 100], cpu[n - 1], gap[n / 2],
        gap[n * 95 / 100], gap[n * 99 / 100], gap[n - 1], t1 - t0, t2 - t1, st.draw_calls,
        st.triangles);
    return 0;
}
