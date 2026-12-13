#ifndef PROTEUS_BOAT_RAYLIB_BRIDGE_H
#define PROTEUS_BOAT_RAYLIB_BRIDGE_H

// Temporary RE2.1 internal conversion bridge for core, net, scenery, plugin, room and session
// implementation files that still call raymath functions. Never include this from public core,
// net, scenery, plugin or session headers. Replaced by project math (boat_math.h) in RE2.2.

#include "core/boat_types.h"
#include "raylib.h"
#include "raymath.h"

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

#endif

static inline BoatVec2 boat_vec2_add(BoatVec2 a, BoatVec2 b)
{
    return boat_vec2_from_rl(Vector2Add(boat_vec2_to_rl(a), boat_vec2_to_rl(b)));
}

static inline BoatVec2 boat_vec2_sub(BoatVec2 a, BoatVec2 b)
{
    return boat_vec2_from_rl(Vector2Subtract(boat_vec2_to_rl(a), boat_vec2_to_rl(b)));
}

static inline BoatVec2 boat_vec2_scale(BoatVec2 v, float s)
{
    return boat_vec2_from_rl(Vector2Scale(boat_vec2_to_rl(v), s));
}

static inline BoatVec2 boat_vec2_neg(BoatVec2 v)
{
    return boat_vec2_from_rl(Vector2Negate(boat_vec2_to_rl(v)));
}

static inline float boat_vec2_dot(BoatVec2 a, BoatVec2 b)
{
    return Vector2DotProduct(boat_vec2_to_rl(a), boat_vec2_to_rl(b));
}

static inline float boat_vec2_len(BoatVec2 v) { return Vector2Length(boat_vec2_to_rl(v)); }

static inline float boat_vec2_len_sqr(BoatVec2 v) { return Vector2LengthSqr(boat_vec2_to_rl(v)); }

static inline float boat_vec2_dist(BoatVec2 a, BoatVec2 b)
{
    return Vector2Distance(boat_vec2_to_rl(a), boat_vec2_to_rl(b));
}

static inline float boat_vec2_dist_sqr(BoatVec2 a, BoatVec2 b)
{
    return Vector2DistanceSqr(boat_vec2_to_rl(a), boat_vec2_to_rl(b));
}

static inline BoatVec2 boat_vec2_norm(BoatVec2 v)
{
    return boat_vec2_from_rl(Vector2Normalize(boat_vec2_to_rl(v)));
}

static inline BoatVec2 boat_vec2_lerp(BoatVec2 a, BoatVec2 b, float t)
{
    return boat_vec2_from_rl(Vector2Lerp(boat_vec2_to_rl(a), boat_vec2_to_rl(b), t));
}

static inline BoatVec2 boat_vec2_min(BoatVec2 a, BoatVec2 b)
{
    return boat_vec2_from_rl(Vector2Min(boat_vec2_to_rl(a), boat_vec2_to_rl(b)));
}

static inline BoatVec2 boat_vec2_max(BoatVec2 a, BoatVec2 b)
{
    return boat_vec2_from_rl(Vector2Max(boat_vec2_to_rl(a), boat_vec2_to_rl(b)));
}

static inline BoatVec2 boat_vec2_move_towards(BoatVec2 v, BoatVec2 target, float max_dist)
{
    return boat_vec2_from_rl(
        Vector2MoveTowards(boat_vec2_to_rl(v), boat_vec2_to_rl(target), max_dist));
}

static inline int boat_vec2_equals(BoatVec2 a, BoatVec2 b)
{
    return Vector2Equals(boat_vec2_to_rl(a), boat_vec2_to_rl(b));
}

static inline int boat_vec3_equals(BoatVec3 a, BoatVec3 b)
{
    return Vector3Equals(boat_vec3_to_rl(a), boat_vec3_to_rl(b));
}

static inline BoatVec3 boat_vec3_add(BoatVec3 a, BoatVec3 b)
{
    return boat_vec3_from_rl(Vector3Add(boat_vec3_to_rl(a), boat_vec3_to_rl(b)));
}

static inline BoatVec3 boat_vec3_sub(BoatVec3 a, BoatVec3 b)
{
    return boat_vec3_from_rl(Vector3Subtract(boat_vec3_to_rl(a), boat_vec3_to_rl(b)));
}

