// Repeatable CPU berth and river-traffic views; poses come from the shared scene snapshot.
#include "core/boat_math.h"
#include "core/waterfront_city.h"
#include "platform/boat_image.h"
#include "render/boat_water_mesh.h"
#include "render/waterfront.h"
#include "scenery/boat_scenery.h"
#include "support/boat_test_location.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void load_scenery(void)
{
    if (boat_scenery_load_location(&test_river_definition, "assets/"))
        return;
    if (!boat_scenery_load_location(&test_river_definition, PROTEUS_SOURCE_DIR "/assets/")) {
        fprintf(stderr,
            "Cannot load the river scenery pack from " PROTEUS_SOURCE_DIR "/assets/geometry/.\n");
        exit(1);
    }
}

static void usage(void)
{
    puts("Usage: harbor_review --screenshot FILE "
         "[--view marina|workboat|overview|launch|traffic|ferry|bridge]\n"
         "       [--renderer cpu] [--waves] [--time SECONDS] "
         "[--resolution 320x180|320x200|320x240]\n"
         "CPU-only, display-free screenshot capture (default view: marina).");
    puts("M2 hull lettering: --view names-port|names-starboard|names-far (two customized "
         "runabouts).");
}

// Double world seconds up to 30 days, for long-session water and traffic probes.
static bool number(const char *text, double *value)
{
    char *end;
    *value = strtod(text, &end);
    return end != text && !*end && isfinite(*value) && *value >= 0 && *value <= 2592000;
}

static View3D follow_vessel(View3D camera, const char *view, double time)
{
    int index = !strcmp(view, "ferry") ? 3 : !strcmp(view, "launch") ? 0 : -1;
    if (index >= 0) {
        WaterfrontVesselMotion m = waterfront_traffic_motion(index, time);
        BoatVec3 forward = boat_vec3_norm(m.velocity);
        BoatVec3 right = { -forward.z, 0, forward.x };
        camera.position = boat_vec3_add(m.position,
            boat_vec3_add(boat_vec3_add(boat_vec3_scale(right, index == 3 ? 32 : 13),
                              boat_vec3_scale(forward, index == 3 ? 12 : 10)),
                (BoatVec3) { 0, index == 3 ? 10 : 7, 0 }));
        camera.target = boat_vec3_add(m.position, (BoatVec3) { 0, index == 3 ? 2 : .9f, 0 });
    }
    return camera;
}

