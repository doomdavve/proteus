#ifndef PROTEUS_GPU_SDL_INTERNAL_H
#define PROTEUS_GPU_SDL_INTERNAL_H

// Private SDL_GPU structures shared ONLY among src/render/gpu_sdl_*.c files.
// Never include this header from public headers or outside proteus_gpu_sdl.

#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"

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
    SDL_GPUTextureFormat swapchain_format;

    int logical_width;
    int logical_height;
    SDL_GPUTexture *color_target;
    SDL_GPUTexture *depth_target;

    SDL_GPUSampler *nearest_clamp;
    SDL_GPUSampler *nearest_repeat;
    SDL_GPUBuffer *quad_buffer;
    SDL_GPUGraphicsPipeline *present_pipeline;

    SDL_GPUTransferBuffer *download_buffer;
    uint32_t download_size;

    SDL_GPUCommandBuffer *frame_cmd;
    bool present_flip_x;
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
};

void gpu_sdl_device_set_error(GpuSdlDevice *device, const char *context);

// Create a shader from the embedded proteus_gpu_sdl shader bundle (MSL on macOS;
// SPIR-V/DXIL hook point for RE3.3).
SDL_GPUShader *gpu_sdl_create_embedded_shader(GpuSdlDevice *device, SDL_GPUShaderStage stage,
    const char *entrypoint, uint32_t num_samplers, uint32_t num_uniform_buffers);

// Upload packed mesh data into an existing copy pass (for dynamic per-frame updates).
bool gpu_sdl_mesh_upload_in_copy_pass(GpuSdlDevice *device, SDL_GPUCopyPass *copy_pass,
    GpuSdlMesh *mesh, const GpuSdlPackedMesh *packed, SDL_GPUTransferBuffer **out_transfer);

#endif
