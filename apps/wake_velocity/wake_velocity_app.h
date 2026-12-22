#ifndef WAKE_VELOCITY_APP_H
#define WAKE_VELOCITY_APP_H
// AR3 application lifecycle for wake_velocity: the process clock, the page's
// viewport and the title's start and stop. CMake selects wake_velocity_app.c (native) or
// wake_velocity_app_web.c (browser). Sessions, frame pacing and audio streams keep their own
// owners; this holds only what differs between the native loop and the page.
#include <stdbool.h>

// Monotonic seconds for plugin request and acceptance timestamps. The browser's clock
// (performance.now) keeps one origin for the page, across InitWindow resetting GLFW's clock.
// Native uses host_clock_now, whose origin does not depend on the window either.
double wake_app_now(void);
// After the title's window opens, before its first frame: the browser targets 60 fps (each
// frame yields to the page) and opens audio inside the page's Play gesture. Native: nothing,
// since its title paces itself and sessions open audio (boat_audio).
void wake_app_title_open(void);
// After the title's last frame, before its window closes: the browser closes audio.
void wake_app_title_close(void);

// The browser's bounded low-resolution viewport (logical frame size) once resizing settles:
// true with WIDTH and HEIGHT set, read each frame before the frame's input. Native: false (the
// window's frame size does not follow the window).
bool wake_app_viewport(int *width, int *height);
#endif
