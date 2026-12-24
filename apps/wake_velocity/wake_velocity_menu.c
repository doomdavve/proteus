#include "wake_velocity/wake_velocity_menu.h"

#include "core/boat_math.h"
#include "render/boat_ui_canvas.h"
#include "wake_velocity/wake_velocity_input.h"

#include <stddef.h>

enum { WIDTH = 320, HEIGHT = 200, ROW_HEIGHT = 16 };

typedef enum {
    ROW_RESUME,
    ROW_STEERING,
    ROW_CONTROLS,
    ROW_FULLSCREEN,
    ROW_RETURN,
    ROW_RESET,
    ROW_LEAVE,
    ROWS
} Row;

static bool row_shown(const BoatMenu *menu, int row)
{
    if (row == ROW_STEERING || row == ROW_CONTROLS || row == ROW_FULLSCREEN)
        return menu->row_height == 0; // Fingers have their own controls, and phones no fullscreen.
    return row == ROW_RETURN ? menu->return_label != NULL : row != ROW_LEAVE || menu->can_leave;
}

static int row_count(const BoatMenu *menu)
{
    int count = 0;
    for (int row = 0; row < ROWS; ++row)
        count += row_shown(menu, row);
    return count;
}

// Maps a visible position to its Row.
static int row_at(const BoatMenu *menu, int position)
{
    int row = 0;
    while (row < ROWS && (!row_shown(menu, row) || position-- > 0))
        ++row;
    return row;
}

static BoatRect row_bounds(const BoatMenu *menu, int row)
{
    int height = menu->row_height ? menu->row_height : ROW_HEIGHT;
    int top = (HEIGHT - row_count(menu) * height) / 2;
    return (BoatRect) { 60, (float)(top + row * height), 200, (float)(height - 2) };
}

void boat_menu_open(BoatMenu *menu)
{
    menu->open = true;
    menu->selected = 0;
    menu->time = 0;
}

BoatMenuChoice boat_menu_update(
    BoatMenu *menu, const BoatAppInput *input, BoatMenuPlacement placement, float dt)
{
    menu->time += dt;
    int count = row_count(menu);
    int step = input->down - input->up;
    menu->selected = (menu->selected + step + count) % count;
    bool activate = input->activate;
    BoatVec2 pointer = input->pointer;
    bool pointer_pressed = input->pointer_pressed;
    BoatVec2 point = { (pointer.x - placement.x) / placement.zoom,
        (pointer.y - placement.y) / placement.zoom };
    BoatVec2 moved = input->pointer_delta;
    for (int i = 0; i < count; ++i)
        if (boat_rect_contains(row_bounds(menu, i), point)) {
            if (moved.x || moved.y)
                menu->selected = i;
            if (pointer_pressed) {
                menu->selected = i;
                activate = true;
            }
        }
    int selected_row = row_at(menu, menu->selected);
    if (selected_row == ROW_FULLSCREEN && (input->left || input->right))
        activate = true;
    if (selected_row == ROW_STEERING && (activate || input->left || input->right))
        return BOAT_MENU_STEERING;
    if (!activate)
        return BOAT_MENU_NONE;
    if (selected_row == ROW_FULLSCREEN)
        return BOAT_MENU_FULLSCREEN;
    return selected_row == ROW_RESUME  ? BOAT_MENU_RESUME
        : selected_row == ROW_CONTROLS ? BOAT_MENU_CONTROLS
        : selected_row == ROW_RETURN   ? BOAT_MENU_RETURN
        : selected_row == ROW_RESET    ? BOAT_MENU_RESET
                                       : BOAT_MENU_LEAVE;
}

void boat_menu_draw_canvas(BoatUiCanvas *canvas, const BoatMenu *menu, bool mouse_steering,
    bool networked, bool fullscreen)
{
    if (!canvas || !menu)
        return;
    BoatUiThemePalette palette = boat_ui_theme_palette();
    BoatRect first = row_bounds(menu, 0), last = row_bounds(menu, row_count(menu) - 1);
    int top = (int)first.y - 19, height = (int)(last.y + last.height - first.y) + 24;
    boat_ui_canvas_fill_rect_i(canvas, 52, top, 216, height, palette.panel);
    boat_ui_canvas_stroke_rect_i(canvas, 52, top, 216, height, palette.edge);
    const char *heading = networked ? "ROOM MENU" : "PAUSED";
    boat_ui_canvas_text(canvas, heading,
        (WIDTH - boat_ui_canvas_text_width(canvas, heading, 10)) / 2, top + 5, 10, palette.text);
    static const char *labels[ROWS] = { "RESUME", "STEERING", "CONTROLS", "FULLSCREEN", "", "",
        "" }; // RETURN, RESET and LEAVE use the caller's labels.
    for (int i = 0; i < row_count(menu); ++i) {
        BoatRect row = row_bounds(menu, i);
        int choice = row_at(menu, i);
        bool active = i == menu->selected;
        if (active) {
            boat_ui_canvas_fill_rect(canvas, row, palette.selected);
            boat_ui_canvas_stroke_rect(canvas, row, 1.0f, palette.edge);
            for (int j = 0; j < 3; ++j)
                boat_ui_canvas_draw_line_i(
                    canvas, 66 + j, (int)row.y + 4 + j, 66 + j, (int)row.y + 9 - j, palette.accent);
        }
        BoatColor ink = active ? palette.selected_text : palette.text;
        row.y += (float)((int)(row.height - (ROW_HEIGHT - 2)) / 2);
        boat_ui_canvas_text(canvas,
            choice == ROW_LEAVE        ? menu->leave_label
                : choice == ROW_RESET  ? menu->reset_label
                : choice == ROW_RETURN ? menu->return_label
                                       : labels[choice],
            87, (int)row.y + 2, 10, ink);
        if (choice == ROW_FULLSCREEN)
            boat_ui_canvas_text(
                canvas, fullscreen ? "< ON >" : "< OFF >", 162, (int)row.y + 2, 10, ink);
        if (choice == ROW_STEERING)
            boat_ui_canvas_text(canvas, mouse_steering ? "< MOUSE >" : "< KEYBOARD >", 162,
                (int)row.y + 2, 10, ink);
    }
    int selected_row = row_at(menu, menu->selected);
    const char *hint = selected_row == ROW_RESET
        ? (menu->reset_hint          ? menu->reset_hint
                  : menu->row_height ? "PUTS THE BOAT BACK AT ITS START"
                                     : "ALSO: HOLD BACKSPACE FOR ONE SECOND")
        : selected_row == ROW_RETURN   ? "RELEASE THE HOOK AND UNLASH FIRST"
        : selected_row == ROW_STEERING ? "LEFT / RIGHT OR CLICK; M IN GAME"
        : networked && menu->room_hint ? menu->room_hint
        : networked                    ? "THE ROOM KEEPS RUNNING; YOUR BOAT IDLES"
        : menu->row_height             ? "TAP RESUME TO GO ON"
                                       : "P / ESC: RESUME";
    int hint_w = boat_ui_canvas_text_width(canvas, hint, 10);
    int x = (WIDTH - hint_w) / 2, y = top + height + 3;
    boat_ui_canvas_fill_rect_i(canvas, x - 3, y - 1, hint_w + 6, 12, palette.shadow);
    boat_ui_canvas_text(canvas, hint, x, y + 1, 10, palette.hint);
}
