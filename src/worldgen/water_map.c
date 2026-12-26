#include "worldgen/water_map.h"

#include "worldgen/cell_index.h"

#include <math.h>
#include <stdlib.h>

enum { CELL = 16, BLOCK = 4 };

typedef struct {
    double ax, az, bx, bz, cx, cz;
    uint32_t body;
} Face;

typedef struct {
    double x, z, dx, dz;
} Segment;

struct WaterMap {
    Face *faces;
    Segment *shore;
    size_t face_count, shore_count;
    CellIndex face_index, shore_index;
};

static int cell(double v) { return (int)floor(v / CELL); }

static int block(double v) { return (int)floor(v / (CELL * BLOCK)); }

static int larger(int a, int b) { return a > b ? a : b; }

static int smaller(int a, int b) { return a < b ? a : b; }

// The point test allows 1e-6 square metres, so a sound face reaches less than 0.1 m past its
// bounds, but a nearly empty one matches all along its line. Neither counts outside the 64 m blocks
// its bounds touch.
static CellRange face_cells(const void *context, size_t n)
{
    const WaterMap *m = context;
    const Face *f = &m->faces[n];
    double x0 = fmin(f->ax, fmin(f->bx, f->cx)), x1 = fmax(f->ax, fmax(f->bx, f->cx));
    double z0 = fmin(f->az, fmin(f->bz, f->cz)), z1 = fmax(f->az, fmax(f->bz, f->cz));
    double twice = (f->bx - f->ax) * (f->cz - f->az) - (f->bz - f->az) * (f->cx - f->ax);
    double pad = fabs(twice) > 1e-3 ? 0.1 : CELL * BLOCK;
    return ((CellRange) { larger(block(x0) * BLOCK, cell(x0 - pad)),
        larger(block(z0) * BLOCK, cell(z0 - pad)),
        smaller(block(x1) * BLOCK + BLOCK - 1, cell(x1 + pad)),
        smaller(block(z1) * BLOCK + BLOCK - 1, cell(z1 + pad)) });
}

static CellRange shore_cells(const void *context, size_t n)
{
    const WaterMap *m = context;
    Segment s = m->shore[n];
    return ((CellRange) { cell(fmin(s.x, s.x + s.dx) - 0.01), cell(fmin(s.z, s.z + s.dz) - 0.01),
        cell(fmax(s.x, s.x + s.dx) + 0.01), cell(fmax(s.z, s.z + s.dz) + 0.01) });
}

static bool copy_mesh(WaterMap *m, const SurfacePoint *vertices, size_t vertex_count,
    const uint32_t (*faces)[3], const uint32_t *body, const uint32_t (*shore)[2])
{
    for (size_t n = 0; n < m->face_count; ++n) {
        const uint32_t *f = faces[n];
        if (f[0] >= vertex_count || f[1] >= vertex_count || f[2] >= vertex_count)
            return false;
        SurfacePoint a = vertices[f[0]], b = vertices[f[1]], c = vertices[f[2]];
        m->faces[n] = (Face) { -a.x, a.z, -b.x, b.z, -c.x, c.z, body[n] };
    }
    for (size_t n = 0; n < m->shore_count; ++n) {
        if (shore[n][0] >= vertex_count || shore[n][1] >= vertex_count)
            return false;
        SurfacePoint a = vertices[shore[n][0]], b = vertices[shore[n][1]];
        m->shore[n] = (Segment) { -a.x, a.z, -b.x - -a.x, b.z - a.z };
    }
    return true;
}

