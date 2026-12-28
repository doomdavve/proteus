#include "render/gpu_sdl_device.h"

#include "platform/sdl_shell.h"
#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_shaders_gen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct PresentVsUniforms {
    float uv_transform[4];
} PresentVsUniforms;

typedef struct PresentFsUniforms {
    float tint[4];
} PresentFsUniforms;

static void write_error_buf(char *buf, size_t size, const char *context, const char *detail)
{
    if (!buf || size == 0) {
        return;
    }
    if (detail && detail[0] != '\0') {
        snprintf(buf, size, "%s: %s", context, detail);
    } else {
        snprintf(buf, size, "%s", context);
    }
}

void gpu_sdl_device_set_error(GpuSdlDevice *device, const char *context)
{
    if (!device) {
        return;
    }
    const char *sdl_err = SDL_GetError();
    write_error_buf(device->error, sizeof(device->error), context, sdl_err);
}

static bool join_shader_path(
    char *out, size_t out_size, const char *dir, const char *subdir, const char *filename)
{
    if (!out || out_size == 0 || !filename || !filename[0]) {
        return false;
    }
    int n = 0;
    if (dir && dir[0] != '\0') {
        size_t dlen = strlen(dir);
        bool has_sep = (dir[dlen - 1u] == '/' || dir[dlen - 1u] == '\\');
        if (subdir && subdir[0] != '\0') {
            n = snprintf(out, out_size, has_sep ? "%s%s/%s" : "%s/%s/%s", dir, subdir, filename);
        } else {
            n = snprintf(out, out_size, has_sep ? "%s%s" : "%s/%s", dir, filename);
        }
    } else if (subdir && subdir[0] != '\0') {
        n = snprintf(out, out_size, "%s/%s", subdir, filename);
    } else {
        n = snprintf(out, out_size, "%s", filename);
    }
    return n > 0 && (size_t)n < out_size;
}

static void *try_load_shader_path(
    GpuSdlDevice *device, const char *path, size_t *out_size, bool *out_fatal)
{
    SDL_PathInfo pinfo = { 0 };
    if (!SDL_GetPathInfo(path, &pinfo) || pinfo.type != SDL_PATHTYPE_FILE) {
        return NULL;
    }
    size_t file_size = 0;
    void *data = SDL_LoadFile(path, &file_size);
    if (!data) {
        gpu_sdl_device_set_error(device, path);
        *out_fatal = true;
        return NULL;
    }
    if (file_size == 0) {
        SDL_free(data);
        write_error_buf(device->error, sizeof(device->error), "empty shader file", path);
        *out_fatal = true;
        return NULL;
    }
    *out_size = file_size;
    return data;
}

static void *load_shader_binary(GpuSdlDevice *device, const char *filename, size_t *out_size)
{
    if (!device || !filename || !filename[0] || !out_size) {
        return NULL;
    }
    *out_size = 0;

    char candidate[4096];
    bool fatal = false;

    if (device->shader_dir && device->shader_dir[0] != '\0'
        && join_shader_path(candidate, sizeof(candidate), device->shader_dir, NULL, filename)) {
        void *data = try_load_shader_path(device, candidate, out_size, &fatal);
        if (data || fatal) {
            return data;
        }
    }

    const char *asset_dir = getenv("PROTEUS_ASSET_DIR");
    if (asset_dir && asset_dir[0] != '\0'
        && join_shader_path(
            candidate, sizeof(candidate), asset_dir, "shaders/sdl/generated", filename)) {
        void *data = try_load_shader_path(device, candidate, out_size, &fatal);
        if (data || fatal) {
            return data;
        }
    }

    if (join_shader_path(
            candidate, sizeof(candidate), NULL, "assets/shaders/sdl/generated", filename)) {
        void *data = try_load_shader_path(device, candidate, out_size, &fatal);
        if (data || fatal) {
            return data;
        }
    }

    const char *base_path = SDL_GetBasePath();
    if (base_path && base_path[0] != '\0') {
        static const char *const base_subdirs[3] = {
            "assets/shaders/sdl/generated",
            "../Resources/assets/shaders/sdl/generated",
            "../assets/shaders/sdl/generated",
        };
        for (size_t i = 0; i < 3; ++i) {
            if (join_shader_path(
                    candidate, sizeof(candidate), base_path, base_subdirs[i], filename)) {
                void *data = try_load_shader_path(device, candidate, out_size, &fatal);
                if (data || fatal) {
                    return data;
                }
            }
        }
    }

    write_error_buf(device->error, sizeof(device->error),
        "compiled SDL shader not found in asset search paths", filename);
    return NULL;
}

