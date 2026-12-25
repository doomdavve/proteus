#include "render/waterfront_slopes.h"

#include "core/boat_math.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define TREE_SPACING 9.5f // Mean distance between trees where the woods are closed, metres.
#define CLEAR_CELL 4.0f
enum { MOST_TREES = 60000 };

static uint32_t mix(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    return h ^ h >> 16;
}

static float unit(uint32_t *state)
{
    *state = mix(*state + 0x9E3779B9u);
    return (float)(*state >> 8) / 16777216.0f;
}

static float lattice(int x, int z)
{
    return (float)(mix((uint32_t)x * 0x9E3779B1u ^ (uint32_t)z * 0x85EBCA77u) >> 8) / 16777216.0f;
}

static float noise(float x, float z)
{
    float fx = floorf(x), fz = floorf(z);
    int i = (int)fx, j = (int)fz;
    float u = x - fx, v = z - fz;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    float a = lattice(i, j) + (lattice(i + 1, j) - lattice(i, j)) * u;
    float b = lattice(i, j + 1) + (lattice(i + 1, j + 1) - lattice(i, j + 1)) * u;
    return a + (b - a) * v;
}

static float ramp(float low, float high, float x)
{
    float t = fminf(1, fmaxf(0, (x - low) / (high - low)));
    return t * t * (3 - 2 * t);
}

float waterfront_slopes_woods(BoatVec3 p, BoatVec3 n)
{
    float clump = 0.62f * noise(p.x / 105, p.z / 105) + 0.38f * noise(p.x / 31 + 40, p.z / 31);
    // The tree line wanders by some 90 m; the shore stays open for the grass and the boulders.
    float line = 105 + 90 * noise(p.x / 240 + 9, p.z / 240);
    float height = ramp(2.5f, 7, p.y) * (1 - ramp(line, line + 50, p.y));
    return ramp(0.41f, 0.55f, clump) * height * ramp(0.60f, 0.74f, n.y);
}

typedef struct {
    float x0, z0;
    int columns, rows;
    unsigned char *taken;
} Clear;

static void mark(Clear *clear, const BoatVec3 p[3])
{
    const float margin = 5;
    BoatVec3 low = boat_vec3_min(p[0], boat_vec3_min(p[1], p[2]));
    BoatVec3 high = boat_vec3_max(p[0], boat_vec3_max(p[1], p[2]));
    int i0 = (int)fmaxf(0, (low.x - margin - clear->x0) / CLEAR_CELL);
    int j0 = (int)fmaxf(0, (low.z - margin - clear->z0) / CLEAR_CELL);
    int i1 = (int)fminf((float)clear->columns - 1, (high.x + margin - clear->x0) / CLEAR_CELL);
    int j1 = (int)fminf((float)clear->rows - 1, (high.z + margin - clear->z0) / CLEAR_CELL);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i)
            clear->taken[(size_t)j * (size_t)clear->columns + (size_t)i] = 1;
}

static bool taken(const Clear *clear, BoatVec3 p)
{
    int i = (int)((p.x - clear->x0) / CLEAR_CELL), j = (int)((p.z - clear->z0) / CLEAR_CELL);
    return clear->taken[(size_t)j * (size_t)clear->columns + (size_t)i] != 0;
}

static void corners(const Mesh3D *mesh, size_t t, BoatVec3 p[3])
{
    for (int c = 0; c < 3; ++c)
        p[c] = mesh->vertices[mesh->triangles[t].vertices[c]];
}

// Everything after the land is built or boulders: keep the trees off all of it.
static bool clear_init(Clear *clear, const WaterfrontSlopes *s, const Mesh3D *mesh, size_t vertices)
{
    BoatVec3 low = mesh->vertices[0], high = low;
    for (size_t v = 1; v < vertices; ++v) {
        low = boat_vec3_min(low, mesh->vertices[v]);
        high = boat_vec3_max(high, mesh->vertices[v]);
    }
    clear->x0 = low.x;
    clear->z0 = low.z;
    clear->columns = (int)((high.x - low.x) / CLEAR_CELL) + 1;
    clear->rows = (int)((high.z - low.z) / CLEAR_CELL) + 1;
    clear->taken = calloc((size_t)clear->columns * (size_t)clear->rows, 1);
    if (!clear->taken)
        return false;
    for (size_t t = s->end; t < mesh->triangle_count; ++t) {
        BoatVec3 p[3];
        corners(mesh, t, p);
        mark(clear, p);
    }
    return true;
}

