#include "worldgen/terrain_field.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

int main(void)
{
    enum { side = 53, count = side * side };
    float baseline[count] = { 0 }, output[count];
    uint8_t mask[count] = { 0 };
    TerrainField field = { .width = side,
        .height = side,
        .origin_x = 1888,
        .origin_z = 1008,
        .step_x = -16,
        .step_z = -16,
        .baseline = baseline,
        .baseline_count = count,
        .writable = mask,
        .writable_count = count,
        .output = output,
        .output_count = count };
    TerrainSample sample;
    CHECK(terrain_field_sample(&field, 0, 0, &sample));
    CHECK(sample.index == 0 && sample.x == 1888 && sample.z == 1008);
    CHECK(terrain_field_sample(&field, 26, 26, &sample));
    CHECK(sample.index == count / 2 && sample.x == 1472 && sample.z == 592);
    CHECK(terrain_field_sample(&field, 52, 52, &sample));
    CHECK(sample.index == count - 1 && sample.x == 1056 && sample.z == 176);
    CHECK(!terrain_field_sample(&field, side, 0, &sample));
    CHECK(!terrain_field_sample(&field, 0, SIZE_MAX, &sample));
    CHECK(!terrain_field_sample(&field, 0, 0, NULL));
    CHECK(!terrain_field_valid(NULL));

#define INVALID(member, value)                                                                     \
    do {                                                                                           \
        TerrainField bad = field;                                                                  \
        bad.member = value;                                                                        \
        CHECK(!terrain_field_sample(&bad, 0, 0, &sample));                                         \
    } while (0)
    INVALID(width, 0);
    INVALID(height, SIZE_MAX);
    INVALID(width, TERRAIN_MAX_SIDE + 1);
    INVALID(step_x, 0);
    INVALID(step_z, INT32_MAX);
    INVALID(origin_x, INT32_MIN);
    INVALID(baseline, NULL);
    INVALID(writable, NULL);
    INVALID(output, NULL);
    INVALID(output, baseline);
    INVALID(baseline_count, count - 1);
    INVALID(writable_count, count - 1);
    INVALID(output_count, count - 1);
#undef INVALID

    TerrainField strip = field;
    strip.width = 3;
    strip.step_z = 8;
    CHECK(terrain_field_sample(&strip, 2, 4, &sample));
    CHECK(sample.index == 14 && sample.x == 1856 && sample.z == 1040);

    TerrainSeed seed = { 1, 22 };
    float n;
    CHECK(terrain_noise(seed, 0, 0, &n) && n == -0.0601824522f);
    CHECK(terrain_noise(seed, 23, -5, &n) && n == -0.327496767f);
    CHECK(terrain_noise(seed, -1.75, 2.5, &n) && n == -0.173516229f);
    CHECK(terrain_noise((TerrainSeed) { 1, 23 }, -1.75, 2.5, &n) && n != -0.173516229f);
    CHECK(terrain_noise(seed, INT32_MIN, INT32_MAX, &n));
    n = 2;
    CHECK(!terrain_noise((TerrainSeed) { 2, 22 }, 0, 0, &n));
    CHECK(!terrain_noise(seed, NAN, 0, &n));
    CHECK(!terrain_noise(seed, 0, INFINITY, &n));
    CHECK(!terrain_noise(seed, 2147483648.0, 0, &n));
    CHECK(!terrain_noise(seed, 0, 0, NULL));
    CHECK(n == 2);

    // Revisit the same world coordinates in reverse order.
    for (size_t pass = 0; pass < 2; ++pass) {
        for (size_t k = 0; k < count; ++k) {
            size_t index = pass ? count - k - 1 : k;
            CHECK(terrain_field_sample(&field, index % side, index / side, &sample));
            CHECK(sample.index == index);
            CHECK(terrain_noise(seed, sample.x / 96.0, sample.z / 96.0, &n));
            CHECK(n >= -1 && n <= 1);
            if (pass)
                output[index] = n;
            else
                baseline[index] = n;
        }
    }
    CHECK(memcmp(baseline, output, sizeof(output)) == 0);
    return 0;
}
