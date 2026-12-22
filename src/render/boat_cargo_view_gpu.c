#include "render/boat_cargo_view_gpu.h"
#include "core/boat_math.h"
#include "core/boat_model.h"
#include "raymath.h"
#include "render/boat_cargo_view.h"
#include "render/boat_raylib_types.h"

#include <math.h>
#include <string.h>

bool boat_cargo_view_gpu_init(BoatCargoViewGpu *g)
{
    enum { VERTICES = BOAT_MODEL_MAX_TRIANGLES * 3 };
    g->mesh = (Mesh) { .vertexCount = VERTICES, .triangleCount = VERTICES / 3 };
    g->mesh.vertices = MemAlloc(VERTICES * 3 * sizeof(float));
    g->mesh.colors = MemAlloc(VERTICES * 4);
    if (!g->mesh.vertices || !g->mesh.colors) {
        MemFree(g->mesh.vertices);
        MemFree(g->mesh.colors);
        *g = (BoatCargoViewGpu) { 0 };
        return false;
    }
    memset(g->mesh.vertices, 0, VERTICES * 3 * sizeof(float));
    memset(g->mesh.colors, 255, VERTICES * 4);
    UploadMesh(&g->mesh, true);
    g->material = LoadMaterialDefault();
    return g->mesh.vaoId != 0;
}

// One upload/draw loop for the legacy harness look and the frame-lit game entry. FLAT leaves
// colours unchanged; FIXED preserves the harness's original key light and byte truncation; FRAME
// applies the CPU flat-material frame policy.
typedef enum { CARGO_GPU_FLAT, CARGO_GPU_FIXED, CARGO_GPU_FRAME } CargoGpuShading;

static void cargo_gpu_draw(BoatCargoViewGpu *g, const Mesh3D *m, CargoGpuShading shading,
    const WaterfrontLighting *lighting)
{
    if (!g->mesh.vaoId || !m->triangle_count || m->triangle_count > BOAT_MODEL_MAX_TRIANGLES
        || (shading == CARGO_GPU_FRAME && !lighting))
        return;
    BoatVec3 light = boat_vec3_norm((BoatVec3) { -1, 3, 2 });
    for (size_t t = 0; t < m->triangle_count; ++t) {
        Triangle3D triangle = m->triangles[t];
        BoatVec3 a = m->vertices[triangle.vertices[0]];
        BoatVec3 b = m->vertices[triangle.vertices[1]];
        BoatVec3 c = m->vertices[triangle.vertices[2]];
        BoatVec3 normal = boat_vec3_norm(boat_vec3_cross(boat_vec3_sub(b, a), boat_vec3_sub(c, a)));
        float shade = 1;
        BoatVec3 levels = { 1, 1, 1 };
        if (shading == CARGO_GPU_FIXED)
            shade = .3f + .7f * fmaxf(0, boat_vec3_dot(normal, light));
        else if (shading == CARGO_GPU_FRAME) {
            float brightness = lighting->cpu_ambient
                + lighting->cpu_direct
                    * fmaxf(
                        0, boat_vec3_dot(normal, waterfront_lighting_light_direction(lighting)));
            levels = (BoatVec3) { boat_clamp(brightness * lighting->cpu_tint.x, 0, 1),
                boat_clamp(brightness * lighting->cpu_tint.y, 0, 1),
                boat_clamp(brightness * lighting->cpu_tint.z, 0, 1) };
        }
        for (int i = 0; i < 3; ++i) {
            size_t v = t * 3 + i;
            BoatVec3 p = m->vertices[triangle.vertices[i]];
            g->mesh.vertices[v * 3] = p.x;
            g->mesh.vertices[v * 3 + 1] = p.y;
            g->mesh.vertices[v * 3 + 2] = p.z;
            if (shading == CARGO_GPU_FRAME) {
                g->mesh.colors[v * 4] = (unsigned char)(triangle.color.r * levels.x);
                g->mesh.colors[v * 4 + 1] = (unsigned char)(triangle.color.g * levels.y);
                g->mesh.colors[v * 4 + 2] = (unsigned char)(triangle.color.b * levels.z);
            } else {
                g->mesh.colors[v * 4] = (unsigned char)(triangle.color.r * shade);
                g->mesh.colors[v * 4 + 1] = (unsigned char)(triangle.color.g * shade);
                g->mesh.colors[v * 4 + 2] = (unsigned char)(triangle.color.b * shade);
            }
            g->mesh.colors[v * 4 + 3] = 255;
        }
    }
    g->mesh.triangleCount = (int)m->triangle_count;
    g->mesh.vertexCount = g->mesh.triangleCount * 3;
    UpdateMeshBuffer(g->mesh, 0, g->mesh.vertices, g->mesh.triangleCount * 9 * sizeof(float), 0);
    UpdateMeshBuffer(g->mesh, 3, g->mesh.colors, g->mesh.triangleCount * 12, 0);
    DrawMesh(g->mesh, g->material, MatrixIdentity());
}

void boat_cargo_view_gpu_draw(BoatCargoViewGpu *g, const Mesh3D *m, bool lit)
{
    cargo_gpu_draw(g, m, lit ? CARGO_GPU_FIXED : CARGO_GPU_FLAT, NULL);
}

void boat_cargo_view_gpu_draw_lighting(
    BoatCargoViewGpu *g, const Mesh3D *m, const WaterfrontLighting *lighting)
{
    WaterfrontLighting work = boat_cargo_view_work_lighting(*lighting);
    cargo_gpu_draw(g, m, CARGO_GPU_FRAME, &work);
}

void boat_cargo_view_gpu_destroy(BoatCargoViewGpu *g)
{
    if (g->mesh.vaoId)
        UnloadMesh(g->mesh);
    if (g->material.maps)
        UnloadMaterial(g->material);
    *g = (BoatCargoViewGpu) { 0 };
}
