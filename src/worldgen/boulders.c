#include "worldgen/boulders.h"

#include "core/boat_route_math.h"
#include "worldgen/world_random.h"

#include <math.h>
#include <stdlib.h>

#define CLEAR 6.0 // Between a rock and whatever stands there.
#define STEEP 1.2 // Rise per metre of a shore that is a cliff.
#define SEA_FLOOR (-0.35) // Rocks in the water stand on this, so they break the surface.
#define WET_TOP 0.5 // Rocks on lower ground have a dark band.
#define SMALL 0.9 // Radius below which a rock has no waist.
#define BASE (-1.4) // The deepest a rock reaches.

enum { STREAM = 0x10000 }; // Apart from the settlements'.

// The plane of a land triangle: height at A and its slopes. False without any area.
static bool plane(const BoulderShore *s, double *slope_x, double *slope_z)
{
    double ux = s->b.x - s->a.x, uy = s->b.y - s->a.y, uz = s->b.z - s->a.z;
    double vx = s->inland.x - s->a.x, vy = s->inland.y - s->a.y, vz = s->inland.z - s->a.z;
    double area = ux * vz - vx * uz;
    if (fabs(area) < 1e-9)
        return false;
    *slope_x = (uy * vz - vy * uz) / area;
    *slope_z = (ux * vy - vx * uy) / area;
    return true;
}

typedef struct {
    const SiteRect *rects;
    const SettleLine *paths;
    size_t rect_count, path_count;
} KeepOut;

static bool blocked(const KeepOut *k, double x, double z, double radius)
{
    double pad = radius + CLEAR;
    if (site_rects_hold(k->rects, k->rect_count, x, z, pad))
        return true;
    for (size_t n = 0; n < k->path_count; ++n)
        if (atlas_segment_distance(k->paths[n].a, k->paths[n].b, x, z) <= pad + 1)
            return true;
    return false;
}

// Most often MODE, and never past LOW or HIGH.
static double around(WorldRandom *r, double low, double high, double mode)
{
    double u = world_unit(r), middle = (mode - low) / (high - low);
    return u < middle ? low + sqrt(u * (high - low) * (mode - low))
                      : high - sqrt((1 - u) * (high - low) * (high - mode));
}

static int cluster(WorldRandom *r)
{
    static const int counts[] = { 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 5, 5, 5 };
    return counts[world_below(r, 20)];
}

static bool add(Boulders *b, const Boulder *rock)
{
    if (b->count == b->capacity) {
        size_t capacity = b->capacity ? 2 * b->capacity : 1024;
        Boulder *rocks = realloc(b->rocks, capacity * sizeof(*rocks));
        if (!rocks)
            return false;
        b->rocks = rocks;
        b->capacity = capacity;
    }
    b->rocks[b->count++] = *rock;
    return true;
}

// Clusters per every_m: 0.1 to 3, in stretches of about 150 m.
static double density(uint32_t seed, double x, double z)
{
    double t = fmin(1, fmax(0, (atlas_noise(seed, 53, x / 150, z / 150) - 0.35) / 0.4));
    return 0.1 + 2.9 * t * t * (3 - 2 * t);
}

bool boulders_place(const BoulderStyle *style, uint32_t seed, const BoulderShore *shore,
    size_t shore_count, const SiteRect *keep_out, size_t rect_count, const SettleLine *paths,
    size_t path_count, Boulders *out)
{
    *out = (Boulders) { 0 };
    if (!(style->every_m >= 1 && style->small_m > 0 && style->large_m >= style->small_m))
        return false;
    KeepOut keep = { keep_out, paths, rect_count, path_count };
    WorldRandom random = world_random(seed, STREAM);
    double gap = style->every_m * world_between(&random, 0.3, 1.7);
    for (size_t n = 0; n < shore_count; ++n) {
        BoulderPoint a = shore[n].a, b = shore[n].b, c = shore[n].inland;
        double length = atlas_length(b.x - a.x, b.z - a.z), slope_x, slope_z, along = 0;
        if (!(length > 0) || !plane(&shore[n], &slope_x, &slope_z))
            continue;
        double ux = (b.x - a.x) / length, uz = (b.z - a.z) / length;
        double side = (c.x - a.x) * -uz + (c.z - a.z) * ux < 0 ? -1 : 1;
        double nx = -uz * side, nz = ux * side; // Inland.
        bool cliff = nx * slope_x + nz * slope_z > STEEP;
        for (; along + gap <= length;) { // The rest of a gap carries over to the next edge.
            along += gap;
            double px = a.x + ux * along, pz = a.z + uz * along;
            gap = style->every_m * world_between(&random, 0.3, 1.7) / density(seed, px, pz);
            int count = cluster(&random);
            for (int k = 0; k < count; ++k) {
                double size = world_unit(&random), spread = 1.5 + 1.2 * k;
                double s = world_between(&random, -spread, spread);
                double w = cliff ? world_between(&random, -2, -0.4) : around(&random, -1.8, 2, 0.2);
                Boulder rock = { .x = px + ux * s + nx * w, .z = pz + uz * s + nz * w };
                rock.radius = (style->small_m + (style->large_m - style->small_m) * size * size)
                    * (k ? 0.75 : 1);
                rock.height = rock.radius * world_between(&random, 0.55, 1);
                rock.level = a.y + slope_x * (rock.x - a.x) + slope_z * (rock.z - a.z);
                rock.slope_x = slope_x;
                rock.slope_z = slope_z;
                rock.ground = fmax(SEA_FLOOR, fmin(rock.level, 3));
                rock.sides = world_below(&random, 3) ? 5 : 6;
                rock.spin = world_between(&random, 0, 2 * BOAT_ROUTE_PI);
                rock.stretch = world_between(&random, 0.7, 1);
                rock.tone = world_between(&random, -1, 1);
                for (int i = 0; i < 12; ++i)
                    rock.shape[i] = world_between(&random, 0.85, 1.1);
                if (!blocked(&keep, rock.x, rock.z, rock.radius) && !add(out, &rock))
                    return false;
            }
        }
        gap -= length - along;
    }
    return true;
}

