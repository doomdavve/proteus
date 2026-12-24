#include "wake_velocity/wake_velocity_controls.h"
#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_menu.h"

#include <stdio.h>
#include <stdlib.h>

// The pause menu's input handling: keyboard navigation, activation per row, pointer hover and
// press, and the menu clock, all driven by synthetic BoatAppInput values, and that value itself
// from synthetic keys and mouse events. No window and no wall time.
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "app input check failed at %d: %s\n", __LINE__, #condition);           \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static int lock_calls;

void wake_window_set_pointer_lock(WakeWindow *window, bool locked)
{
    host_input_set_pointer_locked(&window->input, locked);
    ++lock_calls;
}

static BoatAppInput tap(HostKey key)
{
    HostInput host = { 0 };
    host_input_apply_key(&host, key, true, false);
    return boat_app_input_sample(&host);
}

static void check_sample(void)
{
    CHECK(tap(HOST_KEY_UP).up && tap(HOST_KEY_W).up && tap(HOST_KEY_W).throttle_up);
    CHECK(tap(HOST_KEY_S).down && tap(HOST_KEY_DOWN).throttle_down);
    CHECK(tap(HOST_KEY_A).left && tap(HOST_KEY_A).helm_left && tap(HOST_KEY_RIGHT).helm_right);
    CHECK(tap(HOST_KEY_KP_ENTER).confirm && tap(HOST_KEY_ENTER).activate);
    CHECK(tap(HOST_KEY_SPACE).activate && !tap(HOST_KEY_SPACE).confirm);
    CHECK(tap(HOST_KEY_ESCAPE).back && tap(HOST_KEY_P).pause);
    CHECK(tap(HOST_KEY_RIGHT_SHIFT).precision && tap(HOST_KEY_BACKSPACE).backspace_down);

    // A held key steers on but navigates once; the pointer reports edges and motion.
    HostInput host = { 0 };
    host_input_apply_key(&host, HOST_KEY_LEFT, true, false);
    host_input_apply_motion(&host, 10, 20, 0, 0);
    host_input_apply_left_button(&host, true);
    BoatAppInput input = boat_app_input_sample(&host);
    CHECK(input.left && input.helm_left && input.pointer_pressed && input.pointer_down);
    CHECK(input.pointer.x == 10 && input.pointer.y == 20 && input.pointer_delta.x == 0);
    host_input_begin_frame(&host);
    host_input_apply_motion(&host, 13, 19, 0, 0);
    input = boat_app_input_sample(&host);
    CHECK(!input.left && input.helm_left && !input.pointer_pressed && input.pointer_down);
    CHECK(input.pointer_delta.x == 3 && input.pointer_delta.y == -1);
}

static void check_capture(void)
{
    WakeWindow window = { 0 };
    wake_mouse_capture(&window, true, false);
    CHECK(lock_calls == 1 && window.input.pointer_locked);
    wake_mouse_capture(&window, true, true);
    CHECK(lock_calls == 1 && window.input.pointer_locked);
    wake_mouse_capture(&window, false, true);
    CHECK(lock_calls == 2 && !window.input.pointer_locked);
    host_input_apply_key(&window.input, HOST_KEY_M, true, false);
    host_input_apply_key(&window.input, HOST_KEY_F11, true, false);
    CHECK(wake_mouse_toggle_pressed(&window.input) && wake_fullscreen_key_pressed(&window.input));
    host_input_begin_frame(&window.input);
    CHECK(!wake_mouse_toggle_pressed(&window.input) && !wake_fullscreen_key_pressed(&window.input));
}

static const BoatMenuPlacement PLACEMENT = { .zoom = 1 };

// RESUME, STEERING, CONTROLS, FULLSCREEN, RESET, LEAVE: six rows at y 52 + 16 * i, height 14.
static const float ROW_TOP = 52;
static const float ROW_STEP = 16;

static BoatMenu open_menu(void)
{
    BoatMenu menu = { 0 };
    boat_menu_open(&menu);
    menu.can_leave = true;
    menu.return_label = NULL;
    return menu;
}

// Fingers: only RESUME, RESET and LEAVE, 40 high.
static void check_touch_rows(void)
{
    static const BoatMenuChoice expected[] = { BOAT_MENU_RESUME, BOAT_MENU_RESET, BOAT_MENU_LEAVE };
    for (int i = 0; i < 3; ++i) {
        BoatMenu menu = open_menu();
        menu.row_height = 40;
        BoatAppInput input
            = { .pointer = { 160, 40 + (float)i * 40 + 35 }, .pointer_pressed = true };
        CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == expected[i]);
    }
}

