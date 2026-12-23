#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_controls.h"

BoatAppInput boat_app_input_sample(const HostInput *host)
{
    BoatAppInput input = { 0 };
    input.up
        = host_input_key_pressed(host, HOST_KEY_UP) || host_input_key_pressed(host, HOST_KEY_W);
    input.down
        = host_input_key_pressed(host, HOST_KEY_DOWN) || host_input_key_pressed(host, HOST_KEY_S);
    input.left
        = host_input_key_pressed(host, HOST_KEY_LEFT) || host_input_key_pressed(host, HOST_KEY_A);
    input.right
        = host_input_key_pressed(host, HOST_KEY_RIGHT) || host_input_key_pressed(host, HOST_KEY_D);
    input.confirm = host_input_key_pressed(host, HOST_KEY_ENTER)
        || host_input_key_pressed(host, HOST_KEY_KP_ENTER);
    input.activate = input.confirm || host_input_key_pressed(host, HOST_KEY_SPACE);
    input.back = host_input_key_pressed(host, HOST_KEY_ESCAPE);
    input.pause = host_input_key_pressed(host, HOST_KEY_P);
    input.bracket_left = host_input_key_pressed(host, HOST_KEY_LEFT_BRACKET);
    input.bracket_right = host_input_key_pressed(host, HOST_KEY_RIGHT_BRACKET);
    input.backslash = host_input_key_pressed(host, HOST_KEY_BACKSLASH);
    input.backspace_down = host_input_key_down(host, HOST_KEY_BACKSPACE);
    input.pointer = (BoatVec2) { host->mouse_x, host->mouse_y };
    input.pointer_delta = (BoatVec2) { host->delta_x, host->delta_y };
    input.pointer_pressed = host->left_pressed;
    input.pointer_down = host->left_down;
    input.helm_left
        = host_input_key_down(host, HOST_KEY_LEFT) || host_input_key_down(host, HOST_KEY_A);
    input.helm_right
        = host_input_key_down(host, HOST_KEY_RIGHT) || host_input_key_down(host, HOST_KEY_D);
    input.throttle_up
        = host_input_key_down(host, HOST_KEY_UP) || host_input_key_down(host, HOST_KEY_W);
    input.throttle_down
        = host_input_key_down(host, HOST_KEY_DOWN) || host_input_key_down(host, HOST_KEY_S);
    input.precision = host_input_key_down(host, HOST_KEY_LEFT_SHIFT)
        || host_input_key_down(host, HOST_KEY_RIGHT_SHIFT);
    return input;
}

void boat_app_input_poll_touch(BoatAppInput *input)
{
    int touch_click = wake_touch_tap(&input->pointer.x);
    if (touch_click)
        input->pointer_pressed = touch_click > 0;
}
