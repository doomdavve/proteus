#include "render/gpu_sdl_ui.h"

#include "core/boat_math.h"
#include "platform/boat_bmfont.h"
#include "platform/boat_image.h"
#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_shaders_gen.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum {
    GPU_SDL_UI_SCISSOR_MAX = 16,
    GPU_SDL_UI_LAYERS_MAX = 4,
    GPU_SDL_UI_INIT_VERTEX_BYTES = 64 * 1024,
    GPU_SDL_UI_INIT_INDEX_BYTES = 32 * 1024,
};

typedef enum GpuSdlUiRunKind {
    GPU_SDL_UI_RUN_TRIANGLES = 0,
    GPU_SDL_UI_RUN_CONSOLE_BLUR = 1,
} GpuSdlUiRunKind;

typedef struct GpuSdlUiRun {
    GpuSdlUiRunKind kind;
    SDL_GPUTexture *texture;
    int tex_width;
    int tex_height;
    bool bilinear;
    GpuSdlUiBlendMode blend;
    bool has_scissor;
    BoatUiScissorRect scissor;
    uint32_t first_index;
    uint32_t index_count;
    BoatRect blur_src;
    BoatRect blur_dst;
} GpuSdlUiRun;

// What one target gets: a clear, perhaps, and runs [first_run, end_run).
typedef struct GpuSdlUiLayer {
    SDL_GPUTexture *target;
    int width, height;
    bool is_swapchain;
    bool clear;
    BoatColor clear_color;
    uint32_t first_run, end_run;
} GpuSdlUiLayer;

typedef struct FixtureVsUniforms {
    float mvp[16];
} FixtureVsUniforms;

typedef struct FixtureFsUniforms {
    float col_diffuse[4];
} FixtureFsUniforms;

typedef struct ConsoleBlurVsUniforms {
    float pos_rect[4];
    float uv_rect[4];
    float target_inv_size[4];
} ConsoleBlurVsUniforms;

typedef struct ConsoleBlurFsUniforms {
    float texel_size[4];
} ConsoleBlurFsUniforms;

struct GpuSdlUi {
    GpuSdlDevice *device;
    GpuSdlTexture *white_tex;
    BoatUiFont builtin_fallback;
    BoatUiFonts active_fonts;

    SDL_GPUGraphicsPipeline *fixture_color[GPU_SDL_UI_BLEND_COUNT];
    SDL_GPUGraphicsPipeline *fixture_swap[GPU_SDL_UI_BLEND_COUNT];
    SDL_GPUGraphicsPipeline *blur_color[GPU_SDL_UI_BLEND_COUNT];
    SDL_GPUGraphicsPipeline *blur_swap[GPU_SDL_UI_BLEND_COUNT];

    SDL_GPUTexture *overlay_tex;
    int overlay_width;
    int overlay_height;
    GpuSdlTexture overlay_view;

    SDL_GPUTexture *composite_tex;
    int composite_width;
    int composite_height;
    GpuSdlTexture composite_view;

    SDL_GPUTexture *blur_scratch_tex;
    int blur_scratch_width;
    int blur_scratch_height;

    GpuSdlTexture scene_view;

    SDL_GPUBuffer *vertex_buf;
    uint32_t vertex_buf_bytes;
    SDL_GPUBuffer *index_buf;
    uint32_t index_buf_bytes;
    SDL_GPUTransferBuffer *upload_tb;
    uint32_t upload_tb_bytes;

    // CPU recording buffers for every layer that is not drawn yet.
    BoatUiQuadVertex *vertices;
    uint32_t vertex_count;
    uint32_t vertex_capacity;
    uint32_t *indices;
    uint32_t index_count;
    uint32_t index_capacity;
    GpuSdlUiRun *runs;
    uint32_t run_count;
    uint32_t run_capacity;

    BoatUiScissorRect scissor_stack[GPU_SDL_UI_SCISSOR_MAX];
    int scissor_depth;

    // Finished layers wait here, so that all of them are uploaded in one copy pass.
    GpuSdlUiLayer layers[GPU_SDL_UI_LAYERS_MAX];
    int layer_count;
    uint64_t layer_frame; // The device's frame_serial the layers belong to.
    bool pass_active; // The last layer is being recorded.
    GpuSdlUiBlendMode pass_blend;
    int pass_width;
    int pass_height;
    BoatUiCanvas canvas;
    GpuSdlUiStats stats;

    // Per-frame cached swapchain texture (SDL_GPU allows one acquire per command buffer).
    uint64_t swap_frame; // The device's frame_serial the drawable below belongs to.
    SDL_GPUTexture *swap_tex;
    int swap_width;
    int swap_height;
    bool swap_acquired;
};

static SDL_GPUColorTargetBlendState make_blend_state(GpuSdlUiBlendMode mode)
{
    switch (mode) {
    case GPU_SDL_UI_BLEND_ALPHA:
    case GPU_SDL_UI_BLEND_PREMUL_ACCUM:
        return (SDL_GPUColorTargetBlendState) {
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true,
        };
    case GPU_SDL_UI_BLEND_PREMUL_COMPOSITE:
        return (SDL_GPUColorTargetBlendState) {
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true,
        };
    case GPU_SDL_UI_BLEND_OPAQUE:
    default:
        return (SDL_GPUColorTargetBlendState) {
            .enable_blend = false,
        };
    }
}

