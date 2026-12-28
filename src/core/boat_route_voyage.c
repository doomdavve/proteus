#include "core/boat_route_voyage.h"

#include "core/boat_route_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(array) (sizeof(array) / sizeof(*(array)))
#define APRON 130.0 // Metres around both ends where the search accepts little room.
#define END_ROOM 24.0 // The route's lattice points keep this far from its ends.
#define END_TURN 1.05 // Radians that the route may turn where it meets its ends.
#define REACH 240 // Lattice points that one straight line may pass.
#define HULL_REACH 240.0 // Metres from an end within which the exact hull is checked.
#define ROOM 11.0 // Of the finished route, at least, outside the aprons.
#define ROOM_APRON 140.0
#define AIM 130.0 // Metres along the route that a berth's way out should point to.
#define TURN_RADIUS 45.0
#define TURN_ROOM 30.0
#define TURN_SPEED 0.6 // Of the speed at sea.

enum { ATTEMPTS = 3, KEEP = 4 };

static const double leads[] = { 110, 80, 55, 36, 22, 14, 8 }; // Straight metres at both ends.
static const double margins[] = { 6, 2, 0, -3, -6, -9 }; // Added to the clearance of the lines.
static const double radii[] = { 60, 40, 28, 20, 14, 10, 7 };

typedef struct {
    BoatRoutePoint *at;
    size_t count, capacity;
} Points;

typedef struct {
    BoatRouteHarbour *harbour;
    BoatRouteChart *chart;
    double clearance;
    int *searches;
    BoatRouteTries *tries;
    BoatRouteTries unused;
    Points cells; // Of the last search.
} Planner;

static BoatRouteVoyageResult begin(
    Planner *p, BoatRouteHarbour *harbour, const BoatRouteLimits *limits)
{
    if (!harbour || !limits || !isfinite(limits->clearance) || limits->clearance <= 0)
        return BOAT_ROUTE_VOYAGE_INVALID;
    *p = (Planner) { .harbour = harbour,
        .chart = boat_route_harbour_chart(harbour),
        .clearance = limits->clearance,
        .searches = limits->searches };
    p->tries = limits->tries ? limits->tries : &p->unused;
    return BOAT_ROUTE_VOYAGE_OK;
}

// Fills CELLS with the lattice points of a route between two points.
static BoatRouteVoyageResult search(Planner *p, BoatRoutePoint from, BoatRoutePoint to,
    const BoatRoutePoint *avoid, size_t avoid_count)
{
    if (p->searches && --*p->searches < 0)
        return BOAT_ROUTE_VOYAGE_SEARCHES;
    BoatRouteQuery query = { from, to, p->clearance, APRON, APRON, avoid, avoid_count };
    Points *cells = &p->cells;
    size_t need = 1024;
    for (;;) {
        if (cells->capacity < need) {
            BoatRoutePoint *more = realloc(cells->at, need * sizeof(*more));
            if (!more)
                return BOAT_ROUTE_VOYAGE_MEMORY;
            cells->at = more;
            cells->capacity = need;
        }
        switch (
            boat_route_chart_search(p->chart, &query, cells->at, cells->capacity, &cells->count)) {
        case BOAT_ROUTE_SEARCH_FOUND:
            return BOAT_ROUTE_VOYAGE_OK;
        case BOAT_ROUTE_SEARCH_CAPACITY:
            need = cells->count;
            break;
        case BOAT_ROUTE_SEARCH_MEMORY:
            return BOAT_ROUTE_VOYAGE_MEMORY;
        case BOAT_ROUTE_SEARCH_INVALID:
            return BOAT_ROUTE_VOYAGE_INVALID;
        default:
            return BOAT_ROUTE_VOYAGE_WATER;
        }
    }
}

// Whether every place along the piece, STEP metres apart, has ROOM metres to the shore. Places
// within ROOM_APRON of one of the APRONS need none.
static bool roomy(BoatRouteChart *chart, const BoatRoundPiece *piece, double step, double room,
    const BoatRoutePoint *aprons, size_t apron_count)
{
    int n = (int)fmax(1, fmin(boat_round_piece_length(piece) / step, 1e6));
    for (int i = 0; i <= n; ++i) {
        BoatRoutePoint at = boat_round_piece_at(piece, (double)i / n);
        if (boat_route_chart_clear(chart, at.x, at.z) >= room)
            continue;
        size_t k = 0;
        while (k < apron_count && boat_route_distance(at, aprons[k]) >= ROOM_APRON)
            ++k;
        if (k == apron_count)
            return false;
    }
    return true;
}

