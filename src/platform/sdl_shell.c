#include "platform/sdl_shell.h"

#include <SDL3/SDL.h>
#include <math.h>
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

static int display_refresh_rate(SDL_Window *window)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    return mode && mode->refresh_rate > 0 ? (int)lroundf(mode->refresh_rate) : 0;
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

    // Held keys repeat instead of opening the accent popup, trackpads keep their scroll inertia,
    // and the click that focuses the window counts, as they did under raylib.
    SDL_SetHint(SDL_HINT_MAC_PRESS_AND_HOLD, "0");
    SDL_SetHint(SDL_HINT_MAC_SCROLL_MOMENTUM, "1");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    // Fullscreen covers the desktop at once, without moving to a separate macOS Space.
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, "0");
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
    shell->refresh_rate = display_refresh_rate(window);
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
    shell->text_input = false;
    if (shell->video_initialized) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        shell->video_initialized = false;
    }
    memset(&shell->state, 0, sizeof(shell->state));
}

static HostKey host_key(SDL_Scancode code)
{
    switch (code) {
    case SDL_SCANCODE_A:
        return HOST_KEY_A;
    case SDL_SCANCODE_B:
        return HOST_KEY_B;
    case SDL_SCANCODE_C:
        return HOST_KEY_C;
    case SDL_SCANCODE_D:
        return HOST_KEY_D;
    case SDL_SCANCODE_E:
        return HOST_KEY_E;
    case SDL_SCANCODE_F:
        return HOST_KEY_F;
    case SDL_SCANCODE_G:
        return HOST_KEY_G;
    case SDL_SCANCODE_H:
        return HOST_KEY_H;
    case SDL_SCANCODE_J:
        return HOST_KEY_J;
    case SDL_SCANCODE_K:
        return HOST_KEY_K;
    case SDL_SCANCODE_L:
        return HOST_KEY_L;
    case SDL_SCANCODE_M:
        return HOST_KEY_M;
    case SDL_SCANCODE_N:
        return HOST_KEY_N;
    case SDL_SCANCODE_P:
        return HOST_KEY_P;
    case SDL_SCANCODE_Q:
        return HOST_KEY_Q;
    case SDL_SCANCODE_R:
        return HOST_KEY_R;
    case SDL_SCANCODE_S:
        return HOST_KEY_S;
    case SDL_SCANCODE_V:
        return HOST_KEY_V;
    case SDL_SCANCODE_W:
        return HOST_KEY_W;
    case SDL_SCANCODE_Z:
        return HOST_KEY_Z;
    case SDL_SCANCODE_1:
        return HOST_KEY_ONE;
    case SDL_SCANCODE_2:
        return HOST_KEY_TWO;
    case SDL_SCANCODE_3:
        return HOST_KEY_THREE;
    case SDL_SCANCODE_MINUS:
        return HOST_KEY_MINUS;
    case SDL_SCANCODE_EQUALS:
        return HOST_KEY_EQUAL;
    case SDL_SCANCODE_LEFTBRACKET:
        return HOST_KEY_LEFT_BRACKET;
    case SDL_SCANCODE_RIGHTBRACKET:
        return HOST_KEY_RIGHT_BRACKET;
    case SDL_SCANCODE_BACKSLASH:
        return HOST_KEY_BACKSLASH;
    case SDL_SCANCODE_GRAVE:
        return HOST_KEY_GRAVE;
    case SDL_SCANCODE_SPACE:
        return HOST_KEY_SPACE;
    case SDL_SCANCODE_RETURN:
        return HOST_KEY_ENTER;
    case SDL_SCANCODE_ESCAPE:
        return HOST_KEY_ESCAPE;
    case SDL_SCANCODE_TAB:
        return HOST_KEY_TAB;
    case SDL_SCANCODE_BACKSPACE:
        return HOST_KEY_BACKSPACE;
    case SDL_SCANCODE_DELETE:
        return HOST_KEY_DELETE;
    case SDL_SCANCODE_LEFT:
        return HOST_KEY_LEFT;
    case SDL_SCANCODE_RIGHT:
        return HOST_KEY_RIGHT;
    case SDL_SCANCODE_UP:
        return HOST_KEY_UP;
    case SDL_SCANCODE_DOWN:
        return HOST_KEY_DOWN;
    case SDL_SCANCODE_HOME:
        return HOST_KEY_HOME;
    case SDL_SCANCODE_END:
        return HOST_KEY_END;
    case SDL_SCANCODE_PAGEUP:
        return HOST_KEY_PAGE_UP;
    case SDL_SCANCODE_PAGEDOWN:
        return HOST_KEY_PAGE_DOWN;
    case SDL_SCANCODE_F2:
        return HOST_KEY_F2;
    case SDL_SCANCODE_F3:
        return HOST_KEY_F3;
    case SDL_SCANCODE_F4:
        return HOST_KEY_F4;
    case SDL_SCANCODE_F5:
        return HOST_KEY_F5;
    case SDL_SCANCODE_F6:
        return HOST_KEY_F6;
    case SDL_SCANCODE_F7:
        return HOST_KEY_F7;
    case SDL_SCANCODE_F8:
        return HOST_KEY_F8;
    case SDL_SCANCODE_F9:
        return HOST_KEY_F9;
    case SDL_SCANCODE_F10:
        return HOST_KEY_F10;
    case SDL_SCANCODE_F11:
        return HOST_KEY_F11;
    case SDL_SCANCODE_KP_PLUS:
        return HOST_KEY_KP_ADD;
    case SDL_SCANCODE_KP_MINUS:
        return HOST_KEY_KP_SUBTRACT;
    case SDL_SCANCODE_KP_ENTER:
        return HOST_KEY_KP_ENTER;
    case SDL_SCANCODE_LSHIFT:
        return HOST_KEY_LEFT_SHIFT;
    case SDL_SCANCODE_RSHIFT:
        return HOST_KEY_RIGHT_SHIFT;
    case SDL_SCANCODE_LCTRL:
        return HOST_KEY_LEFT_CONTROL;
    case SDL_SCANCODE_RCTRL:
        return HOST_KEY_RIGHT_CONTROL;
    case SDL_SCANCODE_LALT:
        return HOST_KEY_LEFT_ALT;
    case SDL_SCANCODE_RALT:
        return HOST_KEY_RIGHT_ALT;
    case SDL_SCANCODE_LGUI:
        return HOST_KEY_LEFT_SUPER;
    case SDL_SCANCODE_RGUI:
        return HOST_KEY_RIGHT_SUPER;
#ifndef _WIN32 // The key never opened the console there: GLFW gives it another name on Windows.
    case SDL_SCANCODE_NONUSBACKSLASH:
        return HOST_KEY_ISO;
#endif
    default:
        return HOST_KEY_NONE;
    }
}

