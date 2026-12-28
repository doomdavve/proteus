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

// Upload packed mesh data into an existing copy pass (for dynamic per-frame updates).
bool gpu_sdl_mesh_upload_in_copy_pass(GpuSdlDevice *device, SDL_GPUCopyPass *copy_pass,
    GpuSdlMesh *mesh, const GpuSdlPackedMesh *packed, SDL_GPUTransferBuffer **out_transfer);

// Upload ROWS (<= texture->height) of RGBA32F float data into an existing copy pass.
bool gpu_sdl_texture_upload_rgba32f_rows_in_copy_pass(GpuSdlDevice *device,
    SDL_GPUCopyPass *copy_pass, GpuSdlTexture *texture, const float *texels, int rows,
    SDL_GPUTransferBuffer **out_transfer);

// Internal wake-stamp frame pass hooks (shared with gpu_sdl_scene.c).
bool gpu_sdl_wake_stamp_prepare(GpuSdlWakeStamp *stamp, BoatVec2 centre,
    const BoatWakeObjects *player_objects, const BoatWakeObjects *traffic_objects,
    bool stamping_enabled);
bool gpu_sdl_wake_stamp_upload_in_copy_pass(GpuSdlWakeStamp *stamp, SDL_GPUCopyPass *copy,
    SDL_GPUTransferBuffer **out_records_tb, SDL_GPUTransferBuffer **out_quads_tb);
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
