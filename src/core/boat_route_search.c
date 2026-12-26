#include "core/boat_route_search.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// The bake writes routes into checked-in packs, so an answer may not depend on the platform or on
// earlier questions: ties are broken by index and distances use sqrt, which IEEE 754 defines
// exactly, rather than hypot.

#define CELL 8.0 // Clearance grid.
#define BUCKET 16.0 // Index of the shore edges and water triangles.
#define STEP BOAT_ROUTE_SEARCH_STEP
#define EDGE 40.0 // The lattice keeps this far inside the bounds.
#define DIAGONAL 1.4142
#define WEIGHT 1.35 // Of the distance to the goal; over 1 trades a little length for speed.
#define APRON_CLEAR 4.0
#define AVOID 24.0
#define SAMPLE 6.0
#define SIDE_MAX 65536.0 // Metres.
#define UNKNOWN (-2.0)

enum { PAGE = 16, LATTICES = 4 };

typedef struct {
    unsigned *first; // One more than there are buckets.
    unsigned *items;
} Index;

typedef struct {
    double clearance;
    uint8_t *open; // NULL while unused.
} Lattice;

typedef struct {
    double cost;
    unsigned cell;
} Entry;

struct BoatRouteChart {
    double x0, z0;
    int nx, nz; // Clearance cells.
    double *grid; // Metres to shore, from below; -1 outside the body of water.
    int bx, bz, bcolumns, brows; // First bucket and their number.
    BoatRoutePoint (*shore)[2], (*water)[3];
    size_t shore_count, water_count;
    Index shore_index, water_index;
    double **pages; // Exact shore distances at whole metres, found on demand.
    int page_x, page_z, page_columns, page_rows; // First metre and number of pages.
    int columns, rows; // Search lattice.
    Lattice lattices[LATTICES];
    int next_lattice;
    uint8_t *cells; // Scratch of one search from here on, by lattice index.
    double *best;
    unsigned *came;
    Entry *queue;
    size_t queue_count, queue_capacity;
};

static double distance(double dx, double dz) { return sqrt(dx * dx + dz * dz); }

static double least(double a, double b) { return a < b ? a : b; }

static double most(double a, double b) { return a > b ? a : b; }

static int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static size_t lattice_size(const BoatRouteChart *c)
{
    return (size_t)(c->columns + 2) * (size_t)(c->rows + 2);
}

// --- Index ------------------------------------------------------------------------------------
typedef struct {
    int x0, z0, x1, z1;
} Range;

static int bucket(double v) { return (int)floor(v / BUCKET); }

static Range shore_range(const BoatRouteChart *c, size_t n)
{
    const BoatRoutePoint *p = c->shore[n];
    return (Range) { bucket(least(p[0].x, p[1].x)), bucket(least(p[0].z, p[1].z)),
        bucket(most(p[0].x, p[1].x)), bucket(most(p[0].z, p[1].z)) };
}

// The water test allows 1e-6 square metres. A sound triangle then reaches under 0.1 m beyond its
// bounds, but a near-empty sliver matches anywhere along its line, so it is kept to the 64 m
// squares its bounds touch. The bake's own water test (AtlasWorld.water_cells) has the same rule.
static Range water_range(const BoatRouteChart *c, size_t n)
{
    const BoatRoutePoint *p = c->water[n];
    double x0 = least(least(p[0].x, p[1].x), p[2].x), x1 = most(most(p[0].x, p[1].x), p[2].x);
    double z0 = least(least(p[0].z, p[1].z), p[2].z), z1 = most(most(p[0].z, p[1].z), p[2].z);
    double area = (p[1].x - p[0].x) * (p[2].z - p[0].z) - (p[1].z - p[0].z) * (p[2].x - p[0].x);
    double pad = fabs(area) > 1e-3 ? 0.1 : 64.0;
    Range r = { (int)floor(x0 / 64) * 4, (int)floor(z0 / 64) * 4, (int)floor(x1 / 64) * 4 + 3,
        (int)floor(z1 / 64) * 4 + 3 };
    int near_x0 = bucket(x0 - pad), near_z0 = bucket(z0 - pad);
    int near_x1 = bucket(x1 + pad), near_z1 = bucket(z1 + pad);
    r.x0 = r.x0 > near_x0 ? r.x0 : near_x0;
    r.z0 = r.z0 > near_z0 ? r.z0 : near_z0;
    r.x1 = r.x1 < near_x1 ? r.x1 : near_x1;
    r.z1 = r.z1 < near_z1 ? r.z1 : near_z1;
    return r;
}

