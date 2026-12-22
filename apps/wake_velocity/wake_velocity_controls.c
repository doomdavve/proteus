#include "wake_velocity/wake_velocity_controls.h"

#include <math.h>

bool wake_touch_pointer(void) { return false; }

void wake_touch_session(bool enabled) { (void)enabled; }

bool wake_touch_menu_pressed(void) { return false; }

int wake_touch_buttons(bool active)
{
    (void)active;
    return 0;
}

float wake_touch_target(void) { return NAN; }

int wake_touch_button_height(int width)
{
    (void)width;
    return 26;
}

int wake_touch_state(void) { return 0; }

void wake_touch_layout(const float *rects) { (void)rects; }

void wake_touch_menu_layout(const float *rects, int count)
{
    (void)rects;
    (void)count;
}

void wake_touch_status(char *text, int capacity)
{
    if (capacity > 0)
        text[0] = '\0';
}

int wake_touch_tap(float *position)
{
    (void)position;
    return 0;
}

bool wake_mouse_toggle_pressed(const HostInput *input)
{
    return host_input_key_pressed(input, HOST_KEY_M);
}

int wake_mouse_capture(WakeWindow *window, bool wanted, bool available, bool captured)
{
    (void)available;
    if (wanted != captured)
        wake_window_set_pointer_lock(window, wanted);
    return wanted ? 1 : 0;
}

float wake_mouse_movement(float native_delta) { return native_delta; }

bool wake_fullscreen_key_pressed(const HostInput *input)
{
    return host_input_key_pressed(input, HOST_KEY_F11);
}
