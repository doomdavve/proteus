#include "render/gpu_sdl_wake_stamp.h"

#include "core/boat_math.h"
#include "core/boat_wake_crowd.h"
#include "core/boat_wake_objects.h"
#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_shaders_gen.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct WakeStampVertex {
    float pos[2];
    float world[2];
    float piece;
} WakeStampVertex;

_Static_assert(sizeof(WakeStampVertex) == 20, "WakeStampVertex must stay tightly packed");

typedef struct WakeStampVsUniforms {
    float mvp[16];
} WakeStampVsUniforms;

typedef struct WakeStampFsUniforms {
    float probe_value[4];
    int32_t stamp_params[4]; // x: mode, y: playerCount, z: clampNonNegative, w: pad
    float wake_lives[4]; // x: life, y: trafficLife, z/w: pad
} WakeStampFsUniforms;

typedef struct WakeStampQuad {
    BoatVec2 corners[4];
    int piece;
} WakeStampQuad;

// The wakes of many boats need no vertices: assets/shaders/sdl/wake_crowd.vert.hlsl builds each
// piece from its record.
typedef struct WakeCrowdPiece {
    float place[4], shape[4];
} WakeCrowdPiece;

typedef struct WakeCrowdUniforms {
    float field[4]; // xy: world X/Z of the corner, z: side in metres, w: life in seconds.
} WakeCrowdUniforms;

enum {
    WAKE_CROWD_MAX_PIECES = BOAT_CROWD_BOATS * BOAT_CROWD_PIECES,
    WAKE_CROWD_VERTICES = 12, // A band on each side of the boat's line.
    WAKE_STAMP_MAX_QUADS = 2 * GPU_SDL_WAKE_STAMP_PIECES,
    WAKE_STAMP_MAX_VERTS = WAKE_STAMP_MAX_QUADS * 6,
};

struct GpuSdlWakeStamp {
    GpuSdlDevice *device;

    SDL_GPUGraphicsPipeline *pipe_rgba16f_add;
    SDL_GPUGraphicsPipeline *pipe_rgba8_add;
    SDL_GPUGraphicsPipeline *pipe_rgba8_replace;
    SDL_GPUGraphicsPipeline *pipe_crowd; // RGBA16F only.

    SDL_GPUTexture *target;
    SDL_GPUTextureFormat target_format;
    GpuSdlTexture *records_tex; // 256 x 3 RGBA32F (origins, parameters, outside indices)
    GpuSdlTexture *dummy_rgba8;

    SDL_GPUBuffer *quad_vb;
    WakeStampVertex *quad_verts;
    SDL_GPUBuffer *crowd_buffer;
    float crowd_places[WAKE_CROWD_MAX_PIECES * 4];
    float crowd_shapes[WAKE_CROWD_MAX_PIECES * 4];
    int crowd;

    int size;
    float spacing;
    int origin_x;
    int origin_z;

    bool float_blending_probed;
    bool float_blending_ok;
    bool force_rgba8;
    bool valid;

    uint64_t placed_key;
    uint64_t built_key;
    uint64_t builds;

    // Per-frame packed object wake state.
    float records[GPU_SDL_WAKE_STAMP_PIECES * 3 * 4]; // 3 rows x 256 vec4s
    WakeStampQuad quads[WAKE_STAMP_MAX_QUADS];
    int quad_count;
    int count;
    int players;
    int pieces;
    int outside;
    float life;
    float traffic_life;
    bool has_records;
    bool dirty_build;
};