static bool build_index(const BoatRouteChart *c, Index *index, size_t count,
    Range (*range)(const BoatRouteChart *, size_t))
{
    size_t buckets = (size_t)c->bcolumns * (size_t)c->brows;
    index->first = calloc(buckets + 2, sizeof(*index->first));
    if (!index->first)
        return false;
    // Counts go two places up, so that filling leaves FIRST at the start of each bucket's items.
    for (int fill = 0; fill < 2; ++fill) {
        for (size_t n = 0; n < count; ++n) {
            Range r = range(c, n);
            // What lies beyond the bounds is listed at their edge.
            int x0 = clamp(r.x0 - c->bx, 0, c->bcolumns - 1);
            int x1 = clamp(r.x1 - c->bx, 0, c->bcolumns - 1);
            int z0 = clamp(r.z0 - c->bz, 0, c->brows - 1);
            int z1 = clamp(r.z1 - c->bz, 0, c->brows - 1);
            for (int z = z0; z <= z1; ++z)
                for (int x = x0; x <= x1; ++x) {
                    size_t b = (size_t)z * (size_t)c->bcolumns + (size_t)x;
                    if (fill)
                        index->items[index->first[b + 1]++] = (unsigned)n;
                    else
                        ++index->first[b + 2];
                }
        }
        if (fill)
            break;
        for (size_t b = 2; b < buckets + 2; ++b)
            index->first[b] += index->first[b - 1];
        index->items = malloc(((size_t)index->first[buckets + 1] + 1) * sizeof(*index->items));
        if (!index->items)
            return false;
    }
    return true;
}

// --- Clearance ----------------------------------------------------------------------------------
static bool is_water(const BoatRouteChart *c, double x, double z)
{
    int bx = clamp(bucket(x) - c->bx, 0, c->bcolumns - 1);
    int bz = clamp(bucket(z) - c->bz, 0, c->brows - 1);
    size_t b = (size_t)bz * (size_t)c->bcolumns + (size_t)bx;
    for (unsigned k = c->water_index.first[b]; k < c->water_index.first[b + 1]; ++k) {
        const BoatRoutePoint *t = c->water[c->water_index.items[k]];
        double side[3];
        for (int i = 0; i < 3; ++i) {
            BoatRoutePoint p = t[i], q = t[(i + 1) % 3];
            side[i] = (q.x - p.x) * (z - p.z) - (q.z - p.z) * (x - p.x);
        }
        if ((side[0] >= -1e-6 && side[1] >= -1e-6 && side[2] >= -1e-6)
            || (side[0] <= 1e-6 && side[1] <= 1e-6 && side[2] <= 1e-6))
            return true;
    }
    return false;
}

// Square of the distance to the edge S.
static double edge_square(const BoatRoutePoint *s, double x, double z)
{
    double dx = s[1].x - s[0].x, dz = s[1].z - s[0].z;
    double ox = x - s[0].x, oz = z - s[0].z, length = dx * dx + dz * dz;
    double t = length > 0 ? (ox * dx + oz * dz) / length : 0;
    if (t > 0) {
        t = least(t, 1);
        ox -= t * dx;
        oz -= t * dz;
    }
    return ox * ox + oz * oz;
}

