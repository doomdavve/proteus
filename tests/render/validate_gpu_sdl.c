/* Display-free unit tests for proteus_gpu_sdl math/packing/batching/shader-bundle/viewport,
 * plus opt-in --window [--screenshot <path.png>] live SDL_GPU / Metal verification. */
#include "core/boat.h"
#include "core/boat_location.h"
#include "core/boat_math.h"
#include "core/boat_wake_objects.h"
#include "core/boat_water.h"
#include "core/boat_world.h"
#include "platform/boat_image.h"
#include "platform/sdl_shell.h"
#include "render/boat_presentation.h"
#include "render/boat_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_rearview.h"
#include "render/gpu_sdl_scene.h"
#include "render/gpu_sdl_shaders_gen.h"
#include "render/gpu_sdl_wake_stamp.h"
#include "render/gpu_sdl_water_history.h"
#include "render/waterfront_grade.h"
#include "render/waterfront_lights.h"
#include "scenery/building_windows.h"
#include "wake_velocity/boat_gpu_timer.h"

#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);               \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

#define NEAR(a, b, eps) (fabsf((a) - (b)) <= (eps))

static void mul_mat4_vec4(BoatMat4 m, const float v[4], float out[4])
{
    out[0] = m.m0 * v[0] + m.m4 * v[1] + m.m8 * v[2] + m.m12 * v[3];
    out[1] = m.m1 * v[0] + m.m5 * v[1] + m.m9 * v[2] + m.m13 * v[3];
    out[2] = m.m2 * v[0] + m.m6 * v[1] + m.m10 * v[2] + m.m14 * v[3];
    out[3] = m.m3 * v[0] + m.m7 * v[1] + m.m11 * v[2] + m.m15 * v[3];
}

