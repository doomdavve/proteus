#include "render/gpu_sdl_scene.h"

#include "core/boat_math.h"
#include "core/waterfront_upstream.h"
#include "render/boat_skin.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_scene_internal.h"
#include "render/gpu_sdl_shaders_gen.h"

#include <math.h>
#include <stdlib.h>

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
    SDL_GPUColorTargetDescription hdr_color_desc
        = { .format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT };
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
            .enable_depth_clip = true,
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
    if (dev->info.rgba16f_supported) {
        SDL_GPUGraphicsPipelineCreateInfo sky_hdr_pipe = sky_pipe;
        sky_hdr_pipe.target_info.color_target_descriptions = &hdr_color_desc;
        scene->sky_hdr_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &sky_hdr_pipe);
    }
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
    if (dev->info.rgba16f_supported) {
        SDL_GPUColorTargetDescription hdr_blend_desc = blend_desc;
        hdr_blend_desc.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
        SDL_GPUGraphicsPipelineCreateInfo ov_hdr_pipe = ov_pipe;
        ov_hdr_pipe.target_info.color_target_descriptions = &hdr_blend_desc;
        scene->overcast_hdr_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &ov_hdr_pipe);
    }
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
                .enable_depth_clip = true,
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
            .enable_depth_clip = true,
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

    if (dev->info.rgba16f_supported) {
        SDL_GPUGraphicsPipelineCreateInfo mesh_hdr_pipe = mesh_pipe;
        mesh_hdr_pipe.target_info.color_target_descriptions = &hdr_color_desc;
        mesh_hdr_pipe.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
        scene->city_cull_back_hdr_pipeline
            = SDL_CreateGPUGraphicsPipeline(dev->gpu, &mesh_hdr_pipe);
        mesh_hdr_pipe.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        scene->city_cull_none_hdr_pipeline
            = SDL_CreateGPUGraphicsPipeline(dev->gpu, &mesh_hdr_pipe);
    }

    SDL_ReleaseGPUShader(dev->gpu, city_vs);
    SDL_ReleaseGPUShader(dev->gpu, city_fs);
    if (!scene->city_cull_back_pipeline || !scene->city_cull_none_pipeline) {
        gpu_sdl_device_set_error(dev, "create city pipelines");
        return false;
    }

    // 5. Full waterfront water pipeline (classic + Nordic, single vertex buffer).
    SDL_GPUShader *water_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_WATER_VERT);
    SDL_GPUShader *water_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_WATER_FRAG);
    if (!water_vs || !water_fs) {
        if (water_vs) {
            SDL_ReleaseGPUShader(dev->gpu, water_vs);
        }
        if (water_fs) {
            SDL_ReleaseGPUShader(dev->gpu, water_fs);
        }
        return false;
    }
    static const SDL_GPUVertexBufferDescription water_vb = {
        .slot = 0,
        .pitch = sizeof(GpuSdlVertex),
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    SDL_GPUGraphicsPipelineCreateInfo water_pipe = {
        .vertex_shader = water_vs,
        .fragment_shader = water_fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &water_vb,
            .num_vertex_buffers = 1,
            .vertex_attributes = mesh_attrs,
            .num_vertex_attributes = 4,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {
            .fill_mode = SDL_GPU_FILLMODE_FILL,
            .cull_mode = SDL_GPU_CULLMODE_NONE,
            .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
            .enable_depth_clip = true,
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
    scene->water_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &water_pipe);
    if (dev->info.rgba16f_supported) {
        SDL_GPUGraphicsPipelineCreateInfo water_hdr_pipe = water_pipe;
        water_hdr_pipe.target_info.color_target_descriptions = &hdr_color_desc;
        scene->water_hdr_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &water_hdr_pipe);
    }
    SDL_ReleaseGPUShader(dev->gpu, water_vs);
    SDL_ReleaseGPUShader(dev->gpu, water_fs);
    if (!scene->water_pipeline) {
        gpu_sdl_device_set_error(dev, "create water pipeline");
        return false;
    }

    // 6. HDR bloom + WaterfrontGrade post-processing pipelines (post.vert / post.frag).
    SDL_GPUShader *post_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_POST_VERT);
    SDL_GPUShader *post_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_POST_FRAG);
    if (!post_vs || !post_fs) {
        if (post_vs) {
            SDL_ReleaseGPUShader(dev->gpu, post_vs);
        }
        if (post_fs) {
            SDL_ReleaseGPUShader(dev->gpu, post_fs);
        }
        return false;
    }
    SDL_GPUGraphicsPipelineCreateInfo post_pipe = {
        .vertex_shader = post_vs,
        .fragment_shader = post_fs,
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
            .enable_depth_clip = true,
        },
        .multisample_state = { .sample_count = SDL_GPU_SAMPLECOUNT_1 },
        .target_info = {
            .color_target_descriptions = &color_desc,
            .num_color_targets = 1,
            .has_depth_stencil_target = false,
        },
    };
    scene->post_ldr_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &post_pipe);
    if (dev->info.rgba16f_supported) {
        SDL_GPUGraphicsPipelineCreateInfo post_hdr_pipe = post_pipe;
        post_hdr_pipe.target_info.color_target_descriptions = &hdr_color_desc;
        scene->post_hdr_replace_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &post_hdr_pipe);

        SDL_GPUColorTargetDescription hdr_add_desc = {
            .format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
            .blend_state = {
                .enable_blend = true,
                .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .color_blend_op = SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            },
        };
        post_hdr_pipe.target_info.color_target_descriptions = &hdr_add_desc;
        scene->post_hdr_add_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &post_hdr_pipe);
    }
    SDL_ReleaseGPUShader(dev->gpu, post_vs);
    SDL_ReleaseGPUShader(dev->gpu, post_fs);
    if (!scene->post_ldr_pipeline) {
        gpu_sdl_device_set_error(dev, "create post composite pipeline");
        return false;
    }

    // 7. 4x4 AA box-average downsample pipeline (downsample.vert / downsample.frag).
    SDL_GPUShader *ds_vs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_DOWNSAMPLE_VERT);
    SDL_GPUShader *ds_fs = gpu_sdl_create_shader_bundle(dev, GPU_SDL_SHADER_DOWNSAMPLE_FRAG);
    if (!ds_vs || !ds_fs) {
        if (ds_vs) {
            SDL_ReleaseGPUShader(dev->gpu, ds_vs);
        }
        if (ds_fs) {
            SDL_ReleaseGPUShader(dev->gpu, ds_fs);
        }
        return false;
    }
    SDL_GPUGraphicsPipelineCreateInfo ds_pipe = post_pipe;
    ds_pipe.vertex_shader = ds_vs;
    ds_pipe.fragment_shader = ds_fs;
    scene->downsample_pipeline = SDL_CreateGPUGraphicsPipeline(dev->gpu, &ds_pipe);
    SDL_ReleaseGPUShader(dev->gpu, ds_vs);
    SDL_ReleaseGPUShader(dev->gpu, ds_fs);
    if (!scene->downsample_pipeline) {
        gpu_sdl_device_set_error(dev, "create 4x4 AA downsample pipeline");
        return false;
    }

    scene->hdr_pipelines_ready = dev->info.rgba16f_supported && scene->sky_hdr_pipeline != NULL
        && scene->city_cull_back_hdr_pipeline != NULL && scene->city_cull_none_hdr_pipeline != NULL
        && scene->water_hdr_pipeline != NULL && scene->overcast_hdr_pipeline != NULL
        && scene->post_hdr_replace_pipeline != NULL && scene->post_hdr_add_pipeline != NULL
        && scene->post_ldr_pipeline != NULL;
    return true;
}

