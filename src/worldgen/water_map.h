#ifndef PROTEUS_WATER_MAP_H
#define PROTEUS_WATER_MAP_H

#include "worldgen/water_check.h"

// Answers questions about points on the water of a checked mesh. Points are in simulation
// coordinates.
typedef struct WaterMap WaterMap;

enum { WATER_MAP_REACH = 64 };

// Copies what it needs. BODY is one number for each face. NULL for a face or edge without its
// vertices, for a map too large to index or without memory.
WaterMap *water_map_create(const SurfacePoint *vertices, size_t vertex_count,
    const uint32_t (*faces)[3], const uint32_t *body, size_t count, const uint32_t (*shore)[2],
    size_t shore_count);
void water_map_destroy(WaterMap *map);

// The body of water at a point, or -1 on land.
int64_t water_map_body(const WaterMap *map, double x, double z);

// Metres to the nearest shore, at most LIMIT, which is itself at most WATER_MAP_REACH.
double water_map_shore(const WaterMap *map, double x, double z, double limit);

#endif
