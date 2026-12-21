#include "render/gpu_sdl_scene.h"

#include "core/boat_math.h"
#include "core/waterfront_upstream.h"
#include "render/boat_flag.h"
#include "render/boat_skin.h"
#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/waterfront_harbor_view.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct SceneVsUniforms {
    float view_projection[16];
} SceneVsUniforms;

typedef struct SceneFsUniforms {
    float sun_direction[4];
    float ambient_color[4];
    float direct_color[4];
    float unlit_tint[4];
    float camera_position[4];
    float fog_color_start[4];
    float fog_end_pad[4];
} SceneFsUniforms;

typedef struct SkyFsUniforms {
    float forward_grad[4];
    float right_scale_x[4];
    float up_scale_y[4];
    float sky_horizon_ox[4];
    float sky_zenith_oy[4];
    float sun_dir_halo[4];
    float sun_halo_radius[4];
    float sun_disc_strength[4];
    float cloud_underside[4];
    float cloud_rim[4];
} SkyFsUniforms;

enum {
    TEX_WHITE = 0,
    TEX_ROOF = 1,
};

enum {
    MESH_UNIT_CUBE = 0,
    MESH_UNIT_PLANE,
    MESH_HARBOR_QUAY,
    MESH_HARBOR_PONTOON,
    MESH_HARBOR_FERRY,
    MESH_LIFT_SPAN,
    MESH_PLAYER_FLAG,
    MESH_GHOST_FLAG,
    MESH_WATER,
    MESH_CORNER_OPAQUE,
    MESH_CORNER_EMISSIVE,
    MESH_CRANE,
    MESH_PLAYER_HULL_BASE,
    MESH_PLAYER_CABIN_BASE = MESH_PLAYER_HULL_BASE + BOAT_SKIN_COUNT,
    MESH_PLAYER_ENGINE_BASE = MESH_PLAYER_CABIN_BASE + BOAT_SKIN_COUNT,
    MESH_GULL_BASE = MESH_PLAYER_ENGINE_BASE + BOAT_SKIN_COUNT,
    MESH_HARBOR_RECIPE_BASE = MESH_GULL_BASE + WATERFRONT_GULL_PARTS,
    MESH_HARBOR_CUSTOM_BASE = MESH_HARBOR_RECIPE_BASE + BOAT_SCENE_BERTH_RECIPES,
    MESH_TRAFFIC_BASE = MESH_HARBOR_CUSTOM_BASE + BOAT_SCENE_BERTHS,
    MESH_RIVAL_FLAG_BASE = MESH_TRAFFIC_BASE + WATERFRONT_TRAFFIC_MESH_SLOTS,
    MESH_DYNAMIC_TILE_BASE = MESH_RIVAL_FLAG_BASE + WATERFRONT_RIVALS,
};

typedef struct GpuSdlMapTile {
    GpuSdlMesh *land;
    GpuSdlMesh *roof;
    BoatBoundingBox bounds;
} GpuSdlMapTile;

struct GpuSdlScene {
    GpuSdlDevice *device;

    SDL_GPUGraphicsPipeline *sky_pipeline;
    SDL_GPUGraphicsPipeline *mesh_cull_back_pipeline;
    SDL_GPUGraphicsPipeline *mesh_cull_none_pipeline;

    GpuSdlTexture *white_tex;
    GpuSdlTexture *sky_mask_tex;
    GpuSdlTexture *roof_tex;

    GpuSdlMesh *unit_cube;
    GpuSdlMesh *unit_plane;
    GpuSdlMesh *player_hull[BOAT_SKIN_COUNT];
    GpuSdlMesh *player_cabin[BOAT_SKIN_COUNT];
    GpuSdlMesh *player_engine[BOAT_SKIN_COUNT];
    GpuSdlMesh *gull[WATERFRONT_GULL_PARTS];
    GpuSdlMesh *harbor_quay;
    GpuSdlMesh *harbor_pontoon;
    GpuSdlMesh *harbor_ferry;
    GpuSdlMesh *harbor_recipe[BOAT_SCENE_BERTH_RECIPES];
    GpuSdlMesh *harbor_custom[BOAT_SCENE_BERTHS];
    WaterfrontHarborModels harbor_models;
    GpuSdlMesh *traffic[WATERFRONT_TRAFFIC_MESH_SLOTS];
    GpuSdlMesh *lift_span;

    GpuSdlMesh *player_flag;
    GpuSdlMesh *rival_flags[WATERFRONT_RIVALS];
    GpuSdlMesh *ghost_flag;
    GpuSdlMesh *water_mesh;

    GpuSdlMapTile *tiles;
    size_t tile_count;
    GpuSdlMesh *corner_opaque;
    GpuSdlMesh *corner_emissive;
    GpuSdlMesh *crane;
    bool has_scenery;
    bool river_scenery;

    GpuSdlInstanceBatch batch;
    SDL_GPUBuffer *instance_buffer;
    uint32_t instance_buffer_bytes;
    SDL_GPUTransferBuffer *instance_transfer;
    uint32_t instance_transfer_bytes;
};

static const BoatColor LAMP_LENS_COLOR = { 255, 218, 132, 255 };
static const BoatColor HEADLIGHT_LENS_COLOR = { 255, 246, 202, 255 };
static const BoatColor TAILLIGHT_LENS_COLOR = { 240, 56, 34, 255 };
static const BoatColor GHOST_TINT = { 90, 240, 255, 255 };
static const BoatColor WHITE_COLOR = { 255, 255, 255, 255 };

