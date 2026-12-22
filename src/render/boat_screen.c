#include "render/boat_screen.h"

#include "render/boat_raylib_types.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_ui_canvas_rl.h"
#include "rlgl.h"

BoatScreenLayout boat_screen_layout(BoatResolution resolution, int logical_width,
    int logical_height, int screen_width, int screen_height)
{
    BoatScreenMetrics m = boat_screen_metrics(
        resolution, logical_width, logical_height, screen_width, screen_height);
    return (BoatScreenLayout) {
        .scale = m.scale,
        .destination = boat_rect_to_rl(m.destination),
        .scene_scale = m.scene_scale,
        .scene_width = m.scene_width,
        .scene_height = m.scene_height,
        .reflection_width = m.reflection_width,
        .reflection_height = m.reflection_height,
        .scene_filtered = m.scene_filtered,
    };
}

void boat_screen_begin_overlay(void)
{
    ClearBackground(BLANK);
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA,
        RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
}

void boat_screen_end_overlay(void) { EndBlendMode(); }

void boat_screen_present_overlay(const BoatScreenLayout *layout, Texture2D scene, Texture2D overlay)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl(GetScreenWidth(), GetScreenHeight(), NULL);
    BoatRect dst = boat_rect_from_rl(layout->destination);
    BoatColor white = { 255, 255, 255, 255 };
    boat_ui_canvas_draw_texture(&canvas, boat_ui_texture_from_rl(scene),
        (BoatRect) { 0.0f, 0.0f, -(float)scene.width, -(float)scene.height }, dst, white,
        layout->scene_filtered);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    boat_ui_canvas_draw_texture(&canvas, boat_ui_texture_from_rl(overlay),
        (BoatRect) { 0.0f, 0.0f, (float)overlay.width, -(float)overlay.height }, dst, white, false);
    EndBlendMode();
}
