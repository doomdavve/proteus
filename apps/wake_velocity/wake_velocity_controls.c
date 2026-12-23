#include "wake_velocity/wake_velocity_controls.h"

bool wake_mouse_toggle_pressed(const HostInput *input)
{
    return host_input_key_pressed(input, HOST_KEY_M);
}

void wake_mouse_capture(WakeWindow *window, bool wanted, bool captured)
{
    if (wanted != captured)
        wake_window_set_pointer_lock(window, wanted);
}

bool wake_fullscreen_key_pressed(const HostInput *input)
{
    return host_input_key_pressed(input, HOST_KEY_F11);
}
