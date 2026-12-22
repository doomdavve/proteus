#include "wake_velocity/wake_velocity_sdl.h"

#include "core/boat_generated_world.h"
#include "core/boat_model.h"
#include "platform/boat_assets.h"
#include "platform/boat_image.h"
#include "platform/sdl_shell.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_cargo_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_rearview.h"
#include "render/gpu_sdl_scene.h"
#include "render/gpu_sdl_ui.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_grade.h"
#include "render/waterfront_lighting.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct WakeSdlRenderer {
    ProteusSdlShell shell;
    GpuSdlDevice *device;
    GpuSdlScene *scene;
    GpuSdlRearview *rearview;
    GpuSdlUi *ui;
    BoatUiFont ui_font;
    BoatUiFont compact_font;
    BoatUiFonts fonts;
    GpuSdlTexture *minimap_textures[BOAT_MINIMAP_MODES];
    WaterfrontScenery scenery;
    const BoatMapDescription *bound_map;
    uint64_t bound_generation;
    BoatWaterMeshCache water_cache;
    BoatVec3 *props_vertices;
    Triangle3D *props_triangles;
    size_t props_vertex_cap;
    size_t props_triangle_cap;
    int logical_width;
    int logical_height;
    BoatResolution resolution;
    BoatScreenMetrics layout;
    bool gpu_aa;
    bool hdr_requested;
    bool nordic;
    float daylight;
    float hour;
    bool hour_set;
    char label[64];
    GpuSdlSceneStats stats;
    bool frame_open;
};

static void set_error(char *buf, size_t size, const char *msg)
{
    if (buf && size > 0) {
        snprintf(buf, size, "%s", msg ? msg : "unknown SDL error");
    }
}

static bool load_sdl_fonts(GpuSdlUi *ui, BoatUiFont *ui_font, BoatUiFont *compact_font,
    BoatUiFonts *out_fonts, char *error_buf, size_t error_size)
{
    char fnt_path[4096];
    *ui_font = (BoatUiFont) { 0 };
    *compact_font = (BoatUiFont) { 0 };
    *out_fonts = (BoatUiFonts) { 0 };
    if (!boat_asset_path(fnt_path, sizeof(fnt_path), "fonts/m5x7.fnt")
        || !gpu_sdl_ui_load_bmfont(ui, fnt_path, ui_font)) {
        set_error(error_buf, error_size, "failed to load fonts/m5x7.fnt for SDL UI");
        return false;
    }
    if (!boat_asset_path(fnt_path, sizeof(fnt_path), "fonts/m3x6.fnt")
        || !gpu_sdl_ui_load_bmfont(ui, fnt_path, compact_font)) {
        gpu_sdl_ui_destroy_font(ui, ui_font);
        set_error(error_buf, error_size, "failed to load fonts/m3x6.fnt for SDL UI");
        return false;
    }
    out_fonts->ui = *ui_font;
    out_fonts->compact = *compact_font;
    const BoatUiFont *fb = gpu_sdl_ui_default_fallback_font(ui);
    if (fb) {
        out_fonts->fallback = *fb;
    }
    gpu_sdl_ui_set_fonts(ui, out_fonts);
    return true;
}

static void update_label(WakeSdlRenderer *r)
{
    GpuSdlDeviceInfo info = gpu_sdl_device_info(r->device);
    const char *drv = info.driver[0] ? info.driver : "gpu";
    if (gpu_sdl_scene_aa_active(r->scene)) {
        snprintf(r->label, sizeof(r->label), "SDL %s 4x SSAA", drv);
    } else if (r->resolution == BOAT_RESOLUTION_2X) {
        snprintf(r->label, sizeof(r->label), "SDL %s 2x%s", drv,
            gpu_sdl_scene_hdr_active(r->scene) ? " HDR" : "");
    } else if (r->resolution == BOAT_RESOLUTION_HIGH) {
        snprintf(r->label, sizeof(r->label), "SDL %s high%s", drv,
            gpu_sdl_scene_hdr_active(r->scene) ? " HDR" : "");
    } else {
        snprintf(r->label, sizeof(r->label), "SDL %s%s", drv,
            gpu_sdl_scene_hdr_active(r->scene) ? " HDR" : "");
    }
}

