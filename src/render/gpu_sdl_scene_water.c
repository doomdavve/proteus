#include "render/gpu_sdl_scene_internal.h"

#include "core/boat_math.h"
#include "core/boat_vessel_wake.h"
#include "core/boat_water.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const float GPU_SDL_GUST_WIND[2] = { -0.6f, -0.8f };
static const float GPU_SDL_GUST_SPEED = 4.5f;
static const float GPU_SDL_GUST_WAVE_K[GPU_SDL_GUST_WAVES][2] = {
    { 0.1054f, 0.0322f },
    { -0.0272f, 0.0747f },
    { -0.0424f, -0.0455f },
    { 0.0187f, -0.0442f },
};
static const float GPU_SDL_GLITTER_WAVE_K[GPU_SDL_GLITTER_WAVES][2] = {
    { 4.415f, 1.874f },
    { -0.716f, 5.828f },
    { -3.177f, 1.761f },
    { -5.791f, -3.480f },
    { 1.648f, -3.882f },
};

typedef struct WaterVsUniforms {
    float view_projection[16];
    float mat_model[16];
    float mat_normal[16];
    int32_t wave_flags[4]; // x: physicalWaves, y: waterPatchPass, z: playerWakeCount, w:
                           // objectWakeEnabled
    int32_t object_flags[4]; // x: objectWakePlayerCount, y: read the stamp, z/w: pad
    float wake_params[4]; // x: wakeAmplitude, y: crossingWakeTime, zw: wakeOffset
    float object_lives[4]; // x: objectWakeLife, y: objectWakeTrafficLife, z/w: pad
    float stamp_rect[4];
    float wave_patch[4];
    float wave_parameters[BOAT_SWELL_COUNT][4];
    float radial_origin[4][4];
    float radial_motion[4][4];
    float storm_area[4];
    float storm_phase[4];
    float storm_motion[4];
    float vessel_origin[4];
    float vessel_motion[4];
    float vessel_shape[4];
    BoatCoastWindow coast;
} WaterVsUniforms;

typedef struct WaterLegacyWakesUniforms {
    float player_wake_origins[BOAT_WAKE_SEGMENTS][4];
    float player_wake_parameters[BOAT_WAKE_SEGMENTS][4];
} WaterLegacyWakesUniforms;

typedef struct WaterFsUniforms {
    float reflection_view_projection[16];
    float light_view_projection[16];
    float far_light_view_projection[16];

    float object_color[4];
    float camera_position_crossing_time[4];
    float sun_direction_water_shadow_floor[4];
    float water_light_glint_sheen[4];
    float glint_color_glint_sparkle[4];
    float highlight_tint_window_light[4];
    float detail_phase_wake_amp_surf_scale[4];
    float reflection_ripple_phase[4];
    float wake_offset_pres_scale_hist_gain[4];
    float wave_patch[4];
    float object_lives_refl_texel[4];
    float stamp_rect[4];
    float history_rect[4];
    float history_decode[4];
    float scene_depth_params[4];
    float atlas_rect[4];
    float shore_foam_gust_offset[4];
    float squall_water[4];
    float light_cluster_layout[4];
    float nordic_phase[4];
    float nordic_options[4];

    int32_t flags_a[4];
    int32_t flags_b[4];
    int32_t flags_c[4];
    int32_t flags_d[4];
    int32_t flags_e[4];

    float wave_parameters[BOAT_SWELL_COUNT][4];
    float radial_origin[4][4];
    float radial_motion[4][4];
    float storm_area[4];
    float storm_phase[4];
    float storm_motion[4];
    float vessel_origin[4];
    float vessel_motion[4];
    float vessel_shape[4];
    float gust_waves[GPU_SDL_GUST_WAVES][4];
    float glitter_waves[GPU_SDL_GLITTER_WAVES][4];
    float terrain_rect[4];
    BoatCoastWindow coast;
} WaterFsUniforms;

bool gpu_sdl_scene_create_reflection_targets(GpuSdlScene *scene, int width, int height)
{
    GpuSdlDevice *dev = scene->device;
    SDL_GPUTextureCreateInfo col_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = dev->color_format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTextureCreateInfo dep_info = col_info;
    dep_info.format = dev->depth_format;
    dep_info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    SDL_GPUTexture *color = SDL_CreateGPUTexture(dev->gpu, &col_info);
    if (!color) {
        gpu_sdl_device_set_error(dev, "create reflection color target");
        return false;
    }
    SDL_GPUTexture *depth = SDL_CreateGPUTexture(dev->gpu, &dep_info);
    if (!depth) {
        gpu_sdl_device_set_error(dev, "create reflection depth target");
        SDL_ReleaseGPUTexture(dev->gpu, color);
        return false;
    }
    if (scene->reflection_color_tex) {
        SDL_ReleaseGPUTexture(dev->gpu, scene->reflection_color_tex);
    }
    if (scene->reflection_depth_tex) {
        SDL_ReleaseGPUTexture(dev->gpu, scene->reflection_depth_tex);
    }
    scene->reflection_color_tex = color;
    scene->reflection_depth_tex = depth;
    scene->reflection_width = width;
    scene->reflection_height = height;
    return true;
}

