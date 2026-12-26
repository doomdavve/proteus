#include "render/boat_hud.h"

#include <stdlib.h>
#include <string.h>

// The radio uses just solid rectangles and point-sampled, one-to-one font quads.
static void fill(void *ctx, BoatRect dst, BoatColor color)
{
    BoatImage *image = ctx;
    if (dst.x < 0 || dst.y < 0 || dst.x + dst.width > image->width
        || dst.y + dst.height > image->height)
        abort();
    for (int y = (int)dst.y; y < (int)(dst.y + dst.height); ++y)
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
    BoatImage image;
    if (!boat_image_alloc(&image, width, height))
        return false;
    static const BoatUiCanvasOps ops = { .fill_rect = fill, .draw_texture = glyph };
    BoatUiCanvas canvas
        = { .ops = &ops, .ctx = &image, .fonts = fonts, .width = width, .height = height };
    BoatHudTelemetry hud
        = { .radio = { .text = "Welcome to SALTVIK, skipper. 17:45, 12 knots.", .remaining = 4 } };
    int top = height - 46;
    int left = (width - 166 - BOAT_RADIO_DRAWER_WIDTH) / 2;
    bool ok = true;
    // Compare every pixel inside the instrument face against the idle dashboard.
    uint8_t idle[38][162 * 4];
    int gauges = (width - 166) / 2;
    boat_hud_draw_canvas(&canvas, hud, width, height);
    for (int row = 0; row < 38; ++row)
        memcpy(idle[row], image.pixels + 4 * (width * (top + row + 3) + gauges + 2),
            sizeof(idle[row]));
    for (int frame = 0; frame <= 24; ++frame) {
        hud.radio.elapsed = frame * .01f;
        int drawer = boat_radio_view_width(hud.radio);
        BoatRadioView closing = hud.radio;
        closing.remaining = closing.elapsed;
        closing.elapsed = 4;
        ok = ok && drawer == boat_radio_view_width(closing);
        if (frame == 0 || frame == 12 || frame == 24)
            ok = ok && drawer == frame * 6;
        memset(image.pixels, 0, 4 * width * height);
        boat_hud_draw_canvas(&canvas, hud, width, height);
        for (int row = 0; row < 38; ++row)
            ok = ok
                && !memcmp(idle[row], image.pixels + 4 * (width * (top + row + 3) + gauges + 2),
                    sizeof(idle[row]));
        int start = (width - 166 - drawer) / 2;
        for (int x = 0; x < width; ++x)
            if ((image.pixels[4 * (width * top + x) + 3] != 0)
                != (x >= start && x < start + 166 + drawer))
                ok = false;
    }
    int mouth = 4 * ((top + 26) * width + left + 19);
    BoatColor closed;
    memcpy(&closed, image.pixels + mouth, 4);
    hud.radio.level = .86f;
    hud.radio.elapsed = 1.0f;
    boat_hud_draw_canvas(&canvas, hud, width, height);
    ok = ok && memcmp(&closed, image.pixels + mouth, 4) != 0;
    int eye = 4 * ((top + 19) * width + left + 15);
    BoatColor open;
    memcpy(&open, image.pixels + eye, 4);
    BoatColor ink = boat_ui_theme_palette().text;
    int caption_pixels = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            uint8_t *pixel = image.pixels + 4 * (width * y + x);
            if (!pixel[3])
                continue;
            if (y < top || x < left || x > left + 310)
                ok = false;
            caption_pixels += x >= gauges + 166 && !memcmp(pixel, &ink, 4);
        }
    if (path)
        ok = ok && boat_image_save_png_file(&image, path);
    hud.radio.elapsed = 1.65f;
    boat_hud_draw_canvas(&canvas, hud, width, height);
    ok = ok && memcmp(&open, image.pixels + eye, 4) != 0;
    hud.combat = true;
    hud.radio.text = "Welcome to HIDDEN LAGOON, skipper. 17:45, 12 knots.";
    memset(image.pixels, 0, 4 * width * height);
    boat_hud_draw_canvas(&canvas, hud, width, height);
    ok = ok && image.pixels[4 * (width * (top - 44) + (width - 282) / 2) + 3];
    hud.combat = false;
    hud.radio.text = "Welcome to LONGUNBROKENPLACENAME. 12:00, 0 knots.";
    memset(image.pixels, 0, 4 * width * height);
    boat_hud_draw_canvas(&canvas, hud, width, height);
    int last_row = 0;
    hud.radio.elapsed = 3;
    hud.radio.remaining = 1;
    boat_hud_draw_canvas(&canvas, hud, width, height);
    for (int y = top + 30; y < top + 38; ++y)
        for (int x = gauges + 166; x < left + 310; ++x)
            last_row += !memcmp(image.pixels + 4 * (width * y + x), &ink, 4);
    ok = ok && last_row > 10;
    boat_image_free(&image);
    return ok && caption_pixels > 200;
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