static size_t mesh_vertex_count(const Mesh3D *m)
{
    if (!m || !m->triangles || m->triangle_count == 0) {
        return 0;
    }
    unsigned int max_idx = 0;
    for (size_t i = 0; i < m->triangle_count; ++i) {
        for (int k = 0; k < 3; ++k) {
            if (m->triangles[i].vertices[k] > max_idx) {
                max_idx = m->triangles[i].vertices[k];
            }
        }
    }
    return (size_t)max_idx + 1u;
}

// Joins the view's solids and decal into one mesh, lit for the frame like the OpenGL renderer.
static bool combine_props_mesh(WakeSdlRenderer *r, const BoatViewProps *props,
    const WaterfrontLighting *lighting, Mesh3D *out_mesh)
{
    *out_mesh = (Mesh3D) { 0 };
    if (!props) {
        return false;
    }
    const Mesh3D *parts[] = { props->solids, props->decal };
    size_t vertices = 0;
    size_t triangles = 0;
    for (int part = 0; part < 2; ++part) {
        vertices += mesh_vertex_count(parts[part]);
        triangles += parts[part] ? parts[part]->triangle_count : 0;
    }
    if (triangles == 0) {
        return false;
    }
    if (vertices > r->props_vertex_cap) {
        BoatVec3 *grown = realloc(r->props_vertices, vertices * sizeof(*grown));
        if (!grown) {
            return false;
        }
        r->props_vertices = grown;
        r->props_vertex_cap = vertices;
    }
    if (triangles > r->props_triangle_cap) {
        Triangle3D *grown = realloc(r->props_triangles, triangles * sizeof(*grown));
        if (!grown) {
            return false;
        }
        r->props_triangles = grown;
        r->props_triangle_cap = triangles;
    }
    WaterfrontLighting work = boat_cargo_view_work_lighting(*lighting);
    size_t base = 0;
    size_t count = 0;
    for (int part = 0; part < 2; ++part) {
        size_t part_vertices = mesh_vertex_count(parts[part]);
        if (part_vertices == 0) {
            continue;
        }
        memcpy(r->props_vertices + base, parts[part]->vertices, part_vertices * sizeof(BoatVec3));
        for (size_t i = 0; i < parts[part]->triangle_count; ++i) {
            Triangle3D triangle = parts[part]->triangles[i];
            for (int k = 0; k < 3; ++k) {
                triangle.vertices[k] += (unsigned int)base;
            }
            triangle.color = boat_cargo_view_lit(&work, r->props_vertices[triangle.vertices[0]],
                r->props_vertices[triangle.vertices[1]], r->props_vertices[triangle.vertices[2]],
                triangle.color);
            r->props_triangles[count++] = triangle;
        }
        base += part_vertices;
    }
    out_mesh->vertices = r->props_vertices;
    out_mesh->triangles = r->props_triangles;
    out_mesh->triangle_count = count;
    return true;
}

