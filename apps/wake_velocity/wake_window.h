#ifndef WAKE_WINDOW_H
#define WAKE_WINDOW_H
// The game window as the application sees it: one frame's input, size, focus and timing. The game
// owns one value and passes it, or just its HostInput, to the modules that need it; tests fill it
// in themselves. The clock is wake_app_now (wake_velocity_app.h).

#include "platform/host_input.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct WakeSdlHost WakeSdlHost;

typedef struct WakeWindow {
    HostInput input;
    int width, height; // Logical pixels, the units of the pointer position.
    int pixel_width, pixel_height;
    float display_scale;
    int refresh_rate; // The display's, in Hz; 0 when unknown.
    float frame_time; // Seconds between the last two presented frames.
    bool focused, minimized, fullscreen, closing;
    // Set by the game: a text field (the console, a title field) takes the typed characters. Only
    // then may the window use the system's text input, which can hold back keys.
    bool text_input;
    // Set by the game: a scripted run (--frames, a hidden window) counts as focused, so it doesn't
    // pause when another window has the focus.
    bool unattended;
} WakeWindow;

// Start a frame: take the input since the last one and update the rest. Every press, character
// and motion is seen by exactly one frame. False once the player closed the window.
bool wake_window_begin_frame(WakeWindow *window);
// Update everything except the input, for a window that just opened or changed display.
void wake_window_refresh(WakeWindow *window);
// End drawing and show the frame. False when it failed.
bool wake_window_present(void);
void wake_window_set_pointer_lock(WakeWindow *window, bool locked);
void wake_window_toggle_fullscreen(WakeWindow *window);
// Copy the clipboard's text, cut to fit. False without text.
bool wake_window_clipboard_get(char *text, size_t capacity);
void wake_window_clipboard_set(const char *text);

// Before any other call: the window these functions speak for. Attach it again when the title or a
// session takes over, so that its first frame_time does not hold the loading before it. Detach it
// with NULL before HOST closes.
void wake_window_attach(WakeSdlHost *host);

#endif
