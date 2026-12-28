#include "worldgen/traffic_parts.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define ROUTE_ROOM BOAT_ROUTE_VOYAGE_CLEARANCE
#define APRON 130.0 // From a berth, where a route needs only
#define APRON_ROOM 4.0 // this much room.
#define FERRY_SPEED 10.0
#define FISHER_SPEED 4.6
#define LEISURE_SPEED 7.0

enum {
    SEARCHES = 60, // Work, not time, so that worlds do not depend on the computer.
    LEG_SEARCHES = 3 * SEARCHES,
    FERRY_STAY_S = 90,
    FISHER_STAY_S = 150,
    LEISURE_STAY_S = 45,
    TOUR_MOST_S = 2700,
    LEG_MOST_S = 7000, // Of a run between two villages.
    FISHER_MOST_S = 1800,
    LEISURE_MOST_S = 1500,
    PIECES = 1024, // More than any voyage has.
    GROUNDS = 24,
    GROUND_STEP = 64,
    GROUND_NEAREST = 1400, // From the berth,
    GROUND_FARTHEST = 2400,
    GROUND_APART = 500, // and from the ground of another boat.
    LEISURE_CRAFT = 2,
    LEISURE_NEAREST = 500,
    LEISURE_FARTHEST = 5200
};

static const TrafficLook ferry_look
    = { SETTLE_WORKBOAT, { 43, 83, 90 }, { 156, 116, 65 }, { 222, 158, 58 } };
static const TrafficLook fisher_looks[]
    = { { SETTLE_WORKBOAT, { 203, 151, 53 }, { 156, 116, 65 }, { 70, 62, 45 } },
          { SETTLE_WORKBOAT, { 176, 74, 52 }, { 150, 112, 66 }, { 60, 56, 48 } } };
static const TrafficLook leisure_looks[]
    = { { SETTLE_CRUISER, { 238, 236, 228 }, { 150, 130, 100 }, { 42, 82, 113 } },
          { SETTLE_CRUISER, { 226, 222, 206 }, { 140, 118, 92 }, { 150, 52, 44 } } };

// Text into an id: NAME in small letters, then TAIL, then N unless it is negative.
static void set_id(char id[TRAFFIC_ID], const char *name, const char *tail, int n)
{
    char text[TRAFFIC_ID] = { 0 };
    size_t length = 0;
    for (; *name && length < TRAFFIC_ID - 1; ++name)
        text[length++] = (char)tolower((unsigned char)*name);
    for (; *tail && length < TRAFFIC_ID - 1; ++tail)
        text[length++] = *tail;
    if (n >= 10 && length < TRAFFIC_ID - 1)
        text[length++] = (char)('0' + n / 10 % 10);
    if (n >= 0 && length < TRAFFIC_ID - 1)
        text[length++] = (char)('0' + n % 10);
    memcpy(id, text, sizeof(text));
}

size_t traffic_berths(const SettleWorld *settled, TrafficBerth *out)
{
    size_t count = 0;
    for (int32_t s = 0; s < settled->count; ++s) {
        const Settlement *plan = &settled->plans[s];
        int visitors = 0, n = 0;
        for (int group = 0; group < 4; ++group) { // Visitors first, then work boats.
            for (int32_t b = 0; b < plan->berth_count; ++b) {
                const SettleBerth *berth = &plan->berths[b];
                if ((berth->visitor ? 0 : 2) + (berth->boat != SETTLE_WORKBOAT) != group
                    || count == SETTLE_ALL_BERTHS)
                    continue;
                TrafficBerth *to = &out[count++];
                *to = (TrafficBerth) { .settlement = s, .berth = b };
                if (berth->visitor)
                    set_id(to->id, plan->name, visitors++ ? "_dock" : "_visit", -1);
                else
                    set_id(to->id, plan->name, n < 10 ? "_0" : "_", n);
                ++n;
            }
        }
    }
    return count;
}

void traffic_drop(Router *r, TrafficDrop drop)
{
    if (r->out->drop_count < TRAFFIC_DROPS)
        r->out->drops[r->out->drop_count++] = drop;
}

void traffic_remove(Router *r, int32_t craft)
{
    Traffic *t = r->out;
    free(r->pieces[craft]);
    size_t after = (size_t)(--t->craft_count - craft);
    memmove(&t->crafts[craft], &t->crafts[craft + 1], after * sizeof(*t->crafts));
    memmove(&r->pieces[craft], &r->pieces[craft + 1], after * sizeof(*r->pieces));
    r->pieces[t->craft_count] = NULL;
}

const SettleBerth *traffic_berth(const Router *r, int32_t berth)
{
    const TrafficBerth *b = &r->out->berths[berth];
    return &r->world->settled->plans[b->settlement].berths[b->berth];
}

static const Settlement *plan_of(const Router *r, int32_t settlement)
{
    return &r->world->settled->plans[settlement];
}

static double apart(AtlasPoint a, AtlasPoint b) { return boat_route_length(b.x - a.x, b.z - a.z); }

static double clear_at(const Router *r, double x, double z)
{
    return boat_route_chart_clear(r->world->chart, x, z);
}

