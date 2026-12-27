#include "worldgen/coast_routes.h"

#include "worldgen/coast_parts.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    SNAP = 5, // Cells from a site to clear water.
    ROOM = 160, // Metres from a site to where a boat can turn.
    BEND_CHORD = 4, // Cells, so that the lattice's own steps are no bends.
    BEND_ROOM = 3,
    BEND_MOST = 70, // Degrees without room to turn.
    GROUND_CLEAR = 200, // Metres: where to fish.
    GROUND_FAR = 1000,
    GROUND_RING = 1500,
    EXPOSED = 2000,
    TRIP_MOST = 14000,
    PASSAGES_LEAST = 2,
    ISLANDS_LEAST = 3,
    NEVER = INT32_MAX
};

static const int32_t wanted[COAST_ROLES] = { 2, 3, 1, 15 };

// Shortest ways from one cell. FROM is only set where DISTANCE is.
typedef struct {
    int32_t *distance, *from;
    int32_t hull, start;
    bool ready;
} Flood;

typedef struct {
    const Coast *coast;
    const CoastSites *sites;
    int32_t near[8];
    Flood main[2]; // From the launch, for the 6 m and the 10 m hull.
    Flood side; // For one leg.
    Flood wide[2]; // Widest ways from the 6 m or 10 m start: inside the crop, then anywhere.
    uint8_t *wanted, *done; // Cells a flood must reach, and has passed.
    CoastHeap heap;
    CoastRoutes *out;
    int32_t room; // For cells in OUT.
    bool failed; // No memory.
} Nav;

// What ends a flood early.
typedef enum { UNTIL_WANTED, UNTIL_GROUND } Until;

static const uint8_t *water(const Nav *n, int32_t hull)
{
    return hull == 6 ? n->coast->pass6 : n->coast->pass10;
}

static int32_t need_turn(int32_t hull) { return 30 + hull + 12; }

static double straight_m(const Coast *c, int32_t a, int32_t b)
{
    double dx = a % c->side - b % c->side, dy = a / c->side - b / c->side;
    return sqrt(dx * dx + dy * dy) * c->grid.cell;
}

// The nearest clear cell, the lowest number in the nearest ring, or -1.
static int32_t snap(const Nav *n, int32_t cell, int32_t hull)
{
    const uint8_t *mask = water(n, hull);
    if (mask[cell])
        return cell;
    for (int r = 1; r <= SNAP; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx)
                if (coast_most(abs(dx), abs(dy)) == r && mask[cell + dy * n->coast->side + dx])
                    return cell + dy * n->coast->side + dx;
    return -1;
}

static int32_t snap_or(const Nav *n, int32_t cell, int32_t hull)
{
    int32_t snapped = snap(n, cell, hull);
    return snapped < 0 ? cell : snapped;
}

static int32_t clearest(const Nav *n, int32_t cell, int32_t reach)
{
    int32_t best = -1;
    for (int32_t dy = -reach; dy <= reach; ++dy)
        for (int32_t dx = -reach; dx <= reach; ++dx)
            best = coast_most(best, n->coast->clear_m[cell + dy * n->coast->side + dx]);
    return best;
}

static bool is_ground(const Coast *c, int32_t start, int32_t i)
{
    int32_t low = 1 + c->grid.halo, high = low + c->grid.crop - 1, x = i % c->side, y = i / c->side;
    int32_t edge = coast_least(coast_least(x - low, high - x), coast_least(y - low, high - y));
    return c->clear_m[i] >= GROUND_CLEAR && c->fetch[i] >= EXPOSED / c->grid.cell && edge >= 0
        && edge <= GROUND_RING / c->grid.cell && straight_m(c, start, i) >= (double)GROUND_FAR;
}

static bool begin(Nav *n, Flood *f, int32_t start, int32_t hull)
{
    size_t cells = (size_t)n->coast->cells;
    if (!f->distance)
        f->distance = malloc(cells * sizeof(*f->distance));
    if (!f->from)
        f->from = malloc(cells * sizeof(*f->from));
    n->heap.count = 0;
    if (!f->distance || !f->from || !coast_push(&n->heap, 0, start)) {
        n->failed = true;
        return false;
    }
    memset(n->done, 0, cells);
    f->start = start;
    f->hull = hull;
    f->ready = true;
    return true;
}

