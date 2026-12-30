#include "render/gpu_sdl_water_history.h"

#include "core/boat_math.h"
#include "core/boat_water.h"
#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_shaders_gen.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct WaterHistoryVsUniforms {
    float mvp[16];
} WaterHistoryVsUniforms;

typedef struct WaterHistoryFsUniforms {
    float fill_value[4];
    float stamp_rect[4];
    float history_origin[4]; // xy: corner, z: spacing, w: shoreFoam
    int32_t history_params[4]; // x: mode, y: shift_x, z: shift_z, w: step
    int32_t history_counts[4]; // x: sourceCount, y: hullCount, z: rgba8Encode, w: pad
    float foam_coefficients[4];
    float ripple_coefficients[4]; // x: c^2, y: damp, z: limit, w: rainImpulse
    float rain[4];
    float sources[GPU_SDL_WATER_HISTORY_SOURCES][4];
    float hulls[GPU_SDL_WATER_HISTORY_HULLS][4];
    float wave_parameters[BOAT_SWELL_COUNT * 4];
    BoatCoastWindow coast;
} WaterHistoryFsUniforms;

struct GpuSdlWaterHistory {
    GpuSdlDevice *device;

    SDL_GPUGraphicsPipeline *mask_pipeline;
    SDL_GPUGraphicsPipeline *step_rgba16f_pipeline;
    SDL_GPUGraphicsPipeline *step_rgba8_pipeline;

    SDL_GPUBuffer *quad_vb; // 4-vertex float3 fullscreen quad (TRIANGLESTRIP)
    SDL_GPUTexture *states[2];
    SDL_GPUTexture *mask;
    SDL_GPUTextureFormat state_format;

    bool float_targets_ok;
    bool force_rgba8;
    bool valid;
    int current;

    GpuSdlWaterHistoryTuning tuning;
    long long step;
    int origin_x;
    int origin_z;
    int mask_x;
    int mask_z;
    uint64_t content;
    BoatVec2 centre;
    int hull_count;
    BoatVec2 previous_hulls[GPU_SDL_WATER_HISTORY_HULLS];
    double previous_time;

    uint64_t substeps;
    uint64_t resets;
    uint64_t masks;
    int last_substeps;
};

GpuSdlWaterHistoryTuning gpu_sdl_water_history_default_tuning(void)
{
    return (GpuSdlWaterHistoryTuning) {
        .foam_half_life = 1.1f,
        .foam_seed_gain = 1.6f,
        .foam_drift = { -0.15f, -0.2f },
        .ripple_speed = 3.0f,
        .ripple_half_life = 1.6f,
        .ripple_limit = 0.08f,
        .ripple_slope_gain = 4.0f,
        .bow_impulse = 0.0025f,
        .contact_impulse = 0.0012f,
        .rain_rate = 0.05f,
        .rain_impulse = -0.008f,
    };
}

static SDL_GPUGraphicsPipeline *create_history_pipeline(GpuSdlDevice *dev, SDL_GPUShader *vs,
    SDL_GPUShader *fs, SDL_GPUTextureFormat format, uint32_t pitch,
    SDL_GPUPrimitiveType primitive_type)
{
    SDL_GPUVertexBufferDescription vb = {
        .slot = 0,
        .pitch = pitch,
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    SDL_GPUVertexAttribute attr = {
        .location = 0,
        .buffer_slot = 0,
        .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        .offset = 0,
    };
    SDL_GPUColorTargetDescription color_desc = {
        .format = format,
        .blend_state = { .enable_blend = false },
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &vb,
            .num_vertex_buffers = 1,
            .vertex_attributes = &attr,
            .num_vertex_attributes = 1,
        },
        .primitive_type = primitive_type,
        .rasterizer_state = {
            .fill_mode = SDL_GPU_FILLMODE_FILL,
            .cull_mode = SDL_GPU_CULLMODE_NONE,
            .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
        },
        .multisample_state = { .sample_count = SDL_GPU_SAMPLECOUNT_1 },
        .target_info = {
            .color_target_descriptions = &color_desc,
            .num_color_targets = 1,
            .has_depth_stencil_target = false,
        },
    };
    return SDL_CreateGPUGraphicsPipeline(dev->gpu, &info);
}