// Whether the hull can pass the pieces that start or stop near an end of the route.
static bool passable(
    Planner *p, const BoatRouteJoin *join, const BoatRoundPiece *pieces, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        const BoatRoundPiece *q = &pieces[i];
        if ((boat_route_distance(q->start, join->from.at) < HULL_REACH
                || boat_route_distance(q->end, join->from.at) < HULL_REACH
                || boat_route_distance(q->start, join->to.at) < HULL_REACH
                || boat_route_distance(q->end, join->to.at) < HULL_REACH)
            && boat_route_harbour_sweep(p->harbour, q, 1, join->hull, join->ignore, NULL)
                != BOAT_ROUTE_HARBOUR_CLEAR)
            return false;
    }
    return true;
}

static double off(double a, double b) { return fabs(boat_route_wrap(a - b)); }

// Fills CELLS with a search from A to G and those two points, which the route meets without turning
// sharply.
static BoatRouteVoyageResult approach(
    Planner *p, const BoatRouteJoin *join, BoatRoutePoint a, BoatRoutePoint g)
{
    BoatRoutePoint avoid[ATTEMPTS];
    for (size_t attempt = 0; attempt < ATTEMPTS; ++attempt) {
        BoatRouteVoyageResult result = search(p, a, g, avoid, attempt);
        if (result != BOAT_ROUTE_VOYAGE_OK)
            return result;
        // The ends take the place of the lattice points near them.
        BoatRoutePoint *cells = p->cells.at;
        size_t kept = 1;
        for (size_t i = 1; i + 1 < p->cells.count; ++i)
            if (boat_route_distance(cells[i], a) > END_ROOM
                && boat_route_distance(cells[i], g) > END_ROOM)
                cells[kept++] = cells[i];
        cells[0] = a;
        cells[kept++] = g; // There is room: a search has 1024 places or more.
        p->cells.count = kept;
        if (kept == 2)
            return BOAT_ROUTE_VOYAGE_OK;
        if (off(boat_route_heading(a, cells[1]), join->from.heading) > END_TURN)
            avoid[attempt] = cells[1];
        else if (off(boat_route_heading(cells[kept - 2], g), join->to.heading) > END_TURN)
            avoid[attempt] = cells[kept - 2];
        else
            return BOAT_ROUTE_VOYAGE_OK;
    }
    return BOAT_ROUTE_VOYAGE_WATER;
}

// The route with the fewest pieces of those between the found cells, or COUNT 0.
static BoatRouteVoyageResult shape(
    Planner *p, const BoatRouteJoin *join, BoatRoundPiece *pieces, size_t capacity, size_t *count)
{
    size_t cells = p->cells.count, size = cells + 2, room = 2 * size;
    BoatRoutePoint *lines = malloc(COUNT(margins) * size * sizeof(*lines));
    BoatRoundPiece *made = malloc(room * sizeof(*made));
    BoatRouteVoyageResult result = BOAT_ROUTE_VOYAGE_OK;
    BoatRoutePoint aprons[2];
    size_t apron_count = 0, lengths[COUNT(margins)];
    if (join->from_apron)
        aprons[apron_count++] = join->from.at;
    if (join->to_apron)
        aprons[apron_count++] = join->to.at;
    *count = 0;
    if (!lines || !made)
        result = BOAT_ROUTE_VOYAGE_MEMORY;
    for (size_t m = 0; result == BOAT_ROUTE_VOYAGE_OK && m < COUNT(margins); ++m) {
        BoatRoutePoint *line = lines + m * size;
        size_t n = boat_route_chart_straighten(
            p->chart, p->cells.at, cells, p->clearance + margins[m], REACH, line + 1);
        line[0] = join->from.at;
        line[n + 1] = join->to.at;
        lengths[m] = n + 2;
        size_t same = 0;
        while (same < m
            && (lengths[same] != lengths[m]
                || memcmp(lines + same * size, line, lengths[m] * sizeof(*line))))
            ++same;
        if (same < m)
            continue;
        size_t parts = 0;
        if (boat_route_round(line, lengths[m], radii, COUNT(radii), made, room, &parts, NULL)
            != BOAT_ROUTE_ROUND_OK) {
            ++p->tries->corner;
            continue;
        }
        if (!passable(p, join, made, parts)) {
            ++p->tries->hull;
            continue;
        }
        size_t i = 0;
        while (i < parts && roomy(p->chart, &made[i], 4, ROOM, aprons, apron_count))
            ++i;
        if (i < parts)
            ++p->tries->shore;
        else if (!*count || parts < *count) {
            *count = parts;
            if (parts <= capacity)
                memcpy(pieces, made, parts * sizeof(*pieces));
        }
    }
    free(lines);
    free(made);
    return result == BOAT_ROUTE_VOYAGE_OK && *count > capacity ? BOAT_ROUTE_VOYAGE_CAPACITY
                                                               : result;
}

