#include "platform/frame_pacer.h"

#include "platform/host_clock.h"

#include <emscripten.h>

// clang-format off
EM_ASYNC_JS(void, next_animation_frame, (void), {
    await new Promise(resolve => requestAnimationFrame(resolve));
})
// clang-format on

// Animation frames follow the display, whose rate the browser does not tell.
void frame_pacer_init_vsync(FramePacer *pacer, int refresh_rate)
{
    (void)refresh_rate;
    frame_pacer_init(pacer, 0);
}

static double resume_at; // Host clock time before which the next frame should not start.

void frame_pacer_wait(FramePacer *pacer, double now)
{
    resume_at = host_clock_now() + frame_pacer_next(pacer, now) - now;
}

// A frame rate below the display's skips animation frames until the deadline is near.
void frame_pacer_presented(void)
{
    do {
        next_animation_frame();
    } while (host_clock_now() < resume_at - 0.002);
}