static double shore_distance(const BoatRouteChart *c, double x, double z)
{
    double best = BOAT_ROUTE_SEARCH_CLEAR_MAX * BOAT_ROUTE_SEARCH_CLEAR_MAX;
    int cx = clamp(bucket(x) - c->bx, 0, c->bcolumns - 1);
    int cz = clamp(bucket(z) - c->bz, 0, c->brows - 1);
    // Rings of buckets outwards; what ring R holds is at least (R - 1) buckets away.
    for (int r = 0;; ++r) {
        double nearest = (r - 1) * BUCKET;
        if (r > 1 && nearest * nearest >= best)
            return sqrt(best);
        for (int bz = cz - r; bz <= cz + r; ++bz) {
            if (bz < 0 || bz >= c->brows)
                continue;
            int stride = bz == cz - r || bz == cz + r || r == 0 ? 1 : 2 * r;
            for (int bx = cx - r; bx <= cx + r; bx += stride) {
                if (bx < 0 || bx >= c->bcolumns)
                    continue;
                size_t b = (size_t)bz * (size_t)c->bcolumns + (size_t)bx;
                for (unsigned k = c->shore_index.first[b]; k < c->shore_index.first[b + 1]; ++k) {
                    const BoatRoutePoint *s = c->shore[c->shore_index.items[k]];
                    best = least(best, edge_square(s, x, z));
                }
            }
        }
    }
}

// Metres to the shore at a whole-metre point near it, or -1 on land.
static double exact(BoatRouteChart *c, double x, double z)
{
    int ix = (int)x - c->page_x, iz = (int)z - c->page_z;
    double **page = &c->pages[(size_t)(iz / PAGE) * (size_t)c->page_columns + (size_t)(ix / PAGE)];
    if (!*page && (*page = malloc(PAGE * PAGE * sizeof(**page))))
        for (int i = 0; i < PAGE * PAGE; ++i)
            (*page)[i] = UNKNOWN;
    double *slot = *page ? &(*page)[iz % PAGE * PAGE + ix % PAGE] : NULL;
    if (slot && *slot != UNKNOWN)
        return *slot;
    double metres = is_water(c, x, z) ? shore_distance(c, x, z) : -1;
    if (slot)
        *slot = metres;
    return metres;
}

double boat_route_chart_clear(BoatRouteChart *c, double x, double z)
{
    double u = (x - c->x0) / CELL, v = (z - c->z0) / CELL;
    if (!(u > -1 && u < c->nx && v > -1 && v < c->nz))
        return -1;
    double metres = c->grid[(size_t)(int)v * (size_t)c->nx + (size_t)(int)u];
    if (metres < 0)
        return -1;
    // The grid is good enough far from shore. Near it, the distance from the nearest whole metre
    // counts, less the 0.7 m that point can be away.
    if (metres > 48)
        return least(metres - 11, BOAT_ROUTE_SEARCH_CLEAR_MAX);
    metres = exact(c, rint(x), rint(z));
    return metres >= 0 ? metres - 0.7 : -1;
}

bool boat_route_chart_afloat(const BoatRouteChart *c, double x, double z, double clearance)
{
    if (!(fabs(x) <= 1e7 && fabs(z) <= 1e7) || !is_water(c, x, z))
        return false;
    int x0 = clamp(bucket(x - clearance) - c->bx, 0, c->bcolumns - 1);
    int x1 = clamp(bucket(x + clearance) - c->bx, 0, c->bcolumns - 1);
    int z0 = clamp(bucket(z - clearance) - c->bz, 0, c->brows - 1);
    int z1 = clamp(bucket(z + clearance) - c->bz, 0, c->brows - 1);
    for (int bz = z0; bz <= z1; ++bz)
        for (int bx = x0; bx <= x1; ++bx) {
            size_t b = (size_t)bz * (size_t)c->bcolumns + (size_t)bx;
            for (unsigned k = c->shore_index.first[b]; k < c->shore_index.first[b + 1]; ++k)
                if (sqrt(edge_square(c->shore[c->shore_index.items[k]], x, z)) < clearance)
                    return false;
        }
    return true;
}