static bool create_scene_pipelines(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;

    SDL_GPUShader *sky_vs
        = gpu_sdl_create_embedded_shader(dev, SDL_GPU_SHADERSTAGE_VERTEX, "sky_vs_main", 0, 0);
    SDL_GPUShader *sky_fs
        = gpu_sdl_create_embedded_shader(dev, SDL_GPU_SHADERSTAGE_FRAGMENT, "sky_fs_main", 1, 1);
    if (!sky_vs || !sky_fs) {
        if (sky_vs) {
            SDL_ReleaseGPUShader(dev->gpu, sky_vs);
        }
        if (sky_fs) {
            SDL_ReleaseGPUShader(dev->gpu, sky_fs);
        }
        return false;
    }

    static const SDL_GPUVertexBufferDescription quad_vb = {
        .slot = 0,
        .pitch = 4 * sizeof(float),
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    static const SDL_GPUVertexAttribute quad_attrs[2] = {
        { .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = 0 },
        { .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = 2 * sizeof(float) },
    };
    SDL_GPUColorTargetDescription color_desc = { .format = dev->color_format };
    SDL_GPUGraphicsPipelineCreateInfo sky_pipe = {
        .vertex_shader = sky_vs,
        .fragment_shader = sky_fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &quad_vb,
            .num_vertex_buffers = 1,
            .vertex_attributes = quad_attrs,
            .num_vertex_attributes = 2,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .rasterizer_state = {
            .fill_mode = SDL_GPU_FILLMODE_FILL,
            .cull_mode = SDL_GPU_CULLMODE_NONE,
            .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
        },
        .multisample_state = { .sample_count = SDL_GPU_SAMPLECOUNT_1 },
        .depth_stencil_state = {
            .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
            .enable_depth_test = false,
            .enable_depth_write = false,
        },
        .target_info = {
            .color_target_descriptions = &color_desc,
            .num_color_targets = 1,
            .depth_stencil_format = dev->depth_format,
            .has_depth_stencil_target = true,
        },
    };
    scene->sky_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &sky_pipe);
    SDL_ReleaseGPUShader(dev->gpu, sky_vs);
    SDL_ReleaseGPUShader(dev->gpu, sky_fs);
    if (!scene->sky_pipeline) {
        gpu_sdl_device_set_error(dev, "create sky pipeline");
        return false;
    }

    SDL_GPUShader *scene_vs
        = gpu_sdl_create_embedded_shader(dev, SDL_GPU_SHADERSTAGE_VERTEX, "scene_vs_main", 0, 1);
    SDL_GPUShader *scene_fs
        = gpu_sdl_create_embedded_shader(dev, SDL_GPU_SHADERSTAGE_FRAGMENT, "scene_fs_main", 1, 1);
    if (!scene_vs || !scene_fs) {
        if (scene_vs) {
            SDL_ReleaseGPUShader(dev->gpu, scene_vs);
        }
        if (scene_fs) {
            SDL_ReleaseGPUShader(dev->gpu, scene_fs);
        }
        return false;
    }

    static const SDL_GPUVertexBufferDescription mesh_vbs[2] = {
        {
            .slot = 0,
            .pitch = sizeof(GpuSdlVertex),
            .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
        },
        {
            .slot = 1,
            .pitch = sizeof(GpuSdlInstance),
            .input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE,
        },
    };
    static const SDL_GPUVertexAttribute mesh_attrs[13] = {
        { .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = offsetof(GpuSdlVertex, position) },
        { .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = offsetof(GpuSdlVertex, normal) },
        { .location = 2,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = offsetof(GpuSdlVertex, texcoord) },
        { .location = 3,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
            .offset = offsetof(GpuSdlVertex, color) },
        { .location = 4,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset = offsetof(GpuSdlInstance, model_col0) },
        { .location = 5,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset = offsetof(GpuSdlInstance, model_col1) },
        { .location = 6,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset = offsetof(GpuSdlInstance, model_col2) },
        { .location = 7,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset = offsetof(GpuSdlInstance, model_col3) },
        { .location = 8,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = offsetof(GpuSdlInstance, normal_col0) },
        { .location = 9,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = offsetof(GpuSdlInstance, normal_col1) },
        { .location = 10,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = offsetof(GpuSdlInstance, normal_col2) },
        { .location = 11,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
            .offset = offsetof(GpuSdlInstance, color) },
        { .location = 12,
            .buffer_slot = 1,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,
            .offset = offsetof(GpuSdlInstance, emissive) },
    };

    SDL_GPUGraphicsPipelineCreateInfo mesh_pipe = {
        .vertex_shader = scene_vs,
        .fragment_shader = scene_fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = mesh_vbs,
            .num_vertex_buffers = 2,
            .vertex_attributes = mesh_attrs,
            .num_vertex_attributes = 13,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {
            .fill_mode = SDL_GPU_FILLMODE_FILL,
            .cull_mode = SDL_GPU_CULLMODE_BACK,
            .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
        },
        .multisample_state = { .sample_count = SDL_GPU_SAMPLECOUNT_1 },
        .depth_stencil_state = {
            .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
            .enable_depth_test = true,
            .enable_depth_write = true,
        },
        .target_info = {
            .color_target_descriptions = &color_desc,
            .num_color_targets = 1,
            .depth_stencil_format = dev->depth_format,
            .has_depth_stencil_target = true,
        },
    };
    scene->mesh_cull_back_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &mesh_pipe);
    mesh_pipe.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    scene->mesh_cull_none_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &mesh_pipe);

    SDL_ReleaseGPUShader(dev->gpu, scene_vs);
    SDL_ReleaseGPUShader(dev->gpu, scene_fs);
    if (!scene->mesh_cull_back_pipeline || !scene->mesh_cull_none_pipeline) {
        gpu_sdl_device_set_error(dev, "create 3D mesh pipelines");
        return false;
    }
    return true;
}

static bool upload_shared_assets(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;

    scene->white_tex = gpu_sdl_texture_create_white(dev);
    BoatImage cloud_mask = waterfront_sky_cloud_mask();
    scene->sky_mask_tex = gpu_sdl_texture_upload_image(dev, &cloud_mask, true);
    if (!scene->white_tex || !scene->sky_mask_tex) {
        return false;
    }

    GpuSdlPackedMesh packed = { 0 };
    if (!gpu_sdl_pack_unit_cube(&packed)) {
        return false;
    }
    scene->unit_cube = gpu_sdl_mesh_upload_packed(dev, &packed);
    gpu_sdl_packed_mesh_free(&packed);
    if (!scene->unit_cube) {
        return false;
    }

    if (!gpu_sdl_pack_unit_plane(&packed)) {
        return false;
    }
    scene->unit_plane = gpu_sdl_mesh_upload_packed(dev, &packed);
    gpu_sdl_packed_mesh_free(&packed);
    if (!scene->unit_plane) {
        return false;
    }

    for (unsigned int s = 0; s < BOAT_SKIN_COUNT; ++s) {
        scene->player_hull[s] = gpu_sdl_mesh_upload_mesh3d(
            dev, boat_skin_mesh(s, BOAT_SKIN_HULL), NULL, 0, GPU_SDL_NORMAL_FLAT);
        scene->player_cabin[s] = gpu_sdl_mesh_upload_mesh3d(
            dev, boat_skin_mesh(s, BOAT_SKIN_COCKPIT), NULL, 0, GPU_SDL_NORMAL_FLAT);
        scene->player_engine[s] = gpu_sdl_mesh_upload_mesh3d(
            dev, boat_skin_mesh(s, BOAT_SKIN_ENGINE), NULL, 0, GPU_SDL_NORMAL_FLAT);
        if (!scene->player_hull[s] || !scene->player_cabin[s] || !scene->player_engine[s]) {
            return false;
        }
    }

    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part) {
        scene->gull[part] = gpu_sdl_mesh_upload_mesh3d(
            dev, waterfront_gull_mesh(part), NULL, 0, GPU_SDL_NORMAL_FLAT);
        if (!scene->gull[part]) {
            return false;
        }
    }

    scene->harbor_quay = gpu_sdl_mesh_upload_mesh3d(
        dev, waterfront_harbor_quay_mesh(), NULL, 0, GPU_SDL_NORMAL_FLAT);
    scene->harbor_pontoon = gpu_sdl_mesh_upload_mesh3d(
        dev, waterfront_harbor_pontoon_mesh(), NULL, 0, GPU_SDL_NORMAL_FLAT);
    scene->harbor_ferry = gpu_sdl_mesh_upload_mesh3d(
        dev, waterfront_harbor_ferry_mesh(), NULL, 0, GPU_SDL_NORMAL_FLAT);
    if (!scene->harbor_quay || !scene->harbor_pontoon || !scene->harbor_ferry) {
        return false;
    }

    for (unsigned int r = 0; r < BOAT_SCENE_BERTH_RECIPES; ++r) {
        const Mesh3D *m = waterfront_harbor_recipe_mesh(r);
        if (m && m->triangle_count > 0) {
            scene->harbor_recipe[r]
                = gpu_sdl_mesh_upload_mesh3d(dev, m, NULL, 0, GPU_SDL_NORMAL_FLAT);
            if (!scene->harbor_recipe[r]) {
                return false;
            }
        }
    }

    for (int i = 0; i < WATERFRONT_TRAFFIC_MESH_SLOTS; ++i) {
        const Mesh3D *m = waterfront_traffic_mesh_slot(i);
        if (m && m->triangle_count > 0) {
            scene->traffic[i] = gpu_sdl_mesh_upload_mesh3d(dev, m, NULL, 0, GPU_SDL_NORMAL_FLAT);
            if (!scene->traffic[i]) {
                return false;
            }
        }
    }

    const Mesh3D *span = waterfront_upstream_span_mesh();
    if (span && span->triangle_count > 0) {
        scene->lift_span = gpu_sdl_mesh_upload_mesh3d(dev, span, NULL, 0, GPU_SDL_NORMAL_FLAT);
        if (!scene->lift_span) {
            return false;
        }
    }

    scene->player_flag = calloc(1, sizeof(*scene->player_flag));
    scene->ghost_flag = calloc(1, sizeof(*scene->ghost_flag));
    scene->water_mesh = calloc(1, sizeof(*scene->water_mesh));
    if (!scene->player_flag || !scene->ghost_flag || !scene->water_mesh) {
        return false;
    }
    for (int i = 0; i < WATERFRONT_RIVALS; ++i) {
        scene->rival_flags[i] = calloc(1, sizeof(*scene->rival_flags[i]));
        if (!scene->rival_flags[i]) {
            return false;
        }
    }
    return true;
}