WakeSdlRenderer *wake_sdl_renderer_create(
    const WakeSdlConfig *config, char *error_buf, size_t error_size)
{
    if (!config) {
        set_error(error_buf, error_size, "NULL WakeSdlConfig");
        return NULL;
    }
    WakeSdlRenderer *r = calloc(1, sizeof(*r));
    if (!r) {
        set_error(error_buf, error_size, "out of memory allocating WakeSdlRenderer");
        return NULL;
    }
    r->logical_width = config->logical_width > 0 ? config->logical_width : GPU_SDL_DEFAULT_WIDTH;
    r->logical_height
        = config->logical_height > 0 ? config->logical_height : GPU_SDL_DEFAULT_HEIGHT;
    r->resolution = config->resolution;
    r->gpu_aa = config->gpu_aa;
    r->hdr_requested = config->hdr;
    r->nordic = config->nordic;
    r->daylight = config->daylight;
    r->hour = config->hour;
    r->hour_set = config->hour_set;

    int win_scale = boat_resolution_window_scale(r->resolution);
    int win_w = config->window_width > 0 ? config->window_width : r->logical_width * win_scale;
    int win_h = config->window_height > 0 ? config->window_height : r->logical_height * win_scale;

    ProteusSdlWindowConfig wcfg = {
        .title = config->title ? config->title : "Wake Velocity",
        .width = win_w,
        .height = win_h,
        .hidden = config->hidden,
        .resizable = config->resizable,
        .high_pixel_density = false,
    };
    if (!proteus_sdl_shell_open(&r->shell, &wcfg)) {
        set_error(error_buf, error_size, proteus_sdl_shell_error(&r->shell));
        wake_sdl_renderer_destroy(r);
        return NULL;
    }

    const ProteusSdlWindowState *st = proteus_sdl_shell_state(&r->shell);
    int screen_w = (st && st->pixel_width > 0) ? st->pixel_width : win_w;
    int screen_h = (st && st->pixel_height > 0) ? st->pixel_height : win_h;
    r->layout = boat_screen_metrics(
        r->resolution, r->logical_width, r->logical_height, screen_w, screen_h);

    GpuSdlDeviceConfig dcfg = {
        .logical_width = r->layout.scene_width,
        .logical_height = r->layout.scene_height,
        .debug_mode = false,
        .present_flip_x = true,
    };
    r->device = gpu_sdl_device_create(&r->shell, &dcfg, error_buf, error_size);
    if (!r->device) {
        wake_sdl_renderer_destroy(r);
        return NULL;
    }

    r->scene = gpu_sdl_scene_create(r->device);
    if (!r->scene) {
        set_error(error_buf, error_size, gpu_sdl_device_error(r->device));
        wake_sdl_renderer_destroy(r);
        return NULL;
    }

    // Load optional repeating roof texture (gracefully falls back to built-in white if absent).
    char roof_path[4096];
    if (boat_asset_path(roof_path, sizeof(roof_path), "textures/roof.png")) {
        BoatImage roof_img = { 0 };
        if (boat_image_load_png_file(roof_path, &roof_img)) {
            (void)gpu_sdl_scene_set_roof_texture(r->scene, &roof_img);
            boat_image_free(&roof_img);
        }
    }

    gpu_sdl_scene_set_nordic_enabled(r->scene, r->nordic);
    if (r->nordic) {
        gpu_sdl_scene_set_nordic_options(r->scene, config->nordic_options);
    }
    if (r->gpu_aa) {
        (void)gpu_sdl_scene_set_aa_enabled(r->scene, true);
    } else if (r->hdr_requested) {
        if (!gpu_sdl_scene_set_hdr_enabled(r->scene, true)) {
            fprintf(stderr, "SDL HDR is unavailable here; presenting the 8-bit scene.\n");
        }
    }

    r->rearview = gpu_sdl_rearview_create(r->device);
    if (!r->rearview) {
        set_error(error_buf, error_size, gpu_sdl_device_error(r->device));
        wake_sdl_renderer_destroy(r);
        return NULL;
    }

    r->ui = gpu_sdl_ui_create(r->device);
    if (!r->ui) {
        set_error(error_buf, error_size, gpu_sdl_device_error(r->device));
        wake_sdl_renderer_destroy(r);
        return NULL;
    }

    if (!load_sdl_fonts(r->ui, &r->ui_font, &r->compact_font, &r->fonts, error_buf, error_size)) {
        wake_sdl_renderer_destroy(r);
        return NULL;
    }

    update_label(r);
    return r;
}

void wake_sdl_renderer_destroy(WakeSdlRenderer *r)
{
    if (!r) {
        return;
    }
    free(r->props_vertices);
    free(r->props_triangles);
    boat_water_mesh_cache_destroy(&r->water_cache);
    waterfront_scenery_destroy(&r->scenery);
    if (r->device) {
        for (int m = 0; m < BOAT_MINIMAP_MODES; ++m) {
            gpu_sdl_texture_destroy(r->device, r->minimap_textures[m]);
            r->minimap_textures[m] = NULL;
        }
    }
    if (r->ui) {
        gpu_sdl_ui_destroy_font(r->ui, &r->ui_font);
        gpu_sdl_ui_destroy_font(r->ui, &r->compact_font);
        gpu_sdl_ui_destroy(r->ui);
    }
    gpu_sdl_rearview_destroy(r->rearview);
    gpu_sdl_scene_destroy(r->scene);
    gpu_sdl_device_destroy(r->device);
    proteus_sdl_shell_close(&r->shell);
    free(r);
}

ProteusSdlShell *wake_sdl_renderer_shell(WakeSdlRenderer *r) { return &r->shell; }