int boat_route_chart_blocked(BoatRouteChart *c, const BoatRoutePoint *from,
    const BoatRoutePoint *to, double clearance, double *found)
{
    double dx = to->x - from->x, dz = to->z - from->z, count = distance(dx, dz) / SAMPLE;
    if (!(count < SIDE_MAX)) { // Far off the chart, or not a number.
        if (found)
            *found = -1;
        return 0;
    }
    int n = count < 1 ? 1 : (int)count;
    for (int i = 0; i <= n; ++i) {
        double metres = boat_route_chart_clear(c, from->x + dx * i / n, from->z + dz * i / n);
        if (metres < clearance) {
            if (found)
                *found = metres;
            return i;
        }
    }
    return -1;
}

// --- Building
// -------------------------------------------------------------------------------------
static bool build_grid(BoatRouteChart *c, BoatRoutePoint origin)
{
    int nx = c->nx, nz = c->nz;
    size_t count = (size_t)nx * (size_t)nz, top = 0;
    double u = (origin.x - c->x0) / CELL, v = (origin.z - c->z0) / CELL;
    if (!(u >= 0 && u < nx && v >= 0 && v < nz))
        return false;
    c->grid = malloc(count * sizeof(*c->grid));
    uint8_t *wall = calloc(count, 1), *water = calloc(count, 1);
    size_t *stack = malloc(count * sizeof(*stack));
    if (!c->grid || !wall || !water || !stack) {
        free(wall);
        free(water);
        free(stack);
        return false;
    }
    for (size_t s = 0; s < c->shore_count; ++s) {
        BoatRoutePoint p = c->shore[s][0], q = c->shore[s][1];
        int n = (int)most(1, distance(q.x - p.x, q.z - p.z) / 2);
        for (int i = 0; i <= n; ++i) {
            double x = (p.x + (q.x - p.x) * i / n - c->x0) / CELL;
            double z = (p.z + (q.z - p.z) * i / n - c->z0) / CELL;
            if (x > -1 && x < nx && z > -1 && z < nz)
                wall[(size_t)(int)z * (size_t)nx + (size_t)(int)x] = 1;
        }
    }
    stack[top++] = (size_t)(int)v * (size_t)nx + (size_t)(int)u;
    water[stack[0]] = 1;
    while (top) {
        size_t i = stack[--top];
        int ix = (int)(i % (size_t)nx), iz = (int)(i / (size_t)nx);
        const bool inside[4] = { ix > 0, ix < nx - 1, iz > 0, iz < nz - 1 };
        const size_t next[4] = { i - 1, i + 1, i - (size_t)nx, i + (size_t)nx };
        for (int k = 0; k < 4; ++k)
            if (inside[k] && !water[next[k]] && !wall[next[k]]) {
                water[next[k]] = 1;
                stack[top++] = next[k];
            }
    }
    double *d = c->grid;
    for (size_t i = 0; i < count; ++i)
        d[i] = wall[i] || !water[i] ? 0 : 1e9;
    // Two passes of a chamfer distance: from the cells before in reading order, then those after.
    for (int pass = 0; pass < 2; ++pass)
        for (size_t k = 0; k < count; ++k) {
            size_t i = pass ? count - 1 - k : k;
            if (d[i] == 0)
                continue;
            int ix = (int)(i % (size_t)nx), iz = (int)(i / (size_t)nx), s = pass ? 1 : -1;
            bool side = pass ? ix < nx - 1 : ix > 0, other = pass ? ix > 0 : ix < nx - 1;
            const double *here = d + i, *row = here + s * nx;
            double best = *here;
            if (side)
                best = least(best, here[s] + CELL);
            if (pass ? iz < nz - 1 : iz > 0) {
                best = least(best, row[0] + CELL);
                if (side)
                    best = least(best, row[s] + CELL * DIAGONAL);
                if (other)
                    best = least(best, row[-s] + CELL * DIAGONAL);
            }
            d[i] = best;
        }
    // Cell centres sit up to half a diagonal from the shore line: report conservatively.
    for (size_t i = 0; i < count; ++i)
        d[i] = water[i] ? most(0, d[i] - 4) : -1;
    free(wall);
    free(water);
    free(stack);
    return true;
}

