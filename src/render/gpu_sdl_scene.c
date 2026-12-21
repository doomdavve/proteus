#include "render/gpu_sdl_scene.h"

#include "core/boat_math.h"
#include "core/waterfront_upstream.h"
#include "render/boat_flag.h"
#include "render/boat_skin.h"
#include "render/boat_view.h"
#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_shaders_gen.h"
#include "render/waterfront_harbor_view.h"
#include "render/waterfront_lights.h"
#include "scenery/boat_ambient.h"
#include "scenery/boat_scenery.h"
#include "scenery/building_windows.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    GPU_SDL_SHADOW_MAP_SIZE = 1024,
    GPU_SDL_FAR_SHADOW_MAP_SIZE = 512,
    GPU_SDL_MAX_FALLBACK_LIGHTS = 32,
    GPU_SDL_LIGHT_CANDIDATES = WATERFRONT_LIGHTS_MAX + 128,
    GPU_SDL_QUAY_LIGHT_ID = 2000,
    GPU_SDL_GROUND_ASPHALT = 1,
    GPU_SDL_GROUND_PAVING = 2,
    GPU_SDL_GROUND_CONCRETE = 3,
    GPU_SDL_GROUND_PLANTING = 4,
    GPU_SDL_FACADE_BRICK = 1,
    GPU_SDL_FACADE_PLASTER = 2,
    GPU_SDL_FACADE_PANEL = 3,
};

static const float GPU_SDL_FAR_SHADOW_COVERAGE = 768.0f;
static const float GPU_SDL_AMBIENT_OCCLUSION = 0.6f;

typedef struct ShadowVsUniforms {
    float light_view_projection[16];
} ShadowVsUniforms;

typedef struct CityVsUniforms {
    float view_projection[16];
    int32_t facade_pass;
    int32_t pad0;
    int32_t pad1;
    int32_t pad2;
} CityVsUniforms;

typedef struct CityFrameUniforms {
    float ambient_color_occ[4];
    float directional_color_intensity[4];
    float directional_direction_shadows[4];
    float light_view_projection[16];
    float far_light_view_projection[16];
    float far_shadow_atmo_refl[4];
    float camera_position_fog_start[4];
    float fog_color_fog_end[4];
    float fog_emissive_ghost_win_light[4];
    float window_lit_minute[4];
    float window_dark_mask[4];
    float window_mean[4];
    float window_anchor_range_local_cnt[4];
    float light_cluster_layout[4];
    int32_t light_cluster_params[4];
    float local_light_pos_radius[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
    float local_light_color_intensity[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
    float local_light_direction[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
    float local_light_cone[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
} CityFrameUniforms;

typedef struct CityDrawUniforms {
    int32_t ground_pass;
    int32_t facade_pass;
    int32_t window_pass;
    float ghost_opacity;
} CityDrawUniforms;

typedef struct SkyFsUniforms {
    float sky_forward_grad[4];
    float sky_right_scale_x[4];
    float sky_up_scale_y[4];
    float sky_eye_cloud_off_x[4];
    float sky_horizon_cloud_off_y[4];
    float sky_zenith_halo_strength[4];
    float sun_direction_halo_radius[4];
    float sun_halo_disc_strength[4];
    float sun_disc_glow_strength[4];
    float horizon_glow_moon_halo_str[4];
    float cloud_underside_moon_rad[4];
    float cloud_rim_moon_disc_str[4];
    float moon_direction_pad[4];
    float moon_halo_pad[4];
    float moon_disc_pad[4];
    float squall_area[4];
    float squall_height_pad[4];
} SkyFsUniforms;

typedef struct OvercastVsUniforms {
    float uv_transform[4];
} OvercastVsUniforms;

typedef struct OvercastFsUniforms {
    float tint[4];
} OvercastFsUniforms;

enum {
    TEX_WHITE = 0,
    TEX_ROOF = 1,
};

enum {
    TILE_MESH_STRIDE = 5, // city, facades, roofs, quay, windows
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
    MESH_PROPS,
    MESH_CORNER_OPAQUE,
    MESH_CORNER_EMISSIVE,
    MESH_CORNER_QUAY,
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

typedef enum LightKind {
    LIGHT_CRANE = 0,
    LIGHT_SHOP = 1,
    LIGHT_LAMP = 2,
    LIGHT_HEADLIGHT = 3,
} LightKind;

typedef struct LightCandidate {
    WaterfrontLight light;
    LightKind kind;
    float score;
} LightCandidate;

typedef struct GpuSdlMapTile {
    GpuSdlMesh *city;
    GpuSdlMesh *facades;
    GpuSdlMesh *roofs;
    GpuSdlMesh *quay;
    GpuSdlMesh *windows;
    BoatBoundingBox bounds;
} GpuSdlMapTile;

typedef struct VertexList {
    GpuSdlVertex *vertices;
    uint32_t count;
    uint32_t capacity;
    BoatBoundingBox bounds;
} VertexList;

struct GpuSdlScene {
    GpuSdlDevice *device;

    SDL_GPUGraphicsPipeline *sky_pipeline;
    SDL_GPUGraphicsPipeline *shadow_cull_back_pipeline;
    SDL_GPUGraphicsPipeline *shadow_cull_none_pipeline;
    SDL_GPUGraphicsPipeline *city_cull_back_pipeline;
    SDL_GPUGraphicsPipeline *city_cull_none_pipeline;
    SDL_GPUGraphicsPipeline *overcast_pipeline;

    SDL_GPUTexture *near_shadow_tex;
    SDL_GPUTexture *far_shadow_tex;

    GpuSdlTexture *white_tex;
    GpuSdlTexture *dummy_rgba32f_tex;
    GpuSdlTexture *sky_mask_tex;
    GpuSdlTexture *roof_tex;
    GpuSdlTexture *facade_data_tex;
    GpuSdlTexture *light_clusters_tex;

    WaterfrontLightClusters *light_clusters;
    float *light_texels;
    int light_rows;
    bool light_clusters_active;
    WaterfrontLight fallback_lights[GPU_SDL_MAX_FALLBACK_LIGHTS];
    int fallback_light_ids[GPU_SDL_MAX_FALLBACK_LIGHTS];
    int fallback_light_count;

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
    GpuSdlMesh *props_mesh;

    GpuSdlMapTile *tiles;
    size_t tile_count;
    GpuSdlMesh *corner_opaque;
    GpuSdlMesh *corner_emissive;
    GpuSdlMesh *corner_quay;
    GpuSdlMesh *crane;
    uint32_t facade_record_count;
    float cafe_lift;
    bool has_scenery;
    bool river_scenery;

    bool shadows_enabled;
    bool atmosphere_enabled;
    bool lighting_enabled;
    bool light_clusters_enabled;
    bool light_cluster_reference;
    bool ambient_occlusion_enabled;
    bool emissive_hdr;
    float overcast;
    const Mesh3D *pending_props;

    GpuSdlInstanceBatch batch;
    GpuSdlInstanceBatch shadow_batch;
    SDL_GPUBuffer *instance_buffer;
    uint32_t instance_buffer_bytes;
    SDL_GPUTransferBuffer *instance_transfer;
    uint32_t instance_transfer_bytes;
    SDL_GPUBuffer *shadow_instance_buffer;
    uint32_t shadow_instance_buffer_bytes;
    SDL_GPUTransferBuffer *shadow_instance_transfer;
    uint32_t shadow_instance_transfer_bytes;
};

static const BoatColor LAMP_LENS_COLOR = { 255, 218, 132, 255 };
static const BoatColor HEADLIGHT_LENS_COLOR = { 255, 246, 202, 255 };
static const BoatColor TAILLIGHT_LENS_COLOR = { 240, 56, 34, 255 };
static const BoatColor QUAY_LIGHT_COLOR = { 255, 206, 128, 255 };
static const BoatColor WATER_MAP_COLOR = { 45, 79, 104, 255 };
static const BoatColor WHITE_COLOR = { 255, 255, 255, 255 };

static bool color_eq(BoatColor a, BoatColor b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool create_shadow_targets(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;
    if (dev->shadow_depth_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return true;
    }
    SDL_GPUTextureCreateInfo near_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = dev->shadow_depth_format,
        .usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = GPU_SDL_SHADOW_MAP_SIZE,
        .height = GPU_SDL_SHADOW_MAP_SIZE,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    scene->near_shadow_tex = SDL_CreateGPUTexture(dev->gpu, &near_info);
    if (!scene->near_shadow_tex) {
        gpu_sdl_device_set_error(dev, "create near shadow depth target");
        return false;
    }

    SDL_GPUTextureCreateInfo far_info = near_info;
    far_info.width = GPU_SDL_FAR_SHADOW_MAP_SIZE;
    far_info.height = GPU_SDL_FAR_SHADOW_MAP_SIZE;
    scene->far_shadow_tex = SDL_CreateGPUTexture(dev->gpu, &far_info);
    if (!scene->far_shadow_tex) {
        gpu_sdl_device_set_error(dev, "create far shadow depth target");
        return false;
    }
    return true;
}

static bool create_scene_pipelines(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;

    // 1. Sky pipeline.
    SDL_GPUShader *sky_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_SKY_VERT);
    SDL_GPUShader *sky_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_SKY_FRAG);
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

    // 2. Overcast alpha-blended fullscreen overlay pipeline (reuses present shaders).
    SDL_GPUShader *ov_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_PRESENT_VERT);
    SDL_GPUShader *ov_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_PRESENT_FRAG);
    if (!ov_vs || !ov_fs) {
        if (ov_vs) {
            SDL_ReleaseGPUShader(dev->gpu, ov_vs);
        }
        if (ov_fs) {
            SDL_ReleaseGPUShader(dev->gpu, ov_fs);
        }
        return false;
    }
    SDL_GPUColorTargetDescription blend_desc = {
        .format = dev->color_format,
        .blend_state = {
            .enable_blend = true,
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
        },
    };
    SDL_GPUGraphicsPipelineCreateInfo ov_pipe = sky_pipe;
    ov_pipe.vertex_shader = ov_vs;
    ov_pipe.fragment_shader = ov_fs;
    ov_pipe.target_info.color_target_descriptions = &blend_desc;
    scene->overcast_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &ov_pipe);
    SDL_ReleaseGPUShader(dev->gpu, ov_vs);
    SDL_ReleaseGPUShader(dev->gpu, ov_fs);
    if (!scene->overcast_pipeline) {
        gpu_sdl_device_set_error(dev, "create overcast overlay pipeline");
        return false;
    }

    // 3. Depth-only shadow pipelines (when shadow depth format is supported).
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
    if (dev->shadow_depth_format != SDL_GPU_TEXTUREFORMAT_INVALID) {
        SDL_GPUShader *sh_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_SHADOW_VERT);
        SDL_GPUShader *sh_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_SHADOW_FRAG);
        if (!sh_vs || !sh_fs) {
            if (sh_vs) {
                SDL_ReleaseGPUShader(dev->gpu, sh_vs);
            }
            if (sh_fs) {
                SDL_ReleaseGPUShader(dev->gpu, sh_fs);
            }
            return false;
        }
        static const SDL_GPUVertexAttribute shadow_attrs[5] = {
            { .location = 0,
                .buffer_slot = 0,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                .offset = offsetof(GpuSdlVertex, position) },
            { .location = 1,
                .buffer_slot = 1,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                .offset = offsetof(GpuSdlInstance, model_col0) },
            { .location = 2,
                .buffer_slot = 1,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                .offset = offsetof(GpuSdlInstance, model_col1) },
            { .location = 3,
                .buffer_slot = 1,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                .offset = offsetof(GpuSdlInstance, model_col2) },
            { .location = 4,
                .buffer_slot = 1,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                .offset = offsetof(GpuSdlInstance, model_col3) },
        };
        SDL_GPUGraphicsPipelineCreateInfo sh_pipe = {
            .vertex_shader = sh_vs,
            .fragment_shader = sh_fs,
            .vertex_input_state = {
                .vertex_buffer_descriptions = mesh_vbs,
                .num_vertex_buffers = 2,
                .vertex_attributes = shadow_attrs,
                .num_vertex_attributes = 5,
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
                .num_color_targets = 0,
                .depth_stencil_format = dev->shadow_depth_format,
                .has_depth_stencil_target = true,
            },
        };
        scene->shadow_cull_back_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &sh_pipe);
        sh_pipe.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        scene->shadow_cull_none_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &sh_pipe);
        SDL_ReleaseGPUShader(dev->gpu, sh_vs);
        SDL_ReleaseGPUShader(dev->gpu, sh_fs);
        if (!scene->shadow_cull_back_pipeline || !scene->shadow_cull_none_pipeline) {
            gpu_sdl_device_set_error(dev, "create shadow pipelines");
            return false;
        }
    }

    // 4. Full city / actors / facade / ground / window pipelines.
    SDL_GPUShader *city_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_CITY_VERT);
    SDL_GPUShader *city_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_CITY_FRAG);
    if (!city_vs || !city_fs) {
        if (city_vs) {
            SDL_ReleaseGPUShader(dev->gpu, city_vs);
        }
        if (city_fs) {
            SDL_ReleaseGPUShader(dev->gpu, city_fs);
        }
        return false;
    }

    static const SDL_GPUVertexAttribute mesh_attrs[13] = {
        { .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = offsetof(GpuSdlVertex, position) },
        { .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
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
        .vertex_shader = city_vs,
        .fragment_shader = city_fs,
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
    scene->city_cull_back_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &mesh_pipe);
    mesh_pipe.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    scene->city_cull_none_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &mesh_pipe);

    SDL_ReleaseGPUShader(dev->gpu, city_vs);
    SDL_ReleaseGPUShader(dev->gpu, city_fs);
    if (!scene->city_cull_back_pipeline || !scene->city_cull_none_pipeline) {
        gpu_sdl_device_set_error(dev, "create city pipelines");
        return false;
    }
    return true;
}

