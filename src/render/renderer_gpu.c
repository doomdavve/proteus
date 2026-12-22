#include "render/renderer_gpu.h"
#include "core/boat_clock.h"
#include "core/boat_generated_world.h"
#include "core/waterfront_city.h"
#include "core/waterfront_upstream.h"
#include "render/boat_water_mesh.h"
#include "render/waterfront_corner.h"
#include "scenery/boat_ambient.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_water_atlas.h"
#include "scenery/building_windows.h"

#include "raylib.h"
#include "raymath.h"
#include "render/boat_raylib_types.h"
#include "rlgl.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float *positions;
    float *normals;
    float *texcoords;
    unsigned char *colors;
    unsigned char *occlusion; // Baked ambient occlusion per vertex, 0 (open) to 255.
    unsigned short *facade; // Facade record number + 1 of a migrated wall's vertices, else 0.
    int count;
    int capacity;
} MeshBuilder;

static const Color LAMP_LENS_COLOR = { 255, 218, 132, 255 };
// The far shadow map's square coverage in metres (1.5 m texels at 512).
static const float FAR_SHADOW_COVERAGE = 768;
static const Color HEADLIGHT_LENS_COLOR = { 255, 246, 202, 255 };
// The generated map uses this colour as its water material identifier.
static const Color WATER_COLOR = { 45, 79, 104, 255 };

// Distance detail: the fine grid of windows and street furniture, the window spacing whose
// projected size picks the level, the hysteresis around that distance, and what the far level of
// street furniture keeps.
#define WATERFRONT_GPU_DETAIL_CELL 512.0f
#define DETAIL_WINDOW_SPACING 4.0f
#define DETAIL_BAND .08f
#define DETAIL_SMALLEST_BOX 2.0f

static void builder_destroy(MeshBuilder *builder)
{
    free(builder->positions);
    free(builder->normals);
    free(builder->texcoords);
    free(builder->colors);
    free(builder->occlusion);
    free(builder->facade);
    *builder = (MeshBuilder) { 0 };
}

static bool builder_reserve(MeshBuilder *builder, int additional)
{
    if (additional <= builder->capacity - builder->count)
        return true;
    int capacity = builder->capacity == 0 ? 256 : builder->capacity;
    while (capacity - builder->count < additional)
        capacity *= 2;
    float *positions = malloc((size_t)capacity * 3 * sizeof(*positions));
    float *normals = malloc((size_t)capacity * 3 * sizeof(*normals));
    float *texcoords = malloc((size_t)capacity * 2 * sizeof(*texcoords));
    unsigned char *colors = malloc((size_t)capacity * 4 * sizeof(*colors));
    unsigned char *occlusion = malloc((size_t)capacity);
    unsigned short *facade = malloc((size_t)capacity * sizeof(*facade));
    if (positions == NULL || normals == NULL || texcoords == NULL || colors == NULL
        || occlusion == NULL || facade == NULL) {
        free(facade);
        free(positions);
        free(normals);
        free(texcoords);
        free(colors);
        free(occlusion);
        return false;
    }
    memcpy(positions, builder->positions, (size_t)builder->count * 3 * sizeof(*positions));
    memcpy(normals, builder->normals, (size_t)builder->count * 3 * sizeof(*normals));
    memcpy(texcoords, builder->texcoords, (size_t)builder->count * 2 * sizeof(*texcoords));
    memcpy(colors, builder->colors, (size_t)builder->count * 4 * sizeof(*colors));
    memcpy(occlusion, builder->occlusion, (size_t)builder->count);
    memcpy(facade, builder->facade, (size_t)builder->count * sizeof(*facade));
    free(builder->facade);
    free(builder->positions);
    free(builder->normals);
    free(builder->texcoords);
    free(builder->colors);
    free(builder->occlusion);
    builder->positions = positions;
    builder->normals = normals;
    builder->texcoords = texcoords;
    builder->colors = colors;
    builder->occlusion = occlusion;
    builder->facade = facade;
    builder->capacity = capacity;
    return true;
}

// Legacy roof mapping. Ground triangles replace UVs with material IDs; facades
// replace them with wall-local metres. Both use filtered procedural finishes.
static Vector2 world_uv(Vector3 point, Vector3 normal)
{
    const float density = .04f;
    if (fabsf(normal.y) > fabsf(normal.x) && fabsf(normal.y) > fabsf(normal.z))
        return (Vector2) { point.x * density, point.z * density };
    if (fabsf(normal.x) > fabsf(normal.z))
        return (Vector2) { point.z * density, -point.y * density };
    return (Vector2) { point.x * density, -point.y * density };
}

static bool builder_triangle(MeshBuilder *builder, Vector3 a, Vector3 b, Vector3 c, Color color)
{
    if (!builder_reserve(builder, 3))
        return false;
    Vector3 normal
        = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
    Vector3 points[] = { a, b, c };
    for (int i = 0; i < 3; ++i) {
        int vertex = builder->count++;
        Vector2 uv = world_uv(points[i], normal);
        builder->positions[vertex * 3] = points[i].x;
        builder->positions[vertex * 3 + 1] = points[i].y;
        builder->positions[vertex * 3 + 2] = points[i].z;
        builder->normals[vertex * 3] = normal.x;
        builder->normals[vertex * 3 + 1] = normal.y;
        builder->normals[vertex * 3 + 2] = normal.z;
        builder->texcoords[vertex * 2] = uv.x;
        builder->texcoords[vertex * 2 + 1] = uv.y;
        builder->colors[vertex * 4] = color.r;
        builder->colors[vertex * 4 + 1] = color.g;
        builder->colors[vertex * 4 + 2] = color.b;
        builder->colors[vertex * 4 + 3] = color.a;
        builder->occlusion[vertex] = 0;
        builder->facade[vertex] = 0;
    }
    return true;
}

// The baked corners of the last triangle added, in its a, b, c order; none when CORNERS is NULL.
static void builder_occlusion(MeshBuilder *builder, const unsigned char *corners)
{
    if (corners)
        memcpy(&builder->occlusion[builder->count - 3], corners, 3);
}

static bool builder_quad(
    MeshBuilder *builder, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color)
{
    return builder_triangle(builder, a, b, c, color) && builder_triangle(builder, a, c, d, color);
}

// A window face for the windows pass, which decides at draw time whether it is lit (the schedule
// building_window_lit repeats in assets/shaders/waterfront_city.fs): the texture coordinates carry
// the window seed (low and high 16 bits) and the alpha the face's lit share in 6 bits over the
// facade's lighting profile in 2.
static bool builder_window_quad(
    MeshBuilder *builder, const BuildingWindowFace *face, uint32_t seed, unsigned profile)
{
    Color color = boat_color_to_rl(face->color);
    color.a = (unsigned char)(((color.a * 63u + 127u) / 255u) << 2 | (profile & 3u));
    if (!builder_quad(builder, boat_vec3_to_rl(face->corners[0]), boat_vec3_to_rl(face->corners[1]),
            boat_vec3_to_rl(face->corners[2]), boat_vec3_to_rl(face->corners[3]), color))
        return false;
    for (int i = 1; i <= 6; ++i) {
        builder->texcoords[(builder->count - i) * 2] = (float)(seed & 0xFFFFu);
        builder->texcoords[(builder->count - i) * 2 + 1] = (float)(seed >> 16);
    }
    return true;
}

static bool builder_box(MeshBuilder *builder, Vector3 a, Vector3 b, float width, float depth)
{
    Vector3 direction = Vector3Normalize(Vector3Subtract(b, a));
    Vector3 reference = fabsf(direction.y) > .9f ? (Vector3) { 1, 0, 0 } : (Vector3) { 0, 1, 0 };
    Vector3 right
        = Vector3Scale(Vector3Normalize(Vector3CrossProduct(reference, direction)), width / 2);
    Vector3 up = Vector3Scale(Vector3Normalize(Vector3CrossProduct(direction, right)), depth / 2);
    Vector3 points[8];
    for (int i = 0; i < 8; ++i) {
        Vector3 center = i < 4 ? a : b;
        int corner = i % 4;
        points[i] = Vector3Add(center,
            Vector3Add(Vector3Scale(right, corner == 0 || corner == 3 ? -1 : 1),
                Vector3Scale(up, corner < 2 ? -1 : 1)));
    }
    static const unsigned int faces[][3]
        = { { 0, 2, 1 }, { 0, 3, 2 }, { 5, 7, 4 }, { 5, 6, 7 }, { 4, 3, 0 }, { 4, 7, 3 },
              { 1, 6, 5 }, { 1, 2, 6 }, { 3, 6, 2 }, { 3, 7, 6 }, { 4, 1, 5 }, { 4, 0, 1 } };
    for (size_t i = 0; i < sizeof(faces) / sizeof(faces[0]); ++i) {
        if (!builder_triangle(builder, points[faces[i][0]], points[faces[i][1]],
                points[faces[i][2]], (Color) { 107, 67, 62, 255 }))
            return false;
    }
    return true;
}

static Mesh builder_finish(MeshBuilder *builder)
{
    Mesh mesh = { .vertexCount = builder->count,
        .triangleCount = builder->count / 3,
        .vertices = builder->positions,
        .normals = builder->normals,
        .texcoords = builder->texcoords,
        .colors = builder->colors };
    builder->positions = NULL;
    builder->normals = NULL;
    builder->texcoords = NULL;
    builder->colors = NULL;
    free(builder->occlusion);
    free(builder->facade);
    UploadMesh(&mesh, false);
    *builder = (MeshBuilder) { 0 };
    return mesh;
}

// Static map storage: one interleaved vertex buffer and 16-bit indices per mesh, owned by the GPU.
// Only complete equal precise attribute tuples of what the surface reads share a vertex, so flat
// normals, facade UVs and material seams stay separate. The source arrays are released after
// upload; the map's own scenery, which the CPU renderer, collision and minimap read, is a separate
// copy that this code never owns.
typedef struct {
    float position[3];
    float texcoord[2];
    float normal[3];
    unsigned char color[4];
    unsigned char occlusion;
    unsigned short facade; // Facade record number + 1 (a facade surface only), 0 for none.
} StaticVertex;

// What a map surface's shader reads, which decides how its vertices are stored.
typedef enum {
    STATIC_UNLIT, // Emissive: returns before the normal, on a white 1x1 texture.
    STATIC_FLAT, // Lit on a white 1x1 texture: the coordinates cannot change a pixel.
    STATIC_GROUND, // Lit, and coordinate x is a small WaterfrontGroundMaterial integer.
    STATIC_MAPPED, // Lit, with facade wall metres or roof texture coordinates.
    STATIC_WINDOW, // Emissive, and the coordinates carry the window seed (builder_window_quad).
} StaticSurface;

// WebGL2 always treats index 65535 as primitive restart, so 65,535 vertices are addressable.
#define STATIC_VERTEX_LIMIT 65535
// Chunks end on this source-vertex boundary, which keeps quads and facade wall pairs together.
#define STATIC_CHUNK_STEP 6
// UnloadMesh reads raylib's private MAX_MESH_VERTEX_BUFFERS (9 in 6.0) slots; zero slots are
// skipped.
#define STATIC_MESH_VBO_SLOTS 16

// DrawMesh selects its indexed draw by a non-NULL indices pointer, and reads the indices from the
// bound VAO. This marks a mesh whose indices exist only on the GPU; unload_mesh must not free it.
static unsigned short static_indices_on_gpu;

// Set while uploading a far detail level, which the storage report counts apart.
static bool binding_far;
// Set for the duration of waterfront_gpu_scene_bind, on the render thread.
static WaterfrontGpuScene *binding_scene;

static void unload_mesh(Mesh *mesh)
{
    if (mesh->indices == &static_indices_on_gpu)
        mesh->indices = NULL;
    if (mesh->vaoId != 0)
        UnloadMesh(*mesh);
    *mesh = (Mesh) { 0 };
}

static StaticVertex static_vertex(const MeshBuilder *builder, int source)
{
    StaticVertex vertex;
    memset(&vertex, 0, sizeof(vertex)); // Hashed and compared by bytes.
    memcpy(vertex.position, &builder->positions[source * 3], sizeof(vertex.position));
    memcpy(vertex.texcoord, &builder->texcoords[source * 2], sizeof(vertex.texcoord));
    memcpy(vertex.normal, &builder->normals[source * 3], sizeof(vertex.normal));
    memcpy(vertex.color, &builder->colors[source * 4], sizeof(vertex.color));
    vertex.occlusion = builder->occlusion[source];
    vertex.facade = builder->facade[source];
    return vertex;
}

static unsigned int static_vertex_hash(const StaticVertex *vertex)
{
    const unsigned char *bytes = (const unsigned char *)vertex;
    unsigned int hash = 2166136261u;
    for (size_t i = 0; i < sizeof(*vertex); ++i)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

// Normals are three GL_SHORT integers in an eight-byte slot, read unnormalized: the map shaders
// renormalize them, and normalized integers decode differently before GL 4.2. *ERROR grows to the
// worst component error as the shader reads it. The fourth short is 1 + the baked occlusion
// (0..255), so the shaders read occlusion as w - 1 and an ordinary three-float normal, whose w
// defaults to 1, as unoccluded.
#define STATIC_NORMAL_TYPE 0x1402
#define STATIC_NORMAL_BYTES 8

static void static_normal_pack(const float normal[3], short packed[3], float *error)
{
    float length = 0;
    for (int i = 0; i < 3; ++i) {
        packed[i] = (short)lroundf(Clamp(normal[i], -1.0f, 1.0f) * 32767.0f);
        length += (float)packed[i] * (float)packed[i];
    }
    length = sqrtf(length);
    for (int i = 0; length > 0 && i < 3; ++i)
        *error = fmaxf(*error, fabsf((float)packed[i] / length - normal[i]));
}

// The uploaded form of VERTICES: position and colour, then the normal and coordinates the surface
// reads. Returns the stride, or 0 if out of memory; the caller frees *OUT.
static int static_vertices_pack(
    const StaticVertex *vertices, int count, StaticSurface surface, unsigned char **out)
{
    int stride = (int)(sizeof(vertices->position) + sizeof(vertices->color));
    if (surface != STATIC_UNLIT && surface != STATIC_WINDOW)
        stride += STATIC_NORMAL_BYTES;
    if (surface == STATIC_GROUND)
        stride += 4;
    else if (surface == STATIC_MAPPED || surface == STATIC_WINDOW)
        stride += (int)sizeof(vertices->texcoord);
    *out = calloc((size_t)count, (size_t)stride);
    if (!*out)
        return 0;
    for (int i = 0; i < count; ++i) {
        unsigned char *p = *out + (size_t)i * (size_t)stride;
        memcpy(p, vertices[i].position, sizeof(vertices[i].position));
        p += sizeof(vertices[i].position);
        memcpy(p, vertices[i].color, sizeof(vertices[i].color));
        p += sizeof(vertices[i].color);
        if (surface != STATIC_UNLIT && surface != STATIC_WINDOW) {
            short normal[3];
            static_normal_pack(vertices[i].normal, normal, &binding_scene->geometry.normal_error);
            // A migrated facade wall is horizontal, so its normal's y short is free: it carries
            // the facade record number + 1 for the shader's window mask (waterfront_city.vs).
            if (surface == STATIC_MAPPED && vertices[i].facade)
                normal[1] = (short)vertices[i].facade;
            memcpy(p, normal, sizeof(normal));
            short occlusion = (short)(1 + vertices[i].occlusion);
            memcpy(p + sizeof(normal), &occlusion, sizeof(occlusion));
            binding_scene->geometry.occluded_vertices += vertices[i].occlusion > 0;
            p += STATIC_NORMAL_BYTES;
        }
        if (surface == STATIC_GROUND)
            *p = (unsigned char)vertices[i].texcoord[0];
        else if (surface == STATIC_MAPPED || surface == STATIC_WINDOW)
            memcpy(p, vertices[i].texcoord, sizeof(vertices[i].texcoord));
    }
    return stride;
}

static Mesh static_mesh_upload(const StaticVertex *vertices, int vertex_count,
    const unsigned short *indices, int index_count, StaticSurface surface)
{
    if (binding_scene->map_upload_limit
        && binding_scene->geometry.meshes >= binding_scene->map_upload_limit)
        return (Mesh) { 0 };
    Mesh mesh = { .vertexCount = index_count,
        .triangleCount = index_count / 3,
        .indices = &static_indices_on_gpu };
    mesh.vboId = calloc(STATIC_MESH_VBO_SLOTS, sizeof(*mesh.vboId));
    mesh.vaoId = mesh.vboId ? rlLoadVertexArray() : 0;
    if (!mesh.vaoId) {
        free(mesh.vboId);
        return (Mesh) { 0 };
    }
    unsigned char *packed = NULL;
    const int stride = static_vertices_pack(vertices, vertex_count, surface, &packed);
    rlEnableVertexArray(mesh.vaoId);
    if (packed)
        mesh.vboId[0] = rlLoadVertexBuffer(packed, vertex_count * stride, false);
    free(packed);
    int offset = 0;
    rlSetVertexAttribute(
        RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, RL_FLOAT, false, stride, offset);
    rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION);
    offset += (int)sizeof(vertices->position);
    rlSetVertexAttribute(
        RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, RL_UNSIGNED_BYTE, true, stride, offset);
    rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR);
    offset += (int)sizeof(vertices->color);
    if (surface != STATIC_UNLIT && surface != STATIC_WINDOW) {
        rlSetVertexAttribute(
            RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 4, STATIC_NORMAL_TYPE, false, stride, offset);
        rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL);
        offset += STATIC_NORMAL_BYTES;
    }
    if (surface == STATIC_GROUND || surface == STATIC_MAPPED || surface == STATIC_WINDOW) {
        rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2,
            surface != STATIC_GROUND ? RL_FLOAT : RL_UNSIGNED_BYTE, false, stride, offset);
        rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD);
    }
    mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_INDICES]
        = rlLoadVertexBufferElement(indices, index_count * (int)sizeof(*indices), false);
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    rlDisableVertexBufferElement();
    if (!mesh.vboId[0] || !mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_INDICES]) {
        unload_mesh(&mesh);
        return mesh;
    }
    WaterfrontGpuGeometry *geometry = &binding_scene->geometry;
    ++geometry->meshes;
    if (binding_far) {
        geometry->far_triangles += (size_t)index_count / 3;
        geometry->far_vertex_bytes += (size_t)vertex_count * (size_t)stride;
        geometry->far_index_bytes += (size_t)index_count * sizeof(*indices);
        return mesh;
    }
    geometry->triangles += (size_t)index_count / 3;
    geometry->source_vertices += (size_t)index_count;
    geometry->vertices += (size_t)vertex_count;
    geometry->vertex_bytes += (size_t)vertex_count * (size_t)stride;
    geometry->index_bytes += (size_t)index_count * sizeof(*indices);
    return mesh;
}

// The review-only copy of one chunk's source range, in the unindexed layout of builder_finish.
static bool static_mesh_retain(Mesh *mesh, const MeshBuilder *builder, int first, int count)
{
    mesh->vertices = malloc((size_t)count * 3 * sizeof(*mesh->vertices));
    mesh->normals = malloc((size_t)count * 3 * sizeof(*mesh->normals));
    mesh->texcoords = malloc((size_t)count * 2 * sizeof(*mesh->texcoords));
    mesh->colors = malloc((size_t)count * 4 * sizeof(*mesh->colors));
    if (!mesh->vertices || !mesh->normals || !mesh->texcoords || !mesh->colors)
        return false;
    memcpy(mesh->vertices, &builder->positions[first * 3], (size_t)count * 3 * sizeof(float));
    memcpy(mesh->normals, &builder->normals[first * 3], (size_t)count * 3 * sizeof(float));
    memcpy(mesh->texcoords, &builder->texcoords[first * 2], (size_t)count * 2 * sizeof(float));
    memcpy(mesh->colors, &builder->colors[first * 4], (size_t)count * 4);
    binding_scene->geometry.retained_cpu_bytes += (size_t)count * sizeof(StaticVertex);
    return true;
}

// Uploads source vertices from FIRST, in order, until the index range is full, and sets *NEXT to
// the first one left over. Returns a mesh with no VAO on failure.
static Mesh builder_static_chunk(
    const MeshBuilder *builder, StaticSurface surface, int first, int *next)
{
    int remaining = builder->count - first;
    int slots = 1 << 8;
    while (slots < 2 * STATIC_VERTEX_LIMIT && slots < 2 * remaining)
        slots *= 2;
    int capacity = remaining < STATIC_VERTEX_LIMIT ? remaining : STATIC_VERTEX_LIMIT;
    StaticVertex *vertices = malloc((size_t)capacity * sizeof(*vertices));
    unsigned short *indices = malloc((size_t)remaining * sizeof(*indices));
    int *table = malloc((size_t)slots * sizeof(*table));
    Mesh mesh = { 0 };
    if (!vertices || !indices || !table)
        goto done;
    memset(table, 0xff, (size_t)slots * sizeof(*table));
    int unique = 0, source = first;
    for (; source < builder->count; ++source) {
        if ((source - first) % STATIC_CHUNK_STEP == 0
            && unique + STATIC_CHUNK_STEP > STATIC_VERTEX_LIMIT)
            break;
        StaticVertex vertex = static_vertex(builder, source);
        // What the surface never reads must not split a vertex.
        if (surface != STATIC_MAPPED && surface != STATIC_WINDOW) {
            vertex.texcoord[1] = 0;
            vertex.facade = 0;
        }
        if (surface == STATIC_UNLIT || surface == STATIC_FLAT)
            vertex.texcoord[0] = 0;
        if (surface == STATIC_UNLIT || surface == STATIC_WINDOW) {
            memset(vertex.normal, 0, sizeof(vertex.normal));
            vertex.occlusion = 0;
        }
        unsigned int slot = static_vertex_hash(&vertex) & (unsigned int)(slots - 1);
        while (table[slot] >= 0 && memcmp(&vertices[table[slot]], &vertex, sizeof(vertex)) != 0)
            slot = (slot + 1) & (unsigned int)(slots - 1);
        if (table[slot] < 0) {
            table[slot] = unique;
            vertices[unique++] = vertex;
        }
        indices[source - first] = (unsigned short)table[slot];
    }
    mesh = static_mesh_upload(vertices, unique, indices, source - first, surface);
    if (mesh.vaoId && binding_scene->retain_map_sources
        && !static_mesh_retain(&mesh, builder, first, source - first))
        unload_mesh(&mesh);
    *next = source;
done:
    free(vertices);
    free(indices);
    free(table);
    return mesh;
}

// One static mesh for a map surface that is not tiled. Its source must fit one index range.
// Consumes the builder.
static Mesh builder_finish_static(MeshBuilder *builder, StaticSurface surface)
{
    int next = 0;
    Mesh mesh = builder_static_chunk(builder, surface, 0, &next);
    if (mesh.vaoId && next != builder->count)
        unload_mesh(&mesh);
    builder_destroy(builder);
    return mesh;
}

// The map water: the first index range in scene->water, which is unchanged for a map whose
// water fits one, and any further ranges in scene->water_more. Consumes the builder.
static bool builder_finish_water(MeshBuilder *builder, WaterfrontGpuScene *scene)
{
    bool ok = true;
    for (int first = 0; ok && first < builder->count;) {
        Mesh mesh = builder_static_chunk(builder, STATIC_FLAT, first, &first);
        if (!mesh.vaoId) {
            ok = false;
            break;
        }
        if (!scene->water.vaoId) {
            scene->water = mesh;
            scene->water_head = mesh.vaoId;
            continue;
        }
        Mesh *more
            = realloc(scene->water_more, (size_t)(scene->water_more_count + 1) * sizeof(*more));
        if (!more) {
            unload_mesh(&mesh);
            ok = false;
            break;
        }
        scene->water_more = more;
        more[scene->water_more_count++] = mesh;
    }
    builder_destroy(builder);
    return ok && scene->water.vaoId != 0;
}

// Uniform locations are resolved once per shader and then by hash. These calls sit in the
// per-frame and per-draw paths; the GL name lookup itself is not repeated there.
#define LOCATION_CACHE_SLOTS 32
#define LOCATION_CACHE_ENTRIES 192
typedef struct {
    unsigned int hash;
    int location;
    char name[48];
} LocationEntry;
typedef struct {
    unsigned int id;
    int count;
    LocationEntry entries[LOCATION_CACHE_ENTRIES];
} LocationCache;
static LocationCache location_caches[LOCATION_CACHE_SLOTS];

static unsigned int name_hash(const char *name)
{
    unsigned int hash = 2166136261u;
    for (; *name; ++name) {
        hash ^= (unsigned char)*name;
        hash *= 16777619u;
    }
    return hash;
}

static LocationCache *location_cache(unsigned int id, bool create)
{
    LocationCache *free_slot = NULL;
    for (int i = 0; i < LOCATION_CACHE_SLOTS; ++i) {
        if (location_caches[i].id == id)
            return &location_caches[i];
        if (!location_caches[i].id && !free_slot)
            free_slot = &location_caches[i];
    }
    if (!create || !free_slot)
        return NULL;
    *free_slot = (LocationCache) { .id = id };
    return free_slot;
}

static void forget_locations(Shader shader)
{
    LocationCache *cache = shader.id ? location_cache(shader.id, false) : NULL;
    if (cache)
        *cache = (LocationCache) { 0 };
}

static int cached_location(Shader shader, const char *name)
{
    if (shader.id == 0)
        return -1;
    LocationCache *cache = location_cache(shader.id, true);
    unsigned int hash = name_hash(name);
    if (cache) {
        for (int i = 0; i < cache->count; ++i)
            if (cache->entries[i].hash == hash && strcmp(cache->entries[i].name, name) == 0)
                return cache->entries[i].location;
    }
    int location = GetShaderLocation(shader, name);
    if (cache && cache->count < LOCATION_CACHE_ENTRIES) {
        LocationEntry *entry = &cache->entries[cache->count++];
        snprintf(entry->name, sizeof(entry->name), "%s", name);
        entry->hash = hash;
        entry->location = location;
    }
    return location;
}

