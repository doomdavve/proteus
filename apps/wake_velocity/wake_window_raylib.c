// Temporary: feeds WakeWindow from raylib's window, or from SDL's under --renderer sdl, until
// RE4.1d opens the whole game on SDL (docs/RAYLIB_EXIT_PLAN.md) and deletes this file.
#include "wake_velocity/wake_window.h"

#include "platform/sdl_shell.h"
#include "wake_velocity/wake_window_sdl.h"

#include "raylib.h"

#include <stdio.h>

static const int raylib_keys[HOST_KEY_COUNT] = {
    [HOST_KEY_A] = KEY_A,
    [HOST_KEY_B] = KEY_B,
    [HOST_KEY_C] = KEY_C,
    [HOST_KEY_D] = KEY_D,
    [HOST_KEY_E] = KEY_E,
    [HOST_KEY_F] = KEY_F,
    [HOST_KEY_G] = KEY_G,
    [HOST_KEY_J] = KEY_J,
    [HOST_KEY_K] = KEY_K,
    [HOST_KEY_L] = KEY_L,
    [HOST_KEY_M] = KEY_M,
    [HOST_KEY_N] = KEY_N,
    [HOST_KEY_P] = KEY_P,
    [HOST_KEY_Q] = KEY_Q,
    [HOST_KEY_S] = KEY_S,
    [HOST_KEY_V] = KEY_V,
    [HOST_KEY_W] = KEY_W,
    [HOST_KEY_ONE] = KEY_ONE,
    [HOST_KEY_TWO] = KEY_TWO,
    [HOST_KEY_THREE] = KEY_THREE,
    [HOST_KEY_MINUS] = KEY_MINUS,
    [HOST_KEY_EQUAL] = KEY_EQUAL,
    [HOST_KEY_LEFT_BRACKET] = KEY_LEFT_BRACKET,
    [HOST_KEY_RIGHT_BRACKET] = KEY_RIGHT_BRACKET,
    [HOST_KEY_BACKSLASH] = KEY_BACKSLASH,
    [HOST_KEY_GRAVE] = KEY_GRAVE,
    [HOST_KEY_ISO] = 161, // GLFW_KEY_WORLD_1, which raylib doesn't name.
    [HOST_KEY_SPACE] = KEY_SPACE,
    [HOST_KEY_ENTER] = KEY_ENTER,
    [HOST_KEY_ESCAPE] = KEY_ESCAPE,
    [HOST_KEY_TAB] = KEY_TAB,
    [HOST_KEY_BACKSPACE] = KEY_BACKSPACE,
    [HOST_KEY_DELETE] = KEY_DELETE,
    [HOST_KEY_LEFT] = KEY_LEFT,
    [HOST_KEY_RIGHT] = KEY_RIGHT,
    [HOST_KEY_UP] = KEY_UP,
    [HOST_KEY_DOWN] = KEY_DOWN,
    [HOST_KEY_HOME] = KEY_HOME,
    [HOST_KEY_END] = KEY_END,
    [HOST_KEY_PAGE_UP] = KEY_PAGE_UP,
    [HOST_KEY_PAGE_DOWN] = KEY_PAGE_DOWN,
    [HOST_KEY_F2] = KEY_F2,
    [HOST_KEY_F3] = KEY_F3,
    [HOST_KEY_F4] = KEY_F4,
    [HOST_KEY_F5] = KEY_F5,
    [HOST_KEY_F6] = KEY_F6,
    [HOST_KEY_F7] = KEY_F7,
    [HOST_KEY_F8] = KEY_F8,
    [HOST_KEY_F9] = KEY_F9,
    [HOST_KEY_F10] = KEY_F10,
    [HOST_KEY_F11] = KEY_F11,
    [HOST_KEY_KP_ADD] = KEY_KP_ADD,
    [HOST_KEY_KP_SUBTRACT] = KEY_KP_SUBTRACT,
    [HOST_KEY_KP_ENTER] = KEY_KP_ENTER,
    [HOST_KEY_LEFT_SHIFT] = KEY_LEFT_SHIFT,
    [HOST_KEY_RIGHT_SHIFT] = KEY_RIGHT_SHIFT,
    [HOST_KEY_LEFT_CONTROL] = KEY_LEFT_CONTROL,
    [HOST_KEY_RIGHT_CONTROL] = KEY_RIGHT_CONTROL,
    [HOST_KEY_LEFT_ALT] = KEY_LEFT_ALT,
    [HOST_KEY_RIGHT_ALT] = KEY_RIGHT_ALT,
    [HOST_KEY_LEFT_SUPER] = KEY_LEFT_SUPER,
    [HOST_KEY_RIGHT_SUPER] = KEY_RIGHT_SUPER,
};

