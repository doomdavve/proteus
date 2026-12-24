#include "wake_velocity/wake_velocity_music_platform.h"

#include <stdio.h>

// The page has loaded the library already, or music start reports that it is missing.
bool wake_music_platform_sdk_path(char *out, size_t capacity)
{
    int n = snprintf(out, capacity, "/sunvox.wasm");
    return n > 0 && (size_t)n < capacity;
}