static BoatRouteBerth route_berth(const Router *r, int32_t berth)
{
    const SettleBerth *b = traffic_berth(r, berth);
    AtlasPoint size = settle_boat_size((SettleBoat)b->boat);
    return (BoatRouteBerth) { berth, { { b->at.x, b->at.z }, b->heading }, { size.x, size.z } };
}

// --- which water a route from a berth can get to ---------------------------------------------

static size_t cell_count(const Router *r)
{
    return (size_t)(r->columns + 2) * (size_t)(r->rows + 2);
}

static size_t cell(const Router *r, int i, int j)
{
    return (size_t)(i + 1) * (size_t)(r->rows + 2) + (size_t)j + 1;
}

static AtlasPoint corner(const Router *r)
{
    return (AtlasPoint) { r->brief->x0 + 40, r->brief->z0 + 40 };
}

// The lattice points within the apron of AT, one at a time from *K = 0.
static bool next_near(const Router *r, AtlasPoint at, int *k, int *i, int *j)
{
    const double step = BOAT_ROUTE_SEARCH_STEP;
    const int reach = (int)(APRON / step) + 1, side = 2 * reach + 1;
    while (*k < side * side) {
        int di = *k / side - reach, dj = *k % side - reach;
        ++*k;
        *i = (int)rint((at.x - corner(r).x) / step) + di;
        *j = (int)rint((at.z - corner(r).z) / step) + dj;
        if ((di * di + dj * dj) * step * step < APRON * APRON && *i >= 0 && *j >= 0
            && *i < r->columns && *j < r->rows)
            return true;
    }
    return false;
}

static uint8_t *flood(Router *r, AtlasPoint from)
{
    uint8_t *seen = calloc(cell_count(r), 1);
    size_t *stack = malloc(cell_count(r) * sizeof(*stack)), count = 0;
    if (!seen || !stack) {
        r->failed = true;
        free(seen);
        free(stack);
        return NULL;
    }
    const double step = BOAT_ROUTE_SEARCH_STEP;
    for (int k = 0, i, j; next_near(r, from, &k, &i, &j);) {
        size_t at = cell(r, i, j);
        if (r->cells[at]
            || clear_at(r, corner(r).x + i * step, corner(r).z + j * step) >= APRON_ROOM) {
            seen[at] = 1;
            stack[count++] = at;
        }
    }
    const size_t column = (size_t)r->rows + 2;
    while (count) {
        size_t at = stack[--count];
        const size_t beside[] = { at - column - 1, at - column, at - column + 1, at - 1, at + 1,
            at + column - 1, at + column, at + column + 1 };
        for (int n = 0; n < 8; ++n) {
            if (r->cells[beside[n]] && !seen[beside[n]]) {
                seen[beside[n]] = 1;
                stack[count++] = beside[n];
            }
        }
    }
    free(stack);
    return seen;
}

static const uint8_t *reach_of(Router *r, int32_t berth)
{
    if (!r->reach[berth])
        r->reach[berth] = flood(r, traffic_berth(r, berth)->at);
    return r->reach[berth];
}

// Much cheaper than to search in vain.
static bool joined(Router *r, int32_t berth, AtlasPoint to)
{
    const uint8_t *reach = reach_of(r, berth);
    for (int k = 0, i, j; reach && next_near(r, to, &k, &i, &j);)
        if (reach[cell(r, i, j)])
            return true;
    return false;
}

// --- voyages ---------------------------------------------------------------------------------

typedef struct {
    BoatRoundPiece *pieces; // Free these.
    BoatRoutePathPiece *timed; // And these.
    int32_t count;
    uint64_t ticks;
} Voyage;

static void voyage_free(Voyage *v)
{
    free(v->pieces);
    free(v->timed);
    *v = (Voyage) { 0 };
}

static uint64_t piece_ticks(const BoatRoutePathPiece *p)
{
    return p->kind == BOAT_ROUTE_PATH_LINE ? p->shape.line.duration_ticks
                                           : p->shape.arc.duration_ticks;
}

static double seconds_of(uint64_t ticks) { return (double)ticks / BOAT_TICK_HZ; }

// Copy the voyage in r->work with its times.
static bool keep(Router *r, const BoatRouteVoyage *plan, double speed, int stay_s, Voyage *v)
{
    *v = (Voyage) { .pieces = malloc(plan->count * sizeof(*v->pieces)),
        .timed = malloc(plan->count * sizeof(*v->timed)),
        .count = (int32_t)plan->count };
    bool ok = v->pieces && v->timed;
    for (size_t n = 0; ok && n < plan->count; ++n) {
        v->pieces[n] = r->work[n];
        ok = boat_route_voyage_piece(
            r->work, plan, n, speed, TRAFFIC_SECONDS(stay_s), &v->timed[n]);
        v->ticks += piece_ticks(&v->timed[n]) + v->timed[n].dwell_ticks;
    }
    if (!ok) {
        r->failed = true;
        voyage_free(v);
    }
    return ok;
}

