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

static int range_index(int x, int z)
{
    return (z - TERRAIN_RANGE_Z0) / TERRAIN_RANGE_STEP * TERRAIN_RANGE_SIDE
        + (x - TERRAIN_RANGE_X0) / TERRAIN_RANGE_STEP;
}

static int check_range(void)
{
    enum { N = TERRAIN_RANGE_COUNT };
    static float base[N], first[N], again[N];
    static uint8_t mask[N];
    for (int k = 0; k < N; ++k)
        base[k] = 10;
    // Islands around the test ridges, plus a strip at the map edge.
    static const int islands[][2] = { { 1472, 592 }, { 1056, 640 }, { 2080, -960 }, { 368, 16 },
        { 2336, 608 }, { 2432, 848 }, { 2560, 1184 }, { 288, 1472 }, { 2160, 2176 }, { 2064, 2400 },
        { 2224, 2880 }, { 4112, 2464 } };
    for (size_t i = 0; i < sizeof(islands) / sizeof(islands[0]); ++i) {
        int centre = range_index(islands[i][0], islands[i][1]);
        for (int j = -16; j <= 16; ++j)
            memset(mask + centre + j * TERRAIN_RANGE_SIDE - 16, 1, 33);
    }
    memset(mask + N - 8 * TERRAIN_RANGE_SIDE, 1, 8 * TERRAIN_RANGE_SIDE);
    TerrainField field = { TERRAIN_RANGE_SIDE, TERRAIN_RANGE_SIDE, TERRAIN_RANGE_X0,
        TERRAIN_RANGE_Z0, TERRAIN_RANGE_STEP, TERRAIN_RANGE_STEP, base, N, mask, N, first, N };
    TerrainSeed seed = { TERRAIN_RANGE_VERSION, 22 };
    const TerrainRangeShape *shape = &terrain_range_lofoten;
    CHECK(terrain_range(&field, seed, shape));
    field.output = again;
    CHECK(terrain_range(&field, seed, shape));
    CHECK(!memcmp(first, again, sizeof(first)));
    for (int k = 0; k < N; ++k) {
        CHECK(first[k] >= base[k] && first[k] <= 655.35f);
        CHECK(mask[k] || first[k] == base[k]);
    }

    // V1 peak, its shoulder and the low gap. Passes interrupt both the
    // foreground ridge across the fjord and the long southern spine.
    CHECK(first[range_index(1472, 592)] == 590);
    CHECK(first[range_index(1280, 592)] > 448);
    CHECK(first[range_index(1056, 640)] == 10);
    CHECK(first[range_index(368, 16)] == 468);
    // The whaleback at Fiskelage: level along its back, and steeper further down its flank.
    float back = first[range_index(2480, 912)];
    CHECK(first[range_index(2400, 736)] == 388 && back == 396);
    float upper = first[range_index(2560, 912)], lower = first[range_index(2640, 912)];
    CHECK(back > upper && upper - lower > 1.5f * (back - upper));
    CHECK(first[range_index(2160, 2176)] == 446);
    CHECK(first[range_index(2064, 2400)] == 221);
    CHECK(first[range_index(2224, 2880)] == 633);
    CHECK(first[range_index(4112, 2432)] == 640);

    // Add a shelf in the middle of a ridge. The three nearest rings
    // receive a fraction of the full lift. Preserve water and higher land.
    int shelf = range_index(288, 1472);
    int summit = range_index(1472, 592);
    mask[summit] = 0;
    int water = range_index(2080, -960);
    int high = range_index(2560, 1184);
    mask[shelf] = 0;
    base[water] = 0;
    base[high] = 655.35f;
    CHECK(terrain_range(&field, seed, shape));
    CHECK(again[summit] == 10);
    CHECK(again[shelf] == 10 && again[water] == 0 && again[high] == 655.35f);
    double previous = 0;
    for (int i = 1; i <= 4; ++i) {
        double lift = (again[shelf + i] - 10) / (first[shelf + i] - 10);
        CHECK(lift > previous && lift <= 1);
        previous = lift;
    }
    CHECK(again[shelf + 4] == first[shelf + 4]);

    again[0] = -1;
    CHECK(!terrain_range(NULL, seed, shape));
    CHECK(!terrain_range(&field, seed, NULL));
    CHECK(!terrain_range(&field, (TerrainSeed) { 1, 22 }, shape));
    field.step_x *= -1;
    CHECK(!terrain_range(&field, seed, shape));
    field.step_x *= -1;
    mask[N - 1] = 2;
    CHECK(!terrain_range(&field, seed, shape));
    mask[N - 1] = 1;
    base[N - 1] = NAN;
    CHECK(!terrain_range(&field, seed, shape));
    CHECK(again[0] == -1);
    return 0;
}

