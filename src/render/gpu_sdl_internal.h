#ifndef PROTEUS_GPU_SDL_INTERNAL_H
#define PROTEUS_GPU_SDL_INTERNAL_H

// Private SDL_GPU structures shared ONLY among src/render/gpu_sdl_*.c files.
// Never include this header from public headers or outside proteus_gpu_sdl, except in
// tests/render/validate_gpu_sdl_sea.c, which reads the water pass back.

#include "core/boat_wake_objects.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_scene.h"
#include "render/gpu_sdl_shaders_gen.h"
#include "render/gpu_sdl_wake_stamp.h"
#include "render/gpu_sdl_water_history.h"

#include <SDL3/SDL.h>

enum {
    GPU_SDL_ERROR_MAX = 256,
};

struct GpuSdlDevice {
    SDL_GPUDevice *gpu;
    SDL_Window *window;
    GpuSdlDeviceInfo info;
    SDL_GPUTextureFormat color_format;
    SDL_GPUTextureFormat depth_format;
    SDL_GPUTextureFormat shadow_depth_format;
    SDL_GPUTextureFormat swapchain_format;

    int logical_width;
    int logical_height;
    SDL_GPUTexture *color_target;
    SDL_GPUTexture *depth_target;
    SDL_GPUTexture *scene_depth;
    bool scene_depth_supported;

    SDL_GPUSampler *nearest_clamp;
    SDL_GPUSampler *nearest_repeat;
    SDL_GPUSampler *linear_clamp;
    SDL_GPUSampler *trilinear_repeat;
    SDL_GPUBuffer *quad_buffer;
    SDL_GPUGraphicsPipeline *present_pipeline;

    SDL_GPUTransferBuffer *download_buffer;
    uint32_t download_size;

    SDL_GPUCommandBuffer *frame_cmd;
    GpuSdlPresentTimes present_times;
    uint64_t frame_serial; // SDL reuses command buffers, so FRAME_CMD does not name a frame.
    bool present_flip_x;
    char *shader_dir;
    char error[GPU_SDL_ERROR_MAX];
};

struct GpuSdlMesh {
    SDL_GPUBuffer *vertex_buffer;
    SDL_GPUBuffer *index_buffer;
    uint32_t vertex_capacity_bytes;
    uint32_t index_capacity_bytes;
    uint32_t vertex_count;
    uint32_t index_count;
    BoatBoundingBox bounds;
};

struct GpuSdlTexture {
    SDL_GPUTexture *texture;
    int width;
    int height;
    bool repeat;
    bool rgba32f;
};

bool gpu_sdl_device_acquire_swapchain(
    GpuSdlDevice *device, SDL_GPUTexture **texture, Uint32 *width, Uint32 *height);
void gpu_sdl_device_set_error(GpuSdlDevice *device, const char *context);

// Create a shader from the SDL_shadercross-generated multi-format bundle (MSL / SPIR-V / DXIL)
// using its reflected resource counts and matching SDL_GetGPUShaderFormats(device).
SDL_GPUShader *gpu_sdl_create_shader_bundle(GpuSdlDevice *device, GpuSdlShaderId id);

// One reused transfer buffer for everything a copy pass uploads. A piece reserves its room and
// writes it there; END records the copies. The memory is write-combined: never read it back.
enum {
    // A mesh is two pieces: every hull and flag, then the water, props, lights, wakes, instances.
    GPU_SDL_UPLOADS_MAX = 2 * (WATERFRONT_HARBOR_HULLS + WATERFRONT_RIVALS + 2) + 12,
};
typedef struct GpuSdlPendingUpload {
    SDL_GPUBuffer *buffer; // Or TEXTURE.
    SDL_GPUTexture *texture;
    uint32_t offset, size;
    uint32_t width, rows;
} GpuSdlPendingUpload;
typedef struct GpuSdlUploads {
    SDL_GPUTransferBuffer *buffer;
    uint32_t capacity, used;
    uint8_t *mapped;
    SDL_GPUCopyPass *pass;
    int pending_count;
    GpuSdlPendingUpload pending[GPU_SDL_UPLOADS_MAX];
} GpuSdlUploads;
void gpu_sdl_uploads_begin(GpuSdlUploads *uploads, SDL_GPUCopyPass *pass);
// Room for BYTES that replace the start of BUFFER, or below for a mesh or the first ROWS of
// TEXTURE. The caller fills all of it before the next call. NULL or false on failure.
void *gpu_sdl_uploads_to_buffer(
    GpuSdlDevice *device, GpuSdlUploads *uploads, SDL_GPUBuffer *buffer, uint64_t bytes);
