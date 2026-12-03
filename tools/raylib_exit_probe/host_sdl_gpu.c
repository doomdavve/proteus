#include "probe_sdl_gpu_msl.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    WINDOW_WIDTH = 512,
    WINDOW_HEIGHT = 256,
    SCENE_W = 16,
    SCENE_H = 8,
    CAP_W = 64,
    CAP_H = 32,
    STRIDE = 4 * CAP_W
};

static void fail(const char *message)
{
    fprintf(stderr, "RE13 FAIL sdl_gpu %s: %s\n", message, SDL_GetError());
    exit(EXIT_FAILURE);
}

static double monotonic_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return 1000.0 * now.tv_sec + 1e-6 * now.tv_nsec;
}

static SDL_GPUShader *create_shader(
    SDL_GPUDevice *device, SDL_GPUShaderStage stage, const char *entrypoint, Uint32 num_samplers)
{
    SDL_GPUShaderCreateInfo info = {
        .code_size = sizeof(probe_sdl_gpu_msl),
        .code = probe_sdl_gpu_msl,
        .entrypoint = entrypoint,
        .format = SDL_GPU_SHADERFORMAT_MSL,
        .stage = stage,
        .num_samplers = num_samplers,
    };
    SDL_GPUShader *shader = SDL_CreateGPUShader(device, &info);
    if (!shader)
        fail(entrypoint);
    return shader;
}

static SDL_GPUTexture *create_target(
    SDL_GPUDevice *device, Uint32 width, Uint32 height, SDL_GPUTextureFormat format)
{
    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = width,
        .height = height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(device, &info);
    if (!tex)
        fail("create target texture");
    return tex;
}

static SDL_GPUBuffer *create_vertex_buffer(SDL_GPUDevice *device, Uint32 size)
{
    SDL_GPUBufferCreateInfo info = {
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size = size,
    };
    SDL_GPUBuffer *buf = SDL_CreateGPUBuffer(device, &info);
    if (!buf)
        fail("create vertex buffer");
    return buf;
}

