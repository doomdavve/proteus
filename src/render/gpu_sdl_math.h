#ifndef PROTEUS_GPU_SDL_MATH_H
#define PROTEUS_GPU_SDL_MATH_H

// Display-free math, frustum culling, shadow projection, facade packing, viewport layout,
// mesh packing and instanced batching helpers for proteus_gpu_sdl (RE3.2-RE3.3).
// Contains no SDL headers.

#include "core/boat_types.h"
#include "core/geometry3d.h"
#include "render/renderer3d.h"
#include "scenery/boat_scenery.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum GpuSdlNormalMode {
    GPU_SDL_NORMAL_FLAT = 0,
    GPU_SDL_NORMAL_SMOOTH = 1,
} GpuSdlNormalMode;

typedef enum GpuSdlPassKind {
    GPU_SDL_PASS_STANDARD = 0,
    GPU_SDL_PASS_GROUND = 1,
    GPU_SDL_PASS_FACADE = 2,
    GPU_SDL_PASS_WINDOW = 3,
    GPU_SDL_PASS_GHOST = 4,
    GPU_SDL_PASS_TERRAIN = 5,
} GpuSdlPassKind;

// Facade data texture packs 256 facade records per row, 3 RGBA32F texels per record (768 texels
// wide), matching assets/shaders/sdl/city.frag.hlsl.
enum {
    GPU_SDL_FACADE_ROW_RECORDS = 256,
    GPU_SDL_FACADE_TEXELS_PER_RECORD = 3,
    GPU_SDL_FACADE_TEX_WIDTH = GPU_SDL_FACADE_ROW_RECORDS * GPU_SDL_FACADE_TEXELS_PER_RECORD,
    GPU_SDL_FACADE_ID_LIMIT = 32767,
};

typedef struct GpuSdlVertex {
    float position[3];
    float normal[4]; // xyz: unit normal (y = facade_id on facade meshes), w: 1 + baked AO (0..255)
    float texcoord[2];
    uint8_t color[4];
} GpuSdlVertex;

_Static_assert(sizeof(GpuSdlVertex) == 40, "GpuSdlVertex must stay tightly packed (40 bytes)");

typedef struct GpuSdlInstance {
    float model_col0[4];
    float model_col1[4];
    float model_col2[4];
    float model_col3[4];
    float normal_col0[3];
    float normal_col1[3];
    float normal_col2[3];
    float color[4];
    float emissive;
} GpuSdlInstance;

_Static_assert(
    sizeof(GpuSdlInstance) == 120, "GpuSdlInstance must stay tightly packed (120 bytes)");

typedef struct GpuSdlPackedMesh {
    GpuSdlVertex *vertices;
    uint32_t *indices;
    uint32_t vertex_count;
    uint32_t index_count;
    BoatBoundingBox bounds;
} GpuSdlPackedMesh;

typedef struct GpuSdlViewportLayout {
    int scale; // Integer scale >= 1 when drawable >= logical; 0 for aspect-fit fallback.
    BoatRect viewport; // Centered destination rect inside the drawable.
    int logical_width;
    int logical_height;
    int drawable_width;
    int drawable_height;
} GpuSdlViewportLayout;

typedef struct GpuSdlBatchRun {
    uint32_t mesh_id;
    uint32_t texture_id;
    uint32_t first_instance;
    uint32_t instance_count;
    bool double_sided;
    GpuSdlPassKind pass_kind;
    bool stored; // first_instance counts in the scene's woods buffer, not the frame's instances.
} GpuSdlBatchRun;

typedef struct GpuSdlInstanceBatch {
    GpuSdlInstance *instances;
    uint32_t instance_count;
    uint32_t instance_capacity;
    GpuSdlBatchRun *runs;
    uint32_t run_count;
    uint32_t run_capacity;
} GpuSdlInstanceBatch;

// Compose TRANSFORM as scale -> XYZ rotation -> translation, matching renderer3d.
BoatMat4 gpu_sdl_mat4_transform(Transform3D transform);

// Standard right-handed Y-up view matrix from View3D (camera looks along -Z in view space).
BoatMat4 gpu_sdl_mat4_view(View3D camera);

// Right-handed perspective projection mapping view Z in [-near, -far] to Metal/Vulkan/D3D12
// NDC depth [0, 1]. Returns identity if parameters are invalid.
BoatMat4 gpu_sdl_mat4_perspective_zo(
    float fov_y_radians, float aspect, float near_plane, float far_plane);

// Right-handed orthographic projection mapping view Z in [-near, -far] to Metal/Vulkan/D3D12
// NDC depth [0, 1]. Returns identity if parameters are invalid.
BoatMat4 gpu_sdl_mat4_ortho_zo(
    float left, float right, float bottom, float top, float near_plane, float far_plane);

// Texel-snapped directional shadow view-projection matrix in [0, 1] NDC depth, matching
// the shadow camera's ortho coverage.
BoatMat4 gpu_sdl_shadow_view_projection(
    BoatVec3 target, BoatVec3 light_direction, float coverage, int map_size, float light_distance);

// Linearize a [0, 1] NDC depth produced by gpu_sdl_mat4_perspective_zo back to positive view
// distance in [near_plane, far_plane].
float gpu_sdl_linearize_depth_zo(float depth, float near_plane, float far_plane);

// Planar water reflection camera: mirrors position/target across y = 0, flips up to (0, -1, 0),
// and applies 20% vertical FOV overscan.
View3D gpu_sdl_reflection_camera(View3D camera);

