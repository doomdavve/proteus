#include "external/glad.h"
#include "raylib.h"
#include "raymath.h"
#include "render/renderer_gpu.h"
#include "rlgl.h"
#include "support/boat_test_scenery.h"
#if !defined(__EMSCRIPTEN__)
#include "tools/review_sdl_host.h"
#endif

#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PROTEUS_ASSET_DIR
#define PROTEUS_ASSET_DIR "assets"
#endif

// Native GL spies restricted to the sky mask texture. They observe the real upload calls rather
// than trusting a renderer report; the test installs them only after warm-up and restores them.
static PFNGLTEXIMAGE2DPROC real_tex_image;
static PFNGLTEXSUBIMAGE2DPROC real_tex_sub_image;
static GLuint spy_sky_texture;
static int spy_sky_tex_image_calls, spy_sky_tex_sub_image_calls;

static void GLAD_API_PTR spy_tex_image(GLenum target, GLint level, GLint internalformat,
    GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels)
{
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    if ((GLuint)bound == spy_sky_texture)
        ++spy_sky_tex_image_calls;
    real_tex_image(target, level, internalformat, width, height, border, format, type, pixels);
}

static void GLAD_API_PTR spy_tex_sub_image(GLenum target, GLint level, GLint xoffset, GLint yoffset,
    GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels)
{
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    if ((GLuint)bound == spy_sky_texture)
        ++spy_sky_tex_sub_image_calls;
    real_tex_sub_image(target, level, xoffset, yoffset, width, height, format, type, pixels);
}

static bool install_sky_spies(GLuint texture)
{
    real_tex_image = glad_glTexImage2D;
    real_tex_sub_image = glad_glTexSubImage2D;
    if (real_tex_image == NULL || real_tex_sub_image == NULL)
        return false;
    spy_sky_texture = texture;
    spy_sky_tex_image_calls = spy_sky_tex_sub_image_calls = 0;
    glad_glTexImage2D = spy_tex_image;
    glad_glTexSubImage2D = spy_tex_sub_image;
    return true;
}

static void restore_sky_spies(void)
{
    if (real_tex_image != NULL)
        glad_glTexImage2D = real_tex_image;
    if (real_tex_sub_image != NULL)
        glad_glTexSubImage2D = real_tex_sub_image;
    real_tex_image = NULL;
    real_tex_sub_image = NULL;
}

typedef struct {
    int width;
    int height;
} FixtureSize;

typedef struct {
    FixtureSize size;
    const char *screenshot_path;
    int frames;
    bool visible;
    bool check;
    bool invalid_shader;
    bool city;
    bool lighting;
    bool shadows;
    bool atmosphere;
    bool reflections;
    bool shadow_map_view;
    int shadow_map_size;
    float time;
    bool renderer_sdl;
} FixtureOptions;

static const FixtureSize SUPPORTED_SIZES[] = {
    { 320, 180 },
    { 320, 200 },
    { 320, 240 },
};

static void print_usage(const char *program)
{
    printf("Usage: %s [--check] [--visible] [--frames N] [--screenshot FILE]\n", program);
    printf("       %s [--city --time SECONDS] [--lights on|off] [--shadows on|off] [--atmosphere "
           "on|off] [--reflections on|off]\n",
        program);
    printf("       %s [--city --shadow-map] [--resolution WIDTHxHEIGHT]\n", program);
    printf("Options:\n");
    printf("  --check                 verify depth, orientation, target resizing, capture, and "
           "city sky\n");
    printf("  --visible               present the virtual target in a window\n");
    printf("  --frames N              visible frames to present (default: 1)\n");
    printf("  --resolution WIDTHxHEIGHT (default: 320x200)\n");
    printf("  --screenshot FILE       export the virtual target as a PNG\n");
    printf("  --invalid-shader        verify a shader error fails without a fallback\n");
    printf("  --city                  render the static waterfront GPU scene\n");
    printf("  --time SECONDS          city actor time, fixed dock view (default: 0)\n");
    printf("  --lights on|off         city local-light diagnostic switch (default: on)\n");
    printf("  --shadows on|off        city directional-shadow diagnostic switch (default: on)\n");
    printf("  --atmosphere on|off     city distance-atmosphere diagnostic switch (default: on)\n");
    printf("  --reflections on|off    city water-reflection diagnostic switch (default: on)\n");
    printf("  --shadow-resolution N   directional-shadow map size: 512 or 1024 (default: 1024)\n");
    printf("  --shadow-map            export/present the light-frustum depth-map diagnostic\n");
    printf("  --renderer gpu|sdl      select backend (default: gpu)\n");
}

static bool parse_count(const char *text, int *value)
{
    char *end = NULL;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || parsed < 1 || parsed > INT_MAX)
        return false;
    *value = (int)parsed;
    return true;
}

static bool parse_time(const char *text, float *value)
{
    char *end = NULL;
    float parsed = strtof(text, &end);
    if (text[0] == '\0' || *end != '\0' || parsed < 0.0f)
        return false;
    *value = parsed;
    return true;
}

static bool parse_size(const char *text, FixtureSize *size)
{
    for (size_t i = 0; i < sizeof(SUPPORTED_SIZES) / sizeof(SUPPORTED_SIZES[0]); ++i) {
        char candidate[32];
        snprintf(candidate, sizeof(candidate), "%dx%d", SUPPORTED_SIZES[i].width,
            SUPPORTED_SIZES[i].height);
        if (strcmp(candidate, text) == 0) {
            *size = SUPPORTED_SIZES[i];
            return true;
        }
    }
    return false;
}

