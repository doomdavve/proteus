#include "worldgen/terrain_field.h"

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

bool terrain_noise(TerrainSeed seed, double x, double z, float *result)
{
    if (!result || seed.version != TERRAIN_VERSION
        || !(x >= INT32_MIN && x < 2147483648.0 && z >= INT32_MIN && z < 2147483648.0))
        return false;
    double tx, tz;
    uint32_t i = lattice(x, &tx), j = lattice(z, &tz);
    double a = blend(corner(seed.seed, i, j), corner(seed.seed, i + 1, j), tx);
    double b = blend(corner(seed.seed, i, j + 1), corner(seed.seed, i + 1, j + 1), tx);
    *result = (float)blend(a, b, tz);
    return true;
}
