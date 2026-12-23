#include "platform/frame_pacer.h"

#include "platform/host_clock.h"

void frame_pacer_init(FramePacer *pacer, double hz)
{
    *pacer = (FramePacer) { .period = hz > 0 ? 1.0 / hz : 0 };
}

void frame_pacer_init_vsync(FramePacer *pacer, int refresh_rate)
{
    frame_pacer_init(
        pacer, (refresh_rate > 0 ? refresh_rate : FRAME_PACER_HZ) * FRAME_PACER_VSYNC_HEADROOM);
}

double frame_pacer_next(FramePacer *pacer, double now)
{
    if (pacer->period <= 0)
        return now;
    double target = pacer->deadline + pacer->period;
    if (!pacer->started || now > target + pacer->period) {
        pacer->started = true;
        pacer->deadline = now;
        return now;
    }
    pacer->deadline = target;
    return now < target ? target : now;
}

void frame_pacer_wait(FramePacer *pacer, double now)
{
    double started = host_clock_now();
    double wait = frame_pacer_next(pacer, now) - now;
    host_clock_sleep((wait - FRAME_PACER_SPIN_SECONDS) * FRAME_PACER_SLEEP_SHARE);
    while (host_clock_now() - started < wait) { }
}
