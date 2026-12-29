#include "render/boat_quay_view.h"

#include <stdio.h>
#include <string.h>

enum { PORTRAIT = 44, PANEL = 224, MARGIN = 9, LINE = 11, LINES = 8, BYTES = 80 };

// Whole words, as many as fit in WIDTH. Returns the lines used.
static int wrap(const BoatUiCanvas *canvas, const char *text, int width, char lines[LINES][BYTES])
{
    int count = 0;
    while (count < LINES) {
        text += strspn(text, " ");
        if (!*text)
            break;
        char *line = lines[count];
        size_t used = 0;
        while (*text) {
            const size_t gap = strspn(text, " "), word = strcspn(text + gap, " ");
            const size_t take = used ? gap + word : word;
            if (!word || used + take >= BYTES)
                break;
            memcpy(line + used, used ? text : text + gap, take);
            line[used + take] = 0;
            if (used && boat_ui_canvas_text_width(canvas, line, 10) > width) {
                line[used] = 0;
                break;
            }
            used += take;
            text += gap + word;
        }
        if (!used) // A word longer than a line has room for.
            break;
        ++count;
    }
    return count;
}

static void frame(BoatUiCanvas *canvas, int x, int y, int width, int height)
{
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    boat_ui_canvas_fill_rect_i(canvas, x, y, width, height, palette.panel);
    boat_ui_canvas_stroke_rect_i(canvas, x, y, width, height, palette.edge);
}

static void draw_sign(BoatUiCanvas *canvas, int bottom, const char *place)
{
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    static const char ashore[] = "GO ASHORE";
    const int name = boat_ui_canvas_text_width(canvas, place, 10);
    const int action = boat_ui_canvas_text_width(canvas, ashore, 10) + 13;
    const int width = (name > action ? name : action) + 10, top = bottom - 29;
    frame(canvas, 4, top, width, 26);
    boat_ui_canvas_text(canvas, place, 9, top + 4, 10, palette.text);
    boat_ui_canvas_fill_rect_i(canvas, 9, top + 14, 9, 9, palette.selected);
    boat_ui_canvas_text(canvas, "E", 11, top + 15, 10, palette.selected_text);
    boat_ui_canvas_text(canvas, ashore, 22, top + 15, 10, palette.hint);
}

void boat_quay_view_draw(BoatUiCanvas *canvas, int width, int bottom, const BoatQuayView *view)
{
    if (!canvas || !view->place)
        return;
    if (!view->open) {
        draw_sign(canvas, bottom, view->place);
        return;
    }
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    char lines[LINES][BYTES] = { 0 };
    const int count = wrap(canvas, view->text, PANEL - 2 * MARGIN, lines);
    const int height = 21 + count * LINE + 4 + (int)view->row_count * 13 + 5;
    // Below the menu's label, or as low as a very long talk leaves room for.
    const int room = bottom - height, x = (width - PANEL) / 2, top = room < 18 ? room : 18;
    const int rows = top + 21 + count * LINE + 4;
    frame(canvas, x, top, PANEL, height);
    if (view->figure && x >= PORTRAIT + 2) {
        const int left = x - PORTRAIT + 1; // The frames share an edge.
        frame(canvas, left, top, PORTRAIT, PORTRAIT + 8);
        boat_ui_canvas_fill_rect_i(canvas, left + 1, top + 1, PORTRAIT - 2, PORTRAIT + 6,
            (BoatColor) { 118, 176, 190, 255 });
        boat_figure_portrait(canvas, view->figure,
            (BoatRect) { (float)left + 1, (float)top + 1, PORTRAIT - 2, PORTRAIT + 6 });
    }
    for (int i = 0; i < BOAT_QUAY_VIEW_REGARD; ++i) { // On the frame, like brass studs.
        const int stud = x + PANEL - MARGIN - (BOAT_QUAY_VIEW_REGARD - i) * 9;
        boat_ui_canvas_fill_rect_i(canvas, stud, top - 3, 7, 7, palette.edge);
        if ((unsigned)i >= view->regard)
            boat_ui_canvas_fill_rect_i(canvas, stud + 1, top - 2, 5, 5, palette.panel);
    }
    boat_ui_canvas_text(canvas, view->who, x + MARGIN, top + 6, 10, palette.edge);
    const int place = boat_ui_canvas_text_width(canvas, view->place, 10);
    if (boat_ui_canvas_text_width(canvas, view->who, 10) + place + 3 * MARGIN < PANEL)
        boat_ui_canvas_text(
            canvas, view->place, x + PANEL - MARGIN - place, top + 6, 10, palette.hint);
    for (int i = 0; i < count; ++i)
        boat_ui_canvas_text(canvas, lines[i], x + MARGIN, top + 21 + i * LINE, 10, palette.text);
    for (unsigned i = 0; i < view->row_count && i < BOAT_QUAY_VIEW_ROWS; ++i) {
        const int y = rows + (int)i * 13;
        const bool active = i == view->selected;
        if (active) {
            boat_ui_canvas_fill_rect_i(canvas, x + 5, y, PANEL - 10, 12, palette.selected);
            boat_ui_canvas_stroke_rect_i(canvas, x + 5, y, PANEL - 10, 12, palette.edge);
        }
        boat_ui_canvas_text(canvas, view->rows[i], x + MARGIN + 3, y + 3, 10,
            active ? palette.selected_text : palette.text);
    }
}

void boat_quay_notes_draw(
    BoatUiCanvas *canvas, int x, int y, const BoatQuayNote *notes, unsigned count)
{
    if (!canvas || !count)
        return;
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    char text[BOAT_QUAY_VIEW_NOTES][64];
    int width = 0;
    count = count < BOAT_QUAY_VIEW_NOTES ? count : BOAT_QUAY_VIEW_NOTES;
    for (unsigned i = 0; i < count; ++i) {
        if (notes[i].value)
            snprintf(text[i], sizeof(text[i]), "%.40s %lld", notes[i].text, notes[i].value);
        else
            snprintf(text[i], sizeof(text[i]), "%.40s", notes[i].text);
        const int needed = boat_ui_canvas_text_width(canvas, text[i], 10);
        width = needed > width ? needed : width;
    }
    frame(canvas, x, y, width + 22, (int)count * LINE + 5);
    for (unsigned i = 0; i < count; ++i) {
        const int line = y + 4 + (int)i * LINE;
        if (notes[i].aboard) { // Brown paper and string.
            const BoatColor paper = { 205, 152, 86, 255 }, string = { 112, 72, 38, 255 };
            boat_ui_canvas_fill_rect_i(canvas, x + 5, line, 9, 7, paper);
            boat_ui_canvas_fill_rect_i(canvas, x + 9, line, 1, 7, string);
            boat_ui_canvas_fill_rect_i(canvas, x + 5, line + 3, 9, 1, string);
        } else
            boat_ui_canvas_fill_rect_i(canvas, x + 8, line + 2, 3, 3, palette.edge);
        boat_ui_canvas_text(canvas, text[i], x + 17, line, 10, palette.text);
    }
}