BoatRouteChart *boat_route_chart_create(const BoatRouteWater *w)
{
    if (!w || !w->shore || !w->shore_count || !w->water || !w->water_count
        || w->shore_count > UINT32_MAX || w->water_count > UINT32_MAX)
        return NULL;
    double width = w->max_x - w->min_x, depth = w->max_z - w->min_z;
    if (!(width > 2 * EDGE && width <= SIDE_MAX && depth > 2 * EDGE && depth <= SIDE_MAX
            && fabs(w->min_x) <= 1e6 && fabs(w->min_z) <= 1e6))
        return NULL;
    for (size_t i = 0; i < 2 * w->shore_count; ++i)
        if (!(fabs(w->shore[i / 2][i % 2].x) <= 1e7 && fabs(w->shore[i / 2][i % 2].z) <= 1e7))
            return NULL;
    for (size_t i = 0; i < 3 * w->water_count; ++i)
        if (!(fabs(w->water[i / 3][i % 3].x) <= 1e7 && fabs(w->water[i / 3][i % 3].z) <= 1e7))
            return NULL;
    BoatRouteChart *c = calloc(1, sizeof(*c));
    if (!c)
        return NULL;
    c->x0 = w->min_x;
    c->z0 = w->min_z;
    c->nx = (int)(width / CELL) + 1;
    c->nz = (int)(depth / CELL) + 1;
    c->bx = bucket(c->x0 - CELL) - 1;
    c->bz = bucket(c->z0 - CELL) - 1;
    c->bcolumns = bucket(w->max_x + CELL) + 2 - c->bx;
    c->brows = bucket(w->max_z + CELL) + 2 - c->bz;
    c->page_x = (int)floor(c->x0 - CELL) - 1;
    c->page_z = (int)floor(c->z0 - CELL) - 1;
    c->page_columns = (int)((c->nx + 2) * CELL) / PAGE + 1;
    c->page_rows = (int)((c->nz + 2) * CELL) / PAGE + 1;
    c->columns = (int)((width - 2 * EDGE) / STEP) + 1;
    c->rows = (int)((depth - 2 * EDGE) / STEP) + 1;
    c->shore_count = w->shore_count;
    c->water_count = w->water_count;
    c->shore = malloc(w->shore_count * sizeof(*c->shore));
    c->water = malloc(w->water_count * sizeof(*c->water));
    c->pages = calloc((size_t)c->page_columns * (size_t)c->page_rows, sizeof(*c->pages));
    size_t cells = lattice_size(c);
    c->cells = malloc(cells);
    c->best = malloc(cells * sizeof(*c->best));
    c->came = malloc(cells * sizeof(*c->came));
    if (c->shore && c->water && c->pages && c->cells && c->best && c->came) {
        memcpy(c->shore, w->shore, w->shore_count * sizeof(*c->shore));
        memcpy(c->water, w->water, w->water_count * sizeof(*c->water));
        if (build_index(c, &c->shore_index, c->shore_count, shore_range)
            && build_index(c, &c->water_index, c->water_count, water_range)
            && build_grid(c, w->origin))
            return c;
    }
    boat_route_chart_destroy(c);
    return NULL;
}

