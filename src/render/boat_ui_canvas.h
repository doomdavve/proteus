#ifndef PROTEUS_BOAT_UI_CANVAS_H
#define PROTEUS_BOAT_UI_CANVAS_H

// Raylib-free 2D UI drawing canvas, BMFont/fallback text measurement and drawing,
// scissor clamping, quad vertex packing and shared menu theme palette (RE3.4a).

#include "core/boat_types.h"
#include "platform/boat_bmfont.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct BoatUiTexture {
    uintptr_t handle; // Backend-owned handle (e.g. const GpuSdlTexture * or raylib texture id).
    int width;
    int height;
    uint32_t flags;
} BoatUiTexture;

typedef struct BoatUiFont {
    const BoatBmFont *metrics; // Owned by font loader or static boat_bmfont_fallback().
    BoatUiTexture atlas; // Point-filtered RGBA8 glyph atlas.
    int cap_top; // Cached boat_bmfont_cap_top(metrics).
    bool owns_metrics; // True if metrics was heap-allocated and must be freed on unload.
} BoatUiFont;

typedef struct BoatUiFonts {
    BoatUiFont ui; // Primary UI face (m5x7, 16px lineHeight) when loaded.
    BoatUiFont compact; // Compact instrument face (m3x6, 16px lineHeight) when loaded.
    BoatUiFont fallback; // Built-in 5x7 ASCII fallback atlas (8px lineHeight) when loaded.
} BoatUiFonts;

// Compile-time menu palette shared by the title and in-game overlays (raylib-free BoatColor).
typedef struct BoatUiThemePalette {
    BoatColor panel;
    BoatColor border;
    BoatColor edge;
    BoatColor text;
    BoatColor selected;
    BoatColor selected_text;
    BoatColor accent;
    BoatColor hint;
    BoatColor shadow;
} BoatUiThemePalette;

typedef struct BoatUiScissorRect {
    int x;
    int y;
    int width;
    int height;
    bool empty;
} BoatUiScissorRect;

// Vertex layout matching assets/shaders/sdl/fixture.vert.hlsl:
// TEXCOORD0 float2 pos, TEXCOORD1 float2 uv, TEXCOORD2 float4 color.
typedef struct BoatUiQuadVertex {
    float pos[2];
    float uv[2];
    float color[4];
} BoatUiQuadVertex;

_Static_assert(sizeof(BoatUiQuadVertex) == 8 * sizeof(float),
    "BoatUiQuadVertex must be tightly packed (32 bytes)");

typedef struct BoatUiCanvasOps {
    void (*fill_rect)(void *ctx, BoatRect rect, BoatColor color);
    void (*stroke_rect)(void *ctx, BoatRect rect, float thickness, BoatColor color);
    void (*draw_line)(void *ctx, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color);
    void (*fill_circle)(void *ctx, BoatVec2 center, float radius, BoatColor color);
    void (*stroke_circle)(void *ctx, BoatVec2 center, float radius, BoatColor color);
    void (*fill_triangle)(void *ctx, BoatVec2 a, BoatVec2 b, BoatVec2 c, BoatColor color);
    void (*draw_pixel)(void *ctx, int x, int y, BoatColor color);
    void (*draw_texture)(void *ctx, BoatUiTexture texture, BoatRect src, BoatRect dst,
        BoatColor tint, bool bilinear);
    void (*begin_scissor)(void *ctx, BoatRect rect);
    void (*end_scissor)(void *ctx);
    void (*draw_console_blur)(void *ctx, BoatUiTexture source, BoatRect src, BoatRect dst);
    // Optional legacy fallback when no BoatUiFont atlas is loaded (used by raylib GL adapter).
    void (*draw_default_text)(void *ctx, const char *text, int x, int y, int size, BoatColor color);
    int (*measure_default_text)(void *ctx, const char *text, int size);
} BoatUiCanvasOps;

typedef struct BoatUiCanvas {
    const BoatUiCanvasOps *ops;
    void *ctx;
    int width;
    int height;
    const BoatUiFonts *fonts;
    float view_x, view_y, view_zoom; // See boat_ui_canvas_view; zoom 0 draws unscaled.
} BoatUiCanvas;

static inline bool boat_ui_texture_valid(BoatUiTexture texture)
{
    return texture.handle != 0 && texture.width > 0 && texture.height > 0;
}

static inline bool boat_ui_font_valid(const BoatUiFont *font)
{
    return font != NULL && font->metrics != NULL && boat_ui_texture_valid(font->atlas);
}

// CANVAS for a panel laid out on its own grid: one unit becomes ZOOM pixels from (X, Y) on.
// Drawing then uses the panel's coordinates; CANVAS itself is unchanged.
BoatUiCanvas boat_ui_canvas_view(const BoatUiCanvas *canvas, float x, float y, float zoom);

