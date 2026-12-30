/* Display-free unit tests for proteus_gpu_sdl math/packing/batching/shader-bundle/viewport,
 * plus opt-in --window [--screenshot <path.png>] live SDL_GPU / Metal verification. */
#include "core/boat.h"
#include "core/boat_course.h"
#include "core/boat_location.h"
#include "core/boat_math.h"
#include "core/boat_voyage.h"
#include "core/boat_wake_objects.h"
#include "core/boat_water.h"
#include "core/boat_world.h"
#include "core/waterfront_city.h"
#include "core/waterfront_outer.h"
#include "core/waterfront_traffic.h"
#include "platform/boat_bmfont.h"
#include "platform/boat_image.h"
#include "platform/sdl_shell.h"
#include "render/boat_course_hud.h"
#include "render/boat_hud.h"
#include "render/boat_minimap.h"
#include "render/boat_presentation.h"
#include "render/boat_screen_layout.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_view.h"
#include "render/boat_voyage_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_rearview.h"
#include "render/gpu_sdl_scene.h"
#include "render/gpu_sdl_shaders_gen.h"
#include "render/gpu_sdl_ui.h"
#include "render/gpu_sdl_wake_stamp.h"
#include "render/gpu_sdl_water_history.h"
#include "render/profiler.h"
#include "render/waterfront_grade.h"
#include "render/waterfront_lights.h"
#include "scenery/boat_scenery.h"
#include "scenery/building_windows.h"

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

static int check_shader_file_bytes(
    const char *filename, size_t expected_size, const uint8_t *magic, size_t magic_len)
{
    char path[512];
    int n = snprintf(path, sizeof(path), "assets/shaders/sdl/generated/%s", filename);
    CHECK(n > 0 && (size_t)n < sizeof(path));
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    CHECK(fseek(f, 0, SEEK_END) == 0);
    long sz = ftell(f);
    CHECK(sz > 0 && (size_t)sz == expected_size);
    if (magic && magic_len > 0) {
        uint8_t hdr[8] = { 0 };
        CHECK(magic_len <= sizeof(hdr));
        CHECK(fseek(f, 0, SEEK_SET) == 0);
        CHECK(fread(hdr, 1, magic_len, f) == magic_len);
        CHECK(memcmp(hdr, magic, magic_len) == 0);
    }
    fclose(f);
    return 0;
}