static bool plant(WaterfrontSlopes *s, const Mesh3D *mesh, const Clear *clear)
{
    size_t capacity = 0;
    for (size_t t = s->first; t < s->end; ++t) {
        BoatVec3 p[3], n[3];
        corners(mesh, t, p);
        for (int c = 0; c < 3; ++c)
            n[c] = s->normals[mesh->triangles[t].vertices[c]];
        float plan = 0.5f
            * fabsf((p[1].x - p[0].x) * (p[2].z - p[0].z) - (p[2].x - p[0].x) * (p[1].z - p[0].z));
        uint32_t state = mix((uint32_t)(t - s->first) + 22u);
        float wanted = plan / (TREE_SPACING * TREE_SPACING) + unit(&state);
        for (int k = 1; k <= (int)wanted; ++k) {
            float u = unit(&state), v = unit(&state), roll = unit(&state);
            if (u + v > 1) {
                u = 1 - u;
                v = 1 - v;
            }
            BoatVec3 at = boat_vec3_add(p[0],
                boat_vec3_add(boat_vec3_scale(boat_vec3_sub(p[1], p[0]), u),
                    boat_vec3_scale(boat_vec3_sub(p[2], p[0]), v)));
            BoatVec3 up = boat_vec3_add(boat_vec3_scale(n[0], 1 - u - v),
                boat_vec3_add(boat_vec3_scale(n[1], u), boat_vec3_scale(n[2], v)));
            float woods = waterfront_slopes_woods(at, up);
            if (roll >= woods || taken(clear, at) || s->tree_count == MOST_TREES)
                continue;
            if (s->tree_count == capacity) {
                capacity = capacity ? 2 * capacity : 4096;
                WaterfrontTree *grown = realloc(s->trees, capacity * sizeof(*grown));
                if (!grown)
                    return false;
                s->trees = grown;
            }
            // Birches shrink to scrub towards the tree line and at the edge of a wood.
            float height = (4.2f + 4.2f * unit(&state)) * (1 - 0.6f * ramp(50, 190, at.y))
                * (0.65f + 0.35f * woods);
            at.y -= 0.25f;
            s->trees[s->tree_count++] = (WaterfrontTree) { at, height, 0.8f + 0.5f * unit(&state),
                6.2831853f * unit(&state), unit(&state) };
        }
    }
    return true;
}

bool waterfront_slopes_init(WaterfrontSlopes *s, const BoatMapDescription *map, bool ocean)
{
    *s = (WaterfrontSlopes) { 0 };
    if (!ocean || !map || !map->mesh)
        return true;
    const Mesh3D *mesh = map->mesh;
    s->first = boat_map_leading_water(mesh);
    s->end = map->bridge_first_triangle;
    if (s->first >= s->end || s->end > mesh->triangle_count) {
        *s = (WaterfrontSlopes) { 0 };
        return true;
    }
    size_t vertices = 0;
    for (size_t t = 0; t < mesh->triangle_count; ++t)
        for (int c = 0; c < 3; ++c)
            if (mesh->triangles[t].vertices[c] >= vertices)
                vertices = (size_t)mesh->triangles[t].vertices[c] + 1;
    s->normals = calloc(vertices, sizeof(*s->normals));
    Clear clear = { 0 };
    bool ok = s->normals != NULL;
    if (ok) {
        for (size_t t = s->first; t < s->end; ++t) {
            BoatVec3 p[3];
            corners(mesh, t, p);
            BoatVec3 n = boat_vec3_cross(boat_vec3_sub(p[1], p[0]), boat_vec3_sub(p[2], p[0]));
            for (int c = 0; c < 3; ++c) {
                BoatVec3 *sum = &s->normals[mesh->triangles[t].vertices[c]];
                *sum = boat_vec3_add(*sum, n);
            }
        }
        for (size_t v = 0; v < vertices; ++v) {
            float length = boat_vec3_len(s->normals[v]);
            if (length > 1e-6f)
                s->normals[v] = boat_vec3_scale(s->normals[v], 1 / length);
        }
        ok = clear_init(&clear, s, mesh, vertices) && plant(s, mesh, &clear);
    }
    free(clear.taken);
    if (!ok)
        waterfront_slopes_destroy(s);
    return ok;
}

void waterfront_slopes_destroy(WaterfrontSlopes *s)
{
    free(s->normals);
    free(s->trees);
    *s = (WaterfrontSlopes) { 0 };
}
