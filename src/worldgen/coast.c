#include "worldgen/coast_parts.h"

#include "worldgen/terrain_atlas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    ISLANDS_LEAST = 3,
    ISLAND_AREA = 250000,
    ISLAND_BREADTH = 300,
    PASSAGES_LEAST = 2,
    FETCH_MOST = 3000,
    ENCLOSED = 400, // Metres within which land closes a direction.
    BODY = 50, // Cells of water worth counting.
    TRACKS = 4, // Passages before parallel ones count against a coast.
    VARIANTS = 3
};

typedef struct {
    int32_t distance, passage, cell;
} Target;

static int by_distance(const void *a, const void *b)
{
    const Target *p = a, *q = b;
    if (p->distance != q->distance)
        return p->distance < q->distance ? -1 : 1;
    return p->passage < q->passage ? -1 : 1;
}

static bool reached(const CoastPassage *p, int32_t component)
{
    return p->separating && p->component == component;
}

// Passages between islands from one body of water, and the islands they touch.
static void proof(
    const Coast *c, int32_t component, uint8_t *touched, int32_t *passages, int32_t *islands)
{
    *passages = *islands = 0;
    memset(touched, 0, (size_t)c->island_count + 1);
    for (int32_t n = 0; n < c->passage_count; ++n) {
        const CoastPassage *p = &c->passages[n];
        if (!reached(p, component))
            continue;
        ++*passages;
        for (int k = 0; k < 2; ++k) {
            *islands += !touched[p->banks[k]];
            touched[p->banks[k]] = 1;
        }
    }
}

// The first village or marina with a journey, else the first of all.
static void choose_launch(Coast *c, uint8_t *touched)
{
    static const CoastRole order[2] = { COAST_VILLAGE, COAST_MARINA };
    CoastJourney *j = &c->journey;
    for (int r = 0; r < 2; ++r) {
        const CoastSites *sites = &c->roles[order[r]];
        for (int32_t n = 0; n < sites->count; ++n) {
            int32_t cell = sites->sites[n].approach, passages, islands;
            if (j->launch < 0) {
                j->launch = cell;
                j->role = (int32_t)order[r];
            }
            if (!c->open[cell])
                continue;
            proof(c, c->open[cell], touched, &passages, &islands);
            if (passages >= PASSAGES_LEAST && islands >= ISLANDS_LEAST) {
                j->launch = cell;
                j->role = (int32_t)order[r];
                return;
            }
        }
    }
}

static bool grid_like(const Coast *c)
{
    int32_t count = 0, straight = 0, most = 0;
    double sum = 0, squares = 0;
    for (int32_t n = 0; n < c->passage_count; ++n) {
        const CoastPassage *p = &c->passages[n];
        if (!reached(p, c->journey.component))
            continue;
        int32_t alike = 0;
        for (int32_t m = 0; m < c->passage_count; ++m) {
            int32_t turn = abs(c->passages[m].angle_deg - p->angle_deg);
            alike += reached(&c->passages[m], c->journey.component)
                && coast_least(turn, 180 - turn) <= 10;
        }
        most = coast_most(most, alike);
        ++count;
        sum += p->width_m;
        straight += rint(p->straightness * 1000) >= 970;
    }
    if (count < TRACKS)
        return false;
    double mean = sum / count;
    for (int32_t n = 0; n < c->passage_count; ++n)
        if (reached(&c->passages[n], c->journey.component))
            squares += (c->passages[n].width_m - mean) * (c->passages[n].width_m - mean);
    return (double)most / count >= 0.85 && sqrt(squares / count) / mean <= 0.25
        && (double)straight / count >= 0.85;
}

