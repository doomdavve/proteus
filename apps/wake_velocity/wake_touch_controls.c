#include "wake_velocity/wake_touch_controls.h"

#include "core/boat_math.h"

enum { GAP = 4 };

static const struct {
    const char *label;
    HostKey key;
    int group;
} buttons[WAKE_TOUCH_BUTTONS] = {
    [WAKE_TOUCH_MENU] = { "MENU", HOST_KEY_ESCAPE, 0 },
    [WAKE_TOUCH_LEFT] = { "LEFT", HOST_KEY_A, 1 },
    [WAKE_TOUCH_RIGHT] = { "RIGHT", HOST_KEY_D, 1 },
    [WAKE_TOUCH_FORWARD] = { "FORWARD", HOST_KEY_W, 2 },
    [WAKE_TOUCH_REVERSE] = { "REVERSE", HOST_KEY_S, 2 },
    [WAKE_TOUCH_FIRE] = { "WATER", HOST_KEY_SPACE, 3 },
    [WAKE_TOUCH_WAVE] = { "WAVE", HOST_KEY_E, 4 },
    [WAKE_TOUCH_TORPEDO] = { "TORPEDO", HOST_KEY_Q, 5 },
};

void wake_touch_frame(int window_width, int window_height, int *width, int *height)
{
    int scale;
    if (window_width > window_height) {
        scale = window_height / 200;
        if (scale < 2 && window_height >= 300)
            scale = 2; // A phone: a frame a little lower than 200 fills it, with a larger picture.
    } else
        scale = window_width / 320;
    if (scale < 1)
        scale = 1;
    *width = window_width / scale;
    *height = window_height / scale;
}

WakeTouchLayout wake_touch_layout(int width, int height, bool weapons)
{
    WakeTouchLayout layout = { .frame_height = height, .instruments_bottom = height };
    bool wide = width > height;
    int side = wide ? height / 7 : width / 8; // About 48 window units on a phone.
    side = side < 24 ? 24 : side > 48 ? 48 : side;
    int pedal = side < 44 ? 48 : side + 16; // FORWARD needs the room.
    int bottom = height - GAP;
    // Upright, the buttons are below the instruments. Sideways they fit in the corners beside
    // them, except on a tablet and in a deathmatch, whose hull and weapon panels are there.
    if (!wide)
        layout.instruments_bottom = height - 2 * side - 3 * GAP;
    else if (weapons || (width - 166) / 2 < 2 * (side + 12 + GAP))
        bottom = height - 50;
    float low = (float)(bottom - side), high = (float)(bottom - 2 * side - GAP);
    float right = (float)(width - GAP - pedal);
    float w = (float)side, h = (float)side, steer = wide ? w + 12 : w + 8;
    BoatRect *b = layout.bounds;
    b[WAKE_TOUCH_MENU] = (BoatRect) { GAP, GAP, wide ? w + 12 : w, h };
    b[WAKE_TOUCH_LEFT] = (BoatRect) { GAP, low, steer, h };
    b[WAKE_TOUCH_RIGHT] = (BoatRect) { 2 * GAP + steer, low, steer, h };
    b[WAKE_TOUCH_FORWARD] = (BoatRect) { right, high, (float)pedal, h };
    b[WAKE_TOUCH_REVERSE] = (BoatRect) { right, low, (float)pedal, h };
    if (weapons) {
        float left = right - GAP - pedal;
        b[WAKE_TOUCH_FIRE] = (BoatRect) { left, low, (float)pedal, h };
        b[WAKE_TOUCH_TORPEDO] = (BoatRect) { left, high, (float)pedal, h };
        b[WAKE_TOUCH_WAVE] = (BoatRect) { left - GAP - steer, high, steer, h };
    }
    return layout;
}

// The button of GROUP at a window position, or of any group when it is negative.
static int button_at(
    const WakeTouchLayout *layout, BoatRect destination, float scale, float x, float y, int group)
{
    BoatVec2 point = { (x - destination.x) / scale, (y - destination.y) / scale };
    for (int i = 0; i < WAKE_TOUCH_BUTTONS; ++i)
        if (layout->bounds[i].width > 0 && (group < 0 || buttons[i].group == group)
            && boat_rect_contains(layout->bounds[i], point))
            return i;
    return -1;
}

void wake_touch_update(WakeTouchControls *controls, HostInput *input, const WakeTouchLayout *layout,
    BoatRect destination, bool driving)
{
    bool down[WAKE_TOUCH_BUTTONS] = { false }, tapped[WAKE_TOUCH_BUTTONS] = { false };
    // Every frame of a session is scaled alike in both directions.
    float scale = destination.height / (float)layout->frame_height;
    for (int i = 0; i < HOST_INPUT_TOUCHES; ++i) {
        const HostTouch *touch = &input->touches[i];
        if (!touch->down && !touch->pressed)
            continue;
        int start = button_at(layout, destination, scale, touch->start_x, touch->start_y, -1);
        if (start < 0 || (!driving && start != WAKE_TOUCH_MENU))
            continue;
        int now = button_at(layout, destination, scale, touch->x, touch->y, buttons[start].group);
        if (touch->pressed)
            tapped[start] = true; // Even when the finger already left again.
        if (touch->down && now >= 0)
            down[now] = true;
    }
    for (int i = 0; i < WAKE_TOUCH_BUTTONS; ++i) {
        bool held = down[i] || tapped[i];
        if (held && !controls->down[i])
            host_input_apply_key(input, buttons[i].key, true, false);
        if (controls->down[i] && !held)
            host_input_apply_key(input, buttons[i].key, false, false);
        controls->down[i] = held;
    }
}

void wake_touch_draw(BoatUiCanvas *canvas, const WakeTouchControls *controls,
    const WakeTouchLayout *layout, bool driving)
{
    BoatUiThemePalette palette = boat_ui_theme_palette();
    for (int i = 0; i < WAKE_TOUCH_BUTTONS; ++i) {
        BoatRect box = layout->bounds[i];
        if (box.width <= 0 || (!driving && i != WAKE_TOUCH_MENU))
            continue;
        BoatColor fill = controls->down[i] ? (BoatColor) { 66, 103, 121, 235 }
                                           : (BoatColor) { 20, 38, 47, 150 };
        boat_ui_canvas_fill_rect(canvas, box, fill);
        boat_ui_canvas_stroke_rect(canvas, box, 1, palette.edge);
        int width = boat_ui_canvas_text_width(canvas, buttons[i].label, 10);
        boat_ui_canvas_text(canvas, buttons[i].label, (int)(box.x + (box.width - width) / 2),
            (int)(box.y + (box.height - 10) / 2), 10, palette.text);
    }
}
