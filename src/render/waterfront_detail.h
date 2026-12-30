#ifndef PROTEUS_WATERFRONT_DETAIL_H
#define PROTEUS_WATERFRONT_DETAIL_H

// Which level of detail the static map shows where: the fine cell grid over the render tiles, the
// near or far level of each cell, and the windows of buildings as quads. Selection and geometry
// only; a renderer owns the meshes it builds from them. No drawing, input or files.

#include "core/boat_map_tiles.h"
#include "scenery/building_windows.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WATERFRONT_DETAIL_CELL 512.0f // Largest side of a detail cell, metres.
// A far cell keeps only boxes at least this large in some direction, metres.
#define WATERFRONT_DETAIL_SMALLEST_BOX 2.0f
// A cell's windows are prepared from this far outside the near range, a slice per frame, so quads
// exist before the facade mask stops drawing.
#define WATERFRONT_WINDOW_PREFETCH 96.0f

// The detail cells subdivide the render tiles; cell (x, z) is z * columns + x.
typedef struct {
    BoatVec2 origin;
    float cell;
    int columns, rows;
} WaterfrontDetailGrid;

WaterfrontDetailGrid waterfront_detail_grid(const BoatMapTiles *tiles);
size_t waterfront_detail_cells(const WaterfrontDetailGrid *grid);
// The cell holding POINT, clamped to the edge cells like boat_map_tiles_owner.
size_t waterfront_detail_cell_of(const WaterfrontDetailGrid *grid, BoatVec3 point);
// Horizontal distance from ANCHOR to the square of CELL, 0 inside it.
float waterfront_detail_distance(const WaterfrontDetailGrid *grid, size_t cell, BoatVec3 anchor);

// One level per cell for a view VIEW_HEIGHT presented pixels high; FAR holds the levels of the
// view's previous frame. A cell goes far beyond the distance at which the spacing of generic
// windows fits one pixel, plus a band, and returns inside it, less the band, so a camera holding
// at the threshold cannot flicker between levels. Returns the number of far cells.
size_t waterfront_detail_select(const WaterfrontDetailGrid *grid, unsigned char *far,
    BoatVec3 anchor, float vertical_fov, float view_height);

// Streaming content by detail cell, whatever the content is.
typedef enum {
    WATERFRONT_CELL_EMPTY,
    WATERFRONT_CELL_STREAMING, // Partly built, and not drawn.
    WATERFRONT_CELL_READY,
} WaterfrontCellState;
typedef enum {
    WATERFRONT_CELL_KEEP,
    WATERFRONT_CELL_PREPARE, // Build it a slice per frame.
    WATERFRONT_CELL_EXPAND, // This frame shows it, so finish it now.
    WATERFRONT_CELL_RELEASE, // Free it, finished or not.
} WaterfrontCellChange;
// What a cell whose content starts at DISTANCE needs when it shows within NEAR. It prepares from
// PREFETCH outside that, and is released beyond twice NEAR.
WaterfrontCellChange waterfront_cell_change(
    WaterfrontCellState state, float distance, float near, float prefetch);

// One window face. SEED and PROFILE give its lighting schedule (building_window_lit).
typedef void (*WaterfrontWindowFaceFn)(
    const BuildingWindowFace *face, uint32_t seed, unsigned profile, void *user);

// The generic windows of wall triangle TRIANGLE of MAP, none when it is no window wall. FAR gives
// one window for up to two columns on two floors: the same area in their mean colour.
void waterfront_wall_windows(const BoatMapDescription *map, size_t triangle, bool far,
    WaterfrontWindowFaceFn fn, void *user);

// The windows of migrated buildings (scenery/building_windows.h) by detail cell. Borrows the map.
typedef struct {
    const BoatMapDescription *map; // NULL when the map has no migrated buildings.
    WaterfrontDetailGrid grid;
    size_t facade_count;
    unsigned *cell_start; // cells + 1 offsets into cell_facades.
    unsigned *cell_facades;
    float *cell_overhang; // How far its walls reach outside the cell's square, metres.
    unsigned *cell_reveals; // Facades of the cell marked in reveal.
    unsigned char *state; // Per cell: its quads, a WaterfrontCellState. The renderer sets it.
    unsigned char *reveal; // Per facade: it has relief.
} WaterfrontWindowField;

// False on a malformed pack or without memory; FIELD is then empty.
bool waterfront_window_field_init(
    WaterfrontWindowField *field, const BoatMapDescription *map, const WaterfrontDetailGrid *grid);
void waterfront_window_field_destroy(WaterfrontWindowField *field);
// What the frame at ANCHOR needs of CELL. ALWAYS: no facade mask, so every cell holds quads.
WaterfrontCellChange waterfront_window_field_change(
    const WaterfrontWindowField *field, size_t cell, BoatVec3 anchor, bool always);
// Marks the facades within BUILDING_WINDOW_DEEP_RANGE of ANCHOR; true when the set changed.
bool waterfront_window_field_select_reveals(WaterfrontWindowField *field, BoatVec3 anchor);
// The number of pane faces of cell_facades FIRST up to END, and those faces. A cell is
// cell_start[cell] up to cell_start[cell + 1], and may be taken in parts.
size_t waterfront_window_field_pane_count(
    const WaterfrontWindowField *field, unsigned first, unsigned end);
void waterfront_window_field_panes(const WaterfrontWindowField *field, unsigned first, unsigned end,
    WaterfrontWindowFaceFn fn, void *user);
// Every relief face of the marked facades.
void waterfront_window_field_reveals(
    const WaterfrontWindowField *field, WaterfrontWindowFaceFn fn, void *user);

#endif
