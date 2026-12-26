#include "worldgen/water_mesh.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { BUCKET = 16, BUCKET_LIMIT = 1 << 24, POLYGON = 32 };

typedef struct {
    void *at;
    size_t count, capacity;
} List;

// A face as the mesh holds it. One without area keeps its vertices but is not drawn.
typedef struct {
    SurfacePoint p[3];
    bool solid;
} MeshFace;

typedef struct {
    double t;
    SurfacePoint p;
} Split;

typedef struct {
    size_t first, count;
} Range;

typedef struct {
    int x0, z0, x1, z1;
} Buckets;

struct WaterTerrain {
    SurfaceFace *water, *land;
    size_t water_count, land_count;
    int x0, z0, columns, rows;
    size_t *near_first; // Per bucket: the water faces whose bounds reach it.
    uint32_t *near;
    size_t *point_first; // Per bucket: the rounded vertices in it.
    List points;
    Range *sea; // Per water face: its pieces after the split.
    List faces;
};

// The water with some faces replaced by their pieces.
typedef struct {
    const WaterTerrain *terrain;
    const uint32_t *slot; // Per water face: 0, or 1 + its range of pieces. NULL for no cut.
    const Range *ranges;
    const SurfaceFace *pieces;
    List points, splits, ring; // Scratch.
} Sea;

static void *add(List *list, size_t size)
{
    if (list->count == list->capacity) {
        size_t capacity = list->capacity ? 2 * list->capacity : 64;
        void *at = realloc(list->at, capacity * size);
        if (!at)
            return NULL;
        list->at = at;
        list->capacity = capacity;
    }
    return (char *)list->at + size * list->count++;
}

static bool add_face(List *list, SurfaceFace face)
{
    SurfaceFace *slot = add(list, sizeof(face));
    if (slot)
        *slot = face;
    return slot;
}

static bool add_point(List *list, SurfacePoint point)
{
    SurfacePoint *slot = add(list, sizeof(point));
    if (slot)
        *slot = point;
    return slot;
}

static int bucket(double v) { return (int)floor(v / BUCKET); }

// The double nearest to V rounded to four decimals, ties to even, like Python's round(v, 4).
static double round4(double v)
{
    double low = floor(v * 1e4), over = fma(v, 1e4, -(low + 0.5));
    if (over > 0 || (over == 0 && fmod(low, 2) != 0))
        ++low;
    return copysign(low / 1e4, v);
}

// Compensated, like Python's sum().
static double mean(double a, double b, double c)
{
    double sum = 0.0 + a, lost = 0, next[] = { b, c };
    for (int i = 0; i < 2; ++i) {
        double x = next[i], t = sum + x;
        lost += fabs(sum) >= fabs(x) ? (sum - t) + x : (x - t) + sum;
        sum = t;
    }
    return (sum + lost) / 3;
}