static void clear_bound_scenery(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;
    if (scene->tiles) {
        for (size_t i = 0; i < scene->tile_count; ++i) {
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].land);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].roof);
        }
        free(scene->tiles);
        scene->tiles = NULL;
        scene->tile_count = 0;
    }
    gpu_sdl_mesh_destroy(dev, scene->corner_opaque);
    scene->corner_opaque = NULL;
    gpu_sdl_mesh_destroy(dev, scene->corner_emissive);
    scene->corner_emissive = NULL;
    gpu_sdl_mesh_destroy(dev, scene->crane);
    scene->crane = NULL;
    scene->has_scenery = false;
    scene->river_scenery = false;
}

GpuSdlScene *gpu_sdl_scene_create(GpuSdlDevice *device)
{
    if (!device || !device->gpu) {
        return NULL;
    }
    GpuSdlScene *scene = calloc(1, sizeof(*scene));
    if (!scene) {
        return NULL;
    }
    scene->device = device;
    scene->harbor_models.mirror_lettering = true;

    if (!create_scene_pipelines(scene) || !upload_shared_assets(scene)) {
        gpu_sdl_scene_destroy(scene);
        return NULL;
    }
    return scene;
}

void gpu_sdl_scene_destroy(GpuSdlScene *scene)
{
    if (!scene) {
        return;
    }
    GpuSdlDevice *dev = scene->device;
    clear_bound_scenery(scene);
    gpu_sdl_batch_destroy(&scene->batch);
    waterfront_harbor_models_destroy(&scene->harbor_models);

    if (dev && dev->gpu) {
        if (scene->instance_buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, scene->instance_buffer);
        }
        if (scene->instance_transfer) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, scene->instance_transfer);
        }
        if (scene->sky_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->sky_pipeline);
        }
        if (scene->mesh_cull_back_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->mesh_cull_back_pipeline);
        }
        if (scene->mesh_cull_none_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->mesh_cull_none_pipeline);
        }
    }

    gpu_sdl_texture_destroy(dev, scene->roof_tex);
    gpu_sdl_texture_destroy(dev, scene->sky_mask_tex);
    gpu_sdl_texture_destroy(dev, scene->white_tex);

    gpu_sdl_mesh_destroy(dev, scene->unit_cube);
    gpu_sdl_mesh_destroy(dev, scene->unit_plane);
    for (unsigned int s = 0; s < BOAT_SKIN_COUNT; ++s) {
        gpu_sdl_mesh_destroy(dev, scene->player_hull[s]);
        gpu_sdl_mesh_destroy(dev, scene->player_cabin[s]);
        gpu_sdl_mesh_destroy(dev, scene->player_engine[s]);
    }
    for (int p = 0; p < WATERFRONT_GULL_PARTS; ++p) {
        gpu_sdl_mesh_destroy(dev, scene->gull[p]);
    }
    gpu_sdl_mesh_destroy(dev, scene->harbor_quay);
    gpu_sdl_mesh_destroy(dev, scene->harbor_pontoon);
    gpu_sdl_mesh_destroy(dev, scene->harbor_ferry);
    for (unsigned int r = 0; r < BOAT_SCENE_BERTH_RECIPES; ++r) {
        gpu_sdl_mesh_destroy(dev, scene->harbor_recipe[r]);
    }
    for (unsigned int b = 0; b < BOAT_SCENE_BERTHS; ++b) {
        gpu_sdl_mesh_destroy(dev, scene->harbor_custom[b]);
    }
    for (int i = 0; i < WATERFRONT_TRAFFIC_MESH_SLOTS; ++i) {
        gpu_sdl_mesh_destroy(dev, scene->traffic[i]);
    }
    gpu_sdl_mesh_destroy(dev, scene->lift_span);
    gpu_sdl_mesh_destroy(dev, scene->player_flag);
    for (int i = 0; i < WATERFRONT_RIVALS; ++i) {
        gpu_sdl_mesh_destroy(dev, scene->rival_flags[i]);
    }
    gpu_sdl_mesh_destroy(dev, scene->ghost_flag);
    gpu_sdl_mesh_destroy(dev, scene->water_mesh);
    free(scene);
}

bool gpu_sdl_scene_set_roof_texture(GpuSdlScene *scene, const BoatImage *image)
{
    if (!scene) {
        return false;
    }
    gpu_sdl_texture_destroy(scene->device, scene->roof_tex);
    scene->roof_tex = NULL;
    if (!image) {
        return true;
    }
    scene->roof_tex = gpu_sdl_texture_upload_image(scene->device, image, true);
    return scene->roof_tex != NULL;
}

static BoatVec3 crane_point(float x, float y, float z)
{
    const float angle = 0.056f;
    return (BoatVec3) { x * cosf(angle) - z * sinf(angle), y, x * sinf(angle) + z * cosf(angle) };
}

static void append_box_triangles(BoatVec3 *verts, size_t *vcount, Triangle3D *tris, size_t *tcount,
    const BoatVec3 corners[8], BoatColor color)
{
    static const unsigned int faces[12][3] = {
        { 0, 2, 1 },
        { 0, 3, 2 },
        { 5, 7, 4 },
        { 5, 6, 7 },
        { 4, 3, 0 },
        { 4, 7, 3 },
        { 1, 6, 5 },
        { 1, 2, 6 },
        { 3, 6, 2 },
        { 3, 7, 6 },
        { 4, 1, 5 },
        { 4, 0, 1 },
    };
    unsigned int base = (unsigned int)(*vcount);
    for (int i = 0; i < 8; ++i) {
        verts[(*vcount)++] = corners[i];
    }
    for (int f = 0; f < 12; ++f) {
        tris[(*tcount)++] = (Triangle3D) {
            { base + faces[f][0], base + faces[f][1], base + faces[f][2] },
            color,
        };
    }
}

static void append_beam_box(BoatVec3 *verts, size_t *vcount, Triangle3D *tris, size_t *tcount,
    BoatVec3 a, BoatVec3 b, float width, float depth)
{
    BoatVec3 dir = boat_vec3_norm(boat_vec3_sub(b, a));
    BoatVec3 ref
        = fabsf(dir.y) > 0.9f ? (BoatVec3) { 1.0f, 0.0f, 0.0f } : (BoatVec3) { 0.0f, 1.0f, 0.0f };
    BoatVec3 right = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(ref, dir)), width * 0.5f);
    BoatVec3 up = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(dir, right)), depth * 0.5f);
    BoatVec3 corners[8];
    for (int i = 0; i < 8; ++i) {
        BoatVec3 center = i < 4 ? a : b;
        int c = i % 4;
        corners[i] = boat_vec3_add(center,
            boat_vec3_add(boat_vec3_scale(right, (c == 0 || c == 3) ? -1.0f : 1.0f),
                boat_vec3_scale(up, c < 2 ? -1.0f : 1.0f)));
    }
    append_box_triangles(verts, vcount, tris, tcount, corners, (BoatColor) { 107, 67, 62, 255 });
}