// Room for new contents of MESH, whose buffers are already large enough.
bool gpu_sdl_uploads_to_mesh(GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMesh *mesh,
    uint32_t vertex_count, uint32_t index_count, GpuSdlVertex **vertices, uint32_t **indices);
void *gpu_sdl_uploads_to_texture(GpuSdlDevice *device, GpuSdlUploads *uploads,
    SDL_GPUTexture *texture, uint32_t width, uint32_t rows, uint32_t texel_bytes);
void gpu_sdl_uploads_end(GpuSdlDevice *device, GpuSdlUploads *uploads);
void gpu_sdl_uploads_destroy(GpuSdlDevice *device, GpuSdlUploads *uploads);

// Replace MESH with all of SOURCE, flat shaded, packed straight into UPLOADS.
bool gpu_sdl_mesh_upload_flat(
    GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMesh *mesh, const Mesh3D *source);

// Upload ROWS (<= texture->height) of RGBA32F float data.
bool gpu_sdl_texture_upload_rgba32f_rows(GpuSdlDevice *device, GpuSdlUploads *uploads,
    GpuSdlTexture *texture, const float *texels, int rows);

// Internal wake-stamp frame pass hooks (shared with gpu_sdl_scene.c).
bool gpu_sdl_wake_stamp_prepare(GpuSdlWakeStamp *stamp, BoatVec2 centre,
    const BoatWakeObjects *player_objects, const BoatWakeObjects *traffic_objects,
    bool stamping_enabled);
bool gpu_sdl_wake_stamp_upload(GpuSdlWakeStamp *stamp, GpuSdlUploads *uploads);
bool gpu_sdl_wake_stamp_record_pass(
    GpuSdlWakeStamp *stamp, SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *fallback_tex);
SDL_GPUTexture *gpu_sdl_wake_stamp_records_texture(const GpuSdlWakeStamp *stamp);
SDL_GPUTexture *gpu_sdl_wake_stamp_field_texture(const GpuSdlWakeStamp *stamp);

// Internal water-history frame pass hooks (shared with gpu_sdl_scene.c).
int gpu_sdl_water_history_advance_cmd(GpuSdlWaterHistory *history, SDL_GPUCommandBuffer *cmd,
    const GpuSdlWaterHistoryInput *input, SDL_GPUTexture *fallback_tex);
SDL_GPUTexture *gpu_sdl_water_history_texture(const GpuSdlWaterHistory *history);

// Internal RGBA8 texture readback helpers (shared by gpu_sdl_device.c and gpu_sdl_rearview.c).
bool gpu_sdl_device_readback_texture_end_frame(
    GpuSdlDevice *device, SDL_GPUTexture *texture, int width, int height, BoatImage *out_image);
bool gpu_sdl_device_readback_texture(
    GpuSdlDevice *device, SDL_GPUTexture *texture, int width, int height, BoatImage *out_image);

// Internal parameterized scene target render hook (shared by gpu_sdl_scene.c and
// gpu_sdl_rearview.c). Renders into caller-supplied color/depth/scene_depth targets without HDR
// bloom or AA downsample, preserving main scene stats when OUT_STATS is NULL.
typedef struct GpuSdlRenderTarget {
    SDL_GPUTexture *color_tex;
    SDL_GPUTexture *depth_tex;
    SDL_GPUTexture *scene_depth_tex;
    int width;
    int height;
    bool is_hdr;
    bool emissive_hdr;
    float detail_scale;
} GpuSdlRenderTarget;

bool gpu_sdl_scene_render_target(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, const GpuSdlRenderTarget *target, GpuSdlSceneStats *out_stats);

#endif
