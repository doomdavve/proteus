#ifndef PROTEUS_BOAT_RAYLIB_TYPES_H
#define PROTEUS_BOAT_RAYLIB_TYPES_H

// Thin value conversions between project core types (core/boat_types.h) and raylib types for
// still-raylib downstream modules (proteus_render, proteus_gpu, apps/, tools/, tests/) in RE2-RE4.

#include "core/boat_types.h"
#include "platform/boat_image.h"
#include "raylib.h"

#ifndef PROTEUS_BOAT_RAYLIB_CONVERSIONS
#define PROTEUS_BOAT_RAYLIB_CONVERSIONS

static inline Vector2 boat_vec2_to_rl(BoatVec2 v) { return (Vector2) { v.x, v.y }; }

static inline BoatVec2 boat_vec2_from_rl(Vector2 v) { return (BoatVec2) { v.x, v.y }; }

static inline Vector3 boat_vec3_to_rl(BoatVec3 v) { return (Vector3) { v.x, v.y, v.z }; }

static inline BoatVec3 boat_vec3_from_rl(Vector3 v) { return (BoatVec3) { v.x, v.y, v.z }; }

static inline Quaternion boat_quat_to_rl(BoatQuat q) { return (Quaternion) { q.x, q.y, q.z, q.w }; }

static inline BoatQuat boat_quat_from_rl(Quaternion q) { return (BoatQuat) { q.x, q.y, q.z, q.w }; }

static inline Matrix boat_mat4_to_rl(BoatMat4 m)
{
    return (Matrix) { m.m0, m.m4, m.m8, m.m12, m.m1, m.m5, m.m9, m.m13, m.m2, m.m6, m.m10, m.m14,
        m.m3, m.m7, m.m11, m.m15 };
}

static inline BoatMat4 boat_mat4_from_rl(Matrix m)
{
    return (BoatMat4) { m.m0, m.m4, m.m8, m.m12, m.m1, m.m5, m.m9, m.m13, m.m2, m.m6, m.m10, m.m14,
        m.m3, m.m7, m.m11, m.m15 };
}

static inline Color boat_color_to_rl(BoatColor c) { return (Color) { c.r, c.g, c.b, c.a }; }

static inline BoatColor boat_color_from_rl(Color c) { return (BoatColor) { c.r, c.g, c.b, c.a }; }

static inline Rectangle boat_rect_to_rl(BoatRect r)
{
    return (Rectangle) { r.x, r.y, r.width, r.height };
}

static inline BoatRect boat_rect_from_rl(Rectangle r)
{
    return (BoatRect) { r.x, r.y, r.width, r.height };
}

static inline BoundingBox boat_bounding_box_to_rl(BoatBoundingBox b)
{
    return (BoundingBox) { boat_vec3_to_rl(b.min), boat_vec3_to_rl(b.max) };
}

static inline BoatBoundingBox boat_bounding_box_from_rl(BoundingBox b)
{
    return (BoatBoundingBox) { boat_vec3_from_rl(b.min), boat_vec3_from_rl(b.max) };
}

// Borrowed raylib Image view over a top-left RGBA8 BoatImage. Never pass the result to UnloadImage.
static inline Image boat_image_to_rl(BoatImage image)
{
    if (!image.pixels || image.width <= 0 || image.height <= 0)
        return (Image) { 0 };
    return (Image) {
        .data = image.pixels,
        .width = image.width,
        .height = image.height,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
    };
}

// Borrowed BoatImage view over an uncompressed RGBA8 raylib Image. Never pass to boat_image_free.
static inline BoatImage boat_image_from_rl(Image image)
{
    if (!image.data || image.width <= 0 || image.height <= 0
        || image.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8)
        return (BoatImage) { 0 };
    return (BoatImage) {
        .width = image.width,
        .height = image.height,
        .pixels = (uint8_t *)image.data,
    };
}

#endif

#endif
