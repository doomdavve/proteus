#include "platform/host_input.h"

#include <math.h>
#include <string.h>

static bool valid(HostKey key) { return key > HOST_KEY_NONE && key < HOST_KEY_COUNT; }

void host_input_begin_frame(HostInput *input)
{
    memset(input->pressed, 0, sizeof(input->pressed));
    memset(input->repeated, 0, sizeof(input->repeated));
    input->key_count = input->key_next = 0;
    input->text_count = input->text_next = 0;
    input->delta_x = input->delta_y = 0;
    input->wheel_x = input->wheel_y = 0;
    input->left_pressed = input->left_released = false;
    for (int i = 0; i < HOST_INPUT_TOUCHES; ++i)
        input->touches[i].pressed = false;
}

void host_input_apply_key(HostInput *input, HostKey key, bool down, bool repeat)
{
    if (!valid(key))
        return;
    if (!down) {
        input->down[key] = false;
    } else if (repeat) {
        // A key released by a focus change must not come back through its repeats.
        input->repeated[key] |= input->down[key];
    } else if (!input->down[key]) {
        input->down[key] = input->pressed[key] = true;
        if (input->key_count < HOST_INPUT_QUEUE)
            input->keys[input->key_count++] = key;
    }
}

void host_input_apply_text(HostInput *input, uint32_t codepoint)
{
    if (codepoint && input->text_count < HOST_INPUT_QUEUE)
        input->text[input->text_count++] = codepoint;
}

void host_input_apply_motion(HostInput *input, float x, float y, float dx, float dy)
{
    if (input->pointer_locked) {
        input->delta_x += dx;
        input->delta_y += dy;
        return;
    }
    if (input->mouse_anchored) {
        input->delta_x += x - input->mouse_x;
        input->delta_y += y - input->mouse_y;
    }
    input->mouse_x = x;
    input->mouse_y = y;
    input->mouse_anchored = true;
}

void host_input_apply_left_button(HostInput *input, bool down)
{
    if (down && !input->left_down)
        input->left_pressed = true;
    if (!down && input->left_down)
        input->left_released = true;
    input->left_down = down;
}

void host_input_apply_touch(HostInput *input, uint64_t finger, float x, float y, bool down)
{
    HostTouch *touch = NULL;
    for (int i = 0; i < HOST_INPUT_TOUCHES && !touch; ++i)
        if (input->touches[i].down && input->touches[i].finger == finger)
            touch = &input->touches[i];
    if (!touch && !down)
        return;
    for (int i = 0; i < HOST_INPUT_TOUCHES && !touch; ++i)
        if (!input->touches[i].down && !input->touches[i].pressed) {
            touch = &input->touches[i];
            *touch = (HostTouch) { finger, x, y, x, y, true, true };
        }
    if (!touch)
        return;
    touch->x = x;
    touch->y = y;
    touch->down = down;
}

void host_input_apply_wheel(HostInput *input, float x, float y)
{
    input->wheel_x += x;
    input->wheel_y += y;
}

// The next position may be far from the last one, so it starts a new delta.
static void drop_motion(HostInput *input)
{
    input->delta_x = input->delta_y = 0;
    input->mouse_anchored = false;
}

void host_input_apply_focus(HostInput *input, bool focused)
{
    if (!focused) {
        memset(input->down, 0, sizeof(input->down));
        host_input_apply_left_button(input, false);
        memset(input->touches, 0, sizeof(input->touches));
    }
    drop_motion(input);
}

void host_input_set_pointer_locked(HostInput *input, bool locked)
{
    if (input->pointer_locked == locked)
        return;
    input->pointer_locked = locked;
    drop_motion(input);
}

bool host_input_key_down(const HostInput *input, HostKey key)
{
    return valid(key) && input->down[key];
}

bool host_input_key_pressed(const HostInput *input, HostKey key)
{
    return valid(key) && input->pressed[key];
}

bool host_input_key_repeated(const HostInput *input, HostKey key)
{
    return valid(key) && input->repeated[key];
}

HostKey host_input_next_key(HostInput *input)
{
    return input->key_next < input->key_count ? input->keys[input->key_next++] : HOST_KEY_NONE;
}

uint32_t host_input_next_text(HostInput *input)
{
    return input->text_next < input->text_count ? input->text[input->text_next++] : 0;
}

float host_input_wheel(const HostInput *input)
{
    return fabsf(input->wheel_x) > fabsf(input->wheel_y) ? input->wheel_x : input->wheel_y;
}