static bool parse_options(int argc, char **argv, FixtureOptions *options)
{
    *options = (FixtureOptions) {
        .size = { 320, 200 },
        .frames = 1,
        .lighting = true,
        .shadows = true,
        .atmosphere = true,
        .reflections = true,
        .shadow_map_size = WATERFRONT_GPU_SHADOW_MAP_SIZE,
    };

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--check") == 0) {
            options->check = true;
        } else if (strcmp(argv[i], "--visible") == 0) {
            options->visible = true;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            if (!parse_count(argv[++i], &options->frames)) {
                fprintf(stderr, "Invalid frame count: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            if (!parse_size(argv[++i], &options->size)) {
                fprintf(stderr, "Unsupported resolution: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            options->screenshot_path = argv[++i];
        } else if (strcmp(argv[i], "--invalid-shader") == 0) {
            options->invalid_shader = true;
        } else if (strcmp(argv[i], "--city") == 0) {
            options->city = true;
        } else if (strcmp(argv[i], "--lights") == 0 && i + 1 < argc) {
            const char *lighting = argv[++i];
            if (strcmp(lighting, "on") == 0)
                options->lighting = true;
            else if (strcmp(lighting, "off") == 0)
                options->lighting = false;
            else {
                fprintf(stderr, "Lights must be on or off: %s\n", lighting);
                return false;
            }
        } else if (strcmp(argv[i], "--shadows") == 0 && i + 1 < argc) {
            const char *shadows = argv[++i];
            if (strcmp(shadows, "on") == 0)
                options->shadows = true;
            else if (strcmp(shadows, "off") == 0)
                options->shadows = false;
            else {
                fprintf(stderr, "Shadows must be on or off: %s\n", shadows);
                return false;
            }
        } else if (strcmp(argv[i], "--atmosphere") == 0 && i + 1 < argc) {
            const char *atmosphere = argv[++i];
            if (strcmp(atmosphere, "on") == 0)
                options->atmosphere = true;
            else if (strcmp(atmosphere, "off") == 0)
                options->atmosphere = false;
            else {
                fprintf(stderr, "Atmosphere must be on or off: %s\n", atmosphere);
                return false;
            }
        } else if (strcmp(argv[i], "--reflections") == 0 && i + 1 < argc) {
            const char *reflections = argv[++i];
            if (strcmp(reflections, "on") == 0)
                options->reflections = true;
            else if (strcmp(reflections, "off") == 0)
                options->reflections = false;
            else {
                fprintf(stderr, "Reflections must be on or off: %s\n", reflections);
                return false;
            }
        } else if (strcmp(argv[i], "--shadow-map") == 0) {
            options->shadow_map_view = true;
        } else if (strcmp(argv[i], "--shadow-resolution") == 0 && i + 1 < argc) {
            if (!parse_count(argv[++i], &options->shadow_map_size)
                || (options->shadow_map_size != 512
                    && options->shadow_map_size != WATERFRONT_GPU_SHADOW_MAP_SIZE)) {
                fprintf(stderr, "Shadow resolution must be 512 or 1024: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            if (!parse_time(argv[++i], &options->time)) {
                fprintf(stderr, "Invalid scene time: %s\n", argv[i]);
                return false;
            }
        } else if (strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            const char *name = argv[++i];
            if (strcmp(name, "sdl") == 0) {
                options->renderer_sdl = true;
            } else if (strcmp(name, "gpu") == 0) {
                options->renderer_sdl = false;
            } else {
                fprintf(stderr, "Unsupported renderer: %s\n", name);
                return false;
            }
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            exit(0);
        } else {
            fprintf(stderr, "Unknown or incomplete option: %s\n", argv[i]);
            return false;
        }
    }

    if (options->invalid_shader
        && (options->check || options->visible || options->screenshot_path || options->city)) {
        fprintf(stderr, "--invalid-shader cannot be combined with rendering options\n");
        return false;
    }
    if (options->shadow_map_view && !options->city) {
        fprintf(stderr, "--shadow-map requires --city\n");
        return false;
    }
    if (options->shadow_map_view && !options->shadows) {
        fprintf(stderr, "--shadow-map requires --shadows on\n");
        return false;
    }
    return true;
}

// Checks one tile's facade mesh, adding its triangles per material family to FAMILIES.
static bool verify_facade_mapping(const Mesh *mesh, int *families)
{
    if (mesh->vertexCount % 6 != 0)
        return false;
    for (int i = 0; i < mesh->vertexCount; i += 3) {
        int kind = mesh->colors[i * 4 + 3];
        if (kind < 1 || kind >= WATERFRONT_FACADE_COUNT)
            return false;
        ++families[kind];
        for (int j = i; j < i + 3; ++j) {
            if (mesh->colors[j * 4 + 3] != kind || !isfinite(mesh->texcoords[j * 2])
                || !isfinite(mesh->texcoords[j * 2 + 1]) || mesh->texcoords[j * 2] < -.001f
                || fabsf(mesh->texcoords[j * 2 + 1]
                       - (mesh->vertices[j * 3 + 1] - mesh->vertices[i * 3 + 1]))
                    > .001f) // Rows start at the wall's base corner, vertex zero.
                return false;
            for (int k = i; k < j; ++k) {
                float dx = mesh->vertices[j * 3] - mesh->vertices[k * 3];
                float dz = mesh->vertices[j * 3 + 2] - mesh->vertices[k * 3 + 2];
                if (fabsf(hypotf(dx, dz) - fabsf(mesh->texcoords[j * 2] - mesh->texcoords[k * 2]))
                    > .003f)
                    return false; // One UV metre must remain one metre on angled walls.
            }
        }
        if (i % 6 == 0) {
            // Shared corners of a,c,b / a,d,c must have identical UVs and palette.
            for (int axis = 0; axis < 2; ++axis)
                if (fabsf(mesh->texcoords[i * 2 + axis] - mesh->texcoords[(i + 3) * 2 + axis])
                        > .001f
                    || fabsf(mesh->texcoords[(i + 1) * 2 + axis]
                           - mesh->texcoords[(i + 5) * 2 + axis])
                        > .001f)
                    return false;
            if (memcmp(&mesh->colors[i * 4], &mesh->colors[(i + 3) * 4], 4) != 0)
                return false;
        }
    }
    return true;
}

static Mesh material_probe_plane(void)
{
    Mesh mesh = { .vertexCount = 6, .triangleCount = 2 };
    mesh.vertices = MemAlloc(18 * sizeof(float));
    mesh.normals = MemAlloc(18 * sizeof(float));
    mesh.texcoords = MemAlloc(12 * sizeof(float));
    mesh.colors = MemAlloc(24);
    if (!mesh.vertices || !mesh.normals || !mesh.texcoords || !mesh.colors) {
        UnloadMesh(mesh);
        return (Mesh) { 0 };
    }
    static const Vector3 corners[]
        = { { -256, 0, -256 }, { 256, 0, -256 }, { 256, 0, 256 }, { -256, 0, 256 } };
    static const int order[] = { 0, 2, 1, 0, 3, 2 };
    for (int i = 0; i < 6; ++i) {
        Vector3 p = corners[order[i]];
        memcpy(&mesh.vertices[i * 3], &p, sizeof(p));
        mesh.normals[i * 3] = mesh.normals[i * 3 + 2] = 0;
        mesh.normals[i * 3 + 1] = 1;
        mesh.texcoords[i * 2] = mesh.texcoords[i * 2 + 1] = 0;
    }
    memset(mesh.colors, 255, 24);
    UploadMesh(&mesh, true);
    return mesh;
}

static bool verify_surface_materials(WaterfrontGpuScene *scene, bool facade)
{
    int triangles[WATERFRONT_GROUND_COUNT] = { 0 };
    for (int t = 0; t < scene->quay.count; ++t) {
        const Mesh *quay = &scene->quay.meshes[t];
        for (int i = 0; i < quay->vertexCount; i += 3) {
            float encoded = quay->texcoords[i * 2];
            if (!isfinite(encoded) || encoded < 1 || encoded >= WATERFRONT_GROUND_COUNT
                || encoded != floorf(encoded))
                return false;
            ++triangles[(int)encoded];
            for (int v = i; v < i + 3; ++v)
                if (quay->texcoords[v * 2] != encoded || quay->normals[v * 3 + 1] < .95f)
                    return false;
        }
    }
    for (int i = 1; i < WATERFRONT_GROUND_COUNT; ++i)
        if (triangles[i] < 20)
            return false;
    // Each tile's facade mesh keeps its wall pairs together.
    if (facade) {
        int families[WATERFRONT_FACADE_COUNT] = { 0 };
        for (int t = 0; t < scene->facades.count; ++t)
            if (!verify_facade_mapping(&scene->facades.meshes[t], families))
                return false;
        for (int i = 1; i < WATERFRONT_FACADE_COUNT; ++i) {
            printf("facade_family=%d triangles=%d\n", i, families[i]);
            if (families[i] < 20)
                return false;
        }
    }
    int pass_location = GetShaderLocation(scene->shader, facade ? "facadePass" : "groundPass");
    if (pass_location < 0)
        return false;

    // Exercise the actual material shader with identical neutral base colours.
    // Near probes must retain detail; far probes must tolerate a tiny camera shift.
    RenderTexture2D target = LoadRenderTexture(64, 64);
    Mesh plane = material_probe_plane();
    bool ok = IsRenderTextureValid(target) && plane.vaoId != 0;
    if (!ok)
        goto cleanup;
    int zero = 0, one = 1;
    float none = 0, white[] = { 1, 1, 1 }, neutral[] = { .7f, .7f, .7f, 1 };
    const char *off[] = { "emissive", "shadowsEnabled", "atmosphereEnabled", "localLightCount" };
    for (size_t i = 0; i < sizeof(off) / sizeof(off[0]); ++i)
        SetShaderValue(
            scene->shader, GetShaderLocation(scene->shader, off[i]), &zero, SHADER_UNIFORM_INT);
    SetShaderValue(scene->shader, pass_location, &one, SHADER_UNIFORM_INT);
    SetShaderValue(scene->shader, GetShaderLocation(scene->shader, "ambientColor"), white,
        SHADER_UNIFORM_VEC3);
    SetShaderValue(scene->shader, GetShaderLocation(scene->shader, "directionalDirection"), white,
        SHADER_UNIFORM_VEC3);
    SetShaderValue(scene->shader, GetShaderLocation(scene->shader, "directionalIntensity"), &none,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(scene->shader, GetShaderLocation(scene->shader, "objectColor"), neutral,
        SHADER_UNIFORM_VEC4);
    float means[WATERFRONT_GROUND_COUNT] = { 0 };
    int kind_count = facade ? WATERFRONT_FACADE_COUNT : WATERFRONT_GROUND_COUNT;
    for (int kind = 1; kind < kind_count; ++kind) {
        for (int v = 0; v < plane.vertexCount; ++v) {
            plane.texcoords[v * 2] = facade ? plane.vertices[v * 3] : (float)kind;
            plane.texcoords[v * 2 + 1] = facade ? plane.vertices[v * 3 + 2] + 512 : 0;
            plane.colors[v * 4 + 3] = facade ? (unsigned char)kind : 255;
        }
        UpdateMeshBuffer(plane, 1, plane.texcoords, plane.vertexCount * 2 * (int)sizeof(float), 0);
        UpdateMeshBuffer(plane, 3, plane.colors, plane.vertexCount * 4, 0);
        unsigned char previous[64 * 64];
        int drift = 0, near_range = 0;
        for (int sample = 0; sample < 3; ++sample) {
            float offset = sample == 2 ? .02f : 0;
            Camera3D camera = { .position = { offset, 20, 0 },
                .target = { offset, 0, 0 },
                .up = { 0, 0, -1 },
                .fovy = sample == 0 ? 4 : 256,
                .projection = CAMERA_ORTHOGRAPHIC };
            BeginTextureMode(target);
            ClearBackground(BLACK);
            BeginMode3D(camera);
            DrawMesh(plane, scene->city_material, MatrixIdentity());
            EndMode3D();
            EndTextureMode();
            Image image = LoadImageFromTexture(target.texture);
            if (!image.data) {
                ok = false;
                break;
            }
            int low = 255, high = 0;
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 64; ++x) {
                    Color pixel = GetImageColor(image, x, y);
                    int value = pixel.r;
                    if (pixel.a != 255)
                        ok = false; // Facade alpha is metadata, never output transparency.
                    if (value < low)
                        low = value;
                    if (value > high)
                        high = value;
                    if (sample == 0)
                        means[kind] += value / 4096.0f;
                    if (sample == 1)
                        previous[y * 64 + x] = (unsigned char)value;
                    if (sample == 2) {
                        int delta = abs(value - previous[y * 64 + x]);
                        if (delta > drift)
                            drift = delta;
                    }
                }
            if (sample == 0)
                near_range = high - low;
            if (low < 100 || high > 230)
                ok = false;
            UnloadImage(image);
        }
        printf("%s_material=%d mean=%.2f near_range=%d far_shift_max=%d\n",
            facade ? "facade" : "ground", kind, means[kind], near_range, drift);
        if (near_range < 3 || drift > 2)
            ok = false;
    }
    if (!facade && means[WATERFRONT_GROUND_ASPHALT] + 3 >= means[WATERFRONT_GROUND_CONCRETE])
        ok = false;
    if (facade
        && (means[WATERFRONT_FACADE_BRICK] + 2 >= means[WATERFRONT_FACADE_PLASTER]
            || fabsf(means[WATERFRONT_FACADE_PANEL] - means[WATERFRONT_FACADE_PLASTER]) < .5f))
        ok = false;
    SetShaderValue(scene->shader, pass_location, &zero, SHADER_UNIFORM_INT);
cleanup:
    if (plane.vaoId != 0)
        UnloadMesh(plane);
    if (target.id != 0)
        UnloadRenderTexture(target);
    if (!ok)
        fprintf(stderr, "GPU %s material classification/filtering check failed\n",
            facade ? "facade" : "ground");
    return ok;
}

// Probe the production city shader with controlled occluder depths. This catches a missing
// far sampler/matrix and checks that nearby detail wins and both boundaries blend to lit.
static bool verify_shadow_cascades(WaterfrontGpuScene *scene)
{
    RenderTexture2D target = LoadRenderTexture(16, 16);
    Image black = GenImageColor(1, 1, BLACK), white = GenImageColor(1, 1, WHITE);
    Texture2D depths[] = { LoadTextureFromImage(black), LoadTextureFromImage(white) };
    UnloadImage(black);
    UnloadImage(white);
    Mesh plane = material_probe_plane();
    bool ok = IsRenderTextureValid(target) && depths[0].id && depths[1].id && plane.vaoId;
    if (!ok)
        goto cleanup;
    Shader shader = scene->shader;
    int zero = 0, one = 1;
    const char *off[]
        = { "emissive", "groundPass", "facadePass", "atmosphereEnabled", "localLightCount" };
    for (size_t i = 0; i < sizeof(off) / sizeof(off[0]); ++i)
        SetShaderValue(shader, GetShaderLocation(shader, off[i]), &zero, SHADER_UNIFORM_INT);
    float ambient[] = { .2f, .2f, .2f }, sun[] = { 0, 1, 0 }, color[] = { 1, 1, 1, 1 };
    float intensity = .7f;
    SetShaderValue(shader, GetShaderLocation(shader, "ambientColor"), ambient, SHADER_UNIFORM_VEC3);
    SetShaderValue(
        shader, GetShaderLocation(shader, "directionalColor"), color, SHADER_UNIFORM_VEC3);
    SetShaderValue(
        shader, GetShaderLocation(shader, "directionalDirection"), sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "directionalIntensity"), &intensity,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "objectColor"), color, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader, GetShaderLocation(shader, "shadowsEnabled"), &one, SHADER_UNIFORM_INT);
    Matrix view = MatrixLookAt((Vector3) { 0, 600, 0 }, (Vector3) { 0 }, (Vector3) { 0, 0, -1 });
    SetShaderValueMatrix(shader, GetShaderLocation(shader, "lightViewProjection"),
        MatrixMultiply(view, MatrixOrtho(-48, 48, -48, 48, .25, 1400)));
    SetShaderValueMatrix(shader, GetShaderLocation(shader, "farLightViewProjection"),
        MatrixMultiply(
            MatrixLookAt((Vector3) { 0, 1000, 0 }, (Vector3) { 0 }, (Vector3) { 0, 0, -1 }),
            MatrixOrtho(-384, 384, -384, 384, .25, 2200)));
    const float positions[] = { 0, 40, 96, 300, 344, 380, 400, 96 };
    int values[8] = { 0 };
    for (int i = 0; i < 8; ++i) {
        int far_enabled = i != 7;
        SetShaderValue(shader, GetShaderLocation(shader, "farShadowsEnabled"), &far_enabled,
            SHADER_UNIFORM_INT);
        Camera3D camera = { .position = { positions[i], 20, 0 },
            .target = { positions[i], 0, 0 },
            .up = { 0, 0, -1 },
            .fovy = 2,
            .projection = CAMERA_ORTHOGRAPHIC };
        BeginTextureMode(target);
        ClearBackground(MAGENTA);
        BeginMode3D(camera);
        rlEnableShader(shader.id);
        // Near is fully lit, far is occluded: centre stays lit, transition darkens, far fades.
        int slots[] = { 10, 15 };
        const char *samplers[] = { "shadowMap", "farShadowMap" };
        for (int map = 0; map < 2; ++map) {
            rlActiveTextureSlot(slots[map]);
            rlEnableTexture(depths[1 - map].id);
            rlSetUniform(
                GetShaderLocation(shader, samplers[map]), &slots[map], SHADER_UNIFORM_INT, 1);
        }
        rlActiveTextureSlot(0);
        // Translate the probe plane as well so the distant samples still have geometry.
        DrawMesh(plane, scene->city_material, MatrixTranslate(positions[i], 0, 0));
        EndMode3D();
        EndTextureMode();
        Image image = LoadImageFromTexture(target.texture);
        if (!image.data) {
            ok = false;
            break;
        }
        values[i] = GetImageColor(image, 8, 8).r;
        UnloadImage(image);
    }
    printf("shadow_cascades=%d,%d,%d,%d,%d,%d,%d off=%d\n", values[0], values[1], values[2],
        values[3], values[4], values[5], values[6], values[7]);
    ok = ok && values[0] > values[1] && values[1] > values[2] && abs(values[2] - values[3]) <= 2
        && values[4] > values[3] && values[4] < values[5] && abs(values[5] - values[6]) <= 2
        && abs(values[0] - values[6]) <= 2 && abs(values[7] - values[0]) <= 2;
cleanup:
    if (plane.vaoId)
        UnloadMesh(plane);
    if (target.id)
        UnloadRenderTexture(target);
    for (int i = 0; i < 2; ++i)
        if (depths[i].id)
            UnloadTexture(depths[i]);
    if (!ok)
        fprintf(stderr, "GPU shadow cascade coverage/blending check failed\n");
    return ok;
}

