#ifndef PROTEUS_GEOMETRY3D_H
#define PROTEUS_GEOMETRY3D_H

#include "core/boat_types.h"

#include <stddef.h>

// Data-only geometry shared by simulation queries and renderers; no drawing declarations.
// World and model coordinates are Y-up. Mesh triangles wind counterclockwise when viewed
// from outside.
typedef struct {
    unsigned int vertices[3];
    BoatColor color;
} Triangle3D;

_Static_assert(sizeof(Triangle3D) == 16, "Triangle3D matches scenery.bin packed layout");
_Static_assert(offsetof(Triangle3D, color) == 12, "Triangle3D color offset matches scenery.bin");

typedef struct {
    const BoatVec3 *vertices;
    const Triangle3D *triangles;
    size_t triangle_count;
} Mesh3D;

typedef struct {
    BoatVec3 position;
    BoatVec3 rotation; // Radians: local X, then Y, then Z.
    BoatVec3 scale; // Positive components; zero or mirrored scales are unsupported.
} Transform3D;

#endif
