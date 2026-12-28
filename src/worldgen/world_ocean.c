#include "worldgen/world_ocean.h"

#include "worldgen/mesh_face.h"
#include "worldgen/water_check.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    STEP = 32,
    TAPER = 12, // Rings with land. The rest is bare sea.
    RINGS = TAPER + 10,
    SIDES = 4
};

// A side of a square ring: its first corner and the way along it. The four go around the map with
// the sea on their right.
typedef struct {
    double x, z;
    int dx, dz;
} Side;

typedef struct {
    double along;
    uint32_t vertex;
} Seam;

typedef struct {
    TerrainMesh *mesh;
    const WorldStyle *style;
    Triangle3D *wet, *dry;
    size_t wet_count, dry_count;
    uint32_t *inner[SIDES], *outer; // Vertices along the ring before and this one.
    size_t inner_count[SIDES];
} Ocean;

static Side side_of(const TerrainMesh *m, double width, int side, double out)
{
    const double x0 = m->x0 - out, z0 = m->z0 - out;
    const double x1 = m->x0 + width + out, z1 = m->z0 + width + out;
    const Side sides[SIDES]
        = { { x0, z0, 1, 0 }, { x1, z0, 0, 1 }, { x1, z1, -1, 0 }, { x0, z1, 0, -1 } };
    return sides[side];
}

static int by_place(const void *a, const void *b)
{
    const Seam *p = a, *q = b;
    if (p->along != q->along)
        return p->along < q->along ? -1 : 1;
    return p->vertex < q->vertex ? -1 : p->vertex > q->vertex;
}

// The vertices on one edge of the map, in order. Mesh X is reflected.
static bool find_seam(Ocean *o, double width, int side)
{
    const TerrainMesh *m = o->mesh;
    const Side s = side_of(m, width, side, 0);
    size_t count = 0;
    for (size_t n = 0; n < m->vertex_count; ++n)
        count += (-(double)m->vertices[n].x - s.x) * s.dz == (m->vertices[n].z - s.z) * s.dx;
    Seam *seam = malloc((count + 1) * sizeof(*seam));
    if (!seam)
        return false;
    count = 0;
    for (size_t n = 0; n < m->vertex_count; ++n) {
        double x = -(double)m->vertices[n].x - s.x, z = m->vertices[n].z - s.z;
        if (x * s.dz == z * s.dx)
            seam[count++] = (Seam) { x * s.dx + z * s.dz, (uint32_t)n };
    }
    qsort(seam, count, sizeof(*seam), by_place);
    for (size_t n = 0; n < count; ++n)
        o->inner[side][n] = seam[n].vertex;
    o->inner_count[side] = count;
    free(seam);
    return true;
}

static BoatColor land_colour(const WorldStyle *style, double height)
{
    int n = 0;
    while (n < style->palette_count - 1 && height >= style->palette[n].below)
        ++n;
    const uint8_t *rgb = style->palette[n].rgb;
    return (BoatColor) { rgb[0], rgb[1], rgb[2], 255 };
}

static void add_face(Ocean *o, uint32_t a, uint32_t b, uint32_t c)
{
    const BoatVec3 *v = o->mesh->vertices;
    double height = ((double)v[a].y + v[b].y + v[c].y) / 3;
    Triangle3D *face = height > 0 ? &o->dry[o->dry_count++] : &o->wet[o->wet_count++];
    *face = (Triangle3D) { { a, b, c },
        height > 0 ? land_colour(o->style, height) : o->mesh->triangles[0].color };
}

// Join one side of a ring to the ring inside it, whose steps are irregular along the map's edge.
static void stitch(Ocean *o, Side s, int side, size_t count)
{
    const BoatVec3 *v = o->mesh->vertices;
    const uint32_t *inner = o->inner[side], *outer = o->outer;
    const size_t inner_count = o->inner_count[side];
    for (size_t i = 0, j = 0; i + 1 < inner_count || j < count;) {
        bool inward = j == count;
        if (!inward && i + 1 < inner_count) {
            BoatVec3 p = v[inner[i + 1]], q = v[outer[j + 1]];
            inward = -(double)p.x * s.dx + p.z * s.dz < -(double)q.x * s.dx + q.z * s.dz;
        }
        if (inward) {
            add_face(o, inner[i], outer[j], inner[i + 1]);
            ++i;
        } else {
            add_face(o, inner[i], outer[j], outer[j + 1]);
            ++j;
        }
    }
}

// The atlas goes on beyond the map. Its coast sinks along with its hills, so that islands end at
// different distances.
static double land_height(const SiteGround *ground, double x, double z, int ring)
{
    double t = (double)ring / TAPER;
    if (ring >= TAPER || !(site_height(ground, x, z) > 45 * t * t))
        return 0;
    return mesh_round(fmax(0.5, site_surface(ground, x, z) * (1 - t * t)));
}

