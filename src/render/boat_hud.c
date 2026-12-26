#include "render/boat_hud.h"

#include "core/boat_throttle.h"
#include "core/boat_types.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const BoatColor face = { 20, 34, 39, 170 };
static const BoatColor ink = { 218, 223, 202, 255 };
static const BoatColor muted = { 133, 158, 153, 255 };
static const BoatColor ahead = { 118, 196, 178, 255 };
static const BoatColor amber = { 233, 180, 104, 255 };

typedef struct {
    BoatUiCanvas *canvas;
    int x, y;
} Panel;

static float bounded(float value, float low, float high)
{
    return isfinite(value) ? fmaxf(low, fminf(high, value)) : 0;
}

static void box(Panel p, int x, int y, int w, int h, BoatColor color)
{
    boat_ui_canvas_fill_rect_i(p.canvas, p.x + x, p.y + y, w, h, color);
}

// Rasterize on whole framebuffer pixels, including diagonal needles and circular bezels.
static void line(Panel p, int x, int y, int end_x, int end_y, BoatColor color)
{
    int dx = abs(end_x - x), sx = x < end_x ? 1 : -1;
    int dy = -abs(end_y - y), sy = y < end_y ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        box(p, x, y, 1, 1, color);
        if (x == end_x && y == end_y)
            break;
        int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x += sx;
        }
        if (twice <= dx) {
            error += dx;
            y += sy;
        }
    }
}

static void circle(Panel p, int x, int y, int radius, BoatColor color)
{
    for (int row = -radius; row <= radius; ++row) {
        int half = (int)sqrtf((float)(radius * radius - row * row));
        box(p, x - half, y + row, half * 2 + 1, 1, color);
    }
}

// The compact UI font when loaded; otherwise the three-by-five lettering, one scene pixel per
// stroke.
static void label(Panel p, const char *text, int x, int y, BoatColor color)
{
    if (boat_ui_canvas_compact(p.canvas, text, p.x + x, p.y + y, color))
        return;
    int left = x - ((int)strlen(text) * 4 - 1) / 2;
    for (const char *c = text; *c; ++c, left += 4) {
        const char *rows = boat_hud_glyph(*c);
        for (int row = 0; rows && row < 5; ++row)
            for (int col = 0; col < 3; ++col)
                if ((rows[row] - '0') & (4 >> col))
                    box(p, left + col, y + row, 1, 1, color);
    }
}

static void radial(Panel p, int x, int y, float angle, int inner, int outer, BoatColor color)
{
    float radians = angle * .01745329252f;
    line(p, x + (int)roundf(sinf(radians) * inner), y - (int)roundf(cosf(radians) * inner),
        x + (int)roundf(sinf(radians) * outer), y - (int)roundf(cosf(radians) * outer), color);
}

static void housing(Panel p, int width, int inset)
{
    box(p, 1, 2, width, 44, (BoatColor) { 4, 11, 15, 110 });
    box(p, 0, 0, width, 44, (BoatColor) { 56, 74, 77, 130 });
    box(p, 1, 1, width - 2, 1, (BoatColor) { 153, 166, 157, 255 });
    box(p, 2, 3, width - 4, 38, face);
    for (int x = inset + 4; x <= width - inset - 4; x += width - 2 * inset - 8)
        for (int y = 5; y <= 39; y += 34) {
            box(p, x - 1, y - 1, 3, 3, muted);
            line(p, x - 1, y + 1, x + 1, y - 1, face);
        }
}