BoatRouteChart *boat_route_chart_create_map(const BoatMap *map, BoatRoutePoint origin)
{
    if (!map || !map->description || !map->shore_count || !map->water_count)
        return NULL;
    const Mesh3D *mesh = map->description->mesh;
    BoatRoutePoint(*shore)[2] = malloc(map->shore_count * sizeof(*shore));
    BoatRoutePoint(*water)[3] = malloc(map->water_count * sizeof(*water));
    BoatRouteChart *chart = NULL;
    if (shore && water) {
        BoatRouteWater w = { .min_x = INFINITY,
            .min_z = INFINITY,
            .max_x = -INFINITY,
            .max_z = -INFINITY,
            .shore = (const BoatRoutePoint(*)[2])shore,
            .shore_count = map->shore_count,
            .water = (const BoatRoutePoint(*)[3])water,
            .water_count = map->water_count,
            .origin = origin };
        for (size_t i = 0; i < map->shore_count; ++i) { // Map X is mirrored.
            BoatVec3 a = mesh->vertices[map->shore[i].a], b = mesh->vertices[map->shore[i].b];
            shore[i][0] = (BoatRoutePoint) { -(double)a.x, a.z };
            shore[i][1] = (BoatRoutePoint) { -(double)b.x, b.z };
        }
        for (size_t i = 0; i < 3 * map->water_count; ++i) {
            BoatVec3 v = mesh->vertices[mesh->triangles[i / 3].vertices[i % 3]];
            BoatRoutePoint p = { -(double)v.x, v.z };
            water[i / 3][i % 3] = p;
            w.min_x = least(w.min_x, p.x);
            w.max_x = most(w.max_x, p.x);
            w.min_z = least(w.min_z, p.z);
            w.max_z = most(w.max_z, p.z);
        }
        chart = boat_route_chart_create(&w);
    }
    free(shore);
    free(water);
    return chart;
}

void boat_route_chart_destroy(BoatRouteChart *c)
{
    if (!c)
        return;
    if (c->pages)
        for (size_t i = 0; i < (size_t)c->page_columns * (size_t)c->page_rows; ++i)
            free(c->pages[i]);
    for (int i = 0; i < LATTICES; ++i)
        free(c->lattices[i].open);
    free(c->pages);
    free(c->grid);
    free(c->shore);
    free(c->water);
    free(c->shore_index.first);
    free(c->shore_index.items);
    free(c->water_index.first);
    free(c->water_index.items);
    free(c->cells);
    free(c->best);
    free(c->came);
    free(c->queue);
    free(c);
}

// --- Search
// -----------------------------------------------------------------------------------------
static BoatRoutePoint lattice_point(const BoatRouteChart *c, int i, int j)
{
    return (BoatRoutePoint) { c->x0 + EDGE + i * STEP, c->z0 + EDGE + j * STEP };
}

static unsigned lattice_index(const BoatRouteChart *c, int i, int j)
{
    return (unsigned)((i + 1) * (c->rows + 2) + j + 1);
}

const uint8_t *boat_route_chart_lattice(
    BoatRouteChart *c, double clearance, int *columns, int *rows)
{
    if (columns)
        *columns = c->columns;
    if (rows)
        *rows = c->rows;
    for (int i = 0; i < LATTICES; ++i)
        if (c->lattices[i].open && c->lattices[i].clearance == clearance)
            return c->lattices[i].open;
    Lattice *l = &c->lattices[c->next_lattice];
    if (!l->open && !(l->open = malloc(lattice_size(c))))
        return NULL;
    c->next_lattice = (c->next_lattice + 1) % LATTICES;
    memset(l->open, 0, lattice_size(c));
    l->clearance = clearance;
    for (int i = 0; i < c->columns; ++i)
        for (int j = 0; j < c->rows; ++j) {
            BoatRoutePoint p = lattice_point(c, i, j);
            l->open[lattice_index(c, i, j)] = boat_route_chart_clear(c, p.x, p.z) >= clearance;
        }
    return l->open;
}

static bool nearest_lattice(const BoatRouteChart *c, BoatRoutePoint p, int *i, int *j)
{
    double u = rint((p.x - (c->x0 + EDGE)) / STEP), v = rint((p.z - (c->z0 + EDGE)) / STEP);
    if (!(fabs(u) <= SIDE_MAX && fabs(v) <= SIDE_MAX))
        return false;
    *i = (int)u;
    *j = (int)v;
    return true;
}

