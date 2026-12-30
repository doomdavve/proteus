#include "render/gpu_sdl_mesh.h"

#include "core/boat_math.h"
#include "render/gpu_sdl_internal.h"

#include <stdlib.h>
#include <string.h>

// A mesh that outgrows its buffers changes often, so it gets room to grow again.
static uint32_t grown(uint32_t capacity, uint32_t needed)
{
    return capacity && capacity <= UINT32_MAX / 2 && 2 * capacity > needed ? 2 * capacity : needed;
}

static bool ensure_mesh_buffers(
    GpuSdlDevice *device, GpuSdlMesh *mesh, uint32_t vbytes, uint32_t ibytes)
{
    if (vbytes > mesh->vertex_capacity_bytes) {
        const uint32_t bytes = grown(mesh->vertex_capacity_bytes, vbytes);
        SDL_GPUBufferCreateInfo vinfo = {
            .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
            .size = bytes,
        };
        SDL_GPUBuffer *vbuf = SDL_CreateGPUBuffer(device->gpu, &vinfo);
        if (!vbuf) {
            gpu_sdl_device_set_error(device, "create mesh vertex buffer");
            return false;
        }
        if (mesh->vertex_buffer) {
            SDL_ReleaseGPUBuffer(device->gpu, mesh->vertex_buffer);
        }
        mesh->vertex_buffer = vbuf;
        mesh->vertex_capacity_bytes = bytes;
    }
    if (ibytes > mesh->index_capacity_bytes) {
        const uint32_t bytes = grown(mesh->index_capacity_bytes, ibytes);
        SDL_GPUBufferCreateInfo iinfo = {
            .usage = SDL_GPU_BUFFERUSAGE_INDEX,
            .size = bytes,
        };
        SDL_GPUBuffer *ibuf = SDL_CreateGPUBuffer(device->gpu, &iinfo);
        if (!ibuf) {
            gpu_sdl_device_set_error(device, "create mesh index buffer");
            return false;
        }
        if (mesh->index_buffer) {
            SDL_ReleaseGPUBuffer(device->gpu, mesh->index_buffer);
        }
        mesh->index_buffer = ibuf;
        mesh->index_capacity_bytes = bytes;
    }
    return true;
}

static bool reserve_mesh(GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMesh *mesh,
    uint64_t vertex_count, uint64_t index_count, GpuSdlVertex **vertices, uint32_t **indices)
{
    const uint64_t vbytes = vertex_count * sizeof(GpuSdlVertex);
    const uint64_t ibytes = index_count * sizeof(uint32_t);
    return vbytes + ibytes <= UINT32_MAX
        && ensure_mesh_buffers(device, mesh, (uint32_t)vbytes, (uint32_t)ibytes)
        && gpu_sdl_uploads_to_mesh(device, uploads, mesh, 0, (uint32_t)vertex_count,
            (uint32_t)index_count, vertices, indices);
}

bool gpu_sdl_mesh_upload_flat(
    GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMesh *mesh, const Mesh3D *source)
{
    if (!mesh || !source) {
        return false;
    }
    uint32_t count = 0;
    BoatBoundingBox bounds = { 0 };
    if (source->triangle_count > 0) {
        GpuSdlVertex *vertices = NULL;
        uint32_t *indices = NULL;
        const uint64_t corners = (uint64_t)source->triangle_count * 3;
        if (source->triangle_count > UINT32_MAX / 3
            || !reserve_mesh(device, uploads, mesh, corners, corners, &vertices, &indices)) {
            return false;
        }
        count = (uint32_t)corners;
        bounds = gpu_sdl_pack_flat_into(source, vertices, indices);
    }
    mesh->vertex_count = count;
    mesh->index_count = count;
    mesh->bounds = bounds;
    return true;
}

bool gpu_sdl_mesh_upload_vertices(GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMesh *mesh,
    const GpuSdlVertex *vertices, uint32_t count, BoatBoundingBox bounds)
{
    if (count > 0) {
        GpuSdlVertex *room = NULL;
        uint32_t *indices = NULL;
        if (!reserve_mesh(device, uploads, mesh, count, count, &room, &indices)) {
            return false;
        }
        memcpy(room, vertices, count * sizeof(*room));
        for (uint32_t i = 0; i < count; ++i) {
            indices[i] = i;
        }
    }
    mesh->vertex_count = count;
    mesh->index_count = count;
    mesh->bounds = bounds;
    return true;
}

