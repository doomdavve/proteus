#ifndef PROTEUS_GPU_SDL_MESH_H
#define PROTEUS_GPU_SDL_MESH_H

// GPU mesh and RGBA8 texture upload helpers for proteus_gpu_sdl (RE3.2).
// Keeps <SDL3/SDL.h> out of public headers.

#include "core/geometry3d.h"
#include "platform/boat_image.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_math.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct GpuSdlMesh GpuSdlMesh;
typedef struct GpuSdlTexture GpuSdlTexture;

// Upload a pre-packed mesh (vertex + 32-bit index buffers) to DEVICE.
// Must be called outside an active frame pass (submits an immediate upload command buffer).
GpuSdlMesh *gpu_sdl_mesh_upload_packed(GpuSdlDevice *device, const GpuSdlPackedMesh *packed);

// Pack and upload a Mesh3D (or triangle subset) to DEVICE.
GpuSdlMesh *gpu_sdl_mesh_upload_mesh3d(GpuSdlDevice *device, const Mesh3D *source,
    const unsigned int *triangle_indices, size_t triangle_count, GpuSdlNormalMode normal_mode);

// Replace MESH's GPU vertex/index contents (growing buffers if needed).
bool gpu_sdl_mesh_update_packed(
    GpuSdlDevice *device, GpuSdlMesh *mesh, const GpuSdlPackedMesh *packed);

void gpu_sdl_mesh_destroy(GpuSdlDevice *device, GpuSdlMesh *mesh);

uint32_t gpu_sdl_mesh_vertex_count(const GpuSdlMesh *mesh);
uint32_t gpu_sdl_mesh_index_count(const GpuSdlMesh *mesh);
BoatBoundingBox gpu_sdl_mesh_bounds(const GpuSdlMesh *mesh);

// Upload a top-left RGBA8 BoatImage as a 2D GPU texture (nearest-sampled).
GpuSdlTexture *gpu_sdl_texture_upload_image(
    GpuSdlDevice *device, const BoatImage *image, bool repeat);

// Replace an existing RGBA8 GPU texture's contents with IMAGE (must match width and height).
// Records into DEVICE's active frame command buffer when inside a frame, or submits immediately.
bool gpu_sdl_texture_update_image(
    GpuSdlDevice *device, GpuSdlTexture *texture, const BoatImage *image);

// Upload a top-left RGBA8 BoatImage with a full CPU-generated 2x2 box-filtered mipmap chain
// (for trilinear-filtered tiling textures such as nordicTile).
GpuSdlTexture *gpu_sdl_texture_upload_image_mipmaps(
    GpuSdlDevice *device, const BoatImage *image, bool repeat);

// Create a 1x1 opaque white RGBA8 fallback texture.
GpuSdlTexture *gpu_sdl_texture_create_white(GpuSdlDevice *device);

// Create a sampled R32G32B32A32_FLOAT data texture (e.g. facadeData, lightClusters).
// If INITIAL_TEXELS is non-NULL, uploads WIDTH * HEIGHT * 4 floats; otherwise zero-initializes.
GpuSdlTexture *gpu_sdl_texture_create_rgba32f(
    GpuSdlDevice *device, int width, int height, const float *initial_texels);

void gpu_sdl_texture_destroy(GpuSdlDevice *device, GpuSdlTexture *texture);
void gpu_sdl_texture_size(const GpuSdlTexture *texture, int *width, int *height);

#endif