static bool place_cells(WaterMap *m, CellRange *cells)
{
    double x0 = INFINITY, z0 = INFINITY, x1 = -INFINITY, z1 = -INFINITY;
    for (size_t n = 0; n < m->face_count; ++n) {
        const Face *f = &m->faces[n];
        const double x[] = { f->ax, f->bx, f->cx }, z[] = { f->az, f->bz, f->cz };
        for (int i = 0; i < 3; ++i) {
            if (!(fabs(x[i]) <= 1e6 && fabs(z[i]) <= 1e6))
                return false;
            x0 = fmin(x0, x[i]), x1 = fmax(x1, x[i]);
            z0 = fmin(z0, z[i]), z1 = fmax(z1, z[i]);
        }
    }
    // Shore edges are edges of faces, so they lie inside too.
    *cells = (CellRange) { block(x0) * BLOCK, block(z0) * BLOCK, (block(x1) + 1) * BLOCK - 1,
        (block(z1) + 1) * BLOCK - 1 };
    return true;
}

WaterMap *water_map_create(const SurfacePoint *vertices, size_t vertex_count,
    const uint32_t (*faces)[3], const uint32_t *body, size_t count, const uint32_t (*shore)[2],
    size_t shore_count)
{
    if (!count || count > UINT32_MAX || shore_count > UINT32_MAX)
        return NULL;
    WaterMap *m = calloc(1, sizeof(*m));
    if (!m)
        return NULL;
    CellRange cells;
    m->face_count = count;
    m->shore_count = shore_count;
    m->faces = malloc(count * sizeof(*m->faces));
    m->shore = malloc((shore_count + 1) * sizeof(*m->shore));
    if (!m->faces || !m->shore || !copy_mesh(m, vertices, vertex_count, faces, body, shore)
        || !place_cells(m, &cells)
        || !cell_index_create(&m->face_index, cells, count, face_cells, m)
        || !cell_index_create(&m->shore_index, cells, shore_count, shore_cells, m)) {
        water_map_destroy(m);
        return NULL;
    }
    return m;
}

void water_map_destroy(WaterMap *m)
{
    if (!m)
        return;
    free(m->faces);
    free(m->shore);
    cell_index_destroy(&m->face_index);
    cell_index_destroy(&m->shore_index);
    free(m);
}

static bool inside(const Face *f, double x, double z)
{
    double p = (f->bx - f->ax) * (z - f->az) - (f->bz - f->az) * (x - f->ax);
    double q = (f->cx - f->bx) * (z - f->bz) - (f->cz - f->bz) * (x - f->bx);
    double r = (f->ax - f->cx) * (z - f->cz) - (f->az - f->cz) * (x - f->cx);
    return (p >= -1e-6 && q >= -1e-6 && r >= -1e-6) || (p <= 1e-6 && q <= 1e-6 && r <= 1e-6);
}

static bool usable(double x, double z)
{
    return fabs(x) <= 1e7 && fabs(z) <= 1e7; // Not for NaN.
}

int64_t water_map_body(const WaterMap *m, double x, double z)
{
    if (!usable(x, z))
        return -1;
    CellItems items = cell_index_items(&m->face_index, cell(x), cell(z));
    for (size_t n = 0; n < items.count; ++n) {
        const Face *f = &m->faces[items.item[n]];
        if (inside(f, x, z))
            return f->body;
    }
    return -1;
}

double water_map_shore(const WaterMap *m, double x, double z, double limit)
{
    limit = fmin(limit, WATER_MAP_REACH);
    if (!usable(x, z) || !(limit > 0))
        return limit;
    double best = limit * limit;
    CellRange c = cell_index_clip(&m->shore_index,
        (CellRange) { cell(x - limit), cell(z - limit), cell(x + limit), cell(z + limit) });
    for (int j = c.z0; j <= c.z1; ++j) {
        for (int i = c.x0; i <= c.x1; ++i) {
            CellItems items = cell_index_items(&m->shore_index, i, j);
            for (size_t n = 0; n < items.count; ++n) {
                Segment s = m->shore[items.item[n]];
                double ox = x - s.x, oz = z - s.z;
                double t = (ox * s.dx + oz * s.dz) / (s.dx * s.dx + s.dz * s.dz);
                if (t > 0) {
                    t = fmin(t, 1);
                    ox -= t * s.dx;
                    oz -= t * s.dz;
                }
                best = fmin(best, ox * ox + oz * oz);
            }
        }
    }
    return best < limit * limit ? sqrt(best) : limit;
}