const BoatUiFonts *wake_sdl_renderer_fonts(const WakeSdlRenderer *r) { return &r->fonts; }

void wake_sdl_renderer_device(const WakeSdlRenderer *r, char *out, size_t size)
{
    GpuSdlDeviceInfo info = gpu_sdl_device_info(r->device);
    snprintf(out, size, "SDL_GPU %s%s%s", info.driver, info.device_name[0] ? " / " : "",
        info.device_name);
}

void wake_sdl_renderer_counts(const WakeSdlRenderer *r, unsigned *draw_calls, size_t *triangles)
{
    *draw_calls = r->stats.draw_calls;
    *triangles = r->stats.triangles;
}

void wake_sdl_renderer_reflection_size(const WakeSdlRenderer *r, int *width, int *height)
{
    gpu_sdl_scene_reflection_size(r->scene, width, height);
}

bool wake_sdl_renderer_resize(WakeSdlRenderer *r, const BoatScreenMetrics *layout)
{
    if (!gpu_sdl_device_resize_targets(r->device, layout->scene_width, layout->scene_height)
        || !gpu_sdl_scene_set_reflection_size(
            r->scene, layout->reflection_width, layout->reflection_height)) {
        r->layout.destination = layout->destination;
        return false;
    }
    r->layout = *layout;
    return true;
}

bool wake_sdl_renderer_set_vsync(WakeSdlRenderer *r, bool vsync)
{
    return gpu_sdl_device_set_vsync(r->device, vsync);
}

void wake_sdl_renderer_set_far_detail(WakeSdlRenderer *r, bool enabled)
{
    gpu_sdl_scene_set_detail_enabled(r->scene, enabled);
}

void wake_sdl_renderer_set_water_layer(WakeSdlRenderer *r, int layer)
{
    gpu_sdl_scene_set_far_water_enabled(r->scene, layer < 1);
    gpu_sdl_scene_set_water_atlas_enabled(r->scene, layer < 2);
    gpu_sdl_scene_set_scene_depth_enabled(r->scene, layer < 2);
    gpu_sdl_scene_set_water_history_enabled(r->scene, layer < 3);
    gpu_sdl_scene_set_wake_stamp_enabled(r->scene, layer < 4);
}

void wake_sdl_renderer_set_ambient_occlusion(WakeSdlRenderer *r, bool enabled)
{
    gpu_sdl_scene_set_ambient_occlusion_enabled(r->scene, enabled);
}

const char *wake_sdl_renderer_label(const WakeSdlRenderer *r)
{
    return (r && r->label[0]) ? r->label : "SDL GPU";
}

bool wake_sdl_renderer_hdr_active(const WakeSdlRenderer *r)
{
    return r && r->scene && gpu_sdl_scene_hdr_active(r->scene);
}

bool wake_sdl_renderer_init_minimap(WakeSdlRenderer *r, const BoatMinimap *minimap)
{
    if (!r || !r->device || !minimap) {
        return false;
    }
    for (int mode = BOAT_MINIMAP_CORNER; mode < BOAT_MINIMAP_MODES; ++mode) {
        gpu_sdl_texture_destroy(r->device, r->minimap_textures[mode]);
        r->minimap_textures[mode] = NULL;
        const BoatImage *img = &minimap->layers[mode].frame;
        if (!img->pixels || img->width <= 0 || img->height <= 0) {
            continue;
        }
        r->minimap_textures[mode] = gpu_sdl_texture_upload_image(r->device, img, false);
        if (!r->minimap_textures[mode]) {
            return false;
        }
    }
    return true;
}

BoatUiTexture wake_sdl_renderer_update_minimap(
    WakeSdlRenderer *r, BoatMinimapMode mode, const BoatImage *chart)
{
    if (!r || !r->device || !chart || mode < BOAT_MINIMAP_CORNER || mode >= BOAT_MINIMAP_MODES) {
        return (BoatUiTexture) { 0 };
    }
    GpuSdlTexture *tex = r->minimap_textures[mode];
    if (!tex) {
        return (BoatUiTexture) { 0 };
    }
    if (!gpu_sdl_texture_update_image(r->device, tex, chart)) {
        return (BoatUiTexture) { 0 };
    }
    return gpu_sdl_ui_wrap_texture(tex);
}

