#ifndef RAYLIB_EXIT_PROBE_H
#define RAYLIB_EXIT_PROBE_H
#include "sokol_gfx.h"
enum { WINDOW_WIDTH = 512, WINDOW_HEIGHT = 256 };
void probe_init(sg_environment environment);
// Returns true once both formats have been drawn and checked.
bool probe_frame(sg_swapchain swapchain);
#ifdef __EMSCRIPTEN__
const char *probe_web_renderer(void);
#endif
#endif
