#include "worldgen/terrain_field.h"

#include <math.h>

static int64_t coordinate(int32_t origin, int32_t step, size_t index)
{
    return origin + (int64_t)index * step;
}

static bool valid_axis(int32_t origin, int32_t step, size_t count)
{
    if (!step || !count || count > TERRAIN_MAX_SIDE)
        return false;
    int64_t end = coordinate(origin, step, count - 1);
    return end >= INT32_MIN && end <= INT32_MAX;
}

bool terrain_field_valid(const TerrainField *field)
{
    if (!field || !valid_axis(field->origin_x, field->step_x, field->width)
        || !valid_axis(field->origin_z, field->step_z, field->height))
        return false;
    size_t count = field->width * field->height;
    return field->baseline && field->writable && field->output && field->output != field->baseline
        && field->baseline_count >= count && field->writable_count >= count
        && field->output_count >= count;
}

bool terrain_field_sample(const TerrainField *field, size_t i, size_t j, TerrainSample *sample)
{
    if (!sample || !terrain_field_valid(field) || i >= field->width || j >= field->height)
        return false;
    sample->index = j * field->width + i;
    sample->x = (int32_t)coordinate(field->origin_x, field->step_x, i);
    sample->z = (int32_t)coordinate(field->origin_z, field->step_z, j);
    return true;
}

// V1 hashes world lattice corners with unsigned wraparound and the MurmurHash3
// finalizer. Use the high 24 bits so each corner value is exactly representable.
static double corner(uint32_t seed, uint32_t x, uint32_t z)
{
    uint32_t h = seed ^ (x * 0x9e3779b1u) ^ (z * 0x85ebca77u);
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return (h >> 8) / 8388608.0 - 1.0;
}

static uint32_t lattice(double value, double *weight)
{
    int32_t cell = (int32_t)value;
    if (value < cell)
        --cell;
    double t = value - cell;
    *weight = t * t * (3.0 - 2.0 * t);
    return (uint32_t)cell;
}

static double blend(double a, double b, double weight) { return a + (b - a) * weight; }

static float value_noise(uint32_t seed, double x, double z)
{
    double tx, tz;
    uint32_t i = lattice(x, &tx), j = lattice(z, &tz);
    double a = blend(corner(seed, i, j), corner(seed, i + 1, j), tx);
    double b = blend(corner(seed, i, j + 1), corner(seed, i + 1, j + 1), tx);
    return (float)blend(a, b, tz);
}

bool terrain_noise(TerrainSeed seed, double x, double z, float *result)
{
    if (!result || seed.version != TERRAIN_VERSION
        || !(x >= INT32_MIN && x < 2147483648.0 && z >= INT32_MIN && z < 2147483648.0))
        return false;
    *result = value_noise(seed.seed, x, z);
    return true;
}

// Ridge line in fractions of the radius and summit height. The long shoulder
// breaks at the saddle to the left. The short +X flank leaves the fjord open.
static double crest(double x)
{
    static const struct {
        double x, height;
    } knots[] = { { -0.84, 0 }, { -0.56, 0.50 }, { -0.48, 0.76 }, { -0.36, 0.70 }, { -0.28, 0.56 },
        { -0.16, 0.83 }, { -0.08, 0.87 }, { 0, 1 }, { 0.08, 0.93 }, { 0.20, 0.80 }, { 0.28, 0.67 },
        { 0.44, 0 } };
    if (x <= knots[0].x)
        return 0;
    for (size_t i = 1; i < sizeof(knots) / sizeof(knots[0]); ++i) {
        if (x <= knots[i].x) {
            double t = (x - knots[i - 1].x) / (knots[i].x - knots[i - 1].x);
            return blend(knots[i - 1].height, knots[i].height, t);
        }
    }
    return 0;
}

static double gully(double x, double width, double depth)
{
    double distance = x < 0 ? -x : x;
    return distance < width ? depth * (1 - distance / width) : 0;
}

static double mountain_profile(TerrainSeed seed, TerrainMountain mountain, int32_t x, int32_t z)
{
    double u = ((double)x - mountain.x) / mountain.radius;
    double v = ((double)z - mountain.z) / mountain.radius;
    if (u * u + v * v >= 1)
        return 0;

    // Planar faces. Deepen the cuts below the crest and bend them together
    // slightly, preserving broad, uninterrupted ribs between the cuts.
    double distance = v < 0 ? -v : v;
    double face = crest(u) - distance * (v < 0 ? 1.15 : 1.55);
    if (face <= 0 || distance == 0)
        return face;
    float bend = value_noise(seed.seed, x / 160.0, z / 160.0);
    double t = distance < 0.24 ? distance / 0.24 : 1;
    double across = u + t * 0.04 * bend;
    double cut = gully(across + 0.28, 0.12, 0.22) + gully(across + 0.08, 0.10, 0.25)
        + gully(across - 0.12, 0.10, 0.25);
    return face - t * cut;
}

