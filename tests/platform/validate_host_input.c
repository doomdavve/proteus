/* Pure per-frame keyboard, text and mouse state. */
#include "platform/host_input.h"

#include <stdio.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int test_keys(void)
{
    HostInput input = { 0 };
    host_input_begin_frame(&input);
    host_input_apply_key(&input, HOST_KEY_W, true, false);
    CHECK(host_input_key_down(&input, HOST_KEY_W) && host_input_key_pressed(&input, HOST_KEY_W));
    CHECK(!host_input_key_repeated(&input, HOST_KEY_W) && !host_input_key_down(&input, HOST_KEY_S));

    // The edge lasts one frame; the key stays down.
    host_input_begin_frame(&input);
    CHECK(host_input_key_down(&input, HOST_KEY_W) && !host_input_key_pressed(&input, HOST_KEY_W));
    CHECK(host_input_next_key(&input) == HOST_KEY_NONE);

    // A repeat isn't a press and lasts one frame too.
    host_input_apply_key(&input, HOST_KEY_W, true, true);
    CHECK(host_input_key_repeated(&input, HOST_KEY_W));
    CHECK(!host_input_key_pressed(&input, HOST_KEY_W));
    CHECK(host_input_next_key(&input) == HOST_KEY_NONE);
    host_input_begin_frame(&input);
    CHECK(!host_input_key_repeated(&input, HOST_KEY_W));

    // Release and press again within one frame.
    host_input_apply_key(&input, HOST_KEY_W, false, false);
    host_input_apply_key(&input, HOST_KEY_W, true, false);
    CHECK(host_input_key_down(&input, HOST_KEY_W) && host_input_key_pressed(&input, HOST_KEY_W));

    // A tap inside one frame still counts, once in the edge and once in the queue.
    host_input_begin_frame(&input);
    host_input_apply_key(&input, HOST_KEY_F2, true, false);
    host_input_apply_key(&input, HOST_KEY_F2, false, false);
    CHECK(host_input_key_pressed(&input, HOST_KEY_F2) && !host_input_key_down(&input, HOST_KEY_F2));
    CHECK(host_input_next_key(&input) == HOST_KEY_F2);
    CHECK(host_input_next_key(&input) == HOST_KEY_NONE);

    // Keys the app doesn't know are ignored.
    host_input_begin_frame(&input);
    host_input_apply_key(&input, HOST_KEY_NONE, true, false);
    host_input_apply_key(&input, HOST_KEY_COUNT, true, false);
    CHECK(host_input_next_key(&input) == HOST_KEY_NONE);
    CHECK(!host_input_key_down(&input, HOST_KEY_NONE));
    CHECK(!host_input_key_down(&input, HOST_KEY_COUNT));
    return 0;
}

static int test_queues(void)
{
    HostInput input = { 0 };
    host_input_begin_frame(&input);
    for (int i = 0; i < HOST_INPUT_QUEUE + 3; ++i) {
        host_input_apply_key(&input, i % 2 ? HOST_KEY_LEFT : HOST_KEY_RIGHT, true, false);
        host_input_apply_key(&input, i % 2 ? HOST_KEY_LEFT : HOST_KEY_RIGHT, false, false);
        host_input_apply_text(&input, 'a' + (uint32_t)i);
    }
    for (int i = 0; i < HOST_INPUT_QUEUE; ++i) {
        CHECK(host_input_next_key(&input) == (i % 2 ? HOST_KEY_LEFT : HOST_KEY_RIGHT));
        CHECK(host_input_next_text(&input) == 'a' + (uint32_t)i);
    }
    CHECK(host_input_next_key(&input) == HOST_KEY_NONE && host_input_next_text(&input) == 0);

    // Unread entries don't leak into the next frame.
    host_input_begin_frame(&input);
    host_input_apply_key(&input, HOST_KEY_ENTER, true, false);
    host_input_apply_text(&input, 'x');
    host_input_begin_frame(&input);
    CHECK(host_input_next_key(&input) == HOST_KEY_NONE && host_input_next_text(&input) == 0);
    return 0;
}

static int test_mouse(void)
{
    HostInput input = { 0 };
    host_input_begin_frame(&input);
    host_input_apply_motion(&input, 100, 50, 7, 7);
    CHECK(input.mouse_x == 100 && input.mouse_y == 50);
    CHECK(input.delta_x == 0 && input.delta_y == 0); // The first position has no start.
    host_input_apply_motion(&input, 110, 45, 0, 0);
    host_input_apply_motion(&input, 115, 40, 0, 0);
    CHECK(input.delta_x == 15 && input.delta_y == -10);
    host_input_begin_frame(&input);
    CHECK(input.delta_x == 0 && input.delta_y == 0 && input.mouse_x == 115);

    host_input_apply_left_button(&input, true);
    host_input_apply_left_button(&input, false);
    CHECK(input.left_pressed && input.left_released && !input.left_down);
    host_input_begin_frame(&input);
    host_input_apply_left_button(&input, true);
    host_input_begin_frame(&input);
    CHECK(input.left_down && !input.left_pressed && !input.left_released);

    host_input_apply_wheel(&input, 0.5f, 1);
    host_input_apply_wheel(&input, 0, 1);
    CHECK(host_input_wheel(&input) == 2);
    host_input_apply_wheel(&input, -3, 0);
    CHECK(host_input_wheel(&input) == -2.5f);
    host_input_begin_frame(&input);
    CHECK(host_input_wheel(&input) == 0);
    return 0;
}

