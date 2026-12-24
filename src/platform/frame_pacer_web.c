#include "platform/frame_pacer.h"

#include "platform/host_clock.h"

#include <emscripten.h>

// clang-format off
// False when the page has just lost the focus: the program then gets a frame at once, in which it
// saves and falls silent. A browser gives a hidden or closing tab no more animation frames. A room goes
// on without them, so there a hidden tab gets two frames a second, or the one that browsers allow.
EM_ASYNC_JS(int, next_animation_frame, (void), {
    return await new Promise(resolve => {
        const request = requestAnimationFrame(() => done(1));
        const leave = () => done(0);
        const timer = document.hidden && Module.room?.joined() ? setTimeout(() => done(1), 500) : 0;
        const done = shown => {
            cancelAnimationFrame(request);
            clearTimeout(timer);
            window.removeEventListener("blur", leave);
            resolve(shown);
        };
        window.addEventListener("blur", leave);
    });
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
    while (next_animation_frame() && host_clock_now() < resume_at - 0.002)
        ;
}
