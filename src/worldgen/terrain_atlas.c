#include "worldgen/terrain_atlas.h"

#include "core/boat_route_math.h"

#include <math.h>

enum { S = ATLAS_SIDE, CELL = TERRAIN_RANGE_STEP, C = TERRAIN_RANGE_SIDE };

// Atlas noise matches coast_atlas.hash32, including the low 16-bit fraction.
// The v1 mountain has its own signed noise and lattice.
uint32_t atlas_hash(uint32_t seed, int x, int z)
{
    uint32_t h = seed * 0x9e3779b1u + (x & 0xfffffu) * 0x85ebca77u + (z & 0xfffffu) * 0xc2b2ae3du;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    return h ^ (h >> 15);
}

static double unit(uint32_t seed, int x, int z)
{
    return (atlas_hash(seed, x, z) & 0xffff) / 65535.0;
}

static double clamp(double t) { return fmin(1.0, fmax(0.0, t)); }

static double smooth(double t)
{
    t = clamp(t);
    return t * t * (3 - 2 * t);
}

double atlas_noise(uint32_t seed, int tag, double x, double z)
{
    int i = (int)floor(x), j = (int)floor(z);
    double tx = smooth(x - i), tz = smooth(z - j);
    uint32_t h = seed * 977u + tag;
    return (unit(h, i, j) * (1 - tx) + unit(h, i + 1, j) * tx) * (1 - tz)
        + (unit(h, i, j + 1) * (1 - tx) + unit(h, i + 1, j + 1) * tx) * tz;
}

static double ridge(uint32_t seed, int tag, double x, double z)
{
    return 1 - fabs(2 * atlas_noise(seed, tag, x, z) - 1);
}

// On the bounded atlas coordinates, compensate both the sum of squares and
// the square root to match the reference's near-correctly rounded math.hypot.
double atlas_length(double x, double z)
{
    double xx = x * x, zz = z * z, sum = xx + zz;
    double root = sqrt(sum);
    if (!root)
        return 0;
    double error = (fmax(xx, zz) - sum) + fmin(xx, zz);
    error += fma(x, x, -xx) + fma(z, z, -zz);
    return root + (fma(-root, root, sum) + error) / (2 * root);
}

static void protect(double *keep, AtlasSite site, double radius)
{
    int reach = (int)((radius + 100) / CELL) + 1;
    for (int j = site.j - reach; j <= site.j + reach; ++j) {
        for (int i = site.i - reach; i <= site.i + reach; ++i) {
            if (i < 0 || j < 0 || i >= S || j >= S)
                continue;
            double d = atlas_length(i - site.i, j - site.j) * CELL;
            int k = j * S + i;
            keep[k] = fmin(keep[k], smooth((d - radius) / 100));
        }
    }
}

static void domes(const TerrainAtlas *a, double *heights, const double *keep)
{
    const double radians = 0.017453292519943295;
    double ca = boat_route_cos(a->grain_deg * radians), sa = boat_route_sin(a->grain_deg * radians);
    double ex = boat_route_cos(a->exposure_deg * radians),
           ey = boat_route_sin(a->exposure_deg * radians);
    double wave = fmax(8, a->wave_m / CELL * 1.4);
    for (int k = 0; k < ATLAS_COUNT; ++k) {
        double h = a->elev[k] / 1000.0;
        if (h > 1) {
            int x = k % S, y = k / S;
            double u = (x * ca + y * sa) / (wave * 3.2), v = (-x * sa + y * ca) / wave;
            double n = 0.65 * atlas_noise(a->seed, 1, u, v)
                + 0.35 * atlas_noise(a->seed, 2, u * 2.3 + 7, v * 2.1 + 3);
            double dome = 32 * smooth((h - 5) / 24) * (0.25 + 1.15 * n);
            double expo = ((x - S / 2.0) * ex + (y - S / 2.0) * ey) / (S / 2.0);
            double shoulder = 8 * tanh(h / 5) * clamp(0.35 + 0.9 * expo);
            h = fmax(h, fmin(64, h + keep[k] * (dome + shoulder)));
        }
        heights[k] = fmax(0.5, h);
    }
}