static inline BoatVec3 boat_vec3_mul(BoatVec3 a, BoatVec3 b)
{
    return boat_vec3_from_rl(Vector3Multiply(boat_vec3_to_rl(a), boat_vec3_to_rl(b)));
}

static inline BoatVec3 boat_vec3_scale(BoatVec3 v, float s)
{
    return boat_vec3_from_rl(Vector3Scale(boat_vec3_to_rl(v), s));
}

static inline BoatVec3 boat_vec3_neg(BoatVec3 v)
{
    return boat_vec3_from_rl(Vector3Negate(boat_vec3_to_rl(v)));
}

static inline float boat_vec3_dot(BoatVec3 a, BoatVec3 b)
{
    return Vector3DotProduct(boat_vec3_to_rl(a), boat_vec3_to_rl(b));
}

static inline BoatVec3 boat_vec3_cross(BoatVec3 a, BoatVec3 b)
{
    return boat_vec3_from_rl(Vector3CrossProduct(boat_vec3_to_rl(a), boat_vec3_to_rl(b)));
}

static inline float boat_vec3_len(BoatVec3 v) { return Vector3Length(boat_vec3_to_rl(v)); }

static inline float boat_vec3_len_sqr(BoatVec3 v) { return Vector3LengthSqr(boat_vec3_to_rl(v)); }

static inline float boat_vec3_dist(BoatVec3 a, BoatVec3 b)
{
    return Vector3Distance(boat_vec3_to_rl(a), boat_vec3_to_rl(b));
}

static inline BoatVec3 boat_vec3_norm(BoatVec3 v)
{
    return boat_vec3_from_rl(Vector3Normalize(boat_vec3_to_rl(v)));
}

static inline BoatVec3 boat_vec3_lerp(BoatVec3 a, BoatVec3 b, float t)
{
    return boat_vec3_from_rl(Vector3Lerp(boat_vec3_to_rl(a), boat_vec3_to_rl(b), t));
}

static inline BoatVec3 boat_vec3_min(BoatVec3 a, BoatVec3 b)
{
    return boat_vec3_from_rl(Vector3Min(boat_vec3_to_rl(a), boat_vec3_to_rl(b)));
}

static inline BoatVec3 boat_vec3_max(BoatVec3 a, BoatVec3 b)
{
    return boat_vec3_from_rl(Vector3Max(boat_vec3_to_rl(a), boat_vec3_to_rl(b)));
}

static inline BoatVec3 boat_vec3_clamp_value(BoatVec3 v, float min, float max)
{
    return boat_vec3_from_rl(Vector3ClampValue(boat_vec3_to_rl(v), min, max));
}

static inline BoatVec3 boat_vec3_transform(BoatVec3 v, BoatMat4 m)
{
    return boat_vec3_from_rl(Vector3Transform(boat_vec3_to_rl(v), boat_mat4_to_rl(m)));
}

static inline BoatMat4 boat_mat4_mul(BoatMat4 a, BoatMat4 b)
{
    return boat_mat4_from_rl(MatrixMultiply(boat_mat4_to_rl(a), boat_mat4_to_rl(b)));
}

static inline BoatMat4 boat_mat4_transpose(BoatMat4 m)
{
    return boat_mat4_from_rl(MatrixTranspose(boat_mat4_to_rl(m)));
}

static inline BoatMat4 boat_mat4_invert(BoatMat4 m)
{
    return boat_mat4_from_rl(MatrixInvert(boat_mat4_to_rl(m)));
}

static inline BoatMat4 boat_mat4_rotate_x(float angle)
{
    return boat_mat4_from_rl(MatrixRotateX(angle));
}

static inline BoatMat4 boat_mat4_rotate_y(float angle)
{
    return boat_mat4_from_rl(MatrixRotateY(angle));
}

static inline BoatMat4 boat_mat4_rotate_z(float angle)
{
    return boat_mat4_from_rl(MatrixRotateZ(angle));
}

static inline BoatMat4 boat_mat4_rotate_xyz(BoatVec3 angle)
{
    return boat_mat4_from_rl(MatrixRotateXYZ(boat_vec3_to_rl(angle)));
}

#endif
