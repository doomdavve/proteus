// Regenerate the title's fixed river view without a player boat or player wake.
#include "core/boat_world.h"
#include "raylib.h"
#include "raymath.h"
#include "render/boat_gpu.h"
#include "support/boat_test_scenery.h"
#if !defined(__EMSCRIPTEN__)
#include "tools/review_sdl_host.h"
#endif

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#if !defined(__EMSCRIPTEN__)
static int run_sdl(const char *output_path, const char *high_path)
{
    BoatWorldResources resources = { 0 };
    ReviewSdlHost host = { 0 };
    int result = 1;
    ReviewSdlConfig cfg = {
        .title = "Wake Velocity / title backdrop",
        .width = 320,
        .height = 200,
        .hidden = true,
        .present_flip_x = true,
        .with_scene = true,
        .aa = true,
    };
    if (!boat_world_resources_init(&resources, test_location(TEST_RIVER))
        || !review_sdl_host_init(&host, &cfg)
        || !review_sdl_host_bind_map(&host, resources.definition->map)) {
        fprintf(stderr, "title_backdrop SDL init failed: %s\n", host.error);
        goto cleanup;
    }

    BoatWorld world;
    boat_world_init(&world, &resources, boat_water_gentle());
    const BoatViewState view
        = { .boat = { .position = { 641.115f, -842.196f }, .heading = .850f }, .time = 73.350 };
    const BoatPresentation presentation = { .camera_heading = .850f + BOAT_PI };
    static WaterfrontSceneFrame frame;
    boat_scene_frame(&view, &presentation, &world,
        (BoatCamera) { .distance = 32, .height = 4, .fixed_fov = true }, &frame);
    frame.camera.vertical_fov = 62 * BOAT_DEG2RAD;
    frame.player_active = false;

    BoatImage img = { 0 };
    if (!review_sdl_host_capture_frame_image(&host, &frame, NULL, true, &img, NULL)) {
        fprintf(stderr, "title_backdrop SDL 4x AA render failed: %s\n", host.error);
        goto cleanup;
    }
    bool saved = boat_image_save_png_file(&img, output_path);
    boat_image_free(&img);
    if (!saved) {
        goto cleanup;
    }

    if (high_path) {
        (void)gpu_sdl_scene_set_aa_enabled(host.scene, false);
        if (!review_sdl_host_resize(&host, 1280, 800)
            || !review_sdl_host_capture_frame_image(&host, &frame, NULL, true, &img, NULL)) {
            fprintf(stderr, "title_backdrop SDL high render failed: %s\n", host.error);
            goto cleanup;
        }
        saved = boat_image_save_png_file(&img, high_path);
        boat_image_free(&img);
        if (!saved) {
            goto cleanup;
        }
    }
    result = 0;
cleanup:
    review_sdl_host_destroy(&host);
    boat_world_resources_destroy(&resources);
    return result;
}
#endif

int main(int argc, char **argv)
{
    test_scenery_load();
    bool use_sdl = false;
    const char *outputs[2] = { NULL, NULL };
    int output_count = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--renderer") && i + 1 < argc) {
            const char *name = argv[++i];
            if (!strcmp(name, "sdl")) {
                use_sdl = true;
            } else if (!strcmp(name, "gpu")) {
                use_sdl = false;
            } else {
                fprintf(stderr, "Unsupported renderer: %s\n", name);
                return 2;
            }
        } else if (!strcmp(argv[i], "--output") && i + 1 < argc && output_count < 2) {
            outputs[output_count++] = argv[++i];
        } else if (argv[i][0] != '-' && output_count < 2) {
            outputs[output_count++] = argv[i];
        } else {
            output_count = 0;
            break;
        }
    }
    if (output_count != 1 && output_count != 2) {
        fprintf(stderr,
            "Usage: title_backdrop [--renderer gpu|sdl] [--output] OUTPUT.png [HIGH.png] "
            "(requires desktop graphics)\n");
        return 2;
    }
    if (use_sdl) {
#if !defined(__EMSCRIPTEN__)
        return run_sdl(outputs[0], outputs[1]);
#else
        fprintf(stderr, "SDL renderer is only supported on native builds.\n");
        return 2;
#endif
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(320, 200, "Wake Velocity / title backdrop");
    BoatGpu gpu = { 0 };
    BoatWorldResources resources = { 0 };
    Image image = { 0 };
    int result = 1;
    if (!IsWindowReady() || !boat_world_resources_init(&resources, test_location(TEST_RIVER))
        || !boat_gpu_init(&gpu, true)
        || !waterfront_scenery_bind(&gpu.scenery, resources.definition->map)
        || !waterfront_gpu_scene_bind(&gpu.scene, &gpu.scenery))
        goto cleanup;
    BoatWorld world;
    boat_world_init(&world, &resources, boat_water_gentle());
    const BoatViewState view
        = { .boat = { .position = { 641.115f, -842.196f }, .heading = .850f }, .time = 73.350 };
    const BoatPresentation presentation = { .camera_heading = .850f + PI };
    static WaterfrontSceneFrame frame;
    boat_scene_frame(&view, &presentation, &world,
        (BoatCamera) { .distance = 32, .height = 4, .fixed_fov = true }, &frame);
    // Match the original moving capture's fully widened lens without simulating a boat.
    frame.camera.vertical_fov = 62 * DEG2RAD;
    // The camera is already evaluated. Draw ordinary scenery/water with no player layer.
    frame.player_active = false;
    RenderTexture2D target = gpu.supersampled;
    BeginTextureMode(target);
    waterfront_gpu_scene_draw(&gpu.scene, &frame, target.texture.width, target.texture.height);
    EndTextureMode();
    if (output_count == 2) {
        image = LoadImageFromTexture(target.texture);
        if (!IsImageValid(image))
            goto cleanup;
        ImageFlipVertical(&image);
        ImageFlipHorizontal(&image);
        if (!ExportImage(image, outputs[1]))
            goto cleanup;
        UnloadImage(image);
        image = (Image) { 0 };
    }
    BeginTextureMode(gpu.target);
    ClearBackground(BLACK);
    BeginShaderMode(gpu.downsample);
    DrawTexturePro(target.texture, (Rectangle) { 0, 0, 1280, -800 }, (Rectangle) { 0, 0, 320, 200 },
        (Vector2) { 0 }, 0, WHITE);
    EndShaderMode();
    EndTextureMode();
    image = LoadImageFromTexture(gpu.target.texture);
    if (!IsImageValid(image))
        goto cleanup;
    ImageFlipVertical(&image);
    ImageFlipHorizontal(&image);
    result = ExportImage(image, outputs[0]) ? 0 : 1;
cleanup:
    if (IsImageValid(image))
        UnloadImage(image);
    boat_gpu_destroy(&gpu);
    boat_world_resources_destroy(&resources);
    CloseWindow();
    return result;
}