static void relief(const TerrainAtlas *a, double *heights, const double *keep)
{
    AtlasRelief r = a->relief;
    for (int k = 0; k < ATLAS_COUNT; ++k) {
        double h = a->elev[k] / 1000.0;
        if (h <= r.onset)
            continue;
        int x = k % S, y = k / S;
        double n = atlas_noise(a->seed, 31, x / r.noise_cells, y / r.noise_cells);
        double crest = ridge(a->seed, 32, x / r.ridge_cells, y / r.ridge_cells);
        heights[k] += keep[k] * r.gain * smooth((h - r.onset) / r.ramp)
            * (r.base + r.noise * n + r.ridge * crest * crest);
    }
}

// Two-pass chamfer in cells, with water as the source.
static void shore_cells(const int32_t *elev, double *d)
{
    for (int k = 0; k < ATLAS_COUNT; ++k)
        d[k] = elev[k] > 0 ? 2 * S : 0;
    for (int step = 1; step >= -1; step -= 2) {
        for (int k = step > 0 ? 0 : ATLAS_COUNT - 1; k >= 0 && k < ATLAS_COUNT; k += step) {
            if (!d[k])
                continue;
            int i = k % S - step, j = k / S - step;
            if (i >= 0 && i < S)
                d[k] = fmin(d[k], d[k - step] + 1);
            if (j < 0 || j >= S)
                continue;
            int back = k - step * S;
            d[k] = fmin(d[k], d[back] + 1);
            if (k % S > 0)
                d[k] = fmin(d[k], d[back - 1] + sqrt(2));
            if (k % S + 1 < S)
                d[k] = fmin(d[k], d[back + 1] + sqrt(2));
        }
    }
}

double atlas_segment_distance(AtlasPoint a, AtlasPoint b, double x, double z)
{
    double u = b.x - a.x, v = b.z - a.z, n = u * u + v * v;
    double t = n == 0 ? 0 : clamp(((x - a.x) * u + (z - a.z) * v) / n);
    return atlas_length(x - a.x - t * u, z - a.z - t * v);
}

double atlas_distance(const AtlasStamp *s, double x, double z)
{
    if (s->count == 1)
        return atlas_length(x - s->points[0].x, z - s->points[0].z);
    double best = INFINITY;
    for (int i = 1; i < s->count; ++i)
        best = fmin(best, atlas_segment_distance(s->points[i - 1], s->points[i], x, z));
    return best;
}

static double profile(const AtlasStamp *s, uint32_t seed, double x, double z)
{
    double w = 0.55 * s->rough * s->radius, p = s->radius * 0.8;
    double bx = w * (atlas_noise(seed, 41, x / p, z / p) - 0.5)
        + 0.45 * w * (atlas_noise(seed, 42, x * 2.7 / p, z * 2.7 / p) - 0.5);
    double bz = w * (atlas_noise(seed, 43, x / p, z / p) - 0.5)
        + 0.45 * w * (atlas_noise(seed, 44, x * 2.7 / p, z * 2.7 / p) - 0.5);
    double t = atlas_distance(s, x + bx, z + bz) / s->radius;
    if (t >= 1)
        return 0;
    double coarse = ridge(seed, 45, x / 190, z / 190), fine = ridge(seed, 46, x / 70, z / 70);
    double cut = s->rough * (0.65 * (1 - coarse) + 0.35 * (1 - fine));
    return s->height * pow(1 - t, s->sharp) * (1 - cut);
}

static double drop(const AtlasStamp *s, uint32_t seed, double x, double z)
{
    double w = smooth((1 - atlas_distance(s, x, z) / s->radius) / 0.55);
    if (!w)
        return 0;
    double cleft = ridge(seed, 50, x / 40, z / 40);
    double cut = 0.5 * atlas_noise(seed, 49, x / 130, z / 130) + 0.5 * (1 - cleft);
    return s->height * w * (1 - s->rough * cut);
}

typedef struct {
    double x0, z0, x1, z1;
} Extent;

static Extent extent(const AtlasStamp *s)
{
    double x = s->points[0].x, z = s->points[0].z;
    Extent b = { x, z, x, z };
    for (int i = 1; i < s->count; ++i) {
        b.x0 = fmin(b.x0, s->points[i].x);
        b.x1 = fmax(b.x1, s->points[i].x);
        b.z0 = fmin(b.z0, s->points[i].z);
        b.z1 = fmax(b.z1, s->points[i].z);
    }
    // Include both components of the plan bend.
    double reach = s->radius * (1 + 0.8 * s->rough);
    return (Extent) { b.x0 - reach, b.z0 - reach, b.x1 + reach, b.z1 + reach };
}