static SDL_GPUGraphicsPipeline *create_stamp_pipeline(GpuSdlDevice *dev, SDL_GPUShader *vs,
    SDL_GPUShader *fs, SDL_GPUTextureFormat format, bool additive, bool vertices)
{
    static const SDL_GPUVertexBufferDescription vb = {
        .slot = 0,
        .pitch = sizeof(WakeStampVertex),
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    static const SDL_GPUVertexAttribute attrs[3] = {
        { .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = offsetof(WakeStampVertex, pos) },
        { .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = offsetof(WakeStampVertex, world) },
        { .location = 2,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,
            .offset = offsetof(WakeStampVertex, piece) },
    };
    SDL_GPUColorTargetDescription color_desc = {
        .format = format,
        .blend_state = {
            .enable_blend = additive,
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
        },
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &vb,
            .num_vertex_buffers = vertices ? 1u : 0u,
            .vertex_attributes = attrs,
            .num_vertex_attributes = vertices ? 3u : 0u,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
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

// Self-probe: add (-0.75, 0.5, 1.25, 0.125) twice via ONE+ONE blending into a 1x1 RGBA16F
// target, verify (-1.5, 1.0, 2.5, 0.25) on GPU into a 1x1 RGBA8 verdict texture, and read back
// only the 4-byte verdict.
static bool run_float_blend_probe(GpuSdlWakeStamp *stamp)
{
    GpuSdlDevice *dev = stamp->device;
    if (!dev->info.rgba16f_supported || !stamp->pipe_rgba16f_add || !stamp->pipe_rgba8_replace) {
        return false;
    }

    SDL_GPUTextureCreateInfo field_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = 1,
        .height = 1,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *field = SDL_CreateGPUTexture(dev->gpu, &field_info);
    if (!field) {
        return false;
    }

    SDL_GPUTextureCreateInfo verdict_info = field_info;
    verdict_info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUTexture *verdict = SDL_CreateGPUTexture(dev->gpu, &verdict_info);
    if (!verdict) {
        SDL_ReleaseGPUTexture(dev->gpu, field);
        return false;
    }

    static const WakeStampVertex probe_quad[6] = {
        { { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f },
        { { 1.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f },
        { { 1.0f, 1.0f }, { 0.0f, 0.0f }, 0.0f },
        { { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f },
        { { 1.0f, 1.0f }, { 0.0f, 0.0f }, 0.0f },
        { { 0.0f, 1.0f }, { 0.0f, 0.0f }, 0.0f },
    };

    SDL_GPUTransferBuffer *up_tb = SDL_CreateGPUTransferBuffer(dev->gpu,
        &(SDL_GPUTransferBufferCreateInfo) {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
            .size = sizeof(probe_quad),
        });
    SDL_GPUTransferBuffer *down_tb = SDL_CreateGPUTransferBuffer(dev->gpu,
        &(SDL_GPUTransferBufferCreateInfo) {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
            .size = 4u,
        });
    if (!up_tb || !down_tb) {
        if (up_tb) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, up_tb);
        }
        if (down_tb) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, down_tb);
        }
        SDL_ReleaseGPUTexture(dev->gpu, verdict);
        SDL_ReleaseGPUTexture(dev->gpu, field);
        return false;
    }

    void *mapped_up = SDL_MapGPUTransferBuffer(dev->gpu, up_tb, false);
    if (!mapped_up) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, up_tb);
        SDL_ReleaseGPUTransferBuffer(dev->gpu, down_tb);
        SDL_ReleaseGPUTexture(dev->gpu, verdict);
        SDL_ReleaseGPUTexture(dev->gpu, field);
        return false;
    }
    memcpy(mapped_up, probe_quad, sizeof(probe_quad));
    SDL_UnmapGPUTransferBuffer(dev->gpu, up_tb);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev->gpu);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, up_tb);
        SDL_ReleaseGPUTransferBuffer(dev->gpu, down_tb);
        SDL_ReleaseGPUTexture(dev->gpu, verdict);
        SDL_ReleaseGPUTexture(dev->gpu, field);
        return false;
    }

    // 1. Upload probe quad vertices.
    SDL_GPUCopyPass *up_copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUBuffer(up_copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = up_tb, .offset = 0 },
        &(SDL_GPUBufferRegion) {
            .buffer = stamp->quad_vb, .offset = 0, .size = sizeof(probe_quad) },
        true);
    SDL_EndGPUCopyPass(up_copy);

    WakeStampVsUniforms vsu = { 0 };
    BoatMat4 ortho = gpu_sdl_mat4_ortho_zo(0.0f, 1.0f, 1.0f, 0.0f, -10.0f, 10.0f);
    gpu_sdl_mat4_pack_column_major(ortho, vsu.mvp);
    SDL_GPUBufferBinding vbuf = { .buffer = stamp->quad_vb, .offset = 0 };
    SDL_GPUTexture *rec_tex
        = stamp->records_tex ? stamp->records_tex->texture : stamp->dummy_rgba8->texture;

    // 2. Render Pass 1: clear 1x1 RGBA16F to 0 and add probeValue twice.
    SDL_GPUColorTargetInfo field_ct = {
        .texture = field,
        .clear_color = { 0.0f, 0.0f, 0.0f, 0.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *p1 = SDL_BeginGPURenderPass(cmd, &field_ct, 1, NULL);
    if (p1) {
        WakeStampFsUniforms fsu1 = {
            .probe_value = { -0.75f, 0.5f, 1.25f, 0.125f },
            .stamp_params = { 1, 0, 0, 0 },
        };
        SDL_GPUTextureSamplerBinding binds1[2] = {
            { .texture = rec_tex, .sampler = dev->nearest_clamp },
            { .texture = stamp->dummy_rgba8->texture, .sampler = dev->nearest_clamp },
        };
        SDL_BindGPUGraphicsPipeline(p1, stamp->pipe_rgba16f_add);
        SDL_BindGPUVertexBuffers(p1, 0, &vbuf, 1);
        SDL_BindGPUFragmentSamplers(p1, 0, binds1, 2);
        SDL_PushGPUVertexUniformData(cmd, 0, &vsu, sizeof(vsu));
        SDL_PushGPUFragmentUniformData(cmd, 0, &fsu1, sizeof(fsu1));
        SDL_DrawGPUPrimitives(p1, 6, 1, 0, 0);
        SDL_DrawGPUPrimitives(p1, 6, 1, 0, 0);
        SDL_EndGPURenderPass(p1);
    }

    // 3. Render Pass 2: compare field(0, 0) against 2 * probeValue into 1x1 RGBA8 verdict.
    SDL_GPUColorTargetInfo verdict_ct = {
        .texture = verdict,
        .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *p2 = SDL_BeginGPURenderPass(cmd, &verdict_ct, 1, NULL);
    if (p2) {
        WakeStampFsUniforms fsu2 = {
            .probe_value = { -1.5f, 1.0f, 2.5f, 0.25f },
            .stamp_params = { 2, 0, 0, 0 },
        };
        SDL_GPUTextureSamplerBinding binds2[2] = {
            { .texture = rec_tex, .sampler = dev->nearest_clamp },
            { .texture = field, .sampler = dev->nearest_clamp },
        };
        SDL_BindGPUGraphicsPipeline(p2, stamp->pipe_rgba8_replace);
        SDL_BindGPUVertexBuffers(p2, 0, &vbuf, 1);
        SDL_BindGPUFragmentSamplers(p2, 0, binds2, 2);
        SDL_PushGPUVertexUniformData(cmd, 0, &vsu, sizeof(vsu));
        SDL_PushGPUFragmentUniformData(cmd, 0, &fsu2, sizeof(fsu2));
        SDL_DrawGPUPrimitives(p2, 6, 1, 0, 0);
        SDL_EndGPURenderPass(p2);
    }

    // 4. Read back 4-byte verdict.
    SDL_GPUCopyPass *down_copy = SDL_BeginGPUCopyPass(cmd);
    SDL_DownloadFromGPUTexture(down_copy,
        &(SDL_GPUTextureRegion) { .texture = verdict, .w = 1, .h = 1, .d = 1 },
        &(SDL_GPUTextureTransferInfo) {
            .transfer_buffer = down_tb, .offset = 0, .pixels_per_row = 1, .rows_per_layer = 1 });
    SDL_EndGPUCopyPass(down_copy);

    bool passed = false;
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence) {
        if (SDL_WaitForGPUFences(dev->gpu, true, &fence, 1)) {
            const uint8_t *px = SDL_MapGPUTransferBuffer(dev->gpu, down_tb, false);
            if (px) {
                passed = px[0] > 128u;
                SDL_UnmapGPUTransferBuffer(dev->gpu, down_tb);
            }
        }
        SDL_ReleaseGPUFence(dev->gpu, fence);
    }

    SDL_ReleaseGPUTransferBuffer(dev->gpu, up_tb);
    SDL_ReleaseGPUTransferBuffer(dev->gpu, down_tb);
    SDL_ReleaseGPUTexture(dev->gpu, verdict);
    SDL_ReleaseGPUTexture(dev->gpu, field);
    return passed;
}

static bool allocate_stamp_target(GpuSdlWakeStamp *stamp)
{
    GpuSdlDevice *dev = stamp->device;
    if (stamp->target) {
        SDL_ReleaseGPUTexture(dev->gpu, stamp->target);
        stamp->target = NULL;
    }
    stamp->valid = false;
    if (stamp->size < 2 || !(stamp->spacing > 0.0f)) {
        return false;
    }

    bool use_rgba16f = stamp->float_blending_ok && !stamp->force_rgba8;
    SDL_GPUTextureFormat fmt = use_rgba16f ? SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT
                                           : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = fmt,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)stamp->size,
        .height = (Uint32)stamp->size,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    stamp->target = SDL_CreateGPUTexture(dev->gpu, &info);
    if (!stamp->target && use_rgba16f) {
        // Fall back to RGBA8 if RGBA16F allocation failed despite probe.
        fmt = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.format = fmt;
        stamp->target = SDL_CreateGPUTexture(dev->gpu, &info);
    }
    if (!stamp->target) {
        gpu_sdl_device_set_error(dev, "create wake stamp target");
        return false;
    }
    stamp->target_format = fmt;
    return true;
}

