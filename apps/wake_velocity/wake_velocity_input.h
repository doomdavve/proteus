#ifndef WAKE_VELOCITY_INPUT_H
#define WAKE_VELOCITY_INPUT_H
#include "core/boat_types.h"
#include "platform/host_input.h"

#include <stdbool.h>

// AR2a: one normalized application input value per frame. It carries no gameplay state (the client
// later turns it into commands).
typedef struct BoatAppInput {
    // Menu/UI navigation, true only on the frame a key was pressed.
    bool up; // HOST_KEY_UP or HOST_KEY_W pressed
    bool down; // HOST_KEY_DOWN or HOST_KEY_S pressed
    bool left; // HOST_KEY_LEFT or HOST_KEY_A pressed
    bool right; // HOST_KEY_RIGHT or HOST_KEY_D pressed
    bool confirm; // HOST_KEY_ENTER or HOST_KEY_KP_ENTER pressed
    bool activate; // confirm, or HOST_KEY_SPACE pressed
    bool back; // HOST_KEY_ESCAPE pressed
    bool pause; // HOST_KEY_P pressed
    bool bracket_left; // HOST_KEY_LEFT_BRACKET pressed
    bool bracket_right; // HOST_KEY_RIGHT_BRACKET pressed
    bool backslash; // HOST_KEY_BACKSLASH pressed
    bool backspace_down; // HOST_KEY_BACKSPACE held
    // Pointer, logical window coordinates (not scene coordinates).
    BoatVec2 pointer; // the mouse position, or the touch tap position on the web
    BoatVec2 pointer_delta; // mouse motion this frame
    bool pointer_pressed; // left mouse pressed this frame, or a completed touch tap (web)
    bool pointer_down; // left mouse held
    // Helm keys, held.
    bool helm_left; // HOST_KEY_LEFT or HOST_KEY_A down
    bool helm_right; // HOST_KEY_RIGHT or HOST_KEY_D down
    bool throttle_up; // HOST_KEY_UP or HOST_KEY_W down
    bool throttle_down; // HOST_KEY_DOWN or HOST_KEY_S down
    bool precision; // HOST_KEY_LEFT_SHIFT or HOST_KEY_RIGHT_SHIFT down
} BoatAppInput;

// This frame's values from HOST. On the web, call boat_app_input_poll_touch afterwards only on
// frames where a UI consumer would have consumed the touch tap; native builds ignore it.
BoatAppInput boat_app_input_sample(const HostInput *host);

// On the web, consume a pending touch tap (wake_touch_tap from "wake_velocity_controls.h") exactly
// as the existing menu code does, overwriting pointer position and pointer_pressed. That call
// consumes the tap, so callers invoke this only on frames where a UI consumer would have called
// it before. Native builds do nothing (wake_touch_tap returns 0).
void boat_app_input_poll_touch(BoatAppInput *input);

// The pause menu's per-frame gate: the menu updates only if it was already open before this
// frame's Escape/P toggle (so the key press that opens it cannot also activate a row), is still
// open, the controls help is hidden and the window is focused. The web touch tap is consumed on
// exactly these frames. Pure so the synthetic-input validator can check it without a window.
static inline bool boat_menu_gate(bool was_open, bool open, bool help_visible, bool focused)
{
    return was_open && open && !help_visible && focused;
}
#endif
