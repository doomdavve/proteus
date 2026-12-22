#include "wake_velocity/wake_window.h"

#include "platform/host_clock.h"
#include "wake_velocity/wake_sdl_host.h"

static WakeSdlHost *host;
static ProteusSdlShell *shell;
static double presented_at; // 0 before the first frame.
static float frame_time;

void wake_window_attach(WakeSdlHost *next)
{
    host = next;
    shell = next ? &next->shell : NULL;
    presented_at = 0;
    frame_time = 0;
}

void wake_window_refresh(WakeWindow *window)
{
    const ProteusSdlWindowState *state = proteus_sdl_shell_state(shell);
    // A minimised window may report no size; the last one still lays out the frame.
    if (state->logical_width > 0 && state->logical_height > 0) {
        window->width = state->logical_width;
        window->height = state->logical_height;
        window->pixel_width = state->pixel_width;
        window->pixel_height = state->pixel_height;
    }
    window->display_scale = state->display_scale;
    window->refresh_rate = proteus_sdl_shell_refresh_rate(shell);
    window->frame_time = frame_time;
    // A hidden window never gets the focus, and its scripted run must not pause for that.
    window->focused = state->focused || host->hidden;
    window->minimized = state->minimized;
    window->fullscreen = proteus_sdl_shell_fullscreen(shell);
    window->closing = state->quit_requested;
}

bool wake_window_begin_frame(WakeWindow *window)
{
    (void)proteus_sdl_shell_set_text_input(shell, window->text_input);
    (void)proteus_sdl_shell_poll_events(shell, &window->input, NULL);
    wake_window_refresh(window);
    return !window->closing;
}

bool wake_window_present(void)
{
    bool shown = wake_sdl_host_end_frame(host);
    double now = host_clock_now();
    frame_time = presented_at > 0 ? (float)(now - presented_at) : 0;
    presented_at = now;
    return shown;
}

void wake_window_set_pointer_lock(WakeWindow *window, bool locked)
{
    (void)proteus_sdl_shell_set_pointer_lock(shell, &window->input, locked);
}

void wake_window_toggle_fullscreen(WakeWindow *window)
{
    (void)proteus_sdl_shell_toggle_fullscreen(shell);
    wake_window_refresh(window);
}

bool wake_window_clipboard_get(char *text, size_t capacity)
{
    return proteus_sdl_clipboard_get(text, capacity);
}

void wake_window_clipboard_set(const char *text) { (void)proteus_sdl_clipboard_set(text); }
