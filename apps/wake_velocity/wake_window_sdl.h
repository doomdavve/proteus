#ifndef WAKE_WINDOW_SDL_H
#define WAKE_WINDOW_SDL_H
// wake_window.h over the SDL renderer's window. wake_window_raylib.c forwards here while
// wake_window_use_sdl names a renderer; RE4.1d renames these to the public functions.
#include "wake_velocity/wake_window.h"

bool wake_window_sdl_active(void);
void wake_window_sdl_refresh(WakeWindow *window);
bool wake_window_sdl_begin_frame(WakeWindow *window);
bool wake_window_sdl_present(void);
void wake_window_sdl_set_pointer_lock(WakeWindow *window, bool locked);
void wake_window_sdl_toggle_fullscreen(WakeWindow *window);

#endif