// raylib polls in EndDrawing and then answers the same until the next one. A frame that starts
// without a present in between must not see those events again.
static bool polled;

static HostKey host_key(int raylib_key)
{
    for (HostKey key = HOST_KEY_NONE + 1; key < HOST_KEY_COUNT; ++key)
        if (raylib_keys[key] == raylib_key)
            return key;
    return HOST_KEY_NONE;
}

static void take_events(HostInput *input)
{
    for (int raylib_key; (raylib_key = GetKeyPressed()) != 0;) {
        HostKey key = host_key(raylib_key);
        host_input_apply_key(input, key, false, false); // Released and pressed again.
        host_input_apply_key(input, key, true, false);
    }
    for (HostKey key = HOST_KEY_NONE + 1; key < HOST_KEY_COUNT; ++key) {
        host_input_apply_key(input, key, IsKeyDown(raylib_keys[key]), false);
        if (IsKeyPressedRepeat(raylib_keys[key]))
            host_input_apply_key(input, key, true, true);
    }
    for (int character; (character = GetCharPressed()) != 0;)
        host_input_apply_text(input, (uint32_t)character);
    Vector2 position = GetMousePosition(), delta = GetMouseDelta(), wheel = GetMouseWheelMoveV();
    host_input_apply_motion(input, position.x, position.y, delta.x, delta.y);
    host_input_apply_left_button(input, IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    host_input_apply_wheel(input, wheel.x, wheel.y);
}

static void update(WakeWindow *window)
{
    window->width = GetScreenWidth();
    window->height = GetScreenHeight();
    window->pixel_width = GetRenderWidth();
    window->pixel_height = GetRenderHeight();
    window->display_scale = GetWindowScaleDPI().x;
    window->frame_time = GetFrameTime();
    window->focused = IsWindowFocused();
    window->minimized = IsWindowMinimized();
    window->fullscreen = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    window->closing = WindowShouldClose();
}

void wake_window_refresh(WakeWindow *window)
{
    if (wake_window_sdl_active()) {
        wake_window_sdl_refresh(window);
        return;
    }
    update(window);
    // Not every frame: GLFW asks the system for the display mode each time.
    window->refresh_rate = GetMonitorRefreshRate(GetCurrentMonitor());
}

bool wake_window_begin_frame(WakeWindow *window)
{
    if (wake_window_sdl_active())
        return wake_window_sdl_begin_frame(window);
    host_input_begin_frame(&window->input);
    if (polled)
        take_events(&window->input);
    polled = false;
    update(window);
    return !window->closing;
}

bool wake_window_present(void)
{
    if (wake_window_sdl_active())
        return wake_window_sdl_present();
    EndDrawing();
    polled = true;
    return true;
}

void wake_window_set_pointer_lock(WakeWindow *window, bool locked)
{
    if (wake_window_sdl_active()) {
        wake_window_sdl_set_pointer_lock(window, locked);
        return;
    }
    if (locked)
        DisableCursor();
    else
        EnableCursor();
    host_input_set_pointer_locked(&window->input, locked);
}

void wake_window_toggle_fullscreen(WakeWindow *window)
{
    if (wake_window_sdl_active()) {
        wake_window_sdl_toggle_fullscreen(window);
        return;
    }
    ToggleBorderlessWindowed();
    wake_window_refresh(window);
}

bool wake_window_clipboard_get(char *text, size_t capacity)
{
    if (wake_window_sdl_active())
        return proteus_sdl_clipboard_get(text, capacity);
    const char *clipboard = GetClipboardText();
    snprintf(text, capacity, "%s", clipboard ? clipboard : "");
    return text[0] != '\0';
}

void wake_window_clipboard_set(const char *text)
{
    if (wake_window_sdl_active())
        (void)proteus_sdl_clipboard_set(text);
    else
        SetClipboardText(text);
}
