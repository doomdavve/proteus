#include "render/gpu_sdl_scene_internal.h"

#include "core/boat_math.h"
#include "render/boat_view.h"
#include "render/gpu_sdl_math.h"
#include "scenery/building_windows.h"

#include <math.h>
#include <string.h>

static const float GPU_SDL_AMBIENT_OCCLUSION = 0.6f;

typedef struct ShadowVsUniforms {
    float light_view_projection[16];
} ShadowVsUniforms;

typedef struct CityVsUniforms {
    float view_projection[16];
    int32_t facade_pass;
    int32_t pad0;
    int32_t pad1;
    int32_t pad2;
} CityVsUniforms;

typedef struct CityDrawUniforms {
    int32_t ground_pass;
    int32_t facade_pass;
    int32_t window_pass;
    float ghost_opacity;
} CityDrawUniforms;

typedef struct SkyFsUniforms {
    float sky_forward_grad[4];
    float sky_right_scale_x[4];
    float sky_up_scale_y[4];
    float sky_eye_cloud_off_x[4];
    float sky_horizon_cloud_off_y[4];
    float sky_zenith_halo_strength[4];
    float sun_direction_halo_radius[4];
    float sun_halo_disc_strength[4];
    float sun_disc_glow_strength[4];
    float horizon_glow_moon_halo_str[4];
    float cloud_underside_moon_rad[4];
    float cloud_rim_moon_disc_str[4];
    float moon_direction_pad[4];
    float moon_halo_pad[4];
    float moon_disc_pad[4];
    float squall_area[4];
    float squall_height_pad[4];
} SkyFsUniforms;

typedef struct OvercastVsUniforms {
    float uv_transform[4];
} OvercastVsUniforms;

typedef struct OvercastFsUniforms {
    float tint[4];
} OvercastFsUniforms;

typedef enum LightKind {
    LIGHT_CRANE = 0,
    LIGHT_SHOP = 1,
    LIGHT_LAMP = 2,
    LIGHT_HEADLIGHT = 3,
} LightKind;

typedef struct LightCandidate {
    WaterfrontLight light;
    LightKind kind;
    float score;
} LightCandidate;

