#include "render/boat_ui_canvas.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

BoatUiThemePalette boat_ui_theme_palette(void)
{
#if PROTEUS_WARM_MENU
    return (BoatUiThemePalette) {
        .panel = { 29, 58, 83, 245 },
        .border = { 89, 153, 207, 255 },
        .edge = { 255, 224, 112, 255 },
        .text = { 255, 249, 218, 255 },
        .selected = { 255, 218, 83, 255 },
        .selected_text = { 24, 46, 68, 255 },
        .accent = { 225, 72, 62, 255 },
        .hint = { 255, 238, 171, 255 },
        .shadow = { 20, 42, 58, 230 },
    };
#else
    return (BoatUiThemePalette) {
        .panel = { 8, 32, 54, 228 },
        .border = { 61, 133, 157, 255 },
        .edge = { 142, 224, 226, 255 },
        .text = { 190, 242, 235, 255 },
        .selected = { 156, 241, 231, 255 },
        .selected_text = { 11, 40, 62, 255 },
        .accent = { 231, 128, 105, 255 },
        .hint = { 255, 196, 150, 255 },
        .shadow = { 10, 38, 57, 200 },
    };
#endif
}

int boat_ui_text_scale(int size) { return size >= 16 ? size / 8 : 1; }

BoatUiScissorRect boat_ui_clamp_scissor(BoatRect rect, int target_width, int target_height)
{
    BoatUiScissorRect out = { .empty = true };
    if (target_width <= 0 || target_height <= 0 || !isfinite(rect.x) || !isfinite(rect.y)
        || !isfinite(rect.width) || !isfinite(rect.height) || rect.width <= 0.0f
        || rect.height <= 0.0f) {
        return out;
    }

    float rx0 = floorf(rect.x);
    float ry0 = floorf(rect.y);
    float rx1 = ceilf(rect.x + rect.width);
    float ry1 = ceilf(rect.y + rect.height);

    if (rx0 < 0.0f) {
        rx0 = 0.0f;
    }
    if (ry0 < 0.0f) {
        ry0 = 0.0f;
    }
    if (rx1 > (float)target_width) {
        rx1 = (float)target_width;
    }
    if (ry1 > (float)target_height) {
        ry1 = (float)target_height;
    }

    int x0 = (int)rx0;
    int y0 = (int)ry0;
    int x1 = (int)rx1;
    int y1 = (int)ry1;
    if (x0 < 0) {
        x0 = 0;
    }
    if (y0 < 0) {
        y0 = 0;
    }
    if (x1 > target_width) {
        x1 = target_width;
    }
    if (y1 > target_height) {
        y1 = target_height;
    }
    if (x1 <= x0 || y1 <= y0) {
        return out;
    }

    out.x = x0;
    out.y = y0;
    out.width = x1 - x0;
    out.height = y1 - y0;
    out.empty = false;
    return out;
}

BoatUiScissorRect boat_ui_intersect_scissor(BoatUiScissorRect a, BoatUiScissorRect b)
{
    BoatUiScissorRect out = { .empty = true };
    if (a.empty || b.empty) {
        return out;
    }
    int x0 = a.x > b.x ? a.x : b.x;
    int y0 = a.y > b.y ? a.y : b.y;
    int ax1 = a.x + a.width;
    int bx1 = b.x + b.width;
    int ay1 = a.y + a.height;
    int by1 = b.y + b.height;
    int x1 = ax1 < bx1 ? ax1 : bx1;
    int y1 = ay1 < by1 ? ay1 : by1;
    if (x1 <= x0 || y1 <= y0) {
        return out;
    }
    out.x = x0;
    out.y = y0;
    out.width = x1 - x0;
    out.height = y1 - y0;
    out.empty = false;
    return out;
}

