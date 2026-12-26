#include "worldgen/terrain_surface.h"

#include "core/boat_route_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    STEP = TERRAIN_RANGE_STEP / 2,
    SIDE = 2 * TERRAIN_RANGE_SIDE - 1,
    COUNT = SIDE * SIDE,
    S = ATLAS_SIDE
};

typedef struct {
    int x0, z0; // The first sample.
    double field[COUNT], keep[COUNT];
    SurfacePoint point[COUNT];
    int queue[COUNT];
    uint8_t reached[COUNT], ring[COUNT];
} Grid;

// Each fine sample lies on a cell, half edge or centre of the reversed atlas.
static int atlas_index(int i, int j)
{
    const int last = ATLAS_HALO + TERRAIN_RANGE_SIDE - 1;
    return (last - j / 2) * S + last - i / 2;
}

static double sample(const double *v, int a, int b, int c, int d)
{
    return ((v[a] + v[b]) + (v[c] + v[d])) * 0.25;
}

static void sample_grid(const TerrainAtlas *atlas, const AtlasFields *fields, Grid *g)
{
    g->x0 = atlas_crop_start(atlas->ox);
    g->z0 = atlas_crop_start(atlas->oy);
    for (int j = 0; j < SIDE; ++j) {
        for (int i = 0; i < SIDE; ++i) {
            int k = j * SIDE + i;
            int d = atlas_index(i, j), c = d - i % 2, b = d - (j % 2) * S, a = b - i % 2;
            const int32_t *v = atlas->elev;
            double mm = ((double)v[a] + v[b] + v[c] + v[d]) * 0.25;
            g->field[k] = (mm - 0.5) / 1000;
            g->keep[k] = sample(fields->rough_keep, a, b, c, d);
            double y = fmax(0.5, sample(fields->heights, a, b, c, d));
            // An unchanged integer X=0 reflects to +0 in the packed mesh.
            int x = g->x0 + STEP * i;
            g->point[k] = (SurfacePoint) { x ? x : -0.0, y, g->z0 + STEP * j };
        }
    }
}

static void visit(Grid *g, int k, int *tail)
{
    if (!g->reached[k] && g->field[k] <= 0) {
        g->reached[k] = 1;
        g->queue[(*tail)++] = k;
    }
}

// STEP is 2 where the shore is contoured on the coarse lattice alone, else 1.
static uint32_t fill_pockets(Grid *g, int step)
{
    int tail = 0;
    for (int i = 0; i < SIDE; i += step) {
        visit(g, i, &tail);
        visit(g, COUNT - SIDE + i, &tail);
        visit(g, i * SIDE, &tail);
        visit(g, i * SIDE + SIDE - 1, &tail);
    }
    // Only the A-C diagonal joins opposite corners of a cell.
    for (int head = 0; head < tail; ++head) {
        int k = g->queue[head], i = k % SIDE, j = k / SIDE;
        for (int s = -step; s <= step; s += 2 * step) {
            bool x = i + s >= 0 && i + s < SIDE, z = j + s >= 0 && j + s < SIDE;
            if (x)
                visit(g, k + s, &tail);
            if (z)
                visit(g, k + s * SIDE, &tail);
            if (x && z)
                visit(g, k + s * (SIDE + 1), &tail);
        }
    }
    uint32_t filled = 0;
    for (int j = 0; j < SIDE; j += step) {
        for (int i = 0; i < SIDE; i += step) {
            int k = j * SIDE + i;
            if (!g->reached[k] && g->field[k] <= 0) {
                g->field[k] = 2;
                ++filled;
            }
        }
    }
    return filled;
}

static SurfacePoint crossing(const Grid *g, int a, int b)
{
    // Edges run along axes or A-C, so increasing indices give canonical X/Z order.
    int lo = a < b ? a : b, hi = a < b ? b : a;
    SurfacePoint p = g->point[lo], q = g->point[hi];
    double t = g->field[lo] / (g->field[lo] - g->field[hi]);
    return (SurfacePoint) { p.x + t * (q.x - p.x), 0, p.z + t * (q.z - p.z) };
}