static bool same(SurfacePoint a, SurfacePoint b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

static MeshFace mesh_face(SurfaceFace face)
{
    MeshFace out;
    for (int i = 0; i < 3; ++i)
        out.p[i]
            = (SurfacePoint) { round4(-face.p[i].x), round4(face.p[i].y), round4(face.p[i].z) };
    SurfacePoint a = out.p[0], b = out.p[1], c = out.p[2];
    double area = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
    bool flat = a.y == 0 && b.y == 0 && c.y == 0;
    out.solid = !same(a, b) && !same(b, c) && !same(a, c) && !(flat && fabs(area) < 1e-7);
    return out;
}

static Buckets reach(
    const WaterTerrain *t, double x0, double z0, double x1, double z1, double margin)
{
    Buckets b = { bucket(x0 - margin) - t->x0, bucket(z0 - margin) - t->z0,
        bucket(x1 + margin) - t->x0, bucket(z1 + margin) - t->z0 };
    b.x0 = b.x0 < 0 ? 0 : b.x0;
    b.z0 = b.z0 < 0 ? 0 : b.z0;
    b.x1 = b.x1 >= t->columns ? t->columns - 1 : b.x1;
    b.z1 = b.z1 >= t->rows ? t->rows - 1 : b.z1;
    return b;
}

static Buckets face_reach(const WaterTerrain *t, const SurfaceFace *f)
{
    const SurfacePoint *p = f->p;
    return reach(t, fmin(p[0].x, fmin(p[1].x, p[2].x)), fmin(p[0].z, fmin(p[1].z, p[2].z)),
        fmax(p[0].x, fmax(p[1].x, p[2].x)), fmax(p[0].z, fmax(p[1].z, p[2].z)), 0.001);
}

static size_t point_bucket(const WaterTerrain *t, SurfacePoint p)
{
    Buckets b = reach(t, p.x, p.z, p.x, p.z, 0);
    return (size_t)b.z0 * t->columns + b.x0;
}

static const SurfaceFace *pieces_of(const Sea *sea, uint32_t k, size_t *count)
{
    if (sea->slot && sea->slot[k]) {
        Range r = sea->ranges[sea->slot[k] - 1];
        *count = r.count;
        return sea->pieces + r.first;
    }
    *count = 1;
    return sea->terrain->water + k;
}

// Append the different rounded vertices of the sea in bucket B.
static bool collect(const Sea *sea, size_t b, List *out)
{
    const WaterTerrain *t = sea->terrain;
    size_t first = out->count;
    for (size_t n = t->near_first[b]; n < t->near_first[b + 1]; ++n) {
        size_t count;
        const SurfaceFace *faces = pieces_of(sea, t->near[n], &count);
        for (size_t f = 0; f < count; ++f) {
            for (int i = 0; i < 3; ++i) {
                SurfacePoint p = faces[f].p[i];
                if (point_bucket(t, p) != b)
                    continue;
                p = (SurfacePoint) { round4(p.x), 0, round4(p.z) };
                const SurfacePoint *known = out->at;
                size_t at = first;
                while (at < out->count && !same(known[at], p))
                    ++at;
                if (at == out->count && !add_point(out, p))
                    return false;
            }
        }
    }
    return true;
}

static bool bucket_points(Sea *sea, size_t b, const SurfacePoint **points, size_t *count)
{
    const WaterTerrain *t = sea->terrain;
    bool changed = false;
    if (sea->slot)
        for (size_t n = t->near_first[b]; n < t->near_first[b + 1] && !changed; ++n)
            changed = sea->slot[t->near[n]] != 0;
    if (!changed) {
        *points = (const SurfacePoint *)t->points.at + t->point_first[b];
        *count = t->point_first[b + 1] - t->point_first[b];
        return true;
    }
    sea->points.count = 0;
    if (!collect(sea, b, &sea->points))
        return false;
    *points = sea->points.at;
    *count = sea->points.count;
    return true;
}

static bool before(const Split *a, const Split *b)
{
    if (a->t != b->t)
        return a->t < b->t;
    return a->p.x != b->p.x ? a->p.x < b->p.x : a->p.z < b->p.z;
}

// Insert in order along the edge. Buckets can share a point that rounding moved between them.
static bool add_split(List *splits, Split split)
{
    if (!add(splits, sizeof(split)))
        return false;
    Split *at = splits->at;
    size_t i = splits->count - 1;
    while (i > 0 && before(&split, &at[i - 1])) {
        at[i] = at[i - 1];
        --i;
    }
    at[i] = split;
    if (i > 0 && !before(&at[i - 1], &split)) {
        memmove(at + i, at + i + 1, (splits->count - 1 - i) * sizeof(*at));
        --splits->count;
    }
    return true;
}

// Find the vertices of the sea that lie inside the edge A-B.
static bool split_edge(Sea *sea, SurfacePoint a, SurfacePoint b)
{
    double dx = b.x - a.x, dz = b.z - a.z, square = dx * dx + dz * dz;
    sea->splits.count = 0;
    if (square < 1e-8)
        return true;
    const WaterTerrain *t = sea->terrain;
    Buckets r = reach(t, fmin(a.x, b.x), fmin(a.z, b.z), fmax(a.x, b.x), fmax(a.z, b.z), 0.001);
    for (int j = r.z0; j <= r.z1; ++j) {
        for (int i = r.x0; i <= r.x1; ++i) {
            const SurfacePoint *points;
            size_t count;
            if (!bucket_points(sea, (size_t)j * t->columns + i, &points, &count))
                return false;
            for (size_t n = 0; n < count; ++n) {
                SurfacePoint p = points[n];
                double along = ((p.x - a.x) * dx + (p.z - a.z) * dz) / square;
                if (!(1e-5 < along && along < 1 - 1e-5))
                    continue;
                double away = fabs(dx * (p.z - a.z) - dz * (p.x - a.x)) / sqrt(square);
                if (away < 0.00015 && !add_split(&sea->splits, (Split) { along, p }))
                    return false;
            }
        }
    }
    return true;
}

// A face whose edges have splits becomes a fan around its centre.
static bool split_face(Sea *sea, SurfaceFace face, List *out)
{
    bool changed = false;
    sea->ring.count = 0;
    for (int i = 0; i < 3; ++i) {
        if (!add_point(&sea->ring, face.p[i]) || !split_edge(sea, face.p[i], face.p[(i + 1) % 3]))
            return false;
        const Split *splits = sea->splits.at;
        for (size_t n = 0; n < sea->splits.count; ++n)
            if (!add_point(&sea->ring, splits[n].p))
                return false;
        changed = changed || sea->splits.count;
    }
    const SurfacePoint *ring = sea->ring.at, *p = face.p;
    SurfacePoint centre = { mean(p[0].x, p[1].x, p[2].x), 0, mean(p[0].z, p[1].z, p[2].z) };
    for (size_t i = 0; i < (changed ? sea->ring.count : 1); ++i) {
        MeshFace *slot = add(out, sizeof(*slot));
        if (!slot)
            return false;
        *slot = mesh_face(changed
                ? (SurfaceFace) { { centre, ring[i], ring[(i + 1) % sea->ring.count] } }
                : face);
    }
    return true;
}

static void sea_free(Sea *sea)
{
    free(sea->points.at);
    free(sea->splits.at);
    free(sea->ring.at);
}

static bool place_buckets(WaterTerrain *t)
{
    double x0 = INFINITY, z0 = INFINITY, x1 = -INFINITY, z1 = -INFINITY;
    for (size_t k = 0; k < t->water_count; ++k) {
        for (int i = 0; i < 3; ++i) {
            SurfacePoint p = t->water[k].p[i];
            x0 = fmin(x0, p.x), z0 = fmin(z0, p.z);
            x1 = fmax(x1, p.x), z1 = fmax(z1, p.z);
        }
    }
    t->x0 = bucket(x0 - 0.001), t->z0 = bucket(z0 - 0.001);
    t->columns = bucket(x1 + 0.001) - t->x0 + 1;
    t->rows = bucket(z1 + 0.001) - t->z0 + 1;
    return (int64_t)t->columns * t->rows <= BUCKET_LIMIT;
}

static bool index_faces(WaterTerrain *t)
{
    size_t buckets = (size_t)t->columns * t->rows;
    t->near_first = calloc(buckets + 2, sizeof(*t->near_first));
    if (!t->near_first)
        return false;
    // Count two places ahead, so that filling leaves the starts in place.
    size_t *next = t->near_first + 1;
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t k = 0; k < t->water_count; ++k) {
            Buckets r = face_reach(t, &t->water[k]);
            for (int j = r.z0; j <= r.z1; ++j) {
                for (int i = r.x0; i <= r.x1; ++i) {
                    size_t b = (size_t)j * t->columns + i;
                    if (pass)
                        t->near[next[b]++] = (uint32_t)k;
                    else
                        ++next[b + 1];
                }
            }
        }
        if (!pass) {
            for (size_t b = 0; b < buckets; ++b)
                next[b + 1] += next[b];
            t->near = malloc((next[buckets] + 1) * sizeof(*t->near));
            if (!t->near)
                return false;
        }
    }
    return true;
}