static int test_shader_bundle_metadata(void)
{
    CHECK(GPU_SDL_SHADER_COUNT == 22);
    CHECK(gpu_sdl_shader_blob(GPU_SDL_SHADER_COUNT) == NULL);

    static const struct {
        GpuSdlShaderId id;
        const char *name;
        GpuSdlShaderStageKind stage;
        uint32_t samplers;
        uint32_t uniforms;
    } expected[GPU_SDL_SHADER_COUNT] = {
        { GPU_SDL_SHADER_PRESENT_VERT, "present.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_PRESENT_FRAG, "present.frag", GPU_SDL_STAGE_FRAGMENT, 1u, 1u },
        { GPU_SDL_SHADER_SKY_VERT, "sky.vert", GPU_SDL_STAGE_VERTEX, 0u, 0u },
        { GPU_SDL_SHADER_SKY_FRAG, "sky.frag", GPU_SDL_STAGE_FRAGMENT, 1u, 1u },
        { GPU_SDL_SHADER_SHADOW_VERT, "shadow.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_SHADOW_FRAG, "shadow.frag", GPU_SDL_STAGE_FRAGMENT, 0u, 0u },
        { GPU_SDL_SHADER_CITY_VERT, "city.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_CITY_FRAG, "city.frag", GPU_SDL_STAGE_FRAGMENT, 5u, 2u },
        { GPU_SDL_SHADER_WATER_VERT, "water.vert", GPU_SDL_STAGE_VERTEX, 1u, 2u },
        { GPU_SDL_SHADER_WATER_FRAG, "water.frag", GPU_SDL_STAGE_FRAGMENT, 11u, 2u },
        { GPU_SDL_SHADER_WAKE_STAMP_VERT, "wake_stamp.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_WAKE_STAMP_FRAG, "wake_stamp.frag", GPU_SDL_STAGE_FRAGMENT, 2u, 1u },
        { GPU_SDL_SHADER_WATER_HISTORY_VERT, "water_history.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_WATER_HISTORY_FRAG, "water_history.frag", GPU_SDL_STAGE_FRAGMENT, 3u, 1u },
        { GPU_SDL_SHADER_POST_VERT, "post.vert", GPU_SDL_STAGE_VERTEX, 0u, 0u },
        { GPU_SDL_SHADER_POST_FRAG, "post.frag", GPU_SDL_STAGE_FRAGMENT, 2u, 1u },
        { GPU_SDL_SHADER_DOWNSAMPLE_VERT, "downsample.vert", GPU_SDL_STAGE_VERTEX, 0u, 0u },
        { GPU_SDL_SHADER_DOWNSAMPLE_FRAG, "downsample.frag", GPU_SDL_STAGE_FRAGMENT, 1u, 0u },
        { GPU_SDL_SHADER_CONSOLE_BLUR_VERT, "console_blur.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_CONSOLE_BLUR_FRAG, "console_blur.frag", GPU_SDL_STAGE_FRAGMENT, 1u, 1u },
        { GPU_SDL_SHADER_FIXTURE_VERT, "fixture.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_FIXTURE_FRAG, "fixture.frag", GPU_SDL_STAGE_FRAGMENT, 1u, 1u },
    };

    for (int i = 0; i < GPU_SDL_SHADER_COUNT; ++i) {
        const GpuSdlShaderBlob *blob = gpu_sdl_shader_blob(expected[i].id);
        CHECK(blob != NULL);
        CHECK(strcmp(blob->name, expected[i].name) == 0);
        CHECK(blob->stage == expected[i].stage);
        CHECK(strcmp(blob->msl_entrypoint, "main0") == 0);
        CHECK(strcmp(blob->spirv_entrypoint, "main") == 0);
        CHECK(strcmp(blob->dxil_entrypoint, "main") == 0);
        CHECK(blob->num_samplers == expected[i].samplers);
        CHECK(blob->num_uniform_buffers == expected[i].uniforms);
        CHECK(blob->num_storage_textures == 0u);
        CHECK(blob->num_storage_buffers == 0u);
        CHECK(blob->msl != NULL && blob->msl_size > 16u);
        CHECK(blob->spirv != NULL && blob->spirv_size >= 20u);
        CHECK(blob->dxil != NULL && blob->dxil_size >= 32u);
        // SPIR-V magic number (0x07230203 little-endian) and DXBC/DXIL magic ("DXBC").
        CHECK(blob->spirv[0] == 0x03 && blob->spirv[1] == 0x02 && blob->spirv[2] == 0x23
            && blob->spirv[3] == 0x07);
        CHECK(blob->dxil[0] == 'D' && blob->dxil[1] == 'X' && blob->dxil[2] == 'B'
            && blob->dxil[3] == 'C');
    }
    return 0;
}

static int test_perspective_and_view_math(void)
{
    const float near_p = 0.5f;
    const float far_p = 100.0f;
    BoatMat4 proj = gpu_sdl_mat4_perspective_zo(BOAT_PI * 0.5f, 1.6f, near_p, far_p);

    // Near plane (-near_p in RH view space) must map to Metal NDC z = 0.0.
    float p_near[4] = { 0.0f, 0.0f, -near_p, 1.0f };
    float c_near[4];
    mul_mat4_vec4(proj, p_near, c_near);
    CHECK(NEAR(c_near[3], near_p, 1e-5f));
    CHECK(NEAR(c_near[2] / c_near[3], 0.0f, 1e-5f));

    // Far plane (-far_p) must map to Metal NDC z = 1.0.
    float p_far[4] = { 0.0f, 0.0f, -far_p, 1.0f };
    float c_far[4];
    mul_mat4_vec4(proj, p_far, c_far);
    CHECK(NEAR(c_far[3], far_p, 1e-4f));
    CHECK(NEAR(c_far[2] / c_far[3], 1.0f, 1e-5f));

    // Harmonic midpoint -2*n*f/(n+f) must map to NDC z = 0.5.
    float mid_z = -(2.0f * near_p * far_p) / (near_p + far_p);
    float p_mid[4] = { 0.0f, 0.0f, mid_z, 1.0f };
    float c_mid[4];
    mul_mat4_vec4(proj, p_mid, c_mid);
    CHECK(NEAR(c_mid[2] / c_mid[3], 0.5f, 1e-4f));

    // Orthographic [0, 1] shadow projection: -near -> 0, -far -> 1, midpoint -> 0.5, corners +/-1.
    const float o_near = 0.25f;
    const float o_far = 1400.0f;
    BoatMat4 ortho = gpu_sdl_mat4_ortho_zo(-48.0f, 48.0f, -48.0f, 48.0f, o_near, o_far);
    float o_p0[4] = { -48.0f, -48.0f, -o_near, 1.0f };
    float o_p1[4] = { 48.0f, 48.0f, -o_far, 1.0f };
    float o_pm[4] = { 0.0f, 0.0f, -(o_near + o_far) * 0.5f, 1.0f };
    float o_c0[4], o_c1[4], o_cm[4];
    mul_mat4_vec4(ortho, o_p0, o_c0);
    mul_mat4_vec4(ortho, o_p1, o_c1);
    mul_mat4_vec4(ortho, o_pm, o_cm);
    CHECK(NEAR(o_c0[0], -1.0f, 1e-5f) && NEAR(o_c0[1], -1.0f, 1e-5f) && NEAR(o_c0[2], 0.0f, 1e-5f)
        && NEAR(o_c0[3], 1.0f, 1e-5f));
    CHECK(NEAR(o_c1[0], 1.0f, 1e-5f) && NEAR(o_c1[1], 1.0f, 1e-5f) && NEAR(o_c1[2], 1.0f, 1e-5f)
        && NEAR(o_c1[3], 1.0f, 1e-5f));
    CHECK(NEAR(o_cm[2], 0.5f, 1e-5f));

    // Directional shadow view-projection: target lands near XY origin and strictly inside [0, 1] Z;
    // a point closer to the sun has strictly smaller depth than target.
    BoatVec3 tgt = { 12.3f, 2.0f, -7.8f };
    BoatVec3 sun = boat_vec3_norm((BoatVec3) { 0.4f, 0.7f, -0.55f });
    BoatMat4 sh_vp = gpu_sdl_shadow_view_projection(tgt, sun, 96.0f, 1024, 600.0f);
    float sh_tgt[4] = { tgt.x, tgt.y, tgt.z, 1.0f };
    float sh_out[4];
    mul_mat4_vec4(sh_vp, sh_tgt, sh_out);
    CHECK(NEAR(sh_out[3], 1.0f, 1e-5f));
    CHECK(fabsf(sh_out[0]) < 0.05f && fabsf(sh_out[1]) < 0.05f);
    CHECK(sh_out[2] > 0.3f && sh_out[2] < 0.6f);

    BoatVec3 higher = boat_vec3_add(tgt, boat_vec3_scale(sun, 15.0f));
    float sh_hi[4] = { higher.x, higher.y, higher.z, 1.0f };
    float sh_hi_out[4];
    mul_mat4_vec4(sh_vp, sh_hi, sh_hi_out);
    CHECK(sh_hi_out[2] < sh_out[2]);

    // View matrix: eye -> origin, target -> (0, 0, -distance).
    View3D cam = {
        .position = { 3.0f, 4.0f, -10.0f },
        .target = { 3.0f, 4.0f, 0.0f },
        .up = { 0.0f, 1.0f, 0.0f },
        .vertical_fov = 1.0f,
        .near_plane = 0.5f,
        .far_plane = 200.0f,
    };
    BoatMat4 view = gpu_sdl_mat4_view(cam);
    BoatVec3 eye_v = boat_vec3_transform(cam.position, view);
    BoatVec3 tgt_v = boat_vec3_transform(cam.target, view);
    CHECK(NEAR(eye_v.x, 0.0f, 1e-5f) && NEAR(eye_v.y, 0.0f, 1e-5f) && NEAR(eye_v.z, 0.0f, 1e-5f));
    CHECK(NEAR(tgt_v.x, 0.0f, 1e-5f) && NEAR(tgt_v.y, 0.0f, 1e-5f) && NEAR(tgt_v.z, -10.0f, 1e-4f));

    // Column-major packing: translation sits in column 3 (indices 12..14).
    Transform3D tr = {
        .position = { 10.0f, -2.5f, 7.0f },
        .rotation = { 0.0f, 0.0f, 0.0f },
        .scale = { 2.0f, 4.0f, 0.5f },
    };
    BoatMat4 model = gpu_sdl_mat4_transform(tr);
    float col_major[16];
    gpu_sdl_mat4_pack_column_major(model, col_major);
    CHECK(NEAR(col_major[0], 2.0f, 1e-5f));
    CHECK(NEAR(col_major[5], 4.0f, 1e-5f));
    CHECK(NEAR(col_major[10], 0.5f, 1e-5f));
    CHECK(NEAR(col_major[12], 10.0f, 1e-5f));
    CHECK(NEAR(col_major[13], -2.5f, 1e-5f));
    CHECK(NEAR(col_major[14], 7.0f, 1e-5f));
    CHECK(NEAR(col_major[15], 1.0f, 1e-5f));

    // Inverse-transpose normal matrix for nonuniform scale (2, 4, 0.5) -> (0.5, 0.25, 2.0).
    float nmat[9];
    gpu_sdl_mat4_pack_normal3x3(model, nmat);
    CHECK(NEAR(nmat[0], 0.5f, 1e-5f));
    CHECK(NEAR(nmat[4], 0.25f, 1e-5f));
    CHECK(NEAR(nmat[8], 2.0f, 1e-5f));

    // Singular matrix falls back cleanly to identity.
    BoatMat4 singular = { 0 };
    gpu_sdl_mat4_pack_normal3x3(singular, nmat);
    CHECK(NEAR(nmat[0], 1.0f, 1e-5f) && NEAR(nmat[4], 1.0f, 1e-5f) && NEAR(nmat[8], 1.0f, 1e-5f));

    // Frustum culling in [0, 1] clip space.
    BoatMat4 vp = gpu_sdl_mat4_view_projection(cam, 1.6f);
    BoatBoundingBox visible = { { 2.0f, 3.0f, -2.0f }, { 4.0f, 5.0f, 2.0f } };
    BoatBoundingBox behind_near = { { 2.0f, 3.0f, -15.0f }, { 4.0f, 5.0f, -11.0f } };
    BoatBoundingBox beyond_far = { { 2.0f, 3.0f, 210.0f }, { 4.0f, 5.0f, 220.0f } };
    BoatBoundingBox off_side = { { 120.0f, 3.0f, -2.0f }, { 125.0f, 5.0f, 2.0f } };
    CHECK(gpu_sdl_box_in_view(vp, visible));
    CHECK(!gpu_sdl_box_in_view(vp, behind_near));
    CHECK(!gpu_sdl_box_in_view(vp, beyond_far));
    CHECK(!gpu_sdl_box_in_view(vp, off_side));
    return 0;
}

static int test_water_reflection_depth_and_domains(void)
{
    // 1. [0, 1] perspective depth linearization round-trip against gpu_sdl_mat4_perspective_zo.
    const float near_p = 0.15f;
    const float far_p = 1200.0f;
    BoatMat4 proj = gpu_sdl_mat4_perspective_zo(BOAT_PI / 3.0f, 1.6f, near_p, far_p);
    static const float distances[6] = { 0.15f, 1.0f, 5.5f, 42.0f, 350.0f, 1200.0f };
    for (int i = 0; i < 6; ++i) {
        float p[4] = { 0.0f, 0.0f, -distances[i], 1.0f };
        float c[4];
        mul_mat4_vec4(proj, p, c);
        float ndc_z = c[2] / c[3];
        CHECK(ndc_z >= -1e-5f && ndc_z <= 1.0f + 1e-5f);
        float recovered = gpu_sdl_linearize_depth_zo(ndc_z, near_p, far_p);
        CHECK(fabsf(recovered - distances[i]) <= fmaxf(1e-3f, distances[i] * 5e-4f));
    }

    // 2. Mirrored planar reflection camera + 20% FOV overscan + top-down UV orientation.
    View3D cam = {
        .position = { 4.0f, 6.0f, -18.0f },
        .target = { 4.0f, 1.5f, 0.0f },
        .up = { 0.0f, 1.0f, 0.0f },
        .vertical_fov = 0.9f,
        .near_plane = near_p,
        .far_plane = far_p,
    };
    View3D refl = gpu_sdl_reflection_camera(cam);
    CHECK(NEAR(refl.position.x, 4.0f, 1e-5f) && NEAR(refl.position.y, -6.0f, 1e-5f)
        && NEAR(refl.position.z, -18.0f, 1e-5f));
    CHECK(NEAR(refl.target.x, 4.0f, 1e-5f) && NEAR(refl.target.y, -1.5f, 1e-5f)
        && NEAR(refl.target.z, 0.0f, 1e-5f));
    CHECK(NEAR(refl.up.x, 0.0f, 1e-5f) && NEAR(refl.up.y, -1.0f, 1e-5f)
        && NEAR(refl.up.z, 0.0f, 1e-5f));
    CHECK(NEAR(tanf(refl.vertical_fov * 0.5f), tanf(cam.vertical_fov * 0.5f) * 1.2f, 1e-5f));

    // A tall building point above water (y = +12) projects to smaller ndc.y (larger top-down v)
    // than a water-level point at the same distance.
    BoatMat4 refl_vp = gpu_sdl_mat4_view_projection(refl, 1.6f);
    float p_water[4] = { 4.0f, 0.0f, 12.0f, 1.0f };
    float p_tower[4] = { 4.0f, 12.0f, 12.0f, 1.0f };
    float cw[4], ct[4];
    mul_mat4_vec4(refl_vp, p_water, cw);
    mul_mat4_vec4(refl_vp, p_tower, ct);
    CHECK(cw[3] > 0.0f && ct[3] > 0.0f);
    float vw = 0.5f - (cw[1] / cw[3]) * 0.5f;
    float vt = 0.5f - (ct[1] / ct[3]) * 0.5f;
    CHECK(vw > 0.0f && vw < 1.0f && vt > 0.0f && vt < 1.0f);
    CHECK(vt > vw);

    // 3. Wake-stamp world-anchored texel snapping (positive and negative coordinates).
    int sx0 = 0, sz0 = 0, sx1 = 0, sz1 = 0, sx2 = 0, sz2 = 0;
    gpu_sdl_wake_stamp_origin((BoatVec2) { 10.05f, -7.80f }, GPU_SDL_WAKE_STAMP_SIZE,
        GPU_SDL_WAKE_STAMP_SPACING, &sx0, &sz0);
    gpu_sdl_wake_stamp_origin((BoatVec2) { 10.20f, -7.95f }, GPU_SDL_WAKE_STAMP_SIZE,
        GPU_SDL_WAKE_STAMP_SPACING, &sx1, &sz1);
    gpu_sdl_wake_stamp_origin((BoatVec2) { 11.05f, -6.80f }, GPU_SDL_WAKE_STAMP_SIZE,
        GPU_SDL_WAKE_STAMP_SPACING, &sx2, &sz2);
    CHECK(sx0 == sx1 && sz0 == sz1);
    CHECK(sx2 - sx0 == 4 && sz2 - sz0 == 4);

    // 4. Water-history 16-texel block quantization and top-down shore-mask projection.
    int hx0 = 0, hz0 = 0, hx1 = 0, hz1 = 0, hx2 = 0, hz2 = 0;
    gpu_sdl_water_history_origin((BoatVec2) { 0.5f, -0.5f }, GPU_SDL_WATER_HISTORY_SIZE,
        GPU_SDL_WATER_HISTORY_SPACING, GPU_SDL_WATER_HISTORY_BLOCK, &hx0, &hz0);
    gpu_sdl_water_history_origin((BoatVec2) { 1.5f, -1.5f }, GPU_SDL_WATER_HISTORY_SIZE,
        GPU_SDL_WATER_HISTORY_SPACING, GPU_SDL_WATER_HISTORY_BLOCK, &hx1, &hz1);
    gpu_sdl_water_history_origin((BoatVec2) { 4.5f, 3.5f }, GPU_SDL_WATER_HISTORY_SIZE,
        GPU_SDL_WATER_HISTORY_SPACING, GPU_SDL_WATER_HISTORY_BLOCK, &hx2, &hz2);
    CHECK(hx0 == hx1 && hz0 == hz1);
    CHECK(hx2 - hx0 == GPU_SDL_WATER_HISTORY_BLOCK && hz2 - hz0 == GPU_SDL_WATER_HISTORY_BLOCK);

    BoatMat4 mask_vp = gpu_sdl_water_history_mask_vp(
        hx0, hz0, GPU_SDL_WATER_HISTORY_SIZE, GPU_SDL_WATER_HISTORY_SPACING);
    float extent = (float)GPU_SDL_WATER_HISTORY_SIZE * GPU_SDL_WATER_HISTORY_SPACING;
    float x0 = (float)hx0 * GPU_SDL_WATER_HISTORY_SPACING;
    float z0 = (float)hz0 * GPU_SDL_WATER_HISTORY_SPACING;
    float tl[4] = { x0, 0.0f, z0, 1.0f };
    float br[4] = { x0 + extent, 0.0f, z0 + extent, 1.0f };
    float mid[4] = { x0 + extent * 0.5f, 0.0f, z0 + extent * 0.5f, 1.0f };
    float ctl[4], cbr[4], cmid[4];
    mul_mat4_vec4(mask_vp, tl, ctl);
    mul_mat4_vec4(mask_vp, br, cbr);
    mul_mat4_vec4(mask_vp, mid, cmid);
    CHECK(NEAR(ctl[0], -1.0f, 1e-5f) && NEAR(ctl[1], 1.0f, 1e-5f) && NEAR(ctl[2], 0.5f, 1e-5f));
    CHECK(NEAR(cbr[0], 1.0f, 1e-5f) && NEAR(cbr[1], -1.0f, 1e-5f) && NEAR(cbr[2], 0.5f, 1e-5f));
    CHECK(NEAR(cmid[0], 0.0f, 1e-5f) && NEAR(cmid[1], 0.0f, 1e-5f) && NEAR(cmid[2], 0.5f, 1e-5f));
    return 0;
}

static int test_facade_and_light_packing(void)
{
    BoatSceneryWindowStyle styles[2] = {
        {
            .first_bay = 1.5f,
            .bay_pitch = 3.5f,
            .first_floor = 1.2f,
            .floor_pitch = 3.2f,
            .ground_width = 2.0f,
            .ground_height = 1.8f,
            .upper_width = 1.4f,
            .upper_height = 1.5f,
            .offset = 0.04f,
        },
        {
            .first_bay = 2.0f,
            .bay_pitch = 4.0f,
            .first_floor = 1.5f,
            .floor_pitch = 3.4f,
            .ground_width = 2.2f,
            .ground_height = 1.9f,
            .upper_width = 1.6f,
            .upper_height = 1.6f,
            .offset = 0.05f,
        },
    };
    BoatSceneryFacade facades[2] = {
        {
            .id_hash = 0x12345678u,
            .wall = 10,
            .index = 0,
            .bays = 6,
            .floors = 4,
            .style = 0,
            .profile = BUILDING_PROFILE_WORKPLACE,
        },
        {
            .id_hash = 0x9ABCDEF0u,
            .wall = 22,
            .index = 3,
            .bays = 8,
            .floors = 5,
            .style = 1,
            .profile = BUILDING_PROFILE_INDUSTRIAL,
        },
    };

    float *texels = NULL;
    int w = 0;
    int h = 0;
    CHECK(gpu_sdl_pack_facade_data(facades, 2, styles, 2, &texels, &w, &h));
    CHECK(texels != NULL && w == GPU_SDL_FACADE_TEX_WIDTH && h == 1);

    // Record 0 occupies texels 0..2 (floats 0..11).
    uint32_t seed0 = building_window_facade_seed(facades[0].id_hash, facades[0].index);
    CHECK(NEAR(texels[0], (float)(seed0 & 0xFFFFu), 1e-4f));
    CHECK(NEAR(texels[1], (float)(seed0 >> 16u), 1e-4f));
    CHECK(NEAR(texels[2], 6.0f, 1e-5f));
    CHECK((uint32_t)texels[3] == (4u | ((unsigned)BUILDING_PROFILE_WORKPLACE << 16u)));
    CHECK(NEAR(texels[4], 1.5f, 1e-5f) && NEAR(texels[5], 3.5f, 1e-5f));
    CHECK(NEAR(texels[8], 2.0f, 1e-5f) && NEAR(texels[11], 1.5f, 1e-5f));

    // Record 1 occupies texels 3..5 (floats 12..23).
    uint32_t seed1 = building_window_facade_seed(facades[1].id_hash, facades[1].index);
    CHECK(NEAR(texels[12], (float)(seed1 & 0xFFFFu), 1e-4f));
    CHECK(NEAR(texels[13], (float)(seed1 >> 16u), 1e-4f));
    CHECK(NEAR(texels[14], 8.0f, 1e-5f));
    CHECK((uint32_t)texels[15] == (5u | ((unsigned)BUILDING_PROFILE_INDUSTRIAL << 16u)));
    CHECK(NEAR(texels[16], 2.0f, 1e-5f) && NEAR(texels[23], 1.6f, 1e-5f));
    free(texels);

    // Light cluster packing round-trip at negative and positive world coordinates.
    WaterfrontLightClusters *clusters = calloc(1, sizeof(*clusters));
    float *ltex = calloc((size_t)WATERFRONT_LIGHT_TEXELS * 4u, sizeof(float));
    CHECK(clusters != NULL && ltex != NULL);
    waterfront_lights_begin(clusters);
    CHECK(waterfront_lights_add(clusters,
        (WaterfrontLight) {
            .id = 100,
            .position = { -12.0f, 4.0f, -20.0f },
            .direction = { 0.0f, -1.0f, 0.0f },
            .color = { 255, 200, 120, 255 },
            .radius = 16.0f,
            .intensity = 1.2f,
            .inner_cone_cos = -1.0f,
            .outer_cone_cos = -1.0f,
        }));
    waterfront_lights_build(clusters);
    int rows = waterfront_lights_pack(clusters, ltex);
    CHECK(rows > 0 && rows <= WATERFRONT_LIGHT_TEXTURE_HEIGHT);
    CHECK(NEAR(ltex[0], -12.0f, 1e-5f) && NEAR(ltex[3], 16.0f, 1e-5f));
    int slot = waterfront_lights_slot((BoatVec3) { -12.0f, 0.0f, -20.0f });
    const float *hdr = &ltex[(WATERFRONT_LIGHT_SLOT_BASE + slot) * 4];
    CHECK(hdr[1] >= 1.0f);
    free(clusters);
    free(ltex);
    return 0;
}

static int test_viewport_layout(void)
{
    GpuSdlViewportLayout exact = gpu_sdl_viewport_layout(320, 200, 960, 600);
    CHECK(exact.scale == 3);
    CHECK(NEAR(exact.viewport.x, 0.0f, 1e-5f) && NEAR(exact.viewport.y, 0.0f, 1e-5f));
    CHECK(NEAR(exact.viewport.width, 960.0f, 1e-5f) && NEAR(exact.viewport.height, 600.0f, 1e-5f));

    GpuSdlViewportLayout pillar = gpu_sdl_viewport_layout(320, 200, 1280, 720);
    CHECK(pillar.scale == 3);
    CHECK(
        NEAR(pillar.viewport.width, 960.0f, 1e-5f) && NEAR(pillar.viewport.height, 600.0f, 1e-5f));
    CHECK(NEAR(pillar.viewport.x, 160.0f, 1e-5f) && NEAR(pillar.viewport.y, 60.0f, 1e-5f));

    GpuSdlViewportLayout retina = gpu_sdl_viewport_layout(320, 200, 1920, 1200);
    CHECK(retina.scale == 6);
    CHECK(NEAR(retina.viewport.width, 1920.0f, 1e-5f)
        && NEAR(retina.viewport.height, 1200.0f, 1e-5f));

    GpuSdlViewportLayout tiny = gpu_sdl_viewport_layout(320, 200, 240, 180);
    CHECK(tiny.scale == 0);
    CHECK(NEAR(tiny.viewport.width, 240.0f, 1e-5f) && NEAR(tiny.viewport.height, 150.0f, 1e-5f));
    CHECK(NEAR(tiny.viewport.x, 0.0f, 1e-5f) && NEAR(tiny.viewport.y, 15.0f, 1e-5f));
    return 0;
}

static int test_mesh_packing_and_normals(void)
{
    GpuSdlPackedMesh cube = { 0 };
    CHECK(gpu_sdl_pack_unit_cube(&cube));
    CHECK(cube.vertex_count == 36 && cube.index_count == 36);
    CHECK(NEAR(cube.bounds.min.x, -0.5f, 1e-5f) && NEAR(cube.bounds.max.z, 0.5f, 1e-5f));
    // Every triangle of the unit cube must point outward and carry default AO normal.w == 1.0.
    for (uint32_t i = 0; i < cube.vertex_count; i += 3) {
        BoatVec3 center = {
            (cube.vertices[i].position[0] + cube.vertices[i + 1].position[0]
                + cube.vertices[i + 2].position[0])
                / 3.0f,
            (cube.vertices[i].position[1] + cube.vertices[i + 1].position[1]
                + cube.vertices[i + 2].position[1])
                / 3.0f,
            (cube.vertices[i].position[2] + cube.vertices[i + 1].position[2]
                + cube.vertices[i + 2].position[2])
                / 3.0f,
        };
        BoatVec3 n = { cube.vertices[i].normal[0], cube.vertices[i].normal[1],
            cube.vertices[i].normal[2] };
        CHECK(boat_vec3_dot(center, n) > 0.4f);
        CHECK(NEAR(cube.vertices[i].normal[3], 1.0f, 1e-5f));
    }
    gpu_sdl_packed_mesh_free(&cube);
    CHECK(cube.vertices == NULL && cube.vertex_count == 0);

    // Two-triangle ridge sharing edge (1)-(2): flat normals differ, smooth normals average.
    BoatVec3 ridge_v[4] = {
        { -1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 1.0f, 1.0f },
        { 1.0f, 0.0f, 0.0f },
    };
    Triangle3D ridge_t[2] = {
        { { 0, 2, 1 }, { 200, 50, 40, 255 } },
        { { 1, 2, 3 }, { 40, 120, 220, 255 } },
    };
    Mesh3D ridge = { ridge_v, ridge_t, 2 };

    GpuSdlPackedMesh flat = { 0 };
    GpuSdlPackedMesh smooth = { 0 };
    CHECK(gpu_sdl_pack_mesh3d(&ridge, NULL, 0, GPU_SDL_NORMAL_FLAT, &flat));
    CHECK(gpu_sdl_pack_mesh3d(&ridge, NULL, 0, GPU_SDL_NORMAL_SMOOTH, &smooth));
    CHECK(flat.vertex_count == 6 && smooth.vertex_count == 6);
    CHECK(flat.vertices[1].normal[0] < -0.5f && flat.vertices[4].normal[0] > 0.5f);
    CHECK(fabsf(smooth.vertices[1].normal[0]) < 1e-4f && smooth.vertices[1].normal[1] > 0.99f);
    CHECK(fabsf(smooth.vertices[4].normal[0]) < 1e-4f && smooth.vertices[4].normal[1] > 0.99f);
    CHECK(smooth.vertices[0].color[0] == 200 && smooth.vertices[3].color[2] == 220);

    unsigned int subset[1] = { 1 };
    GpuSdlPackedMesh sub = { 0 };
    CHECK(gpu_sdl_pack_mesh3d(&ridge, subset, 1, GPU_SDL_NORMAL_FLAT, &sub));
    CHECK(sub.vertex_count == 3 && sub.index_count == 3);
    CHECK(sub.vertices[0].color[2] == 220);
    CHECK(NEAR(sub.bounds.min.x, 0.0f, 1e-5f) && NEAR(sub.bounds.max.x, 1.0f, 1e-5f));

    gpu_sdl_packed_mesh_free(&flat);
    gpu_sdl_packed_mesh_free(&smooth);
    gpu_sdl_packed_mesh_free(&sub);
    return 0;
}

static int test_instance_batching(void)
{
    GpuSdlInstanceBatch batch = { 0 };
    Transform3D id = { .scale = { 1.0f, 1.0f, 1.0f } };
    BoatColor c1 = { 255, 128, 0, 255 };
    BoatColor c2 = { 0, 255, 64, 255 };

    CHECK(gpu_sdl_batch_add(&batch, 1, 0, false, id, c1, false));
    CHECK(gpu_sdl_batch_add(&batch, 1, 0, false, id, c2, true));
    CHECK(gpu_sdl_batch_add(&batch, 1, 0, false, id, c1, false));
    CHECK(gpu_sdl_batch_add(&batch, 1, 1, false, id, c1, false));
    CHECK(gpu_sdl_batch_add(&batch, 1, 0, true, id, c1, false));
    CHECK(gpu_sdl_batch_add(&batch, 1, 0, true, id, c2, false));
    CHECK(gpu_sdl_batch_add_pass(&batch, 1, 0, true, GPU_SDL_PASS_FACADE, id, c2, false));
    CHECK(gpu_sdl_batch_add_pass(&batch, 1, 0, true, GPU_SDL_PASS_FACADE, id, c1, false));
    CHECK(gpu_sdl_batch_add(&batch, 2, 0, true, id, c2, true));

    CHECK(batch.instance_count == 9);
    CHECK(batch.run_count == 5);
    CHECK(batch.runs[0].mesh_id == 1 && batch.runs[0].first_instance == 0
        && batch.runs[0].instance_count == 3 && !batch.runs[0].double_sided
        && batch.runs[0].pass_kind == GPU_SDL_PASS_STANDARD);
    CHECK(batch.runs[1].texture_id == 1 && batch.runs[1].first_instance == 3
        && batch.runs[1].instance_count == 1);
    CHECK(batch.runs[2].double_sided && batch.runs[2].first_instance == 4
        && batch.runs[2].instance_count == 2);
    CHECK(batch.runs[3].pass_kind == GPU_SDL_PASS_FACADE && batch.runs[3].first_instance == 6
        && batch.runs[3].instance_count == 2);
    CHECK(batch.runs[4].mesh_id == 2 && batch.runs[4].first_instance == 8
        && batch.runs[4].instance_count == 1);
    CHECK(NEAR(batch.instances[1].emissive, 1.0f, 1e-5f));
    CHECK(NEAR(batch.instances[0].color[0], 1.0f, 1e-5f)
        && NEAR(batch.instances[0].color[2], 0.0f, 1e-5f));

    gpu_sdl_batch_reset(&batch);
    CHECK(batch.instance_count == 0 && batch.run_count == 0);
    gpu_sdl_batch_destroy(&batch);
    return 0;
}

static int test_hdr_aa_fallback_and_bloom_policy(void)
{
    // 1. Plain LDR.
    GpuSdlRenderModeResolved r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = false,
        .aa_requested = false,
        .rgba16f_supported = true,
        .float_blending_supported = true,
        .force_rgba8_fallback = false,
    });
    CHECK(!r.hdr_active && !r.aa_active && !r.rgba8_hdr_fallback
        && NEAR(r.detail_scale, 1.0f, 1e-6f));

    // 2. HDR active on capable hardware.
    r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = true,
        .aa_requested = false,
        .rgba16f_supported = true,
        .float_blending_supported = true,
        .force_rgba8_fallback = false,
    });
    CHECK(
        r.hdr_active && !r.aa_active && !r.rgba8_hdr_fallback && NEAR(r.detail_scale, 1.0f, 1e-6f));

    // 3. 4x4 AA alone.
    r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = false,
        .aa_requested = true,
        .rgba16f_supported = true,
        .float_blending_supported = true,
        .force_rgba8_fallback = false,
    });
    CHECK(
        !r.hdr_active && r.aa_active && !r.rgba8_hdr_fallback && NEAR(r.detail_scale, 4.0f, 1e-6f));

    // 4. Mutual exclusion: when both HDR and 4x4 AA are requested, AA wins (matching boat_gpu.c).
    r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = true,
        .aa_requested = true,
        .rgba16f_supported = true,
        .float_blending_supported = true,
        .force_rgba8_fallback = false,
    });
    CHECK(
        !r.hdr_active && r.aa_active && !r.rgba8_hdr_fallback && NEAR(r.detail_scale, 4.0f, 1e-6f));

    // 5. RGBA8 fallback when RGBA16F unsupported, float blending unsupported, or forced.
    r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = true,
        .rgba16f_supported = false,
        .float_blending_supported = true,
    });
    CHECK(!r.hdr_active && !r.aa_active && r.rgba8_hdr_fallback);

    r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = true,
        .rgba16f_supported = true,
        .float_blending_supported = false,
    });
    CHECK(!r.hdr_active && !r.aa_active && r.rgba8_hdr_fallback);

    r = gpu_sdl_resolve_render_mode(&(GpuSdlRenderModeConfig) {
        .hdr_requested = true,
        .rgba16f_supported = true,
        .float_blending_supported = true,
        .force_rgba8_fallback = true,
    });
    CHECK(!r.hdr_active && !r.aa_active && r.rgba8_hdr_fallback);

    // 6. 3-level bloom pyramid dimensions (W/2, W/4, W/8 clamped >= 1).
    int w = 0;
    int h = 0;
    gpu_sdl_bloom_level_size(320, 200, 0, &w, &h);
    CHECK(w == 160 && h == 100);
    gpu_sdl_bloom_level_size(320, 200, 1, &w, &h);
    CHECK(w == 80 && h == 50);
    gpu_sdl_bloom_level_size(320, 200, 2, &w, &h);
    CHECK(w == 40 && h == 25);

    gpu_sdl_bloom_level_size(3, 5, 0, &w, &h);
    CHECK(w == 1 && h == 2);
    gpu_sdl_bloom_level_size(3, 5, 1, &w, &h);
    CHECK(w == 1 && h == 1);
    gpu_sdl_bloom_level_size(1, 1, 2, &w, &h);
    CHECK(w == 1 && h == 1);
    return 0;
}