static bool verify_sky_targets(WaterfrontGpuScene *scene)
{
    const FixtureSize sizes[] = { { 320, 200 }, { 320, 240 }, { 1280, 800 }, { 1280, 960 } };
    // Look entirely above the city: every pixel must come from the same panorama as the CPU.
    // The large window deliberately differs from both native and supersampled render targets.
    int window_width = GetScreenWidth(), window_height = GetScreenHeight();
    SetWindowSize(960, 800);
    BeginDrawing();
    ClearBackground(BLACK);
    EndDrawing();
    bool ok = true;
    for (size_t size = 0; ok && size < sizeof(sizes) / sizeof(*sizes); ++size) {
        int width = sizes[size].width, height = sizes[size].height;
        RenderTexture2D target = LoadRenderTexture(width, height);
        BoatColor *reference = malloc((size_t)width * height * sizeof(*reference));
        if (!IsRenderTextureValid(target) || !reference) {
            if (target.id)
                UnloadRenderTexture(target);
            free(reference);
            ok = false;
            break;
        }
        WaterfrontSceneFrame frame;
        waterfront_scene_evaluate(0, (BoatWater) { 0 }, &frame);
        frame.camera = (View3D) { .position = { 0, 2000, 0 },
            .target = { 80, 2100, -100 },
            .up = { 0, 1, 0 },
            .vertical_fov = 55 * DEG2RAD,
            .near_plane = .3f,
            .far_plane = 25 };
        // The plain panorama, then an A3.5 squall's cloud and rain ahead, high above the map.
        for (int squall = 0; ok && squall < 2; ++squall) {
            if (squall) {
                frame.camera.target = (BoatVec3) { 60, 2012, -75 };
                frame.squall = (WaterfrontSquall) { .centre = { 1300, -1600 },
                    .radius = 800,
                    .base = 1960,
                    .top = 2400,
                    .grown = .8f };
            }
            waterfront_sky_draw_at(
                reference, width, height, frame.camera, frame.squall, &frame.lighting, frame.time);
            if (squall) {
                // The case must show the squall: compare with the plain panorama.
                BoatColor *plain = malloc((size_t)width * height * sizeof(*plain));
                int changed = 0;
                if (plain) {
                    waterfront_sky_draw_at(plain, width, height, frame.camera,
                        (WaterfrontSquall) { 0 }, &frame.lighting, frame.time);
                    for (int i = 0; i < width * height; ++i)
                        changed += abs(plain[i].r - reference[i].r) > 12;
                    free(plain);
                }
                if (changed < width * height / 5) {
                    fprintf(stderr, "Sky squall case shows too little cloud: %d of %d\n", changed,
                        width * height);
                    ok = false;
                    break;
                }
            }
            for (int passes = 0; ok && passes < 4; ++passes) {
                waterfront_gpu_scene_set_shadows_enabled(scene, (passes & 1) != 0);
                waterfront_gpu_scene_set_reflections_enabled(scene, (passes & 2) != 0);
                // A second frame catches state inherited from the preceding presentation.
                for (int tick = 0; ok && tick < 2; ++tick) {
                    BeginTextureMode(target);
                    waterfront_gpu_scene_draw(scene, &frame, width, height);
                    // A 2D overlay must also retain the caller's projection after the scene draw.
                    DrawRectangle(width - 8, height - 8, 8, 8, MAGENTA);
                    EndTextureMode();
                    Image image = LoadImageFromTexture(target.texture);
                    if (!image.data) {
                        ok = false;
                        break;
                    }
                    ImageFlipVertical(&image);
                    Color marker = GetImageColor(image, width - 4, height - 4);
                    if (marker.r != 255 || marker.g != 0 || marker.b != 255)
                        ok = false;
                    ImageFlipHorizontal(&image);
                    int probes = 0, mismatches = 0;
                    for (int y = 8; y < height - 8; y += 7)
                        for (int x = 8; x < width - 8; x += 7) {
                            BoatColor expected = reference[y * width + x];
                            Color actual = GetImageColor(image, x, y);
                            // Allow a few panorama-texel boundary differences from float precision.
                            if (abs(actual.r - expected.r) > 3 || abs(actual.g - expected.g) > 3
                                || abs(actual.b - expected.b) > 3 || actual.a != 255)
                                ++mismatches;
                            ++probes;
                        }
                    if (mismatches > probes / 100)
                        ok = false;
                    if (!ok)
                        fprintf(stderr,
                            "Sky target check failed: %dx%d squall=%d passes=%d frame=%d "
                            "mismatches=%d/%d overlay=%u,%u,%u\n",
                            width, height, squall, passes, tick, mismatches, probes, marker.r,
                            marker.g, marker.b);
                    UnloadImage(image);
                    BeginDrawing();
                    ClearBackground(BLACK);
                    EndDrawing();
                }
            }
        }
        free(reference);
        UnloadRenderTexture(target);
    }
    SetWindowSize(window_width, window_height);
    printf("sky_targets=%s\n", ok ? "ok" : "failed");
    return ok;
}

typedef struct {
    const char *name;
    bool hour;
    float value;
    int view; // 0: accepted above-city view; 1: azimuth seam view.
} SkyLightingCase;