int main(int argc, char **argv)
{
    load_scenery();
    const char *view = "marina", *screenshot = NULL;
    bool waves = false;
    double time = 0;
    int height = 200;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help")) {
            usage();
            return 0;
        } else if (!strcmp(argv[i], "--view") && i + 1 < argc) {
            view = argv[++i];
            if (strcmp(view, "marina") && strcmp(view, "workboat") && strcmp(view, "overview")
                && strcmp(view, "ferry") && strcmp(view, "launch") && strcmp(view, "traffic")
                && strcmp(view, "bridge") && strcmp(view, "names-port")
                && strcmp(view, "names-starboard") && strcmp(view, "names-far"))
                goto invalid;
        } else if (!strcmp(argv[i], "--renderer") && i + 1 < argc) {
            const char *name = argv[++i];
            if (!strcmp(name, "gpu")) {
                fprintf(
                    stderr, "harbor_review is CPU-only; --renderer gpu is no longer supported.\n");
                goto invalid;
            }
            if (strcmp(name, "cpu"))
                goto invalid;
        } else if (!strcmp(argv[i], "--frames")) {
            fprintf(stderr, "harbor_review is CPU-only; --frames is no longer supported.\n");
            goto invalid;
        } else if (!strcmp(argv[i], "--waves")) {
            waves = true;
        } else if (!strcmp(argv[i], "--time") && i + 1 < argc) {
            if (!number(argv[++i], &time))
                goto invalid;
        } else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) {
            screenshot = argv[++i];
        } else if (!strcmp(argv[i], "--resolution") && i + 1 < argc) {
            const char *size = argv[++i];
            if (!strcmp(size, "320x180"))
                height = 180;
            else if (!strcmp(size, "320x200"))
                height = 200;
            else if (!strcmp(size, "320x240"))
                height = 240;
            else
                goto invalid;
        } else {
            goto invalid;
        }
    }
    if (!screenshot)
        goto invalid;
    View3D camera = { .position = { 12, 8, 157 },
        .target = { -15, 2, 182 },
        .up = { 0, 1, 0 },
        .vertical_fov = 58 * BOAT_DEG2RAD,
        .near_plane = .25f,
        .far_plane = 1400 };
    if (!strcmp(view, "workboat")) {
        camera.position = (BoatVec3) { 20, 6.5f, 18 };
        camera.target = (BoatVec3) { 42, 1.8f, 35 };
    } else if (!strcmp(view, "overview")) {
        camera.position = (BoatVec3) { 145, 145, 85 };
        camera.target = (BoatVec3) { 4, 0, 125 };
    } else if (!strcmp(view, "traffic")) {
        camera.position = (BoatVec3) { 220, 65, -80 };
        camera.target = (BoatVec3) { 50, 0, -290 };
    } else if (!strcmp(view, "bridge")) {
        // Hisingsbron's lift span, from the south-east approach.
        camera.position = (BoatVec3) { 3524, 24, 2032 };
        camera.target = (BoatVec3) { 3504, 16, 1962 };
    }
    bool names = !strncmp(view, "names-", 6);
    static const BoatSceneDefinition named_scene = { .version = BOAT_SCENE_VERSION,
        .berths_present = true,
        .modules_present = true,
        .berth_count = 2,
        .berths = { { .id = "mira",
                        .recipe = BOAT_SCENE_BERTH_RUNABOUT,
                        .x = 13,
                        .z = 167,
                        .appearance = { .length = 5.2f,
                            .beam = 1.9f,
                            .hull = { 35, 70, 125, 255 },
                            .deck = { 180, 145, 100, 255 },
                            .trim = { 235, 225, 195, 255 },
                            .name = "MIRA" } },
            { .id = "salt",
                .recipe = BOAT_SCENE_BERTH_RUNABOUT,
                .x = 13,
                .z = 173,
                .appearance = { .length = 6.6f,
                    .beam = 2.3f,
                    .hull = { 220, 150, 45, 255 },
                    .deck = { 150, 110, 75, 255 },
                    .trim = { 35, 60, 85, 255 },
                    .name = "SALT" } } } };
    camera = follow_vessel(camera, view, time);
    if (names) {
        float side = !strcmp(view, "names-starboard") ? -1 : 1;
        float distance = !strcmp(view, "names-far") ? 32 : 12;
        camera.position = (BoatVec3) { -13 + side * distance, 1.6f, 170 };
        camera.target = (BoatVec3) { -13, .35f, 170 };
    }

    int result = 0;
    BoatColor *pixels = NULL;
    Renderer3D cpu = { 0 };
    BoatWaterMeshCache water_mesh = { 0 };
    WaterfrontScenery scenery = { 0 };
    WaterfrontHarborModels harbor_models = { 0 };
    BoatWater water = waves ? boat_water_gentle() : (BoatWater) { 0 };
    if (!strcmp(view, "bridge"))
        water.upstream = true; // Draw the Hisingsbron lift span and upstream service.
    if (!waterfront_scenery_init(&scenery, &waterfront_city_river_map)) {
        result = 1;
        goto cleanup;
    }
    pixels = malloc((size_t)320 * (size_t)height * sizeof(*pixels));
    if (!pixels) {
        result = 1;
        goto cleanup;
    }

    WaterfrontSceneFrame frame;
    waterfront_scene_evaluate(time, water, &frame);
    if (names)
        waterfront_harbor_evaluate_scene(&named_scene, water, time, NULL, &frame.harbor);
    frame.camera = camera;
    frame.player_active = true;
    frame.player_water = water;
    frame.player.hull = frame.player.cabin = frame.player.engine
        = (Transform3D) { .position = { frame.camera.target.x, -100, frame.camera.target.z },
              .scale = { 1, 1, 1 } };

    if (!waterfront_draw_boating(&cpu, &scenery, pixels, 320, height, frame.camera, waves,
            (WaterfrontSquall) { 0 }, &frame.lighting, frame.time)) {
        result = 1;
        goto cleanup;
    }
    if (waves) {
        const Mesh3D *surface
            = boat_water_surface(&water_mesh, &waterfront_city_river_map, water, frame.time);
        if (!surface) {
            result = 1;
            goto cleanup;
        }
        renderer3d_draw_emissive_mesh(&cpu, surface, (Transform3D) { .scale = { 1, 1, 1 } });
    }
    waterfront_draw_traffic(&cpu, &frame.traffic);
    if (!waterfront_draw_harbor(&cpu, &harbor_models, &frame.harbor)) {
        result = 1;
        goto cleanup;
    }
    result = boat_image_write_png_rgba(screenshot, 320, height, (const uint8_t *)pixels) ? 0 : 1;

cleanup:
    renderer3d_destroy(&cpu);
    free(pixels);
    boat_water_mesh_cache_destroy(&water_mesh);
    waterfront_scenery_destroy(&scenery);
    waterfront_harbor_models_destroy(&harbor_models);
    return result;
invalid:
    usage();
    return 2;
}
