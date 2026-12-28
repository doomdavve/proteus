#ifndef PROTEUS_WORLD_FIXTURE_H
#define PROTEUS_WORLD_FIXTURE_H

#include "support/settle_fixture.h"
#include "worldgen/world_lay.h"

enum { WORLD_FACES = 5000000 }; // More than any world here has.

static const SettleColour sea = { 10, 60, 90 }, grass = { 90, 120, 60 };

// The coast within AROUND cells of the start as two triangles to a cell, and the brief to lay it. A
// cell is land where all its corners are. Free it with world_brief_free.
static inline bool world_brief(const SettleFixture *f, int around, WorldBrief *out)
{
    const SiteGround *g = &f->brief.ground;
    const int side = g->side, west = (int)g->origin_i - around, north = (int)g->origin_j - around;
    if (west < 1 || north < 1 || west + 2 * around > side - 2 || north + 2 * around > side - 2)
        return false;
    SurfaceFace *faces[2];
    size_t count[2] = { 0 }, room = (size_t)(8 * around * around);
    uint8_t *dry = calloc((size_t)side * (size_t)side, 1);
    faces[0] = malloc(room * sizeof(**faces));
    faces[1] = malloc(room * sizeof(**faces));
    if (!dry || !faces[0] || !faces[1])
        return false;
    for (int j = 0; j < side - 1; ++j)
        for (int i = 0; i < side - 1; ++i) {
            const int32_t *h = g->height + j * side + i;
            dry[j * side + i] = h[0] > 0 && h[1] > 0 && h[side] > 0 && h[side + 1] > 0;
        }
    for (int j = north; j < north + 2 * around; ++j) {
        for (int i = west; i < west + 2 * around; ++i) {
            SurfacePoint p[4];
            for (int k = 0; k < 4; ++k) {
                int u = i + (k & 1), v = j + (k >> 1), at = v * side + u;
                bool inland = dry[at] && dry[at - 1] && dry[at - side] && dry[at - side - 1];
                p[k] = (SurfacePoint) { (g->origin_i - u) * g->cell, inland ? g->ground[at] : 0,
                    (g->origin_j - v) * g->cell };
            }
            int kind = dry[j * side + i];
            faces[kind][count[kind]++] = (SurfaceFace) { { p[0], p[1], p[3] } };
            faces[kind][count[kind]++] = (SurfaceFace) { { p[0], p[3], p[2] } };
        }
    }
    *out = (WorldBrief) { .settle = f->brief, .sea = sea, .face_limit = WORLD_FACES };
    out->terrain = water_terrain_create(faces[0], count[0], faces[1], count[1]);
    SettleColour *land = malloc((count[1] + 1) * sizeof(*land));
    for (size_t n = 0; land && n < count[1]; ++n)
        land[n] = grass;
    out->land = land;
    out->x0 = out->z0 = -around * g->cell;
    out->x1 = out->z1 = around * g->cell;
    free(faces[0]);
    free(faces[1]);
    free(dry);
    return out->terrain && out->land;
}

static inline void world_brief_free(WorldBrief *brief)
{
    water_terrain_destroy((WaterTerrain *)brief->terrain);
    free((void *)brief->land);
}

#endif