static void sky_fixture_frame(WaterfrontSceneFrame *frame, int view)
{
    waterfront_scene_evaluate(0, (BoatWater) { 0 }, frame);
    frame->squall = (WaterfrontSquall) { 0 };
    // Looking up from 2 km with a 25 m far plane keeps every pixel in the sky.
    frame->camera = (View3D) { .position = { 0, 2000, 0 },
        .target = view ? (BoatVec3) { 0, 2100, -100 } : (BoatVec3) { 80, 2100, -100 },
        .up = { 0, 1, 0 },
        .vertical_fov = 55 * DEG2RAD,
        .near_plane = .3f,
        .far_plane = 25 };
}

static bool capture_sky(WaterfrontGpuScene *scene, RenderTexture2D target,
    const WaterfrontSceneFrame *frame, Image *image)
{
    BeginTextureMode(target);
    waterfront_gpu_scene_draw(scene, frame, target.texture.width, target.texture.height);
    EndTextureMode();
    *image = LoadImageFromTexture(target.texture);
    return image->data != NULL;
}

static bool verify_sky_lighting_targets(WaterfrontGpuScene *scene)
{
    static const SkyLightingCase cases[] = {
        { "day", false, WATERFRONT_DAYLIGHT_DAY, 0 },
        { "sunset", false, WATERFRONT_DAYLIGHT_SUNSET, 0 },
        { "dusk", false, WATERFRONT_DAYLIGHT_DUSK, 0 },
        { "dawn-6.5", true, 6.5f, 0 },
        { "morning-9", true, 9, 0 },
        { "evening-18.5", true, 18.5f, 0 },
        { "night-21.5", true, 21.5f, 0 },
        { "sunset-seam", false, WATERFRONT_DAYLIGHT_SUNSET, 1 },
    };
    const FixtureSize sizes[] = { { 320, 200 }, { 1280, 800 } };
    waterfront_gpu_scene_set_shadows_enabled(scene, false);
    waterfront_gpu_scene_set_reflections_enabled(scene, false);
    bool ok = true;
    for (size_t size = 0; ok && size < sizeof(sizes) / sizeof(*sizes); ++size) {
        int width = sizes[size].width, height = sizes[size].height;
        RenderTexture2D target = LoadRenderTexture(width, height);
        BoatColor *reference = malloc((size_t)width * height * sizeof(*reference));
        if (!IsRenderTextureValid(target) || !reference) {
            if (target.id)
                UnloadRenderTexture(target);
            free(reference);
            ok = false;
            break;
        }
        for (size_t c = 0; ok && c < sizeof(cases) / sizeof(*cases); ++c) {
            WaterfrontSceneFrame frame;
            sky_fixture_frame(&frame, cases[c].view);
            const double drift_times[] = { 0, 240, 19200, -60, 1e12 };
            frame.time = drift_times[c % 5];
            if (cases[c].hour)
                ok = waterfront_lighting_hour(cases[c].value, &frame.lighting);
            else
                frame.lighting = waterfront_lighting(cases[c].value);
            if (!ok)
                break;
            waterfront_sky_draw_at(
                reference, width, height, frame.camera, frame.squall, &frame.lighting, frame.time);
            Image image = { 0 };
            if (!capture_sky(scene, target, &frame, &image)) {
                ok = false;
                break;
            }
            ImageFlipVertical(&image);
            ImageFlipHorizontal(&image);
            int probes = 0, mismatches = 0;
            for (int y = 8; y < height - 8; y += 7)
                for (int x = 8; x < width - 8; x += 7) {
                    BoatColor expected = reference[y * width + x];
                    Color actual = GetImageColor(image, x, y);
                    if (abs(actual.r - expected.r) > 3 || abs(actual.g - expected.g) > 3
                        || abs(actual.b - expected.b) > 3 || actual.a != 255)
                        ++mismatches;
                    ++probes;
                }
            if (mismatches > probes / 100) {
                fprintf(stderr, "Sky lighting check failed: %s %dx%d mismatches=%d/%d\n",
                    cases[c].name, width, height, mismatches, probes);
                ok = false;
            }
            UnloadImage(image);
        }
        free(reference);
        UnloadRenderTexture(target);
    }
    waterfront_gpu_scene_set_shadows_enabled(scene, true);
    waterfront_gpu_scene_set_reflections_enabled(scene, true);
    printf("sky_lighting_targets=%s\n", ok ? "ok" : "failed");
    return ok;
}

static bool verify_sky_seeks(WaterfrontGpuScene *scene)
{
    RenderTexture2D target = LoadRenderTexture(320, 200);
    if (!IsRenderTextureValid(target))
        return false;
    waterfront_gpu_scene_set_shadows_enabled(scene, false);
    waterfront_gpu_scene_set_reflections_enabled(scene, false);
    WaterfrontSceneFrame frame;
    sky_fixture_frame(&frame, 0);
    Image baseline = { 0 }, changed = { 0 }, again = { 0 };
    bool ok = waterfront_lighting_hour(6.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &baseline);
    // A changing hour is a uniform-only update; then step through the hour and seek back.
    for (float hour = 6.55f; ok && hour < 7.5f; hour += .05f) {
        ok = waterfront_lighting_hour(hour, &frame.lighting);
        Image scratch = { 0 };
        ok = ok && capture_sky(scene, target, &frame, &scratch);
        UnloadImage(scratch);
    }
    ok = ok && waterfront_lighting_hour(6.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &again);
    size_t bytes = baseline.data ? (size_t)baseline.width * baseline.height * 4 : 0;
    ok = ok && again.data && memcmp(baseline.data, again.data, bytes) == 0;
    // Wind at fixed light changes the sky, and seeking back restores the identical image.
    frame.time = 240;
    Image wind = { 0 };
    ok = ok && capture_sky(scene, target, &frame, &wind);
    ok = ok && wind.data && memcmp(baseline.data, wind.data, bytes) != 0;
    UnloadImage(wind);
    frame.time = 19200;
    wind = (Image) { 0 };
    ok = ok && capture_sky(scene, target, &frame, &wind);
    ok = ok && wind.data && memcmp(baseline.data, wind.data, bytes) == 0;
    UnloadImage(wind);
    frame.time = 0;
    // A direct forward seek must differ, and returning must restore the same frame.
    ok = ok && waterfront_lighting_hour(12, &frame.lighting)
        && capture_sky(scene, target, &frame, &changed);
    ok = ok && changed.data && memcmp(baseline.data, changed.data, bytes) != 0;
    UnloadImage(changed);
    changed = (Image) { 0 };
    ok = ok && waterfront_lighting_hour(6.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &changed);
    ok = ok && changed.data && memcmp(baseline.data, changed.data, bytes) == 0;
    UnloadImage(changed);
    changed = (Image) { 0 };
    // A backward seek from night then back forward is equally independent of history.
    ok = ok && waterfront_lighting_hour(21.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &changed);
    Image night = changed;
    changed = (Image) { 0 };
    ok = ok && waterfront_lighting_hour(6.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &changed);
    ok = ok && changed.data && memcmp(baseline.data, changed.data, bytes) == 0;
    UnloadImage(changed);
    changed = (Image) { 0 };
    ok = ok && waterfront_lighting_hour(21.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &changed);
    ok = ok && night.data && changed.data && memcmp(night.data, changed.data, bytes) == 0;
    UnloadImage(night);
    UnloadImage(changed);
    UnloadImage(again);
    UnloadImage(baseline);
    UnloadRenderTexture(target);
    waterfront_gpu_scene_set_shadows_enabled(scene, true);
    waterfront_gpu_scene_set_reflections_enabled(scene, true);
    printf("sky_seeks=%s\n", ok ? "ok" : "failed");
    return ok;
}