// Compile-time menu palette (honours PROTEUS_WARM_MENU).
BoatUiThemePalette boat_ui_theme_palette(void);

// Integer glyph scale used by UI and fallback bitmap faces (keeps glyphs on whole pixels).
int boat_ui_text_scale(int size);

// Clamp RECT against [0, TARGET_WIDTH) x [0, TARGET_HEIGHT); sets empty=true if disjoint.
BoatUiScissorRect boat_ui_clamp_scissor(BoatRect rect, int target_width, int target_height);

// Intersect two clamped scissor rectangles; sets empty=true if disjoint.
BoatUiScissorRect boat_ui_intersect_scissor(BoatUiScissorRect a, BoatUiScissorRect b);

// Pack 4 textured colored quad vertices (TL, TR, BR, BL; indices 0,1,2 and 0,2,3).
// Negative src.width or src.height flips U or V cleanly, matching DrawTexturePro semantics.
void boat_ui_pack_quad(BoatRect src, int tex_width, int tex_height, BoatRect dst, BoatColor tint,
    BoatUiQuadVertex out[4]);

// Resolve a BMFont page PNG filename relative to FNT_PATH. Rejects traversal/separators in PAGE.
bool boat_bmfont_resolve_page_path(
    const char *fnt_path, const char *page_file, char *out, size_t out_size);

// Normalize an RGBA8 BMFont atlas decoded from a PNG: if the PNG had no alpha channel (all
// pixels opaque a==255, e.g. 8-bit grayscale white-on-black sheets like m5x7.png / m3x6.png),
// promote luminance into alpha with white RGB (255, 255, 255, luma) so tinting blends cleanly.
void boat_ui_prepare_bmfont_atlas(BoatImage *image);

// --- Primitive drawing helpers ---
void boat_ui_canvas_fill_rect(BoatUiCanvas *canvas, BoatRect rect, BoatColor color);
void boat_ui_canvas_fill_rect_i(
    BoatUiCanvas *canvas, int x, int y, int width, int height, BoatColor color);
void boat_ui_canvas_stroke_rect(
    BoatUiCanvas *canvas, BoatRect rect, float thickness, BoatColor color);
void boat_ui_canvas_stroke_rect_i(
    BoatUiCanvas *canvas, int x, int y, int width, int height, BoatColor color);
void boat_ui_canvas_draw_line(
    BoatUiCanvas *canvas, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color);
void boat_ui_canvas_draw_line_i(
    BoatUiCanvas *canvas, int x0, int y0, int x1, int y1, BoatColor color);
void boat_ui_canvas_fill_circle(
    BoatUiCanvas *canvas, BoatVec2 center, float radius, BoatColor color);
void boat_ui_canvas_stroke_circle(
    BoatUiCanvas *canvas, BoatVec2 center, float radius, BoatColor color);
void boat_ui_canvas_fill_triangle(
    BoatUiCanvas *canvas, BoatVec2 a, BoatVec2 b, BoatVec2 c, BoatColor color);
void boat_ui_canvas_draw_pixel(BoatUiCanvas *canvas, int x, int y, BoatColor color);
void boat_ui_canvas_draw_texture(BoatUiCanvas *canvas, BoatUiTexture texture, BoatRect src,
    BoatRect dst, BoatColor tint, bool bilinear);
void boat_ui_canvas_begin_scissor(BoatUiCanvas *canvas, BoatRect rect);
void boat_ui_canvas_end_scissor(BoatUiCanvas *canvas);
void boat_ui_canvas_console_blur(
    BoatUiCanvas *canvas, BoatUiTexture source, BoatRect src, BoatRect dst);

// --- BMFont and fallback text measurement and drawing ---
BoatBmMeasure boat_ui_font_measure(
    const BoatUiFont *font, const char *text, int scale, int spacing);
void boat_ui_font_draw(BoatUiCanvas *canvas, const BoatUiFont *font, const char *text, int x, int y,
    int scale, int spacing, BoatColor color);

// UI text matching boat_ui_width / boat_ui_text / boat_ui_compact_width / boat_ui_compact.
int boat_ui_canvas_text_width(const BoatUiCanvas *canvas, const char *text, int size);
void boat_ui_canvas_text(
    BoatUiCanvas *canvas, const char *text, int x, int y, int size, BoatColor color);
int boat_ui_canvas_compact_width(const BoatUiCanvas *canvas, const char *text);
bool boat_ui_canvas_compact(
    BoatUiCanvas *canvas, const char *text, int center, int y, BoatColor color);

// Diagnostic text (profiler / boat_profile): uses the 5x7 fallback BMFont atlas when available,
// or the backend's default text hook on legacy raylib GL.
void boat_ui_canvas_fallback_text(
    BoatUiCanvas *canvas, const char *text, int x, int y, int size, BoatColor color);

#endif