static bool is_stand(const BoatRouteStand *s)
{
    return isfinite(s->at.x) && isfinite(s->at.z) && isfinite(s->heading);
}

static BoatRouteVoyageResult plan_join(
    Planner *p, const BoatRouteJoin *join, BoatRoundPiece *pieces, size_t capacity, size_t *count)
{
    *count = 0;
    // The farther out the route may turn, the better: try the long leads first.
    BoatRouteVoyageResult last = BOAT_ROUTE_VOYAGE_WATER;
    for (size_t i = 0; i < COUNT(leads); ++i) {
        BoatRouteVoyageResult result
            = approach(p, join, boat_route_ahead(join->from.at, join->from.heading, leads[i]),
                boat_route_ahead(join->to.at, join->to.heading, -leads[i]));
        if (result == BOAT_ROUTE_VOYAGE_WATER) {
            ++p->tries->search;
            continue;
        }
        if (result == BOAT_ROUTE_VOYAGE_OK)
            result = shape(p, join, pieces, capacity, count);
        if (result != BOAT_ROUTE_VOYAGE_OK || *count)
            return result;
        last = BOAT_ROUTE_VOYAGE_ROUTE;
    }
    return last;
}

BoatRouteVoyageResult boat_route_voyage_join(BoatRouteHarbour *harbour, const BoatRouteJoin *join,
    const BoatRouteLimits *limits, BoatRoundPiece *pieces, size_t capacity, size_t *count)
{
    Planner p;
    if (!join || !count || (capacity && !pieces) || !is_stand(&join->from) || !is_stand(&join->to)
        || begin(&p, harbour, limits) != BOAT_ROUTE_VOYAGE_OK)
        return BOAT_ROUTE_VOYAGE_INVALID;
    BoatRouteVoyageResult result = plan_join(&p, join, pieces, capacity, count);
    free(p.cells.at);
    return result;
}

// --- Berths -------------------------------------------------------------------------------------
typedef struct {
    BoatRouteDocking leave[BOAT_ROUTE_HARBOUR_DOCKINGS], enter[BOAT_ROUTE_HARBOUR_DOCKINGS];
    size_t leaves, enters;
} Ways;

static BoatRouteVoyageResult find_ways(Planner *p, const BoatRouteBerth *berth, Ways *ways)
{
    return boat_route_harbour_dockings(p->harbour, &berth->stand, berth->hull,
               (BoatRouteIgnore) { &berth->id, 1 }, ways->leave, &ways->leaves, ways->enter,
               &ways->enters)
        ? BOAT_ROUTE_VOYAGE_OK
        : BOAT_ROUTE_VOYAGE_BERTH;
}

// A point some way along the open water from FROM to TO.
static BoatRouteVoyageResult aim(
    Planner *p, BoatRoutePoint from, BoatRoutePoint to, BoatRoutePoint *point)
{
    BoatRouteVoyageResult result = search(p, from, to, NULL, 0);
    if (result != BOAT_ROUTE_VOYAGE_OK)
        return result;
    *point = to;
    for (size_t i = 0; i < p->cells.count; ++i)
        if (boat_route_distance(p->cells.at[i], from) >= AIM) {
            *point = p->cells.at[i];
            break;
        }
    return BOAT_ROUTE_VOYAGE_OK;
}

// Moves the KEEP ways that head best for POINT, or come best from it, to the front, best first.
// Returns how many there are.
static size_t rank(BoatRouteDocking *ways, size_t count, BoatRoutePoint point, bool leave)
{
    double turns[BOAT_ROUTE_HARBOUR_DOCKINGS];
    for (size_t i = 0; i < count; ++i) {
        const BoatRoundPiece *first = &ways[i].pieces[0],
                             *last = &ways[i].pieces[ways[i].count - 1];
        turns[i] = leave ? off(last->end_heading, boat_route_heading(last->end, point))
                         : off(first->start_heading, boat_route_heading(point, first->start));
    }
    for (size_t k = 0; k < KEEP && k < count; ++k) {
        size_t best = k;
        for (size_t i = k + 1; i < count; ++i)
            if (turns[i] < turns[best])
                best = i;
        BoatRouteDocking way = ways[best];
        double turn = turns[best];
        memmove(&ways[k + 1], &ways[k], (best - k) * sizeof(*ways)); // Keeps the others in order.
        memmove(&turns[k + 1], &turns[k], (best - k) * sizeof(*turns));
        ways[k] = way;
        turns[k] = turn;
    }
    return count < KEEP ? count : KEEP;
}

