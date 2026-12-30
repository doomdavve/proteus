#include "render/gpu_sdl_math.h"

#include "core/boat_math.h"
#include "scenery/building_windows.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

BoatMat4 gpu_sdl_mat4_transform(Transform3D transform)
{
    BoatMat4 scale = boat_mat4_scale(transform.scale.x, transform.scale.y, transform.scale.z);
    BoatMat4 rot = boat_mat4_rotate_xyz(transform.rotation);
    BoatMat4 translate
        = boat_mat4_translate(transform.position.x, transform.position.y, transform.position.z);
    return boat_mat4_mul(boat_mat4_mul(scale, rot), translate);
}

BoatMat4 gpu_sdl_mat4_view(View3D camera)
{
    return boat_mat4_look_at(camera.position, camera.target, camera.up);
}

BoatMat4 gpu_sdl_mat4_perspective_zo(
    float fov_y_radians, float aspect, float near_plane, float far_plane)
{
    if (!(fov_y_radians > 0.0f && fov_y_radians < BOAT_PI) || !(aspect > 0.0f)
        || !(near_plane > 0.0f) || !(far_plane > near_plane)) {
        return boat_mat4_identity();
    }
    BoatMat4 result = { 0 };
    double half_tan = tan((double)fov_y_radians * 0.5);
    double f = 1.0 / half_tan;
    double fn = (double)far_plane - (double)near_plane;

    result.m0 = (float)(f / (double)aspect);
    result.m5 = (float)f;
    result.m10 = (float)(-(double)far_plane / fn);
    result.m11 = -1.0f;
    result.m14 = (float)(-((double)far_plane * (double)near_plane) / fn);
    return result;
}

BoatMat4 gpu_sdl_mat4_ortho_zo(
    float left, float right, float bottom, float top, float near_plane, float far_plane)
{
    double rl = (double)right - (double)left;
    double tb = (double)top - (double)bottom;
    double fn = (double)far_plane - (double)near_plane;
    if (!(fabs(rl) > 1e-12) || !(fabs(tb) > 1e-12) || !(fabs(fn) > 1e-12)) {
        return boat_mat4_identity();
    }
    BoatMat4 result = { 0 };
    result.m0 = (float)(2.0 / rl);
    result.m5 = (float)(2.0 / tb);
    result.m10 = (float)(-1.0 / fn);
    result.m12 = (float)(-((double)right + (double)left) / rl);
    result.m13 = (float)(-((double)top + (double)bottom) / tb);
    result.m14 = (float)(-(double)near_plane / fn);
    result.m15 = 1.0f;
    return result;
}

BoatMat4 gpu_sdl_shadow_view_projection(
    BoatVec3 target, BoatVec3 light_direction, float coverage, int map_size, float light_distance)
{
    if (!(coverage > 0.0f) || map_size <= 0 || !(light_distance > 0.0f)) {
        return boat_mat4_identity();
    }
    BoatVec3 light_dir = boat_vec3_norm(light_direction);
    BoatVec3 ref = fabsf(light_dir.y) > 0.99f ? (BoatVec3) { 0.0f, 0.0f, 1.0f }
                                              : (BoatVec3) { 0.0f, 1.0f, 0.0f };
    BoatVec3 right = boat_vec3_norm(boat_vec3_cross(ref, light_dir));
    BoatVec3 up = boat_vec3_cross(light_dir, right);

    float texel_size = coverage / (float)map_size;
    float right_proj = boat_vec3_dot(target, right);
    float up_proj = boat_vec3_dot(target, up);
    float right_offset = roundf(right_proj / texel_size) * texel_size - right_proj;
    float up_offset = roundf(up_proj / texel_size) * texel_size - up_proj;
    BoatVec3 snapped = boat_vec3_add(target,
        boat_vec3_add(boat_vec3_scale(right, right_offset), boat_vec3_scale(up, up_offset)));
    BoatVec3 position = boat_vec3_add(snapped, boat_vec3_scale(light_dir, light_distance));

    BoatMat4 view = boat_mat4_look_at(position, snapped, up);
    float half = coverage * 0.5f;
    BoatMat4 proj
        = gpu_sdl_mat4_ortho_zo(-half, half, -half, half, 0.25f, light_distance * 2.0f + 200.0f);
    return boat_mat4_mul(view, proj);
}

