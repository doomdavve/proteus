#include "wake_velocity/wake_velocity_music_platform.h"

#include <emscripten.h>

EM_JS(void, wake_js_music_bridge_reset, (void), {
    if (globalThis.BoatMusicBridge)
        globalThis.BoatMusicBridge.reset();
})

bool wake_music_platform_sdk_path(char *out, size_t capacity)
{
    if (out && capacity)
        out[0] = '\0';
    return false;
}

void wake_music_platform_reset(void) { wake_js_music_bridge_reset(); }