static int test_shader_bundle_metadata(void)
{
    CHECK(GPU_SDL_SHADER_COUNT == 25);
    CHECK(gpu_sdl_shader_bundle_meta(GPU_SDL_SHADER_COUNT) == NULL);

    static const struct {
        GpuSdlShaderId id;
        const char *name;
        GpuSdlShaderStage stage;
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
        { GPU_SDL_SHADER_WATER_VERT, "water.vert", GPU_SDL_STAGE_VERTEX, 2u, 2u },
        { GPU_SDL_SHADER_WATER_FRAG, "water.frag", GPU_SDL_STAGE_FRAGMENT, 11u, 2u },
        { GPU_SDL_SHADER_WAKE_STAMP_VERT, "wake_stamp.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_WAKE_STAMP_FRAG, "wake_stamp.frag", GPU_SDL_STAGE_FRAGMENT, 2u, 1u },
        { GPU_SDL_SHADER_WAKE_CROWD_VERT, "wake_crowd.vert", GPU_SDL_STAGE_VERTEX, 0u, 1u },
        { GPU_SDL_SHADER_WAKE_CROWD_FRAG, "wake_crowd.frag", GPU_SDL_STAGE_FRAGMENT, 0u, 1u },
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
        { GPU_SDL_SHADER_WATER_PROBE_FRAG, "water_probe.frag", GPU_SDL_STAGE_FRAGMENT, 2u, 2u },
    };

    static const uint8_t spirv_magic[4] = { 0x03, 0x02, 0x23, 0x07 };
    static const uint8_t dxil_magic[4] = { 'D', 'X', 'B', 'C' };

    for (int i = 0; i < GPU_SDL_SHADER_COUNT; ++i) {
        const GpuSdlShaderBundleMeta *meta = gpu_sdl_shader_bundle_meta(expected[i].id);
        CHECK(meta != NULL);
        CHECK(strcmp(meta->name, expected[i].name) == 0);
        CHECK(meta->stage == expected[i].stage);
        CHECK(strcmp(meta->msl_entrypoint, "main0") == 0);
        CHECK(strcmp(meta->spirv_entrypoint, "main") == 0);
        CHECK(strcmp(meta->dxil_entrypoint, "main") == 0);
        CHECK(strcmp(meta->wgsl_entrypoint, "main") == 0);
        CHECK(meta->num_samplers == expected[i].samplers);
        CHECK(meta->num_uniform_buffers == expected[i].uniforms);
        CHECK(meta->num_storage_textures == 0u);
        CHECK(meta->num_storage_buffers
            == (expected[i].id == GPU_SDL_SHADER_WAKE_CROWD_VERT ? 1u : 0u));
        CHECK(meta->msl_file != NULL && meta->msl_size > 16u);
        CHECK(meta->spirv_file != NULL && meta->spirv_size >= 20u);
        CHECK(meta->dxil_file != NULL && meta->dxil_size >= 32u);
        CHECK(meta->wgsl_file != NULL && meta->wgsl_size > 16u);

        char expected_file[64];
        snprintf(expected_file, sizeof(expected_file), "%s.msl", expected[i].name);
        CHECK(strcmp(meta->msl_file, expected_file) == 0);
        snprintf(expected_file, sizeof(expected_file), "%s.spv", expected[i].name);
        CHECK(strcmp(meta->spirv_file, expected_file) == 0);
        snprintf(expected_file, sizeof(expected_file), "%s.dxil", expected[i].name);
        CHECK(strcmp(meta->dxil_file, expected_file) == 0);
        snprintf(expected_file, sizeof(expected_file), "%s.wgsl", expected[i].name);
        CHECK(strcmp(meta->wgsl_file, expected_file) == 0);

        if (check_shader_file_bytes(meta->msl_file, meta->msl_size, NULL, 0) != 0) {
            return 1;
        }
        if (check_shader_file_bytes(
                meta->spirv_file, meta->spirv_size, spirv_magic, sizeof(spirv_magic))
            != 0) {
            return 1;
        }
        if (check_shader_file_bytes(
                meta->dxil_file, meta->dxil_size, dxil_magic, sizeof(dxil_magic))
            != 0) {
            return 1;
        }
        if (check_shader_file_bytes(meta->wgsl_file, meta->wgsl_size, NULL, 0) != 0) {
            return 1;
        }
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

    // Stored instances (the birches) add a run but no instance, and nothing merges into them.
    uint32_t instances = batch.instance_count, runs = batch.run_count;
    CHECK(gpu_sdl_batch_add_stored(&batch, 7, 0, 40, 12));
    CHECK(gpu_sdl_batch_add_matrix_pass(&batch, 7, 0, false, GPU_SDL_PASS_STANDARD,
        boat_mat4_identity(), (BoatColor) { 255, 255, 255, 255 }, false));
    CHECK(batch.run_count == runs + 2 && batch.instance_count == instances + 1);
    CHECK(batch.runs[runs].stored && batch.runs[runs].first_instance == 40
        && batch.runs[runs].instance_count == 12);
    CHECK(!batch.runs[runs + 1].stored && batch.runs[runs + 1].first_instance == instances);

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

    // 4. Mutual exclusion: when both HDR and 4x4 AA are requested, AA wins.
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

static uint32_t fnv1a_32(const uint8_t *data, size_t size)
{
    uint32_t h = UINT32_C(2166136261);
    for (size_t i = 0; i < size; ++i) {
        h = (h ^ data[i]) * UINT32_C(16777619);
    }
    return h;
}

static int check_rendered_pixels(const BoatImage *img, int *out_distinct)
{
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

static int check_rendered_image(const BoatImage *img, int *out_distinct)
{
    CHECK(img->width == 320 && img->height == 200);
    return check_rendered_pixels(img, out_distinct);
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

typedef struct MockUiStats {
    int fill_rects;
    int stroke_rects;
    int lines;
    int fill_circles;
    int stroke_circles;
    int fill_triangles;
    int pixels;
    int textures;
    int scissors_pushed;
    int scissors_popped;
    int console_blurs;
    BoatRect last_fill;
    BoatRect last_scissor;
} MockUiStats;

static void mock_fill_rect(void *ctx, BoatRect rect, BoatColor color)
{
    (void)color;
    ((MockUiStats *)ctx)->last_fill = rect;
    ((MockUiStats *)ctx)->fill_rects++;
}

static void mock_stroke_rect(void *ctx, BoatRect rect, float thickness, BoatColor color)
{
    (void)rect;
    (void)thickness;
    (void)color;
    ((MockUiStats *)ctx)->stroke_rects++;
}

static void mock_draw_line(void *ctx, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color)
{
    (void)a;
    (void)b;
    (void)thickness;
    (void)color;
    ((MockUiStats *)ctx)->lines++;
}

static void mock_fill_circle(void *ctx, BoatVec2 center, float radius, BoatColor color)
{
    (void)center;
    (void)radius;
    (void)color;
    ((MockUiStats *)ctx)->fill_circles++;
}

static void mock_stroke_circle(void *ctx, BoatVec2 center, float radius, BoatColor color)
{
    (void)center;
    (void)radius;
    (void)color;
    ((MockUiStats *)ctx)->stroke_circles++;
}

static void mock_fill_triangle(void *ctx, BoatVec2 a, BoatVec2 b, BoatVec2 c, BoatColor color)
{
    (void)a;
    (void)b;
    (void)c;
    (void)color;
    ((MockUiStats *)ctx)->fill_triangles++;
}

static void mock_draw_pixel(void *ctx, int x, int y, BoatColor color)
{
    (void)x;
    (void)y;
    (void)color;
    ((MockUiStats *)ctx)->pixels++;
}

static void mock_draw_texture(
    void *ctx, BoatUiTexture texture, BoatRect src, BoatRect dst, BoatColor tint, bool bilinear)
{
    (void)texture;
    (void)src;
    (void)dst;
    (void)tint;
    (void)bilinear;
    ((MockUiStats *)ctx)->textures++;
}

static void mock_begin_scissor(void *ctx, BoatRect rect)
{
    ((MockUiStats *)ctx)->last_scissor = rect;
    ((MockUiStats *)ctx)->scissors_pushed++;
}

static void mock_end_scissor(void *ctx) { ((MockUiStats *)ctx)->scissors_popped++; }

static void mock_console_blur(void *ctx, BoatUiTexture source, BoatRect src, BoatRect dst)
{
    (void)source;
    (void)src;
    (void)dst;
    ((MockUiStats *)ctx)->console_blurs++;
}

static const BoatUiCanvasOps mock_ui_ops = {
    .fill_rect = mock_fill_rect,
    .stroke_rect = mock_stroke_rect,
    .draw_line = mock_draw_line,
    .fill_circle = mock_fill_circle,
    .stroke_circle = mock_stroke_circle,
    .fill_triangle = mock_fill_triangle,
    .draw_pixel = mock_draw_pixel,
    .draw_texture = mock_draw_texture,
    .begin_scissor = mock_begin_scissor,
    .end_scissor = mock_end_scissor,
    .draw_console_blur = mock_console_blur,
};

static int test_ui_canvas_scissor_and_quads(void)
{
    // 1. Scissor clamping against target dimensions.
    BoatUiScissorRect s
        = boat_ui_clamp_scissor((BoatRect) { 10.0f, 20.0f, 50.0f, 40.0f }, 320, 200);
    CHECK(!s.empty && s.x == 10 && s.y == 20 && s.width == 50 && s.height == 40);

    // Partial negative & right/bottom overflow clamps inside [0, W) x [0, H).
    s = boat_ui_clamp_scissor((BoatRect) { -12.5f, -3.2f, 40.0f, 25.0f }, 320, 200);
    CHECK(!s.empty && s.x == 0 && s.y == 0 && s.width == 28 && s.height == 22);
    s = boat_ui_clamp_scissor((BoatRect) { 300.0f, 180.0f, 50.0f, 50.0f }, 320, 200);
    CHECK(!s.empty && s.x == 300 && s.y == 180 && s.width == 20 && s.height == 20);

    // Disjoint / zero / NaN / invalid target yields empty=true.
    CHECK(boat_ui_clamp_scissor((BoatRect) { 320.0f, 0.0f, 10.0f, 10.0f }, 320, 200).empty);
    CHECK(boat_ui_clamp_scissor((BoatRect) { -20.0f, 0.0f, 15.0f, 10.0f }, 320, 200).empty);
    CHECK(boat_ui_clamp_scissor((BoatRect) { 0.0f, 0.0f, 0.0f, 10.0f }, 320, 200).empty);
    CHECK(boat_ui_clamp_scissor((BoatRect) { NAN, 0.0f, 10.0f, 10.0f }, 320, 200).empty);
    CHECK(boat_ui_clamp_scissor((BoatRect) { 0.0f, 0.0f, 10.0f, 10.0f }, 0, 200).empty);

    // Nested scissor intersection.
    BoatUiScissorRect outer = boat_ui_clamp_scissor((BoatRect) { 10, 10, 100, 100 }, 320, 200);
    BoatUiScissorRect inner = boat_ui_clamp_scissor((BoatRect) { 50, 60, 80, 90 }, 320, 200);
    BoatUiScissorRect both = boat_ui_intersect_scissor(outer, inner);
    CHECK(!both.empty && both.x == 50 && both.y == 60 && both.width == 60 && both.height == 50);
    BoatUiScissorRect far = boat_ui_clamp_scissor((BoatRect) { 200, 150, 20, 20 }, 320, 200);
    CHECK(boat_ui_intersect_scissor(outer, far).empty);

    // 2. Quad vertex packing (normal, X-flipped, Y-flipped, tint).
    BoatUiQuadVertex q[4];
    boat_ui_pack_quad((BoatRect) { 16.0f, 8.0f, 32.0f, 16.0f }, 64, 32,
        (BoatRect) { 10.0f, 20.0f, 64.0f, 32.0f }, (BoatColor) { 255, 128, 0, 255 }, q);
    CHECK(NEAR(q[0].pos[0], 10.0f, 1e-6f) && NEAR(q[0].pos[1], 20.0f, 1e-6f));
    CHECK(NEAR(q[2].pos[0], 74.0f, 1e-6f) && NEAR(q[2].pos[1], 52.0f, 1e-6f));
    CHECK(NEAR(q[0].uv[0], 0.25f, 1e-6f) && NEAR(q[0].uv[1], 0.25f, 1e-6f));
    CHECK(NEAR(q[2].uv[0], 0.75f, 1e-6f) && NEAR(q[2].uv[1], 0.75f, 1e-6f));
    CHECK(NEAR(q[0].color[0], 1.0f, 1e-6f) && NEAR(q[0].color[1], 128.0f / 255.0f, 1e-5f)
        && NEAR(q[0].color[2], 0.0f, 1e-6f) && NEAR(q[0].color[3], 1.0f, 1e-6f));

    // Negative src.width flips U (for horizontally mirrored GPU scene blits).
    boat_ui_pack_quad((BoatRect) { 0.0f, 0.0f, -320.0f, 200.0f }, 320, 200,
        (BoatRect) { 0.0f, 0.0f, 320.0f, 200.0f }, (BoatColor) { 255, 255, 255, 255 }, q);
    CHECK(NEAR(q[0].uv[0], 1.0f, 1e-6f) && NEAR(q[1].uv[0], 0.0f, 1e-6f));
    CHECK(NEAR(q[0].uv[1], 0.0f, 1e-6f) && NEAR(q[2].uv[1], 1.0f, 1e-6f));

    // Negative src.height flips V.
    boat_ui_pack_quad((BoatRect) { 0.0f, 0.0f, 320.0f, -200.0f }, 320, 200,
        (BoatRect) { 0.0f, 0.0f, 320.0f, 200.0f }, (BoatColor) { 255, 255, 255, 255 }, q);
    CHECK(NEAR(q[0].uv[1], 1.0f, 1e-6f) && NEAR(q[2].uv[1], 0.0f, 1e-6f));

    // 3. BMFont page path resolution and traversal rejection.
    char resolved[256];
    CHECK(boat_bmfont_resolve_page_path(
        "/tmp/assets/fonts/m5x7.fnt", "m5x7.png", resolved, sizeof(resolved)));
    CHECK(strcmp(resolved, "/tmp/assets/fonts/m5x7.png") == 0);
    CHECK(boat_bmfont_resolve_page_path("m3x6.fnt", "m3x6.png", resolved, sizeof(resolved)));
    CHECK(strcmp(resolved, "m3x6.png") == 0);
    CHECK(!boat_bmfont_resolve_page_path(
        "fonts/m5x7.fnt", "../secret.png", resolved, sizeof(resolved)));
    CHECK(
        !boat_bmfont_resolve_page_path("fonts/m5x7.fnt", "sub/a.png", resolved, sizeof(resolved)));

    // 4. A view places a panel's own grid on the canvas, scissor included.
    MockUiStats view_stats = { 0 };
    BoatUiCanvas screen = { .ops = &mock_ui_ops, .ctx = &view_stats, .width = 1280, .height = 800 };
    BoatUiCanvas view = boat_ui_canvas_view(&screen, 100.0f, 40.0f, 3.0f);
    boat_ui_canvas_fill_rect(&view, (BoatRect) { 10, 20, 30, 5 }, (BoatColor) { 1, 2, 3, 255 });
    BoatRect fill = view_stats.last_fill;
    CHECK(fill.x == 130 && fill.y == 100 && fill.width == 90 && fill.height == 15);
    boat_ui_canvas_begin_scissor(&view, (BoatRect) { 1, 2, 4, 6 });
    boat_ui_canvas_end_scissor(&view);
    BoatRect scissor = view_stats.last_scissor;
    CHECK(scissor.x == 103 && scissor.y == 46 && scissor.width == 12 && scissor.height == 18);
    boat_ui_canvas_fill_rect(&screen, (BoatRect) { 10, 20, 30, 5 }, (BoatColor) { 1, 2, 3, 255 });
    fill = view_stats.last_fill;
    CHECK(fill.x == 10 && fill.y == 20 && fill.width == 30 && fill.height == 5);

    // 5. Drive the HUD, course HUD, voyage HUD, and profiler against a mock canvas.
    MockUiStats stats = { 0 };
    BoatUiFonts fake_fonts = {
        .fallback = {
            .metrics = boat_bmfont_fallback(),
            .atlas = { .handle = 1u, .width = 96, .height = 48 },
            .cap_top = 0,
        },
    };
    BoatUiCanvas canvas = {
        .ops = &mock_ui_ops,
        .ctx = &stats,
        .width = 960,
        .height = 600,
        .fonts = &fake_fonts,
    };

    boat_hud_draw_canvas(&canvas,
        (BoatHudTelemetry) { .speed_mps = 12.0f,
            .thrust = 0.5f,
            .steering = -0.25f,
            .precision = true,
            .reset_progress = 0.4f },
        320, 200);
    boat_hud_combat_draw_canvas(&canvas,
        (BoatHudCombat) { .hull = 75.0f, .heat = 0.4f, .pressure = 0.2f, .torpedoes = 2u }, 320,
        200);
    boat_hud_draw_rearview_canvas(
        &canvas, (BoatUiTexture) { .handle = 2u, .width = 112, .height = 40 }, 320, false, false);
    CHECK(stats.fill_rects > 100 && stats.textures >= 1);

    BoatCourseDefinition cdef = {
        .gates = {
            { .centre = { 0.0f, -40.0f }, .half_width = 10.0f },
            { .centre = { 15.0f, -10.0f }, .half_width = 10.0f },
            { .centre = { -15.0f, 20.0f }, .half_width = 10.0f },
            { .centre = { 0.0f, 45.0f }, .half_width = 10.0f },
        },
    };
    BoatCourse course = { .enabled = true, .definition = &cdef, .elapsed = 12.34, .next_gate = 1 };
    boat_course_hud_canvas(&canvas, &course, (BoatVec2) { 2.0f, -20.0f }, 960);
    CHECK(stats.lines >= 7 && stats.fill_circles >= 1);

    BoatVoyageRoute vroute = {
        .shelter_count = 2u,
        .shelters = {
            { .name = "HARBOUR", .position = { 0.0f, 0.0f }, .radius = 20.0f },
            { .name = "LIGHTHOUSE", .position = { 200.0f, -300.0f }, .radius = 25.0f },
        },
    };
    BoatVoyage voyage = { 0 };
    boat_voyage_start(&voyage, &vroute, 0.0);
    Boat boat = { .position = { 0.0f, 0.0f }, .heading = 0.2f };
    boat_voyage_hud_canvas(&canvas, &voyage, &boat, 5.0, 960);
    CHECK(stats.stroke_circles >= 1 && stats.fill_triangles >= 1);

    Profiler prof = { 0 };
    for (int i = 0; i < 30; ++i) {
        profiler_add(&prof, 16.0f + (float)(i % 4), 4.0f, 1.5f);
    }
    ProfilerSnapshot psnap = profiler_snapshot_ex(&prof, 3.0f, (VirtualSize) { 320, 200 },
        (BoatRect) { 0, 0, 960, 600 },
        (ProfilerHostInfo) { .target_fps = 60,
            .monitor_refresh_rate = 60,
            .window_width = 960,
            .window_height = 600,
            .render_width = 960,
            .render_height = 600 });
    CHECK(psnap.over_budget == 22 && fabsf(psnap.low_fps - 1000.0f / 19) < 0.01f);
    CHECK(fabsf(psnap.latest_fps - 1000.0f / 17) < 0.01f);
    Profiler ring = { 0 };
    ProfilerHostInfo display = { .monitor_refresh_rate = 120 };
    VirtualSize size = { 320, 200 };
    ProfilerSnapshot sample = profiler_snapshot_ex(&ring, 0, size, (BoatRect) { 0 }, display);
    CHECK(sample.low_fps == 0 && sample.latest_fps == 0 && sample.over_budget == 0);
    profiler_add(&ring, 20, 1, 1);
    for (int i = 1; i < PROFILER_HISTORY_COUNT; ++i)
        profiler_add(&ring, sample.budget_ms, 1, 1);
    sample = profiler_snapshot_ex(&ring, 0, size, (BoatRect) { 0 }, display);
    CHECK(sample.over_budget == 1 && sample.low_fps == 50 && sample.frame.percentile_99 < 9);
    profiler_add(&ring, 5, 1, 1);
    sample = profiler_snapshot_ex(&ring, 0, size, (BoatRect) { 0 }, display);
    CHECK(
        sample.over_budget == 0 && fabsf(sample.low_fps - 120) < 0.01f && sample.latest_fps == 200);
    psnap.scene_label = "basin";
    psnap.renderer_label = "SDL_GPU Metal";
    int tex_before = stats.textures;
    profiler_draw_canvas(&canvas, &prof, &psnap, (VirtualSize) { 320, 200 });
    CHECK(stats.stroke_rects >= 2 && stats.textures > tex_before);
    return 0;
}

static int test_bmfont_and_fallback_parity(void)
{
    BoatBmFont m5x7 = { 0 };
    BoatBmFont m3x6 = { 0 };
    CHECK(boat_bmfont_load_file(PROTEUS_SOURCE_DIR "/assets/fonts/m5x7.fnt", &m5x7));
    CHECK(boat_bmfont_load_file(PROTEUS_SOURCE_DIR "/assets/fonts/m3x6.fnt", &m3x6));

    BoatUiFonts fonts = {
        .ui = {
            .metrics = &m5x7,
            .atlas = { .handle = 1u, .width = m5x7.scale_w, .height = m5x7.scale_h },
            .cap_top = boat_bmfont_cap_top(&m5x7),
        },
        .compact = {
            .metrics = &m3x6,
            .atlas = { .handle = 2u, .width = m3x6.scale_w, .height = m3x6.scale_h },
            .cap_top = boat_bmfont_cap_top(&m3x6),
        },
        .fallback = {
            .metrics = boat_bmfont_fallback(),
            .atlas = { .handle = 3u, .width = 96, .height = 48 },
            .cap_top = boat_bmfont_cap_top(boat_bmfont_fallback()),
        },
    };
    BoatUiCanvas canvas = { .fonts = &fonts };

    // Integer scale parity matching legacy boat_ui.c (size >= 16 ? size / 8 : 1).
    CHECK(boat_ui_text_scale(10) == 1 && boat_ui_text_scale(12) == 1);
    CHECK(
        boat_ui_text_scale(16) == 2 && boat_ui_text_scale(20) == 2 && boat_ui_text_scale(24) == 3);

    // Measurement parity between BoatUiCanvas and BoatBmFont.
    CHECK(boat_ui_canvas_text_width(&canvas, "Wake", 10) == 25);
    CHECK(boat_ui_canvas_text_width(&canvas, "Wake", 16) == 50);
    CHECK(boat_ui_canvas_compact_width(&canvas, "Wake") == 18);
    CHECK(fonts.ui.cap_top == 4 && fonts.compact.cap_top == 5 && fonts.fallback.cap_top == 0);

    // Without fonts loaded, compact falls back to strlen*4 and text falls back to 5x7 (6px/char).
    BoatUiCanvas empty_canvas = { 0 };
    CHECK(boat_ui_canvas_compact_width(&empty_canvas, "THRUST") == 24);
    CHECK(boat_ui_canvas_text_width(&empty_canvas, "ABCD", 10) == 24);
    CHECK(boat_ui_canvas_text_width(&empty_canvas, "ABCD", 16) == 48);

    // 5x7 fallback atlas materializes cleanly at 96x48 with non-empty lit glyph pixels.
    BoatImage fb_atlas = { 0 };
    CHECK(boat_bmfont_fallback_atlas(&fb_atlas));
    CHECK(fb_atlas.width == 96 && fb_atlas.height == 48);
    int lit = 0;
    for (int i = 0; i < fb_atlas.width * fb_atlas.height; ++i) {
        if (fb_atlas.pixels[i * 4 + 3] == 255u) {
            ++lit;
        }
    }
    CHECK(lit > 500);
    boat_image_free(&fb_atlas);

    // Grayscale BMFont PNGs (m5x7.png / m3x6.png) normalize opaque black background to alpha=0.
    BoatImage m5x7_img = { 0 };
    CHECK(boat_image_load_png_file(PROTEUS_SOURCE_DIR "/assets/fonts/m5x7.png", &m5x7_img));
    boat_ui_prepare_bmfont_atlas(&m5x7_img);
    CHECK(m5x7_img.pixels[0] == 255u && m5x7_img.pixels[3] == 0u);
    int glyph_opaque = 0;
    int glyph_transparent = 0;
    for (int i = 0; i < m5x7_img.width * m5x7_img.height; ++i) {
        if (m5x7_img.pixels[i * 4 + 3] == 255u) {
            ++glyph_opaque;
        } else if (m5x7_img.pixels[i * 4 + 3] == 0u) {
            ++glyph_transparent;
        }
    }
    CHECK(glyph_opaque > 500 && glyph_transparent > 10000);
    boat_image_free(&m5x7_img);

    boat_bmfont_free(&m5x7);
    boat_bmfont_free(&m3x6);
    return 0;
}

static int test_screen_overlay_sizing(void)
{
    CHECK(boat_resolution_overlay_scale(BOAT_RESOLUTION_LOW) == 1);
    CHECK(boat_resolution_overlay_scale(BOAT_RESOLUTION_2X) == 2);
    CHECK(boat_resolution_overlay_scale(BOAT_RESOLUTION_HIGH) == 2);

    // 1x (low): 320x200 scene, 320x200 overlay.
    BoatScreenMetrics m1x = boat_screen_metrics(BOAT_RESOLUTION_LOW, 320, 200, 960, 600);
    CHECK(m1x.scale == 3 && m1x.scene_scale == 1 && m1x.scene_width == 320
        && m1x.scene_height == 200);
    CHECK(m1x.overlay_scale == 1 && m1x.overlay_width == 320 && m1x.overlay_height == 200);
    CHECK(!m1x.scene_filtered);

    // 2x over 640x400: 640x400 scene, 640x400 overlay, unfiltered 1:1.
    BoatScreenMetrics m2x_640 = boat_screen_metrics(BOAT_RESOLUTION_2X, 320, 200, 640, 400);
    CHECK(m2x_640.scale == 2 && m2x_640.scene_scale == 2 && m2x_640.scene_width == 640
        && m2x_640.scene_height == 400);
    CHECK(m2x_640.overlay_scale == 2 && m2x_640.overlay_width == 640
        && m2x_640.overlay_height == 400);
    CHECK(!m2x_640.scene_filtered);

    // 2x over 1280x800: 640x400 scene, 640x400 overlay, exact 2x integer multiple -> unfiltered.
    BoatScreenMetrics m2x_1280 = boat_screen_metrics(BOAT_RESOLUTION_2X, 320, 200, 1280, 800);
    CHECK(m2x_1280.scale == 4 && m2x_1280.scene_scale == 2 && m2x_1280.scene_width == 640
        && m2x_1280.scene_height == 400);
    CHECK(m2x_1280.overlay_scale == 2 && m2x_1280.overlay_width == 640
        && m2x_1280.overlay_height == 400);
    CHECK(!m2x_1280.scene_filtered);

    // 2x over 960x600: non-divisible scale (3 % 2 != 0) -> scene bilinearly filtered.
    BoatScreenMetrics m2x_960 = boat_screen_metrics(BOAT_RESOLUTION_2X, 320, 200, 960, 600);
    CHECK(m2x_960.scale == 3 && m2x_960.scene_scale == 2 && m2x_960.scene_filtered);
    CHECK(m2x_960.overlay_width == 640 && m2x_960.overlay_height == 400);

    // High over 1280x800: 1280x800 scene, 640x400 overlay, unfiltered.
    BoatScreenMetrics mhi = boat_screen_metrics(BOAT_RESOLUTION_HIGH, 320, 200, 1280, 800);
    CHECK(mhi.scale == 4 && mhi.scene_scale == 4 && mhi.scene_width == 1280
        && mhi.scene_height == 800);
    CHECK(mhi.overlay_scale == 2 && mhi.overlay_width == 640 && mhi.overlay_height == 400);
    CHECK(!mhi.scene_filtered);
    return 0;
}

static int check_ui_image_opaque_non_blank(
    const BoatImage *img, int expected_w, int expected_h, int *out_distinct)
{
    CHECK(img->width == expected_w && img->height == expected_h);
    uint8_t seen[4096] = { 0 };
    int distinct = 0;
    for (int y = 0; y < img->height; ++y) {
        for (int x = 0; x < img->width; ++x) {
            const uint8_t *px = &img->pixels[((size_t)y * (size_t)img->width + (size_t)x) * 4u];
            CHECK(px[3] == 255u);
            unsigned key = ((unsigned)(px[0] >> 4) << 8) | ((unsigned)(px[1] >> 4) << 4)
                | (unsigned)(px[2] >> 4);
            if (!seen[key]) {
                seen[key] = 1;
                ++distinct;
            }
        }
    }
    CHECK(distinct >= 32);
    if (out_distinct) {
        *out_distinct = distinct;
    }
    return 0;
}

// What a live window resize and a frame limit change do between two frames of a session.
static int check_live_resize(ProteusSdlShell *shell, GpuSdlDevice *device, GpuSdlScene *scene,
    const WaterfrontSceneFrame *frame, const Mesh3D *water)
{
    static const int sizes[][2] = { { 640, 400 }, { 750, 350 }, { 320, 200 } };
    for (int i = 0; i < 3; ++i) {
        int width = sizes[i][0];
        int height = sizes[i][1];
        CHECK(gpu_sdl_device_set_vsync(device, i % 2 != 0));
        CHECK(gpu_sdl_device_resize_targets(device, width, height));
        CHECK(gpu_sdl_scene_set_reflection_size(scene, width, height));
        ProteusSdlFrameEvents events;
        (void)proteus_sdl_shell_poll_events(shell, NULL, &events);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(!gpu_sdl_scene_set_reflection_size(scene, 64, 64)); // A frame is using it.
        GpuSdlSceneStats stats = { 0 };
        CHECK(gpu_sdl_scene_render(scene, frame, water, &stats));
        BoatImage image = { 0 };
        CHECK(gpu_sdl_device_end_frame_readback(device, &image));
        int distinct = 0;
        CHECK(image.width == width && image.height == height);
        CHECK(check_rendered_pixels(&image, &distinct) == 0);
        boat_image_free(&image);
        int reflection_width = 0;
        int reflection_height = 0;
        gpu_sdl_scene_reflection_size(scene, &reflection_width, &reflection_height);
        CHECK(reflection_width == width && reflection_height == height);
        gpu_sdl_device_wait_swapchain(device);
    }
    CHECK(!gpu_sdl_scene_set_reflection_size(scene, 0, 200));
    return 0;
}

static int draw_at(GpuSdlDevice *device, GpuSdlScene *scene, WaterfrontSceneFrame *frame, float x,
    GpuSdlSceneStats *stats, BoatImage *image)
{
    frame->camera.target = (BoatVec3) { x, 2.0f, 0.0f };
    frame->camera.position = (BoatVec3) { x + 20.0f, 12.0f, 20.0f };
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, frame, NULL, stats));
    CHECK(gpu_sdl_device_end_frame_readback(device, image));
    return 0;
}

// Sails the outer map to two places. Windows are built ahead in bounded slices, none are left for
// the frame that shows them, and the view is the one that arriving at once gives.
static int check_window_streaming(
    GpuSdlDevice *device, GpuSdlScene *scene, WaterfrontSceneFrame *frame)
{
    static const float ends[] = { -600.0f, 0.0f };
    GpuSdlSceneStats stats = { 0 };
    BoatImage sailed = { 0 }, arrived = { 0 };
    uint32_t streamed = 0, finished = 0;
    for (int i = 0; i < 2; ++i) {
        CHECK(draw_at(device, scene, frame, 50000.0f, &stats, &sailed) == 0);
        CHECK(stats.window_cells == 0);
        // The jump here builds what this place shows.
        CHECK(draw_at(device, scene, frame, ends[i] - 700.0f, &stats, &sailed) == 0);
        for (float x = ends[i] - 698.0f; x <= ends[i]; x += 2.0f) {
            CHECK(draw_at(device, scene, frame, x, &stats, &sailed) == 0);
            streamed += stats.window_vertices_streamed;
            finished += stats.window_cells_expanded;
            CHECK(stats.window_vertices_streamed < 32768u);
            CHECK(stats.window_cells_expanded == 0 || stats.window_vertices_streamed > 0);
        }
        CHECK(draw_at(device, scene, frame, 50000.0f, &stats, &arrived) == 0);
        CHECK(draw_at(device, scene, frame, ends[i], &stats, &arrived) == 0);
        CHECK(stats.window_cells_expanded > 0);
        CHECK(
            memcmp(sailed.pixels, arrived.pixels, (size_t)sailed.width * (size_t)sailed.height * 4u)
            == 0);
    }
    CHECK(streamed > 100000u && finished > 0);
    boat_image_free(&sailed);
    boat_image_free(&arrived);
    return 0;
}

static int test_live_metal_window(const char *screenshot_path, const char *aa_screenshot_path,
    const char *rv_screenshot_path, const char *hud_1x_path, const char *hud_2x_path)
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

    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_hdr));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_hdr));
    CHECK(st_hdr.hdr_active && !st_hdr.aa_active && !st_hdr.rgba8_hdr_fallback);
    CHECK(st_hdr.post_draw_calls == 6u); // 1 bright+down, 2 down, 2 add-up, 1 composite
    CHECK(st_hdr.water_draw_calls >= 1 && st_hdr.reflections_active && st_hdr.scene_depth_active);

    // Same-mode HDR repeat must be 0-diff bit-identical.
    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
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
    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, NULL));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_hdr_nobloom));
    CHECK(memcmp(img_hdr.pixels, img_hdr_nobloom.pixels, byte_count) != 0);
    gpu_sdl_scene_set_grade(scene, sunset_grade);

    // The same wake as that of a boat nobody steers: another way to the same picture.
    if (gpu_sdl_scene_hdr_active(scene) && st_hdr.wake_stamp_rgba16f) {
        static BoatWakeCrowd crowd;
        crowd = (BoatWakeCrowd) { .tick = wake_objects.tick };
        BoatWakeCrowdBoat *b = &crowd.boats[7];
        memcpy(b->pieces, wake_objects.objects, sizeof(b->pieces));
        b->live = wake_objects.live;
        b->low = (BoatVec2) { -200, -200 };
        b->high = (BoatVec2) { 200, 200 };
        const BoatWater as_it_was = frame.player_water;
        BoatImage calm = { 0 }, crowded = { 0 };
        GpuSdlSceneStats st = { 0 };
        for (int k = 0; k < 2; ++k) {
            frame.player_water.objects = NULL;
            frame.player_water.crowd = k ? &crowd : NULL;
            (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
            CHECK(gpu_sdl_device_begin_frame(device));
            CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st));
            CHECK(gpu_sdl_device_present(device, true));
            CHECK(gpu_sdl_device_end_frame_readback(device, k ? &crowded : &calm));
            CHECK(k ? st.wake_crowd > 0 : st.wake_crowd == 0);
        }
        frame.player_water = as_it_was;
        double from_calm = 0, from_player = 0;
        for (size_t i = 0; i < byte_count; ++i) {
            from_calm += abs((int)crowded.pixels[i] - (int)calm.pixels[i]);
            from_player += abs((int)crowded.pixels[i] - (int)img_hdr.pixels[i]);
        }
        printf("GPU crowd wake: %.4f from calm, %.4f from the player's (mean levels)\n",
            from_calm / (double)byte_count, from_player / (double)byte_count);
        CHECK(from_calm > 0 && from_player < .1 * from_calm);
        boat_image_free(&calm);
        boat_image_free(&crowded);
    }

    // 2. Forced RGBA8 fallback (hdr_requested=1, force_rgba8_fallback=1 -> hdr_active=0).
    CHECK(gpu_sdl_scene_set_force_rgba8_fallback(scene, true));
    CHECK(gpu_sdl_scene_hdr_enabled(scene));
    CHECK(!gpu_sdl_scene_hdr_active(scene));
    CHECK(gpu_sdl_scene_hdr_bytes(scene) == 0);

    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_fb));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_fb));
    CHECK(!st_fb.hdr_active && !st_fb.aa_active && st_fb.rgba8_hdr_fallback);
    CHECK(!st_fb.wake_stamp_rgba16f && !st_fb.water_history_rgba16f);

    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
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
    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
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

    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &st_aa));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img_aa));
    CHECK(st_aa.aa_active && !st_aa.hdr_active && !st_aa.rgba8_hdr_fallback);
    CHECK(st_aa.post_draw_calls == 1u); // downsample pass

    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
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
    (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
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

    // 5. RE3.4a: 2D/UI/BMFont/HUD/minimap/rearview/profiler/scissor/console_blur at 1x and 2x.
    GpuSdlUi *ui = gpu_sdl_ui_create(device);
    CHECK(ui != NULL);
    BoatUiFonts ui_fonts = { 0 };
    CHECK(gpu_sdl_ui_load_bmfont(ui, PROTEUS_SOURCE_DIR "/assets/fonts/m5x7.fnt", &ui_fonts.ui));
    CHECK(
        gpu_sdl_ui_load_bmfont(ui, PROTEUS_SOURCE_DIR "/assets/fonts/m3x6.fnt", &ui_fonts.compact));
    gpu_sdl_ui_set_fonts(ui, &ui_fonts);

    // Load Gothenburg outer scenery for a genuine BoatMinimap + gpu_sdl_texture_update_image test.
    const BoatWorldDefinition *outer_def = boat_location(BOAT_LOCATION_OUTER);
    CHECK(outer_def != NULL);
    CHECK(boat_scenery_load_location(outer_def, PROTEUS_SOURCE_DIR "/assets/"));
    BoatMinimap minimap = { 0 };
    CHECK(boat_minimap_init(&minimap, outer_def));
    const BoatImage *chart0 = boat_minimap_compose(
        &minimap, BOAT_MINIMAP_CORNER, NULL, (BoatVec2) { 0.0f, 0.0f }, 0.3f);
    CHECK(chart0 != NULL && boat_image_is_valid(chart0));
    GpuSdlTexture *minimap_tex = gpu_sdl_texture_upload_image(device, chart0, false);
    CHECK(minimap_tex != NULL);
    const BoatImage *chart1 = boat_minimap_compose(
        &minimap, BOAT_MINIMAP_CORNER, NULL, (BoatVec2) { 25.0f, -15.0f }, 0.85f);
    CHECK(chart1 != NULL);
    CHECK(gpu_sdl_texture_update_image(device, minimap_tex, chart1));

    Profiler prof = { 0 };
    for (int i = 0; i < 60; ++i) {
        float fm = 8.0f + 4.5f * sinf((float)i * 0.25f) + 3.5f;
        profiler_add(&prof, fm, fm * 0.45f, fm * 0.15f);
    }
    ProfilerSnapshot psnap = profiler_snapshot_ex(&prof, (float)view_state.time,
        (VirtualSize) { 320, 200 }, (BoatRect) { 0, 0, 640, 400 },
        (ProfilerHostInfo) { .target_fps = 60,
            .monitor_refresh_rate = 60,
            .window_width = 640,
            .window_height = 400,
            .render_width = 640,
            .render_height = 400 });
    psnap.scene_label = "basin";
    psnap.renderer_label = "SDL_GPU Metal";

    BoatHudTelemetry hud_telem = {
        .speed_mps = 14.5f,
        .thrust = 0.75f,
        .steering = -0.35f,
        .precision = true,
        .reset_progress = 0.0f,
    };
    BoatColor clear_bg = { 14, 23, 32, 255 };
    BoatImage img_hud1x = { 0 };
    BoatImage img_hud1x_rep = { 0 };
    BoatImage img_hud2x = { 0 };
    BoatImage img_hud2x_rep = { 0 };

    // 5a. 1x (320x200 scene + 320x200 premultiplied HUD overlay + console_blur + scissor).
    for (int pass = 0; pass < 2; ++pass) {
        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, NULL));

        BoatUiCanvas *ov = gpu_sdl_ui_begin_overlay(ui, 320, 200);
        CHECK(ov != NULL);
        boat_hud_draw_canvas(ov, hud_telem, 320, 200);
        boat_hud_draw_rearview_canvas(ov, gpu_sdl_ui_rearview_texture(rearview), 320, false, false);
        BoatRect mm_bounds = boat_minimap_bounds(&minimap, BOAT_MINIMAP_CORNER);
        mm_bounds.x = 316 - mm_bounds.width, mm_bounds.y = 4;
        boat_ui_canvas_draw_texture(ov, gpu_sdl_ui_wrap_texture(minimap_tex),
            (BoatRect) { 0, 0, (float)chart1->width, (float)chart1->height }, mm_bounds,
            (BoatColor) { 255, 255, 255, 255 }, false);
        boat_ui_canvas_text(ov, "METAL 1X", 4, 4, 10, (BoatColor) { 255, 249, 218, 255 });
        // Scissor clip check: draw oversized magenta box clipped to [4, 18, 40, 8].
        boat_ui_canvas_begin_scissor(ov, (BoatRect) { 4, 18, 40, 8 });
        boat_ui_canvas_fill_rect_i(ov, 0, 14, 96, 20, (BoatColor) { 255, 48, 192, 255 });
        boat_ui_canvas_end_scissor(ov);
        CHECK(gpu_sdl_ui_end_overlay(ui));

        CHECK(gpu_sdl_ui_compose_scene_and_overlay(
            ui, 320, 200, (BoatRect) { 0, 0, 320, 200 }, true, false, true, clear_bg));

        // Add console_blur strip + 5x7 fallback text on composite target (exercises self-copy).
        BoatUiCanvas *comp
            = gpu_sdl_ui_begin_composite(ui, 320, 200, false, clear_bg, GPU_SDL_UI_BLEND_ALPHA);
        CHECK(comp != NULL);
        BoatRect blur_box = { 4.0f, 32.0f, 88.0f, 24.0f };
        gpu_sdl_ui_draw_console_blur(comp, gpu_sdl_ui_composite_texture(ui), blur_box, blur_box);
        boat_ui_canvas_fill_rect(comp, blur_box, (BoatColor) { 8, 15, 22, 165 });
        boat_ui_canvas_stroke_rect(comp, blur_box, 1.0f, (BoatColor) { 90, 240, 255, 255 });
        boat_ui_canvas_fallback_text(
            comp, "BLUR 5X7", 10, 40, 10, (BoatColor) { 218, 223, 202, 255 });
        CHECK(gpu_sdl_ui_end_composite(ui));
        // Everything in one upload; the composite's pass opens again only for the blur's copy.
        CHECK(gpu_sdl_ui_stats(ui).uploads == 1 && gpu_sdl_ui_stats(ui).render_passes == 3);

        CHECK(gpu_sdl_ui_end_frame_readback_composite(ui, pass == 0 ? &img_hud1x : &img_hud1x_rep));
    }
    int distinct_hud1x = 0;
    CHECK(check_ui_image_opaque_non_blank(&img_hud1x, 320, 200, &distinct_hud1x) == 0);
    size_t hud1x_bytes = (size_t)img_hud1x.width * (size_t)img_hud1x.height * 4u;
    uint32_t hud1x_hash1 = fnv1a_32(img_hud1x.pixels, hud1x_bytes);
    uint32_t hud1x_hash2 = fnv1a_32(img_hud1x_rep.pixels, hud1x_bytes);
    CHECK(hud1x_hash1 == hud1x_hash2);
    CHECK(memcmp(img_hud1x.pixels, img_hud1x_rep.pixels, hud1x_bytes) == 0);
    CHECK(memcmp(img_hud1x.pixels, img_hdr.pixels, hud1x_bytes) != 0);
    // Verify scissor clipped the magenta test bar strictly inside [4..44) x [18..26).
    {
        const uint8_t *inside = &img_hud1x.pixels[(22 * 320 + 20) * 4];
        const uint8_t *outside = &img_hud1x.pixels[(22 * 320 + 60) * 4];
        CHECK(inside[0] > 240 && inside[1] < 70 && inside[2] > 175);
        CHECK(!(outside[0] > 240 && outside[1] < 70 && outside[2] > 175));
    }

    // A new overlay size replaces the texture that waiting layers draw into and from: those are
    // drawn first. What a frame never draws does not reach the next one.
    {
        const BoatColor red = { 255, 0, 0, 255 }, green = { 0, 255, 0, 255 };
        BoatImage image = { 0 };
        for (int pass = 0; pass < 2; ++pass) {
            CHECK(gpu_sdl_device_begin_frame(device));
            BoatUiCanvas *layer = gpu_sdl_ui_begin_overlay(ui, 320, 200);
            CHECK(layer != NULL);
            boat_ui_canvas_fill_rect_i(layer, 0, 0, 320, 200, red);
            CHECK(gpu_sdl_ui_end_overlay(ui));
            if (pass == 0) {
                CHECK(gpu_sdl_device_end_frame(device));
                continue;
            }
            CHECK(gpu_sdl_ui_compose_scene_and_overlay(
                ui, 320, 200, (BoatRect) { 0, 0, 160, 200 }, true, false, true, clear_bg));
            CHECK(gpu_sdl_ui_stats(ui).uploads == 0);
            layer = gpu_sdl_ui_begin_overlay(ui, 160, 100);
            CHECK(layer != NULL && gpu_sdl_ui_stats(ui).uploads == 1);
            boat_ui_canvas_fill_rect_i(layer, 0, 0, 160, 100, green);
            CHECK(gpu_sdl_ui_end_overlay(ui));
            layer
                = gpu_sdl_ui_begin_composite(ui, 320, 200, false, clear_bg, GPU_SDL_UI_BLEND_ALPHA);
            CHECK(layer != NULL);
            boat_ui_canvas_draw_texture(layer, gpu_sdl_ui_overlay_texture(ui),
                (BoatRect) { 0, 0, 160, 100 }, (BoatRect) { 160, 0, 160, 200 },
                (BoatColor) { 255, 255, 255, 255 }, false);
            CHECK(gpu_sdl_ui_end_composite(ui));
            CHECK(gpu_sdl_ui_stats(ui).uploads == 2 && gpu_sdl_ui_stats(ui).render_passes == 4);
            CHECK(gpu_sdl_ui_end_frame_readback_composite(ui, &image));
        }
        const uint8_t *left = &image.pixels[(100 * 320 + 80) * 4];
        const uint8_t *right = &image.pixels[(100 * 320 + 240) * 4];
        CHECK(left[0] == 255 && left[1] == 0 && right[0] == 0 && right[1] == 255);
        boat_image_free(&image);
    }

    // 5b. 2x (640x400 scene + crisp 320x200 HUD scaled 2x via premultiplied overlay + profiler
    //     with 5x7 fallback font + console_blur + scissor).
    CHECK(gpu_sdl_device_resize_targets(device, 640, 400));
    for (int pass = 0; pass < 2; ++pass) {
        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, NULL));

        BoatUiCanvas *ov = gpu_sdl_ui_begin_overlay(ui, 320, 200);
        CHECK(ov != NULL);
        boat_hud_draw_canvas(ov, hud_telem, 320, 200);
        boat_hud_draw_rearview_canvas(ov, gpu_sdl_ui_rearview_texture(rearview), 320, false, false);
        BoatRect mm_bounds = boat_minimap_bounds(&minimap, BOAT_MINIMAP_CORNER);
        mm_bounds.x = 316 - mm_bounds.width, mm_bounds.y = 4;
        boat_ui_canvas_draw_texture(ov, gpu_sdl_ui_wrap_texture(minimap_tex),
            (BoatRect) { 0, 0, (float)chart1->width, (float)chart1->height }, mm_bounds,
            (BoatColor) { 255, 255, 255, 255 }, false);
        CHECK(gpu_sdl_ui_end_overlay(ui));

        CHECK(gpu_sdl_ui_compose_scene_and_overlay(
            ui, 640, 400, (BoatRect) { 0, 0, 640, 400 }, true, false, true, clear_bg));

        BoatUiCanvas *comp
            = gpu_sdl_ui_begin_composite(ui, 640, 400, false, clear_bg, GPU_SDL_UI_BLEND_ALPHA);
        CHECK(comp != NULL);
        // Profiler (5x7 fallback font) clipped cleanly in the top-left corner.
        boat_ui_canvas_begin_scissor(comp, (BoatRect) { 12.0f, 12.0f, 188.0f, 170.0f });
        profiler_draw_canvas(comp, &prof, &psnap, (VirtualSize) { 320, 200 });
        boat_ui_canvas_end_scissor(comp);
        // Console blur panel + m5x7 BMFont text + clipped gold bar below profiler.
        BoatRect blur2x = { 12.0f, 192.0f, 188.0f, 66.0f };
        gpu_sdl_ui_draw_console_blur(comp, gpu_sdl_ui_composite_texture(ui), blur2x, blur2x);
        boat_ui_canvas_fill_rect(comp, blur2x, (BoatColor) { 8, 15, 22, 180 });
        boat_ui_canvas_stroke_rect(comp, blur2x, 1.0f, (BoatColor) { 90, 240, 255, 255 });
        boat_ui_canvas_text(
            comp, "METAL 2X HUD + BLUR", 20, 200, 12, (BoatColor) { 255, 249, 218, 255 });
        boat_ui_canvas_fallback_text(
            comp, "5X7 FALLBACK FONT", 20, 218, 10, (BoatColor) { 118, 196, 178, 255 });
        boat_ui_canvas_begin_scissor(comp, (BoatRect) { 20.0f, 234.0f, 76.0f, 12.0f });
        boat_ui_canvas_fill_rect_i(comp, 16, 230, 180, 22, (BoatColor) { 255, 218, 83, 255 });
        boat_ui_canvas_end_scissor(comp);
        CHECK(gpu_sdl_ui_end_composite(ui));

        // Also exercise live swapchain presentation of scene + premultiplied overlay.
        BoatScreenMetrics pres_layout = boat_screen_metrics(BOAT_RESOLUTION_2X, 320, 200, 960, 600);
        CHECK(gpu_sdl_ui_present_scene_and_overlay(ui, &pres_layout, true, true, clear_bg));

        CHECK(gpu_sdl_ui_end_frame_readback_composite(ui, pass == 0 ? &img_hud2x : &img_hud2x_rep));
    }
    int distinct_hud2x = 0;
    CHECK(check_ui_image_opaque_non_blank(&img_hud2x, 640, 400, &distinct_hud2x) == 0);
    size_t hud2x_bytes = (size_t)img_hud2x.width * (size_t)img_hud2x.height * 4u;
    uint32_t hud2x_hash1 = fnv1a_32(img_hud2x.pixels, hud2x_bytes);
    uint32_t hud2x_hash2 = fnv1a_32(img_hud2x_rep.pixels, hud2x_bytes);
    CHECK(hud2x_hash1 == hud2x_hash2);
    CHECK(memcmp(img_hud2x.pixels, img_hud2x_rep.pixels, hud2x_bytes) == 0);
    // Verify 2x scissor clipped gold bar strictly inside [20..96) x [234..246).
    {
        const uint8_t *inside = &img_hud2x.pixels[(240 * 640 + 50) * 4];
        const uint8_t *outside = &img_hud2x.pixels[(240 * 640 + 130) * 4];
        CHECK(inside[0] > 240 && inside[1] > 200 && inside[2] < 100);
        CHECK(!(outside[0] > 240 && outside[1] > 200 && outside[2] < 100));
    }

    // 6. RE3.4c: banked pose + Bayer-dithered ghost hull + cloth flag delta & 0-diff repeat.
    CHECK(gpu_sdl_device_resize_targets(device, 320, 200));
    BoatImage img_banked_no_ghost = { 0 };
    BoatImage img_banked_ghost = { 0 };
    BoatImage img_banked_ghost_rep = { 0 };
    unsigned banked_ghost_changed = 0;
    {
        BoatViewState banked = view_state;
        banked.boat.roll = 18.0f * BOAT_DEG2RAD;
        banked.boat.pitch = 4.0f * BOAT_DEG2RAD;
        banked.boat.velocity = (BoatVec2) { 3.0f, -12.0f };
        banked.boat.engine_angle = 0.35f;
        banked.skin = BOAT_SKIN_SWEDEN;

        BoatPresentation banked_pres = { 0 };
        boat_presentation_reset(&banked_pres);
        for (int tick = 0; tick < 24; ++tick) {
            boat_presentation_step_flag(
                &banked_pres.flag, &banked.boat, banked.time + (double)tick * BOAT_TICK_SECONDS);
        }

        static WaterfrontSceneFrame banked_frame;
        static WaterfrontSceneFrame banked_ghost_frame;
        BoatCamera close_cam = { .distance = 10.0f, .height = 4.5f };
        boat_scene_frame(&banked, &banked_pres, &world, close_cam, &banked_frame);
        banked_frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
        gpu_sdl_scene_set_grade(scene, waterfront_grade(WATERFRONT_DAYLIGHT_DAY));

        banked_ghost_frame = banked_frame;
        BoatViewState ghost_view = banked;
        float h = banked.boat.heading;
        ghost_view.boat.position.x += 5.0f * sinf(h) + 2.5f * cosf(h);
        ghost_view.boat.position.y += -5.0f * cosf(h) + 2.5f * sinf(h);
        ghost_view.skin = BOAT_SKIN_FINLAND;
        BoatVec3 cloth_shift = {
            -(ghost_view.boat.position.x - banked.boat.position.x),
            0.0f,
            ghost_view.boat.position.y - banked.boat.position.y,
        };
        BoatFlag ghost_cloth = banked_pres.flag;
        for (int i = 0; i < BOAT_FLAG_POINTS; ++i) {
            ghost_cloth.surface.points[i]
                = boat_vec3_add(ghost_cloth.surface.points[i], cloth_shift);
            ghost_cloth.previous[i] = boat_vec3_add(ghost_cloth.previous[i], cloth_shift);
        }
        WaterfrontPlayerState ghost_pose = { 0 };
        boat_player_pose(&ghost_view, &ghost_cloth, &ghost_pose);
        banked_ghost_frame.ghost_opacity = 0.6f;
        banked_ghost_frame.ghost_skin = ghost_view.skin;
        banked_ghost_frame.ghost_hull = ghost_pose.hull;
        banked_ghost_frame.ghost_cabin = ghost_pose.cabin;
        banked_ghost_frame.ghost_engine = ghost_pose.engine;
        banked_ghost_frame.ghost_flag = ghost_pose.flag;

        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &banked_frame, water_mesh, NULL));
        CHECK(gpu_sdl_device_present(device, true));
        CHECK(gpu_sdl_device_end_frame_readback(device, &img_banked_no_ghost));

        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &banked_ghost_frame, water_mesh, NULL));
        CHECK(gpu_sdl_device_present(device, true));
        CHECK(gpu_sdl_device_end_frame_readback(device, &img_banked_ghost));

        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &banked_ghost_frame, water_mesh, NULL));
        CHECK(gpu_sdl_device_present(device, true));
        CHECK(gpu_sdl_device_end_frame_readback(device, &img_banked_ghost_rep));

        CHECK(memcmp(img_banked_ghost.pixels, img_banked_ghost_rep.pixels, byte_count) == 0);
        CHECK(check_rendered_image(&img_banked_ghost, NULL) == 0);
        for (size_t p = 0; p < (size_t)img_banked_ghost.width * (size_t)img_banked_ghost.height;
            ++p) {
            if (memcmp(&img_banked_ghost.pixels[p * 4u], &img_banked_no_ghost.pixels[p * 4u], 4u)
                != 0) {
                ++banked_ghost_changed;
            }
        }
        CHECK(banked_ghost_changed > 10u);
    }

    // 7. RE3.4c: mapped river scenery + travelling ferry visibility, shadows & reflections delta.
    BoatImage img_ferry_with = { 0 };
    BoatImage img_ferry_with_rep = { 0 };
    BoatImage img_ferry_without = { 0 };
    unsigned ferry_changed = 0;
    {
        WaterfrontScenery river_scenery = { 0 };
        CHECK(waterfront_scenery_init(&river_scenery, &waterfront_city_river_map));
        CHECK(gpu_sdl_scene_bind_scenery(scene, &river_scenery));
        gpu_sdl_scene_set_shadows_enabled(scene, true);
        gpu_sdl_scene_set_reflections_enabled(scene, true);
        gpu_sdl_scene_set_grade(scene, waterfront_grade(WATERFRONT_DAYLIGHT_DAY));

        BoatWater river_water = boat_water_gentle();
        static WaterfrontSceneFrame ferry_frame;
        static WaterfrontSceneFrame ferry_frame_without;
        waterfront_scene_evaluate(40.0, river_water, &ferry_frame);
        ferry_frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
        CHECK(!ferry_frame.boating_basin && ferry_frame.traffic.vessel_count > 3
            && !ferry_frame.traffic.hidden[3]);

        WaterfrontVesselMotion fm = waterfront_traffic_motion(3, 40.0);
        BoatVec3 f_fwd = boat_vec3_norm(fm.velocity);
        BoatVec3 f_right = { -f_fwd.z, 0.0f, f_fwd.x };
        ferry_frame.camera = (View3D) {
            .position = boat_vec3_add(fm.position,
                boat_vec3_add(
                    boat_vec3_add(boat_vec3_scale(f_right, 32.0f), boat_vec3_scale(f_fwd, 12.0f)),
                    (BoatVec3) { 0.0f, 10.0f, 0.0f })),
            .target = boat_vec3_add(fm.position, (BoatVec3) { 0.0f, 2.0f, 0.0f }),
            .up = { 0.0f, 1.0f, 0.0f },
            .vertical_fov = 58.0f * BOAT_DEG2RAD,
            .near_plane = 0.25f,
            .far_plane = 1400.0f,
        };
        ferry_frame.player_active = true;
        ferry_frame.hide_player = true;
        ferry_frame.player_water = river_water;
        ferry_frame.player.hull = ferry_frame.player.cabin = ferry_frame.player.engine
            = (Transform3D) { .position
                  = { ferry_frame.camera.target.x, -100.0f, ferry_frame.camera.target.z },
                  .scale = { 1.0f, 1.0f, 1.0f } };

        ferry_frame_without = ferry_frame;
        ferry_frame_without.traffic.hidden[3] = true;

        const Mesh3D *river_patch = boat_water_patch(&water_cache, &waterfront_city_river_map,
            (BoatVec2) { ferry_frame.camera.target.x, ferry_frame.camera.target.z });
        CHECK(river_patch != NULL && river_patch->triangle_count > 0);

        GpuSdlSceneStats st_ferry_with = { 0 };
        GpuSdlSceneStats st_ferry_without = { 0 };

        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &ferry_frame, river_patch, &st_ferry_with));
        CHECK(gpu_sdl_device_present(device, true));
        CHECK(gpu_sdl_device_end_frame_readback(device, &img_ferry_with));

        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &ferry_frame, river_patch, NULL));
        CHECK(gpu_sdl_device_present(device, true));
        CHECK(gpu_sdl_device_end_frame_readback(device, &img_ferry_with_rep));

        (void)proteus_sdl_shell_poll_events(&shell, NULL, &ev);
        CHECK(gpu_sdl_device_begin_frame(device));
        CHECK(gpu_sdl_scene_render(scene, &ferry_frame_without, river_patch, &st_ferry_without));
        CHECK(gpu_sdl_device_present(device, true));
        CHECK(gpu_sdl_device_end_frame_readback(device, &img_ferry_without));

        CHECK(st_ferry_with.tiles_drawn > 0);
        CHECK(st_ferry_with.shadow_draw_calls > 0 && st_ferry_with.reflection_draw_calls > 0
            && st_ferry_with.reflections_active);
        CHECK(st_ferry_with.shadow_triangles > st_ferry_without.shadow_triangles);
        CHECK(memcmp(img_ferry_with.pixels, img_ferry_with_rep.pixels, byte_count) == 0);
        CHECK(check_rendered_image(&img_ferry_with, NULL) == 0);
        for (size_t p = 0; p < (size_t)img_ferry_with.width * (size_t)img_ferry_with.height; ++p) {
            if (memcmp(&img_ferry_with.pixels[p * 4u], &img_ferry_without.pixels[p * 4u], 4u)
                != 0) {
                ++ferry_changed;
            }
        }
        CHECK(ferry_changed > 5u);

        CHECK(gpu_sdl_scene_bind_scenery(scene, NULL));
        waterfront_scenery_destroy(&river_scenery);

        // Outer harbour: window quads stream in at the anchor, far cells switch level, and both
        // follow the anchor when it leaves.
        WaterfrontScenery outer_scenery = { 0 };
        CHECK(waterfront_scenery_init(&outer_scenery, &waterfront_outer_map));
        CHECK(gpu_sdl_scene_bind_scenery(scene, &outer_scenery));
        GpuSdlSceneStats arrive = { 0 };
        GpuSdlSceneStats stay = { 0 };
        GpuSdlSceneStats leave = { 0 };
        GpuSdlSceneStats full = { 0 };
        const struct {
            float x;
            bool detail;
            GpuSdlSceneStats *stats;
        } visits[] = {
            { 0.0f, true, &arrive },
            { 0.0f, true, &stay },
            { 0.0f, false, &full },
            { 50000.0f, true, &leave },
        };
        for (size_t i = 0; i < sizeof(visits) / sizeof(visits[0]); ++i) {
            ferry_frame.camera.target = (BoatVec3) { visits[i].x, 2.0f, 0.0f };
            ferry_frame.camera.position = (BoatVec3) { visits[i].x + 20.0f, 12.0f, 20.0f };
            gpu_sdl_scene_set_detail_enabled(scene, visits[i].detail);
            CHECK(gpu_sdl_device_begin_frame(device));
            CHECK(gpu_sdl_scene_render(scene, &ferry_frame, NULL, visits[i].stats));
            CHECK(gpu_sdl_device_end_frame(device));
        }
        gpu_sdl_scene_set_detail_enabled(scene, true);
        CHECK(arrive.window_cells > 0 && arrive.window_cells_expanded == arrive.window_cells);
        CHECK(stay.window_cells == arrive.window_cells && stay.window_cells_expanded == 0);
        CHECK(leave.window_cells == 0 && leave.window_cells_released == arrive.window_cells);
        CHECK(arrive.detail_far_cells > 0 && leave.detail_far_cells > arrive.detail_far_cells);
        CHECK(full.detail_far_cells == 0 && full.shadow_triangles > stay.shadow_triangles);
        CHECK(check_window_streaming(device, scene, &ferry_frame) == 0);
        // What a clearing holds is gone while it lasts, and back to the last pixel after it.
        BoatImage standing = { 0 }, cleared = { 0 }, back = { 0 };
        BoatImage *const clearings[] = { &standing, &cleared, &back };
        ferry_frame.camera.target = (BoatVec3) { 0, 2, 0 };
        ferry_frame.camera.position = (BoatVec3) { 20, 12, 20 };
        gpu_sdl_scene_set_detail_enabled(scene, false);
        for (int i = 0; i < 3; ++i) {
            ferry_frame.clearing_count = i == 1;
            ferry_frame.clearings[0]
                = (WaterfrontClearing) { .low = { -900, 1, -900 }, .high = { 900, 900, 900 } };
            CHECK(gpu_sdl_device_begin_frame(device));
            CHECK(gpu_sdl_scene_render(scene, &ferry_frame, NULL, NULL));
            CHECK(gpu_sdl_device_end_frame_readback(device, clearings[i]));
        }
        ferry_frame.clearing_count = 0;
        const size_t whole = (size_t)standing.width * (size_t)standing.height * 4u;
        CHECK(memcmp(standing.pixels, back.pixels, whole) == 0);
        CHECK(memcmp(standing.pixels, cleared.pixels, whole) != 0);
        boat_image_free(&standing);
        boat_image_free(&cleared);
        boat_image_free(&back);
        CHECK(gpu_sdl_scene_bind_scenery(scene, NULL));
        waterfront_scenery_destroy(&outer_scenery);
    }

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
    if (hud_1x_path && hud_1x_path[0] != '\0') {
        CHECK(boat_image_save_png_file(&img_hud1x, hud_1x_path));
    }
    if (hud_2x_path && hud_2x_path[0] != '\0') {
        CHECK(boat_image_save_png_file(&img_hud2x, hud_2x_path));
    }

    CHECK(check_live_resize(&shell, device, scene, &frame, water_mesh) == 0);

    printf("gpu_sdl_window=ok driver=%s device=\"%s\" size=%dx%d hdr=%d(post=%u) "
           "fallback=%d(graded_post=%u) aa=%d(post=%u) rearview=%dx%d(distinct=%d) "
           "hud1x=%dx%d(distinct=%d,hash=%08" PRIx32 ") hud2x=%dx%d(distinct=%d,hash=%08" PRIx32
           ") banked_ghost_diff=%u ferry_diff=%u "
           "distinct=%d/%d/%d hash_hdr=%08" PRIx32 " hash_fb=%08" PRIx32 " hash_aa=%08" PRIx32
           " hash_rv=%08" PRIx32 "\n",
        info.driver, info.device_name, img_hdr.width, img_hdr.height, st_hdr.hdr_active ? 1 : 0,
        st_hdr.post_draw_calls, st_fb.rgba8_hdr_fallback ? 1 : 0, st_fb_graded.post_draw_calls,
        st_aa.aa_active ? 1 : 0, st_aa.post_draw_calls, img_rv1.width, img_rv1.height, distinct_rv,
        img_hud1x.width, img_hud1x.height, distinct_hud1x, hud1x_hash1, img_hud2x.width,
        img_hud2x.height, distinct_hud2x, hud2x_hash1, banked_ghost_changed, ferry_changed,
        distinct_hdr, distinct_fb, distinct_aa, hdr_hash1, fb_hash1, aa_hash1, rv_hash1);

    boat_image_free(&img_ferry_with);
    boat_image_free(&img_ferry_with_rep);
    boat_image_free(&img_ferry_without);
    boat_image_free(&img_banked_no_ghost);
    boat_image_free(&img_banked_ghost);
    boat_image_free(&img_banked_ghost_rep);
    boat_image_free(&img_hud1x);
    boat_image_free(&img_hud1x_rep);
    boat_image_free(&img_hud2x);
    boat_image_free(&img_hud2x_rep);
    gpu_sdl_texture_destroy(device, minimap_tex);
    boat_minimap_destroy(&minimap);
    gpu_sdl_ui_destroy_font(ui, &ui_fonts.ui);
    gpu_sdl_ui_destroy_font(ui, &ui_fonts.compact);
    gpu_sdl_ui_destroy(ui);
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
    const char *hud_1x_path = NULL;
    const char *hud_2x_path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--window") == 0) {
            run_window = true;
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--aa-screenshot") == 0 && i + 1 < argc) {
            aa_screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--rearview-screenshot") == 0 && i + 1 < argc) {
            rv_screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--hud-1x-screenshot") == 0 && i + 1 < argc) {
            hud_1x_path = argv[++i];
        } else if (strcmp(argv[i], "--hud-2x-screenshot") == 0 && i + 1 < argc) {
            hud_2x_path = argv[++i];
        }
    }

    if (test_shader_bundle_metadata() != 0 || test_perspective_and_view_math() != 0
        || test_water_reflection_depth_and_domains() != 0 || test_facade_and_light_packing() != 0
        || test_viewport_layout() != 0 || test_mesh_packing_and_normals() != 0
        || test_instance_batching() != 0 || test_hdr_aa_fallback_and_bloom_policy() != 0
        || test_rearview_cadence_gating() != 0 || test_ui_canvas_scissor_and_quads() != 0
        || test_bmfont_and_fallback_parity() != 0 || test_screen_overlay_sizing() != 0) {
        return 1;
    }
    if (run_window
        && test_live_metal_window(
               screenshot_path, aa_screenshot_path, rv_screenshot_path, hud_1x_path, hud_2x_path)
            != 0) {
        return 1;
    }
    puts(run_window ? "gpu_sdl_window pass" : "gpu_sdl=ok");
    return 0;
}