static bool upload_shared_assets(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;

    scene->white_tex = gpu_sdl_texture_create_white(dev);
    BoatImage cloud_mask = waterfront_sky_cloud_mask();
    scene->sky_mask_tex = gpu_sdl_texture_upload_image(dev, &cloud_mask, false);
    if (!scene->white_tex || !scene->sky_mask_tex) {
        return false;
    }

    if (dev->info.rgba32f_supported) {
        scene->dummy_rgba32f_tex = gpu_sdl_texture_create_rgba32f(dev, 1, 1, NULL);
        scene->light_clusters = calloc(1, sizeof(*scene->light_clusters));
        scene->light_texels = calloc((size_t)WATERFRONT_LIGHT_TEXELS * 4u, sizeof(float));
        scene->light_clusters_tex = gpu_sdl_texture_create_rgba32f(
            dev, WATERFRONT_LIGHT_TEXTURE_WIDTH, WATERFRONT_LIGHT_TEXTURE_HEIGHT, NULL);
        if (!scene->dummy_rgba32f_tex || !scene->light_clusters || !scene->light_texels
            || !scene->light_clusters_tex) {
            return false;
        }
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
    scene->props_mesh = calloc(1, sizeof(*scene->props_mesh));
    if (!scene->player_flag || !scene->ghost_flag || !scene->water_mesh || !scene->props_mesh) {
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
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].city);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].facades);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].roofs);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].quay);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].windows);
        }
        free(scene->tiles);
        scene->tiles = NULL;
        scene->tile_count = 0;
    }
    gpu_sdl_texture_destroy(dev, scene->facade_data_tex);
    scene->facade_data_tex = NULL;
    scene->facade_record_count = 0;
    gpu_sdl_mesh_destroy(dev, scene->corner_opaque);
    scene->corner_opaque = NULL;
    gpu_sdl_mesh_destroy(dev, scene->corner_emissive);
    scene->corner_emissive = NULL;
    gpu_sdl_mesh_destroy(dev, scene->corner_quay);
    scene->corner_quay = NULL;
    gpu_sdl_mesh_destroy(dev, scene->crane);
    scene->crane = NULL;
    scene->cafe_lift = 0.0f;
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
    scene->shadows_enabled = true;
    scene->atmosphere_enabled = true;
    scene->lighting_enabled = true;
    scene->light_clusters_enabled = true;
    scene->ambient_occlusion_enabled = true;

    if (!create_shadow_targets(scene) || !create_scene_pipelines(scene)
        || !upload_shared_assets(scene)) {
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
    gpu_sdl_batch_destroy(&scene->shadow_batch);
    waterfront_harbor_models_destroy(&scene->harbor_models);
    free(scene->light_clusters);
    free(scene->light_texels);

    if (dev && dev->gpu) {
        if (scene->shadow_instance_buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, scene->shadow_instance_buffer);
        }
        if (scene->shadow_instance_transfer) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, scene->shadow_instance_transfer);
        }
        if (scene->instance_buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, scene->instance_buffer);
        }
        if (scene->instance_transfer) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, scene->instance_transfer);
        }
        if (scene->near_shadow_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, scene->near_shadow_tex);
        }
        if (scene->far_shadow_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, scene->far_shadow_tex);
        }
        if (scene->overcast_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->overcast_pipeline);
        }
        if (scene->sky_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->sky_pipeline);
        }
        if (scene->shadow_cull_back_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->shadow_cull_back_pipeline);
        }
        if (scene->shadow_cull_none_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->shadow_cull_none_pipeline);
        }
        if (scene->city_cull_back_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->city_cull_back_pipeline);
        }
        if (scene->city_cull_none_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->city_cull_none_pipeline);
        }
    }

    gpu_sdl_texture_destroy(dev, scene->light_clusters_tex);
    gpu_sdl_texture_destroy(dev, scene->roof_tex);
    gpu_sdl_texture_destroy(dev, scene->sky_mask_tex);
    gpu_sdl_texture_destroy(dev, scene->dummy_rgba32f_tex);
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
    gpu_sdl_mesh_destroy(dev, scene->props_mesh);
    free(scene);
}

void gpu_sdl_scene_set_shadows_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->shadows_enabled = enabled;
    }
}

void gpu_sdl_scene_set_atmosphere_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->atmosphere_enabled = enabled;
    }
}

void gpu_sdl_scene_set_lighting_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->lighting_enabled = enabled;
    }
}

void gpu_sdl_scene_set_light_clusters_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->light_clusters_enabled = enabled;
    }
}

void gpu_sdl_scene_set_light_cluster_reference(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->light_cluster_reference = enabled;
    }
}

void gpu_sdl_scene_set_ambient_occlusion_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->ambient_occlusion_enabled = enabled;
    }
}

void gpu_sdl_scene_set_emissive_hdr(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->emissive_hdr = enabled;
    }
}

void gpu_sdl_scene_set_overcast(GpuSdlScene *scene, float overcast)
{
    if (scene) {
        scene->overcast = boat_clamp(overcast, 0.0f, 1.0f);
    }
}

void gpu_sdl_scene_set_props_mesh(GpuSdlScene *scene, const Mesh3D *props_mesh)
{
    if (scene) {
        scene->pending_props = props_mesh;
    }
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

// ---------------------------------------------------------------------------
// VertexList helper for building typed map meshes (city/facades/roofs/quay/windows)
// ---------------------------------------------------------------------------

static void vlist_destroy(VertexList *list)
{
    free(list->vertices);
    *list = (VertexList) { 0 };
}

static bool vlist_reserve(VertexList *list, uint32_t extra)
{
    if (extra <= list->capacity - list->count) {
        return true;
    }
    uint32_t next_cap = list->capacity ? list->capacity : 256u;
    while (next_cap - list->count < extra) {
        if (next_cap > UINT32_MAX / 2u) {
            return false;
        }
        next_cap *= 2u;
    }
    GpuSdlVertex *grown = realloc(list->vertices, (size_t)next_cap * sizeof(*grown));
    if (!grown) {
        return false;
    }
    list->vertices = grown;
    list->capacity = next_cap;
    return true;
}

static void vlist_add_point_bounds(VertexList *list, BoatVec3 p)
{
    if (list->count == 0) {
        list->bounds.min = p;
        list->bounds.max = p;
    } else {
        list->bounds.min = boat_vec3_min(list->bounds.min, p);
        list->bounds.max = boat_vec3_max(list->bounds.max, p);
    }
}

static BoatVec2 planar_uv(BoatVec3 p, BoatVec3 n)
{
    const float density = 0.04f;
    if (fabsf(n.y) > fabsf(n.x) && fabsf(n.y) > fabsf(n.z)) {
        return (BoatVec2) { p.x * density, p.z * density };
    }
    if (fabsf(n.x) > fabsf(n.z)) {
        return (BoatVec2) { p.z * density, -p.y * density };
    }
    return (BoatVec2) { p.x * density, -p.y * density };
}

static BoatVec3 tri_normal(BoatVec3 a, BoatVec3 b, BoatVec3 c)
{
    BoatVec3 cross = boat_vec3_cross(boat_vec3_sub(b, a), boat_vec3_sub(c, a));
    float len = boat_vec3_len(cross);
    return len > 1e-6f ? boat_vec3_scale(cross, 1.0f / len) : (BoatVec3) { 0.0f, 1.0f, 0.0f };
}

static bool vlist_add_triangle(VertexList *list, BoatVec3 a, BoatVec3 b, BoatVec3 c,
    BoatColor color, const unsigned char *corners)
{
    if (!vlist_reserve(list, 3)) {
        return false;
    }
    BoatVec3 n = tri_normal(a, b, c);
    BoatVec3 pts[3] = { a, b, c };
    for (int i = 0; i < 3; ++i) {
        vlist_add_point_bounds(list, pts[i]);
        BoatVec2 uv = planar_uv(pts[i], n);
        float ao = corners ? (1.0f + (float)corners[i]) : 1.0f;
        list->vertices[list->count++] = (GpuSdlVertex) {
            .position = { pts[i].x, pts[i].y, pts[i].z },
            .normal = { n.x, n.y, n.z, ao },
            .texcoord = { uv.x, uv.y },
            .color = { color.r, color.g, color.b, color.a },
        };
    }
    return true;
}

static bool vlist_add_ground_triangle(VertexList *list, BoatVec3 a, BoatVec3 b, BoatVec3 c,
    BoatColor color, int finish, const unsigned char *corners)
{
    if (!vlist_add_triangle(list, a, b, c, color, corners)) {
        return false;
    }
    for (int i = 1; i <= 3; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - (uint32_t)i];
        v->texcoord[0] = (float)finish;
        v->texcoord[1] = 0.0f;
    }
    return true;
}