static bool split_sea(WaterTerrain *t)
{
    size_t buckets = (size_t)t->columns * t->rows;
    Sea sea = { .terrain = t };
    t->point_first = calloc(buckets + 1, sizeof(*t->point_first));
    t->sea = calloc(t->water_count, sizeof(*t->sea));
    bool ok = t->point_first && t->sea;
    for (size_t b = 0; ok && b < buckets; ++b) {
        ok = collect(&sea, b, &t->points);
        t->point_first[b + 1] = t->points.count;
    }
    for (size_t k = 0; ok && k < t->water_count; ++k) {
        size_t first = t->faces.count;
        ok = split_face(&sea, t->water[k], &t->faces);
        t->sea[k] = (Range) { first, t->faces.count - first };
    }
    sea_free(&sea);
    return ok;
}

static bool sound(const SurfaceFace *faces, size_t count)
{
    for (size_t k = 0; k < count; ++k)
        for (int i = 0; i < 3; ++i)
            if (!(fabs(faces[k].p[i].x) <= 1e6 && fabs(faces[k].p[i].y) <= 1e6
                    && fabs(faces[k].p[i].z) <= 1e6))
                return false;
    return true;
}

static SurfaceFace *copy_faces(const SurfaceFace *faces, size_t count)
{
    SurfaceFace *copy = malloc((count + 1) * sizeof(*copy));
    if (copy && count)
        memcpy(copy, faces, count * sizeof(*copy));
    return copy;
}