// Prefers the middle of the channel. Stops at the last of LEFT wanted cells, or at the first
// fishing ground, which it returns, else -1. Cells next to those passed have a distance too.
static int32_t flood(Nav *n, Flood *f, int32_t start, int32_t hull, Until until, int32_t left)
{
    const Coast *c = n->coast;
    const uint8_t *mask = water(n, hull);
    if (!begin(n, f, start, hull))
        return -1;
    for (int32_t i = 0; i < c->cells; ++i)
        f->distance[i] = NEVER;
    f->distance[start] = 0;
    f->from[start] = -1;
    while (n->heap.count) {
        CoastStep at = coast_pop(&n->heap);
        if (n->done[at.cell])
            continue;
        n->done[at.cell] = 1;
        if (until == UNTIL_GROUND && is_ground(c, start, at.cell))
            return at.cell;
        if (until == UNTIL_WANTED && (left -= n->wanted[at.cell]) <= 0)
            break;
        for (int k = 0; k < 8; ++k) {
            int32_t j = at.cell + n->near[k];
            if (!mask[j] || n->done[j])
                continue;
            int32_t d = (int32_t)at.distance
                + (k < 4 ? 10 : 14) * (16 + 3200 / coast_most(16, c->clear_m[j]));
            if (d >= f->distance[j])
                continue;
            f->distance[j] = d;
            f->from[j] = at.cell;
            if (!coast_push(&n->heap, d, j)) {
                n->failed = true;
                return -1;
            }
        }
    }
    return -1;
}

// The flood that serves every leg of HULL from START: until it has passed all sites.
static const Flood *from_launch(Nav *n, int32_t start, int32_t hull)
{
    Flood *f = &n->main[hull == 10];
    if (f->ready && f->start == start)
        return f;
    int32_t left = 0;
    memset(n->wanted, 0, (size_t)n->coast->cells);
    for (int r = 0; r < COAST_ROLES; ++r) {
        for (int32_t k = 0; k < n->sites[r].count; ++k) {
            int32_t cell = snap(n, n->sites[r].sites[k].approach, hull);
            if (cell >= 0 && cell != start && !n->wanted[cell]) {
                n->wanted[cell] = 1;
                ++left;
            }
        }
    }
    flood(n, f, start, hull, UNTIL_WANTED, left);
    return f;
}

// The ways that keep farthest from land, over any water within INSET cells of the crop's edge.
// DISTANCE holds the least clearance on the way, or -1.
static const Flood *widest(Nav *n, int32_t start, bool outside)
{
    const Coast *c = n->coast;
    Flood *f = &n->wide[outside];
    if (f->ready && f->start == start)
        return f;
    int32_t low = outside ? 1 : 1 + c->grid.halo;
    int32_t high = outside ? c->side - 1 : 1 + c->grid.halo + c->grid.crop;
    if (!begin(n, f, start, 0))
        return f;
    for (int32_t i = 0; i < c->cells; ++i)
        f->distance[i] = -1;
    f->distance[start] = c->clear_m[start];
    f->from[start] = -1;
    n->heap.steps[0].distance = -c->clear_m[start];
    while (n->heap.count) {
        CoastStep at = coast_pop(&n->heap);
        if (n->done[at.cell])
            continue;
        n->done[at.cell] = 1;
        for (int k = 0; k < 8; ++k) {
            int32_t j = at.cell + n->near[k], x = j % c->side, y = j / c->side;
            if (c->kind[j] != COAST_WATER || x < low || x >= high || y < low || y >= high
                || n->done[j])
                continue;
            int32_t clear = coast_least((int32_t)-at.distance, c->clear_m[j]);
            if (clear <= f->distance[j])
                continue;
            f->distance[j] = clear;
            f->from[j] = at.cell;
            if (!coast_push(&n->heap, -clear, j)) {
                n->failed = true;
                return f;
            }
        }
    }
    return f;
}

