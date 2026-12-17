#include "worldgen/terrain_field.h"

#include <math.h>

// Each crest follows a broken line in simulation metres. Along is X unless
// along_z, then Z. Across is the other axis. The first and last heights are
// zero. Fall rates in metres per metre set the two sides independently.
typedef struct {
    int along, across, height;
} Knot;

typedef struct {
    bool along_z;
    double negative, positive;
    Knot line[10];
} Ridge;

static const Ridge ridges[] = {
    // Skyline, left. The wall runs down to two lower teeth at the channel.
    { true, 1.8, 1.25,
        { { -2192, 1824, 0 }, { -1904, 1888, 526 }, { -1792, 1904, 432 }, { -1648, 2000, 605 },
            { -1456, 2016, 470 }, { -1344, 2112, 525 }, { -1216, 2224, 355 }, { -1056, 2304, 512 },
            { -800, 2400, 0 } } },
    { false, 1.7, 2.8,
        { { 1856, -992, 0 }, { 2000, -976, 234 }, { 2032, -976, 212 }, { 2080, -960, 310 },
            { 2176, -992, 238 }, { 2304, -1056, 512 }, { 2416, -1024, 418 }, { 2608, -976, 0 } } },
    { false, 1.2, 2.2,
        { { 2208, -1760, 0 }, { 2416, -1664, 358 }, { 2512, -1632, 566 }, { 2592, -1584, 404 },
            { 2832, -1392, 0 } } },
    // The small foreground island interrupts the more distant spine.
    { false, 2.4, 1.85,
        { { 1296, -528, 0 }, { 1424, -496, 337 }, { 1456, -480, 388 }, { 1488, -464, 308 },
            { 1536, -448, 362 }, { 1664, -400, 0 } } },
    { true, 1.45, 1.9,
        { { 192, 2304, 0 }, { 448, 2400, 421 }, { 512, 2384, 382 }, { 608, 2336, 558 },
            { 672, 2352, 482 }, { 736, 2400, 307 }, { 848, 2432, 481 }, { 960, 2464, 427 },
            { 1120, 2512, 0 } } },
    // A lower spur carries the granite down to the near cliff.
    { false, 1.25, 1.7,
        { { 1056, 624, 0 }, { 1088, 640, 182 }, { 1120, 656, 136 }, { 1152, 672, 184 },
            { 1200, 688, 137 }, { 1280, 704, 270 }, { 1328, 768, 299 }, { 1488, 816, 0 } } },
    // The 590 m trial crest stands alone across the low pass to the cliff.
    { false, 1.45, 2.1,
        { { 1552, 768, 0 }, { 1712, 816, 319 }, { 1792, 832, 276 }, { 1840, 864, 316 },
            { 1904, 896, 252 }, { 2048, 896, 0 } } },
    { true, 1.35, 1.85,
        { { 800, 2400, 0 }, { 1024, 2624, 348 }, { 1104, 2656, 293 }, { 1184, 2560, 381 },
            { 1232, 2608, 347 }, { 1296, 2688, 251 }, { 1424, 2768, 0 } } },
    // Right skyline. Keep the low shore to the east of the double summit.
    { false, 2.1, 1.5,
        { { 144, -112, 0 }, { 272, -64, 328 }, { 320, -32, 292 }, { 368, 16, 468 },
            { 400, 48, 431 }, { 432, 64, 352 }, { 560, 128, 0 } } },
    { false, 1.8, 1.15,
        { { -112, 1648, 0 }, { 96, 1568, 436 }, { 176, 1520, 297 }, { 288, 1472, 561 },
            { 352, 1504, 481 }, { 432, 1552, 312 }, { 512, 1600, 436 }, { 704, 1744, 0 } } },
    // Village headlands, including the ridge descending towards the houses.
    { false, 1.4, 1.1,
        { { -432, 832, 0 }, { -352, 832, 126 }, { -304, 848, 144 }, { -272, 848, 93 },
            { -208, 816, 178 }, { -176, 832, 156 }, { -112, 832, 236 }, { -32, 928, 314 },
            { 144, 992, 0 } } },
    { true, 1.7, 2.3,
        { { -240, -416, 0 }, { -96, -368, 177 }, { -48, -320, 148 }, { 48, -320, 382 },
            { 160, -256, 0 } } },
    { true, 1.5, 1.9,
        { { -960, -592, 0 }, { -752, -560, 341 }, { -704, -544, 303 }, { -624, -512, 485 },
            { -416, -384, 0 } } },
    // Far shore beyond the cliff's water slot. Leave the low north toe.
    { true, 2.35, 1.4,
        { { 2176, 4224, 0 }, { 2352, 4128, 341 }, { 2400, 4096, 303 }, { 2464, 4112, 555 },
            { 2512, 4112, 448 }, { 2624, 4032, 0 } } },
    // Outer islands and ridges at the crop edges.
    { true, 1.9, 1.1,
        { { -1968, 4240, 0 }, { -1648, 4336, 513 }, { -1520, 4416, 411 }, { -1392, 4432, 463 },
            { -1040, 4560, 0 } } },
    { true, 1.4, 1.65,
        { { -128, 3856, 0 }, { 96, 3856, 383 }, { 240, 3968, 356 }, { 304, 4032, 244 },
            { 448, 4048, 465 }, { 528, 4064, 315 }, { 672, 4144, 609 }, { 784, 4192, 390 },
            { 992, 4272, 0 } } },
    { true, 2.1, 1.35,
        { { -176, 4960, 0 }, { 128, 5072, 493 }, { 208, 5184, 606 }, { 288, 5248, 422 },
            { 432, 5312, 543 }, { 736, 5440, 0 } } },
    { true, 1.95, 1.65,
        { { 1104, 4640, 0 }, { 1312, 4784, 437 }, { 1408, 4832, 557 }, { 1488, 4832, 393 },
            { 1648, 4944, 492 }, { 1952, 5024, 0 } } },
    { false, 1.8, 1.3,
        { { -176, 2848, 0 }, { 48, 2784, 454 }, { 112, 2800, 310 }, { 192, 2816, 540 },
            { 272, 2832, 415 }, { 480, 2944, 0 } } },
    { true, 1.2, 1.85,
        { { -2752, 896, 0 }, { -2528, 1136, 341 }, { -2464, 1184, 428 }, { -2272, 1312, 244 },
            { -2000, 1408, 0 } } },
    { true, 1.65, 1.4,
        { { 1456, 1584, 0 }, { 1744, 1744, 376 }, { 1920, 1856, 172 }, { 2176, 2160, 446 },
            { 2320, 2128, 343 }, { 2400, 2064, 221 }, { 2576, 2128, 549 }, { 2736, 2224, 428 },
            { 2880, 2224, 633 }, { 3344, 1888, 0 } } },
    { true, 1.2, 1.55,
        { { 1952, 2688, 0 }, { 2160, 2688, 318 }, { 2336, 2800, 152 }, { 2496, 2896, 246 },
            { 2640, 2848, 135 }, { 2896, 2784, 510 }, { 2992, 2880, 375 }, { 3104, 3024, 451 },
            { 3408, 3168, 0 } } },
};