void boat_hud_draw_canvas(BoatUiCanvas *canvas, BoatHudTelemetry telemetry, int width, int height)
{
    if (!canvas || width < 168 || height < 80)
        return;
    int drawer = telemetry.reset_progress > 0 ? 0 : boat_radio_view_width(telemetry.radio);
    bool stacked = telemetry.combat || width < 166 + BOAT_RADIO_DRAWER_WIDTH;
    Panel p = { canvas, (width - 166) / 2, height - 46 };
    int wing = stacked ? 0 : drawer / 2;
    Panel frame = { canvas, p.x - wing, p.y };
    housing(frame, 166 + 2 * wing, wing);
    if (stacked && drawer > 8 && p.y >= 44) {
        Panel radio = { canvas, width > 286 ? (width - 282) / 2 : 0, p.y - 44 };
        housing(radio, drawer, 0);
        boat_radio_view_draw(canvas, radio.x, radio.y, drawer / 2, 0, telemetry.radio);
    } else if (wing) {
        line(p, 0, 5, 0, 39, (BoatColor) { 43, 61, 65, 255 });
        line(p, 165, 5, 165, 39, (BoatColor) { 43, 61, 65, 255 });
        boat_radio_view_draw(canvas, frame.x, frame.y, wing, 166, telemetry.radio);
    }
    float thrust = bounded(telemetry.thrust, -1, 1);
    float steering = bounded(telemetry.steering, -1, 1);
    float knots = bounded(telemetry.speed_mps, 0, 999) * 1.94384449f;
    BoatColor thrust_color = thrust < -.005f ? amber : ahead;

    line(p, 54, 8, 54, 36, (BoatColor) { 43, 61, 65, 255 });
    line(p, 112, 8, 112, 36, (BoatColor) { 43, 61, 65, 255 });

    label(p, "THRUST", 28, 7, muted);
    // Give each detent distinct travel, including the low-power docking settings.
    box(p, 26, 14, 5, 23, (BoatColor) { 8, 20, 25, 255 });
    int travel = (int)roundf(boat_throttle_position(thrust) * 11);
    box(p, 28, travel < 0 ? 25 + travel : 25, 1, abs(travel), thrust_color);
    for (int i = 0; i < BOAT_THROTTLE_COUNT; ++i) {
        int y = 25 + (int)roundf(boat_throttle_position(boat_throttle_setting(i)) * 11);
        line(p, 20, y, 23, y, muted);
    }
    line(p, 24, 25, 33, 25, muted);
    box(p, 24, 24 + travel, 9, 3, ink);
    box(p, 25, 25 + travel, 7, 1, thrust_color);
    label(p, "F", 39, 12, ahead);
    label(p, "N", 39, 23, muted);
    label(p, "R", 39, 34, amber);

    circle(p, 83, 22, 20, muted);
    circle(p, 83, 22, 19, (BoatColor) { 8, 21, 26, 255 });
    circle(p, 83, 22, 17, face);
    for (int tick = 0; tick <= 12; ++tick)
        radial(p, 83, 22, -130 + tick * (260.0f / 12), tick % 2 ? 17 : 15, 18, muted);
    label(p, "SPEED", 83, 12, muted);
    radial(p, 83, 22, -130 + bounded(knots / 60, 0, 1) * 260, -3, 14, amber);
    circle(p, 83, 22, 2, ink);

    label(p, "STEER", 139, 7, muted);
    for (int tick = -2; tick <= 2; ++tick)
        radial(p, 139, 27, tick * 32.0f, 10, 12, muted);
    radial(p, 139, 27, steering * 64, 0, 11, ahead);
    circle(p, 139, 27, 1, ink);
    label(p, "P", 122, 22, muted);
    label(p, "S", 156, 22, muted);
    if (telemetry.precision)
        label(p, "PRECISION", stacked && drawer ? 139 : 83, -8, ahead);
    float progress = bounded(telemetry.reset_progress, 0, 1);
    if (progress > 0) {
        box(p, 45, -22, 76, 12, face);
        label(p, "HOLD: RESET", 83, -21, amber);
        box(p, 47, -13, 72, 2, muted);
        box(p, 47, -13, (int)roundf(72 * progress), 2, amber);
    }
}

