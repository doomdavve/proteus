#include "render/boat_quay_view.h"

#include <stdio.h>
#include <string.h>

enum {
    PORTRAIT = 44,
    PANEL = 224,
    MARGIN = 9,
    LINE = 11,
    LINES = 8,
    BYTES = 80,
    SIGN = 26,
    STUDS = 3
};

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

static const char ashore[] = "GO ASHORE";

static void key(BoatUiCanvas *canvas, int x, int y, const char *name, bool highlight)
{
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    boat_ui_canvas_fill_rect_i(canvas, x, y, 9, 9, highlight ? palette.edge : palette.selected);
    boat_ui_canvas_text(canvas, name, x + 2, y + 1, 10, palette.selected_text);
}

static int sign_action_width(const BoatUiCanvas *canvas, const BoatQuayView *view)
{
    const char *pkey = view->primary_label ? view->primary_key : "E";
    const char *plabel = view->primary_label ? view->primary_label : ashore;
    int width = (pkey ? 13 : 0) + boat_ui_canvas_text_width(canvas, plabel, 10);
    if (view->secondary_label) {
        width += 10 + (view->secondary_key ? 13 : 0)
            + boat_ui_canvas_text_width(canvas, view->secondary_label, 10);
    }
    return width;
}

static void draw_sign(BoatUiCanvas *canvas, int x, int y, int width, const BoatQuayView *view)
{
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    const char *pkey = view->primary_label ? view->primary_key : "E";
    const char *plabel = view->primary_label ? view->primary_label : ashore;
    frame(canvas, x, y, width, SIGN);
    boat_ui_canvas_text(canvas, view->place, x + 5, y + 4, 10, palette.text);
    int cx = x + 5;
    if (pkey) {
        key(canvas, cx, y + 14, pkey, false);
        cx += 13;
    }
    boat_ui_canvas_text(canvas, plabel, cx, y + 15, 10, palette.hint);
    if (view->secondary_label) {
        cx += boat_ui_canvas_text_width(canvas, plabel, 10) + 10;
        if (view->secondary_key) {
            key(canvas, cx, y + 14, view->secondary_key, view->highlight_secondary);
            cx += 13;
        }
        boat_ui_canvas_text(canvas, view->secondary_label, cx, y + 15, 10,
            view->highlight_secondary ? palette.edge : palette.hint);
    }
}

static bool portrait(const BoatQuayView *view, int width)
{
    return view->figure && width >= PANEL + PORTRAIT;
}

void boat_quay_view_size(
    const BoatUiCanvas *canvas, const BoatQuayView *view, int width, int *needs, int *high)
{
    *needs = *high = 0;
    if (!view->place)
        return;
    if (!view->open) {
        const int name = boat_ui_canvas_text_width(canvas, view->place, 10);
        const int action = sign_action_width(canvas, view);
        *needs = (name > action ? name : action) + 10;
        *high = SIGN;
        return;
    }
    char lines[LINES][BYTES] = { 0 };
    const int count = wrap(canvas, view->text, PANEL - 2 * MARGIN, lines);
    const bool compact = view->row_count > 6;
    const int header = compact ? 19 : 21, gap = compact ? 3 : 4;
    const int row_step = compact ? 11 : 13, tail = compact ? 3 : 5;
    *needs = PANEL + (portrait(view, width) ? PORTRAIT - 1 : 0); // The frames share an edge.
    *high = STUDS + header + count * LINE + gap + (int)view->row_count * row_step + tail;
}

void boat_quay_view_draw(BoatUiCanvas *canvas, int x, int y, int width, const BoatQuayView *view)
{
    if (!canvas || !view->place)
        return;
    int needs, high;
    boat_quay_view_size(canvas, view, width, &needs, &high);
    if (!view->open) {
        draw_sign(canvas, x, y, needs, view);
        return;
    }
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    char lines[LINES][BYTES] = { 0 };
    const int count = wrap(canvas, view->text, PANEL - 2 * MARGIN, lines);
    const bool compact = view->row_count > 6;
    const int header = compact ? 19 : 21, gap = compact ? 3 : 4;
    const int row_step = compact ? 11 : 13;
    const int top = y + STUDS, rows = top + header + count * LINE + gap;
    if (portrait(view, width)) {
        frame(canvas, x, top, PORTRAIT, PORTRAIT + 8);
        boat_ui_canvas_fill_rect_i(
            canvas, x + 1, top + 1, PORTRAIT - 2, PORTRAIT + 6, (BoatColor) { 118, 176, 190, 255 });
        boat_figure_portrait(canvas, view->figure,
            (BoatRect) { (float)x + 1, (float)top + 1, PORTRAIT - 2, PORTRAIT + 6 });
        x += PORTRAIT - 1;
    }
    frame(canvas, x, top, PANEL, high - STUDS);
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
        boat_ui_canvas_text(
            canvas, lines[i], x + MARGIN, top + header + i * LINE, 10, palette.text);
    const int row_box = row_step - 1, row_pad = compact ? 2 : 3;
    for (unsigned i = 0; i < view->row_count && i < BOAT_QUAY_VIEW_ROWS; ++i) {
        const int row = rows + (int)i * row_step;
        const bool active = i == view->selected;
        if (active) {
            boat_ui_canvas_fill_rect_i(canvas, x + 5, row, PANEL - 10, row_box, palette.selected);
            boat_ui_canvas_stroke_rect_i(canvas, x + 5, row, PANEL - 10, row_box, palette.edge);
        }
        boat_ui_canvas_text(canvas, view->rows[i], x + MARGIN + 3, row + row_pad, 10,
            active ? palette.selected_text : palette.text);
    }
}

