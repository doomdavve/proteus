#include "worldgen/coast_parts.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int32_t coast_cells(CoastGrid g)
{
    // The halo must hold every look past the crop: 300 m to a bank, 35 cells round a skerry.
    if (g.cell < 1 || g.cell > 64 || g.crop < 16 || g.crop > 2048 || g.halo > 1024 || g.halo < 24
        || g.halo < 300 / g.cell + 2)
        return 0;
    int32_t side = coast_side(g);
    return side <= 1022 ? side * side : 0; // Cell numbers stay within atlas_hash's 20 bits.
}

bool coast_sums(int32_t side, const uint8_t *marks, CoastSums *sums)
{
    int32_t w = side + 1;
    sums->side = side;
    sums->sum = calloc((size_t)w * (size_t)w, sizeof(*sums->sum));
    if (!sums->sum)
        return false;
    for (int32_t y = 0; y < side; ++y) {
        int32_t row = 0;
        for (int32_t x = 0; x < side; ++x) {
            row += marks[y * side + x];
            sums->sum[(y + 1) * w + x + 1] = sums->sum[y * w + x + 1] + row;
        }
    }
    return true;
}

typedef struct {
    int32_t size, first, label;
} Group;

static int by_size(const void *a, const void *b)
{
    const Group *p = a, *q = b;
    if (p->size != q->size)
        return p->size > q->size ? -1 : 1;
    return p->first < q->first ? -1 : 1;
}

void coast_groups_free(CoastGroups *g)
{
    free(g->label);
    free(g->size);
    *g = (CoastGroups) { 0 };
}

bool coast_groups(
    int32_t side, const uint8_t *kind, uint8_t value, bool diagonals, CoastGroups *out)
{
    const int32_t near[8] = { 1, -1, side, -side, side + 1, side - 1, -side + 1, -side - 1 };
    int32_t cells = side * side, count = 0, capacity = 0;
    int32_t *stack = malloc((size_t)cells * sizeof(*stack)), *rank = NULL;
    Group *groups = NULL;
    *out = (CoastGroups) { .label = calloc((size_t)cells, sizeof(*out->label)) };
    bool ok = stack && out->label;
    for (int32_t i = 0; ok && i < cells; ++i) {
        if (kind[i] != value || out->label[i])
            continue;
        if (count == capacity) {
            capacity = capacity ? 2 * capacity : 256;
            Group *more = realloc(groups, (size_t)capacity * sizeof(*more));
            if (!more) {
                ok = false;
                break;
            }
            groups = more;
        }
        int32_t waiting = 0, size = 0;
        out->label[i] = count + 1;
        stack[waiting++] = i;
        while (waiting) {
            int32_t j = stack[--waiting];
            ++size;
            for (int n = 0; n < (diagonals ? 8 : 4); ++n) {
                int32_t k = j + near[n];
                if (kind[k] == value && !out->label[k]) {
                    out->label[k] = count + 1;
                    stack[waiting++] = k;
                }
            }
        }
        groups[count] = (Group) { size, i, count + 1 };
        ++count;
    }
    if (ok) {
        rank = calloc((size_t)count + 1, sizeof(*rank));
        out->size = calloc((size_t)count + 1, sizeof(*out->size));
        ok = rank && out->size;
    }
    if (ok) {
        if (count)
            qsort(groups, (size_t)count, sizeof(*groups), by_size);
        for (int32_t n = 0; n < count; ++n) {
            rank[groups[n].label] = n + 1;
            out->size[n + 1] = groups[n].size;
        }
        for (int32_t i = 0; i < cells; ++i)
            out->label[i] = rank[out->label[i]];
        out->count = count;
    } else {
        coast_groups_free(out);
    }
    free(stack);
    free(rank);
    free(groups);
    return ok;
}

