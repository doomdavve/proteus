#include "core/boat_route_harbour.h"

#include "core/boat_route_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SHORE_ROOM 0.15 // Metres from the outline of a hull to the shore.
#define HULL_ROOM 0.1 // And between two hulls.
#define OUTLINE 1.5 // At most this far between the tested points of a hull.
#define NEAR 45.0
#define LONGEST 40.0
#define SAMPLE 2.0
#define LEAD 8.0 // Straight metres between a berth and its arc, and between the arc and the route.

typedef struct {
    double x, z, half_length, half_beam, c, s;
} Rect;

typedef struct {
    int id;
    Rect rect;
} Moored;

struct BoatRouteHarbour {
    BoatRouteChart *chart;
    Moored *moored; // In the order of mooring.
    size_t count, capacity;
};

BoatRouteHarbour *boat_route_harbour_create(BoatRouteChart *chart)
{
    BoatRouteHarbour *h = chart ? calloc(1, sizeof(*h)) : NULL;
    if (h)
        h->chart = chart;
    return h;
}

void boat_route_harbour_destroy(BoatRouteHarbour *h)
{
    if (!h)
        return;
    free(h->moored);
    free(h);
}

static bool valid(const BoatRouteStand *stand, BoatRouteHull hull)
{
    return isfinite(stand->at.x) && isfinite(stand->at.z) && isfinite(stand->heading)
        && hull.length > 0 && hull.length <= LONGEST && hull.beam > 0 && hull.beam <= LONGEST;
}

static Rect outline(const BoatRouteStand *stand, BoatRouteHull hull)
{
    double angle = atan2(-boat_route_cos(stand->heading), boat_route_sin(stand->heading));
    return (Rect) { stand->at.x, stand->at.z, hull.length / 2, hull.beam / 2, boat_route_cos(angle),
        boat_route_sin(angle) };
}

bool boat_route_harbour_moor(
    BoatRouteHarbour *h, int id, const BoatRouteStand *stand, BoatRouteHull hull)
{
    if (!h || !stand || id < 0 || !valid(stand, hull))
        return false;
    size_t n = 0;
    while (n < h->count && h->moored[n].id != id)
        ++n;
    if (n == h->capacity) {
        size_t capacity = n ? 2 * n : 32;
        Moored *more = realloc(h->moored, capacity * sizeof(*more));
        if (!more)
            return false;
        h->moored = more;
        h->capacity = capacity;
    }
    h->moored[n] = (Moored) { id, outline(stand, hull) };
    h->count += n == h->count;
    return true;
}

void boat_route_harbour_leave(BoatRouteHarbour *h, int id)
{
    for (size_t n = 0; n < h->count; ++n)
        if (h->moored[n].id == id) {
            --h->count;
            memmove(&h->moored[n], &h->moored[n + 1], (h->count - n) * sizeof(*h->moored));
            return;
        }
}

// Separating axis test of two rectangles with MARGIN between them.
static bool overlap(const Rect *a, const Rect *b, double margin)
{
    double dx = b->x - a->x, dz = b->z - a->z;
    double reach = a->half_length + a->half_beam + b->half_length + b->half_beam + margin;
    if (dx * dx + dz * dz > 2.001 * reach * reach)
        return false;
    const double axes[4][2] = { { a->c, a->s }, { -a->s, a->c }, { b->c, b->s }, { -b->s, b->c } };
    for (int k = 0; k < 4; ++k) {
        double low[2], high[2];
        for (int i = 0; i < 2; ++i) {
            const Rect *r = i ? b : a;
            double x = axes[k][0], z = axes[k][1], middle = r->x * x + r->z * z;
            double extent = fabs(r->c * x + r->s * z) * r->half_length
                + fabs(-r->s * x + r->c * z) * r->half_beam;
            low[i] = middle - extent;
            high[i] = middle + extent;
        }
        if (high[0] + margin <= low[1] || high[1] + margin <= low[0])
            return false;
    }
    return true;
}

static bool on_water(BoatRouteChart *chart, const Rect *r)
{
    int along = (int)fmax(1, ceil(2 * r->half_length / OUTLINE));
    int across = (int)fmax(1, ceil(2 * r->half_beam / OUTLINE));
    for (int i = 0; i <= along; ++i)
        for (int j = 0; j <= across; ++j) {
            double u = -r->half_length + 2 * r->half_length * i / along;
            double v = -r->half_beam + 2 * r->half_beam * j / across;
            double x = r->x + r->c * u - r->s * v, z = r->z + r->s * u + r->c * v;
            // To the nearest decimetre, so that a small rounding difference changes no answer.
            if (!boat_route_chart_afloat(chart, rint(x * 10) / 10, rint(z * 10) / 10, SHORE_ROOM))
                return false;
        }
    return true;
}