static void apply_character(HostInput *input, Uint32 codepoint)
{
    // SDL reports malformed bytes as U+FFFD, and keys without a character as codes above Unicode.
    // Control characters and the macOS function-key range aren't text either.
    if (codepoint < 32 || (codepoint > 126 && codepoint < 160)
        || (codepoint >= 0xf700 && codepoint <= 0xf7ff)
        || codepoint == SDL_INVALID_UNICODE_CODEPOINT || codepoint > 0x10ffff) {
        return;
    }
    host_input_apply_text(input, codepoint);
}

static void apply_text(HostInput *input, const char *text)
{
    Uint32 codepoint;
    while (text && (codepoint = SDL_StepUTF8(&text, NULL)) != 0) {
        apply_character(input, codepoint);
    }
}

static Uint32 keypad_character(SDL_Scancode code, bool num_lock)
{
    static const char digits[] = "1234567890.";
    if (code >= SDL_SCANCODE_KP_1 && code <= SDL_SCANCODE_KP_PERIOD) {
        return num_lock ? (Uint32)digits[code - SDL_SCANCODE_KP_1] : 0;
    }
    switch (code) {
    case SDL_SCANCODE_KP_DIVIDE:
        return '/';
    case SDL_SCANCODE_KP_MULTIPLY:
        return '*';
    case SDL_SCANCODE_KP_MINUS:
        return '-';
    case SDL_SCANCODE_KP_PLUS:
        return '+';
    default:
        return 0;
    }
}

// The character a press types outside text input, or 0 (or a code above Unicode) for none.
static Uint32 key_character(SDL_Scancode code, SDL_Keymod mod)
{
    if (mod & SDL_KMOD_GUI) {
        return 0;
    }
    // Windows reports AltGr as right Alt or as Ctrl+Alt, but its keymap, like the Linux ones, files
    // the AltGr characters under MODE. The macOS keymap files Option's under ALT instead.
    bool ctrl = (mod & SDL_KMOD_CTRL) != 0;
    if ((mod & (SDL_KMOD_RALT | SDL_KMOD_MODE)) || (ctrl && (mod & SDL_KMOD_ALT))) {
        SDL_Keymod shifts = mod & (SDL_KMOD_SHIFT | SDL_KMOD_CAPS);
        SDL_Keycode plain = SDL_GetKeyFromScancode(code, shifts, false);
        SDL_Keycode altgr = SDL_GetKeyFromScancode(code, shifts | SDL_KMOD_MODE, false);
        if (altgr != SDLK_UNKNOWN && altgr != plain) {
            return altgr;
        }
    }
    if (ctrl) {
        return 0;
    }
#ifdef __APPLE__ // Mac keyboards have no Num Lock.
    bool num_lock = true;
#else
    bool num_lock = (mod & SDL_KMOD_NUM) != 0;
#endif
    Uint32 keypad = keypad_character(code, num_lock);
    return keypad ? keypad : SDL_GetKeyFromScancode(code, mod, false);
}

// SDL uses window id 0 for input without a window, such as releases after focus moved away.
static bool for_window(const ProteusSdlShell *shell, SDL_WindowID id)
{
    return id == 0 || id == (SDL_WindowID)shell->window_id;
}

