#ifndef PROTEUS_COAST_PARTS_H
#define PROTEUS_COAST_PARTS_H

// Shared by the coast_*.c files only.
#include "worldgen/coast.h"

enum {
    COAST_HULL6 = 6 + 12, // Hull radius and shore clearance, metres.
    COAST_HULL10 = 10 + 12,
    COAST_BOUNDARY = 50
};

#define COAST_FAR INT64_C(1099511627776) // Squared distance without any source.

// Sums over rectangles of a field of marks.
typedef struct {
    int32_t *sum;
    int32_t side;
} CoastSums;

// Connected groups, numbered from 1 by size, then by first cell.
typedef struct {
    int32_t *label;
    int32_t *size; // size[0] is 0.
    int32_t count;
} CoastGroups;

typedef struct {
    int64_t distance;
    int32_t cell;
} CoastStep;

// Nearest first, then the lowest cell.
typedef struct {
    CoastStep *steps;
    size_t count, capacity;
} CoastHeap;

static inline int32_t coast_side(CoastGrid g) { return g.crop + 2 * g.halo + 2; }
static inline int32_t coast_most(int32_t a, int32_t b) { return a > b ? a : b; }
static inline int32_t coast_least(int32_t a, int32_t b) { return a < b ? a : b; }
// Rounded up.
static inline int32_t coast_in_cells(int32_t metres, int32_t cell)
{
    return (metres + cell - 1) / cell;
}
static inline int64_t coast_floor_div(int64_t a, int64_t b) // B is positive.
{
    return a >= 0 ? a / b : -((b - 1 - a) / b);
}

bool coast_sums(int32_t side, const uint8_t *marks, CoastSums *sums);
static inline int32_t coast_box(const CoastSums *s, int32_t x, int32_t y, int32_t r)
{
    int32_t w = s->side + 1, top = (y - r) * w, low = (y + r + 1) * w;
    return s->sum[low + x + r + 1] - s->sum[top + x + r + 1] - s->sum[low + x - r]
        + s->sum[top + x - r];
}
bool coast_groups(
    int32_t side, const uint8_t *kind, uint8_t value, bool diagonals, CoastGroups *groups);
void coast_groups_free(CoastGroups *groups);
bool coast_metres(CoastGrid grid, const uint8_t *source, int32_t *metres);
bool coast_push(CoastHeap *heap, int64_t distance, int32_t cell);
CoastStep coast_pop(CoastHeap *heap);

CoastControls coast_controls(uint32_t seed);
CoastStatus coast_raw_heights(
    CoastGrid grid, uint32_t seed, const CoastControls *c, int32_t *height, int32_t *sea_level);

// Steps of coast_analyse. They read what the earlier ones set. False without memory.
bool coast_find_passages(Coast *coast);
bool coast_find_sites(
    Coast *coast, const int32_t *depth_m, const CoastGroups *open6, const CoastGroups *open10);
bool coast_find_journey(Coast *coast, int32_t launch);

#endif