static bool add_way(
    const BoatRouteDocking *way, BoatRoundPiece *pieces, size_t capacity, size_t *count)
{
    if (capacity - *count < way->count)
        return false;
    memcpy(&pieces[*count], way->pieces, way->count * sizeof(*pieces));
    *count += way->count;
    return true;
}

static BoatRouteStand start_of(const BoatRoundPiece *p)
{
    return (BoatRouteStand) { p->start, p->start_heading };
}

static BoatRouteStand end_of(const BoatRoundPiece *p)
{
    return (BoatRouteStand) { p->end, p->end_heading };
}

// Whether another way in or out may do better.
static bool try_another(BoatRouteVoyageResult result)
{
    return result == BOAT_ROUTE_VOYAGE_WATER || result == BOAT_ROUTE_VOYAGE_ROUTE;
}

static bool is_berth(const BoatRouteBerth *b) { return b && b->id >= 0 && is_stand(&b->stand); }

static BoatRouteVoyageResult plan_leg(Planner *p, const BoatRouteBerth *from,
    const BoatRouteBerth *to, Ways *out, Ways *in, BoatRoundPiece *pieces, size_t capacity,
    BoatRouteVoyage *v)
{
    BoatRoutePoint there, back;
    BoatRouteVoyageResult result = aim(p, from->stand.at, to->stand.at, &there);
    if (result == BOAT_ROUTE_VOYAGE_OK)
        result = find_ways(p, from, out);
    if (result == BOAT_ROUTE_VOYAGE_OK)
        result = aim(p, to->stand.at, from->stand.at, &back);
    if (result == BOAT_ROUTE_VOYAGE_OK)
        result = find_ways(p, to, in);
    if (result != BOAT_ROUTE_VOYAGE_OK)
        return result;
    size_t leaves = rank(out->leave, out->leaves, there, true);
    size_t enters = rank(in->enter, in->enters, back, false);
    const int own[] = { from->id, to->id };
    for (size_t i = 0; i < leaves; ++i)
        for (size_t j = 0; j < enters; ++j) {
            const BoatRouteDocking *leave = &out->leave[i], *enter = &in->enter[j];
            *v = (BoatRouteVoyage) { .leave = leave->count };
            if (!add_way(leave, pieces, capacity, &v->count))
                return BOAT_ROUTE_VOYAGE_CAPACITY;
            BoatRouteJoin join = { end_of(&leave->pieces[leave->count - 1]),
                start_of(&enter->pieces[0]), true, true, from->hull, { own, 2 } };
            size_t count;
            result = plan_join(p, &join, &pieces[v->count], capacity - v->count, &count);
            if (try_another(result))
                continue;
            if (result != BOAT_ROUTE_VOYAGE_OK)
                return result;
            v->enter = v->count += count;
            if (!add_way(enter, pieces, capacity, &v->count))
                return BOAT_ROUTE_VOYAGE_CAPACITY;
            v->turn = v->count;
            return BOAT_ROUTE_VOYAGE_OK;
        }
    return result;
}

static BoatRouteVoyageResult plan_trip(Planner *p, const BoatRouteBerth *berth, BoatRoutePoint far,
    Ways *ways, BoatRoundPiece *pieces, size_t capacity, BoatRouteVoyage *v)
{
    BoatRoutePoint there;
    BoatRouteVoyageResult result = aim(p, berth->stand.at, far, &there);
    if (result == BOAT_ROUTE_VOYAGE_OK)
        result = find_ways(p, berth, ways);
    if (result != BOAT_ROUTE_VOYAGE_OK)
        return result;
    size_t leaves = rank(ways->leave, ways->leaves, there, true);
    size_t enters = rank(ways->enter, ways->enters, there, false);
    const BoatRouteIgnore own = { &berth->id, 1 };
    for (size_t i = 0; i < leaves; ++i) {
        const BoatRouteDocking *leave = &ways->leave[i];
        *v = (BoatRouteVoyage) { .leave = leave->count };
        if (!add_way(leave, pieces, capacity, &v->count))
            return BOAT_ROUTE_VOYAGE_CAPACITY;
        BoatRouteStand from = end_of(&leave->pieces[leave->count - 1]);
        BoatRouteJoin out
            = { from, { far, boat_route_heading(from.at, far) }, true, false, berth->hull, own };
        size_t count;
        result = plan_join(p, &out, &pieces[v->count], capacity - v->count, &count);
        if (try_another(result))
            continue;
        if (result != BOAT_ROUTE_VOYAGE_OK)
            return result;
        v->turn = v->count += count;
        if (v->count == capacity)
            return BOAT_ROUTE_VOYAGE_CAPACITY;
        // Half a circle to the side with open water.
        BoatRouteStand at = end_of(&pieces[v->turn - 1]);
        BoatRoundPiece *turn = &pieces[v->turn];
        *turn = boat_round_arc_from(at.at, at.heading, TURN_RADIUS, BOAT_ROUTE_PI);
        if (!roomy(p->chart, turn, 6, TURN_ROOM, NULL, 0)) {
            *turn = boat_round_arc_from(at.at, at.heading, TURN_RADIUS, -BOAT_ROUTE_PI);
            if (!roomy(p->chart, turn, 6, TURN_ROOM, NULL, 0)) {
                result = BOAT_ROUTE_VOYAGE_TURN;
                continue;
            }
        }
        for (size_t j = 0; j < enters; ++j) {
            const BoatRouteDocking *enter = &ways->enter[j];
            v->count = v->turn + 1;
            BoatRouteJoin back
                = { end_of(turn), start_of(&enter->pieces[0]), false, true, berth->hull, own };
            result = plan_join(p, &back, &pieces[v->count], capacity - v->count, &count);
            if (try_another(result))
                continue;
            if (result != BOAT_ROUTE_VOYAGE_OK)
                return result;
            v->enter = v->count += count;
            return add_way(enter, pieces, capacity, &v->count) ? BOAT_ROUTE_VOYAGE_OK
                                                               : BOAT_ROUTE_VOYAGE_CAPACITY;
        }
    }
    return result;
}