bool gpu_sdl_mesh_stream_begin(GpuSdlDevice *device, GpuSdlMeshStream *stream, uint32_t vertices)
{
    gpu_sdl_mesh_stream_cancel(device, stream);
    if (vertices == 0 || vertices > UINT32_MAX / sizeof(GpuSdlVertex)) {
        return false;
    }
    GpuSdlMesh *mesh = calloc(1, sizeof(*mesh));
    if (!mesh
        || !ensure_mesh_buffers(device, mesh, vertices * (uint32_t)sizeof(GpuSdlVertex),
            vertices * (uint32_t)sizeof(uint32_t))) {
        gpu_sdl_mesh_destroy(device, mesh);
        return false;
    }
    *stream = (GpuSdlMeshStream) { .mesh = mesh, .capacity = vertices };
    return true;
}

GpuSdlVertex *gpu_sdl_mesh_stream_slice(
    GpuSdlDevice *device, GpuSdlUploads *uploads, GpuSdlMeshStream *stream, uint32_t count)
{
    GpuSdlVertex *vertices = NULL;
    uint32_t *indices = NULL;
    if (!stream->mesh || count == 0 || count > stream->capacity - stream->filled
        || !gpu_sdl_uploads_to_mesh(
            device, uploads, stream->mesh, stream->filled, count, count, &vertices, &indices)) {
        return NULL;
    }
    for (uint32_t i = 0; i < count; ++i) {
        indices[i] = stream->filled + i;
    }
    stream->filled += count;
    return vertices;
}

void gpu_sdl_mesh_stream_bound(GpuSdlMeshStream *stream, BoatBoundingBox slice)
{
    GpuSdlMesh *mesh = stream->mesh;
    // The mesh has no vertices until it is taken; here they say that it has bounds.
    mesh->bounds = mesh->vertex_count
        ? (BoatBoundingBox) { boat_vec3_min(mesh->bounds.min, slice.min),
              boat_vec3_max(mesh->bounds.max, slice.max) }
        : slice;
    mesh->vertex_count = stream->filled;
}

GpuSdlMesh *gpu_sdl_mesh_stream_take(GpuSdlMeshStream *stream)
{
    if (!stream->mesh || stream->filled < stream->capacity) {
        return NULL;
    }
    GpuSdlMesh *mesh = stream->mesh;
    mesh->vertex_count = stream->filled;
    mesh->index_count = stream->filled;
    *stream = (GpuSdlMeshStream) { 0 };
    return mesh;
}

void gpu_sdl_mesh_stream_cancel(GpuSdlDevice *device, GpuSdlMeshStream *stream)
{
    gpu_sdl_mesh_destroy(device, stream->mesh);
    *stream = (GpuSdlMeshStream) { 0 };
}

bool gpu_sdl_mesh_update_packed(
    GpuSdlDevice *device, GpuSdlMesh *mesh, const GpuSdlPackedMesh *packed)
{
    if (!device || !device->gpu || !mesh || !packed) {
        return false;
    }
    if (packed->vertex_count == 0 || packed->index_count == 0) {
        mesh->vertex_count = 0;
        mesh->index_count = 0;
        mesh->bounds = (BoatBoundingBox) { 0 };
        return true;
    }

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        gpu_sdl_device_set_error(device, "acquire mesh upload command buffer");
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        gpu_sdl_device_set_error(device, "begin mesh upload copy pass");
        (void)SDL_SubmitGPUCommandBuffer(cmd);
        return false;
    }
    GpuSdlUploads uploads = { 0 };
    GpuSdlVertex *vertices = NULL;
    uint32_t *indices = NULL;
    gpu_sdl_uploads_begin(&uploads, copy);
    bool ok = reserve_mesh(
        device, &uploads, mesh, packed->vertex_count, packed->index_count, &vertices, &indices);
    if (ok) {
        memcpy(vertices, packed->vertices, packed->vertex_count * sizeof(*vertices));
        memcpy(indices, packed->indices, packed->index_count * sizeof(*indices));
        mesh->vertex_count = packed->vertex_count;
        mesh->index_count = packed->index_count;
        mesh->bounds = packed->bounds;
    }
    gpu_sdl_uploads_end(device, &uploads);
    SDL_EndGPUCopyPass(copy);
    bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    gpu_sdl_uploads_destroy(device, &uploads);
    if (!submitted) {
        gpu_sdl_device_set_error(device, "submit mesh upload command buffer");
        return false;
    }
    return ok;
}

