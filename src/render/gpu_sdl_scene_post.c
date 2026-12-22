#include "render/gpu_sdl_scene_internal.h"

typedef struct PostFsUniforms {
    float source_texel[4];
    float bloom_params[4];
    float grade_params[4];
    float grade_lift[4];
    float grade_gain[4];
    int32_t post_mode[4];
} PostFsUniforms;

GpuSdlRenderModeResolved gpu_sdl_resolve_render_mode(const GpuSdlRenderModeConfig *cfg)
{
    GpuSdlRenderModeResolved out = { .detail_scale = 1.0f };
    if (!cfg) {
        return out;
    }
    // Match boat_gpu.c precedence: 4x4 AA supersampling is mutually exclusive with HDR and wins
    // when both are requested.
    if (cfg->aa_requested) {
        out.aa_active = true;
        out.hdr_active = false;
        out.rgba8_hdr_fallback = false;
        out.detail_scale = (float)GPU_SDL_AA_SCALE;
        return out;
    }
    if (cfg->hdr_requested) {
        bool can_hdr
            = cfg->rgba16f_supported && cfg->float_blending_supported && !cfg->force_rgba8_fallback;
        out.hdr_active = can_hdr;
        out.rgba8_hdr_fallback = !can_hdr;
    }
    return out;
}

void gpu_sdl_bloom_level_size(
    int logical_width, int logical_height, int level, int *out_width, int *out_height)
{
    int shift = level < 0 ? 1 : level + 1;
    int w = logical_width > 0 ? (logical_width >> shift) : 1;
    int h = logical_height > 0 ? (logical_height >> shift) : 1;
    if (w < 1) {
        w = 1;
    }
    if (h < 1) {
        h = 1;
    }
    if (out_width) {
        *out_width = w;
    }
    if (out_height) {
        *out_height = h;
    }
}

void gpu_sdl_scene_destroy_hdr_targets(GpuSdlScene *scene)
{
    if (!scene || !scene->device || !scene->device->gpu) {
        return;
    }
    SDL_GPUDevice *gpu = scene->device->gpu;
    if (scene->hdr_color_tex) {
        SDL_ReleaseGPUTexture(gpu, scene->hdr_color_tex);
        scene->hdr_color_tex = NULL;
    }
    for (int i = 0; i < GPU_SDL_BLOOM_LEVELS; ++i) {
        if (scene->bloom_tex[i]) {
            SDL_ReleaseGPUTexture(gpu, scene->bloom_tex[i]);
            scene->bloom_tex[i] = NULL;
        }
        scene->bloom_width[i] = 0;
        scene->bloom_height[i] = 0;
    }
    scene->hdr_width = 0;
    scene->hdr_height = 0;
}

bool gpu_sdl_scene_ensure_hdr_targets(GpuSdlScene *scene, int width, int height)
{
    if (!scene || !scene->device || !scene->device->gpu || width <= 0 || height <= 0
        || !scene->hdr_pipelines_ready) {
        return false;
    }
    if (scene->hdr_color_tex && scene->hdr_width == width && scene->hdr_height == height) {
        return true;
    }
    SDL_GPUDevice *gpu = scene->device->gpu;
    SDL_GPUTextureCreateInfo hdr_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *hdr = SDL_CreateGPUTexture(gpu, &hdr_info);
    SDL_GPUTexture *bloom[GPU_SDL_BLOOM_LEVELS] = { 0 };
    int bw[GPU_SDL_BLOOM_LEVELS] = { 0 };
    int bh[GPU_SDL_BLOOM_LEVELS] = { 0 };
    bool ok = hdr != NULL;
    for (int i = 0; ok && i < GPU_SDL_BLOOM_LEVELS; ++i) {
        gpu_sdl_bloom_level_size(width, height, i, &bw[i], &bh[i]);
        SDL_GPUTextureCreateInfo binfo = hdr_info;
        binfo.width = (Uint32)bw[i];
        binfo.height = (Uint32)bh[i];
        bloom[i] = SDL_CreateGPUTexture(gpu, &binfo);
        ok = bloom[i] != NULL;
    }
    gpu_sdl_scene_destroy_hdr_targets(scene);
    if (!ok) {
        if (hdr) {
            SDL_ReleaseGPUTexture(gpu, hdr);
        }
        for (int i = 0; i < GPU_SDL_BLOOM_LEVELS; ++i) {
            if (bloom[i]) {
                SDL_ReleaseGPUTexture(gpu, bloom[i]);
            }
        }
        return false;
    }
    scene->hdr_color_tex = hdr;
    scene->hdr_width = width;
    scene->hdr_height = height;
    for (int i = 0; i < GPU_SDL_BLOOM_LEVELS; ++i) {
        scene->bloom_tex[i] = bloom[i];
        scene->bloom_width[i] = bw[i];
        scene->bloom_height[i] = bh[i];
    }
    return true;
}

