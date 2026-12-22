#include "platform/sdl_shell.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static void set_error_from_sdl(ProteusSdlShell *shell, const char *context)
{
    if (!shell) {
        return;
    }
    const char *sdl_err = SDL_GetError();
    if (sdl_err && sdl_err[0] != '\0') {
        snprintf(shell->error, sizeof(shell->error), "%s: %s", context, sdl_err);
    } else {
        snprintf(shell->error, sizeof(shell->error), "%s", context);
    }
}

static int clamp_non_negative(int value) { return value > 0 ? value : 0; }

static float normalize_scale(float scale) { return scale > 0.0f ? scale : 1.0f; }

static void sync_events_snapshot(const ProteusSdlWindowState *state, ProteusSdlFrameEvents *events)
{
    if (!state || !events) {
        return;
    }
    events->quit = state->quit_requested;
    events->focused = state->focused;
    events->minimized = state->minimized;
    events->logical_width = state->logical_width;
    events->logical_height = state->logical_height;
    events->pixel_width = state->pixel_width;
    events->pixel_height = state->pixel_height;
    events->display_scale = state->display_scale;
}

ProteusSdlWindowConfig proteus_sdl_shell_normalize_config(ProteusSdlWindowConfig config)
{
    if (!config.title || config.title[0] == '\0') {
        config.title = "Wake Velocity";
    }
    if (config.width <= 0) {
        config.width = PROTEUS_SDL_DEFAULT_WIDTH;
    }
    if (config.height <= 0) {
        config.height = PROTEUS_SDL_DEFAULT_HEIGHT;
    }
    return config;
}

void proteus_sdl_shell_state_init(ProteusSdlWindowState *state, int logical_width,
    int logical_height, int pixel_width, int pixel_height, float display_scale, bool focused,
    bool minimized)
{
    if (!state) {
        return;
    }
    memset(state, 0, sizeof(*state));
    state->logical_width = clamp_non_negative(logical_width);
    state->logical_height = clamp_non_negative(logical_height);
    state->pixel_width = clamp_non_negative(pixel_width);
    state->pixel_height = clamp_non_negative(pixel_height);
    state->display_scale = normalize_scale(display_scale);
    state->focused = focused;
    state->minimized = minimized;
    state->quit_requested = false;
}

void proteus_sdl_shell_state_begin_frame(
    const ProteusSdlWindowState *state, ProteusSdlFrameEvents *events)
{
    if (!events) {
        return;
    }
    memset(events, 0, sizeof(*events));
    if (!state) {
        events->display_scale = 1.0f;
        return;
    }
    sync_events_snapshot(state, events);
}

void proteus_sdl_shell_state_apply_quit(ProteusSdlWindowState *state, ProteusSdlFrameEvents *events)
{
    if (state) {
        state->quit_requested = true;
    }
    if (events) {
        events->quit = true;
    }
}

void proteus_sdl_shell_state_apply_resize(ProteusSdlWindowState *state,
    ProteusSdlFrameEvents *events, int logical_width, int logical_height, int pixel_width,
    int pixel_height, float display_scale)
{
    if (!state) {
        return;
    }
    bool changed = false;
    if (logical_width >= 0 && logical_height >= 0
        && (logical_width != state->logical_width || logical_height != state->logical_height)) {
        state->logical_width = logical_width;
        state->logical_height = logical_height;
        changed = true;
    }
    if (pixel_width >= 0 && pixel_height >= 0
        && (pixel_width != state->pixel_width || pixel_height != state->pixel_height)) {
        state->pixel_width = pixel_width;
        state->pixel_height = pixel_height;
        changed = true;
    }
    if (display_scale > 0.0f && display_scale != state->display_scale) {
        state->display_scale = display_scale;
        changed = true;
    }
    if (events) {
        if (changed) {
            events->resized = true;
        }
        sync_events_snapshot(state, events);
    }
}

void proteus_sdl_shell_state_apply_focus(
    ProteusSdlWindowState *state, ProteusSdlFrameEvents *events, bool focused)
{
    if (!state) {
        return;
    }
    if (state->focused != focused) {
        state->focused = focused;
        if (events) {
            events->focus_changed = true;
        }
    }
    if (events) {
        events->focused = state->focused;
    }
}

void proteus_sdl_shell_state_apply_minimized(
    ProteusSdlWindowState *state, ProteusSdlFrameEvents *events, bool minimized)
{
    if (!state) {
        return;
    }
    state->minimized = minimized;
    if (events) {
        events->minimized = minimized;
    }
}

static void refresh_window_metrics(
    SDL_Window *window, int *logical_w, int *logical_h, int *pixel_w, int *pixel_h, float *scale)
{
    *logical_w = -1;
    *logical_h = -1;
    *pixel_w = -1;
    *pixel_h = -1;
    *scale = 0.0f;
    if (!window) {
        return;
    }
    int lw = 0;
    int lh = 0;
    if (SDL_GetWindowSize(window, &lw, &lh)) {
        *logical_w = lw;
        *logical_h = lh;
    }
    int pw = 0;
    int ph = 0;
    if (SDL_GetWindowSizeInPixels(window, &pw, &ph)) {
        *pixel_w = pw;
        *pixel_h = ph;
    }
    float s = SDL_GetWindowDisplayScale(window);
    if (s > 0.0f) {
        *scale = s;
    }
}

