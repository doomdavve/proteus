#ifndef WAKE_TOUCH_CONTROLS_H
#define WAKE_TOUCH_CONTROLS_H
// Driving on a touch screen: buttons in the game's picture that press the game's ordinary keys. The
// menus need nothing from here, because the first finger also moves and clicks the pointer.

#include "core/boat_types.h"
#include "platform/host_input.h"
#include "render/boat_ui_canvas.h"

#include <stdbool.h>

typedef enum {
    WAKE_TOUCH_MENU,
    WAKE_TOUCH_LEFT,
    WAKE_TOUCH_RIGHT,
    WAKE_TOUCH_FORWARD,
    WAKE_TOUCH_REVERSE,
    WAKE_TOUCH_FIRE,
    WAKE_TOUCH_WAVE,
    WAKE_TOUCH_TORPEDO,
    WAKE_TOUCH_BUTTONS
} WakeTouchButton;

typedef struct {
    BoatRect bounds[WAKE_TOUCH_BUTTONS]; // In frame pixels; no width when it is not shown.
    int frame_height;
    int instruments_bottom; // The frame height to draw the instruments for, above the buttons.
} WakeTouchLayout;

typedef struct {
    bool down[WAKE_TOUCH_BUTTONS];
} WakeTouchControls;

// The low-resolution frame that fills a phone's window at a whole scale, instead of 320x200 with
// borders. Buttons then come out near 48 window units, as wide as a thumb needs.
void wake_touch_frame(int window_width, int window_height, int *width, int *height);
WakeTouchLayout wake_touch_layout(int width, int height, bool weapons);
// Press and release the keys of the buttons under this frame's fingers. A finger works the buttons
// of the group it landed in, so a thumb can slide from LEFT to RIGHT but not onto a weapon.
// DESTINATION is where the frame is in the window. Without DRIVING only MENU works.
void wake_touch_update(WakeTouchControls *controls, HostInput *input, const WakeTouchLayout *layout,
    BoatRect destination, bool driving);
void wake_touch_draw(BoatUiCanvas *canvas, const WakeTouchControls *controls,
    const WakeTouchLayout *layout, bool driving);

#endif