static bool append(SurfaceFace *faces, uint32_t *count, const SurfacePoint *p, int n)
{
    for (int i = 2; i < n; ++i) {
        if (*count == SURFACE_LIMIT)
            return false;
        faces[(*count)++] = (SurfaceFace) { { p[0], p[i - 1], p[i] } };
    }
    return true;
}

static bool clip(const Grid *g, TerrainSurface *out, int a, int b, int c)
{
    int corners[] = { a, b, c, a };
    SurfacePoint wet[4], dry[4];
    int nw = 0, nd = 0;
    for (int i = 0; i < 3; ++i) {
        int k = corners[i], next = corners[i + 1];
        SurfacePoint p = g->point[k];
        if (g->reached[k]) {
            p.y = 0;
            wet[nw++] = p;
        } else
            dry[nd++] = p;
        if (g->reached[k] != g->reached[next])
            wet[nw++] = dry[nd++] = crossing(g, k, next);
    }
    return append(out->water, &out->water_count, wet, nw)
        && append(out->land, &out->land_count, dry, nd);
}

// Splits a 16 m cell on the shore in four if FINE.
static bool cell(const Grid *g, TerrainSurface *out, int a, int step, bool fine)
{
    int b = a + step, d = a + SIDE * step, c = d + step;
    int wet = g->reached[a] + g->reached[b] + g->reached[c] + g->reached[d];
    if (fine && step == 2 && wet && wet < 4)
        return cell(g, out, a, 1, false) && cell(g, out, a + 1, 1, false)
            && cell(g, out, a + SIDE, 1, false) && cell(g, out, a + SIDE + 1, 1, false);
    return clip(g, out, a, b, c) && clip(g, out, a, c, d);
}

static bool open_water(const Grid *g, const SurfaceRecipe *r, int i, int j)
{
    for (int z = j; z <= j + 4; z += 2)
        for (int x = i; x <= i + 4; x += 2)
            if (g->field[z * SIDE + x] >= 0 || r->clearance[atlas_index(x, z)] < 56)
                return false;
    return true;
}

static bool contour(const Grid *g, const SurfaceRecipe *r, TerrainSurface *out)
{
    for (int j = 0; j < SIDE - 1; j += 4) {
        for (int i = 0; i < SIDE - 1; i += 4) {
            int step = open_water(g, r, i, j) ? 4 : 2;
            for (int z = j; z < j + 4; z += step)
                for (int x = i; x < i + 4; x += step)
                    if (!cell(g, out, z * SIDE + x, step, r->shore_step == STEP))
                        return false;
        }
    }
    return true;
}

// Positive vertices are still on the 8 m grid before roughening.
// Contour points at sea level stay fixed throughout.
static int lattice(const Grid *g, SurfacePoint p)
{
    return p.y == 0 ? -1 : (int)(p.z - g->z0) / STEP * SIDE + (int)(p.x - g->x0) / STEP;
}

static void mark_rings(Grid *g, const TerrainSurface *out)
{
    for (int n = 1; n <= ATLAS_RINGS; ++n) {
        for (uint32_t t = 0; t < out->land_count; ++t) {
            int k[3];
            bool adjacent = false;
            for (int i = 0; i < 3; ++i) {
                k[i] = lattice(g, out->land[t].p[i]);
                if (k[i] < 0 ? n == 1 : n > 1 && g->ring[k[i]] == n - 1)
                    adjacent = true;
            }
            if (adjacent)
                for (int i = 0; i < 3; ++i)
                    if (k[i] >= 0 && !g->ring[k[i]])
                        g->ring[k[i]] = n;
        }
    }
}