bool gpu_sdl_scene_set_reflection_size(GpuSdlScene *scene, int width, int height)
{
    if (!scene || width <= 0 || height <= 0 || width > BOAT_IMAGE_MAX_DIM
        || height > BOAT_IMAGE_MAX_DIM || scene->device->frame_cmd) {
        return false;
    }
    return (width == scene->reflection_width && height == scene->reflection_height)
        || gpu_sdl_scene_create_reflection_targets(scene, width, height);
}

void gpu_sdl_scene_reflection_size(const GpuSdlScene *scene, int *width, int *height)
{
    *width = scene->reflection_width;
    *height = scene->reflection_height;
}

GpuSdlTexture *gpu_sdl_scene_create_default_nordic_tile(GpuSdlDevice *dev)
{
    enum { N = GPU_SDL_NORDIC_TILE_SIZE };
    struct TileData {
        float noise[N][N];
        float height[N][N];
        uint8_t pixels[N][N][4];
    };
    struct TileData *data = malloc(sizeof(*data));
    if (!data) {
        return NULL;
    }
    uint32_t seed = 8191u;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            seed = 1664525u * seed + 1013904223u;
            data->noise[y][x] = (float)(seed >> 24) - 127.5f;
        }
    }
    static const float kernel[5] = { 1.0f, 4.0f, 6.0f, 4.0f, 1.0f };
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            float sum = 0.0f;
            for (int j = 0; j < 5; ++j) {
                for (int i = 0; i < 5; ++i) {
                    sum += kernel[i] * kernel[j]
                        * data->noise[(y + j + N - 2) % N][(x + i + N - 2) % N];
                }
            }
            data->height[y][x] = sum / 256.0f;
        }
    }
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            float dx = data->height[y][(x + 1) % N] - data->height[y][(x + N - 1) % N];
            float dy = data->height[(y + 1) % N][x] - data->height[(y + N - 1) % N][x];
            data->pixels[y][x][0] = (uint8_t)boat_clamp(128.5f + dx, 0.0f, 255.0f);
            data->pixels[y][x][1] = (uint8_t)boat_clamp(128.5f + dy, 0.0f, 255.0f);
            data->pixels[y][x][2] = (uint8_t)boat_clamp(data->noise[y][x] + 127.5f, 0.0f, 255.0f);
            data->pixels[y][x][3] = 255u;
        }
    }
    BoatImage img = { .width = N, .height = N, .pixels = &data->pixels[0][0][0] };
    GpuSdlTexture *tex = gpu_sdl_texture_upload_image_mipmaps(dev, &img, true);
    free(data);
    return tex;
}

bool gpu_sdl_scene_set_water_atlas(GpuSdlScene *scene, const BoatWaterAtlas *atlas)
{
    if (!scene) {
        return false;
    }
    gpu_sdl_texture_destroy(scene->device, scene->water_atlas_tex);
    scene->water_atlas_tex = NULL;
    memset(scene->water_atlas_rect, 0, sizeof(scene->water_atlas_rect));
    memset(scene->shore_foam, 0, sizeof(scene->shore_foam));
    if (!atlas || !atlas->texels || atlas->width <= 0 || atlas->height <= 0
        || !(atlas->spacing > 0.0f)) {
        return true;
    }
    BoatImage img = {
        .width = atlas->width,
        .height = atlas->height,
        .pixels = (uint8_t *)atlas->texels,
    };
    scene->water_atlas_tex = gpu_sdl_texture_upload_image(scene->device, &img, false);
    if (!scene->water_atlas_tex) {
        return false;
    }
    float extent_x = (float)atlas->width * atlas->spacing;
    float extent_z = (float)atlas->height * atlas->spacing;
    scene->water_atlas_rect[0] = atlas->origin_x;
    scene->water_atlas_rect[1] = atlas->origin_z;
    scene->water_atlas_rect[2] = 1.0f / extent_x;
    scene->water_atlas_rect[3] = 1.0f / extent_z;
    scene->shore_foam[0] = 1.0f;
    scene->shore_foam[1] = 0.25f * atlas->spacing;
    return true;
}

bool gpu_sdl_scene_set_nordic_tile(GpuSdlScene *scene, const BoatImage *image)
{
    if (!scene) {
        return false;
    }
    gpu_sdl_texture_destroy(scene->device, scene->custom_nordic_tex);
    scene->custom_nordic_tex = NULL;
    if (!image) {
        return true;
    }
    scene->custom_nordic_tex = gpu_sdl_texture_upload_image_mipmaps(scene->device, image, true);
    return scene->custom_nordic_tex != NULL;
}

void gpu_sdl_scene_set_reflections_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->reflections_enabled = enabled;
    }
}

void gpu_sdl_scene_set_scene_depth_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->scene_depth_enabled = enabled;
    }
}

void gpu_sdl_scene_set_water_atlas_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->water_atlas_enabled = enabled;
    }
}

void gpu_sdl_scene_set_far_water_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->far_water_enabled = enabled;
    }
}

