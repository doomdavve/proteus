#include "worldgen/coast_parts.h"

#include <stdlib.h>
#include <string.h>

enum {
    SLOPE_GENTLE = 20, // Percent: boathouse shores.
    SLOPE_SHELF = 33, // Rock that a village can stand on.
    SHELF_REACH = 150, // Metres from the water.
    SHELF_AREA = 20000, // Square metres.
    EXPOSED = 2000, // Metres of open water that a fishing boat must reach.
    TURN = 30 + 6 + 12, // Clearance to turn round in.
    WATERS = 2000, // Cells of water that are no pond.
    WINDOW = 48 // Cells round a shore cell where its water may be.
};

// How quiet the water in front must be, how far apart sites of a role lie, and how many are kept.
typedef struct {
    int32_t fetch_m, enclosed, apart_m, most, need;
} Role;

static const Role roles[COAST_ROLES] = {
    [COAST_VILLAGE] = { 600, 6, 450, 8, 2 },
    [COAST_MARINA] = { 500, 6, 256, 12, 3 },
    [COAST_FISHING] = { 800, 5, 256, 4, 1 },
    [COAST_BOATHOUSE] = { 0, 9, 96, 30, 15 },
};

typedef struct {
    int32_t score, cell;
} Offer;

typedef struct {
    int32_t x, y;
} Spot;

typedef struct {
    Coast *coast;
    const CoastGroups *open6, *open10;
    int32_t *approach; // Per shore cell: the water in front, or -1.
    uint8_t *front, *village, *marina, *fishing, *gentle, *shelf, *turn;
    CoastSums fronts, villages, marinas, fishings, gentles, shelves, turns;
    int32_t window[WINDOW];
    int32_t low, high; // Rows and columns where a site may be.
    Offer *offers;
    int32_t count;
    Spot *spaced;
} Survey;

// Percent, from the heights on either side.
static int32_t slope(const Coast *c, int32_t i)
{
    int32_t gx = abs(c->height[i + 1] - c->height[i - 1]);
    int32_t gy = abs(c->height[i + c->side] - c->height[i - c->side]);
    int64_t s = (int64_t)coast_most(gx, gy) * 100 / (2 * c->grid.cell * 1000);
    return s < 255 ? (int32_t)s : 255;
}

static bool quiet(const Coast *c, CoastRole role, int32_t i)
{
    return c->fetch[i] <= roles[role].fetch_m / c->grid.cell
        && c->enclosed[i] >= roles[role].enclosed;
}

static bool wide_water(const Survey *s, int32_t i)
{
    int32_t body = s->coast->open[i];
    return body && (s->open6->size[body] >= WATERS || (body == 1 && s->open6->size[1] < WATERS));
}

// The nearest wide water, ring by ring, and what the shore cell I offers there.
static void survey_shore(Survey *s, const uint8_t *exposed, int32_t i)
{
    const Coast *c = s->coast;
    int32_t at = -1;
    for (int n = 0; n < WINDOW && at < 0; ++n)
        if (wide_water(s, i + s->window[n]))
            at = i + s->window[n];
    if (at < 0)
        return;
    s->approach[i] = at;
    s->front[i] = 1;
    s->village[i] = quiet(c, COAST_VILLAGE, at);
    s->marina[i] = quiet(c, COAST_MARINA, at);
    s->gentle[i] = slope(c, i) <= SLOPE_GENTLE;
    if (!quiet(c, COAST_FISHING, at))
        return;
    for (int n = 0; n < WINDOW && !s->fishing[i]; ++n)
        s->fishing[i] = exposed[s->open10->label[i + s->window[n]]];
}

static bool survey(Survey *s, const int32_t *depth_m)
{
    const Coast *c = s->coast;
    int32_t side = c->side, first = 1 + c->grid.halo, end = first + c->grid.crop;
    uint8_t *exposed = calloc((size_t)s->open10->count + 1, 1); // Waters that reach the open sea.
    if (!exposed)
        return false;
    for (int32_t i = 0; i < c->cells; ++i) {
        if (c->pass10[i] && c->fetch[i] >= EXPOSED / c->grid.cell)
            exposed[s->open10->label[i]] = 1;
        s->turn[i] = c->clear_m[i] >= TURN && wide_water(s, i);
    }
    exposed[0] = 0;
    int n = 0;
    for (int r = 1; r <= 3; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx)
                if (coast_most(abs(dx), abs(dy)) == r)
                    s->window[n++] = dy * side + dx;
    for (int32_t y = first; y < end; ++y) {
        for (int32_t x = first; x < end; ++x) {
            int32_t i = y * side + x;
            if (c->kind[i] != COAST_LAND)
                continue;
            s->shelf[i] = depth_m[i] <= SHELF_REACH && slope(c, i) <= SLOPE_SHELF;
            if (c->kind[i + 1] == COAST_WATER || c->kind[i - 1] == COAST_WATER
                || c->kind[i + side] == COAST_WATER || c->kind[i - side] == COAST_WATER)
                survey_shore(s, exposed, i);
        }
    }
    free(exposed);
    return coast_sums(side, s->front, &s->fronts) && coast_sums(side, s->village, &s->villages)
        && coast_sums(side, s->marina, &s->marinas) && coast_sums(side, s->fishing, &s->fishings)
        && coast_sums(side, s->gentle, &s->gentles) && coast_sums(side, s->shelf, &s->shelves)
        && coast_sums(side, s->turn, &s->turns);
}

