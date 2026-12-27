#ifndef PROTEUS_RANGE_PLACE_H
#define PROTEUS_RANGE_PLACE_H

#include "worldgen/terrain_field.h"

// Lay a mountain range over the land of any coast: ridges where the land is broad, sized to come
// down near its shores, and the summit on the broadest. The result is an ordinary shape for
// terrain_range, which only raises writable land.
typedef struct RangePlacement {
    int32_t top; // The highest crest, 64..655 metres.
    int32_t least; // Land too narrow for a crest of this height gets no ridge, 16..top.
    int32_t ridges; // At most this many, 1..TERRAIN_RIDGES.
    double steep; // Crest height per metre to the nearest shore, 0.5..4.
} RangePlacement;

// WRITABLE is a full range grid (TERRAIN_RANGE_COUNT bytes, 0 or 1) with its first sample at X0,
// Z0. The same input gives the same shape. False, with SHAPE untouched, for invalid input or when
// no land is broad enough.
bool terrain_range_place(const uint8_t *writable, int32_t x0, int32_t z0, uint32_t seed,
    const RangePlacement *place, TerrainRangeShape *shape);

#endif
