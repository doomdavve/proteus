// Absolute-deadline frame pacing for windowed loops.
//
// Measuring each wait from the end of the previous frame loses every oversleep; on macOS the game
// settled near 58.6 Hz that way. The pacer keeps a chain of deadlines instead and repays a late
// frame from the next one. Call frame_pacer_wait() just before presenting: the wait then precedes
// the swap and input is still polled right after it.
#pragma once

#include <stdbool.h>

#define FRAME_PACER_HZ 60
// With vsync the swap paces the loop. The backstop runs this much faster than the display so it
// never holds back a swap that vsync would present on time, yet still caps hidden or occluded
// windows whose swaps stop blocking.
#define FRAME_PACER_VSYNC_HEADROOM 1.1
// Sleep stops this far before a deadline and the rest is spun, absorbing typical oversleep.
#define FRAME_PACER_SPIN_SECONDS 0.001
// Longer sleeps oversleep more, so part of the remainder is spun too.
#define FRAME_PACER_SLEEP_SHARE 0.95

typedef struct {
    double period; // Seconds per frame; 0 disables pacing.
    double deadline; // Time of the current frame boundary.
    bool started;
} FramePacer;

void frame_pacer_init(FramePacer *pacer, double hz);
// The backstop for a loop paced by vsync on a display of REFRESH_RATE Hz (0 when unknown: 60).
void frame_pacer_init_vsync(FramePacer *pacer, int refresh_rate);
// Advances the deadline chain at time NOW and returns the absolute time to wait until, which is NOW
// when the frame is late. A frame more than one period behind restarts the chain at NOW rather than
// being repaid with a burst of short frames.
double frame_pacer_next(FramePacer *pacer, double now);
// Advances the chain from the monotonic time NOW and waits for the frame's deadline.
void frame_pacer_wait(FramePacer *pacer, double now);
// Call right after presenting. A browser shows frames and delivers input only while the program
// waits, and takes back a frame that is not presented before the next wait. So there
// frame_pacer_wait only notes the deadline and the waiting is done here; elsewhere this is empty.
void frame_pacer_presented(void);
