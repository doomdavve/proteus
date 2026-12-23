#ifndef WAKE_VELOCITY_CONTROLS_H
#define WAKE_VELOCITY_CONTROLS_H
#include "wake_velocity/wake_window.h"

#include <stdbool.h>

// Pointer capture for mouse steering and the fullscreen key.

// Mouse steering was toggled this frame: M pressed.
bool wake_mouse_toggle_pressed(const HostInput *input);

// Lock WINDOW's pointer for mouse steering when WANTED, or free it. CAPTURED is the caller's
// current state: nothing happens when it already matches.
void wake_mouse_capture(WakeWindow *window, bool wanted, bool captured);

// The key that toggles fullscreen, F11, was pressed.
bool wake_fullscreen_key_pressed(const HostInput *input);

#endif
