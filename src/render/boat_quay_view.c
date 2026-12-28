#include "render/boat_quay_view.h"

#include <string.h>

enum { PANEL = 224, MARGIN = 9, LINE = 11, LINES = 8, BYTES = 80 };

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