BoatUiTexture wake_sdl_renderer_rearview_texture(const WakeSdlRenderer *r)
{
    return (r && r->rearview) ? gpu_sdl_ui_rearview_texture(r->rearview) : (BoatUiTexture) { 0 };
}

bool wake_sdl_renderer_begin_frame(WakeSdlRenderer *r)
{
    r->frame_open = gpu_sdl_device_begin_frame(r->device);
    if (!r->frame_open) {
        fprintf(stderr, "SDL GPU frame failed: %s\n", gpu_sdl_device_error(r->device));
    }
    return r->frame_open;
}

bool wake_sdl_renderer_draw_scene(WakeSdlRenderer *r, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, bool update_rearview)
{
    if (!r || !r->scene || !view || !presentation || !world) {
        return false;
    }
    if (world->water.object_sample) {
        fprintf(stderr, "SDL GPU renderer: the water surface has no matching shader recipe.\n");
        return false;
    }
    bool mapped = world->definition->mapped;
    const BoatMapDescription *map = world->definition->map;
    uint64_t generation = boat_map_generation(map);
    if (mapped && (r->bound_map != map || r->bound_generation != generation)) {
        if (!waterfront_scenery_bind(&r->scenery, map)
            || !gpu_sdl_scene_bind_scenery(r->scene, &r->scenery)) {
            fprintf(stderr, "SDL GPU renderer: could not load or upload map scenery.\n");
            return false;
        }
        r->bound_map = map;
        r->bound_generation = generation;
    } else if (!mapped && r->bound_map != NULL) {
        waterfront_scenery_bind(&r->scenery, NULL);
        gpu_sdl_scene_bind_scenery(r->scene, NULL);
        r->bound_map = NULL;
        r->bound_generation = 0;
    }

    static WaterfrontSceneFrame frame; // Large; rendering is single-threaded.
    boat_scene_frame(view, presentation, world, camera, &frame);
    float clock_hour = 0.0f;
    double glitter_seconds = 0.0;
    bool cycle_hour = !r->hour_set && boat_view_lighting_clock(view, &clock_hour, &glitter_seconds);
    if (cycle_hour) {
        frame.glitter_time = glitter_seconds;
        frame.glitter_time_set = true;
    }
    float hour = 0.0f;
    bool have_hour = false;
    if (r->hour_set && waterfront_lighting_hour(r->hour, &frame.lighting)) {
        hour = r->hour;
        have_hour = true;
    } else if (cycle_hour && waterfront_lighting_hour(clock_hour, &frame.lighting)) {
        hour = clock_hour;
        have_hour = true;
    } else {
        frame.lighting = waterfront_lighting(r->daylight);
    }

    const BoatGeneratedWorld *generated = boat_generated_world(map);
    if (generated) {
        boat_archipelago_lanterns_evaluate(generated, view->time, &frame);
        boat_archipelago_windows_evaluate(generated, &frame);
    }
    boat_scene_rivals(rivals, world, view->time, &frame);
    if (ghost && ghost_opacity > 0.0f) {
        WaterfrontPlayerState pose = { 0 };
        boat_player_pose(ghost, ghost_flag, &pose);
        frame.ghost_opacity = ghost_opacity;
        frame.ghost_skin = pose.skin;
        frame.ghost_hull = pose.hull;
        frame.ghost_cabin = pose.cabin;
        frame.ghost_engine = pose.engine;
        frame.ghost_flag = pose.flag;
    }

    // Apply grade and overcast matching boat_gpu.c.
    WaterfrontGrade grade;
    if (have_hour && waterfront_grade_hour(hour, &grade)) {
        gpu_sdl_scene_set_grade(r->scene, grade);
    } else {
        gpu_sdl_scene_set_grade(r->scene, waterfront_grade(r->daylight));
    }
    gpu_sdl_scene_set_overcast(r->scene, boat_view_overcast(view, world));

    Mesh3D props_mesh = { 0 };
    bool has_props = combine_props_mesh(r, view->props, &frame.lighting, &props_mesh);
    gpu_sdl_scene_set_props_mesh(r->scene, has_props ? &props_mesh : NULL);

    // The near wave patch, displaced on top of the flat map or basin water.
    const Mesh3D *water_mesh = NULL;
    if (boat_water_displaced(world->water)) {
        BoatVec2 world_center = { -view->boat.position.x, view->boat.position.y };
        water_mesh = (world->water.objects || world->water.traffic_objects)
            ? boat_water_patch_arcade(&r->water_cache, map, world_center)
            : boat_water_patch(&r->water_cache, map, world_center);
    }
    gpu_sdl_scene_set_water_revision(r->scene, r->water_cache.patch_revision);

    if (!gpu_sdl_scene_render(r->scene, &frame, water_mesh, &r->stats)) {
        fprintf(stderr, "SDL GPU scene render failed: %s\n", gpu_sdl_device_error(r->device));
        return false;
    }

    if (update_rearview && r->rearview) {
        if (!gpu_sdl_rearview_update(r->rearview, r->scene, view, presentation, world, rivals,
                water_mesh, r->daylight, r->hour, r->hour_set, NULL)) {
            fprintf(
                stderr, "SDL GPU rearview render failed: %s\n", gpu_sdl_device_error(r->device));
            return false;
        }
    }

    return true;
}