static const char *const known_uniforms[] = { "objectColor", "emissive", "instanced",
    "ghostOpacity", "ghostPixelScale", "groundPass", "facadePass", "windowMask", "windowMaskAnchor",
    "windowMaskRange", "facadeData", "reflectionPass", "ambientColor", "ambientOcclusion",
    "directionalColor", "directionalDirection", "directionalIntensity", "shadowsEnabled",
    "lightViewProjection", "shadowMap", "farShadowsEnabled", "farLightViewProjection",
    "farShadowMap", "farShadowTexel", "localLightCount", "localLightPositionRadius[0]",
    "localLightColorIntensity[0]", "localLightDirection[0]", "localLightCone[0]", "cameraPosition",
    "fogColor", "fogStart", "fogEnd", "fogOpacity", "atmosphereEnabled", "objectWakeEnabled",
    "objectWakeLife", "physicalWaves", "radialOrigin", "radialMotion", "stormArea", "stormPhase",
    "stormMotion", "vesselOrigin", "vesselMotion", "vesselShape", "wakeAmplitude", "wakeOffset",
    "objectWakePlayerCount", "objectWakeTrafficLife", "objectWakeData", "playerWakeCount",
    "playerWakeOrigins[0]", "playerWakeParameters[0]", "waterfrontWater", "wavePatch",
    "waveParameters[0]", "sunDirection", "reflectionViewProjection", "crossingWakeTime",
    "detailRipplePhase", "reflectionRipplePhase", "reflectionsEnabled", "reflectionTexture",
    "surfacePixelScale", "presentedPixelScale", "waterPatchPass", "skyForward", "skyRight", "skyUp",
    "skyScale", "skyEye", "squallArea", "squallHeight", "stampEnabled", "stampField", "stampRect",
    "stampOutsideCount", "historyEnabled", "historyField", "historyRect", "historySlopeGain",
    "sceneDepthEnabled", "sceneDepth", "sceneDepthParams", "windowPass", "windowMinute",
    "windowMean", "windowLight", "windowLit", "windowDark", "waterLight", "waterShadowFloor",
    "glintColor", "highlightTint", "glintSheen", "glintSparkle", "lightClusterMode",
    "lightClusters", "lightClusterCount", "lightClusterLayout", "emissiveGain", "reflectionTexel",
    "moonDirection", "moonHalo", "moonDisc", "moonHaloStrength", "moonHaloRadius",
    "moonDiscStrength", "nordicEnabled", "nordicTile", "nordicPhase", "nordicOptions", "gustOffset",
    NULL };

// Resolve every name the renderer uses for each shader once, while the program is valid.
static void prewarm_locations(Shader shader)
{
    for (const char *const *name = known_uniforms; *name; ++name)
        (void)cached_location(shader, *name);
}

static WaterfrontGpuScene *drawing_scene;

static bool object_batch_create(WaterfrontGpuScene *scene);

// Counter for the pass and group being drawn, set only inside waterfront_gpu_scene_draw on the
// render thread. NULL outside a scene draw, when submissions are not counted.
static WaterfrontGpuStats *counting;
static WaterfrontGpuPass counting_pass;

static void submit(Mesh mesh, Material material, Matrix transform, WaterfrontGpuGroup group)
{
    DrawMesh(mesh, material, transform);
    if (counting) {
        WaterfrontGpuCount *count = &counting->mesh[counting_pass][group];
        ++count->submissions;
        ++count->instances;
        count->triangles += (size_t)mesh.triangleCount;
    }
}

static void draw_map_mesh(Mesh mesh, Material material)
{
    if (mesh.vaoId != 0)
        submit(mesh, material, MatrixIdentity(), WATERFRONT_GPU_GROUP_MAP);
}

static void tiled_destroy(WaterfrontGpuTiled *tiled)
{
    for (int i = 0; i < tiled->count; ++i)
        unload_mesh(&tiled->meshes[i]);
    free(tiled->meshes);
    free(tiled->bounds);
    free(tiled->cells);
    *tiled = (WaterfrontGpuTiled) { 0 };
}

WaterfrontGpuGeometry waterfront_gpu_scene_geometry(const WaterfrontGpuScene *scene)
{
    return scene->geometry;
}

int waterfront_gpu_tiled_vertices(const WaterfrontGpuTiled *tiled)
{
    int count = 0;
    for (int i = 0; i < tiled->count; ++i)
        count += tiled->meshes[i].vertexCount;
    return count;
}

// True unless all eight corners of BOX lie outside one clip plane of VIEW_PROJECTION, raylib's
// view * projection (also valid for corners behind a perspective camera).
static bool box_in_view(Matrix m, BoundingBox box)
{
    int outside[6] = { 0 };
    for (int i = 0; i < 8; ++i) {
        Vector3 p = { i & 1 ? box.max.x : box.min.x, i & 2 ? box.max.y : box.min.y,
            i & 4 ? box.max.z : box.min.z };
        float x = m.m0 * p.x + m.m4 * p.y + m.m8 * p.z + m.m12;
        float y = m.m1 * p.x + m.m5 * p.y + m.m9 * p.z + m.m13;
        float z = m.m2 * p.x + m.m6 * p.y + m.m10 * p.z + m.m14;
        float w = m.m3 * p.x + m.m7 * p.y + m.m11 * p.z + m.m15;
        outside[0] += x < -w;
        outside[1] += x > w;
        outside[2] += y < -w;
        outside[3] += y > w;
        outside[4] += z < -w;
        outside[5] += z > w;
    }
    for (int i = 0; i < 6; ++i)
        if (outside[i] == 8)
            return false;
    return true;
}

// Draws the tiles of one map class inside the current 3D pass's view volume.
static void draw_tiled(
    const WaterfrontGpuScene *scene, const WaterfrontGpuTiled *tiled, Material material)
{
    Matrix view_projection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    for (int i = 0; i < tiled->count; ++i) {
        if (scene->culling_disabled || box_in_view(view_projection, tiled->bounds[i]))
            submit(tiled->meshes[i], material, MatrixIdentity(), WATERFRONT_GPU_GROUP_MAP);
        else if (counting)
            ++counting->tiles_culled[counting_pass];
    }
}

// Which level of the detailed classes a pass draws.
typedef enum {
    DETAIL_ALL_NEAR,
    DETAIL_ALL_FAR,
    DETAIL_MAIN,
    DETAIL_REFLECTION,
} DetailSource;

static bool detail_cell_is_far(const WaterfrontGpuScene *scene, int cell)
{
    if (scene->detail_source == DETAIL_ALL_NEAR)
        return false;
    if (scene->detail_source == DETAIL_ALL_FAR)
        return true;
    return scene->detail_far[scene->detail_source == DETAIL_REFLECTION][cell] != 0;
}

// Draws a class with two levels: each cell's near meshes or its far ones.
static void draw_detailed(const WaterfrontGpuScene *scene, const WaterfrontGpuTiled *near,
    const WaterfrontGpuTiled *far, Material material)
{
    Matrix view_projection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    for (int level = 0; level < 2; ++level) {
        const WaterfrontGpuTiled *tiled = level ? far : near;
        for (int i = 0; i < tiled->count; ++i) {
            if (detail_cell_is_far(scene, tiled->cells[i]) != (level == 1))
                continue;
            if (scene->culling_disabled || box_in_view(view_projection, tiled->bounds[i]))
                submit(tiled->meshes[i], material, MatrixIdentity(), WATERFRONT_GPU_GROUP_MAP);
            else if (counting)
                ++counting->tiles_culled[counting_pass];
        }
    }
}

// One level per cell for this view. A cell goes far beyond the distance at which WINDOW_SPACING
// fits one presented pixel, plus a band, and returns inside it, less the band, so a camera
// holding at the threshold cannot flicker between levels. Only horizontal distance from ANCHOR
// decides: the followed boat while playing, so orbiting the camera around it changes no level.
static void detail_select(
    WaterfrontGpuScene *scene, DetailSource source, Vector3 anchor, float fov, float height)
{
    scene->detail_source = DETAIL_ALL_NEAR;
    if (scene->detail_disabled || !scene->detail_far[0])
        return;
    scene->detail_source = source;
    unsigned char *state = scene->detail_far[source == DETAIL_REFLECTION];
    float focal = height / (2 * tanf(fov * .5f));
    float threshold = DETAIL_WINDOW_SPACING * focal;
    float enter = threshold * (1 + DETAIL_BAND), leave = threshold * (1 - DETAIL_BAND);
    unsigned int far_cells = 0;
    for (int z = 0; z < scene->detail_rows; ++z) {
        float low_z = scene->detail_origin.y + (float)z * scene->detail_cell;
        float dz = fmaxf(fmaxf(low_z - anchor.z, anchor.z - low_z - scene->detail_cell), 0);
        for (int x = 0; x < scene->detail_columns; ++x) {
            float low_x = scene->detail_origin.x + (float)x * scene->detail_cell;
            float dx = fmaxf(fmaxf(low_x - anchor.x, anchor.x - low_x - scene->detail_cell), 0);
            float distance = sqrtf(dx * dx + dz * dz);
            unsigned char *far = &state[z * scene->detail_columns + x];
            *far = *far ? distance > leave : distance > enter;
            far_cells += *far;
        }
    }
    if (counting)
        counting->far_cells[counting_pass] = far_cells;
}

// One builder per render tile for a map class.
typedef struct {
    MeshBuilder *tiles;
    size_t count;
} TiledBuilder;

static bool tiled_builder_init(TiledBuilder *builder, size_t tiles)
{
    builder->tiles = calloc(tiles, sizeof(*builder->tiles));
    builder->count = builder->tiles ? tiles : 0;
    return builder->tiles != NULL;
}

static void tiled_builder_destroy(TiledBuilder *builder)
{
    for (size_t i = 0; i < builder->count; ++i)
        builder_destroy(&builder->tiles[i]);
    free(builder->tiles);
    *builder = (TiledBuilder) { 0 };
}

static size_t builder_vertices(const TiledBuilder *builder)
{
    size_t count = 0;
    for (size_t i = 0; i < builder->count; ++i)
        count += (size_t)builder->tiles[i].count;
    return count;
}

// Uploads each non-empty tile with its bounds, grown slightly so that rounding never culls a
// visible edge. A tile too large for one index range becomes several meshes with the same bounds,
// drawn in source order. Consumes the builder, also on failure.
static bool tiled_builder_finish(
    TiledBuilder *builder, WaterfrontGpuTiled *tiled, StaticSurface surface)
{
    *tiled = (WaterfrontGpuTiled) { 0 };
    int capacity = 0;
    bool ok = true;
    for (size_t i = 0; ok && i < builder->count; ++i) {
        MeshBuilder *tile = &builder->tiles[i];
        if (!tile->count)
            continue;
        Vector3 low = { INFINITY, INFINITY, INFINITY }, high = { -INFINITY, -INFINITY, -INFINITY };
        for (int v = 0; v < tile->count; ++v) {
            Vector3 p = { tile->positions[v * 3], tile->positions[v * 3 + 1],
                tile->positions[v * 3 + 2] };
            low = Vector3Min(low, p);
            high = Vector3Max(high, p);
        }
        const Vector3 grow = { .05f, .05f, .05f };
        BoundingBox bounds = { Vector3Subtract(low, grow), Vector3Add(high, grow) };
        for (int first = 0; ok && first < tile->count;) {
            if (tiled->count == capacity) {
                capacity = capacity ? capacity * 2 : 8;
                Mesh *meshes = realloc(tiled->meshes, (size_t)capacity * sizeof(*meshes));
                if (meshes)
                    tiled->meshes = meshes;
                BoundingBox *all = realloc(tiled->bounds, (size_t)capacity * sizeof(*all));
                if (all)
                    tiled->bounds = all;
                int *cells = realloc(tiled->cells, (size_t)capacity * sizeof(*cells));
                if (cells)
                    tiled->cells = cells;
                ok = meshes && all && cells;
                if (!ok)
                    break;
            }
            Mesh mesh = builder_static_chunk(tile, surface, first, &first);
            ok = mesh.vaoId != 0;
            if (ok) {
                tiled->meshes[tiled->count] = mesh;
                tiled->cells[tiled->count] = (int)i;
                tiled->bounds[tiled->count++] = bounds;
            }
        }
    }
    tiled_builder_destroy(builder);
    if (!ok)
        tiled_destroy(tiled);
    return ok;
}