// The lower envelope of the parabolas rooted in F, one per column that has a source.
static void envelope(const int64_t *f, int32_t side, int32_t *v, int64_t *z, int64_t *row)
{
    int32_t k = -1;
    for (int32_t q = 0; q < side; ++q) {
        if (f[q] >= COAST_FAR)
            continue;
        int64_t s = -COAST_FAR;
        while (k >= 0) {
            int64_t p = v[k];
            s = coast_floor_div(f[q] + (int64_t)q * q - f[p] - p * p, 2 * (q - p));
            if (s > z[k])
                break;
            --k;
        }
        ++k;
        v[k] = q;
        z[k] = k ? s : -COAST_FAR;
        z[k + 1] = COAST_FAR;
    }
    if (k < 0)
        return;
    k = 0;
    for (int32_t q = 0; q < side; ++q) {
        while (z[k + 1] < q)
            ++k;
        int64_t d = q - v[k];
        row[q] = d * d + f[v[k]];
    }
}

CoastStatus coast_distance(CoastGrid grid, const uint8_t *source, int64_t *squared)
{
    int32_t cells = coast_cells(grid), side = coast_side(grid);
    if (!cells)
        return COAST_BAD_INPUT;
    int64_t *f = malloc((size_t)side * sizeof(*f));
    int64_t *z = malloc(((size_t)side + 1) * sizeof(*z));
    int32_t *v = malloc((size_t)side * sizeof(*v));
    bool ok = f && z && v;
    for (int32_t x = 0; ok && x < side; ++x) {
        int64_t run = COAST_FAR;
        for (int32_t y = 0; y < side; ++y) {
            run = source[y * side + x] ? 0 : run < COAST_FAR ? run + 1 : run;
            squared[y * side + x] = run;
        }
        run = COAST_FAR;
        for (int32_t y = side - 1; y >= 0; --y) {
            int64_t *d = &squared[y * side + x];
            run = source[y * side + x] ? 0 : run < COAST_FAR ? run + 1 : run;
            if (run < *d)
                *d = run;
            if (*d < COAST_FAR)
                *d *= *d;
        }
    }
    for (int32_t y = 0; ok && y < side; ++y) {
        int64_t *row = squared + y * side;
        memcpy(f, row, (size_t)side * sizeof(*f));
        envelope(f, side, v, z, row);
    }
    free(f);
    free(z);
    free(v);
    return ok ? COAST_DONE : COAST_NO_MEMORY;
}

bool coast_metres(CoastGrid grid, const uint8_t *source, int32_t *metres)
{
    int32_t cells = coast_cells(grid);
    int64_t *squared = malloc((size_t)cells * sizeof(*squared));
    bool ok = squared && coast_distance(grid, source, squared) == COAST_DONE;
    for (int32_t i = 0; ok && i < cells; ++i) {
        int64_t s = squared[i] * grid.cell * grid.cell;
        if (squared[i] >= COAST_FAR) {
            metres[i] = 99999;
        } else if (!s) {
            metres[i] = 0;
        } else {
            int64_t root = (int64_t)sqrt((double)s); // Exact: S is far below 2^52.
            metres[i] = (int32_t)root - grid.cell / 2;
        }
    }
    free(squared);
    return ok;
}

static bool before(CoastStep a, CoastStep b)
{
    return a.distance != b.distance ? a.distance < b.distance : a.cell < b.cell;
}

bool coast_push(CoastHeap *heap, int64_t distance, int32_t cell)
{
    if (heap->count == heap->capacity) {
        size_t capacity = heap->capacity ? 2 * heap->capacity : 1024;
        CoastStep *steps = realloc(heap->steps, capacity * sizeof(*steps));
        if (!steps)
            return false;
        heap->steps = steps;
        heap->capacity = capacity;
    }
    CoastStep step = { distance, cell };
    size_t at = heap->count++;
    for (; at && before(step, heap->steps[(at - 1) / 2]); at = (at - 1) / 2)
        heap->steps[at] = heap->steps[(at - 1) / 2];
    heap->steps[at] = step;
    return true;
}

CoastStep coast_pop(CoastHeap *heap)
{
    CoastStep first = heap->steps[0], last = heap->steps[--heap->count];
    size_t at = 0;
    for (size_t child; (child = 2 * at + 1) < heap->count; at = child) {
        if (child + 1 < heap->count && before(heap->steps[child + 1], heap->steps[child]))
            ++child;
        if (!before(heap->steps[child], last))
            break;
        heap->steps[at] = heap->steps[child];
    }
    heap->steps[at] = last;
    return first;
}
