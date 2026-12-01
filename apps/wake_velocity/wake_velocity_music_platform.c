#include "wake_velocity/wake_velocity_music_platform.h"

#include "raylib.h"

#include <stdio.h>

bool wake_music_platform_sdk_path(char *out, size_t capacity)
{
    if (!out || !capacity)
        return false;
    out[0] = '\0';
#if defined(_WIN32)
    static const char LIB_NAME[] = "sunvox.dll";
#elif defined(__APPLE__)
    static const char LIB_NAME[] = "sunvox.dylib";
#else
    static const char LIB_NAME[] = "sunvox.so";
#endif
    const char *app_dir = GetApplicationDirectory();
    if (app_dir && app_dir[0]) {
        char candidate[4096];
        int n = snprintf(candidate, sizeof(candidate), "%s%s", app_dir, LIB_NAME);
        if (n > 0 && (size_t)n < sizeof(candidate) && FileExists(candidate)) {
            snprintf(out, capacity, "%s", candidate);
            return true;
        }
    }
#ifdef PROTEUS_SUNVOX_LIBRARY
    if (PROTEUS_SUNVOX_LIBRARY[0] && FileExists(PROTEUS_SUNVOX_LIBRARY)) {
        snprintf(out, capacity, "%s", PROTEUS_SUNVOX_LIBRARY);
        return true;
    }
#endif
    return false;
}

void wake_music_platform_reset(void) { }
