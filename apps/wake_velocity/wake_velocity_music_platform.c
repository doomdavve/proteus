#include "wake_velocity/wake_velocity_music_platform.h"

#include "platform/boat_file.h"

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
    char directory[4096], candidate[4096 + sizeof(LIB_NAME)];
    if (boat_file_executable_directory(directory, sizeof(directory))) {
        snprintf(candidate, sizeof(candidate), "%s%s", directory, LIB_NAME);
        if (boat_file_exists(candidate)) {
            snprintf(out, capacity, "%s", candidate);
            return true;
        }
    }
#ifdef PROTEUS_SUNVOX_LIBRARY
    if (PROTEUS_SUNVOX_LIBRARY[0] && boat_file_exists(PROTEUS_SUNVOX_LIBRARY)) {
        snprintf(out, capacity, "%s", PROTEUS_SUNVOX_LIBRARY);
        return true;
    }
#endif
    return false;
}

void wake_music_platform_reset(void) { }
