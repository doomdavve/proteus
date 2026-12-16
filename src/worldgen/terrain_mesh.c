#include "worldgen/terrain_mesh.h"

#include <limits.h>
#include <string.h>

enum {
    SIDE = TERRAIN_PATCH_SIDE,
    COUNT = TERRAIN_PATCH_COUNT,
    CELL = 16,
    BORDER = SIDE / 2 * CELL
};

// Match only exact lattice points. The mesh reflects simulation X.
static int sample_index(const TerrainField *field, BoatVec3 point)
{
    double i = (field->origin_x + (double)point.x) / CELL;
    double j = (field->origin_z - (double)point.z) / CELL;
    if (!(i >= 0 && i < SIDE && j >= 0 && j < SIDE) || i != (int)i || j != (int)j)
        return -1;
    return (int)j * SIDE + (int)i;
}

// Python's round uses the even neighbour on exact ties. A positive float32
// mountain height times either scale is exact in double.
static unsigned rounded(double value)
{
    unsigned n = (unsigned)value;
    double fraction = value - n;
    return n + (fraction > 0.5 || (fraction == 0.5 && (n & 1)));
}

static float mesh_height(float height) { return (float)(rounded(height * 10000.0) / 10000.0); }

static bool recover(const TerrainMesh *mesh, const TerrainField *field, TerrainMeshScratch *work)
{
    memset(work->baseline, 0, sizeof(work->baseline));
    for (size_t t = mesh->water_count; t < mesh->bridge_first; ++t) {
        for (int c = 0; c < 3; ++c) {
            unsigned id = mesh->triangles[t].vertices[c];
            if (id >= mesh->vertex_count)
                return false;
            BoatVec3 p = mesh->vertices[id];
            int k = sample_index(field, p);
            if (k < 0 || !field->writable[k])
                continue;
            if (!(p.y > 0) || (work->baseline[k] && work->vertex[k] != id))
                return false;
            work->baseline[k] = p.y;
            work->vertex[k] = id;
        }
    }
    for (int k = 0; k < COUNT; ++k)
        if (field->writable[k] > 1 || (field->writable[k] && !work->baseline[k]))
            return false;
    return true;
}

// Stage every incident face, including those with only one raised corner.
// Complete all fallible work before publishing any change to the pack.
static bool stage_faces(
    const TerrainMesh *mesh, const TerrainField *field, TerrainMeshScratch *work)
{
    work->face_count = 0;
    for (size_t t = 0; t < mesh->triangle_count; ++t) {
        bool touched = false;
        float xyz[9];
        for (int c = 0; c < 3; ++c) {
            unsigned id = mesh->triangles[t].vertices[c];
            if (id >= mesh->vertex_count)
                return false;
            BoatVec3 p = mesh->vertices[id];
            int k = sample_index(field, p);
            if (k >= 0 && work->output[k] > work->baseline[k] && work->vertex[k] == id) {
                p.y = mesh_height(work->output[k]);
                touched = true;
            }
            xyz[c * 3] = p.x;
            xyz[c * 3 + 1] = p.y;
            xyz[c * 3 + 2] = p.z;
        }
        if (!touched)
            continue;
        size_t f = work->face_count;
        if (t < mesh->water_count || t >= mesh->bridge_first || f >= TERRAIN_PATCH_FACES
            || !terrain_mountain_color(TERRAIN_VERSION, xyz, work->faces[f].rgb))
            return false;
        work->faces[f].index = (unsigned)t;
        ++work->face_count;
    }
    return true;
}

// Each 32 m ground maximum includes the nine samples within 16 m on both
// axes. Raising one can only increase the stored maximum. Use the field
// height here, before decimal rounding for the mesh.
static void raise_ground(const TerrainMesh *mesh, int x, int z, float height)
{
    unsigned cm = rounded(height * 100.0);
    int dx = x - (int)mesh->x0, dz = z - (int)mesh->z0;
    // ceil((d - 16) / 32) through floor((d + 16) / 32).
    for (int j = (dz + CELL - 1) / 32; j <= (dz + CELL) / 32; ++j) {
        for (int i = (dx + CELL - 1) / 32; i <= (dx + CELL) / 32; ++i) {
            size_t k = (size_t)j * mesh->columns + i;
            if (mesh->ground[k] < cm)
                mesh->ground[k] = (unsigned short)cm;
        }
    }
}

// Keep the pack limits on coordinates and sample counts. Requiring the
// entire patch also bounds the indices of every affected ground maximum.
static bool covered(int centre, float origin, int count)
{
    return centre >= -20000 && centre <= 20000 && centre % CELL == 0 && origin >= -20000
        && origin <= centre - BORDER && origin == (int)origin && (int)origin % CELL == 0
        && count >= 2 && count <= 1250 && (int)origin + 32 * (count - 1) >= centre + BORDER;
}

bool terrain_mesh_apply(
    const TerrainMesh *mesh, const TerrainPatch *patch, TerrainMeshScratch *work)
{
    if (!mesh || !patch || !work || !mesh->vertices || !mesh->triangles || !mesh->ground
        || mesh->triangle_count > UINT_MAX || mesh->water_count >= mesh->bridge_first
        || mesh->bridge_first > mesh->triangle_count || mesh->step != 32
        || !covered(patch->mountain.x, mesh->x0, mesh->columns)
        || !covered(patch->mountain.z, mesh->z0, mesh->rows) || patch->mountain.radius != 400
        || !patch->writable[COUNT / 2])
        return false;

    TerrainField field = { SIDE, SIDE, patch->mountain.x + BORDER, patch->mountain.z + BORDER,
        -CELL, -CELL, work->baseline, COUNT, patch->writable, COUNT, work->output, COUNT };
    if (!recover(mesh, &field, work) || !terrain_mountain(&field, patch->seed, patch->mountain)
        || !stage_faces(mesh, &field, work))
        return false;

    for (int k = 0; k < COUNT; ++k) {
        if (work->output[k] <= work->baseline[k])
            continue;
        mesh->vertices[work->vertex[k]].y = mesh_height(work->output[k]);
        raise_ground(mesh, field.origin_x - k % SIDE * CELL, field.origin_z - k / SIDE * CELL,
            work->output[k]);
    }
    for (size_t f = 0; f < work->face_count; ++f) {
        BoatColor *color = &mesh->triangles[work->faces[f].index].color;
        const uint8_t *rgb = work->faces[f].rgb;
        *color = (BoatColor) { rgb[0], rgb[1], rgb[2], color->a };
    }
    return true;
}
