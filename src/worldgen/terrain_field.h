#ifndef PROTEUS_TERRAIN_FIELD_H
#define PROTEUS_TERRAIN_FIELD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TERRAIN_VERSION = 1, TERRAIN_MAX_SIDE = 4096 };

typedef struct TerrainSeed {
    uint32_t version, seed;
} TerrainSeed;

// A full atlas crop, row-major in increasing simulation X and Z. X0 and Z0 are Lofoten's
// (seed 22); other worlds have their own origin.
// The mesh reflects X. The 32 m ground table shares the simulation origin.
enum {
    TERRAIN_RANGE_VERSION = 2,
    TERRAIN_RANGE_SIDE = 375,
    TERRAIN_RANGE_COUNT = TERRAIN_RANGE_SIDE * TERRAIN_RANGE_SIDE,
    TERRAIN_RANGE_X0 = -592,
    TERRAIN_RANGE_Z0 = -2688,
    TERRAIN_RANGE_STEP = 16
};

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

// Each crest follows a broken line in simulation metres. Along is X unless along_z, then Z.
// Across is the other axis. The first and last heights are zero, those between are not, and
// unused knots are zero. Fall rates in metres per metre set the two sides independently.
enum { TERRAIN_RIDGES = 128, TERRAIN_KNOTS = 10 };

typedef struct TerrainKnot {
    int32_t along, across, height;
} TerrainKnot;

typedef struct TerrainRidge {
    bool along_z;
    double negative, positive;
    TerrainKnot line[TERRAIN_KNOTS];
    double top; // Half width of a massif's summit plateau. Zero falls straight from the crest.
    double round; // Half width of a whaleback. Zero for the other kinds.
} TerrainRidge;

typedef struct TerrainRangeShape {
    TerrainMountain summit;
    int ridge_count;
    TerrainRidge ridges[TERRAIN_RIDGES];
} TerrainRangeShape;

typedef struct TerrainRange {
    TerrainSeed seed;
    const TerrainRangeShape *shape;
    uint8_t writable[TERRAIN_RANGE_COUNT];
} TerrainRange;

// One face incident to a raised vertex. Supply three mesh XYZ triples in metres,
// Y up, rounded as in the pack. Invalid or zero-area faces leave RGB unchanged.
bool terrain_mountain_color(uint32_t version, const float xyz[9], uint8_t rgb[3]);

// The ridges of tools/recipes/lofoten.json, for the game's replay on the original pack. A bake
// passes its own recipe's.
extern const TerrainRangeShape terrain_range_lofoten;

// V2 requires a full range grid in increasing simulation X and Z, from any origin.
// Same height and output guarantees as terrain_mountain, with a binary mask. An invalid
// shape writes nothing.
bool terrain_range(const TerrainField *field, TerrainSeed seed, const TerrainRangeShape *shape);
bool terrain_range_color(uint32_t version, const float xyz[9], uint8_t rgb[3]);

#endif
