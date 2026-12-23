#if !defined(__EMSCRIPTEN__)

#include "tools/review_sdl_host.h"

#include "core/boat_generated_world.h"
#include "platform/boat_file.h"
#include "render/boat_archipelago_view.h"
#include "render/waterfront_grade.h"
#include "render/waterfront_lighting.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(ReviewSdlHost *host, const char *msg)
{
    if (host) {
        snprintf(host->error, sizeof(host->error), "%s", msg ? msg : "unknown SDL error");
    }
}

static bool asset_path(char *out, size_t out_size, const char *relative)
{
    if (!out || out_size == 0 || !relative || !relative[0]) {
        return false;
    }
    int n = snprintf(out, out_size, "assets/%s", relative);
    if (n > 0 && (size_t)n < out_size && boat_file_exists(out)) {
        return true;
    }
#ifdef PROTEUS_REVIEW_SOURCE_DIR
    n = snprintf(out, out_size, "%s/assets/%s", PROTEUS_REVIEW_SOURCE_DIR, relative);
    if (n > 0 && (size_t)n < out_size && boat_file_exists(out)) {
        return true;
    }
#endif
    return false;
}

bool review_sdl_host_init(ReviewSdlHost *host, const ReviewSdlConfig *cfg)
{
    if (!host || !cfg) {
        return false;
    }
    memset(host, 0, sizeof(*host));

    int w = cfg->width > 0 ? cfg->width : GPU_SDL_DEFAULT_WIDTH;
    int h = cfg->height > 0 ? cfg->height : GPU_SDL_DEFAULT_HEIGHT;
    int win_w = cfg->window_width > 0 ? cfg->window_width : w;
    int win_h = cfg->window_height > 0 ? cfg->window_height : h;

    ProteusSdlWindowConfig wcfg = {
        .title = cfg->title ? cfg->title : "Proteus SDL review",
        .width = win_w,
        .height = win_h,
        .hidden = cfg->hidden,
        .resizable = cfg->resizable,
        .high_pixel_density = false,
    };
    if (!proteus_sdl_shell_open(&host->shell, &wcfg)) {
        set_error(host, proteus_sdl_shell_error(&host->shell));
        return false;
    }

    GpuSdlDeviceConfig dcfg = {
        .logical_width = w,
        .logical_height = h,
        .debug_mode = false,
        .present_flip_x = cfg->present_flip_x,
    };
    host->device = gpu_sdl_device_create(&host->shell, &dcfg, host->error, sizeof(host->error));
    if (!host->device) {
        review_sdl_host_destroy(host);
        return false;
    }

    if (cfg->with_scene) {
        host->scene = gpu_sdl_scene_create(host->device);
        if (!host->scene) {
            set_error(host, gpu_sdl_device_error(host->device));
            review_sdl_host_destroy(host);
            return false;
        }
        char roof_path[4096];
        if (asset_path(roof_path, sizeof(roof_path), "textures/roof.png")) {
            BoatImage roof_img = { 0 };
            if (boat_image_load_png_file(roof_path, &roof_img)) {
                (void)gpu_sdl_scene_set_roof_texture(host->scene, &roof_img);
                boat_image_free(&roof_img);
            }
        }
        gpu_sdl_scene_set_nordic_enabled(host->scene, cfg->nordic);
        if (cfg->aa) {
            (void)gpu_sdl_scene_set_aa_enabled(host->scene, true);
        } else if (cfg->hdr) {
            (void)gpu_sdl_scene_set_hdr_enabled(host->scene, true);
        }
    }

    if (cfg->with_rearview) {
        host->rearview = gpu_sdl_rearview_create(host->device);
        if (!host->rearview) {
            set_error(host, gpu_sdl_device_error(host->device));
            review_sdl_host_destroy(host);
            return false;
        }
    }

    if (cfg->with_ui) {
        host->ui = gpu_sdl_ui_create(host->device);
        if (!host->ui) {
            set_error(host, gpu_sdl_device_error(host->device));
            review_sdl_host_destroy(host);
            return false;
        }
    }

    frame_pacer_init_vsync(&host->pacer, proteus_sdl_shell_refresh_rate(&host->shell));
    host->initialized = true;
    return true;
}

void review_sdl_host_destroy(ReviewSdlHost *host)
{
    if (!host) {
        return;
    }
    boat_water_mesh_cache_destroy(&host->water_cache);
    waterfront_scenery_destroy(&host->scenery);
    if (host->ui) {
        gpu_sdl_ui_destroy(host->ui);
        host->ui = NULL;
    }
    gpu_sdl_rearview_destroy(host->rearview);
    host->rearview = NULL;
    gpu_sdl_scene_destroy(host->scene);
    host->scene = NULL;
    gpu_sdl_device_destroy(host->device);
    host->device = NULL;
    proteus_sdl_shell_close(&host->shell);
    host->bound_map = NULL;
    host->bound_generation = 0;
    host->initialized = false;
}

