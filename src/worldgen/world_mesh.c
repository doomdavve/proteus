#include "worldgen/world_mesh.h"

#include "worldgen/mesh_face.h"

#include <stdlib.h>

static size_t find(const WorldMesh *m, SurfacePoint p)
{
    size_t at = (size_t)mesh_hash(p) & m->mask;
    while (m->table[at] && !mesh_same(m->vertices[m->table[at] - 1], p))
        at = (at + 1) & m->mask;
    return at;
}

static bool index_vertices(WorldMesh *m, size_t size)
{
    uint32_t *table = calloc(size, sizeof(*table));
    if (!table)
        return false;
    free(m->table);
    m->table = table;
    m->mask = size - 1;
    for (size_t n = 0; n < m->vertex_count; ++n)
        m->table[find(m, m->vertices[n])] = (uint32_t)n + 1;
    return true;
}

static bool grow(void **at, size_t *room, size_t count, size_t size)
{
    if (count <= *room)
        return true;
    size_t more = count + count / 2;
    void *grown = realloc(*at, more * size);
    if (!grown)
        return false;
    *at = grown;
    *room = more;
    return true;
}

bool world_mesh_start(WorldMesh *m, WaterMesh *cut, SettleColour sea, const SettleColour *land)
{
    *m = (WorldMesh) { .vertices = cut->vertices,
        .faces = cut->faces,
        .vertex_count = cut->vertex_count,
        .face_count = cut->face_count,
        .vertex_room = cut->vertex_count,
        .face_room = cut->face_count };
    cut->vertices = NULL;
    cut->faces = NULL;
    size_t size = 1024;
    while (size < 3 * m->vertex_count)
        size *= 2;
    m->colours = malloc((m->face_count + 1) * sizeof(*m->colours));
    if (!m->colours || !index_vertices(m, size))
        return false;
    for (size_t n = 0; n < m->face_count; ++n)
        m->colours[n] = n < cut->water_count ? sea : land[cut->land[n - cut->water_count]];
    return true;
}

void world_mesh_free(WorldMesh *m)
{
    free(m->vertices);
    free(m->faces);
    free(m->colours);
    free(m->table);
    *m = (WorldMesh) { 0 };
}

void world_mesh_add(WorldMesh *m, SurfaceFace raw, SettleColour colour)
{
    if (m->failed)
        return;
    size_t room = m->face_room, colour_room = m->face_room;
    if (!grow((void **)&m->vertices, &m->vertex_room, m->vertex_count + 3, sizeof(*m->vertices))
        || !grow((void **)&m->faces, &room, m->face_count + 1, sizeof(*m->faces))
        || !grow((void **)&m->colours, &colour_room, m->face_count + 1, sizeof(*m->colours))
        || (2 * (m->vertex_count + 3) > m->mask && !index_vertices(m, 2 * (m->mask + 1)))) {
        m->failed = true;
        return;
    }
    m->face_room = room;
    MeshFace face = mesh_face(raw);
    uint32_t ids[3];
    for (int i = 0; i < 3; ++i) {
        size_t at = find(m, face.p[i]);
        if (!m->table[at]) {
            m->vertices[m->vertex_count++] = face.p[i];
            m->table[at] = (uint32_t)m->vertex_count;
        }
        ids[i] = m->table[at] - 1;
    }
    if (face.solid) {
        memcpy(m->faces[m->face_count], ids, sizeof(ids));
        m->colours[m->face_count++] = colour;
    }
}

size_t world_mesh_remove(WorldMesh *m, const uint8_t *marked, size_t count)
{
    size_t kept = 0;
    for (size_t n = 0; n < m->face_count; ++n) {
        if (n < count && marked[n])
            continue;
        memmove(m->faces[kept], m->faces[n], sizeof(m->faces[n]));
        m->colours[kept++] = m->colours[n];
    }
    size_t removed = m->face_count - kept;
    m->face_count = kept;
    return removed;
}
