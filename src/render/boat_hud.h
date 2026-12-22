#ifndef PROTEUS_BOAT_HUD_H
#define PROTEUS_BOAT_HUD_H

#include "render/boat_glyph.h"
#include "render/boat_ui_canvas.h"

#include <stdbool.h>

enum {
    BOAT_HUD_REARVIEW_WIDTH = 112,
    BOAT_HUD_REARVIEW_HEIGHT = 40,
    BOAT_HUD_REARVIEW_TOP = 4,
};

// Presentation-only telemetry, independent of session, physics and multiplayer ownership.
typedef struct {
    float speed_mps; // Ground-speed magnitude, including sideways/reverse motion.
    float thrust; // Actual command: -1 reverse, 0 neutral, +1 ahead (not engine response).
    float steering; // Wheel setting: -1 port, +1 starboard (not yaw or hull heading).
    bool precision; // Shift is held in active manual play.
    float reset_progress; // 0..1; zero hides the hold-to-reset prompt.
} BoatHudTelemetry;

typedef struct {
    float hull, heat, pressure, grenade_seconds, torpedo_seconds;
    unsigned torpedoes;
    bool overheated;
} BoatHudCombat;

// Raylib-free BoatUiCanvas entry points (used by SDL_GPU and the raylib adapter).
void boat_hud_draw_canvas(BoatUiCanvas *canvas, BoatHudTelemetry telemetry, int width, int height);
void boat_hud_combat_draw_canvas(BoatUiCanvas *canvas, BoatHudCombat combat, int width, int height);
void boat_hud_draw_rearview_canvas(
    BoatUiCanvas *canvas, BoatUiTexture mirror, int width, bool flip_x, bool flip_y);

// Legacy raylib wrappers (implemented in proteus_render via boat_ui_canvas_rl).
void boat_hud_combat_draw(BoatHudCombat combat, int width, int height);

// Draw at scene resolution (320x200) in a render texture, then present with the scene
// destination and nearest filtering. Composite over the scene before scaling so case
// transparency blends correctly. Anchored to the bottom edge. No retained state.
void boat_hud_draw(BoatHudTelemetry telemetry, int width, int height);

#endif