// World-anchored texel origin for the boat-following wake stamp field.
void gpu_sdl_wake_stamp_origin(
    BoatVec2 centre, int size, float spacing, int *out_origin_x, int *out_origin_z);

// Block-quantized texel origin for the boat-following water history domain.
void gpu_sdl_water_history_origin(
    BoatVec2 centre, int size, float spacing, int block, int *out_origin_x, int *out_origin_z);

// Orthographic top-down projection mapping world (x, y, z) into top-down SDL_GPU NDC where
// x in [x0, x0 + extent] -> [-1, +1] and z in [z0, z0 + extent] -> [+1, -1] (texel row 0 = z0).
BoatMat4 gpu_sdl_water_history_mask_vp(int origin_x, int origin_z, int size, float spacing);

// Combined view-projection and model-view-projection matrices (column-vector convention).
BoatMat4 gpu_sdl_mat4_view_projection(View3D camera, float aspect);
BoatMat4 gpu_sdl_mat4_mvp(BoatMat4 model, BoatMat4 view_projection);

// Pack BoatMat4 (row-major struct fields) into column-major float[16] for GPU upload.
void gpu_sdl_mat4_pack_column_major(BoatMat4 m, float out[16]);

// Pack the upper-left 3x3 inverse-transpose of MODEL into column-major float[9] for normals.
// Falls back to identity if MODEL is singular.
void gpu_sdl_mat4_pack_normal3x3(BoatMat4 model, float out[9]);

// Transform LOCAL bounding box by MODEL and return its world-space AABB.
BoatBoundingBox gpu_sdl_transform_bounds(BoatBoundingBox local, BoatMat4 model);

// True unless all eight corners of BOX lie outside a single [0, 1]-depth clip plane of VP.
bool gpu_sdl_box_in_view(BoatMat4 view_projection, BoatBoundingBox box);

// Compute centered integer-scaled nearest viewport (or aspect-fit fallback if drawable is smaller).
GpuSdlViewportLayout gpu_sdl_viewport_layout(
    int logical_width, int logical_height, int drawable_width, int drawable_height);

// Pack migrated facade records into an RGBA32F float array (width = GPU_SDL_FACADE_TEX_WIDTH,
// height = ceil(count / 256)). Caller frees *OUT_TEXELS. Returns false on allocation failure or
// invalid inputs. When COUNT == 0 or COUNT > GPU_SDL_FACADE_ID_LIMIT, outputs NULL/0/0 and returns
// true.
bool gpu_sdl_pack_facade_data(const BoatSceneryFacade *facades, size_t facade_count,
    const BoatSceneryWindowStyle *styles, size_t style_count, float **out_texels, int *out_width,
    int *out_height);

// Pack Mesh3D (or a triangle index subset when TRIANGLE_INDICES != NULL) into interleaved
// GpuSdlVertex + uint32_t indices with flat or smooth normals and planar UVs (normal.w = 1.0).
bool gpu_sdl_pack_mesh3d(const Mesh3D *source, const unsigned int *triangle_indices,
    size_t triangle_count, GpuSdlNormalMode normal_mode, GpuSdlPackedMesh *out);

// Pack all of a non-empty SOURCE, flat shaded, into the caller's 3 * triangle_count vertices and
// indices. Only writes to them, in order, so they may be mapped GPU memory.
BoatBoundingBox gpu_sdl_pack_flat_into(
    const Mesh3D *source, GpuSdlVertex *vertices, uint32_t *indices);

// Pack canonical unit cube [-0.5, 0.5]^3 (CCW outward winding) or unit XZ plane [-0.5, 0.5].
bool gpu_sdl_pack_unit_cube(GpuSdlPackedMesh *out);
bool gpu_sdl_pack_unit_plane(GpuSdlPackedMesh *out);

void gpu_sdl_packed_mesh_free(GpuSdlPackedMesh *packed);

// Populate one GpuSdlInstance from a model matrix, tint color, and emissive flag.
GpuSdlInstance gpu_sdl_make_instance(BoatMat4 model, BoatColor color, bool emissive);

// Instanced batch builder: coalesces consecutive identical (mesh_id, texture_id, double_sided,
// pass_kind).
void gpu_sdl_batch_reset(GpuSdlInstanceBatch *batch);
void gpu_sdl_batch_destroy(GpuSdlInstanceBatch *batch);
// Draw COUNT instances already stored on the GPU, from FIRST. Costs no per-frame upload.
bool gpu_sdl_batch_add_stored(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    uint32_t first, uint32_t count);
bool gpu_sdl_batch_add_matrix_pass(GpuSdlInstanceBatch *batch, uint32_t mesh_id,
    uint32_t texture_id, bool double_sided, GpuSdlPassKind pass_kind, BoatMat4 model,
    BoatColor color, bool emissive);
bool gpu_sdl_batch_add_pass(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    bool double_sided, GpuSdlPassKind pass_kind, Transform3D transform, BoatColor color,
    bool emissive);
bool gpu_sdl_batch_add_matrix(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    bool double_sided, BoatMat4 model, BoatColor color, bool emissive);
bool gpu_sdl_batch_add(GpuSdlInstanceBatch *batch, uint32_t mesh_id, uint32_t texture_id,
    bool double_sided, Transform3D transform, BoatColor color, bool emissive);

#endif