bool proteus_sdl_shell_open(ProteusSdlShell *shell, const ProteusSdlWindowConfig *config)
{
    if (!shell) {
        return false;
    }
    memset(shell, 0, sizeof(*shell));

    ProteusSdlWindowConfig cfg
        = proteus_sdl_shell_normalize_config(config ? *config : (ProteusSdlWindowConfig) { 0 });

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        set_error_from_sdl(shell, "SDL_InitSubSystem(SDL_INIT_VIDEO) failed");
        return false;
    }
    shell->video_initialized = true;

    SDL_WindowFlags flags = 0;
    if (cfg.hidden) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    if (cfg.resizable) {
        flags |= SDL_WINDOW_RESIZABLE;
    }
    if (cfg.high_pixel_density) {
        flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    }

    SDL_Window *window = SDL_CreateWindow(cfg.title, cfg.width, cfg.height, flags);
    if (!window) {
        set_error_from_sdl(shell, "SDL_CreateWindow failed");
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        shell->video_initialized = false;
        return false;
    }

    shell->window = window;
    shell->window_id = (uint32_t)SDL_GetWindowID(window);

    int lw = cfg.width;
    int lh = cfg.height;
    int pw = cfg.width;
    int ph = cfg.height;
    float scale = 1.0f;
    refresh_window_metrics(window, &lw, &lh, &pw, &ph, &scale);
    if (lw < 0 || lh < 0) {
        lw = cfg.width;
        lh = cfg.height;
    }
    if (pw < 0 || ph < 0) {
        pw = lw;
        ph = lh;
    }
    SDL_WindowFlags current_flags = SDL_GetWindowFlags(window);
    bool focused = (current_flags & SDL_WINDOW_INPUT_FOCUS) != 0;
    bool minimized = (current_flags & SDL_WINDOW_MINIMIZED) != 0;

    proteus_sdl_shell_state_init(&shell->state, lw, lh, pw, ph, scale, focused, minimized);
    return true;
}

void proteus_sdl_shell_close(ProteusSdlShell *shell)
{
    if (!shell) {
        return;
    }
    if (shell->window) {
        SDL_DestroyWindow(shell->window);
        shell->window = NULL;
    }
    shell->window_id = 0;
    if (shell->video_initialized) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        shell->video_initialized = false;
    }
    memset(&shell->state, 0, sizeof(shell->state));
}

bool proteus_sdl_shell_poll_events(ProteusSdlShell *shell, ProteusSdlFrameEvents *out_events)
{
    ProteusSdlFrameEvents events;
    proteus_sdl_shell_state_begin_frame(shell ? &shell->state : NULL, &events);
    if (!shell || !shell->window) {
        if (out_events) {
            *out_events = events;
        }
        return false;
    }

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            proteus_sdl_shell_state_apply_quit(&shell->state, &events);
            continue;
        }
        if (event.type < SDL_EVENT_WINDOW_FIRST || event.type > SDL_EVENT_WINDOW_LAST) {
            continue;
        }
        if (shell->window_id != 0 && event.window.windowID != (SDL_WindowID)shell->window_id) {
            continue;
        }
        switch (event.type) {
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            proteus_sdl_shell_state_apply_quit(&shell->state, &events);
            break;
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_CHANGED: {
            int lw = -1;
            int lh = -1;
            int pw = -1;
            int ph = -1;
            float scale = 0.0f;
            refresh_window_metrics(shell->window, &lw, &lh, &pw, &ph, &scale);
            proteus_sdl_shell_state_apply_resize(&shell->state, &events, lw, lh, pw, ph, scale);
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            proteus_sdl_shell_state_apply_focus(&shell->state, &events, true);
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            proteus_sdl_shell_state_apply_focus(&shell->state, &events, false);
            break;
        case SDL_EVENT_WINDOW_MINIMIZED:
            proteus_sdl_shell_state_apply_minimized(&shell->state, &events, true);
            break;
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MAXIMIZED: {
            proteus_sdl_shell_state_apply_minimized(&shell->state, &events, false);
            int lw = -1;
            int lh = -1;
            int pw = -1;
            int ph = -1;
            float scale = 0.0f;
            refresh_window_metrics(shell->window, &lw, &lh, &pw, &ph, &scale);
            proteus_sdl_shell_state_apply_resize(&shell->state, &events, lw, lh, pw, ph, scale);
            break;
        }
        default:
            break;
        }
    }

    if (out_events) {
        *out_events = events;
    }
    return !events.quit;
}

SDL_Window *proteus_sdl_shell_window(const ProteusSdlShell *shell)
{
    return shell ? shell->window : NULL;
}

const char *proteus_sdl_shell_error(const ProteusSdlShell *shell)
{
    return shell ? shell->error : "";
}

const ProteusSdlWindowState *proteus_sdl_shell_state(const ProteusSdlShell *shell)
{
    return shell ? &shell->state : NULL;
}

uint64_t proteus_sdl_clock_now_ns(void) { return (uint64_t)SDL_GetTicksNS(); }

double proteus_sdl_clock_step_seconds(uint64_t prev_ns, uint64_t now_ns, double max_dt)
{
    if (now_ns <= prev_ns) {
        return 0.0;
    }
    double dt = (double)(now_ns - prev_ns) * 1e-9;
    if (max_dt > 0.0 && dt > max_dt) {
        return max_dt;
    }
    return dt;
}

void proteus_sdl_delay_ns(uint64_t ns)
{
    if (ns == 0) {
        return;
    }
    SDL_DelayNS(ns);
}