static bool vlist_add_facade_triangle(VertexList *list, BoatVec3 a, BoatVec3 b, BoatVec3 c,
    BoatColor source, unsigned char role, unsigned int facade_id, const unsigned char *corners)
{
    BoatVec3 edge = { c.x - a.x, 0.0f, c.z - a.z };
    float length = boat_vec3_len(edge);
    if (length < 0.001f) {
        return true;
    }
    BoatVec3 along = boat_vec3_scale(edge, 1.0f / length);
    BoatColor color = { 208, 198, 175, GPU_SDL_FACADE_PLASTER };
    if (role == BOAT_SCENERY_ROLE_WALL_BRICK) {
        color = (BoatColor) { source.r, source.g, source.b, GPU_SDL_FACADE_BRICK };
    } else if (role == BOAT_SCENERY_ROLE_WALL_PANEL) {
        color = (BoatColor) { source.r, source.g, source.b, GPU_SDL_FACADE_PANEL };
    } else if (role == BOAT_SCENERY_ROLE_WALL_PLASTER) {
        color = (BoatColor) { source.r, source.g, source.b, GPU_SDL_FACADE_PLASTER };
    } else if (source.r == 185) {
        color = (BoatColor) { 170, 104, 77, GPU_SDL_FACADE_BRICK };
    } else if (source.r == 190) {
        color = (BoatColor) { 183, 154, 108, GPU_SDL_FACADE_BRICK };
    } else if (source.r == 154) {
        color = (BoatColor) { 147, 165, 174, GPU_SDL_FACADE_PANEL };
    }
    if (!vlist_add_triangle(list, a, b, c, color, corners)) {
        return false;
    }
    BoatVec3 pts[3] = { a, b, c };
    for (int i = 0; i < 3; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - 3u + (uint32_t)i];
        v->texcoord[0] = boat_vec3_dot(boat_vec3_sub(pts[i], a), along);
        v->texcoord[1] = pts[i].y - a.y;
        v->normal[1] = (float)facade_id;
    }
    return true;
}

static bool vlist_add_window_quad(
    VertexList *list, const BuildingWindowFace *face, uint32_t seed, unsigned int profile)
{
    BoatColor color = face->color;
    color.a = (uint8_t)((((unsigned)color.a * 63u + 127u) / 255u) << 2u | (profile & 3u));
    if (!vlist_add_triangle(list, face->corners[0], face->corners[1], face->corners[2], color, NULL)
        || !vlist_add_triangle(
            list, face->corners[0], face->corners[2], face->corners[3], color, NULL)) {
        return false;
    }
    for (uint32_t i = 1; i <= 6; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - i];
        v->texcoord[0] = (float)(seed & 0xFFFFu);
        v->texcoord[1] = (float)(seed >> 16u);
    }
    return true;
}

static GpuSdlMesh *vlist_upload(GpuSdlDevice *device, VertexList *list)
{
    if (list->count == 0) {
        return NULL;
    }
    uint32_t *indices = malloc((size_t)list->count * sizeof(*indices));
    if (!indices) {
        return NULL;
    }
    for (uint32_t i = 0; i < list->count; ++i) {
        indices[i] = i;
    }
    GpuSdlPackedMesh packed = {
        .vertices = list->vertices,
        .indices = indices,
        .vertex_count = list->count,
        .index_count = list->count,
        .bounds = list->bounds,
    };
    GpuSdlMesh *mesh = gpu_sdl_mesh_upload_packed(device, &packed);
    free(indices);
    return mesh;
}

// ---------------------------------------------------------------------------
// Scenery / crane / corner / facadeData binding
// ---------------------------------------------------------------------------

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
    VertexList opaque = { 0 };
    VertexList emissive = { 0 };
    VertexList quay = { 0 };
    bool ok = true;

    for (size_t i = 0; i < scenery->count && ok; ++i) {
        const WaterfrontCornerBox *box = &scenery->boxes[i];
        BoatColor color = box->color;
        for (int f = 0; f < 12 && ok; ++f) {
            BoatVec3 a = box->vertices[faces[f][0]];
            BoatVec3 b = box->vertices[faces[f][1]];
            BoatVec3 c = box->vertices[faces[f][2]];
            BoatVec3 n = tri_normal(a, b, c);
            int finish = 0;
            if (!box->emissive && n.y > 0.95f && a.y < 3.9f) {
                if (color_eq(color, (BoatColor) { 171, 171, 158, 255 })) {
                    finish = GPU_SDL_GROUND_PAVING;
                } else if (color_eq(color, (BoatColor) { 76, 109, 73, 255 })) {
                    finish = GPU_SDL_GROUND_PLANTING;
                } else if (color_eq(color, (BoatColor) { 98, 106, 112, 255 })) {
                    finish = GPU_SDL_GROUND_ASPHALT;
                }
            }
            if (finish != 0) {
                ok = vlist_add_ground_triangle(&quay, a, b, c, color, finish, NULL);
            } else if (box->emissive) {
                ok = vlist_add_triangle(&emissive, a, b, c, color, NULL);
            } else {
                ok = vlist_add_triangle(&opaque, a, b, c, color, NULL);
            }
        }
    }

    if (ok && opaque.count > 0) {
        scene->corner_opaque = vlist_upload(scene->device, &opaque);
        ok = scene->corner_opaque != NULL;
    }
    if (ok && emissive.count > 0) {
        scene->corner_emissive = vlist_upload(scene->device, &emissive);
        ok = scene->corner_emissive != NULL;
    }
    if (ok && quay.count > 0) {
        scene->corner_quay = vlist_upload(scene->device, &quay);
        ok = scene->corner_quay != NULL;
    }
    vlist_destroy(&opaque);
    vlist_destroy(&emissive);
    vlist_destroy(&quay);
    return ok;
}

typedef enum CitySurfaceClass {
    SURF_FLAT = 0,
    SURF_FACADE = 1,
    SURF_ROOF = 2,
    SURF_QUAY = 3,
} CitySurfaceClass;

static CitySurfaceClass classify_city_surface(
    BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color, unsigned char role)
{
    BoatVec3 n = tri_normal(a, b, c);
    float top = fmaxf(a.y, fmaxf(b.y, c.y));
    if (role != BOAT_SCENERY_ROLE_NONE) {
        if (role == BOAT_SCENERY_ROLE_ROOF && n.y > 0.95f) {
            return SURF_ROOF;
        }
        return waterfront_facade_role(role, a, b, c, color) ? SURF_FACADE : SURF_FLAT;
    }
    if (n.y > 0.95f) {
        return (top > 4.0f && waterfront_building_roof(color)) ? SURF_ROOF : SURF_FLAT;
    }
    if (waterfront_facade_triangle(a, b, c, color)) {
        return SURF_FACADE;
    }
    return SURF_FLAT;
}

typedef struct MigratedWindowCtx {
    VertexList *list;
    bool ok;
} MigratedWindowCtx;

