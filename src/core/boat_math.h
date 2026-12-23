#ifndef PROTEUS_BOAT_MATH_H
#define PROTEUS_BOAT_MATH_H

/*
 * Project-owned C17 math helpers for BoatVec2, BoatVec3, BoatQuat and BoatMat4.
 * Preserves Y-up right-handed coordinates, CCW winding, X/Y/Z Euler order, row-major
 * BoatMat4 struct storage (column-major math convention matching GPU upload after transpose)
 * and separate float rounding under -ffp-contract=off.
 *
 * Vector, quaternion and matrix formulas are derived and adapted from raymath v2.0 (raylib),
 * altered to use Proteus types, prefixes and static inline C17 definitions. Original notice:
 *
 *   LICENSE: zlib/libpng
 *
 *   Copyright (c) 2015-2026 Ramon Santamaria (@raysan5)
 *
 *   This software is provided "as-is", without any express or implied warranty. In no event
 *   will the authors be held liable for any damages arising from the use of this software.
 *
 *   Permission is granted to anyone to use this software for any purpose, including commercial
 *   applications, and to alter it and redistribute it freely, subject to the following
 *   restrictions:
 *
 *     1. The origin of this software must not be misrepresented; you must not claim that you
 *     wrote the original software. If you use this software in a product, an acknowledgment
 *     in the product documentation would be appreciated but is not required.
 *
 *     2. Altered source versions must be plainly marked as such, and must not be misrepresented
 *     as being the original software.
 *
 *     3. This notice may not be removed or altered from any source distribution.
 */

#include "core/boat_types.h"

#include <math.h>
#include <stdbool.h>

#define BOAT_PI 3.14159265358979323846f
#define BOAT_EPSILON 0.000001f
#define BOAT_DEG2RAD (BOAT_PI / 180.0f)
#define BOAT_RAD2DEG (180.0f / BOAT_PI)

static inline float boat_clamp(float value, float min, float max)
{
    float result = (value < min) ? min : value;
    if (result > max)
        result = max;
    return result;
}

static inline float boat_lerp(float start, float end, float amount)
{
    return start + amount * (end - start);
}

static inline BoatColor boat_color_lerp(BoatColor a, BoatColor b, float factor)
{
    if (factor < 0.0f)
        factor = 0.0f;
    else if (factor > 1.0f)
        factor = 1.0f;
    return (BoatColor) {
        (uint8_t)((1.0f - factor) * a.r + factor * b.r),
        (uint8_t)((1.0f - factor) * a.g + factor * b.g),
        (uint8_t)((1.0f - factor) * a.b + factor * b.b),
        (uint8_t)((1.0f - factor) * a.a + factor * b.a),
    };
}

static inline int boat_float_equals(float x, float y)
{
    return fabsf(x - y) <= (BOAT_EPSILON * fmaxf(1.0f, fmaxf(fabsf(x), fabsf(y))));
}

static inline BoatVec2 boat_vec2_add(BoatVec2 a, BoatVec2 b)
{
    return (BoatVec2) { a.x + b.x, a.y + b.y };
}

static inline BoatVec2 boat_vec2_sub(BoatVec2 a, BoatVec2 b)
{
    return (BoatVec2) { a.x - b.x, a.y - b.y };
}

static inline BoatVec2 boat_vec2_scale(BoatVec2 v, float s)
{
    return (BoatVec2) { v.x * s, v.y * s };
}

static inline BoatVec2 boat_vec2_neg(BoatVec2 v) { return (BoatVec2) { -v.x, -v.y }; }

static inline float boat_vec2_dot(BoatVec2 a, BoatVec2 b) { return a.x * b.x + a.y * b.y; }

static inline float boat_vec2_len(BoatVec2 v) { return sqrtf((v.x * v.x) + (v.y * v.y)); }

static inline float boat_vec2_len_sqr(BoatVec2 v) { return (v.x * v.x) + (v.y * v.y); }