// The first open point in growing squares around P.
static bool snap(const BoatRouteChart *c, BoatRoutePoint p, int *found_i, int *found_j)
{
    int ci, cj;
    if (!nearest_lattice(c, p, &ci, &cj))
        return false;
    for (int r = 0; r < 6; ++r)
        for (int di = -r; di <= r; ++di)
            for (int dj = -r; dj <= r; ++dj) {
                int i = ci + di, j = cj + dj;
                if ((abs(di) == r || abs(dj) == r) && i >= 0 && i < c->columns && j >= 0
                    && j < c->rows && c->cells[lattice_index(c, i, j)]) {
                    *found_i = i;
                    *found_j = j;
                    return true;
                }
            }
    return false;
}

static void open_apron(BoatRouteChart *c, BoatRoutePoint end, double radius)
{
    int ci, cj;
    if (!(radius > 0) || !nearest_lattice(c, end, &ci, &cj))
        return;
    int reach = (int)(least(radius, SIDE_MAX) / STEP) + 2;
    for (int i = ci - reach < 0 ? 0 : ci - reach; i < c->columns && i <= ci + reach; ++i)
        for (int j = cj - reach < 0 ? 0 : cj - reach; j < c->rows && j <= cj + reach; ++j) {
            uint8_t *cell = &c->cells[lattice_index(c, i, j)];
            BoatRoutePoint p = lattice_point(c, i, j);
            if (!*cell && distance(p.x - end.x, p.z - end.z) < radius)
                *cell = boat_route_chart_clear(c, p.x, p.z) >= APRON_CLEAR;
        }
}

static void close_around(BoatRouteChart *c, BoatRoutePoint point)
{
    int ci, cj;
    if (!nearest_lattice(c, point, &ci, &cj))
        return;
    for (int di = -2; di <= 2; ++di)
        for (int dj = -2; dj <= 2; ++dj) {
            int i = ci + di, j = cj + dj;
            if (distance(di, dj) * STEP < AVOID && i >= 0 && i < c->columns && j >= 0
                && j < c->rows)
                c->cells[lattice_index(c, i, j)] = 0;
        }
}

static bool before(Entry a, Entry b)
{
    return a.cost < b.cost || (a.cost == b.cost && a.cell < b.cell);
}

static bool push(BoatRouteChart *c, Entry entry)
{
    if (c->queue_count == c->queue_capacity) {
        size_t capacity = c->queue_capacity ? 2 * c->queue_capacity : 1024;
        Entry *queue = realloc(c->queue, capacity * sizeof(*queue));
        if (!queue)
            return false;
        c->queue = queue;
        c->queue_capacity = capacity;
    }
    size_t at = c->queue_count++;
    while (at && before(entry, c->queue[(at - 1) / 2])) {
        c->queue[at] = c->queue[(at - 1) / 2];
        at = (at - 1) / 2;
    }
    c->queue[at] = entry;
    return true;
}

static Entry pop(BoatRouteChart *c)
{
    Entry top = c->queue[0], last = c->queue[--c->queue_count];
    size_t at = 0;
    for (;;) {
        size_t child = 2 * at + 1;
        if (child >= c->queue_count)
            break;
        if (child + 1 < c->queue_count && before(c->queue[child + 1], c->queue[child]))
            ++child;
        if (!before(c->queue[child], last))
            break;
        c->queue[at] = c->queue[child];
        at = child;
    }
    c->queue[at] = last;
    return top;
}

