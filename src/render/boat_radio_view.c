#include "render/boat_radio_view.h"

#include "core/boat_radio.h"

#include <math.h>
#include <string.h>

static const BoatColor navy = { 20, 39, 54, 255 };
static const BoatColor enamel = { 47, 86, 97, 255 };
static const BoatColor mint = { 147, 251, 211, 255 };
static const BoatColor gold = { 253, 183, 74, 255 };
static const BoatColor coral = { 251, 118, 94, 255 };

static void box(BoatUiCanvas *c, int x, int y, int w, int h, BoatColor color)
{
    boat_ui_canvas_fill_rect_i(c, x, y, w, h, color);
}

static void bevel(BoatUiCanvas *c, int x, int y, int w, int h, BoatColor color)
{
    box(c, x + 2, y, w - 4, 1, color);
    box(c, x + 1, y + 1, w - 2, 1, color);
    box(c, x, y + 2, w, h - 4, color);
    box(c, x + 1, y + h - 2, w - 2, 1, color);
    box(c, x + 2, y + h - 1, w - 4, 1, color);
}

// Pip wears a striped watch cap over a little brass diving helmet.
static void pip(BoatUiCanvas *c, float elapsed, float level)
{
    const BoatColor cream = { 255, 242, 200, 255 };
    const BoatColor copper = { 199, 101, 57, 255 };
    bool blink = fmodf(elapsed + 1.0f, 2.6f) < .14f;
    bevel(c, 6, 6, 30, 30, navy);
    bevel(c, 7, 7, 28, 28, enamel);
    bevel(c, 8, 17, 26, 13, navy);
    box(c, 8, 20, 26, 6, copper);
    box(c, 8, 20, 26, 3, gold);
    bevel(c, 10, 15, 22, 18, copper);
    bevel(c, 10, 14, 22, 17, gold);
    bevel(c, 12, 17, 18, 13, cream);
    bevel(c, 12, 16, 18, 13, navy);
    for (int x = 15; x <= 25; x += 10) {
        box(c, x, blink ? 22 : 19, 2, blink ? 1 : 4, mint);
        box(c, x - 1, 24, 4, 1, coral);
    }
    int mouth = level > .55f ? 3 : level > .12f ? 2 : 1;
    box(c, 19, 24, 4, mouth, mint);
    if (mouth == 1) {
        box(c, 18, 23, 1, 1, mint);
        box(c, 23, 23, 1, 1, mint);
    }
    int bounce = level > .55f;
    bevel(c, 14, 9 - bounce, 14, 7, coral);
    box(c, 14, 12 - bounce, 14, 1, cream);
    box(c, 12, 14 - bounce, 18, 2, copper);
    box(c, 13, 14 - bounce, 16, 1, coral);
    box(c, 19, 6 - bounce, 4, 4, cream);
    // Speaker grille.
    for (int x = 10; x < 34; x += 4)
        box(c, x, 38, 2, 5, navy);
}

enum { LINES = 3, BYTES = BOAT_RADIO_TEXT };

// Wrap on word boundaries. A long place name can expand the panel toward the centre.
static bool wrap(const BoatUiCanvas *c, const char *text, int width, char lines[LINES][BYTES])
{
    for (int i = 0; i < LINES; ++i) {
        char *line = lines[i];
        size_t used = 0;
        line[0] = 0;
        while (*text) {
            text += strspn(text, " \t\n\r");
            size_t word = strcspn(text, " \t\n\r");
            if (!word)
                break;
            size_t start = used + (used != 0);
            if (start + word >= BYTES)
                return false;
            if (used)
                line[used] = ' ';
            memcpy(line + start, text, word);
            line[start + word] = 0;
            if (boat_ui_canvas_text_width(c, line, 10) > width) {
                line[used] = 0;
                break;
            }
            text += word;
            used = start + word;
        }
    }
    return !*text;
}

void boat_radio_view_draw(
    BoatUiCanvas *canvas, int width, int instruments_bottom, BoatRadioView view)
{
    if (!canvas || !view.text || !*view.text || width < 144 || instruments_bottom < 153)
        return;
    char lines[LINES][BYTES] = { 0 };
    int w = 138;
    while (!wrap(canvas, view.text, w - 46, lines)) {
        if (w == width - 6) {
            strcpy(lines[LINES - 1], "...");
            break;
        }
        w = w + 12 < width - 6 ? w + 12 : width - 6;
    }
    int y = instruments_bottom - (width >= 2 * (w + 90) ? 52 : 105);
    BoatUiCanvas panel = boat_ui_canvas_view(canvas, 3, (float)y, 1);
    BoatUiCanvas *c = &panel;
    BoatUiThemePalette theme = boat_ui_theme_palette();
    bevel(c, 0, 0, w, 49, navy);
    bevel(c, 1, 1, w - 2, 46, theme.edge);
    bevel(c, 1, 3, w - 2, 44, gold);
    bevel(c, 3, 3, w - 6, 42, enamel);
    bevel(c, 37, 4, w - 41, 40, navy);
    pip(c, view.elapsed, view.level);
    boat_ui_canvas_text(c, "CH 16", 40, 6, 10, theme.edge);
    boat_ui_canvas_text(c, "PIP", 78, 6, 10, mint);
    for (int i = 0; i < 5; ++i)
        box(c, w - 26 + 4 * i, 11 - i, 3, i + 2,
            view.level > .2f * i ? i == 4 ? coral : mint : enamel);
    for (int i = 0; i < LINES; ++i)
        boat_ui_canvas_text(c, lines[i], 40, 16 + 9 * i, 10, theme.text);
}
