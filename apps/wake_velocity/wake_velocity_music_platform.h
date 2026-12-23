#ifndef WAKE_VELOCITY_MUSIC_PLATFORM_H
#define WAKE_VELOCITY_MUSIC_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>

// Platform-specific SunVox SDK path resolution .
bool wake_music_platform_sdk_path(char *out, size_t capacity);

#endif