static bool add_cell(Nav *n, int32_t cell)
{
    CoastRoutes *r = n->out;
    if (r->cell_count == n->room) {
        int32_t room = n->room ? 2 * n->room : 4096;
        int32_t *cells = realloc(r->cells, (size_t)room * sizeof(*cells));
        if (!cells) {
            n->failed = true;
            return false;
        }
        r->cells = cells;
        n->room = room;
    }
    r->cells[r->cell_count++] = cell;
    return true;
}

// Appends the way of F to GOAL, without its first cell if SKIP.
static void add_way(Nav *n, const Flood *f, int32_t goal, bool skip)
{
    int32_t first = n->out->cell_count;
    for (int32_t i = goal; i >= 0; i = f->from[i])
        if ((!skip || f->from[i] >= 0) && !add_cell(n, i))
            return;
    int32_t *cells = n->out->cells;
    for (int32_t a = first, b = n->out->cell_count - 1; a < b; ++a, --b) {
        int32_t swap = cells[a];
        cells[a] = cells[b];
        cells[b] = swap;
    }
}

static double heading(const Coast *c, int32_t a, int32_t b)
{
    return atan2(b / c->side - a / c->side, b % c->side - a % c->side);
}

// Measures the route of LEG, and faults it at the first sharp bend without room to turn.
static void measure(Nav *n, CoastLeg *leg)
{
    const Coast *c = n->coast;
    const int32_t *path = n->out->cells + leg->first;
    int32_t steps = 0, count = leg->count, chords = (count - 1 + BEND_CHORD - 1) / BEND_CHORD;
    for (int32_t i = 1; i < count; ++i) {
        int32_t step = abs(path[i] - path[i - 1]);
        steps += step == 1 || step == c->side ? 10 : 14;
    }
    leg->length_m = steps * c->grid.cell / 10;
    // A trip may end where a chord began: that end is not used twice.
    int32_t last = count - 1;
    if (last % BEND_CHORD && path[last] == path[last / BEND_CHORD * BEND_CHORD])
        --chords;
    for (int32_t i = 1; i < chords; ++i) {
        int32_t a = path[(i - 1) * BEND_CHORD], b = path[i * BEND_CHORD];
        int32_t to = path[coast_least((i + 1) * BEND_CHORD, last)];
        double turn = (heading(c, b, to) - heading(c, a, b)) * (180.0 / 3.14159265358979323846);
        turn = fmod(turn + 180, 360);
        if (turn < 0)
            turn += 360;
        if (fabs(turn - 180) <= (double)BEND_MOST)
            continue;
        ++leg->sharp_bends;
        int32_t clear = clearest(n, b, BEND_ROOM);
        if (clear < need_turn(leg->hull_m) && leg->fault == COAST_LEG_OK) {
            leg->fault = COAST_LEG_SHARP_BEND;
            leg->at = b;
            leg->clear_m = clear;
        }
    }
}

// To two decimals, exact halves to even, as if worked out in decimal.
static double hundredths(double v)
{
    double scaled = v * 100, error = fma(v, 100, -scaled), k = floor(scaled);
    double past = scaled - k - 0.5;
    if (past > 0 || (past == 0 && (error > 0 || (error == 0 && fmod(k, 2) != 0))))
        k += 1;
    return k / 100;
}

static void find_detour(const Coast *c, CoastLeg *leg)
{
    leg->detour
        = hundredths(leg->length_m / fmax(straight_m(c, leg->start, leg->goal), c->grid.cell));
}

static CoastLeg *add_leg(Nav *n, CoastLegKind kind, int32_t role, int32_t hull, int32_t site)
{
    CoastLeg *leg = &n->out->legs[n->out->leg_count++];
    *leg = (CoastLeg) { .kind = kind,
        .role = role,
        .hull_m = hull,
        .site = site,
        .start = -1,
        .goal = -1,
        .at = -1,
        .first = n->out->cell_count };
    return leg;
}