void gpu_sdl_scene_destroy_ldr_post_target(GpuSdlScene *scene)
{
    if (!scene || !scene->device || !scene->device->gpu) {
        return;
    }
    if (scene->ldr_post_tex) {
        SDL_ReleaseGPUTexture(scene->device->gpu, scene->ldr_post_tex);
        scene->ldr_post_tex = NULL;
    }
    scene->ldr_post_width = 0;
    scene->ldr_post_height = 0;
}

bool gpu_sdl_scene_ensure_ldr_post_target(GpuSdlScene *scene, int width, int height)
{
    if (!scene || !scene->device || !scene->device->gpu || width <= 0 || height <= 0) {
        return false;
    }
    if (scene->ldr_post_tex && scene->ldr_post_width == width && scene->ldr_post_height == height) {
        return true;
    }
    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = scene->device->color_format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(scene->device->gpu, &info);
    if (!tex) {
        return false;
    }
    gpu_sdl_scene_destroy_ldr_post_target(scene);
    scene->ldr_post_tex = tex;
    scene->ldr_post_width = width;
    scene->ldr_post_height = height;
    return true;
}

void gpu_sdl_scene_destroy_aa_targets(GpuSdlScene *scene)
{
    if (!scene || !scene->device || !scene->device->gpu) {
        return;
    }
    SDL_GPUDevice *gpu = scene->device->gpu;
    if (scene->aa_scene_depth_tex) {
        SDL_ReleaseGPUTexture(gpu, scene->aa_scene_depth_tex);
        scene->aa_scene_depth_tex = NULL;
    }
    if (scene->aa_depth_tex) {
        SDL_ReleaseGPUTexture(gpu, scene->aa_depth_tex);
        scene->aa_depth_tex = NULL;
    }
    if (scene->aa_color_tex) {
        SDL_ReleaseGPUTexture(gpu, scene->aa_color_tex);
        scene->aa_color_tex = NULL;
    }
    scene->aa_width = 0;
    scene->aa_height = 0;
}