static void add_migrated_window_cb(const BuildingWindow *w, void *user)
{
    MigratedWindowCtx *ctx = user;
    BuildingWindowFace faces[BUILDING_WINDOW_FACES_MAX];
    BuildingWindow potential = *w;
    potential.occupied = true;
    size_t n = building_window_faces(&potential, faces);
    for (size_t i = 0; i < n; ++i) {
        ctx->ok = ctx->ok && vlist_add_window_quad(ctx->list, &faces[i], w->seed, w->profile);
    }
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

    const BoatMapDescription *map = scenery->full;
    const Mesh3D *city = map->mesh;
    const BoatMapTiles *tiles = &scenery->tiles;
    size_t tile_count = boat_map_tiles_count(tiles);
    if (tile_count == 0) {
        tile_count = 1;
    }

    scene->tiles = calloc(tile_count, sizeof(*scene->tiles));
    VertexList *city_lists = calloc(tile_count, sizeof(*city_lists));
    VertexList *facade_lists = calloc(tile_count, sizeof(*facade_lists));
    VertexList *roof_lists = calloc(tile_count, sizeof(*roof_lists));
    VertexList *quay_lists = calloc(tile_count, sizeof(*quay_lists));
    VertexList *win_lists = calloc(tile_count, sizeof(*win_lists));
    if (!scene->tiles || !city_lists || !facade_lists || !roof_lists || !quay_lists || !win_lists) {
        free(city_lists);
        free(facade_lists);
        free(roof_lists);
        free(quay_lists);
        free(win_lists);
        clear_bound_scenery(scene);
        return false;
    }
    scene->tile_count = tile_count;

    const unsigned char *occlusion
        = boat_scenery_of(scenery->map) == map ? boat_ambient_of(scenery->map) : NULL;
    const unsigned char *roles = boat_scenery_roles(map);
    size_t record_count = 0;
    size_t style_count = 0;
    const BoatSceneryFacade *records = boat_scenery_facades(map, &record_count);
    const BoatSceneryWindowStyle *styles = boat_scenery_window_styles(map, &style_count);

    // Build RGBA32F facadeData texture for migrated buildings when float textures are supported.
    if (records && styles && record_count > 0 && record_count <= GPU_SDL_FACADE_ID_LIMIT
        && scene->device->info.rgba32f_supported) {
        float *texels = NULL;
        int ftex_w = 0;
        int ftex_h = 0;
        if (!gpu_sdl_pack_facade_data(
                records, record_count, styles, style_count, &texels, &ftex_w, &ftex_h)) {
            goto failed;
        }
        if (texels && ftex_w > 0 && ftex_h > 0) {
            scene->facade_data_tex
                = gpu_sdl_texture_create_rgba32f(scene->device, ftex_w, ftex_h, texels);
            free(texels);
            if (!scene->facade_data_tex) {
                goto failed;
            }
            scene->facade_record_count = (uint32_t)record_count;
        }
    }

    const BoatSceneryFacade *active_records = scene->facade_data_tex ? records : NULL;
    size_t next_record = 0;
    size_t facade_pair_count = 0;
    size_t prev_facade_tile = 0;

    for (size_t i = 0; i < city->triangle_count; ++i) {
        const Triangle3D *tri = &city->triangles[i];
        if (tri->color.r == WATER_MAP_COLOR.r && tri->color.g == WATER_MAP_COLOR.g
            && tri->color.b == WATER_MAP_COLOR.b) {
            continue;
        }
        BoatVec3 a = city->vertices[tri->vertices[0]];
        BoatVec3 b = city->vertices[tri->vertices[1]];
        BoatVec3 c = city->vertices[tri->vertices[2]];
        BoatColor color = tri->color;
        const unsigned char *corners = occlusion ? &occlusion[i * 3] : NULL;
        unsigned char role = roles ? roles[i] : 0;

        bool planting = (color.r == 72 && color.g == 105) || (color.r == 61 && color.g == 91);
        bool bridge = boat_map_is_bridge_triangle(map, i);
        CitySurfaceClass surf
            = (planting || bridge) ? SURF_FLAT : classify_city_surface(a, b, c, color, role);
        BoatVec3 n = tri_normal(a, b, c);
        bool road = color_eq(color, (BoatColor) { 83, 89, 99, 255 });
        bool land = color_eq(color, (BoatColor) { 135, 139, 144, 255 });
        float cx = (a.x + b.x + c.x) / 3.0f;
        float cz = (a.z + b.z + c.z) / 3.0f;
        size_t tile = boat_map_tiles_count(tiles) > 0
            ? boat_map_tiles_owner(tiles, (BoatVec2) { cx, cz })
            : 0;
        if (tile >= tile_count) {
            tile = tile_count - 1;
        }

        float top = fmaxf(a.y, fmaxf(b.y, c.y));
        if (n.y > 0.95f
            && (((road || land || planting) && top < 4.3f) || ((road || planting) && !bridge))) {
            int finish = planting ? GPU_SDL_GROUND_PLANTING
                                  : (road ? GPU_SDL_GROUND_ASPHALT : GPU_SDL_GROUND_CONCRETE);
            if (!vlist_add_ground_triangle(&quay_lists[tile], a, b, c, color, finish, corners)) {
                goto failed;
            }
            continue;
        }

        if (surf == SURF_FACADE) {
            if (facade_pair_count++ % 2u != 0u) {
                tile = prev_facade_tile;
            }
            prev_facade_tile = tile;
            unsigned int facade_id = 0;
            if (active_records) {
                while (next_record < record_count && active_records[next_record].wall + 1u < i) {
                    ++next_record;
                }
                if (next_record < record_count && active_records[next_record].wall <= i) {
                    facade_id = (unsigned int)next_record + 1u;
                }
            }
            if (!vlist_add_facade_triangle(
                    &facade_lists[tile], a, b, c, color, role, facade_id, corners)) {
                goto failed;
            }
        } else if (surf == SURF_ROOF) {
            if (!vlist_add_triangle(&roof_lists[tile], a, b, c, color, corners)) {
                goto failed;
            }
        } else {
            if (!vlist_add_triangle(&city_lists[tile], a, b, c, color, corners)) {
                goto failed;
            }
        }

        // Generic windows for legacy (unmigrated) buildings.
        if (!bridge && (!roles || roles[i] == BOAT_SCENERY_ROLE_NONE)) {
            BoatVec3 wa = city->vertices[tri->vertices[0]];
            BoatVec3 wc = city->vertices[tri->vertices[1]];
            BoatVec3 wb = city->vertices[tri->vertices[2]];
            if (waterfront_window_wall(color, wa, wc, wb)) {
                BoatVec3 edge = boat_vec3_sub(wb, wa);
                float len = boat_vec3_len(edge);
                if (len > 1e-4f) {
                    BoatVec3 along = boat_vec3_scale(edge, 1.0f / len);
                    BoatVec3 wnorm = { along.z, 0.0f, -along.x };
                    int cols = 0;
                    while (2.5f + (float)cols * 4.0f < len - 1.5f) {
                        ++cols;
                    }
                    int floors = 0;
                    while (wa.y + 2.5f + (float)floors * 3.2f < wc.y - 1.0f) {
                        ++floors;
                    }
                    for (int fl = 0; fl < floors; ++fl) {
                        for (int col = 0; col < cols; ++col) {
                            unsigned int seed = waterfront_window_seed(i, col, fl);
                            BoatColor glass = waterfront_window_glass(seed);
                            glass.a = 255;
                            BoatVec3 p = boat_vec3_add(
                                boat_vec3_add(wa, boat_vec3_scale(along, 2.5f + (float)col * 4.0f)),
                                boat_vec3_scale(wnorm, 0.035f));
                            p.y = wa.y + 1.5f + (float)fl * 3.2f;
                            float w = fl == 0 ? 2.2f : 1.5f;
                            float h = fl == 0 ? 1.9f : 1.5f;
                            BoatVec3 q = boat_vec3_add(p, boat_vec3_scale(along, w));
                            BoatVec3 up = { 0.0f, h, 0.0f };
                            BuildingWindowFace face = {
                                { p, boat_vec3_add(p, up), boat_vec3_add(q, up), q },
                                glass,
                            };
                            if (!vlist_add_window_quad(
                                    &win_lists[tile], &face, seed, BUILDING_PROFILE_RESIDENTIAL)) {
                                goto failed;
                            }
                        }
                    }
                }
            }
        }
    }

    // Fallback when migrated buildings exist but facadeData float texture is unavailable:
    // expand migrated facades into window quads directly.
    if (records && styles && record_count > 0 && !scene->facade_data_tex) {
        for (size_t i = 0; i < record_count; ++i) {
            BuildingWall wall;
            if (!building_wall(city, &records[i], &wall)) {
                continue;
            }
            BoatVec3 mid = boat_vec3_scale(boat_vec3_add(wall.origin, wall.end), 0.5f);
            size_t tile = boat_map_tiles_count(tiles) > 0
                ? boat_map_tiles_owner(tiles, (BoatVec2) { mid.x, mid.z })
                : 0;
            if (tile >= tile_count) {
                tile = tile_count - 1;
            }
            MigratedWindowCtx ctx = { .list = &win_lists[tile], .ok = true };
            building_windows(
                &records[i], &styles[records[i].style], &wall, add_migrated_window_cb, &ctx);
            if (!ctx.ok) {
                goto failed;
            }
        }
    }

    const BoatVec3 grow = { 0.1f, 0.1f, 0.1f };
    for (size_t t = 0; t < tile_count; ++t) {
        if (boat_map_tiles_count(tiles) > 0) {
            const BoatMapTile *tile = &tiles->tiles[t];
            scene->tiles[t].bounds = (BoatBoundingBox) {
                boat_vec3_sub(tile->land_min, grow),
                boat_vec3_add(tile->land_max, grow),
            };
        } else {
            scene->tiles[t].bounds = (BoatBoundingBox) {
                { -1e6f, -1e6f, -1e6f },
                { 1e6f, 1e6f, 1e6f },
            };
        }
        if (city_lists[t].count > 0) {
            scene->tiles[t].city = vlist_upload(scene->device, &city_lists[t]);
            if (!scene->tiles[t].city) {
                goto failed;
            }
        }
        if (facade_lists[t].count > 0) {
            scene->tiles[t].facades = vlist_upload(scene->device, &facade_lists[t]);
            if (!scene->tiles[t].facades) {
                goto failed;
            }
        }
        if (roof_lists[t].count > 0) {
            scene->tiles[t].roofs = vlist_upload(scene->device, &roof_lists[t]);
            if (!scene->tiles[t].roofs) {
                goto failed;
            }
        }
        if (quay_lists[t].count > 0) {
            scene->tiles[t].quay = vlist_upload(scene->device, &quay_lists[t]);
            if (!scene->tiles[t].quay) {
                goto failed;
            }
        }
        if (win_lists[t].count > 0) {
            scene->tiles[t].windows = vlist_upload(scene->device, &win_lists[t]);
            if (!scene->tiles[t].windows) {
                goto failed;
            }
        }
    }

    for (size_t t = 0; t < tile_count; ++t) {
        vlist_destroy(&city_lists[t]);
        vlist_destroy(&facade_lists[t]);
        vlist_destroy(&roof_lists[t]);
        vlist_destroy(&quay_lists[t]);
        vlist_destroy(&win_lists[t]);
    }
    free(city_lists);
    free(facade_lists);
    free(roof_lists);
    free(quay_lists);
    free(win_lists);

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
        BoatVec3 cafe = waterfront_corner_position(-2.8f, 0.0f, -6.0f);
        scene->cafe_lift = waterfront_scenery_ground(scenery, cafe.x, cafe.z) - 3.5f;
    }
    scene->has_scenery = true;
    scene->river_scenery = scenery->river;
    return true;

failed:
    for (size_t t = 0; t < tile_count; ++t) {
        vlist_destroy(&city_lists[t]);
        vlist_destroy(&facade_lists[t]);
        vlist_destroy(&roof_lists[t]);
        vlist_destroy(&quay_lists[t]);
        vlist_destroy(&win_lists[t]);
    }
    free(city_lists);
    free(facade_lists);
    free(roof_lists);
    free(quay_lists);
    free(win_lists);
    clear_bound_scenery(scene);
    return false;
}

// ---------------------------------------------------------------------------
// Local lighting (clustered RGBA32F + 32-light uniform fallback)
// ---------------------------------------------------------------------------

static int gather_dusk_fixtures(const WaterfrontSceneFrame *frame, BoatVec3 *lenses, int capacity)
{
    if (frame->boating_basin || frame->map_only || frame->lighting.window_light <= 0.0f) {
        return 0;
    }
    const WaterfrontHarborFrame *harbor = &frame->harbor;
    const WaterfrontFerry *ferry = waterfront_harbor_ferry();
    int count = 0;
    if (!harbor->omit_ferry) {
        for (int side = -1; side <= 1; side += 2) {
            for (int i = 0; i < 5 && count < capacity; ++i) {
                lenses[count++] = waterfront_harbor_attachment(harbor->ferry,
                    (BoatVec3) { (float)side * (ferry->beam * 0.5f - 0.6f), 12.0f,
                        -56.0f + (float)i * 28.0f });
            }
        }
    }
    if (!harbor->modules_authored) {
        for (int i = 0; i < 3 && count < capacity; ++i) {
            lenses[count++] = waterfront_harbor_attachment(
                harbor->pontoon, (BoatVec3) { 0.6f, 3.4f, -15.0f + (float)i * 15.0f });
        }
    } else {
        for (int i = 0; i < harbor->module_count && count < capacity; ++i) {
            const WaterfrontModuleFrame *m = &harbor->modules[i];
            if (m->kind == BOAT_SCENE_MODULE_GANGWAY) {
                continue;
            }
            lenses[count++]
                = waterfront_harbor_attachment(m->pose, (BoatVec3) { 0.0f, 2.6f, 0.0f });
        }
    }
    return count;
}