float gpu_sdl_linearize_depth_zo(float depth, float near_plane, float far_plane)
{
    if (!(near_plane > 0.0f) || !(far_plane > near_plane)) {
        return near_plane;
    }
    float denom = far_plane - depth * (far_plane - near_plane);
    if (denom < 1e-6f) {
        denom = 1e-6f;
    }
    return (near_plane * far_plane) / denom;
}

View3D gpu_sdl_reflection_camera(View3D camera)
{
    View3D refl = camera;
    refl.position = (BoatVec3) { camera.position.x, -camera.position.y, camera.position.z };
    refl.target = (BoatVec3) { camera.target.x, -camera.target.y, camera.target.z };
    refl.up = (BoatVec3) { 0.0f, -1.0f, 0.0f };
    refl.vertical_fov = 2.0f * atanf(tanf(camera.vertical_fov * 0.5f) * 1.2f);
    return refl;
}

void gpu_sdl_wake_stamp_origin(
    BoatVec2 centre, int size, float spacing, int *out_origin_x, int *out_origin_z)
{
    int ox = 0;
    int oz = 0;
    if (size > 0 && spacing > 0.0f) {
        ox = (int)floorf(centre.x / spacing) - size / 2;
        oz = (int)floorf(centre.y / spacing) - size / 2;
    }
    if (out_origin_x) {
        *out_origin_x = ox;
    }
    if (out_origin_z) {
        *out_origin_z = oz;
    }
}

void gpu_sdl_water_history_origin(
    BoatVec2 centre, int size, float spacing, int block, int *out_origin_x, int *out_origin_z)
{
    int ox = 0;
    int oz = 0;
    if (size > 0 && spacing > 0.0f && block > 0) {
        int half = size / 2;
        float step = spacing * (float)block;
        ox = (int)floorf(centre.x / step + 0.5f) * block - half;
        oz = (int)floorf(centre.y / step + 0.5f) * block - half;
    }
    if (out_origin_x) {
        *out_origin_x = ox;
    }
    if (out_origin_z) {
        *out_origin_z = oz;
    }
}

BoatMat4 gpu_sdl_water_history_mask_vp(int origin_x, int origin_z, int size, float spacing)
{
    if (size <= 0 || !(spacing > 0.0f)) {
        return boat_mat4_identity();
    }
    double extent = (double)size * (double)spacing;
    double x0 = (double)origin_x * (double)spacing;
    double z0 = (double)origin_z * (double)spacing;
    // Column-vector matrix mapping world (x, y, z, 1) -> SDL_GPU NDC:
    //   x in [x0, x0 + extent] -> [-1, +1]
    //   z in [z0, z0 + extent] -> [+1, -1] (top-down texel row 0 = z0)
    //   y in [-1000, +1000]    -> [0, 1]   (y = 0 -> 0.5)
    BoatMat4 m = { 0 };
    m.m0 = (float)(2.0 / extent);
    m.m12 = (float)(-(2.0 * x0 + extent) / extent);
    m.m9 = (float)(-2.0 / extent);
    m.m13 = (float)((2.0 * z0 + extent) / extent);
    m.m6 = 0.0005f;
    m.m14 = 0.5f;
    m.m15 = 1.0f;
    return m;
}

BoatMat4 gpu_sdl_mat4_view_projection(View3D camera, float aspect)
{
    BoatMat4 view = gpu_sdl_mat4_view(camera);
    BoatMat4 proj = gpu_sdl_mat4_perspective_zo(
        camera.vertical_fov, aspect, camera.near_plane, camera.far_plane);
    return boat_mat4_mul(view, proj);
}