// The way from the launch, in deep water where it can, to the nearest passages that make a journey.
static bool find_path(Coast *c, uint8_t *touched)
{
    int32_t side = c->side, count = 0, islands = 0;
    const int32_t near[8] = { 1, -1, side, -side, side + 1, side - 1, -side + 1, -side - 1 };
    int32_t *distance = malloc((size_t)c->cells * sizeof(*distance));
    int32_t *from = malloc((size_t)c->cells * sizeof(*from));
    uint8_t *seen = calloc((size_t)c->cells, 1);
    Target *targets = malloc((size_t)c->passage_count * sizeof(*targets));
    c->path = malloc((size_t)c->cells * sizeof(*c->path));
    CoastHeap heap = { 0 };
    bool ok = distance && from && seen && targets && c->path;
    for (int32_t i = 0; ok && i < c->cells; ++i)
        distance[i] = INT32_MAX;
    if (ok) {
        distance[c->journey.launch] = 0;
        from[c->journey.launch] = -1;
        ok = coast_push(&heap, 0, c->journey.launch);
    }
    while (ok && heap.count) {
        CoastStep at = coast_pop(&heap);
        if (at.distance > distance[at.cell])
            continue;
        for (int n = 0; ok && n < 8; ++n) {
            int32_t k = at.cell + near[n];
            if (!c->pass6[k])
                continue;
            int32_t d = (int32_t)at.distance
                + (n < 4 ? 10 : 14) * (8 + 2400 / coast_most(c->clear_m[k], 8));
            if (d < distance[k]) {
                distance[k] = d;
                from[k] = at.cell;
                ok = coast_push(&heap, d, k);
            }
        }
    }
    for (int32_t n = 0; ok && n < c->passage_count; ++n) {
        const CoastPassage *p = &c->passages[n];
        if (!reached(p, c->journey.component))
            continue;
        Target t = { INT32_MAX, n, INT32_MAX };
        for (int32_t k = 0; k < p->count; ++k) {
            int32_t cell = c->passage_cells[p->first + k];
            if (distance[cell] < t.distance || (distance[cell] == t.distance && cell < t.cell)) {
                t.distance = distance[cell];
                t.cell = cell;
            }
        }
        if (t.distance < INT32_MAX)
            targets[count++] = t;
    }
    if (ok) {
        if (count)
            qsort(targets, (size_t)count, sizeof(*targets), by_distance);
        memset(touched, 0, (size_t)c->island_count + 1);
    }
    for (int32_t n = 0; ok && n < count; ++n) {
        for (int32_t k = targets[n].cell; k >= 0 && !seen[k]; k = from[k]) {
            seen[k] = 1;
            c->path[c->path_count++] = k;
        }
        for (int k = 0; k < 2; ++k) {
            int32_t bank = c->passages[targets[n].passage].banks[k];
            islands += !touched[bank];
            touched[bank] = 1;
        }
        if (n + 1 >= PASSAGES_LEAST && islands >= ISLANDS_LEAST)
            break;
    }
    free(distance);
    free(from);
    free(seen);
    free(targets);
    free(heap.steps);
    return ok;
}

bool coast_find_journey(Coast *c, int32_t launch)
{
    CoastJourney *j = &c->journey;
    *j = (CoastJourney) { .role = -1, .launch = launch };
    uint8_t *touched = malloc((size_t)c->island_count + 1);
    if (!touched)
        return false;
    if (launch < 0)
        choose_launch(c, touched);
    bool ok = true;
    if (j->launch < 0) {
        j->fault = COAST_JOURNEY_NO_LAUNCH;
    } else {
        j->component = c->open[j->launch];
        proof(c, j->component, touched, &j->passages, &j->islands);
        j->fault = !j->component           ? COAST_JOURNEY_LAUNCH_SHUT
            : j->passages < PASSAGES_LEAST ? COAST_JOURNEY_FEW_PASSAGES
            : j->islands < ISLANDS_LEAST   ? COAST_JOURNEY_FEW_ISLANDS
                                           : COAST_JOURNEY_OK;
        j->grid_like = grid_like(c);
        if (j->fault == COAST_JOURNEY_OK)
            ok = find_path(c, touched);
    }
    c->journey_ok = j->fault == COAST_JOURNEY_OK && !j->grid_like;
    free(touched);
    return ok;
}

// Islands by size, from their cells and depths.
static bool find_islands(Coast *c, const int32_t *depth_m, const CoastGroups *lands)
{
    int32_t side = c->side, n = side - 2, first = 1 + c->grid.halo, end = first + c->grid.crop;
    int32_t least = coast_in_cells(ISLAND_AREA, c->grid.cell * c->grid.cell), good = 0;
    c->island_count = lands->count;
    c->islands = calloc((size_t)lands->count + 1, sizeof(*c->islands));
    if (!c->islands)
        return false;
    for (int32_t i = 0; i < c->cells; ++i) {
        if (!c->land[i])
            continue;
        CoastIsland *island = &c->islands[c->land[i] - 1];
        int32_t x = i % side, y = i / side;
        island->breadth_m = coast_most(island->breadth_m, 2 * depth_m[i]);
        island->crop_cells += x >= first && x < end && y >= first && y < end;
        island->halo |= x == 1 || y == 1 || x == n || y == n;
    }
    for (int32_t k = 0; k < lands->count; ++k) {
        CoastIsland *island = &c->islands[k];
        island->cells = lands->size[k + 1];
        island->substantial = island->cells >= least && island->breadth_m >= ISLAND_BREADTH
            && !island->halo && island->crop_cells >= least;
        good += island->substantial;
    }
    c->islands_ok = good >= ISLANDS_LEAST;
    return true;
}