bool gpu_sdl_scene_create_shadow_targets(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;
    if (dev->shadow_depth_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return true;
    }
    SDL_GPUTextureCreateInfo near_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = dev->shadow_depth_format,
        .usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = GPU_SDL_SHADOW_MAP_SIZE,
        .height = GPU_SDL_SHADOW_MAP_SIZE,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    scene->near_shadow_tex = SDL_CreateGPUTexture(dev->gpu, &near_info);
    if (!scene->near_shadow_tex) {
        gpu_sdl_device_set_error(dev, "create near shadow depth target");
        return false;
    }

    SDL_GPUTextureCreateInfo far_info = near_info;
    far_info.width = GPU_SDL_FAR_SHADOW_MAP_SIZE;
    far_info.height = GPU_SDL_FAR_SHADOW_MAP_SIZE;
    scene->far_shadow_tex = SDL_CreateGPUTexture(dev->gpu, &far_info);
    if (!scene->far_shadow_tex) {
        gpu_sdl_device_set_error(dev, "create far shadow depth target");
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Local lighting (clustered RGBA32F + 32-light uniform fallback)
// ---------------------------------------------------------------------------

int gpu_sdl_scene_gather_dusk_fixtures(
    const WaterfrontSceneFrame *frame, BoatVec3 *lenses, int capacity)
{
    if (frame->boating_basin || frame->map_only || frame->lighting.window_light <= 0.0f) {
        return 0;
    }
    const WaterfrontHarborFrame *harbor = &frame->harbor;
    const WaterfrontFerry *ferry = waterfront_harbor_ferry();
    int count = 0;
    if (!harbor->omit_ferry) {
        for (int side = -1; side <= 1; side += 2) {
            for (int i = 0; i < 5 && count < capacity; ++i) {
                lenses[count++] = waterfront_harbor_attachment(harbor->ferry,
                    (BoatVec3) { (float)side * (ferry->beam * 0.5f - 0.6f), 12.0f,
                        -56.0f + (float)i * 28.0f });
            }
        }
    }
    if (!harbor->modules_authored) {
        for (int i = 0; i < 3 && count < capacity; ++i) {
            lenses[count++] = waterfront_harbor_attachment(
                harbor->pontoon, (BoatVec3) { 0.6f, 3.4f, -15.0f + (float)i * 15.0f });
        }
    } else {
        for (int i = 0; i < harbor->module_count && count < capacity; ++i) {
            const WaterfrontModuleFrame *m = &harbor->modules[i];
            if (m->kind == BOAT_SCENE_MODULE_GANGWAY) {
                continue;
            }
            lenses[count++]
                = waterfront_harbor_attachment(m->pose, (BoatVec3) { 0.0f, 2.6f, 0.0f });
        }
    }
    return count;
}

static void add_light_candidate(
    LightCandidate *candidates, int *count, WaterfrontLight light, LightKind kind)
{
    if (*count >= GPU_SDL_LIGHT_CANDIDATES) {
        return;
    }
    candidates[(*count)++] = (LightCandidate) { .light = light, .kind = kind, .score = 0.0f };
}

static int gather_lights(
    const GpuSdlScene *scene, const WaterfrontSceneFrame *frame, LightCandidate *candidates)
{
    int count = 0;
    if (scene->river_scenery) {
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 40,
                .position = waterfront_corner_position(-2.8f, 3.1f + scene->cafe_lift, -6.0f),
                .direction = { 0.0f, -1.0f, 0.0f },
                .color = { 255, 197, 119, 255 },
                .radius = 12.0f,
                .intensity = 1.5f,
                .inner_cone_cos = -1.0f,
                .outer_cone_cos = -1.0f,
            },
            LIGHT_SHOP);
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 10,
                .position = gpu_sdl_scene_crane_point(-42.0f, 75.0f, -5.0f),
                .direction = boat_vec3_norm(gpu_sdl_scene_crane_point(0.2f, -1.0f, 0.3f)),
                .color = { 255, 92, 48, 255 },
                .radius = 34.0f,
                .intensity = 1.45f,
                .inner_cone_cos = 0.78f,
                .outer_cone_cos = 0.48f,
            },
            LIGHT_CRANE);
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 11,
                .position = gpu_sdl_scene_crane_point(5.0f, 75.0f, -5.0f),
                .direction = boat_vec3_norm(gpu_sdl_scene_crane_point(0.0f, -1.0f, 0.15f)),
                .color = { 106, 135, 255, 255 },
                .radius = 26.0f,
                .intensity = 1.35f,
                .inner_cone_cos = 0.82f,
                .outer_cone_cos = 0.55f,
            },
            LIGHT_CRANE);
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 12,
                .position = gpu_sdl_scene_crane_point(40.0f, 75.0f, -5.0f),
                .direction = boat_vec3_norm(gpu_sdl_scene_crane_point(-0.2f, -1.0f, 0.3f)),
                .color = { 255, 78, 40, 255 },
                .radius = 31.0f,
                .intensity = 1.3f,
                .inner_cone_cos = 0.78f,
                .outer_cone_cos = 0.48f,
            },
            LIGHT_CRANE);
    }
    for (int street = 0; street < 2; ++street) {
        for (int i = 0; i < frame->lamp_count && i < WATERFRONT_MAX_LAMPS; ++i) {
            const WaterfrontLampState *lamp = &frame->lamps[i];
            if (lamp->street != street) {
                continue;
            }
            add_light_candidate(candidates, &count,
                (WaterfrontLight) {
                    .id = lamp->id,
                    .position = lamp->lens,
                    .direction = { 0.0f, -1.0f, 0.0f },
                    .color = { 255, 202, 116, 255 },
                    .radius = 18.0f,
                    .intensity = 1.0f,
                    .inner_cone_cos = -1.0f,
                    .outer_cone_cos = -1.0f,
                },
                LIGHT_LAMP);
        }
        for (int car = 0; !frame->player_active && car < WATERFRONT_CAR_COUNT; ++car) {
            const WaterfrontCarState *st = &frame->cars[car];
            if (st->street != street || st->body.scale.x <= 0.0f) {
                continue;
            }
            for (int side = 0; side < 2; ++side) {
                add_light_candidate(candidates, &count,
                    (WaterfrontLight) {
                        .id = st->id + side,
                        .position = st->lenses[1][side],
                        .direction = st->headlight_direction,
                        .color = { 255, 233, 174, 255 },
                        .radius = 18.0f,
                        .intensity = 1.25f,
                        .inner_cone_cos = 0.90f,
                        .outer_cone_cos = 0.72f,
                    },
                    LIGHT_HEADLIGHT);
            }
        }
    }
    BoatVec3 lenses[32];
    int fixtures = gpu_sdl_scene_gather_dusk_fixtures(frame, lenses, 32);
    for (int i = 0; i < fixtures; ++i) {
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = GPU_SDL_QUAY_LIGHT_ID + i,
                .position = lenses[i],
                .direction = { 0.0f, -1.0f, 0.0f },
                .color = GPU_SDL_QUAY_LIGHT_COLOR,
                .radius = 16.0f,
                .intensity = 1.2f * frame->lighting.window_light,
                .inner_cone_cos = -1.0f,
                .outer_cone_cos = -1.0f,
            },
            LIGHT_LAMP);
    }
    return count;
}