void gpu_sdl_scene_set_wake_stamp_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->wake_stamp_enabled = enabled;
    }
}

void gpu_sdl_scene_set_water_history_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->water_history_enabled = enabled;
    }
}

void gpu_sdl_scene_set_nordic_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->nordic_enabled = enabled;
    }
}

void gpu_sdl_scene_set_nordic_options(GpuSdlScene *scene, const float options[4])
{
    if (scene && options) {
        memcpy(scene->nordic_options, options, sizeof(scene->nordic_options));
    }
}

bool gpu_sdl_scene_advance_water_sim(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, bool has_object_wakes, bool *out_history_active,
    GpuSdlSceneStats *stats)
{
    // Offscreen Pass 1: wake stamp (RGBA16F or RGBA8 fallback).
    if (scene->wake_stamp && has_object_wakes && scene->wake_stamp_enabled) {
        if (!gpu_sdl_wake_stamp_record_pass(scene->wake_stamp, cmd, scene->white_tex->texture)) {
            return false;
        }
        stats->wake_pieces = (uint32_t)gpu_sdl_wake_stamp_pieces(scene->wake_stamp);
        stats->wake_outside = (uint32_t)gpu_sdl_wake_stamp_outside(scene->wake_stamp);
        stats->wake_crowd = (uint32_t)gpu_sdl_wake_stamp_crowd(scene->wake_stamp);
    }

    // Offscreen Pass 2: 60 Hz water history shore mask + ping-pong PDE.
    bool history_active
        = frame->player_active && scene->water_history_enabled && scene->water_history != NULL;
    if (history_active) {
        GpuSdlWaterHistoryInput h_in = {
            .time = frame->time,
            .swell_scale = frame->player_water.swell_scale,
            .coast = frame->player_water.coast,
            .coast_next = frame->player_water.coast_next,
            .coast_blend = frame->player_water.coast_blend,
            .swell_wind = frame->player_water.swell_wind,
            .content = scene->scenery_content_key + (frame->boating_basin ? 1u : 0u),
            .centre = { frame->player.hull.position.x, frame->player.hull.position.z },
            .rain = { frame->squall.centre.x, frame->squall.centre.y, frame->squall.radius,
                frame->squall.grown },
            .map_water
            = (!frame->boating_basin && scene->map_water && scene->map_water->index_count > 0)
                ? scene->map_water
                : NULL,
            .stamp = (has_object_wakes && scene->wake_stamp_enabled && scene->wake_stamp)
                ? scene->wake_stamp
                : NULL,
            .shore_foam
            = (!frame->boating_basin && scene->water_atlas_tex) ? scene->shore_foam[0] : 0.0f,
        };
        h_in.hulls[h_in.hull_count++] = (BoatVec3) {
            frame->player.hull.position.x,
            frame->player.hull.position.z,
            1.3f,
        };
        for (int i = 0; i < frame->rival_count && i < WATERFRONT_RIVALS
            && h_in.hull_count < GPU_SDL_WATER_HISTORY_HULLS;
            ++i) {
            h_in.hulls[h_in.hull_count++] = (BoatVec3) {
                frame->rivals[i].hull.position.x,
                frame->rivals[i].hull.position.z,
                1.3f,
            };
        }
        for (int i = 0; i < frame->gull_count && i < WATERFRONT_HARBOR_GULLS
            && h_in.contact_count < GPU_SDL_WATER_HISTORY_CONTACTS;
            ++i) {
            if (frame->gulls[i][0].position.y < 0.4f) {
                h_in.contacts[h_in.contact_count++] = (BoatVec2) {
                    frame->gulls[i][0].position.x,
                    frame->gulls[i][0].position.z,
                };
            }
        }
        int substeps = gpu_sdl_water_history_advance_cmd(
            scene->water_history, cmd, &h_in, scene->white_tex->texture);
        if (substeps < 0) {
            return false;
        }
        stats->history_substeps = (uint32_t)substeps;
        history_active = gpu_sdl_water_history_valid(scene->water_history);
    }
    *out_history_active = history_active;
    return true;
}