static GpuSdlMesh *build_crane_mesh(GpuSdlDevice *device, const WaterfrontScenery *scenery)
{
    BoatVec3 verts[12 * 8];
    Triangle3D tris[12 * 12];
    size_t vcount = 0;
    size_t tcount = 0;

    for (int side = -1; side <= 1; side += 2) {
        float x = (float)side;
        float sill = 1.5f;
        for (int face = -1; face <= 1; face += 2) {
            float z = (float)face;
            BoatVec3 foot = crane_point(x * 49.0f, 0.0f, z * 5.0f);
            foot.y = waterfront_scenery_ground(scenery, foot.x, foot.z);
            sill += foot.y * 0.5f;
            append_beam_box(
                verts, &vcount, tris, &tcount, foot, crane_point(x * 45.0f, 73.0f, z * 3.0f), 3, 3);
        }
        append_beam_box(verts, &vcount, tris, &tcount, crane_point(x * 49.0f, sill, -5.0f),
            crane_point(x * 49.0f, sill, 5.0f), 4, 4);
        append_beam_box(verts, &vcount, tris, &tcount, crane_point(x * 47.0f, 35.0f, -4.0f),
            crane_point(x * 47.0f, 35.0f, 4.0f), 2, 2);
    }
    append_beam_box(verts, &vcount, tris, &tcount, crane_point(-55.0f, 76.0f, 0.0f),
        crane_point(55.0f, 76.0f, 0.0f), 8, 6);
    append_beam_box(verts, &vcount, tris, &tcount, crane_point(-15.0f, 81.0f, 0.0f),
        crane_point(3.0f, 81.0f, 0.0f), 8, 4);
    append_beam_box(verts, &vcount, tris, &tcount, crane_point(5.0f, 75.0f, 0.0f),
        crane_point(5.0f, 48.0f, 0.0f), 0.4f, 0.4f);
    append_beam_box(verts, &vcount, tris, &tcount, crane_point(2.0f, 48.0f, 0.0f),
        crane_point(8.0f, 48.0f, 0.0f), 1.5f, 1.5f);

    Mesh3D mesh = { verts, tris, tcount };
    return gpu_sdl_mesh_upload_mesh3d(device, &mesh, NULL, 0, GPU_SDL_NORMAL_FLAT);
}