static bool fallback_light_was_selected(const GpuSdlScene *scene, int id)
{
    for (int i = 0; i < scene->fallback_light_count; ++i) {
        if (scene->fallback_light_ids[i] == id) {
            return true;
        }
    }
    return false;
}

static int select_fallback_class(const GpuSdlScene *scene, const LightCandidate *candidates,
    int candidate_count, const WaterfrontSceneFrame *frame, LightKind kind,
    LightCandidate *selected, int capacity)
{
    if (capacity <= 0) {
        return 0;
    }
    BoatVec3 cam_pos = frame->camera.position;
    BoatVec3 cam_tgt = frame->camera.target;
    BoatVec3 view_dir = boat_vec3_norm(boat_vec3_sub(cam_tgt, cam_pos));
    int selected_count = 0;
    for (int i = 0; i < candidate_count; ++i) {
        LightCandidate cur = candidates[i];
        if (cur.kind != kind) {
            continue;
        }
        BoatVec3 from_cam = boat_vec3_sub(cur.light.position, cam_pos);
        if (boat_vec3_dot(from_cam, view_dir) < -cur.light.radius) {
            continue;
        }
        BoatVec3 to_tgt = boat_vec3_sub(cur.light.position, cam_tgt);
        cur.score = boat_vec3_dot(to_tgt, to_tgt);
        if (fallback_light_was_selected(scene, cur.light.id)) {
            cur.score *= 0.35f;
        }
        int slot = selected_count;
        while (slot > 0 && cur.score < selected[slot - 1].score) {
            if (slot < capacity) {
                selected[slot] = selected[slot - 1];
            }
            --slot;
        }
        if (slot < capacity) {
            selected[slot] = cur;
            if (selected_count < capacity) {
                ++selected_count;
            }
        }
    }
    return selected_count;
}

void gpu_sdl_scene_prepare_lights(GpuSdlScene *scene, const WaterfrontSceneFrame *frame)
{
    static LightCandidate candidates[GPU_SDL_LIGHT_CANDIDATES];
    int candidate_count = (!scene->lighting_enabled || frame->boating_basin || frame->map_only)
        ? 0
        : gather_lights(scene, frame, candidates);
    scene->light_clusters_active = false;
    scene->light_rows = 0;

    if (!scene->light_clusters_enabled || !scene->light_clusters || !scene->light_texels
        || !scene->light_clusters_tex) {
        LightCandidate selected[GPU_SDL_MAX_FALLBACK_LIGHTS];
        int n = select_fallback_class(
            scene, candidates, candidate_count, frame, LIGHT_CRANE, selected, 3);
        n += select_fallback_class(
            scene, candidates, candidate_count, frame, LIGHT_SHOP, &selected[n], 1);
        n += select_fallback_class(scene, candidates, candidate_count, frame, LIGHT_LAMP,
            &selected[n], GPU_SDL_MAX_FALLBACK_LIGHTS - n - 3);
        n += select_fallback_class(scene, candidates, candidate_count, frame, LIGHT_HEADLIGHT,
            &selected[n], GPU_SDL_MAX_FALLBACK_LIGHTS - n);
        scene->fallback_light_count = n;
        for (int i = 0; i < n; ++i) {
            scene->fallback_light_ids[i] = selected[i].light.id;
            scene->fallback_lights[i] = selected[i].light;
        }
        return;
    }

    WaterfrontLightClusters *clusters = scene->light_clusters;
    waterfront_lights_begin(clusters);
    for (int i = 0; i < candidate_count; ++i) {
        waterfront_lights_add(clusters, candidates[i].light);
    }
    waterfront_lights_build(clusters);
    scene->light_rows = waterfront_lights_pack(clusters, scene->light_texels);
    scene->light_clusters_active = true;
    scene->fallback_light_count = 0;
}

