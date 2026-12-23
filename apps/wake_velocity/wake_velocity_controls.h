#ifndef WAKE_VELOCITY_CONTROLS_H
#define WAKE_VELOCITY_CONTROLS_H
#include "wake_velocity/wake_window.h"

#include <stdbool.h>

// Pointer capture for mouse steering, the fullscreen key and the touch controls. The touch
// controls existed only in the browser build, which RE5.2 removed: their functions do nothing now
// and go with the touch layout (docs/RAYLIB_EXIT_PLAN.md, open items).

// The primary pointer is coarse (a phone/tablet touch screen), so UI may choose a touch layout.
// Always false.
bool wake_touch_pointer(void);

// Start or stop the touch session (the page clears held controls and any pending tap).
// Native: nothing.
void wake_touch_session(bool enabled);

// The touch MENU button was pressed since the last call; consumes it. Native: false.
bool wake_touch_menu_pressed(void);

// Samples this frame's held touch controls; ACTIVE lets them drive and, when true, the page drops
// a pending tap. Bits: 1 forward, 2 reverse, 4 left, 8 right, 16 the touch presentation owns
// steering. Native: 0.
int wake_touch_buttons(bool active);

// Tilt steering target from the latest wake_touch_buttons, in [-1, 1], or NAN. Native: NAN.
float wake_touch_target(void);

// Touch button height in frame pixels for a WIDTH-pixel frame (at least 26). Native: 26.
int wake_touch_button_height(int width);

// Presentation bits: 1 controls shown, 2 tilt on, 4 tilt permission pending, 8 fullscreen
// supported, 16 fullscreen active. Native: 0.
int wake_touch_state(void);

// Publish 8 hit rectangles (x, y, width, height as fractions of the canvas; 32 floats).
// Native: nothing.
void wake_touch_layout(const float *rects);

#define WAKE_TOUCH_MENU_RECTS 32
// Publish the title's touch-menu rectangles (x, y, width, height as fractions of the canvas) so
// browser checks can tap them by name instead of guessing coordinates. Native: nothing.
void wake_touch_menu_layout(const float *rects, int count);

// The page's status line, NUL-terminated. Native: empty.
void wake_touch_status(char *text, int capacity);

// Consume a pending tap: 1 with POSITION[0..1] set to canvas pixels, -1 touch owns the pointer
// (no mouse press), 0 use mouse input. Native: 0.
int wake_touch_tap(float *position);

// Mouse steering was toggled this frame: M pressed.
bool wake_mouse_toggle_pressed(const HostInput *input);

// Request capture: WANTED captures for mouse steering, AVAILABLE says whether mouse steering
// could run, CAPTURED is the caller's current state. Locks or frees WINDOW's pointer when WANTED
// differs from CAPTURED and returns 1 when WANTED, else 0.
int wake_mouse_capture(WakeWindow *window, bool wanted, bool available, bool captured);

// This frame's horizontal steering movement in mouse pixels: NATIVE_DELTA.
float wake_mouse_movement(float native_delta);

// The key that toggles fullscreen, F11, was pressed.
bool wake_fullscreen_key_pressed(const HostInput *input);

#endif
