#include "worldgen/coast_parts.h"

#include "worldgen/terrain_atlas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    COARSE = 4, // Cells between samples of the large shapes.
    RELIEF = 35000, // The highest land, millimetres.
    TAPER = 450, // Metres over which land sinks towards the edge of the halo.
    BAND = 3000, // Heights that the fine shore moves, millimetres.
    SHORE_KEEP = 10,
    SKERRY_KEEP = 18,
    SKERRY_BLOCK = 4,
    SKERRY_WINDOW = 30,
    SKERRY_DEPTH = 5500,
    SKERRY_PEAK = 1400,
    STRAIT = 20
};

static double unit(uint32_t seed, int tag, int k)
{
    return (atlas_hash(seed, tag, k) & 0xffff) / 65536.0;
}

// To three decimals, exact halves to even, as if worked out in decimal.
static double thousandths(double v)
{
    double scaled = v * 1000, error = fma(v, 1000, -scaled), k = floor(scaled);
    double past = scaled - k - 0.5;
    if (past > 0 || (past == 0 && (error > 0 || (error == 0 && fmod(k, 2) != 0))))
        k += 1;
    return k / 1000;
}

uint32_t coast_candidate_seed(uint32_t seed, int32_t index)
{
    return atlas_hash(seed, 0x51ed, index);
}

CoastControls coast_controls(uint32_t seed)
{
    double u[14];
    for (int k = 1; k < 14; ++k)
        u[k] = unit(seed, 0xc0, k);
    return (CoastControls) {
        .coverage = thousandths(0.30 + 0.22 * u[1]),
        .cluster_count = 9 + (int)(u[2] * 9),
        .clustering = thousandths(u[3]),
        .scale_exponent = thousandths(1.0 + 1.8 * u[4]),
        .scale_max_m = (int)(800 + 700 * u[5]),
        .grain_deg = (int)(u[6] * 64) * 180 / 64,
        .grain_aspect = thousandths(1.3 + 2.4 * u[7]),
        .ridge_strength = thousandths(0.15 + 0.45 * u[8]),
        .inlet_reach = thousandths(0.4 + 0.6 * u[9]),
        .exposure = thousandths(u[10]),
        .exposure_deg = (int)(u[11] * 360),
        .detail = thousandths(0.5 + 1.0 * u[12]),
        .grain_wave_m = (int)(260 + 300 * u[13]),
    };
}

static int smooth(int f) { return (int)((int64_t)f * f * (3072 - 2 * f) >> 20); }

static int mix(int a, int b, int t) { return (a * (1024 - t) + b * t) >> 10; }

static int corner(uint32_t seed, int x, int y) { return (int)(atlas_hash(seed, x, y) & 0xffff); }

// 0..65535 at a point in 1/1024 cells, on a lattice of LU x LV of them.
static int noise(uint32_t seed, int ux, int uy, int lu, int lv)
{
    int ix = ux / lu, iy = uy / lv;
    int sx = smooth((int)((int64_t)(ux % lu) * 1024 / lu));
    int sy = smooth((int)((int64_t)(uy % lv) * 1024 / lv));
    int top = mix(corner(seed, ix, iy), corner(seed, ix + 1, iy), sx);
    int low = mix(corner(seed, ix, iy + 1), corner(seed, ix + 1, iy + 1), sx);
    return mix(top, low, sy);
}

// The same over all N x N cells, on a lattice of SPACING cells.
static int32_t *layer(uint32_t seed, int n, int spacing)
{
    int off_x = (int)(atlas_hash(seed, 7, 7) % (uint32_t)spacing);
    int off_y = (int)(atlas_hash(seed, 8, 8) % (uint32_t)spacing);
    int32_t *out = malloc((size_t)n * (size_t)n * sizeof(*out));
    for (int y = 0; out && y < n; ++y) {
        int iy = (y + off_y) / spacing, sy = smooth((y + off_y) % spacing * 1024 / spacing);
        int a = 0, b = 0, c = 0, d = 0, last = -1;
        for (int x = 0; x < n; ++x) {
            int ix = (x + off_x) / spacing, sx = smooth((x + off_x) % spacing * 1024 / spacing);
            if (ix != last) {
                a = corner(seed, ix, iy);
                b = corner(seed, ix + 1, iy);
                c = corner(seed, ix, iy + 1);
                d = corner(seed, ix + 1, iy + 1);
                last = ix;
            }
            out[y * n + x] = mix(mix(a, b, sx), mix(c, d, sx), sy);
        }
    }
    return out;
}

typedef struct {
    double x, y, r, height;
} Bump;

enum { BUMPS = 17 };

