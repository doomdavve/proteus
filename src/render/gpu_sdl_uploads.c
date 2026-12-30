#include "render/gpu_sdl_internal.h"

enum {
    // D3D12 copies a texture through a second buffer unless its data starts on this boundary.
    PIECE_ALIGNMENT = 512,
    FIRST_CAPACITY = 128 * 1024,
};

void gpu_sdl_uploads_begin(GpuSdlUploads *uploads, SDL_GPUCopyPass *pass)
{
    uploads->pass = pass;
    uploads->used = 0;
    uploads->pending_count = 0;
}

void gpu_sdl_uploads_end(GpuSdlDevice *device, GpuSdlUploads *uploads)
{
    if (uploads->mapped) {
        SDL_UnmapGPUTransferBuffer(device->gpu, uploads->buffer);
        uploads->mapped = NULL;
    }
    for (int i = 0; i < uploads->pending_count; ++i) {
        const GpuSdlPendingUpload *piece = &uploads->pending[i];
        if (piece->buffer) {
            SDL_UploadToGPUBuffer(uploads->pass,
                &(SDL_GPUTransferBufferLocation) {
                    .transfer_buffer = uploads->buffer, .offset = piece->offset },
                &(SDL_GPUBufferRegion) {
                    .buffer = piece->buffer, .offset = piece->at, .size = piece->size },
                piece->at == 0);
        } else {
            SDL_UploadToGPUTexture(uploads->pass,
                &(SDL_GPUTextureTransferInfo) { .transfer_buffer = uploads->buffer,
                    .offset = piece->offset,
                    .pixels_per_row = piece->width,
                    .rows_per_layer = piece->rows },
                &(SDL_GPUTextureRegion) {
                    .texture = piece->texture, .w = piece->width, .h = piece->rows, .d = 1 },
                false);
        }
    }
    uploads->pending_count = 0;
}

void gpu_sdl_uploads_destroy(GpuSdlDevice *device, GpuSdlUploads *uploads)
{
    if (uploads->buffer) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, uploads->buffer);
    }
    *uploads = (GpuSdlUploads) { 0 };
}

// Records what the full buffer holds, then continues in one that has room for the whole frame.
static bool grow(GpuSdlDevice *device, GpuSdlUploads *uploads, uint64_t needed)
{
    uint64_t capacity = uploads->capacity ? uploads->capacity : FIRST_CAPACITY;
    while (capacity < needed) {
        capacity *= 2;
    }
    if (capacity > UINT32_MAX) {
        gpu_sdl_device_set_error(device, "upload is too large");
        return false;
    }
    SDL_GPUTransferBuffer *larger = SDL_CreateGPUTransferBuffer(device->gpu,
        &(SDL_GPUTransferBufferCreateInfo) {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (uint32_t)capacity });
    if (!larger) {
        gpu_sdl_device_set_error(device, "create upload buffer");
        return false;
    }
    gpu_sdl_uploads_end(device, uploads);
    if (uploads->buffer) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, uploads->buffer); // SDL waits for the GPU.
    }
    uploads->buffer = larger;
    uploads->capacity = (uint32_t)capacity;
    uploads->used = 0;
    return true;
}

static void *reserve(
    GpuSdlDevice *device, GpuSdlUploads *uploads, uint64_t bytes, GpuSdlPendingUpload **piece)
{
    if (bytes == 0 || bytes > UINT32_MAX) {
        return NULL;
    }
    if (uploads->pending_count + 2 > GPU_SDL_UPLOADS_MAX) {
        gpu_sdl_device_set_error(device, "too many uploads in one pass");
        return NULL;
    }
    uint64_t at
        = ((uint64_t)uploads->used + PIECE_ALIGNMENT - 1) / PIECE_ALIGNMENT * PIECE_ALIGNMENT;
    if (at + bytes > uploads->capacity) {
        if (!grow(device, uploads, at + bytes)) {
            return NULL;
        }
        at = 0;
    }
    if (!uploads->mapped) {
        // Cycling takes a buffer that no frame in flight still reads.
        uploads->mapped = SDL_MapGPUTransferBuffer(device->gpu, uploads->buffer, true);
        if (!uploads->mapped) {
            gpu_sdl_device_set_error(device, "map upload buffer");
            return NULL;
        }
    }
    uploads->used = (uint32_t)(at + bytes);
    *piece = &uploads->pending[uploads->pending_count++];
    **piece = (GpuSdlPendingUpload) { .offset = (uint32_t)at, .size = (uint32_t)bytes };
    return uploads->mapped + at;
}

void *gpu_sdl_uploads_to_buffer(
    GpuSdlDevice *device, GpuSdlUploads *uploads, SDL_GPUBuffer *buffer, uint64_t bytes)
{
    GpuSdlPendingUpload *piece = NULL;
    void *room = buffer ? reserve(device, uploads, bytes, &piece) : NULL;
    if (room) {
        piece->buffer = buffer;
    }
    return room;
}

bool gpu_sdl_uploads_to_mesh(GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMesh *mesh,
    uint32_t first, uint32_t vertex_count, uint32_t index_count, GpuSdlVertex **vertices,
    uint32_t **indices)
{
    const uint64_t vertex_bytes = (uint64_t)vertex_count * sizeof(GpuSdlVertex);
    const uint64_t index_bytes = (uint64_t)index_count * sizeof(uint32_t);
    // Reserved together: a second reservation could move on to another buffer.
    GpuSdlPendingUpload *piece = NULL;
    uint8_t *room = reserve(device, uploads, vertex_bytes + index_bytes, &piece);
    if (!room) {
        return false;
    }
    piece->buffer = mesh->vertex_buffer;
    piece->at = first * (uint32_t)sizeof(GpuSdlVertex);
    piece->size = (uint32_t)vertex_bytes;
    uploads->pending[uploads->pending_count++] = (GpuSdlPendingUpload) {
        .buffer = mesh->index_buffer,
        .at = first * (uint32_t)sizeof(uint32_t),
        .offset = piece->offset + (uint32_t)vertex_bytes,
        .size = (uint32_t)index_bytes,
    };
    *vertices = (GpuSdlVertex *)(void *)room;
    *indices = (uint32_t *)(void *)(room + vertex_bytes);
    return true;
}

void *gpu_sdl_uploads_to_texture(GpuSdlDevice *device, GpuSdlUploads *uploads,
    SDL_GPUTexture *texture, uint32_t width, uint32_t rows, uint32_t texel_bytes)
{
    GpuSdlPendingUpload *piece = NULL;
    void *room
        = texture ? reserve(device, uploads, (uint64_t)width * rows * texel_bytes, &piece) : NULL;
    if (room) {
        piece->texture = texture;
        piece->width = width;
        piece->rows = rows;
    }
    return room;
}
