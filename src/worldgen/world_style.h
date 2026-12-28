#ifndef PROTEUS_WORLD_STYLE_H
#define PROTEUS_WORLD_STYLE_H

#include "worldgen/boulders.h"
#include "worldgen/range_place.h"
#include "worldgen/terrain_surface.h"

enum { WORLD_BANDS = 16 };

// What the worlds of a kind have in common, whatever their seed: a recipe as data
// (docs/PROCEDURAL_WORLD.md).
typedef struct {
    const char *name;
    AtlasRelief relief; // Hills. Zero gain for none.
    double village_shelf; // Metres of gentle ground around villages.
    int32_t shore_step; // Of the coast's mesh, 8 or 16 m.
    double shore_lift, shore_jitter; // How knobbly the shore is.
    int32_t shore_count, palette_count;
    SurfaceBand shore[SURFACE_SHORE];
    SurfaceBand palette[WORLD_BANDS]; // Land colours by height. The last has no upper bound.
    BoulderStyle boulders; // Zero every_m for none.
    RangePlacement range; // Mountains. Zero top for none.
    bool ocean; // Open sea around the map.
    bool dressed; // Villages with looks of their own, and people: WorldBrief.dressed.
    int32_t quota[COAST_ROLES]; // The most settlements of each role.
} WorldStyle;

typedef enum { STYLE_NO_MOUNTAINS, STYLE_LOW_MOUNTAINS, STYLE_HIGH_MOUNTAINS } StyleMountains;
typedef enum { STYLE_FEW_VILLAGES, STYLE_SOME_VILLAGES, STYLE_MANY_VILLAGES } StyleVillages;
// BASE with a player's choices. High mountains and some villages are BASE's own.
WorldStyle world_style_choose(
    const WorldStyle *base, StyleMountains mountains, StyleVillages villages);

extern const WorldStyle world_style_lofoten; // tools/recipes/lofoten-style.json.

#endif
