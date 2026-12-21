/* Display-free unit tests for proteus_gpu_sdl math/packing/batching/viewport,
 * plus opt-in --window [--screenshot <path.png>] live SDL_GPU / Metal verification. */
#include "core/boat.h"
#include "core/boat_location.h"
#include "core/boat_math.h"
#include "core/boat_world.h"
#include "platform/boat_image.h"
#include "platform/sdl_shell.h"
#include "render/boat_presentation.h"
#include "render/boat_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_scene.h"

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
    // Every triangle of the unit cube must point outward from the origin.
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
    // Flat: left slope has normal.x < 0, right slope has normal.x > 0.
    CHECK(flat.vertices[1].normal[0] < -0.5f && flat.vertices[4].normal[0] > 0.5f);
    // Smooth: shared ridge vertex (index 2 in tri 0 -> vert 1, index 2 in tri 1 -> vert 4) averages
    // symmetric slopes toward +Y (normal.x near 0, normal.y > 0.99).
    CHECK(fabsf(smooth.vertices[1].normal[0]) < 1e-4f && smooth.vertices[1].normal[1] > 0.99f);
    CHECK(fabsf(smooth.vertices[4].normal[0]) < 1e-4f && smooth.vertices[4].normal[1] > 0.99f);
    // Per-triangle colors remain preserved.
    CHECK(smooth.vertices[0].color[0] == 200 && smooth.vertices[3].color[2] == 220);

    // Subset packing: pack only triangle 1.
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
    CHECK(gpu_sdl_batch_add(&batch, 2, 0, true, id, c2, true));

    CHECK(batch.instance_count == 7);
    CHECK(batch.run_count == 4);
    CHECK(batch.runs[0].mesh_id == 1 && batch.runs[0].first_instance == 0
        && batch.runs[0].instance_count == 3 && !batch.runs[0].double_sided);
    CHECK(batch.runs[1].texture_id == 1 && batch.runs[1].first_instance == 3
        && batch.runs[1].instance_count == 1);
    CHECK(batch.runs[2].double_sided && batch.runs[2].first_instance == 4
        && batch.runs[2].instance_count == 2);
    CHECK(batch.runs[3].mesh_id == 2 && batch.runs[3].first_instance == 6
        && batch.runs[3].instance_count == 1);
    CHECK(NEAR(batch.instances[1].emissive, 1.0f, 1e-5f));
    CHECK(NEAR(batch.instances[0].color[0], 1.0f, 1e-5f)
        && NEAR(batch.instances[0].color[2], 0.0f, 1e-5f));

    gpu_sdl_batch_reset(&batch);
    CHECK(batch.instance_count == 0 && batch.run_count == 0);
    gpu_sdl_batch_destroy(&batch);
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