static bool verify_sky_spy_control(void)
{
    Color pixels[16] = { 0 };
    Image image = { .data = pixels,
        .width = 4,
        .height = 4,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    Texture2D probe = LoadTextureFromImage(image);
    if (!IsTextureValid(probe)) {
        if (probe.id != 0)
            UnloadTexture(probe);
        fprintf(stderr, "Sky spy control: probe texture failed\n");
        return false;
    }
    GLint previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    bool installed = install_sky_spies(probe.id);
    int after_update_image = -1, after_update_sub = -1;
    int after_alloc_image = -1, after_alloc_sub = -1;
    if (installed) {
        UpdateTexture(probe, pixels);
        after_update_image = spy_sky_tex_image_calls;
        after_update_sub = spy_sky_tex_sub_image_calls;
        // A real allocation through GLAD on the same probe proves both spy paths are live.
        glBindTexture(GL_TEXTURE_2D, probe.id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glBindTexture(GL_TEXTURE_2D, (GLuint)previous);
        after_alloc_image = spy_sky_tex_image_calls;
        after_alloc_sub = spy_sky_tex_sub_image_calls;
        restore_sky_spies();
    }
    UnloadTexture(probe);
    bool ok = installed && after_update_image == 0 && after_update_sub == 1
        && after_alloc_image == 1 && after_alloc_sub == 1;
    printf("sky_texture_spy_control=%s after_update=%d/%d after_alloc=%d/%d\n",
        ok ? "ok" : "failed", after_update_image, after_update_sub, after_alloc_image,
        after_alloc_sub);
    if (!ok)
        fprintf(stderr, "Sky spy positive control failed: installed=%d\n", installed);
    return ok;
}

static bool verify_sky_resource_stability(WaterfrontGpuScene *scene)
{
    if (!verify_sky_spy_control())
        return false;
    RenderTexture2D target = LoadRenderTexture(320, 200);
    if (!IsRenderTextureValid(target))
        return false;
    waterfront_gpu_scene_set_shadows_enabled(scene, false);
    waterfront_gpu_scene_set_reflections_enabled(scene, false);
    WaterfrontSceneFrame frame;
    sky_fixture_frame(&frame, 0);
    Image warmup = { 0 };
    bool ok = waterfront_lighting_hour(6.5f, &frame.lighting)
        && capture_sky(scene, target, &frame, &warmup);
    UnloadImage(warmup);
    GLuint sky_id = scene->sky_mask.id;
    bool spied = ok && install_sky_spies(sky_id);
    for (int hour = 0; spied && hour < 24; ++hour) {
        Image scratch = { 0 };
        ok = waterfront_lighting_hour((float)hour, &frame.lighting) && ok;
        ok = capture_sky(scene, target, &frame, &scratch) && ok;
        UnloadImage(scratch);
    }
    // A bounded sampled full virtual cycle crosses midnight and alternates the accepted
    // above-city view with the azimuth seam view, still without any sky texture writes.
    for (int i = 0; spied && i < 241; ++i) {
        Image scratch = { 0 };
        float hour = fmodf(6.5f + (float)i * .1f, 24.0f);
        sky_fixture_frame(&frame, i % 2);
        frame.time = (double)i * 83; // Cross the bounded wind period as well as midnight.
        ok = waterfront_lighting_hour(hour, &frame.lighting) && ok;
        ok = capture_sky(scene, target, &frame, &scratch) && ok;
        UnloadImage(scratch);
    }
    if (spied)
        restore_sky_spies();
    ok = ok && spied && scene->sky_mask.id == sky_id && spy_sky_tex_image_calls == 0
        && spy_sky_tex_sub_image_calls == 0;
    if (!ok)
        fprintf(stderr,
            "Sky texture stability failed: id %u->%u TexImage2D=%d TexSubImage2D=%d spies=%d\n",
            sky_id, scene->sky_mask.id, spy_sky_tex_image_calls, spy_sky_tex_sub_image_calls,
            spied);
    UnloadRenderTexture(target);
    waterfront_gpu_scene_set_shadows_enabled(scene, true);
    waterfront_gpu_scene_set_reflections_enabled(scene, true);
    printf("sky_texture_stability=%s id=%u tex_image=%d tex_sub_image=%d\n", ok ? "ok" : "failed",
        sky_id, spy_sky_tex_image_calls, spy_sky_tex_sub_image_calls);
    return ok;
}

static bool init_city_scene(WaterfrontGpuScene *scene)
{
    char shader_path[1024];
    snprintf(shader_path, sizeof(shader_path), "%s/shaders/waterfront_city.fs", PROTEUS_ASSET_DIR);
    if (!waterfront_gpu_scene_init(scene, shader_path)) {
        fprintf(stderr, "GPU fixture: waterfront city resources failed: %s\n", shader_path);
        return false;
    }
    scene->retain_map_sources = true;
    WaterfrontScenery scenery = { 0 };
    bool bound = waterfront_scenery_init(&scenery, &waterfront_city_river_map)
        && waterfront_gpu_scene_bind(scene, &scenery);
    waterfront_scenery_destroy(&scenery);
    return bound;
}

// A map whose water needs more than one 16-bit index range binds, keeps every triangle and draws
// every range into the mask target. The map is a flat 260 x 260 metre square of unit quads.
static bool verify_large_water(void)
{
    enum { SIDE = 260, POINTS = (SIDE + 1) * (SIDE + 1), TRIANGLES = 2 * SIDE * SIDE };
    BoatVec3 *vertices = malloc((POINTS + 3) * sizeof(*vertices));
    Triangle3D *triangles = malloc((TRIANGLES + 1) * sizeof(*triangles));
    if (!vertices || !triangles) {
        free(vertices);
        free(triangles);
        return false;
    }
    for (int z = 0; z <= SIDE; ++z)
        for (int x = 0; x <= SIDE; ++x)
            vertices[z * (SIDE + 1) + x] = (BoatVec3) { x - SIDE / 2, 0, z - SIDE / 2 };
    size_t count = 0;
    for (int z = 0; z < SIDE; ++z)
        for (int x = 0; x < SIDE; ++x) {
            unsigned int a = (unsigned int)(z * (SIDE + 1) + x), b = a + 1, c = a + SIDE + 1,
                         d = c + 1;
            triangles[count++] = (Triangle3D) { { a, c, b }, { 45, 79, 104, 255 } };
            triangles[count++] = (Triangle3D) { { b, c, d }, { 45, 79, 104, 255 } };
        }
    // One raised triangle after the water, so that the map has land to draw.
    vertices[POINTS] = (BoatVec3) { -SIDE / 2, 0, SIDE / 2 };
    vertices[POINTS + 1] = (BoatVec3) { -SIDE / 2, 3, SIDE / 2 + 8 };
    vertices[POINTS + 2] = (BoatVec3) { -SIDE / 2 + 8, 0, SIDE / 2 };
    triangles[count++]
        = (Triangle3D) { { POINTS, POINTS + 1, POINTS + 2 }, { 150, 140, 120, 255 } };
    Mesh3D mesh = { vertices, triangles, count };
    BoatMapDescription map = { .mesh = &mesh, .bridge_first_triangle = count };
    size_t water = count - 1;
    WaterfrontGpuScene other = { 0 };
    char shader_path[1024];
    snprintf(shader_path, sizeof(shader_path), "%s/shaders/waterfront_city.fs", PROTEUS_ASSET_DIR);
    WaterfrontScenery scenery = { 0 };
    bool ok = waterfront_gpu_scene_init(&other, shader_path)
        && waterfront_scenery_init(&scenery, &map) && waterfront_gpu_scene_bind(&other, &scenery);
    int triangles_drawn = 0;
    if (ok) {
        triangles_drawn = other.water.triangleCount;
        for (int i = 0; i < other.water_more_count; ++i)
            triangles_drawn += other.water_more[i].triangleCount;
        ok = other.water_more_count > 0 && triangles_drawn == (int)water;
    }
    printf("large_water=%s ranges=%d triangles=%d of %zu\n", ok ? "ok" : "failed",
        other.water_more_count + 1, triangles_drawn, water);
    waterfront_scenery_destroy(&scenery);
    waterfront_gpu_scene_destroy(&other);
    free(vertices);
    free(triangles);
    return ok;
}

static bool verify_sky_scene_lifecycle(WaterfrontGpuScene *scene)
{
    RenderTexture2D target = LoadRenderTexture(320, 200);
    if (!IsRenderTextureValid(target))
        return false;
    WaterfrontSceneFrame frame;
    sky_fixture_frame(&frame, 0);
    bool ok = waterfront_lighting_hour(18.5f, &frame.lighting);
    Image first = { 0 }, other_image = { 0 }, recreated = { 0 };
    ok = ok && capture_sky(scene, target, &frame, &first);
    GLuint first_id = scene->sky_mask.id;
    WaterfrontGpuScene other = { 0 };
    ok = ok && init_city_scene(&other);
    if (ok) {
        waterfront_gpu_scene_set_shadows_enabled(&other, false);
        waterfront_gpu_scene_set_reflections_enabled(&other, false);
        ok = other.sky_mask.id != 0 && other.sky_mask.id != first_id
            && capture_sky(&other, target, &frame, &other_image);
        size_t bytes = first.data ? (size_t)first.width * first.height * 4 : 0;
        ok = ok && other_image.data && memcmp(first.data, other_image.data, bytes) == 0;
    }
    waterfront_gpu_scene_destroy(&other);
    // Recreating a scene builds its own mask again and still produces the same sky.
    ok = ok && init_city_scene(&other);
    if (ok) {
        waterfront_gpu_scene_set_shadows_enabled(&other, false);
        waterfront_gpu_scene_set_reflections_enabled(&other, false);
        ok = capture_sky(&other, target, &frame, &recreated);
        size_t bytes = first.data ? (size_t)first.width * first.height * 4 : 0;
        ok = ok && recreated.data && memcmp(first.data, recreated.data, bytes) == 0;
    }
    waterfront_gpu_scene_destroy(&other);
    if (!ok)
        fprintf(stderr, "Sky scene lifecycle failed: first id %u\n", first_id);
    UnloadImage(first);
    UnloadImage(other_image);
    UnloadImage(recreated);
    UnloadRenderTexture(target);
    printf("sky_scene_lifecycle=%s\n", ok ? "ok" : "failed");
    return ok;
}

static bool verify_reflection_waterline(WaterfrontGpuScene *scene)
{
    RenderTexture2D target = LoadRenderTexture(160, 100);
    if (!IsRenderTextureValid(target))
        return false;
    Mesh water = scene->water;
    scene->water = (Mesh) { 0 }; // Expose the submerged marker in the main pass.
    WaterfrontSceneFrame frame = { .boating_basin = true,
        .camera = { .position = { 0, 6, 14 },
            .target = { 0, 0, 0 },
            .up = { 0, 1, 0 },
            .vertical_fov = 60 * DEG2RAD,
            .near_plane = .25f,
            .far_plane = 100 } };
    // One dry marker, then a submerged wall. The latter must change the main
    // image but leave the reflection exactly as it was with the dry marker alone.
    frame.scenery[0].transform = (Transform3D) { .position = { -3, 2, 0 }, .scale = { 3, 3, 3 } };
    frame.scenery[0].color = (BoatColor) { 230, 41, 55, 255 };
    frame.scenery[1].transform = (Transform3D) { .position = { 3, -2, 0 }, .scale = { 3, 3, 3 } };
    frame.scenery[1].color = (BoatColor) { 0, 228, 48, 255 };
    waterfront_gpu_scene_set_shadows_enabled(scene, false);
    waterfront_gpu_scene_set_reflections_enabled(scene, true);
    Image reflected[3] = { 0 }, main[3] = { 0 };
    bool ok = true;
    for (int count = 0; count < 3; ++count) {
        frame.scenery_count = count;
        BeginTextureMode(target);
        waterfront_gpu_scene_draw(scene, &frame, 160, 100);
        EndTextureMode();
        reflected[count] = LoadImageFromTexture(scene->reflection.texture);
        main[count] = LoadImageFromTexture(target.texture);
        ok = ok && reflected[count].data && main[count].data;
    }
    if (ok) {
        size_t reflected_bytes = (size_t)reflected[0].width * reflected[0].height * 4;
        size_t main_bytes = (size_t)main[0].width * main[0].height * 4;
        ok = memcmp(reflected[0].data, reflected[1].data, reflected_bytes) != 0
            && memcmp(reflected[1].data, reflected[2].data, reflected_bytes) == 0
            && memcmp(main[1].data, main[2].data, main_bytes) != 0;
    }
    for (int i = 0; i < 3; ++i) {
        UnloadImage(reflected[i]);
        UnloadImage(main[i]);
    }
    UnloadRenderTexture(target);
    scene->water = water;
    printf("reflection_waterline=%s\n", ok ? "ok" : "failed");
    return ok;
}

static bool draw_city(RenderTexture2D target, WaterfrontGpuScene *scene, FixtureOptions options)
{
    char shader_path[1024];
    snprintf(shader_path, sizeof(shader_path), "%s/shaders/waterfront_city.fs", PROTEUS_ASSET_DIR);
    if (!waterfront_gpu_scene_init(scene, shader_path)) {
        fprintf(stderr, "GPU fixture: waterfront city resources failed: %s\n", shader_path);
        return false;
    }
    // The scene keeps only its uploaded meshes; the scenery is needed for the bind alone. The
    // surface checks below read the map's source arrays, which only a review bind keeps.
    scene->retain_map_sources = true;
    WaterfrontScenery scenery = { 0 };
    bool bound = waterfront_scenery_init(&scenery, &waterfront_city_river_map)
        && waterfront_gpu_scene_bind(scene, &scenery);
    waterfront_scenery_destroy(&scenery);
    if (!bound) {
        fprintf(stderr, "GPU fixture: river scenery could not be bound\n");
        return false;
    }
    if (options.check
        && (!verify_surface_materials(scene, false) || !verify_surface_materials(scene, true)
            || !verify_shadow_cascades(scene) || !verify_sky_targets(scene)
            || !verify_sky_lighting_targets(scene) || !verify_sky_seeks(scene)
            || !verify_sky_resource_stability(scene) || !verify_sky_scene_lifecycle(scene)
            || !verify_reflection_waterline(scene) || !verify_large_water()))
        return false;
    waterfront_gpu_scene_set_lighting_enabled(scene, options.lighting);
    waterfront_gpu_scene_set_shadows_enabled(scene, options.shadows);
    waterfront_gpu_scene_set_atmosphere_enabled(scene, options.atmosphere);
    waterfront_gpu_scene_set_reflections_enabled(scene, options.reflections);
    if (!waterfront_gpu_scene_set_shadow_map_size(scene, options.shadow_map_size)) {
        fprintf(stderr, "GPU fixture: unable to select %d shadow map\n", options.shadow_map_size);
        waterfront_gpu_scene_destroy(scene);
        return false;
    }
    WaterfrontSceneFrame frame;
    waterfront_scene_evaluate(options.time, (BoatWater) { 0 }, &frame);
    // Over the dock towards the crane, the old storyboard's opening view.
    frame.camera = (View3D) { .position = { -85, 17.5f, 170 },
        .target = { -78, 5, 100 },
        .up = { 0, 1, 0 },
        .vertical_fov = 62 * DEG2RAD,
        .near_plane = .25f,
        .far_plane = 1400 };
    BeginTextureMode(target);
    waterfront_gpu_scene_draw(scene, &frame, target.texture.width, target.texture.height);
    EndTextureMode();
    if (options.shadow_map_view) {
        Texture2D shadow_map = waterfront_gpu_scene_shadow_map(scene);
        BeginTextureMode(target);
        ClearBackground(BLACK);
        DrawTexturePro(shadow_map,
            (Rectangle) { 0, 0, (float)shadow_map.width, (float)-shadow_map.height },
            (Rectangle) { 0, 0, (float)target.texture.width, (float)target.texture.height },
            (Vector2) { 0 }, 0, WHITE);
        EndTextureMode();
    }
    return true;
}

static bool color_matches(Color actual, Color expected)
{
    return actual.r == expected.r && actual.g == expected.g && actual.b == expected.b
        && actual.a == expected.a;
}

static void print_context_details(FixtureSize size)
{
    const GLubyte *vendor = glGetString(GL_VENDOR);
    const GLubyte *renderer = glGetString(GL_RENDERER);
    const GLubyte *version = glGetString(GL_VERSION);
    const GLubyte *glsl = glGetString(GL_SHADING_LANGUAGE_VERSION);
    printf("opengl_vendor=%s\n", vendor != NULL ? (const char *)vendor : "unavailable");
    printf("opengl_renderer=%s\n", renderer != NULL ? (const char *)renderer : "unavailable");
    printf("opengl_version=%s\n", version != NULL ? (const char *)version : "unavailable");
    printf("glsl_version=%s\n", glsl != NULL ? (const char *)glsl : "unavailable");
    printf("render_target=%dx%d\n", size.width, size.height);
}

static bool replace_target(RenderTexture2D *target, FixtureSize size)
{
    RenderTexture2D replacement = LoadRenderTexture(size.width, size.height);
    if (!IsRenderTextureValid(replacement)) {
        fprintf(stderr, "GPU fixture: incomplete %dx%d framebuffer\n", size.width, size.height);
        if (replacement.id != 0)
            UnloadRenderTexture(replacement);
        return false;
    }

    SetTextureFilter(replacement.texture, TEXTURE_FILTER_POINT);
    if (target->id != 0)
        UnloadRenderTexture(*target);
    *target = replacement;
    return true;
}

static void draw_fixture(RenderTexture2D target, Shader shader)
{
    Camera3D camera = {
        .position = { 0.0f, 0.0f, 8.0f },
        .target = { 0.0f, 0.0f, 0.0f },
        .up = { 0.0f, 1.0f, 0.0f },
        .fovy = 2.5f,
        .projection = CAMERA_ORTHOGRAPHIC,
    };

    BeginTextureMode(target);
    ClearBackground((Color) { 20, 28, 45, 255 });
    BeginMode3D(camera);
    BeginShaderMode(shader);

    // Draw the nearer blue cube first. The later red cube intersects it but is farther away.
    DrawCubeV((Vector3) { 0.20f, 0.0f, 0.35f }, (Vector3) { 1.5f, 1.5f, 1.5f }, BLUE);
    DrawCubeV((Vector3) { -0.20f, 0.0f, 0.0f }, (Vector3) { 1.5f, 1.5f, 1.5f }, RED);

    EndShaderMode();
    EndMode3D();

    // Four unequal corner colors make vertical flips and horizontal mirroring unambiguous.
    DrawRectangle(0, 0, 8, 8, RED);
    DrawRectangle(target.texture.width - 8, 0, 8, 8, GREEN);
    DrawRectangle(0, target.texture.height - 8, 8, 8, BLUE);
    DrawRectangle(target.texture.width - 8, target.texture.height - 8, 8, 8, YELLOW);
    EndTextureMode();
}

static bool normalize_and_check_image(
    Image *image, FixtureSize size, bool check, bool flip_horizontal)
{
    if (image->data == NULL) {
        fprintf(stderr, "GPU fixture: render-target readback failed\n");
        return false;
    }
    if (image->width != size.width || image->height != size.height) {
        fprintf(stderr, "GPU fixture: readback dimensions %dx%d, expected %dx%d\n", image->width,
            image->height, size.width, size.height);
        return false;
    }

    ImageFlipVertical(image);
    if (flip_horizontal)
        ImageFlipHorizontal(image);
    if (!check)
        return true;

    Color top_left = GetImageColor(*image, 2, 2);
    Color top_right = GetImageColor(*image, size.width - 3, 2);
    Color bottom_left = GetImageColor(*image, 2, size.height - 3);
    Color bottom_right = GetImageColor(*image, size.width - 3, size.height - 3);
    Color center = GetImageColor(*image, size.width / 2, size.height / 2);
    if (!color_matches(top_left, RED) || !color_matches(top_right, GREEN)
        || !color_matches(bottom_left, BLUE) || !color_matches(bottom_right, YELLOW)) {
        fprintf(stderr, "GPU fixture: orientation marker check failed\n");
        return false;
    }
    if (!color_matches(center, BLUE)) {
        fprintf(stderr, "GPU fixture: depth probe is %u,%u,%u,%u, expected blue\n", center.r,
            center.g, center.b, center.a);
        return false;
    }
    return true;
}

static bool verify_shader_rejection(void)
{
    static const char INVALID_FRAGMENT_SHADER[]
        = "#version 330\n"
          "out vec4 finalColor;\n"
          "void main() { finalColor = vec4(this is invalid); }\n";
    Shader shader = LoadShaderFromMemory(NULL, INVALID_FRAGMENT_SHADER);
    bool rejected = shader.id == 0 || shader.id == rlGetShaderIdDefault();
    if (shader.id != 0 && shader.id != rlGetShaderIdDefault())
        UnloadShader(shader);
    if (!rejected)
        fprintf(stderr, "GPU fixture: invalid shader unexpectedly linked\n");
    return rejected;
}

static bool verify_winding_and_normals(FixtureSize size)
{
    static const char NORMAL_VERTEX_SHADER[]
        = "#version 330\n"
          "in vec3 vertexPosition;\n"
          "in vec3 vertexNormal;\n"
          "uniform mat4 mvp;\n"
          "out vec3 normal;\n"
          "void main() { normal = vertexNormal; gl_Position = mvp * vec4(vertexPosition, 1.0); }\n";
    static const char NORMAL_FRAGMENT_SHADER[]
        = "#version 330\n"
          "in vec3 normal;\n"
          "out vec4 finalColor;\n"
          "void main() { finalColor = vec4(normal * .5 + .5, 1.0); }\n";
    Camera3D camera = {
        .position = { 0.0f, 0.0f, 8.0f },
        .target = { 0.0f, 0.0f, 0.0f },
        .up = { 0.0f, 1.0f, 0.0f },
        .fovy = 4.0f,
        .projection = CAMERA_ORTHOGRAPHIC,
    };
    RenderTexture2D target = LoadRenderTexture(size.width, size.height);
    if (!IsRenderTextureValid(target)) {
        fprintf(stderr, "GPU fixture: winding/normal framebuffer is incomplete\n");
        if (target.id != 0)
            UnloadRenderTexture(target);
        return false;
    }
    float *vertices = malloc(9 * sizeof(*vertices));
    float *normals = malloc(9 * sizeof(*normals));
    if (vertices == NULL || normals == NULL) {
        free(normals);
        free(vertices);
        UnloadRenderTexture(target);
        return false;
    }
    float positions[] = { -.3f, -.8f, 0, .3f, -.8f, 0, 0, .2f, 0 };
    float normal_data[] = { 0, 1, 0, 0, 1, 0, 0, 1, 0 };
    memcpy(vertices, positions, sizeof(positions));
    memcpy(normals, normal_data, sizeof(normal_data));
    Mesh normal_mesh
        = { .vertexCount = 3, .triangleCount = 1, .vertices = vertices, .normals = normals };
    UploadMesh(&normal_mesh, false);
    Shader normal_shader = LoadShaderFromMemory(NORMAL_VERTEX_SHADER, NORMAL_FRAGMENT_SHADER);
    if (normal_mesh.vaoId == 0 || !IsShaderValid(normal_shader)
        || normal_shader.id == rlGetShaderIdDefault()) {
        fprintf(stderr, "GPU fixture: normal submission shader failed\n");
        if (normal_mesh.vaoId != 0)
            UnloadMesh(normal_mesh);
        if (normal_shader.id != 0 && normal_shader.id != rlGetShaderIdDefault())
            UnloadShader(normal_shader);
        UnloadRenderTexture(target);
        return false;
    }
    Material material = LoadMaterialDefault();
    material.shader = normal_shader;

    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode3D(camera);
    rlEnableBackfaceCulling();
    DrawTriangle3D((Vector3) { -1.8f, -1.0f, 0 }, (Vector3) { -.6f, -1.0f, 0 },
        (Vector3) { -1.2f, 1.0f, 0 }, GREEN);
    // raylib batches immediate triangles, so flush while culling is enabled before changing it.
    rlDrawRenderBatchActive();
    DrawTriangle3D((Vector3) { .6f, -1.0f, 0 }, (Vector3) { 1.2f, 1.0f, 0 },
        (Vector3) { 1.8f, -1.0f, 0 }, RED);
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    DrawMesh(normal_mesh, material, MatrixIdentity());
    EndMode3D();
    EndTextureMode();

    Image image = LoadImageFromTexture(target.texture);
    bool valid = image.data != NULL;
    if (valid)
        ImageFlipVertical(&image);
    Color front = valid ? GetImageColor(image, size.width / 3, size.height / 2) : BLACK;
    Color back = valid ? GetImageColor(image, size.width * 2 / 3, size.height / 2) : BLACK;
    Color normal = valid ? GetImageColor(image, size.width / 2, size.height / 2) : BLACK;
    if (!valid || !color_matches(front, GREEN) || !color_matches(back, BLACK) || normal.g < 220
        || normal.r < 100 || normal.r > 155 || normal.b < 100 || normal.b > 155) {
        fprintf(stderr,
            "GPU fixture: winding/normal check failed (front=%u,%u,%u back=%u,%u,%u "
            "normal=%u,%u,%u)\n",
            front.r, front.g, front.b, back.r, back.g, back.b, normal.r, normal.g, normal.b);
        valid = false;
    }
    UnloadImage(image);
    material.shader.id = rlGetShaderIdDefault();
    UnloadMaterial(material);
    UnloadShader(normal_shader);
    UnloadMesh(normal_mesh);
    UnloadRenderTexture(target);
    return valid;
}

static void present_target(RenderTexture2D target, FixtureOptions options)
{
    Rectangle source = { options.city ? (float)target.texture.width : 0, 0,
        options.city ? (float)-target.texture.width : (float)target.texture.width,
        (float)-target.texture.height };
    Rectangle destination = { 0, 0, (float)GetScreenWidth(), (float)GetScreenHeight() };
    for (int frame = 0; frame < options.frames && !WindowShouldClose(); ++frame) {
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(target.texture, source, destination, (Vector2) { 0 }, 0.0f, WHITE);
        EndDrawing();
    }
}

#if !defined(__EMSCRIPTEN__)
static BoatColor boat_img_pixel(const BoatImage *img, int x, int y)
{
    const uint8_t *p = img->pixels + ((size_t)y * (size_t)img->width + (size_t)x) * 4u;
    return (BoatColor) { p[0], p[1], p[2], p[3] };
}

static bool boat_color_eq(BoatColor a, BoatColor b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool sdl_verify_fixture_2d(
    ReviewSdlHost *host, FixtureSize size, const char *screenshot_path)
{
    const BoatColor bg = { 20, 28, 45, 255 };
    const BoatColor red = { 230, 41, 55, 255 };
    const BoatColor green = { 0, 228, 48, 255 };
    const BoatColor blue = { 0, 121, 241, 255 };
    const BoatColor yellow = { 253, 249, 0, 255 };

    if (!gpu_sdl_device_begin_frame(host->device)) {
        fprintf(stderr, "GPU fixture SDL: begin_frame failed: %s\n",
            gpu_sdl_device_error(host->device));
        return false;
    }
    BoatUiCanvas *canvas = gpu_sdl_ui_begin_composite(
        host->ui, size.width, size.height, true, bg, GPU_SDL_UI_BLEND_ALPHA);
    if (!canvas) {
        (void)gpu_sdl_device_end_frame(host->device);
        return false;
    }
    int cx = size.width / 2;
    int cy = size.height / 2;
    boat_ui_canvas_fill_rect_i(canvas, cx - 32, cy - 24, 48, 48, red);
    boat_ui_canvas_fill_rect_i(canvas, cx - 16, cy - 24, 48, 48, blue);
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, 8, 8, red);
    boat_ui_canvas_fill_rect_i(canvas, size.width - 8, 0, 8, 8, green);
    boat_ui_canvas_fill_rect_i(canvas, 0, size.height - 8, 8, 8, blue);
    boat_ui_canvas_fill_rect_i(canvas, size.width - 8, size.height - 8, 8, 8, yellow);
    if (!gpu_sdl_ui_end_composite(host->ui)) {
        (void)gpu_sdl_device_end_frame(host->device);
        return false;
    }
    BoatImage img = { 0 };
    if (!gpu_sdl_ui_end_frame_readback_composite(host->ui, &img)) {
        fprintf(stderr, "GPU fixture SDL: 2D readback failed: %s\n",
            gpu_sdl_device_error(host->device));
        return false;
    }
    bool ok = img.width == size.width && img.height == size.height
        && boat_color_eq(boat_img_pixel(&img, 2, 2), red)
        && boat_color_eq(boat_img_pixel(&img, size.width - 3, 2), green)
        && boat_color_eq(boat_img_pixel(&img, 2, size.height - 3), blue)
        && boat_color_eq(boat_img_pixel(&img, size.width - 3, size.height - 3), yellow)
        && boat_color_eq(boat_img_pixel(&img, cx, cy), blue);
    if (!ok) {
        fprintf(stderr, "GPU fixture SDL: 2D orientation/color readback check failed\n");
    } else if (screenshot_path) {
        ok = boat_image_save_png_file(&img, screenshot_path);
    }
    boat_image_free(&img);
    printf("sdl_fixture_2d=%s size=%dx%d\n", ok ? "ok" : "failed", size.width, size.height);
    return ok;
}

static bool sdl_verify_sky_and_seeks(ReviewSdlHost *host, FixtureSize size)
{
    gpu_sdl_scene_set_shadows_enabled(host->scene, false);
    gpu_sdl_scene_set_reflections_enabled(host->scene, false);
    gpu_sdl_scene_set_hdr_enabled(host->scene, false);

    WaterfrontSceneFrame frame;
    sky_fixture_frame(&frame, 0);
    BoatImage dawn_first = { 0 }, noon = { 0 }, night = { 0 }, dawn_again = { 0 };
    BoatColor *reference = malloc((size_t)size.width * (size_t)size.height * sizeof(*reference));
    bool ok = reference != NULL;
    if (ok) {
        ok = waterfront_lighting_hour(6.5f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &dawn_first, NULL);
    }
    if (ok) {
        waterfront_sky_draw_at(reference, size.width, size.height, frame.camera, frame.squall,
            &frame.lighting, frame.time);
        int probes = 0, mismatches = 0;
        for (int y = 8; y < size.height - 8; y += 7) {
            for (int x = 8; x < size.width - 8; x += 7) {
                BoatColor expected = reference[y * size.width + x];
                BoatColor actual = boat_img_pixel(&dawn_first, x, y);
                if (abs((int)actual.r - (int)expected.r) > 3
                    || abs((int)actual.g - (int)expected.g) > 3
                    || abs((int)actual.b - (int)expected.b) > 3 || actual.a != 255) {
                    ++mismatches;
                }
                ++probes;
            }
        }
        if (mismatches > probes / 100) {
            fprintf(stderr, "GPU fixture SDL: sky parity mismatches=%d/%d\n", mismatches, probes);
            ok = false;
        }
    }
    size_t bytes = (size_t)size.width * (size_t)size.height * 4u;
    if (ok) {
        ok = waterfront_lighting_hour(12.0f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &noon, NULL)
            && memcmp(dawn_first.pixels, noon.pixels, bytes) != 0;
    }
    if (ok) {
        ok = waterfront_lighting_hour(21.5f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &night, NULL)
            && memcmp(noon.pixels, night.pixels, bytes) != 0;
    }
    if (ok) {
        ok = waterfront_lighting_hour(6.5f, &frame.lighting)
            && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &dawn_again, NULL)
            && memcmp(dawn_first.pixels, dawn_again.pixels, bytes) == 0;
    }
    free(reference);
    boat_image_free(&dawn_first);
    boat_image_free(&noon);
    boat_image_free(&night);
    boat_image_free(&dawn_again);
    printf("sdl_sky_seeks=%s\n", ok ? "ok" : "failed");
    return ok;
}

static bool sdl_verify_city_and_stats(ReviewSdlHost *host, FixtureOptions options)
{
    GpuSdlDeviceInfo info = gpu_sdl_device_info(host->device);
    if (!review_sdl_host_bind_map(host, &waterfront_city_river_map)) {
        fprintf(stderr, "GPU fixture SDL: failed to bind river scenery: %s\n", host->error);
        return false;
    }
    gpu_sdl_scene_set_lighting_enabled(host->scene, options.lighting);
    gpu_sdl_scene_set_shadows_enabled(host->scene, options.shadows);
    gpu_sdl_scene_set_atmosphere_enabled(host->scene, options.atmosphere);
    gpu_sdl_scene_set_reflections_enabled(host->scene, options.reflections);
    gpu_sdl_scene_set_hdr_enabled(host->scene, false);

    WaterfrontSceneFrame frame;
    waterfront_scene_evaluate(options.time, (BoatWater) { 0 }, &frame);
    frame.camera = (View3D) { .position = { -85, 17.5f, 170 },
        .target = { -78, 5, 100 },
        .up = { 0, 1, 0 },
        .vertical_fov = 62 * BOAT_DEG2RAD,
        .near_plane = .25f,
        .far_plane = 1400 };

    BoatImage first = { 0 }, repeat = { 0 }, hdr_img = { 0 }, fb_img = { 0 };
    GpuSdlSceneStats stats = { 0 }, hdr_stats = { 0 }, fb_stats = { 0 };
    bool ok = review_sdl_host_capture_frame_image(host, &frame, NULL, true, &first, &stats)
        && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &repeat, NULL);
    if (ok) {
        size_t bytes = (size_t)first.width * (size_t)first.height * 4u;
        ok = first.width == options.size.width && first.height == options.size.height
            && memcmp(first.pixels, repeat.pixels, bytes) == 0 && stats.draw_calls > 0
            && stats.instances > 0 && stats.triangles > 0 && stats.water_draw_calls > 0;
        if (options.shadows && stats.shadow_draw_calls == 0) {
            ok = false;
        }
        if (options.reflections
            && (!stats.reflections_active || stats.reflection_draw_calls == 0)) {
            ok = false;
        }
    }
    if (ok && options.city && options.screenshot_path) {
        ok = boat_image_save_png_file(&first, options.screenshot_path);
    }

    // Exercise HDR and forced RGBA8 fallback using observable GpuSdlSceneStats + readback.
    if (ok) {
        bool hdr_ok = gpu_sdl_scene_set_hdr_enabled(host->scene, true);
        if (info.rgba16f_supported && !hdr_ok) {
            ok = false;
        }
        if (ok && hdr_ok) {
            ok = review_sdl_host_capture_frame_image(host, &frame, NULL, true, &hdr_img, &hdr_stats)
                && hdr_stats.hdr_active && hdr_stats.post_draw_calls > 0;
        }
        if (ok) {
            ok = gpu_sdl_scene_set_force_rgba8_fallback(host->scene, true)
                && review_sdl_host_capture_frame_image(host, &frame, NULL, true, &fb_img, &fb_stats)
                && fb_stats.rgba8_hdr_fallback && !fb_stats.hdr_active;
            (void)gpu_sdl_scene_set_force_rgba8_fallback(host->scene, false);
        }
        (void)gpu_sdl_scene_set_hdr_enabled(host->scene, false);
    }

    printf("sdl_city_stats=%s draws=%u instances=%u tris=%u shadow_draws=%u water_draws=%u "
           "refl_draws=%u hdr=%d(post=%u) fallback=%d\n",
        ok ? "ok" : "failed", stats.draw_calls, stats.instances, stats.triangles,
        stats.shadow_draw_calls, stats.water_draw_calls, stats.reflection_draw_calls,
        hdr_stats.hdr_active ? 1 : 0, hdr_stats.post_draw_calls,
        fb_stats.rgba8_hdr_fallback ? 1 : 0);

    boat_image_free(&first);
    boat_image_free(&repeat);
    boat_image_free(&hdr_img);
    boat_image_free(&fb_img);
    return ok;
}

