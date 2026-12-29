/* The sea the game draws is the sea that moves the boat. The production water pass, with its own
 * uniforms and vertex shader, draws a grid of points into a float target; the probe shader
 * (assets/shaders/sdl/water_probe.frag.hlsl) includes the shipped fragment shader's waves. Needs a
 * GPU, but no display. Covers the ambient waves; wakes and storms are not compared. */
#include "core/boat_math.h"
#include "core/boat_water.h"
#include "platform/sdl_shell.h"
#include "render/gpu_sdl_scene_internal.h"
#include "render/waterfront_lighting.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "%s:%d: check failed: %s (%s)\n", __FILE__, __LINE__, #cond,           \
                SDL_GetError());                                                                   \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { POINTS = 64, VERTICES = POINTS + 2 }; // One vertex per pixel centre, and a covering border.
static const float SPACING = 0.75f; // Dyadic, so grid positions are exact floats.
static const SDL_GPUTextureFormat PROBE_FORMAT = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;

typedef struct {
    GpuSdlDevice *device;
    GpuSdlScene *scene;
    SDL_GPUTexture *target;
    SDL_GPUTransferBuffer *download;
    float height_error, slope_error;
    int samples;
} Probe;

static bool replace_water_pipeline(Probe *p)
{
    SDL_GPUDevice *gpu = p->device->gpu;
    SDL_GPUShader *vertex = gpu_sdl_create_shader_bundle(p->device, GPU_SDL_SHADER_WATER_VERT);
    SDL_GPUShader *fragment
        = gpu_sdl_create_shader_bundle(p->device, GPU_SDL_SHADER_WATER_PROBE_FRAG);
    if (!vertex || !fragment)
        return false;
    const SDL_GPUVertexBufferDescription buffer
        = { .pitch = sizeof(GpuSdlVertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX };
    const SDL_GPUVertexAttribute attributes[] = {
        { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(GpuSdlVertex, position) },
        { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(GpuSdlVertex, normal) },
        { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(GpuSdlVertex, texcoord) },
        { 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(GpuSdlVertex, color) },
    };
    const SDL_GPUColorTargetDescription color = { .format = PROBE_FORMAT };
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(gpu,
        &(SDL_GPUGraphicsPipelineCreateInfo) {
            .vertex_shader = vertex,
            .fragment_shader = fragment,
            .vertex_input_state = { &buffer, 1, attributes, 4 },
            .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
            .target_info = { .color_target_descriptions = &color, .num_color_targets = 1 },
        });
    SDL_ReleaseGPUShader(gpu, vertex);
    SDL_ReleaseGPUShader(gpu, fragment);
    SDL_ReleaseGPUGraphicsPipeline(gpu, p->scene->water_pipeline);
    p->scene->water_pipeline = pipeline; // The scene owns it from here.
    return pipeline != NULL;
}

// Flat grid whose inner vertices land on the target's pixel centres. World X mirrors simulation X.
static bool place_grid(Probe *p, float x0, float z0)
{
    static GpuSdlVertex vertices[VERTICES * VERTICES];
    static uint32_t indices[(VERTICES - 1) * (VERTICES - 1) * 6];
    uint32_t count = 0;
    for (int j = 0; j < VERTICES; ++j) {
        for (int i = 0; i < VERTICES; ++i) {
            vertices[j * VERTICES + i] = (GpuSdlVertex) {
                .position = { x0 + (float)(i - 1) * SPACING, 0, z0 + (float)(j - 1) * SPACING },
                .normal = { 0, 1, 0, 1 },
                .color = { 255, 255, 255, 255 },
            };
            if (i + 1 < VERTICES && j + 1 < VERTICES) {
                uint32_t a = (uint32_t)(j * VERTICES + i), b = a + VERTICES;
                const uint32_t quad[] = { a, b, a + 1, a + 1, b, b + 1 };
                memcpy(indices + count, quad, sizeof(quad));
                count += 6;
            }
        }
    }
    GpuSdlPackedMesh packed = { .vertices = vertices,
        .indices = indices,
        .vertex_count = VERTICES * VERTICES,
        .index_count = count };
    if (!p->scene->water_mesh)
        p->scene->water_mesh = gpu_sdl_mesh_upload_packed(p->device, &packed);
    else if (!gpu_sdl_mesh_update_packed(p->device, p->scene->water_mesh, &packed))
        return false;
    return p->scene->water_mesh != NULL;
}

static int compare(
    Probe *p, BoatWater water, double time, float x0, float z0, float tolerance, const char *name)
{
    CHECK(place_grid(p, x0, z0));
    static WaterfrontSceneFrame frame;
    frame.player_active = frame.boating_basin = true;
    frame.player_water = water;
    frame.time = time;
    frame.player.hull.position.x = x0 + 24;
    frame.player.hull.position.z = z0 + 24;
    frame.camera.near_plane = 0.1f;
    frame.camera.far_plane = 100;
    frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);

    const float scale = 2.0f / ((float)POINTS * SPACING);
    const float edge = 1.0f / POINTS - 1.0f;
    BoatMat4 view = { 0 }; // Straight down: pixel (column, row) is (x0 + column, z0 + row) steps.
    view.m0 = scale;
    view.m12 = edge - scale * x0;
    view.m9 = -scale;
    view.m13 = scale * z0 - edge;
    view.m14 = 0.5f;
    view.m15 = 1;
    BoatMat4 identity = boat_mat4_identity();

    CHECK(gpu_sdl_device_begin_frame(p->device));
    SDL_GPUCommandBuffer *cmd = p->device->frame_cmd;
    p->device->frame_cmd = NULL; // Submitted here, with a fence.
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd,
        &(SDL_GPUColorTargetInfo) { .texture = p->target,
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE },
        1, NULL);
    CHECK(pass);
    GpuSdlRenderTarget target
        = { .color_tex = p->target, .width = POINTS, .height = POINTS, .detail_scale = 1 };
    GpuSdlSceneStats stats = { 0 };
    GpuSdlScenePasses passes = {
        .cmd = cmd,
        .frame = &frame,
        .target = &target,
        .vp = view,
        .refl_vp = identity,
        .near_light_vp = identity,
        .far_light_vp = identity,
        .near_water = p->scene->water_mesh,
    };
    gpu_sdl_scene_draw_water(p->scene, pass, &passes, &stats);
    SDL_EndGPURenderPass(pass);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    CHECK(copy);
    SDL_DownloadFromGPUTexture(copy,
        &(SDL_GPUTextureRegion) { .texture = p->target, .w = POINTS, .h = POINTS, .d = 1 },
        &(SDL_GPUTextureTransferInfo) { .transfer_buffer = p->download });
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    CHECK(fence);
    bool waited = SDL_WaitForGPUFences(p->device->gpu, true, &fence, 1);
    SDL_ReleaseGPUFence(p->device->gpu, fence);
    CHECK(waited && stats.water_draw_calls == 1);

    const float (*pixels)[4] = SDL_MapGPUTransferBuffer(p->device->gpu, p->download, false);
    CHECK(pixels);
    float height_error = 0, slope_error = 0, highest = 0;
    bool covered = true;
    for (int j = 0; j < POINTS; ++j) {
        for (int i = 0; i < POINTS; ++i) {
            const float *drawn = pixels[j * POINTS + i];
            BoatVec2 at = { -(x0 + (float)i * SPACING), z0 + (float)j * SPACING };
            BoatWaterSample sea = boat_water_query(water, at, time);
            covered = covered && drawn[3] == 1.0f; // Also false for NaN.
            height_error = fmaxf(height_error, fabsf(drawn[0] - sea.height));
            slope_error = fmaxf(slope_error, fabsf(drawn[1] - sea.normal.x / sea.normal.y));
            slope_error = fmaxf(slope_error, fabsf(drawn[2] + sea.normal.z / sea.normal.y));
            highest = fmaxf(highest, fabsf(sea.height));
        }
    }
    SDL_UnmapGPUTransferBuffer(p->device->gpu, p->download);
    if (!covered || !(height_error <= tolerance) || !(slope_error <= tolerance)
        || highest < 0.02f) {
        fprintf(stderr,
            "sea mismatch: %s t=%.17g covered=%d height_error=%g slope_error=%g highest=%g\n", name,
            time, covered, (double)height_error, (double)slope_error, (double)highest);
        return 1;
    }
    p->height_error = fmaxf(p->height_error, height_error);
    p->slope_error = fmaxf(p->slope_error, slope_error);
    p->samples += POINTS * POINTS;
    return 0;
}