static size_t tile_of(const WaterfrontScenery *scenery, Vector3 a, Vector3 b, Vector3 c)
{
    return boat_map_tiles_owner(
        &scenery->tiles, (BoatVec2) { (a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3 });
}

// The fine grid of the detailed classes subdivides the render tiles.
static int detail_factor(const WaterfrontScenery *scenery)
{
    return fmaxf(1, ceilf(scenery->tiles.tile_size / WATERFRONT_GPU_DETAIL_CELL));
}

static size_t detail_cell_count(const WaterfrontScenery *scenery)
{
    int factor = detail_factor(scenery);
    return (size_t)scenery->tiles.columns * (size_t)scenery->tiles.rows * (size_t)(factor * factor);
}

// The cell holding P, clamped to the edge cells like boat_map_tiles_owner.
static size_t detail_cell_of(const WaterfrontScenery *scenery, Vector3 p)
{
    const BoatMapTiles *tiles = &scenery->tiles;
    int factor = detail_factor(scenery);
    float cell = tiles->tile_size / (float)factor;
    int columns = tiles->columns * factor, rows = tiles->rows * factor;
    int x = (int)floorf((p.x - tiles->origin.x) / cell);
    int z = (int)floorf((p.z - tiles->origin.y) / cell);
    x = x < 0 ? 0 : x >= columns ? columns - 1 : x;
    z = z < 0 ? 0 : z >= rows ? rows - 1 : z;
    return (size_t)z * (size_t)columns + (size_t)x;
}

static bool tiled_builder_finish_far(
    TiledBuilder *builder, WaterfrontGpuTiled *tiled, StaticSurface surface)
{
    binding_far = true;
    bool ok = tiled_builder_finish(builder, tiled, surface);
    binding_far = false;
    return ok;
}

static bool build_source_mesh(Mesh *mesh, const Mesh3D *source)
{
    MeshBuilder builder = { 0 };
    for (size_t i = 0; i < source->triangle_count; ++i) {
        const Triangle3D *t = &source->triangles[i];
        if (!builder_triangle(&builder, boat_vec3_to_rl(source->vertices[t->vertices[0]]),
                boat_vec3_to_rl(source->vertices[t->vertices[1]]),
                boat_vec3_to_rl(source->vertices[t->vertices[2]]), boat_color_to_rl(t->color))) {
            builder_destroy(&builder);
            return false;
        }
    }
    *mesh = builder_finish(&builder);
    return mesh->vaoId != 0;
}

static void update_flag_mesh(Mesh *mesh, const BoatFlagSurface *surface, unsigned int skin)
{
    BoatFlagMesh storage;
    Mesh3D source = boat_flag_skin_mesh(surface, skin, &storage);
    if (!mesh->vaoId) {
        if (!build_source_mesh(mesh, &source))
            return;
    }
    for (size_t i = 0; i < source.triangle_count; ++i) {
        const Triangle3D *triangle = &source.triangles[i];
        Vector3 a = boat_vec3_to_rl(source.vertices[triangle->vertices[0]]);
        Vector3 b = boat_vec3_to_rl(source.vertices[triangle->vertices[1]]);
        Vector3 c = boat_vec3_to_rl(source.vertices[triangle->vertices[2]]);
        Vector3 normal
            = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
        for (int j = 0; j < 3; ++j) {
            size_t v = i * 3 + j;
            BoatVec3 pos = source.vertices[triangle->vertices[j]];
            mesh->vertices[v * 3] = pos.x;
            mesh->vertices[v * 3 + 1] = pos.y;
            mesh->vertices[v * 3 + 2] = pos.z;
            memcpy(&mesh->normals[v * 3], &normal, sizeof(Vector3));
            mesh->colors[v * 4] = triangle->color.r;
            mesh->colors[v * 4 + 1] = triangle->color.g;
            mesh->colors[v * 4 + 2] = triangle->color.b;
            mesh->colors[v * 4 + 3] = triangle->color.a;
        }
    }
    UpdateMeshBuffer(*mesh, 0, mesh->vertices, mesh->vertexCount * 3 * (int)sizeof(float), 0);
    UpdateMeshBuffer(*mesh, 2, mesh->normals, mesh->vertexCount * 3 * (int)sizeof(float), 0);
    UpdateMeshBuffer(*mesh, 3, mesh->colors, mesh->vertexCount * 4, 0);
}

typedef enum {
    CITY_SURFACE_FLAT,
    CITY_SURFACE_FACADE,
    CITY_SURFACE_ROOF,
    CITY_SURFACE_QUAY,
} CitySurface;

static bool builder_ground_triangle(MeshBuilder *builder, Vector3 a, Vector3 b, Vector3 c,
    Color color, WaterfrontGroundMaterial material)
{
    if (!builder_triangle(builder, a, b, c, color))
        return false;
    for (int i = builder->count - 3; i < builder->count; ++i) {
        builder->texcoords[i * 2] = (float)material;
        builder->texcoords[i * 2 + 1] = 0;
    }
    return true;
}

// Each box belongs to the tile owning its centre.
static bool build_corner(const WaterfrontScenery *scenery, WaterfrontGpuTiled *opaque,
    WaterfrontGpuTiled *opaque_far, WaterfrontGpuTiled *emissive, TiledBuilder *ground)
{
    size_t count = scenery->count;
    const WaterfrontCornerBox *boxes = scenery->boxes;
    static const unsigned char faces[][3]
        = { { 0, 2, 1 }, { 0, 3, 2 }, { 5, 7, 4 }, { 5, 6, 7 }, { 4, 3, 0 }, { 4, 7, 3 },
              { 1, 6, 5 }, { 1, 2, 6 }, { 3, 6, 2 }, { 3, 7, 6 }, { 4, 1, 5 }, { 4, 0, 1 } };
    TiledBuilder builders[3] = { 0 };
    if (!tiled_builder_init(&builders[0], detail_cell_count(scenery))
        || !tiled_builder_init(&builders[1], ground->count)
        || !tiled_builder_init(&builders[2], detail_cell_count(scenery))) {
        tiled_builder_destroy(&builders[0]);
        tiled_builder_destroy(&builders[1]);
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        Vector3 center = { 0 };
        Vector3 low = boat_vec3_to_rl(boxes[i].vertices[0]),
                high = boat_vec3_to_rl(boxes[i].vertices[0]);
        for (int v = 0; v < 8; ++v) {
            Vector3 vertex = boat_vec3_to_rl(boxes[i].vertices[v]);
            center = Vector3Add(center, Vector3Scale(vertex, 1 / 8.0f));
            low = Vector3Min(low, vertex);
            high = Vector3Max(high, vertex);
        }
        size_t tile = boat_map_tiles_owner(&scenery->tiles, (BoatVec2) { center.x, center.z });
        size_t cell = detail_cell_of(scenery, center);
        Vector3 size = Vector3Subtract(high, low);
        // Far, a box under half a presented pixel in every direction is gone, not a landmark.
        bool far = fmaxf(size.x, fmaxf(size.y, size.z)) >= DETAIL_SMALLEST_BOX;
        for (size_t f = 0; f < sizeof(faces) / sizeof(faces[0]); ++f) {
            Vector3 a = boat_vec3_to_rl(boxes[i].vertices[faces[f][0]]);
            Vector3 b = boat_vec3_to_rl(boxes[i].vertices[faces[f][1]]);
            Vector3 c = boat_vec3_to_rl(boxes[i].vertices[faces[f][2]]);
            Color color = boat_color_to_rl(boxes[i].color);
            Vector3 normal = Vector3Normalize(
                Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
            int finish = 0;
            // The static kit's surface palette is semantic, like the retained map's.
            // Only tops at ground level: never texture benches, tree crowns, or kerb sides.
            if (!boxes[i].emissive && normal.y > .95f && a.y < 3.9f) {
                if (ColorIsEqual(color, (Color) { 171, 171, 158, 255 }))
                    finish = WATERFRONT_GROUND_PAVING;
                else if (ColorIsEqual(color, (Color) { 76, 109, 73, 255 }))
                    finish = WATERFRONT_GROUND_PLANTING;
                else if (ColorIsEqual(color, (Color) { 98, 106, 112, 255 }))
                    finish = WATERFRONT_GROUND_ASPHALT;
            }
            bool ok;
            if (finish)
                ok = builder_ground_triangle(&ground->tiles[tile], a, b, c, color, finish);
            else if (boxes[i].emissive)
                ok = builder_triangle(&builders[1].tiles[tile], a, b, c, color);
            else
                ok = builder_triangle(&builders[0].tiles[cell], a, b, c, color)
                    && (!far || builder_triangle(&builders[2].tiles[cell], a, b, c, color));
            if (!ok) {
                for (int b = 0; b < 3; ++b)
                    tiled_builder_destroy(&builders[b]);
                return false;
            }
        }
    }
    bool opaque_ok = tiled_builder_finish(&builders[0], opaque, STATIC_FLAT);
    bool emissive_ok = tiled_builder_finish(&builders[1], emissive, STATIC_UNLIT);
    bool far_ok = tiled_builder_finish_far(&builders[2], opaque_far, STATIC_FLAT);
    if (!opaque_ok || !emissive_ok || !far_ok) {
        tiled_destroy(opaque);
        tiled_destroy(opaque_far);
        tiled_destroy(emissive);
        return false;
    }
    return true;
}

// Only imported buildings take roof and facade materials, by colour and measured from their own
// base, so terrain and shore walls at any height stay flat.
static CitySurface city_surface(Vector3 a, Vector3 b, Vector3 c, Color color, unsigned char role)
{
    Vector3 normal
        = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
    float top = fmaxf(a.y, fmaxf(b.y, c.y));
    if (role != BOAT_SCENERY_ROLE_NONE) {
        // A migrated building: its pack records say what each triangle is.
        if (role == BOAT_SCENERY_ROLE_ROOF && normal.y > .95f)
            return CITY_SURFACE_ROOF;
        return waterfront_facade_role(role, boat_vec3_from_rl(a), boat_vec3_from_rl(b),
                   boat_vec3_from_rl(c), boat_color_from_rl(color))
            ? CITY_SURFACE_FACADE
            : CITY_SURFACE_FLAT;
    }
    if (normal.y > .95f)
        return top > 4.0f && waterfront_building_roof(boat_color_from_rl(color))
            ? CITY_SURFACE_ROOF
            : CITY_SURFACE_FLAT;
    if (waterfront_facade_triangle(
            boat_vec3_from_rl(a), boat_vec3_from_rl(b), boat_vec3_from_rl(c),
            boat_color_from_rl(color)))
        return CITY_SURFACE_FACADE;
    return CITY_SURFACE_FLAT;
}

static bool is_water_triangle(const Triangle3D *triangle)
{
    return triangle->color.r == WATER_COLOR.r && triangle->color.g == WATER_COLOR.g
        && triangle->color.b == WATER_COLOR.b;
}

static bool builder_facade_triangle(MeshBuilder *builder, Vector3 a, Vector3 b, Vector3 c,
    Color source, unsigned char role, unsigned facade)
{
    // Generated wall pairs are a,c,b and a,d,c: vertex zero is the same lower
    // corner, and the last vertex reaches the other end in both triangles. Texture rows start
    // at the wall's base, which is 3.5 m in the river.
    Vector3 edge = { c.x - a.x, 0, c.z - a.z };
    float length = Vector3Length(edge);
    if (length < .001f)
        return false;
    Vector3 along = Vector3Scale(edge, 1 / length);
    // A migrated building names its material by role and its colour by its triangles. Legacy
    // buildings keep the retained palette stable per building (including its mapped parts):
    // artistic material assignments, not claims about surveyed facade finishes.
    Color color = { 208, 198, 175, WATERFRONT_FACADE_PLASTER };
    if (role == BOAT_SCENERY_ROLE_WALL_BRICK) {
        color = (Color) { source.r, source.g, source.b, WATERFRONT_FACADE_BRICK };
    } else if (role == BOAT_SCENERY_ROLE_WALL_PANEL) {
        color = (Color) { source.r, source.g, source.b, WATERFRONT_FACADE_PANEL };
    } else if (role == BOAT_SCENERY_ROLE_WALL_PLASTER) {
        color = (Color) { source.r, source.g, source.b, WATERFRONT_FACADE_PLASTER };
    } else if (source.r == 185) {
        color = (Color) { 170, 104, 77, WATERFRONT_FACADE_BRICK };
    } else if (source.r == 190) {
        color = (Color) { 183, 154, 108, WATERFRONT_FACADE_BRICK };
    } else if (source.r == 154) {
        color = (Color) { 147, 165, 174, WATERFRONT_FACADE_PANEL };
    }
    if (!builder_triangle(builder, a, b, c, color))
        return false;
    Vector3 points[] = { a, b, c };
    for (int i = 0; i < 3; ++i) {
        int vertex = builder->count - 3 + i;
        builder->texcoords[vertex * 2] = Vector3DotProduct(Vector3Subtract(points[i], a), along);
        builder->texcoords[vertex * 2 + 1] = points[i].y - a.y;
        builder->facade[vertex] = (unsigned short)facade;
    }
    return true;
}

// The largest facade record number the vertex format carries (a signed 16-bit normal component).
#define FACADE_ID_LIMIT 32767

// Land triangles go to the tile owning their centroid, the catalogue's rule. The second
// triangle of each generated wall pair joins the first's tile, so that every facade mesh keeps
// its a,c,b / a,d,c pairs adjacent.
static bool build_city(const WaterfrontScenery *scenery, WaterfrontGpuTiled *city_mesh,
    WaterfrontGpuTiled *facades, WaterfrontGpuTiled *roofs, WaterfrontGpuTiled *quay,
    WaterfrontGpuScene *scene, WaterfrontGpuTiled *corner, WaterfrontGpuTiled *corner_far,
    WaterfrontGpuTiled *corner_emissive)
{
    const Mesh3D *city = scenery->full->mesh;
    // Baked corners exist only for a loaded pack, in its own triangle order.
    const unsigned char *occlusion
        = boat_scenery_of(scenery->map) == scenery->full ? boat_ambient_of(scenery->map) : NULL;
    const unsigned char *roles = boat_scenery_roles(scenery->full);
    // The wall pairs of the facade records, ascending (buildings and their facades are sorted):
    // their vertices carry the record number for the shader's window mask.
    size_t record_count = 0, next_record = 0;
    const BoatSceneryFacade *records = boat_scenery_facades(scenery->full, &record_count);
    if (record_count > FACADE_ID_LIMIT)
        records = NULL;
    size_t tiles = boat_map_tiles_count(&scenery->tiles);
    TiledBuilder builders[4] = { 0 };
    MeshBuilder water_builder = { 0 };
    const BoatMapDescription *surface_water = boat_water_render_map(scenery->map);
    bool separate_water = surface_water != scenery->map;
    size_t facade_count = 0, facade_tile = 0;
    if (separate_water) {
        const Mesh3D *surface = surface_water->mesh;
        for (size_t i = 0; i < surface->triangle_count; ++i) {
            const Triangle3D *t = &surface->triangles[i];
            if (!builder_triangle(&water_builder,
                    boat_vec3_to_rl(surface->vertices[t->vertices[0]]),
                    boat_vec3_to_rl(surface->vertices[t->vertices[1]]),
                    boat_vec3_to_rl(surface->vertices[t->vertices[2]]),
                    (Color) { 67, 151, 180, 255 }))
                goto failed;
        }
    }
    for (size_t i = 0; i < sizeof(builders) / sizeof(builders[0]); ++i)
        if (!tiled_builder_init(&builders[i], tiles))
            goto failed;
    for (size_t i = 0; i < city->triangle_count; ++i) {
        const Triangle3D *triangle = &city->triangles[i];
        Vector3 a = boat_vec3_to_rl(city->vertices[triangle->vertices[0]]);
        Vector3 b = boat_vec3_to_rl(city->vertices[triangle->vertices[1]]);
        Vector3 c = boat_vec3_to_rl(city->vertices[triangle->vertices[2]]);
        Color color = boat_color_to_rl(triangle->color);
        const unsigned char *corners = occlusion ? &occlusion[i * 3] : NULL;
        unsigned char role = roles ? roles[i] : 0;
        if (is_water_triangle(triangle)) {
            if (!separate_water
                && !builder_triangle(&water_builder, a, b, c, (Color) { 67, 151, 180, 255 }))
                goto failed;
            continue;
        }
        bool planting = (color.r == 72 && color.g == 105) || (color.r == 61 && color.g == 91);
        // Authored bridge beams retain their flat steel/concrete colors.
        bool bridge = boat_map_is_bridge_triangle(scenery->full, i);
        CitySurface surface
            = planting || bridge ? CITY_SURFACE_FLAT : city_surface(a, b, c, color, role);
        Vector3 normal
            = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
        bool road = ColorIsEqual(color, (Color) { 83, 89, 99, 255 });
        bool land = ColorIsEqual(color, (Color) { 135, 139, 144, 255 });
        size_t tile = tile_of(scenery, a, b, c);
        // Roads and planting painted on terrain (the outer map) keep their finish at any
        // height; the bridge deck's road colour stays out of it.
        float top = fmaxf(a.y, fmaxf(b.y, c.y));
        if (normal.y > .95f
            && (((road || land || planting) && top < 4.3f) || ((road || planting) && !bridge))) {
            int finish = planting ? WATERFRONT_GROUND_PLANTING : WATERFRONT_GROUND_CONCRETE;
            if (road)
                finish = WATERFRONT_GROUND_ASPHALT;
            MeshBuilder *ground = &builders[CITY_SURFACE_QUAY].tiles[tile];
            if (!builder_ground_triangle(ground, a, b, c, color, finish))
                goto failed;
            builder_occlusion(ground, corners);
            continue;
        }
        if (surface == CITY_SURFACE_FACADE) {
            if (facade_count++ % 2)
                tile = facade_tile;
            facade_tile = tile;
        }
        MeshBuilder *builder = &builders[surface].tiles[tile];
        unsigned facade_id = 0;
        if (surface == CITY_SURFACE_FACADE && records) {
            while (next_record < record_count && records[next_record].wall + 1 < i)
                ++next_record;
            if (next_record < record_count && records[next_record].wall <= i)
                facade_id = (unsigned)next_record + 1;
        }
        bool ok = surface == CITY_SURFACE_FACADE
            ? builder_facade_triangle(builder, a, b, c, color, role, facade_id)
            : builder_triangle(builder, a, b, c, color);
        if (!ok)
            goto failed;
        builder_occlusion(builder, corners);
    }
    // The compiled river has every surface class; another map needs only its water.
    if (water_builder.count == 0
        || (scenery->map == &waterfront_city_river_map
            && (!builder_vertices(&builders[CITY_SURFACE_FLAT])
                || !builder_vertices(&builders[CITY_SURFACE_FACADE])
                || !builder_vertices(&builders[CITY_SURFACE_ROOF])
                || !builder_vertices(&builders[CITY_SURFACE_QUAY]))))
        goto failed;
    if (!build_corner(scenery, corner, corner_far, corner_emissive, &builders[CITY_SURFACE_QUAY]))
        goto failed;
    bool ok = tiled_builder_finish(&builders[CITY_SURFACE_FLAT], city_mesh, STATIC_FLAT);
    ok = tiled_builder_finish(&builders[CITY_SURFACE_FACADE], facades, STATIC_MAPPED) && ok;
    ok = tiled_builder_finish(&builders[CITY_SURFACE_ROOF], roofs, STATIC_MAPPED) && ok;
    ok = tiled_builder_finish(&builders[CITY_SURFACE_QUAY], quay, STATIC_GROUND) && ok;
    ok = builder_finish_water(&water_builder, scene) && ok;
    if (ok && scenery->map->ocean) {
        BoatHorizon storage;
        Mesh3D sea = boat_water_horizon(&storage, scenery->map);
        ok = build_source_mesh(&scene->horizon, &sea);
    }
    return ok;
failed:
    for (size_t i = 0; i < sizeof(builders) / sizeof(builders[0]); ++i)
        tiled_builder_destroy(&builders[i]);
    builder_destroy(&water_builder);
    return false;
}

// One far window stands for up to two columns on two floors: the same lit area in their mean
// colour, centred on them.
typedef struct {
    Vector3 low, high;
    float area;
    int r, g, b, count;
    uint32_t seed; // The first window's: the block lights as one window.
} WindowBlock;

static bool window_block_flush(MeshBuilder *builder, WindowBlock *block, Vector3 along)
{
    if (!block->count)
        return true;
    Vector3 center = Vector3Scale(Vector3Add(block->low, block->high), .5f);
    float side = sqrtf(block->area);
    Vector3 half = Vector3Scale(along, side * .5f);
    Vector3 p = Vector3Subtract(center, half), q = Vector3Add(center, half);
    p.y = q.y = center.y - side * .5f;
    Vector3 up = { 0, side, 0 };
    Color color = { (unsigned char)(block->r / block->count),
        (unsigned char)(block->g / block->count), (unsigned char)(block->b / block->count), 255 };
    uint32_t seed = block->seed;
    *block = (WindowBlock) { 0 };
    BuildingWindowFace face = { { boat_vec3_from_rl(p), boat_vec3_from_rl(Vector3Add(p, up)),
                                    boat_vec3_from_rl(Vector3Add(q, up)), boat_vec3_from_rl(q) },
        boat_color_from_rl(color) };
    return builder_window_quad(builder, &face, seed, BUILDING_PROFILE_RESIDENTIAL);
}

// Windows join the fine cell of the wall triangle they are derived from, in both levels.
static bool build_windows(
    const WaterfrontScenery *scenery, WaterfrontGpuTiled *mesh, WaterfrontGpuTiled *far_mesh)
{
    const BoatMapDescription *map = scenery->full;
    const Mesh3D *city = map->mesh;
    TiledBuilder tiled = { 0 }, far_tiled = { 0 };
    if (!tiled_builder_init(&tiled, detail_cell_count(scenery))
        || !tiled_builder_init(&far_tiled, detail_cell_count(scenery)))
        goto failed;
    const unsigned char *roles = boat_scenery_roles(map);
    for (size_t i = 0; i < city->triangle_count; ++i) {
        if (boat_map_is_bridge_triangle(map, i))
            continue;
        const Triangle3D *triangle = &city->triangles[i];
        if (roles && roles[i] != BOAT_SCENERY_ROLE_NONE)
            continue; // Migrated building: no generic windows (its facade records have them).
        Vector3 a = boat_vec3_to_rl(city->vertices[triangle->vertices[0]]);
        Vector3 c = boat_vec3_to_rl(city->vertices[triangle->vertices[1]]);
        Vector3 b = boat_vec3_to_rl(city->vertices[triangle->vertices[2]]);
        if (!waterfront_window_wall(triangle->color, boat_vec3_from_rl(a), boat_vec3_from_rl(c),
                boat_vec3_from_rl(b)))
            continue;
        Vector3 edge = Vector3Subtract(b, a);
        float length = Vector3Length(edge);
        Vector3 along = Vector3Scale(edge, 1 / length);
        Vector3 normal = { along.z, 0, -along.x };
        Vector3 centroid = Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1 / 3.0f);
        size_t cell = detail_cell_of(scenery, centroid);
        MeshBuilder *builder = &tiled.tiles[cell];
        MeshBuilder *far_builder = &far_tiled.tiles[cell];
        int columns = 0;
        while (2.5f + (float)columns * 4 < length - 1.5f)
            ++columns;
        int floors = 0;
        while (a.y + 2.5f + (float)floors * 3.2f < c.y - 1)
            ++floors;
        for (int block_floor = 0; block_floor < floors; block_floor += 2) {
            for (int block_column = 0; block_column < columns; block_column += 2) {
                WindowBlock block = { 0 };
                for (int floor = block_floor; floor < floors && floor < block_floor + 2; ++floor) {
                    for (int column = block_column; column < columns && column < block_column + 2;
                        ++column) {
                        unsigned int seed = waterfront_window_seed(i, column, floor);
                        Color color = boat_color_to_rl(waterfront_window_glass(seed));
                        color.a = 255;
                        Vector3 p = Vector3Add(
                            Vector3Add(a, Vector3Scale(along, 2.5f + (float)column * 4)),
                            Vector3Scale(normal, .035f));
                        p.y = a.y + 1.5f + (float)floor * 3.2f;
                        float width = floor == 0 ? 2.2f : 1.5f, height = floor == 0 ? 1.9f : 1.5f;
                        Vector3 q = Vector3Add(p, Vector3Scale(along, width));
                        Vector3 up = { 0, height, 0 };
                        BuildingWindowFace face
                            = { { boat_vec3_from_rl(p), boat_vec3_from_rl(Vector3Add(p, up)),
                                    boat_vec3_from_rl(Vector3Add(q, up)), boat_vec3_from_rl(q) },
                                  boat_color_from_rl(color) };
                        if (!builder_window_quad(
                                builder, &face, seed, BUILDING_PROFILE_RESIDENTIAL))
                            goto failed;
                        Vector3 top = Vector3Add(q, up);
                        block.low = block.count ? Vector3Min(block.low, Vector3Min(p, top))
                                                : Vector3Min(p, top);
                        block.high = block.count ? Vector3Max(block.high, Vector3Max(p, top))
                                                 : Vector3Max(p, top);
                        block.area += width * height;
                        block.r += color.r;
                        block.g += color.g;
                        block.b += color.b;
                        if (!block.count)
                            block.seed = seed;
                        ++block.count;
                    }
                }
                if (!window_block_flush(far_builder, &block, along))
                    goto failed;
            }
        }
    }
    bool ok = tiled_builder_finish(&tiled, mesh, STATIC_WINDOW);
    bool far_ok = tiled_builder_finish_far(&far_tiled, far_mesh, STATIC_WINDOW);
    return ok && far_ok;
failed:
    tiled_builder_destroy(&tiled);
    tiled_builder_destroy(&far_tiled);
    return false;
}

// Facade records of migrated buildings (scenery/building_windows.h). Each is a row of three
// RGBA32F texels for the facade shader's window mask, FACADE_ROW records to a texture row, and a
// member of the detail cell holding its wall's middle, which expands them into quads.
#define FACADE_ROW 256
// A cell expands this far inside the near range, so quads exist before the mask stops drawing, and
// is released beyond twice the near range.
#define WINDOW_PREFETCH 96.0f

static bool build_window_data(const WaterfrontScenery *scenery, WaterfrontGpuScene *scene)
{
    const BoatMapDescription *map = scenery->full;
    size_t count = 0, styles = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(map, &count);
    const BoatSceneryWindowStyle *style = boat_scenery_window_styles(map, &styles);
    if (!facades || !style)
        return true; // No migrated buildings.
    size_t cells = detail_cell_count(scenery);
    scene->window_cell_total = (int)cells;
    scene->window_cell_start = calloc(cells + 1, sizeof(*scene->window_cell_start));
    scene->window_cell_facades = malloc(count * sizeof(*scene->window_cell_facades));
    scene->window_cells = calloc(cells, sizeof(*scene->window_cells));
    scene->window_cell_ready = calloc(cells, 1);
    scene->window_reveal_ready = calloc(count, 1);
    scene->window_cell_reveals = calloc(cells, sizeof(*scene->window_cell_reveals));
    scene->window_facade_total = (unsigned)count;
    unsigned *cell_of = malloc(count * sizeof(*cell_of));
    if (!scene->window_cell_start || !scene->window_cell_facades || !scene->window_cells
        || !scene->window_cell_ready || !scene->window_reveal_ready || !scene->window_cell_reveals
        || !cell_of) {
        free(cell_of);
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        BuildingWall wall;
        if (!building_wall(map->mesh, &facades[i], &wall)) {
            free(cell_of);
            return false;
        }
        Vector3 middle = Vector3Scale(
            Vector3Add(boat_vec3_to_rl(wall.origin), boat_vec3_to_rl(wall.end)), .5f);
        cell_of[i] = (unsigned)detail_cell_of(scenery, middle);
        ++scene->window_cell_start[cell_of[i] + 1];
    }
    for (size_t c = 0; c < cells; ++c)
        scene->window_cell_start[c + 1] += scene->window_cell_start[c];
    unsigned *fill = calloc(cells, sizeof(*fill));
    if (!fill) {
        free(cell_of);
        return false;
    }
    for (size_t i = 0; i < count; ++i)
        scene->window_cell_facades[scene->window_cell_start[cell_of[i]] + fill[cell_of[i]]++]
            = (unsigned)i;
    free(fill);
    free(cell_of);
    scene->window_map = map;
    if (count > FACADE_ID_LIMIT)
        return true; // The vertices cannot name them: the quads alone, in every cell.
    size_t rows = (count + FACADE_ROW - 1) / FACADE_ROW;
    float *texels = calloc(rows * FACADE_ROW * 3 * 4, sizeof(float));
    if (!texels)
        return false;
    for (size_t i = 0; i < count; ++i) {
        const BoatSceneryFacade *f = &facades[i];
        const BoatSceneryWindowStyle *st = &style[f->style];
        uint32_t seed = building_window_facade_seed(f->id_hash, f->index);
        float *t = &texels[((i / FACADE_ROW) * FACADE_ROW * 3 + (i % FACADE_ROW) * 3) * 4];
        memcpy(t,
            (float[]) { (float)(seed & 0xFFFF), (float)(seed >> 16), (float)f->bays,
                (float)(f->floors | (unsigned)f->profile << 16), st->first_bay, st->bay_pitch,
                st->first_floor, st->floor_pitch, st->ground_width, st->ground_height,
                st->upper_width, st->upper_height },
            12 * sizeof(float));
    }
    Image image = { texels, FACADE_ROW * 3, (int)rows, 1, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32 };
    scene->facade_data = LoadTextureFromImage(image);
    free(texels);
    if (!IsTextureValid(scene->facade_data)) {
        scene->facade_data = (Texture2D) { 0 };
        return false;
    }
    SetTextureFilter(scene->facade_data, TEXTURE_FILTER_POINT);
    SetTextureWrap(scene->facade_data, TEXTURE_WRAP_CLAMP);
    return true;
}

typedef struct {
    MeshBuilder *builder;
    bool ok;
} WindowQuads;

static void add_window_quad(const BuildingWindow *w, void *user)
{
    WindowQuads *quads = user;
    // The pane and its reveal bands; alpha carries each face's lit share to the windows pass,
    // which draws opaque.
    BuildingWindowFace faces[BUILDING_WINDOW_FACES_MAX];
    BuildingWindow potential = *w;
    potential.occupied = true; // The lit share of every face; the shader applies the schedule.
    size_t n = building_window_faces(&potential, faces);
    for (size_t i = 0; i < n; ++i)
        quads->ok
            = quads->ok && builder_window_quad(quads->builder, &faces[i], w->seed, w->profile);
}

typedef struct {
    MeshBuilder *builder;
    const BuildingWall *wall;
    bool ok;
} RevealQuads;

static void add_reveal(const BuildingWindow *w, void *user)
{
    RevealQuads *quads = user;
    BuildingWindowFace faces[BUILDING_WINDOW_REVEAL_MAX];
    size_t n = building_window_reveal(w, quads->wall, faces);
    for (size_t i = 0; i < n; ++i)
        quads->ok = quads->ok
            && builder_quad(quads->builder, boat_vec3_to_rl(faces[i].corners[0]),
                boat_vec3_to_rl(faces[i].corners[1]), boat_vec3_to_rl(faces[i].corners[2]),
                boat_vec3_to_rl(faces[i].corners[3]), boat_color_to_rl(faces[i].color));
}

// The relief (building_window_reveal) of every facade marked active, as one mesh set, so the
// pass costs a few submissions however many facades are near.
static bool reveal_rebuild(WaterfrontGpuScene *scene)
{
    const BoatMapDescription *map = scene->window_map;
    size_t count = 0, styles = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(map, &count);
    const BoatSceneryWindowStyle *style = boat_scenery_window_styles(map, &styles);
    for (int i = 0; i < scene->window_reveal.count; ++i)
        scene->window_reveal_triangles -= (size_t)scene->window_reveal.meshes[i].triangleCount;
    tiled_destroy(&scene->window_reveal);
    TiledBuilder one = { 0 };
    if (!tiled_builder_init(&one, 1))
        return false;
    bool any = false;
    RevealQuads quads = { &one.tiles[0], NULL, true };
    for (unsigned f = 0; f < scene->window_facade_total && f < count; ++f) {
        BuildingWall wall;
        if (!scene->window_reveal_ready[f] || !building_wall(map->mesh, &facades[f], &wall))
            continue;
        quads.wall = &wall;
        building_windows(&facades[f], &style[facades[f].style], &wall, add_reveal, &quads);
        any = true;
    }
    if (!quads.ok || !any) {
        tiled_builder_destroy(&one);
        return quads.ok;
    }
    WaterfrontGpuGeometry saved = scene->geometry;
    binding_scene = scene;
    bool ok = tiled_builder_finish(&one, &scene->window_reveal, STATIC_UNLIT);
    binding_scene = NULL;
    scene->geometry = saved;
    for (int i = 0; ok && i < scene->window_reveal.count; ++i)
        scene->window_reveal_triangles += (size_t)scene->window_reveal.meshes[i].triangleCount;
    if (!ok)
        tiled_destroy(&scene->window_reveal);
    return ok;
}

static void window_cell_release(WaterfrontGpuScene *scene, int cell)
{
    for (int i = 0; i < scene->window_cells[cell].count; ++i)
        scene->window_quads -= (size_t)scene->window_cells[cell].meshes[i].triangleCount / 2;
    tiled_destroy(&scene->window_cells[cell]);
    scene->window_cell_ready[cell] = 0;
    ++scene->window_released;
}

// Expands the facades of CELL into one window mesh set. Review counters of the bound map's
// static storage are not touched: these meshes come and go while drawing.
static bool window_cell_expand(WaterfrontGpuScene *scene, int cell)
{
    const BoatMapDescription *map = scene->window_map;
    size_t count = 0, styles = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(map, &count);
    const BoatSceneryWindowStyle *style = boat_scenery_window_styles(map, &styles);
    TiledBuilder one = { 0 };
    if (!tiled_builder_init(&one, 1))
        return false;
    WindowQuads quads = { &one.tiles[0], true };
    for (unsigned k = scene->window_cell_start[cell]; k < scene->window_cell_start[cell + 1]; ++k) {
        const BoatSceneryFacade *f = &facades[scene->window_cell_facades[k]];
        BuildingWall wall;
        if (building_wall(map->mesh, f, &wall))
            building_windows(f, &style[f->style], &wall, add_window_quad, &quads);
    }
    if (!quads.ok) {
        tiled_builder_destroy(&one);
        return false;
    }
    WaterfrontGpuGeometry saved = scene->geometry;
    binding_scene = scene;
    bool ok = tiled_builder_finish(&one, &scene->window_cells[cell], STATIC_WINDOW);
    binding_scene = NULL;
    scene->geometry = saved;
    for (int i = 0; ok && i < scene->window_cells[cell].count; ++i)
        scene->window_quads += (size_t)scene->window_cells[cell].meshes[i].triangleCount / 2;
    scene->window_cell_ready[cell] = ok;
    scene->window_expanded += ok;
    if (!ok)
        tiled_destroy(&scene->window_cells[cell]);
    return ok;
}

// Once per frame, before any pass: the cells within the near range (and a prefetch margin) of
// ANCHOR hold quads, the ones beyond twice the range do not. Without the mask texture every cell
// expands once and stays.
static void reveal_select(WaterfrontGpuScene *scene, Vector3 anchor);
static void window_select(WaterfrontGpuScene *scene, Vector3 anchor)
{
    scene->window_anchor = (Vector2) { anchor.x, anchor.z };
    scene->window_expanded = scene->window_released = 0;
    if (!scene->window_map)
        return;
    bool all = scene->facade_data.id == 0;
    reveal_select(scene, anchor);
    int cells = scene->detail_columns * scene->detail_rows;
    for (int z = 0; z < scene->detail_rows; ++z) {
        float low_z = scene->detail_origin.y + (float)z * scene->detail_cell;
        float dz = fmaxf(fmaxf(low_z - anchor.z, anchor.z - low_z - scene->detail_cell), 0);
        for (int x = 0; x < scene->detail_columns; ++x) {
            int cell = z * scene->detail_columns + x;
            if (cell >= cells
                || scene->window_cell_start[cell] == scene->window_cell_start[cell + 1])
                continue;
            float low_x = scene->detail_origin.x + (float)x * scene->detail_cell;
            float dx = fmaxf(fmaxf(low_x - anchor.x, anchor.x - low_x - scene->detail_cell), 0);
            float distance = sqrtf(dx * dx + dz * dz);
            if (!scene->window_cell_ready[cell]
                && (all || distance <= BUILDING_WINDOW_NEAR_RANGE + WINDOW_PREFETCH))
                window_cell_expand(scene, cell);
            else if (!all && scene->window_cell_ready[cell]
                && distance > 2 * BUILDING_WINDOW_NEAR_RANGE)
                window_cell_release(scene, cell);
        }
    }
}

#define REVEAL_REACH 150.0f // Half the longest wall that a cell's facade list can hold, metres.

// Facades whose wall lies within the deep range of ANCHOR hold their relief; those beyond a margin
// past it do not.
static void reveal_select(WaterfrontGpuScene *scene, Vector3 anchor)
{
    size_t count = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(scene->window_map, &count);
    bool changed = false;
    // A facade belongs to the cell of its wall's middle, so only the cells within the deep range
    // plus the longest walls (REVEAL_REACH) of the anchor can hold a facade within the range; the
    // rest are cleared if they were marked. This keeps the pass off the city's whole facade list.
    const float reach = BUILDING_WINDOW_DEEP_RANGE + 20.0f + REVEAL_REACH;
    for (int z = 0; z < scene->detail_rows; ++z) {
        float low_z = scene->detail_origin.y + (float)z * scene->detail_cell;
        float dz = fmaxf(fmaxf(low_z - anchor.z, anchor.z - low_z - scene->detail_cell), 0);
        for (int x = 0; x < scene->detail_columns; ++x) {
            int cell = z * scene->detail_columns + x;
            if (cell >= scene->window_cell_total
                || scene->window_cell_start[cell] == scene->window_cell_start[cell + 1])
                continue;
            float low_x = scene->detail_origin.x + (float)x * scene->detail_cell;
            float dx = fmaxf(fmaxf(low_x - anchor.x, anchor.x - low_x - scene->detail_cell), 0);
            bool far = dx * dx + dz * dz > reach * reach;
            if (far && !scene->window_cell_reveals[cell])
                continue;
            for (unsigned k = scene->window_cell_start[cell];
                k < scene->window_cell_start[cell + 1]; ++k) {
                unsigned i = scene->window_cell_facades[k];
                if (i >= count || i >= scene->window_facade_total)
                    continue;
                float distance = 1e9f;
                BuildingWall wall;
                if (!far && building_wall(scene->window_map->mesh, &facades[i], &wall)) {
                    // Horizontal distance from the anchor to the wall segment.
                    float ex = wall.end.x - wall.origin.x, ez = wall.end.z - wall.origin.z;
                    float t = ((anchor.x - wall.origin.x) * ex + (anchor.z - wall.origin.z) * ez)
                        / (ex * ex + ez * ez);
                    t = fminf(fmaxf(t, 0), 1);
                    float px = anchor.x - (wall.origin.x + ex * t);
                    float pz = anchor.z - (wall.origin.z + ez * t);
                    distance = sqrtf(px * px + pz * pz);
                }
                if (!scene->window_reveal_ready[i] && distance <= BUILDING_WINDOW_DEEP_RANGE) {
                    scene->window_reveal_ready[i] = 1;
                    ++scene->window_cell_reveals[cell];
                    changed = true;
                } else if (scene->window_reveal_ready[i]
                    && distance > BUILDING_WINDOW_DEEP_RANGE + 20.0f) {
                    scene->window_reveal_ready[i] = 0;
                    --scene->window_cell_reveals[cell];
                    changed = true;
                }
            }
        }
    }
    if (changed)
        reveal_rebuild(scene);
}

static Vector3 crane_point(float x, float y, float z)
{
    const float angle = .056f;
    return (Vector3) { x * cosf(angle) - z * sinf(angle), y, x * sinf(angle) + z * cosf(angle) };
}

// Each foot stands on the kit's ground; the gantry keeps its authored height.
static bool build_crane(Mesh *mesh, const WaterfrontScenery *scenery)
{
    MeshBuilder builder = { 0 };
    for (int side = -1; side <= 1; side += 2) {
        float sill = 1.5f;
        for (int face = -1; face <= 1; face += 2) {
            Vector3 foot = crane_point(side * 49.0f, 0, face * 5.0f);
            foot.y = waterfront_scenery_ground(scenery, foot.x, foot.z);
            sill += foot.y * .5f;
            if (!builder_box(&builder, foot, crane_point(side * 45, 73, face * 3), 3, 3))
                goto failed;
        }
        if (!builder_box(
                &builder, crane_point(side * 49, sill, -5), crane_point(side * 49, sill, 5), 4, 4)
            || !builder_box(
                &builder, crane_point(side * 47, 35, -4), crane_point(side * 47, 35, 4), 2, 2))
            goto failed;
    }
    if (!builder_box(&builder, crane_point(-55, 76, 0), crane_point(55, 76, 0), 8, 6)
        || !builder_box(&builder, crane_point(-15, 81, 0), crane_point(3, 81, 0), 8, 4)
        || !builder_box(&builder, crane_point(5, 75, 0), crane_point(5, 48, 0), .4f, .4f)
        || !builder_box(&builder, crane_point(2, 48, 0), crane_point(8, 48, 0), 1.5f, 1.5f))
        goto failed;
    *mesh = builder_finish_static(&builder, STATIC_FLAT);
    return mesh->vaoId != 0;
failed:
    builder_destroy(&builder);
    return false;
}

static bool build_unit_cube(Mesh *mesh)
{
    static const Vector3 points[] = {
        { -.5f, -.5f, -.5f },
        { .5f, -.5f, -.5f },
        { .5f, .5f, -.5f },
        { -.5f, .5f, -.5f },
        { -.5f, -.5f, .5f },
        { .5f, -.5f, .5f },
        { .5f, .5f, .5f },
        { -.5f, .5f, .5f },
    };
    static const unsigned char faces[][3] = {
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
    MeshBuilder builder = { 0 };
    for (size_t i = 0; i < sizeof(faces) / sizeof(faces[0]); ++i) {
        if (!builder_triangle(
                &builder, points[faces[i][0]], points[faces[i][1]], points[faces[i][2]], WHITE)) {
            builder_destroy(&builder);
            return false;
        }
    }
    *mesh = builder_finish(&builder);
    return mesh->vaoId != 0;
}

static bool build_unit_plane(Mesh *mesh)
{
    MeshBuilder builder = { 0 };
    if (!builder_quad(&builder, (Vector3) { -.5f, 0, -.5f }, (Vector3) { -.5f, 0, .5f },
            (Vector3) { .5f, 0, .5f }, (Vector3) { .5f, 0, -.5f }, WHITE)) {
        builder_destroy(&builder);
        return false;
    }
    *mesh = builder_finish(&builder);
    return mesh->vaoId != 0;
}

static bool load_detail_texture(
    Texture2D *texture, const char *fragment_shader_path, const char *asset_name)
{
    const char *slash = strrchr(fragment_shader_path, '/');
    if (slash == NULL || (size_t)(slash - fragment_shader_path) > 900)
        return false;
    char texture_path[1024];
    snprintf(texture_path, sizeof(texture_path), "%.*s/../textures/%s",
        (int)(slash - fragment_shader_path), fragment_shader_path, asset_name);
    *texture = LoadTexture(texture_path);
    if (texture->id == 0)
        return false;
    SetTextureFilter(*texture, TEXTURE_FILTER_POINT);
    SetTextureWrap(*texture, TEXTURE_WRAP_REPEAT);
    return true;
}

static bool init_detail_material(Material *material, Shader shader, Texture2D texture)
{
    *material = LoadMaterialDefault();
    if (material->maps == NULL)
        return false;
    material->shader = shader;
    material->maps[MATERIAL_MAP_DIFFUSE].texture = texture;
    return true;
}

static Shader load_city_shader(const char *fragment_shader_path)
{
    const char *slash = strrchr(fragment_shader_path, '/');
    if (slash == NULL || (size_t)(slash - fragment_shader_path) > 900)
        return (Shader) { 0 };
    char vertex_shader_path[1024];
    snprintf(vertex_shader_path, sizeof(vertex_shader_path), "%.*s/waterfront_city.vs",
        (int)(slash - fragment_shader_path), fragment_shader_path);
    return LoadShader(vertex_shader_path, fragment_shader_path);
}

static Shader load_shadow_shader(const char *fragment_shader_path)
{
    const char *slash = strrchr(fragment_shader_path, '/');
    if (slash == NULL || (size_t)(slash - fragment_shader_path) > 900)
        return (Shader) { 0 };
    char vertex_shader_path[1024];
    char fragment_path[1024];
    snprintf(vertex_shader_path, sizeof(vertex_shader_path), "%.*s/waterfront_shadow.vs",
        (int)(slash - fragment_shader_path), fragment_shader_path);
    snprintf(fragment_path, sizeof(fragment_path), "%.*s/waterfront_shadow.fs",
        (int)(slash - fragment_shader_path), fragment_shader_path);
    return LoadShader(vertex_shader_path, fragment_path);
}

static Shader load_water_shader(const char *fragment_shader_path)
{
    const char *slash = strrchr(fragment_shader_path, '/');
    if (slash == NULL || (size_t)(slash - fragment_shader_path) > 900)
        return (Shader) { 0 };
    char vertex_shader_path[1024];
    char fragment_path[1024];
    snprintf(vertex_shader_path, sizeof(vertex_shader_path), "%.*s/waterfront_water.vs",
        (int)(slash - fragment_shader_path), fragment_shader_path);
    snprintf(fragment_path, sizeof(fragment_path), "%.*s/waterfront_water.fs",
        (int)(slash - fragment_shader_path), fragment_shader_path);
    return LoadShader(vertex_shader_path, fragment_path);
}

static Shader load_sky_shader(const char *fragment_shader_path)
{
    const char *slash = strrchr(fragment_shader_path, '/');
    if (slash == NULL || (size_t)(slash - fragment_shader_path) > 900)
        return (Shader) { 0 };
    char path[1024];
    snprintf(path, sizeof(path), "%.*s/waterfront_sky.fs", (int)(slash - fragment_shader_path),
        fragment_shader_path);
    return LoadShader(NULL, path);
}

// A framebuffer with only a WIDTH x HEIGHT depth texture: shadow maps and the scene depth copy.
static bool create_depth_target(RenderTexture2D *target, int width, int height)
{
    *target = (RenderTexture2D) { 0 };
    target->id = rlLoadFramebuffer();
    if (target->id == 0)
        return false;
    target->texture.width = width;
    target->texture.height = height;
    target->depth.id = rlLoadTextureDepth(width, height, false);
    target->depth.width = width;
    target->depth.height = height;
    target->depth.mipmaps = 1;
    if (target->depth.id == 0) {
        rlUnloadFramebuffer(target->id);
        *target = (RenderTexture2D) { 0 };
        return false;
    }
    rlEnableFramebuffer(target->id);
    rlFramebufferAttach(
        target->id, target->depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    bool complete = rlFramebufferComplete(target->id);
    rlDisableFramebuffer();
    if (!complete) {
        rlUnloadFramebuffer(target->id);
        *target = (RenderTexture2D) { 0 };
        return false;
    }
    SetTextureFilter(target->depth, TEXTURE_FILTER_POINT);
    return true;
}

static bool create_shadow_map(RenderTexture2D *target, int size)
{
    return create_depth_target(target, size, size);
}

// Copy the active render texture's depth, holding the opaque scene so far, into a texture the
// water shader can read while it writes the original. The default framebuffer has no readable
// depth, so drawing there keeps the water's fallback.
static void copy_scene_depth(WaterfrontGpuScene *scene, int width, int height)
{
    scene->scene_depth_valid = false;
    unsigned int source = rlGetActiveFramebuffer();
    if (scene->scene_depth_disabled || source == 0 || width <= 0 || height <= 0)
        return;
    if (scene->scene_depth.texture.width != width || scene->scene_depth.texture.height != height) {
        if (scene->scene_depth.id != 0)
            rlUnloadFramebuffer(scene->scene_depth.id);
        if (!create_depth_target(&scene->scene_depth, width, height))
            return;
    }
    rlDrawRenderBatchActive();
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, source);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, scene->scene_depth.id);
    rlBlitFramebuffer(0, 0, width, height, 0, 0, width, height, 0x00000100); // GL_DEPTH_BUFFER_BIT
    rlEnableFramebuffer(source);
    scene->scene_depth_valid = true;
}

// The extra water ranges belong to the bound map's water; a caller that swaps scene->water (the
// basin plane, a fixture's hidden water) leaves them out.
static bool water_more_bound(const WaterfrontGpuScene *scene)
{
    return scene->water_more_count > 0 && scene->water.vaoId == scene->water_head;
}

static void unbind_map(WaterfrontGpuScene *scene)
{
    tiled_destroy(&scene->city);
    tiled_destroy(&scene->facades);
    tiled_destroy(&scene->roofs);
    tiled_destroy(&scene->quay);
    unload_mesh(&scene->horizon);
    unload_mesh(&scene->water);
    for (int i = 0; i < scene->water_more_count; ++i)
        unload_mesh(&scene->water_more[i]);
    free(scene->water_more);
    scene->water_more = NULL;
    scene->water_more_count = 0;
    scene->water_head = 0;
    tiled_destroy(&scene->windows);
    tiled_destroy(&scene->corner);
    tiled_destroy(&scene->corner_emissive);
    tiled_destroy(&scene->windows_far);
    tiled_destroy(&scene->corner_far);
    for (int view = 0; view < 2; ++view) {
        free(scene->detail_far[view]);
        scene->detail_far[view] = NULL;
    }
    if (scene->window_cells)
        for (int cell = 0; cell < scene->window_cell_total; ++cell)
            tiled_destroy(&scene->window_cells[cell]);
    tiled_destroy(&scene->window_reveal);
    free(scene->window_reveal_ready);
    scene->window_reveal_ready = NULL;
    free(scene->window_cell_reveals);
    scene->window_cell_reveals = NULL;
    scene->window_reveal_triangles = 0;
    scene->window_facade_total = 0;
    free(scene->window_cells);
    free(scene->window_cell_ready);
    free(scene->window_cell_start);
    free(scene->window_cell_facades);
    scene->window_cells = NULL;
    scene->window_cell_ready = NULL;
    scene->window_cell_start = scene->window_cell_facades = NULL;
    scene->window_map = NULL;
    scene->window_quads = 0;
    scene->window_cell_total = 0;
    if (scene->facade_data.id != 0)
        UnloadTexture(scene->facade_data);
    scene->facade_data = (Texture2D) { 0 };
    unload_mesh(&scene->crane);
    if (scene->water_atlas.id != 0)
        UnloadTexture(scene->water_atlas);
    scene->water_atlas = (Texture2D) { 0 };
    scene->geometry = (WaterfrontGpuGeometry) { 0 };
    boat_scenery_return(scene->borrowed);
    boat_generated_return(scene->generation);
    scene->borrowed = NULL;
    scene->generation = 0;
    scene->map = NULL;
    scene->river = false;
    scene->cafe_lift = 0;
}

bool waterfront_gpu_scene_bind(WaterfrontGpuScene *scene, const WaterfrontScenery *scenery)
{
    unbind_map(scene);
    if (!scenery->ready)
        return false;
    if (!scenery->map)
        return true;
    if (!boat_generated_borrow(scenery->generation))
        return false;
    scene->generation = scenery->generation;
    scene->borrowed = scenery->full;
    boat_scenery_borrow(scene->borrowed);
    binding_scene = scene;
    bool built = build_city(scenery, &scene->city, &scene->facades, &scene->roofs, &scene->quay,
                     scene, &scene->corner, &scene->corner_far, &scene->corner_emissive)
        && build_windows(scenery, &scene->windows, &scene->windows_far)
        && build_window_data(scenery, scene)
        && (!scenery->river || build_crane(&scene->crane, scenery));
    binding_scene = NULL;
    if (!built) {
        unbind_map(scene);
        return false;
    }
    for (int view = 0; view < 2; ++view) {
        scene->detail_far[view] = calloc(detail_cell_count(scenery), 1);
        if (!scene->detail_far[view]) {
            unbind_map(scene);
            return false;
        }
    }
    int factor = detail_factor(scenery);
    scene->detail_origin = boat_vec2_to_rl(scenery->tiles.origin);
    scene->detail_cell = scenery->tiles.tile_size / (float)factor;
    scene->detail_columns = scenery->tiles.columns * factor;
    scene->detail_rows = scenery->tiles.rows * factor;
    scene->map = scenery->map;
    scene->river = scenery->river;
    // The atlas is optional; without one the water keeps its hand-written exposure.
    const BoatWaterAtlas *atlas = boat_water_atlas_of(scenery->map);
    if (atlas) {
        Image image = { (void *)atlas->texels, atlas->width, atlas->height, 1,
            PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        scene->water_atlas = LoadTextureFromImage(image);
        SetTextureFilter(scene->water_atlas, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(scene->water_atlas, TEXTURE_WRAP_CLAMP);
        float extent_x = atlas->width * atlas->spacing, extent_z = atlas->height * atlas->spacing;
        scene->water_atlas_rect[0] = atlas->origin_x;
        scene->water_atlas_rect[1] = atlas->origin_z;
        scene->water_atlas_rect[2] = 1 / extent_x;
        scene->water_atlas_rect[3] = 1 / extent_z;
        // One strength for every map with an atlas for now; set a map's to 0 to hide its line.
        scene->shore_foam[0] = 1;
        scene->shore_foam[1] = 0.25f * atlas->spacing;
    }
    BoatVec3 cafe = waterfront_corner_position(-2.8f, 0, -6);
    scene->cafe_lift = waterfront_scenery_ground(scenery, cafe.x, cafe.z) - 3.5f;
    return true;
}

static bool init_wake_stamp(
    WaterfrontGpuScene *scene, const char *fragment_shader_path, int size, float spacing)
{
    const char *slash = strrchr(fragment_shader_path, '/');
    char directory[1024];
    if (slash == NULL || (size_t)(slash - fragment_shader_path) >= sizeof(directory))
        return false;
    snprintf(directory, sizeof(directory), "%.*s", (int)(slash - fragment_shader_path),
        fragment_shader_path);
    return waterfront_wake_stamp_init(&scene->wake_stamp, directory, size, spacing)
        && waterfront_water_history_init(
            &scene->water_history, directory, scene->wake_stamp.blending);
}

bool waterfront_gpu_scene_init(WaterfrontGpuScene *scene, const char *fragment_shader_path)
{
    *scene = (WaterfrontGpuScene) { 0 };
    scene->shader = load_city_shader(fragment_shader_path);
    scene->shadow_shader = load_shadow_shader(fragment_shader_path);
    scene->water_shader = load_water_shader(fragment_shader_path);
    scene->sky_shader = load_sky_shader(fragment_shader_path);
    if (!IsShaderValid(scene->shader) || scene->shader.id == rlGetShaderIdDefault()
        || !IsShaderValid(scene->shadow_shader) || scene->shadow_shader.id == rlGetShaderIdDefault()
        || !IsShaderValid(scene->water_shader) || scene->water_shader.id == rlGetShaderIdDefault()
        || !IsShaderValid(scene->sky_shader) || scene->sky_shader.id == rlGetShaderIdDefault())
        goto failed;
    float unit_gain = 1;
    SetShaderValue(scene->shader, cached_location(scene->shader, "emissiveGain"), &unit_gain,
        SHADER_UNIFORM_FLOAT);
    scene->sky_mask = LoadTextureFromImage(boat_image_to_rl(waterfront_sky_cloud_mask()));
    if (!IsTextureValid(scene->sky_mask))
        goto failed;
    SetTextureFilter(scene->sky_mask, TEXTURE_FILTER_POINT);
    int sky_texture_unit = 0;
    SetShaderValue(scene->sky_shader, cached_location(scene->sky_shader, "skyMask"),
        &sky_texture_unit, SHADER_UNIFORM_INT);
    scene->city_material = LoadMaterialDefault();
    scene->life_material = LoadMaterialDefault();
    scene->shadow_material = LoadMaterialDefault();
    scene->water_material = LoadMaterialDefault();
    if (scene->city_material.maps == NULL || scene->life_material.maps == NULL
        || scene->shadow_material.maps == NULL || scene->water_material.maps == NULL)
        goto failed;
    scene->city_material.shader = scene->shader;
    scene->life_material.shader = scene->shader;
    scene->shadow_material.shader = scene->shadow_shader;
    scene->water_material.shader = scene->water_shader;
    if (!load_detail_texture(&scene->roof_texture, fragment_shader_path, "roof.png")
        || !init_detail_material(&scene->roof_material, scene->shader, scene->roof_texture))
        goto failed;
    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part)
        if (!build_source_mesh(&scene->gull[part], waterfront_gull_mesh(part)))
            goto failed;
    for (unsigned int skin = 0; skin < BOAT_SKIN_COUNT; ++skin)
        if (!build_source_mesh(&scene->player_hull[skin], boat_skin_mesh(skin, BOAT_SKIN_HULL))
            || !build_source_mesh(
                &scene->player_cabin[skin], boat_skin_mesh(skin, BOAT_SKIN_COCKPIT))
            || !build_source_mesh(
                &scene->player_engine[skin], boat_skin_mesh(skin, BOAT_SKIN_ENGINE)))
            goto failed;
    for (int i = 0; i < WATERFRONT_TRAFFIC_MESH_SLOTS; ++i)
        if (!build_source_mesh(&scene->traffic_boats[i], waterfront_traffic_mesh_slot(i)))
            goto failed;
    if (!build_source_mesh(&scene->lift_span, waterfront_upstream_span_mesh()))
        goto failed;
    for (int i = 0; i < BOAT_SCENE_BERTH_RECIPES; ++i)
        if (!build_source_mesh(&scene->harbor_boats[i], waterfront_harbor_recipe_mesh(i)))
            goto failed;
    if (!build_source_mesh(&scene->harbor_pontoon, waterfront_harbor_pontoon_mesh())
        || !build_source_mesh(&scene->harbor_quay, waterfront_harbor_quay_mesh())
        || !build_source_mesh(&scene->harbor_ferry, waterfront_harbor_ferry_mesh()))
        goto failed;
    if (!build_unit_cube(&scene->bridge) || !build_unit_cube(&scene->cube)
        || !build_unit_plane(&scene->plane))
        goto failed;
    (void)object_batch_create(scene); // Scalar drawing remains valid if this fails.
    scene->shadow_map_size = WATERFRONT_GPU_SHADOW_MAP_SIZE;
    if (!create_shadow_map(&scene->shadow_map, scene->shadow_map_size)
        || !create_shadow_map(&scene->far_shadow_map, WATERFRONT_GPU_FAR_SHADOW_MAP_SIZE))
        goto failed;
    scene->reflection
        = LoadRenderTexture(WATERFRONT_GPU_REFLECTION_WIDTH, WATERFRONT_GPU_REFLECTION_HEIGHT);
    if (!IsRenderTextureValid(scene->reflection))
        goto failed;
    SetTextureFilter(scene->reflection.texture, TEXTURE_FILTER_POINT);
    scene->object_records = MemAlloc(sizeof(float) * 4 * 3 * 2 * BOAT_OBJECT_CAPACITY);
    if (!scene->object_records
        || !init_wake_stamp(
            scene, fragment_shader_path, WATERFRONT_WAKE_STAMP_SIZE, WATERFRONT_WAKE_STAMP_SPACING))
        goto failed;
    scene->lighting_enabled = true;
    scene->shadows_enabled = true;
    scene->atmosphere_enabled = true;
    scene->reflections_enabled = true;
    prewarm_locations(scene->shader);
    prewarm_locations(scene->shadow_shader);
    prewarm_locations(scene->water_shader);
    prewarm_locations(scene->sky_shader);
    scene->ready = true;
    return true;
failed:
    waterfront_gpu_scene_destroy(scene);
    return false;
}

static Matrix transform_matrix(Transform3D transform)
{
    // MatrixMultiply(A, B) composes B before A in raymath. This matches the CPU renderer's
    // explicit order: scale a mesh vertex, rotate it, then add its world position.
    return MatrixMultiply(
        MatrixMultiply(MatrixScale(transform.scale.x, transform.scale.y, transform.scale.z),
            MatrixRotateXYZ(boat_vec3_to_rl(transform.rotation))),
        MatrixTranslate(transform.position.x, transform.position.y, transform.position.z));
}

static void set_object_color(Shader shader, Color color)
{
    float values[] = {
        (float)color.r / 255.0f,
        (float)color.g / 255.0f,
        (float)color.b / 255.0f,
        (float)color.a / 255.0f,
    };
    int location = cached_location(shader, "objectColor");
    if (location >= 0)
        SetShaderValue(shader, location, values, SHADER_UNIFORM_VEC4);
}

static void set_emissive(Shader shader, bool emissive)
{
    int location = cached_location(shader, "emissive");
    if (location >= 0) {
        int value = emissive ? 1 : 0;
        SetShaderValue(shader, location, &value, SHADER_UNIFORM_INT);
    }
}

// Local bounds of transformed object meshes, computed once per VAO. Culling uses each pass's own
// view volume; the scalar draw order is unchanged for everything that remains visible.
typedef struct {
    unsigned int vao;
    BoundingBox local;
} ObjectBounds;

typedef struct {
    ObjectBounds *items;
    int count, capacity;
} ObjectBoundsCache;

static bool object_is_culled(WaterfrontGpuScene *scene, const Mesh *mesh, Transform3D transform)
{
    if (scene->culling_disabled || !mesh->vertices || mesh->vertexCount <= 0)
        return false;
    // Cloth vertices change every frame; their first-frame bounds are not valid.
    if (mesh->vaoId == scene->player_flag.vaoId || mesh->vaoId == scene->ghost_flag.vaoId)
        return false;
    for (int i = 0; i < WATERFRONT_RIVALS; ++i)
        if (mesh->vaoId == scene->rival_flags[i].vaoId)
            return false;
    ObjectBoundsCache *cache = scene->bounds_cache;
    if (!cache) {
        cache = calloc(1, sizeof(*cache));
        if (!cache)
            return false;
        scene->bounds_cache = cache;
    }
    ObjectBounds *bounds = NULL;
    for (int i = 0; i < cache->count; ++i)
        if (cache->items[i].vao == mesh->vaoId) {
            bounds = &cache->items[i];
            break;
        }
    if (!bounds) {
        if (cache->count == cache->capacity) {
            int capacity = cache->capacity ? cache->capacity * 2 : 32;
            ObjectBounds *items = realloc(cache->items, (size_t)capacity * sizeof(*items));
            if (!items)
                return false;
            cache->items = items;
            cache->capacity = capacity;
        }
        bounds = &cache->items[cache->count++];
        bounds->vao = mesh->vaoId;
        Vector3 low = { INFINITY, INFINITY, INFINITY }, high = { -INFINITY, -INFINITY, -INFINITY };
        for (int i = 0; i < mesh->vertexCount; ++i) {
            Vector3 point
                = { mesh->vertices[i * 3], mesh->vertices[i * 3 + 1], mesh->vertices[i * 3 + 2] };
            low = Vector3Min(low, point);
            high = Vector3Max(high, point);
        }
        const Vector3 grow = { .05f, .05f, .05f };
        bounds->local = (BoundingBox) { Vector3Subtract(low, grow), Vector3Add(high, grow) };
    }
    Matrix model = transform_matrix(transform);
    Vector3 low = { INFINITY, INFINITY, INFINITY }, high = { -INFINITY, -INFINITY, -INFINITY };
    for (int i = 0; i < 8; ++i) {
        Vector3 point = { i & 1 ? bounds->local.max.x : bounds->local.min.x,
            i & 2 ? bounds->local.max.y : bounds->local.min.y,
            i & 4 ? bounds->local.max.z : bounds->local.min.z };
        point = Vector3Transform(point, model);
        low = Vector3Min(low, point);
        high = Vector3Max(high, point);
    }
    Matrix view_projection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    return !box_in_view(view_projection, (BoundingBox) { low, high });
}

// Per-instance attributes, laid out for the fixed locations in waterfront_city.vs and
// waterfront_shadow.vs. Values are the exact floats the scalar path computes for its uniforms.
typedef struct {
    float mvp[16];
    float model_rows[12];
    float normal[9];
    float color[4];
    float emissive;
} ObjectInstance;

enum {
    OBJECT_INSTANCE_CAPACITY = 8192,
    OBJECT_RUN_CAPACITY = 1024,
    INSTANCE_LOCATION_MVP = 4,
    INSTANCE_LOCATION_MODEL = 8,
    INSTANCE_LOCATION_NORMAL = 11,
    INSTANCE_LOCATION_COLOR = 14,
    INSTANCE_LOCATION_EMISSIVE = 15,
    INSTANCE_LOCATION_END = 16,
};

// One run draws contiguous submissions of one mesh, so the scalar draw order is unchanged.
typedef struct {
    unsigned int vao;
    int vertex_count, triangle_count;
    bool indexed;
    int first, count;
} ObjectRun;

// Objects recorded between object_batch_begin and object_batch_end. A batch uses one material and
// spans no other state change. Storage is fixed, and a full batch replays and continues in order.
typedef struct {
    ObjectInstance *instances;
    ObjectRun *runs;
    unsigned int *prepared_vaos;
    int instance_count, run_count, prepared_count, prepared_capacity;
    unsigned int buffer;
    int buffer_cursor;
    bool recording;
    Material material;
    Matrix view, projection;
} ObjectBatch;

static bool object_batch_create(WaterfrontGpuScene *scene)
{
    // Instanced programs must resolve to the shared VAO layout; otherwise stay scalar.
    if (rlGetLocationAttrib(scene->shader.id, "instanceMvp") != INSTANCE_LOCATION_MVP
        || rlGetLocationAttrib(scene->shadow_shader.id, "instanceMvp") != INSTANCE_LOCATION_MVP)
        return false;
    ObjectBatch *batch = calloc(1, sizeof(*batch));
    if (!batch)
        return false;
    batch->instances = malloc(OBJECT_INSTANCE_CAPACITY * sizeof(*batch->instances));
    batch->runs = malloc(OBJECT_RUN_CAPACITY * sizeof(*batch->runs));
    batch->buffer = batch->instances && batch->runs
        ? rlLoadVertexBuffer(NULL, OBJECT_INSTANCE_CAPACITY * sizeof(ObjectInstance), true)
        : 0;
    if (!batch->buffer) {
        free(batch->instances);
        free(batch->runs);
        free(batch);
        return false;
    }
    scene->object_batch = batch;
    return true;
}

static void object_batch_destroy(WaterfrontGpuScene *scene)
{
    ObjectBatch *batch = scene->object_batch;
    if (!batch)
        return;
    rlUnloadVertexBuffer(batch->buffer);
    free(batch->instances);
    free(batch->runs);
    free(batch->prepared_vaos);
    free(batch);
    scene->object_batch = NULL;
}

// Points VAO's instance attributes at FIRST in the shared buffer. The VAO keeps the layout, and
// scalar draws ignore those attributes while `instanced` is zero.
static void bind_run_attributes(ObjectBatch *batch, unsigned int vao, int first)
{
    const int stride = (int)sizeof(ObjectInstance);
    const int base = first * stride;
    for (int i = 0; i < 4; ++i)
        rlSetVertexAttribute(INSTANCE_LOCATION_MVP + i, 4, RL_FLOAT, false, stride,
            base + (int)offsetof(ObjectInstance, mvp) + i * 4 * (int)sizeof(float));
    for (int i = 0; i < 3; ++i) {
        rlSetVertexAttribute(INSTANCE_LOCATION_MODEL + i, 4, RL_FLOAT, false, stride,
            base + (int)offsetof(ObjectInstance, model_rows) + i * 4 * (int)sizeof(float));
        rlSetVertexAttribute(INSTANCE_LOCATION_NORMAL + i, 3, RL_FLOAT, false, stride,
            base + (int)offsetof(ObjectInstance, normal) + i * 3 * (int)sizeof(float));
    }
    rlSetVertexAttribute(INSTANCE_LOCATION_COLOR, 4, RL_FLOAT, false, stride,
        base + (int)offsetof(ObjectInstance, color));
    rlSetVertexAttribute(INSTANCE_LOCATION_EMISSIVE, 1, RL_FLOAT, false, stride,
        base + (int)offsetof(ObjectInstance, emissive));
    for (int i = 0; i < batch->prepared_count; ++i)
        if (batch->prepared_vaos[i] == vao)
            return;
    for (int location = INSTANCE_LOCATION_MVP; location < INSTANCE_LOCATION_END; ++location) {
        rlEnableVertexAttribute(location);
        rlSetVertexAttributeDivisor(location, 1);
    }
    if (batch->prepared_count == batch->prepared_capacity) {
        int capacity = batch->prepared_capacity ? batch->prepared_capacity * 2 : 32;
        unsigned int *vaos = realloc(batch->prepared_vaos, (size_t)capacity * sizeof(*vaos));
        if (!vaos)
            return; // Prepared again next time; the VAO state above is already valid.
        batch->prepared_vaos = vaos;
        batch->prepared_capacity = capacity;
    }
    batch->prepared_vaos[batch->prepared_count++] = vao;
}

static void object_batch_replay(ObjectBatch *batch)
{
    if (batch->instance_count == 0)
        return;
    int bytes = batch->instance_count * (int)sizeof(ObjectInstance);
    if (batch->buffer_cursor + batch->instance_count > OBJECT_INSTANCE_CAPACITY)
        batch->buffer_cursor = 0;
    rlUpdateVertexBuffer(
        batch->buffer, batch->instances, bytes, batch->buffer_cursor * (int)sizeof(ObjectInstance));
    Shader shader = batch->material.shader;
    int instanced = cached_location(shader, "instanced");
    const int enabled = 1, disabled = 0, slot = 0;
    rlEnableShader(shader.id);
    rlSetUniform(instanced, &enabled, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
    rlEnableTexture(batch->material.maps[MATERIAL_MAP_DIFFUSE].texture.id);
    rlSetUniform(shader.locs[SHADER_LOC_MAP_DIFFUSE], &slot, SHADER_UNIFORM_INT, 1);
    for (int i = 0; i < batch->run_count; ++i) {
        const ObjectRun *run = &batch->runs[i];
        rlEnableVertexArray(run->vao);
        rlEnableVertexBuffer(batch->buffer);
        bind_run_attributes(batch, run->vao, batch->buffer_cursor + run->first);
        if (run->indexed)
            rlDrawVertexArrayElementsInstanced(0, run->triangle_count * 3, 0, run->count);
        else
            rlDrawVertexArrayInstanced(0, run->vertex_count, run->count);
        if (counting) {
            WaterfrontGpuCount *count
                = &counting->mesh[counting_pass][WATERFRONT_GPU_GROUP_OBJECTS];
            ++count->submissions;
            count->instances += (unsigned int)run->count;
            count->triangles += (size_t)run->triangle_count * (size_t)run->count;
        }
    }
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    rlDisableTexture();
    // Later draws see the uniforms the scalar path would have left behind.
    const ObjectInstance *last = &batch->instances[batch->instance_count - 1];
    int emissive = cached_location(shader, "emissive");
    int color = cached_location(shader, "objectColor");
    int emissive_value = (int)last->emissive;
    if (emissive >= 0)
        rlSetUniform(emissive, &emissive_value, SHADER_UNIFORM_INT, 1);
    if (color >= 0)
        rlSetUniform(color, last->color, SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(instanced, &disabled, SHADER_UNIFORM_INT, 1);
    rlDisableShader();
    batch->buffer_cursor += batch->instance_count;
    batch->instance_count = 0;
    batch->run_count = 0;
}

static void object_batch_begin(const WaterfrontGpuScene *scene, Material material)
{
    ObjectBatch *batch = scene->object_batch;
    if (!batch || scene->instancing_disabled)
        return;
    batch->recording = true;
    batch->material = material;
    batch->view = rlGetMatrixModelview();
    batch->projection = rlGetMatrixProjection();
}

static void object_batch_end(const WaterfrontGpuScene *scene)
{
    ObjectBatch *batch = scene->object_batch;
    if (!batch || !batch->recording)
        return;
    object_batch_replay(batch);
    batch->recording = false;
}

static void object_batch_add(ObjectBatch *batch, int instance_limit, Mesh mesh,
    Transform3D transform, Color color, bool emissive, bool shaded)
{
    if (batch->instance_count == (instance_limit ? instance_limit : OBJECT_INSTANCE_CAPACITY)
        || (batch->run_count == OBJECT_RUN_CAPACITY
            && batch->runs[batch->run_count - 1].vao != mesh.vaoId))
        object_batch_replay(batch);
    ObjectRun *run = batch->run_count ? &batch->runs[batch->run_count - 1] : NULL;
    if (!run || run->vao != mesh.vaoId) {
        run = &batch->runs[batch->run_count++];
        *run = (ObjectRun) { .vao = mesh.vaoId,
            .vertex_count = mesh.vertexCount,
            .triangle_count = mesh.triangleCount,
            .indexed = mesh.indices != NULL,
            .first = batch->instance_count };
    }
    ++run->count;
    ObjectInstance *instance = &batch->instances[batch->instance_count++];
    // The same matrix products, in the same order, as DrawMesh computes for its uniforms.
    Matrix model = MatrixMultiply(transform_matrix(transform), rlGetMatrixTransform());
    Matrix mvp = MatrixMultiply(MatrixMultiply(model, batch->view), batch->projection);
    memcpy(instance->mvp, MatrixToFloatV(mvp).v, sizeof(instance->mvp));
    instance->color[0] = (float)color.r / 255.0f;
    instance->color[1] = (float)color.g / 255.0f;
    instance->color[2] = (float)color.b / 255.0f;
    instance->color[3] = (float)color.a / 255.0f;
    instance->emissive = emissive ? 1.0f : 0.0f;
    if (!shaded)
        return; // The shadow program reads only the MVP; the skipped fields are never used.
    const float rows[12] = { model.m0, model.m4, model.m8, model.m12, model.m1, model.m5, model.m9,
        model.m13, model.m2, model.m6, model.m10, model.m14 };
    memcpy(instance->model_rows, rows, sizeof(rows));
    Matrix normal = MatrixTranspose(MatrixInvert(model));
    const float columns[9] = { normal.m0, normal.m1, normal.m2, normal.m4, normal.m5, normal.m6,
        normal.m8, normal.m9, normal.m10 };
    memcpy(instance->normal, columns, sizeof(columns));
}

static void draw_colored_mesh(
    Mesh mesh, Material material, Transform3D transform, Color color, bool emissive)
{
    if (drawing_scene && object_is_culled(drawing_scene, &mesh, transform))
        return;
    ObjectBatch *batch = drawing_scene ? drawing_scene->object_batch : NULL;
    if (batch && batch->recording) {
        object_batch_add(batch, drawing_scene->instance_limit, mesh, transform, color, emissive,
            material.shader.id != drawing_scene->shadow_shader.id);
        return;
    }
    set_object_color(material.shader, color);
    set_emissive(material.shader, emissive);
    material.maps[MATERIAL_MAP_DIFFUSE].color = color;
    submit(mesh, material, transform_matrix(transform), WATERFRONT_GPU_GROUP_OBJECTS);
}

typedef enum {
    LIGHT_CRANE,
    LIGHT_SHOP,
    LIGHT_LAMP,
    LIGHT_HEADLIGHT,
} LightKind;

typedef struct {
    int id;
    WaterfrontGpuLight light;
    float score;
    LightKind kind;
} LightCandidate;

enum {
    QUAY_LIGHT_ID = 2000, // Dusk fixtures: 2000 + fixture index.
    STRESS_LIGHT_ID = 10000, // Review stress lights: 10000 + index.
    LIGHT_CANDIDATES = WATERFRONT_LIGHTS_MAX + 128,
};

static const Color QUAY_LIGHT_COLOR = { 255, 206, 128, 255 };

// The fixtures the dusk light adds: deck lights along both sides of the docked ferry and lamps
// on the dock, placed on the evaluated harbour poses so they ride the water with them. Their
// lenses and light scale with the window light, so daytime has none.
static int dusk_fixtures(const WaterfrontSceneFrame *frame, Vector3 *lenses, int capacity)
{
    if (frame->boating_basin || frame->map_only || frame->lighting.window_light <= 0)
        return 0;
    const WaterfrontHarborFrame *harbor = &frame->harbor;
    const WaterfrontFerry *ferry = waterfront_harbor_ferry();
    int count = 0;
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 5 && count < capacity; ++i)
            lenses[count++] = boat_vec3_to_rl(waterfront_harbor_attachment(harbor->ferry,
                (BoatVec3) { side * (ferry->beam * .5f - .6f), 12, -56 + i * 28.0f }));
    if (!harbor->modules_authored) {
        for (int i = 0; i < 3 && count < capacity; ++i)
            lenses[count++] = boat_vec3_to_rl(waterfront_harbor_attachment(
                harbor->pontoon, (BoatVec3) { .6f, 3.4f, -15 + i * 15.0f }));
    } else {
        for (int i = 0; i < harbor->module_count && count < capacity; ++i) {
            const WaterfrontModuleFrame *m = &harbor->modules[i];
            if (m->kind == BOAT_SCENE_MODULE_GANGWAY)
                continue;
            lenses[count++]
                = boat_vec3_to_rl(waterfront_harbor_attachment(m->pose, (BoatVec3) { 0, 2.6f, 0 }));
        }
    }
    return count;
}

static void add_light_candidate(
    LightCandidate *candidates, int *count, int id, WaterfrontGpuLight light, LightKind kind)
{
    if (*count >= LIGHT_CANDIDATES)
        return;
    candidates[*count] = (LightCandidate) { .id = id, .light = light, .kind = kind };
    ++*count;
}

// Every local light the frame offers, with its stable ID.
static int gather_lights(
    const WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, LightCandidate *candidates)
{
    int candidate_count = 0;
    // The cafe and crane fixtures are authored for the river crop.
    if (scene->river) {
        add_light_candidate(candidates, &candidate_count, 40,
            (WaterfrontGpuLight) {
                .position = boat_vec3_to_rl(waterfront_corner_position(-2.8f, 3.1f + scene->cafe_lift, -6)),
                .direction = { 0, -1, 0 },
                .color = { 255, 197, 119, 255 },
                .radius = 12,
                .intensity = 1.5f,
                .inner_cone_cos = -1,
                .outer_cone_cos = -1 },
            LIGHT_SHOP);
        add_light_candidate(candidates, &candidate_count, 10,
            (WaterfrontGpuLight) { .position = crane_point(-42, 75, -5),
                .direction = Vector3Normalize(crane_point(.2f, -1, .3f)),
                .color = { 255, 92, 48, 255 },
                .radius = 34,
                .intensity = 1.45f,
                .inner_cone_cos = .78f,
                .outer_cone_cos = .48f },
            LIGHT_CRANE);
        add_light_candidate(candidates, &candidate_count, 11,
            (WaterfrontGpuLight) { .position = crane_point(5, 75, -5),
                .direction = Vector3Normalize(crane_point(0, -1, .15f)),
                .color = { 106, 135, 255, 255 },
                .radius = 26,
                .intensity = 1.35f,
                .inner_cone_cos = .82f,
                .outer_cone_cos = .55f },
            LIGHT_CRANE);
        add_light_candidate(candidates, &candidate_count, 12,
            (WaterfrontGpuLight) { .position = crane_point(40, 75, -5),
                .direction = Vector3Normalize(crane_point(-.2f, -1, .3f)),
                .color = { 255, 78, 40, 255 },
                .radius = 31,
                .intensity = 1.3f,
                .inner_cone_cos = .78f,
                .outer_cone_cos = .48f },
            LIGHT_CRANE);
    }
    for (int street_index = 0; street_index < 2; ++street_index) {
        for (int i = 0; i < frame->lamp_count; ++i) {
            const WaterfrontLampState *lamp = &frame->lamps[i];
            if (lamp->street != street_index)
                continue;
            add_light_candidate(candidates, &candidate_count, lamp->id,
                (WaterfrontGpuLight) { .position = boat_vec3_to_rl(lamp->lens),
                    .direction = { 0, -1, 0 },
                    .color = { 255, 202, 116, 255 },
                    .radius = 18,
                    .intensity = 1.0f,
                    .inner_cone_cos = -1,
                    .outer_cone_cos = -1 },
                LIGHT_LAMP);
        }
        for (int car = 0; !frame->player_active && car < WATERFRONT_CAR_COUNT; ++car) {
            const WaterfrontCarState *state = &frame->cars[car];
            if (state->street != street_index)
                continue;
            for (int side = 0; side < 2; ++side) {
                add_light_candidate(candidates, &candidate_count, state->id + side,
                    (WaterfrontGpuLight) { .position = boat_vec3_to_rl(state->lenses[1][side]),
                        .direction = boat_vec3_to_rl(state->headlight_direction),
                        .color = { 255, 233, 174, 255 },
                        .radius = 18,
                        .intensity = 1.25f,
                        .inner_cone_cos = .90f,
                        .outer_cone_cos = .72f },
                    LIGHT_HEADLIGHT);
            }
        }
    }
    Vector3 lenses[32];
    int fixtures = dusk_fixtures(frame, lenses, 32);
    for (int i = 0; i < fixtures; ++i)
        add_light_candidate(candidates, &candidate_count, QUAY_LIGHT_ID + i,
            (WaterfrontGpuLight) { .position = lenses[i],
                .direction = { 0, -1, 0 },
                .color = QUAY_LIGHT_COLOR,
                .radius = 16,
                .intensity = 1.2f * frame->lighting.window_light,
                .inner_cone_cos = -1,
                .outer_cone_cos = -1 },
            LIGHT_LAMP);
    // Review stress: a square lattice of coloured lamps just above the water, snapped to 64 m
    // around the shot so a fixed pose keeps them still. Lamps over land shade it.
    if (scene->stress_lights > 0) {
        int side = (int)ceilf(sqrtf((float)scene->stress_lights));
        float spacing = 12; // With radii up to 12 m, no slot exceeds its capacity.
        Vector3 focus = frame->player_active ? boat_vec3_to_rl(frame->player.hull.position)
                                             : boat_vec3_to_rl(frame->camera.target);
        float x0 = 64 * floorf(focus.x / 64) - spacing * (side - 1) * .5f;
        float z0 = 64 * floorf(focus.z / 64) - spacing * (side - 1) * .5f;
        static const Color hues[] = { { 255, 196, 112, 255 }, { 120, 170, 255, 255 },
            { 255, 120, 90, 255 }, { 150, 255, 160, 255 } };
        for (int i = 0; i < scene->stress_lights; ++i)
            add_light_candidate(candidates, &candidate_count, STRESS_LIGHT_ID + i,
                (WaterfrontGpuLight) {
                    .position = { x0 + spacing * (i % side), 2.5f, z0 + spacing * (i / side) },
                    .direction = { 0, -1, 0 },
                    .color = hues[i % 4],
                    .radius = 8 + (float)(i % 5),
                    .intensity = 1,
                    .inner_cone_cos = -1,
                    .outer_cone_cos = -1 },
                LIGHT_LAMP);
    }
    return candidate_count;
}

static bool light_was_selected(const WaterfrontGpuScene *scene, int id)
{
    for (int i = 0; i < scene->local_light_count; ++i) {
        if (scene->local_light_ids[i] == id)
            return true;
    }
    return false;
}

static int select_light_class(const WaterfrontGpuScene *scene, const LightCandidate *candidates,
    int candidate_count, const WaterfrontSceneFrame *frame, LightKind kind,
    LightCandidate *selected, int capacity)
{
    Vector3 camera_position = boat_vec3_to_rl(frame->camera.position);
    Vector3 camera_target = boat_vec3_to_rl(frame->camera.target);
    Vector3 view_direction = Vector3Normalize(Vector3Subtract(camera_target, camera_position));
    int selected_count = 0;
    for (int candidate = 0; candidate < candidate_count; ++candidate) {
        LightCandidate current = candidates[candidate];
        if (current.kind != kind)
            continue;
        Vector3 from_camera = Vector3Subtract(current.light.position, camera_position);
        float view_depth = Vector3DotProduct(from_camera, view_direction);
        if (view_depth < -current.light.radius)
            continue;
        // The target is the authored shot focus, unlike the eye position which may sit far away
        // or above the street. It keeps the selected lights relevant to the visible composition.
        current.score = Vector3DistanceSqr(current.light.position, camera_target);
        if (light_was_selected(scene, current.id))
            current.score *= .35f;
        int slot = selected_count;
        while (slot > 0 && current.score < selected[slot - 1].score) {
            if (slot < capacity)
                selected[slot] = selected[slot - 1];
            --slot;
        }
        if (slot < capacity) {
            selected[slot] = current;
            if (selected_count < capacity)
                ++selected_count;
        }
    }
    return selected_count;
}

// The capped fallback: the closest lights to the shot by class within the uniform list. It
// reserves the cafe light, three crane lights and nearby moving headlights.
static void select_fallback_lights(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame,
    const LightCandidate *candidates, int candidate_count)
{
    LightCandidate selected[WATERFRONT_GPU_MAX_LOCAL_LIGHTS];
    int selected_count
        = select_light_class(scene, candidates, candidate_count, frame, LIGHT_CRANE, selected, 3);
    selected_count += select_light_class(
        scene, candidates, candidate_count, frame, LIGHT_SHOP, &selected[selected_count], 1);
    selected_count += select_light_class(scene, candidates, candidate_count, frame, LIGHT_LAMP,
        &selected[selected_count], WATERFRONT_GPU_MAX_LOCAL_LIGHTS - selected_count - 3);
    selected_count += select_light_class(scene, candidates, candidate_count, frame, LIGHT_HEADLIGHT,
        &selected[selected_count], WATERFRONT_GPU_MAX_LOCAL_LIGHTS - selected_count);
    scene->local_light_count = selected_count;
    for (int i = 0; i < selected_count; ++i) {
        scene->local_light_ids[i] = selected[i].id;
        scene->local_lights[i] = selected[i].light;
    }
    scene->fallback_dropped = candidate_count - selected_count;
}

// Allocates the cluster storage and texture on first use; any failure keeps the fallback.
static bool light_clusters_ready(WaterfrontGpuScene *scene)
{
    if (scene->light_texture.id)
        return true;
    if (!scene->light_clusters)
        scene->light_clusters = calloc(1, sizeof(*scene->light_clusters));
    if (!scene->light_texels)
        scene->light_texels = calloc((size_t)WATERFRONT_LIGHT_TEXELS * 4, sizeof(float));
    if (!scene->light_clusters || !scene->light_texels)
        return false;
    Image image = { scene->light_texels, WATERFRONT_LIGHT_TEXTURE_WIDTH,
        WATERFRONT_LIGHT_TEXTURE_HEIGHT, 1, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32 };
    scene->light_texture = LoadTextureFromImage(image);
    if (!IsTextureValid(scene->light_texture)) {
        scene->light_texture = (Texture2D) { 0 };
        return false;
    }
    SetTextureFilter(scene->light_texture, TEXTURE_FILTER_POINT);
    return true;
}

// Every frame's lights go to the clusters, which the city, its reflection and the water all read.
// Without them, the capped uniform list.
static void prepare_lights(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame)
{
    static LightCandidate candidates[LIGHT_CANDIDATES]; // Drawing is single-threaded.
    int candidate_count
        = frame->boating_basin || frame->map_only ? 0 : gather_lights(scene, frame, candidates);
    scene->light_clusters_active = false;
    scene->light_stats = (WaterfrontLightStats) { 0 };
    scene->light_rows = 0;
    scene->fallback_dropped = 0;
    if (scene->light_clusters_disabled || !light_clusters_ready(scene)) {
        select_fallback_lights(scene, frame, candidates, candidate_count);
        scene->light_stats.submitted = candidate_count;
        return;
    }
    WaterfrontLightClusters *clusters = scene->light_clusters;
    waterfront_lights_begin(clusters);
    for (int i = 0; i < candidate_count; ++i) {
        const WaterfrontGpuLight *l = &candidates[i].light;
        waterfront_lights_add(clusters,
            (WaterfrontLight) { .id = candidates[i].id,
                .position = boat_vec3_from_rl(l->position),
                .direction = boat_vec3_from_rl(l->direction),
                .color = boat_color_from_rl(l->color),
                .radius = l->radius,
                .intensity = l->intensity,
                .inner_cone_cos = l->inner_cone_cos,
                .outer_cone_cos = l->outer_cone_cos });
    }
    waterfront_lights_build(clusters);
    scene->light_stats = clusters->stats;
    scene->light_rows = waterfront_lights_pack(clusters, scene->light_texels);
    rlUpdateTexture(scene->light_texture.id, 0, 0, WATERFRONT_LIGHT_TEXTURE_WIDTH,
        scene->light_rows, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, scene->light_texels);
    scene->light_clusters_active = true;
    scene->local_light_count = 0;
}

// Unit 5 is free in both the city and water materials.
static void set_light_cluster_uniforms(const WaterfrontGpuScene *scene, Shader shader)
{
    int mode = !scene->lighting_enabled ? 0
        : !scene->light_clusters_active ? 0
        : scene->light_reference        ? 2
                                        : 1;
    SetShaderValue(shader, cached_location(shader, "lightClusterMode"), &mode, SHADER_UNIFORM_INT);
    int slot = 5;
    rlEnableShader(shader.id);
    rlActiveTextureSlot(slot);
    rlEnableTexture(scene->light_texture.id ? scene->light_texture.id : rlGetTextureIdDefault());
    rlSetUniform(cached_location(shader, "lightClusters"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
    if (mode == 0)
        return;
    int count = scene->light_clusters->light_count;
    SetShaderValue(
        shader, cached_location(shader, "lightClusterCount"), &count, SHADER_UNIFORM_INT);
    float layout[] = { WATERFRONT_LIGHT_CELL, WATERFRONT_LIGHT_GRID, WATERFRONT_LIGHT_SLOT_BASE,
        WATERFRONT_LIGHT_INDEX_BASE };
    SetShaderValue(
        shader, cached_location(shader, "lightClusterLayout"), layout, SHADER_UNIFORM_VEC4);
}

// Slot 15 is free in both city and water materials (WebGL2 guarantees 16 fragment slots).
static void set_far_shadow_uniforms(const WaterfrontGpuScene *scene, Shader shader)
{
    int enabled = scene->shadows_enabled && scene->far_shadows_active;
    SetShaderValue(
        shader, cached_location(shader, "farShadowsEnabled"), &enabled, SHADER_UNIFORM_INT);
    if (!enabled)
        return;
    SetShaderValueMatrix(shader, cached_location(shader, "farLightViewProjection"),
        scene->far_light_view_projection);
    float texel = FAR_SHADOW_COVERAGE / WATERFRONT_GPU_FAR_SHADOW_MAP_SIZE;
    SetShaderValue(shader, cached_location(shader, "farShadowTexel"), &texel, SHADER_UNIFORM_FLOAT);
    int slot = 15;
    rlEnableShader(shader.id);
    rlActiveTextureSlot(slot);
    rlEnableTexture(scene->far_shadow_map.depth.id);
    rlSetUniform(cached_location(shader, "farShadowMap"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

static void set_lighting_uniforms(WaterfrontGpuScene *scene, const WaterfrontLighting *lighting)
{
    float ambient_color[] = { lighting->ambient.x, lighting->ambient.y, lighting->ambient.z };
    float directional_color[] = { lighting->direct.x, lighting->direct.y, lighting->direct.z };
    BoatVec3 sun = waterfront_lighting_light_direction(lighting);
    float directional_direction[] = { sun.x, sun.y, sun.z };
    int location = cached_location(scene->shader, "ambientColor");
    if (location >= 0)
        SetShaderValue(scene->shader, location, ambient_color, SHADER_UNIFORM_VEC3);
    location = cached_location(scene->shader, "directionalColor");
    if (location >= 0)
        SetShaderValue(scene->shader, location, directional_color, SHADER_UNIFORM_VEC3);
    location = cached_location(scene->shader, "directionalDirection");
    if (location >= 0)
        SetShaderValue(scene->shader, location, directional_direction, SHADER_UNIFORM_VEC3);
    // Baked map corners darken only the ambient term: direct sun and lamps keep their contact.
    float occlusion = scene->ambient_occlusion_disabled ? 0 : WATERFRONT_GPU_AMBIENT_OCCLUSION;
    SetShaderValue(scene->shader, cached_location(scene->shader, "ambientOcclusion"), &occlusion,
        SHADER_UNIFORM_FLOAT);
    location = cached_location(scene->shader, "directionalIntensity");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &lighting->direct_intensity, SHADER_UNIFORM_FLOAT);
    // Only the windows pass reads these; zero window light keeps daytime glass.
    float window_lit[] = { lighting->window_lit.x, lighting->window_lit.y, lighting->window_lit.z };
    float window_dark[]
        = { lighting->window_dark.x, lighting->window_dark.y, lighting->window_dark.z };
    SetShaderValue(scene->shader, cached_location(scene->shader, "windowLight"),
        &lighting->window_light, SHADER_UNIFORM_FLOAT);
    int window_minute = waterfront_window_minute(lighting);
    SetShaderValue(scene->shader, cached_location(scene->shader, "windowMinute"), &window_minute,
        SHADER_UNIFORM_INT);
    float window_mean[BUILDING_PROFILE_COUNT];
    for (unsigned i = 0; i < BUILDING_PROFILE_COUNT; ++i)
        window_mean[i] = building_window_lit_share(i, window_minute);
    SetShaderValue(scene->shader, cached_location(scene->shader, "windowMean"), window_mean,
        SHADER_UNIFORM_VEC4);
    SetShaderValue(scene->shader, cached_location(scene->shader, "windowLit"), window_lit,
        SHADER_UNIFORM_VEC3);
    SetShaderValue(scene->shader, cached_location(scene->shader, "windowDark"), window_dark,
        SHADER_UNIFORM_VEC3);
    int shadows_enabled = scene->shadows_enabled && scene->shadow_map.depth.id != 0;
    location = cached_location(scene->shader, "shadowsEnabled");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &shadows_enabled, SHADER_UNIFORM_INT);
    if (shadows_enabled) {
        location = cached_location(scene->shader, "lightViewProjection");
        if (location >= 0)
            SetShaderValueMatrix(scene->shader, location, scene->light_view_projection);
        location = cached_location(scene->shader, "shadowMap");
        if (location >= 0) {
            int texture_slot = 10;
            rlEnableShader(scene->shader.id);
            rlActiveTextureSlot(texture_slot);
            rlEnableTexture(scene->shadow_map.depth.id);
            rlSetUniform(location, &texture_slot, SHADER_UNIFORM_INT, 1);
            rlActiveTextureSlot(0);
        }
    }
    set_far_shadow_uniforms(scene, scene->shader);
    set_light_cluster_uniforms(scene, scene->shader);
    // Lamps, lenses and lit windows above 1 feed the HDR bloom at dusk; daytime keeps 1.
    float emissive_gain = scene->emissive_hdr ? 1 + .35f * lighting->window_light : 1;
    SetShaderValue(scene->shader, cached_location(scene->shader, "emissiveGain"), &emissive_gain,
        SHADER_UNIFORM_FLOAT);
    int light_count = scene->lighting_enabled ? scene->local_light_count : 0;
    location = cached_location(scene->shader, "localLightCount");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &light_count, SHADER_UNIFORM_INT);
    if (light_count == 0)
        return;

    float positions[WATERFRONT_GPU_MAX_LOCAL_LIGHTS * 4];
    float colors[WATERFRONT_GPU_MAX_LOCAL_LIGHTS * 4];
    float directions[WATERFRONT_GPU_MAX_LOCAL_LIGHTS * 4];
    float cones[WATERFRONT_GPU_MAX_LOCAL_LIGHTS * 4];
    for (int i = 0; i < light_count; ++i) {
        WaterfrontGpuLight light = scene->local_lights[i];
        float *position = &positions[i * 4];
        float *color = &colors[i * 4];
        float *direction = &directions[i * 4];
        float *cone = &cones[i * 4];
        position[0] = light.position.x;
        position[1] = light.position.y;
        position[2] = light.position.z;
        position[3] = light.radius;
        color[0] = (float)light.color.r / 255.0f;
        color[1] = (float)light.color.g / 255.0f;
        color[2] = (float)light.color.b / 255.0f;
        color[3] = light.intensity;
        direction[0] = light.direction.x;
        direction[1] = light.direction.y;
        direction[2] = light.direction.z;
        direction[3] = 0;
        cone[0] = light.inner_cone_cos;
        cone[1] = light.outer_cone_cos;
        cone[2] = 0;
        cone[3] = 0;
    }
    location = cached_location(scene->shader, "localLightPositionRadius[0]");
    if (location >= 0)
        SetShaderValueV(scene->shader, location, positions, SHADER_UNIFORM_VEC4, light_count);
    location = cached_location(scene->shader, "localLightColorIntensity[0]");
    if (location >= 0)
        SetShaderValueV(scene->shader, location, colors, SHADER_UNIFORM_VEC4, light_count);
    location = cached_location(scene->shader, "localLightDirection[0]");
    if (location >= 0)
        SetShaderValueV(scene->shader, location, directions, SHADER_UNIFORM_VEC4, light_count);
    location = cached_location(scene->shader, "localLightCone[0]");
    if (location >= 0)
        SetShaderValueV(scene->shader, location, cones, SHADER_UNIFORM_VEC4, light_count);
}

static void set_atmosphere_uniforms(
    WaterfrontGpuScene *scene, Vector3 camera_position, const WaterfrontLighting *lighting)
{
    float fog_color[] = { lighting->fog.x, lighting->fog.y, lighting->fog.z };
    float camera[] = { camera_position.x, camera_position.y, camera_position.z };
    float fog_start = lighting->fog_start;
    float fog_end = lighting->fog_end;
    float fog_opacity = lighting->fog_opacity;
    int atmosphere_enabled = scene->atmosphere_enabled;
    int location = cached_location(scene->shader, "cameraPosition");
    if (location >= 0)
        SetShaderValue(scene->shader, location, camera, SHADER_UNIFORM_VEC3);
    location = cached_location(scene->shader, "fogColor");
    if (location >= 0)
        SetShaderValue(scene->shader, location, fog_color, SHADER_UNIFORM_VEC3);
    location = cached_location(scene->shader, "fogStart");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &fog_start, SHADER_UNIFORM_FLOAT);
    location = cached_location(scene->shader, "fogEnd");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &fog_end, SHADER_UNIFORM_FLOAT);
    location = cached_location(scene->shader, "fogOpacity");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &fog_opacity, SHADER_UNIFORM_FLOAT);
    location = cached_location(scene->shader, "atmosphereEnabled");
    if (location >= 0)
        SetShaderValue(scene->shader, location, &atmosphere_enabled, SHADER_UNIFORM_INT);
}

static bool stamp_active(const WaterfrontGpuScene *scene);
static bool history_active(const WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame);

// Far-water gusts: oblique waves of 57..131 m in renderer X/Z, in radians per metre, whose sum
// the shader thresholds into patches; none shares an axis or a simple ratio with another, so the
// pattern never settles into a lattice. They drift with the cosmetic wind.
#define GUST_WAVES 4
#define GLITTER_WAVES 5
static const float GUST_WIND[2] = { -.6f, -.8f };
static const float GUST_SPEED = 4.5f; // Metres per second.
static const float gust_waves[GUST_WAVES][2]
    = { { .1054f, .0322f }, { -.0272f, .0747f }, { -.0424f, -.0455f }, { .0187f, -.0442f } };
// Sun glitter: short waves of 0.9..1.8 m at unrelated angles that tilt the surface toward the sun;
// the shader also warps their coordinates, so the glints never line up into rows.
static const float glitter_waves[GLITTER_WAVES][2] = { { 4.415f, 1.874f }, { -.716f, 5.828f },
    { -3.177f, 1.761f }, { -5.791f, -3.480f }, { 1.648f, -3.882f } };

enum { NORDIC_SIZE = 256 };

static void set_nordic_uniforms(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame)
{
    Shader shader = scene->water_shader;
    int enabled = frame->player_active && !frame->map_only;
    SetShaderValue(shader, cached_location(shader, "nordicEnabled"), &enabled, SHADER_UNIFORM_INT);
    if (!enabled)
        return;

    // Reduce tile travel in texels before narrowing, independently for each layer.
    double t = frame->time;
    float phases[] = { boat_cycle(.69 * 4, t, NORDIC_SIZE), boat_cycle(.41 * 10, t, NORDIC_SIZE),
        boat_cycle(.34 * 17, t, NORDIC_SIZE), boat_cycle(.25 * 32, t, NORDIC_SIZE) };
    float gust[] = { boat_cycle(.02, t, NORDIC_SIZE), boat_cycle(.07, t, NORDIC_SIZE) };
    SetShaderValue(shader, cached_location(shader, "nordicOptions"), &scene->nordic_options,
        SHADER_UNIFORM_VEC4);
    SetShaderValue(shader, cached_location(shader, "nordicPhase"), phases, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader, cached_location(shader, "gustOffset"), gust, SHADER_UNIFORM_VEC2);
    int slot = 13;
    rlEnableShader(shader.id);
    rlActiveTextureSlot(slot);
    rlEnableTexture(scene->nordic_ripples.id);
    rlSetUniform(cached_location(shader, "nordicTile"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

static void set_water_uniforms(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame)
{
    BoatWater water = frame->player_water;
    int objects = water.objects != NULL || water.traffic_objects != NULL;
    float object_life = water.objects ? water.objects->life_ticks / 120.0f : 16;
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "objectWakeEnabled"),
        &objects, SHADER_UNIFORM_INT);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "objectWakeLife"),
        &object_life, SHADER_UNIFORM_FLOAT);
    int physical_waves = frame->player_active && boat_water_displaced(water);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "physicalWaves"),
        &physical_waves, SHADER_UNIFORM_INT);
    float wake_amplitude = frame->player_active ? water.wake_amplitude : 0;
    float radial[32], origins[16], motions[16];
    boat_water_radial_uniforms(water.radial, frame->time, radial);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            origins[4 * i + j] = radial[8 * i + j];
            motions[4 * i + j] = radial[8 * i + 4 + j];
        }
    SetShaderValueV(scene->water_shader, cached_location(scene->water_shader, "radialOrigin"),
        origins, SHADER_UNIFORM_VEC4, 4);
    SetShaderValueV(scene->water_shader, cached_location(scene->water_shader, "radialMotion"),
        motions, SHADER_UNIFORM_VEC4, 4);
    float storm[12];
    boat_water_storm_uniforms(
        frame->player_active ? water.storm : (BoatStorm) { 0 }, frame->time, storm);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "stormArea"), storm,
        SHADER_UNIFORM_VEC4);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "stormPhase"),
        storm + 4, SHADER_UNIFORM_VEC4);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "stormMotion"),
        storm + 8, SHADER_UNIFORM_VEC4);
    float vessel[12];
    boat_vessel_wake_uniforms(
        frame->player_active ? water.vessel : (BoatVesselWake) { 0 }, frame->time, vessel);
    const char *vessel_uniforms[] = { "vesselOrigin", "vesselMotion", "vesselShape" };
    for (int i = 0; i < 3; ++i)
        SetShaderValue(scene->water_shader,
            cached_location(scene->water_shader, vessel_uniforms[i]), vessel + 4 * i,
            SHADER_UNIFORM_VEC4);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "wakeAmplitude"),
        &wake_amplitude, SHADER_UNIFORM_FLOAT);
    float wake_offset[] = { -water.wake_offset.x, water.wake_offset.y };
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "wakeOffset"),
        wake_offset, SHADER_UNIFORM_VEC2);
    float wake_origins[BOAT_WAKE_SEGMENTS * 4], wake_parameters[BOAT_WAKE_SEGMENTS * 4];
    int wake_count = frame->player_active
        ? boat_water_wake_uniforms(water, frame->time, wake_origins, wake_parameters)
        : 0;
    if (objects && frame->player_active) {
        wake_count = scene->object_count;
        SetShaderValue(scene->water_shader,
            cached_location(scene->water_shader, "objectWakePlayerCount"), &scene->object_players,
            SHADER_UNIFORM_INT);
        SetShaderValue(scene->water_shader,
            cached_location(scene->water_shader, "objectWakeTrafficLife"),
            &scene->object_traffic_life, SHADER_UNIFORM_FLOAT);
        int slot = 14;
        rlEnableShader(scene->water_shader.id);
        rlActiveTextureSlot(slot);
        rlEnableTexture(scene->object_wakes.id);
        rlSetUniform(
            cached_location(scene->water_shader, "objectWakeData"), &slot, SHADER_UNIFORM_INT, 1);
        rlActiveTextureSlot(0);
    }
    int stamp = objects && frame->player_active && stamp_active(scene);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "stampEnabled"),
        &stamp, SHADER_UNIFORM_INT);
    // Without a field the sampler shares unit 0 with the material texture, never an empty unit.
    int stamp_slot = stamp ? 9 : 0;
    rlEnableShader(scene->water_shader.id);
    rlSetUniform(
        cached_location(scene->water_shader, "stampField"), &stamp_slot, SHADER_UNIFORM_INT, 1);
    if (stamp) {
        float rect[4];
        waterfront_wake_stamp_rect(&scene->wake_stamp, rect);
        SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "stampRect"), rect,
            SHADER_UNIFORM_VEC4);
        SetShaderValue(scene->water_shader,
            cached_location(scene->water_shader, "stampOutsideCount"), &scene->object_outside,
            SHADER_UNIFORM_INT);
        rlActiveTextureSlot(stamp_slot);
        rlEnableTexture(scene->wake_stamp.target.texture.id);
        rlActiveTextureSlot(0);
    }
    int history = history_active(scene, frame) && scene->water_history.valid;
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "historyEnabled"),
        &history, SHADER_UNIFORM_INT);
    // Without history the sampler shares unit 0 with the material texture, as stampField does.
    int history_slot = history ? 8 : 0;
    rlEnableShader(scene->water_shader.id);
    rlSetUniform(
        cached_location(scene->water_shader, "historyField"), &history_slot, SHADER_UNIFORM_INT, 1);
    if (history) {
        float rect[4];
        waterfront_water_history_rect(&scene->water_history, rect);
        SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "historyRect"),
            rect, SHADER_UNIFORM_VEC4);
        SetShaderValue(scene->water_shader,
            cached_location(scene->water_shader, "historySlopeGain"),
            &scene->water_history.tuning.ripple_slope_gain, SHADER_UNIFORM_FLOAT);
        rlActiveTextureSlot(history_slot);
        rlEnableTexture(waterfront_water_history_texture(&scene->water_history).id);
        rlActiveTextureSlot(0);
    }
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "playerWakeCount"),
        &wake_count, SHADER_UNIFORM_INT);
    if (wake_count && !objects) {
        SetShaderValueV(scene->water_shader,
            cached_location(scene->water_shader, "playerWakeOrigins[0]"), wake_origins,
            SHADER_UNIFORM_VEC4, wake_count);
        SetShaderValueV(scene->water_shader,
            cached_location(scene->water_shader, "playerWakeParameters[0]"), wake_parameters,
            SHADER_UNIFORM_VEC4, wake_count);
    }
    if (scene->nordic_ripples.id)
        set_nordic_uniforms(scene, frame);
    int waterfront_water = frame->player_active && !frame->boating_basin;
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "waterfrontWater"),
        &waterfront_water, SHADER_UNIFORM_INT);
    float patch[] = { frame->player.hull.position.x, frame->player.hull.position.z,
        BOAT_WATER_PATCH_FULL, BOAT_WATER_PATCH_RADIUS };
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "wavePatch"), patch,
        SHADER_UNIFORM_VEC4);
    if (physical_waves) {
        float parameters[12];
        boat_water_wave_uniforms(water, frame->time, parameters);
        SetShaderValueV(scene->water_shader,
            cached_location(scene->water_shader, "waveParameters[0]"), parameters,
            SHADER_UNIFORM_VEC4, 3);
    }
    int shadows = scene->shadows_enabled && frame->player_active;
    const WaterfrontLighting *lighting = &frame->lighting;
    BoatVec3 sun = waterfront_lighting_light_direction(lighting);
    float sun_direction[] = { sun.x, sun.y, sun.z };
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "sunDirection"),
        sun_direction, SHADER_UNIFORM_VEC3);
    float water_light[] = { lighting->water.x, lighting->water.y, lighting->water.z };
    float glint[] = { lighting->glint.x, lighting->glint.y, lighting->glint.z };
    float highlight[] = { lighting->highlight.x, lighting->highlight.y, lighting->highlight.z };
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "waterLight"),
        water_light, SHADER_UNIFORM_VEC3);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "waterShadowFloor"),
        &lighting->water_shadow, SHADER_UNIFORM_FLOAT);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "glintColor"), glint,
        SHADER_UNIFORM_VEC3);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "highlightTint"),
        highlight, SHADER_UNIFORM_VEC3);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "glintSheen"),
        &lighting->glint_sheen, SHADER_UNIFORM_FLOAT);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "glintSparkle"),
        &lighting->glint_sparkle, SHADER_UNIFORM_FLOAT);
    // Zero window light (daytime) leaves the water without local light or streaks.
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "windowLight"),
        &lighting->window_light, SHADER_UNIFORM_FLOAT);
    float reflection_texel[] = { 1.0f / fmaxf(1, (float)scene->reflection.texture.width),
        1.0f / fmaxf(1, (float)scene->reflection.texture.height) };
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "reflectionTexel"),
        reflection_texel, SHADER_UNIFORM_VEC2);
    set_light_cluster_uniforms(scene, scene->water_shader);
    int shadow_location = cached_location(scene->water_shader, "shadowsEnabled");
    SetShaderValue(scene->water_shader, shadow_location, &shadows, SHADER_UNIFORM_INT);
    SetShaderValueMatrix(scene->water_shader,
        cached_location(scene->water_shader, "lightViewProjection"), scene->light_view_projection);
    if (shadows) {
        int slot = 12;
        rlEnableShader(scene->water_shader.id);
        rlActiveTextureSlot(slot);
        rlEnableTexture(scene->shadow_map.depth.id);
        rlSetUniform(
            cached_location(scene->water_shader, "shadowMap"), &slot, SHADER_UNIFORM_INT, 1);
        rlActiveTextureSlot(0);
    }
    set_far_shadow_uniforms(scene, scene->water_shader);
    float camera[]
        = { frame->camera.position.x, frame->camera.position.y, frame->camera.position.z };
    int reflections_enabled = scene->reflections_enabled;
    int location = cached_location(scene->water_shader, "reflectionViewProjection");
    if (location >= 0)
        SetShaderValueMatrix(scene->water_shader, location, scene->reflection_view_projection);
    location = cached_location(scene->water_shader, "cameraPosition");
    if (location >= 0)
        SetShaderValue(scene->water_shader, location, camera, SHADER_UNIFORM_VEC3);
    // Double frame time never reaches a float uniform; upload bounded, reduced payloads.
    float crossing_clock = boat_water_crossing_clock(water, frame->time);
    location = cached_location(scene->water_shader, "crossingWakeTime");
    if (location >= 0)
        SetShaderValue(scene->water_shader, location, &crossing_clock, SHADER_UNIFORM_FLOAT);
    float detail_phase[] = { boat_phase(1.5, frame->time), boat_phase(2.1, frame->time) };
    location = cached_location(scene->water_shader, "detailRipplePhase");
    if (location >= 0)
        SetShaderValue(scene->water_shader, location, detail_phase, SHADER_UNIFORM_VEC2);
    // G4 far-water life, presentation only: gust patches carried downwind and sun glitter, each
    // a few oblique waves whose phases are reduced on the CPU, and the squall's water footprint.
    int far_water = !scene->far_water_disabled;
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "farWaterEnabled"),
        &far_water, SHADER_UNIFORM_INT);
    if (far_water) {
        float gusts[4 * GUST_WAVES], glitter[4 * GLITTER_WAVES];
        for (int i = 0; i < GUST_WAVES; ++i) {
            const float *k = gust_waves[i];
            double rate = (k[0] * GUST_WIND[0] + k[1] * GUST_WIND[1]) * GUST_SPEED;
            gusts[4 * i] = k[0];
            gusts[4 * i + 1] = k[1];
            gusts[4 * i + 2] = boat_phase(rate, frame->time);
            gusts[4 * i + 3] = 0;
        }
        for (int i = 0; i < GLITTER_WAVES; ++i) {
            const float *k = glitter_waves[i];
            // Deep-water dispersion, omega = sqrt(g |k|), so short glints move faster.
            double base_dispersion_rate = sqrt(9.81 * sqrt(k[0] * k[0] + k[1] * k[1]));
            glitter[4 * i] = k[0];
            glitter[4 * i + 1] = k[1];
            if (frame->glitter_time_set) {
                // The cycle clock already integrates the authored glint speed over the day.
                glitter[4 * i + 2] = boat_phase(base_dispersion_rate, frame->glitter_time);
            } else {
                double rate = base_dispersion_rate * lighting->glint_speed;
                glitter[4 * i + 2] = boat_phase(rate, frame->time);
            }
            glitter[4 * i + 3] = 0;
        }
        SetShaderValueV(scene->water_shader, cached_location(scene->water_shader, "gustWaves[0]"),
            gusts, SHADER_UNIFORM_VEC4, GUST_WAVES);
        SetShaderValueV(scene->water_shader,
            cached_location(scene->water_shader, "glitterWaves[0]"), glitter, SHADER_UNIFORM_VEC4,
            GLITTER_WAVES);
        float squall[] = { frame->squall.centre.x, frame->squall.centre.y, frame->squall.radius,
            frame->squall.grown };
        SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "squallWater"),
            squall, SHADER_UNIFORM_VEC4);
    }
    float reflection_phase[] = { boat_phase(.80, frame->time), boat_phase(.55, frame->time),
        boat_phase(.65, frame->time), boat_phase(.35, frame->time) };
    location = cached_location(scene->water_shader, "reflectionRipplePhase");
    if (location >= 0)
        SetShaderValue(scene->water_shader, location, reflection_phase, SHADER_UNIFORM_VEC4);
    location = cached_location(scene->water_shader, "reflectionsEnabled");
    if (location >= 0)
        SetShaderValue(scene->water_shader, location, &reflections_enabled, SHADER_UNIFORM_INT);
    location = cached_location(scene->water_shader, "reflectionTexture");
    if (location >= 0) {
        int texture_slot = 11;
        rlEnableShader(scene->water_shader.id);
        rlActiveTextureSlot(texture_slot);
        rlEnableTexture(scene->reflection.texture.id);
        rlSetUniform(location, &texture_slot, SHADER_UNIFORM_INT, 1);
        rlActiveTextureSlot(0);
    }
}

