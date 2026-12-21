/* Display-free unit tests for proteus_sdl_shell (plus opt-in --window GPU smoke). */
#include "platform/sdl_shell.h"

#include <math.h>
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

#define NEAR(a, b) (fabs((a) - (b)) < 1e-9)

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

    CHECK(proteus_sdl_clock_step_seconds(1000, 1000, 0.1) == 0.0);
    CHECK(proteus_sdl_clock_step_seconds(2000, 1000, 0.1) == 0.0);
    CHECK(NEAR(proteus_sdl_clock_step_seconds(1000000000ULL, 1016000000ULL, 0.1), 0.016));
    CHECK(NEAR(proteus_sdl_clock_step_seconds(1000000000ULL, 1200000000ULL, 0.05), 0.05));
    CHECK(NEAR(proteus_sdl_clock_step_seconds(1000000000ULL, 1200000000ULL, 0.0), 0.2));
    proteus_sdl_delay_ns(0);

    CHECK(proteus_sdl_shell_window(NULL) == NULL);
    CHECK(strcmp(proteus_sdl_shell_error(NULL), "") == 0);
    CHECK(proteus_sdl_shell_state(NULL) == NULL);
    CHECK(!proteus_sdl_shell_open(NULL, NULL));
    ProteusSdlFrameEvents events = { .quit = true, .resized = true };
    CHECK(!proteus_sdl_shell_poll_events(NULL, &events));
    CHECK(!events.quit && !events.resized);
    proteus_sdl_shell_close(NULL);
    return 0;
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
    CHECK(proteus_sdl_shell_poll_events(&shell, &events));
    CHECK(!events.quit);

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
        || test_clock_and_null_safety() != 0) {
        return 1;
    }
    if (run_window && test_live_window() != 0) {
        return 1;
    }
    puts(run_window ? "sdl_shell window smoke pass" : "sdl_shell unit tests pass");
    return 0;
}