// Why no way leads to the goal.
static void diagnose(Nav *n, CoastLeg *leg)
{
    const Coast *c = n->coast;
    int32_t need = leg->hull_m + 12;
    const Flood *in = widest(n, leg->start, false);
    leg->at = leg->goal;
    if (n->failed)
        return;
    if (in->distance[leg->goal] < 0) {
        const Flood *all = widest(n, leg->start, true);
        if (!n->failed)
            leg->fault = all->distance[leg->goal] >= need ? COAST_LEG_OUTSIDE_CROP : COAST_LEG_POND;
        return;
    }
    if (in->distance[leg->goal] >= need) {
        leg->fault = COAST_LEG_BOUNDARY_STRIP;
        return;
    }
    leg->fault = COAST_LEG_PINCH;
    for (int32_t i = leg->goal; i >= 0; i = in->from[i])
        if (c->clear_m[i] < c->clear_m[leg->at]
            || (c->clear_m[i] == c->clear_m[leg->at] && i < leg->at))
            leg->at = i;
    leg->clear_m = c->clear_m[leg->at];
}

static bool can_turn(const Nav *n, const Flood *f, CoastLeg *leg)
{
    const Coast *c = n->coast;
    int32_t reach = ROOM / c->grid.cell, best = -1;
    for (int32_t dy = -reach; dy <= reach; ++dy) {
        for (int32_t dx = -reach; dx <= reach; ++dx) {
            int32_t j = leg->goal + dy * c->side + dx;
            if (j >= 0 && j < c->cells && f->distance[j] < NEVER)
                best = coast_most(best, c->clear_m[j]);
        }
    }
    if (best >= need_turn(leg->hull_m))
        return true;
    leg->fault = COAST_LEG_NO_TURNING_ROOM;
    leg->at = leg->site;
    leg->clear_m = best;
    return false;
}

static void go_to_site(
    Nav *n, CoastLegKind kind, int32_t role, int32_t hull, int32_t site, int32_t launch)
{
    CoastLeg *leg = add_leg(n, kind, role, hull, site);
    leg->start = snap_or(n, launch, hull);
    leg->goal = snap(n, site, hull);
    if (leg->goal < 0) {
        leg->fault = COAST_LEG_SITE_SHUT;
        leg->at = site;
        leg->clear_m = clearest(n, site, SNAP);
        return;
    }
    const Flood *f = from_launch(n, leg->start, hull);
    if (n->failed)
        return;
    if (f->distance[leg->goal] == NEVER) {
        diagnose(n, leg);
        return;
    }
    add_way(n, f, leg->goal, false);
    if (n->failed)
        return;
    leg->count = n->out->cell_count - leg->first;
    // Boathouses only need clear water.
    leg->turning_room = role == COAST_BOATHOUSE || can_turn(n, f, leg);
    measure(n, leg);
    find_detour(n->coast, leg);
}

static void go_fishing(Nav *n, int32_t harbour)
{
    CoastLeg *leg = add_leg(n, COAST_LEG_GROUND, COAST_FISHING, 10, harbour);
    if (harbour < 0) {
        leg->fault = COAST_LEG_NO_HARBOUR;
        return;
    }
    leg->start = snap(n, harbour, 10);
    if (leg->start < 0) {
        leg->fault = COAST_LEG_SITE_SHUT;
        leg->at = harbour;
        return;
    }
    leg->goal = flood(n, &n->side, leg->start, 10, UNTIL_GROUND, 0);
    if (n->failed)
        return;
    if (leg->goal < 0) {
        leg->fault = COAST_LEG_NO_GROUND;
        leg->at = leg->start;
        return;
    }
    add_way(n, &n->side, leg->goal, false);
    if (n->failed)
        return;
    leg->count = n->out->cell_count - leg->first;
    measure(n, leg);
    find_detour(n->coast, leg);
}

typedef struct {
    int32_t distance, passage;
} Reach;

static int by_distance(const void *a, const void *b)
{
    const Reach *p = a, *q = b;
    if (p->distance != q->distance)
        return p->distance < q->distance ? -1 : 1;
    return p->passage < q->passage ? -1 : 1;
}

