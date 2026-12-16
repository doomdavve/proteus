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

enum { side = 53, count = side * side, summit = count / 2 };

static int check_mountain(TerrainField field, float *baseline, uint8_t *mask)
{
    TerrainSeed seed = { 1, 22 };
    TerrainMountain peak = { 1472, 592, 400, 590 };
    float *output = field.output;
    for (size_t i = 0; i < count; ++i) {
        baseline[i] = 1;
        mask[i] = 1;
    }
    CHECK(terrain_mountain(&field, seed, peak));
    CHECK(output[summit] == 590);
    // Columns run towards -X. Shoulder, saddle and open side of the fjord.
    CHECK(output[summit + 12] > 440 && output[summit + 12] < 450);
    CHECK(output[summit + 7] > 325 && output[summit + 7] < 335);
    CHECK(output[summit + 6] > 380 && output[summit + 8] > 370);
    CHECK(output[summit - 12] == 1);
    // Follow two ribs and the gully between them down the front face.
    for (int j = 5; j <= 9; ++j) {
        float *row = &output[summit + j * side];
        CHECK(row[10] > row[7] + 100 && row[4] > row[7] + 100);
        CHECK(row[0] > row[2] + 60 && row[0] > row[-3] + 60);
    }
    for (size_t i = 0; i < count; ++i) {
        TerrainSample point;
        CHECK(terrain_field_sample(&field, i % side, i / side, &point));
        int dx = point.x - peak.x, dz = point.z - peak.z;
        if (dx * dx + dz * dz >= peak.radius * peak.radius || dx >= 176)
            CHECK(output[i] == baseline[i]);
        if (i != summit)
            CHECK(output[i] >= baseline[i] && output[i] < peak.height);
    }

    float repeat[count];
    field.output = repeat;
    CHECK(terrain_mountain(&field, seed, peak));
    CHECK(memcmp(output, repeat, sizeof(repeat)) == 0);
    CHECK(terrain_mountain(&field, (TerrainSeed) { 1, 23 }, peak));
    CHECK(memcmp(output, repeat, sizeof(repeat)) != 0);

    // Clip the view to the summit column and its neighbour. Higher land, zero
    // elevations and masked positive samples (including shore feet) all survive.
    field.origin_x = peak.x;
    field.origin_z = peak.z;
    field.width = 2;
    field.height = 3;
    mask[0] = 0;
    baseline[0] = 0.5f;
    baseline[1] = 0;
    baseline[2] = 655.35f;
    repeat[6] = -1;
    CHECK(terrain_mountain(&field, seed, peak));
    CHECK(memcmp(baseline, repeat, 3 * sizeof(float)) == 0);
    CHECK(repeat[3] == output[summit + side + 1]);
    CHECK(repeat[4] == output[summit + side * 2]);
    CHECK(repeat[5] == output[summit + side * 2 + 1] && repeat[6] == -1);

    repeat[0] = -1;
    CHECK(!terrain_mountain(NULL, seed, peak));
    CHECK(!terrain_mountain(&field, (TerrainSeed) { 2, 22 }, peak));
    TerrainMountain bad = peak;
    bad.radius = 0;
    CHECK(!terrain_mountain(&field, seed, bad));
    bad = peak;
    bad.height = INFINITY;
    CHECK(!terrain_mountain(&field, seed, bad));
    bad.height = 655.36f;
    CHECK(!terrain_mountain(&field, seed, bad));
    baseline[5] = NAN;
    CHECK(!terrain_mountain(&field, seed, peak));
    baseline[5] = -1;
    CHECK(!terrain_mountain(&field, seed, peak));
    CHECK(repeat[0] == -1);
    return 0;
}

static int check_colors(void)
{
    uint8_t rgb[3];
    float face[] = { 0, 100, 0, 16, 100, 0, 0, 100, 16 };
    CHECK(terrain_mountain_color(1, face, rgb));
    CHECK(rgb[0] == 101 && rgb[1] == 128 && rgb[2] == 69);
    face[4] = 116;
    face[7] = 116; // Combined slope sqrt(2), heath instead of grass.
    CHECK(terrain_mountain_color(1, face, rgb));
    CHECK(rgb[0] == 114 && rgb[1] == 125 && rgb[2] == 86);
    face[7] = 132;
    CHECK(terrain_mountain_color(1, face, rgb));
    CHECK(rgb[0] == 144 && rgb[1] == 143 && rgb[2] == 139);
    face[7] = 200;
    CHECK(terrain_mountain_color(1, face, rgb));
    CHECK(rgb[0] == 109 && rgb[1] == 112 && rgb[2] == 121);

    float wall[] = { 0, 500, 0, 0, 580, 0, 0, 500, 16 };
    float reverse[] = { 0, 500, 0, 0, 500, 16, 0, 580, 0 };
    uint8_t other[3];
    CHECK(terrain_mountain_color(1, wall, rgb));
    CHECK(rgb[0] == 168 && rgb[1] == 177 && rgb[2] == 190);
    CHECK(terrain_mountain_color(1, reverse, other));
    CHECK(memcmp(other, rgb, 3) == 0);

    CHECK(!terrain_mountain_color(2, face, other));
    CHECK(!terrain_mountain_color(1, NULL, other));
    CHECK(!terrain_mountain_color(1, face, NULL));
    wall[8] = 0;
    CHECK(!terrain_mountain_color(1, wall, other));
    wall[7] = 550;
    CHECK(!terrain_mountain_color(1, wall, other));
    face[4] = NAN;
    CHECK(!terrain_mountain_color(1, face, other));
    CHECK(memcmp(other, rgb, 3) == 0);
    return 0;
}

int main(void)
{
    CHECK(check_colors() == 0);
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
    return check_mountain(field, baseline, mask);
}
