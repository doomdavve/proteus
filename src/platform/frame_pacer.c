#include "platform/frame_pacer.h"

void frame_pacer_init(FramePacer *pacer, double hz)
{
    *pacer = (FramePacer) { .period = hz > 0 ? 1.0 / hz : 0 };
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