bool review_sdl_host_resize(ReviewSdlHost *host, int width, int height)
{
    if (!host || !host->device) {
        return false;
    }
    if (!gpu_sdl_device_resize_targets(host->device, width, height)) {
        set_error(host, gpu_sdl_device_error(host->device));
        return false;
    }
    return true;
}

bool review_sdl_host_bind_map(ReviewSdlHost *host, const BoatMapDescription *map)
{
    if (!host || !host->scene) {
        return false;
    }
    if (!map) {
        if (host->bound_map != NULL) {
            waterfront_scenery_bind(&host->scenery, NULL);
            gpu_sdl_scene_bind_scenery(host->scene, NULL);
            host->bound_map = NULL;
            host->bound_generation = 0;
        }
        return true;
    }
    uint64_t generation = boat_map_generation(map);
    if (host->bound_map == map && host->bound_generation == generation) {
        return true;
    }
    if (!waterfront_scenery_bind(&host->scenery, map)
        || !gpu_sdl_scene_bind_scenery(host->scene, &host->scenery)) {
        set_error(host, "failed to load or bind map scenery");
        return false;
    }
    host->bound_map = map;
    host->bound_generation = generation;
    return true;
}

const Mesh3D *review_sdl_host_water_mesh(
    ReviewSdlHost *host, const BoatWorld *world, BoatVec2 boat_position)
{
    if (!host || !world || !world->definition) {
        return NULL;
    }
    if (boat_water_displaced(world->water)) {
        BoatVec2 world_center = { -boat_position.x, boat_position.y };
        return (world->water.objects || world->water.traffic_objects)
            ? boat_water_patch_arcade(&host->water_cache, world->definition->map, world_center)
            : boat_water_patch(&host->water_cache, world->definition->map, world_center);
    }
    return NULL;
}

bool review_sdl_host_prepare_world_frame(ReviewSdlHost *host, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, float daylight, float hour, bool hour_set, WaterfrontSceneFrame *out_frame,
    const Mesh3D **out_water_mesh)
{
    if (!host || !host->scene || !view || !presentation || !world || !out_frame) {
        return false;
    }
    bool mapped = world->definition->mapped;
    const BoatMapDescription *map = mapped ? world->definition->map : NULL;
    if (!review_sdl_host_bind_map(host, map)) {
        return false;
    }

    boat_scene_frame(view, presentation, world, camera, out_frame);
    float clock_hour = 0.0f;
    double glitter_seconds = 0.0;
    bool cycle_hour = !hour_set && boat_view_lighting_clock(view, &clock_hour, &glitter_seconds);
    if (cycle_hour) {
        out_frame->glitter_time = glitter_seconds;
        out_frame->glitter_time_set = true;
    }
    float effective_hour = 0.0f;
    bool have_hour = false;
    if (hour_set && waterfront_lighting_hour(hour, &out_frame->lighting)) {
        effective_hour = hour;
        have_hour = true;
    } else if (cycle_hour && waterfront_lighting_hour(clock_hour, &out_frame->lighting)) {
        effective_hour = clock_hour;
        have_hour = true;
    } else {
        out_frame->lighting = waterfront_lighting(daylight);
    }

    const BoatGeneratedWorld *generated = boat_generated_world(map);
    if (generated) {
        boat_archipelago_lanterns_evaluate(generated, view->time, out_frame);
        boat_archipelago_windows_evaluate(generated, out_frame);
    }
    boat_scene_rivals(rivals, world, view->time, out_frame);
    if (ghost && ghost_opacity > 0.0f) {
        WaterfrontPlayerState pose = { 0 };
        boat_player_pose(ghost, ghost_flag, &pose);
        out_frame->ghost_opacity = ghost_opacity;
        out_frame->ghost_skin = pose.skin;
        out_frame->ghost_hull = pose.hull;
        out_frame->ghost_cabin = pose.cabin;
        out_frame->ghost_engine = pose.engine;
        out_frame->ghost_flag = pose.flag;
    }

    WaterfrontGrade grade;
    if (have_hour && waterfront_grade_hour(effective_hour, &grade)) {
        gpu_sdl_scene_set_grade(host->scene, grade);
    } else {
        gpu_sdl_scene_set_grade(host->scene, waterfront_grade(daylight));
    }
    gpu_sdl_scene_set_overcast(host->scene, boat_view_overcast(view, world));

    if (out_water_mesh) {
        *out_water_mesh = review_sdl_host_water_mesh(host, world, view->boat.position);
    }
    return true;
}

