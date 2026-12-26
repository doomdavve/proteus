#include "core/boat_route_round.h"

#include "core/boat_clock.h"
#include "core/boat_route_math.h"

#include <math.h>

#define STRAIGHT 1e-4 // Radians; a smaller turn needs no arc.
#define SHORTEST 1e-6 // Metres; a shorter line is left out.
#define END_SHARE 0.98 // An arc leaves a little of the first and the last segment.

static double distance(BoatRoutePoint a, BoatRoutePoint b)
{
    double dx = b.x - a.x, dz = b.z - a.z;
    return sqrt(dx * dx + dz * dz); // Exact by IEEE 754, unlike hypot.
}

static double heading(BoatRoutePoint a, BoatRoutePoint b) { return atan2(b.x - a.x, -(b.z - a.z)); }

BoatRoundPiece boat_round_line(BoatRoutePoint start, BoatRoutePoint end)
{
    double h = heading(start, end);
    return (BoatRoundPiece) { .kind = BOAT_ROUTE_PATH_LINE,
        .start = start,
        .end = end,
        .start_heading = h,
        .end_heading = h };
}

// The angle on its circle of a craft with heading H that turns by TURN.
static double phase(double h, double turn)
{
    double side = turn > 0 ? 1 : -1;
    return atan2(-side * boat_route_sin(h), -side * boat_route_cos(h));
}

static BoatRoutePoint on_circle(BoatRoutePoint centre, double radius, double angle)
{
    return (BoatRoutePoint) { centre.x + radius * boat_route_cos(angle),
        centre.z + radius * boat_route_sin(angle) };
}

BoatRoundPiece boat_round_arc_from(BoatRoutePoint start, double h, double radius, double turn)
{
    double angle = phase(h, turn);
    BoatRoutePoint centre = on_circle(start, -radius, angle);
    return (BoatRoundPiece) { .kind = BOAT_ROUTE_PATH_ARC,
        .start = start,
        .end = on_circle(centre, radius, angle + turn),
        .start_heading = h,
        .end_heading = boat_route_wrap(h + turn),
        .centre = centre,
        .radius = radius,
        .start_angle = angle,
        .sweep = turn };
}

BoatRoundPiece boat_round_arc_to(BoatRoutePoint end, double h, double radius, double turn)
{
    double last = phase(h, turn);
    BoatRoutePoint centre = on_circle(end, -radius, last);
    return (BoatRoundPiece) { .kind = BOAT_ROUTE_PATH_ARC,
        .start = on_circle(centre, radius, last - turn),
        .end = end,
        .start_heading = boat_route_wrap(h - turn),
        .end_heading = h,
        .centre = centre,
        .radius = radius,
        .start_angle = last - turn,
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
    if (distance(out->at, end) > SHORTEST)
        add(out, boat_round_line(out->at, end));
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
        double turn = boat_route_wrap(heading(here, points[k + 1]) - h);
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
        BoatRoutePoint start
            = { here.x - cut * boat_route_sin(h), here.z + cut * boat_route_cos(h) };
        add_line(&out, start);
        add(&out, boat_round_arc_from(start, h, radii[r], turn));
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
    return on_circle(p->centre, p->radius, p->start_angle + p->sweep * u);
}

double boat_round_piece_heading(const BoatRoundPiece *p, double u)
{
    return p->kind == BOAT_ROUTE_PATH_LINE ? p->start_heading
                                           : boat_route_wrap(p->start_heading + p->sweep * u);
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
                boat_route_wrap(p->start_angle), p->sweep, (uint64_t)ticks, BOAT_TICK_SECONDS, most,
                (push + peak * peak / p->radius) * 1.05 + .1 };
    }
    uint64_t total;
    return boat_route_path_validate(path, &total);
}