static void release_state_targets(GpuSdlWaterHistory *history)
{
    GpuSdlDevice *dev = history->device;
    for (int i = 0; i < 2; ++i) {
        if (history->states[i]) {
            SDL_ReleaseGPUTexture(dev->gpu, history->states[i]);
            history->states[i] = NULL;
        }
    }
}

static bool allocate_state_targets(GpuSdlWaterHistory *history)
{
    GpuSdlDevice *dev = history->device;
    release_state_targets(history);
    history->valid = false;
    history->current = 0;

    bool use_rgba16f = history->float_targets_ok && !history->force_rgba8
        && history->step_rgba16f_pipeline != NULL;
    SDL_GPUTextureFormat fmt = use_rgba16f ? SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT
                                           : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = fmt,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = GPU_SDL_WATER_HISTORY_SIZE,
        .height = GPU_SDL_WATER_HISTORY_SIZE,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    for (int i = 0; i < 2; ++i) {
        history->states[i] = SDL_CreateGPUTexture(dev->gpu, &info);
        if (!history->states[i] && use_rgba16f) {
            release_state_targets(history);
            use_rgba16f = false;
            fmt = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            info.format = fmt;
            i = -1;
            continue;
        }
        if (!history->states[i]) {
            release_state_targets(history);
            gpu_sdl_device_set_error(dev, "create water history state target");
            return false;
        }
    }
    history->state_format = fmt;
    return true;
}

static bool create_quad_buffer(GpuSdlWaterHistory *history)
{
    GpuSdlDevice *dev = history->device;
    static const float verts[4][3] = {
        { -1.0f, 1.0f, 0.0f },
        { -1.0f, -1.0f, 0.0f },
        { 1.0f, 1.0f, 0.0f },
        { 1.0f, -1.0f, 0.0f },
    };
    history->quad_vb = SDL_CreateGPUBuffer(dev->gpu,
        &(SDL_GPUBufferCreateInfo) { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = sizeof(verts) });
    if (!history->quad_vb) {
        gpu_sdl_device_set_error(dev, "create water history quad buffer");
        return false;
    }
    SDL_GPUTransferBuffer *up = SDL_CreateGPUTransferBuffer(dev->gpu,
        &(SDL_GPUTransferBufferCreateInfo) {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = sizeof(verts) });
    if (!up) {
        gpu_sdl_device_set_error(dev, "create water history quad upload buffer");
        return false;
    }
    void *mapped = SDL_MapGPUTransferBuffer(dev->gpu, up, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, up);
        gpu_sdl_device_set_error(dev, "map water history quad upload buffer");
        return false;
    }
    memcpy(mapped, verts, sizeof(verts));
    SDL_UnmapGPUTransferBuffer(dev->gpu, up);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev->gpu);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, up);
        gpu_sdl_device_set_error(dev, "acquire water history quad upload cmd");
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUBuffer(copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = up, .offset = 0 },
        &(SDL_GPUBufferRegion) { .buffer = history->quad_vb, .offset = 0, .size = sizeof(verts) },
        false);
    SDL_EndGPUCopyPass(copy);
    bool ok = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(dev->gpu, up);
    if (!ok) {
        gpu_sdl_device_set_error(dev, "submit water history quad upload cmd");
    }
    return ok;
}