static const BoatColor opaque_white = { 255, 255, 255, 255 };

BoatUiCanvas *wake_sdl_renderer_begin_hud(WakeSdlRenderer *r)
{
    BoatUiCanvas *canvas
        = gpu_sdl_ui_begin_overlay(r->ui, r->layout.overlay_width, r->layout.overlay_height);
    if (canvas && r->resolution == BOAT_RESOLUTION_LOW) {
        // The scene is rendered mirrored, like every GPU scene.
        BoatUiTexture scene = gpu_sdl_ui_scene_texture(r->ui);
        boat_ui_canvas_draw_texture(canvas, scene,
            (BoatRect) { 0, 0, -(float)scene.width, (float)scene.height },
            (BoatRect) { 0, 0, (float)canvas->width, (float)canvas->height }, opaque_white, false);
    }
    return canvas;
}

bool wake_sdl_renderer_end_hud(WakeSdlRenderer *r) { return gpu_sdl_ui_end_overlay(r->ui); }

BoatUiTexture wake_sdl_renderer_frame_texture(const WakeSdlRenderer *r)
{
    return r->resolution == BOAT_RESOLUTION_LOW ? gpu_sdl_ui_overlay_texture(r->ui)
                                                : (BoatUiTexture) { 0 };
}

BoatUiCanvas *wake_sdl_renderer_begin_screen(WakeSdlRenderer *r, bool capture, BoatColor clear)
{
    const ProteusSdlWindowState *window = proteus_sdl_shell_state(&r->shell);
    if (window->minimized && !capture) {
        return NULL;
    }
    int width = window->pixel_width, height = window->pixel_height;
    bool layered = r->resolution != BOAT_RESOLUTION_LOW;
    if (layered
        && !(capture
                ? gpu_sdl_ui_compose_scene_and_overlay(r->ui, width, height, r->layout.destination,
                      true, r->layout.scene_filtered, true, clear)
                : gpu_sdl_ui_present_scene_and_overlay(r->ui, &r->layout, true, true, clear))) {
        return NULL;
    }
    BoatUiCanvas *canvas = capture
        ? gpu_sdl_ui_begin_composite(r->ui, width, height, !layered, clear, GPU_SDL_UI_BLEND_ALPHA)
        : gpu_sdl_ui_begin_swapchain(r->ui, !layered, clear, NULL, NULL);
    if (canvas && !layered) {
        BoatUiTexture frame = gpu_sdl_ui_overlay_texture(r->ui);
        boat_ui_canvas_draw_texture(canvas, frame,
            (BoatRect) { 0, 0, (float)frame.width, (float)frame.height }, r->layout.destination,
            opaque_white, false);
    }
    return canvas;
}

bool wake_sdl_renderer_end_screen(WakeSdlRenderer *r) { return gpu_sdl_ui_end_swapchain(r->ui); }

bool wake_sdl_renderer_end_frame(WakeSdlRenderer *r)
{
    if (!r->frame_open) {
        return true;
    }
    r->frame_open = false;
    if (!gpu_sdl_device_end_frame(r->device)) {
        fprintf(stderr, "SDL GPU present failed: %s\n", gpu_sdl_device_error(r->device));
        return false;
    }
    if (!proteus_sdl_shell_state(&r->shell)->minimized) {
        gpu_sdl_device_wait_swapchain(r->device);
    }
    return true;
}