void boat_ui_pack_quad(BoatRect src, int tex_width, int tex_height, BoatRect dst, BoatColor tint,
    BoatUiQuadVertex out[4])
{
    if (!out) {
        return;
    }
    float u0 = 0.0f;
    float u1 = 1.0f;
    float v0 = 0.0f;
    float v1 = 1.0f;
    if (tex_width > 0 && tex_height > 0) {
        float inv_w = 1.0f / (float)tex_width;
        float inv_h = 1.0f / (float)tex_height;
        if (src.width < 0.0f) {
            float w = -src.width;
            u0 = (src.x + w) * inv_w;
            u1 = src.x * inv_w;
        } else {
            u0 = src.x * inv_w;
            u1 = (src.x + src.width) * inv_w;
        }
        if (src.height < 0.0f) {
            float h = -src.height;
            v0 = (src.y + h) * inv_h;
            v1 = src.y * inv_h;
        } else {
            v0 = src.y * inv_h;
            v1 = (src.y + src.height) * inv_h;
        }
    }

    float r = (float)tint.r / 255.0f;
    float g = (float)tint.g / 255.0f;
    float b = (float)tint.b / 255.0f;
    float a = (float)tint.a / 255.0f;
    float x0 = dst.x;
    float y0 = dst.y;
    float x1 = dst.x + dst.width;
    float y1 = dst.y + dst.height;

    out[0] = (BoatUiQuadVertex) { { x0, y0 }, { u0, v0 }, { r, g, b, a } };
    out[1] = (BoatUiQuadVertex) { { x1, y0 }, { u1, v0 }, { r, g, b, a } };
    out[2] = (BoatUiQuadVertex) { { x1, y1 }, { u1, v1 }, { r, g, b, a } };
    out[3] = (BoatUiQuadVertex) { { x0, y1 }, { u0, v1 }, { r, g, b, a } };
}

bool boat_bmfont_resolve_page_path(
    const char *fnt_path, const char *page_file, char *out, size_t out_size)
{
    if (!fnt_path || !fnt_path[0] || !page_file || !page_file[0] || !out || out_size == 0) {
        return false;
    }
    if (strchr(page_file, '/') != NULL || strchr(page_file, '\\') != NULL
        || strstr(page_file, "..") != NULL) {
        return false;
    }
    const char *slash = strrchr(fnt_path, '/');
    const char *bslash = strrchr(fnt_path, '\\');
    const char *sep = slash;
    if (bslash && (!sep || bslash > sep)) {
        sep = bslash;
    }
    if (!sep) {
        int written = snprintf(out, out_size, "%s", page_file);
        return written > 0 && (size_t)written < out_size;
    }
    size_t dir_len = (size_t)(sep - fnt_path + 1);
    int written = snprintf(out, out_size, "%.*s%s", (int)dir_len, fnt_path, page_file);
    return written > 0 && (size_t)written < out_size;
}

void boat_ui_prepare_bmfont_atlas(BoatImage *image)
{
    if (!boat_image_is_valid(image)) {
        return;
    }
    size_t count = (size_t)image->width * (size_t)image->height;
    bool has_alpha = false;
    for (size_t i = 0; i < count; ++i) {
        if (image->pixels[i * 4u + 3u] < 255u) {
            has_alpha = true;
            break;
        }
    }
    if (has_alpha) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        uint8_t *px = &image->pixels[i * 4u];
        uint8_t luma = px[0];
        if (px[1] > luma) {
            luma = px[1];
        }
        if (px[2] > luma) {
            luma = px[2];
        }
        px[0] = 255u;
        px[1] = 255u;
        px[2] = 255u;
        px[3] = luma;
    }
}

BoatUiCanvas boat_ui_canvas_view(const BoatUiCanvas *canvas, float x, float y, float zoom)
{
    BoatUiCanvas view = *canvas;
    view.view_x = x;
    view.view_y = y;
    view.view_zoom = zoom;
    return view;
}

static float view_length(const BoatUiCanvas *canvas, float length)
{
    return canvas->view_zoom > 0.0f ? length * canvas->view_zoom : length;
}

static BoatRect view_rect(const BoatUiCanvas *canvas, BoatRect rect)
{
    float zoom = canvas->view_zoom;
    return zoom > 0.0f ? (BoatRect) { canvas->view_x + rect.x * zoom,
        canvas->view_y + rect.y * zoom, rect.width * zoom, rect.height * zoom }
                       : rect;
}

static BoatVec2 view_corner(const BoatUiCanvas *canvas, BoatVec2 point)
{
    BoatRect at = view_rect(canvas, (BoatRect) { point.x, point.y, 0.0f, 0.0f });
    return (BoatVec2) { at.x, at.y };
}

// Lines and circles are positioned by the middle of a pixel, whose own middle scales too.
static BoatVec2 view_center(const BoatUiCanvas *canvas, BoatVec2 point)
{
    if (canvas->view_zoom <= 0.0f) {
        return point;
    }
    BoatVec2 at = view_corner(canvas, (BoatVec2) { point.x + 0.5f, point.y + 0.5f });
    return (BoatVec2) { at.x - 0.5f, at.y - 0.5f };
}