bool gpu_sdl_scene_ensure_aa_targets(GpuSdlScene *scene, int logical_width, int logical_height)
{
    if (!scene || !scene->device || !scene->device->gpu || logical_width <= 0 || logical_height <= 0
        || logical_width > 2048 || logical_height > 2048 || !scene->downsample_pipeline) {
        return false;
    }
    int w = logical_width * GPU_SDL_AA_SCALE;
    int h = logical_height * GPU_SDL_AA_SCALE;
    if (scene->aa_color_tex && scene->aa_depth_tex && scene->aa_width == w
        && scene->aa_height == h) {
        return true;
    }
    GpuSdlDevice *dev = scene->device;
    SDL_GPUTextureCreateInfo col_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = dev->color_format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)w,
        .height = (Uint32)h,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *col = SDL_CreateGPUTexture(dev->gpu, &col_info);
    if (!col) {
        return false;
    }
    SDL_GPUTextureUsageFlags dep_usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    if (dev->scene_depth_supported) {
        dep_usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER;
    }
    SDL_GPUTextureCreateInfo dep_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = dev->depth_format,
        .usage = dep_usage,
        .width = (Uint32)w,
        .height = (Uint32)h,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *dep = SDL_CreateGPUTexture(dev->gpu, &dep_info);
    if (!dep) {
        SDL_ReleaseGPUTexture(dev->gpu, col);
        return false;
    }
    SDL_GPUTexture *sdep = NULL;
    if (dev->scene_depth_supported) {
        SDL_GPUTextureCreateInfo sd_info = {
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = dev->depth_format,
            .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
            .width = (Uint32)w,
            .height = (Uint32)h,
            .layer_count_or_depth = 1,
            .num_levels = 1,
            .sample_count = SDL_GPU_SAMPLECOUNT_1,
        };
        sdep = SDL_CreateGPUTexture(dev->gpu, &sd_info);
        if (!sdep) {
            SDL_ReleaseGPUTexture(dev->gpu, dep);
            SDL_ReleaseGPUTexture(dev->gpu, col);
            return false;
        }
    }
    gpu_sdl_scene_destroy_aa_targets(scene);
    scene->aa_color_tex = col;
    scene->aa_depth_tex = dep;
    scene->aa_scene_depth_tex = sdep;
    scene->aa_width = w;
    scene->aa_height = h;
    return true;
}

GpuSdlRenderModeResolved gpu_sdl_scene_resolve_mode(const GpuSdlScene *scene)
{
    GpuSdlRenderModeConfig cfg = {
        .hdr_requested = scene->hdr_requested,
        .aa_requested = scene->aa_requested,
        .rgba16f_supported = scene->device->info.rgba16f_supported && scene->hdr_pipelines_ready,
        .float_blending_supported = scene->wake_stamp != NULL
            && gpu_sdl_wake_stamp_float_blending_supported(scene->wake_stamp),
        .force_rgba8_fallback = scene->force_rgba8_fallback,
    };
    return gpu_sdl_resolve_render_mode(&cfg);
}

static void sync_hdr_aa_targets(GpuSdlScene *scene)
{
    if (!scene || !scene->device) {
        return;
    }
    GpuSdlRenderModeResolved mode = gpu_sdl_scene_resolve_mode(scene);
    if (mode.aa_active) {
        gpu_sdl_scene_destroy_hdr_targets(scene);
        gpu_sdl_scene_destroy_ldr_post_target(scene);
        if (!gpu_sdl_scene_ensure_aa_targets(
                scene, scene->device->logical_width, scene->device->logical_height)) {
            gpu_sdl_scene_destroy_aa_targets(scene);
        }
        return;
    }
    gpu_sdl_scene_destroy_aa_targets(scene);
    if (mode.hdr_active) {
        gpu_sdl_scene_destroy_ldr_post_target(scene);
        if (!gpu_sdl_scene_ensure_hdr_targets(
                scene, scene->device->logical_width, scene->device->logical_height)) {
            gpu_sdl_scene_destroy_hdr_targets(scene);
        }
        return;
    }
    gpu_sdl_scene_destroy_hdr_targets(scene);
    if (!mode.rgba8_hdr_fallback) {
        gpu_sdl_scene_destroy_ldr_post_target(scene);
    }
}

bool gpu_sdl_scene_set_hdr_enabled(GpuSdlScene *scene, bool enabled)
{
    if (!scene || !scene->device) {
        return false;
    }
    scene->hdr_requested = enabled;
    if (scene->device->frame_cmd == NULL) {
        sync_hdr_aa_targets(scene);
    }
    return gpu_sdl_scene_hdr_active(scene);
}

bool gpu_sdl_scene_hdr_enabled(const GpuSdlScene *scene)
{
    return scene != NULL && scene->hdr_requested;
}

bool gpu_sdl_scene_hdr_active(const GpuSdlScene *scene)
{
    if (!scene || !scene->device) {
        return false;
    }
    GpuSdlRenderModeResolved mode = gpu_sdl_scene_resolve_mode(scene);
    return mode.hdr_active && scene->hdr_color_tex != NULL;
}