static bool create_crowd(GpuSdlWakeStamp *stamp)
{
    GpuSdlDevice *dev = stamp->device;
    SDL_GPUShader *vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_WAKE_CROWD_VERT);
    SDL_GPUShader *fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_WAKE_CROWD_FRAG);
    if (vs && fs) {
        stamp->pipe_crowd = create_stamp_pipeline(
            dev, vs, fs, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, true, false);
    }
    if (vs) {
        SDL_ReleaseGPUShader(dev->gpu, vs);
    }
    if (fs) {
        SDL_ReleaseGPUShader(dev->gpu, fs);
    }
    stamp->crowd_buffer = SDL_CreateGPUBuffer(dev->gpu,
        &(SDL_GPUBufferCreateInfo) { .usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ,
            .size = WAKE_CROWD_MAX_PIECES * sizeof(WakeCrowdPiece) });
    if (!stamp->pipe_crowd || !stamp->crowd_buffer) {
        gpu_sdl_device_set_error(dev, "create the wakes of many boats");
        return false;
    }
    return true;
}

GpuSdlWakeStamp *gpu_sdl_wake_stamp_create(
    GpuSdlDevice *device, int size, float spacing, bool force_rgba8_fallback)
{
    if (!device || !device->gpu) {
        return NULL;
    }
    if (size <= 0) {
        size = GPU_SDL_WAKE_STAMP_SIZE;
    }
    if (!(spacing > 0.0f)) {
        spacing = GPU_SDL_WAKE_STAMP_SPACING;
    }

    GpuSdlWakeStamp *stamp = calloc(1, sizeof(*stamp));
    if (!stamp) {
        return NULL;
    }
    stamp->device = device;
    stamp->size = size;
    stamp->spacing = spacing;
    stamp->force_rgba8 = force_rgba8_fallback;

    stamp->quad_verts = calloc(WAKE_STAMP_MAX_VERTS, sizeof(*stamp->quad_verts));
    if (!stamp->quad_verts) {
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }

    SDL_GPUBufferCreateInfo vb_info = {
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size = (Uint32)(WAKE_STAMP_MAX_VERTS * sizeof(WakeStampVertex)),
    };
    stamp->quad_vb = SDL_CreateGPUBuffer(device->gpu, &vb_info);
    if (!stamp->quad_vb) {
        gpu_sdl_device_set_error(device, "create wake stamp vertex buffer");
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }

    stamp->dummy_rgba8 = gpu_sdl_texture_create_white(device);
    if (!stamp->dummy_rgba8) {
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }
    if (device->info.rgba32f_supported) {
        stamp->records_tex
            = gpu_sdl_texture_create_rgba32f(device, GPU_SDL_WAKE_STAMP_PIECES, 3, NULL);
        if (!stamp->records_tex) {
            gpu_sdl_wake_stamp_destroy(stamp);
            return NULL;
        }
    }

    SDL_GPUShader *vs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_WAKE_STAMP_VERT);
    SDL_GPUShader *fs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_WAKE_STAMP_FRAG);
    if (!vs || !fs) {
        if (vs) {
            SDL_ReleaseGPUShader(device->gpu, vs);
        }
        if (fs) {
            SDL_ReleaseGPUShader(device->gpu, fs);
        }
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }

    if (device->info.rgba16f_supported) {
        stamp->pipe_rgba16f_add = create_stamp_pipeline(
            device, vs, fs, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, true, true);
    }
    stamp->pipe_rgba8_add
        = create_stamp_pipeline(device, vs, fs, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, true, true);
    stamp->pipe_rgba8_replace
        = create_stamp_pipeline(device, vs, fs, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, false, true);
    SDL_ReleaseGPUShader(device->gpu, vs);
    SDL_ReleaseGPUShader(device->gpu, fs);

    if (!stamp->pipe_rgba8_add || !stamp->pipe_rgba8_replace) {
        gpu_sdl_device_set_error(device, "create wake stamp pipelines");
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }

    stamp->float_blending_ok = run_float_blend_probe(stamp);
    if (stamp->float_blending_ok && !create_crowd(stamp)) {
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }
    stamp->float_blending_probed = true;

    if (!allocate_stamp_target(stamp)) {
        gpu_sdl_wake_stamp_destroy(stamp);
        return NULL;
    }
    return stamp;
}

