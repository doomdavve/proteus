// The sign and the talk on the quay: nothing leaves the picture, and long talk is not cut short.
#include "render/boat_quay_view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int width, height, left, right, top, bottom;
    int glyphs;
} Seen;

static void fill(void *ctx, BoatRect r, BoatColor color)
{
    (void)color;
    Seen *seen = ctx;
    if (r.x < 0 || r.y < 0 || r.x + r.width > seen->width || r.y + r.height > seen->height) {
        fprintf(stderr, "quay view: drew outside the picture\n");
        exit(1);
    }
    seen->left = (int)r.x < seen->left ? (int)r.x : seen->left;
    seen->top = (int)r.y < seen->top ? (int)r.y : seen->top;
    seen->right = (int)(r.x + r.width) > seen->right ? (int)(r.x + r.width) : seen->right;
    seen->bottom = (int)(r.y + r.height) > seen->bottom ? (int)(r.y + r.height) : seen->bottom;
}

// Every letter must land on the panel, which is drawn first.
static void glyph(
    void *ctx, BoatUiTexture texture, BoatRect src, BoatRect dst, BoatColor tint, bool bilinear)
{
    (void)texture, (void)src, (void)tint, (void)bilinear;
    Seen *seen = ctx;
    if (dst.width <= 0 || dst.height <= 0)
        return;
    ++seen->glyphs;
    if (dst.x < seen->left || dst.x + dst.width > seen->right || dst.y < seen->top
        || dst.y + dst.height > seen->bottom) {
        fprintf(stderr, "quay view: a letter left the panel\n");
        exit(1);
    }
}

static const BoatUiCanvasOps ops = { .fill_rect = fill, .draw_texture = glyph };

static Seen draw(const BoatUiFonts *fonts, int width, int height, const BoatQuayView *view)
{
    Seen seen = { .width = width, .height = height, .left = width, .top = height };
    BoatUiCanvas canvas
        = { .ops = &ops, .ctx = &seen, .fonts = fonts, .width = width, .height = height };
    int wide, high;
    boat_quay_view_size(&canvas, view, width, &wide, &high);
    boat_quay_view_draw(&canvas, (width - wide) / 2,
        view->open && high + 8 < height ? 8 : height - high, width, view);
    if (view->place && (seen.right - seen.left != wide || seen.bottom - seen.top != high)) {
        fprintf(stderr, "quay view: it is not the size it said\n");
        exit(1);
    }
    return seen;
}

static int letters(const char *text)
{
    int count = 0;
    for (; *text; ++text)
        count += *text != ' ';
    return count;
}