// The end of passage P that F reaches first.
static int32_t near_end(const Nav *n, const Flood *f, int32_t p)
{
    const CoastPassage *passage = &n->coast->passages[p];
    int32_t a = n->coast->passage_cells[passage->first];
    int32_t b = n->coast->passage_cells[passage->first + passage->count - 1];
    if (f->distance[a] != f->distance[b])
        return f->distance[a] < f->distance[b] ? a : b;
    return coast_least(a, b);
}

static int32_t count_islands(const Coast *c, const Reach *reach, int32_t count)
{
    int32_t islands = 0;
    for (int32_t k = 0; k < 2 * count; ++k) {
        int32_t bank = c->passages[reach[k / 2].passage].banks[k % 2];
        bool seen = false;
        for (int32_t m = 0; m < k; ++m)
            seen |= c->passages[reach[m / 2].passage].banks[m % 2] == bank;
        islands += !seen;
    }
    return islands;
}

// Goes to the near end of each passage and through it.
static void go_through(Nav *n, CoastLeg *leg, const Flood *f, const Reach *reach, int32_t chosen)
{
    const Coast *c = n->coast;
    for (int32_t k = 0; k < chosen; ++k) {
        const CoastPassage *p = &c->passages[reach[k].passage];
        const int32_t *cells = c->passage_cells + p->first;
        if (k) {
            memset(n->wanted, 0, (size_t)c->cells);
            n->wanted[cells[0]] = n->wanted[cells[p->count - 1]] = 1;
            flood(n, &n->side, n->out->cells[n->out->cell_count - 1], leg->hull_m, UNTIL_WANTED, 1);
            f = &n->side;
            if (n->failed)
                return;
        }
        int32_t near = near_end(n, f, reach[k].passage);
        if (f->distance[near] == NEVER) {
            leg->fault = COAST_LEG_PASSAGES_UNREACHED;
            leg->reached = k;
            n->out->cell_count = leg->first;
            return;
        }
        add_way(n, f, near, k > 0);
        for (int32_t m = 0; m < p->count; ++m)
            if (!add_cell(n, cells[near == cells[0] ? m : p->count - 1 - m]))
                return;
        n->out->trip_passages[leg->passages++] = reach[k].passage;
    }
    leg->count = n->out->cell_count - leg->first;
    measure(n, leg);
    if (leg->length_m > TRIP_MOST)
        leg->fault = COAST_LEG_TOO_LONG;
}

static void go_on_trip(Nav *n, int32_t launch)
{
    const Coast *c = n->coast;
    CoastLeg *leg = add_leg(n, COAST_LEG_TRIP, -1, 6, -1);
    leg->start = snap_or(n, launch, 6);
    Reach *reach = malloc(((size_t)c->passage_count + 1) * sizeof(*reach));
    const Flood *f = from_launch(n, leg->start, 6);
    if (!reach || n->failed) {
        free(reach);
        n->failed = true;
        return;
    }
    for (int32_t p = 0; p < c->passage_count; ++p) {
        int32_t d = f->distance[near_end(n, f, p)];
        if (c->passages[p].separating && d < NEVER)
            reach[leg->reached++] = (Reach) { d, p };
    }
    if (leg->reached)
        qsort(reach, (size_t)leg->reached, sizeof(*reach), by_distance);
    int32_t chosen = 0;
    while (chosen < leg->reached
        && !(chosen >= PASSAGES_LEAST && count_islands(c, reach, chosen) >= ISLANDS_LEAST))
        ++chosen;
    leg->islands = count_islands(c, reach, chosen);
    if (chosen < PASSAGES_LEAST)
        leg->fault = COAST_LEG_PASSAGES_UNREACHED;
    else if (leg->islands < ISLANDS_LEAST)
        leg->fault = COAST_LEG_ONE_ISLAND;
    else
        go_through(n, leg, f, reach, chosen);
    free(reach);
}

static int by_score(const void *a, const void *b)
{
    const CoastSite *p = a, *q = b;
    if (p->score != q->score)
        return p->score > q->score ? -1 : 1;
    return p->approach < q->approach ? -1 : p->approach > q->approach;
}