static SDL_GPUGraphicsPipeline *create_fixture_pipeline(GpuSdlDevice *device, SDL_GPUShader *vs,
    SDL_GPUShader *fs, SDL_GPUTextureFormat target_format, GpuSdlUiBlendMode blend)
{
    static const SDL_GPUVertexBufferDescription vb = {
        .slot = 0,
        .pitch = (Uint32)sizeof(BoatUiQuadVertex),
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    static const SDL_GPUVertexAttribute attrs[3] = {
        {
            .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = (Uint32)offsetof(BoatUiQuadVertex, pos),
        },
        {
            .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = (Uint32)offsetof(BoatUiQuadVertex, uv),
        },
        {
            .location = 2,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset = (Uint32)offsetof(BoatUiQuadVertex, color),
        },
    };
    SDL_GPUColorTargetDescription color_desc = {
        .format = target_format,
        .blend_state = make_blend_state(blend),
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &vb,
            .num_vertex_buffers = 1,
            .vertex_attributes = attrs,
            .num_vertex_attributes = 3,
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
    SDL_GPUGraphicsPipeline *pipe = SDL_CreateGPUGraphicsPipeline(device->gpu, &info);
    if (!pipe) {
        gpu_sdl_device_set_error(device, "create UI fixture graphics pipeline");
    }
    return pipe;
}

static SDL_GPUGraphicsPipeline *create_blur_pipeline(GpuSdlDevice *device, SDL_GPUShader *vs,
    SDL_GPUShader *fs, SDL_GPUTextureFormat target_format, GpuSdlUiBlendMode blend)
{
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
    SDL_GPUColorTargetDescription color_desc = {
        .format = target_format,
        .blend_state = make_blend_state(blend),
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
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
            .color_target_descriptions = &color_desc,
            .num_color_targets = 1,
            .has_depth_stencil_target = false,
        },
    };
    SDL_GPUGraphicsPipeline *pipe = SDL_CreateGPUGraphicsPipeline(device->gpu, &info);
    if (!pipe) {
        gpu_sdl_device_set_error(device, "create UI console_blur graphics pipeline");
    }
    return pipe;
}

static bool ensure_target_texture(GpuSdlDevice *device, SDL_GPUTexture **slot, int *slot_w,
    int *slot_h, int width, int height, SDL_GPUTextureUsageFlags usage)
{
    if (width <= 0 || height <= 0 || width > BOAT_IMAGE_MAX_DIM || height > BOAT_IMAGE_MAX_DIM) {
        return false;
    }
    if (*slot && *slot_w == width && *slot_h == height) {
        return true;
    }
    SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = device->color_format,
        .usage = usage,
        .width = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(device->gpu, &info);
    if (!tex) {
        gpu_sdl_device_set_error(device, "create UI offscreen texture");
        return false;
    }
    if (*slot) {
        SDL_ReleaseGPUTexture(device->gpu, *slot);
    }
    *slot = tex;
    *slot_w = width;
    *slot_h = height;
    return true;
}

static bool reserve_cpu_geometry(GpuSdlUi *ui, uint32_t add_verts, uint32_t add_indices)
{
    if (ui->vertex_count + add_verts > ui->vertex_capacity) {
        uint32_t next = ui->vertex_capacity ? ui->vertex_capacity * 2u : 1024u;
        while (next < ui->vertex_count + add_verts) {
            next *= 2u;
        }
        BoatUiQuadVertex *nv = realloc(ui->vertices, (size_t)next * sizeof(*nv));
        if (!nv) {
            return false;
        }
        ui->vertices = nv;
        ui->vertex_capacity = next;
    }
    if (ui->index_count + add_indices > ui->index_capacity) {
        uint32_t next = ui->index_capacity ? ui->index_capacity * 2u : 2048u;
        while (next < ui->index_count + add_indices) {
            next *= 2u;
        }
        uint32_t *ni = realloc(ui->indices, (size_t)next * sizeof(*ni));
        if (!ni) {
            return false;
        }
        ui->indices = ni;
        ui->index_capacity = next;
    }
    return true;
}

static bool reserve_run(GpuSdlUi *ui)
{
    if (ui->run_count + 1u > ui->run_capacity) {
        uint32_t next = ui->run_capacity ? ui->run_capacity * 2u : 64u;
        GpuSdlUiRun *nr = realloc(ui->runs, (size_t)next * sizeof(*nr));
        if (!nr) {
            return false;
        }
        ui->runs = nr;
        ui->run_capacity = next;
    }
    return true;
}

static bool same_scissor(BoatUiScissorRect a, BoatUiScissorRect b)
{
    return a.empty == b.empty && a.x == b.x && a.y == b.y && a.width == b.width
        && a.height == b.height;
}

static bool active_scissor(const GpuSdlUi *ui, BoatUiScissorRect *out)
{
    if (ui->scissor_depth <= 0) {
        return false;
    }
    *out = ui->scissor_stack[ui->scissor_depth - 1];
    return true;
}

static bool append_triangles(GpuSdlUi *ui, SDL_GPUTexture *texture, int tex_w, int tex_h,
    bool bilinear, GpuSdlUiBlendMode blend, const BoatUiQuadVertex *verts, uint32_t vcount,
    const uint32_t *rel_indices, uint32_t icount)
{
    if (!ui || !ui->pass_active || vcount == 0 || icount == 0) {
        return false;
    }
    BoatUiScissorRect sc = { 0 };
    bool has_sc = active_scissor(ui, &sc);
    if (has_sc && sc.empty) {
        return true;
    }
    SDL_GPUTexture *tex = texture ? texture : ui->white_tex->texture;
    if (!reserve_cpu_geometry(ui, vcount, icount)) {
        return false;
    }
    uint32_t base_v = ui->vertex_count;
    uint32_t first_i = ui->index_count;
    memcpy(ui->vertices + base_v, verts, (size_t)vcount * sizeof(*verts));
    for (uint32_t i = 0; i < icount; ++i) {
        ui->indices[first_i + i] = base_v + rel_indices[i];
    }
    ui->vertex_count += vcount;
    ui->index_count += icount;

    if (ui->run_count > ui->layers[ui->layer_count - 1].first_run) {
        GpuSdlUiRun *last = &ui->runs[ui->run_count - 1];
        if (last->kind == GPU_SDL_UI_RUN_TRIANGLES && last->texture == tex
            && last->bilinear == bilinear && last->blend == blend && last->has_scissor == has_sc
            && (!has_sc || same_scissor(last->scissor, sc))) {
            last->index_count += icount;
            return true;
        }
    }
    if (!reserve_run(ui)) {
        return false;
    }
    ui->runs[ui->run_count++] = (GpuSdlUiRun) {
        .kind = GPU_SDL_UI_RUN_TRIANGLES,
        .texture = tex,
        .tex_width = tex_w > 0 ? tex_w : 1,
        .tex_height = tex_h > 0 ? tex_h : 1,
        .bilinear = bilinear,
        .blend = blend,
        .has_scissor = has_sc,
        .scissor = sc,
        .first_index = first_i,
        .index_count = icount,
    };
    return true;
}

static void emit_solid_quad(
    GpuSdlUi *ui, BoatVec2 p0, BoatVec2 p1, BoatVec2 p2, BoatVec2 p3, BoatColor color)
{
    float r = (float)color.r / 255.0f;
    float g = (float)color.g / 255.0f;
    float b = (float)color.b / 255.0f;
    float a = (float)color.a / 255.0f;
    BoatUiQuadVertex v[4] = {
        { { p0.x, p0.y }, { 0.5f, 0.5f }, { r, g, b, a } },
        { { p1.x, p1.y }, { 0.5f, 0.5f }, { r, g, b, a } },
        { { p2.x, p2.y }, { 0.5f, 0.5f }, { r, g, b, a } },
        { { p3.x, p3.y }, { 0.5f, 0.5f }, { r, g, b, a } },
    };
    static const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
    (void)append_triangles(ui, NULL, 1, 1, false, ui->pass_blend, v, 4, idx, 6);
}

static void sdl_ui_fill_rect(void *ctx, BoatRect rect, BoatColor color)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    BoatUiQuadVertex v[4];
    boat_ui_pack_quad((BoatRect) { 0.0f, 0.0f, 1.0f, 1.0f }, 1, 1, rect, color, v);
    static const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
    (void)append_triangles(ui, NULL, 1, 1, false, ui->pass_blend, v, 4, idx, 6);
}

static void sdl_ui_stroke_rect(void *ctx, BoatRect rect, float thickness, BoatColor color)
{
    float t = thickness > 0.0f ? thickness : 1.0f;
    if (rect.width <= 2.0f * t || rect.height <= 2.0f * t) {
        sdl_ui_fill_rect(ctx, rect, color);
        return;
    }
    sdl_ui_fill_rect(ctx, (BoatRect) { rect.x, rect.y, rect.width, t }, color);
    sdl_ui_fill_rect(ctx, (BoatRect) { rect.x, rect.y + rect.height - t, rect.width, t }, color);
    sdl_ui_fill_rect(ctx, (BoatRect) { rect.x, rect.y + t, t, rect.height - 2.0f * t }, color);
    sdl_ui_fill_rect(
        ctx, (BoatRect) { rect.x + rect.width - t, rect.y + t, t, rect.height - 2.0f * t }, color);
}