static int run(Probe *p)
{
    SDL_GPUDevice *gpu = p->device->gpu;
    CHECK(SDL_GPUTextureSupportsFormat(
        gpu, PROBE_FORMAT, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET));
    p->target = SDL_CreateGPUTexture(gpu,
        &(SDL_GPUTextureCreateInfo) { .format = PROBE_FORMAT,
            .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
            .width = POINTS,
            .height = POINTS,
            .layer_count_or_depth = 1,
            .num_levels = 1 });
    p->download = SDL_CreateGPUTransferBuffer(gpu,
        &(SDL_GPUTransferBufferCreateInfo) { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
            .size = POINTS * POINTS * 4 * sizeof(float) });
    CHECK(p->target && p->download && replace_water_pipeline(p));

    // Float shader time would add about 1e-3 m of phase error after 24 hours.
    const float tolerance = 1.5e-4f;
    BoatWater sea = boat_water_gentle();
    CHECK(!sea.objects && !sea.player_wake_enabled && sea.wake_amplitude == 0);
    const double epochs[] = { 0, 3600, 86400 };
    for (int e = 0; e < 3; ++e)
        for (int step = 0; step < 4; ++step)
            CHECK(compare(p, sea, epochs[e] + 2.75 * step, -24, -24, tolerance, "clock") == 0);
    // Immediately around each component's own phase wrap.
    const float speeds[]
        = { sea.angular_speed, sea.crossing[0].angular_speed, sea.crossing[1].angular_speed };
    for (int i = 0; i < 3; ++i)
        for (int e = 1; e < 3; ++e) {
            double turns = floor(speeds[i] * epochs[e] / BOAT_TWO_PI);
            double wrap = (2 * turns + 1) * (BOAT_TWO_PI / 2) / speeds[i];
            for (int side = -1; side <= 1; side += 2)
                CHECK(compare(p, sea, wrap + side * 1e-4, -24, -24, tolerance, "wrap") == 0);
        }
    // Far from the origin, where the outer map is played.
    CHECK(compare(p, sea, 12, -1800, -1152, tolerance, "far") == 0);
    BoatWater swell = { .swell_scale = 1.25f };
    CHECK(compare(p, swell, 3.25, -24, -24, tolerance, "swell") == 0);
    CHECK(compare(p, swell, 86400.25, -5170, -1850, .001f, "swell at Badehus") == 0);
    // A nonuniform coast catches reflected X, packed-node indexing, and both
    // gradient terms. Repeat with an overlapping window offset by one node.
    uint16_t nodes[64 * 64];
    for (int z = 0; z < 64; z++)
        for (int x = 0; x < 64; x++)
            nodes[64 * z + x] = (uint16_t)((3 * x + z) | ((x + 2 * z) << 8));
    BoatCoast coast = { { -128, -128 }, 64, 64, nodes, NULL };
    swell.coast = &coast;
    CHECK(compare(p, swell, 5.25, -24, -24, tolerance, "coastal swell") == 0);
    CHECK(compare(p, swell, 5.25, -18, -24, tolerance, "shifted coast") == 0);
    // Crossfaded paired coastal fields + staggered mid-shift swell (including exact
    // zero-amplitude crossing of component 0 at shift = 0.60).
    uint16_t nodes_next[64 * 64];
    for (int z = 0; z < 64; z++)
        for (int x = 0; x < 64; x++)
            nodes_next[64 * z + x] = (uint16_t)((255 - 3 * x - z) | (((63 - x) * 2 + z) << 8));
    BoatCoast coast_next = { { -128, -128 }, 64, 64, nodes_next, NULL };
    BoatWater crossfade
        = { .swell_scale = 1.25f, .coast = &coast, .coast_next = &coast_next, .coast_blend = .37f };
    boat_water_set_swell_wind_shift(
        &crossfade, (BoatVec2) { .27f, -.32f }, (BoatVec2) { -.8f, .6f }, 0, 0, .37f);
    CHECK(compare(p, crossfade, 6.5, -24, -24, 5e-4f, "coastal crossfade 0.37") == 0);
    crossfade.coast_blend = .60f;
    crossfade.swell_wind.shift = .60f;
    CHECK(compare(p, crossfade, 6.5, -18, -24, 5e-4f, "coastal crossfade 0.60") == 0);
    // Coastal wake taper: verify CPU/GPU height and product-rule slope across the shore band.
    for (int z = 0; z < 64; z++)
        for (int x = 0; x < 64; x++) {
            int adv = x <= 26 ? 255 : x >= 38 ? 0 : 255 - (x - 26) * 21;
            nodes[64 * z + x] = (uint16_t)((x * 4) | (adv << 8));
        }
    BoatWater wake_coast = { .wake_amplitude = .6f, .coast = &coast };
    CHECK(compare(p, wake_coast, 8.25, -24, -24, tolerance, "coastal wake") == 0);
    return 0;
}

