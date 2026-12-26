#include "worldgen/land_map.h"

#include "worldgen/cell_index.h"

#include <math.h>
#include <stdlib.h>

enum { CELL = 32 };

struct LandMap {
    CellIndex index;
    SurfaceFace faces[];
};

static int cell(double v) { return (int)floor(v / CELL); }

static CellRange cells(double x0, double z0, double x1, double z1)
{
    return (CellRange) { cell(fmin(x0, x1)), cell(fmin(z0, z1)), cell(fmax(x0, x1)),
        cell(fmax(z0, z1)) };
}

static CellRange join(CellRange a, CellRange b)
{
    return (CellRange) { a.x0 < b.x0 ? a.x0 : b.x0, a.z0 < b.z0 ? a.z0 : b.z0,
        a.x1 > b.x1 ? a.x1 : b.x1, a.z1 > b.z1 ? a.z1 : b.z1 };
}

static CellRange face_cells(const void *context, size_t n)
{
    const SurfacePoint *p = ((const LandMap *)context)->faces[n].p;
    return join(cells(p[0].x, p[0].z, p[1].x, p[1].z), cells(p[1].x, p[1].z, p[2].x, p[2].z));
}

// Not for NaN. The bound keeps the cells in range of an int.
static bool usable(double x, double z) { return fabs(x) <= 1e6 && fabs(z) <= 1e6; }

LandMap *land_map_create(
    const SurfacePoint *vertices, size_t vertex_count, const uint32_t (*faces)[3], size_t count)
{
    if (!count || count > UINT32_MAX)
        return NULL;
    LandMap *m = calloc(1, sizeof(*m) + count * sizeof(*m->faces));
    if (!m)
        return NULL;
    CellRange all = { 0 };
    for (size_t n = 0; n < count; ++n) {
        for (int i = 0; i < 3; ++i) {
            uint32_t v = faces[n][i];
            if (v >= vertex_count || !usable(vertices[v].x, vertices[v].z)) {
                free(m);
                return NULL;
            }
            m->faces[n].p[i] = (SurfacePoint) { -vertices[v].x, vertices[v].y, vertices[v].z };
        }
        all = n ? join(all, face_cells(m, n)) : face_cells(m, n);
    }
    if (!cell_index_create(&m->index, all, count, face_cells, m)) {
        land_map_destroy(m);
        return NULL;
    }
    return m;
}

void land_map_destroy(LandMap *m)
{
    if (!m)
        return;
    cell_index_destroy(&m->index);
    free(m);
}

double land_map_height(const LandMap *m, double x, double z)
{
    if (!usable(x, z))
        return NAN;
    CellItems items = cell_index_items(&m->index, cell(x), cell(z));
    for (size_t n = 0; n < items.count; ++n) {
        const SurfacePoint *p = m->faces[items.item[n]].p, a = p[0], b = p[1], c = p[2];
        double area = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
        if (fabs(area) < 1e-9)
            continue;
        double u = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / area;
        double v = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / area;
        if (u >= -1e-6 && v >= -1e-6 && 1 - u - v >= -1e-6)
            return u * a.y + v * b.y + (1 - u - v) * c.y;
    }
    return NAN;
}

size_t land_map_crossings(
    const LandMap *m, AtlasPoint a, AtlasPoint b, double *shares, size_t limit)
{
    if (!usable(a.x, a.z) || !usable(b.x, b.z))
        return 0;
    double dx = b.x - a.x, dz = b.z - a.z;
    size_t count = 0;
    CellRange r = cell_index_clip(&m->index, cells(a.x, a.z, b.x, b.z));
    for (int j = r.z0; j <= r.z1; ++j) {
        for (int i = r.x0; i <= r.x1; ++i) {
            CellItems items = cell_index_items(&m->index, i, j);
            for (size_t n = 0; n < 3 * items.count; ++n) {
                const SurfacePoint *f = m->faces[items.item[n / 3]].p;
                SurfacePoint p = f[n % 3], q = f[(n + 1) % 3];
                double ex = q.x - p.x, ez = q.z - p.z, cross = dx * ez - dz * ex;
                if (fabs(cross) < 1e-9)
                    continue;
                double px = p.x - a.x, pz = p.z - a.z;
                double t = (px * ez - pz * ex) / cross, u = (px * dz - pz * dx) / cross;
                if (t > 0 && t < 1 && u >= -1e-6 && u <= 1 + 1e-6) {
                    if (count < limit)
                        shares[count] = t;
                    ++count;
                }
            }
        }
    }
    return count;
}