static void instrument(Panel p)
{
    box(p, 1, 2, 54, 44, (BoatColor) { 4, 11, 15, 110 });
    box(p, 0, 0, 54, 44, (BoatColor) { 56, 74, 77, 130 });
    box(p, 1, 1, 52, 1, (BoatColor) { 153, 166, 157, 255 });
    box(p, 2, 3, 50, 38, face);
    box(p, 4, 5, 2, 2, muted);
    box(p, 48, 37, 2, 2, muted);
}

void boat_hud_combat_draw_canvas(BoatUiCanvas *canvas, BoatHudCombat combat, int width, int height)
{
    if (!canvas || width < 286 || height < 80)
        return;
    Panel hull = { canvas, (width - 166) / 2 - 58, height - 46 };
    Panel weapons = { canvas, (width - 166) / 2 + 170, height - 46 };
    instrument(hull);
    instrument(weapons);
    label(hull, "HULL", 27, 7, muted);
    float health = bounded(combat.hull, 0, 100);
    BoatColor color = health <= 30 ? amber : ahead;
    char text[24];
    snprintf(text, sizeof(text), "%.0f", health);
    label(hull, text, 27, 17, color);
    for (int i = 0; i < 10; ++i)
        box(hull, 8 + i * 4, 25, 3, 4, health >= (float)(i + 1) * 10 ? color : muted);
    label(hull, "HEEL", 19, 34, muted);
    box(hull, 32, 34, 13, 4, muted);
    box(hull, 32, 34, (int)(13 * bounded(combat.pressure, 0, 1)), 4, amber);
    label(weapons,
        combat.overheated  ? "COOL"
            : combat.touch ? "WATER"
                           : "SPACE",
        27, 7, combat.overheated ? amber : muted);
    box(weapons, 8, 15, 38, 3, muted);
    box(weapons, 8, 15, (int)(38 * bounded(combat.heat, 0, 1)), 3, amber);
    const char *wave = combat.touch ? "WAVE" : "E";
    if (combat.grenade_seconds > 0)
        snprintf(text, sizeof(text), "%s %.1f", wave, combat.grenade_seconds);
    else
        snprintf(text, sizeof(text), "%s READY", wave);
    label(weapons, text, 27, 23, combat.grenade_seconds > 0 ? muted : ahead);
    snprintf(text, sizeof(text), "%s %u", combat.touch ? "TORPEDO" : "Q", combat.torpedoes);
    label(weapons, text, 27, 33, combat.torpedoes && combat.torpedo_seconds <= 0 ? ahead : amber);
}

void boat_hud_draw_rearview_canvas(
    BoatUiCanvas *canvas, BoatUiTexture mirror, int width, bool flip_x, bool flip_y)
{
    if (!canvas || !boat_ui_texture_valid(mirror) || width < BOAT_HUD_REARVIEW_WIDTH + 6)
        return;
    int x = (width - BOAT_HUD_REARVIEW_WIDTH) / 2;
    int y = BOAT_HUD_REARVIEW_TOP;
    boat_ui_canvas_fill_rect_i(canvas, x - 3, y - 3, BOAT_HUD_REARVIEW_WIDTH + 6,
        BOAT_HUD_REARVIEW_HEIGHT + 6, (BoatColor) { 8, 20, 25, 255 });
    boat_ui_canvas_fill_rect_i(
        canvas, x - 2, y - 2, BOAT_HUD_REARVIEW_WIDTH + 4, BOAT_HUD_REARVIEW_HEIGHT + 4, muted);
    BoatRect src = {
        0.0f,
        0.0f,
        flip_x ? -(float)mirror.width : (float)mirror.width,
        flip_y ? -(float)mirror.height : (float)mirror.height,
    };
    BoatRect dst
        = { (float)x, (float)y, (float)BOAT_HUD_REARVIEW_WIDTH, (float)BOAT_HUD_REARVIEW_HEIGHT };
    boat_ui_canvas_draw_texture(
        canvas, mirror, src, dst, (BoatColor) { 255, 255, 255, 255 }, false);
}
