#ifndef PROTEUS_TERRAIN_ATLAS_H
#define PROTEUS_TERRAIN_ATLAS_H

#include "worldgen/terrain_mesh.h"

// The rotated atlas of any seed, with 95 cells of halo around the crop. Both atlas axes run
// opposite to simulation X/Z. Heights are metres except the raw contour (mm).
enum {
    ATLAS_SIDE = 565,
    ATLAS_COUNT = ATLAS_SIDE * ATLAS_SIDE,
    ATLAS_HALO = (ATLAS_SIDE - TERRAIN_RANGE_SIDE) / 2,
    ATLAS_GROUND = (TERRAIN_RANGE_SIDE + 1) / 2,
    ATLAS_RINGS = 3,
    ATLAS_SITES = 256,
    ATLAS_STAMPS = 128,
    ATLAS_POINTS = 16
};

enum { ATLAS_VILLAGE, ATLAS_MARINA, ATLAS_FISHING, ATLAS_BOATHOUSE };
enum { ATLAS_PEAK, ATLAS_RIDGE, ATLAS_CLIFF, ATLAS_SEA_CLIFF };

typedef struct {
    int role, i, j;
} AtlasSite;

typedef struct {
    double x, z;
} AtlasPoint;

typedef struct {
    int kind, count;
    double radius, height, rough, sharp, slope;
    AtlasPoint points[ATLAS_POINTS];
} AtlasStamp;

typedef struct {
    double gain, onset, ramp, base, noise, ridge, noise_cells, ridge_cells;
} AtlasRelief;

typedef struct {
    uint32_t seed;
    int ox, oy; // The cell at simulation X/Z (0, 0).
    double grain_deg, wave_m, exposure_deg, village_shelf;
    AtlasRelief relief; // Zero gain disables recipe relief.
    TerrainMountain mountain; // Zero radius disables v1.
    int site_count, stamp_count;
    AtlasSite sites[ATLAS_SITES];
    AtlasStamp stamps[ATLAS_STAMPS];
    int32_t elev[ATLAS_COUNT];
} TerrainAtlas;

typedef struct {
    double heights[ATLAS_COUNT], rough_keep[ATLAS_COUNT];
    uint8_t eligible[TERRAIN_RANGE_COUNT]; // Increasing simulation X/Z.
    uint16_t ground[ATLAS_GROUND * ATLAS_GROUND]; // Same order, centimetres.
    uint8_t patch[TERRAIN_PATCH_COUNT], raised[TERRAIN_PATCH_COUNT]; // v1 only, atlas order.
} AtlasFields;

typedef struct {
    double keep[ATLAS_COUNT], inland[ATLAS_COUNT];
} AtlasScratch;

// Caller owns all three buffers. Allocate outside the stack. Recipe values
// must pass world_recipe validation. Discard output and scratch on failure.
bool terrain_atlas_fields(const TerrainAtlas *atlas, AtlasFields *fields, AtlasScratch *scratch);

// Simulation X or Z of the crop's first sample, from ox or oy.
static inline int atlas_crop_start(int origin)
{
    return (origin - (ATLAS_HALO + TERRAIN_RANGE_SIDE - 1)) * TERRAIN_RANGE_STEP;
}

// Shared with the raw terrain mesh pass. Noise coordinates are lattice units.
uint32_t atlas_hash(uint32_t seed, int x, int z);
double atlas_noise(uint32_t seed, int tag, double x, double z);
double atlas_length(double x, double z);
double atlas_segment_distance(AtlasPoint a, AtlasPoint b, double x, double z);
double atlas_distance(const AtlasStamp *stamp, double x, double z);

#endif
