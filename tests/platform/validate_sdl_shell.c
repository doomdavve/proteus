/* Display-free unit tests for proteus_sdl_shell (plus opt-in --window GPU smoke). */
#include "platform/sdl_shell.h"

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int test_normalize_config(void)
{
    ProteusSdlWindowConfig def = proteus_sdl_shell_normalize_config((ProteusSdlWindowConfig) { 0 });
    CHECK(def.title != NULL && strcmp(def.title, "Wake Velocity") == 0);
    CHECK(def.width == PROTEUS_SDL_DEFAULT_WIDTH);
    CHECK(def.height == PROTEUS_SDL_DEFAULT_HEIGHT);
    CHECK(!def.hidden && !def.resizable && !def.high_pixel_density);

    ProteusSdlWindowConfig custom = proteus_sdl_shell_normalize_config((ProteusSdlWindowConfig) {
        .title = "",
        .width = -12,
        .height = 0,
        .hidden = true,
        .resizable = true,
        .high_pixel_density = true,
    });
    CHECK(strcmp(custom.title, "Wake Velocity") == 0);
    CHECK(custom.width == PROTEUS_SDL_DEFAULT_WIDTH);
    CHECK(custom.height == PROTEUS_SDL_DEFAULT_HEIGHT);
    CHECK(custom.hidden && custom.resizable && custom.high_pixel_density);

    ProteusSdlWindowConfig named = proteus_sdl_shell_normalize_config((ProteusSdlWindowConfig) {
        .title = "Probe",
        .width = 1280,
        .height = 720,
        .resizable = true,
    });
    CHECK(strcmp(named.title, "Probe") == 0);
    CHECK(named.width == 1280 && named.height == 720);
    CHECK(!named.hidden && named.resizable && !named.high_pixel_density);
    return 0;
}

static int test_state_transitions(void)
{
    ProteusSdlWindowState state;
    ProteusSdlFrameEvents events;

    proteus_sdl_shell_state_init(&state, -10, 480, 640, -5, 0.0f, true, false);
    CHECK(state.logical_width == 0);
    CHECK(state.logical_height == 480);
    CHECK(state.pixel_width == 640);
    CHECK(state.pixel_height == 0);
    CHECK(state.display_scale == 1.0f);
    CHECK(state.focused && !state.minimized && !state.quit_requested);

    proteus_sdl_shell_state_init(&state, 960, 600, 1920, 1200, 2.0f, false, false);
    proteus_sdl_shell_state_begin_frame(&state, &events);
    CHECK(!events.quit && !events.resized && !events.focus_changed);
    CHECK(!events.focused && !events.minimized);
    CHECK(events.logical_width == 960 && events.logical_height == 600);
    CHECK(events.pixel_width == 1920 && events.pixel_height == 1200);
    CHECK(events.display_scale == 2.0f);

    // Identical resize values do not set resized.
    proteus_sdl_shell_state_apply_resize(&state, &events, 960, 600, 1920, 1200, 2.0f);
    CHECK(!events.resized);
    // Negative dimensions / zero scale mean unchanged.
    proteus_sdl_shell_state_apply_resize(&state, &events, -1, -1, -1, -1, 0.0f);
    CHECK(!events.resized);
    CHECK(state.logical_width == 960 && state.pixel_width == 1920 && state.display_scale == 2.0f);

    // Changed pixel size and scale trigger resized.
    proteus_sdl_shell_state_apply_resize(&state, &events, 1280, 720, 1280, 720, 1.0f);
    CHECK(events.resized);
    CHECK(events.logical_width == 1280 && events.logical_height == 720);
    CHECK(events.pixel_width == 1280 && events.pixel_height == 720);
    CHECK(events.display_scale == 1.0f);

    // Focus transitions set focus_changed only when the state actually changes.
    proteus_sdl_shell_state_begin_frame(&state, &events);
    proteus_sdl_shell_state_apply_focus(&state, &events, false);
    CHECK(!events.focus_changed && !events.focused);
    proteus_sdl_shell_state_apply_focus(&state, &events, true);
    CHECK(events.focus_changed && events.focused && state.focused);
    // Flipping twice within the same frame keeps focus_changed sticky.
    proteus_sdl_shell_state_apply_focus(&state, &events, false);
    CHECK(events.focus_changed && !events.focused && !state.focused);

    // Minimized and quit transitions.
    proteus_sdl_shell_state_begin_frame(&state, &events);
    proteus_sdl_shell_state_apply_minimized(&state, &events, true);
    CHECK(state.minimized && events.minimized);
    proteus_sdl_shell_state_apply_minimized(&state, &events, false);
    CHECK(!state.minimized && !events.minimized);

    proteus_sdl_shell_state_apply_quit(&state, &events);
    CHECK(state.quit_requested && events.quit);
    proteus_sdl_shell_state_begin_frame(&state, &events);
    CHECK(events.quit && !events.resized && !events.focus_changed);
    return 0;
}