static BoatVec2 row_center(int row) { return (BoatVec2) { 160, ROW_TOP + row * ROW_STEP + 7 }; }

static void check_zero_input(void)
{
    BoatMenu menu = open_menu();
    BoatAppInput input = { 0 };
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 0);
}

static void check_navigation(void)
{
    BoatMenu menu = open_menu();
    BoatAppInput input = { 0 };
    input.down = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 1);

    menu = open_menu();
    input = (BoatAppInput) { 0 };
    input.up = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 5);

    menu = open_menu();
    menu.selected = 5;
    input = (BoatAppInput) { 0 };
    input.down = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 0);
}

static void check_activation(void)
{
    BoatMenu menu = open_menu();
    BoatAppInput input = { 0 };
    input.activate = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_RESUME);

    static const BoatMenuChoice expected[] = { BOAT_MENU_RESUME, BOAT_MENU_CONTROLS,
        BOAT_MENU_FULLSCREEN, BOAT_MENU_RESET, BOAT_MENU_LEAVE };
    static const int rows[] = { 0, 2, 3, 4, 5 };
    for (int i = 0; i < 5; ++i) {
        menu = open_menu();
        menu.selected = rows[i];
        input = (BoatAppInput) { 0 };
        input.activate = true;
        CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == expected[i]);
    }
}

static void check_steering(void)
{
    BoatMenu menu = open_menu();
    menu.selected = 1;
    BoatAppInput input = { 0 };
    input.left = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_STEERING);

    menu = open_menu();
    menu.selected = 1;
    input = (BoatAppInput) { 0 };
    input.right = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_STEERING);

    menu = open_menu();
    menu.selected = 1;
    input = (BoatAppInput) { 0 };
    input.activate = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_STEERING);
}

static void check_fullscreen(void)
{
    BoatMenu menu = open_menu();
    menu.selected = 3;
    BoatAppInput input = { 0 };
    input.left = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_FULLSCREEN);
}

static void check_pointer(void)
{
    BoatMenu menu = open_menu();
    menu.selected = 2;
    BoatAppInput input = { 0 };
    input.pointer = row_center(4);
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 2);

    menu = open_menu();
    input = (BoatAppInput) { 0 };
    input.pointer = row_center(4);
    input.pointer_delta = (BoatVec2) { 1, 0 };
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 4);

    menu = open_menu();
    input = (BoatAppInput) { 0 };
    input.pointer = row_center(4);
    input.pointer_pressed = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_RESET);
    CHECK(menu.selected == 4);

    menu = open_menu();
    menu.selected = 2;
    input = (BoatAppInput) { 0 };
    input.pointer = (BoatVec2) { 5, 5 };
    input.pointer_pressed = true;
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0) == BOAT_MENU_NONE);
    CHECK(menu.selected == 2);
}

static void check_clock(void)
{
    BoatMenu menu = open_menu();
    BoatAppInput input = { 0 };
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0.25f) == BOAT_MENU_NONE);
    CHECK(boat_menu_update(&menu, &input, PLACEMENT, 0.25f) == BOAT_MENU_NONE);
    CHECK(menu.time == 0.5);
}

static void check_menu_gate(void)
{
    // All 16 combinations: only an already-open menu, still open, with help hidden and the
    // window focused lets it update.
    for (int bits = 0; bits < 16; ++bits) {
        bool was_open = (bits & 1) != 0;
        bool open = (bits & 2) != 0;
        bool help_visible = (bits & 4) != 0;
        bool focused = (bits & 8) != 0;
        CHECK(boat_menu_gate(was_open, open, help_visible, focused)
            == (was_open && open && !help_visible && focused));
    }
    // The opening frame must not also activate a row.
    CHECK(!boat_menu_gate(false, true, false, true));
    // Help is showing, so the menu yields input to it.
    CHECK(!boat_menu_gate(true, true, true, true));
    // An unfocused window must not update the menu.
    CHECK(!boat_menu_gate(true, true, false, false));
    // The steady open state updates.
    CHECK(boat_menu_gate(true, true, false, true));
}

int main(void)
{
    check_sample();
    check_capture();
    check_touch_rows();
    check_zero_input();
    check_navigation();
    check_activation();
    check_steering();
    check_fullscreen();
    check_pointer();
    check_clock();
    check_menu_gate();
    printf("app input ok\n");
    return 0;
}