static int test_rearview_cadence_gating(void)
{
    GpuSdlRearviewCache cache = { 0 };
    int loc_a = 1;
    int loc_b = 2;
    GpuSdlRearviewKey key = {
        .location = &loc_a,
        .generation = 7u,
        .daylight = 0.0f,
        .hour = 12.0f,
        .hour_set = false,
        .time = 10.0,
    };

    // Unsampled cache always updates.
    CHECK(gpu_sdl_rearview_should_update(&cache, &key));
    gpu_sdl_rearview_record_sample(&cache, &key);
    CHECK(!gpu_sdl_rearview_should_update(&cache, &key));

    // Strictly inside 1/30 s window stays cached (virtual clock only).
    key.time = 10.0 + 0.016;
    CHECK(!gpu_sdl_rearview_should_update(&cache, &key));
    key.time = 10.0 + 0.033;
    CHECK(!gpu_sdl_rearview_should_update(&cache, &key));

    // At or past 1/30 s triggers update.
    key.time = 10.0 + (1.0 / 30.0);
    CHECK(gpu_sdl_rearview_should_update(&cache, &key));
    gpu_sdl_rearview_record_sample(&cache, &key);
    CHECK(!gpu_sdl_rearview_should_update(&cache, &key));

    // Backward time jump invalidates cache.
    GpuSdlRearviewKey rewound = key;
    rewound.time = 9.0;
    CHECK(gpu_sdl_rearview_should_update(&cache, &rewound));

    // Location, generation, daylight, hour, or hour_set change invalidates cache immediately.
    GpuSdlRearviewKey diff = key;
    diff.location = &loc_b;
    CHECK(gpu_sdl_rearview_should_update(&cache, &diff));

    diff = key;
    diff.generation = 8u;
    CHECK(gpu_sdl_rearview_should_update(&cache, &diff));

    diff = key;
    diff.daylight = 0.5f;
    CHECK(gpu_sdl_rearview_should_update(&cache, &diff));

    diff = key;
    diff.hour = 18.0f;
    CHECK(gpu_sdl_rearview_should_update(&cache, &diff));

    diff = key;
    diff.hour_set = true;
    CHECK(gpu_sdl_rearview_should_update(&cache, &diff));
    return 0;
}