static SDL_GPUGraphicsPipeline *create_pipeline(SDL_GPUDevice *device, SDL_GPUShader *vs,
    SDL_GPUShader *fs, SDL_GPUTextureFormat format, bool add)
{
    static const SDL_GPUVertexBufferDescription buffers[] = {
        {
            .slot = 0,
            .pitch = 4 * sizeof(float),
            .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
        },
        {
            .slot = 1,
            .pitch = 2 * sizeof(float),
            .input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE,
        },
    };
    static const SDL_GPUVertexAttribute attrs[] = {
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
        {
            .location = 2,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = 0,
        },
    };
    SDL_GPUColorTargetDescription color_target = {
        .format = format,
        .blend_state = add ? (SDL_GPUColorTargetBlendState) {
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true,
        }
                           : (SDL_GPUColorTargetBlendState) { 0 },
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = buffers,
            .num_vertex_buffers = 2,
            .vertex_attributes = attrs,
            .num_vertex_attributes = 3,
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
    SDL_GPUGraphicsPipeline *pipe = SDL_CreateGPUGraphicsPipeline(device, &info);
    if (!pipe)
        fail("create graphics pipeline");
    return pipe;
}

static void draw_quad(SDL_GPURenderPass *pass, SDL_GPUGraphicsPipeline *pipe, SDL_GPUBuffer *quad,
    SDL_GPUBuffer *instances, SDL_GPUTexture *texture, SDL_GPUSampler *sampler,
    Uint32 instance_count)
{
    SDL_GPUBufferBinding vbufs[2] = {
        { .buffer = quad, .offset = 0 },
        { .buffer = instances, .offset = 0 },
    };
    SDL_GPUTextureSamplerBinding tex_binding = {
        .texture = texture,
        .sampler = sampler,
    };
    SDL_BindGPUGraphicsPipeline(pass, pipe);
    SDL_BindGPUVertexBuffers(pass, 0, vbufs, 2);
    SDL_BindGPUFragmentSamplers(pass, 0, &tex_binding, 1);
    SDL_DrawGPUPrimitives(pass, 4, instance_count, 0, 0);
}

static uint32_t verify_capture(const uint8_t pixels[CAP_H][STRIDE], int mode)
{
    uint32_t hash = UINT32_C(2166136261);
    static const int channels[][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 0 } };
    for (int y = 0; y < CAP_H; ++y) {
        for (int x = 0; x < CAP_W; ++x) {
            int tile = (y >= CAP_H / 2 ? 2 : 0) + (x / (CAP_W / 4)) % 2;
            for (int c = 0; c < 4; ++c) {
                int expected = c == 3 ? 255 : channels[tile][c] ? (mode ? 159 : 128) : 32;
                uint8_t value = pixels[y][4 * x + c];
                if (abs((int)value - expected) > (c == 3 ? 0 : 1)) {
                    fprintf(stderr, "pixel (%d,%d) channel %d got %d expected %d\n", x, y, c, value,
                        expected);
                    fail("capture mismatch");
                }
                hash = (hash ^ value) * UINT32_C(16777619);
            }
        }
    }
    const char *directory = getenv("PROBE_CAPTURE_DIR");
    if (directory) {
        char path[1024];
        if (snprintf(path, sizeof path, "%s/sdl_gpu-%s.ppm", directory, mode ? "hdr" : "rgba8")
            >= (int)sizeof path)
            fail("capture path too long");
        FILE *out = fopen(path, "wb");
        if (!out)
            fail("capture file open");
        fprintf(out, "P6\n%d %d\n255\n", CAP_W, CAP_H);
        for (int y = 0; y < CAP_H; ++y)
            for (int x = 0; x < CAP_W; ++x)
                if (fwrite(&pixels[y][4 * x], 1, 3, out) != 3)
                    fail("capture file write");
        if (fclose(out))
            fail("capture file close");
    }
    return hash;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!SDL_Init(SDL_INIT_VIDEO))
        fail("SDL_Init");
    SDL_Window *window = SDL_CreateWindow("RE1.3 SDL_GPU", WINDOW_WIDTH, WINDOW_HEIGHT, 0);
    if (!window)
        fail("SDL_CreateWindow");
    SDL_GPUDevice *device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, false, NULL);
    if (!device)
        fail("SDL_CreateGPUDevice");
    const char *driver = SDL_GetGPUDeviceDriver(device);
    if (!driver || strcmp(driver, "metal") != 0)
        fail("expected macOS metal driver");
    SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device);
    const char *device_name
        = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown");
    if (!SDL_ClaimWindowForGPUDevice(device, window))
        fail("SDL_ClaimWindowForGPUDevice");
    bool immediate
        = SDL_WindowSupportsGPUPresentMode(device, window, SDL_GPU_PRESENTMODE_IMMEDIATE);
    printf("backend=SDL_GPU/%s device=%s present_immediate=%d\n", driver, device_name,
        immediate ? 1 : 0);

    bool fp_sample = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    bool fp_render = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    bool hdr = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    printf("rgba16f sample=%d render=%d combined=%d\n", fp_sample ? 1 : 0, fp_render ? 1 : 0,
        hdr ? 1 : 0);

    SDL_GPUShader *vs = create_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, "vs_main", 0);
    SDL_GPUShader *sample_fs
        = create_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, "sample_fs_main", 1);
    SDL_GPUShader *resolve_fs
        = create_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, "resolve_fs_main", 1);

    static const float quad_vertices[][4] = {
        { -1.0f, 1.0f, 0.0f, 0.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 0.0f },
        { 1.0f, -1.0f, 1.0f, 1.0f },
    };
    static const float halves[][2] = { { 0.5f, -0.5f }, { 0.5f, 0.5f } };
    static const float whole[][2] = { { 1.0f, 0.0f } };
    static const uint8_t pattern[]
        = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255 };

    SDL_GPUBuffer *quad_buf = create_vertex_buffer(device, sizeof(quad_vertices));
    SDL_GPUBuffer *halves_buf = create_vertex_buffer(device, sizeof(halves));
    SDL_GPUBuffer *whole_buf = create_vertex_buffer(device, sizeof(whole));
    SDL_GPUTextureCreateInfo source_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = 2,
        .height = 2,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *source = SDL_CreateGPUTexture(device, &source_info);
    if (!source)
        fail("create source texture");

    SDL_GPUSamplerCreateInfo sampler_info = {
        .min_filter = SDL_GPU_FILTER_NEAREST,
        .mag_filter = SDL_GPU_FILTER_NEAREST,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    };
    SDL_GPUSampler *nearest = SDL_CreateGPUSampler(device, &sampler_info);
    if (!nearest)
        fail("create sampler");

    enum { OFF_QUAD = 0, OFF_HALVES = 64, OFF_WHOLE = 80, OFF_PATTERN = 96, UPLOAD_SIZE = 112 };
    SDL_GPUTransferBufferCreateInfo up_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = UPLOAD_SIZE,
    };
    SDL_GPUTransferBuffer *upload_buf = SDL_CreateGPUTransferBuffer(device, &up_info);
    if (!upload_buf)
        fail("create upload transfer buffer");
    uint8_t *mapped_up = SDL_MapGPUTransferBuffer(device, upload_buf, false);
    if (!mapped_up)
        fail("map upload transfer buffer");
    memcpy(mapped_up + OFF_QUAD, quad_vertices, sizeof(quad_vertices));
    memcpy(mapped_up + OFF_HALVES, halves, sizeof(halves));
    memcpy(mapped_up + OFF_WHOLE, whole, sizeof(whole));
    memcpy(mapped_up + OFF_PATTERN, pattern, sizeof(pattern));
    SDL_UnmapGPUTransferBuffer(device, upload_buf);

    SDL_GPUCommandBuffer *init_cmd = SDL_AcquireGPUCommandBuffer(device);
    if (!init_cmd)
        fail("acquire init command buffer");
    SDL_GPUCopyPass *init_copy = SDL_BeginGPUCopyPass(init_cmd);
    SDL_UploadToGPUBuffer(init_copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = upload_buf, .offset = OFF_QUAD },
        &(SDL_GPUBufferRegion) { .buffer = quad_buf, .size = sizeof(quad_vertices) }, false);
    SDL_UploadToGPUBuffer(init_copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = upload_buf, .offset = OFF_HALVES },
        &(SDL_GPUBufferRegion) { .buffer = halves_buf, .size = sizeof(halves) }, false);
    SDL_UploadToGPUBuffer(init_copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = upload_buf, .offset = OFF_WHOLE },
        &(SDL_GPUBufferRegion) { .buffer = whole_buf, .size = sizeof(whole) }, false);
    SDL_UploadToGPUTexture(init_copy,
        &(SDL_GPUTextureTransferInfo) { .transfer_buffer = upload_buf,
            .offset = OFF_PATTERN,
            .pixels_per_row = 2,
            .rows_per_layer = 2 },
        &(SDL_GPUTextureRegion) { .texture = source, .w = 2, .h = 2, .d = 1 }, false);
    SDL_EndGPUCopyPass(init_copy);
    if (!SDL_SubmitGPUCommandBuffer(init_cmd))
        fail("submit init command buffer");
    SDL_ReleaseGPUTransferBuffer(device, upload_buf);

    SDL_GPUTexture *scene[2] = { NULL, NULL };
    SDL_GPUGraphicsPipeline *instance_pipeline[2] = { NULL, NULL };
    int mode_count = hdr ? 2 : 1;
    for (int mode = 0; mode < mode_count; ++mode) {
        SDL_GPUTextureFormat format = mode ? SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT
                                           : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        scene[mode] = create_target(device, SCENE_W, SCENE_H, format);
        instance_pipeline[mode] = create_pipeline(device, vs, sample_fs, format, true);
    }
    SDL_GPUTexture *capture
        = create_target(device, CAP_W, CAP_H, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    SDL_GPUGraphicsPipeline *resolve_pipeline
        = create_pipeline(device, vs, resolve_fs, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, false);
    SDL_GPUTextureFormat swapchain_format = SDL_GetGPUSwapchainTextureFormat(device, window);
    SDL_GPUGraphicsPipeline *presentation_pipeline
        = create_pipeline(device, vs, sample_fs, swapchain_format, false);

    SDL_ReleaseGPUShader(device, vs);
    SDL_ReleaseGPUShader(device, sample_fs);
    SDL_ReleaseGPUShader(device, resolve_fs);

    SDL_GPUTransferBufferCreateInfo down_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
        .size = CAP_H * STRIDE,
    };
    SDL_GPUTransferBuffer *download_buf = SDL_CreateGPUTransferBuffer(device, &down_info);
    if (!download_buf)
        fail("create download transfer buffer");

    int mode = 0;
    while (mode < mode_count) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
                exit(EXIT_FAILURE);
        }
        double start = monotonic_ms();
        SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device);
        if (!cmd)
            fail("acquire command buffer");
        SDL_GPUTexture *swapchain_tex = NULL;
        Uint32 sc_w = 0, sc_h = 0;
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &swapchain_tex, &sc_w, &sc_h))
            fail("acquire swapchain texture");
        if (!swapchain_tex) {
            if (!SDL_SubmitGPUCommandBuffer(cmd))
                fail("submit empty command buffer");
            continue;
        }

        SDL_GPUColorTargetInfo scene_target = {
            .texture = scene[mode],
            .clear_color = { 0.25f, 0.25f, 0.25f, 1.0f },
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &scene_target, 1, NULL);
        draw_quad(pass, instance_pipeline[mode], quad_buf, halves_buf, source, nearest, 2);
        SDL_EndGPURenderPass(pass);

        SDL_GPUColorTargetInfo capture_target = {
            .texture = capture,
            .load_op = SDL_GPU_LOADOP_DONT_CARE,
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        pass = SDL_BeginGPURenderPass(cmd, &capture_target, 1, NULL);
        draw_quad(pass, resolve_pipeline, quad_buf, whole_buf, scene[mode], nearest, 1);
        SDL_EndGPURenderPass(pass);

        int scale_x = (int)sc_w / CAP_W, scale_y = (int)sc_h / CAP_H;
        int scale = scale_x < scale_y ? scale_x : scale_y;
        if (scale < 1)
            fail("drawable too small for integer scaling");
        int w = scale * CAP_W, h = scale * CAP_H;
        SDL_GPUColorTargetInfo swapchain_target = {
            .texture = swapchain_tex,
            .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        pass = SDL_BeginGPURenderPass(cmd, &swapchain_target, 1, NULL);
        SDL_GPUViewport viewport = {
            .x = (float)(((int)sc_w - w) / 2),
            .y = (float)(((int)sc_h - h) / 2),
            .w = (float)w,
            .h = (float)h,
            .min_depth = 0.0f,
            .max_depth = 1.0f,
        };
        SDL_SetGPUViewport(pass, &viewport);
        draw_quad(pass, presentation_pipeline, quad_buf, whole_buf, capture, nearest, 1);
        SDL_EndGPURenderPass(pass);

        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        SDL_DownloadFromGPUTexture(copy,
            &(SDL_GPUTextureRegion) { .texture = capture, .w = CAP_W, .h = CAP_H, .d = 1 },
            &(SDL_GPUTextureTransferInfo) { .transfer_buffer = download_buf,
                .offset = 0,
                .pixels_per_row = CAP_W,
                .rows_per_layer = CAP_H });
        SDL_EndGPUCopyPass(copy);

        SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        if (!fence)
            fail("submit command buffer");
        if (!SDL_WaitForGPUFences(device, true, &fence, 1))
            fail("wait for fence");
        SDL_ReleaseGPUFence(device, fence);

        const uint8_t *mapped_down = SDL_MapGPUTransferBuffer(device, download_buf, false);
        if (!mapped_down)
            fail("map download transfer buffer");
        uint8_t pixels[CAP_H][STRIDE];
        memcpy(pixels, mapped_down, sizeof(pixels));
        SDL_UnmapGPUTransferBuffer(device, download_buf);

        uint32_t hash = verify_capture(pixels, mode);
        printf("sdl_gpu %s scene=%dx%d capture=%dx%d drawable=%ux%u scale=%d rgba_fnv1a=%08" PRIx32
               " cpu_submit_and_readback_ms=%.3f\n",
            mode ? "RGBA16F" : "RGBA8", SCENE_W, SCENE_H, CAP_W, CAP_H, sc_w, sc_h, scale, hash,
            monotonic_ms() - start);
        ++mode;
    }

    printf("RE13 %s sdl_gpu\n", hdr ? "PASS" : "FALLBACK_ONLY");
    fflush(stdout);

    SDL_ReleaseGPUTransferBuffer(device, download_buf);
    SDL_ReleaseGPUGraphicsPipeline(device, presentation_pipeline);
    SDL_ReleaseGPUGraphicsPipeline(device, resolve_pipeline);
    SDL_ReleaseGPUTexture(device, capture);
    for (int i = 0; i < mode_count; ++i) {
        SDL_ReleaseGPUGraphicsPipeline(device, instance_pipeline[i]);
        SDL_ReleaseGPUTexture(device, scene[i]);
    }
    SDL_ReleaseGPUSampler(device, nearest);
    SDL_ReleaseGPUTexture(device, source);
    SDL_ReleaseGPUBuffer(device, whole_buf);
    SDL_ReleaseGPUBuffer(device, halves_buf);
    SDL_ReleaseGPUBuffer(device, quad_buf);
    SDL_ReleaseWindowFromGPUDevice(device, window);
    SDL_DestroyGPUDevice(device);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
