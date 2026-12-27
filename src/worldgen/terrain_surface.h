#ifndef PROTEUS_TERRAIN_SURFACE_H
#define PROTEUS_TERRAIN_SURFACE_H

#include "worldgen/terrain_atlas.h"

enum { SURFACE_LIMIT = 800000, SURFACE_SHORE = 8 };

typedef struct {
    double below, within, tone;
    uint8_t rgb[3];
} SurfaceBand;

typedef struct {
    int shore_step; // The coast is contoured on an 8 or a 16 m lattice.
    double lift, jitter;
    uint16_t clearance[ATLAS_COUNT]; // Metres, in atlas order.
    uint8_t cliff[ATLAS_STAMPS][4]; // Enabled, R, G, B in stamp order.
    int shore_count, palette_count;
    SurfaceBand shore[SURFACE_SHORE];
    const SurfaceBand *palette; // Final band has no upper bound.
} SurfaceRecipe;

typedef struct {
    double x, y, z;
} SurfacePoint;

typedef struct {
    SurfacePoint p[3];
} SurfaceFace;

// Unrounded simulation coordinates. Keep degenerate faces until mesh rounding.
typedef struct {
    uint32_t water_count, land_count, filled;
    SurfaceFace water[SURFACE_LIMIT], land[SURFACE_LIMIT];
    uint8_t rgb[SURFACE_LIMIT][3];
} TerrainSurface;

// Input is a validated atlas and its fields. Keep the output off the stack.
// On allocation failure or face budget overflow discard the output.
bool terrain_surface(const TerrainAtlas *atlas, const AtlasFields *fields,
    const SurfaceRecipe *recipe, TerrainSurface *out);

#endif