// ---------------------------------------------------------------------------
// Sky, city, shadow, and overcast passes
// ---------------------------------------------------------------------------

static SkyFsUniforms build_sky_uniforms(
    const View3D *cam, const WaterfrontSceneFrame *frame, float aspect)
{
    const WaterfrontLighting *l = &frame->lighting;
    BoatVec3 forward = boat_vec3_norm(boat_vec3_sub(cam->target, cam->position));
    BoatVec3 right = boat_vec3_norm(boat_vec3_cross(forward, cam->up));
    BoatVec3 up = boat_vec3_cross(right, forward);
    float tan_half = tanf(cam->vertical_fov * 0.5f);
    BoatVec2 cloud_off = waterfront_cloud_offset(frame->time);

    return (SkyFsUniforms) {
        .sky_forward_grad = { forward.x, forward.y, forward.z, l->sky_gradient },
        .sky_right_scale_x = { right.x, right.y, right.z, tan_half * aspect },
        .sky_up_scale_y = { up.x, up.y, up.z, tan_half },
        .sky_eye_cloud_off_x = { cam->position.x, cam->position.y, cam->position.z, cloud_off.x },
        .sky_horizon_cloud_off_y
        = { l->sky_horizon.x, l->sky_horizon.y, l->sky_horizon.z, cloud_off.y },
        .sky_zenith_halo_strength
        = { l->sky_zenith.x, l->sky_zenith.y, l->sky_zenith.z, l->halo_strength },
        .sun_direction_halo_radius
        = { l->sun_direction.x, l->sun_direction.y, l->sun_direction.z, l->halo_radius },
        .sun_halo_disc_strength = { l->sun_halo.x, l->sun_halo.y, l->sun_halo.z, l->disc_strength },
        .sun_disc_glow_strength = { l->sun_disc.x, l->sun_disc.y, l->sun_disc.z, l->glow_strength },
        .horizon_glow_moon_halo_str
        = { l->horizon_glow.x, l->horizon_glow.y, l->horizon_glow.z, l->moon_halo_strength },
        .cloud_underside_moon_rad
        = { l->cloud_underside.x, l->cloud_underside.y, l->cloud_underside.z, l->moon_halo_radius },
        .cloud_rim_moon_disc_str
        = { l->cloud_rim.x, l->cloud_rim.y, l->cloud_rim.z, l->moon_disc_strength },
        .moon_direction_pad = { l->moon_direction.x, l->moon_direction.y, l->moon_direction.z, 0 },
        .moon_halo_pad = { l->moon_halo.x, l->moon_halo.y, l->moon_halo.z, 0 },
        .moon_disc_pad = { l->moon_disc.x, l->moon_disc.y, l->moon_disc.z, 0 },
        .squall_area = { frame->squall.centre.x, frame->squall.centre.y, frame->squall.radius,
            frame->squall.grown },
        .squall_height_pad = { frame->squall.base, frame->squall.top, 0.0f, 0.0f },
    };
}