static int run_sdl(FixtureOptions options)
{
    if (options.invalid_shader) {
        fprintf(stderr,
            "GPU fixture SDL: --invalid-shader is GL-specific (SDL uses precompiled "
            "shader bundles verified by sdl_shaders_manifest)\n");
        return 1;
    }
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig cfg = {
        .title = "Proteus GPU fixture (SDL_GPU)",
        .width = options.size.width,
        .height = options.size.height,
        .hidden = !options.visible,
        .present_flip_x = options.city,
        .with_scene = true,
        .with_ui = true,
    };
    if (!review_sdl_host_init(&host, &cfg)) {
        fprintf(stderr, "GPU fixture SDL init failed: %s\n", host.error);
        return 1;
    }
    GpuSdlDeviceInfo info = gpu_sdl_device_info(host.device);
    printf("sdl_gpu_driver=%s\n", info.driver[0] ? info.driver : "unavailable");
    printf("sdl_gpu_device=%s\n", info.device_name[0] ? info.device_name : "unavailable");
    printf("sdl_rgba16f=%d\n", info.rgba16f_supported ? 1 : 0);
    printf("sdl_scene_depth=%d\n", info.scene_depth_supported ? 1 : 0);
    printf("render_target=%dx%d\n", options.size.width, options.size.height);

    bool ok = review_sdl_host_resize(&host, options.size.width / 2, options.size.height / 2)
        && review_sdl_host_resize(&host, options.size.width, options.size.height);

    if (ok && (!options.city || options.check)) {
        ok = sdl_verify_fixture_2d(
            &host, options.size, options.city ? NULL : options.screenshot_path);
    }
    if (ok) {
        ok = sdl_verify_city_and_stats(&host, options);
    }
    if (ok && (options.check || !options.city)) {
        ok = sdl_verify_sky_and_seeks(&host, options.size);
    }

    if (ok && options.visible) {
        bool alive = true;
        for (int f = 0; f < options.frames && alive; ++f) {
            if (!gpu_sdl_device_begin_frame(host.device)
                || !gpu_sdl_device_present(host.device, options.city)
                || !gpu_sdl_device_end_frame(host.device)) {
                ok = false;
                break;
            }
            alive = review_sdl_host_poll(&host, NULL);
        }
    }

    review_sdl_host_destroy(&host);
    if (!ok) {
        return 1;
    }
    printf("gpu_fixture=ok\n");
    if (options.screenshot_path != NULL) {
        printf("screenshot=%s\n", options.screenshot_path);
    }
    return 0;
}
#endif