BoatMat4 gpu_sdl_mat4_mvp(BoatMat4 model, BoatMat4 view_projection)
{
    return boat_mat4_mul(model, view_projection);
}

void gpu_sdl_mat4_pack_column_major(BoatMat4 m, float out[16]) { boat_mat4_to_float16(m, out); }

void gpu_sdl_mat4_pack_normal3x3(BoatMat4 model, float out[9])
{
    float a00 = model.m0, a01 = model.m4, a02 = model.m8;
    float a10 = model.m1, a11 = model.m5, a12 = model.m9;
    float a20 = model.m2, a21 = model.m6, a22 = model.m10;

    float c00 = a11 * a22 - a12 * a21;
    float c01 = -(a10 * a22 - a12 * a20);
    float c02 = a10 * a21 - a11 * a20;

    float c10 = -(a01 * a22 - a02 * a21);
    float c11 = a00 * a22 - a02 * a20;
    float c12 = -(a00 * a21 - a01 * a20);

    float c20 = a01 * a12 - a02 * a11;
    float c21 = -(a00 * a12 - a02 * a10);
    float c22 = a00 * a11 - a01 * a10;

    float det = a00 * c00 + a01 * c01 + a02 * c02;
    if (!(fabsf(det) > 1e-12f) || !isfinite(det)) {
        out[0] = 1.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 0.0f;
        out[4] = 1.0f;
        out[5] = 0.0f;
        out[6] = 0.0f;
        out[7] = 0.0f;
        out[8] = 1.0f;
        return;
    }
    float inv_det = 1.0f / det;
    // Cofactor matrix divided by det IS transpose(inverse(A)).
    // Pack column-major (col 0 = c00, c10, c20).
    out[0] = c00 * inv_det;
    out[1] = c10 * inv_det;
    out[2] = c20 * inv_det;
    out[3] = c01 * inv_det;
    out[4] = c11 * inv_det;
    out[5] = c21 * inv_det;
    out[6] = c02 * inv_det;
    out[7] = c12 * inv_det;
    out[8] = c22 * inv_det;
}

BoatBoundingBox gpu_sdl_transform_bounds(BoatBoundingBox local, BoatMat4 model)
{
    BoatVec3 low = { INFINITY, INFINITY, INFINITY };
    BoatVec3 high = { -INFINITY, -INFINITY, -INFINITY };
    for (int i = 0; i < 8; ++i) {
        BoatVec3 corner = {
            (i & 1) ? local.max.x : local.min.x,
            (i & 2) ? local.max.y : local.min.y,
            (i & 4) ? local.max.z : local.min.z,
        };
        BoatVec3 world = boat_vec3_transform(corner, model);
        low = boat_vec3_min(low, world);
        high = boat_vec3_max(high, world);
    }
    return (BoatBoundingBox) { low, high };
}

bool gpu_sdl_box_in_view(BoatMat4 vp, BoatBoundingBox box)
{
    int outside[6] = { 0 };
    for (int i = 0; i < 8; ++i) {
        float x = (i & 1) ? box.max.x : box.min.x;
        float y = (i & 2) ? box.max.y : box.min.y;
        float z = (i & 4) ? box.max.z : box.min.z;

        float cx = vp.m0 * x + vp.m4 * y + vp.m8 * z + vp.m12;
        float cy = vp.m1 * x + vp.m5 * y + vp.m9 * z + vp.m13;
        float cz = vp.m2 * x + vp.m6 * y + vp.m10 * z + vp.m14;
        float cw = vp.m3 * x + vp.m7 * y + vp.m11 * z + vp.m15;

        outside[0] += (cx < -cw); // left
        outside[1] += (cx > cw); // right
        outside[2] += (cy < -cw); // bottom
        outside[3] += (cy > cw); // top
        outside[4] += (cz < 0.0f); // near (Metal/Vulkan/D3D12 [0, 1])
        outside[5] += (cz > cw); // far
    }
    for (int plane = 0; plane < 6; ++plane) {
        if (outside[plane] == 8) {
            return false;
        }
    }
    return true;
}