int main(void)
{
    ProteusSdlShell shell = { 0 };
    ProteusSdlWindowConfig window = { .title = "Sea agreement", .width = 320, .height = 200 };
    window.hidden = true;
    CHECK(proteus_sdl_shell_open(&shell, &window));
    char error[256] = { 0 };
    Probe probe = { 0 };
    probe.device = gpu_sdl_device_create(&shell, &(GpuSdlDeviceConfig) { 0 }, error, sizeof(error));
    if (!probe.device)
        fprintf(stderr, "%s\n", error);
    CHECK(probe.device);
    probe.scene = gpu_sdl_scene_create(probe.device);
    CHECK(probe.scene);
    int result = run(&probe);
    if (result)
        fprintf(stderr, "device: %s\n", gpu_sdl_device_error(probe.device));
    else
        printf("gpu_sdl_sea=ok driver=%s samples=%d height_error=%.3g slope_error=%.3g\n",
            gpu_sdl_device_info(probe.device).driver, probe.samples, (double)probe.height_error,
            (double)probe.slope_error);
    SDL_ReleaseGPUTransferBuffer(probe.device->gpu, probe.download);
    SDL_ReleaseGPUTexture(probe.device->gpu, probe.target);
    gpu_sdl_scene_destroy(probe.scene);
    gpu_sdl_device_destroy(probe.device);
    proteus_sdl_shell_close(&shell);
    return result;
}