// One ridge on a crop of its own: another seed and origin, and shapes that must be refused.
static int check_range_shape(void)
{
    enum { N = TERRAIN_RANGE_COUNT, X0 = -3200, Z0 = 160 };
    static float base[N], output[N], other[N];
    static uint8_t mask[N];
    for (int k = 0; k < N; ++k)
        base[k] = 10;
    memset(mask, 1, N);
    static TerrainRangeShape shape = { { -1600, 1760, 400, 300 }, 1,
        { { false, 1.5, 2,
            { { -800, 4000, 0 }, { -400, 4000, 200 }, { 0, 4080, 320 }, { 480, 4000, 0 } }, 0,
            0 } } };
    TerrainField field = { TERRAIN_RANGE_SIDE, TERRAIN_RANGE_SIDE, X0, Z0, TERRAIN_RANGE_STEP,
        TERRAIN_RANGE_STEP, base, N, mask, N, output, N };
    TerrainSeed seed = { TERRAIN_RANGE_VERSION, 24 };
    CHECK(terrain_range(&field, seed, &shape));
#define AT(plane, x, z) (plane)[((z) - Z0) / 16 * TERRAIN_RANGE_SIDE + ((x) - X0) / 16]
    CHECK(AT(output, -1600, 1760) == 300);
    CHECK(AT(output, -400, 4000) == 200 && AT(output, 0, 4080) == 320);
    CHECK(AT(output, -400, 4000 - 160) == 10 && AT(output, 1600, 4000) == 10);

    // Another seed bends the flanks, not the crest.
    field.output = other;
    CHECK(terrain_range(&field, (TerrainSeed) { TERRAIN_RANGE_VERSION, 25 }, &shape));
    CHECK(AT(other, 0, 4080) == 320 && memcmp(output, other, sizeof(output)) != 0);
#undef AT

    other[0] = -1;
    TerrainRidge good = shape.ridges[0], *r = &shape.ridges[0];
#define REFUSED(change)                                                                            \
    do {                                                                                           \
        change;                                                                                    \
        CHECK(!terrain_range(&field, seed, &shape));                                               \
        *r = good;                                                                                 \
    } while (0)
    REFUSED(r->negative = 0.3);
    REFUSED(r->positive = NAN);
    REFUSED(r->top = -1);
    REFUSED(r->round = INFINITY);
    REFUSED(r->top = r->round = 100);
    REFUSED(r->line[0].height = 1);
    REFUSED(r->line[1].height = 0);
    REFUSED(r->line[1].height = 656);
    REFUSED(r->line[2].along = -400);
    REFUSED(r->line[2].across = 20001);
    REFUSED(for (int i = 1; i < TERRAIN_KNOTS; ++i) r->line[i] = ((TerrainKnot) { i, 0, 5 }));
#undef REFUSED
    shape.ridge_count = 0;
    CHECK(!terrain_range(&field, seed, &shape));
    shape.ridge_count = TERRAIN_RIDGES + 1;
    CHECK(!terrain_range(&field, seed, &shape));
    CHECK(other[0] == -1);
    return 0;
}

static int check_range_colors(void)
{
    float face[] = { 0, 50, 0, 16, 50, 0, 0, 50, 16 };
    uint8_t rgb[3];
    CHECK(terrain_range_color(2, face, rgb));
    CHECK(rgb[0] == 98 && rgb[1] == 124 && rgb[2] == 69);
    // Granite spans neighbouring inclines and high, level shelves.
    for (int dy = 20; dy <= 30; ++dy) {
        face[4] = 50 + dy;
        CHECK(terrain_range_color(2, face, rgb));
        CHECK(rgb[0] == 159 && rgb[1] == 154 && rgb[2] == 146);
    }
    face[1] = face[4] = face[7] = 210;
    CHECK(terrain_range_color(2, face, rgb));
    CHECK(rgb[0] == 159 && rgb[1] == 154 && rgb[2] == 146);
    face[3] = 0;
    face[4] = 300;
    CHECK(terrain_range_color(2, face, rgb));
    CHECK(rgb[0] == 119 && rgb[1] == 124 && rgb[2] == 137);
    face[1] = face[7] = 500;
    face[4] = 530;
    CHECK(terrain_range_color(2, face, rgb));
    CHECK(!terrain_range_color(1, face, rgb));
    face[4] = 500;
    CHECK(!terrain_range_color(2, face, rgb));
    face[4] = NAN;
    CHECK(!terrain_range_color(2, face, rgb));
    CHECK(rgb[0] == 209 && rgb[1] == 215 && rgb[2] == 222);
    return 0;
}

int main(void)
{
    CHECK(check_colors() == 0);
    CHECK(check_range_colors() == 0);
    CHECK(check_range() == 0);
    CHECK(check_range_shape() == 0);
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
