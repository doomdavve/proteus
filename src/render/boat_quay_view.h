#ifndef PROTEUS_BOAT_QUAY_VIEW_H
#define PROTEUS_BOAT_QUAY_VIEW_H

#include "render/boat_figure.h"

enum { BOAT_QUAY_VIEW_ROWS = 7, BOAT_QUAY_VIEW_REGARD = 5, BOAT_QUAY_VIEW_NOTES = 8 };

// Somebody on the quay: the sign that they are there and, once ashore, what they say.
typedef struct {
    const char *place; // Borrowed, like the other text. NULL draws nothing.
    const char *who, *text;
    const char *rows[BOAT_QUAY_VIEW_ROWS];
    unsigned row_count, selected;
    unsigned regard; // Filled studs of BOAT_QUAY_VIEW_REGARD.
    bool open;
    const BoatFigure *figure; // Whose portrait hangs beside the talk, where there is room, or NULL.
    // Optional sign prompts when !open (all NULL keeps the legacy "E GO ASHORE" sign).
    const char *primary_key; // e.g. "E", or NULL for status text without a key cap.
    const char *primary_label; // e.g. "MOOR", "TALK", "TYING UP...".
    const char *secondary_key; // Optional second action key, e.g. "F".
    const char *secondary_label; // Optional second action label, e.g. "CAST OFF".
    bool
        highlight_secondary; // Highlight the secondary action (e.g. throttle pressed while moored).
} BoatQuayView;

// The room that the sign or the talk needs in a picture WIDTH wide. The portrait needs 268.
void boat_quay_view_size(
    const BoatUiCanvas *canvas, const BoatQuayView *view, int width, int *needs, int *high);
// With its top left corner at X, Y, in a picture WIDTH wide.
void boat_quay_view_draw(BoatUiCanvas *canvas, int x, int y, int width, const BoatQuayView *view);

// One line of the notebook: what lies in the boat, with a parcel beside it, or what was promised.
typedef struct {
    const char *text; // Borrowed.
    long long value; // Behind the text, unless zero.
    bool aboard;
} BoatQuayNote;

void boat_quay_notes_size(
    const BoatUiCanvas *canvas, const BoatQuayNote *notes, unsigned count, int *width, int *height);
// Different whenever the lines are.
unsigned boat_quay_notes_mark(const BoatQuayNote *notes, unsigned count);
// The notebook folded away: the key that opens it, a parcel if one is aboard, and a dot for NEWS.
enum { BOAT_QUAY_TAB_WIDTH = 34, BOAT_QUAY_TAB_HEIGHT = 15 };
void boat_quay_tab_draw(BoatUiCanvas *canvas, int x, int y, bool aboard, bool news);
// The notebook, with its top left corner at X, Y.
void boat_quay_notes_draw(
    BoatUiCanvas *canvas, int x, int y, const BoatQuayNote *notes, unsigned count);

#endif