BoatRouteSearchResult boat_route_chart_search(BoatRouteChart *c, const BoatRouteQuery *query,
    BoatRoutePoint *path, size_t capacity, size_t *count)
{
    if (!c || !query || !path || !count || (query->avoid_count && !query->avoid))
        return BOAT_ROUTE_SEARCH_INVALID;
    *count = 0;
    const uint8_t *open = boat_route_chart_lattice(c, query->clearance, NULL, NULL);
    if (!open)
        return BOAT_ROUTE_SEARCH_MEMORY;
    size_t size = lattice_size(c);
    memcpy(c->cells, open, size);
    open_apron(c, query->start, query->start_apron);
    open_apron(c, query->goal, query->goal_apron);
    for (size_t i = 0; i < query->avoid_count; ++i)
        close_around(c, query->avoid[i]);
    int si, sj, gi, gj;
    if (!snap(c, query->start, &si, &sj))
        return BOAT_ROUTE_SEARCH_START;
    if (!snap(c, query->goal, &gi, &gj))
        return BOAT_ROUTE_SEARCH_GOAL;

    unsigned stride = (unsigned)c->rows + 2;
    unsigned start = lattice_index(c, si, sj), goal = lattice_index(c, gi, gj);
    for (size_t i = 0; i < size; ++i)
        c->best[i] = 1e18;
    c->best[start] = 0;
    c->queue_count = 0;
#define AHEAD(cell)                                                                                \
    (WEIGHT * distance((int)((cell) / stride) - 1 - gi, (int)((cell) % stride) - 1 - gj))
    if (!push(c, (Entry) { AHEAD(start), start }))
        return BOAT_ROUTE_SEARCH_MEMORY;
    while (c->queue_count) {
        Entry entry = pop(c);
        unsigned at = entry.cell;
        if (at == goal)
            break;
        double here = c->best[at];
        if (entry.cost != here + AHEAD(at))
            continue; // A cheaper entry of this cell came first.
        const unsigned next[8] = { at + stride, at - stride, at + 1, at - 1, at + stride + 1,
            at + stride - 1, at - stride + 1, at - stride - 1 };
        // A diagonal step also needs both cells beside it.
        static const uint8_t beside[8][2]
            = { { 0, 0 }, { 1, 1 }, { 2, 2 }, { 3, 3 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 1, 3 } };
        for (int k = 0; k < 8; ++k) {
            unsigned n = next[k];
            if (!c->cells[n] || !c->cells[next[beside[k][0]]] || !c->cells[next[beside[k][1]]])
                continue;
            double cost = here + (k < 4 ? 1.0 : DIAGONAL);
            if (cost < c->best[n]) {
                c->best[n] = cost;
                c->came[n] = at;
                if (!push(c, (Entry) { cost + AHEAD(n), n }))
                    return BOAT_ROUTE_SEARCH_MEMORY;
            }
        }
    }
#undef AHEAD
    if (c->best[goal] >= 1e18)
        return BOAT_ROUTE_SEARCH_NONE;
    size_t length = 1;
    for (unsigned at = goal; at != start; at = c->came[at])
        ++length;
    *count = length;
    if (length > capacity)
        return BOAT_ROUTE_SEARCH_CAPACITY;
    unsigned at = goal;
    for (size_t i = length; i--; at = c->came[at])
        path[i] = lattice_point(c, (int)(at / stride) - 1, (int)(at % stride) - 1);
    return BOAT_ROUTE_SEARCH_FOUND;
}

size_t boat_route_chart_straighten(BoatRouteChart *c, const BoatRoutePoint *path, size_t count,
    double clearance, size_t reach, BoatRoutePoint *out)
{
    if (!count)
        return 0;
    size_t kept = 0;
    out[kept++] = path[0];
    for (size_t i = 0; i + 1 < count;) {
        size_t j = count - 1 - i > reach ? i + reach : count - 1;
        while (j > i + 1 && boat_route_chart_blocked(c, &path[i], &path[j], clearance, NULL) >= 0)
            --j;
        i = j > i ? j : i + 1;
        out[kept++] = path[i];
    }
    // Merge the points that lie (nearly) on one line.
    size_t merged = 1;
    for (size_t k = 1; k + 1 < kept; ++k) {
        BoatRoutePoint a = out[merged - 1], b = out[k], d = out[k + 1];
        double turn = atan2(d.x - b.x, -(d.z - b.z)) - atan2(b.x - a.x, -(b.z - a.z));
        if (fabs(atan2(sin(turn), cos(turn))) > 0.02)
            out[merged++] = b;
    }
    if (kept > 1)
        out[merged++] = out[kept - 1];
    return merged;
}
