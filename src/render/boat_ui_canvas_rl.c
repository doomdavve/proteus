#include "render/boat_ui_canvas_rl.h"

#include "render/boat_course_hud.h"
#include "render/boat_hud.h"
#include "render/boat_raylib_types.h"
#include "render/boat_voyage_view.h"
#include "render/profiler.h"

enum {
    BOAT_UI_RL_SCISSOR_MAX = 16,
};

static BoatUiScissorRect rl_scissor_stack[BOAT_UI_RL_SCISSOR_MAX];
static int rl_scissor_depth;

BoatUiTexture boat_ui_texture_from_rl(Texture2D texture)
{
    if (texture.id == 0 || texture.width <= 0 || texture.height <= 0) {
        return (BoatUiTexture) { 0 };
    }
    return (BoatUiTexture) {
        .handle = (uintptr_t)texture.id,
        .width = texture.width,
        .height = texture.height,
        .flags = 0u,
    };
}

static Texture2D texture_to_rl(BoatUiTexture texture)
{
    return (Texture2D) {
        .id = (unsigned int)texture.handle,
        .width = texture.width,
        .height = texture.height,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
    };
}

static void rl_fill_rect(void *ctx, BoatRect rect, BoatColor color)
{
    (void)ctx;
    DrawRectangleRec(boat_rect_to_rl(rect), boat_color_to_rl(color));
}

static void rl_stroke_rect(void *ctx, BoatRect rect, float thickness, BoatColor color)
{
    (void)ctx;
    DrawRectangleLinesEx(boat_rect_to_rl(rect), thickness, boat_color_to_rl(color));
}

static void rl_draw_line(void *ctx, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color)
{
    (void)ctx;
    if (thickness <= 1.0f) {
        DrawLineV(boat_vec2_to_rl(a), boat_vec2_to_rl(b), boat_color_to_rl(color));
    } else {
        DrawLineEx(boat_vec2_to_rl(a), boat_vec2_to_rl(b), thickness, boat_color_to_rl(color));
    }
}

static void rl_fill_circle(void *ctx, BoatVec2 center, float radius, BoatColor color)
{
    (void)ctx;
    DrawCircleV(boat_vec2_to_rl(center), radius, boat_color_to_rl(color));
}

static void rl_stroke_circle(void *ctx, BoatVec2 center, float radius, BoatColor color)
{
    (void)ctx;
    DrawCircleLines((int)center.x, (int)center.y, radius, boat_color_to_rl(color));
}

static void rl_fill_triangle(void *ctx, BoatVec2 a, BoatVec2 b, BoatVec2 c, BoatColor color)
{
    (void)ctx;
    DrawTriangle(
        boat_vec2_to_rl(a), boat_vec2_to_rl(b), boat_vec2_to_rl(c), boat_color_to_rl(color));
}

static void rl_draw_pixel(void *ctx, int x, int y, BoatColor color)
{
    (void)ctx;
    DrawPixel(x, y, boat_color_to_rl(color));
}

static void rl_draw_texture(
    void *ctx, BoatUiTexture texture, BoatRect src, BoatRect dst, BoatColor tint, bool bilinear)
{
    (void)ctx;
    Texture2D rl_tex = texture_to_rl(texture);
    SetTextureFilter(rl_tex, bilinear ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
    DrawTexturePro(rl_tex, boat_rect_to_rl(src), boat_rect_to_rl(dst), (Vector2) { 0, 0 }, 0.0f,
        boat_color_to_rl(tint));
}

static void rl_begin_scissor(void *ctx, BoatRect rect)
{
    (void)ctx;
    int tw = GetScreenWidth();
    int th = GetScreenHeight();
    BoatUiScissorRect clamped = boat_ui_clamp_scissor(rect, tw > 0 ? tw : 4096, th > 0 ? th : 4096);
    if (rl_scissor_depth > 0) {
        clamped = boat_ui_intersect_scissor(rl_scissor_stack[rl_scissor_depth - 1], clamped);
    }
    if (rl_scissor_depth < BOAT_UI_RL_SCISSOR_MAX) {
        rl_scissor_stack[rl_scissor_depth++] = clamped;
    }
    if (clamped.empty) {
        BeginScissorMode(0, 0, 0, 0);
    } else {
        BeginScissorMode(clamped.x, clamped.y, clamped.width, clamped.height);
    }
}

static void rl_end_scissor(void *ctx)
{
    (void)ctx;
    if (rl_scissor_depth > 0) {
        --rl_scissor_depth;
    }
    if (rl_scissor_depth > 0) {
        BoatUiScissorRect parent = rl_scissor_stack[rl_scissor_depth - 1];
        if (parent.empty) {
            BeginScissorMode(0, 0, 0, 0);
        } else {
            BeginScissorMode(parent.x, parent.y, parent.width, parent.height);
        }
    } else {
        EndScissorMode();
    }
}

static void rl_draw_console_blur(void *ctx, BoatUiTexture source, BoatRect src, BoatRect dst)
{
    rl_draw_texture(ctx, source, src, dst, (BoatColor) { 255, 255, 255, 255 }, true);
}

static void rl_draw_default_text(
    void *ctx, const char *text, int x, int y, int size, BoatColor color)
{
    (void)ctx;
    DrawText(text, x, y, size, boat_color_to_rl(color));
}

static int rl_measure_default_text(void *ctx, const char *text, int size)
{
    (void)ctx;
    return MeasureText(text, size);
}

static const BoatUiCanvasOps rl_canvas_ops = {
    .fill_rect = rl_fill_rect,
    .stroke_rect = rl_stroke_rect,
    .draw_line = rl_draw_line,
    .fill_circle = rl_fill_circle,
    .stroke_circle = rl_stroke_circle,
    .fill_triangle = rl_fill_triangle,
    .draw_pixel = rl_draw_pixel,
    .draw_texture = rl_draw_texture,
    .begin_scissor = rl_begin_scissor,
    .end_scissor = rl_end_scissor,
    .draw_console_blur = rl_draw_console_blur,
    .draw_default_text = rl_draw_default_text,
    .measure_default_text = rl_measure_default_text,
};

BoatUiCanvas boat_ui_canvas_rl(int width, int height, const BoatUiFonts *fonts)
{
    return (BoatUiCanvas) {
        .ops = &rl_canvas_ops,
        .ctx = NULL,
        .width = width,
        .height = height,
        .fonts = fonts,
    };
}

BoatUiCanvas boat_ui_canvas_rl_current(int width, int height)
{
    return boat_ui_canvas_rl(width, height, boat_ui_rl_fonts());
}

void boat_hud_draw(BoatHudTelemetry telemetry, int width, int height)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    boat_hud_draw_canvas(&canvas, telemetry, width, height);
}

void boat_hud_combat_draw(BoatHudCombat combat, int width, int height)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    boat_hud_combat_draw_canvas(&canvas, combat, width, height);
}

void boat_course_hud(const BoatCourse *course, BoatVec2 position, int width)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, GetScreenHeight());
    boat_course_hud_canvas(&canvas, course, position, width);
}

void boat_voyage_hud(const BoatVoyage *voyage, const Boat *boat, double time, int width)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, GetScreenHeight());
    boat_voyage_hud_canvas(&canvas, voyage, boat, time, width);
}

void profiler_draw(const Profiler *profiler, const ProfilerSnapshot *snapshot, VirtualSize size)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(GetScreenWidth(), GetScreenHeight());
    profiler_draw_canvas(&canvas, profiler, snapshot, size);
}