static void roughen(Grid *g, const SurfaceRecipe *r, uint32_t seed, TerrainSurface *out)
{
    static const double weight[ATLAS_RINGS + 1] = { 0, 1, 0.65, 0.3 };
    mark_rings(g, out);
    for (int k = 0; k < COUNT; ++k) {
        double scale = g->keep[k] * weight[g->ring[k]];
        if (scale <= 0)
            continue;
        SurfacePoint *p = &g->point[k];
        int x = (int)p->x * 8, z = (int)p->z * 8;
        uint32_t key = seed * 977u + 71;
        double white = (atlas_hash(key, x, z) & 0xffff) / 65535.0;
        double clump = atlas_noise(seed, 72, p->x / 20, p->z / 20);
        p->y += r->lift * scale * (0.55 * white + 0.45 * clump);
        double dx = 0, dz = 0;
        if (g->ring[k] > 1 && r->jitter > 0) {
            double a = (atlas_hash(key + 1, x, z) & 0xffff) / 65535.0;
            double radius = r->jitter * scale * (atlas_hash(key + 2, x, z) & 0xffff) / 65535.0;
            double angle = 6.283185307179586 * a;
            dx = radius * boat_route_cos(angle);
            dz = radius * boat_route_sin(angle);
        }
        p->x += dx;
        p->z += dz;
    }
    // A T-junction is an 8 m vertex on a 16 m cell edge. Neither endpoint
    // can itself be a midpoint, so all junctions can follow their ends in one pass.
    for (uint32_t t = 0; t < out->land_count; ++t) {
        const SurfacePoint *p = out->land[t].p;
        for (int i = 0; i < 3; ++i) {
            int a = lattice(g, p[i]), b = lattice(g, p[(i + 1) % 3]);
            if (a < 0 || b < 0 || (abs(a - b) != 2 && abs(a - b) != 2 * SIDE))
                continue;
            SurfacePoint u = g->point[a], v = g->point[b];
            g->point[(a + b) / 2]
                = (SurfacePoint) { (u.x + v.x) / 2 + 0.0, (u.y + v.y) / 2, (u.z + v.z) / 2 };
        }
    }
    for (uint32_t t = 0; t < out->land_count; ++t) {
        SurfacePoint *p = out->land[t].p;
        for (int i = 0; i < 3; ++i) {
            int k = lattice(g, p[i]);
            if (k >= 0)
                p[i] = g->point[k];
        }
    }
}

// Optional shore bands measure distance to the nearest contour segment.
// Index each segment once by its first point, in 16 m squares.
typedef struct {
    int x0, z0;
    int head[TERRAIN_RANGE_COUNT];
    struct {
        AtlasPoint a, b;
        int next;
    } line[];
} Shore;

static Shore *shore_index(const Grid *g, const TerrainSurface *out)
{
    Shore *s = calloc(1, sizeof(*s) + (out->land_count + 1) * sizeof(*s->line));
    if (!s)
        return NULL;
    s->x0 = g->x0;
    s->z0 = g->z0;
    int n = 0;
    for (uint32_t t = 0; t < out->land_count; ++t) {
        const SurfacePoint *p = out->land[t].p;
        for (int i = 0; i < 3; ++i) {
            SurfacePoint a = p[i], b = p[(i + 1) % 3];
            if (a.y || b.y)
                continue;
            int k = (int)(a.z - g->z0) / TERRAIN_RANGE_STEP * TERRAIN_RANGE_SIDE
                + (int)(a.x - g->x0) / TERRAIN_RANGE_STEP;
            ++n;
            s->line[n].a = (AtlasPoint) { a.x, a.z };
            s->line[n].b = (AtlasPoint) { b.x, b.z };
            s->line[n].next = s->head[k];
            s->head[k] = n;
            break;
        }
    }
    return s;
}

static double inland(const Shore *s, double x, double z)
{
    // At most 48 m of band width plus one fine cell of segment extent.
    int i = (int)floor((x - s->x0) / TERRAIN_RANGE_STEP);
    int j = (int)floor((z - s->z0) / TERRAIN_RANGE_STEP);
    double best = INFINITY;
    for (int v = j - 4; v <= j + 4; ++v) {
        for (int u = i - 4; u <= i + 4; ++u) {
            if (u < 0 || v < 0 || u >= TERRAIN_RANGE_SIDE || v >= TERRAIN_RANGE_SIDE)
                continue;
            for (int k = s->head[v * TERRAIN_RANGE_SIDE + u]; k; k = s->line[k].next)
                best = fmin(best, atlas_segment_distance(s->line[k].a, s->line[k].b, x, z));
        }
    }
    return best;
}