static bool safe(const Router *r, const BoatRoundPiece *pieces, size_t count, SettleBoat boat,
    BoatRouteIgnore own, BoatRouteStand *where, int *blocker)
{
    AtlasPoint size = settle_boat_size(boat);
    *blocker = boat_route_harbour_sweep(
        r->harbour, pieces, count, (BoatRouteHull) { size.x, size.z }, own, where);
    return *blocker == BOAT_ROUTE_HARBOUR_CLEAR;
}

// From berth A to berth B, or if B is negative to FAR and back. V is empty when WHY has a fault.
static void sail(Router *r, int32_t a, int32_t b, BoatRoutePoint far, double speed, int stay_s,
    Voyage *v, TrafficVoyage *why)
{
    const bool trip = b < 0;
    *v = (Voyage) { 0 };
    *why = (TrafficVoyage) { 0 };
    if (!joined(r, a, trip ? (AtlasPoint) { far.x, far.z } : traffic_berth(r, b)->at)) {
        why->fault = VOYAGE_APART;
        return;
    }
    int searches = trip ? SEARCHES : LEG_SEARCHES;
    const BoatRouteLimits limits = { ROUTE_ROOM, &searches, &why->tries };
    BoatRouteBerth from = route_berth(r, a), to = trip ? from : route_berth(r, b);
    BoatRouteVoyage plan;
    BoatRouteVoyageResult result = trip
        ? boat_route_voyage_trip(r->harbour, &from, far, &limits, r->work, PIECES, &plan)
        : boat_route_voyage_leg(r->harbour, &from, &to, &limits, r->work, PIECES, &plan);
    if (result != BOAT_ROUTE_VOYAGE_OK) {
        r->failed = r->failed || result == BOAT_ROUTE_VOYAGE_MEMORY;
        why->fault = VOYAGE_UNPLANNED;
        why->result = (int32_t)result;
        return;
    }
    why->tries = (BoatRouteTries) { 0 };
    why->pieces = (int32_t)plan.count;
    if (trip && plan.count > BOAT_ROUTE_PATH_PIECES) {
        why->fault = VOYAGE_PIECES;
        return;
    }
    const int own[] = { a, b };
    int blocker;
    SettleBoat boat = trip ? (SettleBoat)traffic_berth(r, a)->boat : SETTLE_WORKBOAT;
    if (!safe(r, r->work, plan.count, boat, (BoatRouteIgnore) { own, trip ? 1 : 2 }, NULL,
            &blocker)) {
        why->fault = VOYAGE_TOUCHES;
        return;
    }
    if (keep(r, &plan, speed, stay_s, v))
        why->seconds = seconds_of(v->ticks);
}

// Give the voyage V to a new craft, which must have room and be a valid path. Takes the pieces.
static void add_craft(Router *r, TrafficCraft craft, Voyage *v)
{
    Traffic *t = r->out;
    craft.path.count = (unsigned)v->count;
    memcpy(craft.path.pieces, v->timed, (size_t)v->count * sizeof(*v->timed));
    for (int32_t n = 0; n < v->count; ++n) {
        const BoatRoundPiece *p = &v->pieces[n];
        craft.length_m += boat_round_piece_length(p);
        if (p->kind == BOAT_ROUTE_PATH_ARC
            && (!(craft.least_radius_m > 0) || p->radius < craft.least_radius_m))
            craft.least_radius_m = p->radius;
    }
    if (boat_route_path_validate(&craft.path, &craft.total_ticks)) {
        r->pieces[t->craft_count] = v->pieces;
        t->crafts[t->craft_count++] = craft;
        v->pieces = NULL;
    } else {
        r->failed = true; // The planner made no path: a fault of ours.
    }
    voyage_free(v);
}

// --- the ferry -------------------------------------------------------------------------------

typedef struct {
    int32_t settlement, berth;
} Village;

typedef struct {
    int32_t from, to; // Villages.
    Voyage voyage;
    TrafficVoyage why;
} Leg;

typedef struct {
    Village villages[SETTLE_PLANS];
    int32_t village_count, leg_count;
    Leg legs[SETTLE_PLANS * SETTLE_PLANS];
} Ferry;

static const Leg *leg_of(Router *r, Ferry *f, int32_t from, int32_t to)
{
    for (int32_t n = 0; n < f->leg_count; ++n)
        if (f->legs[n].from == from && f->legs[n].to == to)
            return &f->legs[n];
    Leg *leg = &f->legs[f->leg_count++];
    leg->from = from;
    leg->to = to;
    sail(r, f->villages[from].berth, f->villages[to].berth, (BoatRoutePoint) { 0 }, FERRY_SPEED,
        FERRY_STAY_S, &leg->voyage, &leg->why);
    return leg;
}

// A run from HOME to the villages of POOL, each time the nearest one next. Returns how many.
static int chain(const Router *r, const Ferry *f, int32_t home, const bool *pool, int32_t *out)
{
    bool left[SETTLE_PLANS];
    memcpy(left, pool, sizeof(left));
    int count = 0;
    for (int32_t here = home; count < TRAFFIC_CALLS - 1; here = out[count++]) {
        int32_t next = -1;
        double least = INFINITY;
        for (int32_t v = 0; v < f->village_count; ++v) {
            double metres = apart(plan_of(r, f->villages[here].settlement)->centre,
                plan_of(r, f->villages[v].settlement)->centre);
            if (left[v] && metres < least) {
                least = metres;
                next = v;
            }
        }
        if (next < 0)
            break;
        left[next] = false;
        out[count] = next;
    }
    return count;
}

