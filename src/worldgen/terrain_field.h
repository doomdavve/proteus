#ifndef PROTEUS_TERRAIN_FIELD_H
#define PROTEUS_TERRAIN_FIELD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TERRAIN_VERSION = 1, TERRAIN_MAX_SIDE = 4096 };

typedef struct TerrainSeed {
    uint32_t version, seed;
} TerrainSeed;

// Seed 22 full Lofoten crop, row-major in increasing simulation X and Z.
// The mesh reflects X. The 32 m ground table shares the simulation origin.
enum {
    TERRAIN_RANGE_VERSION = 2,
    TERRAIN_RANGE_SIDE = 375,
    TERRAIN_RANGE_COUNT = TERRAIN_RANGE_SIDE * TERRAIN_RANGE_SIDE,
    TERRAIN_RANGE_X0 = -592,
    TERRAIN_RANGE_Z0 = -2688,
    TERRAIN_RANGE_STEP = 16
};

typedef struct {
    TerrainSeed seed;
    uint8_t writable[TERRAIN_RANGE_COUNT];
} TerrainRange;

// Caller-owned contiguous row-major planes. Counts are elements, heights and coordinates
// are metres. A zero mask byte protects the baseline. Output is separate from both inputs.
typedef struct TerrainField {
    size_t width, height;
    int32_t origin_x, origin_z, step_x, step_z;
    const float *baseline;
    size_t baseline_count;
    const uint8_t *writable;
    size_t writable_count;
    float *output;
    size_t output_count;
} TerrainField;

typedef struct TerrainSample {
    size_t index;
    int32_t x, z;
} TerrainSample;

// Check layout and coordinate range only. Neither function reads or changes plane contents.
bool terrain_field_valid(const TerrainField *field);
bool terrain_field_sample(const TerrainField *field, size_t i, size_t j, TerrainSample *sample);

// Smooth value noise in [-1,1]. Inputs are in noise lattice units in [-2^31,2^31).
// Unsupported versions and invalid coordinates fail without changing the result.
bool terrain_noise(TerrainSeed seed, double x, double z, float *result);

typedef struct TerrainMountain {
    int32_t x, z, radius;
    float height;
} TerrainMountain;

// Raise eligible positive heights towards a broken crest facing -Z. The caller must
// mask water (including any positive samples used to mesh the shore) and shelves.
// All distances are metres. Radius and summit height are positive, all heights are
// in [0, 655.35]. On invalid input no output is written.
bool terrain_mountain(const TerrainField *field, TerrainSeed seed, TerrainMountain mountain);

// One face incident to a raised vertex. Supply three mesh XYZ triples in metres,
// Y up, rounded as in the pack. Invalid or zero-area faces leave RGB unchanged.
bool terrain_mountain_color(uint32_t version, const float xyz[9], uint8_t rgb[3]);

// SHA-256 of the normalized, compiled range parameters as lowercase hexadecimal.
extern const char terrain_range_digest[65];

// V2 requires the full seed 22 range grid in increasing simulation X and Z.
// Same height and output guarantees as terrain_mountain, with a binary mask.
bool terrain_range(const TerrainField *field, TerrainSeed seed);
bool terrain_range_color(uint32_t version, const float xyz[9], uint8_t rgb[3]);

#endif
