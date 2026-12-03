#include "tools/raylib_exit_probe/probe.h"
#include <emscripten.h>

const char *probe_web_renderer(void)
{
    return emscripten_run_script_string(
        "(()=>{const g=Module.canvas.getContext('webgl2');"
        "const e=g.getExtension('WEBGL_debug_renderer_info');"
        "return g.getParameter(e?e.UNMASKED_RENDERER_WEBGL:g.RENDERER)})()");
}
