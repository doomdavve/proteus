#ifndef PROTEUS_HOST_INPUT_H
#define PROTEUS_HOST_INPUT_H

// Keyboard, text and mouse state for one frame. Pure data: the window host applies events and
// the app queries the result. Edges, repeats, queues, motion and wheel last until the next
// host_input_begin_frame.

#include <stdbool.h>
#include <stdint.h>

// Keys are physical positions named after the US layout, so WASD stays put on other layouts.
typedef enum HostKey {
    HOST_KEY_NONE = 0,
    HOST_KEY_A,
    HOST_KEY_B,
    HOST_KEY_C,
    HOST_KEY_D,
    HOST_KEY_E,
    HOST_KEY_F,
    HOST_KEY_G,
    HOST_KEY_H,
    HOST_KEY_J,
    HOST_KEY_K,
    HOST_KEY_L,
    HOST_KEY_M,
    HOST_KEY_N,
    HOST_KEY_P,
    HOST_KEY_Q,
    HOST_KEY_R,
    HOST_KEY_S,
    HOST_KEY_V,
    HOST_KEY_W,
    HOST_KEY_Z,
    HOST_KEY_ONE,
    HOST_KEY_TWO,
    HOST_KEY_THREE,
    HOST_KEY_MINUS,
    HOST_KEY_EQUAL,
    HOST_KEY_LEFT_BRACKET,
    HOST_KEY_RIGHT_BRACKET,
    HOST_KEY_BACKSLASH,
    HOST_KEY_GRAVE, // Left of 1, also on ISO keyboards (section sign on Swedish).
    HOST_KEY_ISO, // The extra ISO key left of Z; opens the console like HOST_KEY_GRAVE.
    HOST_KEY_SPACE,
    HOST_KEY_ENTER,
    HOST_KEY_ESCAPE,
    HOST_KEY_TAB,
    HOST_KEY_BACKSPACE,
    HOST_KEY_DELETE,
    HOST_KEY_LEFT,
    HOST_KEY_RIGHT,
    HOST_KEY_UP,
    HOST_KEY_DOWN,
    HOST_KEY_HOME,
    HOST_KEY_END,
    HOST_KEY_PAGE_UP,
    HOST_KEY_PAGE_DOWN,
    HOST_KEY_F2,
    HOST_KEY_F3,
    HOST_KEY_F4,
    HOST_KEY_F5,
    HOST_KEY_F6,
    HOST_KEY_F7,
    HOST_KEY_F8,
    HOST_KEY_F9,
    HOST_KEY_F10,
    HOST_KEY_F11,
    HOST_KEY_KP_ADD,
    HOST_KEY_KP_SUBTRACT,
    HOST_KEY_KP_ENTER,
    HOST_KEY_LEFT_SHIFT,
    HOST_KEY_RIGHT_SHIFT,
    HOST_KEY_LEFT_CONTROL,
    HOST_KEY_RIGHT_CONTROL,
    HOST_KEY_LEFT_ALT,
    HOST_KEY_RIGHT_ALT,
    HOST_KEY_LEFT_SUPER,
    HOST_KEY_RIGHT_SUPER,
    HOST_KEY_COUNT,
} HostKey;

enum { HOST_INPUT_QUEUE = 16 }; // Later keys or characters in the same frame are dropped.

enum { HOST_INPUT_TOUCHES = 8 }; // Further fingers are ignored.

// A finger on a touch screen, in window logical pixels.
typedef struct HostTouch {
    uint64_t finger; // The system's name for it.
    float start_x, start_y; // Where it landed.
    float x, y;
    bool down;
    bool pressed; // It landed in this frame, even if it left again.
} HostTouch;

// Zero-initialize; read through the queries below.
typedef struct HostInput {
    bool down[HOST_KEY_COUNT];
    bool pressed[HOST_KEY_COUNT];
    bool repeated[HOST_KEY_COUNT];
    HostKey keys[HOST_INPUT_QUEUE];
    int key_count, key_next;
    uint32_t text[HOST_INPUT_QUEUE];
    int text_count, text_next;
    float mouse_x, mouse_y;
    float delta_x, delta_y;
    float wheel_x, wheel_y;
    bool mouse_anchored; // mouse_x/y is a valid start for the next delta.
    bool pointer_locked;
    bool left_down, left_pressed, left_released;
    HostTouch touches[HOST_INPUT_TOUCHES];
} HostInput;

void host_input_begin_frame(HostInput *input);
void host_input_apply_key(HostInput *input, HostKey key, bool down, bool repeat);
void host_input_apply_text(HostInput *input, uint32_t codepoint);
// X and Y are window logical pixels. DX and DY are the device motion, used only while locked.
void host_input_apply_motion(HostInput *input, float x, float y, float dx, float dy);
void host_input_apply_left_button(HostInput *input, bool down);
// The first finger also arrives as the mouse, so only what needs several fingers reads TOUCHES.
void host_input_apply_touch(HostInput *input, uint64_t finger, float x, float y, bool down);
// Positive Y scrolls up and positive X scrolls left, as in raylib. Events in a frame add up.
void host_input_apply_wheel(HostInput *input, float x, float y);
// Losing focus releases everything held. Either change discards motion so far this frame.
void host_input_apply_focus(HostInput *input, bool focused);
// While locked the position stays where it was and only the delta moves.
void host_input_set_pointer_locked(HostInput *input, bool locked);

bool host_input_key_down(const HostInput *input, HostKey key);
// The initial press only, even when the release came in the same frame.
bool host_input_key_pressed(const HostInput *input, HostKey key);
// The system's repeats of a held key, never the initial press.
bool host_input_key_repeated(const HostInput *input, HostKey key);
// Pop this frame's presses and characters in order; HOST_KEY_NONE or 0 when empty.
HostKey host_input_next_key(HostInput *input);
uint32_t host_input_next_text(HostInput *input);
// The larger of the two axes, like raylib's GetMouseWheelMove.
float host_input_wheel(const HostInput *input);

#endif