static void count_timer_samples(void *context, unsigned long long frame, double milliseconds)
{
    (void)frame;
    (void)milliseconds;
    int *count = (int *)context;
    (*count)++;
}

static int test_gpu_timer_unsupported_contract(void)
{
    BoatGpuTimer timer;
    boat_gpu_timer_init_unsupported(&timer);
    CHECK(!timer.supported);
    CHECK(!boat_gpu_timer_is_supported(&timer));

    int emitted = 0;
    for (unsigned long long f = 0; f < 16; ++f) {
        CHECK(!boat_gpu_timer_begin(&timer, f));
        boat_gpu_timer_end();
        boat_gpu_timer_poll(&timer, count_timer_samples, &emitted, false);
    }
    boat_gpu_timer_poll(&timer, count_timer_samples, &emitted, true);
    CHECK(emitted == 0);
    boat_gpu_timer_destroy(&timer);
    CHECK(!boat_gpu_timer_is_supported(&timer));

    // GL-free SDL_GPU callers using boat_gpu_timer_init() also get supported == false.
    boat_gpu_timer_init(&timer);
    CHECK(!boat_gpu_timer_is_supported(&timer));
    CHECK(!boat_gpu_timer_begin(&timer, 0));
    boat_gpu_timer_poll(&timer, count_timer_samples, &emitted, true);
    CHECK(emitted == 0);
    boat_gpu_timer_destroy(&timer);
    return 0;
}