// The large shapes at one point, before the sea is let in.
typedef struct {
    const CoastControls *c;
    Bump bumps[BUMPS];
    double cos_grain, sin_grain, cos_open, sin_open, taper;
    int cos_fixed, sin_fixed, lu, lv, n;
    uint32_t seeds[4];
} Shape;

static double radians(int degrees) { return degrees * (3.14159265358979323846 / 180.0); }

static Shape shape(CoastGrid grid, uint32_t seed, const CoastControls *c)
{
    Shape s = { .c = c, .n = grid.crop + 2 * grid.halo };
    double n = s.n, margin = n * 0.12, cell = grid.cell, wave = c->grain_wave_m / cell;
    int groups = 1 + (int)(unit(seed, 0xa1, 0) * 3);
    double spread = (600 + 2400 * (1 - c->clustering)) / cell;
    for (int j = 0; j < c->cluster_count && j < BUMPS; ++j) {
        int g = (int)(atlas_hash(seed, 0xa4, j) % (uint32_t)groups);
        double sx = margin + unit(seed, 0xa2, g) * (n - 2 * margin);
        double sy = margin + unit(seed, 0xa3, g) * (n - 2 * margin);
        double least = 160.0, most = c->scale_max_m;
        s.bumps[j] = (Bump) {
            sx + (unit(seed, 0xa5, j) + unit(seed, 0xa6, j) - 1.0) * spread,
            sy + (unit(seed, 0xa7, j) + unit(seed, 0xa8, j) - 1.0) * spread,
            least * pow(most / least, pow(unit(seed, 0xa9, j), c->scale_exponent)) / cell,
            0.65 + 0.5 * unit(seed, 0xaa, j),
        };
    }
    s.cos_grain = cos(radians(c->grain_deg));
    s.sin_grain = sin(radians(c->grain_deg));
    s.cos_open = cos(radians(c->exposure_deg));
    s.sin_open = sin(radians(c->exposure_deg));
    s.cos_fixed = (int)rint(s.cos_grain * 1024);
    s.sin_fixed = (int)rint(s.sin_grain * 1024);
    s.taper = TAPER / cell;
    s.lv = (int)(wave * 1024);
    s.lu = (int)(wave * c->grain_aspect * 1024);
    for (int k = 0; k < 4; ++k)
        s.seeds[k] = atlas_hash(seed, 0xb0, k + 1);
    return s;
}

static double fraction(uint32_t seed, int ux, int uy, int lu, int lv)
{
    return noise(seed, ux, uy, lu, lv) / 65536.0;
}

static int32_t shape_at(const Shape *s, int x, int y)
{
    const CoastControls *c = s->c;
    double land = 0.0, half = s->n / 2.0;
    for (int j = 0; j < c->cluster_count && j < BUMPS; ++j) {
        const Bump *b = &s->bumps[j];
        double dx = x - b->x, dy = y - b->y;
        double u
            = (dx * s->cos_grain + dy * s->sin_grain) / (b->r * (0.9 + 0.35 * c->grain_aspect));
        double v = (-dx * s->sin_grain + dy * s->cos_grain) / (b->r * 0.8);
        double q = 1.0 - (u * u + v * v);
        if (q > 0)
            land += b->height * q * q;
    }
    int ux = x * s->cos_fixed + y * s->sin_fixed + (1 << 22);
    int uy = -x * s->sin_fixed + y * s->cos_fixed + (1 << 22);
    int lu = s->lu, lv = s->lv;
    double g1 = fraction(s->seeds[0], ux, uy, lu, lv);
    double g2 = fraction(s->seeds[1], ux, uy, lu / 2, lv / 2);
    double g3 = fraction(s->seeds[0] ^ 0x55, ux, uy, lu * 3, lv * 3);
    double r = fraction(s->seeds[2], ux, uy, (int)(lu * 0.8), (int)(lv * 0.8));
    double ridge = 1.0 - fabs(2.0 * r - 1.0);
    // Across the grain. High values drown the land between the ridges.
    double gap = fraction(s->seeds[3], uy, ux, (int)(lv * 1.1), (int)(lu * 0.75));
    double saddle = 1.0 - fabs(2.0 * gap - 1.0);
    double open = ((x - half) * s->cos_open + (y - half) * s->sin_open) / half;
    int edge = coast_least(coast_least(x, y), coast_least(s->n - 1 - x, s->n - 1 - y));
    double taper = fmax(0.0, 1.0 - edge / s->taper);
    double h = 0.6 * land + 0.8 * (g1 - 0.5) + 0.5 * (g2 - 0.5) + 0.35 * (g3 - 0.5)
        + c->ridge_strength * (ridge - 0.45) - c->inlet_reach * 1.0 * pow(saddle, 4)
        - c->exposure * 0.28 * open - 1.2 * taper * taper;
    return (int32_t)rint(h * 65536);
}