// Called only in the main colour pass; ghosts never enter reflection or shadow passes.
static void draw_ghost(const WaterfrontGpuScene *scene, Material material,
    const WaterfrontSceneFrame *frame, int width)
{
    if (frame->ghost_opacity <= 0)
        return;
    int opacity = cached_location(material.shader, "ghostOpacity");
    int pixel_scale = cached_location(material.shader, "ghostPixelScale");
    float scale = (float)width / 320;
    SetShaderValue(material.shader, pixel_scale, &scale, SHADER_UNIFORM_FLOAT);
    SetShaderValue(material.shader, opacity, &frame->ghost_opacity, SHADER_UNIFORM_FLOAT);
    draw_colored_mesh(scene->player_hull[boat_skin_index(frame->ghost_skin)], material,
        frame->ghost_hull, WHITE, true);
    draw_colored_mesh(scene->player_cabin[boat_skin_index(frame->ghost_skin)], material,
        frame->ghost_cabin, WHITE, true);
    for (int side = -1; boat_skin_outboards(frame->ghost_skin) && side <= 1; side += 2)
        draw_colored_mesh(scene->player_engine[boat_skin_index(frame->ghost_skin)], material,
            boat_skin_outboard_pose(frame->ghost_hull, frame->ghost_engine, side), WHITE, true);
    if (scene->ghost_flag.vaoId)
        draw_colored_mesh(
            scene->ghost_flag, material, (Transform3D) { .scale = { 1, 1, 1 } }, WHITE, true);
    float zero = 0;
    SetShaderValue(material.shader, opacity, &zero, SHADER_UNIFORM_FLOAT);
}