static void apply_input_event(
    const ProteusSdlShell *shell, HostInput *input, const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (for_window(shell, event->key.windowID)) {
            host_input_apply_key(
                input, host_key(event->key.scancode), event->key.down, event->key.repeat);
            if (!shell->text_input && event->key.down) {
                apply_character(input, key_character(event->key.scancode, event->key.mod));
            }
        }
        break;
    case SDL_EVENT_TEXT_INPUT:
        if (shell->text_input && for_window(shell, event->text.windowID)) {
            apply_text(input, event->text.text);
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (for_window(shell, event->motion.windowID)) {
            host_input_apply_motion(
                input, event->motion.x, event->motion.y, event->motion.xrel, event->motion.yrel);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.button == SDL_BUTTON_LEFT && for_window(shell, event->button.windowID)) {
            // A click may arrive before any motion, for example the one that focuses the window.
            host_input_apply_motion(input, event->button.x, event->button.y, 0, 0);
            host_input_apply_left_button(input, event->button.down);
        }
        break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (for_window(shell, event->tfinger.windowID)) {
            bool down
                = event->type == SDL_EVENT_FINGER_DOWN || event->type == SDL_EVENT_FINGER_MOTION;
            host_input_apply_touch(input, event->tfinger.fingerID,
                event->tfinger.x * (float)shell->state.logical_width,
                event->tfinger.y * (float)shell->state.logical_height, down);
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (for_window(shell, event->wheel.windowID)) {
            // SDL's horizontal axis points right; raylib's points left.
            host_input_apply_wheel(input, -event->wheel.x, event->wheel.y);
        }
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        if (for_window(shell, event->window.windowID)) {
            host_input_apply_focus(input, event->type == SDL_EVENT_WINDOW_FOCUS_GAINED);
        }
        break;
    default:
        break;
    }
}

bool proteus_sdl_shell_poll_events(
    ProteusSdlShell *shell, HostInput *input, ProteusSdlFrameEvents *out_events)
{
    if (input) {
        host_input_begin_frame(input);
    }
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
        if (input) {
            apply_input_event(shell, input, &event);
        }
        if (event.type == SDL_EVENT_QUIT) {
            proteus_sdl_shell_state_apply_quit(&shell->state, &events);
            continue;
        }
        if (event.type >= SDL_EVENT_DISPLAY_FIRST && event.type <= SDL_EVENT_DISPLAY_LAST) {
            shell->refresh_rate = display_refresh_rate(shell->window);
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
            shell->refresh_rate = display_refresh_rate(shell->window);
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

static bool window_result(ProteusSdlShell *shell, bool ok, const char *context)
{
    if (!ok) {
        set_error_from_sdl(shell, context);
    }
    return ok;
}

bool proteus_sdl_shell_set_text_input(ProteusSdlShell *shell, bool enabled)
{
    if (shell->text_input == enabled) {
        return true;
    }
    if (!window_result(shell,
            enabled ? SDL_StartTextInput(shell->window) : SDL_StopTextInput(shell->window),
            enabled ? "SDL_StartTextInput failed" : "SDL_StopTextInput failed")) {
        return false;
    }
    shell->text_input = enabled;
    return true;
}

bool proteus_sdl_shell_set_pointer_lock(ProteusSdlShell *shell, HostInput *input, bool locked)
{
    if (!window_result(shell, SDL_SetWindowRelativeMouseMode(shell->window, locked),
            "SDL_SetWindowRelativeMouseMode failed")) {
        return false;
    }
    host_input_set_pointer_locked(input, locked);
    return true;
}

bool proteus_sdl_shell_toggle_fullscreen(ProteusSdlShell *shell)
{
    return window_result(shell,
        SDL_SetWindowFullscreen(shell->window, !proteus_sdl_shell_fullscreen(shell)),
        "SDL_SetWindowFullscreen failed");
}

bool proteus_sdl_shell_fullscreen(const ProteusSdlShell *shell)
{
    return (SDL_GetWindowFlags(shell->window) & SDL_WINDOW_FULLSCREEN) != 0;
}

bool proteus_sdl_shell_set_min_size(ProteusSdlShell *shell, int width, int height)
{
    return window_result(shell, SDL_SetWindowMinimumSize(shell->window, width, height),
        "SDL_SetWindowMinimumSize failed");
}

int proteus_sdl_shell_refresh_rate(const ProteusSdlShell *shell) { return shell->refresh_rate; }

bool proteus_sdl_clipboard_get(char *buffer, size_t capacity)
{
    if (capacity == 0) {
        return false;
    }
    char *text = SDL_GetClipboardText();
    SDL_utf8strlcpy(buffer, text ? text : "", capacity);
    SDL_free(text);
    return buffer[0] != '\0';
}

bool proteus_sdl_clipboard_set(const char *text) { return SDL_SetClipboardText(text); }

const char *proteus_sdl_video_driver(void)
{
    const char *name = SDL_GetCurrentVideoDriver();
    return name ? name : "none";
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