bool gpu_sdl_scene_run_reflection_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, const View3D *refl_cam, BoatMat4 refl_vp, float aspect,
    BoatMat4 near_light_vp, BoatMat4 far_light_vp, bool shadows_active, bool far_shadows_active,
    uint32_t refl_base_instance, GpuSdlSceneStats *stats)
{
    SDL_GPUColorTargetInfo color_target = {
        .texture = scene->reflection_color_tex,
        .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPUDepthStencilTargetInfo depth_target = {
        .texture = scene->reflection_depth_tex,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &color_target, 1, &depth_target);
    if (!pass) {
        gpu_sdl_device_set_error(scene->device, "begin reflection render pass");
        return false;
    }

    gpu_sdl_scene_draw_sky(
        scene, pass, cmd, refl_cam, frame, aspect, false, &stats->reflection_draw_calls, NULL);

    CityFrameUniforms refl_u
        = gpu_sdl_scene_build_city_frame_uniforms(scene, frame, refl_cam->position, near_light_vp,
            far_light_vp, shadows_active, far_shadows_active, true, false, scene->reflection_width);
    gpu_sdl_scene_draw_city_batch(scene, pass, cmd, &scene->batches[SCENE_PHASE_REFLECTION],
        refl_base_instance, refl_vp, &refl_u, frame, true, false, &stats->reflection_draw_calls,
        NULL, NULL);

    SDL_EndGPURenderPass(pass);
    return true;
}

bool gpu_sdl_scene_copy_scene_depth(GpuSdlScene *scene, const GpuSdlScenePasses *passes)
{
    if (!passes->scene_depth_active || (!passes->flat_water && !passes->near_water)) {
        return true;
    }
    const GpuSdlRenderTarget *target = passes->target;
    // SDL_BlitGPUTexture rejects depth formats.
    SDL_GPUCopyPass *depth_copy = SDL_BeginGPUCopyPass(passes->cmd);
    if (!depth_copy) {
        gpu_sdl_device_set_error(scene->device, "begin opaque-to-water depth copy pass");
        return false;
    }
    SDL_CopyGPUTextureToTexture(depth_copy,
        &(SDL_GPUTextureLocation) { .texture = target->depth_tex },
        &(SDL_GPUTextureLocation) { .texture = target->scene_depth_tex }, (Uint32)target->width,
        (Uint32)target->height, 1, false);
    SDL_EndGPUCopyPass(depth_copy);
    return true;
}

// Both shader stages need the same displacement and wave patch.
static void set_water_waves(
    const GpuSdlScenePasses *passes, WaterVsUniforms *vsu, WaterFsUniforms *fsu)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    BoatWater water = frame->player_water;
    bool physical_waves = frame->player_active && boat_water_displaced(water);

    float wave_params[BOAT_SWELL_COUNT * 4] = { 0 };
    bool natural = physical_waves && water.swell_scale > 0;
    float render_angles[3] = { 0 };
    if (natural) {
        boat_water_swell_water_uniforms(&water, frame->time, wave_params);
        boat_water_swell_wind(&water, frame->time, render_angles);
    } else if (physical_waves) {
        boat_water_wave_uniforms(water, frame->time, wave_params);
    }
    float radial[32] = { 0 };
    boat_water_radial_uniforms(water.radial, frame->time, radial);
    float storm[12] = { 0 };
    boat_water_storm_uniforms(
        frame->player_active ? water.storm : (BoatStorm) { 0 }, frame->time, storm);
    float vessel[12] = { 0 };
    boat_vessel_wake_uniforms(
        frame->player_active ? water.vessel : (BoatVesselWake) { 0 }, frame->time, vessel);

    BoatMat4 identity = boat_mat4_identity();
    gpu_sdl_mat4_pack_column_major(passes->vp, vsu->view_projection);
    gpu_sdl_mat4_pack_column_major(identity, vsu->mat_model);
    gpu_sdl_mat4_pack_column_major(identity, vsu->mat_normal);
    vsu->wave_flags[0] = natural ? 2 : physical_waves ? 1 : 0;
    vsu->wave_patch[0] = frame->player.hull.position.x;
    vsu->wave_patch[1] = frame->player.hull.position.z;
    boat_water_coast_window(&vsu->coast, physical_waves ? &water : NULL,
        (BoatVec2) { vsu->wave_patch[0], vsu->wave_patch[1] }, frame->time);
    if (natural) {
        vsu->coast.rect[3] = render_angles[2];
        fsu->history_decode[2] = render_angles[0];
        fsu->history_decode[3] = render_angles[1];
    }
    fsu->coast = vsu->coast;
    vsu->wave_patch[2] = BOAT_WATER_PATCH_FULL;
    vsu->wave_patch[3] = BOAT_WATER_PATCH_RADIUS;
    memcpy(vsu->wave_parameters, wave_params, sizeof(vsu->wave_parameters));
    for (int i = 0; i < 4; ++i) {
        memcpy(vsu->radial_origin[i], radial + 8 * i, 4 * sizeof(float));
        memcpy(vsu->radial_motion[i], radial + 8 * i + 4, 4 * sizeof(float));
    }
    memcpy(vsu->storm_area, storm, 4 * sizeof(float));
    memcpy(vsu->storm_phase, storm + 4, 4 * sizeof(float));
    memcpy(vsu->storm_motion, storm + 8, 4 * sizeof(float));
    memcpy(vsu->vessel_origin, vessel, 4 * sizeof(float));
    memcpy(vsu->vessel_motion, vessel + 4, 4 * sizeof(float));
    memcpy(vsu->vessel_shape, vessel + 8, 4 * sizeof(float));

    fsu->flags_a[0] = vsu->wave_flags[0];
    memcpy(fsu->wave_patch, vsu->wave_patch, sizeof(fsu->wave_patch));
    memcpy(fsu->wave_parameters, wave_params, sizeof(fsu->wave_parameters));
    memcpy(fsu->radial_origin, vsu->radial_origin, sizeof(fsu->radial_origin));
    memcpy(fsu->radial_motion, vsu->radial_motion, sizeof(fsu->radial_motion));
    memcpy(fsu->storm_area, storm, 4 * sizeof(float));
    memcpy(fsu->storm_phase, storm + 4, 4 * sizeof(float));
    memcpy(fsu->storm_motion, storm + 8, 4 * sizeof(float));
    memcpy(fsu->vessel_origin, vessel, 4 * sizeof(float));
    memcpy(fsu->vessel_motion, vessel + 4, 4 * sizeof(float));
    memcpy(fsu->vessel_shape, vessel + 8, 4 * sizeof(float));
}