static int test_live_metal_window(const char *screenshot_path)
{
    ProteusSdlShell shell = { 0 };
    ProteusSdlWindowConfig wcfg = {
        .title = "Proteus RE3.2 SDL_GPU Verification",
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
#endif

    GpuSdlScene *scene = gpu_sdl_scene_create(device);
    if (!scene) {
        fprintf(stderr, "gpu_sdl_scene_create failed: %s\n", gpu_sdl_device_error(device));
        gpu_sdl_device_destroy(device);
        proteus_sdl_shell_close(&shell);
        return 1;
    }

    // Build a genuine basin WaterfrontSceneFrame + water surface mesh (no external files).
    BoatWorldResources resources = { 0 };
    const BoatWorldDefinition *def = boat_location(BOAT_LOCATION_BASIN);
    CHECK(def != NULL);
    CHECK(boat_world_resources_init(&resources, def));
    BoatWorld world = { 0 };
    boat_world_init(&world, &resources, (BoatWater) { 0 });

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
    frame.lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
    // Add a couple of extra colored instanced landmarks in front of the camera so depth/instancing
    // and vertex/object colors are strongly exercised in the frame.
    if (frame.scenery_count + 2 <= 3072) {
        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { -5.0f, 1.8f, 14.0f },
            .rotation = { 0.0f, 0.35f, 0.0f },
            .scale = { 3.0f, 3.6f, 3.0f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 196, 78, 58, 255 };
        frame.scenery[frame.scenery_count].emissive = false;
        frame.scenery_count++;

        frame.scenery[frame.scenery_count].transform = (Transform3D) {
            .position = { 6.0f, 1.4f, 16.0f },
            .rotation = { 0.0f, -0.25f, 0.0f },
            .scale = { 2.6f, 2.8f, 2.6f },
        };
        frame.scenery[frame.scenery_count].color = (BoatColor) { 232, 198, 86, 255 };
        frame.scenery[frame.scenery_count].emissive = false;
        frame.scenery_count++;
    }

    BoatImage img1 = { 0 };
    BoatImage img2 = { 0 };
    GpuSdlSceneStats stats1 = { 0 };
    GpuSdlSceneStats stats2 = { 0 };

    ProteusSdlFrameEvents ev;
    (void)proteus_sdl_shell_poll_events(&shell, &ev);

    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &stats1));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img1));

    (void)proteus_sdl_shell_poll_events(&shell, &ev);

    CHECK(gpu_sdl_device_begin_frame(device));
    CHECK(gpu_sdl_scene_render(scene, &frame, water_mesh, &stats2));
    CHECK(gpu_sdl_device_present(device, true));
    CHECK(gpu_sdl_device_end_frame_readback(device, &img2));

    CHECK(img1.width == 320 && img1.height == 200);
    CHECK(img2.width == 320 && img2.height == 200);
    CHECK(stats1.draw_calls >= 3 && stats1.instances >= 10 && stats1.triangles >= 50);
    CHECK(stats1.draw_calls == stats2.draw_calls && stats1.triangles == stats2.triangles);

    size_t byte_count = (size_t)img1.width * (size_t)img1.height * 4u;
    uint32_t hash1 = fnv1a_32(img1.pixels, byte_count);
    uint32_t hash2 = fnv1a_32(img2.pixels, byte_count);
    CHECK(hash1 == hash2);
    CHECK(memcmp(img1.pixels, img2.pixels, byte_count) == 0);

    // Check non-blank pixels, opaque alpha, distinct colors, sky vs water/boat contrast.
    uint8_t seen[4096] = { 0 };
    int distinct = 0;
    int sky_blue_pixels = 0;
    int lower_non_black = 0;
    for (int y = 0; y < img1.height; ++y) {
        for (int x = 0; x < img1.width; ++x) {
            const uint8_t *px = &img1.pixels[((size_t)y * (size_t)img1.width + (size_t)x) * 4u];
            CHECK(px[3] == 255);
            unsigned key = ((unsigned)(px[0] >> 4) << 8) | ((unsigned)(px[1] >> 4) << 4)
                | (unsigned)(px[2] >> 4);
            if (!seen[key]) {
                seen[key] = 1;
                ++distinct;
            }
            if (y < 40 && px[2] > px[0] && px[2] > 120) {
                ++sky_blue_pixels;
            }
            if (y >= 100 && (px[0] > 10 || px[1] > 10 || px[2] > 10)) {
                ++lower_non_black;
            }
        }
    }
    CHECK(distinct >= 12);
    CHECK(sky_blue_pixels > 500);
    CHECK(lower_non_black > 5000);

    if (screenshot_path && screenshot_path[0] != '\0') {
        CHECK(boat_image_flip_horizontal(&img1));
        CHECK(boat_image_save_png_file(&img1, screenshot_path));
    }

    printf("gpu_sdl_window=ok driver=%s device=\"%s\" size=%dx%d draws=%u instances=%u "
           "triangles=%u distinct_colors=%d repeat_fnv1a=%08" PRIx32 "\n",
        info.driver, info.device_name, img1.width, img1.height, stats1.draw_calls, stats1.instances,
        stats1.triangles, distinct, hash1);

    boat_image_free(&img1);
    boat_image_free(&img2);
    boat_water_mesh_cache_destroy(&water_cache);
    boat_world_resources_destroy(&resources);
    gpu_sdl_scene_destroy(scene);
    gpu_sdl_device_destroy(device);
    proteus_sdl_shell_close(&shell);
    return 0;
}

int main(int argc, char **argv)
{
    bool run_window = false;
    const char *screenshot_path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--window") == 0) {
            run_window = true;
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        }
    }

    if (test_perspective_and_view_math() != 0 || test_viewport_layout() != 0
        || test_mesh_packing_and_normals() != 0 || test_instance_batching() != 0) {
        return 1;
    }
    if (run_window && test_live_metal_window(screenshot_path) != 0) {
        return 1;
    }
    puts(run_window ? "gpu_sdl_window pass" : "gpu_sdl=ok");
    return 0;
}
