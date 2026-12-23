#include "wake_velocity/wake_velocity_app.h"

#include "platform/host_clock.h"

double wake_app_now(void) { return host_clock_now(); }