GpuSdlViewportLayout gpu_sdl_viewport_layout(
    int logical_width, int logical_height, int drawable_width, int drawable_height)
{
    GpuSdlViewportLayout layout = { 0 };
    if (logical_width <= 0) {
        logical_width = 320;
    }
    if (logical_height <= 0) {
        logical_height = 200;
    }
    if (drawable_width <= 0) {
        drawable_width = logical_width;
    }
    if (drawable_height <= 0) {
        drawable_height = logical_height;
    }
    layout.logical_width = logical_width;
    layout.logical_height = logical_height;
    layout.drawable_width = drawable_width;
    layout.drawable_height = drawable_height;

    int sx = drawable_width / logical_width;
    int sy = drawable_height / logical_height;
    int scale = sx < sy ? sx : sy;
    if (scale >= 1) {
        int w = logical_width * scale;
        int h = logical_height * scale;
        layout.scale = scale;
        layout.viewport = (BoatRect) {
            .x = (float)((drawable_width - w) / 2),
            .y = (float)((drawable_height - h) / 2),
            .width = (float)w,
            .height = (float)h,
        };
        return layout;
    }

    // Drawable is smaller than logical size: preserve aspect ratio inside drawable.
    float fx = (float)drawable_width / (float)logical_width;
    float fy = (float)drawable_height / (float)logical_height;
    float fit = fx < fy ? fx : fy;
    int w = (int)floorf((float)logical_width * fit + 0.5f);
    int h = (int)floorf((float)logical_height * fit + 0.5f);
    if (w < 1) {
        w = 1;
    }
    if (h < 1) {
        h = 1;
    }
    if (w > drawable_width) {
        w = drawable_width;
    }
    if (h > drawable_height) {
        h = drawable_height;
    }
    layout.scale = 0;
    layout.viewport = (BoatRect) {
        .x = (float)((drawable_width - w) / 2),
        .y = (float)((drawable_height - h) / 2),
        .width = (float)w,
        .height = (float)h,
    };
    return layout;
}

bool gpu_sdl_pack_facade_data(const BoatSceneryFacade *facades, size_t facade_count,
    const BoatSceneryWindowStyle *styles, size_t style_count, float **out_texels, int *out_width,
    int *out_height)
{
    if (!out_texels || !out_width || !out_height) {
        return false;
    }
    *out_texels = NULL;
    *out_width = 0;
    *out_height = 0;
    if (!facades || !styles || facade_count == 0 || style_count == 0
        || facade_count > GPU_SDL_FACADE_ID_LIMIT) {
        return true;
    }
    size_t rows = (facade_count + GPU_SDL_FACADE_ROW_RECORDS - 1u) / GPU_SDL_FACADE_ROW_RECORDS;
    size_t float_count = rows * (size_t)GPU_SDL_FACADE_TEX_WIDTH * 4u;
    float *texels = calloc(float_count, sizeof(*texels));
    if (!texels) {
        return false;
    }
    for (size_t i = 0; i < facade_count; ++i) {
        const BoatSceneryFacade *f = &facades[i];
        if ((size_t)f->style >= style_count) {
            free(texels);
            return false;
        }
        const BoatSceneryWindowStyle *st = &styles[f->style];
        uint32_t seed = building_window_facade_seed(f->id_hash, f->index);
        size_t row = i / GPU_SDL_FACADE_ROW_RECORDS;
        size_t col = i % GPU_SDL_FACADE_ROW_RECORDS;
        float *t = &texels[(row * (size_t)GPU_SDL_FACADE_TEX_WIDTH
                               + col * GPU_SDL_FACADE_TEXELS_PER_RECORD)
            * 4u];
        const float record[12] = {
            (float)(seed & 0xFFFFu),
            (float)(seed >> 16u),
            (float)f->bays,
            (float)((unsigned)f->floors | ((unsigned)f->profile << 16u)),
            st->first_bay,
            st->bay_pitch,
            st->first_floor,
            st->floor_pitch,
            st->ground_width,
            st->ground_height,
            st->upper_width,
            st->upper_height,
        };
        memcpy(t, record, sizeof(record));
    }
    *out_texels = texels;
    *out_width = GPU_SDL_FACADE_TEX_WIDTH;
    *out_height = (int)rows;
    return true;
}