static void add_light_candidate(
    LightCandidate *candidates, int *count, WaterfrontLight light, LightKind kind)
{
    if (*count >= GPU_SDL_LIGHT_CANDIDATES) {
        return;
    }
    candidates[(*count)++] = (LightCandidate) { .light = light, .kind = kind, .score = 0.0f };
}

static int gather_lights(
    const GpuSdlScene *scene, const WaterfrontSceneFrame *frame, LightCandidate *candidates)
{
    int count = 0;
    if (scene->river_scenery) {
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 40,
                .position = waterfront_corner_position(-2.8f, 3.1f + scene->cafe_lift, -6.0f),
                .direction = { 0.0f, -1.0f, 0.0f },
                .color = { 255, 197, 119, 255 },
                .radius = 12.0f,
                .intensity = 1.5f,
                .inner_cone_cos = -1.0f,
                .outer_cone_cos = -1.0f,
            },
            LIGHT_SHOP);
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 10,
                .position = crane_point(-42.0f, 75.0f, -5.0f),
                .direction = boat_vec3_norm(crane_point(0.2f, -1.0f, 0.3f)),
                .color = { 255, 92, 48, 255 },
                .radius = 34.0f,
                .intensity = 1.45f,
                .inner_cone_cos = 0.78f,
                .outer_cone_cos = 0.48f,
            },
            LIGHT_CRANE);
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 11,
                .position = crane_point(5.0f, 75.0f, -5.0f),
                .direction = boat_vec3_norm(crane_point(0.0f, -1.0f, 0.15f)),
                .color = { 106, 135, 255, 255 },
                .radius = 26.0f,
                .intensity = 1.35f,
                .inner_cone_cos = 0.82f,
                .outer_cone_cos = 0.55f,
            },
            LIGHT_CRANE);
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = 12,
                .position = crane_point(40.0f, 75.0f, -5.0f),
                .direction = boat_vec3_norm(crane_point(-0.2f, -1.0f, 0.3f)),
                .color = { 255, 78, 40, 255 },
                .radius = 31.0f,
                .intensity = 1.3f,
                .inner_cone_cos = 0.78f,
                .outer_cone_cos = 0.48f,
            },
            LIGHT_CRANE);
    }
    for (int street = 0; street < 2; ++street) {
        for (int i = 0; i < frame->lamp_count && i < WATERFRONT_MAX_LAMPS; ++i) {
            const WaterfrontLampState *lamp = &frame->lamps[i];
            if (lamp->street != street) {
                continue;
            }
            add_light_candidate(candidates, &count,
                (WaterfrontLight) {
                    .id = lamp->id,
                    .position = lamp->lens,
                    .direction = { 0.0f, -1.0f, 0.0f },
                    .color = { 255, 202, 116, 255 },
                    .radius = 18.0f,
                    .intensity = 1.0f,
                    .inner_cone_cos = -1.0f,
                    .outer_cone_cos = -1.0f,
                },
                LIGHT_LAMP);
        }
        for (int car = 0; !frame->player_active && car < WATERFRONT_CAR_COUNT; ++car) {
            const WaterfrontCarState *st = &frame->cars[car];
            if (st->street != street || st->body.scale.x <= 0.0f) {
                continue;
            }
            for (int side = 0; side < 2; ++side) {
                add_light_candidate(candidates, &count,
                    (WaterfrontLight) {
                        .id = st->id + side,
                        .position = st->lenses[1][side],
                        .direction = st->headlight_direction,
                        .color = { 255, 233, 174, 255 },
                        .radius = 18.0f,
                        .intensity = 1.25f,
                        .inner_cone_cos = 0.90f,
                        .outer_cone_cos = 0.72f,
                    },
                    LIGHT_HEADLIGHT);
            }
        }
    }
    BoatVec3 lenses[32];
    int fixtures = gather_dusk_fixtures(frame, lenses, 32);
    for (int i = 0; i < fixtures; ++i) {
        add_light_candidate(candidates, &count,
            (WaterfrontLight) {
                .id = GPU_SDL_QUAY_LIGHT_ID + i,
                .position = lenses[i],
                .direction = { 0.0f, -1.0f, 0.0f },
                .color = QUAY_LIGHT_COLOR,
                .radius = 16.0f,
                .intensity = 1.2f * frame->lighting.window_light,
                .inner_cone_cos = -1.0f,
                .outer_cone_cos = -1.0f,
            },
            LIGHT_LAMP);
    }
    return count;
}

static bool fallback_light_was_selected(const GpuSdlScene *scene, int id)
{
    for (int i = 0; i < scene->fallback_light_count; ++i) {
        if (scene->fallback_light_ids[i] == id) {
            return true;
        }
    }
    return false;
}

static int select_fallback_class(const GpuSdlScene *scene, const LightCandidate *candidates,
    int candidate_count, const WaterfrontSceneFrame *frame, LightKind kind,
    LightCandidate *selected, int capacity)
{
    if (capacity <= 0) {
        return 0;
    }
    BoatVec3 cam_pos = frame->camera.position;
    BoatVec3 cam_tgt = frame->camera.target;
    BoatVec3 view_dir = boat_vec3_norm(boat_vec3_sub(cam_tgt, cam_pos));
    int selected_count = 0;
    for (int i = 0; i < candidate_count; ++i) {
        LightCandidate cur = candidates[i];
        if (cur.kind != kind) {
            continue;
        }
        BoatVec3 from_cam = boat_vec3_sub(cur.light.position, cam_pos);
        if (boat_vec3_dot(from_cam, view_dir) < -cur.light.radius) {
            continue;
        }
        BoatVec3 to_tgt = boat_vec3_sub(cur.light.position, cam_tgt);
        cur.score = boat_vec3_dot(to_tgt, to_tgt);
        if (fallback_light_was_selected(scene, cur.light.id)) {
            cur.score *= 0.35f;
        }
        int slot = selected_count;
        while (slot > 0 && cur.score < selected[slot - 1].score) {
            if (slot < capacity) {
                selected[slot] = selected[slot - 1];
            }
            --slot;
        }
        if (slot < capacity) {
            selected[slot] = cur;
            if (selected_count < capacity) {
                ++selected_count;
            }
        }
    }
    return selected_count;
}

static void prepare_lights(GpuSdlScene *scene, const WaterfrontSceneFrame *frame)
{
    static LightCandidate candidates[GPU_SDL_LIGHT_CANDIDATES];
    int candidate_count = (!scene->lighting_enabled || frame->boating_basin || frame->map_only)
        ? 0
        : gather_lights(scene, frame, candidates);
    scene->light_clusters_active = false;
    scene->light_rows = 0;

    if (!scene->light_clusters_enabled || !scene->light_clusters || !scene->light_texels
        || !scene->light_clusters_tex) {
        LightCandidate selected[GPU_SDL_MAX_FALLBACK_LIGHTS];
        int n = select_fallback_class(
            scene, candidates, candidate_count, frame, LIGHT_CRANE, selected, 3);
        n += select_fallback_class(
            scene, candidates, candidate_count, frame, LIGHT_SHOP, &selected[n], 1);
        n += select_fallback_class(scene, candidates, candidate_count, frame, LIGHT_LAMP,
            &selected[n], GPU_SDL_MAX_FALLBACK_LIGHTS - n - 3);
        n += select_fallback_class(scene, candidates, candidate_count, frame, LIGHT_HEADLIGHT,
            &selected[n], GPU_SDL_MAX_FALLBACK_LIGHTS - n);
        scene->fallback_light_count = n;
        for (int i = 0; i < n; ++i) {
            scene->fallback_light_ids[i] = selected[i].light.id;
            scene->fallback_lights[i] = selected[i].light;
        }
        return;
    }

    WaterfrontLightClusters *clusters = scene->light_clusters;
    waterfront_lights_begin(clusters);
    for (int i = 0; i < candidate_count; ++i) {
        waterfront_lights_add(clusters, candidates[i].light);
    }
    waterfront_lights_build(clusters);
    scene->light_rows = waterfront_lights_pack(clusters, scene->light_texels);
    scene->light_clusters_active = true;
    scene->fallback_light_count = 0;
}

