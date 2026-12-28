#ifndef PROTEUS_MESH_FACE_H
#define PROTEUS_MESH_FACE_H

// How faces enter a world's mesh. Shared by water_mesh.c and world_mesh.c only.
#include "worldgen/terrain_surface.h"

#include <math.h>
#include <string.h>

// A face as the mesh holds it. One without area keeps its vertices but is not drawn.
typedef struct {
    SurfacePoint p[3];
    bool solid;
} MeshFace;

// The double nearest to V rounded to four decimals, ties to even, like Python's round(v, 4).
static inline double mesh_round(double v)
{
    double low = floor(v * 1e4), over = fma(v, 1e4, -(low + 0.5));
    if (over > 0 || (over == 0 && fmod(low, 2) != 0))
        ++low;
    return copysign(low / 1e4, v);
}

static inline bool mesh_same(SurfacePoint a, SurfacePoint b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

static inline MeshFace mesh_face(SurfaceFace face)
{
    MeshFace out;
    for (int i = 0; i < 3; ++i)
        out.p[i] = (SurfacePoint) { mesh_round(-face.p[i].x), mesh_round(face.p[i].y),
            mesh_round(face.p[i].z) };
    SurfacePoint a = out.p[0], b = out.p[1], c = out.p[2];
    double area = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
    bool flat = a.y == 0 && b.y == 0 && c.y == 0;
    out.solid
        = !mesh_same(a, b) && !mesh_same(b, c) && !mesh_same(a, c) && !(flat && fabs(area) < 1e-7);
    return out;
}

static inline uint64_t mesh_mix(uint64_t hash, double v)
{
    uint64_t bits;
    v += 0.0; // -0 equals 0.
    memcpy(&bits, &v, sizeof(bits));
    hash = (hash ^ bits) * UINT64_C(0x9E3779B97F4A7C15);
    return hash ^ hash >> 32;
}

static inline uint64_t mesh_hash(SurfacePoint p)
{
    return mesh_mix(mesh_mix(mesh_mix(0, p.x), p.y), p.z);
}

#endif
