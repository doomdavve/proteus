#include "worldgen/coast_parts.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    RAYS = 16,
    APART = 6, // Rays between two opposite banks, 135 degrees.
    REACH = 300, // Metres to a bank.
    WIDTH_LEAST = 40,
    WIDTH_MOST = 250,
    LENGTH_LEAST = 400,
    WINDOW = 400, // Metres from an end within which the water must open.
    NEVER = INT32_MAX
};

// A narrow place: the clearest cell across it, with a bank on either side.
typedef struct {
    int32_t banks[2]; // 0 for no such place.
} Narrow;

typedef struct {
    Coast *coast;
    Narrow *narrow;
    int32_t *rays; // RAYS runs of offsets.
    int32_t reach;
    int32_t *member; // The number of the group a cell is in, or 0.
    int32_t *distance, *from;
    int32_t *group, *queue, *seen, *widths;
    CoastHeap heap;
    int32_t near[8];
    int32_t passages, cells; // Room in the coast's arrays.
} Search;

static Narrow opposite_banks(const Search *s, int32_t i)
{
    const Coast *c = s->coast;
    struct {
        int32_t ray, steps, land;
    } hit[RAYS];
    int count = 0, best = NEVER;
    Narrow result = { { 0, 0 } };
    for (int r = 0; r < RAYS; ++r) {
        for (int k = 0; k < s->reach; ++k) {
            int32_t j = i + s->rays[r * s->reach + k];
            if (c->kind[j] == COAST_WATER)
                continue;
            if (c->kind[j] == COAST_LAND) {
                hit[count].ray = r;
                hit[count].steps = k + 1;
                hit[count++].land = c->land[j];
            }
            break;
        }
    }
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            int gap = hit[b].ray - hit[a].ray, width = hit[a].steps + hit[b].steps;
            if (coast_least(gap, RAYS - gap) >= APART && width < best) {
                best = width;
                result = (Narrow) { { hit[a].land, hit[b].land } };
            }
        }
    }
    return result;
}

static void find_narrows(Search *s)
{
    const Coast *c = s->coast;
    for (int32_t i = 0; i < c->cells; ++i) {
        int32_t d = c->clear_m[i];
        if (!c->pass6[i] || d < WIDTH_LEAST / 2 || d > WIDTH_MOST / 2)
            continue;
        const int32_t side = c->side, line[4] = { 1, side, side + 1, side - 1 };
        for (int n = 0; n < 4; ++n) {
            int32_t a = c->clear_m[i + line[n]], b = c->clear_m[i - line[n]];
            if (d >= a && d >= b && (d > a || d > b)) {
                s->narrow[i] = opposite_banks(s, i);
                break;
            }
        }
    }
}

// Shortest ways inside GROUP from START. Returns the farthest cell, the lowest of equals, or -1.
static int32_t farthest(Search *s, int32_t start, int32_t count, int32_t number)
{
    for (int32_t n = 0; n < count; ++n)
        s->distance[s->group[n]] = NEVER;
    s->distance[start] = 0;
    s->from[start] = -1;
    s->heap.count = 0;
    if (!coast_push(&s->heap, 0, start))
        return -1;
    while (s->heap.count) {
        CoastStep at = coast_pop(&s->heap);
        if (at.distance > s->distance[at.cell])
            continue;
        for (int n = 0; n < 8; ++n) {
            int32_t k = at.cell + s->near[n];
            int32_t d = (int32_t)at.distance + (n < 4 ? 10 : 14);
            if (s->member[k] != number || d >= s->distance[k])
                continue;
            s->distance[k] = d;
            s->from[k] = at.cell;
            if (!coast_push(&s->heap, d, k))
                return -1;
        }
    }
    int32_t best = start;
    for (int32_t n = 0; n < count; ++n) {
        int32_t k = s->group[n];
        if (s->distance[k] > s->distance[best] || (s->distance[k] == s->distance[best] && k < best))
            best = k;
    }
    return best;
}