GpuSdlMesh *gpu_sdl_mesh_upload_packed(GpuSdlDevice *device, const GpuSdlPackedMesh *packed)
{
    if (!device || !device->gpu || !packed) {
        return NULL;
    }
    GpuSdlMesh *mesh = calloc(1, sizeof(*mesh));
    if (!mesh) {
        return NULL;
    }
    if (!gpu_sdl_mesh_update_packed(device, mesh, packed)) {
        gpu_sdl_mesh_destroy(device, mesh);
        return NULL;
    }
    return mesh;
}

GpuSdlMesh *gpu_sdl_mesh_upload_mesh3d(GpuSdlDevice *device, const Mesh3D *source,
    const unsigned int *triangle_indices, size_t triangle_count, GpuSdlNormalMode normal_mode)
{
    GpuSdlPackedMesh packed = { 0 };
    if (!gpu_sdl_pack_mesh3d(source, triangle_indices, triangle_count, normal_mode, &packed)) {
        return NULL;
    }
    GpuSdlMesh *mesh = gpu_sdl_mesh_upload_packed(device, &packed);
    gpu_sdl_packed_mesh_free(&packed);
    return mesh;
}

void gpu_sdl_mesh_destroy(GpuSdlDevice *device, GpuSdlMesh *mesh)
{
    if (!mesh) {
        return;
    }
    if (device && device->gpu) {
        if (mesh->vertex_buffer) {
            SDL_ReleaseGPUBuffer(device->gpu, mesh->vertex_buffer);
        }
        if (mesh->index_buffer) {
            SDL_ReleaseGPUBuffer(device->gpu, mesh->index_buffer);
        }
    }
    free(mesh);
}

uint32_t gpu_sdl_mesh_vertex_count(const GpuSdlMesh *mesh) { return mesh ? mesh->vertex_count : 0; }

uint32_t gpu_sdl_mesh_index_count(const GpuSdlMesh *mesh) { return mesh ? mesh->index_count : 0; }

BoatBoundingBox gpu_sdl_mesh_bounds(const GpuSdlMesh *mesh)
{
    return mesh ? mesh->bounds : (BoatBoundingBox) { 0 };
}

