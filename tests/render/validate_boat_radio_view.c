#include "render/boat_radio_view.h"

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
    BoatRadioView view = { .text = "Welcome to SALTVIK, skipper. 17:45, 12 knots." };
    boat_radio_view_draw(&canvas, width, height, (BoatRadioView) { 0 });
    bool ok = true;
    for (int i = 0; i < width * height; ++i)
        if (image.pixels[4 * i + 3])
            ok = false;
    boat_radio_view_draw(&canvas, width, height, view);
    int top = height - (width == 320 ? 105 : 52);
    int mouth = 4 * ((top + 26) * width + 22);
    BoatColor closed;
    memcpy(&closed, image.pixels + mouth, 4);
    view.level = .86f;
    view.elapsed = 1.0f;
    boat_radio_view_draw(&canvas, width, height, view);
    ok = ok && memcmp(&closed, image.pixels + mouth, 4) != 0;
    int eye = 4 * ((top + 19) * width + 18);
    BoatColor open;
    memcpy(&open, image.pixels + eye, 4);
    BoatColor ink = boat_ui_theme_palette().text;
    int caption_pixels = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            uint8_t *pixel = image.pixels + 4 * (width * y + x);
            if (!pixel[3])
                continue;
            if (y < top || y >= top + 49 || x >= width / 2 - 4)
                ok = false;
            caption_pixels += !memcmp(pixel, &ink, 4);
        }
    if (path)
        ok = ok && boat_image_save_png_file(&image, path);
    view.elapsed = 1.65f;
    boat_radio_view_draw(&canvas, width, height, view);
    ok = ok && memcmp(&open, image.pixels + eye, 4) != 0;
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