GpuSdlWaterHistory *gpu_sdl_water_history_create(
    GpuSdlDevice *device, bool float_targets, bool force_rgba8_fallback)
{
    if (!device || !device->gpu) {
        return NULL;
    }
    GpuSdlWaterHistory *history = calloc(1, sizeof(*history));
    if (!history) {
        return NULL;
    }
    history->device = device;
    history->tuning = gpu_sdl_water_history_default_tuning();
    history->float_targets_ok = float_targets && device->info.rgba16f_supported;
    history->force_rgba8 = force_rgba8_fallback;

    if (!create_quad_buffer(history)) {
        gpu_sdl_water_history_destroy(history);
        return NULL;
    }

    SDL_GPUShader *vs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_WATER_HISTORY_VERT);
    SDL_GPUShader *fs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_WATER_HISTORY_FRAG);
    if (!vs || !fs) {
        if (vs) {
            SDL_ReleaseGPUShader(device->gpu, vs);
        }
        if (fs) {
            SDL_ReleaseGPUShader(device->gpu, fs);
        }
        gpu_sdl_water_history_destroy(history);
        return NULL;
    }

    history->mask_pipeline
        = create_history_pipeline(device, vs, fs, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            sizeof(GpuSdlVertex), SDL_GPU_PRIMITIVETYPE_TRIANGLELIST);
    if (device->info.rgba16f_supported) {
        history->step_rgba16f_pipeline
            = create_history_pipeline(device, vs, fs, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
                3u * sizeof(float), SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP);
    }
    history->step_rgba8_pipeline
        = create_history_pipeline(device, vs, fs, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            3u * sizeof(float), SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP);
    SDL_ReleaseGPUShader(device->gpu, vs);
    SDL_ReleaseGPUShader(device->gpu, fs);

    if (!history->mask_pipeline || !history->step_rgba8_pipeline) {
        gpu_sdl_device_set_error(device, "create water history pipelines");
        gpu_sdl_water_history_destroy(history);
        return NULL;
    }

    SDL_GPUTextureCreateInfo mask_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = GPU_SDL_WATER_HISTORY_SIZE,
        .height = GPU_SDL_WATER_HISTORY_SIZE,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    history->mask = SDL_CreateGPUTexture(device->gpu, &mask_info);
    if (!history->mask) {
        gpu_sdl_device_set_error(device, "create water history shore mask target");
        gpu_sdl_water_history_destroy(history);
        return NULL;
    }

    if (!allocate_state_targets(history)) {
        gpu_sdl_water_history_destroy(history);
        return NULL;
    }
    return history;
}

void gpu_sdl_water_history_destroy(GpuSdlWaterHistory *history)
{
    if (!history) {
        return;
    }
    GpuSdlDevice *dev = history->device;
    if (dev && dev->gpu) {
        release_state_targets(history);
        if (history->mask) {
            SDL_ReleaseGPUTexture(dev->gpu, history->mask);
        }
        if (history->quad_vb) {
            SDL_ReleaseGPUBuffer(dev->gpu, history->quad_vb);
        }
        if (history->mask_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, history->mask_pipeline);
        }
        if (history->step_rgba16f_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, history->step_rgba16f_pipeline);
        }
        if (history->step_rgba8_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, history->step_rgba8_pipeline);
        }
    }
    free(history);
}

void gpu_sdl_water_history_invalidate(GpuSdlWaterHistory *history)
{
    if (history) {
        history->valid = false;
    }
}

bool gpu_sdl_water_history_set_force_rgba8(GpuSdlWaterHistory *history, bool force_rgba8)
{
    if (!history || !history->device || history->device->frame_cmd != NULL) {
        return false;
    }
    if (history->force_rgba8 == force_rgba8) {
        return true;
    }
    history->force_rgba8 = force_rgba8;
    return allocate_state_targets(history);
}

bool gpu_sdl_water_history_is_rgba16f(const GpuSdlWaterHistory *history)
{
    return history && history->states[0] != NULL
        && history->state_format == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
}

bool gpu_sdl_water_history_valid(const GpuSdlWaterHistory *history)
{
    return history && history->valid;
}

float gpu_sdl_water_history_slope_gain(const GpuSdlWaterHistory *history)
{
    return history ? history->tuning.ripple_slope_gain : 0.0f;
}

void gpu_sdl_water_history_rect(const GpuSdlWaterHistory *history, float rect[4])
{
    if (!history || !rect) {
        return;
    }
    float spacing = GPU_SDL_WATER_HISTORY_SPACING;
    rect[0] = (float)history->origin_x * spacing;
    rect[1] = (float)history->origin_z * spacing;
    rect[2] = 1.0f / ((float)GPU_SDL_WATER_HISTORY_SIZE * spacing);
    rect[3] = GPU_SDL_WATER_HISTORY_FADE;
}

void gpu_sdl_water_history_decode_params(
    const GpuSdlWaterHistory *history, float out_offset_scale[2])
{
    if (!out_offset_scale) {
        return;
    }
    if (!history || gpu_sdl_water_history_is_rgba16f(history)) {
        out_offset_scale[0] = 0.0f;
        out_offset_scale[1] = 1.0f;
    } else {
        out_offset_scale[0] = 128.0f / 255.0f;
        out_offset_scale[1] = history->tuning.ripple_limit * (255.0f / 127.0f);
    }
}