// RGBA8 falls back to evaluating objectWake() from the records. Only a signed
// RGBA16F stamp can replace those calculations in the fragment shader.
static bool set_water_wakes(const GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    WaterVsUniforms *vsu, WaterFsUniforms *fsu, WaterLegacyWakesUniforms *legacy)
{
    BoatWater water = frame->player_water;
    bool objects = water.objects || water.traffic_objects || water.crowd;
    float wake_amplitude = frame->player_active ? water.wake_amplitude : 0.0f;
    float crossing_clock = boat_water_crossing_clock(water, frame->time);

    int wake_count = frame->player_active
        ? boat_water_wake_uniforms(water, frame->time, &legacy->player_wake_origins[0][0],
              &legacy->player_wake_parameters[0][0])
        : 0;

    int object_players = 0;
    float object_life = water.objects ? (float)water.objects->life_ticks / 120.0f : 16.0f;
    float object_traffic_life
        = water.traffic_objects ? (float)water.traffic_objects->life_ticks / 120.0f : 0.0f;
    if (objects && frame->player_active && scene->wake_stamp) {
        wake_count = gpu_sdl_wake_stamp_count(scene->wake_stamp);
        object_players = gpu_sdl_wake_stamp_players(scene->wake_stamp);
        object_life = gpu_sdl_wake_stamp_life(scene->wake_stamp);
        object_traffic_life = gpu_sdl_wake_stamp_traffic_life(scene->wake_stamp);
    }

    bool stamp_for_water = objects && frame->player_active && scene->wake_stamp_enabled
        && scene->wake_stamp != NULL && gpu_sdl_wake_stamp_is_rgba16f(scene->wake_stamp)
        && gpu_sdl_wake_stamp_valid(scene->wake_stamp);

    vsu->wave_flags[2] = wake_count;
    vsu->wave_flags[3] = (objects && frame->player_active) ? 1 : 0;
    vsu->object_flags[0] = object_players;
    vsu->wake_params[0] = wake_amplitude;
    vsu->wake_params[1] = crossing_clock;
    vsu->wake_params[2] = -water.wake_offset.x;
    vsu->wake_params[3] = water.wake_offset.y;
    vsu->object_lives[0] = object_life;
    vsu->object_lives[1] = object_traffic_life;

    fsu->camera_position_crossing_time[3] = crossing_clock;
    fsu->detail_phase_wake_amp_surf_scale[2] = wake_amplitude;
    fsu->wake_offset_pres_scale_hist_gain[0] = -water.wake_offset.x;
    fsu->wake_offset_pres_scale_hist_gain[1] = water.wake_offset.y;
    fsu->object_lives_refl_texel[0] = object_life;
    fsu->object_lives_refl_texel[1] = object_traffic_life;
    if (stamp_for_water) {
        gpu_sdl_wake_stamp_rect(scene->wake_stamp, fsu->stamp_rect);
        memcpy(vsu->stamp_rect, fsu->stamp_rect, sizeof(vsu->stamp_rect));
        // Without a crowd the vertices go on adding up the few records there are.
        vsu->object_flags[1] = gpu_sdl_wake_stamp_crowd(scene->wake_stamp) > 0;
    }
    fsu->flags_d[0] = (objects && frame->player_active) ? 1 : 0;
    fsu->flags_d[1] = wake_count;
    fsu->flags_d[2] = object_players;
    fsu->flags_d[3] = stamp_for_water ? 1 : 0;

    fsu->flags_e[0] = (stamp_for_water && scene->wake_stamp)
        ? gpu_sdl_wake_stamp_outside(scene->wake_stamp)
        : 0;
    return stamp_for_water;
}