// ---------------------------------------------------------------------------
// Mesh / texture resolution and dynamic copy-pass helpers
// ---------------------------------------------------------------------------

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
    case MESH_PROPS:
        return scene->props_mesh;
    case MESH_CORNER_OPAQUE:
        return scene->corner_opaque;
    case MESH_CORNER_EMISSIVE:
        return scene->corner_emissive;
    case MESH_CORNER_QUAY:
        return scene->corner_quay;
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
        size_t tile_idx = (size_t)(rel / TILE_MESH_STRIDE);
        uint32_t kind = rel % TILE_MESH_STRIDE;
        if (tile_idx < scene->tile_count) {
            switch (kind) {
            case 0:
                return scene->tiles[tile_idx].city;
            case 1:
                return scene->tiles[tile_idx].facades;
            case 2:
                return scene->tiles[tile_idx].roofs;
            case 3:
                return scene->tiles[tile_idx].quay;
            case 4:
                return scene->tiles[tile_idx].windows;
            default:
                break;
            }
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

static bool batch_add_boat(GpuSdlInstanceBatch *batch, GpuSdlPassKind pass_kind, Transform3D hull,
    Transform3D cabin, Transform3D engine, unsigned int skin, uint32_t flag_mesh_id, bool has_flag,
    const WaterfrontPlayerParticle *particles, int particle_count, BoatColor tint, bool emissive)
{
    unsigned int idx = boat_skin_index(skin);
    if (!gpu_sdl_batch_add_pass(
            batch, MESH_PLAYER_HULL_BASE + idx, TEX_WHITE, true, pass_kind, hull, tint, emissive)
        || !gpu_sdl_batch_add_pass(batch, MESH_PLAYER_CABIN_BASE + idx, TEX_WHITE, true, pass_kind,
            cabin, tint, emissive)) {
        return false;
    }
    if (boat_skin_outboards(idx)) {
        for (int side = -1; side <= 1; side += 2) {
            Transform3D pose = boat_skin_outboard_pose(hull, engine, side);
            if (!gpu_sdl_batch_add_pass(batch, MESH_PLAYER_ENGINE_BASE + idx, TEX_WHITE, true,
                    pass_kind, pose, tint, emissive)) {
                return false;
            }
        }
    }
    if (has_flag) {
        if (!gpu_sdl_batch_add_matrix_pass(batch, flag_mesh_id, TEX_WHITE, true, pass_kind,
                boat_mat4_identity(), tint, emissive)) {
            return false;
        }
    }
    for (int i = 0; i < particle_count; ++i) {
        if (!gpu_sdl_batch_add_pass(batch, MESH_UNIT_CUBE, TEX_WHITE, true, pass_kind,
                particles[i].transform, particles[i].color, false)) {
            return false;
        }
    }
    return true;
}

static bool build_scene_batch(GpuSdlScene *scene, GpuSdlInstanceBatch *batch,
    const WaterfrontSceneFrame *frame, const Mesh3D *water_mesh, BoatMat4 cull_vp, bool shadow_pass,
    GpuSdlSceneStats *stats)
{
    gpu_sdl_batch_reset(batch);
    BoatMat4 identity = boat_mat4_identity();

    // 1. Static map scenery (back-face culled, frustum-culled per tile in main pass).
    if (!frame->boating_basin && scene->has_scenery) {
        for (size_t t = 0; t < scene->tile_count; ++t) {
            const GpuSdlMapTile *tile = &scene->tiles[t];
            if (!tile->city && !tile->facades && !tile->roofs && !tile->quay && !tile->windows) {
                continue;
            }
            if (!shadow_pass && !gpu_sdl_box_in_view(cull_vp, tile->bounds)) {
                if (stats) {
                    stats->tiles_culled++;
                }
                continue;
            }
            if (!shadow_pass && stats) {
                stats->tiles_drawn++;
            }
            uint32_t base_id = MESH_DYNAMIC_TILE_BASE + (uint32_t)(t * TILE_MESH_STRIDE);
            if (tile->city
                && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 0, TEX_WHITE, false,
                    GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
                return false;
            }
            if (tile->facades
                && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 1, TEX_WHITE, false,
                    shadow_pass ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_FACADE, identity,
                    WHITE_COLOR, false)) {
                return false;
            }
            if (tile->roofs
                && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 2, TEX_ROOF, false,
                    GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
                return false;
            }
            if (tile->quay
                && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 3, TEX_WHITE, false,
                    shadow_pass ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_GROUND, identity,
                    WHITE_COLOR, false)) {
                return false;
            }
            if (!shadow_pass && tile->windows
                && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 4, TEX_WHITE, false,
                    GPU_SDL_PASS_WINDOW, identity, WHITE_COLOR, true)) {
                return false;
            }
        }
        if (scene->corner_quay
            && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CORNER_QUAY, TEX_WHITE, false,
                shadow_pass ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_GROUND, identity, WHITE_COLOR,
                false)) {
            return false;
        }
        if (scene->corner_opaque
            && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CORNER_OPAQUE, TEX_WHITE, false,
                GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
            return false;
        }
        if (!shadow_pass && scene->corner_emissive
            && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CORNER_EMISSIVE, TEX_WHITE, false,
                GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, true)) {
            return false;
        }
        if (scene->crane
            && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CRANE, TEX_WHITE, false,
                GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
            return false;
        }
        if (scene->river_scenery && frame->bridge.scale.x > 0.0f) {
            if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, false, frame->bridge,
                    frame->bridge_color, false)) {
                return false;
            }
        }
        if (!shadow_pass && scene->river_scenery) {
            static const BoatVec3 crane_lens_pos[3] = {
                { -42.0f, 75.0f, -5.0f },
                { 5.0f, 75.0f, -5.0f },
                { 40.0f, 75.0f, -5.0f },
            };
            static const BoatColor crane_lens_col[3] = {
                { 255, 114, 62, 255 },
                { 122, 145, 255, 255 },
                { 255, 86, 44, 255 },
            };
            for (int i = 0; i < 3; ++i) {
                Transform3D t = {
                    .position
                    = crane_point(crane_lens_pos[i].x, crane_lens_pos[i].y, crane_lens_pos[i].z),
                    .scale = { i == 1 ? 0.95f : 1.15f, 0.4f, 0.65f },
                };
                if (!gpu_sdl_batch_add(
                        batch, MESH_UNIT_CUBE, TEX_WHITE, true, t, crane_lens_col[i], true)) {
                    return false;
                }
            }
        }
    }

    // 2. Water mesh placeholder (main pass only; full waterfront_water ports in RE3.3b).
    if (!shadow_pass && water_mesh && water_mesh->triangle_count > 0
        && scene->water_mesh->index_count > 0) {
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
        if (shadow_pass && frame->scenery[i].emissive) {
            continue;
        }
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, !frame->boating_basin,
                frame->scenery[i].transform, frame->scenery[i].color, frame->scenery[i].emissive)) {
            return false;
        }
    }

    // 4. Harbor & traffic (when not in the bare basin).
    if (!frame->boating_basin) {
        if (!frame->map_only || frame->harbor.berth_count > 0) {
            if (!shadow_pass) {
                BoatVec3 dusk_lenses[32];
                int nfix = gather_dusk_fixtures(frame, dusk_lenses, 32);
                for (int i = 0; i < nfix; ++i) {
                    Transform3D lt = {
                        .position = dusk_lenses[i],
                        .scale = { 0.7f, 0.32f, 0.7f },
                    };
                    if (!gpu_sdl_batch_add(
                            batch, MESH_UNIT_CUBE, TEX_WHITE, true, lt, QUAY_LIGHT_COLOR, true)) {
                        return false;
                    }
                }
            }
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
        if (!shadow_pass) {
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
        }
        if (tr->lift && scene->lift_span) {
            if (!gpu_sdl_batch_add(
                    batch, MESH_LIFT_SPAN, TEX_WHITE, true, tr->lift_pose, WHITE_COLOR, false)) {
                return false;
            }
        }
        if (!shadow_pass) {
            for (int i = 0; i < tr->wake_count && i < WATERFRONT_TRAFFIC_WAKE_CAPACITY; ++i) {
                if (!gpu_sdl_batch_add(batch, MESH_UNIT_PLANE, TEX_WHITE, true, tr->wakes[i].pose,
                        tr->wakes[i].color, true)) {
                    return false;
                }
            }
        }
    }

    // 5. Gulls grouped by part.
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

    // 6. Street lamps and cars (poles/bodies cast shadows; lenses only in main pass).
    for (int i = 0; i < frame->lamp_count && i < WATERFRONT_MAX_LAMPS; ++i) {
        const WaterfrontLampState *lamp = &frame->lamps[i];
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, lamp->pole,
                (BoatColor) { 58, 66, 79, 255 }, false)) {
            return false;
        }
        if (!shadow_pass
            && !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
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
            if (!shadow_pass) {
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
    }

    // 7. Player, rival, and ghost boats (ghost never enters shadow pass).
    if (frame->player_active) {
        const WaterfrontPlayerState *p = &frame->player;
        if (!frame->hide_player) {
            if (!batch_add_boat(batch, GPU_SDL_PASS_STANDARD, p->hull, p->cabin, p->engine, p->skin,
                    MESH_PLAYER_FLAG, scene->player_flag->index_count > 0, p->particles,
                    p->particle_count, WHITE_COLOR, false)) {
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
            if (!batch_add_boat(batch, GPU_SDL_PASS_STANDARD, r->hull, r->cabin, r->engine, r->skin,
                    MESH_RIVAL_FLAG_BASE + (uint32_t)i, scene->rival_flags[i]->index_count > 0,
                    r->particles, r->particle_count, WHITE_COLOR, false)) {
                return false;
            }
        }
    }
    if (!shadow_pass && frame->ghost_opacity > 0.0f) {
        if (!batch_add_boat(batch, GPU_SDL_PASS_GHOST, frame->ghost_hull, frame->ghost_cabin,
                frame->ghost_engine, frame->ghost_skin, MESH_GHOST_FLAG,
                scene->ghost_flag->index_count > 0, NULL, 0, WHITE_COLOR, true)) {
            return false;
        }
    }

    // 8. Optional work-harbour props mesh.
    if (!shadow_pass && scene->props_mesh && scene->props_mesh->index_count > 0) {
        if (!gpu_sdl_batch_add_matrix(
                batch, MESH_PROPS, TEX_WHITE, true, identity, WHITE_COLOR, false)) {
            return false;
        }
    }
    return true;
}

static bool ensure_instance_storage(GpuSdlDevice *dev, SDL_GPUBuffer **buf, uint32_t *buf_bytes,
    SDL_GPUTransferBuffer **tb, uint32_t *tb_bytes, uint32_t bytes)
{
    if (bytes > *buf_bytes) {
        uint32_t cap = *buf_bytes ? *buf_bytes : 16384u;
        while (cap < bytes) {
            if (cap > UINT32_MAX / 2u) {
                cap = bytes;
                break;
            }
            cap *= 2u;
        }
        SDL_GPUBufferCreateInfo binfo = { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = cap };
        SDL_GPUBuffer *nb = SDL_CreateGPUBuffer(dev->gpu, &binfo);
        if (!nb) {
            gpu_sdl_device_set_error(dev, "create instance vertex buffer");
            return false;
        }
        if (*buf) {
            SDL_ReleaseGPUBuffer(dev->gpu, *buf);
        }
        *buf = nb;
        *buf_bytes = cap;
    }
    if (bytes > *tb_bytes) {
        uint32_t cap = *tb_bytes ? *tb_bytes : 16384u;
        while (cap < bytes) {
            if (cap > UINT32_MAX / 2u) {
                cap = bytes;
                break;
            }
            cap *= 2u;
        }
        SDL_GPUTransferBufferCreateInfo tinfo
            = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = cap };
        SDL_GPUTransferBuffer *nt = SDL_CreateGPUTransferBuffer(dev->gpu, &tinfo);
        if (!nt) {
            gpu_sdl_device_set_error(dev, "create instance transfer buffer");
            return false;
        }
        if (*tb) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, *tb);
        }
        *tb = nt;
        *tb_bytes = cap;
    }
    return true;
}

