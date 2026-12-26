#include "worldgen/site_ground.h"

#include "core/boat_route_math.h"

#include <math.h>
#include <stdlib.h>

enum { SHORE_LIMIT = 4096, COAST_REACH = 30 };

typedef struct {
    double x, z, c, s;
} Frame;

typedef struct {
    size_t at;
    double weight;
} Place;

static Frame make_frame(double x, double z, double angle)
{
    return (Frame) { x, z, boat_route_cos(angle), boat_route_sin(angle) };
}

static AtlasPoint place(const Frame *f, double x, double z)
{
    return (AtlasPoint) { f->x + f->c * x - f->s * z, f->z + f->s * x + f->c * z };
}

// The cell that holds V on a grid of SIDE samples, and how far V lies into or past it.
static Place locate(double v, int side)
{
    double cell = fmin(fmax(floor(v), 0), side - 2);
    return (Place) { (size_t)cell, v - cell };
}

static double blend(double a, double b, double c, double d, double u, double v)
{
    return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v;
}

double site_height(const SiteGround *g, double x, double z)
{
    Place u = locate(g->origin_i - x / g->cell, g->side);
    Place v = locate(g->origin_j - z / g->cell, g->side);
    const int32_t *h = g->height + v.at * g->side + u.at;
    return (blend(h[0], h[1], h[g->side], h[g->side + 1], u.weight, v.weight) - 0.5) / 1000;
}

double site_surface(const SiteGround *g, double x, double z)
{
    Place u = locate(g->origin_i - x / g->cell, g->side);
    Place v = locate(g->origin_j - z / g->cell, g->side);
    const double *h = g->ground + v.at * g->side + u.at;
    return blend(h[0], h[1], h[g->side], h[g->side + 1], u.weight, v.weight);
}

AtlasPoint site_uphill(const SiteGround *g, double x, double z, double reach, bool shaped)
{
    double (*height)(const SiteGround *, double, double) = shaped ? site_surface : site_height;
    double dx = height(g, x + reach, z) - height(g, x - reach, z);
    double dz = height(g, x, z + reach) - height(g, x, z - reach);
    double length = atlas_length(dx, dz);
    return length > 1e-6 ? (AtlasPoint) { dx / length, dz / length } : (AtlasPoint) { 1, 0 };
}

static double extent(SiteRect r, double x, double z)
{
    return fabs(r.c * x + r.s * z) * r.half_x + fabs(-r.s * x + r.c * z) * r.half_z;
}

bool site_rects_overlap(SiteRect a, SiteRect b, double margin)
{
    double dx = b.x - a.x, dz = b.z - a.z;
    double reach = a.half_x + a.half_z + b.half_x + b.half_z + margin;
    // An axis of A within 45 degrees of the line between the centres separates them.
    if (reach > 0 && dx * dx + dz * dz > 2.001 * reach * reach)
        return false;
    const AtlasPoint axes[] = { { a.c, a.s }, { -a.s, a.c }, { b.c, b.s }, { -b.s, b.c } };
    for (int i = 0; i < 4; ++i) {
        double x = axes[i].x, z = axes[i].z;
        double at_a = a.x * x + a.z * z, at_b = b.x * x + b.z * z;
        double half_a = extent(a, x, z), half_b = extent(b, x, z);
        if (at_a + half_a + margin <= at_b - half_b || at_b + half_b + margin <= at_a - half_a)
            return false;
    }
    return true;
}

bool site_rect_holds(SiteRect r, double x, double z, double pad)
{
    double u = r.c * (x - r.x) + r.s * (z - r.z), v = -r.s * (x - r.x) + r.c * (z - r.z);
    return fabs(u) <= r.half_x + pad && fabs(v) <= r.half_z + pad;
}

bool site_rects_hold(const SiteRect *rects, size_t count, double x, double z, double pad)
{
    for (size_t i = 0; i < count; ++i)
        if (site_rect_holds(rects[i], x, z, pad))
            return true;
    return false;
}

// The samples of a rectangle, first along its own z axis.
typedef struct {
    SiteRect rect;
    int columns, rows, i, j;
} Samples;

static Samples samples(SiteRect r, double step, double pad)
{
    r.half_x += pad;
    r.half_z += pad;
    return (Samples) { r, (int)fmax(1, ceil(2 * r.half_x / step)),
        (int)fmax(1, ceil(2 * r.half_z / step)), 0, 0 };
}