bool review_sdl_host_draw_world(ReviewSdlHost *host, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, float daylight, float hour, bool hour_set, GpuSdlSceneStats *out_stats)
{
    static WaterfrontSceneFrame frame;
    const Mesh3D *water_mesh = NULL;
    if (!review_sdl_host_prepare_world_frame(host, view, presentation, world, camera, rivals, ghost,
            ghost_flag, ghost_opacity, daylight, hour, hour_set, &frame, &water_mesh)) {
        return false;
    }
    if (!gpu_sdl_scene_render(host->scene, &frame, water_mesh, out_stats)) {
        set_error(host, gpu_sdl_device_error(host->device));
        return false;
    }
    return true;
}

bool review_sdl_host_capture_frame_image(ReviewSdlHost *host, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, bool flip_x, BoatImage *out_image, GpuSdlSceneStats *out_stats)
{
    if (!host || !host->device || !host->scene || !frame || !out_image) {
        return false;
    }
    if (!gpu_sdl_device_begin_frame(host->device)) {
        set_error(host, gpu_sdl_device_error(host->device));
        return false;
    }
    if (!gpu_sdl_scene_render(host->scene, frame, water_mesh, out_stats)) {
        set_error(host, gpu_sdl_device_error(host->device));
        (void)gpu_sdl_device_end_frame(host->device);
        return false;
    }
    if (!gpu_sdl_device_end_frame_readback(host->device, out_image)) {
        set_error(host, gpu_sdl_device_error(host->device));
        return false;
    }
    if (flip_x && !boat_image_flip_horizontal(out_image)) {
        boat_image_free(out_image);
        return false;
    }
    return true;
}

bool review_sdl_host_capture_world_image(ReviewSdlHost *host, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, float daylight, float hour, bool hour_set, bool flip_x,
    BoatImage *out_image, GpuSdlSceneStats *out_stats)
{
    static WaterfrontSceneFrame frame;
    const Mesh3D *water_mesh = NULL;
    if (!review_sdl_host_prepare_world_frame(host, view, presentation, world, camera, rivals, ghost,
            ghost_flag, ghost_opacity, daylight, hour, hour_set, &frame, &water_mesh)) {
        return false;
    }
    return review_sdl_host_capture_frame_image(
        host, &frame, water_mesh, flip_x, out_image, out_stats);
}

BoatUiCanvas *review_sdl_host_begin_canvas(ReviewSdlHost *host, BoatColor clear)
{
    if (!host || !host->ui)
        return NULL;
    int width, height;
    gpu_sdl_device_logical_size(host->device, &width, &height);
    BoatUiCanvas *canvas = gpu_sdl_device_begin_frame(host->device)
        ? gpu_sdl_ui_begin_composite(host->ui, width, height, true, clear, GPU_SDL_UI_BLEND_ALPHA)
        : NULL;
    if (!canvas)
        set_error(host, gpu_sdl_device_error(host->device));
    return canvas;
}

bool review_sdl_host_end_canvas(ReviewSdlHost *host)
{
    bool ok = gpu_sdl_ui_end_composite(host->ui);
    frame_pacer_wait(&host->pacer, review_sdl_host_now_seconds());
    int width, height;
    BoatUiCanvas *window
        = gpu_sdl_ui_begin_swapchain(host->ui, true, (BoatColor) { 0, 0, 0, 255 }, &width, &height);
    if (window) { // NULL while minimized.
        BoatUiTexture image = gpu_sdl_ui_composite_texture(host->ui);
        int scale = width / image.width < height / image.height ? width / image.width
                                                                : height / image.height;
        if (scale < 1)
            scale = 1;
        BoatRect all = { 0, 0, (float)image.width, (float)image.height };
        BoatRect shown = { (float)((width - image.width * scale) / 2),
            (float)((height - image.height * scale) / 2), (float)(image.width * scale),
            (float)(image.height * scale) };
        boat_ui_canvas_draw_texture(
            window, image, all, shown, (BoatColor) { 255, 255, 255, 255 }, false);
        ok = gpu_sdl_ui_end_swapchain(host->ui) && ok;
    }
    ok = gpu_sdl_device_end_frame(host->device) && ok;
    if (!ok)
        set_error(host, gpu_sdl_device_error(host->device));
    return ok;
}

bool review_sdl_host_save_canvas(ReviewSdlHost *host, const char *path)
{
    BoatImage image = { 0 };
    bool ok
        = gpu_sdl_ui_readback_composite(host->ui, &image) && boat_image_save_png_file(&image, path);
    boat_image_free(&image);
    return ok;
}

bool review_sdl_host_poll(ReviewSdlHost *host, ProteusSdlFrameEvents *out_events)
{
    if (!host) {
        return false;
    }
    ProteusSdlFrameEvents local = { 0 };
    return proteus_sdl_shell_poll_events(&host->shell, NULL, out_events ? out_events : &local);
}

double review_sdl_host_now_seconds(void) { return (double)proteus_sdl_clock_now_ns() * 1e-9; }

#endif // !defined(__EMSCRIPTEN__)