static BoatVec2 planar_world_uv(BoatVec3 point, BoatVec3 normal)
{
    const float density = 0.04f;
    if (fabsf(normal.y) > fabsf(normal.x) && fabsf(normal.y) > fabsf(normal.z)) {
        return (BoatVec2) { point.x * density, point.z * density };
    }
    if (fabsf(normal.x) > fabsf(normal.z)) {
        return (BoatVec2) { point.z * density, -point.y * density };
    }
    return (BoatVec2) { point.x * density, -point.y * density };
}

// Writes three vertices and indices per triangle, in order, and never reads them back.
static BoatBoundingBox pack_triangles(const Mesh3D *source, const unsigned int *triangle_indices,
    size_t count, const BoatVec3 *smooth_normals, GpuSdlVertex *vertices, uint32_t *indices)
{
    BoatVec3 low = { INFINITY, INFINITY, INFINITY };
    BoatVec3 high = { -INFINITY, -INFINITY, -INFINITY };
    uint32_t vcount = 0;

    for (size_t i = 0; i < count; ++i) {
        size_t ti = triangle_indices ? triangle_indices[i] : i;
        const Triangle3D *t = &source->triangles[ti];
        BoatVec3 p[3] = {
            source->vertices[t->vertices[0]],
            source->vertices[t->vertices[1]],
            source->vertices[t->vertices[2]],
        };
        BoatVec3 face_cross = boat_vec3_cross(boat_vec3_sub(p[1], p[0]), boat_vec3_sub(p[2], p[0]));
        float face_len = boat_vec3_len(face_cross);
        BoatVec3 face_normal = face_len > 1e-6f ? boat_vec3_scale(face_cross, 1.0f / face_len)
                                                : (BoatVec3) { 0.0f, 1.0f, 0.0f };

        for (int j = 0; j < 3; ++j) {
            BoatVec3 n = smooth_normals ? smooth_normals[t->vertices[j]] : face_normal;
            BoatVec2 uv = planar_world_uv(p[j], face_normal);
            GpuSdlVertex v = {
                .position = { p[j].x, p[j].y, p[j].z },
                .normal = { n.x, n.y, n.z, 1.0f },
                .texcoord = { uv.x, uv.y },
                .color = { t->color.r, t->color.g, t->color.b, t->color.a },
            };
            vertices[vcount] = v;
            indices[i * 3 + (size_t)j] = vcount;
            ++vcount;
            low = boat_vec3_min(low, p[j]);
            high = boat_vec3_max(high, p[j]);
        }
    }
    return (BoatBoundingBox) { low, high };
}

BoatBoundingBox gpu_sdl_pack_flat_into(
    const Mesh3D *source, GpuSdlVertex *vertices, uint32_t *indices)
{
    return pack_triangles(source, NULL, source->triangle_count, NULL, vertices, indices);
}