static bool touches_land(const int32_t *elev, int i, int j)
{
    for (int y = j - 1; y <= j + 1; ++y)
        for (int x = i - 1; x <= i + 1; ++x)
            if (x >= 0 && x < S && y >= 0 && y < S && elev[y * S + x] > 0)
                return true;
    return false;
}

static void stamp_heights(const TerrainAtlas *a, double *heights, AtlasScratch *work)
{
    Extent bounds[ATLAS_STAMPS];
    for (int n = 0; n < a->stamp_count; ++n)
        bounds[n] = extent(&a->stamps[n]);
    shore_cells(a->elev, work->inland);
    for (int k = 0; k < ATLAS_COUNT; ++k) {
        int i = k % S, j = k / S;
        double keep = work->keep[k];
        // Interpolated land vertices at the foot of a sea cliff also sample
        // adjacent water cells. Only heights change, never the raw contour.
        bool land = a->elev[k] > 0;
        if (!keep || (!land && !touches_land(a->elev, i, j)))
            continue;
        double x = (a->ox - i) * CELL, z = (a->oy - j) * CELL;
        double top = heights[k], foot = 0, slope = 0.85;
        for (int n = 0; n < a->stamp_count; ++n) {
            Extent b = bounds[n];
            if (x < b.x0 || x > b.x1 || z < b.z0 || z > b.z1)
                continue;
            const AtlasStamp *s = &a->stamps[n];
            if (s->kind == ATLAS_SEA_CLIFF)
                foot = fmax(foot, drop(s, a->seed, x, z));
            else if (s->kind == ATLAS_CLIFF) {
                // Overlapping cliff slopes blend in recipe order.
                double d = atlas_distance(s, x, z);
                slope += (s->slope - slope) * smooth((s->radius - d) / (0.35 * s->radius));
            } else if (land)
                top = fmax(top, profile(s, a->seed, x, z));
        }
        if (top > heights[k]) {
            double gully = 0.45 + 0.9 * atlas_noise(a->seed, 47, x / 170, z / 170)
                + 0.25 * atlas_noise(a->seed, 48, x / 60, z / 60);
            double rise = slope * gully * fmax(0, (work->inland[k] - 0.5) * CELL - 10) + foot;
            heights[k] += keep * fmax(0, fmin(top, rise) - heights[k]);
        }
        heights[k] += keep * fmax(0, foot - heights[k]);
    }
}

// Index an increasing simulation crop in the decreasing full atlas.
static int crop(int i, int j)
{
    int last = ATLAS_HALO + C - 1;
    return (last - j) * S + last - i;
}

static bool inland(const int32_t *elev, int k)
{
    for (int j = -ATLAS_RINGS; j <= ATLAS_RINGS; ++j)
        for (int i = -ATLAS_RINGS; i <= ATLAS_RINGS; ++i)
            if (elev[k + j * S + i] <= 0)
                return false;
    return true;
}

static bool mountain(const TerrainAtlas *a, AtlasFields *f)
{
    enum { SIDE = TERRAIN_PATCH_SIDE, COUNT = TERRAIN_PATCH_COUNT, OFFSET = SIDE / 2 * CELL };
    int x = a->mountain.x, z = a->mountain.z;
    if (a->mountain.radius != 400 || x % CELL || z % CELL)
        return false;
    int left = a->ox - x / CELL - SIDE / 2, top = a->oy - z / CELL - SIDE / 2;
    if (left < ATLAS_HALO || top < ATLAS_HALO || left + SIDE > ATLAS_HALO + C
        || top + SIDE > ATLAS_HALO + C)
        return false;
    float before[COUNT], after[COUNT];
    for (int k = 0; k < COUNT; ++k) {
        int i = left + k % SIDE, j = top + k / SIDE;
        before[k] = (float)f->heights[j * S + i];
        f->patch[k] = f->eligible[(ATLAS_HALO + C - 1 - j) * C + ATLAS_HALO + C - 1 - i];
    }
    TerrainField field = { SIDE, SIDE, x + OFFSET, z + OFFSET, -CELL, -CELL, before, COUNT,
        f->patch, COUNT, after, COUNT };
    TerrainSeed seed = { TERRAIN_VERSION, a->seed };
    if (!f->patch[COUNT / 2] || !terrain_mountain(&field, seed, a->mountain))
        return false;
    for (int k = 0; k < COUNT; ++k) {
        f->raised[k] = after[k] > before[k];
        if (f->raised[k])
            f->heights[(top + k / SIDE) * S + left + k % SIDE] = after[k];
    }
    return true;
}