// Runs over water to land in eight directions. The border counts as open sea.
static bool find_fetch(Coast *c, int32_t *total)
{
    int32_t most = FETCH_MOST / c->grid.cell, near = ENCLOSED / c->grid.cell, side = c->side;
    const int32_t steps[8] = { 1, -1, side, -side, side + 1, -side - 1, side - 1, 1 - side };
    int32_t *run = malloc((size_t)c->cells * sizeof(*run));
    if (!run)
        return false;
    for (int n = 0; n < 8; ++n) {
        for (int32_t k = 0; k < c->cells; ++k) {
            int32_t i = steps[n] > 0 ? k : c->cells - 1 - k;
            run[i] = c->kind[i] == COAST_LAND ? 0
                : c->kind[i] == COAST_WATER   ? coast_least(most, run[i - steps[n]] + 1)
                                              : most;
            total[i] += run[i];
            c->fetch[i] = coast_most(c->fetch[i], run[i]);
            c->enclosed[i] = (uint8_t)(c->enclosed[i] + (run[i] <= near));
        }
    }
    free(run);
    return true;
}

static int by_value(const void *a, const void *b)
{
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return (x > y) - (x < y);
}

// Where a hull with its margin fits, BOUNDARY metres inside the crop.
static void find_open(Coast *c, int32_t boundary_m)
{
    int32_t inset = boundary_m > 0 ? coast_in_cells(boundary_m, c->grid.cell) : 0;
    int32_t low = 1 + c->grid.halo + inset, high = 1 + c->grid.halo + c->grid.crop - inset;
    for (int32_t y = low; y < high; ++y) {
        for (int32_t x = low; x < high; ++x) {
            int32_t i = y * c->side + x;
            if (c->kind[i] != COAST_WATER)
                continue;
            c->pass6[i] = c->clear_m[i] >= COAST_HULL6;
            c->pass10[i] = c->clear_m[i] >= COAST_HULL10;
        }
    }
}

static bool allocate(Coast *c)
{
    size_t n = (size_t)c->cells;
    c->height = malloc(n * sizeof(*c->height));
    c->kind = malloc(n);
    c->clear_m = malloc(n * sizeof(*c->clear_m));
    c->pass6 = calloc(n, 1);
    c->pass10 = calloc(n, 1);
    c->fetch = calloc(n, sizeof(*c->fetch));
    c->enclosed = calloc(n, 1);
    return c->height && c->kind && c->clear_m && c->pass6 && c->pass10 && c->fetch && c->enclosed;
}

static bool analyse(Coast *c, int32_t launch, int32_t boundary_m)
{
    size_t cells = (size_t)c->cells;
    CoastGroups lands = { 0 }, waters = { 0 }, open6 = { 0 }, open10 = { 0 };
    uint8_t *mark = malloc(cells);
    int32_t *depth = malloc(cells * sizeof(*depth)), *total = calloc(cells, sizeof(*total));
    bool ok = mark && depth && total;
    for (int32_t i = 0; i < c->cells; ++i) {
        int32_t x = i % c->side, y = i / c->side;
        bool border = !x || !y || x == c->side - 1 || y == c->side - 1;
        c->kind[i] = border ? COAST_BORDER : c->height[i] > 0 ? COAST_LAND : COAST_WATER;
    }
    ok = ok && coast_groups(c->side, c->kind, COAST_LAND, true, &lands)
        && coast_groups(c->side, c->kind, COAST_WATER, false, &waters);
    for (int32_t i = 0; ok && i < c->cells; ++i)
        mark[i] = c->kind[i] == COAST_LAND;
    ok = ok && coast_metres(c->grid, mark, c->clear_m);
    for (int32_t i = 0; ok && i < c->cells; ++i)
        mark[i] = c->kind[i] == COAST_WATER;
    ok = ok && coast_metres(c->grid, mark, depth);
    if (ok) {
        c->water_bodies = waters.count;
        c->land = lands.label;
        lands.label = NULL;
        find_open(c, boundary_m);
    }
    ok = ok && find_islands(c, depth, &lands) && coast_groups(c->side, c->pass6, 1, true, &open6)
        && coast_groups(c->side, c->pass10, 1, true, &open10) && find_fetch(c, total);
    if (ok) {
        c->open = open6.label;
        for (int32_t k = 1; k <= open6.count; ++k)
            c->open_bodies += open6.size[k] >= BODY;
        int32_t count = 0;
        for (int32_t i = 0; i < c->cells; ++i)
            if (c->pass6[i])
                total[count++] = total[i];
        if (count)
            qsort(total, (size_t)count, sizeof(*total), by_value);
        c->median_fetch = count ? total[count / 2] : 0;
        ok = coast_find_passages(c) && coast_find_sites(c, depth, &open6, &open10)
            && coast_find_journey(c, launch);
        open6.label = NULL;
    }
    free(mark);
    free(depth);
    free(total);
    coast_groups_free(&lands);
    coast_groups_free(&waters);
    coast_groups_free(&open6);
    coast_groups_free(&open10);
    return ok;
}