static void sdl_ui_draw_line(void *ctx, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    float t = thickness > 0.0f ? thickness : 1.0f;
    float half = t * 0.5f;
    float ax = a.x + 0.5f;
    float ay = a.y + 0.5f;
    float bx = b.x + 0.5f;
    float by = b.y + 0.5f;
    float dx = bx - ax;
    float dy = by - ay;
    float len = hypotf(dx, dy);
    if (len < 1e-4f) {
        sdl_ui_fill_rect(ctx, (BoatRect) { ax - half, ay - half, t, t }, color);
        return;
    }
    float nx = (-dy / len) * half;
    float ny = (dx / len) * half;
    emit_solid_quad(ui, (BoatVec2) { ax + nx, ay + ny }, (BoatVec2) { bx + nx, by + ny },
        (BoatVec2) { bx - nx, by - ny }, (BoatVec2) { ax - nx, ay - ny }, color);
}

static void sdl_ui_fill_circle(void *ctx, BoatVec2 center, float radius, BoatColor color)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    int segs = (int)ceilf(radius * 2.5f);
    if (segs < 16) {
        segs = 16;
    }
    if (segs > 48) {
        segs = 48;
    }
    BoatUiQuadVertex verts[49];
    uint32_t idx[48 * 3];
    float r = (float)color.r / 255.0f;
    float g = (float)color.g / 255.0f;
    float b = (float)color.b / 255.0f;
    float a = (float)color.a / 255.0f;
    float cx = center.x + 0.5f;
    float cy = center.y + 0.5f;
    verts[0] = (BoatUiQuadVertex) { { cx, cy }, { 0.5f, 0.5f }, { r, g, b, a } };
    for (int i = 0; i < segs; ++i) {
        float ang = (2.0f * BOAT_PI * (float)i) / (float)segs;
        verts[i + 1] = (BoatUiQuadVertex) {
            { cx + cosf(ang) * radius, cy + sinf(ang) * radius },
            { 0.5f, 0.5f },
            { r, g, b, a },
        };
        idx[i * 3 + 0] = 0u;
        idx[i * 3 + 1] = (uint32_t)(i + 1);
        idx[i * 3 + 2] = (uint32_t)((i + 1) % segs + 1);
    }
    (void)append_triangles(ui, NULL, 1, 1, false, ui->pass_blend, verts, (uint32_t)(segs + 1), idx,
        (uint32_t)(segs * 3));
}

static void sdl_ui_stroke_circle(void *ctx, BoatVec2 center, float radius, BoatColor color)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    int segs = (int)ceilf(radius * 3.0f);
    if (segs < 24) {
        segs = 24;
    }
    if (segs > 64) {
        segs = 64;
    }
    float inner = radius - 0.5f;
    if (inner < 0.0f) {
        inner = 0.0f;
    }
    float outer = radius + 0.5f;
    float cx = center.x + 0.5f;
    float cy = center.y + 0.5f;
    float r = (float)color.r / 255.0f;
    float g = (float)color.g / 255.0f;
    float b = (float)color.b / 255.0f;
    float a = (float)color.a / 255.0f;

    BoatUiQuadVertex verts[128];
    uint32_t idx[64 * 6];
    for (int i = 0; i < segs; ++i) {
        float ang = (2.0f * BOAT_PI * (float)i) / (float)segs;
        float ca = cosf(ang);
        float sa = sinf(ang);
        verts[i * 2 + 0] = (BoatUiQuadVertex) { { cx + ca * inner, cy + sa * inner },
            { 0.5f, 0.5f }, { r, g, b, a } };
        verts[i * 2 + 1] = (BoatUiQuadVertex) { { cx + ca * outer, cy + sa * outer },
            { 0.5f, 0.5f }, { r, g, b, a } };
        uint32_t n = (uint32_t)((i + 1) % segs);
        uint32_t i0 = (uint32_t)(i * 2);
        uint32_t i1 = i0 + 1u;
        uint32_t n0 = n * 2u;
        uint32_t n1 = n0 + 1u;
        idx[i * 6 + 0] = i0;
        idx[i * 6 + 1] = i1;
        idx[i * 6 + 2] = n1;
        idx[i * 6 + 3] = i0;
        idx[i * 6 + 4] = n1;
        idx[i * 6 + 5] = n0;
    }
    (void)append_triangles(ui, NULL, 1, 1, false, ui->pass_blend, verts, (uint32_t)(segs * 2), idx,
        (uint32_t)(segs * 6));
}

static void sdl_ui_fill_triangle(void *ctx, BoatVec2 a, BoatVec2 b, BoatVec2 c, BoatColor color)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    float r = (float)color.r / 255.0f;
    float g = (float)color.g / 255.0f;
    float bl = (float)color.b / 255.0f;
    float al = (float)color.a / 255.0f;
    BoatUiQuadVertex v[3] = {
        { { a.x, a.y }, { 0.5f, 0.5f }, { r, g, bl, al } },
        { { b.x, b.y }, { 0.5f, 0.5f }, { r, g, bl, al } },
        { { c.x, c.y }, { 0.5f, 0.5f }, { r, g, bl, al } },
    };
    static const uint32_t idx[3] = { 0, 1, 2 };
    (void)append_triangles(ui, NULL, 1, 1, false, ui->pass_blend, v, 3, idx, 3);
}

static void sdl_ui_draw_pixel(void *ctx, int x, int y, BoatColor color)
{
    sdl_ui_fill_rect(ctx, (BoatRect) { (float)x, (float)y, 1.0f, 1.0f }, color);
}

static void sdl_ui_draw_texture(
    void *ctx, BoatUiTexture texture, BoatRect src, BoatRect dst, BoatColor tint, bool bilinear)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    const GpuSdlTexture *gtex = (const GpuSdlTexture *)(uintptr_t)texture.handle;
    if (!gtex || !gtex->texture) {
        return;
    }
    BoatUiQuadVertex v[4];
    boat_ui_pack_quad(src, gtex->width, gtex->height, dst, tint, v);
    static const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
    (void)append_triangles(
        ui, gtex->texture, gtex->width, gtex->height, bilinear, ui->pass_blend, v, 4, idx, 6);
}

static void sdl_ui_begin_scissor(void *ctx, BoatRect rect)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    if (!ui || !ui->pass_active) {
        return;
    }
    BoatUiScissorRect clamped = boat_ui_clamp_scissor(rect, ui->pass_width, ui->pass_height);
    if (ui->scissor_depth > 0) {
        clamped = boat_ui_intersect_scissor(ui->scissor_stack[ui->scissor_depth - 1], clamped);
    }
    if (ui->scissor_depth < GPU_SDL_UI_SCISSOR_MAX) {
        ui->scissor_stack[ui->scissor_depth++] = clamped;
    }
}

static void sdl_ui_end_scissor(void *ctx)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    if (ui && ui->scissor_depth > 0) {
        --ui->scissor_depth;
    }
}