static int test_clock_and_null_safety(void)
{
    uint64_t t0 = proteus_sdl_clock_now_ns();
    uint64_t t1 = proteus_sdl_clock_now_ns();
    CHECK(t1 >= t0);

    CHECK(proteus_sdl_shell_window(NULL) == NULL);
    CHECK(strcmp(proteus_sdl_shell_error(NULL), "") == 0);
    CHECK(proteus_sdl_shell_state(NULL) == NULL);
    CHECK(!proteus_sdl_shell_open(NULL, NULL));
    ProteusSdlFrameEvents events = { .quit = true, .resized = true };
    CHECK(!proteus_sdl_shell_poll_events(NULL, NULL, &events));
    CHECK(!events.quit && !events.resized);
    proteus_sdl_shell_close(NULL);
    return 0;
}

// The dummy driver has no display or devices, so the test pushes the events a real one would send.
static void push_key_with(
    const ProteusSdlShell *shell, SDL_Scancode code, SDL_Keymod mod, bool down, bool repeat)
{
    SDL_Event event = { .type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP };
    event.key.windowID = shell->window_id;
    event.key.scancode = code;
    event.key.down = down;
    event.key.repeat = repeat;
    event.key.mod = mod;
    SDL_PushEvent(&event);
}

static void push_key(const ProteusSdlShell *shell, SDL_Scancode code, bool down, bool repeat)
{
    push_key_with(shell, code, SDL_KMOD_NONE, down, repeat);
}

static void push_text(const ProteusSdlShell *shell, const char *text)
{
    SDL_Event event = { .type = SDL_EVENT_TEXT_INPUT };
    event.text.windowID = shell->window_id;
    event.text.text = text;
    SDL_PushEvent(&event);
}

static void push_motion(uint32_t window, float x, float y, float dx, float dy)
{
    SDL_Event event = { .type = SDL_EVENT_MOUSE_MOTION };
    event.motion.windowID = window;
    event.motion.x = x;
    event.motion.y = y;
    event.motion.xrel = dx;
    event.motion.yrel = dy;
    SDL_PushEvent(&event);
}

static void push_button(const ProteusSdlShell *shell, Uint8 button, bool down, float x, float y)
{
    SDL_Event event = { .type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP };
    event.button.windowID = shell->window_id;
    event.button.button = button;
    event.button.down = down;
    event.button.x = x;
    event.button.y = y;
    SDL_PushEvent(&event);
}

static void push_window(const ProteusSdlShell *shell, SDL_EventType type)
{
    SDL_Event event = { .type = type };
    event.window.windowID = shell->window_id;
    SDL_PushEvent(&event);
}

