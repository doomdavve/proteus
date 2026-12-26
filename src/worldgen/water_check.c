#include "worldgen/water_check.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t a, b, count, face[2];
} Edge;

typedef struct {
    Edge *edges; // In the order in which the faces name them.
    uint32_t *table; // 1 + edge number, 0 when free.
    size_t count, mask;
} Edges;

static void add_edge(Edges *e, uint32_t a, uint32_t b, uint32_t face)
{
    uint32_t lo = a < b ? a : b, hi = a < b ? b : a;
    uint64_t hash = ((uint64_t)hi << 32 | lo) * UINT64_C(0x9E3779B97F4A7C15);
    size_t at = (hash ^ hash >> 32) & e->mask;
    while (
        e->table[at] && (e->edges[e->table[at] - 1].a != lo || e->edges[e->table[at] - 1].b != hi))
        at = (at + 1) & e->mask;
    if (!e->table[at]) {
        e->edges[e->count] = (Edge) { .a = lo, .b = hi };
        e->table[at] = (uint32_t)++e->count;
    }
    Edge *edge = &e->edges[e->table[at] - 1];
    if (edge->count < 2)
        edge->face[edge->count] = face;
    ++edge->count;
}

static bool find_edges(const uint32_t (*faces)[3], size_t count, Edges *e)
{
    size_t size = 1024;
    while (size < 6 * count)
        size *= 2;
    *e = (Edges) { malloc(3 * count * sizeof(*e->edges)), calloc(size, sizeof(*e->table)), 0,
        size - 1 };
    if (!e->edges || !e->table)
        return false;
    for (size_t n = 0; n < count; ++n)
        for (int i = 0; i < 3; ++i)
            add_edge(e, faces[n][i], faces[n][(i + 1) % 3], (uint32_t)n);
    return true;
}

static double doubled_area(SurfacePoint a, SurfacePoint b, SurfacePoint c)
{
    return (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
}

static WaterFault find_shore(const Edges *e, size_t vertex_count, WaterCheck *check)
{
    for (size_t i = 0; i < e->count; ++i) {
        if (e->edges[i].count > 2) {
            check->vertex = e->edges[i].a;
            check->shared = e->edges[i].count;
            return WATER_CROWDED_EDGE;
        }
    }
    uint32_t *degree = calloc(vertex_count, sizeof(*degree));
    check->shore = malloc((e->count + 1) * sizeof(*check->shore));
    if (!degree || !check->shore) {
        free(degree);
        return WATER_BAD_INPUT;
    }
    for (size_t i = 0; i < e->count; ++i) {
        const Edge *edge = &e->edges[i];
        if (edge->count == 1) {
            uint32_t *shore = check->shore[check->shore_count++];
            ++degree[shore[0] = edge->a];
            ++degree[shore[1] = edge->b];
        }
    }
    // Two shores may touch at a vertex, which then has four edges. An odd number is a gap.
    WaterFault fault = WATER_SOUND;
    for (size_t i = 0; !fault && i < 2 * check->shore_count; ++i) {
        uint32_t v = check->shore[i / 2][i % 2];
        if (degree[v] != 2 && degree[v] != 4) {
            check->vertex = v;
            fault = WATER_OPEN_SHORE;
        }
    }
    free(degree);
    return fault;
}

// The first face of the body that holds N, as far as the edges so far tell.
static uint32_t root(uint32_t *first, uint32_t n)
{
    while (first[n] != n)
        n = first[n] = first[first[n]];
    return n;
}

static bool find_bodies(const Edges *e, size_t count, WaterCheck *check)
{
    uint32_t *first = malloc(count * sizeof(*first));
    check->body = malloc(count * sizeof(*check->body));
    check->body_faces = calloc(count, sizeof(*check->body_faces));
    bool ok = first && check->body && check->body_faces;
    if (ok) {
        for (size_t n = 0; n < count; ++n)
            first[n] = (uint32_t)n;
        for (size_t i = 0; i < e->count; ++i) {
            if (e->edges[i].count != 2)
                continue;
            uint32_t a = root(first, e->edges[i].face[0]), b = root(first, e->edges[i].face[1]);
            first[a > b ? a : b] = a < b ? a : b;
        }
        for (size_t n = 0; n < count; ++n) {
            uint32_t r = root(first, (uint32_t)n);
            check->body[n] = r == n ? (uint32_t)check->body_count++ : check->body[r];
            ++check->body_faces[check->body[n]];
        }
    }
    free(first);
    return ok;
}

WaterFault water_check(const SurfacePoint *vertices, size_t vertex_count,
    const uint32_t (*faces)[3], size_t count, WaterCheck *check)
{
    memset(check, 0, sizeof(*check));
    if (!count || count > UINT32_MAX / 4)
        return WATER_BAD_INPUT;
    for (size_t n = 0; n < count; ++n)
        for (int i = 0; i < 3; ++i)
            if (faces[n][i] >= vertex_count)
                return WATER_BAD_INPUT;
    Edges edges;
    WaterFault fault = find_edges(faces, count, &edges) ? find_shore(&edges, vertex_count, check)
                                                        : WATER_BAD_INPUT;
    for (size_t n = 0; !fault && n < count; ++n) {
        const uint32_t *f = faces[n];
        if (!(doubled_area(vertices[f[0]], vertices[f[1]], vertices[f[2]]) > 1e-7)) {
            check->vertex = f[0];
            fault = WATER_EMPTY_FACE;
        }
    }
    if (!fault && !find_bodies(&edges, count, check))
        fault = WATER_BAD_INPUT;
    free(edges.edges);
    free(edges.table);
    return fault;
}

void water_check_free(WaterCheck *check)
{
    free(check->shore);
    free(check->body);
    free(check->body_faces);
    memset(check, 0, sizeof(*check));
}

static SurfacePoint narrow(SurfacePoint p)
{
    return (SurfacePoint) { (float)p.x, (float)p.y, (float)p.z };
}

size_t water_check_slivers(const SurfacePoint *vertices, const uint32_t (*faces)[3], size_t count,
    double area, bool as_float, uint8_t *sliver)
{
    size_t found = 0;
    for (size_t n = 0; n < count; ++n) {
        SurfacePoint p[3];
        for (int i = 0; i < 3; ++i)
            p[i] = as_float ? narrow(vertices[faces[n][i]]) : vertices[faces[n][i]];
        double twice = doubled_area(p[0], p[1], p[2]);
        // Far from the origin a thin face may turn over in 32 bits.
        sliver[n] = fabs(twice) < 2 * area || (as_float && twice <= 1e-7);
        found += sliver[n];
    }
    return found;
}