int main(void)
{
    BoatBmFont font;
    BoatImage atlas;
    if (!boat_bmfont_load_file("assets/fonts/m5x7.fnt", &font)
        || !boat_image_load_png_file("assets/fonts/m5x7.png", &atlas))
        return 1;
    boat_ui_prepare_bmfont_atlas(&atlas);
    const BoatUiFonts fonts = { .ui = { .metrics = &font,
                                    .atlas = { (uintptr_t)&atlas, atlas.width, atlas.height, 0 },
                                    .cap_top = boat_bmfont_cap_top(&font) } };
    // The longest that a package may say, in wide letters.
    char text[161] = { 0 };
    for (int i = 0; i < 160; ++i)
        text[i] = i % 7 == 6 ? ' ' : 'M';
    BoatQuayView view = { .place = "MMMMMMMMMMMMMMMMMMMMMMM",
        .who = "MMMMMMMMMMMMMMMMMMMMMMM",
        .text = text,
        .rows = { "MMMMMMMMMMMMMMMMMMMMMMM", "B", "C", "D", "E", "F" },
        .row_count = 6,
        .selected = 5 };
    const BoatQuayNote notes[]
        = { { "LUNCH FOR GRYTHOLMEN", 0, true }, { "GUEST BOOK", 3, false } };
    Seen book = { .width = 320, .height = 200, .left = 320, .top = 200 };
    BoatUiCanvas page = { .ops = &ops, .ctx = &book, .fonts = &fonts, .width = 320, .height = 200 };
    boat_quay_notes_draw(&page, 4, 30, notes, 0);
    const bool empty = !book.glyphs && book.left == 320;
    boat_quay_notes_draw(&page, 4, 30, notes, 2);
    bool ok = empty && book.glyphs == letters(notes[0].text) + letters(notes[1].text) + 1
        && book.left == 4 && book.right < 160
        && !draw(&fonts, 320, 200, &(BoatQuayView) { 0 }).glyphs;
    // The notebook says how big it is, and its mark changes with what it says.
    int wide, high;
    boat_quay_notes_size(&page, notes, 2, &wide, &high);
    ok = ok && book.right - book.left == wide && book.bottom - book.top == high
        && boat_quay_notes_mark(notes, 2) != boat_quay_notes_mark(notes, 1);
    Seen tab = { .width = 320, .height = 200, .left = 320, .top = 200 };
    page.ctx = &tab;
    boat_quay_tab_draw(&page, 4, 30, true, true);
    ok = ok && tab.glyphs == 1 && tab.right - tab.left == BOAT_QUAY_TAB_WIDTH
        && tab.bottom - tab.top == BOAT_QUAY_TAB_HEIGHT;
    const int sizes[][2] = { { 320, 200 }, { 640, 400 } };
    for (int i = 0; i < 2; ++i) {
        view.open = false;
        const Seen sign = draw(&fonts, sizes[i][0], sizes[i][1], &view);
        ok = ok && sign.glyphs > 23 && sign.bottom <= sizes[i][1];
        view.open = true;
        const Seen talk = draw(&fonts, sizes[i][0], sizes[i][1], &view);
        // The place gives way to a long name; everything else is there.
        ok = ok && talk.glyphs == letters(view.who) + letters(text) + letters(view.rows[0]) + 5;
        // A portrait hangs beside the talk, and takes nothing away from it.
        const BoatFigure figure = boat_figure_plain((BoatColor) { 1, 2, 3, 255 });
        view.figure = &figure;
        const Seen hung = draw(&fonts, sizes[i][0], sizes[i][1], &view);
        ok = ok && hung.glyphs == talk.glyphs
            && hung.right - hung.left == talk.right - talk.left + 43 && hung.top == talk.top
            && hung.bottom == talk.bottom;
        view.figure = NULL;
        // A usual talk leaves the instruments free.
        BoatQuayView usual = view;
        usual.place = "HAVNHOLMEN";
        usual.row_count = 3;
        usual.selected = 0;
        usual.text = "Someone has moss on their roof and pride in their heart. I name no names. "
                     "It is Nordvåg.";
        ok = ok && draw(&fonts, sizes[i][0], sizes[i][1], &usual).bottom <= sizes[i][1] - 46;
        // LV1: 7-row talk (6 Lua rows + CAST OFF) and physical mooring signs fit cleanly.
        BoatQuayView seven = view;
        seven.rows[6] = "CAST OFF";
        seven.row_count = 7;
        seven.selected = 6;
        seven.open = true;
        ok = ok && draw(&fonts, sizes[i][0], sizes[i][1], &seven).bottom <= sizes[i][1];
        BoatQuayView moor_sign
            = { .place = "SALTVIKA", .primary_key = "E", .primary_label = "MOOR" };
        ok = ok && draw(&fonts, sizes[i][0], sizes[i][1], &moor_sign).glyphs > 8;
        BoatQuayView tied_sign = { .place = "SALTVIKA",
            .primary_key = "E",
            .primary_label = "TALK",
            .secondary_key = "F",
            .secondary_label = "CAST OFF",
            .highlight_secondary = true };
        ok = ok && draw(&fonts, sizes[i][0], sizes[i][1], &tied_sign).glyphs > 12;
        BoatQuayView greeting_sign = { .place = "BÅTVIK",
            .primary_label = "TYING UP...",
            .secondary_key = "F",
            .secondary_label = "CAST OFF" };
        ok = ok && draw(&fonts, sizes[i][0], sizes[i][1], &greeting_sign).glyphs > 12;
    }
    boat_image_free(&atlas);
    if (!ok) {
        fprintf(stderr, "quay view: something is missing or in the way\n");
        return 1;
    }
    puts("quay view: the sign, long talk and the free instruments passed");
    return 0;
}
