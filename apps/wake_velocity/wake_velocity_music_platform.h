#ifndef WAKE_VELOCITY_MUSIC_PLATFORM_H
#define WAKE_VELOCITY_MUSIC_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>

// Platform-specific SunVox SDK path resolution (native) or browser bridge reset (Emscripten).
// CMake selects wake_velocity_music_platform.c or wake_velocity_music_platform_web.c.
bool wake_music_platform_sdk_path(char *out, size_t capacity);
void wake_music_platform_reset(void);

#endif