bool wake_sdl_renderer_end_capture(WakeSdlRenderer *r, const char *png_path)
{
    BoatImage img = { 0 };
    r->frame_open = false;
    if (!gpu_sdl_ui_end_frame_readback_composite(r->ui, &img)) {
        fprintf(stderr, "SDL GPU readback failed: %s\n", gpu_sdl_device_error(r->device));
        return false;
    }
    bool ok = boat_image_save_png_file(&img, png_path);
    boat_image_free(&img);
    return ok;
}

bool wake_sdl_renderer_compose_screenshot(WakeSdlRenderer *r, BoatColor clear)
{
    int width = r->layout.scene_width, height = r->layout.scene_height;
    return gpu_sdl_ui_compose_scene_and_overlay(r->ui, width, height,
        (BoatRect) { 0, 0, (float)width, (float)height }, true, false, false, clear);
}

bool wake_sdl_title_screenshot(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap)
{
    if (!settings || !path) {
        return false;
    }
    int frame_w = 0, frame_h = 0, overlay_w = 0, overlay_h = 0;
    boat_title_frame_dimensions(settings, &frame_w, &frame_h, &overlay_w, &overlay_h);

    ProteusSdlShell shell = { 0 };
    ProteusSdlWindowConfig wcfg = {
        .title = "Wake Velocity",
        .width = frame_w,
        .height = frame_h,
        .hidden = true,
        .resizable = false,
        .high_pixel_density = false,
    };
    if (!proteus_sdl_shell_open(&shell, &wcfg)) {
        fprintf(stderr, "SDL title window open failed: %s\n", proteus_sdl_shell_error(&shell));
        return false;
    }

    char err[256] = "";
    GpuSdlDeviceConfig dcfg = {
        .logical_width = frame_w,
        .logical_height = frame_h,
        .debug_mode = false,
        .present_flip_x = false,
    };
    GpuSdlDevice *device = gpu_sdl_device_create(&shell, &dcfg, err, sizeof(err));
    GpuSdlUi *ui = device ? gpu_sdl_ui_create(device) : NULL;
    BoatUiFont ui_font = { 0 }, compact_font = { 0 };
    BoatUiFonts fonts = { 0 };
    GpuSdlTexture *backdrop_tex = NULL;
    GpuSdlTexture *backdrop_high_tex = NULL;
    GpuSdlTexture *wordmark_tex = NULL;
    bool ok = false;

    if (!device || !ui) {
        fprintf(stderr, "SDL title GPU init failed: %s\n", err[0] ? err : "unknown error");
        goto cleanup;
    }
    if (!load_sdl_fonts(ui, &ui_font, &compact_font, &fonts, err, sizeof(err))) {
        fprintf(stderr, "SDL title font load failed: %s\n", err);
        goto cleanup;
    }

    BoatImage backdrop_img = { 0 };
    if (!boat_title_load_backdrop_image(&backdrop_img, false)) {
        fprintf(stderr, "Cannot load title/river-backdrop.png.\n");
        goto cleanup;
    }
    backdrop_tex = gpu_sdl_texture_upload_image(device, &backdrop_img, false);
    boat_image_free(&backdrop_img);

    BoatImage high_img = { 0 };
    if (boat_title_load_backdrop_image(&high_img, true)) {
        backdrop_high_tex = gpu_sdl_texture_upload_image(device, &high_img, false);
        boat_image_free(&high_img);
    }

    BoatImage wordmark_img = { 0 };
    if (!boat_title_load_wordmark_image(&wordmark_img)) {
        fprintf(stderr, "Cannot load title/wake-velocity.png.\n");
        goto cleanup;
    }
    wordmark_tex = gpu_sdl_texture_upload_image(device, &wordmark_img, false);
    boat_image_free(&wordmark_img);

    if (!backdrop_tex || !wordmark_tex) {
        fprintf(stderr, "Failed to upload title textures to SDL_GPU.\n");
        goto cleanup;
    }

    BoatTitleCanvasAssets assets = {
        .backdrop = gpu_sdl_ui_wrap_texture(backdrop_tex),
        .backdrop_high
        = backdrop_high_tex ? gpu_sdl_ui_wrap_texture(backdrop_high_tex) : (BoatUiTexture) { 0 },
        .wordmark = gpu_sdl_ui_wrap_texture(wordmark_tex),
    };

    BoatUiThemePalette palette = boat_ui_theme_palette();
    if (!gpu_sdl_device_begin_frame(device)) {
        fprintf(stderr, "SDL title begin_frame failed: %s\n", gpu_sdl_device_error(device));
        goto cleanup;
    }

    if (overlay_w > 0 && overlay_h > 0) {
        // High/2x desktop title: render UI into 640x400 premultiplied overlay, then composite
        // full-size backdrop + overlay into 1280x800 composite target.
        BoatUiCanvas *ov = gpu_sdl_ui_begin_overlay(ui, overlay_w, overlay_h);
        if (!ov) {
            goto fail_frame;
        }
        boat_title_draw_capture_canvas(ov, settings, time, cap, &assets, false);
        if (!gpu_sdl_ui_end_overlay(ui)) {
            goto fail_frame;
        }

        BoatUiTexture bg
            = boat_ui_texture_valid(assets.backdrop_high) ? assets.backdrop_high : assets.backdrop;
        bool exact = bg.width == frame_w && bg.height == frame_h;
        BoatUiCanvas *comp = gpu_sdl_ui_begin_composite(
            ui, frame_w, frame_h, true, palette.shadow, GPU_SDL_UI_BLEND_OPAQUE);
        if (!comp) {
            goto fail_frame;
        }
        boat_ui_canvas_draw_texture(comp, bg,
            (BoatRect) { 0, 0, (float)bg.width, (float)bg.height },
            (BoatRect) { 0, 0, (float)frame_w, (float)frame_h }, (BoatColor) { 255, 255, 255, 255 },
            !exact);
        if (!gpu_sdl_ui_end_composite(ui)) {
            goto fail_frame;
        }

        BoatUiCanvas *comp_ov = gpu_sdl_ui_begin_composite(
            ui, frame_w, frame_h, false, palette.shadow, GPU_SDL_UI_BLEND_PREMUL_COMPOSITE);
        if (!comp_ov) {
            goto fail_frame;
        }
        BoatUiTexture ov_tex = gpu_sdl_ui_overlay_texture(ui);
        boat_ui_canvas_draw_texture(comp_ov, ov_tex,
            (BoatRect) { 0, 0, (float)ov_tex.width, (float)ov_tex.height },
            (BoatRect) { 0, 0, (float)frame_w, (float)frame_h }, (BoatColor) { 255, 255, 255, 255 },
            false);
        if (!gpu_sdl_ui_end_composite(ui)) {
            goto fail_frame;
        }
    } else {
        // Low-res (320x200) or touch (240x400): single pass onto composite target.
        BoatUiCanvas *comp = gpu_sdl_ui_begin_composite(
            ui, frame_w, frame_h, true, palette.shadow, GPU_SDL_UI_BLEND_ALPHA);
        if (!comp) {
            goto fail_frame;
        }
        boat_title_draw_capture_canvas(comp, settings, time, cap, &assets, true);
        if (!gpu_sdl_ui_end_composite(ui)) {
            goto fail_frame;
        }
    }

    BoatImage out = { 0 };
    if (!gpu_sdl_ui_end_frame_readback_composite(ui, &out)) {
        fprintf(stderr, "SDL title readback failed: %s\n", gpu_sdl_device_error(device));
        goto cleanup;
    }
    ok = boat_image_save_png_file(&out, path);
    boat_image_free(&out);
    goto cleanup;

fail_frame:
    (void)gpu_sdl_device_end_frame(device);
cleanup:
    if (device) {
        gpu_sdl_texture_destroy(device, wordmark_tex);
        gpu_sdl_texture_destroy(device, backdrop_high_tex);
        gpu_sdl_texture_destroy(device, backdrop_tex);
    }
    if (ui) {
        gpu_sdl_ui_destroy_font(ui, &ui_font);
        gpu_sdl_ui_destroy_font(ui, &compact_font);
        gpu_sdl_ui_destroy(ui);
    }
    gpu_sdl_device_destroy(device);
    proteus_sdl_shell_close(&shell);
    return ok;
}
