#include "worldgen/terrain_field.h"

#include <math.h>

// A massif: a gently tilted top, near-vertical walls, then a scree skirt from about a
// third of the height. BEND moves the walls in and out, so buttresses show in plan.
static double massif(double crest, double top, double distance, double bend)
{
    const double tilt = 0.1, wall = 3.4, skirt = 0.62;
    double d = fmax(0, distance - bend * fmin(1, distance / 64));
    double rim = crest - tilt * top, foot = 0.36 * crest;
    if (d <= top)
        return crest - tilt * d;
    double base = top + (rim - foot) / wall;
    return d < base ? rim - (d - top) * wall : foot - (d - base) * skirt;
}

// A whaleback: ice-smoothed rock, nearly level along the back and steeper all the way down to
// a grass skirt. BEND only dents the flanks.
static double whaleback(double crest, double half, double distance, double bend)
{
    const double skirt = 0.55;
    double d = fmax(0, distance - 0.5 * bend * fmin(1, distance / half));
    double foot = crest / 3, edge = half * sqrt(1 - foot / crest);
    double t = d / half;
    return d < edge ? crest * (1 - t * t) : foot - (d - edge) * skirt;
}

static double profile(const TerrainRidge *ridge, int x, int z, double bend)
{
    int along = ridge->along_z ? z : x;
    int across = ridge->along_z ? x : z;
    if (along <= ridge->line[0].along)
        return 0;
    for (size_t i = 1; i < TERRAIN_KNOTS; ++i) {
        TerrainKnot a = ridge->line[i - 1], b = ridge->line[i];
        if (along <= b.along) {
            double t = (double)(along - a.along) / (b.along - a.along);
            double distance = across - (a.across + t * (b.across - a.across));
            double crest = a.height + t * (b.height - a.height);
            if (ridge->round > 0) {
                // Ease between the knots, so that the back swells instead of coming to points.
                crest = a.height + t * t * (3 - 2 * t) * (b.height - a.height);
                return crest > 0 ? whaleback(crest, ridge->round, fabs(distance), bend) : 0;
            }
            if (ridge->top > 0)
                return massif(crest, ridge->top, fabs(distance), bend);
            // Carry the saddles down the two faces as gullies. Bend the
            // buttresses away from the crest without rounding off the peaks.
            double drift = bend * fmin(1, fabs(distance) / 128);
            return crest - fabs(distance) * (distance < 0 ? ridge->negative : ridge->positive)
                + drift;
        }
        if (b.height == 0)
            break;
    }
    return 0;
}

enum { SIDE = TERRAIN_RANGE_SIDE };

// Distance in 16 m cells to the nearest protected sample. At the crop
// perimeter the terrain continues, so only consider points inside the grid.
static double fade(const uint8_t *mask, int i, int j)
{
    for (int r = 1; r < 4; ++r) {
        for (int dj = -r; dj <= r; ++dj) {
            if (j + dj < 0 || j + dj >= SIDE)
                continue;
            for (int di = -r; di <= r; ++di) {
                if (i + di >= 0 && i + di < SIDE && !mask[(j + dj) * SIDE + i + di]) {
                    double t = r / 4.0;
                    return t * t * (3 - 2 * t);
                }
            }
        }
    }
    return 1;
}

static bool valid_ridge(const TerrainRidge *r)
{
    // A fall must cover the greatest drift below, so that no flank rises above its crest.
    const double least = 42 / 128.0;
    if (!(r->negative >= least && r->negative <= 8 && r->positive >= least && r->positive <= 8)
        || !(r->top >= 0 && r->top <= 200) || !(r->round >= 0 && r->round <= 480)
        || (r->top > 0 && r->round > 0) || r->line[0].height != 0)
        return false;
    for (int i = 0; i < TERRAIN_KNOTS; ++i) {
        TerrainKnot k = r->line[i];
        if (k.along < -20000 || k.along > 20000 || k.across < -20000 || k.across > 20000
            || k.height < 0 || k.height > 655 || (i && k.along <= r->line[i - 1].along))
            return false;
        if (i && !k.height)
            return i > 1;
    }
    return false;
}

static bool valid_shape(const TerrainRangeShape *shape)
{
    if (!shape || shape->ridge_count < 1 || shape->ridge_count > TERRAIN_RIDGES)
        return false;
    for (int r = 0; r < shape->ridge_count; ++r)
        if (!valid_ridge(&shape->ridges[r]))
            return false;
    return true;
}

bool terrain_range(const TerrainField *field, TerrainSeed seed, const TerrainRangeShape *shape)
{
    if (!terrain_field_valid(field) || seed.version != TERRAIN_RANGE_VERSION || field->width != SIDE
        || field->height != SIDE || field->step_x != TERRAIN_RANGE_STEP
        || field->step_z != TERRAIN_RANGE_STEP || !valid_shape(shape))
        return false;
    for (int k = 0; k < TERRAIN_RANGE_COUNT; ++k)
        if (field->writable[k] > 1)
            return false;

    // Retain the trial peak's exact broken crest and cuts. V2 deliberately
    // uses the V1 noise lattice as well, without changing its public version.
    TerrainSeed noise = { TERRAIN_VERSION, seed.seed };
    if (!terrain_mountain(field, noise, shape->summit))
        return false;
    for (int k = 0; k < TERRAIN_RANGE_COUNT; ++k) {
        float base = field->baseline[k];
        if (!field->writable[k] || base == 0)
            continue;
        int i = k % SIDE, j = k / SIDE;
        int x = field->origin_x + i * field->step_x;
        int z = field->origin_z + j * field->step_z;
        float bend;
        terrain_noise(noise, x / 112.0, z / 112.0, &bend);
        double height = base;
        for (int r = 0; r < shape->ridge_count; ++r)
            height = fmax(height, profile(&shape->ridges[r], x, z, 42 * bend));
        if (height > base)
            height = base + fade(field->writable, i, j) * (height - base);
        if (height > field->output[k])
            field->output[k] = (float)height;
    }
    return true;
}