static void tint(uint8_t *rgb, const uint8_t *base, double tone)
{
    int shift = (int)nearbyint(tone);
    for (int i = 0; i < 3; ++i) {
        int value = base[i] + shift;
        rgb[i] = value < 0 ? 0 : value > 255 ? 255 : (uint8_t)value;
    }
}

static void default_color(uint8_t *rgb, double x, double y, double z)
{
    static const uint8_t rock[] = { 117, 118, 112 }, granite[] = { 146, 137, 126 },
                         moss[] = { 122, 122, 108 }, heath[] = { 96, 112, 82 },
                         grass[] = { 87, 108, 72 };
    double patch = sin(x / 41 + 1.3) * sin(z / 53 - 0.7) + 0.6 * sin((x + z) / 29);
    const uint8_t *base = y > 18 ? heath : grass;
    if (y < 3)
        base = rock;
    else if (y > 34 || (y > 16 && patch > 0.15))
        base = y > 26 || patch > 0.6 ? granite : moss;
    tint(rgb, base, trunc(5 * sin(x / 180 + z / 137)));
}

static void material(const TerrainAtlas *a, const SurfaceRecipe *r, const Shore *shore,
    const SurfacePoint *p, uint8_t *rgb)
{
    double ux = p[1].x - p[0].x, uy = p[1].y - p[0].y, uz = p[1].z - p[0].z;
    double vx = p[2].x - p[0].x, vy = p[2].y - p[0].y, vz = p[2].z - p[0].z;
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    double x = (p[0].x + p[1].x + p[2].x) / 3;
    double z = (p[0].z + p[1].z + p[2].z) / 3;
    double y = (p[0].y + p[1].y + p[2].y) / 3;
    if (atlas_length(nx, nz) > 1.3 * fabs(ny)) {
        for (int i = 0; i < a->stamp_count; ++i) {
            const AtlasStamp *s = &a->stamps[i];
            if (s->kind == ATLAS_SEA_CLIFF && r->cliff[i][0]
                && atlas_distance(s, x, z) < s->radius) {
                tint(rgb, r->cliff[i] + 1, 26 * (atlas_noise(a->seed, 51, x / 30, z / 30) - 0.5));
                return;
            }
        }
    }
    double distance = -1;
    for (int i = 0; i < r->shore_count; ++i) {
        const SurfaceBand *b = r->shore + i;
        if (y >= b->below)
            continue;
        if (distance < 0)
            distance = inland(shore, x, z);
        if (distance < b->within) {
            tint(rgb, b->rgb, b->tone * (atlas_noise(a->seed, 52, x / 11, z / 11) - 0.5));
            return;
        }
    }
    for (int i = 0; i < r->palette_count; ++i) {
        if (i == r->palette_count - 1 || y < r->palette[i].below) {
            memcpy(rgb, r->palette[i].rgb, 3);
            return;
        }
    }
    default_color(rgb, x, y, z);
}

bool terrain_surface(const TerrainAtlas *atlas, const AtlasFields *fields, const SurfaceRecipe *r,
    TerrainSurface *out)
{
    if (r->shore_step != STEP && r->shore_step != 2 * STEP)
        return false;
    Grid *g = calloc(1, sizeof(*g));
    if (!g)
        return false;
    sample_grid(atlas, fields, g);
    out->filled = fill_pockets(g, r->shore_step / STEP);
    out->water_count = out->land_count = 0;
    bool ok = contour(g, r, out);
    if (ok && r->lift)
        roughen(g, r, atlas->seed, out);
    Shore *shore = ok && r->shore_count ? shore_index(g, out) : NULL;
    free(g);
    if (!ok || (r->shore_count && !shore))
        return false;
    for (uint32_t t = 0; t < out->land_count; ++t)
        material(atlas, r, shore, out->land[t].p, out->rgb[t]);
    free(shore);
    return true;
}
