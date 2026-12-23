#ifndef WAKE_VELOCITY_APP_H
#define WAKE_VELOCITY_APP_H
// The process clock, and hooks around the title and viewport that only the browser build (removed
// in RE5.2) used.
#include <stdbool.h>

// Monotonic seconds for plugin request and acceptance timestamps (host_clock_now).
double wake_app_now(void);
// After the title's window opens, before its first frame. Does nothing.
void wake_app_title_open(void);
// After the title's last frame, before its window closes. Does nothing.
void wake_app_title_close(void);

// A new logical frame size to follow. Always false: the frame's size does not follow the window.
bool wake_app_viewport(int *width, int *height);
#endif