void gpu_sdl_wake_stamp_destroy(GpuSdlWakeStamp *stamp)
{
    if (!stamp) {
        return;
    }
    GpuSdlDevice *dev = stamp->device;
    if (dev && dev->gpu) {
        if (stamp->target) {
            SDL_ReleaseGPUTexture(dev->gpu, stamp->target);
        }
        if (stamp->quad_vb) {
            SDL_ReleaseGPUBuffer(dev->gpu, stamp->quad_vb);
        }
        if (stamp->crowd_buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, stamp->crowd_buffer);
        }
        if (stamp->pipe_crowd) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, stamp->pipe_crowd);
        }
        if (stamp->pipe_rgba16f_add) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, stamp->pipe_rgba16f_add);
        }
        if (stamp->pipe_rgba8_add) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, stamp->pipe_rgba8_add);
        }
        if (stamp->pipe_rgba8_replace) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, stamp->pipe_rgba8_replace);
        }
        gpu_sdl_texture_destroy(dev, stamp->records_tex);
        gpu_sdl_texture_destroy(dev, stamp->dummy_rgba8);
    }
    free(stamp->quad_verts);
    free(stamp);
}

bool gpu_sdl_wake_stamp_resize(GpuSdlWakeStamp *stamp, int size, float spacing)
{
    if (!stamp || !stamp->device || stamp->device->frame_cmd != NULL || size < 2
        || !(spacing > 0.0f)) {
        return false;
    }
    stamp->size = size;
    stamp->spacing = spacing;
    return allocate_stamp_target(stamp);
}

