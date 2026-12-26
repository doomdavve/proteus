#include "worldgen/water_map.h"

#include <math.h>
#include <stdlib.h>

enum { CELL = 16, BLOCK = 4, CELL_LIMIT = 1 << 24 };

typedef struct {
    double ax, az, bx, bz, cx, cz;
    uint32_t body;
} Face;

typedef struct {
    double x, z, dx, dz;
} Segment;

typedef struct {
    int x0, z0, x1, z1;
} Cells;

// For each cell the items that reach it, in their own order.
typedef struct {
    size_t *first;
    uint32_t *item;
} Index;

struct WaterMap {
    Face *faces;
    Segment *shore;
    size_t face_count, shore_count;
    int x0, z0, columns, rows;
    Index face_index, shore_index;
};

typedef Cells (*Reach)(const WaterMap *map, size_t n);

static int cell(double v) { return (int)floor(v / CELL); }

static int block(double v) { return (int)floor(v / (CELL * BLOCK)); }

static int larger(int a, int b) { return a > b ? a : b; }

static int smaller(int a, int b) { return a < b ? a : b; }

static Cells clip(const WaterMap *m, Cells c)
{
    return (Cells) { larger(c.x0 - m->x0, 0), larger(c.z0 - m->z0, 0),
        smaller(c.x1 - m->x0, m->columns - 1), smaller(c.z1 - m->z0, m->rows - 1) };
}

// The point test allows 1e-6 square metres, so a sound face reaches less than 0.1 m past its
// bounds, but a nearly empty one matches all along its line. Neither counts outside the 64 m blocks
// its bounds touch.
static Cells face_cells(const WaterMap *m, size_t n)
{
    const Face *f = &m->faces[n];
    double x0 = fmin(f->ax, fmin(f->bx, f->cx)), x1 = fmax(f->ax, fmax(f->bx, f->cx));
    double z0 = fmin(f->az, fmin(f->bz, f->cz)), z1 = fmax(f->az, fmax(f->bz, f->cz));
    double twice = (f->bx - f->ax) * (f->cz - f->az) - (f->bz - f->az) * (f->cx - f->ax);
    double pad = fabs(twice) > 1e-3 ? 0.1 : CELL * BLOCK;
    return clip(m,
        (Cells) { larger(block(x0) * BLOCK, cell(x0 - pad)),
            larger(block(z0) * BLOCK, cell(z0 - pad)),
            smaller(block(x1) * BLOCK + BLOCK - 1, cell(x1 + pad)),
            smaller(block(z1) * BLOCK + BLOCK - 1, cell(z1 + pad)) });
}

static Cells shore_cells(const WaterMap *m, size_t n)
{
    Segment s = m->shore[n];
    return clip(m,
        (Cells) { cell(fmin(s.x, s.x + s.dx) - 0.01), cell(fmin(s.z, s.z + s.dz) - 0.01),
            cell(fmax(s.x, s.x + s.dx) + 0.01), cell(fmax(s.z, s.z + s.dz) + 0.01) });
}

static bool build_index(const WaterMap *m, size_t count, Reach reach, Index *index)
{
    size_t cells = (size_t)m->columns * m->rows;
    index->first = calloc(cells + 2, sizeof(*index->first));
    if (!index->first)
        return false;
    // Count two places ahead, so that filling leaves the starts in place.
    size_t *next = index->first + 1;
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t n = 0; n < count; ++n) {
            Cells c = reach(m, n);
            for (int j = c.z0; j <= c.z1; ++j) {
                for (int i = c.x0; i <= c.x1; ++i) {
                    size_t at = (size_t)j * m->columns + i;
                    if (pass)
                        index->item[next[at]++] = (uint32_t)n;
                    else
                        ++next[at + 1];
                }
            }
        }
        if (!pass) {
            for (size_t at = 0; at < cells; ++at)
                next[at + 1] += next[at];
            index->item = malloc((next[cells] + 1) * sizeof(*index->item));
            if (!index->item)
                return false;
        }
    }
    return true;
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

static bool place_cells(WaterMap *m)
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
    m->x0 = block(x0) * BLOCK, m->z0 = block(z0) * BLOCK;
    m->columns = (block(x1) + 1) * BLOCK - m->x0;
    m->rows = (block(z1) + 1) * BLOCK - m->z0;
    return (int64_t)m->columns * m->rows <= CELL_LIMIT;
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
    m->face_count = count;
    m->shore_count = shore_count;
    m->faces = malloc(count * sizeof(*m->faces));
    m->shore = malloc((shore_count + 1) * sizeof(*m->shore));
    if (!m->faces || !m->shore || !copy_mesh(m, vertices, vertex_count, faces, body, shore)
        || !place_cells(m) || !build_index(m, count, face_cells, &m->face_index)
        || !build_index(m, shore_count, shore_cells, &m->shore_index)) {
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
    free(m->face_index.first);
    free(m->face_index.item);
    free(m->shore_index.first);
    free(m->shore_index.item);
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
    int i = cell(x) - m->x0, j = cell(z) - m->z0;
    if (i < 0 || j < 0 || i >= m->columns || j >= m->rows)
        return -1;
    size_t at = (size_t)j * m->columns + i;
    for (size_t n = m->face_index.first[at]; n < m->face_index.first[at + 1]; ++n) {
        const Face *f = &m->faces[m->face_index.item[n]];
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
    Cells c
        = clip(m, (Cells) { cell(x - limit), cell(z - limit), cell(x + limit), cell(z + limit) });
    for (int j = c.z0; j <= c.z1; ++j) {
        for (int i = c.x0; i <= c.x1; ++i) {
            size_t at = (size_t)j * m->columns + i;
            for (size_t n = m->shore_index.first[at]; n < m->shore_index.first[at + 1]; ++n) {
                Segment s = m->shore[m->shore_index.item[n]];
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
