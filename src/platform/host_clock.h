#ifndef PROTEUS_HOST_CLOCK_H
#define PROTEUS_HOST_CLOCK_H

// The process's monotonic clock. It needs no window or library initialization, so readings taken
// before and after a window opens compare.

// Seconds since an arbitrary fixed origin.
double host_clock_now(void);
// Give up the processor for about SECONDS; the system may sleep longer.
void host_clock_sleep(double seconds);

#endif
