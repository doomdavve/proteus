#include "worldgen/terrain_mesh.h"

#include <limits.h>
#include <string.h>

enum {
    SIDE = TERRAIN_PATCH_SIDE,
    COUNT = TERRAIN_PATCH_COUNT,
    CELL = TERRAIN_RANGE_STEP,
    BORDER = SIDE / 2 * CELL
};

// Match only exact lattice points. The mesh reflects simulation X.
static int sample_index(const TerrainField *field, BoatVec3 point)
{
    double i = (-(double)point.x - field->origin_x) / field->step_x;
    double j = ((double)point.z - field->origin_z) / field->step_z;
    if (!(i >= 0 && i < field->width && j >= 0 && j < field->height) || i != (int)i || j != (int)j)
        return -1;
    return (int)j * (int)field->width + (int)i;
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

static bool recover(
    const TerrainMesh *mesh, const TerrainField *field, unsigned *vertex, float *baseline)
{
    size_t count = field->width * field->height;
    memset(baseline, 0, count * sizeof(*baseline));
    for (size_t t = mesh->water_count; t < mesh->bridge_first; ++t) {
        for (int c = 0; c < 3; ++c) {
            unsigned id = mesh->triangles[t].vertices[c];
            if (id >= mesh->vertex_count)
                return false;
            BoatVec3 p = mesh->vertices[id];
            int k = sample_index(field, p);
            if (k < 0 || !field->writable[k])
                continue;
            if (!(p.y > 0) || (baseline[k] && vertex[k] != id))
                return false;
            baseline[k] = p.y;
            vertex[k] = id;
        }
    }
    for (size_t k = 0; k < count; ++k)
        if (field->writable[k] > 1 || (field->writable[k] && !baseline[k]))
            return false;
    return true;
}

typedef struct {
    unsigned *vertex;
    TerrainFaceChange *faces;
    size_t capacity, count;
} Changes;

// Stage every incident face, including those with only one raised corner.
// Complete all fallible work before publishing any change to the pack.
static bool stage_faces(
    const TerrainMesh *mesh, const TerrainField *field, uint32_t version, Changes *work)
{
    for (size_t t = 0; t < mesh->triangle_count; ++t) {
        bool touched = false;
        float xyz[9];
        for (int c = 0; c < 3; ++c) {
            unsigned id = mesh->triangles[t].vertices[c];
            if (id >= mesh->vertex_count)
                return false;
            BoatVec3 p = mesh->vertices[id];
            int k = sample_index(field, p);
            if (k >= 0 && field->output[k] > field->baseline[k] && work->vertex[k] == id) {
                p.y = mesh_height(field->output[k]);
                touched = true;
            }
            xyz[c * 3] = p.x;
            xyz[c * 3 + 1] = p.y;
            xyz[c * 3 + 2] = p.z;
        }
        if (!touched)
            continue;
        size_t f = work->count;
        if (t < mesh->water_count || t >= mesh->bridge_first || f >= work->capacity)
            return false;
        uint8_t *rgb = work->faces[f].rgb;
        bool ok = version == TERRAIN_RANGE_VERSION ? terrain_range_color(version, xyz, rgb)
                                                   : terrain_mountain_color(version, xyz, rgb);
        if (!ok)
            return false;
        work->faces[f].index = (unsigned)t;
        ++work->count;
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

static bool range_origin(float origin)
{
    return origin >= -20000 && origin <= 20000 && origin == (int)origin && (int)origin % CELL == 0;
}

static bool valid_mesh(const TerrainMesh *mesh)
{
    return mesh && mesh->vertices && mesh->triangles && mesh->ground
        && mesh->triangle_count <= UINT_MAX && mesh->water_count < mesh->bridge_first
        && mesh->bridge_first <= mesh->triangle_count && mesh->step == 32;
}

static void publish(const TerrainMesh *mesh, const TerrainField *field, const Changes *work)
{
    int width = (int)field->width;
    for (int k = 0; k < width * (int)field->height; ++k) {
        if (field->output[k] <= field->baseline[k])
            continue;
        mesh->vertices[work->vertex[k]].y = mesh_height(field->output[k]);
        raise_ground(mesh, field->origin_x + k % width * field->step_x,
            field->origin_z + k / width * field->step_z, field->output[k]);
    }
    for (size_t f = 0; f < work->count; ++f) {
        BoatColor *color = &mesh->triangles[work->faces[f].index].color;
        const uint8_t *rgb = work->faces[f].rgb;
        *color = (BoatColor) { rgb[0], rgb[1], rgb[2], color->a };
    }
}

bool terrain_mesh_apply(
    const TerrainMesh *mesh, const TerrainPatch *patch, TerrainMeshScratch *work)
{
    if (!valid_mesh(mesh) || !patch || !work || !covered(patch->mountain.x, mesh->x0, mesh->columns)
        || !covered(patch->mountain.z, mesh->z0, mesh->rows) || patch->mountain.radius != 400
        || !patch->writable[COUNT / 2])
        return false;

    TerrainField field = { SIDE, SIDE, patch->mountain.x + BORDER, patch->mountain.z + BORDER,
        -CELL, -CELL, work->baseline, COUNT, patch->writable, COUNT, work->output, COUNT };
    Changes changes = { work->vertex, work->faces, TERRAIN_PATCH_FACES, 0 };
    if (!recover(mesh, &field, work->vertex, work->baseline)
        || !terrain_mountain(&field, patch->seed, patch->mountain)
        || !stage_faces(mesh, &field, patch->seed.version, &changes))
        return false;
    publish(mesh, &field, &changes);
    work->face_count = changes.count;
    return true;
}

bool terrain_mesh_apply_range(
    const TerrainMesh *mesh, const TerrainRange *range, TerrainRangeScratch *work)
{
    // Ground samples coincide with alternate grid points, including both ends.
    enum { GROUND = (TERRAIN_RANGE_SIDE + 1) / 2 };
    if (!valid_mesh(mesh) || !range || !work || mesh->columns != GROUND || mesh->rows != GROUND
        || !range_origin(mesh->x0) || !range_origin(mesh->z0))
        return false;

    TerrainField field = { TERRAIN_RANGE_SIDE, TERRAIN_RANGE_SIDE, (int)mesh->x0, (int)mesh->z0,
        CELL, CELL, work->baseline, TERRAIN_RANGE_COUNT, range->writable, TERRAIN_RANGE_COUNT,
        work->output, TERRAIN_RANGE_COUNT };
    Changes changes = { work->vertex, work->faces, TERRAIN_RANGE_FACES, 0 };
    if (!recover(mesh, &field, work->vertex, work->baseline)
        || !terrain_range(&field, range->seed, range->shape)
        || !stage_faces(mesh, &field, range->seed.version, &changes))
        return false;
    publish(mesh, &field, &changes);
    work->face_count = changes.count;
    return true;
}