// Past END, away from OTHER, the water widens to WIDE metres of clearance.
static bool opens(Search *s, int32_t end, int32_t other, int32_t wide, int32_t mark)
{
    const Coast *c = s->coast;
    int32_t side = c->side, window = WINDOW / c->grid.cell;
    int32_t ex = end % side, ey = end / side, ox = other % side, oy = other / side;
    int32_t head = 0, tail = 0;
    s->queue[tail++] = end;
    s->seen[end] = mark;
    while (head < tail) {
        int32_t j = s->queue[head++], x = j % side, y = j / side;
        if (c->clear_m[j] >= wide && (x - ex) * (ex - ox) + (y - ey) * (ey - oy) > 0)
            return true;
        for (int n = 0; n < 8; ++n) {
            int32_t k = j + s->near[n];
            if (s->seen[k] != mark && c->pass6[k] && abs(k % side - ex) <= window
                && abs(k / side - ey) <= window) {
                s->seen[k] = mark;
                s->queue[tail++] = k;
            }
        }
    }
    return false;
}

static int by_value(const void *a, const void *b)
{
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return (x > y) - (x < y);
}

// The banks most of three places along the passage agree on, the lowest numbers of equals.
static void vote(const Search *s, const int32_t *path, int32_t count, int32_t banks[2])
{
    int32_t pair[3][2];
    int best = 0, most = 0;
    for (int n = 0; n < 3; ++n) {
        const Narrow *at = &s->narrow[path[(count - 1) * (n + 1) / 4]];
        pair[n][0] = coast_least(at->banks[0], at->banks[1]);
        pair[n][1] = coast_most(at->banks[0], at->banks[1]);
    }
    for (int n = 0; n < 3; ++n) {
        int votes = 0;
        for (int k = 0; k < 3; ++k)
            votes += !memcmp(pair[n], pair[k], sizeof(pair[n]));
        bool lower
            = pair[n][0] != pair[best][0] ? pair[n][0] < pair[best][0] : pair[n][1] < pair[best][1];
        if (votes > most || (votes == most && lower)) {
            most = votes;
            best = n;
        }
    }
    memcpy(banks, pair[best], sizeof(pair[best]));
}

static bool grow(void **at, int32_t *room, int32_t need, size_t size)
{
    if (need <= *room)
        return true;
    int32_t more = coast_most(need, 2 * *room);
    void *bigger = realloc(*at, (size_t)more * size);
    if (!bigger)
        return false;
    *at = bigger;
    *room = more;
    return true;
}

// Adds the passage along GROUP, if it is one.
static bool add_passage(Search *s, int32_t count, int32_t number)
{
    Coast *c = s->coast;
    int32_t side = c->side, first = 0;
    if (c->passage_count)
        first = c->passages[c->passage_count - 1].first + c->passages[c->passage_count - 1].count;
    int32_t a = farthest(s, s->group[0], count, number);
    int32_t b = a < 0 ? -1 : farthest(s, a, count, number);
    if (b < 0)
        return false;
    int32_t length = s->distance[b] * c->grid.cell / 10, n = 0;
    if (length < LENGTH_LEAST)
        return true;
    if (!grow((void **)&c->passage_cells, &s->cells, first + count, sizeof(*c->passage_cells))
        || !grow((void **)&c->passages, &s->passages, c->passage_count + 1, sizeof(*c->passages)))
        return false;
    int32_t *path = c->passage_cells + first;
    for (int32_t k = b; k >= 0; k = s->from[k]) {
        s->widths[n] = c->clear_m[k];
        path[n++] = k;
    }
    qsort(s->widths, (size_t)n, sizeof(*s->widths), by_value);
    int32_t clear = s->widths[(int32_t)(0.9 * (n - 1))];
    if (2 * clear < WIDTH_LEAST || 2 * clear > WIDTH_MOST || !opens(s, a, b, 2 * clear, 2 * number)
        || !opens(s, b, a, 2 * clear, 2 * number + 1))
        return true;
    int32_t dx = b % side - a % side, dy = b / side - a / side;
    int32_t angle = (int32_t)rint(atan2(dy, dx) * (180.0 / 3.14159265358979323846));
    CoastPassage p = {
        .mid = path[n / 2],
        .ends = { a, b },
        .length_m = length,
        .width_m = 2 * clear,
        .angle_deg = (angle % 180 + 180) % 180,
        .component = c->open[path[n / 2]],
        .first = first,
        .count = n,
        .straightness = sqrt((double)(dx * dx + dy * dy)) * c->grid.cell / coast_most(1, length),
    };
    vote(s, path, n, p.banks);
    p.separating = p.banks[0] != p.banks[1] && c->islands[p.banks[0] - 1].substantial
        && c->islands[p.banks[1] - 1].substantial;
    c->passages[c->passage_count++] = p;
    return true;
}

