// The touch screen's picture size, button places and the keys that fingers press.
#include "wake_velocity/wake_touch_controls.h"

#include "core/boat_math.h"

#include <stdio.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static bool overlap(BoatRect a, BoatRect b)
{
    return a.width > 0 && b.width > 0 && a.x < b.x + b.width && b.x < a.x + a.width
        && a.y < b.y + b.height && b.y < a.y + a.height;
}

// Window sizes in CSS pixels: iPhones and an Android phone both ways, with browser bars; a tablet.
static int check_layouts(void)
{
    static const int windows[][2]
        = { { 734, 343 }, { 852, 393 }, { 667, 331 }, { 915, 360 }, { 568, 280 }, { 393, 660 },
              { 375, 553 }, { 412, 785 }, { 320, 454 }, { 1180, 820 }, { 820, 1106 } };
    for (size_t i = 0; i < sizeof(windows) / sizeof(windows[0]); ++i)
        for (int weapons = 0; weapons < 2; ++weapons) {
            int width, height, w = windows[i][0], h = windows[i][1];
            wake_touch_frame(w, h, &width, &height);
            int scale = w / width;
            CHECK(width >= 280 && height >= 160 && h / height == scale);
            CHECK(w - width * scale < scale && h - height * scale < scale); // It fills the window.
            WakeTouchLayout layout = wake_touch_layout(width, height, weapons);
            for (int a = 0; a < WAKE_TOUCH_BUTTONS; ++a) {
                BoatRect box = layout.bounds[a];
                CHECK((box.width > 0) == (weapons || a < WAKE_TOUCH_FIRE));
                if (box.width <= 0)
                    continue;
                CHECK(box.width * (float)scale >= 40 && box.height * (float)scale >= 40);
                CHECK(box.x >= 0 && box.y >= 0 && box.x + box.width <= (float)width
                    && box.y + box.height <= (float)height);
                for (int b = a + 1; b < WAKE_TOUCH_BUTTONS; ++b)
                    CHECK(!overlap(box, layout.bounds[b]));
                // The instruments, with the hull and weapon panels in a deathmatch.
                int panel = weapons ? 282 : 166, bottom = layout.instruments_bottom;
                CHECK(!overlap(box,
                    (BoatRect) {
                        (float)(width - panel) / 2, (float)(bottom - 46), (float)panel, 46 }));
            }
        }
    return 0;
}

static WakeTouchLayout layout;
static const BoatRect destination = { 1, 0, 734, 342 };

static void touch(HostInput *input, uint64_t finger, WakeTouchButton button, bool down)
{
    BoatRect box = layout.bounds[button];
    host_input_apply_touch(input, finger, destination.x + (box.x + box.width / 2) * 2,
        destination.y + (box.y + box.height / 2) * 2, down);
}

static int check_fingers(void)
{
    HostInput input = { 0 };
    WakeTouchControls controls = { 0 };
    layout = wake_touch_layout(367, 171, true);
    touch(&input, 1, WAKE_TOUCH_FORWARD, true);
    touch(&input, 2, WAKE_TOUCH_LEFT, true);
    wake_touch_update(&controls, &input, &layout, destination, true);
    CHECK(host_input_key_down(&input, HOST_KEY_W) && host_input_key_down(&input, HOST_KEY_A));

    host_input_begin_frame(&input);
    touch(&input, 2, WAKE_TOUCH_RIGHT, true); // Slides within its group.
    touch(&input, 1, WAKE_TOUCH_TORPEDO, true); // Leaves its group.
    wake_touch_update(&controls, &input, &layout, destination, true);
    CHECK(!host_input_key_down(&input, HOST_KEY_A) && host_input_key_down(&input, HOST_KEY_D));
    CHECK(!host_input_key_down(&input, HOST_KEY_W) && !host_input_key_down(&input, HOST_KEY_Q));

    host_input_begin_frame(&input);
    touch(&input, 1, WAKE_TOUCH_REVERSE, true); // And comes back.
    touch(&input, 3, WAKE_TOUCH_WAVE, true); // A tap shorter than a frame.
    touch(&input, 3, WAKE_TOUCH_WAVE, false);
    wake_touch_update(&controls, &input, &layout, destination, true);
    CHECK(host_input_key_down(&input, HOST_KEY_S) && host_input_key_pressed(&input, HOST_KEY_E));
    host_input_begin_frame(&input);
    wake_touch_update(&controls, &input, &layout, destination, true);
    CHECK(!host_input_key_down(&input, HOST_KEY_E) && !host_input_key_pressed(&input, HOST_KEY_S));

    // A menu lets go of the boat, and only MENU still works.
    host_input_begin_frame(&input);
    touch(&input, 4, WAKE_TOUCH_MENU, true);
    wake_touch_update(&controls, &input, &layout, destination, false);
    CHECK(host_input_key_pressed(&input, HOST_KEY_ESCAPE));
    CHECK(!host_input_key_down(&input, HOST_KEY_S) && !host_input_key_down(&input, HOST_KEY_D));

    // A key on a keyboard is not released by fingers that are elsewhere.
    host_input_begin_frame(&input);
    host_input_apply_focus(&input, false);
    wake_touch_update(&controls, &input, &layout, destination, true);
    host_input_apply_key(&input, HOST_KEY_W, true, false);
    wake_touch_update(&controls, &input, &layout, destination, true);
    CHECK(host_input_key_down(&input, HOST_KEY_W));
    return 0;
}

int main(void)
{
    if (check_layouts() || check_fingers())
        return 1;
    puts("touch controls pass");
    return 0;
}
