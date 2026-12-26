#include "render/boat_hud.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    BoatImage image;
    int bottom;
} Target;

static void clip(void *ctx, BoatRect rect)
{
    Target *target = ctx;
    target->bottom = (int)(rect.y + rect.height);
}

static void unclip(void *ctx)
{
    Target *target = ctx;
    target->bottom = target->image.height;
}

// The radio uses just solid rectangles and point-sampled, one-to-one font quads.
static void fill(void *ctx, BoatRect dst, BoatColor color)
{
    Target *target = ctx;
    BoatImage *image = &target->image;
    if (dst.x < 0 || dst.y < 0 || dst.x + dst.width > image->width
        || dst.y + dst.height > image->height)
        abort();
    for (int y = (int)dst.y; y < target->bottom && y < (int)(dst.y + dst.height); ++y)
        for (int x = (int)dst.x; x < (int)(dst.x + dst.width); ++x)
            memcpy(image->pixels + 4 * (image->width * y + x), &color, 4);
}

static void glyph(
    void *ctx, BoatUiTexture texture, BoatRect src, BoatRect dst, BoatColor tint, bool bilinear)
{
    const BoatImage *atlas = (const BoatImage *)texture.handle;
    if (bilinear || src.width != dst.width || src.height != dst.height)
        return;
    for (int y = 0; y < (int)src.height; ++y)
        for (int x = 0; x < (int)src.width; ++x)
            if (atlas->pixels[4 * (atlas->width * ((int)src.y + y) + (int)src.x + x) + 3])
                fill(ctx, (BoatRect) { dst.x + x, dst.y + y, 1, 1 }, tint);
}

static bool check(const BoatUiFonts *fonts, int width, int height, const char *path)
{
    Target target = { .bottom = height };
    if (!boat_image_alloc(&target.image, width, height))
        return false;
    static const BoatUiCanvasOps ops = {
        .fill_rect = fill, .draw_texture = glyph, .begin_scissor = clip, .end_scissor = unclip
    };
    BoatUiCanvas canvas
        = { .ops = &ops, .ctx = &target, .fonts = fonts, .width = width, .height = height };
    BoatHudTelemetry hud
        = { .radio = { .text = "Welcome to SALTVIK, skipper. 17:45, 12 knots.", .remaining = 4 } };
    int top = height - 46;
    bool ok = true;
    uint8_t *pixels = target.image.pixels;
    size_t stride = width * 4;
    uint8_t *idle = malloc(46 * stride);
    if (!idle)
        abort();
    boat_hud_draw_canvas(&canvas, hud, width, height);
    memcpy(idle, pixels + top * stride, 46 * stride);

    // Check both directions and the entire instrument case, including the trim.
    for (int frame = 0; frame <= 48; ++frame) {
        hud.radio.elapsed = frame <= 24 ? frame * .01f : 4;
        hud.radio.remaining = frame <= 24 ? 4 : (48 - frame) * .01f;
        memset(pixels, 0, stride * height);
        boat_hud_draw_canvas(&canvas, hud, width, height);
        ok = ok && target.bottom == height && !memcmp(idle, pixels + top * stride, 46 * stride);
        int rise = 0;
        for (int y = 0; y < top; ++y)
            if (pixels[y * stride + 4 * (width / 2) + 3]) {
                rise = top - y;
                break;
            }
        ok = ok && rise <= BOAT_RADIO_STRIP_HEIGHT;
        if (frame % 12 == 0)
            ok = ok && rise == (frame <= 24 ? frame : 48 - frame) * BOAT_RADIO_STRIP_HEIGHT / 24;
    }
    free(idle);

    hud.radio.elapsed = 1;
    hud.radio.remaining = 3;
    hud.radio.level = 1;
    boat_hud_draw_canvas(&canvas, hud, width, height);
    BoatColor ink = boat_ui_theme_palette().text, amber = { 253, 183, 74, 255 };
    int caption_pixels = 0, peak = 0;
    for (int i = 0; i < width * top; ++i) {
        caption_pixels += !memcmp(pixels + i * 4, &ink, 4);
        peak += !memcmp(pixels + i * 4, &amber, 4);
    }
    ok = ok && caption_pixels > 200 && peak > 0;
    if (path)
        ok = ok && boat_image_save_png_file(&target.image, path);

    hud.radio.level = 0;
    boat_hud_draw_canvas(&canvas, hud, width, height);
    for (int i = 0; i < width * top; ++i)
        if (!memcmp(pixels + i * 4, &amber, 4))
            ok = false;

    // A long name pages on the low grid, with the time and speed together.
    if (width == 320) {
        hud.radio.text = "Welcome to LONGUNBROKENPLACENAME, skipper. 17:45, 12 knots.";
        hud.radio.elapsed = 3;
        hud.radio.remaining = 1;
        memset(pixels, 0, stride * height);
        boat_hud_draw_canvas(&canvas, hud, width, height);
        int reading_pixels = 0;
        for (int i = 0; i < width * top; ++i)
            reading_pixels += !memcmp(pixels + i * 4, &ink, 4);
        memset(pixels, 0, stride * height);
        boat_ui_canvas_text(&canvas, "17:45, 12 knots.", 0, 0, 10, ink);
        for (int i = 0; i < width * top; ++i)
            reading_pixels -= !memcmp(pixels + i * 4, &ink, 4);
        ok = ok && reading_pixels == 0;
    }
    boat_image_free(&target.image);
    return ok;
}

int main(int argc, char **argv)
{
    BoatBmFont font;
    BoatImage atlas;
    if (!boat_bmfont_load_file("assets/fonts/m5x7.fnt", &font)
        || !boat_image_load_png_file("assets/fonts/m5x7.png", &atlas))
        return 1;
    boat_ui_prepare_bmfont_atlas(&atlas);
    BoatUiFonts fonts = { .ui = { .metrics = &font,
                              .atlas = { (uintptr_t)&atlas, atlas.width, atlas.height, 0 },
                              .cap_top = boat_bmfont_cap_top(&font) } };
    bool ok = check(&fonts, 320, 200, argc > 1 ? argv[1] : NULL) && check(&fonts, 640, 400, NULL);
    boat_image_free(&atlas);
    boat_bmfont_free(&font);
    return ok ? 0 : 1;
}
