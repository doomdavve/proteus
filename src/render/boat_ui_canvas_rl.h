#ifndef PROTEUS_BOAT_UI_CANVAS_RL_H
#define PROTEUS_BOAT_UI_CANVAS_RL_H

// Thin raylib 2D adapter implementing BoatUiCanvas for GL/Web coexistence until RE4.1 (RE3.4a).

#include "raylib.h"
#include "render/boat_ui_canvas.h"

BoatUiTexture boat_ui_texture_from_rl(Texture2D texture);
const BoatUiFonts *boat_ui_rl_fonts(void);
BoatUiCanvas boat_ui_canvas_rl(int width, int height, const BoatUiFonts *fonts);
BoatUiCanvas boat_ui_canvas_rl_current(int width, int height);

#endif