static void launch_ferry(Router *r, const Ferry *f, const Leg *const *legs, int count)
{
    int32_t pieces = 0;
    for (int k = 0; k < count; ++k)
        pieces += legs[k]->voyage.count;
    const Village *home = &f->villages[legs[0]->from];
    TrafficCraft craft = { .id = "ferry_tour",
        .vessel = "ferry",
        .kind = TRAFFIC_FERRY,
        .home = home->settlement,
        .target = -1,
        .look = ferry_look,
        .call_count = count };
    Voyage all = { malloc((size_t)pieces * sizeof(*all.pieces)),
        malloc((size_t)pieces * sizeof(*all.timed)), 0, 0 };
    if (!all.pieces || !all.timed) {
        r->failed = true;
        voyage_free(&all);
        return;
    }
    for (int k = 0; k < count; ++k) {
        const Voyage *v = &legs[k]->voyage;
        memcpy(&all.pieces[all.count], v->pieces, (size_t)v->count * sizeof(*v->pieces));
        memcpy(&all.timed[all.count], v->timed, (size_t)v->count * sizeof(*v->timed));
        all.count += v->count;
        craft.calls[k] = (TrafficCall) { f->villages[legs[k]->to].berth, all.count - 1 };
    }
    add_craft(r, craft, &all);
}

// Try one run. True when it sails, and otherwise a village is out of POOL.
static bool try_run(Router *r, Ferry *f, int32_t home, bool *pool)
{
    const Leg *legs[TRAFFIC_CALLS];
    int32_t tour[TRAFFIC_CALLS + 1] = { home };
    const int calls = chain(r, f, home, pool, &tour[1]) + 1;
    tour[calls] = home;
    TrafficVoyage run = { 0 };
    uint64_t ticks = 0;
    for (int k = 0; k < calls; ++k) {
        const Leg *leg = legs[k] = leg_of(r, f, tour[k], tour[k + 1]);
        if (leg->why.fault || r->failed) {
            int32_t bad = tour[k + 1] == home ? tour[k] : tour[k + 1];
            pool[bad] = false;
            traffic_drop(r,
                (TrafficDrop) { .kind = TRAFFIC_FERRY,
                    .reason = TRAFFIC_NO_LEG,
                    .settlement = f->villages[bad].settlement,
                    .from = f->villages[tour[k]].settlement,
                    .to = f->villages[tour[k + 1]].settlement,
                    .voyage = leg->why });
            return false;
        }
        run.pieces += leg->voyage.count;
        ticks += leg->voyage.ticks;
    }
    run.seconds = seconds_of(ticks);
    const bool many = run.pieces > BOAT_ROUTE_PATH_PIECES;
    if (many || run.seconds > (calls > 2 ? TOUR_MOST_S : LEG_MOST_S)) {
        pool[tour[calls - 1]] = false;
        traffic_drop(r,
            (TrafficDrop) { .kind = TRAFFIC_FERRY,
                .reason = many ? TRAFFIC_TOO_MANY_PIECES : TRAFFIC_TOUR_TOO_LONG,
                .settlement = f->villages[tour[calls - 1]].settlement,
                .voyage = run });
        return false;
    }
    launch_ferry(r, f, legs, calls);
    return true;
}

static bool named_dock(const Router *r, int32_t berth)
{
    const char *id = r->out->berths[berth].id;
    return !strcmp(&id[strlen(id) - 5], "_dock");
}

// The visitors' berths of SETTLEMENT that lie in the player's water, those named _dock first.
static int free_berths(const Router *r, int32_t settlement, int32_t out[SETTLE_BERTHS])
{
    int count = 0;
    for (int dock = 1; dock >= 0; --dock) {
        for (int32_t b = 0; b < r->out->berth_count; ++b) {
            const TrafficBerth *berth = &r->out->berths[b];
            const SettleBerth *at = traffic_berth(r, b);
            if (berth->settlement == settlement && at->visitor && named_dock(r, b) == (dock == 1)
                && water_map_body(r->world->map, at->at.x, at->at.z) == r->body)
                out[count++] = b;
        }
    }
    return count;
}

