#ifndef PROTEUS_SDL_SHELL_H
#define PROTEUS_SDL_SHELL_H

// Minimal native SDL3 window, event and monotonic clock shell (RE3.1b).
// Keeps <SDL3/SDL.h> out of callers; SDL_GPU backends receive an opaque SDL_Window *.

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

// Drain pending SDL events into OUT_EVENTS and update shell state.
// Returns true while open and quit has not been requested.
bool proteus_sdl_shell_poll_events(ProteusSdlShell *shell, ProteusSdlFrameEvents *out_events);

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