static void sdl_ui_draw_console_blur(void *ctx, BoatUiTexture source, BoatRect src, BoatRect dst)
{
    GpuSdlUi *ui = (GpuSdlUi *)ctx;
    if (!ui || !ui->pass_active) {
        return;
    }
    const GpuSdlTexture *gtex = (const GpuSdlTexture *)(uintptr_t)source.handle;
    if (!gtex || !gtex->texture || gtex->width <= 0 || gtex->height <= 0) {
        return;
    }
    BoatUiScissorRect sc = { 0 };
    bool has_sc = active_scissor(ui, &sc);
    if (has_sc && sc.empty) {
        return;
    }
    if (!reserve_run(ui)) {
        return;
    }
    ui->runs[ui->run_count++] = (GpuSdlUiRun) {
        .kind = GPU_SDL_UI_RUN_CONSOLE_BLUR,
        .texture = gtex->texture,
        .tex_width = gtex->width,
        .tex_height = gtex->height,
        .bilinear = true,
        .blend = ui->pass_blend,
        .has_scissor = has_sc,
        .scissor = sc,
        .blur_src = src,
        .blur_dst = dst,
    };
}

static const BoatUiCanvasOps sdl_ui_canvas_ops = {
    .fill_rect = sdl_ui_fill_rect,
    .stroke_rect = sdl_ui_stroke_rect,
    .draw_line = sdl_ui_draw_line,
    .fill_circle = sdl_ui_fill_circle,
    .stroke_circle = sdl_ui_stroke_circle,
    .fill_triangle = sdl_ui_fill_triangle,
    .draw_pixel = sdl_ui_draw_pixel,
    .draw_texture = sdl_ui_draw_texture,
    .begin_scissor = sdl_ui_begin_scissor,
    .end_scissor = sdl_ui_end_scissor,
    .draw_console_blur = sdl_ui_draw_console_blur,
};

static bool ensure_gpu_buffers(GpuSdlUi *ui, uint32_t vbytes, uint32_t ibytes)
{
    GpuSdlDevice *dev = ui->device;
    if (vbytes > ui->vertex_buf_bytes) {
        uint32_t next = ui->vertex_buf_bytes ? ui->vertex_buf_bytes * 2u
                                             : (uint32_t)GPU_SDL_UI_INIT_VERTEX_BYTES;
        while (next < vbytes) {
            next *= 2u;
        }
        SDL_GPUBuffer *vb = SDL_CreateGPUBuffer(dev->gpu,
            &(SDL_GPUBufferCreateInfo) { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = next });
        if (!vb) {
            gpu_sdl_device_set_error(dev, "create UI vertex buffer");
            return false;
        }
        if (ui->vertex_buf) {
            SDL_ReleaseGPUBuffer(dev->gpu, ui->vertex_buf);
        }
        ui->vertex_buf = vb;
        ui->vertex_buf_bytes = next;
    }
    if (ibytes > ui->index_buf_bytes) {
        uint32_t next = ui->index_buf_bytes ? ui->index_buf_bytes * 2u
                                            : (uint32_t)GPU_SDL_UI_INIT_INDEX_BYTES;
        while (next < ibytes) {
            next *= 2u;
        }
        SDL_GPUBuffer *ib = SDL_CreateGPUBuffer(dev->gpu,
            &(SDL_GPUBufferCreateInfo) { .usage = SDL_GPU_BUFFERUSAGE_INDEX, .size = next });
        if (!ib) {
            gpu_sdl_device_set_error(dev, "create UI index buffer");
            return false;
        }
        if (ui->index_buf) {
            SDL_ReleaseGPUBuffer(dev->gpu, ui->index_buf);
        }
        ui->index_buf = ib;
        ui->index_buf_bytes = next;
    }
    uint32_t total = vbytes + ibytes;
    if (total > ui->upload_tb_bytes) {
        uint32_t next = ui->upload_tb_bytes
            ? ui->upload_tb_bytes * 2u
            : (uint32_t)(GPU_SDL_UI_INIT_VERTEX_BYTES + GPU_SDL_UI_INIT_INDEX_BYTES);
        while (next < total) {
            next *= 2u;
        }
        SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(dev->gpu,
            &(SDL_GPUTransferBufferCreateInfo) {
                .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = next });
        if (!tb) {
            gpu_sdl_device_set_error(dev, "create UI upload transfer buffer");
            return false;
        }
        if (ui->upload_tb) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, ui->upload_tb);
        }
        ui->upload_tb = tb;
        ui->upload_tb_bytes = next;
    }
    return true;
}

static void drop_layers(GpuSdlUi *ui)
{
    ui->vertex_count = 0;
    ui->index_count = 0;
    ui->run_count = 0;
    ui->layer_count = 0;
    ui->scissor_depth = 0;
    ui->pass_active = false;
}

// Uploads what every layer recorded, in one copy pass.
static bool upload_layers(GpuSdlUi *ui)
{
    GpuSdlDevice *dev = ui->device;
    if (ui->vertex_count == 0 || ui->index_count == 0) {
        return true;
    }
    uint64_t vbytes64 = (uint64_t)ui->vertex_count * sizeof(BoatUiQuadVertex);
    uint64_t ibytes64 = (uint64_t)ui->index_count * sizeof(uint32_t);
    if (vbytes64 + ibytes64 > UINT32_MAX) {
        return false;
    }
    uint32_t vbytes = (uint32_t)vbytes64;
    uint32_t ibytes = (uint32_t)ibytes64;
    if (!ensure_gpu_buffers(ui, vbytes, ibytes)) {
        return false;
    }
    uint8_t *mapped = SDL_MapGPUTransferBuffer(dev->gpu, ui->upload_tb, true);
    if (!mapped) {
        gpu_sdl_device_set_error(dev, "map UI upload transfer buffer");
        return false;
    }
    memcpy(mapped, ui->vertices, vbytes);
    memcpy(mapped + vbytes, ui->indices, ibytes);
    SDL_UnmapGPUTransferBuffer(dev->gpu, ui->upload_tb);

    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(dev->frame_cmd);
    if (!copy) {
        gpu_sdl_device_set_error(dev, "begin UI geometry copy pass");
        return false;
    }
    SDL_UploadToGPUBuffer(copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = ui->upload_tb, .offset = 0 },
        &(SDL_GPUBufferRegion) { .buffer = ui->vertex_buf, .offset = 0, .size = vbytes }, true);
    SDL_UploadToGPUBuffer(copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = ui->upload_tb, .offset = vbytes },
        &(SDL_GPUBufferRegion) { .buffer = ui->index_buf, .offset = 0, .size = ibytes }, true);
    SDL_EndGPUCopyPass(copy);
    ++ui->stats.uploads;
    return true;
}