static int by_value(const void *a, const void *b)
{
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return (x > y) - (x < y);
}

// Lets the sea in at the level that leaves the wanted share of the crop as land.
static bool flood(CoastGrid g, double coverage, const int32_t *raw, int32_t *height, int32_t *level)
{
    int n = g.crop + 2 * g.halo, side = n + 2, count = g.crop * g.crop;
    int32_t *crop = malloc((size_t)count * sizeof(*crop)), top = INT32_MIN;
    if (!crop)
        return false;
    for (int y = 0; y < g.crop; ++y)
        memcpy(crop + y * g.crop, raw + (y + g.halo) * n + g.halo, (size_t)g.crop * sizeof(*crop));
    qsort(crop, (size_t)count, sizeof(*crop), by_value);
    int32_t sea = crop[coast_least(count - 1, (int)((1.0 - coverage) * count))];
    free(crop);
    for (int i = 0; i < n * n; ++i)
        top = coast_most(top, raw[i]);
    top = coast_most(top, sea + 1);
    memset(height, 0, (size_t)side * (size_t)side * sizeof(*height));
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            height[(y + 1) * side + x + 1] = (int32_t)coast_floor_div(
                ((int64_t)raw[y * n + x] - sea) * RELIEF, (int64_t)top - sea);
    *level = sea;
    return true;
}

CoastStatus coast_raw_heights(
    CoastGrid grid, uint32_t seed, const CoastControls *c, int32_t *height, int32_t *sea_level)
{
    if (!coast_cells(grid))
        return COAST_BAD_INPUT;
    Shape s = shape(grid, seed, c);
    int n = s.n, rows = (n + COARSE - 1) / COARSE + 2;
    int32_t *coarse = malloc((size_t)rows * (size_t)rows * sizeof(*coarse));
    int32_t *raw = malloc((size_t)n * (size_t)n * sizeof(*raw));
    int32_t *wide
        = layer(atlas_hash(seed, 0xb1, 1), n, coast_most(3, (int)rint(190 / (double)grid.cell)));
    int32_t *fine
        = layer(atlas_hash(seed, 0xb1, 2), n, coast_most(2, (int)rint(90 / (double)grid.cell)));
    bool ok = coarse && raw && wide && fine;
    for (int k = 0; ok && k < rows * rows; ++k)
        coarse[k] = shape_at(&s, k % rows * COARSE, k / rows * COARSE);
    int64_t wide_part = (int)(c->detail * 0.16 * 65536), fine_part = (int)(c->detail * 0.1 * 65536);
    for (int k = 0; ok && k < n * n; ++k) {
        int x = k % n, y = k / n, fx = x % COARSE, fy = y % COARSE;
        const int32_t *a = coarse + y / COARSE * rows + x / COARSE, *b = a + rows;
        int64_t p = (int64_t)a[0] * (COARSE - fx) + (int64_t)a[1] * fx;
        int64_t q = (int64_t)b[0] * (COARSE - fx) + (int64_t)b[1] * fx;
        raw[k] = (int32_t)(coast_floor_div(p * (COARSE - fy) + q * fy, COARSE * COARSE)
            + coast_floor_div((wide[k] - 32768) * wide_part, 65536)
            + coast_floor_div((fine[k] - 32768) * fine_part, 65536));
    }
    ok = ok && flood(grid, c->coverage, raw, height, sea_level);
    free(coarse);
    free(raw);
    free(wide);
    free(fine);
    return ok ? COAST_DONE : COAST_NO_MEMORY;
}

CoastStatus coast_heights(CoastGrid grid, uint32_t seed, int32_t *height, int32_t *sea_level)
{
    CoastControls c = coast_controls(seed);
    return coast_raw_heights(grid, seed, &c, height, sea_level);
}

CoastStatus coast_fine_shore(
    CoastGrid grid, uint32_t seed, const uint8_t *keep, const int32_t *height, int32_t *out)
{
    static const int spacing[3] = { 3, 5, 9 };
    int32_t cells = coast_cells(grid);
    if (!cells)
        return COAST_BAD_INPUT;
    int side = coast_side(grid), n = side - 2;
    CoastSums near = { 0 };
    int32_t *noises[3];
    bool ok = !keep || coast_sums(side, keep, &near);
    for (int k = 0; k < 3; ++k) {
        noises[k] = layer(atlas_hash(seed, 0xd0, k), n, spacing[k]);
        ok = ok && noises[k];
    }
    if (ok)
        memmove(out, height, (size_t)cells * sizeof(*out));
    for (int k = 0; ok && k < n * n; ++k) {
        int x = k % n, y = k / n, i = (y + 1) * side + x + 1, e = out[i], w = BAND - abs(e);
        if (w <= 0)
            continue;
        if (keep && x > SHORE_KEEP && x < n - SHORE_KEEP - 1 && y > SHORE_KEEP
            && y < n - SHORE_KEEP - 1 && coast_box(&near, x + 1, y + 1, SHORE_KEEP))
            continue;
        // The middle one is ridged, so that coves end in points.
        int64_t ridged = 65535 - abs(2 * noises[1][k] - 65535);
        int64_t d = coast_floor_div((int64_t)(noises[0][k] - 32768) * 1800 + (ridged - 40000) * 2800
                + (int64_t)(noises[2][k] - 32768) * 2400,
            32768);
        out[i] = e + (int32_t)coast_floor_div(d * w, BAND);
    }
    for (int k = 0; k < 3; ++k)
        free(noises[k]);
    free(near.sum);
    return ok ? COAST_DONE : COAST_NO_MEMORY;
}

