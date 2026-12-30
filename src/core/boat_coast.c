#include "core/boat_coast.h"
#include "core/boat_math.h"

#include <math.h>
#include <stdlib.h>

enum { STEP = 4, WINDOW = 48 };

static float ramp(float distance, float start, float end)
{
    float t = boat_clamp((distance - start) / (end - start), 0, 1);
    return t * t * (3 - 2 * t);
}

static float edge2d(BoatVec2 a, BoatVec2 b, BoatVec2 p)
{
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

// Rasterize navigable water triangles onto the 4 m coast grid so island interiors
// have zero distance and zero incoming swell energy. Open ocean outside the play
// limit remains open water.
static void mark_water(const BoatCoast *c, const BoatMap *map, uint8_t *water)
{
    const Mesh3D *mesh = map->description->mesh;
    for (size_t i = 0; i < map->water_count; ++i) {
        const Triangle3D *t = &mesh->triangles[i];
        BoatVec3 va = mesh->vertices[t->vertices[0]];
        BoatVec3 vb = mesh->vertices[t->vertices[1]];
        BoatVec3 vc = mesh->vertices[t->vertices[2]];
        BoatVec2 a = { va.x, va.z }, b = { vb.x, vb.z }, p = { vc.x, vc.z };
        float area = edge2d(a, b, p);
        if (fabsf(area) < 1e-6f)
            continue;
        if (area < 0) {
            BoatVec2 tmp = b;
            b = p;
            p = tmp;
            area = -area;
        }
        float min_x = fminf(a.x, fminf(b.x, p.x)), max_x = fmaxf(a.x, fmaxf(b.x, p.x));
        float min_z = fminf(a.y, fminf(b.y, p.y)), max_z = fmaxf(a.y, fmaxf(b.y, p.y));
        int x0 = (int)floorf((min_x - c->origin.x) / STEP);
        int x1 = (int)ceilf((max_x - c->origin.x) / STEP);
        int z0 = (int)floorf((min_z - c->origin.y) / STEP);
        int z1 = (int)ceilf((max_z - c->origin.y) / STEP);
        x0 = x0 < 0 ? 0 : x0;
        z0 = z0 < 0 ? 0 : z0;
        x1 = x1 >= c->width ? c->width - 1 : x1;
        z1 = z1 >= c->height ? c->height - 1 : z1;
        float eps = -1e-4f * area;
        for (int z = z0; z <= z1; ++z) {
            float pz = c->origin.y + z * STEP;
            for (int x = x0; x <= x1; ++x) {
                BoatVec2 q = { c->origin.x + x * STEP, pz };
                if (edge2d(a, b, q) >= eps && edge2d(b, p, q) >= eps && edge2d(p, a, q) >= eps)
                    water[z * c->width + x] = 1;
            }
        }
    }
    if (map->description->ocean) {
        for (int z = 0; z < c->height; ++z) {
            float pz = c->origin.y + z * STEP;
            for (int x = 0; x < c->width; ++x) {
                float px = c->origin.x + x * STEP;
                if (boat_ocean_clearance(map->description->ocean, (BoatVec2) { -px, pz }, NULL) < 0)
                    water[z * c->width + x] = 1;
            }
        }
    }
}

// Seed a continuous barrier even where a long straight shore crosses the grid
// diagonally. Ignore the artificial ocean perimeter beyond the play limit.
static void mark_shores(const BoatCoast *c, const BoatMap *map, float *distance)
{
    const BoatVec3 *v = map->description->mesh->vertices;
    for (size_t i = 0; i < map->shore_count; i++) {
        BoatVec3 a = v[map->shore[i].a], b = v[map->shore[i].b];
        int n = 1 + (int)(hypotf(b.x - a.x, b.z - a.z) * 2 / STEP);
        for (int j = 0; j <= n; j++) {
            BoatVec3 p = boat_vec3_lerp(a, b, (float)j / n);
            if (boat_ocean_clearance(map->description->ocean, (BoatVec2) { -p.x, p.z }, NULL)
                < -STEP)
                continue;
            int x = (int)roundf((p.x - c->origin.x) / STEP);
            int z = (int)roundf((p.z - c->origin.y) / STEP);
            if (x >= 0 && x < c->width && z >= 0 && z < c->height)
                distance[z * c->width + x] = 0;
        }
    }
}

// A long line of sight up a narrow sound is enough to rebuild waves in the
// directional sweep. Limit that swell by the surrounding area of open water.
// Count land in a sliding square, treating the ocean beyond the grid as water.
// Both output arrays are available as scratch before the sweep packs each node.
static void measure_openness(BoatCoast *c, const uint8_t *water)
{
    enum { R = 512 / STEP, SIDE = 2 * R + 1 };
    int w = c->width, h = c->height;
    for (int z = 0; z < h; ++z) {
        int land = 0;
        for (int x = -R; x < w; ++x) {
            if (x + R < w)
                land += !water[z * w + x + R];
            if (x > R)
                land -= !water[z * w + x - R - 1];
            if (x >= 0)
                c->nodes[z * w + x] = (uint16_t)land;
        }
    }
    for (int x = 0; x < w; ++x) {
        int land = 0;
        for (int z = -R; z < h; ++z) {
            if (z + R < h)
                land += c->nodes[(z + R) * w + x];
            if (z > R)
                land -= c->nodes[(z - R - 1) * w + x];
            if (z >= 0) {
                float open = 1 - (float)land / (SIDE * SIDE);
                float scale = .22f + .78f * ramp(open, .45f, .78f);
                c->exposure[z * w + x] = (uint8_t)lroundf(255 * scale);
            }
        }
    }
}

static const float DEFAULT_WIND_X = 0.27f;
static const float DEFAULT_WIND_Z = -0.32f;

bool boat_coast_init_wind(BoatCoast *c, const BoatMap *map, float dir_x, float dir_z)
{
    *c = (BoatCoast) { 0 };
    if (!boat_map_ready(map))
        return false;
    const BoatMapGrid *g = &map->grid;
    float columns = ceilf(g->columns * g->cell_size / STEP),
          rows = ceilf(g->rows * g->cell_size / STEP);
    if (!(columns > 0 && columns <= 4096 && rows > 0 && rows <= 4096))
        return false;
    int w = (int)columns + 1, h = (int)rows + 1;
    size_t count = (size_t)w * h;
    float *d = malloc(count * sizeof(*d));
    uint8_t *water = calloc(count, sizeof(*water));
    uint16_t *nodes = malloc(count * sizeof(*nodes));
    uint8_t *exposure = malloc(count * sizeof(*exposure));
    if (!d || !water || !nodes || !exposure) {
        free(d);
        free(water);
        free(nodes);
        free(exposure);
        return false;
    }
    *c = (BoatCoast) { { g->origin_x, g->origin_z }, w, h, nodes, exposure };
    mark_water(c, map, water);
    measure_openness(c, water);
    for (size_t i = 0; i < count; i++)
        d[i] = 64.f;
    mark_shores(c, map, d);
    // Two chamfer sweeps approximate distance to the nearest bank in metres.
    for (int dir = 1; dir >= -1; dir -= 2)
        for (int z = dir > 0 ? 0 : h - 1; z >= 0 && z < h; z += dir)
            for (int x = dir > 0 ? 0 : w - 1; x >= 0 && x < w; x += dir) {
                int i = z * w + x;
                if (x - dir >= 0 && x - dir < w)
                    d[i] = fminf(d[i], d[i - dir] + STEP);
                if (z - dir < 0 || z - dir >= h)
                    continue;
                int prev = i - dir * w;
                d[i] = fminf(d[i], d[prev] + STEP);
                if (x > 0)
                    d[i] = fminf(d[i], d[prev - 1] + STEP * 1.414214f);
                if (x + 1 < w)
                    d[i] = fminf(d[i], d[prev + 1] + STEP * 1.414214f);
            }
    // Sweep downwind in coast-grid (render) X/Z where render_x = -sim_x, render_z = sim_z.
    // Match the default Trial D rebuild fetch (~575.7 m) and physical angular diffraction
    // spread across all 360 degrees.
    float len = hypotf(dir_x, dir_z);
    if (!(len > 1e-6f)) {
        dir_x = DEFAULT_WIND_X;
        dir_z = DEFAULT_WIND_Z;
        len = hypotf(dir_x, dir_z);
    }
    float rx = -dir_x / len, rz = dir_z / len;
    const float default_cos = 0.32f / hypotf(DEFAULT_WIND_X, DEFAULT_WIND_Z);
    const float rebuild_fetch_m = 110.f * STEP / default_cos;
    const float diffusion_base = (0.15625f * (1.f - 0.15625f) + 0.2f) * default_cos;

    bool major_z = fabsf(rz) >= fabsf(rx);
    int major_len = major_z ? h : w;
    int minor_len = major_z ? w : h;
    int major_step = (major_z ? rz : rx) >= 0 ? 1 : -1;
    float major_cos = major_z ? fabsf(rz) : fabsf(rx);
    float slope = -(major_z ? rx : rz) / major_cos;
    float rebuild = (STEP / major_cos) / rebuild_fetch_m;

    int m = (int)floorf(slope + 0.5f);
    float r = slope - (float)m;
    float ar = fabsf(r);
    float v_target = diffusion_base / major_cos;
    float alpha = fmaxf(0.f, 0.5f * (v_target - ar * (1.f - ar)));
    float w_lo = (r < 0 ? -r : 0.f) + alpha;
    float w_mid = 1.f - ar - 2.f * alpha;
    float w_hi = (r > 0 ? r : 0.f) + alpha;

    float *prev_in = malloc((size_t)minor_len * sizeof(*prev_in));
    float *cur_in = malloc((size_t)minor_len * sizeof(*cur_in));
    float *prev_exp = malloc((size_t)minor_len * sizeof(*prev_exp));
    float *cur_exp = malloc((size_t)minor_len * sizeof(*cur_exp));
    if (!prev_in || !cur_in || !prev_exp || !cur_exp) {
        free(prev_in);
        free(cur_in);
        free(prev_exp);
        free(cur_exp);
        free(water);
        free(d);
        boat_coast_destroy(c);
        return false;
    }
    for (int t = 0; t < minor_len; ++t)
        prev_in[t] = prev_exp[t] = 1.f;

    int major_start = major_step > 0 ? 0 : major_len - 1;
    for (int step = 0; step < major_len; ++step) {
        int maj = major_start + step * major_step;
        for (int t = 0; t < minor_len; ++t) {
            int t0 = t + m - 1, t1 = t + m, t2 = t + m + 1;
            float in0 = (t0 >= 0 && t0 < minor_len) ? prev_in[t0] : 1.f;
            float in1 = (t1 >= 0 && t1 < minor_len) ? prev_in[t1] : 1.f;
            float in2 = (t2 >= 0 && t2 < minor_len) ? prev_in[t2] : 1.f;
            float exp0 = (t0 >= 0 && t0 < minor_len) ? prev_exp[t0] : 1.f;
            float exp1 = (t1 >= 0 && t1 < minor_len) ? prev_exp[t1] : 1.f;
            float exp2 = (t2 >= 0 && t2 < minor_len) ? prev_exp[t2] : 1.f;

            int x = major_z ? t : maj;
            int z = major_z ? maj : t;
            int i = z * w + x;
            float energy = w_lo * in0 + w_mid * in1 + w_hi * in2;
            cur_in[t] = d[i] == 0 ? 0 : fminf(1.f, energy + rebuild);
            float exp_energy = w_lo * exp0 + w_mid * exp1 + w_hi * exp2;
            bool land = !water[i] || d[i] == 0;
            cur_exp[t] = land ? 0 : fminf(1.f, exp_energy + rebuild);
            // Lock all four corners of cells touching the shoreline to mean water.
            // Shorten incident waves approaching land by advancing their phase there.
            // Keep island interiors at zero gain / full advance so GPU upwind probes
            // never read phantom open-water energy through land.
            float scale = exposure[i] / 255.f;
            float gain = water[i] ? ramp(d[i], 8, 36) * (.06f + .94f * cur_in[t]) * scale : 0.f;
            float advance = water[i] ? 1 - ramp(d[i], 8, 48) : 1.f;
            nodes[i] = (uint16_t)(lroundf(255 * gain) | (lroundf(255 * advance) << 8));
            exposure[i]
                = (uint8_t)lroundf(255 * scale * boat_clamp(land ? exp_energy : cur_exp[t], 0, 1));
        }
        float *tmp = prev_in;
        prev_in = cur_in;
        cur_in = tmp;
        tmp = prev_exp;
        prev_exp = cur_exp;
        cur_exp = tmp;
    }
    free(prev_in);
    free(cur_in);
    free(prev_exp);
    free(cur_exp);
    free(water);
    free(d);
    return true;
}

bool boat_coast_init(BoatCoast *c, const BoatMap *map)
{
    return boat_coast_init_wind(c, map, DEFAULT_WIND_X, DEFAULT_WIND_Z);
}

void boat_coast_destroy(BoatCoast *c)
{
    free(c->nodes);
    free(c->exposure);
    *c = (BoatCoast) { 0 };
}

static uint16_t node(const BoatCoast *c, int x, int z)
{
    if (!c || !c->nodes)
        return 255;
    return x >= 0 && x < c->width && z >= 0 && z < c->height ? c->nodes[z * c->width + x] : 255;
}

static uint16_t blended_node(
    const BoatCoast *a, const BoatCoast *b, float blend, int x, int z, int bx_off, int bz_off)
{
    uint16_t na = node(a, x, z);
    if (!b || blend <= 0.f)
        return na;
    uint16_t nb = node(b, x + bx_off, z + bz_off);
    if (blend >= 1.f)
        return nb;
    // Shared uint8 quantization for both CPU sampling and GPU BoatCoastWindow packing.
    float ga = (float)(na & 255u), gb = (float)(nb & 255u);
    float aa = (float)((na >> 8) & 255u), ab = (float)((nb >> 8) & 255u);
    uint32_t g = (uint32_t)lroundf(ga + (gb - ga) * blend);
    uint32_t adv = (uint32_t)lroundf(aa + (ab - aa) * blend);
    return (uint16_t)(g | (adv << 8));
}

static float exposure_node(const BoatCoast *c, int x, int z)
{
    if (!c)
        return 1.f;
    if (!c->exposure)
        return (node(c, x, z) & 255) / 255.f;
    return x >= 0 && x < c->width && z >= 0 && z < c->height ? c->exposure[z * c->width + x] / 255.f
                                                             : 1.f;
}

static float blended_exposure_node(
    const BoatCoast *a, const BoatCoast *b, float blend, int x, int z, int bx_off, int bz_off)
{
    float ea = exposure_node(a, x, z);
    if (!b || blend <= 0.f)
        return ea;
    float eb = exposure_node(b, x + bx_off, z + bz_off);
    if (blend >= 1.f)
        return eb;
    return boat_lerp(ea, eb, blend);
}

BoatCoastSample boat_coast_sample_blend(
    const BoatCoast *c, const BoatCoast *next, float blend, BoatVec2 p)
{
    if (!c && !next)
        return (BoatCoastSample) { .gain = 1, .exposure = 1 };
    blend = boat_clamp(blend, 0.f, 1.f);
    const BoatCoast *ref = c ? c : next;
    int bx_off = next ? (int)lroundf((ref->origin.x - next->origin.x) / STEP) : 0;
    int bz_off = next ? (int)lroundf((ref->origin.y - next->origin.y) / STEP) : 0;
    float x = (-p.x - ref->origin.x) / STEP, z = (p.y - ref->origin.y) / STEP;
    if (!(x >= -1 && x < ref->width && z >= -1 && z < ref->height))
        return (BoatCoastSample) { .gain = 1, .exposure = 1 };
    int i = (int)floorf(x), j = (int)floorf(z);
    x -= i;
    z -= j;
    uint16_t a = blended_node(c, next, blend, i, j, bx_off, bz_off);
    uint16_t b = blended_node(c, next, blend, i + 1, j, bx_off, bz_off);
    uint16_t d = blended_node(c, next, blend, i, j + 1, bx_off, bz_off);
    uint16_t e = blended_node(c, next, blend, i + 1, j + 1, bx_off, bz_off);
    BoatCoastSample s = { 0 };
    for (int channel = 0; channel < 2; channel++) {
        float k = (channel ? 5.f : 1.f) / 255;
        float aa = (a & 255) * k, bb = (b & 255) * k, dd = (d & 255) * k, ee = (e & 255) * k;
        float value = boat_lerp(boat_lerp(aa, bb, x), boat_lerp(dd, ee, x), z);
        BoatVec2 gradient
            = { -boat_lerp(bb - aa, ee - dd, z) / STEP, boat_lerp(dd - aa, ee - bb, x) / STEP };
        if (channel) {
            s.advance = value;
            s.advance_gradient = gradient;
        } else {
            s.gain = value;
            s.gain_gradient = gradient;
        }
        a >>= 8;
        b >>= 8;
        d >>= 8;
        e >>= 8;
    }
    float ea = blended_exposure_node(c, next, blend, i, j, bx_off, bz_off);
    float eb = blended_exposure_node(c, next, blend, i + 1, j, bx_off, bz_off);
    float ed = blended_exposure_node(c, next, blend, i, j + 1, bx_off, bz_off);
    float ee = blended_exposure_node(c, next, blend, i + 1, j + 1, bx_off, bz_off);
    s.exposure = boat_lerp(boat_lerp(ea, eb, x), boat_lerp(ed, ee, x), z);
    return s;
}

BoatCoastSample boat_coast_sample(const BoatCoast *c, BoatVec2 p)
{
    return boat_coast_sample_blend(c, NULL, 0.f, p);
}

void boat_coast_window_blend(
    BoatCoastWindow *out, const BoatCoast *c, const BoatCoast *next, float blend, BoatVec2 center)
{
    *out = (BoatCoastWindow) { 0 };
    if (!c && !next)
        return;
    blend = boat_clamp(blend, 0.f, 1.f);
    const BoatCoast *ref = c ? c : next;
    int bx_off = next ? (int)lroundf((ref->origin.x - next->origin.x) / STEP) : 0;
    int bz_off = next ? (int)lroundf((ref->origin.y - next->origin.y) / STEP) : 0;
    int x = (int)floorf((center.x - ref->origin.x) / STEP) - WINDOW / 2;
    int z = (int)floorf((center.y - ref->origin.y) / STEP) - WINDOW / 2;
    out->rect[0] = ref->origin.x + x * STEP;
    out->rect[1] = ref->origin.y + z * STEP;
    out->rect[2] = 1.f / STEP;
    for (int j = 0; j < WINDOW; j++)
        for (int i = 0; i < WINDOW; i += 2) {
            uint16_t lo = blended_node(c, next, blend, x + i, z + j, bx_off, bz_off);
            uint16_t hi = blended_node(c, next, blend, x + i + 1, z + j, bx_off, bz_off);
            out->nodes[(j * WINDOW + i) / 2] = lo | ((uint32_t)hi << 16);
        }
}

void boat_coast_window(BoatCoastWindow *out, const BoatCoast *c, BoatVec2 center)
{
    boat_coast_window_blend(out, c, NULL, 0.f, center);
}