SDL_GPUShader *gpu_sdl_create_shader_bundle(GpuSdlDevice *device, GpuSdlShaderId id)
{
    if (!device || !device->gpu) {
        return NULL;
    }
    const GpuSdlShaderBundleMeta *meta = gpu_sdl_shader_bundle_meta(id);
    if (!meta) {
        write_error_buf(device->error, sizeof(device->error), "invalid shader bundle ID", "");
        return NULL;
    }

    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
    const char *filename = NULL;
    const char *entrypoint = NULL;

    if ((device->info.shader_formats & GPU_SDL_SHADER_MSL) != 0 && meta->msl_file
        && meta->msl_size > 0) {
        format = SDL_GPU_SHADERFORMAT_MSL;
        filename = meta->msl_file;
        entrypoint = meta->msl_entrypoint;
    } else if ((device->info.shader_formats & GPU_SDL_SHADER_SPIRV) != 0 && meta->spirv_file
        && meta->spirv_size > 0) {
        format = SDL_GPU_SHADERFORMAT_SPIRV;
        filename = meta->spirv_file;
        entrypoint = meta->spirv_entrypoint;
    } else if ((device->info.shader_formats & GPU_SDL_SHADER_DXIL) != 0 && meta->dxil_file
        && meta->dxil_size > 0) {
        format = SDL_GPU_SHADERFORMAT_DXIL;
        filename = meta->dxil_file;
        entrypoint = meta->dxil_entrypoint;
    } else if ((device->info.shader_formats & GPU_SDL_SHADER_WGSL) != 0 && meta->wgsl_file
        && meta->wgsl_size > 0) {
        format = SDL_GPU_SHADERFORMAT_WGSL;
        filename = meta->wgsl_file;
        entrypoint = meta->wgsl_entrypoint;
    } else {
        write_error_buf(device->error, sizeof(device->error),
            "no compatible shader payload in bundle for device", meta->name);
        return NULL;
    }

    size_t code_size = 0;
    void *code = load_shader_binary(device, filename, &code_size);
    if (!code) {
        return NULL;
    }

    SDL_GPUShaderCreateInfo info = {
        .code_size = code_size,
        .code = (const Uint8 *)code,
        .entrypoint = entrypoint,
        .format = format,
        .stage = meta->stage == GPU_SDL_STAGE_VERTEX ? SDL_GPU_SHADERSTAGE_VERTEX
                                                     : SDL_GPU_SHADERSTAGE_FRAGMENT,
        .num_samplers = meta->num_samplers,
        .num_storage_textures = meta->num_storage_textures,
        .num_storage_buffers = meta->num_storage_buffers,
        .num_uniform_buffers = meta->num_uniform_buffers,
    };
    SDL_GPUShader *shader = SDL_CreateGPUShader(device->gpu, &info);
    SDL_free(code);
    if (!shader) {
        gpu_sdl_device_set_error(device, meta->name);
    }
    return shader;
}