static void ground_table(const TerrainAtlas *a, AtlasFields *f)
{
    for (int j = 0; j < ATLAS_GROUND; ++j) {
        for (int i = 0; i < ATLAS_GROUND; ++i) {
            int k = crop(2 * i, 2 * j);
            double top = 0;
            // Keep the one-cell halo even around the perimeter of the crop.
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    int p = k + dz * S + dx;
                    if (a->elev[p] > 0)
                        top = fmax(top, f->heights[p]);
                }
            }
            // The helper runs in the default rounding mode (ties to even).
            f->ground[j * ATLAS_GROUND + i] = (uint16_t)nearbyint(top * 100);
        }
    }
}

static bool valid(const TerrainAtlas *a)
{
    if (!a || a->ox < 0 || a->ox >= S || a->oy < 0 || a->oy >= S || a->site_count < 0
        || a->site_count > ATLAS_SITES || a->stamp_count < 0 || a->stamp_count > ATLAS_STAMPS
        || !isfinite(a->grain_deg) || !isfinite(a->exposure_deg) || !isfinite(a->wave_m)
        || !(a->village_shelf >= 0 && a->village_shelf <= 400))
        return false;
    const AtlasRelief *r = &a->relief;
    if (r->gain && !(r->noise_cells >= 1 && r->ridge_cells >= 1 && r->ramp >= 0.5))
        return false;
    for (int n = 0; n < a->site_count; ++n) {
        AtlasSite s = a->sites[n];
        if (s.role < ATLAS_VILLAGE || s.role > ATLAS_BOATHOUSE || s.i < 0 || s.i >= S || s.j < 0
            || s.j >= S)
            return false;
    }
    for (int n = 0; n < a->stamp_count; ++n) {
        const AtlasStamp *s = &a->stamps[n];
        if (s->kind < ATLAS_PEAK || s->kind > ATLAS_SEA_CLIFF || s->count < 1
            || s->count > ATLAS_POINTS || !(s->radius >= 32 && s->radius <= 3000)
            || !(s->rough >= 0 && s->rough <= 1))
            return false;
    }
    return true;
}

bool terrain_atlas_fields(const TerrainAtlas *a, AtlasFields *f, AtlasScratch *work)
{
    if (!valid(a) || !f || !work)
        return false;
    static const int shelf[] = { 75, 70, 80, 45 }, rough[] = { 270, 190, 190, 140 };
    for (int k = 0; k < ATLAS_COUNT; ++k)
        work->keep[k] = f->rough_keep[k] = 1;
    for (int n = 0; n < a->site_count; ++n) {
        AtlasSite s = a->sites[n];
        protect(work->keep, s, shelf[s.role]);
        protect(f->rough_keep, s, rough[s.role]);
    }
    domes(a, f->heights, work->keep);
    // The wider village shelf affects only recipe relief and stamps.
    for (int n = 0; n < a->site_count; ++n)
        if (a->village_shelf && a->sites[n].role == ATLAS_VILLAGE)
            protect(work->keep, a->sites[n], shelf[ATLAS_VILLAGE] + a->village_shelf);
    if (a->relief.gain)
        relief(a, f->heights, work->keep);
    if (a->stamp_count)
        stamp_heights(a, f->heights, work);
    for (int k = 0; k < ATLAS_COUNT; ++k)
        if (!(f->heights[k] >= 0 && f->heights[k] <= 655.35))
            return false;
    for (int n = 0; n < TERRAIN_RANGE_COUNT; ++n) {
        int k = crop(n % C, n / C);
        f->eligible[n] = work->keep[k] == 1 && f->rough_keep[k] > 0 && inland(a->elev, k);
    }
    if (a->mountain.radius && !mountain(a, f))
        return false;
    ground_table(a, f);
    return true;
}