int gpu_sdl_water_history_last_substeps(const GpuSdlWaterHistory *history)
{
    return history ? history->last_substeps : 0;
}

static bool clear_states_cmd(GpuSdlWaterHistory *history, SDL_GPUCommandBuffer *cmd)
{
    bool rgba8 = !gpu_sdl_water_history_is_rgba16f(history);
    float zero_h = rgba8 ? (128.0f / 255.0f) : 0.0f;
    for (int i = 0; i < 2; ++i) {
        SDL_GPUColorTargetInfo ct = {
            .texture = history->states[i],
            .clear_color = { 0.0f, zero_h, zero_h, 0.0f },
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
        if (!pass) {
            gpu_sdl_device_set_error(history->device, "clear water history state");
            return false;
        }
        SDL_EndGPURenderPass(pass);
    }
    return true;
}

static bool draw_mask_cmd(GpuSdlWaterHistory *history, SDL_GPUCommandBuffer *cmd,
    const GpuSdlMesh *map_water, SDL_GPUTexture *fallback_tex)
{
    GpuSdlDevice *dev = history->device;
    bool open_all = (!map_water || !map_water->vertex_buffer || !map_water->index_buffer
        || map_water->index_count == 0);
    float clear_val = open_all ? 1.0f : 0.0f;
    SDL_GPUColorTargetInfo ct = {
        .texture = history->mask,
        .clear_color = { clear_val, clear_val, clear_val, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    if (!pass) {
        gpu_sdl_device_set_error(dev, "begin water history shore mask pass");
        return false;
    }

    if (!open_all) {
        WaterHistoryVsUniforms vsu = { 0 };
        BoatMat4 mask_vp = gpu_sdl_water_history_mask_vp(history->origin_x, history->origin_z,
            GPU_SDL_WATER_HISTORY_SIZE, GPU_SDL_WATER_HISTORY_SPACING);
        gpu_sdl_mat4_pack_column_major(mask_vp, vsu.mvp);

        WaterHistoryFsUniforms fsu = {
            .fill_value = { 1.0f, 1.0f, 1.0f, 1.0f },
            .history_params = { 1, 0, 0, 0 },
        };
        SDL_GPUTextureSamplerBinding binds[3] = {
            { .texture = fallback_tex, .sampler = dev->nearest_clamp },
            { .texture = fallback_tex, .sampler = dev->nearest_clamp },
            { .texture = fallback_tex, .sampler = dev->linear_clamp },
        };
        SDL_GPUBufferBinding vbuf = { .buffer = map_water->vertex_buffer, .offset = 0 };
        SDL_GPUBufferBinding ibuf = { .buffer = map_water->index_buffer, .offset = 0 };

        SDL_BindGPUGraphicsPipeline(pass, history->mask_pipeline);
        SDL_BindGPUVertexBuffers(pass, 0, &vbuf, 1);
        SDL_BindGPUIndexBuffer(pass, &ibuf, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_BindGPUFragmentSamplers(pass, 0, binds, 3);
        SDL_PushGPUVertexUniformData(cmd, 0, &vsu, sizeof(vsu));
        SDL_PushGPUFragmentUniformData(cmd, 0, &fsu, sizeof(fsu));
        SDL_DrawGPUIndexedPrimitives(pass, map_water->index_count, 1, 0, 0, 0);
    }

    SDL_EndGPURenderPass(pass);
    history->mask_x = history->origin_x;
    history->mask_z = history->origin_z;
    ++history->masks;
    return true;
}

static int gather_sources(const GpuSdlWaterHistory *history, const GpuSdlWaterHistoryInput *input,
    const BoatVec2 *velocities, long long step, float sources[GPU_SDL_WATER_HISTORY_SOURCES][4])
{
    const GpuSdlWaterHistoryTuning *t = &history->tuning;
    int count = 0;
    for (int i = 0; i < input->hull_count && count + 2 <= GPU_SDL_WATER_HISTORY_SOURCES; ++i) {
        float speed = boat_vec2_len(velocities[i]);
        if (speed < 0.5f) {
            continue;
        }
        BoatVec2 forward = boat_vec2_scale(velocities[i], 1.0f / speed);
        BoatVec2 side = { -forward.y, forward.x };
        float run = input->hulls[i].x * forward.x + input->hulls[i].y * forward.y;
        float impulse
            = t->bow_impulse * fminf(speed / 6.0f, 1.0f) * sinf(2.0f * BOAT_PI * run / 6.0f);
        float reach = input->hulls[i].z + 0.5f;
        for (int s = -1; s <= 1; s += 2) {
            BoatVec2 at = boat_vec2_add(
                boat_vec2_scale(side, (float)s * reach), boat_vec2_scale(forward, 0.5f));
            sources[count][0] = input->hulls[i].x + at.x;
            sources[count][1] = input->hulls[i].y + at.y;
            sources[count][2] = 0.9f;
            sources[count][3] = impulse;
            ++count;
        }
    }
    for (int i = 0; i < input->contact_count && count < GPU_SDL_WATER_HISTORY_SOURCES; ++i) {
        float phase = 2.0f * BOAT_PI * (float)((step + 7LL * i) % 45LL) / 45.0f;
        sources[count][0] = input->contacts[i].x;
        sources[count][1] = input->contacts[i].y;
        sources[count][2] = 0.6f;
        sources[count][3] = t->contact_impulse * sinf(phase);
        ++count;
    }
    return count;
}

static bool substep_cmd(GpuSdlWaterHistory *history, SDL_GPUCommandBuffer *cmd,
    const GpuSdlWaterHistoryInput *input, int shift_x, int shift_z,
    const float sources[GPU_SDL_WATER_HISTORY_SOURCES][4], int source_count,
    SDL_GPUTexture *fallback_tex)
{
    GpuSdlDevice *dev = history->device;
    const GpuSdlWaterHistoryTuning *t = &history->tuning;
    bool rgba16f = gpu_sdl_water_history_is_rgba16f(history);
    SDL_GPUGraphicsPipeline *pipe
        = rgba16f ? history->step_rgba16f_pipeline : history->step_rgba8_pipeline;
    int next = 1 - history->current;

    SDL_GPUColorTargetInfo ct = {
        .texture = history->states[next],
        .load_op = SDL_GPU_LOADOP_DONT_CARE,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    if (!pass) {
        gpu_sdl_device_set_error(dev, "begin water history substep pass");
        return false;
    }

    WaterHistoryVsUniforms vsu = { 0 };
    gpu_sdl_mat4_pack_column_major(boat_mat4_identity(), vsu.mvp);

    float dt = 1.0f / (float)GPU_SDL_WATER_HISTORY_HZ;
    float spacing = GPU_SDL_WATER_HISTORY_SPACING;
    WaterHistoryFsUniforms fsu = { 0 };
    SDL_GPUTexture *stamp_tex = fallback_tex;
    if (input->stamp && gpu_sdl_wake_stamp_valid(input->stamp)) {
        SDL_GPUTexture *st = gpu_sdl_wake_stamp_field_texture(input->stamp);
        if (st) {
            stamp_tex = st;
            gpu_sdl_wake_stamp_rect(input->stamp, fsu.stamp_rect);
        }
    }
    double substep_time = (double)history->step / GPU_SDL_WATER_HISTORY_HZ;
    BoatWater swell_water = {
        .swell_scale = input->swell_scale,
        .coast = input->coast,
        .coast_next = input->coast_next,
        .coast_blend = input->coast_blend,
        .swell_wind = input->swell_wind,
    };
    if (input->coast || input->coast_next)
        boat_water_coast_window(&fsu.coast, &swell_water, input->centre, substep_time);
    BoatVec2 drift = t->foam_drift;
    if (input->swell_scale > 0) {
        float render_angles[3];
        boat_water_swell_water_uniforms(&swell_water, substep_time, fsu.wave_parameters);
        boat_water_swell_wind(&swell_water, substep_time, render_angles);
        fsu.coast.rect[3] = render_angles[2];
        // fill_value is unused in step mode (historyParams.x == 0); carry unwrapped wind angles.
        fsu.fill_value[0] = render_angles[0];
        fsu.fill_value[1] = render_angles[1];
        float default_angle = atan2f(-0.32f, -0.27f);
        float rot = render_angles[2] - default_angle;
        float cs = cosf(rot), sn = sinf(rot);
        drift = (BoatVec2) { cs * t->foam_drift.x - sn * t->foam_drift.y,
            sn * t->foam_drift.x + cs * t->foam_drift.y };
    }
    fsu.history_origin[0] = (float)history->origin_x * spacing;
    fsu.history_origin[1] = (float)history->origin_z * spacing;
    fsu.history_origin[2] = spacing;
    fsu.history_origin[3] = input->shore_foam;

    fsu.history_params[0] = 0;
    fsu.history_params[1] = shift_x;
    fsu.history_params[2] = shift_z;
    fsu.history_params[3] = (int32_t)(history->step & 0x7fffffffLL);

    fsu.history_counts[0] = source_count;
    fsu.history_counts[1] = input->hull_count;
    fsu.history_counts[2] = rgba16f ? 0 : 1;

    fsu.foam_coefficients[0] = powf(0.5f, dt / fmaxf(t->foam_half_life, dt));
    fsu.foam_coefficients[1] = t->foam_seed_gain;
    fsu.foam_coefficients[2] = drift.x * dt / spacing;
    fsu.foam_coefficients[3] = drift.y * dt / spacing;

    float courant = t->ripple_speed * dt / spacing;
    fsu.ripple_coefficients[0] = courant * courant;
    fsu.ripple_coefficients[1] = powf(0.5f, 0.5f * dt / fmaxf(t->ripple_half_life, dt));
    fsu.ripple_coefficients[2] = t->ripple_limit;
    fsu.ripple_coefficients[3] = t->rain_impulse;

    float rain_grown = fminf(fmaxf(input->rain[3], 0.0f), 1.0f);
    float chance = rain_grown * t->rain_rate * spacing * spacing * dt;
    fsu.rain[0] = input->rain[0];
    fsu.rain[1] = input->rain[1];
    fsu.rain[2] = input->rain[2];
    fsu.rain[3] = input->rain[3] > 0.0f ? chance : 0.0f;

    for (int i = 0; i < source_count && i < GPU_SDL_WATER_HISTORY_SOURCES; ++i) {
        fsu.sources[i][0] = sources[i][0];
        fsu.sources[i][1] = sources[i][1];
        fsu.sources[i][2] = sources[i][2];
        fsu.sources[i][3] = sources[i][3];
    }
    for (int i = 0; i < input->hull_count && i < GPU_SDL_WATER_HISTORY_HULLS; ++i) {
        fsu.hulls[i][0] = input->hulls[i].x;
        fsu.hulls[i][1] = input->hulls[i].y;
        fsu.hulls[i][2] = input->hulls[i].z;
        fsu.hulls[i][3] = 0.0f;
    }

    SDL_GPUTextureSamplerBinding binds[3] = {
        { .texture = history->states[history->current], .sampler = dev->nearest_clamp },
        { .texture = history->mask, .sampler = dev->nearest_clamp },
        { .texture = stamp_tex, .sampler = dev->linear_clamp },
    };
    SDL_GPUBufferBinding vbuf = { .buffer = history->quad_vb, .offset = 0 };

    SDL_BindGPUGraphicsPipeline(pass, pipe);
    SDL_BindGPUVertexBuffers(pass, 0, &vbuf, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, binds, 3);
    SDL_PushGPUVertexUniformData(cmd, 0, &vsu, sizeof(vsu));
    SDL_PushGPUFragmentUniformData(cmd, 0, &fsu, sizeof(fsu));
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);

    SDL_EndGPURenderPass(pass);
    history->current = next;
    ++history->substeps;
    return true;
}

int gpu_sdl_water_history_advance_cmd(GpuSdlWaterHistory *history, SDL_GPUCommandBuffer *cmd,
    const GpuSdlWaterHistoryInput *input, SDL_GPUTexture *fallback_tex)
{
    if (!history || !cmd || !input || !history->states[0] || !history->mask) {
        return 0;
    }
    history->last_substeps = 0;
    const int hz = GPU_SDL_WATER_HISTORY_HZ;
    long long target = (long long)floor(input->time * (double)hz + 1e-4);

    GpuSdlWaterHistoryInput clamped = *input;
    if (clamped.hull_count < 0) {
        clamped.hull_count = 0;
    } else if (clamped.hull_count > GPU_SDL_WATER_HISTORY_HULLS) {
        clamped.hull_count = GPU_SDL_WATER_HISTORY_HULLS;
    }
    if (clamped.contact_count < 0) {
        clamped.contact_count = 0;
    } else if (clamped.contact_count > GPU_SDL_WATER_HISTORY_CONTACTS) {
        clamped.contact_count = GPU_SDL_WATER_HISTORY_CONTACTS;
    }

    bool reset = !history->valid || input->content != history->content || target < history->step
        || target - history->step > (long long)(GPU_SDL_WATER_HISTORY_JUMP * (double)hz)
        || boat_vec2_dist(input->centre, history->centre) > GPU_SDL_WATER_HISTORY_TELEPORT
        || clamped.hull_count != history->hull_count;

    BoatVec2 velocities[GPU_SDL_WATER_HISTORY_HULLS] = { 0 };
    int steps = 0;
    int shift_x = 0;
    int shift_z = 0;

    if (reset) {
        history->valid = true;
        history->content = input->content;
        history->step = target - GPU_SDL_WATER_HISTORY_PREROLL;
        steps = GPU_SDL_WATER_HISTORY_PREROLL;
        gpu_sdl_water_history_origin(input->centre, GPU_SDL_WATER_HISTORY_SIZE,
            GPU_SDL_WATER_HISTORY_SPACING, GPU_SDL_WATER_HISTORY_BLOCK, &history->origin_x,
            &history->origin_z);
        if (!clear_states_cmd(history, cmd)) {
            return -1;
        }
        history->current = 0;
        if (!draw_mask_cmd(history, cmd, clamped.map_water, fallback_tex)) {
            return -1;
        }
        ++history->resets;
    } else {
        long long behind = target - history->step;
        if (behind == 0) {
            return 0;
        }
        steps = behind < GPU_SDL_WATER_HISTORY_CATCH_UP ? (int)behind
                                                        : GPU_SDL_WATER_HISTORY_CATCH_UP;
        history->step = target - steps;
        double elapsed = input->time - history->previous_time;
        for (int i = 0; i < clamped.hull_count && elapsed > 0.0; ++i) {
            BoatVec2 now = { clamped.hulls[i].x, clamped.hulls[i].y };
            velocities[i] = boat_vec2_scale(
                boat_vec2_sub(now, history->previous_hulls[i]), (float)(1.0 / elapsed));
        }
        int old_x = history->origin_x;
        int old_z = history->origin_z;
        gpu_sdl_water_history_origin(input->centre, GPU_SDL_WATER_HISTORY_SIZE,
            GPU_SDL_WATER_HISTORY_SPACING, GPU_SDL_WATER_HISTORY_BLOCK, &history->origin_x,
            &history->origin_z);
        shift_x = history->origin_x - old_x;
        shift_z = history->origin_z - old_z;
        if (history->origin_x != history->mask_x || history->origin_z != history->mask_z) {
            if (!draw_mask_cmd(history, cmd, clamped.map_water, fallback_tex)) {
                return -1;
            }
        }
    }

    history->centre = input->centre;
    history->hull_count = clamped.hull_count;
    for (int i = 0; i < clamped.hull_count; ++i) {
        history->previous_hulls[i] = (BoatVec2) { clamped.hulls[i].x, clamped.hulls[i].y };
    }
    history->previous_time = input->time;

    float sources[GPU_SDL_WATER_HISTORY_SOURCES][4];
    for (int s = 0; s < steps; ++s) {
        ++history->step;
        int count = gather_sources(history, &clamped, velocities, history->step, sources);
        if (!substep_cmd(history, cmd, &clamped, s == 0 ? shift_x : 0, s == 0 ? shift_z : 0,
                sources, count, fallback_tex)) {
            return -1;
        }
    }
    history->last_substeps = steps;
    return steps;
}

SDL_GPUTexture *gpu_sdl_water_history_texture(const GpuSdlWaterHistory *history)
{
    return history ? history->states[history->current] : NULL;
}