bool gpu_sdl_wake_stamp_set_force_rgba8(GpuSdlWakeStamp *stamp, bool force_rgba8)
{
    if (!stamp || !stamp->device || stamp->device->frame_cmd != NULL) {
        return false;
    }
    if (stamp->force_rgba8 == force_rgba8) {
        return true;
    }
    stamp->force_rgba8 = force_rgba8;
    return allocate_stamp_target(stamp);
}

bool gpu_sdl_wake_stamp_float_blending_supported(const GpuSdlWakeStamp *stamp)
{
    return stamp ? stamp->float_blending_ok : false;
}

bool gpu_sdl_wake_stamp_is_rgba16f(const GpuSdlWakeStamp *stamp)
{
    return stamp && stamp->target != NULL
        && stamp->target_format == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
}

bool gpu_sdl_wake_stamp_valid(const GpuSdlWakeStamp *stamp) { return stamp && stamp->valid; }

void gpu_sdl_wake_stamp_rect(const GpuSdlWakeStamp *stamp, float rect[4])
{
    if (!stamp || !rect || stamp->size <= 0 || !(stamp->spacing > 0.0f)) {
        if (rect) {
            rect[0] = rect[1] = rect[2] = rect[3] = 0.0f;
        }
        return;
    }
    float extent = (float)stamp->size * stamp->spacing;
    rect[0] = (float)stamp->origin_x * stamp->spacing;
    rect[1] = (float)stamp->origin_z * stamp->spacing;
    rect[2] = 1.0f / extent;
    rect[3] = 0.5f / (float)stamp->size;
}

int gpu_sdl_wake_stamp_pieces(const GpuSdlWakeStamp *stamp) { return stamp ? stamp->pieces : 0; }
int gpu_sdl_wake_stamp_crowd(const GpuSdlWakeStamp *stamp) { return stamp ? stamp->crowd : 0; }
int gpu_sdl_wake_stamp_outside(const GpuSdlWakeStamp *stamp) { return stamp ? stamp->outside : 0; }
int gpu_sdl_wake_stamp_count(const GpuSdlWakeStamp *stamp) { return stamp ? stamp->count : 0; }
int gpu_sdl_wake_stamp_players(const GpuSdlWakeStamp *stamp) { return stamp ? stamp->players : 0; }
float gpu_sdl_wake_stamp_life(const GpuSdlWakeStamp *stamp) { return stamp ? stamp->life : 16.0f; }
float gpu_sdl_wake_stamp_traffic_life(const GpuSdlWakeStamp *stamp)
{
    return stamp ? stamp->traffic_life : 0.0f;
}