bool gpu_sdl_pack_mesh3d(const Mesh3D *source, const unsigned int *triangle_indices,
    size_t triangle_count, GpuSdlNormalMode normal_mode, GpuSdlPackedMesh *out)
{
    if (!out) {
        return false;
    }
    *out = (GpuSdlPackedMesh) { 0 };
    if (!source || !source->vertices || !source->triangles) {
        return false;
    }
    size_t count = triangle_indices ? triangle_count : source->triangle_count;
    if (count == 0) {
        return true;
    }
    if (count > (size_t)(UINT32_MAX / 3)) {
        return false;
    }
    for (size_t i = 0; triangle_indices && i < count; ++i) {
        if (triangle_indices[i] >= source->triangle_count) {
            return false;
        }
    }
    uint32_t index_count = (uint32_t)(count * 3);
    BoatVec3 *smooth_normals = NULL;
    size_t smooth_cap = 0;

    if (normal_mode == GPU_SDL_NORMAL_SMOOTH) {
        unsigned int max_vid = 0;
        for (size_t i = 0; i < count; ++i) {
            size_t ti = triangle_indices ? triangle_indices[i] : i;
            const Triangle3D *t = &source->triangles[ti];
            for (int j = 0; j < 3; ++j) {
                if (t->vertices[j] > max_vid) {
                    max_vid = t->vertices[j];
                }
            }
        }
        smooth_cap = (size_t)max_vid + 1;
        smooth_normals = calloc(smooth_cap, sizeof(*smooth_normals));
        if (!smooth_normals) {
            return false;
        }
        for (size_t i = 0; i < count; ++i) {
            size_t ti = triangle_indices ? triangle_indices[i] : i;
            const Triangle3D *t = &source->triangles[ti];
            BoatVec3 a = source->vertices[t->vertices[0]];
            BoatVec3 b = source->vertices[t->vertices[1]];
            BoatVec3 c = source->vertices[t->vertices[2]];
            BoatVec3 cross = boat_vec3_cross(boat_vec3_sub(b, a), boat_vec3_sub(c, a));
            for (int j = 0; j < 3; ++j) {
                smooth_normals[t->vertices[j]]
                    = boat_vec3_add(smooth_normals[t->vertices[j]], cross);
            }
        }
        for (size_t i = 0; i < smooth_cap; ++i) {
            float len = boat_vec3_len(smooth_normals[i]);
            if (len > 1e-6f) {
                smooth_normals[i] = boat_vec3_scale(smooth_normals[i], 1.0f / len);
            } else {
                smooth_normals[i] = (BoatVec3) { 0.0f, 1.0f, 0.0f };
            }
        }
    }

    GpuSdlVertex *vertices = malloc((size_t)index_count * sizeof(*vertices));
    uint32_t *indices = malloc((size_t)index_count * sizeof(*indices));
    if (!vertices || !indices) {
        free(smooth_normals);
        free(vertices);
        free(indices);
        return false;
    }

    const BoatBoundingBox bounds
        = pack_triangles(source, triangle_indices, count, smooth_normals, vertices, indices);
    free(smooth_normals);
    out->vertices = vertices;
    out->indices = indices;
    out->vertex_count = index_count;
    out->index_count = index_count;
    out->bounds = bounds;
    return true;
}

bool gpu_sdl_pack_unit_cube(GpuSdlPackedMesh *out)
{
    static const BoatVec3 points[8] = {
        { -0.5f, -0.5f, -0.5f },
        { 0.5f, -0.5f, -0.5f },
        { 0.5f, 0.5f, -0.5f },
        { -0.5f, 0.5f, -0.5f },
        { -0.5f, -0.5f, 0.5f },
        { 0.5f, -0.5f, 0.5f },
        { 0.5f, 0.5f, 0.5f },
        { -0.5f, 0.5f, 0.5f },
    };
    static const Triangle3D triangles[12] = {
        { { 0, 2, 1 }, { 255, 255, 255, 255 } },
        { { 0, 3, 2 }, { 255, 255, 255, 255 } },
        { { 5, 7, 4 }, { 255, 255, 255, 255 } },
        { { 5, 6, 7 }, { 255, 255, 255, 255 } },
        { { 4, 3, 0 }, { 255, 255, 255, 255 } },
        { { 4, 7, 3 }, { 255, 255, 255, 255 } },
        { { 1, 6, 5 }, { 255, 255, 255, 255 } },
        { { 1, 2, 6 }, { 255, 255, 255, 255 } },
        { { 3, 6, 2 }, { 255, 255, 255, 255 } },
        { { 3, 7, 6 }, { 255, 255, 255, 255 } },
        { { 4, 1, 5 }, { 255, 255, 255, 255 } },
        { { 4, 0, 1 }, { 255, 255, 255, 255 } },
    };
    Mesh3D cube = { points, triangles, 12 };
    return gpu_sdl_pack_mesh3d(&cube, NULL, 0, GPU_SDL_NORMAL_FLAT, out);
}