static void draw_harbor(const WaterfrontGpuScene *scene, Material material,
    const WaterfrontSceneFrame *frame, bool emissive)
{
    Vector3 lenses[32];
    int fixtures = emissive ? dusk_fixtures(frame, lenses, 32) : 0;
    for (int i = 0; i < fixtures; ++i)
        draw_colored_mesh(scene->cube, material,
            (Transform3D) { .position = boat_vec3_from_rl(lenses[i]), .scale = { .7f, .32f, .7f } },
            QUAY_LIGHT_COLOR, true);
    const WaterfrontHarborFrame *harbor = &frame->harbor;
    if (harbor->modules_authored) {
        for (int i = 0; i < harbor->module_count; ++i) {
            const WaterfrontModuleFrame *m = &harbor->modules[i];
            draw_colored_mesh(scene->cube, material, m->pose, (Color) { 154, 123, 84, 255 }, false);
        }
    } else {
        draw_colored_mesh(scene->harbor_quay, material, harbor->quay, WHITE, false);
        draw_colored_mesh(scene->harbor_pontoon, material, harbor->pontoon, WHITE, false);
        draw_colored_mesh(
            scene->cube, material, harbor->gangway, (Color) { 154, 123, 84, 255 }, false);
    }
    if (!harbor->omit_ferry)
        draw_colored_mesh(scene->harbor_ferry, material, harbor->ferry, WHITE, false);
    for (int i = 0; i < harbor->berth_count; ++i)
        if (harbor->visible[i])
            draw_colored_mesh(scene->harbor_custom[i].vaoId
                    ? scene->harbor_custom[i]
                    : scene->harbor_boats[harbor->recipes[i]],
                material, harbor->boats[i], WHITE, false);
    for (int i = 0; i < harbor->line_count; ++i)
        draw_colored_mesh(
            scene->cube, material, harbor->lines[i], (Color) { 169, 153, 113, 255 }, false);
}

