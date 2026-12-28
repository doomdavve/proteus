#ifndef PROTEUS_BOAT_QUAY_VIEW_H
#define PROTEUS_BOAT_QUAY_VIEW_H

#include "render/boat_ui_canvas.h"

enum { BOAT_QUAY_VIEW_ROWS = 6 };

// Somebody on the quay: the sign that they are there and, once ashore, what they say.
typedef struct {
    const char *place; // Borrowed, like the other text. NULL draws nothing.
    const char *who, *text;
    const char *rows[BOAT_QUAY_VIEW_ROWS];
    unsigned row_count, selected;
    bool open;
} BoatQuayView;

// The sign stands in the lower left corner, its foot at BOTTOM, beside the instruments; the talk is
// a panel at the top. WIDTH is the canvas's.
void boat_quay_view_draw(BoatUiCanvas *canvas, int width, int bottom, const BoatQuayView *view);

#endif