static void plan_ferry(Router *r)
{
    Ferry *f = calloc(1, sizeof(*f));
    if (!f) {
        r->failed = true;
        return;
    }
    for (int32_t s = 0; s < r->world->settled->count; ++s) {
        int32_t berths[SETTLE_BERTHS];
        int count = plan_of(r, s)->role == COAST_VILLAGE ? free_berths(r, s, berths) : 0;
        if (count && !named_dock(r, berths[count - 1])
            && traffic_berth(r, berths[count - 1])->boat == SETTLE_WORKBOAT)
            f->villages[f->village_count++] = (Village) { s, berths[count - 1] };
    }
    bool sails = false;
    for (int32_t home = 0; home < f->village_count && f->village_count > 1 && !sails; ++home) {
        bool pool[SETTLE_PLANS] = { false };
        int left = f->village_count - 1;
        for (int32_t v = 0; v < f->village_count; ++v)
            pool[v] = v != home;
        for (; left && !sails && !r->failed; --left)
            sails = try_run(r, f, home, pool);
    }
    if (!sails)
        traffic_drop(r,
            (TrafficDrop) { .kind = TRAFFIC_FERRY,
                .reason
                = f->village_count > 1 ? TRAFFIC_NO_VILLAGE_PAIR : TRAFFIC_NO_SECOND_VILLAGE,
                .settlement = -1,
                .from = f->village_count == 1 ? f->villages[0].settlement : -1 });
    for (int32_t n = 0; n < f->leg_count; ++n)
        voyage_free(&f->legs[n].voyage);
    free(f);
}

// --- fishing boats ---------------------------------------------------------------------------

typedef struct {
    double x, z, out; // OUT: the square of the distance from the middle of the map.
} Ground;

static int farther(const void *a, const void *b)
{
    const Ground *p = a, *q = b;
    if (p->out != q->out)
        return p->out < q->out ? 1 : -1;
    if (p->x != q->x)
        return p->x < q->x ? -1 : 1;
    return p->z < q->z ? -1 : p->z > q->z;
}

// Whether there is no land within RADIUS metres of (X, Z), looking 16 ways.
static bool open_sea(const Router *r, double x, double z, double radius)
{
    const WorldBrief *b = r->brief;
    for (int k = 0; k < 16; ++k) {
        double angle = 2 * BOAT_ROUTE_PI * k / 16;
        for (int half = 1; half <= 2; ++half) {
            double far = half == 1 ? radius / 2 : radius;
            double px = x + far * boat_route_sin(angle), pz = z - far * boat_route_cos(angle);
            if (!(b->x0 < px && px < b->x1 && b->z0 < pz && pz < b->z1)
                || site_height(&b->settle.ground, px, pz) > 0)
                return false;
        }
    }
    return true;
}

// Open water that BERTH's boat can get to, the farthest out first and as wide as there is any.
static int find_grounds(Router *r, int32_t berth, Ground out[GROUNDS])
{
    const WorldBrief *b = r->brief;
    const AtlasPoint home = traffic_berth(r, berth)->at;
    const int x0 = (int)b->x0 + 200, z0 = (int)b->z0 + 200;
    const int x1 = (int)b->x1 - 200, z1 = (int)b->z1 - 200;
    if (x1 <= x0 || z1 <= z0)
        return 0;
    size_t room = (size_t)((x1 - x0) / GROUND_STEP + 1) * (size_t)((z1 - z0) / GROUND_STEP + 1);
    Ground *all = malloc(room * sizeof(*all));
    if (!all) {
        r->failed = true;
        return 0;
    }
    size_t found = 0;
    for (int x = x0; x < x1; x += GROUND_STEP) {
        for (int z = z0; z < z1; z += GROUND_STEP) {
            double metres = boat_route_length(home.x - x, home.z - z);
            if (metres < GROUND_NEAREST || metres > GROUND_FARTHEST
                || clear_at(r, x, z) < BOAT_ROUTE_SEARCH_CLEAR_MAX
                || water_map_body(r->world->map, x, z) != r->body)
                continue;
            double dx = x - (b->x0 + b->x1) / 2, dz = z - (b->z0 + b->z1) / 2;
            all[found++] = (Ground) { x, z, dx * dx + dz * dz };
        }
    }
    qsort(all, found, sizeof(*all), farther);
    const uint8_t *reach = reach_of(r, berth);
    int count = 0;
    static const double open_m[] = { 300, 200, 120 };
    for (int k = 0; reach && k < 3 && !count; ++k) {
        for (size_t n = 0; n < found && count < GROUNDS; ++n) {
            int i = (int)rint((all[n].x - corner(r).x) / BOAT_ROUTE_SEARCH_STEP);
            int j = (int)rint((all[n].z - corner(r).z) / BOAT_ROUTE_SEARCH_STEP);
            if (reach[cell(r, i, j)] && open_sea(r, all[n].x, all[n].z, open_m[k]))
                out[count++] = all[n];
        }
    }
    free(all);
    return count;
}

static bool in_time(TrafficVoyage *why, Voyage *v, int most_s)
{
    if (!why->fault && why->seconds > most_s) {
        why->fault = VOYAGE_LONG;
        voyage_free(v);
    }
    return !why->fault;
}

