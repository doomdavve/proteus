#ifndef PROTEUS_BOAT_VOYAGE_VIEW_H
#define PROTEUS_BOAT_VOYAGE_VIEW_H

#include "core/boat_voyage.h"
#include "render/boat_ui_canvas.h"

// Screen-space destination cue centred at the top of a WIDTH-pixel window: a bearing arrow,
// the distance or arrival time, and the latest voyage notice, the exposure or the shelter that
// recovery returns to. A tour shows its next stop and each passed stop's caption. Draws nothing
// without a route.
void boat_voyage_hud_canvas(
    BoatUiCanvas *canvas, const BoatVoyage *voyage, const Boat *boat, double time, int width);

// Legacy raylib wrapper (implemented in proteus_render via boat_ui_canvas_rl).
void boat_voyage_hud(const BoatVoyage *voyage, const Boat *boat, double time, int width);

#endif