static bool draw_layer(GpuSdlUi *ui, const GpuSdlUiLayer *layer)
{
    GpuSdlDevice *dev = ui->device;
    SDL_GPUCommandBuffer *cmd = dev->frame_cmd;

    // Prepare 2D orthographic MVP mapping [0, W] x [0, H] -> [-1, 1] x [1, -1].
    BoatMat4 ortho
        = gpu_sdl_mat4_ortho_zo(0.0f, (float)layer->width, (float)layer->height, 0.0f, -1.0f, 1.0f);
    FixtureVsUniforms vs_u;
    gpu_sdl_mat4_pack_column_major(ortho, vs_u.mvp);
    FixtureFsUniforms fs_u = { .col_diffuse = { 1.0f, 1.0f, 1.0f, 1.0f } };

    SDL_GPUGraphicsPipeline **fix_pipes
        = layer->is_swapchain ? ui->fixture_swap : ui->fixture_color;
    SDL_GPUGraphicsPipeline **blur_pipes = layer->is_swapchain ? ui->blur_swap : ui->blur_color;

    SDL_GPUViewport vp = {
        .x = 0.0f,
        .y = 0.0f,
        .w = (float)layer->width,
        .h = (float)layer->height,
        .min_depth = 0.0f,
        .max_depth = 1.0f,
    };

    SDL_GPURenderPass *pass = NULL;
    bool cleared = false;

    // Helper to open/reopen the render pass lazily.
    uint32_t run_idx = layer->first_run;
    do {
        bool need_self_copy = run_idx < layer->end_run
            && ui->runs[run_idx].kind == GPU_SDL_UI_RUN_CONSOLE_BLUR
            && ui->runs[run_idx].texture == layer->target;
        if (need_self_copy) {
            if (pass) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            if (!ensure_target_texture(dev, &ui->blur_scratch_tex, &ui->blur_scratch_width,
                    &ui->blur_scratch_height, layer->width, layer->height,
                    SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
                return false;
            }
            SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
            if (!copy) {
                gpu_sdl_device_set_error(dev, "begin console_blur copy pass");
                return false;
            }
            SDL_CopyGPUTextureToTexture(copy,
                &(SDL_GPUTextureLocation) { .texture = layer->target },
                &(SDL_GPUTextureLocation) { .texture = ui->blur_scratch_tex }, (Uint32)layer->width,
                (Uint32)layer->height, 1, true);
            SDL_EndGPUCopyPass(copy);
        }

        if (!pass) {
            SDL_GPUColorTargetInfo target = {
                .texture = layer->target,
                .clear_color
                = { (float)layer->clear_color.r / 255.0f, (float)layer->clear_color.g / 255.0f,
                    (float)layer->clear_color.b / 255.0f, (float)layer->clear_color.a / 255.0f },
                .load_op = (layer->clear && !cleared) ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
                .store_op = SDL_GPU_STOREOP_STORE,
            };
            pass = SDL_BeginGPURenderPass(cmd, &target, 1, NULL);
            if (!pass) {
                gpu_sdl_device_set_error(dev, "begin UI render pass");
                return false;
            }
            cleared = true;
            ++ui->stats.render_passes;
            SDL_SetGPUViewport(pass, &vp);
        }

        if (run_idx >= layer->end_run) {
            break;
        }
        const GpuSdlUiRun *run = &ui->runs[run_idx];

        SDL_Rect sc_rect = run->has_scissor
            ? (SDL_Rect) { run->scissor.x, run->scissor.y, run->scissor.width, run->scissor.height }
            : (SDL_Rect) { 0, 0, layer->width, layer->height };
        SDL_SetGPUScissor(pass, &sc_rect);

        if (run->kind == GPU_SDL_UI_RUN_TRIANGLES) {
            SDL_GPUGraphicsPipeline *pipe = fix_pipes[run->blend];
            if (!pipe) {
                SDL_EndGPURenderPass(pass);
                return false;
            }
            SDL_BindGPUGraphicsPipeline(pass, pipe);
            SDL_PushGPUVertexUniformData(cmd, 0, &vs_u, sizeof(vs_u));
            SDL_PushGPUFragmentUniformData(cmd, 0, &fs_u, sizeof(fs_u));
            SDL_GPUBufferBinding vb = { .buffer = ui->vertex_buf, .offset = 0 };
            SDL_GPUBufferBinding ib = { .buffer = ui->index_buf, .offset = 0 };
            SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
            SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_GPUTextureSamplerBinding smp = {
                .texture = run->texture,
                .sampler = run->bilinear ? dev->linear_clamp : dev->nearest_clamp,
            };
            SDL_BindGPUFragmentSamplers(pass, 0, &smp, 1);
            SDL_DrawGPUIndexedPrimitives(pass, run->index_count, 1, run->first_index, 0, 0);
        } else {
            SDL_GPUGraphicsPipeline *pipe = blur_pipes[run->blend];
            if (!pipe) {
                SDL_EndGPURenderPass(pass);
                return false;
            }
            SDL_GPUTexture *src_tex = need_self_copy ? ui->blur_scratch_tex : run->texture;
            float inv_sw = 1.0f / (float)run->tex_width;
            float inv_sh = 1.0f / (float)run->tex_height;
            float u0, u_span, v0, v_span;
            if (run->blur_src.width < 0.0f) {
                float w = -run->blur_src.width;
                u0 = (run->blur_src.x + w) * inv_sw;
                u_span = -w * inv_sw;
            } else {
                u0 = run->blur_src.x * inv_sw;
                u_span = run->blur_src.width * inv_sw;
            }
            if (run->blur_src.height < 0.0f) {
                float h = -run->blur_src.height;
                v0 = (run->blur_src.y + h) * inv_sh;
                v_span = -h * inv_sh;
            } else {
                v0 = run->blur_src.y * inv_sh;
                v_span = run->blur_src.height * inv_sh;
            }
            ConsoleBlurVsUniforms bvs = {
                .pos_rect
                = { run->blur_dst.x, run->blur_dst.y, run->blur_dst.width, run->blur_dst.height },
                .uv_rect = { u0, v0, u_span, v_span },
                .target_inv_size
                = { 1.0f / (float)layer->width, 1.0f / (float)layer->height, 0.0f, 0.0f },
            };
            ConsoleBlurFsUniforms bfs = {
                .texel_size = { inv_sw, inv_sh, 0.0f, 0.0f },
            };
            SDL_BindGPUGraphicsPipeline(pass, pipe);
            SDL_PushGPUVertexUniformData(cmd, 0, &bvs, sizeof(bvs));
            SDL_PushGPUFragmentUniformData(cmd, 0, &bfs, sizeof(bfs));
            SDL_GPUBufferBinding qvb = { .buffer = dev->quad_buffer, .offset = 0 };
            SDL_BindGPUVertexBuffers(pass, 0, &qvb, 1);
            SDL_GPUTextureSamplerBinding smp = {
                .texture = src_tex,
                .sampler = dev->linear_clamp,
            };
            SDL_BindGPUFragmentSamplers(pass, 0, &smp, 1);
            SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
        }
        ++run_idx;
    } while (run_idx < layer->end_run);

    if (pass) {
        SDL_EndGPURenderPass(pass);
    }
    return true;
}

// Forgets what an earlier frame left undrawn; its command buffer is gone.
static void enter_frame(GpuSdlUi *ui)
{
    if (ui->layer_frame != ui->device->frame_serial) {
        ui->layer_frame = ui->device->frame_serial;
        ui->stats = (GpuSdlUiStats) { 0 };
        drop_layers(ui);
    }
}

// Draws the finished layers, in the order they were recorded.
static bool draw_layers(GpuSdlUi *ui)
{
    if (!ui || !ui->device || !ui->device->frame_cmd) {
        return false;
    }
    enter_frame(ui);
    if (ui->pass_active) {
        return false;
    }
    bool ok = ui->layer_count == 0 || upload_layers(ui);
    for (int i = 0; ok && i < ui->layer_count; ++i) {
        ok = draw_layer(ui, &ui->layers[i]);
    }
    drop_layers(ui);
    return ok;
}

// Leaves the layer for the next draw_layers().
static bool end_layer(GpuSdlUi *ui)
{
    if (!ui || !ui->pass_active || !ui->device || !ui->device->frame_cmd) {
        return false;
    }
    ui->layers[ui->layer_count - 1].end_run = ui->run_count;
    ui->pass_active = false;
    return true;
}

static bool end_layer_and_draw(GpuSdlUi *ui) { return end_layer(ui) && draw_layers(ui); }

static BoatUiCanvas *begin_layer(GpuSdlUi *ui, SDL_GPUTexture *target, int width, int height,
    bool is_swapchain, bool clear, BoatColor clear_color, GpuSdlUiBlendMode blend)
{
    if (!ui || !ui->device || !ui->device->frame_cmd || !target || width <= 0 || height <= 0) {
        return NULL;
    }
    enter_frame(ui);
    if (ui->pass_active) {
        return NULL;
    }
    // Drawing on top of the last layer goes on in its render pass.
    const GpuSdlUiLayer *last = ui->layer_count > 0 ? &ui->layers[ui->layer_count - 1] : NULL;
    if (clear || !last || last->target != target) {
        if (ui->layer_count == GPU_SDL_UI_LAYERS_MAX && !draw_layers(ui)) {
            return NULL;
        }
        ui->layers[ui->layer_count++] = (GpuSdlUiLayer) {
            .target = target,
            .width = width,
            .height = height,
            .is_swapchain = is_swapchain,
            .clear = clear,
            .clear_color = clear_color,
            .first_run = ui->run_count,
        };
    }
    ui->scissor_depth = 0;
    ui->pass_active = true;
    ui->pass_blend = blend;
    ui->pass_width = width;
    ui->pass_height = height;
    ui->canvas = (BoatUiCanvas) {
        .ops = &sdl_ui_canvas_ops,
        .ctx = ui,
        .width = width,
        .height = height,
        .fonts = &ui->active_fonts,
    };
    return &ui->canvas;
}

// A target of another size replaces the texture, which waiting layers may still use.
static bool ensure_layer_target(
    GpuSdlUi *ui, SDL_GPUTexture **slot, int *slot_w, int *slot_h, int width, int height)
{
    if (*slot && (*slot_w != width || *slot_h != height) && ui->layer_count > 0
        && ui->device->frame_cmd && !draw_layers(ui)) {
        return false;
    }
    return ensure_target_texture(ui->device, slot, slot_w, slot_h, width, height,
        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
}

static bool acquire_swapchain_once(GpuSdlUi *ui)
{
    GpuSdlDevice *dev = ui->device;
    if (!dev || !dev->frame_cmd || !dev->window) {
        return false;
    }
    if (ui->swap_frame != dev->frame_serial) {
        ui->swap_frame = dev->frame_serial;
        ui->swap_tex = NULL;
        ui->swap_width = 0;
        ui->swap_height = 0;
        ui->swap_acquired = false;
    }
    if (!ui->swap_acquired) {
        SDL_GPUTexture *tex = NULL;
        Uint32 w = 0;
        Uint32 h = 0;
        if (!gpu_sdl_device_acquire_swapchain(dev, &tex, &w, &h)) {
            return false;
        }
        ui->swap_tex = tex;
        ui->swap_width = (int)w;
        ui->swap_height = (int)h;
        ui->swap_acquired = true;
    }
    return true;
}

GpuSdlUi *gpu_sdl_ui_create(GpuSdlDevice *device)
{
    if (!device || !device->gpu) {
        return NULL;
    }
    GpuSdlUi *ui = calloc(1, sizeof(*ui));
    if (!ui) {
        return NULL;
    }
    ui->device = device;
    ui->white_tex = gpu_sdl_texture_create_white(device);
    if (!ui->white_tex) {
        gpu_sdl_ui_destroy(ui);
        return NULL;
    }

    SDL_GPUShader *fix_vs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_FIXTURE_VERT);
    SDL_GPUShader *fix_fs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_FIXTURE_FRAG);
    SDL_GPUShader *blur_vs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_CONSOLE_BLUR_VERT);
    SDL_GPUShader *blur_fs = gpu_sdl_create_shader_bundle(device, GPU_SDL_SHADER_CONSOLE_BLUR_FRAG);
    if (!fix_vs || !fix_fs || !blur_vs || !blur_fs) {
        if (fix_vs) {
            SDL_ReleaseGPUShader(device->gpu, fix_vs);
        }
        if (fix_fs) {
            SDL_ReleaseGPUShader(device->gpu, fix_fs);
        }
        if (blur_vs) {
            SDL_ReleaseGPUShader(device->gpu, blur_vs);
        }
        if (blur_fs) {
            SDL_ReleaseGPUShader(device->gpu, blur_fs);
        }
        gpu_sdl_ui_destroy(ui);
        return NULL;
    }

    bool ok = true;
    for (int i = 0; i < GPU_SDL_UI_BLEND_COUNT; ++i) {
        GpuSdlUiBlendMode mode = (GpuSdlUiBlendMode)i;
        ui->fixture_color[i]
            = create_fixture_pipeline(device, fix_vs, fix_fs, device->color_format, mode);
        ui->blur_color[i]
            = create_blur_pipeline(device, blur_vs, blur_fs, device->color_format, mode);
        if (!ui->fixture_color[i] || !ui->blur_color[i]) {
            ok = false;
            break;
        }
        if (device->swapchain_format != SDL_GPU_TEXTUREFORMAT_INVALID) {
            ui->fixture_swap[i]
                = create_fixture_pipeline(device, fix_vs, fix_fs, device->swapchain_format, mode);
            ui->blur_swap[i]
                = create_blur_pipeline(device, blur_vs, blur_fs, device->swapchain_format, mode);
            if (!ui->fixture_swap[i] || !ui->blur_swap[i]) {
                ok = false;
                break;
            }
        }
    }

    SDL_ReleaseGPUShader(device->gpu, fix_vs);
    SDL_ReleaseGPUShader(device->gpu, fix_fs);
    SDL_ReleaseGPUShader(device->gpu, blur_vs);
    SDL_ReleaseGPUShader(device->gpu, blur_fs);

    if (!ok || !gpu_sdl_ui_create_fallback_font(ui, &ui->builtin_fallback)) {
        gpu_sdl_ui_destroy(ui);
        return NULL;
    }
    ui->active_fonts.fallback = ui->builtin_fallback;
    return ui;
}