static int check_key_map(ProteusSdlShell *shell)
{
    HostInput input = { 0 };
    int seen[HOST_KEY_COUNT] = { 0 };
    for (int code = 0; code < SDL_SCANCODE_COUNT; ++code) {
        push_key(shell, (SDL_Scancode)code, true, false);
        push_key(shell, (SDL_Scancode)code, false, false);
        proteus_sdl_shell_poll_events(shell, &input, NULL);
        ++seen[host_input_next_key(&input)];
        CHECK(host_input_next_key(&input) == HOST_KEY_NONE);
    }
    for (int key = HOST_KEY_NONE + 1; key < HOST_KEY_COUNT; ++key) {
#ifdef _WIN32
        CHECK(seen[key] == (key != HOST_KEY_ISO));
#else
        CHECK(seen[key] == 1);
#endif
    }

    const struct {
        SDL_Scancode code;
        HostKey key;
    } named[] = {
        { SDL_SCANCODE_W, HOST_KEY_W },
        { SDL_SCANCODE_3, HOST_KEY_THREE },
        { SDL_SCANCODE_A, HOST_KEY_A },
        { SDL_SCANCODE_GRAVE, HOST_KEY_GRAVE },
        { SDL_SCANCODE_RETURN, HOST_KEY_ENTER },
        { SDL_SCANCODE_KP_ENTER, HOST_KEY_KP_ENTER },
        { SDL_SCANCODE_RIGHTBRACKET, HOST_KEY_RIGHT_BRACKET },
        { SDL_SCANCODE_LCTRL, HOST_KEY_LEFT_CONTROL },
        { SDL_SCANCODE_RGUI, HOST_KEY_RIGHT_SUPER },
#ifndef _WIN32
        { SDL_SCANCODE_NONUSBACKSLASH, HOST_KEY_ISO },
#endif
    };
    for (size_t i = 0; i < sizeof(named) / sizeof(named[0]); ++i) {
        push_key(shell, named[i].code, true, false);
        proteus_sdl_shell_poll_events(shell, &input, NULL);
        CHECK(host_input_key_pressed(&input, named[i].key));
        push_key(shell, named[i].code, true, true);
        proteus_sdl_shell_poll_events(shell, &input, NULL);
        CHECK(host_input_key_repeated(&input, named[i].key));
        CHECK(!host_input_key_pressed(&input, named[i].key));
        push_key(shell, named[i].code, false, false);
        proteus_sdl_shell_poll_events(shell, &input, NULL);
        CHECK(!host_input_key_down(&input, named[i].key));
    }
    return 0;
}

// Outside text fields the shortcuts' characters come from the presses alone.
static int check_text_scope(ProteusSdlShell *shell)
{
    HostInput input = { 0 };
    CHECK(!SDL_TextInputActive(shell->window));
    push_key_with(shell, SDL_SCANCODE_SLASH, SDL_KMOD_LSHIFT, true, false);
    push_key(shell, SDL_SCANCODE_SLASH, false, false);
    push_key(shell, SDL_SCANCODE_COMMA, true, false);
    push_key(shell, SDL_SCANCODE_COMMA, true, true);
    push_key(shell, SDL_SCANCODE_0, true, false);
    push_key(shell, SDL_SCANCODE_BACKSLASH, true, false);
    // No characters: shortcuts, control keys and keys that only move or modify.
    push_key_with(shell, SDL_SCANCODE_V, SDL_KMOD_LCTRL, true, false);
    push_key_with(shell, SDL_SCANCODE_C, SDL_KMOD_RGUI, true, false);
    push_key(shell, SDL_SCANCODE_RETURN, true, false);
    push_key(shell, SDL_SCANCODE_BACKSPACE, true, false);
    push_key(shell, SDL_SCANCODE_DELETE, true, false);
    push_key(shell, SDL_SCANCODE_LEFT, true, false);
    push_key(shell, SDL_SCANCODE_LSHIFT, true, false);
    push_text(shell, "x"); // Late text input is ignored too.
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    const uint32_t shortcuts[] = { '?', ',', ',', '0', '\\', 0 };
    for (size_t i = 0; i < sizeof(shortcuts) / sizeof(shortcuts[0]); ++i)
        CHECK(host_input_next_text(&input) == shortcuts[i]);

    // The key that opens a text field types in the frame that opens it, where the opener drops
    // it, and not again once the field takes text input.
    input = (HostInput) { 0 };
    push_key(shell, SDL_SCANCODE_GRAVE, true, false);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(host_input_key_pressed(&input, HOST_KEY_GRAVE) && host_input_next_text(&input) == '`');
    CHECK(proteus_sdl_shell_set_text_input(shell, true));
    CHECK(proteus_sdl_shell_set_text_input(shell, true) && SDL_TextInputActive(shell->window));
    push_key(shell, SDL_SCANCODE_GRAVE, true, true);
    push_key(shell, SDL_SCANCODE_GRAVE, false, false);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(host_input_next_text(&input) == 0);
    // In the field one keystroke is a press and one character, never two.
    push_key(shell, SDL_SCANCODE_A, true, false);
    push_text(shell, "a");
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(host_input_key_pressed(&input, HOST_KEY_A) && host_input_next_text(&input) == 'a');
    CHECK(host_input_next_text(&input) == 0);

    CHECK(proteus_sdl_shell_set_text_input(shell, false) && !SDL_TextInputActive(shell->window));
    push_key(shell, SDL_SCANCODE_PERIOD, true, false);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(host_input_next_text(&input) == '.');
    return 0;
}