static void set_water_lighting(
    const GpuSdlScene *scene, const GpuSdlScenePasses *passes, WaterFsUniforms *fsu)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    const WaterfrontLighting *l = &frame->lighting;
    BoatVec3 sun = waterfront_lighting_light_direction(l);
    gpu_sdl_mat4_pack_column_major(passes->refl_vp, fsu->reflection_view_projection);
    gpu_sdl_mat4_pack_column_major(passes->near_light_vp, fsu->light_view_projection);
    gpu_sdl_mat4_pack_column_major(passes->far_light_vp, fsu->far_light_view_projection);

    fsu->object_color[0] = 1.0f;
    fsu->object_color[1] = 1.0f;
    fsu->object_color[2] = 1.0f;
    fsu->object_color[3] = 1.0f;

    fsu->camera_position_crossing_time[0] = frame->camera.position.x;
    fsu->camera_position_crossing_time[1] = frame->camera.position.y;
    fsu->camera_position_crossing_time[2] = frame->camera.position.z;

    fsu->sun_direction_water_shadow_floor[0] = sun.x;
    fsu->sun_direction_water_shadow_floor[1] = sun.y;
    fsu->sun_direction_water_shadow_floor[2] = sun.z;
    fsu->sun_direction_water_shadow_floor[3] = l->water_shadow;

    fsu->water_light_glint_sheen[0] = l->water.x;
    fsu->water_light_glint_sheen[1] = l->water.y;
    fsu->water_light_glint_sheen[2] = l->water.z;
    fsu->water_light_glint_sheen[3] = l->glint_sheen;

    fsu->glint_color_glint_sparkle[0] = l->glint.x;
    fsu->glint_color_glint_sparkle[1] = l->glint.y;
    fsu->glint_color_glint_sparkle[2] = l->glint.z;
    fsu->glint_color_glint_sparkle[3] = l->glint_sparkle;

    fsu->highlight_tint_window_light[0] = l->highlight.x;
    fsu->highlight_tint_window_light[1] = l->highlight.y;
    fsu->highlight_tint_window_light[2] = l->highlight.z;
    fsu->highlight_tint_window_light[3] = l->window_light;

    fsu->light_cluster_layout[0] = WATERFRONT_LIGHT_CELL;
    fsu->light_cluster_layout[1] = (float)WATERFRONT_LIGHT_GRID;
    fsu->light_cluster_layout[2] = (float)WATERFRONT_LIGHT_SLOT_BASE;
    fsu->light_cluster_layout[3] = (float)WATERFRONT_LIGHT_INDEX_BASE;

    int cluster_mode = !scene->lighting_enabled ? 0
        : !scene->light_clusters_active         ? 0
        : scene->light_cluster_reference        ? 2
                                                : 1;
    bool water_shadows = passes->shadows_active && frame->player_active;
    fsu->flags_a[3] = passes->reflections_active ? 1 : 0;

    if (water_shadows && !frame->boating_basin && scene->terrain_heights && l->moonlight == 0)
        memcpy(fsu->terrain_rect, scene->terrain_rect, sizeof(fsu->terrain_rect));
    fsu->flags_b[0] = water_shadows ? 1 : 0;
    fsu->flags_b[1] = (water_shadows && passes->far_shadows_active) ? 1 : 0;
    fsu->flags_c[2] = cluster_mode;
    fsu->flags_c[3] = scene->light_clusters_active ? scene->light_clusters->light_count : 0;
}

static void set_water_surface(
    const GpuSdlScene *scene, const GpuSdlScenePasses *passes, WaterFsUniforms *fsu)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    const GpuSdlRenderTarget *target = passes->target;
    float pixel_scale = fmaxf(1.0f, (float)target->width / 320.0f);
    float presented_scale = fmaxf(1.0f, pixel_scale / fmaxf(1.0f, target->detail_scale));
    fsu->detail_phase_wake_amp_surf_scale[0] = boat_phase(1.5, frame->time);
    fsu->detail_phase_wake_amp_surf_scale[1] = boat_phase(2.1, frame->time);
    fsu->detail_phase_wake_amp_surf_scale[3] = pixel_scale;

    fsu->reflection_ripple_phase[0] = boat_phase(0.80, frame->time);
    fsu->reflection_ripple_phase[1] = boat_phase(0.55, frame->time);
    fsu->reflection_ripple_phase[2] = boat_phase(0.65, frame->time);
    fsu->reflection_ripple_phase[3] = boat_phase(0.35, frame->time);

    fsu->wake_offset_pres_scale_hist_gain[2] = presented_scale;
    fsu->wake_offset_pres_scale_hist_gain[3]
        = passes->history_active ? gpu_sdl_water_history_slope_gain(scene->water_history) : 0.0f;

    fsu->object_lives_refl_texel[2] = 1.0f / (float)scene->reflection_width;
    fsu->object_lives_refl_texel[3] = 1.0f / (float)scene->reflection_height;

    if (passes->history_active) {
        gpu_sdl_water_history_rect(scene->water_history, fsu->history_rect);
        gpu_sdl_water_history_decode_params(scene->water_history, fsu->history_decode);
    } else {
        fsu->history_decode[0] = 0.0f;
        fsu->history_decode[1] = 1.0f;
    }

    fsu->scene_depth_params[0] = frame->camera.near_plane;
    fsu->scene_depth_params[1] = frame->camera.far_plane;
    fsu->scene_depth_params[2] = 1.0f / (float)target->width;
    fsu->scene_depth_params[3] = 1.0f / (float)target->height;

    bool atlas_active
        = !frame->boating_basin && scene->water_atlas_tex != NULL && scene->water_atlas_enabled;
    if (atlas_active) {
        memcpy(fsu->atlas_rect, scene->water_atlas_rect, sizeof(fsu->atlas_rect));
        fsu->shore_foam_gust_offset[0] = scene->shore_foam[0];
        fsu->shore_foam_gust_offset[1] = scene->shore_foam[1];
    }
    fsu->shore_foam_gust_offset[2] = boat_cycle(0.02, frame->time, GPU_SDL_NORDIC_TILE_SIZE);
    fsu->shore_foam_gust_offset[3] = boat_cycle(0.07, frame->time, GPU_SDL_NORDIC_TILE_SIZE);

    fsu->squall_water[0] = frame->squall.centre.x;
    fsu->squall_water[1] = frame->squall.centre.y;
    fsu->squall_water[2] = frame->squall.radius;
    fsu->squall_water[3] = frame->squall.grown;

    fsu->nordic_phase[0] = boat_cycle(0.69 * 4.0, frame->time, GPU_SDL_NORDIC_TILE_SIZE);
    fsu->nordic_phase[1] = boat_cycle(0.41 * 10.0, frame->time, GPU_SDL_NORDIC_TILE_SIZE);
    fsu->nordic_phase[2] = boat_cycle(0.34 * 17.0, frame->time, GPU_SDL_NORDIC_TILE_SIZE);
    fsu->nordic_phase[3] = boat_cycle(0.25 * 32.0, frame->time, GPU_SDL_NORDIC_TILE_SIZE);
    memcpy(fsu->nordic_options, scene->nordic_options, sizeof(fsu->nordic_options));

    bool waterfront_water = frame->player_active && !frame->boating_basin;

    fsu->flags_a[2] = waterfront_water ? 1 : 0;
    fsu->flags_b[2] = atlas_active ? 1 : 0;
    fsu->flags_b[3] = passes->scene_depth_active ? 1 : 0;

    fsu->flags_c[0] = scene->far_water_enabled ? 1 : 0;
    fsu->flags_c[1] = passes->nordic_active ? 1 : 0;
    fsu->flags_e[1] = passes->history_active ? 1 : 0;
}

