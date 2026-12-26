#ifndef PROTEUS_BOAT_RADIO_VIEW_H
#define PROTEUS_BOAT_RADIO_VIEW_H

#include "render/boat_ui_canvas.h"

enum { BOAT_RADIO_DRAWER_WIDTH = 144 };

typedef struct {
    const char *text; // Borrowed caption, null or empty while idle.
    float elapsed; // Seconds since keying the radio.
    float remaining; // Seconds until the caption retires.
    float level; // Normalized voice envelope.
} BoatRadioView;

// Total width of the two radio sections, separated by the fixed instruments or adjacent.
int boat_radio_view_width(BoatRadioView view);
void boat_radio_view_draw(
    BoatUiCanvas *canvas, int x, int y, int wing, int gap, BoatRadioView view);

#endif