static bool create_offscreen_targets(GpuSdlDevice *device, int width, int height)
{
    SDL_GPUTextureCreateInfo color_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = device->color_format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *color = SDL_CreateGPUTexture(device->gpu, &color_info);
    if (!color) {
        gpu_sdl_device_set_error(device, "create offscreen color target");
        return false;
    }

    SDL_GPUTextureUsageFlags depth_usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    if (device->scene_depth_supported) {
        depth_usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER;
    }
    SDL_GPUTextureCreateInfo depth_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = device->depth_format,
        .usage = depth_usage,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *depth = SDL_CreateGPUTexture(device->gpu, &depth_info);
    if (!depth) {
        SDL_ReleaseGPUTexture(device->gpu, color);
        gpu_sdl_device_set_error(device, "create offscreen depth target");
        return false;
    }

    SDL_GPUTexture *scene_depth = NULL;
    if (device->scene_depth_supported) {
        SDL_GPUTextureCreateInfo sd_info = {
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = device->depth_format,
            .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
            .width = (Uint32)width,
            .height = (Uint32)height,
            .layer_count_or_depth = 1,
            .num_levels = 1,
            .sample_count = SDL_GPU_SAMPLECOUNT_1,
        };
        scene_depth = SDL_CreateGPUTexture(device->gpu, &sd_info);
        if (!scene_depth) {
            SDL_ReleaseGPUTexture(device->gpu, depth);
            SDL_ReleaseGPUTexture(device->gpu, color);
            gpu_sdl_device_set_error(device, "create scene depth copy texture");
            return false;
        }
    }

    if (device->color_target) {
        SDL_ReleaseGPUTexture(device->gpu, device->color_target);
    }
    if (device->depth_target) {
        SDL_ReleaseGPUTexture(device->gpu, device->depth_target);
    }
    if (device->scene_depth) {
        SDL_ReleaseGPUTexture(device->gpu, device->scene_depth);
    }
    device->color_target = color;
    device->depth_target = depth;
    device->scene_depth = scene_depth;
    device->logical_width = width;
    device->logical_height = height;
    return true;
}

static bool create_quad_and_present_pipeline(GpuSdlDevice *device)
{
    static const float quad_vertices[4][4] = {
        { -1.0f, 1.0f, 0.0f, 0.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 0.0f },
        { 1.0f, -1.0f, 1.0f, 1.0f },
    };

    SDL_GPUBufferCreateInfo buf_info = {
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size = sizeof(quad_vertices),
    };
    device->quad_buffer = SDL_CreateGPUBuffer(device->gpu, &buf_info);
    if (!device->quad_buffer) {
        gpu_sdl_device_set_error(device, "create fullscreen quad buffer");
        return false;
    }

    SDL_GPUTransferBufferCreateInfo up_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = sizeof(quad_vertices),
    };
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device->gpu, &up_info);
    if (!upload) {
        gpu_sdl_device_set_error(device, "create quad upload buffer");
        return false;
    }
    void *mapped = SDL_MapGPUTransferBuffer(device->gpu, upload, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "map quad upload buffer");
        return false;
    }
    memcpy(mapped, quad_vertices, sizeof(quad_vertices));
    SDL_UnmapGPUTransferBuffer(device->gpu, upload);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "acquire quad upload command buffer");
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUBuffer(copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = upload, .offset = 0 },
        &(SDL_GPUBufferRegion) {
            .buffer = device->quad_buffer, .offset = 0, .size = sizeof(quad_vertices) },
        false);
    SDL_EndGPUCopyPass(copy);
    bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
    if (!submitted) {
        gpu_sdl_device_set_error(device, "submit quad upload command buffer");
        return false;
    }

    SDL_GPUShader *vs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_PRESENT_VERT);
    if (!vs) {
        return false;
    }
    SDL_GPUShader *fs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_PRESENT_FRAG);
    if (!fs) {
        SDL_ReleaseGPUShader(device->gpu, vs);
        return false;
    }

    static const SDL_GPUVertexBufferDescription vb = {
        .slot = 0,
        .pitch = 4 * sizeof(float),
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    static const SDL_GPUVertexAttribute attrs[2] = {
        {
            .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = 0,
        },
        {
            .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = 2 * sizeof(float),
        },
    };
    SDL_GPUColorTargetDescription color_target = {
        .format = device->swapchain_format,
    };
    SDL_GPUGraphicsPipelineCreateInfo pipe_info = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &vb,
            .num_vertex_buffers = 1,
            .vertex_attributes = attrs,
            .num_vertex_attributes = 2,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .rasterizer_state = {
            .fill_mode = SDL_GPU_FILLMODE_FILL,
            .cull_mode = SDL_GPU_CULLMODE_NONE,
            .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
        },
        .multisample_state = { .sample_count = SDL_GPU_SAMPLECOUNT_1 },
        .target_info = {
            .color_target_descriptions = &color_target,
            .num_color_targets = 1,
        },
    };
    device->present_pipeline = SDL_CreateGPUGraphicsPipeline(device->gpu, &pipe_info);
    SDL_ReleaseGPUShader(device->gpu, vs);
    SDL_ReleaseGPUShader(device->gpu, fs);
    if (!device->present_pipeline) {
        gpu_sdl_device_set_error(device, "create presentation pipeline");
        return false;
    }
    return true;
}