static void plan_fisher(Router *r, int32_t settlement)
{
    Traffic *t = r->out;
    TrafficDrop drop = { .kind = TRAFFIC_FISHER, .settlement = settlement };
    int32_t berths[SETTLE_BERTHS];
    int count = 0;
    const int all = free_berths(r, settlement, berths);
    for (int n = 0; n < all; ++n)
        if (traffic_berth(r, berths[n])->boat == SETTLE_WORKBOAT)
            berths[count++] = berths[n];
    if (!count) {
        drop.reason = TRAFFIC_NO_BERTH;
        traffic_drop(r, drop);
        return;
    }
    Ground grounds[GROUNDS];
    const int found = find_grounds(r, berths[0], grounds);
    int usable = 0;
    for (int g = 0; g < found; ++g) {
        bool taken = false;
        for (int32_t c = 0; c < t->craft_count; ++c)
            taken = taken
                || (t->crafts[c].kind == TRAFFIC_FISHER
                    && boat_route_length(
                           grounds[g].x - t->crafts[c].far.x, grounds[g].z - t->crafts[c].far.z)
                        < GROUND_APART);
        if (!taken)
            grounds[usable++] = grounds[g];
    }
    if (!usable) {
        drop.reason = TRAFFIC_NO_GROUND;
        drop.count = found;
        traffic_drop(r, drop);
        return;
    }
    for (int n = 0; n < count; ++n) {
        for (int g = 0; g < usable && g < (n ? 2 : 6) && !r->failed; ++g) {
            const BoatRoutePoint far = { grounds[g].x, grounds[g].z };
            Voyage v;
            sail(r, berths[n], -1, far, FISHER_SPEED, FISHER_STAY_S, &v, &drop.voyage);
            if (!in_time(&drop.voyage, &v, FISHER_MOST_S) || r->failed)
                continue;
            add_craft(r,
                (TrafficCraft) { .kind = TRAFFIC_FISHER,
                    .home = settlement,
                    .target = -1,
                    .far = far,
                    .call_count = 1,
                    .calls = { { berths[n], 0 } } },
                &v);
            return;
        }
    }
    drop.reason = TRAFFIC_NO_GROUND_ROUTE;
    drop.count = usable < 2 ? usable : 2;
    traffic_drop(r, drop);
}

// --- leisure craft ---------------------------------------------------------------------------

// Whether a trip from HOME to settlement S suits, and how far that is.
static bool in_range(const Router *r, int32_t home, int32_t s, double *metres)
{
    const Settlement *plan = plan_of(r, s);
    *metres = apart(plan->centre, plan_of(r, home)->centre);
    if (!s || s == home || plan->role == COAST_FISHING || *metres < LEISURE_NEAREST
        || *metres > LEISURE_FARTHEST)
        return false;
    for (int32_t c = 0; c < r->out->craft_count; ++c)
        if (r->out->crafts[c].kind == TRAFFIC_LEISURE && r->out->crafts[c].target == s)
            return false;
    return true;
}

// The settlement to try after LAST: boathouses first, then the nearest. -1 when there is none.
static int32_t next_target(const Router *r, int32_t home, int32_t last)
{
    int32_t best = -1;
    double metres, least = 0, after = 0;
    if (last >= 0)
        in_range(r, home, last, &after);
    const bool past = last >= 0 && plan_of(r, last)->role != COAST_BOATHOUSE;
    for (int32_t s = 0; s < r->world->settled->count; ++s) {
        const bool other = plan_of(r, s)->role != COAST_BOATHOUSE;
        if (!in_range(r, home, s, &metres)
            || (last >= 0
                && (other < past
                    || (other == past && (metres < after || (metres == after && s <= last))))))
            continue;
        const bool best_other = best >= 0 && plan_of(r, best)->role != COAST_BOATHOUSE;
        if (best < 0 || other < best_other || (other == best_other && metres < least)) {
            best = s;
            least = metres;
        }
    }
    return best;
}

// Open water off the site of settlement S, outward from its shore. Returns how many points.
static int turning_points(const Router *r, int32_t s, BoatRoutePoint out[2])
{
    const Settlement *plan = plan_of(r, s);
    AtlasPoint at = plan->centre;
    for (size_t n = 0; n < r->brief->settle.site_count; ++n)
        if (r->brief->settle.sites[n].role == plan->role
            && r->brief->settle.sites[n].rank == plan->rank)
            at = r->brief->settle.sites[n].approach;
    double dx = at.x - plan->centre.x, dz = at.z - plan->centre.z, far = apart(at, plan->centre);
    if (!(far > 0))
        far = 1;
    int count = 0;
    for (int off = 0; off <= 150 && count < 2; off += 50) {
        BoatRoutePoint p = { at.x + dx / far * off, at.z + dz / far * off };
        if (clear_at(r, p.x, p.z) >= 40)
            out[count++] = p;
    }
    return count;
}

static void plan_leisure(Router *r, int32_t home, int32_t berth)
{
    TrafficDrop drop = { .kind = TRAFFIC_LEISURE, .reason = TRAFFIC_NO_TRIP, .settlement = home };
    for (int32_t target = -1; drop.count < 3; ++drop.count) {
        if ((target = next_target(r, home, target)) < 0)
            break;
        BoatRoutePoint points[2];
        const int count = turning_points(r, target, points);
        for (int n = 0; n < count && !r->failed; ++n) {
            Voyage v;
            sail(r, berth, -1, points[n], LEISURE_SPEED, LEISURE_STAY_S, &v, &drop.voyage);
            if (!in_time(&drop.voyage, &v, LEISURE_MOST_S) || r->failed)
                continue;
            add_craft(r,
                (TrafficCraft) { .kind = TRAFFIC_LEISURE,
                    .home = home,
                    .target = target,
                    .far = points[n],
                    .call_count = 1,
                    .calls = { { berth, 0 } } },
                &v);
            return;
        }
    }
    traffic_drop(r, drop);
}