WaterTerrain *water_terrain_create(
    const SurfaceFace *water, size_t water_count, const SurfaceFace *land, size_t land_count)
{
    if (!water_count || water_count > UINT32_MAX / 4 || land_count > UINT32_MAX / 4
        || !sound(water, water_count) || !sound(land, land_count))
        return NULL;
    WaterTerrain *t = calloc(1, sizeof(*t));
    if (!t)
        return NULL;
    t->water_count = water_count;
    t->land_count = land_count;
    t->water = copy_faces(water, water_count);
    t->land = copy_faces(land, land_count);
    if (!t->water || !t->land || !place_buckets(t) || !index_faces(t) || !split_sea(t)) {
        water_terrain_destroy(t);
        return NULL;
    }
    return t;
}

void water_terrain_destroy(WaterTerrain *t)
{
    if (!t)
        return;
    free(t->water);
    free(t->land);
    free(t->near_first);
    free(t->near);
    free(t->point_first);
    free(t->points.at);
    free(t->sea);
    free(t->faces.at);
    free(t);
}

typedef struct {
    uint32_t face, cutter;
} Hit;

typedef struct {
    uint32_t cutter;
    SurfaceFace face;
} Removed;

typedef struct {
    uint32_t *slot;
    uint8_t *again; // Water faces to split again.
    List hits, ranges, pieces, removed, scratch[2];
} Cut;

static int compare_hits(const void *a, const void *b)
{
    const Hit *p = a, *q = b;
    if (p->face != q->face)
        return p->face < q->face ? -1 : 1;
    return (p->cutter > q->cutter) - (p->cutter < q->cutter);
}

typedef struct {
    double x0, z0, x1, z1;
} Box;

static Box cutter_box(const WaterCutter *cutter)
{
    Box b = { INFINITY, INFINITY, -INFINITY, -INFINITY };
    for (int i = 0; i < 4; ++i) {
        AtlasPoint p = cutter->corner[i];
        b = (Box) { fmin(b.x0, p.x), fmin(b.z0, p.z), fmax(b.x1, p.x), fmax(b.z1, p.z) };
    }
    return b;
}

