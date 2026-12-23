#include "support/boat_test_scenery.h"
#include "tools/review_sdl_host.h"

#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int width;
    int height;
} FixtureSize;

typedef struct {
    FixtureSize size;
    const char *screenshot_path;
    int frames;
    bool visible;
    bool check;
    bool city;
    bool lighting;
    bool shadows;
    bool atmosphere;
    bool reflections;
    float time;
} FixtureOptions;

static const FixtureSize SUPPORTED_SIZES[] = {
    { 320, 180 },
    { 320, 200 },
    { 320, 240 },
};

static void print_usage(const char *program)
{
    printf("Usage: %s [--check] [--visible] [--frames N] [--screenshot FILE]\n", program);
    printf("       %s [--city --time SECONDS] [--lights on|off] [--shadows on|off] [--atmosphere "
           "on|off] [--reflections on|off]\n",
        program);
    printf("       %s [--resolution WIDTHxHEIGHT]\n", program);
    printf("Options:\n");
    printf("  --check                 verify depth, orientation, target resizing, capture, and "
           "city sky\n");
    printf("  --visible               present the virtual target in a window\n");
    printf("  --frames N              visible frames to present (default: 1)\n");
    printf("  --resolution WIDTHxHEIGHT (default: 320x200)\n");
    printf("  --screenshot FILE       export the virtual target as a PNG\n");
    printf("  --city                  render the static waterfront GPU scene\n");
    printf("  --time SECONDS          city actor time, fixed dock view (default: 0)\n");
    printf("  --lights on|off         city local-light diagnostic switch (default: on)\n");
    printf("  --shadows on|off        city directional-shadow diagnostic switch (default: on)\n");
    printf("  --atmosphere on|off     city distance-atmosphere diagnostic switch (default: on)\n");
    printf("  --reflections on|off    city water-reflection diagnostic switch (default: on)\n");
}

static bool parse_count(const char *text, int *value)
{
    char *end = NULL;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || parsed < 1 || parsed > INT_MAX)
        return false;
    *value = (int)parsed;
    return true;
}

static bool parse_time(const char *text, float *value)
{
    char *end = NULL;
    float parsed = strtof(text, &end);
    if (text[0] == '\0' || *end != '\0' || parsed < 0.0f)
        return false;
    *value = parsed;
    return true;
}

static bool parse_size(const char *text, FixtureSize *size)
{
    for (size_t i = 0; i < sizeof(SUPPORTED_SIZES) / sizeof(SUPPORTED_SIZES[0]); ++i) {
        char candidate[32];
        snprintf(candidate, sizeof(candidate), "%dx%d", SUPPORTED_SIZES[i].width,
            SUPPORTED_SIZES[i].height);
        if (strcmp(candidate, text) == 0) {
            *size = SUPPORTED_SIZES[i];
            return true;
        }
    }
    return false;
}