static int count_of(const Traffic *t, int32_t kind)
{
    int count = 0;
    for (int32_t n = 0; n < t->craft_count; ++n)
        count += t->crafts[n].kind == kind;
    return count;
}

static void plan_all(Router *r)
{
    const SettleWorld *settled = r->world->settled;
    Traffic *t = r->out;
    plan_ferry(r);
    for (int32_t s = 0; s < settled->count && t->craft_count < TRAFFIC_CRAFT && !r->failed; ++s)
        if (settled->plans[s].role == COAST_FISHING)
            plan_fisher(r, s);
    for (int32_t s = 0; s < settled->count && t->craft_count < TRAFFIC_CRAFT && !r->failed; ++s) {
        int32_t berths[SETTLE_BERTHS], berth = -1;
        int count = settled->plans[s].role == COAST_MARINA ? free_berths(r, s, berths) : 0;
        for (int n = count - 1; n >= 0; --n) // A cruiser's berth if there is one.
            if (traffic_berth(r, berths[n])->boat == SETTLE_WORKBOAT)
                berth = berths[n];
        for (int n = count - 1; n >= 0; --n)
            if (traffic_berth(r, berths[n])->boat == SETTLE_CRUISER)
                berth = berths[n];
        if (berth >= 0 && count_of(t, TRAFFIC_LEISURE) < LEISURE_CRAFT)
            plan_leisure(r, s, berth);
    }
    const int leisure = count_of(t, TRAFFIC_LEISURE);
    if (leisure < LEISURE_CRAFT)
        traffic_drop(r,
            (TrafficDrop) { .kind = TRAFFIC_LEISURE,
                .reason = TRAFFIC_FEWER,
                .settlement = -1,
                .count = leisure });
}

static bool moor(Router *r, int32_t berth)
{
    BoatRouteBerth b = route_berth(r, berth);
    return boat_route_harbour_moor(r->harbour, b.id, &b.stand, b.hull);
}

// Every path again, now that the new craft lie in their berths.
static void check_hulls(Router *r)
{
    Traffic *t = r->out;
    for (int32_t n = 0; n < t->craft_count; ++n)
        if (t->crafts[n].kind != TRAFFIC_FERRY && !moor(r, t->crafts[n].calls[0].berth))
            r->failed = true;
    for (int32_t n = 0; n < t->craft_count && !r->failed;) {
        const TrafficCraft *c = &t->crafts[n];
        const bool ferry = c->kind == TRAFFIC_FERRY;
        int own[TRAFFIC_CALLS], blocker;
        for (int32_t k = 0; k < c->call_count; ++k)
            own[k] = c->calls[k].berth;
        BoatRouteStand where = { 0 };
        const SettleBoat boat
            = ferry ? SETTLE_WORKBOAT : (SettleBoat)traffic_berth(r, own[0])->boat;
        if (safe(r, r->pieces[n], c->path.count, boat,
                (BoatRouteIgnore) { own, (size_t)c->call_count }, &where, &blocker)) {
            ++n;
            continue;
        }
        traffic_drop(r,
            (TrafficDrop) { .kind = c->kind,
                .reason = TRAFFIC_HULL_BLOCKED,
                .settlement = c->home,
                .berth = own[0],
                .blocker = blocker,
                .at = { where.at.x, where.at.z } });
        if (!ferry)
            boat_route_harbour_leave(r->harbour, own[0]);
        traffic_remove(r, n);
    }
}

static void name_craft(Traffic *t)
{
    int fishers = 0, leisure = 0;
    for (int32_t n = 0; n < t->craft_count; ++n) {
        TrafficCraft *c = &t->crafts[n];
        if (c->kind == TRAFFIC_FISHER) {
            set_id(c->id, "", "fishing_trip_", ++fishers);
            set_id(c->vessel, "", "fisher_", fishers);
        } else if (c->kind == TRAFFIC_LEISURE) {
            set_id(c->id, "", "leisure_trip_", ++leisure);
            set_id(c->vessel, "", "cruiser_", leisure);
        }
    }
}

static void paint_craft(Traffic *t)
{
    int fishers = 0, leisure = 0;
    for (int32_t n = 0; n < t->craft_count; ++n) {
        TrafficCraft *c = &t->crafts[n];
        if (c->kind == TRAFFIC_FISHER)
            c->look = fisher_looks[fishers++ % 2];
        else if (c->kind == TRAFFIC_LEISURE)
            c->look = leisure_looks[leisure++ % 2];
    }
}

// --- gulls -----------------------------------------------------------------------------------

static TrafficFlock *add_flock(
    Traffic *t, AtlasPoint at, int32_t count, uint32_t seed, double radius, double height)
{
    TrafficFlock *flock = &t->flocks[t->flock_count++];
    *flock = (TrafficFlock) { .x = at.x,
        .z = at.z,
        .count = count,
        .seed = seed,
        .radius = radius,
        .height = height,
        .follow = -1 };
    return flock;
}