static void set_far_water_waves(const WaterfrontSceneFrame *frame, WaterFsUniforms *fsu)
{
    for (int i = 0; i < GPU_SDL_GUST_WAVES; ++i) {
        const float *k = GPU_SDL_GUST_WAVE_K[i];
        double rate = ((double)k[0] * (double)GPU_SDL_GUST_WIND[0]
                          + (double)k[1] * (double)GPU_SDL_GUST_WIND[1])
            * (double)GPU_SDL_GUST_SPEED;
        fsu->gust_waves[i][0] = k[0];
        fsu->gust_waves[i][1] = k[1];
        fsu->gust_waves[i][2] = boat_phase(rate, frame->time);
    }
    for (int i = 0; i < GPU_SDL_GLITTER_WAVES; ++i) {
        const float *k = GPU_SDL_GLITTER_WAVE_K[i];
        double base_rate = sqrt(9.81 * sqrt((double)k[0] * k[0] + (double)k[1] * k[1]));
        fsu->glitter_waves[i][0] = k[0];
        fsu->glitter_waves[i][1] = k[1];
        if (frame->glitter_time_set) {
            fsu->glitter_waves[i][2] = boat_phase(base_rate, frame->glitter_time);
        } else {
            fsu->glitter_waves[i][2]
                = boat_phase(base_rate * frame->lighting.glint_speed, frame->time);
        }
    }
}

static void bind_water_textures(const GpuSdlScene *scene, SDL_GPURenderPass *pass,
    const GpuSdlScenePasses *passes, bool stamp_for_water)
{
    const GpuSdlRenderTarget *target = passes->target;
    GpuSdlDevice *dev = scene->device;
    SDL_GPUTexture *white_t = scene->white_tex->texture;
    SDL_GPUTexture *dummy_f
        = scene->dummy_rgba32f_tex ? scene->dummy_rgba32f_tex->texture : white_t;
    SDL_GPUTexture *refl_t = scene->reflection_color_tex ? scene->reflection_color_tex : white_t;
    SDL_GPUTexture *near_sh = scene->near_shadow_tex ? scene->near_shadow_tex : white_t;
    SDL_GPUTexture *far_sh = scene->far_shadow_tex ? scene->far_shadow_tex : near_sh;
    SDL_GPUTexture *atlas_t = scene->water_atlas_tex ? scene->water_atlas_tex->texture : white_t;
    SDL_GPUTexture *obj_wake_t
        = (scene->wake_stamp && gpu_sdl_wake_stamp_records_texture(scene->wake_stamp))
        ? gpu_sdl_wake_stamp_records_texture(scene->wake_stamp)
        : dummy_f;
    SDL_GPUTexture *stamp_t
        = (stamp_for_water && gpu_sdl_wake_stamp_field_texture(scene->wake_stamp))
        ? gpu_sdl_wake_stamp_field_texture(scene->wake_stamp)
        : white_t;
    SDL_GPUTexture *hist_t
        = (passes->history_active && gpu_sdl_water_history_texture(scene->water_history))
        ? gpu_sdl_water_history_texture(scene->water_history)
        : white_t;
    SDL_GPUTexture *sdepth_t = (passes->scene_depth_active && target->scene_depth_tex)
        ? target->scene_depth_tex
        : near_sh;
    SDL_GPUTexture *light_t
        = scene->light_clusters_tex ? scene->light_clusters_tex->texture : dummy_f;
    GpuSdlTexture *nordic_obj
        = scene->custom_nordic_tex ? scene->custom_nordic_tex : scene->default_nordic_tex;
    SDL_GPUTexture *nordic_t = nordic_obj ? nordic_obj->texture : white_t;

    SDL_GPUTextureSamplerBinding vs_binds[2] = {
        { .texture = obj_wake_t, .sampler = dev->nearest_clamp },
        { .texture = stamp_t, .sampler = dev->linear_clamp },
    };
    SDL_BindGPUVertexSamplers(pass, 0, vs_binds, 2);

    SDL_GPUTextureSamplerBinding fs_binds[11] = {
        { .texture = scene->terrain_heights ? scene->terrain_heights->texture : white_t,
            .sampler = dev->linear_clamp },
        { .texture = refl_t, .sampler = dev->nearest_clamp },
        { .texture = near_sh, .sampler = dev->nearest_clamp },
        { .texture = far_sh, .sampler = dev->nearest_clamp },
        { .texture = atlas_t, .sampler = dev->linear_clamp },
        { .texture = obj_wake_t, .sampler = dev->nearest_clamp },
        { .texture = stamp_t, .sampler = dev->linear_clamp },
        { .texture = hist_t, .sampler = dev->linear_clamp },
        { .texture = sdepth_t, .sampler = dev->nearest_clamp },
        { .texture = light_t, .sampler = dev->nearest_clamp },
        { .texture = nordic_t, .sampler = dev->trilinear_repeat },
    };
    SDL_BindGPUFragmentSamplers(pass, 0, fs_binds, 11);
}