static bool apart(const Box *box, const SurfaceFace *f)
{
    const SurfacePoint *p = f->p;
    return fmax(p[0].x, fmax(p[1].x, p[2].x)) < box->x0
        || fmin(p[0].x, fmin(p[1].x, p[2].x)) > box->x1
        || fmax(p[0].z, fmax(p[1].z, p[2].z)) < box->z0
        || fmin(p[0].z, fmin(p[1].z, p[2].z)) > box->z1;
}

static double side(AtlasPoint a, AtlasPoint b, SurfacePoint p)
{
    return (b.x - a.x) * (p.z - a.z) - (b.z - a.z) * (p.x - a.x);
}

// Take one cutter out of FACE: the parts outside go to OUT, the rest to the removed water.
static bool subtract(
    const WaterCutter *cutter, uint32_t number, SurfaceFace face, Cut *cut, List *out)
{
    SurfacePoint polygon[POLYGON];
    int count = 3;
    memcpy(polygon, face.p, sizeof(face.p));
    for (int e = 0; e < 4 && count >= 3; ++e) {
        AtlasPoint a = cutter->corner[e], b = cutter->corner[(e + 1) % 4];
        SurfacePoint inside[2 * POLYGON], outside[2 * POLYGON];
        int in = 0, ex = 0;
        for (int i = 0; i < count; ++i) {
            SurfacePoint p = polygon[i], q = polygon[(i + 1) % count];
            double dp = side(a, b, p), dq = side(a, b, q);
            if (dp >= 0)
                inside[in++] = p;
            else
                outside[ex++] = p;
            if ((dp >= 0) != (dq >= 0)) {
                double t = dp / (dp - dq);
                SurfacePoint cross = { p.x + t * (q.x - p.x), 0, p.z + t * (q.z - p.z) };
                inside[in++] = outside[ex++] = cross;
            }
        }
        for (int i = 2; i < ex; ++i)
            if (!add_face(out, (SurfaceFace) { { outside[0], outside[i - 1], outside[i] } }))
                return false;
        if (in > POLYGON)
            return false;
        memcpy(polygon, inside, in * sizeof(*polygon));
        count = in;
    }
    for (int i = 2; i < count; ++i) {
        Removed *slot = add(&cut->removed, sizeof(*slot));
        if (!slot)
            return false;
        *slot = (Removed) { number, { { polygon[0], polygon[i - 1], polygon[i] } } };
    }
    return true;
}

static bool find_hits(const WaterTerrain *t, const WaterCutter *cutters, size_t count, Cut *cut)
{
    uint32_t *seen = calloc(t->water_count, sizeof(*seen));
    bool ok = seen;
    for (size_t n = 0; ok && n < count; ++n) {
        Box box = cutter_box(&cutters[n]);
        Buckets r = reach(t, box.x0, box.z0, box.x1, box.z1, 0);
        for (int i = r.x0; i <= r.x1; ++i) {
            for (int j = r.z0; j <= r.z1; ++j) {
                size_t b = (size_t)j * t->columns + i;
                for (size_t at = t->near_first[b]; ok && at < t->near_first[b + 1]; ++at) {
                    uint32_t k = t->near[at];
                    if (seen[k] == n + 1)
                        continue;
                    seen[k] = (uint32_t)(n + 1);
                    Hit *hit = add(&cut->hits, sizeof(*hit));
                    ok = hit;
                    if (hit)
                        *hit = (Hit) { k, (uint32_t)n };
                }
            }
        }
    }
    free(seen);
    if (ok && cut->hits.count)
        qsort(cut->hits.at, cut->hits.count, sizeof(Hit), compare_hits);
    return ok;
}