static int test_pointer_lock(void)
{
    HostInput input = { 0 };
    host_input_apply_motion(&input, 100, 50, 0, 0);
    host_input_begin_frame(&input);
    host_input_apply_motion(&input, 104, 50, 0, 0);
    host_input_set_pointer_locked(&input, true);
    CHECK(input.delta_x == 0); // Motion before the toggle isn't steering.

    host_input_apply_motion(&input, 400, 300, 3, -2);
    host_input_apply_motion(&input, 400, 300, 3, -2);
    CHECK(input.delta_x == 6 && input.delta_y == -4);
    CHECK(input.mouse_x == 104 && input.mouse_y == 50);
    host_input_set_pointer_locked(&input, true); // No change keeps the motion.
    CHECK(input.delta_x == 6);

    host_input_set_pointer_locked(&input, false);
    CHECK(input.delta_x == 0 && input.delta_y == 0);
    host_input_apply_motion(&input, 500, 10, 0, 0);
    CHECK(input.delta_x == 0 && input.mouse_x == 500);
    host_input_apply_motion(&input, 501, 10, 0, 0);
    CHECK(input.delta_x == 1);
    return 0;
}

static int test_focus(void)
{
    HostInput input = { 0 };
    host_input_apply_key(&input, HOST_KEY_W, true, false);
    host_input_apply_left_button(&input, true);
    host_input_apply_motion(&input, 10, 10, 0, 0);
    host_input_begin_frame(&input);
    host_input_apply_focus(&input, false);
    CHECK(!host_input_key_down(&input, HOST_KEY_W) && !host_input_key_pressed(&input, HOST_KEY_W));
    CHECK(!input.left_down && !input.left_pressed && input.left_released);

    // A key still held on return may repeat but isn't pressed again.
    host_input_begin_frame(&input);
    host_input_apply_focus(&input, true);
    host_input_apply_key(&input, HOST_KEY_W, true, true);
    CHECK(!host_input_key_down(&input, HOST_KEY_W) && !host_input_key_pressed(&input, HOST_KEY_W));
    CHECK(!host_input_key_repeated(&input, HOST_KEY_W));
    host_input_apply_motion(&input, 300, 200, 0, 0);
    CHECK(input.delta_x == 0 && input.delta_y == 0 && input.mouse_x == 300);
    return 0;
}

static int test_touch(void)
{
    HostInput input = { 0 };
    host_input_apply_touch(&input, 7, 10, 20, true);
    host_input_apply_touch(&input, 9, 100, 20, true);
    host_input_apply_touch(&input, 7, 15, 25, true);
    HostTouch *first = &input.touches[0], *second = &input.touches[1];
    CHECK(first->down && first->pressed && first->x == 15 && first->start_x == 10);
    CHECK(second->down && second->finger == 9 && second->x == 100);
    host_input_begin_frame(&input);
    CHECK(first->down && !first->pressed);
    host_input_apply_touch(&input, 7, 15, 25, false);
    host_input_apply_touch(&input, 5, 1, 1, false); // Never landed.
    CHECK(!first->down && second->down && !input.touches[2].down);

    // A tap within one frame is still seen, and keeps its place until the next frame.
    host_input_apply_touch(&input, 8, 40, 50, true);
    host_input_apply_touch(&input, 8, 41, 50, false);
    host_input_apply_touch(&input, 8, 60, 50, true);
    CHECK(first->pressed && !first->down && first->start_x == 40);
    CHECK(input.touches[2].down && input.touches[2].start_x == 60);
    host_input_apply_focus(&input, false);
    for (int i = 0; i < HOST_INPUT_TOUCHES; ++i)
        CHECK(!input.touches[i].down && !input.touches[i].pressed);
    for (int i = 0; i < HOST_INPUT_TOUCHES + 2; ++i)
        host_input_apply_touch(&input, 100 + (uint64_t)i, 0, 0, true);
    CHECK(input.touches[HOST_INPUT_TOUCHES - 1].finger == 100 + HOST_INPUT_TOUCHES - 1);
    return 0;
}

int main(void)
{
    if (test_keys() || test_queues() || test_mouse() || test_pointer_lock() || test_focus()
        || test_touch())
        return 1;
    puts("host_input unit tests pass");
    return 0;
}