// The score of a site of ROLE at a cell, or 0.
static int32_t rate(const Survey *s, CoastRole role, int32_t x, int32_t y)
{
    const Coast *c = s->coast;
    int32_t i = y * c->side + x, cell = c->grid.cell;
    if (role == COAST_MARINA) {
        if (!s->turn[i] || !quiet(c, COAST_MARINA, i))
            return 0;
        int32_t pier = coast_box(&s->marinas, x, y, 9);
        return pier >= coast_in_cells(120, cell) ? pier * 4 + coast_least(c->clear_m[i], 120) / 8
                                                 : 0;
    }
    if (s->approach[i] < 0)
        return 0;
    if (role == COAST_BOATHOUSE) {
        int32_t shore = s->gentle[i] ? coast_box(&s->gentles, x, y, 2) : 0;
        return shore >= coast_in_cells(30, cell) ? shore : 0;
    }
    if (role == COAST_FISHING) {
        int32_t quay = coast_box(&s->fishings, x, y, 3);
        if (quay < coast_in_cells(80, cell) || !coast_box(&s->turns, x, y, 8))
            return 0;
        return quay * 4 + coast_box(&s->fronts, x, y, 4);
    }
    int32_t need = coast_in_cells(150, cell), quay = coast_box(&s->villages, x, y, need / 2 + 2);
    if (quay < need)
        return 0;
    int32_t shelf = coast_box(&s->shelves, x, y, 16);
    if (shelf < coast_in_cells(SHELF_AREA, cell * cell) || !coast_box(&s->turns, x, y, 10))
        return 0;
    return quay * 4 + shelf;
}

static int by_score(const void *a, const void *b)
{
    const Offer *p = a, *q = b;
    if (p->score != q->score)
        return p->score > q->score ? -1 : 1;
    return p->cell < q->cell ? -1 : 1;
}

static bool apart(int32_t x, int32_t y, int32_t x2, int32_t y2, int32_t least)
{
    return abs(x - x2) >= least || abs(y - y2) >= least;
}

static bool has_room(const Survey *s, CoastRole role, int32_t x, int32_t y)
{
    const Coast *c = s->coast;
    int32_t cross = coast_in_cells(role == COAST_BOATHOUSE ? 64 : 192, c->grid.cell);
    int32_t own = coast_in_cells(roles[role].apart_m, c->grid.cell);
    for (int r = 0; r < COAST_ROLES; ++r)
        for (int32_t n = 0; r != (int)role && n < c->roles[r].count; ++n)
            if (!apart(x, y, c->roles[r].sites[n].x, c->roles[r].sites[n].y, cross))
                return false;
    for (int32_t n = 0; n < c->roles[role].separated; ++n)
        if (!apart(x, y, s->spaced[n].x, s->spaced[n].y, own))
            return false;
    return true;
}

// Best first. Places past the most still show how much room the coast has.
static void choose(Survey *s, CoastRole role)
{
    Coast *c = s->coast;
    CoastSites *sites = &c->roles[role];
    s->count = 0;
    for (int32_t y = s->low; y < s->high; ++y) {
        for (int32_t x = s->low; x < s->high; ++x) {
            int32_t score = rate(s, role, x, y);
            if (score)
                s->offers[s->count++] = (Offer) { score, y * c->side + x };
        }
    }
    if (s->count)
        qsort(s->offers, (size_t)s->count, sizeof(*s->offers), by_score);
    sites->candidates = s->count;
    for (int32_t n = 0; n < s->count; ++n) {
        Offer o = s->offers[n];
        int32_t x = o.cell % c->side, y = o.cell / c->side;
        if (!has_room(s, role, x, y))
            continue;
        s->spaced[sites->separated++] = (Spot) { x, y };
        if (sites->count < roles[role].most)
            sites->sites[sites->count++] = (CoastSite) { x, y, o.score,
                s->approach[o.cell] >= 0 ? s->approach[o.cell] : o.cell };
    }
}

bool coast_find_sites(
    Coast *c, const int32_t *depth_m, const CoastGroups *open6, const CoastGroups *open10)
{
    static const CoastRole order[COAST_ROLES]
        = { COAST_VILLAGE, COAST_FISHING, COAST_MARINA, COAST_BOATHOUSE };
    size_t cells = (size_t)c->cells;
    int32_t margin = coast_in_cells(COAST_BOUNDARY, c->grid.cell) + 1;
    Survey s = { .coast = c, .open6 = open6, .open10 = open10 };
    s.low = 1 + c->grid.halo + margin;
    s.high = 1 + c->grid.halo + c->grid.crop - margin;
    uint8_t *marks = calloc(7, cells);
    s.approach = malloc(cells * sizeof(*s.approach));
    s.offers = malloc(cells * sizeof(*s.offers));
    s.spaced = malloc(cells * sizeof(*s.spaced));
    bool ok = marks && s.approach && s.offers && s.spaced;
    if (ok) {
        memset(s.approach, 0xff, cells * sizeof(*s.approach));
        uint8_t **const each[7]
            = { &s.front, &s.village, &s.marina, &s.fishing, &s.gentle, &s.shelf, &s.turn };
        for (int n = 0; n < 7; ++n)
            *each[n] = marks + (size_t)n * cells;
        ok = survey(&s, depth_m);
    }
    c->capacity_ok = ok;
    for (int n = 0; ok && n < COAST_ROLES; ++n) {
        choose(&s, order[n]);
        c->capacity_ok &= c->roles[order[n]].separated >= roles[order[n]].need;
    }
    free(marks);
    free(s.approach);
    free(s.offers);
    free(s.spaced);
    CoastSums *const sums[7]
        = { &s.fronts, &s.villages, &s.marinas, &s.fishings, &s.gentles, &s.shelves, &s.turns };
    for (int n = 0; n < 7; ++n)
        free(sums[n]->sum);
    return ok;
}
