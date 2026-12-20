#ifndef PROTEUS_BOAT_TYPES_H
#define PROTEUS_BOAT_TYPES_H

#include <stdint.h>

// Project-owned value types shared across simulation, scenery, net, plugin data and renderers.
// Non-colliding names let translation units that still include raylib.h convert explicitly at the
// boundary during RE2-RE4. Coordinates are Y-up right-handed; BoatMat4 stores elements row-major
// in struct fields (matching raymath layout; transposed to column-major on GPU upload).

typedef struct BoatVec2 {
    float x;
    float y;
} BoatVec2;

typedef struct BoatVec3 {
    float x;
    float y;
    float z;
} BoatVec3;

typedef struct BoatQuat {
    float x;
    float y;
    float z;
    float w;
} BoatQuat;

typedef struct BoatMat4 {
    float m0, m4, m8, m12;
    float m1, m5, m9, m13;
    float m2, m6, m10, m14;
    float m3, m7, m11, m15;
} BoatMat4;

typedef struct BoatColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} BoatColor;

typedef struct BoatRect {
    float x;
    float y;
    float width;
    float height;
} BoatRect;

typedef struct BoatBoundingBox {
    BoatVec3 min;
    BoatVec3 max;
} BoatBoundingBox;

_Static_assert(sizeof(BoatVec2) == 2 * sizeof(float), "BoatVec2 must be tightly packed");
_Static_assert(sizeof(BoatVec3) == 3 * sizeof(float), "BoatVec3 must be tightly packed");
_Static_assert(sizeof(BoatQuat) == 4 * sizeof(float), "BoatQuat must be tightly packed");
_Static_assert(sizeof(BoatMat4) == 16 * sizeof(float), "BoatMat4 must be tightly packed");
_Static_assert(sizeof(BoatColor) == 4, "BoatColor must be 4 bytes RGBA");
_Static_assert(sizeof(BoatRect) == 4 * sizeof(float), "BoatRect must be tightly packed");
_Static_assert(
    sizeof(BoatBoundingBox) == 6 * sizeof(float), "BoatBoundingBox must be tightly packed");

#endif