// SDL's own (the library is static): the dummy driver has no layout to read AltGr from.
typedef struct SDL_Keymap SDL_Keymap;
extern SDL_Keymap *SDL_CreateKeymap(bool auto_release);
extern void SDL_SetKeymapEntry(
    SDL_Keymap *keymap, SDL_Scancode scancode, SDL_Keymod modstate, SDL_Keycode keycode);
extern void SDL_SetKeymap(SDL_Keymap *keymap, bool send_event);

static uint32_t typed(ProteusSdlShell *shell, SDL_Scancode code, SDL_Keymod mod)
{
    HostInput input = { 0 };
    push_key_with(shell, code, mod, true, false);
    push_key_with(shell, code, mod, false, false);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    uint32_t character = host_input_next_text(&input);
    return host_input_next_text(&input) == 0 ? character : UINT32_MAX;
}

static int check_layout_characters(ProteusSdlShell *shell)
{
    const SDL_Keymod altgr = SDL_KMOD_LCTRL | SDL_KMOD_RALT;
    CHECK(typed(shell, SDL_SCANCODE_8, altgr) == 0); // No AltGr layer: a shortcut.
    // The Swedish 8 key: 8 ( [ on Windows and Linux, and 8 ( with Option [ on macOS.
    SDL_Keymap *keymap = SDL_CreateKeymap(true);
    CHECK(keymap);
    SDL_SetKeymapEntry(keymap, SDL_SCANCODE_8, SDL_KMOD_NONE, '8');
    SDL_SetKeymapEntry(keymap, SDL_SCANCODE_8, SDL_KMOD_SHIFT, '(');
    SDL_SetKeymapEntry(keymap, SDL_SCANCODE_8, SDL_KMOD_MODE, '[');
    SDL_SetKeymapEntry(keymap, SDL_SCANCODE_9, SDL_KMOD_NONE, '9');
    SDL_SetKeymapEntry(keymap, SDL_SCANCODE_9, SDL_KMOD_ALT, ']');
    SDL_SetKeymap(keymap, false);
    CHECK(typed(shell, SDL_SCANCODE_8, SDL_KMOD_NONE) == '8');
    CHECK(typed(shell, SDL_SCANCODE_8, SDL_KMOD_LSHIFT) == '(');
    CHECK(typed(shell, SDL_SCANCODE_8, altgr) == '[');
    CHECK(typed(shell, SDL_SCANCODE_8, SDL_KMOD_RALT) == '[');
    CHECK(typed(shell, SDL_SCANCODE_8, SDL_KMOD_MODE) == '[');
    CHECK(typed(shell, SDL_SCANCODE_8, altgr | SDL_KMOD_NUM) == '[');
    CHECK(typed(shell, SDL_SCANCODE_8, SDL_KMOD_LCTRL) == 0);
    CHECK(typed(shell, SDL_SCANCODE_9, altgr) == 0); // Ctrl+Alt+9 types nothing here.
    CHECK(typed(shell, SDL_SCANCODE_9, SDL_KMOD_LALT) == ']');
    CHECK(typed(shell, SDL_SCANCODE_9, SDL_KMOD_RALT) == ']');
    SDL_SetKeymap(NULL, false);

    const char keypad[] = "1234567890.";
    for (int i = 0; keypad[i]; ++i) {
        SDL_Scancode code = (SDL_Scancode)(SDL_SCANCODE_KP_1 + i);
        CHECK(typed(shell, code, SDL_KMOD_NUM) == (uint32_t)keypad[i]);
#ifdef __APPLE__
        CHECK(typed(shell, code, SDL_KMOD_NONE) == (uint32_t)keypad[i]);
#else
        CHECK(typed(shell, code, SDL_KMOD_NONE) == 0);
#endif
        CHECK(typed(shell, code, SDL_KMOD_NUM | SDL_KMOD_LCTRL) == 0);
    }
    CHECK(typed(shell, SDL_SCANCODE_KP_PLUS, SDL_KMOD_NONE) == '+');
    CHECK(typed(shell, SDL_SCANCODE_KP_ENTER, SDL_KMOD_NUM) == 0);
    return 0;
}