static bool next_sample(Samples *s, AtlasPoint *p)
{
    if (s->i > s->columns)
        return false;
    SiteRect r = s->rect;
    double u = -r.half_x + 2 * r.half_x * s->i / s->columns;
    double v = -r.half_z + 2 * r.half_z * s->j / s->rows;
    *p = (AtlasPoint) { r.x + r.c * u - r.s * v, r.z + r.s * u + r.c * v };
    if (++s->j > s->rows) {
        s->j = 0;
        ++s->i;
    }
    return true;
}

bool site_dry(const SiteGround *g, SiteRect rect, double floor, double step, double pad)
{
    AtlasPoint p;
    for (Samples s = samples(rect, step, pad); next_sample(&s, &p);)
        if (!(site_height(g, p.x, p.z) > floor))
            return false;
    return true;
}

bool site_wet(const SiteGround *g, SiteRect rect, double depth, double step, double pad)
{
    AtlasPoint p;
    for (Samples s = samples(rect, step, pad); next_sample(&s, &p);)
        if (!(site_height(g, p.x, p.z) <= -depth))
            return false;
    return true;
}

void site_relief(const SiteGround *g, SiteRect rect, double step, double *low, double *high)
{
    AtlasPoint p;
    *low = INFINITY;
    *high = -INFINITY;
    for (Samples s = samples(rect, step, 0); next_sample(&s, &p);) {
        double h = site_surface(g, p.x, p.z);
        *low = fmin(*low, h);
        *high = fmax(*high, h);
    }
}

bool site_free(const SiteObstacle *obstacles, size_t count, SiteRect rect, double margin, int owner)
{
    for (size_t i = 0; i < count; ++i) {
        const SiteObstacle *o = &obstacles[i];
        bool dock = o->kind == SITE_DOCK;
        if (dock && owner >= 0 && o->owner == owner)
            continue;
        if (site_rects_overlap(rect, o->rect, dock ? 0.05 : margin))
            return false;
    }
    return true;
}

// Whether the building's surroundings reach the bounds of A-B. This allows for the 90 cm pad.
static bool beside(const SiteObstacle *o, AtlasPoint a, AtlasPoint b)
{
    double r = o->rect.half_x + o->rect.half_z + 2;
    return o->kind == SITE_BUILDING && fmin(a.x, b.x) - r <= o->rect.x
        && o->rect.x <= fmax(a.x, b.x) + r && fmin(a.z, b.z) - r <= o->rect.z
        && o->rect.z <= fmax(a.z, b.z) + r;
}

bool site_path_clear(const SiteGround *g, const SiteObstacle *obstacles, size_t count, AtlasPoint a,
    AtlasPoint b, double width)
{
    double length = atlas_length(a.x - b.x, a.z - b.z);
    int n = (int)fmax(2, floor(length / 2.5));
    if (width > 0) {
        double angle = atan2(b.z - a.z, b.x - a.x);
        SiteRect strip = { (a.x + b.x) / 2, (a.z + b.z) / 2, length / 2, width / 2,
            boat_route_cos(angle), boat_route_sin(angle) };
        for (size_t i = 0; i < count; ++i)
            if (beside(&obstacles[i], a, b) && site_rects_overlap(strip, obstacles[i].rect, 0.25))
                return false;
    }
    for (int k = 0; k <= n; ++k) {
        double x = a.x + (b.x - a.x) * k / n, z = a.z + (b.z - a.z) * k / n;
        if (site_height(g, x, z) < 0.6)
            return false;
        if (width > 0 || k == 0 || k == n)
            continue;
        for (size_t i = 0; i < count; ++i)
            if (beside(&obstacles[i], a, b) && site_rect_holds(obstacles[i].rect, x, z, 0.9))
                return false;
    }
    return fabs(site_surface(g, b.x, b.z) - site_surface(g, a.x, a.z)) / fmax(length, 1) < 0.3;
}

struct SiteShore {
    int side;
    double x0, z0, step;
    double distance[];
};

