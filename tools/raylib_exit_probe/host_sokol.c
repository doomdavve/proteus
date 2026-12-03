#define SOKOL_IMPL
#include "tools/raylib_exit_probe/probe.h"

#include "sokol_app.h"
#include "sokol_glue.h"
#include "sokol_log.h"

static void init(void) { probe_init(sglue_environment()); }
static bool finished;
static void frame(void)
{
    if (!finished) {
        finished = probe_frame(sglue_swapchain());
#ifndef __EMSCRIPTEN__
        if (finished)
            sapp_quit();
#endif
    }
}
sapp_desc sokol_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return (sapp_desc) { .init_cb = init,
        .frame_cb = frame,
        .cleanup_cb = sg_shutdown,
        .width = WINDOW_WIDTH,
        .height = WINDOW_HEIGHT,
        .window_title = "RE1.3 Sokol",
        .depth_format = SAPP_PIXELFORMAT_NONE,
        .html5.canvas_resize = true,
        .logger.func = slog_func };
}