GpuSdlTexture *gpu_sdl_texture_upload_image(
    GpuSdlDevice *device, const BoatImage *image, bool repeat)
{
    if (!device || !device->gpu || !boat_image_is_valid(image)) {
        return NULL;
    }
    uint64_t bytes64 = (uint64_t)image->width * (uint64_t)image->height * 4u;
    if (bytes64 == 0 || bytes64 > UINT32_MAX || bytes64 > BOAT_IMAGE_MAX_BYTES) {
        return NULL;
    }
    uint32_t bytes = (uint32_t)bytes64;

    GpuSdlTexture *tex = calloc(1, sizeof(*tex));
    if (!tex) {
        return NULL;
    }
    tex->width = image->width;
    tex->height = image->height;
    tex->repeat = repeat;

    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)image->width,
        .height = (Uint32)image->height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    tex->texture = SDL_CreateGPUTexture(device->gpu, &info);
    if (!tex->texture) {
        gpu_sdl_device_set_error(device, "create 2D texture");
        free(tex);
        return NULL;
    }

    SDL_GPUTransferBufferCreateInfo tinfo = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = bytes,
    };
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device->gpu, &tinfo);
    if (!upload) {
        gpu_sdl_device_set_error(device, "create texture upload transfer buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    void *mapped = SDL_MapGPUTransferBuffer(device->gpu, upload, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "map texture upload transfer buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    memcpy(mapped, image->pixels, bytes);
    SDL_UnmapGPUTransferBuffer(device->gpu, upload);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "acquire texture upload command buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUTexture(copy,
        &(SDL_GPUTextureTransferInfo) {
            .transfer_buffer = upload,
            .offset = 0,
            .pixels_per_row = (Uint32)image->width,
            .rows_per_layer = (Uint32)image->height,
        },
        &(SDL_GPUTextureRegion) {
            .texture = tex->texture,
            .w = (Uint32)image->width,
            .h = (Uint32)image->height,
            .d = 1,
        },
        false);
    SDL_EndGPUCopyPass(copy);
    bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
    if (!submitted) {
        gpu_sdl_device_set_error(device, "submit texture upload command buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    return tex;
}

bool gpu_sdl_texture_update_image(
    GpuSdlDevice *device, GpuSdlTexture *texture, const BoatImage *image)
{
    if (!device || !device->gpu || !texture || !texture->texture || texture->rgba32f
        || !boat_image_is_valid(image) || image->width != texture->width
        || image->height != texture->height) {
        return false;
    }
    uint64_t bytes64 = (uint64_t)image->width * (uint64_t)image->height * 4u;
    if (bytes64 == 0 || bytes64 > UINT32_MAX || bytes64 > BOAT_IMAGE_MAX_BYTES) {
        return false;
    }
    uint32_t bytes = (uint32_t)bytes64;

    SDL_GPUTransferBufferCreateInfo tinfo = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = bytes,
    };
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device->gpu, &tinfo);
    if (!upload) {
        gpu_sdl_device_set_error(device, "create texture update transfer buffer");
        return false;
    }
    void *mapped = SDL_MapGPUTransferBuffer(device->gpu, upload, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "map texture update transfer buffer");
        return false;
    }
    memcpy(mapped, image->pixels, bytes);
    SDL_UnmapGPUTransferBuffer(device->gpu, upload);

    bool in_frame = device->frame_cmd != NULL;
    SDL_GPUCommandBuffer *cmd
        = in_frame ? device->frame_cmd : SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "acquire texture update command buffer");
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        if (!in_frame) {
            (void)SDL_SubmitGPUCommandBuffer(cmd);
        }
        gpu_sdl_device_set_error(device, "begin texture update copy pass");
        return false;
    }
    SDL_UploadToGPUTexture(copy,
        &(SDL_GPUTextureTransferInfo) {
            .transfer_buffer = upload,
            .offset = 0,
            .pixels_per_row = (Uint32)image->width,
            .rows_per_layer = (Uint32)image->height,
        },
        &(SDL_GPUTextureRegion) {
            .texture = texture->texture,
            .w = (Uint32)image->width,
            .h = (Uint32)image->height,
            .d = 1,
        },
        true);
    SDL_EndGPUCopyPass(copy);
    bool ok = true;
    if (!in_frame) {
        ok = SDL_SubmitGPUCommandBuffer(cmd);
        if (!ok) {
            gpu_sdl_device_set_error(device, "submit texture update command buffer");
        }
    }
    SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
    return ok;
}