void boat_ui_canvas_fill_rect(BoatUiCanvas *canvas, BoatRect rect, BoatColor color)
{
    if (!canvas || !canvas->ops || !canvas->ops->fill_rect) {
        return;
    }
    if (rect.width <= 0.0f || rect.height <= 0.0f) {
        return;
    }
    canvas->ops->fill_rect(canvas->ctx, view_rect(canvas, rect), color);
}

void boat_ui_canvas_fill_rect_i(
    BoatUiCanvas *canvas, int x, int y, int width, int height, BoatColor color)
{
    boat_ui_canvas_fill_rect(
        canvas, (BoatRect) { (float)x, (float)y, (float)width, (float)height }, color);
}

void boat_ui_canvas_stroke_rect(
    BoatUiCanvas *canvas, BoatRect rect, float thickness, BoatColor color)
{
    if (!canvas || !canvas->ops || !canvas->ops->stroke_rect) {
        return;
    }
    if (rect.width <= 0.0f || rect.height <= 0.0f || thickness <= 0.0f) {
        return;
    }
    canvas->ops->stroke_rect(
        canvas->ctx, view_rect(canvas, rect), view_length(canvas, thickness), color);
}

void boat_ui_canvas_stroke_rect_i(
    BoatUiCanvas *canvas, int x, int y, int width, int height, BoatColor color)
{
    boat_ui_canvas_stroke_rect(
        canvas, (BoatRect) { (float)x, (float)y, (float)width, (float)height }, 1.0f, color);
}

void boat_ui_canvas_draw_line(
    BoatUiCanvas *canvas, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color)
{
    if (!canvas || !canvas->ops || !canvas->ops->draw_line) {
        return;
    }
    canvas->ops->draw_line(canvas->ctx, view_center(canvas, a), view_center(canvas, b),
        view_length(canvas, thickness > 0.0f ? thickness : 1.0f), color);
}

void boat_ui_canvas_draw_line_i(
    BoatUiCanvas *canvas, int x0, int y0, int x1, int y1, BoatColor color)
{
    boat_ui_canvas_draw_line(canvas, (BoatVec2) { (float)x0, (float)y0 },
        (BoatVec2) { (float)x1, (float)y1 }, 1.0f, color);
}

void boat_ui_canvas_fill_circle(
    BoatUiCanvas *canvas, BoatVec2 center, float radius, BoatColor color)
{
    if (!canvas || !canvas->ops || !canvas->ops->fill_circle || radius <= 0.0f) {
        return;
    }
    canvas->ops->fill_circle(
        canvas->ctx, view_center(canvas, center), view_length(canvas, radius), color);
}

void boat_ui_canvas_stroke_circle(
    BoatUiCanvas *canvas, BoatVec2 center, float radius, BoatColor color)
{
    if (!canvas || !canvas->ops || !canvas->ops->stroke_circle || radius <= 0.0f) {
        return;
    }
    canvas->ops->stroke_circle(
        canvas->ctx, view_center(canvas, center), view_length(canvas, radius), color);
}

void boat_ui_canvas_fill_triangle(
    BoatUiCanvas *canvas, BoatVec2 a, BoatVec2 b, BoatVec2 c, BoatColor color)
{
    if (!canvas || !canvas->ops || !canvas->ops->fill_triangle) {
        return;
    }
    canvas->ops->fill_triangle(
        canvas->ctx, view_corner(canvas, a), view_corner(canvas, b), view_corner(canvas, c), color);
}

void boat_ui_canvas_draw_pixel(BoatUiCanvas *canvas, int x, int y, BoatColor color)
{
    if (!canvas || !canvas->ops) {
        return;
    }
    if (canvas->ops->draw_pixel && canvas->view_zoom <= 0.0f) {
        canvas->ops->draw_pixel(canvas->ctx, x, y, color);
    } else {
        boat_ui_canvas_fill_rect_i(canvas, x, y, 1, 1, color);
    }
}