bool terrain_mountain(const TerrainField *field, TerrainSeed seed, TerrainMountain mountain)
{
    const float limit = 655.35f;
    if (!terrain_field_valid(field) || seed.version != TERRAIN_VERSION || mountain.radius <= 0
        || !(mountain.height > 0 && mountain.height <= limit))
        return false;
    for (size_t k = 0; k < field->width * field->height; ++k)
        if (!(field->baseline[k] >= 0 && field->baseline[k] <= limit))
            return false;

    for (size_t j = 0; j < field->height; ++j) {
        int32_t z = (int32_t)coordinate(field->origin_z, field->step_z, j);
        for (size_t i = 0; i < field->width; ++i) {
            size_t k = j * field->width + i;
            float base = field->baseline[k];
            field->output[k] = base;
            if (field->writable[k] && base > 0) {
                int32_t x = (int32_t)coordinate(field->origin_x, field->step_x, i);
                float target = (float)(mountain.height * mountain_profile(seed, mountain, x, z));
                if (target > base)
                    field->output[k] = target;
            }
        }
    }
    return true;
}

// Compare squared rise/run without dividing by the vertical component of the
// normal. A vertical face is rock and either winding gives the same colour.
static bool slope(const float xyz[9], double *rise, double *run)
{
    double ax = (double)xyz[3] - xyz[0], ay = (double)xyz[4] - xyz[1], az = (double)xyz[5] - xyz[2];
    double bx = (double)xyz[6] - xyz[0], by = (double)xyz[7] - xyz[1], bz = (double)xyz[8] - xyz[2];
    double nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
    *rise = nx * nx + nz * nz;
    *run = ny * ny;
    return isfinite(*rise + *run) && *rise + *run > 0;
}

bool terrain_mountain_color(uint32_t version, const float xyz[9], uint8_t rgb[3])
{
    double rise, run;
    if (version != TERRAIN_VERSION || !xyz || !rgb || !slope(xyz, &rise, &run))
        return false;

    // Broad bands keep adjacent rock planes legible. Retain the pale upper
    // crest above the Lofoten palette's 440 m break, even on steep spires.
    static const uint8_t grass[] = { 101, 128, 69 }, heath[] = { 114, 125, 86 };
    static const uint8_t granite[] = { 144, 143, 139 }, wall[] = { 109, 112, 121 };
    static const uint8_t crest[] = { 205, 211, 217 }, spire[] = { 168, 177, 190 };
    bool steep = rise > 3.5 * 3.5 * run;
    const uint8_t *color;
    if (rise <= run)
        color = grass;
    else if (rise <= 1.5 * 1.5 * run)
        color = heath;
    else if ((double)xyz[1] + xyz[4] + xyz[7] >= 3 * 440)
        color = steep ? spire : crest;
    else
        color = steep ? wall : granite;
    for (size_t i = 0; i < 3; ++i)
        rgb[i] = color[i];
    return true;
}

static double ramp(double x, double low, double high)
{
    if (x < low)
        return 0;
    if (x > high)
        return 1;
    return (x - low) / (high - low);
}

bool terrain_range_color(uint32_t version, const float xyz[9], uint8_t rgb[3])
{
    double rise, run;
    if (version != TERRAIN_RANGE_VERSION || !xyz || !rgb || !slope(xyz, &rise, &run))
        return false;

    // Broad planes of bare granite. Keep turf on the lower benches, cool
    // the near-vertical walls and lighten the exposed stone on high ridges.
    static const uint8_t turf[] = { 98, 124, 69 }, granite[] = { 159, 154, 146 };
    static const uint8_t wall[] = { 119, 124, 137 }, crest[] = { 209, 215, 222 };
    double y = ((double)xyz[1] + xyz[4] + xyz[7]) / 3;
    double grade = rise / (rise + run);
    double rock = fmax(ramp(grade, 0.24, 0.56), ramp(y, 95, 195));
    double cliff = ramp(grade, 0.79, 0.95);
    double pale = ramp(y, 370, 490);
    for (size_t i = 0; i < 3; ++i) {
        double stone = blend(granite[i], wall[i], cliff);
        double high = blend(stone, crest[i], pale);
        rgb[i] = (uint8_t)(blend(turf[i], high, rock) + 0.5);
    }
    return true;
}