size_t gpu_sdl_scene_hdr_bytes(const GpuSdlScene *scene)
{
    if (!scene || !scene->hdr_color_tex) {
        return 0;
    }
    size_t bytes = (size_t)scene->hdr_width * (size_t)scene->hdr_height * 8u;
    for (int i = 0; i < GPU_SDL_BLOOM_LEVELS; ++i) {
        bytes += (size_t)scene->bloom_width[i] * (size_t)scene->bloom_height[i] * 8u;
    }
    return bytes;
}

bool gpu_sdl_scene_set_aa_enabled(GpuSdlScene *scene, bool enabled)
{
    if (!scene || !scene->device) {
        return false;
    }
    scene->aa_requested = enabled;
    if (scene->device->frame_cmd == NULL) {
        sync_hdr_aa_targets(scene);
    }
    return gpu_sdl_scene_aa_active(scene);
}

bool gpu_sdl_scene_aa_enabled(const GpuSdlScene *scene)
{
    return scene != NULL && scene->aa_requested;
}

bool gpu_sdl_scene_aa_active(const GpuSdlScene *scene)
{
    if (!scene || !scene->device) {
        return false;
    }
    return scene->aa_requested && scene->aa_color_tex != NULL && scene->aa_depth_tex != NULL
        && scene->downsample_pipeline != NULL;
}

void gpu_sdl_scene_set_grade(GpuSdlScene *scene, WaterfrontGrade grade)
{
    if (scene) {
        scene->grade = grade;
    }
}

WaterfrontGrade gpu_sdl_scene_grade(const GpuSdlScene *scene)
{
    if (!scene) {
        return waterfront_grade(WATERFRONT_DAYLIGHT_DAY);
    }
    return scene->grade;
}

void gpu_sdl_scene_set_bloom_strength(GpuSdlScene *scene, float strength)
{
    if (scene) {
        scene->grade.bloom_strength = strength > 0.0f ? strength : 0.0f;
    }
}

float gpu_sdl_scene_bloom_strength(const GpuSdlScene *scene)
{
    return scene ? scene->grade.bloom_strength : 0.0f;
}

bool gpu_sdl_scene_set_force_rgba8_fallback(GpuSdlScene *scene, bool force)
{
    if (!scene || !scene->device || scene->device->frame_cmd != NULL) {
        return false;
    }
    scene->force_rgba8_fallback = force;
    bool ok = true;
    if (scene->wake_stamp) {
        ok = gpu_sdl_wake_stamp_set_force_rgba8(scene->wake_stamp, force) && ok;
    }
    if (scene->water_history) {
        ok = gpu_sdl_water_history_set_force_rgba8(scene->water_history, force) && ok;
    }
    sync_hdr_aa_targets(scene);
    return ok;
}

static bool run_post_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *dst_tex,
    SDL_GPUGraphicsPipeline *pipeline, SDL_GPUTexture *src_tex, SDL_GPUSampler *src_smp, int src_w,
    int src_h, SDL_GPUTexture *bloom_tex, SDL_GPUSampler *bloom_smp, int mode,
    const WaterfrontGrade *grade, bool additive, GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    SDL_GPUColorTargetInfo target = {
        .texture = dst_tex,
        .load_op = additive ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_DONT_CARE,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &target, 1, NULL);
    if (!pass) {
        gpu_sdl_device_set_error(dev, "begin post render pass");
        return false;
    }

    PostFsUniforms u = {
        .source_texel = { 1.0f / (float)src_w, 1.0f / (float)src_h, 0.0f, 0.0f },
        .bloom_params = { grade->bloom_threshold, grade->bloom_knee, grade->bloom_strength, 0.0f },
        .grade_params = { grade->exposure, grade->contrast, grade->saturation, 0.0f },
        .grade_lift = { grade->lift.x, grade->lift.y, grade->lift.z, 0.0f },
        .grade_gain = { grade->gain.x, grade->gain.y, grade->gain.z, 0.0f },
        .post_mode = { mode, 0, 0, 0 },
    };
    SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));

    SDL_GPUBufferBinding quad_bind = { .buffer = dev->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding tex_binds[2] = {
        { .texture = src_tex, .sampler = src_smp },
        { .texture = bloom_tex ? bloom_tex : scene->white_tex->texture,
            .sampler = bloom_smp ? bloom_smp : dev->linear_clamp },
    };
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, tex_binds, 2);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    if (stats) {
        stats->draw_calls++;
        stats->post_draw_calls++;
        stats->triangles += 2u;
    }
    return true;
}