static void mark(const WaterTerrain *t, Cut *cut, const SurfaceFace *face)
{
    for (int i = 0; i < 3; ++i) {
        size_t b = point_bucket(t, face->p[i]);
        for (size_t n = t->near_first[b]; n < t->near_first[b + 1]; ++n)
            cut->again[t->near[n]] = 1;
    }
}

static bool cut_faces(const WaterTerrain *t, const WaterCutter *cutters, Cut *cut)
{
    const Hit *hits = cut->hits.at;
    for (size_t h = 0; h < cut->hits.count;) {
        uint32_t k = hits[h].face;
        List *pieces = &cut->scratch[0], *next = &cut->scratch[1];
        pieces->count = 0;
        if (!add_face(pieces, t->water[k]))
            return false;
        for (; h < cut->hits.count && hits[h].face == k; ++h) {
            const WaterCutter *cutter = &cutters[hits[h].cutter];
            Box box = cutter_box(cutter);
            next->count = 0;
            for (size_t i = 0; i < pieces->count; ++i) {
                SurfaceFace piece = ((SurfaceFace *)pieces->at)[i];
                if (apart(&box, &piece) ? !add_face(next, piece)
                                        : !subtract(cutter, hits[h].cutter, piece, cut, next))
                    return false;
            }
            List *swap = pieces;
            pieces = next;
            next = swap;
        }
        const SurfaceFace *made = pieces->at, *whole = &t->water[k];
        if (pieces->count == 1 && same(made->p[0], whole->p[0]) && same(made->p[1], whole->p[1])
            && same(made->p[2], whole->p[2]))
            continue;
        Range *range = add(&cut->ranges, sizeof(*range));
        if (!range)
            return false;
        *range = (Range) { cut->pieces.count, pieces->count };
        cut->slot[k] = (uint32_t)cut->ranges.count;
        cut->again[k] = 1;
        mark(t, cut, whole);
        for (size_t i = 0; i < pieces->count; ++i) {
            mark(t, cut, &made[i]);
            if (!add_face(&cut->pieces, made[i]))
                return false;
        }
    }
    return true;
}

typedef struct {
    WaterMesh *mesh;
    uint32_t *table; // 1 + vertex number, 0 when free.
    size_t mask;
} Indexer;

static uint64_t mix(uint64_t hash, double v)
{
    uint64_t bits;
    v += 0.0; // -0 equals 0.
    memcpy(&bits, &v, sizeof(bits));
    hash = (hash ^ bits) * UINT64_C(0x9E3779B97F4A7C15);
    return hash ^ hash >> 32;
}

static uint32_t vertex(Indexer *x, SurfacePoint p)
{
    size_t at = mix(mix(mix(0, p.x), p.y), p.z) & x->mask;
    for (; x->table[at]; at = (at + 1) & x->mask)
        if (same(x->mesh->vertices[x->table[at] - 1], p))
            return x->table[at] - 1;
    x->mesh->vertices[x->mesh->vertex_count++] = p;
    x->table[at] = (uint32_t)x->mesh->vertex_count;
    return x->table[at] - 1;
}

static bool index_face(Indexer *x, const MeshFace *face)
{
    uint32_t ids[3];
    for (int i = 0; i < 3; ++i)
        ids[i] = vertex(x, face->p[i]);
    if (face->solid)
        memcpy(x->mesh->faces[x->mesh->face_count++], ids, sizeof(ids));
    return face->solid;
}