static bool upload_shared_assets(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;

    scene->white_tex = gpu_sdl_texture_create_white(dev);
    BoatImage cloud_mask = waterfront_sky_cloud_mask();
    scene->sky_mask_tex = gpu_sdl_texture_upload_image(dev, &cloud_mask, false);
    scene->default_nordic_tex = gpu_sdl_scene_create_default_nordic_tile(dev);
    if (!scene->white_tex || !scene->sky_mask_tex || !scene->default_nordic_tex) {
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

    BoatVec3 corners[4] = {
        { -BOAT_BASIN_HALF_X, 0.0f, -BOAT_BASIN_HALF_Z },
        { -BOAT_BASIN_HALF_X, 0.0f, BOAT_BASIN_HALF_Z },
        { BOAT_BASIN_HALF_X, 0.0f, BOAT_BASIN_HALF_Z },
        { BOAT_BASIN_HALF_X, 0.0f, -BOAT_BASIN_HALF_Z },
    };
    const BoatColor basin_color = { 67, 151, 180, 255 };
    Triangle3D halves[2] = { { { 0, 1, 2 }, basin_color }, { { 0, 2, 3 }, basin_color } };
    const Mesh3D basin = { corners, halves, 2 };
    scene->basin_water = gpu_sdl_mesh_upload_mesh3d(dev, &basin, NULL, 0, GPU_SDL_NORMAL_FLAT);
    if (!scene->basin_water) {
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
    scene->detail_enabled = true;
    scene->shadows_enabled = true;
    scene->atmosphere_enabled = true;
    scene->lighting_enabled = true;
    scene->light_clusters_enabled = true;
    scene->ambient_occlusion_enabled = true;
    scene->reflections_enabled = true;
    scene->scene_depth_enabled = true;
    scene->water_atlas_enabled = true;
    scene->far_water_enabled = true;
    scene->wake_stamp_enabled = true;
    scene->water_history_enabled = true;
    scene->grade = waterfront_grade(WATERFRONT_DAYLIGHT_DAY);

    if (!gpu_sdl_scene_create_shadow_targets(scene)
        || !gpu_sdl_scene_create_reflection_targets(
            scene, GPU_SDL_REFLECTION_WIDTH, GPU_SDL_REFLECTION_HEIGHT)
        || !create_scene_pipelines(scene) || !upload_shared_assets(scene)) {
        gpu_sdl_scene_destroy(scene);
        return NULL;
    }

    scene->wake_stamp = gpu_sdl_wake_stamp_create(
        device, GPU_SDL_WAKE_STAMP_SIZE, GPU_SDL_WAKE_STAMP_SPACING, scene->force_rgba8_fallback);
    if (!scene->wake_stamp) {
        gpu_sdl_scene_destroy(scene);
        return NULL;
    }
    bool float_ok = gpu_sdl_wake_stamp_float_blending_supported(scene->wake_stamp);
    scene->water_history
        = gpu_sdl_water_history_create(device, float_ok, scene->force_rgba8_fallback);
    if (!scene->water_history) {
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
    gpu_sdl_scene_clear_bound_scenery(scene);
    for (int phase = 0; phase < SCENE_PHASE_COUNT; ++phase) {
        gpu_sdl_batch_destroy(&scene->batches[phase]);
    }
    waterfront_harbor_models_destroy(&scene->harbor_models);
    gpu_sdl_water_history_destroy(scene->water_history);
    gpu_sdl_wake_stamp_destroy(scene->wake_stamp);
    free(scene->light_clusters);
    free(scene->light_texels);

    if (dev && dev->gpu) {
        gpu_sdl_scene_destroy_aa_targets(scene);
        gpu_sdl_scene_destroy_ldr_post_target(scene);
        gpu_sdl_scene_destroy_hdr_targets(scene);
        if (scene->instance_buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, scene->instance_buffer);
        }
        if (scene->instance_transfer) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, scene->instance_transfer);
        }
        if (scene->reflection_color_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, scene->reflection_color_tex);
        }
        if (scene->reflection_depth_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, scene->reflection_depth_tex);
        }
        if (scene->near_shadow_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, scene->near_shadow_tex);
        }
        if (scene->far_shadow_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, scene->far_shadow_tex);
        }
        if (scene->downsample_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->downsample_pipeline);
        }
        if (scene->post_ldr_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->post_ldr_pipeline);
        }
        if (scene->post_hdr_add_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->post_hdr_add_pipeline);
        }
        if (scene->post_hdr_replace_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->post_hdr_replace_pipeline);
        }
        if (scene->overcast_hdr_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->overcast_hdr_pipeline);
        }
        if (scene->water_hdr_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->water_hdr_pipeline);
        }
        if (scene->city_cull_none_hdr_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->city_cull_none_hdr_pipeline);
        }
        if (scene->city_cull_back_hdr_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->city_cull_back_hdr_pipeline);
        }
        if (scene->sky_hdr_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->sky_hdr_pipeline);
        }
        if (scene->overcast_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->overcast_pipeline);
        }
        if (scene->water_pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(dev->gpu, scene->water_pipeline);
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

    gpu_sdl_texture_destroy(dev, scene->custom_nordic_tex);
    gpu_sdl_texture_destroy(dev, scene->default_nordic_tex);
    gpu_sdl_texture_destroy(dev, scene->light_clusters_tex);
    gpu_sdl_texture_destroy(dev, scene->roof_tex);
    gpu_sdl_texture_destroy(dev, scene->sky_mask_tex);
    gpu_sdl_texture_destroy(dev, scene->dummy_rgba32f_tex);
    gpu_sdl_texture_destroy(dev, scene->white_tex);

    gpu_sdl_mesh_destroy(dev, scene->basin_water);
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

void gpu_sdl_scene_set_detail_enabled(GpuSdlScene *scene, bool enabled)
{
    if (scene) {
        scene->detail_enabled = enabled;
    }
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

void gpu_sdl_scene_set_water_revision(GpuSdlScene *scene, uint64_t revision)
{
    if (scene) {
        scene->water_revision = revision;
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

static void setup_scene_views(const GpuSdlScene *scene, GpuSdlScenePasses *passes)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    const GpuSdlRenderTarget *target = passes->target;
    passes->aspect = (float)target->width / (float)target->height;
    passes->vp = gpu_sdl_mat4_view_projection(frame->camera, passes->aspect);

    passes->shadows_active = scene->shadows_enabled && scene->near_shadow_tex != NULL
        && scene->shadow_cull_back_pipeline != NULL && scene->shadow_cull_none_pipeline != NULL;
    passes->far_shadows_active
        = passes->shadows_active && frame->player_active && scene->far_shadow_tex != NULL;
    passes->reflections_active = scene->reflections_enabled && scene->reflection_color_tex != NULL
        && scene->reflection_depth_tex != NULL;
    passes->scene_depth_active = scene->scene_depth_enabled && target->scene_depth_tex != NULL;
    passes->nordic_active = scene->nordic_enabled && frame->player_active
        && (scene->custom_nordic_tex != NULL || scene->default_nordic_tex != NULL);

    BoatVec3 light_dir = waterfront_lighting_light_direction(&frame->lighting);
    passes->near_light_vp = boat_mat4_identity();
    passes->far_light_vp = boat_mat4_identity();
    if (passes->shadows_active) {
        float near_cov = frame->player_active ? 96.0f : 500.0f;
        passes->near_light_vp = gpu_sdl_shadow_view_projection(
            frame->camera.target, light_dir, near_cov, GPU_SDL_SHADOW_MAP_SIZE, 600.0f);
        if (passes->far_shadows_active) {
            passes->far_light_vp = gpu_sdl_shadow_view_projection(frame->camera.target, light_dir,
                GPU_SDL_FAR_SHADOW_COVERAGE, GPU_SDL_FAR_SHADOW_MAP_SIZE, 1000.0f);
        }
    }

    passes->refl_cam = gpu_sdl_reflection_camera(frame->camera);
    passes->refl_vp = passes->reflections_active
        ? gpu_sdl_mat4_view_projection(passes->refl_cam, passes->aspect)
        : boat_mat4_identity();
}

// Upload all dynamic data in a single copy pass before recording any draws.
static bool upload_scene(GpuSdlScene *scene, GpuSdlScenePasses *passes, const Mesh3D *water_mesh,
    GpuSdlSceneStats *stats)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    const GpuSdlRenderTarget *target = passes->target;
    if (!gpu_sdl_scene_select_detail(scene, frame,
            (float)target->height / fmaxf(1.0f, target->detail_scale),
            passes->refl_cam.vertical_fov, stats)) {
        return false;
    }

    // Prepare clustered/fallback lights and wake-stamp records before the copy pass.
    gpu_sdl_scene_prepare_lights(scene, frame);

    BoatWater water = frame->player_water;
    passes->has_object_wakes
        = frame->player_active && (water.objects != NULL || water.traffic_objects != NULL);
    if (scene->wake_stamp) {
        BoatVec2 centre = { frame->player.hull.position.x, frame->player.hull.position.z };
        gpu_sdl_wake_stamp_prepare(scene->wake_stamp, centre,
            passes->has_object_wakes ? water.objects : NULL,
            passes->has_object_wakes ? water.traffic_objects : NULL, scene->wake_stamp_enabled);
    }

    return gpu_sdl_scene_prepare_and_upload_frame(scene, passes->cmd, frame, water_mesh, passes->vp,
        passes->refl_vp, passes->near_light_vp, passes->far_light_vp, passes->reflections_active,
        passes->shadows_active, passes->far_shadows_active, passes->has_object_wakes,
        target->emissive_hdr, passes->batch_offsets, stats);
}

static bool render_offscreen_passes(
    GpuSdlScene *scene, GpuSdlScenePasses *passes, GpuSdlSceneStats *stats)
{
    if (!gpu_sdl_scene_advance_water_sim(scene, passes->cmd, passes->frame,
            passes->has_object_wakes, &passes->history_active, stats)) {
        return false;
    }

    if (passes->shadows_active) {
        if (!gpu_sdl_scene_run_shadow_pass(scene, passes->cmd, scene->near_shadow_tex,
                passes->near_light_vp, SCENE_PHASE_SHADOW,
                passes->batch_offsets[SCENE_PHASE_SHADOW], stats)) {
            return false;
        }
        if (passes->far_shadows_active) {
            if (!gpu_sdl_scene_run_shadow_pass(scene, passes->cmd, scene->far_shadow_tex,
                    passes->far_light_vp, SCENE_PHASE_FAR_SHADOW,
                    passes->batch_offsets[SCENE_PHASE_FAR_SHADOW], stats)) {
                return false;
            }
        }
    }

    if (passes->reflections_active) {
        if (!gpu_sdl_scene_run_reflection_pass(scene, passes->cmd, passes->frame, &passes->refl_cam,
                passes->refl_vp, passes->aspect, passes->near_light_vp, passes->far_light_vp,
                passes->shadows_active, passes->far_shadows_active,
                passes->batch_offsets[SCENE_PHASE_REFLECTION], stats)) {
            return false;
        }
    }

    return true;
}

// Store both attachments so the water pass can resume after the depth copy.
static bool render_opaque_pass(GpuSdlScene *scene, const GpuSdlScenePasses *passes,
    const CityFrameUniforms *city, GpuSdlSceneStats *stats)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    const GpuSdlRenderTarget *target = passes->target;
    SDL_GPUCommandBuffer *cmd = passes->cmd;
    SDL_GPUColorTargetInfo color_clear = {
        .texture = target->color_tex,
        .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPUDepthStencilTargetInfo depth_clear = {
        .texture = target->depth_tex,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &color_clear, 1, &depth_clear);
    if (!pass) {
        gpu_sdl_device_set_error(scene->device, "begin opaque main render pass");
        return false;
    }

    gpu_sdl_scene_draw_sky(scene, pass, cmd, &frame->camera, frame, passes->aspect, target->is_hdr,
        &stats->draw_calls, &stats->triangles);
    gpu_sdl_scene_draw_city_batch(scene, pass, cmd, &scene->batches[SCENE_PHASE_OPAQUE],
        passes->batch_offsets[SCENE_PHASE_OPAQUE], passes->vp, city, frame, false, target->is_hdr,
        &stats->draw_calls, &stats->instances, &stats->triangles);
    SDL_EndGPURenderPass(pass);
    return true;
}

static bool render_water_and_overlay_pass(GpuSdlScene *scene, const GpuSdlScenePasses *passes,
    const CityFrameUniforms *city, GpuSdlSceneStats *stats)
{
    const WaterfrontSceneFrame *frame = passes->frame;
    const GpuSdlRenderTarget *target = passes->target;
    SDL_GPUCommandBuffer *cmd = passes->cmd;
    SDL_GPUColorTargetInfo color_load = {
        .texture = target->color_tex,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPUDepthStencilTargetInfo depth_load = {
        .texture = target->depth_tex,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &color_load, 1, &depth_load);
    if (!pass) {
        gpu_sdl_device_set_error(scene->device, "begin water/post-water main render pass");
        return false;
    }

    gpu_sdl_scene_draw_water(scene, pass, passes, stats);
    gpu_sdl_scene_draw_city_batch(scene, pass, cmd, &scene->batches[SCENE_PHASE_POST_WATER],
        passes->batch_offsets[SCENE_PHASE_POST_WATER], passes->vp, city, frame, false,
        target->is_hdr, &stats->draw_calls, &stats->instances, &stats->triangles);
    gpu_sdl_scene_draw_overcast(scene, pass, cmd, target->is_hdr, stats);
    SDL_EndGPURenderPass(pass);
    return true;
}

static void finish_scene_stats(
    const GpuSdlScene *scene, const GpuSdlScenePasses *passes, GpuSdlSceneStats *stats)
{
    stats->local_lights = scene->light_clusters_active
        ? (uint32_t)scene->light_clusters->light_count
        : (uint32_t)scene->fallback_light_count;
    stats->facade_records = scene->facade_record_count;
    stats->light_clusters_active = scene->light_clusters_active;
    stats->far_shadows_active = passes->far_shadows_active;
    stats->reflections_active = passes->reflections_active;
    stats->scene_depth_active = passes->scene_depth_active;
    stats->nordic_active = passes->nordic_active;
    stats->wake_stamp_float_blending = scene->wake_stamp
        ? gpu_sdl_wake_stamp_float_blending_supported(scene->wake_stamp)
        : false;
    stats->wake_stamp_rgba16f
        = scene->wake_stamp ? gpu_sdl_wake_stamp_is_rgba16f(scene->wake_stamp) : false;
    stats->water_history_rgba16f
        = scene->water_history ? gpu_sdl_water_history_is_rgba16f(scene->water_history) : false;
}

bool gpu_sdl_scene_render_target(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, const GpuSdlRenderTarget *target, GpuSdlSceneStats *out_stats)
{
    GpuSdlSceneStats stats = { 0 };
    if (!scene || !scene->device || !scene->device->frame_cmd || !frame || !target
        || !target->color_tex || !target->depth_tex || target->width <= 0 || target->height <= 0) {
        return false;
    }

    GpuSdlScenePasses passes
        = { .cmd = scene->device->frame_cmd, .frame = frame, .target = target };
    setup_scene_views(scene, &passes);
    if (!upload_scene(scene, &passes, water_mesh, &stats)
        || !render_offscreen_passes(scene, &passes, &stats)) {
        return false;
    }

    CityFrameUniforms city = gpu_sdl_scene_build_city_frame_uniforms(scene, frame,
        frame->camera.position, passes.near_light_vp, passes.far_light_vp, passes.shadows_active,
        passes.far_shadows_active, false, target->emissive_hdr, target->width);
    if (!render_opaque_pass(scene, &passes, &city, &stats)) {
        return false;
    }

    const GpuSdlMesh *flat = frame->boating_basin ? scene->basin_water : scene->map_water;
    if (flat && flat->index_count > 0) {
        passes.flat_water = flat;
    }
    if (water_mesh && water_mesh->triangle_count > 0 && scene->water_mesh
        && scene->water_mesh->index_count > 0) {
        passes.near_water = scene->water_mesh;
    }
    if (!gpu_sdl_scene_copy_scene_depth(scene, &passes)
        || !render_water_and_overlay_pass(scene, &passes, &city, &stats)) {
        return false;
    }

    finish_scene_stats(scene, &passes, &stats);
    if (out_stats) {
        *out_stats = stats;
    }
    return true;
}

bool gpu_sdl_scene_render(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, GpuSdlSceneStats *out_stats)
{
    if (!scene || !scene->device || !scene->device->frame_cmd || !frame) {
        return false;
    }
    GpuSdlDevice *dev = scene->device;
    SDL_GPUCommandBuffer *cmd = dev->frame_cmd;
    int lw = dev->logical_width;
    int lh = dev->logical_height;

    GpuSdlRenderModeResolved mode = gpu_sdl_scene_resolve_mode(scene);
    bool use_aa = mode.aa_active && gpu_sdl_scene_ensure_aa_targets(scene, lw, lh);
    bool use_hdr = !use_aa && mode.hdr_active && gpu_sdl_scene_ensure_hdr_targets(scene, lw, lh);
    bool rgba8_hdr_fallback = !use_aa && scene->hdr_requested && !use_hdr;
    bool use_ldr_grade = rgba8_hdr_fallback && !waterfront_grade_neutral(&scene->grade)
        && scene->post_ldr_pipeline != NULL && gpu_sdl_scene_ensure_ldr_post_target(scene, lw, lh);

    GpuSdlRenderTarget target = {
        .color_tex = dev->color_target,
        .depth_tex = dev->depth_target,
        .scene_depth_tex = dev->scene_depth,
        .width = lw,
        .height = lh,
        .is_hdr = false,
        .emissive_hdr = !scene->hdr_requested && !use_aa && scene->emissive_hdr,
        .detail_scale = 1.0f,
    };
    if (use_aa) {
        target.color_tex = scene->aa_color_tex;
        target.depth_tex = scene->aa_depth_tex;
        target.scene_depth_tex = scene->aa_scene_depth_tex;
        target.width = scene->aa_width;
        target.height = scene->aa_height;
        target.is_hdr = false;
        target.emissive_hdr = false;
        target.detail_scale = (float)GPU_SDL_AA_SCALE;
    } else if (use_hdr) {
        target.color_tex = scene->hdr_color_tex;
        target.depth_tex = dev->depth_target;
        target.scene_depth_tex = dev->scene_depth;
        target.width = lw;
        target.height = lh;
        target.is_hdr = true;
        target.emissive_hdr = true;
        target.detail_scale = 1.0f;
    } else if (use_ldr_grade) {
        target.color_tex = scene->ldr_post_tex;
        target.depth_tex = dev->depth_target;
        target.scene_depth_tex = dev->scene_depth;
        target.width = lw;
        target.height = lh;
        target.is_hdr = false;
        target.emissive_hdr = false;
        target.detail_scale = 1.0f;
    }

    GpuSdlSceneStats stats = { 0 };
    if (!gpu_sdl_scene_render_target(scene, frame, water_mesh, &target, &stats)) {
        return false;
    }

    if (!gpu_sdl_scene_run_post_composite(scene, cmd, use_aa, use_hdr, use_ldr_grade, &stats)) {
        return false;
    }

    stats.hdr_active = use_hdr;
    stats.aa_active = use_aa;
    stats.rgba8_hdr_fallback = rgba8_hdr_fallback;
    if (out_stats) {
        *out_stats = stats;
    }
    return true;
}