static uint32_t fnv1a_32(const uint8_t *data, size_t size)
{
    uint32_t h = UINT32_C(2166136261);
    for (size_t i = 0; i < size; ++i) {
        h = (h ^ data[i]) * UINT32_C(16777619);
    }
    return h;
}

static int check_rendered_image(const BoatImage *img, int *out_distinct)
{
    CHECK(img->width == 320 && img->height == 200);
    uint8_t seen[4096] = { 0 };
    int distinct = 0;
    int sky_blue_pixels = 0;
    int lower_non_black = 0;
    for (int y = 0; y < img->height; ++y) {
        for (int x = 0; x < img->width; ++x) {
            const uint8_t *px = &img->pixels[((size_t)y * (size_t)img->width + (size_t)x) * 4u];
            CHECK(px[3] == 255);
            unsigned key = ((unsigned)(px[0] >> 4) << 8) | ((unsigned)(px[1] >> 4) << 4)
                | (unsigned)(px[2] >> 4);
            if (!seen[key]) {
                seen[key] = 1;
                ++distinct;
            }
            if (y < 40 && (px[0] > 40 || px[1] > 40 || px[2] > 40)) {
                ++sky_blue_pixels;
            }
            if (y >= 100 && (px[0] > 10 || px[1] > 10 || px[2] > 10)) {
                ++lower_non_black;
            }
        }
    }
    CHECK(distinct >= 16);
    CHECK(sky_blue_pixels > 500);
    CHECK(lower_non_black > 5000);
    if (out_distinct) {
        *out_distinct = distinct;
    }
    return 0;
}