static void draw_traffic(const WaterfrontGpuScene *scene, Material material,
    const WaterfrontSceneFrame *frame, bool foam)
{
    const WaterfrontTrafficFrame *traffic = &frame->traffic;
    bool lights = material.shader.id != scene->shadow_shader.id;
    const Color colors[] = { { 222, 70, 52, 255 }, { 72, 191, 139, 255 }, { 235, 223, 188, 255 } };
    // Hulls first and then every light cube, so the cubes form one instanced run.
    for (int i = 0; i < traffic->vessel_count; ++i)
        if (!traffic->hidden[i])
            draw_colored_mesh(scene->traffic_boats[traffic->mesh[i]], material,
                traffic->vessels[i].pose, WHITE, false);
    for (int i = 0; i < traffic->vessel_count; ++i) {
        if (traffic->hidden[i])
            continue;
        const WaterfrontVesselState *vessel = &traffic->vessels[i];
        float size = i >= 3 ? .32f : .18f;
        for (int light = 0; lights && light < WATERFRONT_TRAFFIC_LIGHTS; ++light)
            draw_colored_mesh(scene->cube, material,
                (Transform3D) { .position = vessel->lights[light], .scale = { size, size, size } },
                colors[light], true);
    }
    if (traffic->lift)
        draw_colored_mesh(scene->lift_span, material, traffic->lift_pose, WHITE, false);
    for (int i = 0; foam && i < traffic->wake_count; ++i)
        draw_colored_mesh(scene->plane, material, traffic->wakes[i].pose,
            boat_color_to_rl(traffic->wakes[i].color), false);
}

