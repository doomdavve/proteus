#ifndef PROTEUS_LAND_MAP_H
#define PROTEUS_LAND_MAP_H

#include "worldgen/terrain_surface.h"

// Heights on the land of a finished mesh, facet by facet: what a building, a path or a foot stands
// on. Mesh X is the negative of simulation X. Points are in simulation coordinates.
typedef struct LandMap LandMap;

// Copies what it needs. NULL without faces, for a face without its vertices, for a map too large to
// index or without memory.
LandMap *land_map_create(
    const SurfacePoint *vertices, size_t vertex_count, const uint32_t (*faces)[3], size_t count);
void land_map_destroy(LandMap *map);

// The height at a point, from the first of the faces that hold it. NaN off the land.
double land_map_height(const LandMap *map, double x, double z);

// Where the line from A to B crosses edges of the land, as shares of its length between 0 and 1, in
// no order and with repeats. Writes at most LIMIT and returns how many there are.
size_t land_map_crossings(
    const LandMap *map, AtlasPoint a, AtlasPoint b, double *shares, size_t limit);

#endif