int main(int argc, char **argv)
{
    test_scenery_load();
    FixtureOptions options;
    if (!parse_options(argc, argv, &options)) {
        print_usage(argv[0]);
        return 2;
    }
    if (options.renderer_sdl) {
#if !defined(__EMSCRIPTEN__)
        return run_sdl(options);
#else
        fprintf(stderr, "SDL renderer is only supported on native builds.\n");
        return 2;
#endif
    }

    SetConfigFlags(options.visible ? 0 : FLAG_WINDOW_HIDDEN);
    InitWindow(options.size.width, options.size.height, "Proteus GPU fixture");
    if (!IsWindowReady()) {
        fprintf(stderr, "GPU fixture: unable to create a raylib window/context\n");
        return 1;
    }
    SetTraceLogLevel(LOG_WARNING);
    print_context_details(options.size);

    int result = 1;
    WaterfrontGpuScene city = { 0 };
    RenderTexture2D target = { 0 };
    if (options.invalid_shader) {
        result = verify_shader_rejection() ? 1 : 2;
        CloseWindow();
        return result;
    }

    Shader shader = { 0 };
    if (!options.city) {
        char shader_path[1024];
        snprintf(shader_path, sizeof(shader_path), "%s/shaders/gpu_fixture.fs", PROTEUS_ASSET_DIR);
        shader = LoadShader(NULL, shader_path);
        if (!IsShaderValid(shader) || shader.id == rlGetShaderIdDefault()) {
            fprintf(stderr, "GPU fixture: custom fragment shader failed: %s\n", shader_path);
            if (shader.id != 0 && shader.id != rlGetShaderIdDefault())
                UnloadShader(shader);
            CloseWindow();
            return 1;
        }
    }
    if (options.check && !verify_shader_rejection())
        goto cleanup;

    FixtureSize intermediate = { options.size.width / 2, options.size.height / 2 };
    if (!replace_target(&target, intermediate) || !replace_target(&target, options.size))
        goto cleanup;

    if (options.city) {
        if (!draw_city(target, &city, options))
            goto cleanup;
    } else {
        draw_fixture(target, shader);
    }
    Image image = LoadImageFromTexture(target.texture);
    if (!normalize_and_check_image(&image, options.size, options.check && !options.city,
            options.city && !options.shadow_map_view)) {
        UnloadImage(image);
        goto cleanup;
    }
    if (options.check && !options.city && !verify_winding_and_normals(options.size)) {
        UnloadImage(image);
        goto cleanup;
    }
    if (options.screenshot_path != NULL && !ExportImage(image, options.screenshot_path)) {
        fprintf(stderr, "GPU fixture: unable to export screenshot: %s\n", options.screenshot_path);
        UnloadImage(image);
        goto cleanup;
    }
    UnloadImage(image);

    if (options.visible)
        present_target(target, options);
    printf("gpu_fixture=ok\n");
    if (options.screenshot_path != NULL)
        printf("screenshot=%s\n", options.screenshot_path);
    result = 0;

cleanup:
    waterfront_gpu_scene_destroy(&city);
    if (target.id != 0)
        UnloadRenderTexture(target);
    if (shader.id != 0)
        UnloadShader(shader);
    CloseWindow();
    return result;
}