static void add_quad(GpuSdlWakeStamp *stamp, int piece, BoatVec2 centre, BoatVec2 direction,
    BoatVec2 normal, float u, float v0, float v1)
{
    if (stamp->quad_count >= WAKE_STAMP_MAX_QUADS) {
        return;
    }
    WakeStampQuad *quad = &stamp->quads[stamp->quad_count++];
    float us[4] = { -u, -u, u, u };
    float vs[4] = { v0, v1, v1, v0 };
    for (int i = 0; i < 4; ++i) {
        quad->corners[i] = boat_vec2_add(centre,
            boat_vec2_add(boat_vec2_scale(direction, us[i]), boat_vec2_scale(normal, vs[i])));
    }
    quad->piece = piece;
}

static uint64_t hash_records_key(const float *origins, const float *parameters, int count,
    int players, float life, float traffic_life, int origin_x, int origin_z, bool is_rgba16f)
{
    uint64_t key = UINT64_C(14695981039346656037);
    const float *arrays[2] = { origins, parameters };
    float scalars[7] = { (float)count, (float)players, life, traffic_life, (float)origin_x,
        (float)origin_z, is_rgba16f ? 1.0f : 0.0f };
    for (int k = 0; k < 3; ++k) {
        const uint8_t *bytes = k < 2 ? (const uint8_t *)arrays[k] : (const uint8_t *)scalars;
        size_t sz = k < 2 ? (size_t)count * 4u * sizeof(float) : sizeof(scalars);
        for (size_t i = 0; i < sz; ++i) {
            key = (key ^ bytes[i]) * UINT64_C(1099511628211);
        }
    }
    return key;
}

