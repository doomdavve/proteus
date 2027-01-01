#include "wake_velocity/wake_velocity_sdl.h"

#include "core/boat_generated_world.h"
#include "core/boat_model.h"
#include "platform/boat_assets.h"
#include "platform/boat_image.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_cargo_view.h"
#include "render/boat_cast_view.h"
#include "render/boat_hud.h"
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
    WakeSdlHost *host; // Outlives the renderer.
    GpuSdlDevice *device; // The host's, like UI.
    GpuSdlUi *ui;
    GpuSdlScene *scene; // NULL with the CPU renderer, like REARVIEW.
    GpuSdlRearview *rearview;
    GpuSdlTexture *cpu_frame, *cpu_rearview; // The CPU renderer's images.
    GpuSdlTexture *minimap_textures[BOAT_MINIMAP_MODES];
    WaterfrontScenery scenery;
    const BoatMapDescription *bound_map;
    uint64_t bound_generation;
    BoatWaterMeshCache water_cache;
    BoatVec3 *props_vertices;
    Triangle3D *props_triangles;
    size_t props_vertex_cap;
    size_t props_triangle_cap;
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
    BoatVec3 light;
};

static void set_error(char *buf, size_t size, const char *msg)
{
    if (buf && size > 0) {
        snprintf(buf, size, "%s", msg ? msg : "unknown SDL error");
    }
}