void boat_ui_canvas_draw_texture(BoatUiCanvas *canvas, BoatUiTexture texture, BoatRect src,
    BoatRect dst, BoatColor tint, bool bilinear)
{
    if (!canvas || !canvas->ops || !canvas->ops->draw_texture || !boat_ui_texture_valid(texture)) {
        return;
    }
    if (dst.width <= 0.0f || dst.height <= 0.0f) {
        return;
    }
    canvas->ops->draw_texture(canvas->ctx, texture, src, view_rect(canvas, dst), tint, bilinear);
}

void boat_ui_canvas_begin_scissor(BoatUiCanvas *canvas, BoatRect rect)
{
    if (!canvas || !canvas->ops || !canvas->ops->begin_scissor) {
        return;
    }
    canvas->ops->begin_scissor(canvas->ctx, view_rect(canvas, rect));
}

void boat_ui_canvas_end_scissor(BoatUiCanvas *canvas)
{
    if (!canvas || !canvas->ops || !canvas->ops->end_scissor) {
        return;
    }
    canvas->ops->end_scissor(canvas->ctx);
}

void boat_ui_canvas_console_blur(
    BoatUiCanvas *canvas, BoatUiTexture source, BoatRect src, BoatRect dst)
{
    if (!canvas || !canvas->ops || !boat_ui_texture_valid(source) || dst.width <= 0.0f
        || dst.height <= 0.0f) {
        return;
    }
    dst = view_rect(canvas, dst);
    if (canvas->ops->draw_console_blur) {
        canvas->ops->draw_console_blur(canvas->ctx, source, src, dst);
    } else if (canvas->ops->draw_texture) {
        canvas->ops->draw_texture(
            canvas->ctx, source, src, dst, (BoatColor) { 255, 255, 255, 255 }, true);
    }
}

static void draw_default_text(
    BoatUiCanvas *canvas, const char *text, int x, int y, int size, BoatColor color)
{
    BoatVec2 at = view_corner(canvas, (BoatVec2) { (float)x, (float)y });
    canvas->ops->draw_default_text(
        canvas->ctx, text, (int)at.x, (int)at.y, (int)view_length(canvas, (float)size), color);
}

static uint32_t next_utf8_cp(const char **cursor)
{
    const unsigned char *s = (const unsigned char *)*cursor;
    unsigned char b0 = s[0];
    if (b0 < 0x80u) {
        *cursor += 1;
        return b0;
    }
    if ((b0 & 0xE0u) == 0xC0u && (s[1] & 0xC0u) == 0x80u) {
        *cursor += 2;
        uint32_t cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
        return cp >= 0x80u ? cp : (uint32_t)'?';
    }
    if ((b0 & 0xF0u) == 0xE0u && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u) {
        *cursor += 3;
        uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6)
            | (uint32_t)(s[2] & 0x3Fu);
        return cp >= 0x800u ? cp : (uint32_t)'?';
    }
    if ((b0 & 0xF8u) == 0xF0u && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u
        && (s[3] & 0xC0u) == 0x80u) {
        *cursor += 4;
        uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(s[1] & 0x3Fu) << 12)
            | ((uint32_t)(s[2] & 0x3Fu) << 6) | (uint32_t)(s[3] & 0x3Fu);
        return cp >= 0x10000u && cp <= 0x10FFFFu ? cp : (uint32_t)'?';
    }
    *cursor += 1;
    return (uint32_t)'?';
}

BoatBmMeasure boat_ui_font_measure(const BoatUiFont *font, const char *text, int scale, int spacing)
{
    if (!font || !font->metrics) {
        return (BoatBmMeasure) { 0 };
    }
    return boat_bmfont_measure_text(font->metrics, text, scale, spacing);
}