static double profile(const Ridge *ridge, int x, int z, double bend)
{
    int along = ridge->along_z ? z : x;
    int across = ridge->along_z ? x : z;
    if (along <= ridge->line[0].along)
        return 0;
    for (size_t i = 1; i < sizeof(ridge->line) / sizeof(Knot); ++i) {
        Knot a = ridge->line[i - 1], b = ridge->line[i];
        if (along <= b.along) {
            double t = (double)(along - a.along) / (b.along - a.along);
            double distance = across - (a.across + t * (b.across - a.across));
            double crest = a.height + t * (b.height - a.height);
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

bool terrain_range(const TerrainField *field, TerrainSeed seed)
{
    if (!terrain_field_valid(field) || seed.version != TERRAIN_RANGE_VERSION || seed.seed != 22
        || field->width != SIDE || field->height != SIDE || field->origin_x != TERRAIN_RANGE_X0
        || field->origin_z != TERRAIN_RANGE_Z0 || field->step_x != TERRAIN_RANGE_STEP
        || field->step_z != TERRAIN_RANGE_STEP)
        return false;
    for (int k = 0; k < TERRAIN_RANGE_COUNT; ++k)
        if (field->writable[k] > 1)
            return false;

    // Retain the trial peak's exact broken crest and cuts. V2 deliberately
    // uses the V1 noise lattice as well, without changing its public version.
    TerrainSeed noise = { TERRAIN_VERSION, seed.seed };
    if (!terrain_mountain(field, noise, (TerrainMountain) { 1472, 592, 400, 590 }))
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
        for (size_t r = 0; r < sizeof(ridges) / sizeof(Ridge); ++r)
            height = fmax(height, profile(&ridges[r], x, z, 42 * bend));
        if (height > base)
            height = base + fade(field->writable, i, j) * (height - base);
        if (height > field->output[k])
            field->output[k] = (float)height;
    }
    return true;
}
