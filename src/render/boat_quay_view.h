#ifndef PROTEUS_BOAT_QUAY_VIEW_H
#define PROTEUS_BOAT_QUAY_VIEW_H

#include "render/boat_figure.h"

enum { BOAT_QUAY_VIEW_ROWS = 6, BOAT_QUAY_VIEW_REGARD = 5, BOAT_QUAY_VIEW_NOTES = 8 };

// Somebody on the quay: the sign that they are there and, once ashore, what they say.
typedef struct {
    const char *place; // Borrowed, like the other text. NULL draws nothing.
    const char *who, *text;
    const char *rows[BOAT_QUAY_VIEW_ROWS];
    unsigned row_count, selected;
    unsigned regard; // Filled studs of BOAT_QUAY_VIEW_REGARD.
    bool open;
    const BoatFigure *figure; // Whose portrait hangs beside the talk, where there is room, or NULL.
} BoatQuayView;

// The sign stands in the lower left corner, its foot at BOTTOM, beside the instruments; the talk is
// a panel at the top. WIDTH is the canvas's.
void boat_quay_view_draw(BoatUiCanvas *canvas, int width, int bottom, const BoatQuayView *view);

// One line of the notebook: what lies in the boat, with a parcel beside it, or what was promised.
typedef struct {
    const char *text; // Borrowed.
    long long value; // Behind the text, unless zero.
    bool aboard;
} BoatQuayNote;

// The notebook, with its top left corner at X, Y.
void boat_quay_notes_draw(
    BoatUiCanvas *canvas, int x, int y, const BoatQuayNote *notes, unsigned count);

#endif