static int by_place(const void *a, const void *b)
{
    const CoastPassage *p = a, *q = b;
    if (p->mid != q->mid)
        return p->mid < q->mid ? -1 : 1;
    return p->first < q->first ? -1 : 1;
}

static bool find_groups(Search *s)
{
    int32_t number = 0;
    for (int32_t i = 0; i < s->coast->cells; ++i) {
        if (!s->narrow[i].banks[0] || s->member[i])
            continue;
        int32_t count = 0;
        s->member[i] = ++number;
        s->group[count++] = i;
        for (int32_t at = 0; at < count; ++at) {
            for (int n = 0; n < 8; ++n) {
                int32_t k = s->group[at] + s->near[n];
                if (s->narrow[k].banks[0] && !s->member[k]) {
                    s->member[k] = number;
                    s->group[count++] = k;
                }
            }
        }
        if (count >= 3 && !add_passage(s, count, number))
            return false;
    }
    if (s->coast->passage_count)
        qsort(s->coast->passages, (size_t)s->coast->passage_count, sizeof(CoastPassage), by_place);
    return true;
}

bool coast_find_passages(Coast *c)
{
    size_t cells = (size_t)c->cells;
    int32_t side = c->side;
    Search s = { .coast = c,
        .reach = coast_in_cells(REACH, c->grid.cell),
        .near = { 1, -1, side, -side, side + 1, side - 1, -side + 1, -side - 1 } };
    s.narrow = calloc(cells, sizeof(*s.narrow));
    s.rays = malloc((size_t)(RAYS * s.reach) * sizeof(*s.rays));
    s.member = calloc(cells, sizeof(*s.member));
    s.distance = malloc(cells * sizeof(*s.distance));
    s.from = malloc(cells * sizeof(*s.from));
    s.group = malloc(cells * sizeof(*s.group));
    s.queue = malloc(cells * sizeof(*s.queue));
    s.seen = calloc(cells, sizeof(*s.seen));
    s.widths = malloc(cells * sizeof(*s.widths));
    bool ok = s.narrow && s.rays && s.member && s.distance && s.from && s.group && s.queue && s.seen
        && s.widths;
    for (int r = 0; ok && r < RAYS; ++r) {
        double angle = 2 * 3.14159265358979323846 * r / RAYS;
        int64_t dx = (int64_t)rint(cos(angle) * 1024), dy = (int64_t)rint(sin(angle) * 1024);
        for (int32_t k = 0; k < s.reach; ++k)
            s.rays[r * s.reach + k] = (int32_t)(coast_floor_div((k + 1) * dy + 512, 1024) * side
                + coast_floor_div((k + 1) * dx + 512, 1024));
    }
    if (ok) {
        find_narrows(&s);
        ok = find_groups(&s);
    }
    free(s.narrow);
    free(s.rays);
    free(s.member);
    free(s.distance);
    free(s.from);
    free(s.group);
    free(s.queue);
    free(s.seen);
    free(s.widths);
    free(s.heap.steps);
    return ok;
}