static bool parse_options(int argc, char **argv, FixtureOptions *options)
{
    *options = (FixtureOptions) {
        .size = { 320, 200 },
        .frames = 1,
        .lighting = true,
        .shadows = true,
        .atmosphere = true,
        .reflections = true,
    };

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--check") == 0) {
            options->check = true;
        } else if (strcmp(argv[i], "--visible") == 0) {
            options->visible = true;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            if (!parse_count(argv[++i], &options->frames)) {
                fprintf(stderr, "Invalid frame count: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            if (!parse_size(argv[++i], &options->size)) {
                fprintf(stderr, "Unsupported resolution: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            options->screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--city") == 0) {
            options->city = true;
        } else if (strcmp(argv[i], "--lights") == 0 && i + 1 < argc) {
            const char *lighting = argv[++i];
            if (strcmp(lighting, "on") == 0)
                options->lighting = true;
            else if (strcmp(lighting, "off") == 0)
                options->lighting = false;
            else {
                fprintf(stderr, "Lights must be on or off: %s\n", lighting);
                return false;
            }
        } else if (strcmp(argv[i], "--shadows") == 0 && i + 1 < argc) {
            const char *shadows = argv[++i];
            if (strcmp(shadows, "on") == 0)
                options->shadows = true;
            else if (strcmp(shadows, "off") == 0)
                options->shadows = false;
            else {
                fprintf(stderr, "Shadows must be on or off: %s\n", shadows);
                return false;
            }
        } else if (strcmp(argv[i], "--atmosphere") == 0 && i + 1 < argc) {
            const char *atmosphere = argv[++i];
            if (strcmp(atmosphere, "on") == 0)
                options->atmosphere = true;
            else if (strcmp(atmosphere, "off") == 0)
                options->atmosphere = false;
            else {
                fprintf(stderr, "Atmosphere must be on or off: %s\n", atmosphere);
                return false;
            }
        } else if (strcmp(argv[i], "--reflections") == 0 && i + 1 < argc) {
            const char *reflections = argv[++i];
            if (strcmp(reflections, "on") == 0)
                options->reflections = true;
            else if (strcmp(reflections, "off") == 0)
                options->reflections = false;
            else {
                fprintf(stderr, "Reflections must be on or off: %s\n", reflections);
                return false;
            }
        } else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            if (!parse_time(argv[++i], &options->time)) {
                fprintf(stderr, "Invalid scene time: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            exit(0);
        } else {
            fprintf(stderr, "Unknown or incomplete option: %s\n", argv[i]);
            return false;
        }
    }

    return true;
}

// Checks one tile's facade mesh, adding its triangles per material family to FAMILIES.
static void sky_fixture_frame(WaterfrontSceneFrame *frame, int view)
{
    waterfront_scene_evaluate(0, (BoatWater) { 0 }, frame);
    frame->squall = (WaterfrontSquall) { 0 };
    // Looking up from 2 km with a 25 m far plane keeps every pixel in the sky.
    frame->camera = (View3D) { .position = { 0, 2000, 0 },
        .target = view ? (BoatVec3) { 0, 2100, -100 } : (BoatVec3) { 80, 2100, -100 },
        .up = { 0, 1, 0 },
        .vertical_fov = 55 * BOAT_DEG2RAD,
        .near_plane = .3f,
        .far_plane = 25 };
}

static BoatColor boat_img_pixel(const BoatImage *img, int x, int y)
{
    const uint8_t *p = img->pixels + ((size_t)y * (size_t)img->width + (size_t)x) * 4u;
    return (BoatColor) { p[0], p[1], p[2], p[3] };
}

static bool boat_color_eq(BoatColor a, BoatColor b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool verify_fixture_2d(ReviewSdlHost *host, FixtureSize size, const char *screenshot_path)
{
    const BoatColor bg = { 20, 28, 45, 255 };
    const BoatColor red = { 230, 41, 55, 255 };
    const BoatColor green = { 0, 228, 48, 255 };
    const BoatColor blue = { 0, 121, 241, 255 };
    const BoatColor yellow = { 253, 249, 0, 255 };

    if (!gpu_sdl_device_begin_frame(host->device)) {
        fprintf(
            stderr, "GPU fixture: begin_frame failed: %s\n", gpu_sdl_device_error(host->device));
        return false;
    }
    BoatUiCanvas *canvas = gpu_sdl_ui_begin_composite(
        host->ui, size.width, size.height, true, bg, GPU_SDL_UI_BLEND_ALPHA);
    if (!canvas) {
        (void)gpu_sdl_device_end_frame(host->device);
        return false;
    }
    int cx = size.width / 2;
    int cy = size.height / 2;
    boat_ui_canvas_fill_rect_i(canvas, cx - 32, cy - 24, 48, 48, red);
    boat_ui_canvas_fill_rect_i(canvas, cx - 16, cy - 24, 48, 48, blue);
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, 8, 8, red);
    boat_ui_canvas_fill_rect_i(canvas, size.width - 8, 0, 8, 8, green);
    boat_ui_canvas_fill_rect_i(canvas, 0, size.height - 8, 8, 8, blue);
    boat_ui_canvas_fill_rect_i(canvas, size.width - 8, size.height - 8, 8, 8, yellow);
    if (!gpu_sdl_ui_end_composite(host->ui)) {
        (void)gpu_sdl_device_end_frame(host->device);
        return false;
    }
    BoatImage img = { 0 };
    if (!gpu_sdl_ui_end_frame_readback_composite(host->ui, &img)) {
        fprintf(
            stderr, "GPU fixture: 2D readback failed: %s\n", gpu_sdl_device_error(host->device));
        return false;
    }
    bool ok = img.width == size.width && img.height == size.height
        && boat_color_eq(boat_img_pixel(&img, 2, 2), red)
        && boat_color_eq(boat_img_pixel(&img, size.width - 3, 2), green)
        && boat_color_eq(boat_img_pixel(&img, 2, size.height - 3), blue)
        && boat_color_eq(boat_img_pixel(&img, size.width - 3, size.height - 3), yellow)
        && boat_color_eq(boat_img_pixel(&img, cx, cy), blue);
    if (!ok) {
        fprintf(stderr, "GPU fixture: 2D orientation/color readback check failed\n");
    } else if (screenshot_path) {
        ok = boat_image_save_png_file(&img, screenshot_path);
    }
    boat_image_free(&img);
    printf("sdl_fixture_2d=%s size=%dx%d\n", ok ? "ok" : "failed", size.width, size.height);
    return ok;
}

static bool verify_sky_and_seeks(ReviewSdlHost *host, FixtureSize size)
{
    gpu_sdl_scene_set_shadows_enabled(host->scene, false);
    gpu_sdl_scene_set_reflections_enabled(host->scene, false);
    gpu_sdl_scene_set_hdr_enabled(host->scene, false);

    WaterfrontSceneFrame frame;
    sky_fixture_frame(&frame, 0);
    BoatImage dawn_first = { 0 }, noon = { 0 }, night = { 0 }, dawn_again = { 0 };
    BoatColor *reference = malloc((size_t)size.width * (size_t)size.height * sizeof(*reference));
    bool ok = reference != NULL;
    if (ok) {
        ok = waterfront_lighting_hour(6.5f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &dawn_first, NULL);
    }
    if (ok) {
        waterfront_sky_draw_at(reference, size.width, size.height, frame.camera, frame.squall,
            &frame.lighting, frame.time);
        int probes = 0, mismatches = 0;
        for (int y = 8; y < size.height - 8; y += 7) {
            for (int x = 8; x < size.width - 8; x += 7) {
                BoatColor expected = reference[y * size.width + x];
                BoatColor actual = boat_img_pixel(&dawn_first, x, y);
                if (abs((int)actual.r - (int)expected.r) > 3
                    || abs((int)actual.g - (int)expected.g) > 3
                    || abs((int)actual.b - (int)expected.b) > 3 || actual.a != 255) {
                    ++mismatches;
                }
                ++probes;
            }
        }
        if (mismatches > probes / 100) {
            fprintf(stderr, "GPU fixture: sky parity mismatches=%d/%d\n", mismatches, probes);
            ok = false;
        }
    }
    size_t bytes = (size_t)size.width * (size_t)size.height * 4u;
    if (ok) {
        ok = waterfront_lighting_hour(12.0f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &noon, NULL)
            && memcmp(dawn_first.pixels, noon.pixels, bytes) != 0;
    }
    if (ok) {
        ok = waterfront_lighting_hour(21.5f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &night, NULL)
            && memcmp(noon.pixels, night.pixels, bytes) != 0;
    }
    if (ok) {
        ok = waterfront_lighting_hour(6.5f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &dawn_again, NULL)
            && memcmp(dawn_first.pixels, dawn_again.pixels, bytes) == 0;
    }
    free(reference);
    boat_image_free(&dawn_first);
    boat_image_free(&noon);
    boat_image_free(&night);
    boat_image_free(&dawn_again);
    printf("sdl_sky_seeks=%s\n", ok ? "ok" : "failed");
    return ok;
}

static bool verify_city_and_stats(ReviewSdlHost *host, FixtureOptions options)
{
    GpuSdlDeviceInfo info = gpu_sdl_device_info(host->device);
    if (!review_sdl_host_bind_map(host, &waterfront_city_river_map)) {
        fprintf(stderr, "GPU fixture: failed to bind river scenery: %s\n", host->error);
        return false;
    }
    gpu_sdl_scene_set_lighting_enabled(host->scene, options.lighting);
    gpu_sdl_scene_set_shadows_enabled(host->scene, options.shadows);
    gpu_sdl_scene_set_atmosphere_enabled(host->scene, options.atmosphere);
    gpu_sdl_scene_set_reflections_enabled(host->scene, options.reflections);
    gpu_sdl_scene_set_hdr_enabled(host->scene, false);

    WaterfrontSceneFrame frame;
    waterfront_scene_evaluate(options.time, (BoatWater) { 0 }, &frame);
    frame.camera = (View3D) { .position = { -85, 17.5f, 170 },
        .target = { -78, 5, 100 },
        .up = { 0, 1, 0 },
        .vertical_fov = 62 * BOAT_DEG2RAD,
        .near_plane = .25f,
        .far_plane = 1400 };

    BoatImage first = { 0 }, repeat = { 0 }, hdr_img = { 0 }, fb_img = { 0 };
    GpuSdlSceneStats stats = { 0 }, hdr_stats = { 0 }, fb_stats = { 0 };
    bool ok = review_sdl_host_capture_frame_image(host, &frame, NULL, true, &first, &stats)
        && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &repeat, NULL);
    if (ok) {
        size_t bytes = (size_t)first.width * (size_t)first.height * 4u;
        ok = first.width == options.size.width && first.height == options.size.height
            && memcmp(first.pixels, repeat.pixels, bytes) == 0 && stats.draw_calls > 0
            && stats.instances > 0 && stats.triangles > 0 && stats.water_draw_calls > 0;
        if (options.shadows && stats.shadow_draw_calls == 0) {
            ok = false;
        }
        if (options.reflections
            && (!stats.reflections_active || stats.reflection_draw_calls == 0)) {
            ok = false;
        }
    }
    if (ok && options.city && options.screenshot_path) {
        ok = boat_image_save_png_file(&first, options.screenshot_path);
    }

    // Exercise HDR and forced RGBA8 fallback using observable GpuSdlSceneStats + readback.
    if (ok) {
        bool hdr_ok = gpu_sdl_scene_set_hdr_enabled(host->scene, true);
        if (info.rgba16f_supported && !hdr_ok) {
            ok = false;
        }
        if (ok && hdr_ok) {
            ok = review_sdl_host_capture_frame_image(host, &frame, NULL, true, &hdr_img, &hdr_stats)
                && hdr_stats.hdr_active && hdr_stats.post_draw_calls > 0;
        }
        if (ok) {
            ok = gpu_sdl_scene_set_force_rgba8_fallback(host->scene, true)
                && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &fb_img, &fb_stats)
                && fb_stats.rgba8_hdr_fallback && !fb_stats.hdr_active;
            (void)gpu_sdl_scene_set_force_rgba8_fallback(host->scene, false);
        }
        (void)gpu_sdl_scene_set_hdr_enabled(host->scene, false);
    }

    printf("sdl_city_stats=%s draws=%u instances=%u tris=%u shadow_draws=%u water_draws=%u "
           "refl_draws=%u hdr=%d(post=%u) fallback=%d\n",
        ok ? "ok" : "failed", stats.draw_calls, stats.instances, stats.triangles,
        stats.shadow_draw_calls, stats.water_draw_calls, stats.reflection_draw_calls,
        hdr_stats.hdr_active ? 1 : 0, hdr_stats.post_draw_calls,
        fb_stats.rgba8_hdr_fallback ? 1 : 0);

    boat_image_free(&first);
    boat_image_free(&repeat);
    boat_image_free(&hdr_img);
    boat_image_free(&fb_img);
    return ok;
}