void gpu_sdl_ui_destroy(GpuSdlUi *ui)
{
    if (!ui) {
        return;
    }
    GpuSdlDevice *dev = ui->device;
    if (dev && dev->gpu) {
        gpu_sdl_ui_destroy_font(ui, &ui->builtin_fallback);
        for (int i = 0; i < GPU_SDL_UI_BLEND_COUNT; ++i) {
            if (ui->fixture_color[i]) {
                SDL_ReleaseGPUGraphicsPipeline(dev->gpu, ui->fixture_color[i]);
            }
            if (ui->fixture_swap[i]) {
                SDL_ReleaseGPUGraphicsPipeline(dev->gpu, ui->fixture_swap[i]);
            }
            if (ui->blur_color[i]) {
                SDL_ReleaseGPUGraphicsPipeline(dev->gpu, ui->blur_color[i]);
            }
            if (ui->blur_swap[i]) {
                SDL_ReleaseGPUGraphicsPipeline(dev->gpu, ui->blur_swap[i]);
            }
        }
        if (ui->overlay_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, ui->overlay_tex);
        }
        if (ui->composite_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, ui->composite_tex);
        }
        if (ui->blur_scratch_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, ui->blur_scratch_tex);
        }
        if (ui->vertex_buf) {
            SDL_ReleaseGPUBuffer(dev->gpu, ui->vertex_buf);
        }
        if (ui->index_buf) {
            SDL_ReleaseGPUBuffer(dev->gpu, ui->index_buf);
        }
        if (ui->upload_tb) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, ui->upload_tb);
        }
        if (ui->white_tex) {
            gpu_sdl_texture_destroy(dev, ui->white_tex);
        }
    }
    free(ui->vertices);
    free(ui->indices);
    free(ui->runs);
    free(ui);
}