static bool build_corner_meshes(GpuSdlScene *scene, const WaterfrontScenery *scenery)
{
    size_t opaque_boxes = 0;
    size_t emissive_boxes = 0;
    for (size_t i = 0; i < scenery->count; ++i) {
        if (scenery->boxes[i].emissive) {
            ++emissive_boxes;
        } else {
            ++opaque_boxes;
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        bool want_emissive = pass == 1;
        size_t boxes = want_emissive ? emissive_boxes : opaque_boxes;
        if (boxes == 0) {
            continue;
        }
        BoatVec3 *verts = malloc(boxes * 8 * sizeof(*verts));
        Triangle3D *tris = malloc(boxes * 12 * sizeof(*tris));
        if (!verts || !tris) {
            free(verts);
            free(tris);
            return false;
        }
        size_t vc = 0;
        size_t tc = 0;
        for (size_t i = 0; i < scenery->count; ++i) {
            if (scenery->boxes[i].emissive != want_emissive) {
                continue;
            }
            append_box_triangles(
                verts, &vc, tris, &tc, scenery->boxes[i].vertices, scenery->boxes[i].color);
        }
        Mesh3D src = { verts, tris, tc };
        GpuSdlMesh *uploaded
            = gpu_sdl_mesh_upload_mesh3d(scene->device, &src, NULL, 0, GPU_SDL_NORMAL_FLAT);
        free(verts);
        free(tris);
        if (!uploaded) {
            return false;
        }
        if (want_emissive) {
            scene->corner_emissive = uploaded;
        } else {
            scene->corner_opaque = uploaded;
        }
    }
    return true;
}

bool gpu_sdl_scene_bind_scenery(GpuSdlScene *scene, const WaterfrontScenery *scenery)
{
    if (!scene) {
        return false;
    }
    clear_bound_scenery(scene);
    if (!scenery || !scenery->ready || !scenery->full || !scenery->full->mesh) {
        return true;
    }

    const Mesh3D *city = scenery->full->mesh;
    const BoatMapTiles *tiles = &scenery->tiles;
    size_t count = boat_map_tiles_count(tiles);
    if (count > 0) {
        scene->tiles = calloc(count, sizeof(*scene->tiles));
        if (!scene->tiles) {
            return false;
        }
        scene->tile_count = count;
    }

    const BoatVec3 grow = { 0.1f, 0.1f, 0.1f };
    for (size_t t = 0; t < count; ++t) {
        const BoatMapTile *tile = &tiles->tiles[t];
        scene->tiles[t].bounds = (BoatBoundingBox) {
            boat_vec3_sub(tile->land_min, grow),
            boat_vec3_add(tile->land_max, grow),
        };
        if (tile->land_count == 0) {
            continue;
        }
        unsigned int *land_ids = malloc(tile->land_count * sizeof(*land_ids));
        unsigned int *roof_ids = malloc(tile->land_count * sizeof(*roof_ids));
        if (!land_ids || !roof_ids) {
            free(land_ids);
            free(roof_ids);
            clear_bound_scenery(scene);
            return false;
        }
        size_t land_n = 0;
        size_t roof_n = 0;
        const unsigned int *src_ids = &tiles->land[tile->land_first];
        for (size_t i = 0; i < tile->land_count; ++i) {
            unsigned int tid = src_ids[i];
            if (waterfront_building_roof(city->triangles[tid].color)) {
                roof_ids[roof_n++] = tid;
            } else {
                land_ids[land_n++] = tid;
            }
        }
        if (land_n > 0) {
            scene->tiles[t].land = gpu_sdl_mesh_upload_mesh3d(
                scene->device, city, land_ids, land_n, GPU_SDL_NORMAL_FLAT);
        }
        if (roof_n > 0) {
            scene->tiles[t].roof = gpu_sdl_mesh_upload_mesh3d(
                scene->device, city, roof_ids, roof_n, GPU_SDL_NORMAL_FLAT);
        }
        free(land_ids);
        free(roof_ids);
        if ((land_n > 0 && !scene->tiles[t].land) || (roof_n > 0 && !scene->tiles[t].roof)) {
            clear_bound_scenery(scene);
            return false;
        }
    }

    if (!build_corner_meshes(scene, scenery)) {
        clear_bound_scenery(scene);
        return false;
    }
    if (scenery->river) {
        scene->crane = build_crane_mesh(scene->device, scenery);
        if (!scene->crane) {
            clear_bound_scenery(scene);
            return false;
        }
    }
    scene->has_scenery = true;
    scene->river_scenery = scenery->river;
    return true;
}

static const GpuSdlMesh *resolve_mesh(const GpuSdlScene *scene, uint32_t mesh_id)
{
    switch (mesh_id) {
    case MESH_UNIT_CUBE:
        return scene->unit_cube;
    case MESH_UNIT_PLANE:
        return scene->unit_plane;
    case MESH_HARBOR_QUAY:
        return scene->harbor_quay;
    case MESH_HARBOR_PONTOON:
        return scene->harbor_pontoon;
    case MESH_HARBOR_FERRY:
        return scene->harbor_ferry;
    case MESH_LIFT_SPAN:
        return scene->lift_span;
    case MESH_PLAYER_FLAG:
        return scene->player_flag;
    case MESH_GHOST_FLAG:
        return scene->ghost_flag;
    case MESH_WATER:
        return scene->water_mesh;
    case MESH_CORNER_OPAQUE:
        return scene->corner_opaque;
    case MESH_CORNER_EMISSIVE:
        return scene->corner_emissive;
    case MESH_CRANE:
        return scene->crane;
    default:
        break;
    }
    if (mesh_id >= MESH_PLAYER_HULL_BASE && mesh_id < MESH_PLAYER_CABIN_BASE) {
        return scene->player_hull[mesh_id - MESH_PLAYER_HULL_BASE];
    }
    if (mesh_id >= MESH_PLAYER_CABIN_BASE && mesh_id < MESH_PLAYER_ENGINE_BASE) {
        return scene->player_cabin[mesh_id - MESH_PLAYER_CABIN_BASE];
    }
    if (mesh_id >= MESH_PLAYER_ENGINE_BASE && mesh_id < MESH_GULL_BASE) {
        return scene->player_engine[mesh_id - MESH_PLAYER_ENGINE_BASE];
    }
    if (mesh_id >= MESH_GULL_BASE && mesh_id < MESH_HARBOR_RECIPE_BASE) {
        return scene->gull[mesh_id - MESH_GULL_BASE];
    }
    if (mesh_id >= MESH_HARBOR_RECIPE_BASE && mesh_id < MESH_HARBOR_CUSTOM_BASE) {
        return scene->harbor_recipe[mesh_id - MESH_HARBOR_RECIPE_BASE];
    }
    if (mesh_id >= MESH_HARBOR_CUSTOM_BASE && mesh_id < MESH_TRAFFIC_BASE) {
        return scene->harbor_custom[mesh_id - MESH_HARBOR_CUSTOM_BASE];
    }
    if (mesh_id >= MESH_TRAFFIC_BASE && mesh_id < MESH_RIVAL_FLAG_BASE) {
        return scene->traffic[mesh_id - MESH_TRAFFIC_BASE];
    }
    if (mesh_id >= MESH_RIVAL_FLAG_BASE && mesh_id < MESH_DYNAMIC_TILE_BASE) {
        return scene->rival_flags[mesh_id - MESH_RIVAL_FLAG_BASE];
    }
    if (mesh_id >= MESH_DYNAMIC_TILE_BASE) {
        uint32_t rel = mesh_id - MESH_DYNAMIC_TILE_BASE;
        size_t tile_idx = (size_t)(rel / 2);
        if (tile_idx < scene->tile_count) {
            return (rel & 1u) ? scene->tiles[tile_idx].roof : scene->tiles[tile_idx].land;
        }
    }
    return NULL;
}

static const GpuSdlTexture *resolve_texture(const GpuSdlScene *scene, uint32_t texture_id)
{
    if (texture_id == TEX_ROOF && scene->roof_tex) {
        return scene->roof_tex;
    }
    return scene->white_tex;
}

static bool sync_harbor_custom_models(GpuSdlScene *scene, SDL_GPUCopyPass *copy_pass,
    const WaterfrontHarborFrame *harbor, SDL_GPUTransferBuffer **transfers, int *transfer_count,
    int transfer_cap)
{
    WaterfrontHarborModels candidate;
    if (!waterfront_harbor_models_prepare(&candidate, &scene->harbor_models, harbor)) {
        return false;
    }
    for (unsigned i = 0; i < BOAT_SCENE_BERTHS; ++i) {
        if (candidate.boats[i] == scene->harbor_models.boats[i]) {
            continue;
        }
        gpu_sdl_mesh_destroy(scene->device, scene->harbor_custom[i]);
        scene->harbor_custom[i] = NULL;
        if (candidate.boats[i]) {
            GpuSdlPackedMesh packed = { 0 };
            if (!gpu_sdl_pack_mesh3d(
                    &candidate.boats[i]->mesh, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed)) {
                waterfront_harbor_models_discard(&candidate, &scene->harbor_models);
                return false;
            }
            scene->harbor_custom[i] = calloc(1, sizeof(*scene->harbor_custom[i]));
            SDL_GPUTransferBuffer *tb = NULL;
            bool ok = scene->harbor_custom[i] && *transfer_count < transfer_cap
                && gpu_sdl_mesh_upload_in_copy_pass(
                    scene->device, copy_pass, scene->harbor_custom[i], &packed, &tb);
            gpu_sdl_packed_mesh_free(&packed);
            if (!ok) {
                gpu_sdl_mesh_destroy(scene->device, scene->harbor_custom[i]);
                scene->harbor_custom[i] = NULL;
                waterfront_harbor_models_discard(&candidate, &scene->harbor_models);
                return false;
            }
            if (tb) {
                transfers[(*transfer_count)++] = tb;
            }
        }
    }
    waterfront_harbor_models_commit(&scene->harbor_models, &candidate);
    return true;
}

static bool upload_flag_in_copy_pass(GpuSdlScene *scene, SDL_GPUCopyPass *copy_pass,
    GpuSdlMesh *target, const BoatFlagSurface *surface, unsigned int skin,
    SDL_GPUTransferBuffer **transfers, int *transfer_count, int transfer_cap)
{
    BoatFlagMesh storage;
    Mesh3D source = boat_flag_skin_mesh(surface, skin, &storage);
    GpuSdlPackedMesh packed = { 0 };
    if (!gpu_sdl_pack_mesh3d(&source, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed)) {
        return false;
    }
    SDL_GPUTransferBuffer *tb = NULL;
    bool ok = *transfer_count < transfer_cap
        && gpu_sdl_mesh_upload_in_copy_pass(scene->device, copy_pass, target, &packed, &tb);
    gpu_sdl_packed_mesh_free(&packed);
    if (ok && tb) {
        transfers[(*transfer_count)++] = tb;
    }
    return ok;
}

static bool batch_add_boat(GpuSdlInstanceBatch *batch, Transform3D hull, Transform3D cabin,
    Transform3D engine, unsigned int skin, uint32_t flag_mesh_id, bool has_flag,
    const WaterfrontPlayerParticle *particles, int particle_count, BoatColor tint, bool emissive)
{
    unsigned int idx = boat_skin_index(skin);
    if (!gpu_sdl_batch_add(
            batch, MESH_PLAYER_HULL_BASE + idx, TEX_WHITE, true, hull, tint, emissive)
        || !gpu_sdl_batch_add(
            batch, MESH_PLAYER_CABIN_BASE + idx, TEX_WHITE, true, cabin, tint, emissive)) {
        return false;
    }
    if (boat_skin_outboards(idx)) {
        for (int side = -1; side <= 1; side += 2) {
            Transform3D pose = boat_skin_outboard_pose(hull, engine, side);
            if (!gpu_sdl_batch_add(
                    batch, MESH_PLAYER_ENGINE_BASE + idx, TEX_WHITE, true, pose, tint, emissive)) {
                return false;
            }
        }
    }
    if (has_flag) {
        if (!gpu_sdl_batch_add_matrix(
                batch, flag_mesh_id, TEX_WHITE, true, boat_mat4_identity(), tint, emissive)) {
            return false;
        }
    }
    for (int i = 0; i < particle_count; ++i) {
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, particles[i].transform,
                particles[i].color, false)) {
            return false;
        }
    }
    return true;
}