void boat_ui_font_draw(BoatUiCanvas *canvas, const BoatUiFont *font, const char *text, int x, int y,
    int scale, int spacing, BoatColor color)
{
    if (!canvas || !boat_ui_font_valid(font) || !text || !text[0] || scale <= 0) {
        return;
    }
    const BoatBmFont *bm = font->metrics;
    const BoatBmGlyph *qmark = boat_bmfont_find_glyph(bm, (uint32_t)'?');
    const BoatBmGlyph *space = boat_bmfont_find_glyph(bm, (uint32_t)' ');

    int pen_x = x;
    int pen_y = y;
    uint32_t prev = 0;

    const char *p = text;
    while (*p != '\0') {
        uint32_t cp = next_utf8_cp(&p);
        if (cp == (uint32_t)'\n') {
            pen_x = x;
            pen_y += bm->line_height * scale;
            prev = 0;
            continue;
        }
        const BoatBmGlyph *g = boat_bmfont_find_glyph(bm, cp);
        if (!g) {
            g = qmark ? qmark : space;
        }
        if (g) {
            if (prev != 0 && bm->kerning_count > 0) {
                pen_x += boat_bmfont_kerning(bm, prev, g->id) * scale;
            }
            if (cp != (uint32_t)' ' && g->width > 0 && g->height > 0) {
                BoatRect src = {
                    (float)g->x,
                    (float)g->y,
                    (float)g->width,
                    (float)g->height,
                };
                BoatRect dst = {
                    (float)(pen_x + g->xoffset * scale),
                    (float)(pen_y + g->yoffset * scale),
                    (float)(g->width * scale),
                    (float)(g->height * scale),
                };
                boat_ui_canvas_draw_texture(canvas, font->atlas, src, dst, color, false);
            }
            int adv = g->xadvance > 0 ? g->xadvance : (g->width + g->xoffset);
            pen_x += adv * scale + spacing;
            prev = g->id;
        }
    }
}

int boat_ui_canvas_text_width(const BoatUiCanvas *canvas, const char *text, int size)
{
    if (!text || !text[0]) {
        return 0;
    }
    int scale = boat_ui_text_scale(size);
    if (canvas && canvas->fonts && boat_ui_font_valid(&canvas->fonts->ui)) {
        return boat_bmfont_text_width(canvas->fonts->ui.metrics, text, scale);
    }
    if (canvas && canvas->ops && canvas->ops->measure_default_text) {
        return canvas->ops->measure_default_text(canvas->ctx, text, size);
    }
    return boat_bmfont_text_width(boat_bmfont_fallback(), text, scale);
}

void boat_ui_canvas_text(
    BoatUiCanvas *canvas, const char *text, int x, int y, int size, BoatColor color)
{
    if (!canvas || !text || !text[0]) {
        return;
    }
    int scale = boat_ui_text_scale(size);
    if (canvas->fonts && boat_ui_font_valid(&canvas->fonts->ui)) {
        const BoatUiFont *ui = &canvas->fonts->ui;
        boat_ui_font_draw(canvas, ui, text, x, y - ui->cap_top * scale, scale, 0, color);
        return;
    }
    if (canvas->ops && canvas->ops->draw_default_text) {
        draw_default_text(canvas, text, x, y, size, color);
        return;
    }
    if (canvas->fonts && boat_ui_font_valid(&canvas->fonts->fallback)) {
        const BoatUiFont *fb = &canvas->fonts->fallback;
        boat_ui_font_draw(canvas, fb, text, x, y - fb->cap_top * scale, scale, 0, color);
    }
}

int boat_ui_canvas_compact_width(const BoatUiCanvas *canvas, const char *text)
{
    if (!text || !text[0]) {
        return 0;
    }
    // Headless callers can lay out console input without loading a font or opening a window.
    if (!canvas || !canvas->fonts || !boat_ui_font_valid(&canvas->fonts->compact)) {
        return (int)strlen(text) * 4;
    }
    return boat_bmfont_text_width(canvas->fonts->compact.metrics, text, 1);
}

bool boat_ui_canvas_compact(
    BoatUiCanvas *canvas, const char *text, int center, int y, BoatColor color)
{
    if (!canvas || !text || !canvas->fonts || !boat_ui_font_valid(&canvas->fonts->compact)) {
        return false;
    }
    const BoatUiFont *compact = &canvas->fonts->compact;
    int width = boat_bmfont_text_width(compact->metrics, text, 1);
    boat_ui_font_draw(canvas, compact, text, center - width / 2, y - compact->cap_top, 1, 0, color);
    return true;
}

void boat_ui_canvas_fallback_text(
    BoatUiCanvas *canvas, const char *text, int x, int y, int size, BoatColor color)
{
    if (!canvas || !text || !text[0]) {
        return;
    }
    if (canvas->fonts && boat_ui_font_valid(&canvas->fonts->fallback)) {
        int scale = boat_ui_text_scale(size);
        const BoatUiFont *fb = &canvas->fonts->fallback;
        boat_ui_font_draw(canvas, fb, text, x, y - fb->cap_top * scale, scale, 0, color);
        return;
    }
    if (canvas->ops && canvas->ops->draw_default_text) {
        draw_default_text(canvas, text, x, y, size, color);
    }
}
