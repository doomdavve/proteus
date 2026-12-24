#include "platform/frame_pacer.h"

#include "platform/host_clock.h"

void frame_pacer_init_vsync(FramePacer *pacer, int refresh_rate)
{
    frame_pacer_init(
        pacer, (refresh_rate > 0 ? refresh_rate : FRAME_PACER_HZ) * FRAME_PACER_VSYNC_HEADROOM);
}

void frame_pacer_wait(FramePacer *pacer, double now)
{
    double started = host_clock_now();
    double wait = frame_pacer_next(pacer, now) - now;
    host_clock_sleep((wait - FRAME_PACER_SPIN_SECONDS) * FRAME_PACER_SLEEP_SHARE);
    while (host_clock_now() - started < wait) { }
}

void frame_pacer_presented(void) { }