BoatRouteVoyageResult boat_route_voyage_leg(BoatRouteHarbour *harbour, const BoatRouteBerth *from,
    const BoatRouteBerth *to, const BoatRouteLimits *limits, BoatRoundPiece *pieces,
    size_t capacity, BoatRouteVoyage *voyage)
{
    Planner p;
    if (!is_berth(from) || !is_berth(to) || !pieces || !voyage
        || begin(&p, harbour, limits) != BOAT_ROUTE_VOYAGE_OK)
        return BOAT_ROUTE_VOYAGE_INVALID;
    Ways *ways = malloc(2 * sizeof(*ways));
    BoatRouteVoyageResult result = ways
        ? plan_leg(&p, from, to, &ways[0], &ways[1], pieces, capacity, voyage)
        : BOAT_ROUTE_VOYAGE_MEMORY;
    free(ways);
    free(p.cells.at);
    return result;
}

BoatRouteVoyageResult boat_route_voyage_trip(BoatRouteHarbour *harbour, const BoatRouteBerth *berth,
    BoatRoutePoint far, const BoatRouteLimits *limits, BoatRoundPiece *pieces, size_t capacity,
    BoatRouteVoyage *voyage)
{
    Planner p;
    if (!is_berth(berth) || !isfinite(far.x) || !isfinite(far.z) || !pieces || !voyage
        || begin(&p, harbour, limits) != BOAT_ROUTE_VOYAGE_OK)
        return BOAT_ROUTE_VOYAGE_INVALID;
    Ways *ways = malloc(sizeof(*ways));
    BoatRouteVoyageResult result = ways ? plan_trip(&p, berth, far, ways, pieces, capacity, voyage)
                                        : BOAT_ROUTE_VOYAGE_MEMORY;
    free(ways);
    free(p.cells.at);
    return result;
}

bool boat_route_voyage_piece(const BoatRoundPiece *pieces, const BoatRouteVoyage *v, size_t n,
    double speed, uint64_t dwell_ticks, BoatRoutePathPiece *out)
{
    bool docking = n < v->leave || n >= v->enter;
    if (!boat_round_piece_path(&pieces[n],
            docking            ? BOAT_ROUTE_VOYAGE_DOCK_SPEED
                : n == v->turn ? speed * TURN_SPEED
                               : speed,
            out))
        return false;
    if (n == (v->turn < v->count ? v->turn : v->count - 1))
        out->dwell_ticks = dwell_ticks;
    return true;
}

bool boat_route_voyage_path(const BoatRoundPiece *pieces, const BoatRouteVoyage *v, double speed,
    uint64_t dwell_ticks, BoatRoutePath *path)
{
    if (!pieces || !v || !path || !v->count || v->count > BOAT_ROUTE_PATH_PIECES)
        return false;
    *path = (BoatRoutePath) { .count = (unsigned)v->count };
    for (size_t i = 0; i < v->count; ++i)
        if (!boat_route_voyage_piece(pieces, v, i, speed, dwell_ticks, &path->pieces[i]))
            return false;
    uint64_t total;
    return boat_route_path_validate(path, &total);
}