BoatUiTexture gpu_sdl_ui_wrap_texture(const GpuSdlTexture *texture)
{
    if (!texture || !texture->texture || texture->width <= 0 || texture->height <= 0) {
        return (BoatUiTexture) { 0 };
    }
    return (BoatUiTexture) {
        .handle = (uintptr_t)(const void *)texture,
        .width = texture->width,
        .height = texture->height,
        .flags = 0u,
    };
}

BoatUiTexture gpu_sdl_ui_rearview_texture(const GpuSdlRearview *rearview)
{
    return gpu_sdl_ui_wrap_texture(gpu_sdl_rearview_texture(rearview));
}

BoatUiTexture gpu_sdl_ui_scene_texture(GpuSdlUi *ui)
{
    if (!ui || !ui->device || !ui->device->color_target) {
        return (BoatUiTexture) { 0 };
    }
    ui->scene_view = (GpuSdlTexture) {
        .texture = ui->device->color_target,
        .width = ui->device->logical_width,
        .height = ui->device->logical_height,
        .repeat = false,
        .rgba32f = false,
    };
    return gpu_sdl_ui_wrap_texture(&ui->scene_view);
}

BoatUiTexture gpu_sdl_ui_overlay_texture(const GpuSdlUi *ui)
{
    if (!ui || !ui->overlay_tex) {
        return (BoatUiTexture) { 0 };
    }
    return gpu_sdl_ui_wrap_texture(&ui->overlay_view);
}

BoatUiTexture gpu_sdl_ui_composite_texture(const GpuSdlUi *ui)
{
    if (!ui || !ui->composite_tex) {
        return (BoatUiTexture) { 0 };
    }
    return gpu_sdl_ui_wrap_texture(&ui->composite_view);
}

bool gpu_sdl_ui_load_bmfont(GpuSdlUi *ui, const char *fnt_path, BoatUiFont *out_font)
{
    if (!ui || !ui->device || !fnt_path || !out_font) {
        return false;
    }
    *out_font = (BoatUiFont) { 0 };
    BoatBmFont *bm = calloc(1, sizeof(*bm));
    if (!bm) {
        return false;
    }
    if (!boat_bmfont_load_file(fnt_path, bm)) {
        free(bm);
        return false;
    }
    char png_path[4096];
    if (!boat_bmfont_resolve_page_path(fnt_path, bm->page_file, png_path, sizeof(png_path))) {
        boat_bmfont_free(bm);
        free(bm);
        return false;
    }
    BoatImage img = { 0 };
    if (!boat_image_load_png_file(png_path, &img)) {
        boat_bmfont_free(bm);
        free(bm);
        return false;
    }
    boat_ui_prepare_bmfont_atlas(&img);
    GpuSdlTexture *tex = gpu_sdl_texture_upload_image(ui->device, &img, false);
    boat_image_free(&img);
    if (!tex) {
        boat_bmfont_free(bm);
        free(bm);
        return false;
    }
    *out_font = (BoatUiFont) {
        .metrics = bm,
        .atlas = gpu_sdl_ui_wrap_texture(tex),
        .cap_top = boat_bmfont_cap_top(bm),
        .owns_metrics = true,
    };
    return true;
}

bool gpu_sdl_ui_create_fallback_font(GpuSdlUi *ui, BoatUiFont *out_font)
{
    if (!ui || !ui->device || !out_font) {
        return false;
    }
    *out_font = (BoatUiFont) { 0 };
    BoatImage img = { 0 };
    if (!boat_bmfont_fallback_atlas(&img)) {
        return false;
    }
    GpuSdlTexture *tex = gpu_sdl_texture_upload_image(ui->device, &img, false);
    boat_image_free(&img);
    if (!tex) {
        return false;
    }
    const BoatBmFont *bm = boat_bmfont_fallback();
    *out_font = (BoatUiFont) {
        .metrics = bm,
        .atlas = gpu_sdl_ui_wrap_texture(tex),
        .cap_top = boat_bmfont_cap_top(bm),
        .owns_metrics = false,
    };
    return true;
}

void gpu_sdl_ui_destroy_font(GpuSdlUi *ui, BoatUiFont *font)
{
    if (!font) {
        return;
    }
    if (ui && ui->device && font->atlas.handle != 0) {
        GpuSdlTexture *tex = (GpuSdlTexture *)(uintptr_t)font->atlas.handle;
        gpu_sdl_texture_destroy(ui->device, tex);
    }
    if (font->owns_metrics && font->metrics) {
        BoatBmFont *bm = (BoatBmFont *)(uintptr_t)font->metrics;
        boat_bmfont_free(bm);
        free(bm);
    }
    *font = (BoatUiFont) { 0 };
}

const BoatUiFont *gpu_sdl_ui_default_fallback_font(const GpuSdlUi *ui)
{
    return ui ? &ui->builtin_fallback : NULL;
}

void gpu_sdl_ui_set_fonts(GpuSdlUi *ui, const BoatUiFonts *fonts)
{
    if (!ui) {
        return;
    }
    if (fonts) {
        ui->active_fonts = *fonts;
    } else {
        ui->active_fonts = (BoatUiFonts) { 0 };
    }
    if (!boat_ui_font_valid(&ui->active_fonts.fallback)) {
        ui->active_fonts.fallback = ui->builtin_fallback;
    }
}

