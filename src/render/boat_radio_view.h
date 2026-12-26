#ifndef PROTEUS_BOAT_RADIO_VIEW_H
#define PROTEUS_BOAT_RADIO_VIEW_H

#include "render/boat_ui_canvas.h"

enum { BOAT_RADIO_STRIP_HEIGHT = 14 };

typedef struct {
    const char *text; // Borrowed caption, null or empty while idle.
    float elapsed; // Seconds since keying the radio.
    float remaining; // Seconds until the caption retires.
    float level; // Normalized voice envelope.
} BoatRadioView;

// Slide up from the top of the instrument case without drawing over the gauges.
void boat_radio_view_draw(BoatUiCanvas *canvas, int width, int case_top, BoatRadioView view);

#endif