typedef struct {
    Transform3D hull, cabin, engine;
    unsigned int skin;
    Mesh flag;
    const WaterfrontPlayerParticle *particles;
    int particle_count;
} BoatDrawParts;

static void draw_boat_particles(const WaterfrontGpuScene *scene, Material material,
    const WaterfrontPlayerParticle *particles, int particle_count, bool emissive)
{
    for (int i = 0; !scene->particles_disabled && i < particle_count; ++i) {
        // Surface foam receives shadows/depth but does not cast a solid slab shadow.
        // Airborne spray participates in both the reflection and shadow passes.
        if (!emissive && !particles[i].spray)
            continue;
        draw_colored_mesh(scene->cube, material, particles[i].transform,
            boat_color_to_rl(particles[i].color), false);
    }
}

static void draw_boat(
    const WaterfrontGpuScene *scene, Material material, BoatDrawParts b, bool emissive)
{
    unsigned int index = boat_skin_index(b.skin);
    draw_colored_mesh(scene->player_hull[index], material, b.hull, WHITE, false);
    draw_colored_mesh(scene->player_cabin[index], material, b.cabin, WHITE, false);
    for (int side = -1; boat_skin_outboards(index) && side <= 1; side += 2)
        draw_colored_mesh(scene->player_engine[index], material,
            boat_skin_outboard_pose(b.hull, b.engine, side), WHITE, false);
    Mesh flag = b.flag;
    if (flag.vaoId)
        draw_colored_mesh(flag, material, (Transform3D) { .scale = { 1, 1, 1 } }, WHITE, false);
    draw_boat_particles(scene, material, b.particles, b.particle_count, emissive);
}

static void add_scenery(
    const WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, Material material)
{
    for (int i = 0; i < frame->scenery_count; ++i)
        draw_colored_mesh(scene->cube, material, frame->scenery[i].transform,
            boat_color_to_rl(frame->scenery[i].color), frame->scenery[i].emissive);
}

static void draw_scenery(
    const WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, Material material)
{
    object_batch_begin(scene, material);
    add_scenery(scene, frame, material);
    object_batch_end(scene);
}

static void add_life(const WaterfrontGpuScene *scene, Material material,
    const WaterfrontSceneFrame *frame, bool emissive)
{
    if (!frame->boating_basin) {
        add_scenery(scene, frame, material);
        if (!frame->map_only || frame->harbor.berth_count) {
            draw_harbor(scene, material, frame, emissive);
        }
        draw_traffic(scene, material, frame, emissive);
    }
    // By part, so each part's flock forms one instanced run. Gulls are self-coloured.
    BoatVec3 unlit = frame->lighting.unlit;
    Color gull = { (unsigned char)(255 * unlit.x), (unsigned char)(255 * unlit.y),
        (unsigned char)(255 * unlit.z), 255 };
    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part)
        for (int i = 0; i < frame->gull_count; ++i)
            draw_colored_mesh(scene->gull[part], material, frame->gulls[i][part], gull, true);
    if (frame->player_active) {
        for (int i = 0; i < frame->lamp_count; ++i) {
            const WaterfrontLampState *lamp = &frame->lamps[i];
            draw_colored_mesh(
                scene->cube, material, lamp->pole, (Color) { 58, 66, 79, 255 }, false);
            if (emissive)
                draw_colored_mesh(scene->cube, material,
                    (Transform3D) { .position = lamp->lens, .scale = { .85f, .38f, .85f } },
                    LAMP_LENS_COLOR, true);
        }
        const WaterfrontPlayerState *p = &frame->player;
        if (!frame->hide_player)
            draw_boat(scene, material,
                (BoatDrawParts) { p->hull, p->cabin, p->engine, p->skin, scene->player_flag,
                    p->particles, p->particle_count },
                emissive);
        else
            draw_boat_particles(scene, material, p->particles, p->particle_count, emissive);
        for (int i = 0; i < frame->rival_count; ++i) {
            const WaterfrontRivalState *r = &frame->rivals[i];
            draw_boat(scene, material,
                (BoatDrawParts) { r->hull, r->cabin, r->engine, r->skin, scene->rival_flags[i],
                    r->particles, r->particle_count },
                emissive);
        }
        return;
    }
    for (int street_index = 0; street_index < 2; ++street_index) {
        for (int i = 0; i < frame->lamp_count; ++i) {
            const WaterfrontLampState *lamp = &frame->lamps[i];
            if (lamp->street != street_index)
                continue;
            draw_colored_mesh(
                scene->cube, material, lamp->pole, (Color) { 58, 66, 79, 255 }, false);
            if (emissive)
                draw_colored_mesh(scene->cube, material,
                    (Transform3D) { .position = lamp->lens, .scale = { .85f, .38f, .85f } },
                    LAMP_LENS_COLOR, true);
        }
        for (int car = 0; car < WATERFRONT_CAR_COUNT; ++car) {
            const WaterfrontCarState *state = &frame->cars[car];
            if (state->street != street_index)
                continue;
            draw_colored_mesh(
                scene->cube, material, state->body, boat_color_to_rl(state->color), false);
            draw_colored_mesh(
                scene->cube, material, state->cabin, (Color) { 49, 65, 81, 255 }, false);
            if (emissive) {
                // Source lenses are always emissive. The bounded forward-light selection only
                // decides which nearby headlights affect surrounding surfaces this frame->
                for (int end = -1; end <= 1; end += 2) {
                    for (int side = -1; side <= 1; side += 2) {
                        draw_colored_mesh(scene->cube, material,
                            (Transform3D) { .position = state->lenses[end > 0][side > 0],
                                .scale = { .48f, .34f, .48f } },
                            end > 0 ? HEADLIGHT_LENS_COLOR : (Color) { 240, 56, 34, 255 }, true);
                    }
                }
            }
        }
    }
}

static void draw_life(const WaterfrontGpuScene *scene, Material material,
    const WaterfrontSceneFrame *frame, bool emissive)
{
    object_batch_begin(scene, material);
    add_life(scene, material, frame, emissive);
    object_batch_end(scene);
}

static void draw_crane_lights(const WaterfrontGpuScene *scene, Material material)
{
    // Source fixtures stay intentionally chunky: at virtual resolution they read as the coloured
    // work lights in the reference rather than as a row of sub-pixel bulbs.
    draw_colored_mesh(scene->cube, material,
        (Transform3D) {
            .position = boat_vec3_from_rl(crane_point(-42, 75, -5)), .scale = { 1.3f, .45f, .7f } },
        (Color) { 255, 92, 48, 255 }, true);
    draw_colored_mesh(scene->cube, material,
        (Transform3D) {
            .position = boat_vec3_from_rl(crane_point(5, 75, -5)), .scale = { .85f, .85f, .85f } },
        (Color) { 122, 145, 255, 255 }, true);
    draw_colored_mesh(scene->cube, material,
        (Transform3D) {
            .position = boat_vec3_from_rl(crane_point(40, 75, -5)), .scale = { 1.15f, .4f, .65f } },
        (Color) { 255, 86, 44, 255 }, true);
}

static Camera3D reflection_camera(const WaterfrontSceneFrame *frame)
{
    return (Camera3D) { .position
        = { frame->camera.position.x, -frame->camera.position.y, frame->camera.position.z },
        .target = { frame->camera.target.x, -frame->camera.target.y, frame->camera.target.z },
        .up = { 0, -1, 0 },
        .fovy = frame->camera.vertical_fov * RAD2DEG,
        .projection = CAMERA_PERSPECTIVE };
}

typedef struct {
    unsigned int framebuffer;
    int width, height;
    Matrix projection, modelview;
} RenderTargetState;

static RenderTargetState render_target_state(void)
{
    return (RenderTargetState) { .framebuffer = rlGetActiveFramebuffer(),
        .width = rlGetFramebufferWidth(),
        .height = rlGetFramebufferHeight(),
        .projection = rlGetMatrixProjection(),
        .modelview = rlGetMatrixModelview() };
}

static void restore_render_target(RenderTargetState state)
{
    // raylib's EndTextureMode returns to the window, including its 2D matrices. Nested
    // shadow/reflection passes must restore the caller's matrices as well as its framebuffer:
    // the sky and subsequent overlays otherwise draw at the window's size inside that target.
    if (state.framebuffer != 0)
        rlEnableFramebuffer(state.framebuffer);
    else
        rlDisableFramebuffer();
    rlViewport(0, 0, state.width, state.height);
    rlSetFramebufferWidth(state.width);
    rlSetFramebufferHeight(state.height);
    rlSetMatrixProjection(state.projection);
    rlSetMatrixModelview(state.modelview);
}

static void set_sky_vector(Shader shader, const char *name, BoatVec3 value)
{
    float data[] = { value.x, value.y, value.z };
    SetShaderValue(shader, cached_location(shader, name), data, SHADER_UNIFORM_VEC3);
}

static void set_sky_lighting_uniforms(
    const WaterfrontGpuScene *scene, const WaterfrontLighting *lighting)
{
    Shader shader = scene->sky_shader;
    set_sky_vector(shader, "skyHorizon", lighting->sky_horizon);
    set_sky_vector(shader, "skyZenith", lighting->sky_zenith);
    set_sky_vector(shader, "sunDirection", lighting->sun_direction);
    set_sky_vector(shader, "sunHalo", lighting->sun_halo);
    set_sky_vector(shader, "sunDisc", lighting->sun_disc);
    set_sky_vector(shader, "horizonGlow", lighting->horizon_glow);
    set_sky_vector(shader, "cloudUnderside", lighting->cloud_underside);
    set_sky_vector(shader, "cloudRim", lighting->cloud_rim);
    SetShaderValue(shader, cached_location(shader, "skyGradient"), &lighting->sky_gradient,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, cached_location(shader, "haloStrength"), &lighting->halo_strength,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, cached_location(shader, "haloRadius"), &lighting->halo_radius,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, cached_location(shader, "discStrength"), &lighting->disc_strength,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, cached_location(shader, "glowStrength"), &lighting->glow_strength,
        SHADER_UNIFORM_FLOAT);
    set_sky_vector(shader, "moonDirection", lighting->moon_direction);
    set_sky_vector(shader, "moonHalo", lighting->moon_halo);
    set_sky_vector(shader, "moonDisc", lighting->moon_disc);
    SetShaderValue(shader, cached_location(shader, "moonHaloStrength"),
        &lighting->moon_halo_strength, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, cached_location(shader, "moonHaloRadius"), &lighting->moon_halo_radius,
        SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, cached_location(shader, "moonDiscStrength"),
        &lighting->moon_disc_strength, SHADER_UNIFORM_FLOAT);
}

static void draw_sky(const WaterfrontGpuScene *scene, View3D camera, WaterfrontSquall squall,
    const WaterfrontLighting *lighting, int width, int height, float aspect, double time)
{
    Vector3 forward = Vector3Normalize(
        Vector3Subtract(boat_vec3_to_rl(camera.target), boat_vec3_to_rl(camera.position)));
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, boat_vec3_to_rl(camera.up)));
    Vector3 up = Vector3CrossProduct(right, forward);
    float scale[] = { tanf(camera.vertical_fov * .5f) * aspect, tanf(camera.vertical_fov * .5f) };
    Shader shader = scene->sky_shader;
    set_sky_lighting_uniforms(scene, lighting);
    Vector2 offset = boat_vec2_to_rl(waterfront_cloud_offset(time));
    SetShaderValue(shader, cached_location(shader, "cloudOffset"), &offset, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader, cached_location(shader, "skyForward"), &forward, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, cached_location(shader, "skyRight"), &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, cached_location(shader, "skyUp"), &up, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, cached_location(shader, "skyScale"), scale, SHADER_UNIFORM_VEC2);
    Vector3 sky_eye = boat_vec3_to_rl(camera.position);
    SetShaderValue(shader, cached_location(shader, "skyEye"), &sky_eye, SHADER_UNIFORM_VEC3);
    float area[] = { squall.centre.x, squall.centre.y, squall.radius, squall.grown };
    float heights[] = { squall.base, squall.top };
    SetShaderValue(shader, cached_location(shader, "squallArea"), area, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader, cached_location(shader, "squallHeight"), heights, SHADER_UNIFORM_VEC2);
    if (counting)
        ++counting->sky_quads;
    BeginShaderMode(shader);
    DrawTexturePro(scene->sky_mask,
        (Rectangle) { 0, 0, scene->sky_mask.width, scene->sky_mask.height },
        (Rectangle) { 0, 0, width, height }, (Vector2) { 0 }, 0, WHITE);
    EndShaderMode();
}

static void draw_ground(const WaterfrontGpuScene *scene, Material material)
{
    int location = cached_location(scene->shader, "groundPass");
    int enabled = 1;
    SetShaderValue(scene->shader, location, &enabled, SHADER_UNIFORM_INT);
    draw_tiled(scene, &scene->quay, material);
    enabled = 0;
    SetShaderValue(scene->shader, location, &enabled, SHADER_UNIFORM_INT);
}

// The window mask of migrated facades: on while the facade data texture exists, from the near range
// out. Unit 7 is free in the city material.
static void set_window_mask_uniforms(const WaterfrontGpuScene *scene)
{
    Shader shader = scene->shader;
    int enabled = scene->facade_data.id != 0;
    SetShaderValue(shader, cached_location(shader, "windowMask"), &enabled, SHADER_UNIFORM_INT);
    if (!enabled)
        return;
    float range = BUILDING_WINDOW_NEAR_RANGE;
    SetShaderValue(shader, cached_location(shader, "windowMaskAnchor"), &scene->window_anchor,
        SHADER_UNIFORM_VEC2);
    SetShaderValue(
        shader, cached_location(shader, "windowMaskRange"), &range, SHADER_UNIFORM_FLOAT);
    int slot = 7;
    rlEnableShader(shader.id);
    rlActiveTextureSlot(slot);
    rlEnableTexture(scene->facade_data.id);
    rlSetUniform(cached_location(shader, "facadeData"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

static void draw_facades(const WaterfrontGpuScene *scene, Material material)
{
    int location = cached_location(scene->shader, "facadePass");
    int enabled = 1;
    SetShaderValue(scene->shader, location, &enabled, SHADER_UNIFORM_INT);
    set_window_mask_uniforms(scene);
    draw_tiled(scene, &scene->facades, material);
    enabled = 0;
    SetShaderValue(scene->shader, location, &enabled, SHADER_UNIFORM_INT);
}

static void draw_windows(const WaterfrontGpuScene *scene, Material material)
{
    int location = cached_location(scene->shader, "windowPass");
    int enabled = 1;
    SetShaderValue(scene->shader, location, &enabled, SHADER_UNIFORM_INT);
    draw_detailed(scene, &scene->windows, &scene->windows_far, material);
    // Quads of the migrated buildings in the cells near the anchor.
    Matrix view_projection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    for (int cell = 0; cell < scene->window_cell_total; ++cell) {
        if (!scene->window_cell_ready[cell])
            continue;
        const WaterfrontGpuTiled *tiled = &scene->window_cells[cell];
        for (int i = 0; i < tiled->count; ++i) {
            if (scene->culling_disabled || box_in_view(view_projection, tiled->bounds[i]))
                submit(tiled->meshes[i], material, MatrixIdentity(), WATERFRONT_GPU_GROUP_MAP);
            else if (counting)
                ++counting->tiles_culled[counting_pass];
        }
    }
    const WaterfrontGpuTiled *relief = &scene->window_reveal;
    for (int i = 0; i < relief->count; ++i) {
        if (scene->culling_disabled || box_in_view(view_projection, relief->bounds[i]))
            submit(relief->meshes[i], material, MatrixIdentity(), WATERFRONT_GPU_GROUP_MAP);
        else if (counting)
            ++counting->tiles_culled[counting_pass];
    }
    enabled = 0;
    SetShaderValue(scene->shader, location, &enabled, SHADER_UNIFORM_INT);
}

static void draw_reflected_scene(const WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame,
    Material material, Material life)
{
    if (frame->boating_basin) {
        draw_scenery(scene, frame, material);
        draw_life(scene, life, frame, false);
        return;
    }
    set_object_color(scene->shader, WHITE);
    set_emissive(scene->shader, false);
    draw_tiled(scene, &scene->city, material);
    draw_facades(scene, material);
    draw_tiled(scene, &scene->roofs, scene->roof_material);
    draw_ground(scene, material);
    draw_detailed(scene, &scene->corner, &scene->corner_far, material);
    set_emissive(scene->shader, true);
    draw_windows(scene, material);
    draw_tiled(scene, &scene->corner_emissive, material);
    if (scene->river)
        draw_colored_mesh(
            scene->bridge, life, frame->bridge, boat_color_to_rl(frame->bridge_color), false);
    // The reflection source deliberately excludes the water mesh and its wake, preventing a
    // feedback surface while retaining vehicles, boat hull, lamp poles, and the city silhouette.
    draw_life(scene, life, frame, false);
    set_emissive(scene->shader, false);
    draw_map_mesh(scene->crane, material);
}

static void render_reflection(
    WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, float aspect)
{
    Camera3D camera = reflection_camera(frame);
    // Cover the output aspect plus 20% overscan for ripples and displaced wave vertices.
    camera.fovy = 2 * atanf(tanf(frame->camera.vertical_fov * .5f) * 1.2f) * RAD2DEG;
    RenderTargetState previous = render_target_state();
    BeginTextureMode(scene->reflection);
    ClearBackground(BLACK);
    View3D sky_camera = frame->camera;
    sky_camera.position = boat_vec3_from_rl(camera.position);
    sky_camera.target = boat_vec3_from_rl(camera.target);
    sky_camera.up = boat_vec3_from_rl(camera.up);
    sky_camera.vertical_fov = camera.fovy * DEG2RAD;
    // The fixed-size texture stores this wider frustum, independent of its pixel aspect.
    draw_sky(scene, sky_camera, frame->squall, &frame->lighting, scene->reflection.texture.width,
        scene->reflection.texture.height, aspect, frame->time);
    BeginMode3D(camera);
    rlSetMatrixProjection(MatrixPerspective(
        camera.fovy * DEG2RAD, aspect, frame->camera.near_plane, frame->camera.far_plane));
    Matrix view = rlGetMatrixModelview();
    Matrix projection = rlGetMatrixProjection();
    detail_select(scene, DETAIL_REFLECTION,
        boat_vec3_to_rl(frame->player_active ? frame->camera.target : frame->camera.position),
        camera.fovy * DEG2RAD, (float)scene->reflection.texture.height);
    // A reflected view reverses the projected winding. Disable culling for this pass so the
    // separate camera does not require mirrored geometry or per-mesh winding changes.
    rlDisableBackfaceCulling();
    int reflection_pass = 1;
    int clip_location = cached_location(scene->shader, "reflectionPass");
    SetShaderValue(scene->shader, clip_location, &reflection_pass, SHADER_UNIFORM_INT);
    draw_reflected_scene(scene, frame, scene->city_material, scene->life_material);
    reflection_pass = 0;
    SetShaderValue(scene->shader, clip_location, &reflection_pass, SHADER_UNIFORM_INT);
    rlEnableBackfaceCulling();
    EndMode3D();
    EndTextureMode();
    restore_render_target(previous);
    scene->reflection_view_projection = MatrixMultiply(view, projection);
}

static Camera3D shadow_camera(
    const WaterfrontSceneFrame *frame, float coverage, int map_size, float light_distance)
{
    const float texel_size = coverage / map_size;
    Vector3 light_direction = boat_vec3_to_rl(waterfront_lighting_light_direction(&frame->lighting));
    Vector3 right = Vector3Normalize(Vector3CrossProduct((Vector3) { 0, 1, 0 }, light_direction));
    Vector3 up = Vector3CrossProduct(light_direction, right);
    Vector3 target = boat_vec3_to_rl(frame->camera.target);
    float right_offset = roundf(Vector3DotProduct(target, right) / texel_size) * texel_size
        - Vector3DotProduct(target, right);
    float up_offset = roundf(Vector3DotProduct(target, up) / texel_size) * texel_size
        - Vector3DotProduct(target, up);
    target = Vector3Add(
        target, Vector3Add(Vector3Scale(right, right_offset), Vector3Scale(up, up_offset)));
    Vector3 position = Vector3Add(target, Vector3Scale(light_direction, light_distance));
    return (Camera3D) { .position = position,
        .target = target,
        .up = up,
        .fovy = coverage,
        .projection = CAMERA_ORTHOGRAPHIC };
}

static void draw_shadow_casters(
    const WaterfrontGpuScene *scene, Material material, const WaterfrontSceneFrame *frame)
{
    if (frame->boating_basin) {
        // Explicit: inheriting the context's cull state made the first frame differ from the rest.
        rlDisableBackfaceCulling();
        draw_scenery(scene, frame, material);
        draw_life(scene, material, frame, false);
        return;
    }
    set_object_color(scene->shadow_shader, WHITE);
    set_emissive(scene->shadow_shader, false);
    rlEnableBackfaceCulling();
    draw_tiled(scene, &scene->city, material);
    draw_tiled(scene, &scene->facades, material);
    draw_tiled(scene, &scene->roofs, material);
    draw_tiled(scene, &scene->quay, material);
    draw_detailed(scene, &scene->corner, &scene->corner_far, material);
    if (scene->river)
        draw_colored_mesh(
            scene->bridge, material, frame->bridge, boat_color_to_rl(frame->bridge_color), false);
    // Cars, boats, and lamp poles matter to the road shadow, but their lenses and wake do not.
    rlDisableBackfaceCulling();
    draw_life(scene, material, frame, false);
    rlEnableBackfaceCulling();
    draw_map_mesh(scene->crane, material);
}

static Matrix render_shadow_map(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame,
    RenderTexture2D target, float coverage, int map_size, float light_distance, bool far_map)
{
    Camera3D camera = shadow_camera(frame, coverage, map_size, light_distance);
    RenderTargetState previous = render_target_state();
    BeginTextureMode(target);
    ClearBackground(WHITE);
    BeginMode3D(camera);
    float half_coverage = camera.fovy * .5f;
    // A wider map reaches farther along the light axis, too; retain room for its casters.
    rlSetMatrixProjection(MatrixOrtho(-half_coverage, half_coverage, -half_coverage, half_coverage,
        .25, light_distance * 2 + 200));
    Matrix view = rlGetMatrixModelview();
    Matrix projection = rlGetMatrixProjection();
    // The far map's 1.5 m texels cannot hold the small boxes the far level drops.
    scene->detail_source = far_map && !scene->detail_disabled ? DETAIL_ALL_FAR : DETAIL_ALL_NEAR;
    draw_shadow_casters(scene, scene->shadow_material, frame);
    EndMode3D();
    EndTextureMode();
    restore_render_target(previous);
    // raylib composes matrices in this order for its shaders; retain the pinned example's
    // convention so this matrix maps world positions into the depth texture's clip space.
    return MatrixMultiply(view, projection);
}

static bool stamp_active(const WaterfrontGpuScene *scene)
{
    return scene->wake_stamp.supported && !scene->wake_stamp_disabled;
}

// Pack this frame's object wake records, upload them and rebuild the stamped field from them
// before any pass binds a render target of its own.
static void prepare_object_wakes(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame)
{
    BoatWater water = frame->player_water;
    scene->object_count = scene->object_players = scene->object_outside = 0;
    if (!frame->player_active || (!water.objects && !water.traffic_objects))
        return;
    int capacity = BOAT_OBJECT_CAPACITY * (water.traffic_objects ? 2 : 1);
    float *records = scene->object_records;
    memset(records, 0, sizeof(float) * 4 * 3 * capacity);
    float *parameters = records + capacity * 4, *outside = records + capacity * 8;
    int players = water.objects ? boat_wake_objects_pack(water.objects, records, parameters) : 0;
    int count = players;
    if (water.traffic_objects)
        count += boat_wake_objects_pack(
            water.traffic_objects, records + players * 4, parameters + players * 4);
    scene->object_count = count;
    scene->object_players = players;
    scene->object_life = water.objects ? water.objects->life_ticks / 120.0f : 16;
    scene->object_traffic_life
        = water.traffic_objects ? water.traffic_objects->life_ticks / 120.0f : 0;
    if (stamp_active(scene)) {
        Vector2 centre = { frame->player.hull.position.x, frame->player.hull.position.z };
        scene->object_outside = waterfront_wake_stamp_place(&scene->wake_stamp, centre, records,
            parameters, count, players, scene->object_life, scene->object_traffic_life, outside);
    }
    if (scene->object_wakes.id && scene->object_wakes.width != capacity) {
        UnloadTexture(scene->object_wakes);
        scene->object_wakes = (Texture2D) { 0 };
    }
    if (!scene->object_wakes.id) {
        Image image = { records, capacity, 3, 1, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32 };
        scene->object_wakes = LoadTextureFromImage(image);
        SetTextureFilter(scene->object_wakes, TEXTURE_FILTER_POINT);
    } else {
        UpdateTexture(scene->object_wakes, records);
    }
    if (!stamp_active(scene))
        return;
    unsigned long long builds = scene->wake_stamp.builds;
    RenderTargetState previous = render_target_state();
    waterfront_wake_stamp_build(&scene->wake_stamp, scene->object_wakes, players,
        scene->object_life, scene->object_traffic_life);
    restore_render_target(previous);
    scene->stats.wake_pieces = (unsigned)scene->wake_stamp.pieces;
    scene->stats.wake_outside = (unsigned)scene->object_outside;
    scene->stats.wake_texels = scene->wake_stamp.builds != builds ? scene->wake_stamp.texels : 0;
}

static bool history_active(const WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame)
{
    return frame->player_active && scene->water_history.supported && !scene->water_history_disabled;
}

// Advance the foam history and ripples to this frame's simulated time, after the stamped field
// that seeds them is built and before any pass binds a render target of its own.
static void prepare_water_history(WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame)
{
    if (!history_active(scene, frame))
        return;
    WaterfrontWaterHistoryInput input = {
        .time = frame->time,
        .content = (uint64_t)(uintptr_t)scene->map * 31 + scene->generation * 1000003
            + scene->water.vaoId * 2 + (uint64_t)scene->water_more_count * 7
            + (frame->boating_basin ? 1 : 0),
        .centre = { frame->player.hull.position.x, frame->player.hull.position.z },
        .rain = { frame->squall.centre.x, frame->squall.centre.y, frame->squall.radius,
            frame->squall.grown },
        .water = scene->water.vaoId ? &scene->water : NULL,
        .water_more = water_more_bound(scene) ? scene->water_more : NULL,
        .water_more_count = water_more_bound(scene) ? scene->water_more_count : 0,
        .shore_foam
        = !frame->boating_basin && scene->water_atlas.id != 0 ? scene->shore_foam[0] : 0,
    };
    // Hull discs in a fixed slot order: the player, then the rivals.
    const Transform3D *hulls[1 + WATERFRONT_RIVALS] = { &frame->player.hull };
    int hull_count = 1;
    for (int i = 0; i < frame->rival_count && i < WATERFRONT_RIVALS; ++i)
        hulls[hull_count++] = &frame->rivals[i].hull;
    for (int i = 0; i < hull_count; ++i)
        input.hulls[input.hull_count++]
            = (Vector3) { hulls[i]->position.x, hulls[i]->position.z, 1.3f };
    // Gulls touching the surface bob in it; today's flocks stay above it.
    for (int i = 0;
        i < frame->gull_count && input.contact_count < WATERFRONT_WATER_HISTORY_CONTACTS; ++i)
        if (frame->gulls[i][0].position.y < .4f)
            input.contacts[input.contact_count++]
                = (Vector2) { frame->gulls[i][0].position.x, frame->gulls[i][0].position.z };
    if (scene->object_count && stamp_active(scene) && scene->wake_stamp.valid) {
        input.stamp = scene->wake_stamp.target.texture.id;
        waterfront_wake_stamp_rect(&scene->wake_stamp, input.stamp_rect);
    }
    unsigned long long resets = scene->water_history.resets;
    RenderTargetState previous = render_target_state();
    scene->stats.history_substeps
        = (unsigned)waterfront_water_history_advance(&scene->water_history, &input);
    restore_render_target(previous);
    scene->stats.history_resets = scene->water_history.resets != resets;
}

static void draw_water(
    WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, int width, int height)
{
    copy_scene_depth(scene, width, height);
    set_object_color(scene->water_shader, WHITE);
    set_water_uniforms(scene, frame);
    int depth = scene->scene_depth_valid;
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "sceneDepthEnabled"),
        &depth, SHADER_UNIFORM_INT);
    // Without a copy the sampler shares unit 0 with the material texture.
    int depth_slot = depth ? 7 : 0;
    rlEnableShader(scene->water_shader.id);
    rlSetUniform(
        cached_location(scene->water_shader, "sceneDepth"), &depth_slot, SHADER_UNIFORM_INT, 1);
    if (depth) {
        float parameters[]
            = { frame->camera.near_plane, frame->camera.far_plane, 1.0f / width, 1.0f / height };
        SetShaderValue(scene->water_shader,
            cached_location(scene->water_shader, "sceneDepthParams"), parameters,
            SHADER_UNIFORM_VEC4);
        rlActiveTextureSlot(depth_slot);
        rlEnableTexture(scene->scene_depth.depth.id);
        rlActiveTextureSlot(0);
    }
    int atlas = !frame->boating_basin && scene->water_atlas.id != 0 && !scene->water_atlas_disabled;
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "atlasEnabled"),
        &atlas, SHADER_UNIFORM_INT);
    int atlas_slot = atlas ? 6 : 0; // Unit 10 holds the city shader's shadow map.
    rlEnableShader(scene->water_shader.id);
    rlSetUniform(
        cached_location(scene->water_shader, "waterAtlas"), &atlas_slot, SHADER_UNIFORM_INT, 1);
    if (atlas) {
        SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "atlasRect"),
            scene->water_atlas_rect, SHADER_UNIFORM_VEC4);
        SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "shoreFoam"),
            scene->shore_foam, SHADER_UNIFORM_VEC2);
        rlActiveTextureSlot(atlas_slot);
        rlEnableTexture(scene->water_atlas.id);
        rlActiveTextureSlot(0);
    }
    float pixel_scale = fmaxf(1, width / 320.0f);
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "surfacePixelScale"),
        &pixel_scale, SHADER_UNIFORM_FLOAT);
    float presented_scale = fmaxf(1, pixel_scale / fmaxf(1, scene->detail_scale));
    SetShaderValue(scene->water_shader, cached_location(scene->water_shader, "presentedPixelScale"),
        &presented_scale, SHADER_UNIFORM_FLOAT);
    int pass = scene->near_water.vaoId ? 1 : 0;
    int location = cached_location(scene->water_shader, "waterPatchPass");
    SetShaderValue(scene->water_shader, location, &pass, SHADER_UNIFORM_INT);
    if (scene->water.vaoId)
        submit(scene->water, scene->water_material, MatrixIdentity(), WATERFRONT_GPU_GROUP_WATER);
    if (scene->horizon.vaoId && scene->water.vaoId == scene->water_head)
        submit(scene->horizon, scene->water_material, MatrixIdentity(), WATERFRONT_GPU_GROUP_WATER);
    if (water_more_bound(scene))
        for (int i = 0; i < scene->water_more_count; ++i)
            submit(scene->water_more[i], scene->water_material, MatrixIdentity(),
                WATERFRONT_GPU_GROUP_WATER);
    if (pass) {
        pass = 2;
        set_object_color(scene->water_shader, WHITE);
        SetShaderValue(scene->water_shader, location, &pass, SHADER_UNIFORM_INT);
        submit(
            scene->near_water, scene->water_material, MatrixIdentity(), WATERFRONT_GPU_GROUP_WATER);
        if (scene->near_water_extra.vaoId)
            submit(scene->near_water_extra, scene->water_material, MatrixIdentity(),
                WATERFRONT_GPU_GROUP_WATER);
    }
}