CityFrameUniforms gpu_sdl_scene_build_city_frame_uniforms(const GpuSdlScene *scene,
    const WaterfrontSceneFrame *frame, BoatVec3 camera_pos, BoatMat4 near_light_vp,
    BoatMat4 far_light_vp, bool shadows_active, bool far_shadows_active, bool reflection_pass,
    bool emissive_hdr, int target_width)
{
    CityFrameUniforms u = { 0 };
    const WaterfrontLighting *l = &frame->lighting;
    BoatVec3 light_dir = waterfront_lighting_light_direction(l);
    float occ = scene->ambient_occlusion_enabled ? GPU_SDL_AMBIENT_OCCLUSION : 0.0f;

    u.ambient_color_occ[0] = l->ambient.x;
    u.ambient_color_occ[1] = l->ambient.y;
    u.ambient_color_occ[2] = l->ambient.z;
    u.ambient_color_occ[3] = occ;

    u.directional_color_intensity[0] = l->direct.x;
    u.directional_color_intensity[1] = l->direct.y;
    u.directional_color_intensity[2] = l->direct.z;
    u.directional_color_intensity[3] = l->direct_intensity;

    u.directional_direction_shadows[0] = light_dir.x;
    u.directional_direction_shadows[1] = light_dir.y;
    u.directional_direction_shadows[2] = light_dir.z;
    u.directional_direction_shadows[3] = shadows_active ? 1.0f : 0.0f;

    gpu_sdl_mat4_pack_column_major(near_light_vp, u.light_view_projection);
    gpu_sdl_mat4_pack_column_major(far_light_vp, u.far_light_view_projection);

    u.far_shadow_atmo_refl[0] = far_shadows_active ? 1.0f : 0.0f;
    u.far_shadow_atmo_refl[1] = GPU_SDL_FAR_SHADOW_COVERAGE / (float)GPU_SDL_FAR_SHADOW_MAP_SIZE;
    u.far_shadow_atmo_refl[2] = scene->atmosphere_enabled ? 1.0f : 0.0f;
    u.far_shadow_atmo_refl[3] = reflection_pass ? 1.0f : 0.0f;

    u.camera_position_fog_start[0] = camera_pos.x;
    u.camera_position_fog_start[1] = camera_pos.y;
    u.camera_position_fog_start[2] = camera_pos.z;
    u.camera_position_fog_start[3] = l->fog_start;

    u.fog_color_fog_end[0] = l->fog.x;
    u.fog_color_fog_end[1] = l->fog.y;
    u.fog_color_fog_end[2] = l->fog.z;
    u.fog_color_fog_end[3] = l->fog_end;

    float emissive_gain = emissive_hdr ? (1.0f + 0.35f * l->window_light) : 1.0f;
    float ghost_scale = fmaxf(1.0f, (float)target_width / 320.0f);
    u.fog_emissive_ghost_win_light[0] = l->fog_opacity;
    u.fog_emissive_ghost_win_light[1] = emissive_gain;
    u.fog_emissive_ghost_win_light[2] = ghost_scale;
    u.fog_emissive_ghost_win_light[3] = l->window_light;

    int win_minute = waterfront_window_minute(l);
    u.window_lit_minute[0] = l->window_lit.x;
    u.window_lit_minute[1] = l->window_lit.y;
    u.window_lit_minute[2] = l->window_lit.z;
    u.window_lit_minute[3] = (float)win_minute;

    u.window_dark_mask[0] = l->window_dark.x;
    u.window_dark_mask[1] = l->window_dark.y;
    u.window_dark_mask[2] = l->window_dark.z;
    u.window_dark_mask[3] = scene->facade_data_tex != NULL ? 1.0f : 0.0f;

    for (unsigned i = 0; i < BUILDING_PROFILE_COUNT && i < 4u; ++i) {
        u.window_mean[i] = building_window_lit_share(i, win_minute);
    }

    BoatVec3 anchor = frame->player_active ? frame->camera.target : frame->camera.position;
    u.window_anchor_range_local_cnt[0] = anchor.x;
    u.window_anchor_range_local_cnt[1] = anchor.z;
    u.window_anchor_range_local_cnt[2] = BUILDING_WINDOW_NEAR_RANGE;
    u.window_anchor_range_local_cnt[3]
        = scene->lighting_enabled ? (float)scene->fallback_light_count : 0.0f;

    u.light_cluster_layout[0] = WATERFRONT_LIGHT_CELL;
    u.light_cluster_layout[1] = (float)WATERFRONT_LIGHT_GRID;
    u.light_cluster_layout[2] = (float)WATERFRONT_LIGHT_SLOT_BASE;
    u.light_cluster_layout[3] = (float)WATERFRONT_LIGHT_INDEX_BASE;

    int cluster_mode = !scene->lighting_enabled ? 0
        : !scene->light_clusters_active         ? 0
        : scene->light_cluster_reference        ? 2
                                                : 1;
    u.light_cluster_params[0] = cluster_mode;
    u.light_cluster_params[1]
        = scene->light_clusters_active ? scene->light_clusters->light_count : 0;

    if (cluster_mode == 0 && scene->lighting_enabled) {
        for (int i = 0; i < scene->fallback_light_count && i < GPU_SDL_MAX_FALLBACK_LIGHTS; ++i) {
            const WaterfrontLight *lt = &scene->fallback_lights[i];
            u.local_light_pos_radius[i][0] = lt->position.x;
            u.local_light_pos_radius[i][1] = lt->position.y;
            u.local_light_pos_radius[i][2] = lt->position.z;
            u.local_light_pos_radius[i][3] = lt->radius;
            u.local_light_color_intensity[i][0] = (float)lt->color.r / 255.0f;
            u.local_light_color_intensity[i][1] = (float)lt->color.g / 255.0f;
            u.local_light_color_intensity[i][2] = (float)lt->color.b / 255.0f;
            u.local_light_color_intensity[i][3] = lt->intensity;
            u.local_light_direction[i][0] = lt->direction.x;
            u.local_light_direction[i][1] = lt->direction.y;
            u.local_light_direction[i][2] = lt->direction.z;
            u.local_light_cone[i][0] = lt->inner_cone_cos;
            u.local_light_cone[i][1] = lt->outer_cone_cos;
        }
    }
    return u;
}