static bool build_frame_batch(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, BoatMat4 vp, GpuSdlSceneStats *stats)
{
    GpuSdlInstanceBatch *batch = &scene->batch;
    gpu_sdl_batch_reset(batch);
    BoatMat4 identity = boat_mat4_identity();

    // 1. Static map scenery (back-face culled, frustum-culled per tile).
    if (!frame->boating_basin && scene->has_scenery) {
        for (size_t t = 0; t < scene->tile_count; ++t) {
            if (!scene->tiles[t].land && !scene->tiles[t].roof) {
                continue;
            }
            if (!gpu_sdl_box_in_view(vp, scene->tiles[t].bounds)) {
                stats->tiles_culled++;
                continue;
            }
            stats->tiles_drawn++;
            uint32_t base_id = MESH_DYNAMIC_TILE_BASE + (uint32_t)(t * 2);
            if (scene->tiles[t].land
                && !gpu_sdl_batch_add_matrix(
                    batch, base_id, TEX_WHITE, false, identity, WHITE_COLOR, false)) {
                return false;
            }
            if (scene->tiles[t].roof
                && !gpu_sdl_batch_add_matrix(
                    batch, base_id + 1, TEX_ROOF, false, identity, WHITE_COLOR, false)) {
                return false;
            }
        }
        if (scene->corner_opaque
            && !gpu_sdl_batch_add_matrix(
                batch, MESH_CORNER_OPAQUE, TEX_WHITE, false, identity, WHITE_COLOR, false)) {
            return false;
        }
        if (scene->corner_emissive
            && !gpu_sdl_batch_add_matrix(
                batch, MESH_CORNER_EMISSIVE, TEX_WHITE, false, identity, WHITE_COLOR, true)) {
            return false;
        }
        if (scene->crane
            && !gpu_sdl_batch_add_matrix(
                batch, MESH_CRANE, TEX_WHITE, false, identity, WHITE_COLOR, false)) {
            return false;
        }
        if (scene->river_scenery && frame->bridge.scale.x > 0.0f) {
            if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, false, frame->bridge,
                    frame->bridge_color, false)) {
                return false;
            }
        }
    }

    // 2. Water mesh (if supplied).
    if (water_mesh && water_mesh->triangle_count > 0 && scene->water_mesh->index_count > 0) {
        BoatColor water_tint = {
            (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.water.x * 255.0f)),
            (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.water.y * 255.0f)),
            (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.water.z * 255.0f)),
            255,
        };
        if (!gpu_sdl_batch_add_matrix(
                batch, MESH_WATER, TEX_WHITE, true, identity, water_tint, false)) {
            return false;
        }
    }

    // 3. Instanced frame scenery cubes (basin walls/boxes, archipelago windows/lanterns).
    for (int i = 0; i < frame->scenery_count; ++i) {
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, !frame->boating_basin,
                frame->scenery[i].transform, frame->scenery[i].color, frame->scenery[i].emissive)) {
            return false;
        }
    }

    // 4. Harbor & traffic (when not in the bare basin).
    if (!frame->boating_basin) {
        if (!frame->map_only || frame->harbor.berth_count > 0) {
            const WaterfrontHarborFrame *h = &frame->harbor;
            if (h->modules_authored) {
                for (int i = 0; i < h->module_count; ++i) {
                    if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
                            h->modules[i].pose, (BoatColor) { 154, 123, 84, 255 }, false)) {
                        return false;
                    }
                }
            } else if (!frame->map_only) {
                if (!gpu_sdl_batch_add(
                        batch, MESH_HARBOR_QUAY, TEX_WHITE, true, h->quay, WHITE_COLOR, false)
                    || !gpu_sdl_batch_add(
                        batch, MESH_HARBOR_PONTOON, TEX_WHITE, true, h->pontoon, WHITE_COLOR, false)
                    || !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, h->gangway,
                        (BoatColor) { 154, 123, 84, 255 }, false)) {
                    return false;
                }
            }
            if (!h->omit_ferry && !frame->map_only) {
                if (!gpu_sdl_batch_add(
                        batch, MESH_HARBOR_FERRY, TEX_WHITE, true, h->ferry, WHITE_COLOR, false)) {
                    return false;
                }
            }
            for (int i = 0; i < h->berth_count && i < BOAT_SCENE_BERTHS; ++i) {
                if (!h->visible[i]) {
                    continue;
                }
                uint32_t mid = scene->harbor_custom[i]
                    ? (MESH_HARBOR_CUSTOM_BASE + (uint32_t)i)
                    : (MESH_HARBOR_RECIPE_BASE
                          + (uint32_t)(h->recipes[i] < BOAT_SCENE_BERTH_RECIPES ? h->recipes[i]
                                                                                : 0));
                if (!gpu_sdl_batch_add(
                        batch, mid, TEX_WHITE, true, h->boats[i], WHITE_COLOR, false)) {
                    return false;
                }
            }
            for (int i = 0; i < h->line_count && i < WATERFRONT_HARBOR_LINES; ++i) {
                if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, h->lines[i],
                        (BoatColor) { 169, 153, 113, 255 }, false)) {
                    return false;
                }
            }
        }

        const WaterfrontTrafficFrame *tr = &frame->traffic;
        for (int i = 0; i < tr->vessel_count && i < WATERFRONT_TRAFFIC_ALL; ++i) {
            if (tr->hidden[i]) {
                continue;
            }
            uint32_t slot = tr->mesh[i] < WATERFRONT_TRAFFIC_MESH_SLOTS ? tr->mesh[i] : 0;
            if (!gpu_sdl_batch_add(batch, MESH_TRAFFIC_BASE + slot, TEX_WHITE, true,
                    tr->vessels[i].pose, WHITE_COLOR, false)) {
                return false;
            }
        }
        static const BoatColor nav_colors[WATERFRONT_TRAFFIC_LIGHTS] = {
            { 222, 70, 52, 255 },
            { 72, 191, 139, 255 },
            { 235, 223, 188, 255 },
        };
        for (int i = 0; i < tr->vessel_count && i < WATERFRONT_TRAFFIC_ALL; ++i) {
            if (tr->hidden[i]) {
                continue;
            }
            float s = i >= 3 ? 0.32f : 0.18f;
            for (int l = 0; l < WATERFRONT_TRAFFIC_LIGHTS; ++l) {
                Transform3D t = { .position = tr->vessels[i].lights[l], .scale = { s, s, s } };
                if (!gpu_sdl_batch_add(
                        batch, MESH_UNIT_CUBE, TEX_WHITE, true, t, nav_colors[l], true)) {
                    return false;
                }
            }
        }
        if (tr->lift && scene->lift_span) {
            if (!gpu_sdl_batch_add(
                    batch, MESH_LIFT_SPAN, TEX_WHITE, true, tr->lift_pose, WHITE_COLOR, false)) {
                return false;
            }
        }
        for (int i = 0; i < tr->wake_count && i < WATERFRONT_TRAFFIC_WAKE_CAPACITY; ++i) {
            if (!gpu_sdl_batch_add(batch, MESH_UNIT_PLANE, TEX_WHITE, true, tr->wakes[i].pose,
                    tr->wakes[i].color, true)) {
                return false;
            }
        }
    }

    // 5. Gulls grouped by part for instanced drawing.
    BoatColor gull_color = {
        (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.unlit.x * 255.0f)),
        (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.unlit.y * 255.0f)),
        (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.unlit.z * 255.0f)),
        255,
    };
    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part) {
        for (int i = 0; i < frame->gull_count && i < WATERFRONT_HARBOR_GULLS; ++i) {
            if (!gpu_sdl_batch_add(batch, MESH_GULL_BASE + (uint32_t)part, TEX_WHITE, true,
                    frame->gulls[i][part], gull_color, true)) {
                return false;
            }
        }
    }

    // 6. Street lamps and cars (instanced unit cubes).
    for (int i = 0; i < frame->lamp_count && i < WATERFRONT_MAX_LAMPS; ++i) {
        const WaterfrontLampState *lamp = &frame->lamps[i];
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, lamp->pole,
                (BoatColor) { 58, 66, 79, 255 }, false)
            || !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
                (Transform3D) { .position = lamp->lens, .scale = { 0.85f, 0.38f, 0.85f } },
                LAMP_LENS_COLOR, true)) {
            return false;
        }
    }
    if (!frame->player_active && !frame->boating_basin && !frame->map_only) {
        for (int i = 0; i < WATERFRONT_CAR_COUNT; ++i) {
            const WaterfrontCarState *car = &frame->cars[i];
            if (car->body.scale.x <= 0.0f) {
                continue;
            }
            if (!gpu_sdl_batch_add(
                    batch, MESH_UNIT_CUBE, TEX_WHITE, true, car->body, car->color, false)
                || !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, car->cabin,
                    (BoatColor) { 49, 65, 81, 255 }, false)) {
                return false;
            }
            for (int end = 0; end < 2; ++end) {
                for (int side = 0; side < 2; ++side) {
                    Transform3D lt = {
                        .position = car->lenses[end][side],
                        .scale = { 0.48f, 0.34f, 0.48f },
                    };
                    if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, lt,
                            end ? HEADLIGHT_LENS_COLOR : TAILLIGHT_LENS_COLOR, true)) {
                        return false;
                    }
                }
            }
        }
    }

    // 7. Player, rival, and ghost boats (CULLMODE_NONE).
    if (frame->player_active) {
        const WaterfrontPlayerState *p = &frame->player;
        if (!frame->hide_player) {
            if (!batch_add_boat(batch, p->hull, p->cabin, p->engine, p->skin, MESH_PLAYER_FLAG,
                    scene->player_flag->index_count > 0, p->particles, p->particle_count,
                    WHITE_COLOR, false)) {
                return false;
            }
        } else {
            for (int i = 0; i < p->particle_count; ++i) {
                if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
                        p->particles[i].transform, p->particles[i].color, false)) {
                    return false;
                }
            }
        }
        for (int i = 0; i < frame->rival_count && i < WATERFRONT_RIVALS; ++i) {
            const WaterfrontRivalState *r = &frame->rivals[i];
            if (!batch_add_boat(batch, r->hull, r->cabin, r->engine, r->skin,
                    MESH_RIVAL_FLAG_BASE + (uint32_t)i, scene->rival_flags[i]->index_count > 0,
                    r->particles, r->particle_count, WHITE_COLOR, false)) {
                return false;
            }
        }
    }
    if (frame->ghost_opacity > 0.0f) {
        if (!batch_add_boat(batch, frame->ghost_hull, frame->ghost_cabin, frame->ghost_engine,
                frame->ghost_skin, MESH_GHOST_FLAG, scene->ghost_flag->index_count > 0, NULL, 0,
                GHOST_TINT, true)) {
            return false;
        }
    }
    return true;
}

