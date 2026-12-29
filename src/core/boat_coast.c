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

bool boat_coast_init(BoatCoast *c, const BoatMap *map)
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
    // Sweep downwind. Incoming D swell travels toward decreasing render X and Z.
    // Spread energy over adjacent rays (mean dx/dz = .27/.32). The shore blocks
    // transmission and open fetch gradually rebuilds the sea in the lee.
    float *incoming = malloc((w + 2) * sizeof(*incoming));
    float *exposed = malloc((w + 2) * sizeof(*exposed));
    if (!incoming || !exposed) {
        free(incoming);
        free(exposed);
        free(water);
        free(d);
        boat_coast_destroy(c);
        return false;
    }
    for (int x = 0; x < w + 2; x++)
        incoming[x] = exposed[x] = 1;
    for (int z = h - 1; z >= 0; --z)
        for (int x = 0; x < w; ++x) {
            int i = z * w + x;
            float energy
                = .25625f * incoming[x] + .64375f * incoming[x + 1] + .1f * incoming[x + 2];
            incoming[x] = d[i] == 0 ? 0 : fminf(1, energy + 1.f / 110);
            float exp_energy
                = .25625f * exposed[x] + .64375f * exposed[x + 1] + .1f * exposed[x + 2];
            bool land = !water[i] || d[i] == 0;
            exposed[x] = land ? 0 : fminf(1, exp_energy + 1.f / 110);
            // Lock all four corners of cells touching the shoreline to mean water.
            // Shorten incident waves approaching land by advancing their phase there.
            // Keep island interiors at zero gain / full advance so GPU upwind probes
            // never read phantom open-water energy through land.
            float gain = water[i] ? ramp(d[i], 8, 36) * (.06f + .94f * incoming[x]) : 0.f;
            float advance = water[i] ? 1 - ramp(d[i], 8, 48) : 1.f;
            nodes[i] = (uint16_t)(lroundf(255 * gain) | (lroundf(255 * advance) << 8));
            exposure[i] = (uint8_t)lroundf(255 * boat_clamp(land ? exp_energy : exposed[x], 0, 1));
        }
    free(incoming);
    free(exposed);
    free(water);
    free(d);
    return true;
}

void boat_coast_destroy(BoatCoast *c)
{
    free(c->nodes);
    free(c->exposure);
    *c = (BoatCoast) { 0 };
}

static uint16_t node(const BoatCoast *c, int x, int z)
{
    return x >= 0 && x < c->width && z >= 0 && z < c->height ? c->nodes[z * c->width + x] : 255;
}

static float exposure_node(const BoatCoast *c, int x, int z)
{
    if (!c->exposure)
        return (node(c, x, z) & 255) / 255.f;
    return x >= 0 && x < c->width && z >= 0 && z < c->height ? c->exposure[z * c->width + x] / 255.f
                                                             : 1.f;
}

BoatCoastSample boat_coast_sample(const BoatCoast *c, BoatVec2 p)
{
    float x = (-p.x - c->origin.x) / STEP, z = (p.y - c->origin.y) / STEP;
    if (!(x >= -1 && x < c->width && z >= -1 && z < c->height))
        return (BoatCoastSample) { .gain = 1, .exposure = 1 };
    int i = (int)floorf(x), j = (int)floorf(z);
    x -= i;
    z -= j;
    uint16_t a = node(c, i, j), b = node(c, i + 1, j), d = node(c, i, j + 1),
             e = node(c, i + 1, j + 1);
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
    float ea = exposure_node(c, i, j), eb = exposure_node(c, i + 1, j),
          ed = exposure_node(c, i, j + 1), ee = exposure_node(c, i + 1, j + 1);
    s.exposure = boat_lerp(boat_lerp(ea, eb, x), boat_lerp(ed, ee, x), z);
    return s;
}

void boat_coast_window(BoatCoastWindow *out, const BoatCoast *c, BoatVec2 center)
{
    *out = (BoatCoastWindow) { 0 };
    if (!c)
        return;
    int x = (int)floorf((center.x - c->origin.x) / STEP) - WINDOW / 2;
    int z = (int)floorf((center.y - c->origin.y) / STEP) - WINDOW / 2;
    out->rect[0] = c->origin.x + x * STEP;
    out->rect[1] = c->origin.y + z * STEP;
    out->rect[2] = 1.f / STEP;
    for (int j = 0; j < WINDOW; j++)
        for (int i = 0; i < WINDOW; i += 2)
            out->nodes[(j * WINDOW + i) / 2]
                = node(c, x + i, z + j) | ((uint32_t)node(c, x + i + 1, z + j) << 16);
}
