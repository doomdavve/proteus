#include "render/boat_radio_view.h"

#include "core/boat_radio.h"

#include <math.h>
#include <string.h>

enum { LINES = 10, BYTES = BOAT_RADIO_TEXT };

// Wrap on word boundaries.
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
            // Keep the speed and its unit on one line.
            if (word == strspn(text, "0123456789") && !strncmp(text + word, " knot", 5))
                word += 1 + strcspn(text + word + 1, " \t\n\r");
            // When the whole call cannot fit, start the readings on a fresh page.
            if (used && line[used - 1] == '.'
                && boat_ui_canvas_text_width(c, line, 10) + boat_ui_canvas_text_width(c, text, 10)
                        + boat_ui_canvas_text_width(c, " ", 10)
                    > width)
                break;
            size_t start = used + (used != 0);
            if (start + word >= BYTES)
                return false;
            if (used)
                line[used] = ' ';
            memcpy(line + start, text, word);
            line[start + word] = 0;
            if (boat_ui_canvas_text_width(c, line, 10) > width) {
                if (used) {
                    line[used] = 0;
                    break;
                }
                // A single long place name may need two rows. Keep UTF-8 characters whole.
                do {
                    do {
                        --word;
                    } while (word && (line[word] & 0xc0) == 0x80);
                    line[word] = 0;
                } while (word && boat_ui_canvas_text_width(c, line, 10) > width);
                text += word;
                break;
            }
            text += word;
            used = start + word;
        }
    }
    return !*text;
}

void boat_radio_view_draw(BoatUiCanvas *canvas, int width, int case_top, BoatRadioView view)
{
    if (!view.text || !*view.text)
        return;
    float t = fmaxf(0, fminf(1, fminf(view.elapsed, view.remaining) / .24f));
    int rise = (int)roundf(BOAT_RADIO_STRIP_HEIGHT * t * t * (3 - 2 * t));
    if (!rise)
        return;

    // Reserve room for the meter and margins. Keep the case the same width across pages.
    char lines[LINES][BYTES] = { 0 };
    if (!wrap(canvas, view.text, width - 42, lines))
        strcpy(lines[LINES - 1], "...");
    int count = 0, w = 166;
    while (count < LINES && lines[count][0]) {
        int needed = boat_ui_canvas_text_width(canvas, lines[count++], 10) + 34;
        if (needed > w)
            w = needed;
    }
    if (!count)
        return;
    int page = (int)(count * view.elapsed / (view.elapsed + view.remaining));
    if (page >= count)
        page = count - 1;

    BoatUiCanvas strip = boat_ui_canvas_view(canvas, (width - w) / 2, case_top - rise, 1);
    BoatColor rim = { 56, 74, 77, 255 }, shine = { 153, 166, 157, 255 };
    BoatColor face = { 15, 32, 39, 255 }, dim = { 47, 86, 97, 255 };
    BoatColor mint = { 147, 251, 211, 255 }, amber = { 253, 183, 74, 255 };
    boat_ui_canvas_begin_scissor(&strip, (BoatRect) { 0, 0, w, rise });
    boat_ui_canvas_fill_rect_i(&strip, 0, 2, w, 12, rim);
    boat_ui_canvas_fill_rect_i(&strip, 1, 1, w - 2, 12, rim);
    boat_ui_canvas_fill_rect_i(&strip, 2, 0, w - 4, 1, shine);
    boat_ui_canvas_fill_rect_i(&strip, 2, 2, w - 4, 11, face);
    for (int i = 0; i < 5; ++i) {
        BoatColor bar = view.level > .2f * i ? (i == 4 ? amber : mint) : dim;
        boat_ui_canvas_fill_rect_i(&strip, 5 + 4 * i, 9 - i, 3, 2 + i, bar);
    }
    boat_ui_canvas_text(&strip, lines[page], 28, 4, 10, boat_ui_theme_palette().text);
    boat_ui_canvas_end_scissor(&strip);
}
