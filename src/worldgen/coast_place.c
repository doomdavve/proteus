#include "worldgen/coast_place.h"

#include "worldgen/coast_parts.h"

#include <stdlib.h>
#include <string.h>

enum { RUN_LEAST = 160, RUN_LOOK = 60 }; // Metres wanted, cells looked at.

typedef struct {
    int32_t role, site;
} Berth;

typedef struct {
    const Coast *coast;
    int32_t low, high; // The crop's rows and columns, both included.
    int32_t *height, *clear_m; // Turned.
    int32_t *label, *size, *stack; // Joined water, numbered from 1.
    int32_t count, largest;
} Turned;

static int32_t turn_cell(int32_t cell, int32_t side, int32_t turns)
{
    int32_t x = cell % side, y = cell / side;
    for (int n = 0; n < turns; ++n) {
        int32_t old = x;
        x = side - 1 - y;
        y = old;
    }
    return y * side + x;
}

static void join(Turned *t, int32_t start)
{
    int32_t side = t->coast->side, waiting = 0;
    const int32_t near[6] = { 1, -1, side, -side, side + 1, -side - 1 };
    int32_t number = ++t->count;
    t->size[number] = 0;
    t->label[start] = number;
    t->stack[waiting++] = start;
    while (waiting) {
        int32_t i = t->stack[--waiting];
        ++t->size[number];
        for (int n = 0; n < 6; ++n) {
            int32_t j = i + near[n], x = j % side, y = j / side;
            if (x < t->low || x > t->high || y < t->low || y > t->high || t->height[j] > 0
                || t->label[j])
                continue;
            t->label[j] = number;
            t->stack[waiting++] = j;
        }
    }
    t->largest = coast_most(t->largest, t->size[number]);
}

static void turn(Turned *t, int32_t turns)
{
    const Coast *c = t->coast;
    for (int32_t i = 0; i < c->cells; ++i) {
        int32_t j = turn_cell(i, c->side, turns);
        t->height[j] = c->height[i];
        t->clear_m[j] = c->clear_m[i];
    }
    memset(t->label, 0, (size_t)c->cells * sizeof(*t->label));
    t->count = t->largest = 0;
    for (int32_t y = t->low; y <= t->high; ++y)
        for (int32_t x = t->low; x <= t->high; ++x)
            if (!t->label[y * c->side + x] && t->height[y * c->side + x] <= 0)
                join(t, y * c->side + x);
}

// Clear cells ahead of a spawn at CELL, or -1 if no boat should start there.
static int32_t clear_run(const Turned *t, int32_t cell)
{
    int32_t side = t->coast->side, n = 0;
    if (t->clear_m[cell] < COAST_HULL6 || !t->label[cell] || t->size[t->label[cell]] < t->largest)
        return -1;
    while (n < RUN_LOOK && cell / side + n + 1 < side
        && t->clear_m[cell + (n + 1) * side] >= COAST_HULL6)
        ++n;
    return n;
}

// The journey's own harbour first, then villages, then marinas.
static int list_berths(const Coast *c, Berth *out)
{
    int count = 0;
    for (int pass = 0; pass < 2; ++pass)
        for (int32_t role = COAST_VILLAGE; role <= COAST_MARINA; ++role)
            for (int32_t n = 0; n < c->roles[role].count; ++n)
                if ((c->roles[role].sites[n].approach == c->journey.launch) == !pass)
                    out[count++] = (Berth) { role, n };
    return count;
}

// The turn with the longest run before the first harbour that has one long enough. Each turn is
// worked out once: BERTHS x 4 runs, then the choice.
static void choose(Turned *t, CoastPlace *p)
{
    const Coast *c = t->coast;
    Berth berths[2 * COAST_SITES];
    int32_t runs[2 * COAST_SITES][4];
    int count = list_berths(c, berths);
    for (int32_t turns = 0; turns < 4; ++turns) {
        turn(t, turns);
        for (int n = 0; n < count; ++n) {
            int32_t cell = c->roles[berths[n].role].sites[berths[n].site].approach;
            runs[n][turns] = clear_run(t, turn_cell(cell, c->side, turns));
        }
    }
    p->spawn = -1;
    for (int n = 0; n < count && p->spawn < 0; ++n) {
        for (int32_t turns = 0; turns < 4; ++turns) {
            int32_t run = runs[n][turns];
            if (run < RUN_LEAST / c->grid.cell || (p->spawn >= 0 && run <= p->run))
                continue;
            p->run = run;
            p->turns = turns;
            p->role = berths[n].role;
            p->site = berths[n].site;
            p->spawn = turn_cell(c->roles[p->role].sites[p->site].approach, c->side, turns);
        }
    }
}

static void finish(Turned *t, CoastPlace *p)
{
    const Coast *c = t->coast;
    turn(t, p->turns);
    for (int32_t i = 0; i < c->cells; ++i)
        p->reachable[i] = t->label[i] == t->label[p->spawn];
    p->reachable_count = t->size[t->label[p->spawn]];
    memcpy(p->roles, c->roles, sizeof(p->roles));
    for (int r = 0; r < COAST_ROLES; ++r) {
        for (int32_t n = 0; n < p->roles[r].count; ++n) {
            CoastSite *s = &p->roles[r].sites[n];
            int32_t cell = turn_cell(s->y * c->side + s->x, c->side, p->turns);
            s->x = cell % c->side;
            s->y = cell / c->side;
            s->approach = turn_cell(s->approach, c->side, p->turns);
        }
    }
}

CoastStatus coast_place(const Coast *c, CoastPlace *p)
{
    *p = (CoastPlace) { 0 };
    if (!c || !coast_cells(c->grid) || !c->height || !c->clear_m)
        return COAST_BAD_INPUT;
    size_t cells = (size_t)c->cells;
    Turned t = { .coast = c, .low = 1 + c->grid.halo, .high = c->grid.halo + c->grid.crop };
    *p = (CoastPlace) { .grid = c->grid, .side = c->side, .cells = c->cells };
    t.height = p->height = malloc(cells * sizeof(*p->height));
    t.clear_m = p->clear_m = malloc(cells * sizeof(*p->clear_m));
    p->reachable = malloc(cells);
    t.label = malloc(cells * sizeof(*t.label));
    t.size = malloc((cells + 1) * sizeof(*t.size));
    t.stack = malloc(cells * sizeof(*t.stack));
    bool ok = p->height && p->clear_m && p->reachable && t.label && t.size && t.stack;
    if (ok) {
        choose(&t, p);
        if (p->spawn >= 0)
            finish(&t, p);
    }
    free(t.label);
    free(t.size);
    free(t.stack);
    if (!ok || p->spawn < 0)
        coast_place_free(p);
    if (ok && !p->height)
        p->spawn = -1;
    return ok ? COAST_DONE : COAST_NO_MEMORY;
}

void coast_place_free(CoastPlace *p)
{
    free(p->height);
    free(p->clear_m);
    free(p->reachable);
    *p = (CoastPlace) { 0 };
}