// Over a fishing harbour, behind its boat, over the start's roofs and at some boathouses.
static void add_gulls(Router *r)
{
    Traffic *t = r->out;
    int32_t fisher = -1, boathouse = -1;
    for (int32_t n = t->craft_count - 1; n >= 0; --n) {
        const TrafficCraft *c = &t->crafts[n];
        if (c->kind == TRAFFIC_FISHER)
            fisher = n;
        if (c->kind == TRAFFIC_LEISURE && plan_of(r, c->target)->role == COAST_BOATHOUSE)
            boathouse = c->target;
    }
    if (fisher >= 0) {
        const Settlement *plan = plan_of(r, t->crafts[fisher].home);
        set_id(add_flock(t, plan->centre, 8, 51011, 24, 9)->id, plan->name, "_gulls", -1);
        TrafficFlock *behind = add_flock(t, plan->centre, 6, 51029, 24, 6);
        set_id(behind->id, "", "fishing_followers", -1);
        behind->follow = fisher;
    }
    const Settlement *start = plan_of(r, 0);
    AtlasPoint roofs = start->centre;
    if (start->house_count) {
        roofs = (AtlasPoint) { 0 };
        for (int32_t n = 0; n < start->house_count; ++n) {
            roofs.x += start->houses[n].rect.x;
            roofs.z += start->houses[n].rect.z;
        }
        roofs.x /= start->house_count;
        roofs.z /= start->house_count;
    }
    set_id(add_flock(t, roofs, 7, 51047, 40, 16)->id, start->name, "_gulls", -1);
    for (int32_t s = 0; s < r->world->settled->count && boathouse < 0; ++s)
        if (plan_of(r, s)->role == COAST_BOATHOUSE)
            boathouse = s;
    if (boathouse >= 0)
        set_id(add_flock(t, plan_of(r, boathouse)->centre, 5, 51061, 26, 9)->id, "",
            "boathouse_gulls", -1);
}

// --- all of it -------------------------------------------------------------------------------

static bool prepare(Router *r)
{
    const World *w = r->world;
    r->body = water_map_body(w->map, 0, 0);
    r->out->berth_count = (int32_t)traffic_berths(w->settled, r->out->berths);
    r->harbour = boat_route_harbour_create(w->chart);
    r->work = malloc(PIECES * sizeof(*r->work));
    const uint8_t *cells = boat_route_chart_lattice(w->chart, ROUTE_ROOM, &r->columns, &r->rows);
    if (!r->harbour || !r->work || !cells || !(r->cells = malloc(cell_count(r))))
        return false;
    memcpy(r->cells, cells, cell_count(r));
    for (int32_t b = 0; b < r->out->berth_count; ++b)
        if (!traffic_berth(r, b)->visitor && !moor(r, b))
            return false;
    return true;
}

static TrafficStatus make(Router *r, const TrafficRound *rounds, size_t round_count)
{
    if (!prepare(r))
        return TRAFFIC_NO_MEMORY;
    plan_all(r);
    if (!r->failed)
        check_hulls(r);
    if (r->failed)
        return TRAFFIC_NO_MEMORY;
    name_craft(r->out);
    traffic_schedule(r);
    if (r->failed)
        return TRAFFIC_NO_MEMORY;
    paint_craft(r->out);
    add_gulls(r);
    return traffic_add_rounds(r, rounds, round_count) ? TRAFFIC_DONE : TRAFFIC_BAD_ROUND;
}

static bool usable(
    const World *w, const WorldBrief *brief, const TrafficRound *rounds, size_t count)
{
    if (!w || !brief || !w->settled || !w->settled->count || !w->map || !w->chart
        || (count && !rounds))
        return false;
    for (size_t n = 0; n < count; ++n) {
        const TrafficRound *r = &rounds[n];
        if (!memchr(r->id, 0, TRAFFIC_ID) || !memchr(r->vessel, 0, TRAFFIC_ID) || r->settlement < 0
            || r->settlement >= w->settled->count || !r->repeat_ticks || !(r->radius > 0)
            || !(r->speed > 0) || r->look.boat < 0 || r->look.boat >= SETTLE_BOATS)
            return false;
    }
    return true;
}

TrafficStatus world_traffic(const World *world, const WorldBrief *brief, const TrafficRound *rounds,
    size_t round_count, Traffic **traffic)
{
    *traffic = NULL;
    if (!usable(world, brief, rounds, round_count))
        return TRAFFIC_BAD_INPUT;
    Router r = { .world = world, .brief = brief, .out = calloc(1, sizeof(Traffic)) };
    if (!r.out)
        return TRAFFIC_NO_MEMORY;
    TrafficStatus status = make(&r, rounds, round_count);
    boat_route_harbour_destroy(r.harbour);
    free(r.work);
    free(r.cells);
    for (int32_t b = 0; b < SETTLE_ALL_BERTHS; ++b)
        free(r.reach[b]);
    for (int n = 0; n < TRAFFIC_CRAFT; ++n)
        free(r.pieces[n]);
    if (status == TRAFFIC_DONE)
        *traffic = r.out;
    else
        free(r.out);
    return status;
}

void traffic_free(Traffic *traffic) { free(traffic); }