static void update_label(WakeSdlRenderer *r)
{
    GpuSdlDeviceInfo info = gpu_sdl_device_info(r->device);
    const char *drv = info.driver[0] ? info.driver : "gpu";
    if (!r->scene) {
        snprintf(r->label, sizeof(r->label), "CPU");
    } else if (gpu_sdl_scene_aa_active(r->scene)) {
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

// Joins the view's solids and decal into one mesh, lit for the frame.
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
    WakeSdlHost *host, const WakeSdlConfig *config, char *error_buf, size_t error_size)
{
    WakeSdlRenderer *r = calloc(1, sizeof(*r));
    if (!r) {
        set_error(error_buf, error_size, "out of memory allocating WakeSdlRenderer");
        return NULL;
    }
    r->host = host;
    r->device = host->device;
    r->ui = host->ui;
    r->resolution = config->resolution;
    r->gpu_aa = config->gpu_aa;
    r->hdr_requested = config->hdr;
    r->nordic = config->nordic;
    r->daylight = config->daylight;
    r->hour = config->hour;
    r->hour_set = config->hour_set;

    const ProteusSdlWindowState *window = proteus_sdl_shell_state(&host->shell);
    r->layout = boat_screen_metrics(r->resolution, config->logical_width, config->logical_height,
        window->pixel_width, window->pixel_height);
    if (config->cpu) {
        update_label(r);
        return r;
    }
    if (!gpu_sdl_device_resize_targets(r->device, r->layout.scene_width, r->layout.scene_height)) {
        set_error(error_buf, error_size, gpu_sdl_device_error(r->device));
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

    update_label(r);
    return r;
}

void wake_sdl_renderer_destroy(WakeSdlRenderer *r)
{
    if (!r) {
        return;
    }
    wake_sdl_host_abandon_frame(r->host);
    free(r->props_vertices);
    free(r->props_triangles);
    boat_water_mesh_cache_destroy(&r->water_cache);
    waterfront_scenery_destroy(&r->scenery);
    for (int m = 0; m < BOAT_MINIMAP_MODES; ++m) {
        gpu_sdl_texture_destroy(r->device, r->minimap_textures[m]);
    }
    gpu_sdl_texture_destroy(r->device, r->cpu_frame);
    gpu_sdl_texture_destroy(r->device, r->cpu_rearview);
    gpu_sdl_rearview_destroy(r->rearview);
    gpu_sdl_scene_destroy(r->scene);
    free(r);
}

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

BoatVec3 wake_sdl_renderer_light(const WakeSdlRenderer *r) { return r->light; }

void wake_sdl_renderer_reflection_size(const WakeSdlRenderer *r, int *width, int *height)
{
    *width = *height = 0;
    if (!r->scene) {
        return;
    }
    gpu_sdl_scene_reflection_size(r->scene, width, height);
}

bool wake_sdl_renderer_resize(WakeSdlRenderer *r, const BoatScreenMetrics *layout)
{
    if (!r->scene) {
        r->layout = *layout;
        return true;
    }
    if (!gpu_sdl_device_resize_targets(r->device, layout->scene_width, layout->scene_height)
        || !gpu_sdl_scene_set_reflection_size(
            r->scene, layout->reflection_width, layout->reflection_height)) {
        r->layout.destination = layout->destination;
        return false;
    }
    r->layout = *layout;
    return true;
}

void wake_sdl_renderer_set_far_detail(WakeSdlRenderer *r, bool enabled)
{
    gpu_sdl_scene_set_detail_enabled(r->scene, enabled);
}

void wake_sdl_renderer_set_lighting(WakeSdlRenderer *r, float daylight, float hour, bool hour_set)
{
    if (!r) {
        return;
    }
    r->daylight = daylight;
    r->hour = hour;
    r->hour_set = hour_set;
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

// Keeps IMAGE in *TEXTURE. The image's size never changes.
static bool update_cpu_texture(WakeSdlRenderer *r, GpuSdlTexture **texture, const BoatImage *image)
{
    if (*texture) {
        return gpu_sdl_texture_update_image(r->device, *texture, image);
    }
    *texture = gpu_sdl_texture_upload_image(r->device, image, false);
    return *texture != NULL;
}

bool wake_sdl_renderer_cpu_scene(
    WakeSdlRenderer *r, const BoatImage *frame, const BoatImage *rearview)
{
    if (!update_cpu_texture(r, &r->cpu_frame, frame)
        || (rearview && !update_cpu_texture(r, &r->cpu_rearview, rearview))) {
        fprintf(
            stderr, "SDL GPU could not take the CPU frame: %s\n", gpu_sdl_device_error(r->device));
        return false;
    }
    return true;
}

void wake_sdl_renderer_draw_rearview(const WakeSdlRenderer *r, BoatUiCanvas *canvas, int width)
{
    // A mirror swaps left and right. A GPU scene is rendered that way; the CPU's is not.
    if (r->scene) {
        boat_hud_draw_rearview_canvas(
            canvas, gpu_sdl_ui_rearview_texture(r->rearview), width, false, false);
    } else {
        boat_hud_draw_rearview_canvas(
            canvas, gpu_sdl_ui_wrap_texture(r->cpu_rearview), width, true, false);
    }
}

bool wake_sdl_renderer_draw_scene(WakeSdlRenderer *r, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, bool update_rearview)
{
    if (!r || !r->scene || !view || !presentation || !world) {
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

    r->light = frame.lighting.sun_direction;

    const BoatGeneratedWorld *generated = boat_generated_world(map);
    if (generated) {
        boat_archipelago_lanterns_evaluate(generated, view->time, &frame);
        boat_archipelago_windows_evaluate(generated, &frame);
        boat_archipelago_rorbu_windows_evaluate(generated, &frame);
    }
    boat_cast_glow(&frame);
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

    // Apply grade and overcast.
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
        // A GPU scene is rendered mirrored.
        BoatUiTexture scene
            = r->scene ? gpu_sdl_ui_scene_texture(r->ui) : gpu_sdl_ui_wrap_texture(r->cpu_frame);
        float source_width = r->scene ? -(float)scene.width : (float)scene.width;
        boat_ui_canvas_draw_texture(canvas, scene,
            (BoatRect) { 0, 0, source_width, (float)scene.height },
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
    const ProteusSdlWindowState *window = proteus_sdl_shell_state(&r->host->shell);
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

bool wake_sdl_renderer_compose_screenshot(WakeSdlRenderer *r, BoatColor clear)
{
    int width = r->layout.scene_width, height = r->layout.scene_height;
    return gpu_sdl_ui_compose_scene_and_overlay(r->ui, width, height,
        (BoatRect) { 0, 0, (float)width, (float)height }, true, false, false, clear);
}