void coast_free(Coast *c)
{
    free(c->height);
    free(c->kind);
    free(c->land);
    free(c->clear_m);
    free(c->pass6);
    free(c->pass10);
    free(c->open);
    free(c->fetch);
    free(c->enclosed);
    free(c->islands);
    free(c->passages);
    free(c->passage_cells);
    free(c->path);
    *c = (Coast) { 0 };
}

CoastStatus coast_analyse(
    CoastGrid grid, const int32_t *height, int32_t launch, int32_t boundary_m, Coast *coast)
{
    *coast = (Coast) { 0 };
    int32_t cells = coast_cells(grid);
    if (!cells || !height || launch < -1 || launch >= cells || boundary_m < 0
        || 2 * coast_in_cells(boundary_m, grid.cell) >= grid.crop)
        return COAST_BAD_INPUT;
    *coast = (Coast) { .grid = grid, .side = coast_side(grid), .cells = cells };
    bool ok = allocate(coast);
    if (ok) {
        memcpy(coast->height, height, (size_t)cells * sizeof(*height));
        ok = analyse(coast, launch, boundary_m);
    }
    if (!ok)
        coast_free(coast);
    return ok ? COAST_DONE : COAST_NO_MEMORY;
}

bool coast_accepted(const Coast *c) { return c->islands_ok && c->journey_ok && c->capacity_ok; }

// Passages, the journey and the water before each harbour, which finer detail must leave alone.
static uint8_t *settled(const Coast *c)
{
    uint8_t *keep = calloc((size_t)c->cells, 1);
    if (!keep)
        return NULL;
    for (int32_t n = 0; n < c->passage_count; ++n)
        for (int32_t k = 0; k < c->passages[n].count; ++k)
            keep[c->passage_cells[c->passages[n].first + k]] = 1;
    for (int32_t n = 0; n < c->path_count; ++n)
        keep[c->path[n]] = 1;
    for (int r = 0; r < COAST_BOATHOUSE; ++r)
        for (int32_t n = 0; n < c->roles[r].count; ++n)
            keep[c->roles[r].sites[n].approach] = 1;
    return keep;
}

// Adds a fine shore and skerries to an accepted coast. One that then breaks a gate is tried again
// with other detail, and goes without if none will do.
static CoastStatus add_detail(Coast *c, uint32_t seed)
{
    uint8_t *keep = settled(c);
    int32_t *height = malloc((size_t)c->cells * sizeof(*height));
    CoastStatus status = keep && height ? COAST_DONE : COAST_NO_MEMORY;
    bool kept = false;
    c->detail_withheld = true;
    for (int v = 0; status == COAST_DONE && !kept && v < VARIANTS; ++v) {
        Coast fine = { 0 };
        int32_t skerries = 0;
        uint32_t own = v ? atlas_hash(seed, 0xdd, v) : seed;
        status = coast_fine_shore(c->grid, own, keep, c->height, height);
        if (status == COAST_DONE)
            status = coast_skerries(c->grid, own, keep, height, &skerries);
        if (status == COAST_DONE)
            status = coast_analyse(c->grid, height, -1, COAST_BOUNDARY, &fine);
        c->variants = v + 1;
        kept = status == COAST_DONE && coast_accepted(&fine);
        if (kept) {
            fine.variants = v + 1;
            fine.skerries = skerries;
            coast_free(c);
            *c = fine;
        } else {
            coast_free(&fine);
        }
    }
    free(keep);
    free(height);
    return status;
}

CoastStatus coast_candidate(CoastGrid grid, uint32_t seed, int32_t index, bool detail, Coast *coast)
{
    *coast = (Coast) { 0 };
    int32_t cells = coast_cells(grid), sea = 0;
    if (!cells || index < 0)
        return COAST_BAD_INPUT;
    uint32_t own = coast_candidate_seed(seed, index);
    CoastControls controls = coast_controls(own);
    int32_t *height = malloc((size_t)cells * sizeof(*height));
    CoastStatus status
        = height ? coast_raw_heights(grid, own, &controls, height, &sea) : COAST_NO_MEMORY;
    if (status == COAST_DONE)
        status = coast_analyse(grid, height, -1, COAST_BOUNDARY, coast);
    free(height);
    if (status == COAST_DONE && detail && coast_accepted(coast))
        status = add_detail(coast, own);
    if (status != COAST_DONE) {
        coast_free(coast);
        return status;
    }
    coast->controls = controls;
    coast->seed = own;
    coast->sea_level = sea;
    return COAST_DONE;
}