static bool run_downsample_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    SDL_GPUTexture *dst_tex, SDL_GPUTexture *src_tex, GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    SDL_GPUColorTargetInfo target = {
        .texture = dst_tex,
        .load_op = SDL_GPU_LOADOP_DONT_CARE,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &target, 1, NULL);
    if (!pass) {
        gpu_sdl_device_set_error(dev, "begin downsample render pass");
        return false;
    }
    SDL_GPUBufferBinding quad_bind = { .buffer = dev->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding tex_bind = {
        .texture = src_tex,
        .sampler = dev->nearest_clamp,
    };
    SDL_BindGPUGraphicsPipeline(pass, scene->downsample_pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, &tex_bind, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    if (stats) {
        stats->draw_calls++;
        stats->post_draw_calls++;
        stats->triangles += 2u;
    }
    return true;
}

bool gpu_sdl_scene_run_post_composite(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd, bool use_aa,
    bool use_hdr, bool use_ldr_grade, GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    if (use_aa) {
        return run_downsample_pass(scene, cmd, dev->color_target, scene->aa_color_tex, stats);
    }
    if (use_hdr) {
        WaterfrontGrade grade = scene->grade;
        SDL_GPUTexture *bloom_out = NULL;
        if (grade.bloom_strength > 0.0f) {
            if (!run_post_pass(scene, cmd, scene->bloom_tex[0], scene->post_hdr_replace_pipeline,
                    scene->hdr_color_tex, dev->nearest_clamp, scene->hdr_width, scene->hdr_height,
                    NULL, NULL, 0, &grade, false, stats)) {
                return false;
            }
            for (int i = 1; i < GPU_SDL_BLOOM_LEVELS; ++i) {
                if (!run_post_pass(scene, cmd, scene->bloom_tex[i],
                        scene->post_hdr_replace_pipeline, scene->bloom_tex[i - 1],
                        dev->linear_clamp, scene->bloom_width[i - 1], scene->bloom_height[i - 1],
                        NULL, NULL, 1, &grade, false, stats)) {
                    return false;
                }
            }
            for (int i = GPU_SDL_BLOOM_LEVELS - 1; i > 0; --i) {
                if (!run_post_pass(scene, cmd, scene->bloom_tex[i - 1],
                        scene->post_hdr_add_pipeline, scene->bloom_tex[i], dev->linear_clamp,
                        scene->bloom_width[i], scene->bloom_height[i], NULL, NULL, 2, &grade, true,
                        stats)) {
                    return false;
                }
            }
            bloom_out = scene->bloom_tex[0];
        }
        return run_post_pass(scene, cmd, dev->color_target, scene->post_ldr_pipeline,
            scene->hdr_color_tex, dev->nearest_clamp, scene->hdr_width, scene->hdr_height,
            bloom_out, dev->linear_clamp, 3, &grade, false, stats);
    }
    if (use_ldr_grade) {
        WaterfrontGrade grade = scene->grade;
        grade.bloom_strength = 0.0f;
        return run_post_pass(scene, cmd, dev->color_target, scene->post_ldr_pipeline,
            scene->ldr_post_tex, dev->nearest_clamp, scene->ldr_post_width, scene->ldr_post_height,
            NULL, dev->linear_clamp, 3, &grade, false, stats);
    }
    return true;
}