GpuSdlTexture *gpu_sdl_texture_upload_image_mipmaps(
    GpuSdlDevice *device, const BoatImage *image, bool repeat)
{
    if (!device || !device->gpu || !boat_image_is_valid(image)) {
        return NULL;
    }
    int w = image->width;
    int h = image->height;
    uint32_t levels = 1u;
    if (w > 1 && h > 1 && (w & (w - 1)) == 0 && (h & (h - 1)) == 0) {
        int mw = w;
        int mh = h;
        while (mw > 1 || mh > 1) {
            mw = mw > 1 ? mw / 2 : 1;
            mh = mh > 1 ? mh / 2 : 1;
            levels++;
        }
    }
    if (levels == 1u) {
        return gpu_sdl_texture_upload_image(device, image, repeat);
    }

    uint64_t total_bytes64 = 0;
    {
        int mw = w;
        int mh = h;
        for (uint32_t lvl = 0; lvl < levels; ++lvl) {
            total_bytes64 += (uint64_t)mw * (uint64_t)mh * 4u;
            mw = mw > 1 ? mw / 2 : 1;
            mh = mh > 1 ? mh / 2 : 1;
        }
    }
    if (total_bytes64 == 0 || total_bytes64 > UINT32_MAX) {
        return NULL;
    }
    uint32_t total_bytes = (uint32_t)total_bytes64;

    GpuSdlTexture *tex = calloc(1, sizeof(*tex));
    if (!tex) {
        return NULL;
    }
    tex->width = w;
    tex->height = h;
    tex->repeat = repeat;

    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)w,
        .height = (Uint32)h,
        .layer_count_or_depth = 1,
        .num_levels = levels,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    tex->texture = SDL_CreateGPUTexture(device->gpu, &info);
    if (!tex->texture) {
        gpu_sdl_device_set_error(device, "create mipmapped 2D texture");
        free(tex);
        return NULL;
    }

    SDL_GPUTransferBufferCreateInfo tinfo = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = total_bytes,
    };
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device->gpu, &tinfo);
    if (!upload) {
        gpu_sdl_device_set_error(device, "create mipmap upload transfer buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    uint8_t *mapped = SDL_MapGPUTransferBuffer(device->gpu, upload, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "map mipmap upload transfer buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }

    uint32_t level_offsets[16] = { 0 };
    uint32_t level_w[16] = { 0 };
    uint32_t level_h[16] = { 0 };
    uint32_t offset = 0;
    uint32_t base_bytes = (uint32_t)((uint64_t)w * (uint64_t)h * 4u);
    memcpy(mapped, image->pixels, base_bytes);
    level_offsets[0] = 0;
    level_w[0] = (uint32_t)w;
    level_h[0] = (uint32_t)h;
    offset = base_bytes;

    for (uint32_t lvl = 1; lvl < levels && lvl < 16u; ++lvl) {
        uint32_t pw = level_w[lvl - 1];
        uint32_t ph = level_h[lvl - 1];
        uint32_t cw = pw > 1u ? pw / 2u : 1u;
        uint32_t ch = ph > 1u ? ph / 2u : 1u;
        const uint8_t *src = mapped + level_offsets[lvl - 1];
        uint8_t *dst = mapped + offset;
        for (uint32_t y = 0; y < ch; ++y) {
            uint32_t y0 = (y * 2u) % ph;
            uint32_t y1 = (y * 2u + 1u) % ph;
            for (uint32_t x = 0; x < cw; ++x) {
                uint32_t x0 = (x * 2u) % pw;
                uint32_t x1 = (x * 2u + 1u) % pw;
                const uint8_t *p00 = src + ((size_t)y0 * pw + x0) * 4u;
                const uint8_t *p10 = src + ((size_t)y0 * pw + x1) * 4u;
                const uint8_t *p01 = src + ((size_t)y1 * pw + x0) * 4u;
                const uint8_t *p11 = src + ((size_t)y1 * pw + x1) * 4u;
                uint8_t *out = dst + ((size_t)y * cw + x) * 4u;
                for (int c = 0; c < 4; ++c) {
                    out[c] = (uint8_t)(((unsigned)p00[c] + p10[c] + p01[c] + p11[c] + 2u) >> 2u);
                }
            }
        }
        level_offsets[lvl] = offset;
        level_w[lvl] = cw;
        level_h[lvl] = ch;
        offset += cw * ch * 4u;
    }
    SDL_UnmapGPUTransferBuffer(device->gpu, upload);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
        gpu_sdl_device_set_error(device, "acquire mipmap upload command buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    for (uint32_t lvl = 0; lvl < levels && lvl < 16u; ++lvl) {
        SDL_UploadToGPUTexture(copy,
            &(SDL_GPUTextureTransferInfo) {
                .transfer_buffer = upload,
                .offset = level_offsets[lvl],
                .pixels_per_row = level_w[lvl],
                .rows_per_layer = level_h[lvl],
            },
            &(SDL_GPUTextureRegion) {
                .texture = tex->texture,
                .mip_level = lvl,
                .w = level_w[lvl],
                .h = level_h[lvl],
                .d = 1,
            },
            false);
    }
    SDL_EndGPUCopyPass(copy);
    bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device->gpu, upload);
    if (!submitted) {
        gpu_sdl_device_set_error(device, "submit mipmap upload command buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    return tex;
}

GpuSdlTexture *gpu_sdl_texture_create_white(GpuSdlDevice *device)
{
    uint8_t white_px[4] = { 255, 255, 255, 255 };
    BoatImage img = { .width = 1, .height = 1, .pixels = white_px };
    return gpu_sdl_texture_upload_image(device, &img, false);
}

bool gpu_sdl_texture_upload_rgba32f_rows(GpuSdlDevice *device, GpuSdlUploads *uploads,
    GpuSdlTexture *texture, const float *texels, int rows)
{
    if (!texture || !texture->texture || !texture->rgba32f || !texels || rows <= 0
        || rows > texture->height) {
        return false;
    }
    const uint32_t texel_bytes = 4 * sizeof(float);
    void *room = gpu_sdl_uploads_to_texture(
        device, uploads, texture->texture, (uint32_t)texture->width, (uint32_t)rows, texel_bytes);
    if (!room) {
        return false;
    }
    memcpy(room, texels, (size_t)texture->width * (size_t)rows * texel_bytes);
    return true;
}

GpuSdlTexture *gpu_sdl_texture_create_rgba32f(
    GpuSdlDevice *device, int width, int height, const float *initial_texels)
{
    if (!device || !device->gpu || !device->info.rgba32f_supported || width <= 0 || height <= 0
        || width > BOAT_IMAGE_MAX_DIM || height > BOAT_IMAGE_MAX_DIM) {
        return NULL;
    }
    uint64_t bytes64 = (uint64_t)width * (uint64_t)height * 4u * sizeof(float);
    if (bytes64 == 0 || bytes64 > UINT32_MAX) {
        return NULL;
    }

    GpuSdlTexture *tex = calloc(1, sizeof(*tex));
    if (!tex) {
        return NULL;
    }
    tex->width = width;
    tex->height = height;
    tex->repeat = false;
    tex->rgba32f = true;

    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    tex->texture = SDL_CreateGPUTexture(device->gpu, &info);
    if (!tex->texture) {
        gpu_sdl_device_set_error(device, "create RGBA32F data texture");
        free(tex);
        return NULL;
    }

    float *zeros = NULL;
    const float *src = initial_texels;
    if (!src) {
        zeros = calloc((size_t)width * (size_t)height * 4u, sizeof(float));
        if (!zeros) {
            gpu_sdl_texture_destroy(device, tex);
            return NULL;
        }
        src = zeros;
    }

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device->gpu);
    if (!cmd) {
        free(zeros);
        gpu_sdl_device_set_error(device, "acquire RGBA32F upload command buffer");
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    GpuSdlUploads uploads = { 0 };
    bool ok = false;
    if (copy) {
        gpu_sdl_uploads_begin(&uploads, copy);
        ok = gpu_sdl_texture_upload_rgba32f_rows(device, &uploads, tex, src, height);
        gpu_sdl_uploads_end(device, &uploads);
        SDL_EndGPUCopyPass(copy);
    }
    bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    gpu_sdl_uploads_destroy(device, &uploads);
    free(zeros);
    if (!ok || !submitted) {
        gpu_sdl_texture_destroy(device, tex);
        return NULL;
    }
    return tex;
}

void gpu_sdl_texture_destroy(GpuSdlDevice *device, GpuSdlTexture *texture)
{
    if (!texture) {
        return;
    }
    if (device && device->gpu && texture->texture) {
        SDL_ReleaseGPUTexture(device->gpu, texture->texture);
    }
    free(texture);
}

void gpu_sdl_texture_size(const GpuSdlTexture *texture, int *width, int *height)
{
    if (width) {
        *width = texture ? texture->width : 0;
    }
    if (height) {
        *height = texture ? texture->height : 0;
    }
}
