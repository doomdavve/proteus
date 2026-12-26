#ifndef PROTEUS_CELL_INDEX_H
#define PROTEUS_CELL_INDEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Finds the items that reach a cell of a grid.
typedef struct {
    int x0, z0, x1, z1; // Inclusive.
} CellRange;

typedef struct {
    CellRange cells;
    size_t *first;
    uint32_t *item;
} CellIndex;

typedef struct {
    const uint32_t *item; // In increasing order.
    size_t count;
} CellItems;

// The cells that item N reaches. Those outside the index are ignored.
typedef CellRange (*CellReach)(const void *context, size_t n);

// False for no cells, for more than CELL_INDEX_LIMIT or without memory. Always destroy the index.
enum { CELL_INDEX_LIMIT = 1 << 24 };
bool cell_index_create(
    CellIndex *index, CellRange cells, size_t count, CellReach reach, const void *context);
void cell_index_destroy(CellIndex *index);

CellRange cell_index_clip(const CellIndex *index, CellRange range);
CellItems cell_index_items(const CellIndex *index, int x, int z);

#endif