// The lines as written, and the widest of them. Returns how many.
static unsigned write_notes(const BoatUiCanvas *canvas, const BoatQuayNote *notes, unsigned count,
    char text[BOAT_QUAY_VIEW_NOTES][64], int *width)
{
    *width = 0;
    count = count < BOAT_QUAY_VIEW_NOTES ? count : BOAT_QUAY_VIEW_NOTES;
    for (unsigned i = 0; i < count; ++i) {
        if (notes[i].value)
            snprintf(text[i], sizeof(text[i]), "%.40s %lld", notes[i].text, notes[i].value);
        else
            snprintf(text[i], sizeof(text[i]), "%.40s", notes[i].text);
        const int needed = boat_ui_canvas_text_width(canvas, text[i], 10);
        *width = needed > *width ? needed : *width;
    }
    return count;
}

void boat_quay_notes_size(
    const BoatUiCanvas *canvas, const BoatQuayNote *notes, unsigned count, int *width, int *height)
{
    char text[BOAT_QUAY_VIEW_NOTES][64];
    count = write_notes(canvas, notes, count, text, width);
    *width = count ? *width + 22 : 0;
    *height = count ? (int)count * LINE + 5 : 0;
}

unsigned boat_quay_notes_mark(const BoatQuayNote *notes, unsigned count)
{
    unsigned mark = 2166136261u;
    for (unsigned i = 0; i < count; ++i) {
        for (const char *c = notes[i].text; *c; ++c)
            mark = (mark ^ (unsigned char)*c) * 16777619u;
        mark = (mark ^ (unsigned)notes[i].value ^ (notes[i].aboard ? 1u << 31 : 0)) * 16777619u;
    }
    return mark;
}

static void parcel(BoatUiCanvas *canvas, int x, int y) // Brown paper and string.
{
    const BoatColor paper = { 205, 152, 86, 255 }, string = { 112, 72, 38, 255 };
    boat_ui_canvas_fill_rect_i(canvas, x, y, 9, 7, paper);
    boat_ui_canvas_fill_rect_i(canvas, x + 4, y, 1, 7, string);
    boat_ui_canvas_fill_rect_i(canvas, x, y + 3, 9, 1, string);
}

void boat_quay_tab_draw(BoatUiCanvas *canvas, int x, int y, bool aboard, bool news)
{
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    frame(canvas, x, y, BOAT_QUAY_TAB_WIDTH, BOAT_QUAY_TAB_HEIGHT);
    key(canvas, x + 3, y + 3, "J", false);
    if (aboard)
        parcel(canvas, x + 15, y + 4);
    else // A page with writing on it.
        for (int i = 0; i < 3; ++i)
            boat_ui_canvas_fill_rect_i(
                canvas, x + 15, y + 4 + 3 * i, i == 2 ? 5 : 9, 1, palette.text);
    if (news)
        boat_ui_canvas_fill_rect_i(canvas, x + 27, y + 6, 3, 3, palette.edge);
}

void boat_quay_notes_draw(
    BoatUiCanvas *canvas, int x, int y, const BoatQuayNote *notes, unsigned count)
{
    if (!canvas || !count)
        return;
    const BoatUiThemePalette palette = boat_ui_theme_palette();
    char text[BOAT_QUAY_VIEW_NOTES][64];
    int width;
    count = write_notes(canvas, notes, count, text, &width);
    frame(canvas, x, y, width + 22, (int)count * LINE + 5);
    for (unsigned i = 0; i < count; ++i) {
        const int line = y + 4 + (int)i * LINE;
        if (notes[i].aboard)
            parcel(canvas, x + 5, line);
        else
            boat_ui_canvas_fill_rect_i(canvas, x + 8, line + 2, 3, 3, palette.edge);
        boat_ui_canvas_text(canvas, text[i], x + 17, line, 10, palette.text);
    }
}
