#include "core/boat_route_round.h"

#include "core/boat_clock.h"

#include <math.h>

#define STRAIGHT 1e-4 // Radians; a smaller turn needs no arc.
#define SHORTEST 1e-6 // Metres; a shorter line is left out.
#define END_SHARE 0.98 // An arc leaves a little of the first and the last segment.

// Compilers join sin(a) and cos(a) into one call that may round the last bit differently, depending
// on the optimization. Calls through these stay apart, so every build gives the same routes (and
// those of the Python reference in test_archipelago_exact.py).
static double (*const volatile sine)(double) = sin;
static double (*const volatile cosine)(double) = cos;

static double distance(BoatRoutePoint a, BoatRoutePoint b)
{
    double dx = b.x - a.x, dz = b.z - a.z;
    return sqrt(dx * dx + dz * dz); // Exact by IEEE 754, unlike hypot.
}

static double heading(BoatRoutePoint a, BoatRoutePoint b) { return atan2(b.x - a.x, -(b.z - a.z)); }

static double wrap(double angle) { return atan2(sine(angle), cosine(angle)); }

// The arc from START, heading H, that turns by TURN (positive to the right).
static BoatRoundPiece arc(BoatRoutePoint start, double h, double radius, double turn)
{
    double side = turn > 0 ? 1 : -1;
    double angle = atan2(-side * sine(h), -side * cosine(h));
    BoatRoutePoint centre = { start.x - radius * cosine(angle), start.z - radius * sine(angle) };
    double last = angle + turn;
    return (BoatRoundPiece) { .kind = BOAT_ROUTE_PATH_ARC,
        .start = start,
        .end = { centre.x + radius * cosine(last), centre.z + radius * sine(last) },
        .start_heading = h,
        .end_heading = wrap(h + turn),
        .centre = centre,
        .radius = radius,
        .start_angle = angle,
        .sweep = turn };
}

typedef struct {
    BoatRoundPiece *pieces;
    size_t capacity, count;
    BoatRoutePoint at; // The end of the last piece.
} Output;

static void add(Output *out, BoatRoundPiece piece)
{
    if (out->count < out->capacity)
        out->pieces[out->count] = piece;
    ++out->count;
    out->at = piece.end;
}

static void add_line(Output *out, BoatRoutePoint end)
{
    if (distance(out->at, end) > SHORTEST) {
        double h = heading(out->at, end);
        add(out,
            (BoatRoundPiece) { .kind = BOAT_ROUTE_PATH_LINE,
                .start = out->at,
                .end = end,
                .start_heading = h,
                .end_heading = h });
    }
}

BoatRouteRoundResult boat_route_round(const BoatRoutePoint *points, size_t point_count,
    const double *radii, size_t radius_count, BoatRoundPiece *pieces, size_t capacity,
    size_t *count, BoatRoundCorner *corner)
{
    if (!count)
        return BOAT_ROUTE_ROUND_INVALID;
    *count = 0;
    if (!points || point_count < 2 || (radius_count && !radii) || (capacity && !pieces))
        return BOAT_ROUTE_ROUND_INVALID;
    for (size_t i = 0; i < point_count; ++i)
        if (!isfinite(points[i].x) || !isfinite(points[i].z))
            return BOAT_ROUTE_ROUND_INVALID;
    for (size_t i = 0; i < radius_count; ++i)
        if (!isfinite(radii[i]) || radii[i] <= 0)
            return BOAT_ROUTE_ROUND_INVALID;

    Output out = { .pieces = pieces, .capacity = capacity, .at = points[0] };
    double used = 0; // Metres that the previous arc took of the segment before this corner.
    for (size_t k = 1; k + 1 < point_count; ++k) {
        BoatRoutePoint here = points[k];
        double h = heading(points[k - 1], here);
        double turn = wrap(heading(here, points[k + 1]) - h);
        if (fabs(turn) < STRAIGHT) {
            add_line(&out, here);
            out.at = here;
            used = 0;
            continue;
        }
        double in = distance(points[k - 1], here) * (k == 1 ? END_SHARE : 1) - used;
        // The next corner gets the other half, and what this one leaves.
        double onward = distance(here, points[k + 1]) * (k + 2 == point_count ? END_SHARE : .5);
        double room = in < onward ? in : onward, cut = 0;
        size_t r = 0;
        for (; r < radius_count; ++r) {
            cut = radii[r] * tan(fabs(turn) / 2);
            if (cut <= room)
                break;
        }
        if (r == radius_count) {
            if (corner)
                *corner = (BoatRoundCorner) { k, turn, in, onward };
            return BOAT_ROUTE_ROUND_CORNER;
        }
        BoatRoutePoint start = { here.x - cut * sine(h), here.z + cut * cosine(h) };
        add_line(&out, start);
        add(&out, arc(start, h, radii[r], turn));
        used = cut;
    }
    add_line(&out, points[point_count - 1]);
    *count = out.count;
    return out.count > capacity ? BOAT_ROUTE_ROUND_CAPACITY : BOAT_ROUTE_ROUND_OK;
}

BoatRoutePoint boat_round_piece_at(const BoatRoundPiece *p, double u)
{
    if (p->kind == BOAT_ROUTE_PATH_LINE)
        return (BoatRoutePoint) { p->start.x + (p->end.x - p->start.x) * u,
            p->start.z + (p->end.z - p->start.z) * u };
    double angle = p->start_angle + p->sweep * u;
    return (BoatRoutePoint) { p->centre.x + p->radius * cosine(angle),
        p->centre.z + p->radius * sine(angle) };
}

double boat_round_piece_length(const BoatRoundPiece *p)
{
    return p->kind == BOAT_ROUTE_PATH_LINE ? distance(p->start, p->end)
                                           : p->radius * fabs(p->sweep);
}

bool boat_route_round_path(
    const BoatRoundPiece *pieces, size_t count, double speed, BoatRoutePath *path)
{
    if (!pieces || !path || !count || count > BOAT_ROUTE_PATH_PIECES || !isfinite(speed)
        || speed <= 0)
        return false;
    *path = (BoatRoutePath) { .count = (unsigned)count };
    for (size_t i = 0; i < count; ++i) {
        const BoatRoundPiece *p = &pieces[i];
        double length = boat_round_piece_length(p);
        double ticks = fmax(1, nearbyint(length / speed * BOAT_TICK_HZ));
        if (!(ticks < 1e15))
            return false;
        // The limits that validation asks for, with a small margin (as in archipelago_fleet.py).
        double seconds = ticks * BOAT_TICK_SECONDS, peak = 1.5 * length / seconds;
        double most = peak * 1.05 + .1, push = 6 * length / (seconds * seconds);
        path->pieces[i].kind = p->kind;
        if (p->kind == BOAT_ROUTE_PATH_LINE)
            path->pieces[i].shape.line = (BoatRouteLeg) { p->start.x, p->start.z, p->end.x,
                p->end.z, (uint64_t)ticks, BOAT_TICK_SECONDS, most, push * 1.05 + .1 };
        else
            path->pieces[i].shape.arc = (BoatRouteArc) { p->centre.x, p->centre.z, p->radius,
                p->start_angle, p->sweep, (uint64_t)ticks, BOAT_TICK_SECONDS, most,
                (push + peak * peak / p->radius) * 1.05 + .1 };
    }
    uint64_t total;
    return boat_route_path_validate(path, &total);
}