static int check_events(ProteusSdlShell *shell)
{
    HostInput input = { 0 };
    CHECK(proteus_sdl_shell_set_text_input(shell, true));
    // Text: one to four byte characters; malformed bytes, controls and function keys are dropped.
    push_text(shell, "a\xc3\xa5\xe2\x82\xac\xf0\x9f\x9a\xa4");
    push_text(shell, "\xff\xc3(\xe2\x82");
    push_text(shell, "\x7f\xef\x9c\x84z");
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    const uint32_t expected[] = { 'a', 0xe5, 0x20ac, 0x1f6a4, '(', 'z', 0 };
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
        CHECK(host_input_next_text(&input) == expected[i]);
    CHECK(proteus_sdl_shell_set_text_input(shell, false));

    push_motion(shell->window_id, 20, 30, 0, 0);
    push_motion(shell->window_id, 25, 28, 0, 0);
    push_motion(shell->window_id + 1, 200, 200, 0, 0); // Another window's.
    push_button(shell, SDL_BUTTON_RIGHT, true, 25, 28);
    push_button(shell, SDL_BUTTON_LEFT, true, 25, 28);
    SDL_Event wheel = { .type = SDL_EVENT_MOUSE_WHEEL };
    wheel.wheel.windowID = shell->window_id;
    wheel.wheel.y = 1.5f;
    SDL_PushEvent(&wheel);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(input.mouse_x == 25 && input.mouse_y == 28);
    CHECK(input.delta_x == 5 && input.delta_y == -2);
    CHECK(input.left_down && input.left_pressed);
    CHECK(host_input_wheel(&input) == 1.5f);
    wheel.wheel.x = 2;
    wheel.wheel.y = 0;
    SDL_PushEvent(&wheel);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(host_input_wheel(&input) == -2); // Positive is left, as in raylib.

    push_key(shell, SDL_SCANCODE_W, true, false);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    push_window(shell, SDL_EVENT_WINDOW_FOCUS_GAINED);
    push_window(shell, SDL_EVENT_WINDOW_FOCUS_LOST);
    ProteusSdlFrameEvents events;
    proteus_sdl_shell_poll_events(shell, &input, &events);
    CHECK(events.focus_changed && !shell->state.focused);
    CHECK(!host_input_key_down(&input, HOST_KEY_W) && !input.left_down && !input.left_pressed);
    push_window(shell, SDL_EVENT_WINDOW_FOCUS_GAINED);
    push_motion(shell->window_id, 300, 180, 0, 0);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(shell->state.focused && input.delta_x == 0 && input.mouse_x == 300);
    return 0;
}

static int check_controls(ProteusSdlShell *shell)
{
    HostInput input = { 0 };
    CHECK(proteus_sdl_shell_set_pointer_lock(shell, &input, true));
    CHECK(SDL_GetWindowRelativeMouseMode(shell->window) && input.pointer_locked);
    push_motion(shell->window_id, 10, 10, 4, -3);
    proteus_sdl_shell_poll_events(shell, &input, NULL);
    CHECK(input.delta_x == 4 && input.delta_y == -3);
    CHECK(proteus_sdl_shell_set_pointer_lock(shell, &input, false));
    CHECK(!SDL_GetWindowRelativeMouseMode(shell->window) && !input.pointer_locked);

    char text[8];
    CHECK(proteus_sdl_clipboard_set("sj\xc3\xb6"
                                    "fart"));
    char whole[32];
    CHECK(proteus_sdl_clipboard_get(whole, sizeof(whole)));
    CHECK(strcmp(whole,
              "sj\xc3\xb6"
              "fart")
        == 0);
    CHECK(proteus_sdl_clipboard_get(text, 4)); // The two-byte character doesn't fit.
    CHECK(strcmp(text, "sj") == 0);
    CHECK(proteus_sdl_clipboard_set(""));
    CHECK(!proteus_sdl_clipboard_get(text, sizeof(text)) && text[0] == '\0');

    ProteusSdlFrameEvents events;
    CHECK(SDL_ShowWindow(shell->window)); // A hidden window doesn't go fullscreen.
    CHECK(proteus_sdl_shell_set_min_size(shell, 200, 100));
    CHECK(SDL_SetWindowSize(shell->window, 400, 260));
    proteus_sdl_shell_poll_events(shell, NULL, &events);
    CHECK(events.resized && events.logical_width == 400 && events.logical_height == 260);

    CHECK(!proteus_sdl_shell_fullscreen(shell));
    CHECK(proteus_sdl_shell_toggle_fullscreen(shell) && proteus_sdl_shell_fullscreen(shell));
    proteus_sdl_shell_poll_events(shell, NULL, &events);
    CHECK(events.resized && events.logical_width > 400);
    CHECK(proteus_sdl_shell_toggle_fullscreen(shell) && !proteus_sdl_shell_fullscreen(shell));
    proteus_sdl_shell_poll_events(shell, NULL, &events);
    CHECK(events.logical_width == 400 && events.logical_height == 260);

    // The rate is read again only when an event may have changed it.
    const int rate = proteus_sdl_shell_refresh_rate(shell);
    CHECK(rate >= 0);
    const SDL_EventType changes[]
        = { SDL_EVENT_WINDOW_DISPLAY_CHANGED, SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED };
    for (int i = 0; i < 2; ++i) {
        shell->refresh_rate = -1;
        proteus_sdl_shell_poll_events(shell, NULL, &events);
        CHECK(proteus_sdl_shell_refresh_rate(shell) == -1);
        push_window(shell, changes[i]);
        proteus_sdl_shell_poll_events(shell, NULL, &events);
        CHECK(proteus_sdl_shell_refresh_rate(shell) == rate);
    }
    return 0;
}