void gpu_sdl_scene_draw_sky(GpuSdlScene *scene, SDL_GPURenderPass *pass, SDL_GPUCommandBuffer *cmd,
    const View3D *cam, const WaterfrontSceneFrame *frame, float aspect, bool target_is_hdr,
    uint32_t *draw_calls, uint32_t *triangles)
{
    GpuSdlDevice *dev = scene->device;
    SkyFsUniforms sky_u = build_sky_uniforms(cam, frame, aspect);
    SDL_PushGPUFragmentUniformData(cmd, 0, &sky_u, sizeof(sky_u));
    SDL_GPUBufferBinding quad_bind = { .buffer = dev->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding sky_tex_bind = {
        .texture = scene->sky_mask_tex->texture,
        .sampler = dev->nearest_clamp,
    };
    SDL_BindGPUGraphicsPipeline(
        pass, target_is_hdr ? scene->sky_hdr_pipeline : scene->sky_pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, &sky_tex_bind, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    if (draw_calls) {
        (*draw_calls)++;
    }
    if (triangles) {
        *triangles += 2u;
    }
}

static SDL_GPUBufferBinding instance_binding(
    const GpuSdlScene *scene, const GpuSdlBatchRun *run, uint32_t base_instance)
{
    uint32_t first = run->first_instance + (run->stored ? 0 : base_instance);
    return (SDL_GPUBufferBinding) { .buffer
        = run->stored ? scene->woods_buffer : scene->instance_buffer,
        .offset = first * (Uint32)sizeof(GpuSdlInstance) };
}

void gpu_sdl_scene_draw_city_batch(GpuSdlScene *scene, SDL_GPURenderPass *pass,
    SDL_GPUCommandBuffer *cmd, const GpuSdlInstanceBatch *batch, uint32_t base_instance,
    BoatMat4 vp, const CityFrameUniforms *frame_u, const WaterfrontSceneFrame *frame,
    bool force_cull_none, bool target_is_hdr, uint32_t *draw_calls, uint32_t *instances,
    uint32_t *triangles)
{
    if (!batch || batch->run_count == 0 || !scene->instance_buffer) {
        return;
    }
    GpuSdlDevice *dev = scene->device;
    SDL_PushGPUFragmentUniformData(cmd, 0, frame_u, sizeof(*frame_u));

    CityVsUniforms vs_u = { 0 };
    gpu_sdl_mat4_pack_column_major(vp, vs_u.view_projection);

    SDL_GPUTexture *near_sh
        = scene->near_shadow_tex ? scene->near_shadow_tex : scene->white_tex->texture;
    SDL_GPUTexture *far_sh = scene->far_shadow_tex ? scene->far_shadow_tex : near_sh;
    SDL_GPUTexture *dummy_f
        = scene->dummy_rgba32f_tex ? scene->dummy_rgba32f_tex->texture : scene->white_tex->texture;
    SDL_GPUTexture *facade_t = scene->facade_data_tex ? scene->facade_data_tex->texture : dummy_f;
    SDL_GPUTexture *light_t
        = scene->light_clusters_tex ? scene->light_clusters_tex->texture : dummy_f;

    SDL_GPUGraphicsPipeline *pipe_back
        = target_is_hdr ? scene->city_cull_back_hdr_pipeline : scene->city_cull_back_pipeline;
    SDL_GPUGraphicsPipeline *pipe_none
        = target_is_hdr ? scene->city_cull_none_hdr_pipeline : scene->city_cull_none_pipeline;

    SDL_GPUGraphicsPipeline *active_pipe = NULL;
    int active_pass_kind = -1;
    for (uint32_t i = 0; i < batch->run_count; ++i) {
        const GpuSdlBatchRun *run = &batch->runs[i];
        const GpuSdlMesh *mesh = gpu_sdl_scene_resolve_mesh(scene, run->mesh_id);
        if (!mesh || !mesh->vertex_buffer || !mesh->index_buffer || mesh->index_count == 0
            || run->instance_count == 0) {
            continue;
        }
        SDL_GPUGraphicsPipeline *want_pipe
            = (force_cull_none || run->double_sided) ? pipe_none : pipe_back;
        if (want_pipe != active_pipe) {
            SDL_BindGPUGraphicsPipeline(pass, want_pipe);
            active_pipe = want_pipe;
        }
        if ((int)run->pass_kind != active_pass_kind) {
            vs_u.facade_pass = run->pass_kind == GPU_SDL_PASS_FACADE ? 1 : 0;
            SDL_PushGPUVertexUniformData(cmd, 0, &vs_u, sizeof(vs_u));
            CityDrawUniforms draw_u = {
                .ground_pass = run->pass_kind == GPU_SDL_PASS_GROUND ? 1
                    : run->pass_kind == GPU_SDL_PASS_TERRAIN         ? 2
                                                                     : 0,
                .facade_pass = run->pass_kind == GPU_SDL_PASS_FACADE ? 1 : 0,
                .window_pass = run->pass_kind == GPU_SDL_PASS_WINDOW ? 1 : 0,
                .ghost_opacity = run->pass_kind == GPU_SDL_PASS_GHOST ? frame->ghost_opacity : 0.0f,
            };
            SDL_PushGPUFragmentUniformData(cmd, 1, &draw_u, sizeof(draw_u));
            active_pass_kind = (int)run->pass_kind;
        }

        const GpuSdlTexture *tex = gpu_sdl_scene_resolve_texture(scene, run->texture_id);
        SDL_GPUTextureSamplerBinding tex_binds[5] = {
            { .texture = tex->texture,
                .sampler = tex->repeat ? dev->nearest_repeat : dev->nearest_clamp },
            { .texture = near_sh, .sampler = dev->nearest_clamp },
            { .texture = far_sh, .sampler = dev->nearest_clamp },
            { .texture = facade_t, .sampler = dev->nearest_clamp },
            { .texture = light_t, .sampler = dev->nearest_clamp },
        };
        SDL_BindGPUFragmentSamplers(pass, 0, tex_binds, 5);

        SDL_GPUBufferBinding vbufs[2] = {
            { .buffer = mesh->vertex_buffer, .offset = 0 },
            instance_binding(scene, run, base_instance),
        };
        SDL_BindGPUVertexBuffers(pass, 0, vbufs, 2);
        SDL_BindGPUIndexBuffer(pass,
            &(SDL_GPUBufferBinding) { .buffer = mesh->index_buffer, .offset = 0 },
            SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, run->instance_count, 0, 0, 0);

        if (draw_calls) {
            (*draw_calls)++;
        }
        if (instances) {
            *instances += run->instance_count;
        }
        if (triangles) {
            *triangles += (mesh->index_count / 3u) * run->instance_count;
        }
    }
}

bool gpu_sdl_scene_run_shadow_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    SDL_GPUTexture *shadow_tex, BoatMat4 light_vp, SceneBatchPhase phase, uint32_t base_instance,
    GpuSdlSceneStats *stats)
{
    SDL_GPUDepthStencilTargetInfo depth_target = {
        .texture = shadow_tex,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, NULL, 0, &depth_target);
    if (!pass) {
        gpu_sdl_device_set_error(scene->device, "begin shadow render pass");
        return false;
    }

    const GpuSdlInstanceBatch *batch = &scene->batches[phase];
    if (batch->run_count > 0 && scene->instance_buffer) {
        ShadowVsUniforms svs;
        gpu_sdl_mat4_pack_column_major(light_vp, svs.light_view_projection);
        SDL_PushGPUVertexUniformData(cmd, 0, &svs, sizeof(svs));

        SDL_GPUGraphicsPipeline *active_pipe = NULL;
        for (uint32_t i = 0; i < batch->run_count; ++i) {
            const GpuSdlBatchRun *run = &batch->runs[i];
            const GpuSdlMesh *mesh = gpu_sdl_scene_resolve_mesh(scene, run->mesh_id);
            if (!mesh || !mesh->vertex_buffer || !mesh->index_buffer || mesh->index_count == 0
                || run->instance_count == 0) {
                continue;
            }
            SDL_GPUGraphicsPipeline *want_pipe = run->double_sided
                ? scene->shadow_cull_none_pipeline
                : scene->shadow_cull_back_pipeline;
            if (want_pipe != active_pipe) {
                SDL_BindGPUGraphicsPipeline(pass, want_pipe);
                active_pipe = want_pipe;
            }
            SDL_GPUBufferBinding vbufs[2] = {
                { .buffer = mesh->vertex_buffer, .offset = 0 },
                instance_binding(scene, run, base_instance),
            };
            SDL_BindGPUVertexBuffers(pass, 0, vbufs, 2);
            SDL_BindGPUIndexBuffer(pass,
                &(SDL_GPUBufferBinding) { .buffer = mesh->index_buffer, .offset = 0 },
                SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, run->instance_count, 0, 0, 0);
            stats->shadow_draw_calls++;
            stats->shadow_triangles += (mesh->index_count / 3u) * run->instance_count;
        }
    }
    SDL_EndGPURenderPass(pass);
    return true;
}

void gpu_sdl_scene_draw_overcast(GpuSdlScene *scene, SDL_GPURenderPass *pass,
    SDL_GPUCommandBuffer *cmd, bool target_is_hdr, GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    SDL_GPUGraphicsPipeline *ov_pipe
        = target_is_hdr ? scene->overcast_hdr_pipeline : scene->overcast_pipeline;
    if (scene->overcast <= 0.0f || !ov_pipe) {
        return;
    }
    OvercastVsUniforms ovs = { .uv_transform = { 1.0f, 0.0f, 1.0f, 0.0f } };
    BoatColor storm = BOAT_VIEW_STORM_LIGHT;
    OvercastFsUniforms ofs = {
        .tint = { (float)storm.r / 255.0f, (float)storm.g / 255.0f, (float)storm.b / 255.0f,
            scene->overcast },
    };
    SDL_PushGPUVertexUniformData(cmd, 0, &ovs, sizeof(ovs));
    SDL_PushGPUFragmentUniformData(cmd, 0, &ofs, sizeof(ofs));
    SDL_GPUBufferBinding quad_bind = { .buffer = dev->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding white_bind = {
        .texture = scene->white_tex->texture,
        .sampler = dev->nearest_clamp,
    };
    SDL_BindGPUGraphicsPipeline(pass, ov_pipe);
    SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, &white_bind, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    stats->draw_calls++;
    stats->triangles += 2;
}
