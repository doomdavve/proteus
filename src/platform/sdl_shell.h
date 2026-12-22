#ifndef PROTEUS_SDL_SHELL_H
#define PROTEUS_SDL_SHELL_H

// Native SDL3 window, input event and monotonic clock shell.
// Keeps <SDL3/SDL.h> out of callers; SDL_GPU backends receive an opaque SDL_Window *.

#include "platform/host_input.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SDL_Window SDL_Window;

enum {
    PROTEUS_SDL_DEFAULT_WIDTH = 960,
    PROTEUS_SDL_DEFAULT_HEIGHT = 600,
    PROTEUS_SDL_ERROR_MAX = 256,
};

typedef struct ProteusSdlWindowConfig {
    const char *title;
    int width;
    int height;
    bool hidden;
    bool resizable;
    bool high_pixel_density;
} ProteusSdlWindowConfig;

typedef struct ProteusSdlWindowState {
    int logical_width;
    int logical_height;
    int pixel_width;
    int pixel_height;
    float display_scale;
    bool focused;
    bool minimized;
    bool quit_requested;
} ProteusSdlWindowState;

typedef struct ProteusSdlFrameEvents {
    bool quit;
    bool resized;
    bool focus_changed;
    bool focused;
    bool minimized;
    int logical_width;
    int logical_height;
    int pixel_width;
    int pixel_height;
    float display_scale;
} ProteusSdlFrameEvents;

typedef struct ProteusSdlShell {
    SDL_Window *window;
    uint32_t window_id;
    bool video_initialized;
    bool text_input;
    ProteusSdlWindowState state;
    char error[PROTEUS_SDL_ERROR_MAX];
} ProteusSdlShell;

// Return CONFIG with empty title and non-positive dimensions replaced by shell defaults.
ProteusSdlWindowConfig proteus_sdl_shell_normalize_config(ProteusSdlWindowConfig config);

// Pure state initialization and per-frame event transitions (display-free testable).
void proteus_sdl_shell_state_init(ProteusSdlWindowState *state, int logical_width,
    int logical_height, int pixel_width, int pixel_height, float display_scale, bool focused,
    bool minimized);
void proteus_sdl_shell_state_begin_frame(
    const ProteusSdlWindowState *state, ProteusSdlFrameEvents *events);
void proteus_sdl_shell_state_apply_quit(
    ProteusSdlWindowState *state, ProteusSdlFrameEvents *events);
void proteus_sdl_shell_state_apply_resize(ProteusSdlWindowState *state,
    ProteusSdlFrameEvents *events, int logical_width, int logical_height, int pixel_width,
    int pixel_height, float display_scale);
void proteus_sdl_shell_state_apply_focus(
    ProteusSdlWindowState *state, ProteusSdlFrameEvents *events, bool focused);
void proteus_sdl_shell_state_apply_minimized(
    ProteusSdlWindowState *state, ProteusSdlFrameEvents *events, bool minimized);

// Initialize SDL video subsystem (ref-counted) and open an SDL window from CONFIG (or defaults).
bool proteus_sdl_shell_open(ProteusSdlShell *shell, const ProteusSdlWindowConfig *config);
// Destroy the window and release this shell's SDL video subsystem reference; safe if unopened.
void proteus_sdl_shell_close(ProteusSdlShell *shell);

// Drain pending SDL events into OUT_EVENTS and update shell state. INPUT, when given, begins a new
// frame and receives the keyboard, text and mouse events.
// Returns true while open and quit has not been requested.
bool proteus_sdl_shell_poll_events(
    ProteusSdlShell *shell, HostInput *input, ProteusSdlFrameEvents *out_events);

// Text mode is for text fields only: characters come from the system's text input, with dead keys
// and input methods, which may hold back the presses they use. It is off after opening. While off,
// every press is reported and characters come from the presses and repeats themselves, by the
// current layout, except with Ctrl or Cmd held. AltGr counts as itself, not as Ctrl+Alt.
bool proteus_sdl_shell_set_text_input(ProteusSdlShell *shell, bool enabled);

// Hide the cursor and report motion only, without the window edge stopping it. SDL suspends the
// lock while the window is unfocused. INPUT is the state passed to poll_events.
bool proteus_sdl_shell_set_pointer_lock(ProteusSdlShell *shell, HostInput *input, bool locked);
bool proteus_sdl_shell_pointer_locked(const ProteusSdlShell *shell);

// Borderless fullscreen at the desktop resolution.
bool proteus_sdl_shell_toggle_fullscreen(ProteusSdlShell *shell);
bool proteus_sdl_shell_fullscreen(const ProteusSdlShell *shell);

// Sizes are logical; the new size reaches the shell state through the next poll_events.
bool proteus_sdl_shell_set_size(ProteusSdlShell *shell, int width, int height);
bool proteus_sdl_shell_set_min_size(ProteusSdlShell *shell, int width, int height);
bool proteus_sdl_shell_set_title(ProteusSdlShell *shell, const char *title);
bool proteus_sdl_shell_show(ProteusSdlShell *shell);
bool proteus_sdl_shell_focused(const ProteusSdlShell *shell);
// Refresh rate of the window's display in whole Hz, or 0 when unknown.
int proteus_sdl_shell_refresh_rate(const ProteusSdlShell *shell);

// Copy the clipboard text into BUFFER, cut at a whole character if it doesn't fit. Returns false
// (and an empty string) when there is no text. The clipboard needs an open shell.
bool proteus_sdl_clipboard_get(char *buffer, size_t capacity);
bool proteus_sdl_clipboard_set(const char *text);

SDL_Window *proteus_sdl_shell_window(const ProteusSdlShell *shell);
const char *proteus_sdl_shell_error(const ProteusSdlShell *shell);
const ProteusSdlWindowState *proteus_sdl_shell_state(const ProteusSdlShell *shell);

// Monotonic clock in nanoseconds since SDL initialization (lazy-initialized).
uint64_t proteus_sdl_clock_now_ns(void);
// Elapsed seconds between PREV_NS and NOW_NS; backwards steps return 0.0, capped at MAX_DT if > 0.
double proteus_sdl_clock_step_seconds(uint64_t prev_ns, uint64_t now_ns, double max_dt);
// Sleep for at least NS nanoseconds (no-op when NS == 0).
void proteus_sdl_delay_ns(uint64_t ns);

#endif