static int test_dummy_window(void)
{
    ProteusSdlShell shell;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ProteusSdlWindowConfig cfg = { .width = 320, .height = 200, .hidden = true, .resizable = true };
    if (!proteus_sdl_shell_open(&shell, &cfg)) {
        fprintf(stderr, "dummy open failed: %s\n", proteus_sdl_shell_error(&shell));
        return 1;
    }
    CHECK(strcmp(proteus_sdl_video_driver(), "dummy") == 0);
    int failed = check_key_map(&shell) || check_text_scope(&shell)
        || check_layout_characters(&shell) || check_events(&shell) || check_controls(&shell);
    proteus_sdl_shell_close(&shell);
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
    return failed;
}

static int test_live_window(void)
{
    ProteusSdlShell shell;
    ProteusSdlWindowConfig cfg = {
        .title = "Proteus SDL Shell Smoke",
        .width = 320,
        .height = 200,
        .hidden = true,
        .resizable = true,
        .high_pixel_density = true,
    };
    if (!proteus_sdl_shell_open(&shell, &cfg)) {
        fprintf(stderr, "open failed: %s\n", proteus_sdl_shell_error(&shell));
        return 1;
    }
    CHECK(proteus_sdl_shell_window(&shell) != NULL);
    const ProteusSdlWindowState *state = proteus_sdl_shell_state(&shell);
    CHECK(state != NULL);
    CHECK(state->logical_width > 0 && state->logical_height > 0);
    CHECK(state->pixel_width > 0 && state->pixel_height > 0);
    CHECK(state->display_scale > 0.0f);

    ProteusSdlFrameEvents events;
    CHECK(proteus_sdl_shell_poll_events(&shell, NULL, &events));
    CHECK(!events.quit);
    CHECK(proteus_sdl_shell_refresh_rate(&shell) >= 0);
    CHECK(SDL_SetWindowSize(shell.window, 400, 260));
    CHECK(proteus_sdl_shell_poll_events(&shell, NULL, &events));
    CHECK(events.logical_width == 400 && events.logical_height == 260);

    proteus_sdl_shell_close(&shell);
    CHECK(proteus_sdl_shell_window(&shell) == NULL);
    proteus_sdl_shell_close(&shell);
    return 0;
}

int main(int argc, char **argv)
{
    bool run_window = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--window") == 0) {
            run_window = true;
        }
    }
    if (test_normalize_config() != 0 || test_state_transitions() != 0
        || test_clock_and_null_safety() != 0 || test_dummy_window() != 0) {
        return 1;
    }
    if (run_window && test_live_window() != 0) {
        return 1;
    }
    puts(run_window ? "sdl_shell window smoke pass" : "sdl_shell unit tests pass");
    return 0;
}