int boat_route_harbour_blocker(
    BoatRouteHarbour *h, const BoatRouteStand *stand, BoatRouteHull hull, BoatRouteIgnore ignore)
{
    if (!valid(stand, hull))
        return BOAT_ROUTE_HARBOUR_SHORE;
    Rect rect = outline(stand, hull);
    double reach = sqrt(hull.length * hull.length + hull.beam * hull.beam) / 2 + 1;
    // The chart answers from below, so enough room in it proves the whole hull clear.
    if (boat_route_chart_clear(h->chart, stand->at.x, stand->at.z) < reach + 5
        && !on_water(h->chart, &rect))
        return BOAT_ROUTE_HARBOUR_SHORE;
    for (size_t n = 0; n < h->count; ++n) {
        const Moored *m = &h->moored[n];
        if (fabs(m->rect.x - rect.x) > NEAR || fabs(m->rect.z - rect.z) > NEAR)
            continue;
        size_t k = 0;
        while (k < ignore.count && ignore.ids[k] != m->id)
            ++k;
        if (k == ignore.count && overlap(&rect, &m->rect, HULL_ROOM))
            return m->id;
    }
    return BOAT_ROUTE_HARBOUR_CLEAR;
}

int boat_route_harbour_sweep(BoatRouteHarbour *h, const BoatRoundPiece *pieces, size_t count,
    BoatRouteHull hull, BoatRouteIgnore ignore, BoatRouteStand *where)
{
    for (size_t p = 0; p < count; ++p) {
        double samples = boat_round_piece_length(&pieces[p]) / SAMPLE;
        int n = samples >= 1 && samples < 1e6 ? (int)samples : 1;
        for (int i = 0; i <= n; ++i) {
            double u = (double)i / n;
            BoatRouteStand stand
                = { boat_round_piece_at(&pieces[p], u), boat_round_piece_heading(&pieces[p], u) };
            int blocker = samples < 1e6 ? boat_route_harbour_blocker(h, &stand, hull, ignore)
                                        : BOAT_ROUTE_HARBOUR_SHORE;
            if (blocker != BOAT_ROUTE_HARBOUR_CLEAR) {
                if (where)
                    *where = stand;
                return blocker;
            }
        }
    }
    return BOAT_ROUTE_HARBOUR_CLEAR;
}

// METRES ahead of AT.
static BoatRoutePoint ahead(BoatRoutePoint at, double heading, double metres)
{
    return (BoatRoutePoint) { at.x + metres * boat_route_sin(heading),
        at.z - metres * boat_route_cos(heading) };
}

bool boat_route_harbour_dockings(BoatRouteHarbour *harbour, const BoatRouteStand *stand,
    BoatRouteHull hull, BoatRouteIgnore ignore, BoatRouteDocking *leave, size_t *leave_count,
    BoatRouteDocking *enter, size_t *enter_count)
{
    static const double runs[] = { 28, 20 }, radii[] = { 24, 18, 30, 12 };
    static const double degrees[] = { 28, 36, 22, 45, 60, 80, 100, 120, 140 };
    *leave_count = *enter_count = 0;
    if (!valid(stand, hull))
        return false;
#define CLEAR(route)                                                                               \
    (boat_route_harbour_sweep(                                                                     \
         harbour, route, sizeof(route) / sizeof(*(route)), hull, ignore, NULL)                     \
        == BOAT_ROUTE_HARBOUR_CLEAR)
    BoatRoutePoint at = stand->at;
    double h = stand->heading;
    for (size_t i = 0; i < sizeof(runs) / sizeof(*runs); ++i) {
        const BoatRoundPiece out[] = { boat_round_line(at, ahead(at, h, runs[i])) };
        if (CLEAR(out))
            leave[(*leave_count)++] = (BoatRouteDocking) { { out[0] }, 1 };
    }
    for (int side = 1; side >= -1; side -= 2) {
        // Nothing to look for where a pier lies alongside.
        double x = at.x + side * 8 * boat_route_cos(h), z = at.z + side * 8 * boat_route_sin(h);
        if (!boat_route_chart_afloat(harbour->chart, x, z, 0))
            continue;
        for (size_t r = 0; r < sizeof(radii) / sizeof(*radii); ++r)
            for (size_t d = 0; d < sizeof(degrees) / sizeof(*degrees); ++d) {
                double turn = side * (degrees[d] * (3.14159265358979323846 / 180));
                BoatRoundPiece out[3], in[3];
                out[0] = boat_round_line(at, ahead(at, h, LEAD));
                out[1] = boat_round_arc_from(out[0].end, h, radii[r], turn);
                out[2] = boat_round_line(out[1].end, ahead(out[1].end, out[1].end_heading, LEAD));
                if (CLEAR(out))
                    leave[(*leave_count)++] = (BoatRouteDocking) { { out[0], out[1] }, 2 };
                BoatRoutePoint tail = ahead(at, h, -LEAD);
                in[1] = boat_round_arc_to(tail, h, radii[r], turn);
                in[0]
                    = boat_round_line(ahead(in[1].start, in[1].start_heading, -LEAD), in[1].start);
                in[2] = boat_round_line(tail, at);
                if (CLEAR(in))
                    enter[(*enter_count)++] = (BoatRouteDocking) { { in[1], in[2] }, 2 };
            }
    }
#undef CLEAR
    return *leave_count && *enter_count;
}