static inline float boat_vec2_dist(BoatVec2 a, BoatVec2 b)
{
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

static inline float boat_vec2_dist_sqr(BoatVec2 a, BoatVec2 b)
{
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

static inline BoatVec2 boat_vec2_norm(BoatVec2 v)
{
    BoatVec2 result = { 0 };
    float length = sqrtf((v.x * v.x) + (v.y * v.y));
    if (length > 0.0f) {
        float ilength = 1.0f / length;
        result.x = v.x * ilength;
        result.y = v.y * ilength;
    }
    return result;
}

static inline BoatVec2 boat_vec2_lerp(BoatVec2 a, BoatVec2 b, float t)
{
    return (BoatVec2) { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y) };
}

static inline BoatVec2 boat_vec2_min(BoatVec2 a, BoatVec2 b)
{
    return (BoatVec2) { fminf(a.x, b.x), fminf(a.y, b.y) };
}

static inline BoatVec2 boat_vec2_max(BoatVec2 a, BoatVec2 b)
{
    return (BoatVec2) { fmaxf(a.x, b.x), fmaxf(a.y, b.y) };
}

static inline BoatVec2 boat_vec2_move_towards(BoatVec2 v, BoatVec2 target, float max_dist)
{
    float dx = target.x - v.x;
    float dy = target.y - v.y;
    float value = (dx * dx) + (dy * dy);

    if ((value == 0.0f) || ((max_dist >= 0.0f) && (value <= max_dist * max_dist)))
        return target;

    float dist = sqrtf(value);
    return (BoatVec2) { v.x + dx / dist * max_dist, v.y + dy / dist * max_dist };
}

static inline BoatVec2 boat_vec2_rotate(BoatVec2 v, float angle)
{
    float cosres = cosf(angle);
    float sinres = sinf(angle);
    return (BoatVec2) { v.x * cosres - v.y * sinres, v.x * sinres + v.y * cosres };
}

static inline bool boat_rect_contains(BoatRect rect, BoatVec2 point)
{
    return point.x >= rect.x && point.x < rect.x + rect.width && point.y >= rect.y
        && point.y < rect.y + rect.height;
}

static inline int boat_vec2_equals(BoatVec2 a, BoatVec2 b)
{
    return (fabsf(a.x - b.x) <= (BOAT_EPSILON * fmaxf(1.0f, fmaxf(fabsf(a.x), fabsf(b.x)))))
        && (fabsf(a.y - b.y) <= (BOAT_EPSILON * fmaxf(1.0f, fmaxf(fabsf(a.y), fabsf(b.y)))));
}

static inline BoatVec3 boat_vec3_add(BoatVec3 a, BoatVec3 b)
{
    return (BoatVec3) { a.x + b.x, a.y + b.y, a.z + b.z };
}

static inline BoatVec3 boat_vec3_add_value(BoatVec3 v, float add)
{
    return (BoatVec3) { v.x + add, v.y + add, v.z + add };
}

static inline BoatVec3 boat_vec3_sub(BoatVec3 a, BoatVec3 b)
{
    return (BoatVec3) { a.x - b.x, a.y - b.y, a.z - b.z };
}

static inline BoatVec3 boat_vec3_sub_value(BoatVec3 v, float sub)
{
    return (BoatVec3) { v.x - sub, v.y - sub, v.z - sub };
}

static inline BoatVec3 boat_vec3_mul(BoatVec3 a, BoatVec3 b)
{
    return (BoatVec3) { a.x * b.x, a.y * b.y, a.z * b.z };
}

static inline BoatVec3 boat_vec3_scale(BoatVec3 v, float s)
{
    return (BoatVec3) { v.x * s, v.y * s, v.z * s };
}

static inline BoatVec3 boat_vec3_neg(BoatVec3 v) { return (BoatVec3) { -v.x, -v.y, -v.z }; }

static inline float boat_vec3_dot(BoatVec3 a, BoatVec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline BoatVec3 boat_vec3_cross(BoatVec3 a, BoatVec3 b)
{
    return (BoatVec3) { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

static inline float boat_vec3_len(BoatVec3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }

static inline float boat_vec3_len_sqr(BoatVec3 v) { return v.x * v.x + v.y * v.y + v.z * v.z; }

static inline float boat_vec3_dist(BoatVec3 a, BoatVec3 b)
{
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float dz = b.z - a.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static inline float boat_vec3_dist_sqr(BoatVec3 a, BoatVec3 b)
{
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float dz = b.z - a.z;
    return dx * dx + dy * dy + dz * dz;
}

static inline BoatVec3 boat_vec3_norm(BoatVec3 v)
{
    BoatVec3 result = v;
    float length = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (length != 0.0f) {
        float ilength = 1.0f / length;
        result.x *= ilength;
        result.y *= ilength;
        result.z *= ilength;
    }
    return result;
}

static inline BoatVec3 boat_vec3_lerp(BoatVec3 a, BoatVec3 b, float t)
{
    return (BoatVec3) { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z) };
}

static inline BoatVec3 boat_vec3_min(BoatVec3 a, BoatVec3 b)
{
    return (BoatVec3) { fminf(a.x, b.x), fminf(a.y, b.y), fminf(a.z, b.z) };
}

static inline BoatVec3 boat_vec3_max(BoatVec3 a, BoatVec3 b)
{
    return (BoatVec3) { fmaxf(a.x, b.x), fmaxf(a.y, b.y), fmaxf(a.z, b.z) };
}

static inline BoatVec3 boat_vec3_clamp(BoatVec3 v, BoatVec3 min, BoatVec3 max)
{
    return (BoatVec3) { fminf(max.x, fmaxf(min.x, v.x)), fminf(max.y, fmaxf(min.y, v.y)),
        fminf(max.z, fmaxf(min.z, v.z)) };
}

static inline BoatVec3 boat_vec3_clamp_value(BoatVec3 v, float min, float max)
{
    BoatVec3 result = v;
    float length = (v.x * v.x) + (v.y * v.y) + (v.z * v.z);
    if (length > 0.0f) {
        length = sqrtf(length);
        float scale = 1.0f;
        if (length < min)
            scale = min / length;
        else if (length > max)
            scale = max / length;
        result.x = v.x * scale;
        result.y = v.y * scale;
        result.z = v.z * scale;
    }
    return result;
}

static inline int boat_vec3_equals(BoatVec3 a, BoatVec3 b)
{
    return (fabsf(a.x - b.x) <= (BOAT_EPSILON * fmaxf(1.0f, fmaxf(fabsf(a.x), fabsf(b.x)))))
        && (fabsf(a.y - b.y) <= (BOAT_EPSILON * fmaxf(1.0f, fmaxf(fabsf(a.y), fabsf(b.y)))))
        && (fabsf(a.z - b.z) <= (BOAT_EPSILON * fmaxf(1.0f, fmaxf(fabsf(a.z), fabsf(b.z)))));
}

static inline BoatVec3 boat_vec3_transform(BoatVec3 v, BoatMat4 m)
{
    float x = v.x;
    float y = v.y;
    float z = v.z;
    return (BoatVec3) { m.m0 * x + m.m4 * y + m.m8 * z + m.m12,
        m.m1 * x + m.m5 * y + m.m9 * z + m.m13, m.m2 * x + m.m6 * y + m.m10 * z + m.m14 };
}

static inline BoatQuat boat_quat_identity(void) { return (BoatQuat) { 0.0f, 0.0f, 0.0f, 1.0f }; }

static inline BoatQuat boat_quat_norm(BoatQuat q)
{
    float length = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (length == 0.0f)
        length = 1.0f;
    float ilength = 1.0f / length;
    return (BoatQuat) { q.x * ilength, q.y * ilength, q.z * ilength, q.w * ilength };
}

static inline BoatQuat boat_quat_from_vec3_to_vec3(BoatVec3 from, BoatVec3 to)
{
    float cos2theta = from.x * to.x + from.y * to.y + from.z * to.z;
    BoatVec3 cross = { from.y * to.z - from.z * to.y, from.z * to.x - from.x * to.z,
        from.x * to.y - from.y * to.x };

    BoatQuat q = { cross.x, cross.y, cross.z,
        sqrtf(cross.x * cross.x + cross.y * cross.y + cross.z * cross.z + cos2theta * cos2theta)
            + cos2theta };

    float length = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (length == 0.0f)
        length = 1.0f;
    float ilength = 1.0f / length;
    return (BoatQuat) { q.x * ilength, q.y * ilength, q.z * ilength, q.w * ilength };
}

static inline BoatMat4 boat_quat_to_mat4(BoatQuat q)
{
    BoatMat4 result = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f };

    float a2 = q.x * q.x;
    float b2 = q.y * q.y;
    float c2 = q.z * q.z;
    float ac = q.x * q.z;
    float ab = q.x * q.y;
    float bc = q.y * q.z;
    float ad = q.w * q.x;
    float bd = q.w * q.y;
    float cd = q.w * q.z;

    result.m0 = 1.0f - 2.0f * (b2 + c2);
    result.m1 = 2.0f * (ab + cd);
    result.m2 = 2.0f * (ac - bd);

    result.m4 = 2.0f * (ab - cd);
    result.m5 = 1.0f - 2.0f * (a2 + c2);
    result.m6 = 2.0f * (bc + ad);

    result.m8 = 2.0f * (ac + bd);
    result.m9 = 2.0f * (bc - ad);
    result.m10 = 1.0f - 2.0f * (a2 + b2);

    return result;
}

static inline BoatMat4 boat_mat4_identity(void)
{
    return (BoatMat4) { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f };
}

static inline BoatMat4 boat_mat4_mul(BoatMat4 left, BoatMat4 right)
{
    BoatMat4 result = { 0 };

    result.m0 = left.m0 * right.m0 + left.m1 * right.m4 + left.m2 * right.m8 + left.m3 * right.m12;
    result.m1 = left.m0 * right.m1 + left.m1 * right.m5 + left.m2 * right.m9 + left.m3 * right.m13;
    result.m2 = left.m0 * right.m2 + left.m1 * right.m6 + left.m2 * right.m10 + left.m3 * right.m14;
    result.m3 = left.m0 * right.m3 + left.m1 * right.m7 + left.m2 * right.m11 + left.m3 * right.m15;
    result.m4 = left.m4 * right.m0 + left.m5 * right.m4 + left.m6 * right.m8 + left.m7 * right.m12;
    result.m5 = left.m4 * right.m1 + left.m5 * right.m5 + left.m6 * right.m9 + left.m7 * right.m13;
    result.m6 = left.m4 * right.m2 + left.m5 * right.m6 + left.m6 * right.m10 + left.m7 * right.m14;
    result.m7 = left.m4 * right.m3 + left.m5 * right.m7 + left.m6 * right.m11 + left.m7 * right.m15;
    result.m8
        = left.m8 * right.m0 + left.m9 * right.m4 + left.m10 * right.m8 + left.m11 * right.m12;
    result.m9
        = left.m8 * right.m1 + left.m9 * right.m5 + left.m10 * right.m9 + left.m11 * right.m13;
    result.m10
        = left.m8 * right.m2 + left.m9 * right.m6 + left.m10 * right.m10 + left.m11 * right.m14;
    result.m11
        = left.m8 * right.m3 + left.m9 * right.m7 + left.m10 * right.m11 + left.m11 * right.m15;
    result.m12
        = left.m12 * right.m0 + left.m13 * right.m4 + left.m14 * right.m8 + left.m15 * right.m12;
    result.m13
        = left.m12 * right.m1 + left.m13 * right.m5 + left.m14 * right.m9 + left.m15 * right.m13;
    result.m14
        = left.m12 * right.m2 + left.m13 * right.m6 + left.m14 * right.m10 + left.m15 * right.m14;
    result.m15
        = left.m12 * right.m3 + left.m13 * right.m7 + left.m14 * right.m11 + left.m15 * right.m15;

    return result;
}

static inline BoatMat4 boat_mat4_transpose(BoatMat4 m)
{
    BoatMat4 result = { 0 };
    result.m0 = m.m0;
    result.m1 = m.m4;
    result.m2 = m.m8;
    result.m3 = m.m12;
    result.m4 = m.m1;
    result.m5 = m.m5;
    result.m6 = m.m9;
    result.m7 = m.m13;
    result.m8 = m.m2;
    result.m9 = m.m6;
    result.m10 = m.m10;
    result.m11 = m.m14;
    result.m12 = m.m3;
    result.m13 = m.m7;
    result.m14 = m.m11;
    result.m15 = m.m15;
    return result;
}

static inline BoatMat4 boat_mat4_invert(BoatMat4 m)
{
    BoatMat4 result = { 0 };

    float a00 = m.m0, a01 = m.m1, a02 = m.m2, a03 = m.m3;
    float a10 = m.m4, a11 = m.m5, a12 = m.m6, a13 = m.m7;
    float a20 = m.m8, a21 = m.m9, a22 = m.m10, a23 = m.m11;
    float a30 = m.m12, a31 = m.m13, a32 = m.m14, a33 = m.m15;

    float b00 = a00 * a11 - a01 * a10;
    float b01 = a00 * a12 - a02 * a10;
    float b02 = a00 * a13 - a03 * a10;
    float b03 = a01 * a12 - a02 * a11;
    float b04 = a01 * a13 - a03 * a11;
    float b05 = a02 * a13 - a03 * a12;
    float b06 = a20 * a31 - a21 * a30;
    float b07 = a20 * a32 - a22 * a30;
    float b08 = a20 * a33 - a23 * a30;
    float b09 = a21 * a32 - a22 * a31;
    float b10 = a21 * a33 - a23 * a31;
    float b11 = a22 * a33 - a23 * a32;

    float inv_det = 1.0f / (b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06);

    result.m0 = (a11 * b11 - a12 * b10 + a13 * b09) * inv_det;
    result.m1 = (-a01 * b11 + a02 * b10 - a03 * b09) * inv_det;
    result.m2 = (a31 * b05 - a32 * b04 + a33 * b03) * inv_det;
    result.m3 = (-a21 * b05 + a22 * b04 - a23 * b03) * inv_det;
    result.m4 = (-a10 * b11 + a12 * b08 - a13 * b07) * inv_det;
    result.m5 = (a00 * b11 - a02 * b08 + a03 * b07) * inv_det;
    result.m6 = (-a30 * b05 + a32 * b02 - a33 * b01) * inv_det;
    result.m7 = (a20 * b05 - a22 * b02 + a23 * b01) * inv_det;
    result.m8 = (a10 * b10 - a11 * b08 + a13 * b06) * inv_det;
    result.m9 = (-a00 * b10 + a01 * b08 - a03 * b06) * inv_det;
    result.m10 = (a30 * b04 - a31 * b02 + a33 * b00) * inv_det;
    result.m11 = (-a20 * b04 + a21 * b02 - a23 * b00) * inv_det;
    result.m12 = (-a10 * b09 + a11 * b07 - a12 * b06) * inv_det;
    result.m13 = (a00 * b09 - a01 * b07 + a02 * b06) * inv_det;
    result.m14 = (-a30 * b03 + a31 * b01 - a32 * b00) * inv_det;
    result.m15 = (a20 * b03 - a21 * b01 + a22 * b00) * inv_det;

    return result;
}

static inline BoatMat4 boat_mat4_translate(float x, float y, float z)
{
    return (BoatMat4) { 1.0f, 0.0f, 0.0f, x, 0.0f, 1.0f, 0.0f, y, 0.0f, 0.0f, 1.0f, z, 0.0f, 0.0f,
        0.0f, 1.0f };
}

static inline BoatMat4 boat_mat4_scale(float x, float y, float z)
{
    return (BoatMat4) { x, 0.0f, 0.0f, 0.0f, 0.0f, y, 0.0f, 0.0f, 0.0f, 0.0f, z, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f };
}

static inline BoatMat4 boat_mat4_rotate_x(float angle)
{
    BoatMat4 result = boat_mat4_identity();
    float cosres = cosf(angle);
    float sinres = sinf(angle);
    result.m5 = cosres;
    result.m6 = sinres;
    result.m9 = -sinres;
    result.m10 = cosres;
    return result;
}

static inline BoatMat4 boat_mat4_rotate_y(float angle)
{
    BoatMat4 result = boat_mat4_identity();
    float cosres = cosf(angle);
    float sinres = sinf(angle);
    result.m0 = cosres;
    result.m2 = -sinres;
    result.m8 = sinres;
    result.m10 = cosres;
    return result;
}

static inline BoatMat4 boat_mat4_rotate_z(float angle)
{
    BoatMat4 result = boat_mat4_identity();
    float cosres = cosf(angle);
    float sinres = sinf(angle);
    result.m0 = cosres;
    result.m1 = sinres;
    result.m4 = -sinres;
    result.m5 = cosres;
    return result;
}

static inline BoatMat4 boat_mat4_rotate_xyz(BoatVec3 angle)
{
    BoatMat4 result = boat_mat4_identity();

    float cosz = cosf(-angle.z);
    float sinz = sinf(-angle.z);
    float cosy = cosf(-angle.y);
    float siny = sinf(-angle.y);
    float cosx = cosf(-angle.x);
    float sinx = sinf(-angle.x);

    result.m0 = cosz * cosy;
    result.m1 = (cosz * siny * sinx) - (sinz * cosx);
    result.m2 = (cosz * siny * cosx) + (sinz * sinx);

    result.m4 = sinz * cosy;
    result.m5 = (sinz * siny * sinx) + (cosz * cosx);
    result.m6 = (sinz * siny * cosx) - (cosz * sinx);

    result.m8 = -siny;
    result.m9 = cosy * sinx;
    result.m10 = cosy * cosx;

    return result;
}

static inline BoatMat4 boat_mat4_perspective(
    double fov_y, double aspect, double near_plane, double far_plane)
{
    BoatMat4 result = { 0 };

    double top = near_plane * tan(fov_y * 0.5);
    double bottom = -top;
    double right = top * aspect;
    double left = -right;

    float rl = (float)(right - left);
    float tb = (float)(top - bottom);
    float fn = (float)(far_plane - near_plane);

    result.m0 = ((float)near_plane * 2.0f) / rl;
    result.m5 = ((float)near_plane * 2.0f) / tb;
    result.m8 = ((float)right + (float)left) / rl;
    result.m9 = ((float)top + (float)bottom) / tb;
    result.m10 = -((float)far_plane + (float)near_plane) / fn;
    result.m11 = -1.0f;
    result.m14 = -((float)far_plane * (float)near_plane * 2.0f) / fn;

    return result;
}

static inline BoatMat4 boat_mat4_ortho(
    double left, double right, double bottom, double top, double near_plane, double far_plane)
{
    BoatMat4 result = { 0 };

    float rl = (float)(right - left);
    float tb = (float)(top - bottom);
    float fn = (float)(far_plane - near_plane);

    result.m0 = 2.0f / rl;
    result.m5 = 2.0f / tb;
    result.m10 = -2.0f / fn;
    result.m12 = -((float)left + (float)right) / rl;
    result.m13 = -((float)top + (float)bottom) / tb;
    result.m14 = -((float)far_plane + (float)near_plane) / fn;
    result.m15 = 1.0f;

    return result;
}

static inline BoatMat4 boat_mat4_look_at(BoatVec3 eye, BoatVec3 target, BoatVec3 up)
{
    BoatMat4 result = { 0 };

    BoatVec3 vz = { eye.x - target.x, eye.y - target.y, eye.z - target.z };
    float length = sqrtf(vz.x * vz.x + vz.y * vz.y + vz.z * vz.z);
    if (length == 0.0f)
        length = 1.0f;
    float ilength = 1.0f / length;
    vz.x *= ilength;
    vz.y *= ilength;
    vz.z *= ilength;

    BoatVec3 vx
        = { up.y * vz.z - up.z * vz.y, up.z * vz.x - up.x * vz.z, up.x * vz.y - up.y * vz.x };
    length = sqrtf(vx.x * vx.x + vx.y * vx.y + vx.z * vx.z);
    if (length == 0.0f)
        length = 1.0f;
    ilength = 1.0f / length;
    vx.x *= ilength;
    vx.y *= ilength;
    vx.z *= ilength;

    BoatVec3 vy
        = { vz.y * vx.z - vz.z * vx.y, vz.z * vx.x - vz.x * vx.z, vz.x * vx.y - vz.y * vx.x };

    result.m0 = vx.x;
    result.m1 = vy.x;
    result.m2 = vz.x;
    result.m3 = 0.0f;
    result.m4 = vx.y;
    result.m5 = vy.y;
    result.m6 = vz.y;
    result.m7 = 0.0f;
    result.m8 = vx.z;
    result.m9 = vy.z;
    result.m10 = vz.z;
    result.m11 = 0.0f;
    result.m12 = -(vx.x * eye.x + vx.y * eye.y + vx.z * eye.z);
    result.m13 = -(vy.x * eye.x + vy.y * eye.y + vy.z * eye.z);
    result.m14 = -(vz.x * eye.x + vz.y * eye.y + vz.z * eye.z);
    result.m15 = 1.0f;

    return result;
}

static inline void boat_mat4_to_float16(BoatMat4 m, float out[16])
{
    out[0] = m.m0;
    out[1] = m.m1;
    out[2] = m.m2;
    out[3] = m.m3;
    out[4] = m.m4;
    out[5] = m.m5;
    out[6] = m.m6;
    out[7] = m.m7;
    out[8] = m.m8;
    out[9] = m.m9;
    out[10] = m.m10;
    out[11] = m.m11;
    out[12] = m.m12;
    out[13] = m.m13;
    out[14] = m.m14;
    out[15] = m.m15;
}

#endif