BoatUiCanvas *gpu_sdl_ui_begin_overlay(GpuSdlUi *ui, int overlay_width, int overlay_height)
{
    if (!ui || !ui->device) {
        return NULL;
    }
    if (!ensure_layer_target(ui, &ui->overlay_tex, &ui->overlay_width, &ui->overlay_height,
            overlay_width, overlay_height)) {
        return NULL;
    }
    ui->overlay_view = (GpuSdlTexture) {
        .texture = ui->overlay_tex,
        .width = ui->overlay_width,
        .height = ui->overlay_height,
        .repeat = false,
        .rgba32f = false,
    };
    return begin_layer(ui, ui->overlay_tex, ui->overlay_width, ui->overlay_height, false, true,
        (BoatColor) { 0, 0, 0, 0 }, GPU_SDL_UI_BLEND_PREMUL_ACCUM);
}

bool gpu_sdl_ui_end_overlay(GpuSdlUi *ui) { return end_layer(ui); }

BoatUiCanvas *gpu_sdl_ui_begin_composite(GpuSdlUi *ui, int width, int height, bool clear,
    BoatColor clear_color, GpuSdlUiBlendMode blend_mode)
{
    if (!ui || !ui->device) {
        return NULL;
    }
    if (!ensure_layer_target(
            ui, &ui->composite_tex, &ui->composite_width, &ui->composite_height, width, height)) {
        return NULL;
    }
    ui->composite_view = (GpuSdlTexture) {
        .texture = ui->composite_tex,
        .width = ui->composite_width,
        .height = ui->composite_height,
        .repeat = false,
        .rgba32f = false,
    };
    return begin_layer(ui, ui->composite_tex, ui->composite_width, ui->composite_height, false,
        clear, clear_color, blend_mode);
}

bool gpu_sdl_ui_end_composite(GpuSdlUi *ui) { return end_layer_and_draw(ui); }

static bool compose_into_target(GpuSdlUi *ui, SDL_GPUTexture *target, int target_w, int target_h,
    bool is_swapchain, BoatRect destination, bool scene_flip_x, bool scene_filtered,
    bool draw_overlay, BoatColor clear_color)
{
    if (!begin_layer(ui, target, target_w, target_h, is_swapchain, true, clear_color,
            GPU_SDL_UI_BLEND_OPAQUE)) {
        return false;
    }
    GpuSdlDevice *dev = ui->device;
    BoatColor white = { 255, 255, 255, 255 };
    static const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };

    if (dev->color_target && dev->logical_width > 0 && dev->logical_height > 0) {
        BoatRect src = {
            0.0f,
            0.0f,
            scene_flip_x ? -(float)dev->logical_width : (float)dev->logical_width,
            (float)dev->logical_height,
        };
        BoatUiQuadVertex v[4];
        boat_ui_pack_quad(src, dev->logical_width, dev->logical_height, destination, white, v);
        if (!append_triangles(ui, dev->color_target, dev->logical_width, dev->logical_height,
                scene_filtered, GPU_SDL_UI_BLEND_OPAQUE, v, 4, idx, 6)) {
            ui->pass_active = false;
            return false;
        }
    }

    if (draw_overlay && ui->overlay_tex && ui->overlay_width > 0 && ui->overlay_height > 0) {
        BoatRect src = { 0.0f, 0.0f, (float)ui->overlay_width, (float)ui->overlay_height };
        BoatUiQuadVertex v[4];
        boat_ui_pack_quad(src, ui->overlay_width, ui->overlay_height, destination, white, v);
        if (!append_triangles(ui, ui->overlay_tex, ui->overlay_width, ui->overlay_height, false,
                GPU_SDL_UI_BLEND_PREMUL_COMPOSITE, v, 4, idx, 6)) {
            ui->pass_active = false;
            return false;
        }
    }

    return end_layer(ui);
}

bool gpu_sdl_ui_compose_scene_and_overlay(GpuSdlUi *ui, int target_width, int target_height,
    BoatRect destination, bool scene_flip_x, bool scene_filtered, bool draw_overlay,
    BoatColor clear_color)
{
    if (!ui || !ui->device) {
        return false;
    }
    if (!ensure_layer_target(ui, &ui->composite_tex, &ui->composite_width, &ui->composite_height,
            target_width, target_height)) {
        return false;
    }
    ui->composite_view = (GpuSdlTexture) {
        .texture = ui->composite_tex,
        .width = ui->composite_width,
        .height = ui->composite_height,
        .repeat = false,
        .rgba32f = false,
    };
    return compose_into_target(ui, ui->composite_tex, ui->composite_width, ui->composite_height,
        false, destination, scene_flip_x, scene_filtered, draw_overlay, clear_color);
}

bool gpu_sdl_ui_present_scene_and_overlay(GpuSdlUi *ui, const BoatScreenMetrics *layout,
    bool scene_flip_x, bool draw_overlay, BoatColor clear_color)
{
    if (!ui || !ui->device || !layout) {
        return false;
    }
    if (!acquire_swapchain_once(ui)) {
        return false;
    }
    if (!ui->swap_tex || ui->swap_width <= 0 || ui->swap_height <= 0) {
        return true; // Minimized window; skip cleanly.
    }
    return compose_into_target(ui, ui->swap_tex, ui->swap_width, ui->swap_height, true,
        layout->destination, scene_flip_x, layout->scene_filtered, draw_overlay, clear_color);
}

BoatUiCanvas *gpu_sdl_ui_begin_swapchain(
    GpuSdlUi *ui, bool clear, BoatColor clear_color, int *out_width, int *out_height)
{
    if (out_width) {
        *out_width = 0;
    }
    if (out_height) {
        *out_height = 0;
    }
    if (!ui || !ui->device || !acquire_swapchain_once(ui)) {
        return NULL;
    }
    if (!ui->swap_tex || ui->swap_width <= 0 || ui->swap_height <= 0) {
        return NULL;
    }
    if (out_width) {
        *out_width = ui->swap_width;
    }
    if (out_height) {
        *out_height = ui->swap_height;
    }
    return begin_layer(ui, ui->swap_tex, ui->swap_width, ui->swap_height, true, clear, clear_color,
        GPU_SDL_UI_BLEND_ALPHA);
}

bool gpu_sdl_ui_end_swapchain(GpuSdlUi *ui) { return end_layer_and_draw(ui); }

GpuSdlUiStats gpu_sdl_ui_stats(const GpuSdlUi *ui)
{
    return ui ? ui->stats : (GpuSdlUiStats) { 0 };
}

void gpu_sdl_ui_draw_console_blur(
    BoatUiCanvas *canvas, BoatUiTexture source, BoatRect src, BoatRect dst)
{
    boat_ui_canvas_console_blur(canvas, source, src, dst);
}

bool gpu_sdl_ui_end_frame_readback_composite(GpuSdlUi *ui, BoatImage *out_image)
{
    if (!ui || !ui->device || !ui->composite_tex) {
        return false;
    }
    bool drawn = draw_layers(ui); // The frame ends either way.
    return gpu_sdl_device_readback_texture_end_frame(
               ui->device, ui->composite_tex, ui->composite_width, ui->composite_height, out_image)
        && drawn;
}

bool gpu_sdl_ui_readback_composite(GpuSdlUi *ui, BoatImage *out_image)
{
    if (!ui || !ui->device || !ui->composite_tex) {
        return false;
    }
    return gpu_sdl_device_readback_texture(
        ui->device, ui->composite_tex, ui->composite_width, ui->composite_height, out_image);
}