GpuSdlDevice *gpu_sdl_device_create(
    ProteusSdlShell *shell, const GpuSdlDeviceConfig *config, char *error_buf, size_t error_size)
{
    SDL_Window *window = proteus_sdl_shell_window(shell);
    if (!window) {
        write_error_buf(error_buf, error_size, "SDL shell has no open window", "");
        return NULL;
    }

    GpuSdlDeviceConfig cfg = config ? *config : (GpuSdlDeviceConfig) { 0 };
    if (cfg.logical_width <= 0) {
        cfg.logical_width = GPU_SDL_DEFAULT_WIDTH;
    }
    if (cfg.logical_height <= 0) {
        cfg.logical_height = GPU_SDL_DEFAULT_HEIGHT;
    }

    GpuSdlDevice *device = calloc(1, sizeof(*device));
    if (!device) {
        write_error_buf(error_buf, error_size, "out of memory allocating GpuSdlDevice", "");
        return NULL;
    }
    device->window = window;
    device->present_flip_x = cfg.present_flip_x;
    if (cfg.shader_dir && cfg.shader_dir[0] != '\0') {
        size_t len = strlen(cfg.shader_dir);
        device->shader_dir = malloc(len + 1u);
        if (!device->shader_dir) {
            write_error_buf(error_buf, error_size, "out of memory copying shader_dir", "");
            free(device);
            return NULL;
        }
        memcpy(device->shader_dir, cfg.shader_dir, len + 1u);
    }

    SDL_GPUShaderFormat requested_formats = SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV
        | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_WGSL;
    device->gpu = SDL_CreateGPUDevice(requested_formats, cfg.debug_mode, NULL);
    if (!device->gpu) {
        write_error_buf(error_buf, error_size, "SDL_CreateGPUDevice", SDL_GetError());
        free(device->shader_dir);
        free(device);
        return NULL;
    }

    if (!SDL_ClaimWindowForGPUDevice(device->gpu, window)) {
        write_error_buf(error_buf, error_size, "SDL_ClaimWindowForGPUDevice", SDL_GetError());
        SDL_DestroyGPUDevice(device->gpu);
        free(device->shader_dir);
        free(device);
        return NULL;
    }

    const char *driver = SDL_GetGPUDeviceDriver(device->gpu);
    if (driver) {
        snprintf(device->info.driver, sizeof(device->info.driver), "%s", driver);
    }
    // SDL waits for a frame when this many submissions are unfinished. Firefox can report finished
    // work as late as 100 ms, and with SDL's default of two that wait then stops every frame.
    if (strcmp(device->info.driver, "webgpu") == 0) {
        (void)SDL_SetGPUAllowedFramesInFlight(device->gpu, 3);
    }
    SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device->gpu);
    const char *dev_name = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown");
    if (dev_name) {
        snprintf(device->info.device_name, sizeof(device->info.device_name), "%s", dev_name);
    }
    SDL_GPUShaderFormat supported = SDL_GetGPUShaderFormats(device->gpu);
    if (supported & SDL_GPU_SHADERFORMAT_MSL) {
        device->info.shader_formats |= GPU_SDL_SHADER_MSL;
    }
    if (supported & SDL_GPU_SHADERFORMAT_SPIRV) {
        device->info.shader_formats |= GPU_SDL_SHADER_SPIRV;
    }
    if (supported & SDL_GPU_SHADERFORMAT_DXIL) {
        device->info.shader_formats |= GPU_SDL_SHADER_DXIL;
    }
    if (supported & SDL_GPU_SHADERFORMAT_WGSL) {
        device->info.shader_formats |= GPU_SDL_SHADER_WGSL;
    }

    device->color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    device->swapchain_format = SDL_GetGPUSwapchainTextureFormat(device->gpu, window);
    device->info.depth32_supported
        = SDL_GPUTextureSupportsFormat(device->gpu, SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
            SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
    bool d32_sampled = SDL_GPUTextureSupportsFormat(device->gpu, SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
        SDL_GPU_TEXTURETYPE_2D,
        SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    bool d24_sampled = SDL_GPUTextureSupportsFormat(device->gpu, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
        SDL_GPU_TEXTURETYPE_2D,
        SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (d32_sampled) {
        device->depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
        device->shadow_depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
        device->scene_depth_supported = true;
    } else if (d24_sampled) {
        device->depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
        device->shadow_depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
        device->scene_depth_supported = true;
    } else if (device->info.depth32_supported) {
        device->depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
        device->shadow_depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
        device->scene_depth_supported = false;
    } else if (SDL_GPUTextureSupportsFormat(device->gpu, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
                   SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
        device->depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
        device->shadow_depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
        device->scene_depth_supported = false;
    } else {
        write_error_buf(
            error_buf, error_size, "no supported depth format (D32_FLOAT/D24_UNORM)", "");
        gpu_sdl_device_destroy(device);
        return NULL;
    }
    device->info.scene_depth_supported = device->scene_depth_supported;
    device->info.rgba16f_supported = SDL_GPUTextureSupportsFormat(device->gpu,
        SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, SDL_GPU_TEXTURETYPE_2D,
        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    device->info.rgba32f_supported
        = SDL_GPUTextureSupportsFormat(device->gpu, SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT,
            SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    device->info.immediate_present_supported
        = SDL_WindowSupportsGPUPresentMode(device->gpu, window, SDL_GPU_PRESENTMODE_IMMEDIATE);

    SDL_GPUSamplerCreateInfo clamp_info = {
        .min_filter = SDL_GPU_FILTER_NEAREST,
        .mag_filter = SDL_GPU_FILTER_NEAREST,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    };
    device->nearest_clamp = SDL_CreateGPUSampler(device->gpu, &clamp_info);
    if (!device->nearest_clamp) {
        write_error_buf(error_buf, error_size, "create nearest clamp sampler", SDL_GetError());
        gpu_sdl_device_destroy(device);
        return NULL;
    }

    SDL_GPUSamplerCreateInfo repeat_info = clamp_info;
    repeat_info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    repeat_info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    repeat_info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    device->nearest_repeat = SDL_CreateGPUSampler(device->gpu, &repeat_info);
    if (!device->nearest_repeat) {
        write_error_buf(error_buf, error_size, "create nearest repeat sampler", SDL_GetError());
        gpu_sdl_device_destroy(device);
        return NULL;
    }

    SDL_GPUSamplerCreateInfo linear_clamp_info = {
        .min_filter = SDL_GPU_FILTER_LINEAR,
        .mag_filter = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    };
    device->linear_clamp = SDL_CreateGPUSampler(device->gpu, &linear_clamp_info);
    if (!device->linear_clamp) {
        write_error_buf(error_buf, error_size, "create linear clamp sampler", SDL_GetError());
        gpu_sdl_device_destroy(device);
        return NULL;
    }

    SDL_GPUSamplerCreateInfo trilinear_repeat_info = {
        .min_filter = SDL_GPU_FILTER_LINEAR,
        .mag_filter = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .min_lod = 0.0f,
        .max_lod = 16.0f,
    };
    device->trilinear_repeat = SDL_CreateGPUSampler(device->gpu, &trilinear_repeat_info);
    if (!device->trilinear_repeat) {
        write_error_buf(error_buf, error_size, "create trilinear repeat sampler", SDL_GetError());
        gpu_sdl_device_destroy(device);
        return NULL;
    }

    if (!create_offscreen_targets(device, cfg.logical_width, cfg.logical_height)
        || !create_quad_and_present_pipeline(device)) {
        write_error_buf(error_buf, error_size, device->error, "");
        gpu_sdl_device_destroy(device);
        return NULL;
    }
    return device;
}

void gpu_sdl_device_destroy(GpuSdlDevice *device)
{
    if (!device) {
        return;
    }
    if (device->gpu) {
        if (device->frame_cmd) {
            (void)SDL_SubmitGPUCommandBuffer(device->frame_cmd);
            device->frame_cmd = NULL;
        }
        if (device->download_buffer) {
            SDL_ReleaseGPUTransferBuffer(device->gpu, device->download_buffer);
        }
        if (device->present_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(device->gpu, device->present_pipeline);
        }
        if (device->quad_buffer) {
            SDL_ReleaseGPUBuffer(device->gpu, device->quad_buffer);
        }
        if (device->trilinear_repeat) {
            SDL_ReleaseGPUSampler(device->gpu, device->trilinear_repeat);
        }
        if (device->linear_clamp) {
            SDL_ReleaseGPUSampler(device->gpu, device->linear_clamp);
        }
        if (device->nearest_repeat) {
            SDL_ReleaseGPUSampler(device->gpu, device->nearest_repeat);
        }
        if (device->nearest_clamp) {
            SDL_ReleaseGPUSampler(device->gpu, device->nearest_clamp);
        }
        if (device->scene_depth) {
            SDL_ReleaseGPUTexture(device->gpu, device->scene_depth);
        }
        if (device->depth_target) {
            SDL_ReleaseGPUTexture(device->gpu, device->depth_target);
        }
        if (device->color_target) {
            SDL_ReleaseGPUTexture(device->gpu, device->color_target);
        }
        if (device->window) {
            SDL_ReleaseWindowFromGPUDevice(device->gpu, device->window);
        }
        SDL_DestroyGPUDevice(device->gpu);
    }
    free(device->shader_dir);
    free(device);
}

bool gpu_sdl_device_resize_targets(GpuSdlDevice *device, int logical_width, int logical_height)
{
    if (!device || !device->gpu || device->frame_cmd != NULL || logical_width <= 0
        || logical_height <= 0 || logical_width > BOAT_IMAGE_MAX_DIM
        || logical_height > BOAT_IMAGE_MAX_DIM) {
        return false;
    }
    if (logical_width == device->logical_width && logical_height == device->logical_height) {
        return true;
    }
    if (!create_offscreen_targets(device, logical_width, logical_height)) {
        return false;
    }
    if (device->download_buffer) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, device->download_buffer);
        device->download_buffer = NULL;
        device->download_size = 0;
    }
    return true;
}

GpuSdlDeviceInfo gpu_sdl_device_info(const GpuSdlDevice *device)
{
    if (!device) {
        return (GpuSdlDeviceInfo) { 0 };
    }
    return device->info;
}

void gpu_sdl_device_logical_size(const GpuSdlDevice *device, int *width, int *height)
{
    if (width) {
        *width = device ? device->logical_width : 0;
    }
    if (height) {
        *height = device ? device->logical_height : 0;
    }
}

const char *gpu_sdl_device_error(const GpuSdlDevice *device) { return device ? device->error : ""; }

bool gpu_sdl_device_begin_frame(GpuSdlDevice *device)
{
    if (!device || !device->gpu || device->frame_cmd != NULL) {
        return false;
    }
    device->frame_cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!device->frame_cmd) {
        gpu_sdl_device_set_error(device, "SDL_AcquireGPUCommandBuffer");
        return false;
    }
    device->present_times = (GpuSdlPresentTimes) { 0 };
    ++device->frame_serial;
    return true;
}

GpuSdlPresentTimes gpu_sdl_device_present_times(const GpuSdlDevice *device)
{
    return device->present_times;
}

bool gpu_sdl_device_acquire_swapchain(
    GpuSdlDevice *device, SDL_GPUTexture **texture, Uint32 *width, Uint32 *height)
{
    Uint64 start = SDL_GetTicksNS();
    bool ok = SDL_WaitAndAcquireGPUSwapchainTexture(
        device->frame_cmd, device->window, texture, width, height);
    device->present_times.acquire_ms = (float)(SDL_GetTicksNS() - start) * 1e-6f;
    if (!ok)
        gpu_sdl_device_set_error(device, "SDL_WaitAndAcquireGPUSwapchainTexture");
    return ok;
}

bool gpu_sdl_device_present(GpuSdlDevice *device, bool flip_x)
{
    if (!device || !device->gpu || !device->frame_cmd || !device->window) {
        return false;
    }
    SDL_GPUTexture *swapchain_tex = NULL;
    Uint32 sc_w = 0;
    Uint32 sc_h = 0;
    if (!gpu_sdl_device_acquire_swapchain(device, &swapchain_tex, &sc_w, &sc_h)) {
        return false;
    }
    if (!swapchain_tex || sc_w == 0 || sc_h == 0) {
        // Window is minimized or has no drawable; skip cleanly and let end_frame submit.
        return true;
    }

    GpuSdlViewportLayout layout = gpu_sdl_viewport_layout(
        device->logical_width, device->logical_height, (int)sc_w, (int)sc_h);
    SDL_GPUColorTargetInfo target = {
        .texture = swapchain_tex,
        .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(device->frame_cmd, &target, 1, NULL);
    if (!pass) {
        gpu_sdl_device_set_error(device, "begin presentation render pass");
        return false;
    }

    SDL_GPUViewport vp = {
        .x = layout.viewport.x,
        .y = layout.viewport.y,
        .w = layout.viewport.width,
        .h = layout.viewport.height,
        .min_depth = 0.0f,
        .max_depth = 1.0f,
    };
    SDL_SetGPUViewport(pass, &vp);

    PresentVsUniforms u = {
        .uv_transform = { flip_x ? -1.0f : 1.0f, flip_x ? 1.0f : 0.0f, 1.0f, 0.0f },
    };
    PresentFsUniforms fu = {
        .tint = { 1.0f, 1.0f, 1.0f, 1.0f },
    };
    SDL_PushGPUVertexUniformData(device->frame_cmd, 0, &u, sizeof(u));
    SDL_PushGPUFragmentUniformData(device->frame_cmd, 0, &fu, sizeof(fu));

    SDL_GPUBufferBinding vbuf = { .buffer = device->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding tex_binding = {
        .texture = device->color_target,
        .sampler = device->nearest_clamp,
    };
    SDL_BindGPUGraphicsPipeline(pass, device->present_pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &vbuf, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, &tex_binding, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    return true;
}

bool gpu_sdl_device_set_vsync(GpuSdlDevice *device, bool vsync)
{
    if (!device || !device->gpu || !device->window || device->frame_cmd) {
        return false;
    }
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!vsync && device->info.immediate_present_supported) {
        mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    } else if (!vsync
        && SDL_WindowSupportsGPUPresentMode(
            device->gpu, device->window, SDL_GPU_PRESENTMODE_MAILBOX)) {
        mode = SDL_GPU_PRESENTMODE_MAILBOX;
    }
    if (!SDL_SetGPUSwapchainParameters(
            device->gpu, device->window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) {
        gpu_sdl_device_set_error(device, "SDL_SetGPUSwapchainParameters");
        return false;
    }
    return true;
}

void gpu_sdl_device_wait_swapchain(GpuSdlDevice *device)
{
    if (device && device->gpu && device->window && !device->frame_cmd) {
        Uint64 start = SDL_GetTicksNS();
        (void)SDL_WaitForGPUSwapchain(device->gpu, device->window);
        device->present_times.swapchain_wait_ms = (float)(SDL_GetTicksNS() - start) * 1e-6f;
    }
}

bool gpu_sdl_device_end_frame(GpuSdlDevice *device)
{
    if (!device || !device->gpu || !device->frame_cmd) {
        return false;
    }
    SDL_GPUCommandBuffer *cmd = device->frame_cmd;
    device->frame_cmd = NULL;
    Uint64 start = SDL_GetTicksNS();
    bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    device->present_times.submit_ms = (float)(SDL_GetTicksNS() - start) * 1e-6f;
    if (!submitted) {
        gpu_sdl_device_set_error(device, "SDL_SubmitGPUCommandBuffer");
        return false;
    }
    return true;
}

static bool download_texture_and_submit(GpuSdlDevice *device, SDL_GPUCommandBuffer *cmd,
    SDL_GPUTexture *texture, int width, int height, BoatImage *out_image)
{
    uint64_t bytes64 = (uint64_t)width * (uint64_t)height * 4u;
    if (width <= 0 || height <= 0 || bytes64 == 0 || bytes64 > UINT32_MAX
        || bytes64 > BOAT_IMAGE_MAX_BYTES) {
        (void)SDL_SubmitGPUCommandBuffer(cmd);
        return false;
    }
    uint32_t bytes = (uint32_t)bytes64;
    if (!device->download_buffer || device->download_size < bytes) {
        if (device->download_buffer) {
            SDL_ReleaseGPUTransferBuffer(device->gpu, device->download_buffer);
            device->download_buffer = NULL;
            device->download_size = 0;
        }
        SDL_GPUTransferBufferCreateInfo down_info = {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
            .size = bytes,
        };
        device->download_buffer = SDL_CreateGPUTransferBuffer(device->gpu, &down_info);
        if (!device->download_buffer) {
            gpu_sdl_device_set_error(device, "create download transfer buffer");
            (void)SDL_SubmitGPUCommandBuffer(cmd);
            return false;
        }
        device->download_size = bytes;
    }

    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        gpu_sdl_device_set_error(device, "begin readback copy pass");
        (void)SDL_SubmitGPUCommandBuffer(cmd);
        return false;
    }
    SDL_DownloadFromGPUTexture(copy,
        &(SDL_GPUTextureRegion) {
            .texture = texture,
            .w = (Uint32)width,
            .h = (Uint32)height,
            .d = 1,
        },
        &(SDL_GPUTextureTransferInfo) {
            .transfer_buffer = device->download_buffer,
            .offset = 0,
            .pixels_per_row = (Uint32)width,
            .rows_per_layer = (Uint32)height,
        });
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (!fence) {
        gpu_sdl_device_set_error(device, "SDL_SubmitGPUCommandBufferAndAcquireFence");
        return false;
    }
    bool waited = SDL_WaitForGPUFences(device->gpu, true, &fence, 1);
    SDL_ReleaseGPUFence(device->gpu, fence);
    if (!waited) {
        gpu_sdl_device_set_error(device, "SDL_WaitForGPUFences");
        return false;
    }

    if (out_image->width != width || out_image->height != height || !out_image->pixels) {
        boat_image_free(out_image);
        if (!boat_image_alloc(out_image, width, height)) {
            write_error_buf(device->error, sizeof(device->error), "boat_image_alloc failed", "");
            return false;
        }
    }

    const void *mapped = SDL_MapGPUTransferBuffer(device->gpu, device->download_buffer, false);
    if (!mapped) {
        gpu_sdl_device_set_error(device, "map download transfer buffer");
        return false;
    }
    memcpy(out_image->pixels, mapped, bytes);
    SDL_UnmapGPUTransferBuffer(device->gpu, device->download_buffer);
    return true;
}

bool gpu_sdl_device_readback_texture_end_frame(
    GpuSdlDevice *device, SDL_GPUTexture *texture, int width, int height, BoatImage *out_image)
{
    if (!device || !device->gpu || !device->frame_cmd || !texture || !out_image) {
        return false;
    }
    SDL_GPUCommandBuffer *cmd = device->frame_cmd;
    device->frame_cmd = NULL;
    return download_texture_and_submit(device, cmd, texture, width, height, out_image);
}

bool gpu_sdl_device_readback_texture(
    GpuSdlDevice *device, SDL_GPUTexture *texture, int width, int height, BoatImage *out_image)
{
    if (!device || !device->gpu || device->frame_cmd != NULL || !texture || !out_image) {
        return false;
    }
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        gpu_sdl_device_set_error(device, "acquire readback command buffer");
        return false;
    }
    return download_texture_and_submit(device, cmd, texture, width, height, out_image);
}

bool gpu_sdl_device_end_frame_readback(GpuSdlDevice *device, BoatImage *out_image)
{
    if (!device) {
        return false;
    }
    return gpu_sdl_device_readback_texture_end_frame(
        device, device->color_target, device->logical_width, device->logical_height, out_image);
}