// Spread distances along rows, columns and diagonals from the samples that are 0.
static void chamfer(double *d, int n, double step)
{
    double diagonal = step * 1.4142;
    for (int j = 0; j < n; ++j) {
        for (int i = 0; i < n; ++i) {
            double *v = &d[(size_t)j * n + i];
            if (i)
                *v = fmin(*v, v[-1] + step);
            if (j) {
                *v = fmin(*v, v[-n] + step);
                if (i)
                    *v = fmin(*v, v[-n - 1] + diagonal);
                if (i + 1 < n)
                    *v = fmin(*v, v[-n + 1] + diagonal);
            }
        }
    }
    for (int j = n - 1; j >= 0; --j) {
        for (int i = n - 1; i >= 0; --i) {
            double *v = &d[(size_t)j * n + i];
            if (i + 1 < n)
                *v = fmin(*v, v[1] + step);
            if (j + 1 < n) {
                *v = fmin(*v, v[n] + step);
                if (i + 1 < n)
                    *v = fmin(*v, v[n + 1] + diagonal);
                if (i)
                    *v = fmin(*v, v[n - 1] + diagonal);
            }
        }
    }
}

SiteShore *site_shore_create(const SiteGround *g, double x, double z, double radius, double step)
{
    if (!(step > 0 && radius >= step && 2 * radius / step < SHORE_LIMIT))
        return NULL;
    int n = (int)(2 * radius / step) + 1;
    size_t count = (size_t)n * n;
    SiteShore *shore = malloc(sizeof(*shore) + count * sizeof(*shore->distance));
    double *land = malloc(count * sizeof(*land));
    if (!shore || !land) {
        free(shore);
        free(land);
        return NULL;
    }
    shore->side = n;
    shore->x0 = x - radius;
    shore->z0 = z - radius;
    shore->step = step;
    double *sea = shore->distance;
    for (int j = 0; j < n; ++j) {
        for (int i = 0; i < n; ++i) {
            size_t k = (size_t)j * n + i;
            bool wet = site_height(g, shore->x0 + i * step, shore->z0 + j * step) <= 0;
            land[k] = wet ? 0 : 1e9;
            sea[k] = wet ? 1e9 : 0;
        }
    }
    chamfer(land, n, step);
    chamfer(sea, n, step);
    // The coast lies half a step from the samples beside it.
    for (size_t k = 0; k < count; ++k)
        sea[k] = land[k] > 0 ? land[k] - step / 2 : -(sea[k] - step / 2);
    free(land);
    return shore;
}

void site_shore_destroy(SiteShore *shore) { free(shore); }

bool site_shore_covers(const SiteShore *s, double x, double z)
{
    double size = (s->side - 1) * s->step;
    return s->x0 <= x && x <= s->x0 + size && s->z0 <= z && z <= s->z0 + size;
}

double site_shore_at(const SiteShore *s, double x, double z)
{
    Place u = locate((x - s->x0) / s->step, s->side), v = locate((z - s->z0) / s->step, s->side);
    const double *d = s->distance + v.at * s->side + u.at;
    return blend(d[0], d[1], d[s->side], d[s->side + 1], fmin(fmax(u.weight, 0), 1),
        fmin(fmax(v.weight, 0), 1));
}

double site_shore_least(const SiteShore *shore, SiteRect rect, double step, double pad)
{
    double least = INFINITY;
    AtlasPoint p;
    for (Samples s = samples(rect, step, pad); next_sample(&s, &p);)
        least = fmin(least, site_shore_at(shore, p.x, p.z));
    return least;
}

// A compensated sum, like Python's sum().
typedef struct {
    double sum, lost;
} Sum;

static void add(Sum *s, double v)
{
    double t = s->sum + v;
    s->lost += fabs(s->sum) >= fabs(v) ? (s->sum - t) + v : (v - t) + s->sum;
    s->sum = t;
}

static double total(Sum s) { return s.sum + s.lost; }

// Local x where the line at Z first comes ashore, or NaN.
static double coast_x(const SiteGround *g, const Frame *f, double z)
{
    AtlasPoint p = place(f, -COAST_REACH, z);
    if (site_height(g, p.x, p.z) > 0)
        return NAN;
    for (int k = 1 - COAST_REACH; k <= COAST_REACH; ++k) {
        p = place(f, k, z);
        if (site_height(g, p.x, p.z) > 0)
            return k - 0.5;
    }
    return NAN;
}

typedef struct {
    double z[SITE_FRONT_SAMPLES], x[SITE_FRONT_SAMPLES];
    int count, found;
    double low, high;
} Coast;