static int check_rearview_image(const BoatImage *img, int *out_distinct)
{
    CHECK(img->width == GPU_SDL_REARVIEW_WIDTH && img->height == GPU_SDL_REARVIEW_HEIGHT);
    uint8_t seen[4096] = { 0 };
    int distinct = 0;
    int non_black = 0;
    for (int y = 0; y < img->height; ++y) {
        for (int x = 0; x < img->width; ++x) {
            const uint8_t *px = &img->pixels[((size_t)y * (size_t)img->width + (size_t)x) * 4u];
            CHECK(px[3] == 255);
            unsigned key = ((unsigned)(px[0] >> 4) << 8) | ((unsigned)(px[1] >> 4) << 4)
                | (unsigned)(px[2] >> 4);
            if (!seen[key]) {
                seen[key] = 1;
                ++distinct;
            }
            if (px[0] > 8 || px[1] > 8 || px[2] > 8) {
                ++non_black;
            }
        }
    }
    CHECK(distinct >= 8);
    CHECK(non_black > 1000);
    if (out_distinct) {
        *out_distinct = distinct;
    }
    return 0;
}

static int test_live_metal_window(
    const char *screenshot_path, const char *aa_screenshot_path, const char *rv_screenshot_path)
{
    ProteusSdlShell shell = { 0 };
    ProteusSdlWindowConfig wcfg = {
        .title = "Proteus RE3.3c SDL_GPU HDR / AA / Rearview Verification",
        .width = 960,
        .height = 600,
        .hidden = false,
        .resizable = true,
        .high_pixel_density = true,
    };
    if (!proteus_sdl_shell_open(&shell, &wcfg)) {
        fprintf(stderr, "sdl_shell open failed: %s\n", proteus_sdl_shell_error(&shell));
        return 1;
    }

    char err[256] = { 0 };
    GpuSdlDeviceConfig dcfg = {
        .logical_width = 320,
        .logical_height = 200,
        .debug_mode = false,
        .present_flip_x = true,
    };
    GpuSdlDevice *device = gpu_sdl_device_create(&shell, &dcfg, err, sizeof(err));
    if (!device) {
        fprintf(stderr, "gpu_sdl_device_create failed: %s\n", err);
        proteus_sdl_shell_close(&shell);
        return 1;
    }
    GpuSdlDeviceInfo info = gpu_sdl_device_info(device);
    CHECK(info.driver[0] != '\0');
#if defined(__APPLE__)
    CHECK(strcmp(info.driver, "metal") == 0);
    CHECK(info.rgba32f_supported);
    CHECK(info.rgba16f_supported);
    CHECK(info.scene_depth_supported);
#endif

    GpuSdlScene *scene = gpu_sdl_scene_create(device);
    if (!scene) {
        fprintf(stderr, "gpu_sdl_scene_create failed: %s\n", gpu_sdl_device_error(device));
        gpu_sdl_device_destroy(device);
        proteus_sdl_shell_close(&shell);
        return 1;
    }

    GpuSdlRearview *rearview = gpu_sdl_rearview_create(device);
    if (!rearview) {
        fprintf(stderr, "gpu_sdl_rearview_create failed: %s\n", gpu_sdl_device_error(device));
        gpu_sdl_scene_destroy(scene);
        gpu_sdl_device_destroy(device);
        proteus_sdl_shell_close(&shell);
        return 1;
    }

    // Build a genuine basin WaterfrontSceneFrame with active physical waves + object wakes.
    BoatWorldResources resources = { 0 };
    const BoatWorldDefinition *def = boat_location(BOAT_LOCATION_BASIN);
    CHECK(def != NULL);
    CHECK(boat_world_resources_init(&resources, def));

    BoatWakeObjects wake_objects = { 0 };
    CHECK(
        boat_wake_objects_init(&wake_objects, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    // Synthesize a moving wake trail behind the boat so wake_stamp pieces and crest foam are live.
    for (int tick = 0; tick < 360; ++tick) {
        boat_wake_objects_advance(&wake_objects);
        float s = (float)tick / 120.0f;
        BoatVec2 stern = { -1.5f + 0.4f * sinf(s * 0.7f), -14.0f + s * 4.5f };
        boat_wake_objects_track(&wake_objects, 0u, stern, 6.5f, 1.0f);
    }
    CHECK(wake_objects.live > 0);

    BoatWater water_cfg = boat_water_gentle();
    water_cfg.objects = &wake_objects;

    BoatWorld world = { 0 };
    boat_world_init(&world, &resources, water_cfg);

    BoatViewState view_state = { 0 };
    boat_reset_location(&view_state.boat, def);
    view_state.time = 3.0;
    view_state.skin = BOAT_SKIN_SWEDEN;

    BoatPresentation pres = { 0 };
    boat_presentation_reset(&pres);
    boat_presentation_step_flag(&pres.flag, &view_state.boat, view_state.time);
    BoatWaterMeshCache water_cache = { 0 };
    const Mesh3D *water_mesh = boat_water_surface(&water_cache, NULL, world.water, view_state.time);
    CHECK(water_mesh != NULL && water_mesh->triangle_count > 0);

    static WaterfrontSceneFrame frame;
    boat_scene_frame(&view_state, &pres, &world, BOAT_CAMERA_DEFAULT, &frame);
    frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_SUNSET);
    // Add landmarks, submerged quay edge, and bright emissive beacons so HDR bloom (>1.0),
    // 4x4 AA edges, reflections, shadows, and sceneDepth lapping are all exercised together.
    if (frame.scenery_count + 5 <= 3072) {
        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { -5.0f, 2.2f, 14.0f },
            .rotation = { 0.0f, 0.35f, 0.0f },
            .scale = { 3.2f, 4.4f, 3.2f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 196, 78, 58, 255 };
        frame.scenery[frame.scenery_count].emissive = false;
        frame.scenery_count++;

        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { 6.0f, 1.8f, 16.0f },
            .rotation = { 0.0f, -0.25f, 0.0f },
            .scale = { 2.8f, 3.6f, 2.8f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 232, 198, 86, 255 };
        frame.scenery[frame.scenery_count].emissive = false;
        frame.scenery_count++;

        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { 0.5f, -0.35f, 15.0f },
            .rotation = { 0.0f, 0.0f, 0.0f },
            .scale = { 22.0f, 1.4f, 12.0f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 176, 174, 164, 255 };
        frame.scenery[frame.scenery_count].emissive = false;
        frame.scenery_count++;

        // Warm harbour beacon (emissive -> >1.0 in HDR RGBA16F -> blooms into halo).
        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { -5.0f, 4.9f, 14.0f },
            .rotation = { 0.0f, 0.0f, 0.0f },
            .scale = { 0.9f, 0.9f, 0.9f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 255, 224, 128, 255 };
        frame.scenery[frame.scenery_count].emissive = true;
        frame.scenery_count++;

        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { 6.0f, 4.1f, 16.0f },
            .rotation = { 0.0f, 0.0f, 0.0f },
            .scale = { 0.9f, 0.9f, 0.9f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 255, 190, 96, 255 };
        frame.scenery[frame.scenery_count].emissive = true;
        frame.scenery_count++;
    }

    BoatImage img_hdr = { 0 };
    BoatImage img_hdr_rep = { 0 };
    BoatImage img_hdr_nobloom = { 0 };
    BoatImage img_fb = { 0 };
    BoatImage img_fb_rep = { 0 };
    BoatImage img_fb_graded = { 0 };
    BoatImage img_aa = { 0 };
    BoatImage img_aa_rep = { 0 };
    BoatImage img_rv1 = { 0 };
    BoatImage img_rv2 = { 0 };
    GpuSdlSceneStats st_hdr = { 0 };
    GpuSdlSceneStats st_hdr_rep = { 0 };
    GpuSdlSceneStats st_fb = { 0 };
    GpuSdlSceneStats st_fb_rep = { 0 };
    GpuSdlSceneStats st_fb_graded = { 0 };
    GpuSdlSceneStats st_aa = { 0 };
    GpuSdlSceneStats st_aa_rep = { 0 };

    ProteusSdlFrameEvents ev;
    gpu_sdl_scene_set_nordic_enabled(scene, true);

    // 1. HDR (RGBA16F + 3-level bloom + WaterfrontGrade).
    WaterfrontGrade sunset_grade = waterfront_grade(WATERFRONT_DAYLIGHT_SUNSET);
    gpu_sdl_scene_set_grade(scene, sunset_grade);
    CHECK(gpu_sdl_scene_set_hdr_enabled(scene, true));
    CHECK(gpu_sdl_scene_hdr_enabled(scene));
    CHECK(gpu_sdl_scene_hdr_active(scene));
    CHECK(gpu_sdl_scene_hdr_bytes(scene) > 0);
    CHECK(!gpu_sdl_scene_aa_active(scene));

    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_hdr));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_hdr));
    CHECK(st_hdr.hdr_active && !st_hdr.aa_active && !st_hdr.rgba8_hdr_fallback);
    CHECK(st_hdr.post_draw_calls == 6u); // 1 bright+down, 2 down, 2 add-up, 1 composite
    CHECK(st_hdr.water_draw_calls >= 1 && st_hdr.reflections_active && st_hdr.scene_depth_active);

    // Same-mode HDR repeat must be 0-diff bit-identical.
    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_hdr_rep));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_hdr_rep));
    CHECK(st_hdr_rep.hdr_active && st_hdr_rep.post_draw_calls == 6u);

    size_t byte_count = (size_t)img_hdr.width * (size_t)img_hdr.height * 4u;
    uint32_t hdr_hash1 = fnv1a_32(img_hdr.pixels, byte_count);
    uint32_t hdr_hash2 = fnv1a_32(img_hdr_rep.pixels, byte_count);
    CHECK(hdr_hash1 == hdr_hash2);
    CHECK(memcmp(img_hdr.pixels, img_hdr_rep.pixels, byte_count) == 0);
    int distinct_hdr = 0;
    CHECK(check_rendered_image(&img_hdr, &distinct_hdr) == 0);

    // Confirm bloom visibly changes the HDR output compared to bloom_strength == 0.
    gpu_sdl_scene_set_bloom_strength(scene, 0.0f);
    CHECK(NEAR(gpu_sdl_scene_bloom_strength(scene), 0.0f, 1e-6f));
    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, NULL));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_hdr_nobloom));
    CHECK(memcmp(img_hdr.pixels, img_hdr_nobloom.pixels, byte_count) != 0);
    gpu_sdl_scene_set_grade(scene, sunset_grade);

    // 2. Forced RGBA8 fallback (hdr_requested=1, force_rgba8_fallback=1 -> hdr_active=0).
    CHECK(gpu_sdl_scene_set_force_rgba8_fallback(scene, true));
    CHECK(gpu_sdl_scene_hdr_enabled(scene));
    CHECK(!gpu_sdl_scene_hdr_active(scene));
    CHECK(gpu_sdl_scene_hdr_bytes(scene) == 0);

    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_fb));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_fb));
    CHECK(!st_fb.hdr_active && !st_fb.aa_active && st_fb.rgba8_hdr_fallback);
    CHECK(!st_fb.wake_stamp_rgba16f && !st_fb.water_history_rgba16f);

    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_fb_rep));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_fb_rep));
    uint32_t fb_hash1 = fnv1a_32(img_fb.pixels, byte_count);
    uint32_t fb_hash2 = fnv1a_32(img_fb_rep.pixels, byte_count);
    CHECK(fb_hash1 == fb_hash2);
    CHECK(memcmp(img_fb.pixels, img_fb_rep.pixels, byte_count) == 0);
    int distinct_fb = 0;
    CHECK(check_rendered_image(&img_fb, &distinct_fb) == 0);

    // Non-neutral WaterfrontGrade still applies cleanly via post mode 3 on RGBA8 fallback.
    WaterfrontGrade warm_grade = sunset_grade;
    warm_grade.exposure = 1.15f;
    warm_grade.saturation = 1.12f;
    gpu_sdl_scene_set_grade(scene, warm_grade);
    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_fb_graded));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_fb_graded));
    CHECK(!st_fb_graded.hdr_active && st_fb_graded.rgba8_hdr_fallback
        && st_fb_graded.post_draw_calls == 1u);
    CHECK(memcmp(img_fb.pixels, img_fb_graded.pixels, byte_count) != 0);
    CHECK(check_rendered_image(&img_fb_graded, NULL) == 0);

    gpu_sdl_scene_set_grade(scene, sunset_grade);
    CHECK(gpu_sdl_scene_set_force_rgba8_fallback(scene, false));
    CHECK(gpu_sdl_scene_hdr_active(scene));

    // 3. 4x4 AA supersampling (with HDR still requested -> mutual exclusion, AA wins).
    CHECK(gpu_sdl_scene_set_aa_enabled(scene, true));
    CHECK(gpu_sdl_scene_aa_enabled(scene));
    CHECK(gpu_sdl_scene_aa_active(scene));
    CHECK(!gpu_sdl_scene_hdr_active(scene));

    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_aa));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_aa));
    CHECK(st_aa.aa_active && !st_aa.hdr_active && !st_aa.rgba8_hdr_fallback);
    CHECK(st_aa.post_draw_calls == 1u); // downsample pass

    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_aa_rep));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_aa_rep));
    uint32_t aa_hash1 = fnv1a_32(img_aa.pixels, byte_count);
    uint32_t aa_hash2 = fnv1a_32(img_aa_rep.pixels, byte_count);
    CHECK(aa_hash1 == aa_hash2);
    CHECK(memcmp(img_aa.pixels, img_aa_rep.pixels, byte_count) == 0);
    CHECK(aa_hash1 != fb_hash1);
    int distinct_aa = 0;
    CHECK(check_rendered_image(&img_aa, &distinct_aa) == 0);

    // Disabling AA restores HDR automatically.
    CHECK(!gpu_sdl_scene_set_aa_enabled(scene, false));
    CHECK(!gpu_sdl_scene_aa_active(scene));
    CHECK(gpu_sdl_scene_hdr_active(scene));

    // 4. Rearview (112x40 RGBA8, <=30Hz virtual cadence, supersampled=0, hdr=0).
    bool rv_rendered1 = false;
    bool rv_cached = true;
    bool rv_rendered2 = false;
    bool rv_rendered3 = false;
    (void)proteus_sdl_shell_poll_events(&shell, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_rearview_update(rearview, scene, &view_state, &pres, &world, NULL, water_mesh,
        WATERFRONT_DAYLIGHT_SUNSET, 0.0f, false, &rv_rendered1));
    CHECK(rv_rendered1);
    CHECK(gpu_sdl_rearview_sampled(rearview));
    CHECK(gpu_sdl_rearview_texture(rearview) != NULL);
    CHECK(gpu_sdl_device_end_frame(device));
    CHECK(gpu_sdl_rearview_readback(rearview, &img_rv1));
    int distinct_rv = 0;
    CHECK(check_rearview_image(&img_rv1, &distinct_rv) == 0);

    // Within 1/30 s virtual time: must skip rendering cleanly.
    BoatViewState view_soon = view_state;
    view_soon.time = view_state.time + 0.010;
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_rearview_update(rearview, scene, &view_soon, &pres, &world, NULL, water_mesh,
        WATERFRONT_DAYLIGHT_SUNSET, 0.0f, false, &rv_cached));
    CHECK(!rv_cached);
    CHECK(gpu_sdl_device_end_frame(device));

    // Same-time invalidated repeat must be 0-diff bit-identical.
    gpu_sdl_rearview_invalidate(rearview);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_rearview_update(rearview, scene, &view_state, &pres, &world, NULL, water_mesh,
        WATERFRONT_DAYLIGHT_SUNSET, 0.0f, false, &rv_rendered2));
    CHECK(rv_rendered2);
    CHECK(gpu_sdl_device_end_frame(device));
    CHECK(gpu_sdl_rearview_readback(rearview, &img_rv2));
    size_t rv_bytes = (size_t)img_rv1.width * (size_t)img_rv1.height * 4u;
    uint32_t rv_hash1 = fnv1a_32(img_rv1.pixels, rv_bytes);
    uint32_t rv_hash2 = fnv1a_32(img_rv2.pixels, rv_bytes);
    CHECK(rv_hash1 == rv_hash2);
    CHECK(memcmp(img_rv1.pixels, img_rv2.pixels, rv_bytes) == 0);

    // >= 1/30 s virtual time later: updates again.
    BoatViewState view_next = view_state;
    view_next.time = view_state.time + 0.05;
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_rearview_update(rearview, scene, &view_next, &pres, &world, NULL, water_mesh,
        WATERFRONT_DAYLIGHT_SUNSET, 0.0f, false, &rv_rendered3));
    CHECK(rv_rendered3);
    CHECK(gpu_sdl_device_end_frame(device));

    if (screenshot_path && screenshot_path[0] != '\0') {
        CHECK(boat_image_flip_horizontal(&img_hdr));
        CHECK(boat_image_save_png_file(&img_hdr, screenshot_path));
    }
    if (aa_screenshot_path && aa_screenshot_path[0] != '\0') {
        CHECK(boat_image_flip_horizontal(&img_aa));
        CHECK(boat_image_save_png_file(&img_aa, aa_screenshot_path));
    }
    if (rv_screenshot_path && rv_screenshot_path[0] != '\0') {
        CHECK(boat_image_save_png_file(&img_rv1, rv_screenshot_path));
    }

    printf("gpu_sdl_window=ok driver=%s device=\"%s\" size=%dx%d hdr=%d(post=%u) "
           "fallback=%d(graded_post=%u) aa=%d(post=%u) rearview=%dx%d(distinct=%d) "
           "distinct=%d/%d/%d hash_hdr=%08" PRIx32 " hash_fb=%08" PRIx32 " hash_aa=%08" PRIx32
           " hash_rv=%08" PRIx32 "\n",
        info.driver, info.device_name, img_hdr.width, img_hdr.height, st_hdr.hdr_active ? 1 : 0,
        st_hdr.post_draw_calls, st_fb.rgba8_hdr_fallback ? 1 : 0, st_fb_graded.post_draw_calls,
        st_aa.aa_active ? 1 : 0, st_aa.post_draw_calls, img_rv1.width, img_rv1.height, distinct_rv,
        distinct_hdr, distinct_fb, distinct_aa, hdr_hash1, fb_hash1, aa_hash1, rv_hash1);

    boat_image_free(&img_hdr);
    boat_image_free(&img_hdr_rep);
    boat_image_free(&img_hdr_nobloom);
    boat_image_free(&img_fb);
    boat_image_free(&img_fb_rep);
    boat_image_free(&img_fb_graded);
    boat_image_free(&img_aa);
    boat_image_free(&img_aa_rep);
    boat_image_free(&img_rv1);
    boat_image_free(&img_rv2);
    boat_water_mesh_cache_destroy(&water_cache);
    boat_world_resources_destroy(&resources);
    gpu_sdl_rearview_destroy(rearview);
    gpu_sdl_scene_destroy(scene);
    gpu_sdl_device_destroy(device);
    proteus_sdl_shell_close(&shell);
    return 0;
}

int main(int argc, char **argv)
{
    bool run_window = false;
    const char *screenshot_path = NULL;
    const char *aa_screenshot_path = NULL;
    const char *rv_screenshot_path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--window") == 0) {
            run_window = true;
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--aa-screenshot") == 0 && i + 1 < argc) {
            aa_screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--rearview-screenshot") == 0 && i + 1 < argc) {
            rv_screenshot_path = argv[++i];
        }
    }

    if (test_shader_bundle_metadata() != 0 || test_perspective_and_view_math() != 0
        || test_water_reflection_depth_and_domains() != 0 || test_facade_and_light_packing() != 0
        || test_viewport_layout() != 0 || test_mesh_packing_and_normals() != 0
        || test_instance_batching() != 0 || test_hdr_aa_fallback_and_bloom_policy() != 0
        || test_rearview_cadence_gating() != 0 || test_gpu_timer_unsupported_contract() != 0) {
        return 1;
    }
    if (run_window
        && test_live_metal_window(screenshot_path, aa_screenshot_path, rv_screenshot_path) != 0) {
        return 1;
    }
    puts(run_window ? "gpu_sdl_window pass" : "gpu_sdl=ok");
    return 0;
}