bool gpu_sdl_wake_stamp_prepare(GpuSdlWakeStamp *stamp, BoatVec2 centre,
    const BoatWakeObjects *player_objects, const BoatWakeObjects *traffic_objects,
    const BoatWakeCrowd *crowd, double time, bool stamping_enabled)
{
    if (!stamp) {
        return false;
    }
    stamp->count = 0;
    stamp->players = 0;
    stamp->pieces = 0;
    stamp->outside = 0;
    stamp->quad_count = 0;
    stamp->crowd = 0;
    stamp->has_records = false;
    stamp->dirty_build = false;
    stamp->life = player_objects ? (float)player_objects->life_ticks / 120.0f : 16.0f;
    stamp->traffic_life = traffic_objects ? (float)traffic_objects->life_ticks / 120.0f : 0.0f;

    if (!player_objects && !traffic_objects && !crowd) {
        return true;
    }

    memset(stamp->records, 0, sizeof(stamp->records));
    float *origins = stamp->records;
    float *parameters = stamp->records + GPU_SDL_WAKE_STAMP_PIECES * 4;
    float *outside = stamp->records + GPU_SDL_WAKE_STAMP_PIECES * 8;

    int players = player_objects ? boat_wake_objects_pack(player_objects, origins, parameters) : 0;
    int count = players;
    if (traffic_objects && players < GPU_SDL_WAKE_STAMP_PIECES) {
        float t_orig[BOAT_OBJECT_CAPACITY * 4];
        float t_param[BOAT_OBJECT_CAPACITY * 4];
        int tc = boat_wake_objects_pack(traffic_objects, t_orig, t_param);
        int avail = GPU_SDL_WAKE_STAMP_PIECES - players;
        if (tc > avail) {
            tc = avail;
        }
        if (tc > 0) {
            memcpy(origins + (size_t)players * 4u, t_orig, (size_t)tc * 4u * sizeof(float));
            memcpy(parameters + (size_t)players * 4u, t_param, (size_t)tc * 4u * sizeof(float));
            count += tc;
        }
    }
    stamp->count = count;
    stamp->players = players;
    stamp->has_records = true;

    if (!stamping_enabled || !stamp->target) {
        return true;
    }

    int origin_x = 0;
    int origin_z = 0;
    gpu_sdl_wake_stamp_origin(centre, stamp->size, stamp->spacing, &origin_x, &origin_z);
    stamp->origin_x = origin_x;
    stamp->origin_z = origin_z;
    stamp->placed_key = hash_records_key(origins, parameters, count, players, stamp->life,
        stamp->traffic_life, origin_x, origin_z, gpu_sdl_wake_stamp_is_rgba16f(stamp));
    if (crowd && gpu_sdl_wake_stamp_is_rgba16f(stamp)) {
        // The middle of the field, in simulation X/Z.
        const float half = .5f * (float)stamp->size * stamp->spacing;
        const BoatVec2 middle = { -((float)origin_x * stamp->spacing + half),
            (float)origin_z * stamp->spacing + half };
        stamp->crowd = boat_wake_crowd_pack(crowd, middle, half, time, stamp->crowd_places,
            stamp->crowd_shapes, WAKE_CROWD_MAX_PIECES);
        if (stamp->crowd > 0) { // They move with the clock alone.
            uint64_t clock;
            memcpy(&clock, &time, sizeof(clock));
            stamp->placed_key = (stamp->placed_key ^ clock ^ (uint64_t)stamp->crowd ^ crowd->tick)
                * UINT64_C(1099511628211);
        }
    }

    float lo_x = ((float)origin_x + 0.5f) * stamp->spacing;
    float hi_x = lo_x + (float)(stamp->size - 1) * stamp->spacing;
    float lo_z = ((float)origin_z + 0.5f) * stamp->spacing;
    float hi_z = lo_z + (float)(stamp->size - 1) * stamp->spacing;

    for (int i = 0; i < count && i < GPU_SDL_WAKE_STAMP_PIECES; ++i) {
        const float *a = origins + 4 * i;
        const float *b = parameters + 4 * i;
        float piece_life
            = (i >= players && stamp->traffic_life > 0.0f) ? stamp->traffic_life : stamp->life;
        float span = b[0] * b[3];
        float young = fmaxf(b[1] - span, 0.0f);
        float old = fminf(b[1] + span, piece_life - span);
        if (b[1] <= 0.0f || young >= old || b[2] == 0.0f) {
            continue;
        }
        float inner = 0.9f + 2.4f * young - 7.0f;
        float outer = 0.9f + 2.4f * old + 2.0f;
        float v0 = inner > 0.5f ? sqrtf(inner * inner - 0.25f) : 0.0f;
        BoatVec2 middle = { a[0], a[1] };
        BoatVec2 direction = { a[2], a[3] };
        BoatVec2 normal = { -direction.y, direction.x };
        int first = stamp->quad_count;
        if (v0 > 0.0f) {
            add_quad(stamp, i, middle, direction, normal, b[0], v0, outer);
            add_quad(stamp, i, middle, direction, normal, b[0], -outer, -v0);
        } else {
            add_quad(stamp, i, middle, direction, normal, b[0], -outer, outer);
        }
        ++stamp->pieces;
        bool reaches = false;
        for (int q = first; q < stamp->quad_count; ++q) {
            for (int c = 0; c < 4; ++c) {
                BoatVec2 p = stamp->quads[q].corners[c];
                reaches |= p.x < lo_x || p.x > hi_x || p.y < lo_z || p.y > hi_z;
            }
        }
        if (reaches && stamp->outside < GPU_SDL_WAKE_STAMP_PIECES) {
            outside[4 * stamp->outside++] = (float)i;
        }
    }

    stamp->dirty_build = (!stamp->valid || stamp->built_key != stamp->placed_key);
    if (stamp->dirty_build && stamp->quad_count > 0) {
        float inv_spacing = 1.0f / stamp->spacing;
        static const int tri_order[6] = { 0, 1, 2, 0, 2, 3 };
        for (int q = 0; q < stamp->quad_count; ++q) {
            const WakeStampQuad *quad = &stamp->quads[q];
            for (int k = 0; k < 6; ++k) {
                BoatVec2 p = quad->corners[tri_order[k]];
                WakeStampVertex *v = &stamp->quad_verts[q * 6 + k];
                v->pos[0] = p.x * inv_spacing - (float)stamp->origin_x;
                v->pos[1] = p.y * inv_spacing - (float)stamp->origin_z;
                v->world[0] = p.x;
                v->world[1] = p.y;
                v->piece = (float)quad->piece;
            }
        }
    }
    return true;
}

bool gpu_sdl_wake_stamp_upload(GpuSdlWakeStamp *stamp, GpuSdlUploads *uploads)
{
    if (!stamp || !uploads) {
        return false;
    }
    if (!stamp->has_records || !stamp->records_tex) {
        return true;
    }
    if (!gpu_sdl_texture_upload_rgba32f_rows(
            stamp->device, uploads, stamp->records_tex, stamp->records, 3)) {
        return false;
    }
    if (stamp->dirty_build && stamp->quad_count > 0) {
        size_t bytes = (size_t)stamp->quad_count * 6 * sizeof(WakeStampVertex);
        void *room = gpu_sdl_uploads_to_buffer(stamp->device, uploads, stamp->quad_vb, bytes);
        if (!room) {
            return false;
        }
        memcpy(room, stamp->quad_verts, bytes);
    }
    if (stamp->dirty_build && stamp->crowd > 0) {
        WakeCrowdPiece *room = gpu_sdl_uploads_to_buffer(stamp->device, uploads,
            stamp->crowd_buffer, (size_t)stamp->crowd * sizeof(WakeCrowdPiece));
        if (!room) {
            return false;
        }
        for (int i = 0; i < stamp->crowd; ++i) {
            memcpy(room[i].place, stamp->crowd_places + 4 * i, sizeof(room[i].place));
            memcpy(room[i].shape, stamp->crowd_shapes + 4 * i, sizeof(room[i].shape));
        }
    }
    return true;
}