static void trace(const SiteGround *g, const Frame *f, Coast *c)
{
    c->found = 0;
    c->low = INFINITY;
    c->high = -INFINITY;
    for (int i = 0; i < c->count; ++i) {
        c->x[i] = coast_x(g, f, c->z[i]);
        if (!isnan(c->x[i])) {
            ++c->found;
            c->low = fmin(c->low, c->x[i]);
            c->high = fmax(c->high, c->x[i]);
        }
    }
}

// The slope of the least-squares line through the coast.
static double slope(const Coast *c)
{
    Sum z = { 0 }, x = { 0 }, square = { 0 }, product = { 0 };
    for (int i = 0; i < c->count; ++i) {
        if (!isnan(c->x[i])) {
            add(&z, c->z[i]);
            add(&x, c->x[i]);
        }
    }
    double mz = total(z) / c->found, mx = total(x) / c->found;
    for (int i = 0; i < c->count; ++i) {
        if (!isnan(c->x[i])) {
            add(&square, (c->z[i] - mz) * (c->z[i] - mz));
            add(&product, (c->z[i] - mz) * (c->x[i] - mx));
        }
    }
    return total(square) ? total(product) / total(square) : 0;
}

size_t site_front_samples(const SiteFrontQuery *q)
{
    if (!(q->step > 0 && q->length >= q->step && q->length / q->step < SITE_FRONT_SAMPLES))
        return 0;
    return (size_t)(q->length / q->step) + 1;
}

size_t site_front_limit(const SiteFrontQuery *q)
{
    if (!(q->radius >= 0 && q->radius < SHORE_LIMIT) || !site_front_samples(q))
        return 0;
    size_t side = 2 * (size_t)(q->radius / SITE_FRONT_STEP) + 1;
    return side * side;
}

static int compare_fronts(const void *a, const void *b)
{
    const SiteFront *p = a, *q = b;
    if (p->score != q->score)
        return p->score < q->score ? -1 : 1;
    return (p->order > q->order) - (p->order < q->order);
}

static bool try_front(
    const SiteGround *g, const SiteFrontQuery *q, double x, double z, SiteFront *front)
{
    AtlasPoint up = site_uphill(g, x, z, 10, false);
    if (q->facing && (q->toward.x - x) * up.x + (q->toward.z - z) * up.z <= 0)
        return false;
    double angle = atan2(up.z, up.x);
    Frame frame = make_frame(x, z, angle);
    Coast coast = { .count = (int)site_front_samples(q) };
    for (int k = 0; k < coast.count; ++k)
        coast.z[k] = -q->length / 2 + k * q->step;
    trace(g, &frame, &coast);
    bool straight = coast.found == coast.count && coast.high - coast.low <= q->spread;
    if (!straight && q->fit && coast.found >= 3) {
        angle -= atan(slope(&coast));
        frame = make_frame(x, z, angle);
        trace(g, &frame, &coast);
        straight = coast.found == coast.count && coast.high - coast.low <= q->spread;
    }
    if (!straight)
        return false;
    *front = (SiteFront) { .score
        = atlas_length(x - q->anchor.x, z - q->anchor.z) / 100 + 0.2 * (coast.high - coast.low),
        .x = x,
        .z = z,
        .angle = angle,
        .middle = (coast.high + coast.low) / 2 };
    for (int k = 0; k < coast.count; ++k)
        front->coast[k] = coast.x[k];
    return true;
}

size_t site_fronts(
    const SiteGround *g, const SiteShore *shore, const SiteFrontQuery *q, SiteFront *fronts)
{
    if (!site_front_limit(q))
        return 0;
    int r = (int)(q->radius / SITE_FRONT_STEP);
    size_t count = 0;
    for (int i = -r; i <= r; ++i) {
        for (int j = -r; j <= r; ++j) {
            double x = q->anchor.x + i * SITE_FRONT_STEP, z = q->anchor.z + j * SITE_FRONT_STEP;
            if (!site_shore_covers(shore, x, z) || fabs(site_shore_at(shore, x, z)) > 3
                || site_rects_hold(q->reserved, q->reserved_count, x, z, 6)
                || !try_front(g, q, x, z, &fronts[count]))
                continue;
            fronts[count].order = (uint32_t)count;
            ++count;
        }
    }
    if (count)
        qsort(fronts, count, sizeof(*fronts), compare_fronts);
    return count;
}