static bool ensure_instance_buffers(GpuSdlScene *scene, uint32_t bytes)
{
    GpuSdlDevice *dev = scene->device;
    if (bytes > scene->instance_buffer_bytes) {
        uint32_t cap = scene->instance_buffer_bytes ? scene->instance_buffer_bytes : 16384u;
        while (cap < bytes) {
            if (cap > UINT32_MAX / 2) {
                cap = bytes;
                break;
            }
            cap *= 2;
        }
        SDL_GPUBufferCreateInfo binfo = {
            .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
            .size = cap,
        };
        SDL_GPUBuffer *buf = SDL_CreateGPUBuffer(dev->gpu, &binfo);
        if (!buf) {
            gpu_sdl_device_set_error(dev, "create instance vertex buffer");
            return false;
        }
        if (scene->instance_buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, scene->instance_buffer);
        }
        scene->instance_buffer = buf;
        scene->instance_buffer_bytes = cap;
    }
    if (bytes > scene->instance_transfer_bytes) {
        uint32_t cap = scene->instance_transfer_bytes ? scene->instance_transfer_bytes : 16384u;
        while (cap < bytes) {
            if (cap > UINT32_MAX / 2) {
                cap = bytes;
                break;
            }
            cap *= 2;
        }
        SDL_GPUTransferBufferCreateInfo tinfo = {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
            .size = cap,
        };
        SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(dev->gpu, &tinfo);
        if (!tb) {
            gpu_sdl_device_set_error(dev, "create instance transfer buffer");
            return false;
        }
        if (scene->instance_transfer) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, scene->instance_transfer);
        }
        scene->instance_transfer = tb;
        scene->instance_transfer_bytes = cap;
    }
    return true;
}

static SkyFsUniforms build_sky_uniforms(const WaterfrontSceneFrame *frame, float aspect)
{
    const View3D *cam = &frame->camera;
    const WaterfrontLighting *l = &frame->lighting;

    BoatVec3 forward = boat_vec3_norm(boat_vec3_sub(cam->target, cam->position));
    BoatVec3 right = boat_vec3_norm(boat_vec3_cross(forward, cam->up));
    BoatVec3 up = boat_vec3_cross(right, forward);
    float tan_half = tanf(cam->vertical_fov * 0.5f);
    BoatVec2 cloud_off = waterfront_cloud_offset(frame->time);

    const float inv255 = 1.0f / 255.0f;
    return (SkyFsUniforms) {
        .forward_grad = { forward.x, forward.y, forward.z, l->sky_gradient },
        .right_scale_x = { right.x, right.y, right.z, tan_half * aspect },
        .up_scale_y = { up.x, up.y, up.z, tan_half },
        .sky_horizon_ox = { l->sky_horizon.x * inv255, l->sky_horizon.y * inv255,
            l->sky_horizon.z * inv255, cloud_off.x },
        .sky_zenith_oy = { l->sky_zenith.x * inv255, l->sky_zenith.y * inv255,
            l->sky_zenith.z * inv255, cloud_off.y },
        .sun_dir_halo
        = { l->sun_direction.x, l->sun_direction.y, l->sun_direction.z, l->halo_strength },
        .sun_halo_radius = { l->sun_halo.x * inv255, l->sun_halo.y * inv255, l->sun_halo.z * inv255,
            l->halo_radius },
        .sun_disc_strength = { l->sun_disc.x * inv255, l->sun_disc.y * inv255,
            l->sun_disc.z * inv255, l->disc_strength },
        .cloud_underside = { l->cloud_underside.x * inv255, l->cloud_underside.y * inv255,
            l->cloud_underside.z * inv255, 0.0f },
        .cloud_rim
        = { l->cloud_rim.x * inv255, l->cloud_rim.y * inv255, l->cloud_rim.z * inv255, 0.0f },
    };
}