bool gpu_sdl_pack_unit_plane(GpuSdlPackedMesh *out)
{
    static const BoatVec3 points[4] = {
        { -0.5f, 0.0f, -0.5f },
        { -0.5f, 0.0f, 0.5f },
        { 0.5f, 0.0f, 0.5f },
        { 0.5f, 0.0f, -0.5f },
    };
    static const Triangle3D triangles[2] = {
        { { 0, 1, 2 }, { 255, 255, 255, 255 } },
        { { 0, 2, 3 }, { 255, 255, 255, 255 } },
    };
    Mesh3D plane = { points, triangles, 2 };
    if (!gpu_sdl_pack_mesh3d(&plane, NULL, 0, GPU_SDL_NORMAL_FLAT, out)) {
        return false;
    }
    static const float uvs[6][2] = {
        { 0.0f, 0.0f },
        { 0.0f, 1.0f },
        { 1.0f, 1.0f },
        { 0.0f, 0.0f },
        { 1.0f, 1.0f },
        { 1.0f, 0.0f },
    };
    for (uint32_t i = 0; i < out->vertex_count && i < 6; ++i) {
        out->vertices[i].texcoord[0] = uvs[i][0];
        out->vertices[i].texcoord[1] = uvs[i][1];
    }
    return true;
}

void gpu_sdl_packed_mesh_free(GpuSdlPackedMesh *packed)
{
    if (!packed) {
        return;
    }
    free(packed->vertices);
    free(packed->indices);
    *packed = (GpuSdlPackedMesh) { 0 };
}

GpuSdlInstance gpu_sdl_make_instance(BoatMat4 model, BoatColor color, bool emissive)
{
    GpuSdlInstance inst = { 0 };
    float cols[16];
    gpu_sdl_mat4_pack_column_major(model, cols);
    memcpy(inst.model_col0, &cols[0], 4 * sizeof(float));
    memcpy(inst.model_col1, &cols[4], 4 * sizeof(float));
    memcpy(inst.model_col2, &cols[8], 4 * sizeof(float));
    memcpy(inst.model_col3, &cols[12], 4 * sizeof(float));

    float normal_cols[9];
    gpu_sdl_mat4_pack_normal3x3(model, normal_cols);
    memcpy(inst.normal_col0, &normal_cols[0], 3 * sizeof(float));
    memcpy(inst.normal_col1, &normal_cols[3], 3 * sizeof(float));
    memcpy(inst.normal_col2, &normal_cols[6], 3 * sizeof(float));

    inst.color[0] = (float)color.r / 255.0f;
    inst.color[1] = (float)color.g / 255.0f;
    inst.color[2] = (float)color.b / 255.0f;
    inst.color[3] = (float)color.a / 255.0f;
    inst.emissive = emissive ? 1.0f : 0.0f;
    return inst;
}

void gpu_sdl_batch_reset(GpuSdlInstanceBatch *batch)
{
    if (!batch) {
        return;
    }
    batch->instance_count = 0;
    batch->run_count = 0;
}

