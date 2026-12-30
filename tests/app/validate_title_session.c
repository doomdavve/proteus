/* The game's own main, driven by synthetic SDL events: title, session, title, session, quit, all in
 * one window. Argument: a directory for the player's data, which the environment must name as the
 * place for it (tests/app/tests.cmake), so that nobody's settings are read or written. */
#include <SDL3/SDL.h>

#include "platform/boat_file.h"

static void script_events(void);

// The window seam with the script's events pushed before each frame's poll.
#define host window_host
#define wake_window_begin_frame window_begin_frame
#include "wake_velocity/wake_window_sdl.c"
#undef host
#undef wake_window_begin_frame
bool wake_window_begin_frame(WakeWindow *window)
{
    script_events();
    return window_begin_frame(window);
}

#include "wake_velocity/boat_title.h"
static BoatTitleChoice scripted_title(BoatTitleSettings *, WakeWindow *, WakeSdlHost *);
static void no_servers(void) { }

#include "wake_velocity/wake_velocity_servers.h"
#define main wake_velocity_main
#define boat_title_run scripted_title
#define wake_servers_start no_servers // The public directory is on the network.
#include "wake_velocity/wake_velocity.c"
#undef main
#undef boat_title_run

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s (visit %d, session %d, frame %d)\n", __FILE__, __LINE__,    \
                #test, visits, in_session, frame);                                                 \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

enum { FRAME_LIMIT = 600, HELD_FRAMES = 12 };

static int visits, frame; // Titles so far, and frames in this title or session.
static bool in_session;
static WakeSdlHost *first_host;
static SDL_WindowID first_window;
static BoatTitleSettings *title_settings;

static void key(SDL_Scancode code, bool down, bool repeat)
{
    SDL_Event event = { 0 };
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = app_host->shell.window_id;
    event.key.scancode = code;
    event.key.key = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
    event.key.down = down;
    event.key.repeat = repeat;
    CHECK(SDL_PushEvent(&event));
}

static void tap(SDL_Scancode code)
{
    key(code, true, false);
    key(code, false, false);
}

static void focus(void)
{
    // The test's window may open behind others, where the session would pause.
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = app_host->shell.window_id;
    CHECK(SDL_PushEvent(&event));
}

// Settings, Graphics, one step through every resolution; then Single player and Start.
static void first_title(void)
{
    static const SDL_Scancode keys[]
        = { SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN, SDL_SCANCODE_DOWN,
              SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN, SDL_SCANCODE_RIGHT,
              SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_ESCAPE,
              SDL_SCANCODE_UP, SDL_SCANCODE_UP, SDL_SCANCODE_RETURN, SDL_SCANCODE_RETURN };
    static unsigned resolutions;
    resolutions |= 1u << title_settings->resolution;
    int step = frame / 3 - 1;
    if (frame % 3 || step < 0 || step >= (int)SDL_arraysize(keys))
        return;
    if (step == 10)
        CHECK(resolutions == 7 && title_settings->resolution == BOAT_RESOLUTION_LOW);
    tap(keys[step]);
}

static void script_events(void)
{
    CHECK(++frame < FRAME_LIMIT);
    CHECK(app_host == first_host && app_host->shell.window_id == first_window);
    focus();
    if (in_session) {
        // Turn mouse steering on, which locks the pointer (the second session starts with it), and
        // leave through the menu's last row with Enter still down.
        if (frame == 10 && visits == 1)
            tap(SDL_SCANCODE_M);
        else if (frame == 20) {
            CHECK(app_window.input.pointer_locked);
            tap(SDL_SCANCODE_ESCAPE);
        } else if (frame == 25)
            tap(SDL_SCANCODE_UP);
        else if (frame == 30)
            key(SDL_SCANCODE_RETURN, true, false);
        return;
    }
    if (visits == 1) {
        first_title();
        return;
    }
    // Back in the title: the held key repeats and is let go without choosing anything.
    CHECK(!app_window.input.pointer_locked && title_settings->mouse_steering);
    CHECK(!title_settings->message[0]);
    if (frame <= HELD_FRAMES) {
        key(SDL_SCANCODE_RETURN, frame < HELD_FRAMES, true);
        return;
    }
    if (visits == 2) { // Single player still stands first; its panel opens on Start.
        if (frame == HELD_FRAMES + 3 || frame == HELD_FRAMES + 6)
            tap(SDL_SCANCODE_RETURN);
    } else if (frame == HELD_FRAMES + 3) {
        SDL_Event event = { 0 };
        event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        event.window.windowID = app_host->shell.window_id;
        CHECK(SDL_PushEvent(&event));
    }
}

static BoatTitleChoice scripted_title(
    BoatTitleSettings *settings, WakeWindow *window, WakeSdlHost *host)
{
    if (!visits++) {
        first_host = host;
        first_window = host->shell.window_id;
    }
    title_settings = settings;
    in_session = false;
    frame = 0;
    BoatTitleChoice choice = boat_title_run(settings, window, host);
    printf("title %d: choice %d after %d frames\n", visits, choice, frame);
    CHECK(choice == (visits < 3 ? BOAT_TITLE_SINGLE : BOAT_TITLE_EXIT));
    CHECK(visits == 1 || frame > HELD_FRAMES);
    in_session = true; // Until the next title.
    frame = 0;
    return choice;
}

int main(int argc, char **argv)
{
    char data[2048];
    if (argc != 2 || !boat_file_data_directory(data, sizeof(data))
        || strncmp(data, argv[1], strlen(argv[1]))) {
        fprintf(stderr, "The environment must place the player's data in the test's directory.\n");
        return 1;
    }
    BoatTitleSettings settings;
    boat_title_defaults(&settings);
    settings.location = BOAT_LOCATION_BASIN;
    settings.mouse_steering = false;
    boat_title_save(&settings);

    char *arguments[] = { "wake_velocity", "--no-audio", NULL };
    CHECK(!wake_velocity_main(2, arguments) && visits == 3 && !app_host);
    CHECK(!SDL_WasInit(SDL_INIT_VIDEO));
    boat_title_load(&settings, NULL);
    CHECK(settings.mouse_steering && settings.location == BOAT_LOCATION_BASIN);
    printf("title_session=ok\n");
    return 0;
}