static void add_rings(
    Ocean *o, const SiteGround *ground, double width, uint16_t *samples, int columns)
{
    TerrainMesh *m = o->mesh;
    for (int ring = 1; ring <= RINGS; ++ring) {
        const double out = ring * STEP;
        const size_t count = (size_t)(width + 2 * out) / STEP, first = m->vertex_count;
        for (int side = 0; side < SIDES; ++side) {
            const Side s = side_of(m, width, side, out);
            for (size_t n = 0; n < count; ++n) {
                double x = s.x + (double)n * STEP * s.dx, z = s.z + (double)n * STEP * s.dz;
                double y = land_height(ground, x, z, ring);
                m->vertices[m->vertex_count++] = (BoatVec3) { (float)(0 - x), (float)y, (float)z };
                int i = (int)((x - m->x0) / STEP + RINGS), j = (int)((z - m->z0) / STEP + RINGS);
                samples[j * columns + i] = (uint16_t)rint(100 * y);
            }
        }
        for (int side = 0; side < SIDES; ++side) {
            for (size_t n = 0; n <= count; ++n)
                o->outer[n] = (uint32_t)(first + ((size_t)side * count + n) % (SIDES * count));
            stitch(o, side_of(m, width, side, out), side, count);
            memcpy(o->inner[side], o->outer, (count + 1) * sizeof(*o->outer));
            o->inner_count[side] = count + 1;
        }
    }
}

// New arrays: old water, new water, old land, new land, and what stands on it.
static bool splice(Ocean *o)
{
    TerrainMesh *m = o->mesh;
    const size_t water = m->water_count, bridge = m->bridge_first;
    Triangle3D *all = malloc((m->triangle_count + o->wet_count + o->dry_count) * sizeof(*all));
    if (!all)
        return false;
    Triangle3D *to = all;
    const struct {
        const Triangle3D *from;
        size_t count;
    } parts[] = { { m->triangles, water }, { o->wet, o->wet_count },
        { m->triangles + water, bridge - water }, { o->dry, o->dry_count },
        { m->triangles + bridge, m->triangle_count - bridge } };
    for (size_t n = 0; n < sizeof(parts) / sizeof(parts[0]); ++n) {
        if (parts[n].count)
            memcpy(to, parts[n].from, parts[n].count * sizeof(*to));
        to += parts[n].count;
    }
    free(m->triangles);
    m->triangles = all;
    m->triangle_count = (size_t)(to - all);
    m->water_count = water + o->wet_count;
    m->bridge_first = bridge + o->wet_count + o->dry_count;
    return true;
}

static OceanStatus check(const TerrainMesh *m, size_t spawn_face)
{
    SurfacePoint *points = malloc(m->vertex_count * sizeof(*points));
    uint32_t (*faces)[3] = malloc(m->water_count * sizeof(*faces));
    OceanStatus status = OCEAN_NO_MEMORY;
    if (points && faces) {
        for (size_t n = 0; n < m->vertex_count; ++n)
            points[n] = (SurfacePoint) { m->vertices[n].x, m->vertices[n].y, m->vertices[n].z };
        for (size_t n = 0; n < m->water_count; ++n)
            memcpy(faces[n], m->triangles[n].vertices, sizeof(faces[n]));
        WaterCheck water;
        if (water_check(
                points, m->vertex_count, (const uint32_t (*)[3])faces, m->water_count, &water))
            status = OCEAN_UNSOUND;
        else
            status = water.body[spawn_face] == water.body[m->water_count - 1] ? OCEAN_DONE
                                                                              : OCEAN_CUT_OFF;
        water_check_free(&water);
    }
    free(points);
    free(faces);
    return status;
}

static bool extend(Ocean *o, const SiteGround *ground)
{
    TerrainMesh *m = o->mesh;
    const double width = (m->columns - 1) * STEP;
    const size_t longest = (size_t)width / STEP + 2 * RINGS + 1;
    const size_t added = SIDES * RINGS * longest;
    const size_t faces = m->vertex_count + 2 * added; // Enough for any seam.
    BoatVec3 *vertices = realloc(m->vertices, (m->vertex_count + added) * sizeof(*vertices));
    if (vertices)
        m->vertices = vertices;
    const int columns = m->columns + 2 * RINGS;
    uint16_t *samples = calloc((size_t)columns * (size_t)columns, sizeof(*samples));
    o->wet = malloc(faces * sizeof(*o->wet));
    o->dry = malloc(faces * sizeof(*o->dry));
    o->outer = malloc(longest * sizeof(*o->outer));
    bool ok = vertices && samples && o->wet && o->dry && o->outer;
    for (int side = 0; side < SIDES; ++side) {
        o->inner[side] = malloc((m->vertex_count + longest) * sizeof(*o->inner[side]));
        ok = ok && o->inner[side] && find_seam(o, width, side);
    }
    if (ok) {
        for (int j = 0; j < m->rows; ++j)
            memcpy(&samples[(j + RINGS) * columns + RINGS], &m->ground[j * m->columns],
                (size_t)m->columns * sizeof(*samples));
        add_rings(o, ground, width, samples, columns);
        ok = splice(o);
    }
    if (!ok) {
        free(samples);
        return false;
    }
    free(m->ground);
    m->ground = samples;
    m->columns = m->rows = columns;
    m->x0 -= RINGS * STEP;
    m->z0 -= RINGS * STEP;
    for (size_t n = 0; n < m->vertex_count; ++n)
        m->vertices[n].y = (float)mesh_round(m->vertices[n].y);
    return true;
}

OceanStatus world_ocean(
    TerrainMesh *mesh, const SiteGround *ground, const WorldStyle *style, size_t spawn_face)
{
    Ocean o = { .mesh = mesh, .style = style };
    bool ok = extend(&o, ground);
    free(o.wet);
    free(o.dry);
    free(o.outer);
    for (int side = 0; side < SIDES; ++side)
        free(o.inner[side]);
    return ok ? check(mesh, spawn_face) : OCEAN_NO_MEMORY;
}