// Land close by on both sides, along any of four lines.
static bool in_strait(const uint8_t *land, int i, int side)
{
    const int lines[4] = { 1, side, side + 1, side - 1 };
    for (int n = 0; n < 4; ++n) {
        bool ahead = false, behind = false;
        for (int k = 1; k <= STRAIT; ++k) {
            ahead |= land[i + k * lines[n]] != 0;
            behind |= land[i - k * lines[n]] != 0;
        }
        if (ahead && behind)
            return true;
    }
    return false;
}

static void raise_skerry(int32_t *height, int side, int i, int radius, uint32_t seed)
{
    int most = radius ? (2 * radius + 1) * (2 * radius + 1) / 4 : 0;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            int j = i + dy * side + dx, d = dx * dx + dy * dy;
            // The outline is ragged.
            if (radius && d + (int)(atlas_hash(seed, j, 0xd3) % 3) - 1 > most)
                continue;
            height[j] = coast_most(
                height[j], (int32_t)coast_floor_div(SKERRY_PEAK * (most + 1 - d), most + 1));
        }
    }
}

// In a million million: likelier over shoals and off headlands, rarer in closed water.
static int64_t skerry_chance(int depth, int land, int cluster)
{
    int shoal = 1000 - depth * 1000 / SKERRY_DEPTH, place = 150;
    if (land < 500)
        place = 400 + 600 * coast_most(0, 1000 - abs(land - 220) * 1000 / 280) / 1000;
    int clump = 300 + 1400 * cluster / 65536;
    return INT64_C(700) * shoal * place * clump;
}

CoastStatus coast_skerries(
    CoastGrid grid, uint32_t seed, const uint8_t *keep, int32_t *height, int32_t *count)
{
    int32_t cells = coast_cells(grid);
    if (!cells)
        return COAST_BAD_INPUT;
    int side = coast_side(grid), n = side - 2, r = SKERRY_WINDOW;
    uint8_t *land = malloc((size_t)cells);
    int32_t *cluster = layer(atlas_hash(seed, 0xd1, 1), n, 14);
    CoastSums kept = { 0 }, around = { 0 };
    for (int i = 0; land && i < cells; ++i)
        land[i] = height[i] > 0;
    bool ok = land && cluster && coast_sums(side, keep, &kept) && coast_sums(side, land, &around);
    *count = 0;
    for (int by = 0; ok && by < n - SKERRY_BLOCK; by += SKERRY_BLOCK) {
        for (int bx = 0; bx < n - SKERRY_BLOCK; bx += SKERRY_BLOCK) {
            uint32_t h = atlas_hash(seed, 0xd2 + bx, by);
            int x = bx + (int)(h & 0xff) % SKERRY_BLOCK;
            int y = by + (int)(h >> 8 & 0xff) % SKERRY_BLOCK;
            if (x <= r || y <= r || x >= n - r || y >= n - r)
                continue;
            int i = (y + 1) * side + x + 1, depth = -height[i];
            if (depth < 0 || depth >= SKERRY_DEPTH || coast_box(&kept, x + 1, y + 1, SKERRY_KEEP)
                || in_strait(land, i, side))
                continue;
            int share = coast_box(&around, x + 1, y + 1, r) * 1000 / ((2 * r + 1) * (2 * r + 1));
            if ((int64_t)(h >> 16 & 0xffff) * INT64_C(1000000000000)
                >= skerry_chance(depth, share, cluster[y * n + x]) * 65536)
                continue;
            int k = h >> 24 & 31;
            raise_skerry(height, side, i, k == 0 ? 3 : k < 6 ? 2 : k < 16 ? 1 : 0, seed);
            ++*count;
        }
    }
    free(land);
    free(cluster);
    free(kept.sum);
    free(around.sum);
    return ok ? COAST_DONE : COAST_NO_MEMORY;
}