static bool upload_instance_batch(GpuSdlDevice *dev, SDL_GPUCopyPass *copy,
    const GpuSdlInstanceBatch *batch, SDL_GPUBuffer **buf, uint32_t *buf_bytes,
    SDL_GPUTransferBuffer **tb, uint32_t *tb_bytes)
{
    if (batch->instance_count == 0) {
        return true;
    }
    uint64_t bytes64 = (uint64_t)batch->instance_count * sizeof(GpuSdlInstance);
    if (bytes64 > UINT32_MAX
        || !ensure_instance_storage(dev, buf, buf_bytes, tb, tb_bytes, (uint32_t)bytes64)) {
        return false;
    }
    uint32_t bytes = (uint32_t)bytes64;
    void *mapped = SDL_MapGPUTransferBuffer(dev->gpu, *tb, true);
    if (!mapped) {
        gpu_sdl_device_set_error(dev, "map instance transfer buffer");
        return false;
    }
    memcpy(mapped, batch->instances, bytes);
    SDL_UnmapGPUTransferBuffer(dev->gpu, *tb);
    SDL_UploadToGPUBuffer(copy,
        &(SDL_GPUTransferBufferLocation) { .transfer_buffer = *tb, .offset = 0 },
        &(SDL_GPUBufferRegion) { .buffer = *buf, .offset = 0, .size = bytes }, true);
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

    return (SkyFsUniforms) {
        .sky_forward_grad = { forward.x, forward.y, forward.z, l->sky_gradient },
        .sky_right_scale_x = { right.x, right.y, right.z, tan_half * aspect },
        .sky_up_scale_y = { up.x, up.y, up.z, tan_half },
        .sky_eye_cloud_off_x = { cam->position.x, cam->position.y, cam->position.z, cloud_off.x },
        .sky_horizon_cloud_off_y
        = { l->sky_horizon.x, l->sky_horizon.y, l->sky_horizon.z, cloud_off.y },
        .sky_zenith_halo_strength
        = { l->sky_zenith.x, l->sky_zenith.y, l->sky_zenith.z, l->halo_strength },
        .sun_direction_halo_radius
        = { l->sun_direction.x, l->sun_direction.y, l->sun_direction.z, l->halo_radius },
        .sun_halo_disc_strength = { l->sun_halo.x, l->sun_halo.y, l->sun_halo.z, l->disc_strength },
        .sun_disc_glow_strength = { l->sun_disc.x, l->sun_disc.y, l->sun_disc.z, l->glow_strength },
        .horizon_glow_moon_halo_str
        = { l->horizon_glow.x, l->horizon_glow.y, l->horizon_glow.z, l->moon_halo_strength },
        .cloud_underside_moon_rad
        = { l->cloud_underside.x, l->cloud_underside.y, l->cloud_underside.z, l->moon_halo_radius },
        .cloud_rim_moon_disc_str
        = { l->cloud_rim.x, l->cloud_rim.y, l->cloud_rim.z, l->moon_disc_strength },
        .moon_direction_pad = { l->moon_direction.x, l->moon_direction.y, l->moon_direction.z, 0 },
        .moon_halo_pad = { l->moon_halo.x, l->moon_halo.y, l->moon_halo.z, 0 },
        .moon_disc_pad = { l->moon_disc.x, l->moon_disc.y, l->moon_disc.z, 0 },
        .squall_area = { frame->squall.centre.x, frame->squall.centre.y, frame->squall.radius,
            frame->squall.grown },
        .squall_height_pad = { frame->squall.base, frame->squall.top, 0.0f, 0.0f },
    };
}

static CityFrameUniforms build_city_frame_uniforms(const GpuSdlScene *scene,
    const WaterfrontSceneFrame *frame, BoatMat4 near_light_vp, BoatMat4 far_light_vp,
    bool shadows_active, bool far_shadows_active, bool reflection_pass)
{
    CityFrameUniforms u = { 0 };
    const WaterfrontLighting *l = &frame->lighting;
    BoatVec3 light_dir = waterfront_lighting_light_direction(l);
    float occ = scene->ambient_occlusion_enabled ? GPU_SDL_AMBIENT_OCCLUSION : 0.0f;

    u.ambient_color_occ[0] = l->ambient.x;
    u.ambient_color_occ[1] = l->ambient.y;
    u.ambient_color_occ[2] = l->ambient.z;
    u.ambient_color_occ[3] = occ;

    u.directional_color_intensity[0] = l->direct.x;
    u.directional_color_intensity[1] = l->direct.y;
    u.directional_color_intensity[2] = l->direct.z;
    u.directional_color_intensity[3] = l->direct_intensity;

    u.directional_direction_shadows[0] = light_dir.x;
    u.directional_direction_shadows[1] = light_dir.y;
    u.directional_direction_shadows[2] = light_dir.z;
    u.directional_direction_shadows[3] = shadows_active ? 1.0f : 0.0f;

    gpu_sdl_mat4_pack_column_major(near_light_vp, u.light_view_projection);
    gpu_sdl_mat4_pack_column_major(far_light_vp, u.far_light_view_projection);

    u.far_shadow_atmo_refl[0] = far_shadows_active ? 1.0f : 0.0f;
    u.far_shadow_atmo_refl[1] = GPU_SDL_FAR_SHADOW_COVERAGE / (float)GPU_SDL_FAR_SHADOW_MAP_SIZE;
    u.far_shadow_atmo_refl[2] = scene->atmosphere_enabled ? 1.0f : 0.0f;
    u.far_shadow_atmo_refl[3] = reflection_pass ? 1.0f : 0.0f;

    u.camera_position_fog_start[0] = frame->camera.position.x;
    u.camera_position_fog_start[1] = frame->camera.position.y;
    u.camera_position_fog_start[2] = frame->camera.position.z;
    u.camera_position_fog_start[3] = l->fog_start;

    u.fog_color_fog_end[0] = l->fog.x;
    u.fog_color_fog_end[1] = l->fog.y;
    u.fog_color_fog_end[2] = l->fog.z;
    u.fog_color_fog_end[3] = l->fog_end;

    float emissive_gain = scene->emissive_hdr ? (1.0f + 0.35f * l->window_light) : 1.0f;
    float ghost_scale = fmaxf(1.0f, (float)scene->device->logical_width / 320.0f);
    u.fog_emissive_ghost_win_light[0] = l->fog_opacity;
    u.fog_emissive_ghost_win_light[1] = emissive_gain;
    u.fog_emissive_ghost_win_light[2] = ghost_scale;
    u.fog_emissive_ghost_win_light[3] = l->window_light;

    int win_minute = waterfront_window_minute(l);
    u.window_lit_minute[0] = l->window_lit.x;
    u.window_lit_minute[1] = l->window_lit.y;
    u.window_lit_minute[2] = l->window_lit.z;
    u.window_lit_minute[3] = (float)win_minute;

    u.window_dark_mask[0] = l->window_dark.x;
    u.window_dark_mask[1] = l->window_dark.y;
    u.window_dark_mask[2] = l->window_dark.z;
    u.window_dark_mask[3] = scene->facade_data_tex != NULL ? 1.0f : 0.0f;

    for (unsigned i = 0; i < BUILDING_PROFILE_COUNT && i < 4u; ++i) {
        u.window_mean[i] = building_window_lit_share(i, win_minute);
    }

    BoatVec3 anchor = frame->player_active ? frame->camera.target : frame->camera.position;
    u.window_anchor_range_local_cnt[0] = anchor.x;
    u.window_anchor_range_local_cnt[1] = anchor.z;
    // With facadeData active and no near quad cell expansion, range 0 renders the procedural
    // window mask cleanly at all distances.
    u.window_anchor_range_local_cnt[2] = 0.0f;
    u.window_anchor_range_local_cnt[3]
        = scene->lighting_enabled ? (float)scene->fallback_light_count : 0.0f;

    u.light_cluster_layout[0] = WATERFRONT_LIGHT_CELL;
    u.light_cluster_layout[1] = (float)WATERFRONT_LIGHT_GRID;
    u.light_cluster_layout[2] = (float)WATERFRONT_LIGHT_SLOT_BASE;
    u.light_cluster_layout[3] = (float)WATERFRONT_LIGHT_INDEX_BASE;

    int cluster_mode = !scene->lighting_enabled ? 0
        : !scene->light_clusters_active         ? 0
        : scene->light_cluster_reference        ? 2
                                                : 1;
    u.light_cluster_params[0] = cluster_mode;
    u.light_cluster_params[1]
        = scene->light_clusters_active ? scene->light_clusters->light_count : 0;

    if (cluster_mode == 0 && scene->lighting_enabled) {
        for (int i = 0; i < scene->fallback_light_count && i < GPU_SDL_MAX_FALLBACK_LIGHTS; ++i) {
            const WaterfrontLight *lt = &scene->fallback_lights[i];
            u.local_light_pos_radius[i][0] = lt->position.x;
            u.local_light_pos_radius[i][1] = lt->position.y;
            u.local_light_pos_radius[i][2] = lt->position.z;
            u.local_light_pos_radius[i][3] = lt->radius;
            u.local_light_color_intensity[i][0] = (float)lt->color.r / 255.0f;
            u.local_light_color_intensity[i][1] = (float)lt->color.g / 255.0f;
            u.local_light_color_intensity[i][2] = (float)lt->color.b / 255.0f;
            u.local_light_color_intensity[i][3] = lt->intensity;
            u.local_light_direction[i][0] = lt->direction.x;
            u.local_light_direction[i][1] = lt->direction.y;
            u.local_light_direction[i][2] = lt->direction.z;
            u.local_light_cone[i][0] = lt->inner_cone_cos;
            u.local_light_cone[i][1] = lt->outer_cone_cos;
        }
    }
    return u;
}