static void go_everywhere(Nav *n, int32_t launch)
{
    static const struct {
        CoastLegKind kind;
        CoastRole role;
        int32_t hull;
    } calls[3] = { { COAST_LEG_FERRY, COAST_VILLAGE, 10 }, { COAST_LEG_LEISURE, COAST_MARINA, 6 },
        { COAST_LEG_LEISURE, COAST_BOATHOUSE, 6 } };
    for (int k = 0; k < 3; ++k) {
        const CoastSites *sites = &n->sites[calls[k].role];
        for (int32_t m = 0; m < sites->count && !n->failed; ++m)
            if (sites->sites[m].approach != launch)
                go_to_site(n, calls[k].kind, (int32_t)calls[k].role, calls[k].hull,
                    sites->sites[m].approach, launch);
    }
    CoastSites fishing = n->sites[COAST_FISHING];
    int32_t harbour = -1;
    if (fishing.count)
        qsort(fishing.sites, (size_t)fishing.count, sizeof(*fishing.sites), by_score);
    for (int32_t m = 0; m < fishing.count && !n->failed; ++m) {
        int32_t site = fishing.sites[m].approach;
        go_to_site(n, COAST_LEG_FISHING, COAST_FISHING, 10, site, launch);
        if (harbour < 0 && n->out->legs[n->out->leg_count - 1].fault == COAST_LEG_OK)
            harbour = site;
    }
    if (!n->failed)
        go_fishing(n, harbour);
    if (!n->failed)
        go_on_trip(n, launch);
}