static bool index_mesh(const WaterTerrain *t, const MeshFace *sea, size_t count, WaterMesh *mesh)
{
    size_t faces = count + t->land_count, size = 1024;
    while (size < 2 * faces)
        size *= 2;
    // Closed surfaces have fewer vertices than faces, but loose faces have up to three each.
    size *= 4;
    Indexer x = { mesh, calloc(size, sizeof(*x.table)), size - 1 };
    mesh->vertices = malloc((3 * faces + 1) * sizeof(*mesh->vertices));
    mesh->faces = malloc((faces + 1) * sizeof(*mesh->faces));
    mesh->land = malloc((t->land_count + 1) * sizeof(*mesh->land));
    bool ok = x.table && mesh->vertices && mesh->faces && mesh->land;
    for (size_t i = 0; ok && i < count; ++i)
        index_face(&x, &sea[i]);
    mesh->water_count = mesh->face_count;
    for (size_t i = 0; ok && i < t->land_count; ++i) {
        MeshFace face = mesh_face(t->land[i]);
        if (index_face(&x, &face))
            mesh->land[mesh->face_count - 1 - mesh->water_count] = (uint32_t)i;
    }
    free(x.table);
    return ok;
}

static bool order_removed(const Cut *cut, size_t cutters, WaterMesh *mesh)
{
    const Removed *removed = cut->removed.at;
    size_t *next = calloc(cutters + 1, sizeof(*next));
    mesh->removed = malloc((cut->removed.count + 1) * sizeof(*mesh->removed));
    bool ok = next && mesh->removed;
    if (ok) {
        for (size_t i = 0; i < cut->removed.count; ++i)
            ++next[removed[i].cutter + 1];
        for (size_t n = 0; n < cutters; ++n)
            next[n + 1] += next[n];
        for (size_t i = 0; i < cut->removed.count; ++i)
            mesh->removed[next[removed[i].cutter]++] = removed[i].face;
        mesh->removed_count = cut->removed.count;
    }
    free(next);
    return ok;
}

static bool split_again(const WaterTerrain *t, const Cut *cut, List *out)
{
    Sea sea
        = { .terrain = t, .slot = cut->slot, .ranges = cut->ranges.at, .pieces = cut->pieces.at };
    bool ok = true;
    for (uint32_t k = 0; ok && k < t->water_count; ++k) {
        if (cut->again[k]) {
            size_t count;
            const SurfaceFace *pieces = pieces_of(&sea, k, &count);
            for (size_t i = 0; ok && i < count; ++i)
                ok = split_face(&sea, pieces[i], out);
            continue;
        }
        const MeshFace *faces = (const MeshFace *)t->faces.at + t->sea[k].first;
        for (size_t i = 0; ok && i < t->sea[k].count; ++i) {
            MeshFace *slot = add(out, sizeof(*slot));
            ok = slot;
            if (slot)
                *slot = faces[i];
        }
    }
    sea_free(&sea);
    return ok;
}

bool water_mesh_cut(
    const WaterTerrain *t, const WaterCutter *cutters, size_t count, WaterMesh *mesh)
{
    memset(mesh, 0, sizeof(*mesh));
    for (size_t n = 0; n < count; ++n)
        for (int i = 0; i < 4; ++i)
            if (!(fabs(cutters[n].corner[i].x) <= 1e6 && fabs(cutters[n].corner[i].z) <= 1e6))
                return false;
    Cut cut = { .slot = calloc(t->water_count, sizeof(*cut.slot)),
        .again = calloc(t->water_count, sizeof(*cut.again)) };
    List sea = { 0 };
    bool ok = count < UINT32_MAX && cut.slot && cut.again && find_hits(t, cutters, count, &cut)
        && cut_faces(t, cutters, &cut) && split_again(t, &cut, &sea)
        && index_mesh(t, sea.at, sea.count, mesh) && order_removed(&cut, count, mesh);
    free(sea.at);
    free(cut.slot);
    free(cut.again);
    free(cut.hits.at);
    free(cut.ranges.at);
    free(cut.pieces.at);
    free(cut.removed.at);
    free(cut.scratch[0].at);
    free(cut.scratch[1].at);
    if (!ok)
        water_mesh_free(mesh);
    return ok;
}

void water_mesh_free(WaterMesh *mesh)
{
    free(mesh->vertices);
    free(mesh->faces);
    free(mesh->land);
    free(mesh->removed);
    memset(mesh, 0, sizeof(*mesh));
}