static bool run_shadow_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    SDL_GPUTexture *shadow_tex, BoatMat4 light_vp, GpuSdlSceneStats *stats)
{
    SDL_GPUDepthStencilTargetInfo depth_target = {
        .texture = shadow_tex,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, NULL, 0, &depth_target);
    if (!pass) {
        gpu_sdl_device_set_error(scene->device, "begin shadow render pass");
        return false;
    }

    if (scene->shadow_batch.run_count > 0 && scene->shadow_instance_buffer) {
        ShadowVsUniforms svs;
        gpu_sdl_mat4_pack_column_major(light_vp, svs.light_view_projection);
        SDL_PushGPUVertexUniformData(cmd, 0, &svs, sizeof(svs));

        SDL_GPUGraphicsPipeline *active_pipe = NULL;
        for (uint32_t i = 0; i < scene->shadow_batch.run_count; ++i) {
            const GpuSdlBatchRun *run = &scene->shadow_batch.runs[i];
            const GpuSdlMesh *mesh = resolve_mesh(scene, run->mesh_id);
            if (!mesh || !mesh->vertex_buffer || !mesh->index_buffer || mesh->index_count == 0
                || run->instance_count == 0) {
                continue;
            }
            SDL_GPUGraphicsPipeline *want_pipe = run->double_sided
                ? scene->shadow_cull_none_pipeline
                : scene->shadow_cull_back_pipeline;
            if (want_pipe != active_pipe) {
                SDL_BindGPUGraphicsPipeline(pass, want_pipe);
                active_pipe = want_pipe;
            }
            SDL_GPUBufferBinding vbufs[2] = {
                { .buffer = mesh->vertex_buffer, .offset = 0 },
                { .buffer = scene->shadow_instance_buffer,
                    .offset = run->first_instance * (Uint32)sizeof(GpuSdlInstance) },
            };
            SDL_BindGPUVertexBuffers(pass, 0, vbufs, 2);
            SDL_BindGPUIndexBuffer(pass,
                &(SDL_GPUBufferBinding) { .buffer = mesh->index_buffer, .offset = 0 },
                SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, run->instance_count, 0, 0, 0);
            stats->shadow_draw_calls++;
            stats->shadow_triangles += (mesh->index_count / 3u) * run->instance_count;
        }
    }
    SDL_EndGPURenderPass(pass);
    return true;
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

    bool shadows_active = scene->shadows_enabled && scene->near_shadow_tex != NULL
        && scene->shadow_cull_back_pipeline != NULL && scene->shadow_cull_none_pipeline != NULL;
    bool far_shadows_active
        = shadows_active && frame->player_active && scene->far_shadow_tex != NULL;
    BoatVec3 light_dir = waterfront_lighting_light_direction(&frame->lighting);
    BoatMat4 near_light_vp = boat_mat4_identity();
    BoatMat4 far_light_vp = boat_mat4_identity();
    if (shadows_active) {
        float near_cov = frame->player_active ? 96.0f : 500.0f;
        near_light_vp = gpu_sdl_shadow_view_projection(
            frame->camera.target, light_dir, near_cov, GPU_SDL_SHADOW_MAP_SIZE, 600.0f);
        if (far_shadows_active) {
            far_light_vp = gpu_sdl_shadow_view_projection(frame->camera.target, light_dir,
                GPU_SDL_FAR_SHADOW_COVERAGE, GPU_SDL_FAR_SHADOW_MAP_SIZE, 1000.0f);
        }
    }

    // Prepare clustered or 32-light fallback before the copy pass.
    prepare_lights(scene, frame);

    // Single copy pass before all render passes: dynamic meshes, lightClusters texture, instances.
    SDL_GPUTransferBuffer *transient[BOAT_SCENE_BERTHS + WATERFRONT_RIVALS + 8];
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
    if (copy_ok && scene->pending_props && scene->pending_props->triangle_count > 0) {
        GpuSdlPackedMesh packed_props = { 0 };
        copy_ok = gpu_sdl_pack_mesh3d(
            scene->pending_props, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed_props);
        if (copy_ok) {
            SDL_GPUTransferBuffer *tb = NULL;
            copy_ok = transient_count < transient_cap
                && gpu_sdl_mesh_upload_in_copy_pass(
                    dev, copy, scene->props_mesh, &packed_props, &tb);
            gpu_sdl_packed_mesh_free(&packed_props);
            if (copy_ok && tb) {
                transient[transient_count++] = tb;
            }
        }
    } else if (scene->props_mesh) {
        scene->props_mesh->index_count = 0;
        scene->props_mesh->vertex_count = 0;
    }

    if (copy_ok && scene->light_clusters_active && scene->light_rows > 0) {
        SDL_GPUTransferBuffer *ltb = NULL;
        copy_ok = transient_count < transient_cap
            && gpu_sdl_texture_upload_rgba32f_rows_in_copy_pass(
                dev, copy, scene->light_clusters_tex, scene->light_texels, scene->light_rows, &ltb);
        if (copy_ok && ltb) {
            transient[transient_count++] = ltb;
        }
    }

    if (copy_ok) {
        copy_ok = build_scene_batch(scene, &scene->batch, frame, water_mesh, vp, false, &stats);
    }
    if (copy_ok && shadows_active) {
        copy_ok = build_scene_batch(
            scene, &scene->shadow_batch, frame, NULL, near_light_vp, true, NULL);
    }
    if (copy_ok) {
        copy_ok = upload_instance_batch(dev, copy, &scene->batch, &scene->instance_buffer,
            &scene->instance_buffer_bytes, &scene->instance_transfer,
            &scene->instance_transfer_bytes);
    }
    if (copy_ok && shadows_active) {
        copy_ok = upload_instance_batch(dev, copy, &scene->shadow_batch,
            &scene->shadow_instance_buffer, &scene->shadow_instance_buffer_bytes,
            &scene->shadow_instance_transfer, &scene->shadow_instance_transfer_bytes);
    }

    SDL_EndGPUCopyPass(copy);
    for (int i = 0; i < transient_count; ++i) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, transient[i]);
    }
    if (!copy_ok) {
        return false;
    }

    // Shadow render passes (near 1024x1024, plus far 512x512 when player active).
    if (shadows_active) {
        if (!run_shadow_pass(scene, cmd, scene->near_shadow_tex, near_light_vp, &stats)) {
            return false;
        }
        if (far_shadows_active) {
            if (!run_shadow_pass(scene, cmd, scene->far_shadow_tex, far_light_vp, &stats)) {
                return false;
            }
        }
    }

    // Main 3D render pass onto offscreen logical color + depth targets.
    SDL_GPUColorTargetInfo color_target = {
        .texture = dev->color_target,
        .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },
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

    // 1. Ray-cast sky backdrop (depth test disabled).
    SkyFsUniforms sky_u = build_sky_uniforms(frame, aspect);
    SDL_PushGPUFragmentUniformData(cmd, 0, &sky_u, sizeof(sky_u));
    SDL_GPUBufferBinding quad_bind = { .buffer = dev->quad_buffer, .offset = 0 };
    SDL_GPUTextureSamplerBinding sky_tex_bind = {
        .texture = scene->sky_mask_tex->texture,
        .sampler = dev->nearest_clamp,
    };
    SDL_BindGPUGraphicsPipeline(pass, scene->sky_pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, &sky_tex_bind, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    stats.draw_calls++;
    stats.triangles += 2;

    // 2. Batched 3D city/actors/facades/ground/windows/ghost pass.
    if (scene->batch.run_count > 0 && scene->instance_buffer) {
        CityFrameUniforms frame_u = build_city_frame_uniforms(
            scene, frame, near_light_vp, far_light_vp, shadows_active, far_shadows_active, false);
        SDL_PushGPUFragmentUniformData(cmd, 0, &frame_u, sizeof(frame_u));

        CityVsUniforms vs_u = { 0 };
        gpu_sdl_mat4_pack_column_major(vp, vs_u.view_projection);

        SDL_GPUTexture *near_sh
            = scene->near_shadow_tex ? scene->near_shadow_tex : scene->white_tex->texture;
        SDL_GPUTexture *far_sh = scene->far_shadow_tex ? scene->far_shadow_tex : near_sh;
        SDL_GPUTexture *dummy_f = scene->dummy_rgba32f_tex ? scene->dummy_rgba32f_tex->texture
                                                           : scene->white_tex->texture;
        SDL_GPUTexture *facade_t
            = scene->facade_data_tex ? scene->facade_data_tex->texture : dummy_f;
        SDL_GPUTexture *light_t
            = scene->light_clusters_tex ? scene->light_clusters_tex->texture : dummy_f;

        SDL_GPUGraphicsPipeline *active_pipe = NULL;
        int active_pass_kind = -1;
        for (uint32_t i = 0; i < scene->batch.run_count; ++i) {
            const GpuSdlBatchRun *run = &scene->batch.runs[i];
            const GpuSdlMesh *mesh = resolve_mesh(scene, run->mesh_id);
            if (!mesh || !mesh->vertex_buffer || !mesh->index_buffer || mesh->index_count == 0
                || run->instance_count == 0) {
                continue;
            }
            SDL_GPUGraphicsPipeline *want_pipe = run->double_sided ? scene->city_cull_none_pipeline
                                                                   : scene->city_cull_back_pipeline;
            if (want_pipe != active_pipe) {
                SDL_BindGPUGraphicsPipeline(pass, want_pipe);
                active_pipe = want_pipe;
            }
            if ((int)run->pass_kind != active_pass_kind) {
                vs_u.facade_pass = run->pass_kind == GPU_SDL_PASS_FACADE ? 1 : 0;
                SDL_PushGPUVertexUniformData(cmd, 0, &vs_u, sizeof(vs_u));
                CityDrawUniforms draw_u = {
                    .ground_pass = run->pass_kind == GPU_SDL_PASS_GROUND ? 1 : 0,
                    .facade_pass = run->pass_kind == GPU_SDL_PASS_FACADE ? 1 : 0,
                    .window_pass = run->pass_kind == GPU_SDL_PASS_WINDOW ? 1 : 0,
                    .ghost_opacity
                    = run->pass_kind == GPU_SDL_PASS_GHOST ? frame->ghost_opacity : 0.0f,
                };
                SDL_PushGPUFragmentUniformData(cmd, 1, &draw_u, sizeof(draw_u));
                active_pass_kind = (int)run->pass_kind;
            }

            const GpuSdlTexture *tex = resolve_texture(scene, run->texture_id);
            SDL_GPUTextureSamplerBinding tex_binds[5] = {
                { .texture = tex->texture,
                    .sampler = tex->repeat ? dev->nearest_repeat : dev->nearest_clamp },
                { .texture = near_sh, .sampler = dev->nearest_clamp },
                { .texture = far_sh, .sampler = dev->nearest_clamp },
                { .texture = facade_t, .sampler = dev->nearest_clamp },
                { .texture = light_t, .sampler = dev->nearest_clamp },
            };
            SDL_BindGPUFragmentSamplers(pass, 0, tex_binds, 5);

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
            stats.triangles += (mesh->index_count / 3u) * run->instance_count;
        }
    }

    // 3. Optional overcast storm tint quad (matches boat_gpu.c).
    if (scene->overcast > 0.0f && scene->overcast_pipeline) {
        OvercastVsUniforms ovs = { .uv_transform = { 1.0f, 0.0f, 1.0f, 0.0f } };
        BoatColor storm = BOAT_VIEW_STORM_LIGHT;
        OvercastFsUniforms ofs = {
            .tint = { (float)storm.r / 255.0f, (float)storm.g / 255.0f, (float)storm.b / 255.0f,
                scene->overcast },
        };
        SDL_PushGPUVertexUniformData(cmd, 0, &ovs, sizeof(ovs));
        SDL_PushGPUFragmentUniformData(cmd, 0, &ofs, sizeof(ofs));
        SDL_GPUTextureSamplerBinding white_bind = {
            .texture = scene->white_tex->texture,
            .sampler = dev->nearest_clamp,
        };
        SDL_BindGPUGraphicsPipeline(pass, scene->overcast_pipeline);
        SDL_BindGPUVertexBuffers(pass, 0, &quad_bind, 1);
        SDL_BindGPUFragmentSamplers(pass, 0, &white_bind, 1);
        SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
        stats.draw_calls++;
        stats.triangles += 2;
    }

    SDL_EndGPURenderPass(pass);

    stats.local_lights = scene->light_clusters_active ? (uint32_t)scene->light_clusters->light_count
                                                      : (uint32_t)scene->fallback_light_count;
    stats.facade_records = scene->facade_record_count;
    stats.light_clusters_active = scene->light_clusters_active;
    stats.far_shadows_active = far_shadows_active;

    if (out_stats) {
        *out_stats = stats;
    }
    return true;
}