bool gpu_sdl_scene_render(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, GpuSdlSceneStats *out_stats)
{
    GpuSdlSceneStats stats = { 0 };
    if (!scene || !scene->device || !scene->device->frame_cmd || !frame) {
        return false;
    }
    GpuSdlDevice *dev = scene->device;
    SDL_GPUCommandBuffer *cmd = dev->frame_cmd;
    float aspect = (float)dev->logical_width / (float)dev->logical_height;
    BoatMat4 vp = gpu_sdl_mat4_view_projection(frame->camera, aspect);

    // Copy pass: upload dynamic meshes (flags, water, custom harbor boats) and instance buffer.
    SDL_GPUTransferBuffer *transient[BOAT_SCENE_BERTHS + WATERFRONT_RIVALS + 4];
    int transient_count = 0;
    const int transient_cap = (int)(sizeof(transient) / sizeof(transient[0]));

    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        gpu_sdl_device_set_error(dev, "begin scene copy pass");
        return false;
    }

    bool copy_ok = true;
    if (!frame->boating_basin && (!frame->map_only || frame->harbor.berth_count > 0)) {
        copy_ok = sync_harbor_custom_models(
            scene, copy, &frame->harbor, transient, &transient_count, transient_cap);
    }
    if (copy_ok && frame->player_active && !frame->hide_player) {
        copy_ok = upload_flag_in_copy_pass(scene, copy, scene->player_flag, &frame->player.flag,
            frame->player.skin, transient, &transient_count, transient_cap);
    }
    for (int i = 0;
        copy_ok && frame->player_active && i < frame->rival_count && i < WATERFRONT_RIVALS; ++i) {
        copy_ok
            = upload_flag_in_copy_pass(scene, copy, scene->rival_flags[i], &frame->rivals[i].flag,
                frame->rivals[i].skin, transient, &transient_count, transient_cap);
    }
    if (copy_ok && frame->ghost_opacity > 0.0f) {
        copy_ok = upload_flag_in_copy_pass(scene, copy, scene->ghost_flag, &frame->ghost_flag,
            frame->ghost_skin, transient, &transient_count, transient_cap);
    }
    if (copy_ok && water_mesh && water_mesh->triangle_count > 0) {
        GpuSdlPackedMesh packed_water = { 0 };
        copy_ok = gpu_sdl_pack_mesh3d(water_mesh, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed_water);
        if (copy_ok) {
            SDL_GPUTransferBuffer *tb = NULL;
            copy_ok = transient_count < transient_cap
                && gpu_sdl_mesh_upload_in_copy_pass(
                    dev, copy, scene->water_mesh, &packed_water, &tb);
            gpu_sdl_packed_mesh_free(&packed_water);
            if (copy_ok && tb) {
                transient[transient_count++] = tb;
            }
        }
    } else if (scene->water_mesh) {
        scene->water_mesh->index_count = 0;
        scene->water_mesh->vertex_count = 0;
    }

    if (copy_ok) {
        copy_ok = build_frame_batch(scene, frame, water_mesh, vp, &stats);
    }

    if (copy_ok && scene->batch.instance_count > 0) {
        uint64_t inst_bytes64 = (uint64_t)scene->batch.instance_count * sizeof(GpuSdlInstance);
        if (inst_bytes64 > UINT32_MAX || !ensure_instance_buffers(scene, (uint32_t)inst_bytes64)) {
            copy_ok = false;
        } else {
            uint32_t inst_bytes = (uint32_t)inst_bytes64;
            void *mapped = SDL_MapGPUTransferBuffer(dev->gpu, scene->instance_transfer, true);
            if (!mapped) {
                gpu_sdl_device_set_error(dev, "map instance transfer buffer");
                copy_ok = false;
            } else {
                memcpy(mapped, scene->batch.instances, inst_bytes);
                SDL_UnmapGPUTransferBuffer(dev->gpu, scene->instance_transfer);
                SDL_UploadToGPUBuffer(copy,
                    &(SDL_GPUTransferBufferLocation) {
                        .transfer_buffer = scene->instance_transfer, .offset = 0 },
                    &(SDL_GPUBufferRegion) {
                        .buffer = scene->instance_buffer, .offset = 0, .size = inst_bytes },
                    true);
            }
        }
    }

    SDL_EndGPUCopyPass(copy);
    for (int i = 0; i < transient_count; ++i) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, transient[i]);
    }
    if (!copy_ok) {
        return false;
    }

    // Main 3D render pass onto offscreen logical color + depth targets.
    SDL_GPUColorTargetInfo color_target = {
        .texture = dev->color_target,
        .clear_color = {
            frame->lighting.sky_horizon.x / 255.0f,
            frame->lighting.sky_horizon.y / 255.0f,
            frame->lighting.sky_horizon.z / 255.0f,
            1.0f,
        },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPUDepthStencilTargetInfo depth_target = {
        .texture = dev->depth_target,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };

    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &color_target, 1, &depth_target);
    if (!pass) {
        gpu_sdl_device_set_error(dev, "begin scene render pass");
        return false;
    }

    // Sky backdrop (depth test disabled; samples repeating cloud mask texture).
    SkyFsUniforms sky_u = build_sky_uniforms(frame, aspect);
    SDL_PushGPUFragmentUniformData(cmd, 0, &sky_u, sizeof(sky_u));
    SDL_GPUBufferBinding quad_bind = { .buffer = dev->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding sky_tex_bind = {
        .texture = scene->sky_mask_tex->texture,
        .sampler = dev->nearest_repeat,
    };
    SDL_BindGPUGraphicsPipeline(pass, scene->sky_pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, &sky_tex_bind, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    stats.draw_calls++;
    stats.triangles += 2;

    // 3D batched geometry.
    if (scene->batch.run_count > 0 && scene->instance_buffer) {
        SceneVsUniforms vs_u;
        gpu_sdl_mat4_pack_column_major(vp, vs_u.view_projection);
        SDL_PushGPUVertexUniformData(cmd, 0, &vs_u, sizeof(vs_u));

        const WaterfrontLighting *l = &frame->lighting;
        BoatVec3 light_dir = boat_vec3_norm(waterfront_lighting_light_direction(l));
        SceneFsUniforms fs_u = {
            .sun_direction = { light_dir.x, light_dir.y, light_dir.z, l->direct_intensity },
            .ambient_color = { l->ambient.x, l->ambient.y, l->ambient.z, 0.0f },
            .direct_color = { l->direct.x, l->direct.y, l->direct.z, 0.0f },
            .unlit_tint = { l->unlit.x, l->unlit.y, l->unlit.z, 0.0f },
            .camera_position = { frame->camera.position.x, frame->camera.position.y,
                frame->camera.position.z, l->fog_opacity },
            .fog_color_start = { l->fog.x, l->fog.y, l->fog.z, l->fog_start },
            .fog_end_pad = { l->fog_end, 0.0f, 0.0f, 0.0f },
        };
        SDL_PushGPUFragmentUniformData(cmd, 0, &fs_u, sizeof(fs_u));

        SDL_GPUGraphicsPipeline *active_pipe = NULL;
        for (uint32_t i = 0; i < scene->batch.run_count; ++i) {
            const GpuSdlBatchRun *run = &scene->batch.runs[i];
            const GpuSdlMesh *mesh = resolve_mesh(scene, run->mesh_id);
            if (!mesh || !mesh->vertex_buffer || !mesh->index_buffer || mesh->index_count == 0
                || run->instance_count == 0) {
                continue;
            }
            SDL_GPUGraphicsPipeline *want_pipe = run->double_sided ? scene->mesh_cull_none_pipeline
                                                                   : scene->mesh_cull_back_pipeline;
            if (want_pipe != active_pipe) {
                SDL_BindGPUGraphicsPipeline(pass, want_pipe);
                active_pipe = want_pipe;
            }
            const GpuSdlTexture *tex = resolve_texture(scene, run->texture_id);
            SDL_GPUTextureSamplerBinding tex_bind = {
                .texture = tex->texture,
                .sampler = tex->repeat ? dev->nearest_repeat : dev->nearest_clamp,
            };
            SDL_BindGPUFragmentSamplers(pass, 0, &tex_bind, 1);

            SDL_GPUBufferBinding vbufs[2] = {
                { .buffer = mesh->vertex_buffer, .offset = 0 },
                { .buffer = scene->instance_buffer,
                    .offset = run->first_instance * (Uint32)sizeof(GpuSdlInstance) },
            };
            SDL_BindGPUVertexBuffers(pass, 0, vbufs, 2);
            SDL_BindGPUIndexBuffer(pass,
                &(SDL_GPUBufferBinding) { .buffer = mesh->index_buffer, .offset = 0 },
                SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, run->instance_count, 0, 0, 0);

            stats.draw_calls++;
            stats.instances += run->instance_count;
            stats.triangles += (mesh->index_count / 3) * run->instance_count;
        }
    }

    SDL_EndGPURenderPass(pass);
    if (out_stats) {
        *out_stats = stats;
    }
    return true;
}