static int run(FixtureOptions options)
{
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig cfg = {
        .title = "Proteus GPU fixture",
        .width = options.size.width,
        .height = options.size.height,
        .hidden = !options.visible,
        .present_flip_x = options.city,
        .with_scene = true,
        .with_ui = true,
    };
    if (!review_sdl_host_init(&host, &cfg)) {
        fprintf(stderr, "GPU fixture init failed: %s\n", host.error);
        return 1;
    }
    GpuSdlDeviceInfo info = gpu_sdl_device_info(host.device);
    printf("sdl_gpu_driver=%s\n", info.driver[0] ? info.driver : "unavailable");
    printf("sdl_gpu_device=%s\n", info.device_name[0] ? info.device_name : "unavailable");
    printf("sdl_rgba16f=%d\n", info.rgba16f_supported ? 1 : 0);
    printf("sdl_scene_depth=%d\n", info.scene_depth_supported ? 1 : 0);
    printf("render_target=%dx%d\n", options.size.width, options.size.height);

    bool ok = review_sdl_host_resize(&host, options.size.width / 2, options.size.height / 2)
        && review_sdl_host_resize(&host, options.size.width, options.size.height);

    if (ok && (!options.city || options.check)) {
        ok = verify_fixture_2d(&host, options.size, options.city ? NULL : options.screenshot_path);
    }
    if (ok) {
        ok = verify_city_and_stats(&host, options);
    }
    if (ok && (options.check || !options.city)) {
        ok = verify_sky_and_seeks(&host, options.size);
    }

    if (ok && options.visible) {
        bool alive = true;
        for (int f = 0; f < options.frames && alive; ++f) {
            if (!gpu_sdl_device_begin_frame(host.device)
                || !gpu_sdl_device_present(host.device, options.city)
                || !gpu_sdl_device_end_frame(host.device)) {
                ok = false;
                break;
            }
            alive = review_sdl_host_poll(&host, NULL);
        }
    }

    review_sdl_host_destroy(&host);
    if (!ok) {
        return 1;
    }
    printf("gpu_fixture=ok\n");
    if (options.screenshot_path != NULL) {
        printf("screenshot=%s\n", options.screenshot_path);
    }
    return 0;
}

int main(int argc, char **argv)
{
    test_scenery_load();
    FixtureOptions options;
    if (!parse_options(argc, argv, &options)) {
        print_usage(argv[0]);
        return 2;
    }
    return run(options);
}
