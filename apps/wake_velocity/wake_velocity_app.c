#include "wake_velocity/wake_velocity_app.h"

#include "platform/host_clock.h"

double wake_app_now(void) { return host_clock_now(); }

void wake_app_title_open(void) { }

void wake_app_title_close(void) { }

bool wake_app_viewport(int *width, int *height)
{
    (void)width;
    (void)height;
    return false;
}