bool gpu_sdl_wake_stamp_record_pass(
    GpuSdlWakeStamp *stamp, SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *fallback_tex)
{
    if (!stamp || !cmd || !stamp->has_records || !stamp->target || !stamp->dirty_build) {
        return true;
    }
    GpuSdlDevice *dev = stamp->device;
    bool is_rgba16f = gpu_sdl_wake_stamp_is_rgba16f(stamp);
    SDL_GPUGraphicsPipeline *pipe = is_rgba16f ? stamp->pipe_rgba16f_add : stamp->pipe_rgba8_add;
    if (!pipe) {
        return true;
    }

    SDL_GPUColorTargetInfo ct = {
        .texture = stamp->target,
        .clear_color = { 0.0f, 0.0f, 0.0f, 0.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    if (!pass) {
        gpu_sdl_device_set_error(dev, "begin wake stamp render pass");
        return false;
    }

    if (stamp->quad_count > 0) {
        WakeStampVsUniforms vsu = { 0 };
        BoatMat4 ortho = gpu_sdl_mat4_ortho_zo(
            0.0f, (float)stamp->size, (float)stamp->size, 0.0f, -10.0f, 10.0f);
        gpu_sdl_mat4_pack_column_major(ortho, vsu.mvp);

        WakeStampFsUniforms fsu = {
            .stamp_params = { 0, stamp->players, is_rgba16f ? 0 : 1, 0 },
            .wake_lives = { stamp->life, stamp->traffic_life, 0.0f, 0.0f },
        };

        SDL_GPUTexture *rec_tex = stamp->records_tex ? stamp->records_tex->texture : fallback_tex;
        SDL_GPUTextureSamplerBinding binds[2] = {
            { .texture = rec_tex, .sampler = dev->nearest_clamp },
            { .texture = fallback_tex, .sampler = dev->nearest_clamp },
        };
        SDL_GPUBufferBinding vbuf = { .buffer = stamp->quad_vb, .offset = 0 };

        SDL_BindGPUGraphicsPipeline(pass, pipe);
        SDL_BindGPUVertexBuffers(pass, 0, &vbuf, 1);
        SDL_BindGPUFragmentSamplers(pass, 0, binds, 2);
        SDL_PushGPUVertexUniformData(cmd, 0, &vsu, sizeof(vsu));
        SDL_PushGPUFragmentUniformData(cmd, 0, &fsu, sizeof(fsu));
        SDL_DrawGPUPrimitives(pass, (Uint32)(stamp->quad_count * 6), 1, 0, 0);
    }
    if (stamp->crowd > 0) {
        const WakeCrowdUniforms uniforms
            = { { (float)stamp->origin_x * stamp->spacing, (float)stamp->origin_z * stamp->spacing,
                (float)stamp->size * stamp->spacing, BOAT_OBJECT_LIFE_TICKS / 120.0f } };
        SDL_BindGPUGraphicsPipeline(pass, stamp->pipe_crowd);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &stamp->crowd_buffer, 1);
        SDL_PushGPUVertexUniformData(cmd, 0, &uniforms, sizeof(uniforms));
        SDL_PushGPUFragmentUniformData(cmd, 0, &uniforms, sizeof(uniforms));
        SDL_DrawGPUPrimitives(pass, WAKE_CROWD_VERTICES, (Uint32)stamp->crowd, 0, 0);
    }

    SDL_EndGPURenderPass(pass);
    stamp->valid = true;
    stamp->built_key = stamp->placed_key;
    stamp->dirty_build = false;
    ++stamp->builds;
    return true;
}

SDL_GPUTexture *gpu_sdl_wake_stamp_records_texture(const GpuSdlWakeStamp *stamp)
{
    return (stamp && stamp->records_tex) ? stamp->records_tex->texture : NULL;
}

SDL_GPUTexture *gpu_sdl_wake_stamp_field_texture(const GpuSdlWakeStamp *stamp)
{
    return stamp ? stamp->target : NULL;
}
