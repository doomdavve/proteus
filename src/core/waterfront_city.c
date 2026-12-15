#include "core/waterfront_city.h"

#define Vector3 BoatVec3
#include "../../assets/geometry/river/water.h"
#undef Vector3

static const Mesh3D river = { river_water_vertices, river_water_triangles,
    sizeof(river_water_triangles) / sizeof(river_water_triangles[0]) };

const BoatMapDescription waterfront_city_river_map = { .mesh = &river,
    .bridge_first_triangle = sizeof(river_water_triangles) / sizeof(river_water_triangles[0]) };