static void draw_scene(
    WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, int width, int height);

bool waterfront_gpu_scene_bind_harbor(WaterfrontGpuScene *scene, const WaterfrontHarborFrame *frame)
{
    WaterfrontHarborModels candidate;
    scene->harbor_models.mirror_lettering = true; // As the CPU path: the glyphs read left to right.
    if (!waterfront_harbor_models_prepare(&candidate, &scene->harbor_models, frame))
        return false;
    Mesh replacement[BOAT_SCENE_BERTHS];
    memcpy(replacement, scene->harbor_custom, sizeof(replacement));
    unsigned uploaded = 0;
    bool touched[BOAT_SCENE_BERTHS] = { false };
    bool changed = false;
    for (unsigned i = 0; i < BOAT_SCENE_BERTHS; ++i) {
        if (candidate.boats[i] == scene->harbor_models.boats[i])
            continue;
        changed = true;
        touched[i] = true;
        replacement[i] = (Mesh) { 0 };
        if (candidate.boats[i]) {
            if ((scene->harbor_upload_limit > 0 && uploaded >= (unsigned)scene->harbor_upload_limit)
                || !build_source_mesh(&replacement[i], &candidate.boats[i]->mesh))
                goto failed;
            ++uploaded;
        }
    }
    // No draw has consumed any replacement yet; commit the complete set together.
    for (unsigned i = 0; i < BOAT_SCENE_BERTHS; ++i)
        if (candidate.boats[i] != scene->harbor_models.boats[i] && scene->harbor_custom[i].vaoId)
            UnloadMesh(scene->harbor_custom[i]);
    waterfront_harbor_models_commit(&scene->harbor_models, &candidate);
    memcpy(scene->harbor_custom, replacement, sizeof(replacement));
    scene->harbor_uploads += uploaded;
    if (changed && scene->bounds_cache)
        ((ObjectBoundsCache *)scene->bounds_cache)->count = 0; // VAO IDs may be reused.
    return true;
failed:
    for (unsigned i = 0; i < BOAT_SCENE_BERTHS; ++i)
        if (touched[i] && (replacement[i].vaoId || replacement[i].vertices))
            UnloadMesh(replacement[i]);
    waterfront_harbor_models_discard(&candidate, &scene->harbor_models);
    return false;
}

bool waterfront_gpu_scene_draw(
    WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, int width, int height)
{
    scene->stats = (WaterfrontGpuStats) { 0 };
    if (!frame->boating_basin && !scene->map) {
        TraceLog(LOG_WARNING, "GPU waterfront frame drawn without a bound map");
        return false;
    }
    if (!waterfront_gpu_scene_bind_harbor(scene, &frame->harbor))
        return false;
    if (!frame->boating_basin) {
        window_select(scene,
            boat_vec3_to_rl(frame->player_active ? frame->camera.target : frame->camera.position));
        for (int cell = 0; cell < scene->window_cell_total; ++cell)
            scene->stats.window_cells += scene->window_cell_ready[cell];
        scene->stats.window_cells_expanded = scene->window_expanded;
        scene->stats.window_cells_released = scene->window_released;
        scene->stats.window_quads = scene->window_quads;
        scene->stats.window_reveal_triangles = scene->window_reveal_triangles;
    }
    counting = &scene->stats;
    drawing_scene = scene;
    draw_scene(scene, frame, width, height);
    drawing_scene = NULL;
    counting = NULL;
    return true;
}

WaterfrontGpuCount waterfront_gpu_stats_total(const WaterfrontGpuStats *stats)
{
    WaterfrontGpuCount total = { stats->sky_quads, 2 * (size_t)stats->sky_quads, stats->sky_quads };
    for (int pass = 0; pass < WATERFRONT_GPU_PASS_COUNT; ++pass)
        for (int group = 0; group < WATERFRONT_GPU_GROUP_COUNT; ++group) {
            total.submissions += stats->mesh[pass][group].submissions;
            total.triangles += stats->mesh[pass][group].triangles;
            total.instances += stats->mesh[pass][group].instances;
        }
    return total;
}

static void draw_scene(
    WaterfrontGpuScene *scene, const WaterfrontSceneFrame *frame, int width, int height)
{
    if (frame->player_active && !frame->hide_player)
        update_flag_mesh(&scene->player_flag, &frame->player.flag, frame->player.skin);
    if (frame->ghost_opacity > 0)
        update_flag_mesh(&scene->ghost_flag, &frame->ghost_flag, frame->ghost_skin);
    for (int i = 0; frame->player_active && i < frame->rival_count; ++i)
        update_flag_mesh(&scene->rival_flags[i], &frame->rivals[i].flag, frame->rivals[i].skin);
    Camera3D camera = { .position = boat_vec3_to_rl(frame->camera.position),
        .target = boat_vec3_to_rl(frame->camera.target),
        .up = boat_vec3_to_rl(frame->camera.up),
        .fovy = frame->camera.vertical_fov * RAD2DEG,
        .projection = CAMERA_PERSPECTIVE };
    Material material = scene->city_material;
    Material life_material = scene->life_material;
    prepare_object_wakes(scene, frame);
    prepare_water_history(scene, frame);
    counting_pass = WATERFRONT_GPU_PASS_SHADOW;
    scene->far_shadows_active = frame->player_active;
    if (scene->shadows_enabled) {
        scene->light_view_projection = render_shadow_map(scene, frame, scene->shadow_map,
            frame->player_active ? 96.0f : 500.0f, scene->shadow_map_size, 600, false);
        if (scene->far_shadows_active)
            scene->far_light_view_projection
                = render_shadow_map(scene, frame, scene->far_shadow_map, FAR_SHADOW_COVERAGE,
                    WATERFRONT_GPU_FAR_SHADOW_MAP_SIZE, 1000, true);
    }
    prepare_lights(scene, frame);
    set_lighting_uniforms(scene, &frame->lighting);
    counting_pass = WATERFRONT_GPU_PASS_REFLECTION;
    if (scene->reflections_enabled) {
        set_atmosphere_uniforms(scene, reflection_camera(frame).position, &frame->lighting);
        render_reflection(scene, frame, (float)width / height);
    }
    counting_pass = WATERFRONT_GPU_PASS_MAIN;
    set_atmosphere_uniforms(scene, boat_vec3_to_rl(frame->camera.position), &frame->lighting);
    ClearBackground(BLACK);
    draw_sky(scene, frame->camera, frame->squall, &frame->lighting, width, height,
        (float)width / height, frame->time);
    detail_select(scene, DETAIL_MAIN,
        boat_vec3_to_rl(frame->player_active ? frame->camera.target : frame->camera.position),
        frame->camera.vertical_fov, (float)height / fmaxf(1, scene->detail_scale));
    BeginMode3D(camera);
    rlSetMatrixProjection(MatrixPerspective(frame->camera.vertical_fov,
        (float)width / (float)height, frame->camera.near_plane, frame->camera.far_plane));
    rlEnableBackfaceCulling();
    if (frame->boating_basin) {
        draw_scenery(scene, frame, material);
        draw_water(scene, frame, width, height);
        rlDisableBackfaceCulling();
        draw_life(scene, life_material, frame, true);
        draw_ghost(scene, life_material, frame, width);
        EndMode3D();
        return;
    }
    set_object_color(scene->shader, WHITE);
    set_emissive(scene->shader, false);
    draw_tiled(scene, &scene->city, material);
    draw_facades(scene, material);
    draw_tiled(scene, &scene->roofs, scene->roof_material);
    draw_ground(scene, material);
    draw_detailed(scene, &scene->corner, &scene->corner_far, material);
    draw_water(scene, frame, width, height);
    set_emissive(scene->shader, true);
    draw_windows(scene, material);
    draw_tiled(scene, &scene->corner_emissive, material);
    if (scene->river)
        draw_colored_mesh(scene->bridge, life_material, frame->bridge,
            boat_color_to_rl(frame->bridge_color), false);
    // These small closed meshes use reusable, non-indexed buffers. Keep them two-sided while
    // retaining depth testing, so their visibility does not depend on backend cull-state defaults.
    rlDisableBackfaceCulling();
    draw_life(scene, life_material, frame, true);
    rlEnableBackfaceCulling();
    set_object_color(scene->shader, WHITE);
    set_emissive(scene->shader, false);
    draw_map_mesh(scene->crane, material);
    rlDisableBackfaceCulling();
    if (scene->river)
        draw_crane_lights(scene, life_material);
    rlEnableBackfaceCulling();
    EndMode3D();
}

void waterfront_gpu_scene_set_culling_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->culling_disabled = !enabled;
}

void waterfront_gpu_scene_set_detail_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->detail_disabled = !enabled;
}

void waterfront_gpu_scene_set_instancing_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->instancing_disabled = !enabled;
}

void waterfront_gpu_scene_set_instance_limit(WaterfrontGpuScene *scene, int limit)
{
    scene->instance_limit = limit;
}

void waterfront_gpu_scene_set_wake_stamp_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->wake_stamp_disabled = !enabled;
}

bool waterfront_gpu_scene_set_wake_stamp_size(WaterfrontGpuScene *scene, int size, float spacing)
{
    return waterfront_wake_stamp_resize(&scene->wake_stamp, size, spacing);
}

void waterfront_gpu_scene_set_far_water_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->far_water_disabled = !enabled;
}

void waterfront_gpu_scene_set_water_atlas_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->water_atlas_disabled = !enabled;
}

void waterfront_gpu_scene_set_scene_depth_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->scene_depth_disabled = !enabled;
}

void waterfront_gpu_scene_set_water_history_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->water_history_disabled = !enabled;
}

void waterfront_gpu_scene_set_lighting_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->lighting_enabled = enabled;
}

void waterfront_gpu_scene_set_shadows_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->shadows_enabled = enabled;
}

void waterfront_gpu_scene_set_atmosphere_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->atmosphere_enabled = enabled;
}

// Blur periodic noise with a binomial kernel. RG holds its slopes for mip filtering.
// The blue channel keeps the original noise for the much larger moving wind patches.
bool waterfront_gpu_scene_enable_nordic(WaterfrontGpuScene *scene)
{
    if (scene->nordic_ripples.id)
        return true;
    if (cached_location(scene->water_shader, "nordicEnabled") < 0)
        return false;
    enum { N = NORDIC_SIZE };
    struct Tile {
        float noise[N][N], height[N][N];
        Color pixels[N][N];
    } *data = malloc(sizeof(*data));
    if (!data)
        return false;
    float (*noise)[N] = data->noise, (*height)[N] = data->height;
    Color(*pixels)[N] = data->pixels;
    uint32_t seed = 8191;
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            seed = 1664525u * seed + 1013904223u;
            noise[y][x] = (float)(seed >> 24) - 127.5f;
        }
    }
    const float kernel[] = { 1, 4, 6, 4, 1 };
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            float sum = 0;
            for (int j = 0; j < 5; j++)
                for (int i = 0; i < 5; i++)
                    sum += kernel[i] * kernel[j] * noise[(y + j + N - 2) % N][(x + i + N - 2) % N];
            height[y][x] = sum / 256;
        }
    }
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            float dx = height[y][(x + 1) % N] - height[y][(x + N - 1) % N];
            float dy = height[(y + 1) % N][x] - height[(y + N - 1) % N][x];
            pixels[y][x] = (Color) { (unsigned char)Clamp(128.5f + dx, 0, 255),
                (unsigned char)Clamp(128.5f + dy, 0, 255), (unsigned char)(noise[y][x] + 127.5f),
                255 };
        }
    }
    Image image = { pixels, N, N, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    Texture tile = LoadTextureFromImage(image);
    free(data);
    if (!tile.id)
        return false;
    GenTextureMipmaps(&tile);
    if (tile.mipmaps <= 1) {
        UnloadTexture(tile);
        return false;
    }
    SetTextureFilter(tile, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(tile, TEXTURE_WRAP_REPEAT);
    scene->nordic_ripples = tile;
    return true;
}

void waterfront_gpu_scene_set_reflections_enabled(WaterfrontGpuScene *scene, bool enabled)
{
    scene->reflections_enabled = enabled;
}

bool waterfront_gpu_scene_set_shadow_map_size(WaterfrontGpuScene *scene, int size)
{
    if (size != 512 && size != WATERFRONT_GPU_SHADOW_MAP_SIZE)
        return false;
    if (size == scene->shadow_map_size)
        return true;
    RenderTexture2D replacement;
    if (!create_shadow_map(&replacement, size))
        return false;
    if (scene->shadow_map.id != 0)
        rlUnloadFramebuffer(scene->shadow_map.id);
    scene->shadow_map = replacement;
    scene->shadow_map_size = size;
    return true;
}

bool waterfront_gpu_scene_float_blending(const WaterfrontGpuScene *scene)
{
    return scene->wake_stamp.blending;
}

bool waterfront_gpu_scene_set_reflection_size(WaterfrontGpuScene *scene, int width, int height)
{
    if (width < 1 || height < 1 || width > 2048 || height > 2048)
        return false;
    if (scene->reflection.texture.width == width && scene->reflection.texture.height == height)
        return true;
    RenderTexture2D replacement = LoadRenderTexture(width, height);
    if (!IsRenderTextureValid(replacement)) {
        if (replacement.id != 0)
            UnloadRenderTexture(replacement);
        return false;
    }
    SetTextureFilter(replacement.texture, TEXTURE_FILTER_POINT);
    if (scene->reflection.id != 0)
        UnloadRenderTexture(scene->reflection);
    scene->reflection = replacement;
    return true;
}

Texture2D waterfront_gpu_scene_shadow_map(const WaterfrontGpuScene *scene)
{
    return scene->shadow_map.depth;
}

void waterfront_gpu_scene_destroy(WaterfrontGpuScene *scene)
{
    unbind_map(scene);
    for (unsigned i = 0; i < BOAT_SCENE_BERTHS; ++i)
        if (scene->harbor_custom[i].vaoId)
            UnloadMesh(scene->harbor_custom[i]);
    waterfront_harbor_models_destroy(&scene->harbor_models);
    if (scene->bridge.vaoId != 0)
        UnloadMesh(scene->bridge);
    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part)
        if (scene->gull[part].vaoId != 0)
            UnloadMesh(scene->gull[part]);
    if (scene->cube.vaoId != 0)
        UnloadMesh(scene->cube);
    for (int i = 0; i < WATERFRONT_TRAFFIC_MESH_SLOTS; ++i)
        if (scene->traffic_boats[i].vaoId)
            UnloadMesh(scene->traffic_boats[i]);
    if (scene->lift_span.vaoId)
        UnloadMesh(scene->lift_span);
    for (int i = 0; i < BOAT_SCENE_BERTH_RECIPES; ++i)
        if (scene->harbor_boats[i].vaoId)
            UnloadMesh(scene->harbor_boats[i]);
    if (scene->harbor_pontoon.vaoId)
        UnloadMesh(scene->harbor_pontoon);

    if (scene->harbor_quay.vaoId)
        UnloadMesh(scene->harbor_quay);
    if (scene->harbor_ferry.vaoId)
        UnloadMesh(scene->harbor_ferry);
    if (scene->player_flag.vaoId)
        UnloadMesh(scene->player_flag);
    if (scene->ghost_flag.vaoId)
        UnloadMesh(scene->ghost_flag);
    for (int i = 0; i < WATERFRONT_RIVALS; ++i)
        if (scene->rival_flags[i].vaoId)
            UnloadMesh(scene->rival_flags[i]);
    for (int skin = 0; skin < BOAT_SKIN_COUNT; ++skin)
        if (scene->player_hull[skin].vaoId != 0)
            UnloadMesh(scene->player_hull[skin]);
    for (int skin = 0; skin < BOAT_SKIN_COUNT; ++skin)
        if (scene->player_cabin[skin].vaoId != 0)
            UnloadMesh(scene->player_cabin[skin]);
    for (int skin = 0; skin < BOAT_SKIN_COUNT; ++skin)
        if (scene->player_engine[skin].vaoId != 0)
            UnloadMesh(scene->player_engine[skin]);
    if (scene->plane.vaoId != 0)
        UnloadMesh(scene->plane);
    object_batch_destroy(scene);
    if (scene->bounds_cache) {
        ObjectBoundsCache *cache = scene->bounds_cache;
        free(cache->items);
        free(cache);
        scene->bounds_cache = NULL;
    }
    if (scene->city_material.maps != NULL) {
        scene->city_material.shader.id = rlGetShaderIdDefault();
        UnloadMaterial(scene->city_material);
    }
    if (scene->roof_material.maps != NULL) {
        scene->roof_material.shader.id = rlGetShaderIdDefault();
        UnloadMaterial(scene->roof_material);
    }
    if (scene->life_material.maps != NULL) {
        scene->life_material.shader.id = rlGetShaderIdDefault();
        UnloadMaterial(scene->life_material);
    }
    if (scene->shadow_material.maps != NULL) {
        scene->shadow_material.shader.id = rlGetShaderIdDefault();
        UnloadMaterial(scene->shadow_material);
    }
    if (scene->water_material.maps != NULL) {
        scene->water_material.shader.id = rlGetShaderIdDefault();
        UnloadMaterial(scene->water_material);
    }
    if (scene->sky_mask.id != 0)
        UnloadTexture(scene->sky_mask);
    if (scene->object_wakes.id != 0)
        UnloadTexture(scene->object_wakes);
    if (scene->light_texture.id != 0)
        UnloadTexture(scene->light_texture);
    free(scene->light_clusters);
    free(scene->light_texels);
    MemFree(scene->object_records);
    waterfront_wake_stamp_destroy(&scene->wake_stamp);
    if (scene->nordic_ripples.id)
        UnloadTexture(scene->nordic_ripples);
    waterfront_water_history_destroy(&scene->water_history);
    if (scene->sky_shader.id != 0 && scene->sky_shader.id != rlGetShaderIdDefault()) {
        forget_locations(scene->sky_shader);
        UnloadShader(scene->sky_shader);
    }
    if (scene->roof_texture.id != 0)
        UnloadTexture(scene->roof_texture);
    if (scene->shadow_map.id != 0)
        rlUnloadFramebuffer(scene->shadow_map.id);
    if (scene->far_shadow_map.id != 0)
        rlUnloadFramebuffer(scene->far_shadow_map.id);
    if (scene->scene_depth.id != 0)
        rlUnloadFramebuffer(scene->scene_depth.id);
    if (scene->reflection.id != 0)
        UnloadRenderTexture(scene->reflection);
    if (scene->shader.id != 0 && scene->shader.id != rlGetShaderIdDefault()) {
        forget_locations(scene->shader);
        UnloadShader(scene->shader);
    }
    if (scene->shadow_shader.id != 0 && scene->shadow_shader.id != rlGetShaderIdDefault()) {
        forget_locations(scene->shadow_shader);
        UnloadShader(scene->shadow_shader);
    }
    if (scene->water_shader.id != 0 && scene->water_shader.id != rlGetShaderIdDefault()) {
        forget_locations(scene->water_shader);
        UnloadShader(scene->water_shader);
    }
    *scene = (WaterfrontGpuScene) { 0 };
}