static int by_value(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

// Python's sum(), so that a score at a whole number falls the same way.
static double sum(const double *v, int count)
{
    double total = 0, lost = 0;
    for (int k = 0; k < count; ++k) {
        double t = total + v[k];
        lost += fabs(total) >= fabs(v[k]) ? (total - t) + v[k] : (v[k] - t) + total;
        total = t;
    }
    return total + lost;
}

static void judge(CoastRoutes *r)
{
    double detours[COAST_LEGS], shares[COAST_ROLES];
    int32_t count = 0, turning = 0;
    const CoastLeg *ground = &r->legs[r->leg_count - 2], *trip = &r->legs[r->leg_count - 1];
    r->ok = trip->fault == COAST_LEG_OK && ground->fault == COAST_LEG_OK;
    if (r->launch_role >= 0)
        r->reached[r->launch_role] = 1;
    for (int32_t k = 0; k < r->leg_count; ++k) {
        const CoastLeg *leg = &r->legs[k];
        turning += leg->turning_room;
        if (leg->fault != COAST_LEG_OK || leg == trip)
            continue;
        detours[count++] = leg->detour;
        if (leg != ground)
            ++r->reached[leg->role];
    }
    if (count) {
        qsort(detours, (size_t)count, sizeof(*detours), by_value);
        r->median_detour = detours[count / 2];
    }
    for (int k = 0; k < COAST_ROLES; ++k) {
        r->ok &= r->reached[k] >= wanted[k];
        shares[k] = coast_least(r->reached[k], wanted[k]) / (double)wanted[k];
    }
    r->score = (r->ok ? 1000 : 0) + (trip->fault == COAST_LEG_OK ? 500 : 0)
        + (ground->fault == COAST_LEG_OK ? 200 : 0)
        + (int32_t)(300 * (sum(shares, COAST_ROLES) / (double)COAST_ROLES))
        + coast_most(0, 200 - (int32_t)(50 * r->median_detour)) + coast_least(turning, 20);
}

static int32_t role_of(const CoastSites *sites, int32_t cell)
{
    for (int32_t role = COAST_VILLAGE; role <= COAST_MARINA; ++role)
        for (int32_t k = 0; k < sites[role].count; ++k)
            if (sites[role].sites[k].approach == cell)
                return role;
    return -1;
}

static int32_t list_launches(const CoastSites *sites, int32_t first, int32_t tries, int32_t *out)
{
    int32_t count = 0;
    if (first >= 0)
        out[count++] = first;
    for (int role = COAST_VILLAGE; role <= COAST_MARINA; ++role) {
        for (int32_t k = 0; k < sites[role].count && count < tries; ++k) {
            bool seen = false;
            for (int32_t m = 0; m < count; ++m)
                seen |= out[m] == sites[role].sites[k].approach;
            if (!seen)
                out[count++] = sites[role].sites[k].approach;
        }
    }
    return count;
}

static bool prepare(Nav *n, int32_t launch)
{
    CoastRoutes *r = n->out;
    *r = (CoastRoutes) { .launch = launch, .launch_role = role_of(n->sites, launch) };
    r->legs = malloc(COAST_LEGS * sizeof(*r->legs));
    r->trip_passages = malloc(((size_t)n->coast->passage_count + 1) * sizeof(*r->trip_passages));
    n->room = 0;
    for (int k = 0; k < 2; ++k)
        n->main[k].ready = n->wide[k].ready = false;
    return r->legs && r->trip_passages;
}

static bool valid(const Coast *c, const CoastSites *sites, int32_t launch, int32_t tries)
{
    int32_t cells = coast_cells(c->grid), low = c->grid.halo, high = low + c->grid.crop + 1;
    if (!cells || c->cells != cells || !c->clear_m || !c->pass6 || launch < -1 || launch >= cells
        || tries < 1 || tries > COAST_LAUNCHES)
        return false;
    for (int r = -1; r < COAST_ROLES; ++r) {
        if (r >= 0 && (sites[r].count < 0 || sites[r].count > COAST_SITES))
            return false;
        // One cell round the crop is within every look below.
        for (int32_t k = 0; k < (r < 0 ? launch >= 0 : sites[r].count); ++k) {
            int32_t cell = r < 0 ? launch : sites[r].sites[k].approach;
            if (cell < 0 || cell >= cells || cell % c->side < low || cell % c->side > high
                || cell / c->side < low || cell / c->side > high)
                return false;
        }
    }
    return true;
}

CoastStatus coast_routes(const Coast *c, const CoastSites sites[COAST_ROLES], int32_t launch,
    int32_t tries, CoastRoutes *routes)
{
    *routes = (CoastRoutes) { 0 };
    sites = sites ? sites : c->roles;
    launch = launch < 0 ? c->journey.launch : launch;
    if (!valid(c, sites, launch, tries))
        return COAST_BAD_INPUT;
    int32_t side = c->side, launches[COAST_LAUNCHES];
    int32_t count = list_launches(sites, launch, tries, launches);
    CoastRoutes trial;
    Nav n = { .coast = c,
        .sites = sites,
        .out = &trial,
        .near = { 1, -1, side, -side, side + 1, side - 1, 1 - side, -side - 1 } };
    n.wanted = malloc((size_t)c->cells);
    n.done = malloc((size_t)c->cells);
    n.failed = !n.wanted || !n.done;
    for (int32_t k = 0; k < count && !n.failed && !routes->ok; ++k) {
        n.failed = !prepare(&n, launches[k]);
        if (!n.failed)
            go_everywhere(&n, launches[k]);
        if (!n.failed)
            judge(&trial);
        if (!n.failed
            && (!routes->legs || trial.score > routes->score
                || (trial.score == routes->score && trial.launch < routes->launch))) {
            CoastRoutes worse = *routes;
            *routes = trial;
            trial = worse;
        }
        coast_routes_free(&trial);
    }
    for (int k = 0; k < 2; ++k) {
        free(n.main[k].distance);
        free(n.main[k].from);
        free(n.wide[k].distance);
        free(n.wide[k].from);
    }
    free(n.side.distance);
    free(n.side.from);
    free(n.wanted);
    free(n.done);
    free(n.heap.steps);
    if (n.failed)
        coast_routes_free(routes);
    routes->tried = n.failed ? 0 : count;
    return n.failed ? COAST_NO_MEMORY : COAST_DONE;
}

void coast_routes_free(CoastRoutes *r)
{
    free(r->legs);
    free(r->cells);
    free(r->trip_passages);
    *r = (CoastRoutes) { 0 };
}
