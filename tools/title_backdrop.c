// Regenerate the title's fixed river view without a player boat or player wake.
#include "core/boat_world.h"
#include "support/boat_test_scenery.h"
#include "tools/review_sdl_host.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int render(const char *output_path, const char *high_path)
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
        fprintf(stderr, "title_backdrop init failed: %s\n", host.error);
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
        fprintf(stderr, "title_backdrop 4x AA render failed: %s\n", host.error);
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
            fprintf(stderr, "title_backdrop high render failed: %s\n", host.error);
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

int main(int argc, char **argv)
{
    test_scenery_load();
    if (argc < 2 || argc > 3 || argv[1][0] == '-' || (argc == 3 && argv[2][0] == '-')) {
        fprintf(stderr, "Usage: title_backdrop OUTPUT.png [HIGH.png] (needs a GPU)\n");
        return 2;
    }
    return render(argv[1], argc == 3 ? argv[2] : NULL);
}