void boulders_free(Boulders *b)
{
    free(b->rocks);
    *b = (Boulders) { 0 };
}

static uint8_t tint(uint8_t v, double scale, double shift)
{
    return (uint8_t)fmin(255, fmax(0, rint(v * scale + shift)));
}

static SettleColour shade(SettleColour c, double scale, double shift)
{
    return (
        SettleColour) { tint(c.r, scale, shift), tint(c.g, scale, shift), tint(c.b, scale, shift) };
}

// A jittered polygon round the rock, squashed along one axis. FIRST picks its jitter.
static void ring(const Boulder *r, double scale, int first, BoulderPoint out[6])
{
    double c = boat_route_cos(r->spin), s = boat_route_sin(r->spin);
    for (int i = 0; i < r->sides; ++i) {
        double angle = 2 * BOAT_ROUTE_PI * i / r->sides + (r->shape[(first + i) % 12] - 1) * 1.2;
        double u = boat_route_cos(angle) * r->radius * scale * r->shape[(first + i + 5) % 12];
        double v = boat_route_sin(angle) * r->radius * scale * r->stretch;
        out[i] = (BoulderPoint) { r->x + c * u - s * v, 0, r->z + s * u + c * v };
    }
}

static int band(const BoulderPoint *low, const BoulderPoint *high, int sides, SettleColour colour,
    BoulderFace *out)
{
    for (int i = 0; i < sides; ++i) {
        int j = (i + 1) % sides;
        *out++ = (BoulderFace) { { low[i], high[j], high[i] }, colour };
        *out++ = (BoulderFace) { { low[i], low[j], high[j] }, colour };
    }
    return 2 * sides;
}

int boulder_faces(const Boulder *r, const BoulderStyle *style, BoulderFace out[BOULDER_FACES])
{
    BoulderPoint base[6], waist[6], top[6];
    bool small = r->radius < SMALL;
    double waist_y = r->ground + 0.45 * r->height,
           top_y = r->ground + r->height * (small ? 0.7 : 1);
    ring(r, 0.9, 0, base);
    ring(r, 1, 3, waist);
    ring(r, small ? 0.72 : 0.5, 7, top);
    for (int i = 0; i < r->sides; ++i) {
        // Sunk into the land below.
        double land = r->level + r->slope_x * (base[i].x - r->x) + r->slope_z * (base[i].z - r->z);
        base[i].y = fmax(BASE, fmin(land - 0.35, fmin(waist_y - 0.25, r->ground - 0.2)));
        waist[i].y = waist_y + (r->shape[(i + 3) % 12] - 1) * r->height * 0.6;
        top[i].y = top_y + (r->shape[(i + 7) % 12] - 1) * r->height * 0.8;
    }
    double shift = style->tone * r->tone / 2;
    SettleColour lower = shade(style->colour, r->ground < WET_TOP ? 0.62 : 0.88, shift);
    SettleColour upper = shade(style->colour, 1, shift), cap = shade(style->colour, 1, shift + 8);
    int count = band(base, small ? top : waist, r->sides, lower, out);
    if (!small)
        count += band(waist, top, r->sides, upper, out + count);
    for (int i = 1; i < r->sides - 1; ++i)
        out[count++] = (BoulderFace) { { top[0], top[i], top[i + 1] }, cap };
    return count;
}

size_t boulders_mesh(
    const Boulders *b, const BoulderStyle *style, size_t room, BoulderFace *faces, size_t *drawn)
{
    BoulderFace one[BOULDER_FACES];
    size_t need = 0, count = 0;
    for (size_t n = 0; n < b->count; ++n)
        need += (size_t)boulder_faces(&b->rocks[n], style, one);
    double share = need > room ? (double)room / (double)need : 1;
    *drawn = 0;
    for (size_t n = 0; n < b->count; ++n) {
        if (share < 1 && floor((double)(n + 1) * share) <= floor((double)n * share))
            continue;
        int size = boulder_faces(&b->rocks[n], style, one);
        if (count + (size_t)size > room)
            break;
        for (int k = 0; k < size; ++k)
            faces[count++] = one[k];
        ++*drawn;
    }
    return count;
}