void gpu_sdl_batch_destroy(GpuSdlInstanceBatch *batch)
{
    if (!batch) {
        return;
    }
    free(batch->instances);
    free(batch->runs);
    *batch = (GpuSdlInstanceBatch) { 0 };
}

static bool reserve_run(GpuSdlInstanceBatch *batch)
{
    if (batch->run_count < batch->run_capacity) {
        return true;
    }
    uint32_t next_cap = batch->run_capacity ? batch->run_capacity * 2 : 32;
    if (next_cap < batch->run_capacity) {
        return false;
    }
    GpuSdlBatchRun *grown = realloc(batch->runs, (size_t)next_cap * sizeof(*grown));
    if (!grown) {
        return false;
    }
    batch->runs = grown;
    batch->run_capacity = next_cap;
    return true;
}

bool gpu_sdl_batch_add_stored(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    uint32_t first, uint32_t count)
{
    if (!batch || !reserve_run(batch)) {
        return false;
    }
    batch->runs[batch->run_count++] = (GpuSdlBatchRun) {
        .mesh_id = mesh_id,
        .texture_id = texture_id,
        .first_instance = first,
        .instance_count = count,
        .pass_kind = GPU_SDL_PASS_STANDARD,
        .stored = true,
    };
    return true;
}

bool gpu_sdl_batch_add_matrix_pass(GpuSdlInstanceBatch *batch, uint32_t mesh_id,
    uint32_t texture_id, bool double_sided, GpuSdlPassKind pass_kind, BoatMat4 model,
    BoatColor color, bool emissive)
{
    if (!batch) {
        return false;
    }
    if (batch->instance_count == batch->instance_capacity) {
        uint32_t next_cap = batch->instance_capacity ? batch->instance_capacity * 2 : 128;
        if (next_cap < batch->instance_capacity) {
            return false;
        }
        GpuSdlInstance *grown = realloc(batch->instances, (size_t)next_cap * sizeof(*grown));
        if (!grown) {
            return false;
        }
        batch->instances = grown;
        batch->instance_capacity = next_cap;
    }

    bool can_merge = batch->run_count > 0;
    if (can_merge) {
        GpuSdlBatchRun *prev = &batch->runs[batch->run_count - 1];
        can_merge = !prev->stored && prev->mesh_id == mesh_id && prev->texture_id == texture_id
            && prev->double_sided == double_sided && prev->pass_kind == pass_kind;
    }
    if (!can_merge) {
        if (!reserve_run(batch)) {
            return false;
        }
        batch->runs[batch->run_count++] = (GpuSdlBatchRun) {
            .mesh_id = mesh_id,
            .texture_id = texture_id,
            .first_instance = batch->instance_count,
            .instance_count = 0,
            .double_sided = double_sided,
            .pass_kind = pass_kind,
        };
    }

    batch->instances[batch->instance_count++] = gpu_sdl_make_instance(model, color, emissive);
    batch->runs[batch->run_count - 1].instance_count++;
    return true;
}

bool gpu_sdl_batch_add_pass(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    bool double_sided, GpuSdlPassKind pass_kind, Transform3D transform, BoatColor color,
    bool emissive)
{
    return gpu_sdl_batch_add_matrix_pass(batch, mesh_id, texture_id, double_sided, pass_kind,
        gpu_sdl_mat4_transform(transform), color, emissive);
}

bool gpu_sdl_batch_add_matrix(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    bool double_sided, BoatMat4 model, BoatColor color, bool emissive)
{
    return gpu_sdl_batch_add_matrix_pass(
        batch, mesh_id, texture_id, double_sided, GPU_SDL_PASS_STANDARD, model, color, emissive);
}

bool gpu_sdl_batch_add(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    bool double_sided, Transform3D transform, BoatColor color, bool emissive)
{
    return gpu_sdl_batch_add_matrix_pass(batch, mesh_id, texture_id, double_sided,
        GPU_SDL_PASS_STANDARD, gpu_sdl_mat4_transform(transform), color, emissive);
}
