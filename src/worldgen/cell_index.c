#include "worldgen/cell_index.h"

#include <stdlib.h>

static int larger(int a, int b) { return a > b ? a : b; }

static int smaller(int a, int b) { return a < b ? a : b; }

CellRange cell_index_clip(const CellIndex *index, CellRange r)
{
    CellRange c = index->cells;
    return (CellRange) { larger(r.x0, c.x0), larger(r.z0, c.z0), smaller(r.x1, c.x1),
        smaller(r.z1, c.z1) };
}

static size_t cell_at(const CellIndex *index, int x, int z)
{
    CellRange c = index->cells;
    return (size_t)(z - c.z0) * (size_t)(c.x1 - c.x0 + 1) + (size_t)(x - c.x0);
}

bool cell_index_create(
    CellIndex *index, CellRange cells, size_t count, CellReach reach, const void *context)
{
    *index = (CellIndex) { .cells = cells };
    int64_t columns = (int64_t)cells.x1 - cells.x0 + 1, rows = (int64_t)cells.z1 - cells.z0 + 1;
    if (columns < 1 || rows < 1 || columns > CELL_INDEX_LIMIT || rows > CELL_INDEX_LIMIT / columns
        || count > UINT32_MAX)
        return false;
    size_t total = (size_t)(columns * rows);
    index->first = calloc(total + 2, sizeof(*index->first));
    if (!index->first)
        return false;
    // Count two places ahead, so that filling leaves the starts in place.
    size_t *next = index->first + 1;
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t n = 0; n < count; ++n) {
            CellRange c = cell_index_clip(index, reach(context, n));
            for (int z = c.z0; z <= c.z1; ++z) {
                for (int x = c.x0; x <= c.x1; ++x) {
                    size_t at = cell_at(index, x, z);
                    if (pass)
                        index->item[next[at]++] = (uint32_t)n;
                    else
                        ++next[at + 1];
                }
            }
        }
        if (!pass) {
            for (size_t at = 0; at < total; ++at)
                next[at + 1] += next[at];
            index->item = malloc((next[total] + 1) * sizeof(*index->item));
            if (!index->item)
                return false;
        }
    }
    return true;
}

void cell_index_destroy(CellIndex *index)
{
    free(index->first);
    free(index->item);
    *index = (CellIndex) { 0 };
}

CellItems cell_index_items(const CellIndex *index, int x, int z)
{
    CellRange c = index->cells;
    if (x < c.x0 || z < c.z0 || x > c.x1 || z > c.z1)
        return (CellItems) { 0 };
    size_t at = cell_at(index, x, z);
    return (CellItems) { index->item + index->first[at], index->first[at + 1] - index->first[at] };
}
