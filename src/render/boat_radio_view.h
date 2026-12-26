#ifndef PROTEUS_BOAT_RADIO_VIEW_H
#define PROTEUS_BOAT_RADIO_VIEW_H

#include "render/boat_ui_canvas.h"

typedef struct {
    const char *text; // Borrowed caption, null or empty while idle.
    float elapsed; // Seconds since keying the radio.
    float level; // Normalized voice envelope.
} BoatRadioView;

void boat_radio_view_draw(
    BoatUiCanvas *canvas, int width, int instruments_bottom, BoatRadioView view);

#endif