static void push_water_patch(
    SDL_GPUCommandBuffer *cmd, WaterVsUniforms *vsu, WaterFsUniforms *fsu, int pass_id)
{
    vsu->wave_flags[1] = pass_id;
    fsu->flags_a[1] = pass_id;
    SDL_PushGPUVertexUniformData(cmd, 0, vsu, sizeof(*vsu));
    SDL_PushGPUFragmentUniformData(cmd, 0, fsu, sizeof(*fsu));
}

static void draw_water_mesh(
    SDL_GPURenderPass *pass, const GpuSdlMesh *mesh, GpuSdlSceneStats *stats)
{
    SDL_GPUBufferBinding vbuf = { .buffer = mesh->vertex_buffer, .offset = 0 };
    SDL_GPUBufferBinding ibuf = { .buffer = mesh->index_buffer, .offset = 0 };
    SDL_BindGPUVertexBuffers(pass, 0, &vbuf, 1);
    SDL_BindGPUIndexBuffer(pass, &ibuf, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, 1, 0, 0, 0);
    stats->draw_calls++;
    stats->water_draw_calls++;
    stats->instances++;
    stats->triangles += mesh->index_count / 3u;
}

void gpu_sdl_scene_draw_water(GpuSdlScene *scene, SDL_GPURenderPass *pass,
    const GpuSdlScenePasses *passes, GpuSdlSceneStats *stats)
{
    SDL_GPUGraphicsPipeline *water_pipe
        = passes->target->is_hdr ? scene->water_hdr_pipeline : scene->water_pipeline;
    if (!water_pipe || (!passes->flat_water && !passes->near_water)) {
        return;
    }

    WaterVsUniforms vsu = { 0 };
    WaterFsUniforms fsu = { 0 };
    WaterLegacyWakesUniforms legacy = { 0 };
    set_water_waves(passes, &vsu, &fsu);
    bool stamp_for_water = set_water_wakes(scene, passes->frame, &vsu, &fsu, &legacy);
    set_water_lighting(scene, passes, &fsu);
    set_water_surface(scene, passes, &fsu);
    if (scene->far_water_enabled) {
        set_far_water_waves(passes->frame, &fsu);
    }

    SDL_GPUCommandBuffer *cmd = passes->cmd;
    SDL_BindGPUGraphicsPipeline(pass, water_pipe);
    bind_water_textures(scene, pass, passes, stamp_for_water);
    SDL_PushGPUVertexUniformData(cmd, 1, &legacy, sizeof(legacy));
    SDL_PushGPUFragmentUniformData(cmd, 1, &legacy, sizeof(legacy));

    // Shader pass 0 covers the whole surface. Passes 1 and 2 split it into
    // a flat field (including the horizon) and the near wave patch.
    if (passes->flat_water) {
        push_water_patch(cmd, &vsu, &fsu, passes->near_water ? 1 : 0);
        draw_water_mesh(pass, passes->flat_water, stats);
        if (!passes->frame->boating_basin && scene->horizon_water
            && scene->horizon_water->index_count > 0) {
            draw_water_mesh(pass, scene->horizon_water, stats);
        }
    }
    if (passes->near_water) {
        push_water_patch(cmd, &vsu, &fsu, passes->flat_water ? 2 : 0);
        draw_water_mesh(pass, passes->near_water, stats);
    }
}
