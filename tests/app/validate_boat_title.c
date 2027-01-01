#include "wake_velocity/boat_title.h"

#include "core/boat_location.h"
#include "platform/boat_file.h"
#include "platform/frame_pacer.h"
#include "render/boat_skin.h"
#include "session/boat_replay.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_language.h"
#include "wake_velocity/wake_sdl_host.h"
#include "wake_velocity/wake_title_view.h"
#include "wake_velocity/wake_velocity_servers.h"
#include "wake_velocity/wake_world_job.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// T3: title lighting settings persistence and the title's command-line lighting hand-off.
// File fixtures live under the build directory; no window, input or audio is initialized.
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "title settings check failed at %d: %s\n", __LINE__, #condition);      \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static char directory[1024];
static char settings_file[1100];

bool boat_replay_data_directory(char *path, size_t size)
{
    int count = snprintf(path, size, "%s", directory);
    return count > 0 && (size_t)count < size;
}

// The title without a window: frames come from SCRIPT and nothing is drawn.
static const WakeTitleArt no_art;
static int script_frame;
static void (*script)(int frame, HostInput *input);
static bool script_text_input[128];

bool wake_app_viewport(int *width, int *height)
{
    (void)width;
    (void)height;
    return false;
}
double wake_app_now(void) { return script_frame / 60.0; } // Virtual; the pacer below never waits.

bool wake_window_begin_frame(WakeWindow *window)
{
    CHECK(script && script_frame < 127); // A script always ends in a choice.
    script_text_input[script_frame] = window->text_input;
    host_input_begin_frame(&window->input);
    script(script_frame++, &window->input);
    return true;
}
bool wake_window_present(void) { return true; }
bool wake_window_clipboard_get(char *text, size_t capacity)
{
    snprintf(text, capacity, "fjord.example:24680\n");
    return true;
}
void wake_window_set_pointer_lock(WakeWindow *window, bool locked)
{
    (void)window;
    (void)locked;
    abort();
}
void frame_pacer_init_vsync(FramePacer *pacer, int refresh_rate)
{
    (void)pacer;
    (void)refresh_rate;
}
void frame_pacer_wait(FramePacer *pacer, double now)
{
    (void)pacer;
    (void)now;
}
WakeTitleView *wake_title_view_open(WakeSdlHost *host, const char *data_dir)
{
    (void)host;
    (void)data_dir;
    return (WakeTitleView *)&no_art;
}
static int scene_refreshes;
void wake_title_view_close(WakeTitleView *view) { (void)view; }
void wake_title_view_refresh_scene(WakeTitleView *view, const char *data_dir)
{
    (void)view;
    (void)data_dir;
    ++scene_refreshes;
}
bool wake_title_view_has_live_backdrop(const WakeTitleView *view)
{
    (void)view;
    return false;
}
bool wake_title_view_handoff(const WakeTitleView *view, WakeTitleHandoff *out)
{
    (void)view;
    if (out)
        *out = (WakeTitleHandoff) { 0 };
    return false;
}
void wake_title_view_keep_live(WakeTitleView *view) { (void)view; }
bool wake_title_view_draw(
    WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw, void *context)
{
    (void)view;
    (void)frame;
    (void)draw;
    (void)context;
    return true;
}
bool wake_title_view_capture(WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw,
    void *context, const char *path)
{
    (void)view;
    (void)frame;
    (void)draw;
    (void)context;
    (void)path;
    abort();
}
WakeSdlHost *wake_sdl_host_open(int width, int height, bool hidden, char *error, size_t error_size)
{
    (void)width;
    (void)height;
    (void)hidden;
    (void)error;
    (void)error_size;
    abort();
}
void wake_sdl_host_close(WakeSdlHost *host)
{
    (void)host;
    abort();
}

// A world job that needs JOB_POLLS looks to be done. Its world is the bytes of JOB_PACK.
static struct {
    int starts, open, polls, needed;
    uint32_t seed;
    int mountains, villages;
    bool stopped;
    WakeWorldResult result;
} job;
static const char job_pack[40] = { 'P', 'W', 'L', 'D', '\r', '\n', 0x1A, '\n', 1, [32] = 1 };

bool wake_world_job_available(void) { return true; }
WakeWorldJob *wake_world_job_start(uint32_t seed, StyleMountains mountains, StyleVillages villages)
{
    ++job.starts;
    ++job.open;
    job.polls = 0;
    job.stopped = false;
    job.seed = seed;
    job.mountains = (int)mountains;
    job.villages = (int)villages;
    return (WakeWorldJob *)&job;
}
WakeShot *wake_world_job_shot(WakeWorldJob *made)
{
    CHECK(made && job.open == 1);
    return NULL;
}
bool wake_world_job_done(WakeWorldJob *made)
{
    CHECK(made && job.open == 1);
    return ++job.polls >= job.needed;
}
void wake_world_job_wait(WakeWorldJob *made)
{
    (void)made;
    abort();
}
void wake_world_job_stop(WakeWorldJob *made)
{
    CHECK(made && job.open == 1);
    job.stopped = true;
}
WakeWorldResult wake_world_job_result(WakeWorldJob *made, const void **bytes, size_t *size)
{
    CHECK(made && job.open == 1 && job.polls >= job.needed);
    *bytes = job.result == WAKE_WORLD_MADE ? job_pack : NULL;
    *size = *bytes ? sizeof(job_pack) : 0;
    return job.result;
}
void wake_world_job_close(WakeWorldJob *made) { job.open -= made != NULL; }

// These settings tests never enter the Single Player working-harbour panel.
void wake_work_title_scan(const char *data_dir, BoatTitleSave *save)
{
    (void)data_dir;
    (void)save;
    abort();
}

bool wake_work_title_delete(const BoatTitleSave *save)
{
    (void)save;
    abort();
}

bool wake_work_title_set_aside(const BoatTitleSave *save)
{
    (void)save;
    abort();
}

// The title's multiplayer panel refreshes server lists and attempts LAN discovery; the headless
// tests stub them to empty/unavailable.
void wake_servers_start(void) { abort(); }
void wake_servers_stop(void) { abort(); }
void wake_servers_refresh(void) { }
void wake_servers_poll(void) { }
int wake_servers_count(void) { return 0; }
bool wake_servers_compatible(int index, int protocol, int physics)
{
    (void)index;
    (void)protocol;
    (void)physics;
    abort();
}
void wake_servers_text(int index, WakeServerField field, char *out, size_t size)
{
    (void)index;
    (void)field;
    (void)out;
    (void)size;
    abort();
}
void wake_servers_status(char *out, size_t size)
{
    (void)out;
    (void)size;
    abort();
}
WakeLanSearch *wake_lan_open(void) { return NULL; }
void wake_lan_query(WakeLanSearch *search)
{
    (void)search;
    abort();
}
bool wake_lan_receive(WakeLanSearch *search, BoatNetLanRoom *room)
{
    (void)search;
    (void)room;
    abort();
}
void wake_lan_close(WakeLanSearch *search)
{
    CHECK(!search); // None was opened.
}

static void write_text(const char *text)
{
    FILE *file = fopen(settings_file, "wb");
    CHECK(file != NULL);
    size_t size = strlen(text);
    CHECK(fwrite(text, 1, size, file) == size);
    CHECK(fclose(file) == 0);
}

static void load_text(BoatTitleSettings *settings, const char *text)
{
    write_text(text);
    boat_title_load(settings, NULL);
}

static void load_lighting(BoatTitleSettings *settings, const char *lighting)
{
    char text[96];
    snprintf(text, sizeof(text), "name=fixture\nlighting=%s\n", lighting);
    load_text(settings, text);
}

static bool file_contains(const char *line)
{
    char text[2048];
    FILE *file = fopen(settings_file, "rb");
    CHECK(file != NULL);
    size_t size = fread(text, 1, sizeof(text) - 1, file);
    CHECK(!ferror(file));
    CHECK(fclose(file) == 0);
    text[size] = 0;
    return strstr(text, line) != NULL;
}

static void check_missing_and_old(void)
{
    BoatTitleSettings settings;
    remove(settings_file);
    boat_title_load(&settings, NULL);
    CHECK(settings.lighting == BOAT_TITLE_LIGHTING_DAY);

    load_text(&settings,
        "name=legacy\naddress=127.0.0.1:24680\nskin=sweden\nsoundtrack=off\nwaves=off\n");
    CHECK(settings.lighting == BOAT_TITLE_LIGHTING_DAY);
    CHECK(!strcmp(settings.name, "legacy"));
}

static void check_graphics(void)
{
    BoatTitleSettings settings;
    char *args[BOAT_TITLE_GRAPHICS_ARGS];
    load_text(&settings, "resolution=low\nsmooth_edges=on\n");
    CHECK(!settings.classic_water);
    CHECK(boat_title_graphics_cli(&settings, args) == 1 && !strcmp(args[0], "--gpu-aa"));
    settings.smooth_edges = false;
    CHECK(boat_title_graphics_cli(&settings, args) == 0);
    load_text(&settings, "water_style=invalid\n");
    CHECK(!settings.classic_water);
    settings.smooth_edges = true;
    settings.classic_water = true;
    settings.resolution = BOAT_RESOLUTION_2X;
    boat_title_save(&settings);
    CHECK(file_contains("water_style=classic\n"));
    boat_title_load(&settings, NULL);
    CHECK(settings.classic_water && settings.smooth_edges);
    CHECK(boat_title_graphics_cli(&settings, args) == 4);
    CHECK(!strcmp(args[0], "--resolution") && !strcmp(args[1], "2x"));
    CHECK(!strcmp(args[2], "--water-style") && !strcmp(args[3], "classic"));
    settings.classic_water = false;
    settings.resolution = BOAT_RESOLUTION_HIGH;
    boat_title_save(&settings);
    CHECK(file_contains("water_style=nordic\n"));
    boat_title_load(&settings, NULL);
    CHECK(boat_title_graphics_cli(&settings, args) == 2);
    CHECK(!strcmp(args[0], "--resolution") && !strcmp(args[1], "high"));
    settings.resolution = BOAT_RESOLUTION_LOW;
    CHECK(boat_title_graphics_cli(&settings, args) == 1 && !strcmp(args[0], "--gpu-aa"));
}

static void check_nordic(void)
{
    BoatTitleSettings settings;
    char *args[BOAT_TITLE_GRAPHICS_ARGS];
    load_text(&settings, "smooth_edges=off\nnordic-glints=invalid\n");
    CHECK(boat_title_graphics_cli(&settings, args) == 0);
    CHECK(!boat_nordic_parse(&settings.nordic, "--nordic-glints", "strong"));
    CHECK(!boat_nordic_parse(&settings.nordic, "--nordic-unknown", "normal"));
    const char *options[] = { "--nordic-reflections", "--nordic-ripples", "--nordic-glints",
        "--nordic-colour", "--nordic-stepping" };
    const char *values[] = { "full", "soft", "off", "green", "fine" };
    for (int i = 0; i < NORDIC_ROWS; ++i)
        CHECK(boat_nordic_parse(&settings.nordic, options[i], values[i]));
    settings.fps = BOAT_FPS_120;
    settings.resolution = BOAT_RESOLUTION_HIGH;
    settings.classic_water = true;
    boat_title_save(&settings);
    boat_title_load(&settings, NULL);
    CHECK(boat_title_graphics_cli(&settings, args) == 6);
    settings.classic_water = false;
    CHECK(boat_title_graphics_cli(&settings, args) == 4 + 2 * NORDIC_ROWS);
    for (int i = 0; i < NORDIC_ROWS; ++i) {
        CHECK(!strcmp(args[2 + 2 * i], options[i]));
        CHECK(!strcmp(args[3 + 2 * i], values[i]));
    }
    CHECK(!strcmp(args[3 + 2 * NORDIC_ROWS], "120"));
}

static void check_fps(void)
{
    BoatTitleSettings settings;
    char *args[BOAT_TITLE_GRAPHICS_ARGS];
    load_text(&settings, "smooth_edges=off\n");
    CHECK(settings.fps == BOAT_FPS_SYNC);
    load_text(&settings, "fps=invalid\nsmooth_edges=off\n");
    CHECK(settings.fps == BOAT_FPS_SYNC);
    CHECK(boat_title_graphics_cli(&settings, args) == 0);
    const char *names[] = { "sync", "60", "120", "uncapped" };
    for (int i = 0; i < BOAT_FPS_COUNT; ++i) {
        char line[32];
        snprintf(line, sizeof(line), "fps=%s\n", names[i]);
        settings.fps = (BoatFps)i;
        boat_title_save(&settings);
        CHECK(file_contains(line));
        boat_title_load(&settings, NULL);
        CHECK(settings.fps == (BoatFps)i);
        CHECK(boat_title_graphics_cli(&settings, args) == (i ? 2 : 0));
        if (i)
            CHECK(!strcmp(args[0], "--fps") && !strcmp(args[1], names[i]));
    }
}

static void check_resolution(void)
{
    BoatTitleSettings settings;
    boat_title_defaults(&settings);
    CHECK(settings.resolution == BOAT_RESOLUTION_LOW);
    CHECK(settings.smooth_edges);

    load_text(&settings, "name=figure\nresolution=high\n");
    CHECK(settings.resolution == BOAT_RESOLUTION_HIGH);
    load_text(&settings, "name=figure\nresolution=low\n");
    CHECK(settings.resolution == BOAT_RESOLUTION_LOW);
    load_text(&settings, "name=figure\nresolution=ultra\n");
    CHECK(settings.resolution == BOAT_RESOLUTION_LOW);

    settings.resolution = BOAT_RESOLUTION_HIGH;
    settings.smooth_edges = false;
    boat_title_save(&settings);
    CHECK(file_contains("resolution=high\n"));
    CHECK(file_contains("smooth_edges=off\n"));
    BoatTitleSettings again;
    boat_title_load(&again, NULL);
    CHECK(again.resolution == BOAT_RESOLUTION_HIGH);
    CHECK(!again.smooth_edges);

    settings.resolution = BOAT_RESOLUTION_2X;
    boat_title_save(&settings);
    CHECK(file_contains("resolution=2x\n"));
    boat_title_load(&again, NULL);
    CHECK(again.resolution == BOAT_RESOLUTION_2X);

    // Legacy high-resolution saves keep working after PICTURE became two rows.
    load_text(&settings, "name=legacy\nsmooth_edges=on\nresolution=high\n");
    CHECK(settings.resolution == BOAT_RESOLUTION_HIGH);
    CHECK(settings.smooth_edges);
}

static void check_legacy_and_hours(void)
{
    static const char *const preset_names[] = { "day", "sunset", "dusk" };
    BoatTitleSettings settings;
    for (unsigned i = 0; i < BOAT_TITLE_LIGHTING_HOURS; ++i) {
        load_lighting(&settings, preset_names[i]);
        CHECK(settings.lighting == i);
        CHECK(boat_title_lighting_hour(settings.lighting) == -1);
        CHECK(!strcmp(boat_title_lighting(settings.lighting), preset_names[i]));
    }

    for (unsigned hour = 0; hour < 24; ++hour) {
        char value[16], fixture[96], line[32];
        snprintf(value, sizeof(value), "hour-v1:%02u", hour);
        snprintf(fixture, sizeof(fixture), "name=hour\nlighting=%s\n", value);
        load_text(&settings, fixture);
        unsigned expected = BOAT_TITLE_LIGHTING_HOURS + hour;
        CHECK(settings.lighting == expected);
        CHECK(boat_title_lighting_hour(settings.lighting) == (int)hour);
        CHECK(!strcmp(boat_title_lighting(settings.lighting), value));

        boat_title_save(&settings);
        snprintf(line, sizeof(line), "lighting=%s\n", value);
        CHECK(file_contains(line));
        BoatTitleSettings again;
        boat_title_load(&again, NULL);
        CHECK(again.lighting == expected);
        CHECK(boat_title_lighting_hour(again.lighting) == (int)hour);
    }
}

static void check_rejected(void)
{
    static const char *const rejected[] = { "hour-v2:07", "hour-v1:7", "hour-v1:007", "7",
        "hour-v1:24", "hour-v1:-1", "hour-v1:nan", "hour-v1:inf", "hour-v1:00x", "" };
    BoatTitleSettings settings;
    for (unsigned i = 0; i < sizeof(rejected) / sizeof(rejected[0]); ++i) {
        load_lighting(&settings, rejected[i]);
        CHECK(settings.lighting == BOAT_TITLE_LIGHTING_DAY);
    }
}

static void check_invalid_enum(void)
{
    BoatTitleSettings settings;
    boat_title_defaults(&settings);
    settings.lighting = BOAT_TITLE_LIGHTING_COUNT;
    CHECK(!strcmp(boat_title_lighting(settings.lighting), "day"));
    settings.lighting = 999;
    CHECK(!strcmp(boat_title_lighting(settings.lighting), "day"));
    boat_title_save(&settings);
    CHECK(file_contains("lighting=day\n"));
}

static void expect_cli(
    unsigned lighting, int extra_count, char **extra, const char *option, const char *value)
{
    const char *shown_option = "untouched", *shown_value = "untouched";
    CHECK(boat_title_lighting_cli(lighting, extra_count, extra, &shown_option, &shown_value));
    CHECK(!strcmp(shown_option, option));
    CHECK(!strcmp(shown_value, value));
}

static void expect_suppressed(unsigned lighting, int extra_count, char **extra)
{
    const char *shown_option = "untouched", *shown_value = "untouched";
    CHECK(!boat_title_lighting_cli(lighting, extra_count, extra, &shown_option, &shown_value));
    CHECK(!strcmp(shown_option, "untouched"));
    CHECK(!strcmp(shown_value, "untouched"));
}

static void check_cli(void)
{
    static const char *const preset_names[] = { "day", "sunset", "dusk" };
    for (unsigned i = 0; i < BOAT_TITLE_LIGHTING_HOURS; ++i)
        expect_cli(i, 0, NULL, "--daylight", preset_names[i]);
    for (unsigned hour = 0; hour < 24; ++hour) {
        char value[3];
        snprintf(value, sizeof(value), "%02u", hour);
        expect_cli(BOAT_TITLE_LIGHTING_HOURS + hour, 0, NULL, "--lighting-hour", value);
    }
    expect_cli(999, 0, NULL, "--daylight", "day");
}

static void check_cli_priority(void)
{
    char *daylight[] = { "--daylight", "sunset" };
    char *hour[] = { "--lighting-hour", "7" };
    char *both_a[] = { "--daylight", "sunset", "--lighting-hour", "7" };
    char *both_b[] = { "--lighting-hour", "7", "--daylight", "sunset" };
    char *unrelated[] = { "--verbose", "--daylighting", "sunset", "--lighting-hours", "7" };
    const unsigned saved[] = { BOAT_TITLE_LIGHTING_DAY, BOAT_TITLE_LIGHTING_HOURS + 13 };

    for (unsigned i = 0; i < sizeof(saved) / sizeof(saved[0]); ++i) {
        expect_suppressed(saved[i], 2, daylight);
        expect_suppressed(saved[i], 2, hour);
        expect_suppressed(saved[i], 4, both_a);
        expect_suppressed(saved[i], 4, both_b);
    }
    expect_cli(saved[0], 5, unrelated, "--daylight", "day");
    expect_cli(saved[1], 5, unrelated, "--lighting-hour", "13");
}

static void check_other_fields(void)
{
    BoatTitleSettings saved, loaded;
    boat_title_defaults(&saved);
    snprintf(saved.name, sizeof(saved.name), "T3 Tester");
    snprintf(saved.address, sizeof(saved.address), "example.test:24680");
    saved.skin = BOAT_SKIN_CABIN;
    saved.mouse_steering = true;
    saved.soundtrack = BOAT_MUSIC_OFF;
    saved.location = BOAT_LOCATION_BASIN;
    saved.waves = false;
    saved.smooth_edges = false;
    saved.resolution = BOAT_RESOLUTION_HIGH;
    saved.outer_content = BOAT_TITLE_OUTER_GRODAN;
    saved.lighting = BOAT_TITLE_LIGHTING_HOURS + 17;
    saved.host_mode = BOAT_TITLE_HOST_RACE;
    saved.host_location = BOAT_LOCATION_BASIN;
    saved.host_waves = true;

    boat_title_save(&saved);
    boat_title_load(&loaded, NULL);
    CHECK(!strcmp(loaded.name, "T3 Tester"));
    CHECK(!strcmp(loaded.address, "example.test:24680"));
    CHECK(loaded.skin == BOAT_SKIN_CABIN);
    CHECK(loaded.mouse_steering);
    CHECK(loaded.soundtrack == BOAT_MUSIC_OFF);
    CHECK(loaded.location == BOAT_LOCATION_BASIN);
    CHECK(!loaded.waves);
    CHECK(!loaded.smooth_edges);
    CHECK(loaded.resolution == BOAT_RESOLUTION_HIGH);
    CHECK(loaded.outer_content == BOAT_TITLE_OUTER_GRODAN);
    CHECK(loaded.lighting == BOAT_TITLE_LIGHTING_HOURS + 17);
    CHECK(boat_title_lighting_hour(loaded.lighting) == 17);
    CHECK(loaded.host_mode == BOAT_TITLE_HOST_RACE);
    CHECK(loaded.host_location == BOAT_LOCATION_BASIN);
    CHECK(loaded.host_waves);
    CHECK(file_contains("lighting=hour-v1:17\n"));
}

static void check_archipelago_selection(void)
{
    BoatTitleSettings saved, loaded;
    boat_title_defaults(&saved);
    saved.location = BOAT_LOCATION_ARCHIPELAGO;
    saved.host_location = BOAT_LOCATION_OUTER;
    boat_title_save(&saved);
    boat_title_load(&loaded, NULL);
    CHECK(loaded.location == BOAT_LOCATION_ARCHIPELAGO);
    CHECK(loaded.host_location == BOAT_LOCATION_OUTER);
    CHECK(file_contains("location=archipelago\n"));
    // A hand-edited title file cannot offer the solo-only pilot as a hosted room.
    load_text(&loaded, "location=archipelago\nhost_location=archipelago\n");
    CHECK(loaded.location == BOAT_LOCATION_ARCHIPELAGO);
    CHECK(loaded.host_location == BOAT_LOCATION_OUTER);
    saved.location = BOAT_LOCATION_COUNT;
    boat_title_save(&saved);
    boat_title_load(&loaded, NULL);
    CHECK(loaded.location == BOAT_LOCATION_COUNT);
    CHECK(file_contains("location=course\n"));
}

// G5i: registered worlds follow the built-in places and are remembered by id.
static void check_worlds(void)
{
    WakeWorlds worlds;
    static const char text[] = "a|KIRKVIK|a.pack|X\nb|BATVIK|b.pack|X\nc|NOTVIK|c.pack|X\n";
    wake_worlds_parse(&worlds, text, sizeof(text) - 1);
    CHECK(worlds.count == 3);
    BoatTitleSettings saved, loaded;
    boat_title_defaults(&saved);
    CHECK(!boat_title_select_world(&saved, "a") && !boat_title_world(&saved));
    static const char *const built_in[]
        = { "BASIN", "GOTHENBURG HARBOUR", "SKERRY REACH", "BASIN TRIAL" };
    static const char *const offered[] = { "KIRKVIK", "BATVIK", "NOTVIK" };
    // Without worlds the list is the four built-in places, in both directions.
    saved.location = BOAT_LOCATION_BASIN;
    for (int i = 0; i < 9; ++i, boat_title_turn_place(&saved, 1))
        CHECK(!strcmp(boat_title_place(&saved), built_in[i % 4])
            && saved.location == (unsigned)i % 4);
    boat_title_turn_place(&saved, -1);
    CHECK(saved.location == 0);
    boat_title_turn_place(&saved, -1);
    CHECK(saved.location == BOAT_LOCATION_COUNT);
    saved.worlds = &worlds;
    for (int i = 0; i < 3; ++i) {
        boat_title_turn_place(&saved, 1);
        CHECK(!strcmp(boat_title_place(&saved), offered[i]));
        CHECK(boat_title_world(&saved) == &worlds.worlds[i]);
    }
    boat_title_turn_place(&saved, 1);
    CHECK(saved.location == BOAT_LOCATION_BASIN);
    // Remembered by id; the same id after the registry changed is the same world.
    CHECK(boat_title_select_world(&saved, "b"));
    boat_title_save(&saved);
    CHECK(file_contains("location=b\n"));
    boat_title_load(&loaded, &worlds);
    CHECK(boat_title_world(&loaded) == &worlds.worlds[1] && loaded.worlds == &worlds);
    static const char moved[] = "z|ZOOVIK|z.pack|X\nb|BATVIK|b.pack|X\n";
    WakeWorlds later;
    wake_worlds_parse(&later, moved, sizeof(moved) - 1);
    boat_title_load(&loaded, &later);
    CHECK(boat_title_world(&loaded) == &later.worlds[1]);
    // One that has gone, or is refused, falls back; the list skips it and moves no other.
    boat_title_load(&loaded, NULL);
    CHECK(loaded.location == BOAT_LOCATION_OUTER && !boat_title_world(&loaded));
    worlds.worlds[1].offered = false;
    boat_title_load(&loaded, &worlds);
    CHECK(loaded.location == BOAT_LOCATION_OUTER);
    CHECK(boat_title_select_world(&loaded, "c"));
    boat_title_turn_place(&loaded, -1);
    CHECK(boat_title_world(&loaded) == &worlds.worlds[0]);
    boat_title_turn_place(&loaded, 1);
    CHECK(boat_title_world(&loaded) == &worlds.worlds[2]);
    CHECK(boat_title_world(&saved) == &worlds.worlds[1]); // Selected when it was refused.
    boat_title_check_place(&saved);
    CHECK(saved.location == BOAT_LOCATION_OUTER);
    boat_title_check_place(&loaded);
    CHECK(boat_title_world(&loaded) == &worlds.worlds[2]);
    // A world is never a room's place, also by hand.
    load_text(&loaded, "location=c\nhost_location=c\n");
    CHECK(loaded.location == BOAT_LOCATION_OUTER && loaded.host_location == BOAT_LOCATION_OUTER);
    remove(settings_file);
}

static void check_soundtrack(void)
{
    BoatTitleSettings saved, loaded;
    boat_title_defaults(&saved);
    CHECK(saved.soundtrack == BOAT_MUSIC_AUTO && BOAT_MUSIC_COUNT == 3);
    for (unsigned choice = 0; choice < BOAT_MUSIC_COUNT; ++choice) {
        saved.soundtrack = choice;
        boat_title_save(&saved);
        char line[64];
        snprintf(line, sizeof(line), "soundtrack=%s\n", boat_music(choice)->id);
        CHECK(file_contains(line));
        boat_title_load(&loaded, NULL);
        CHECK(loaded.soundtrack == choice);
    }

    // Releases before RE4.3 saved two fixed tracks: A little boat is now AUTO's, Acid Wake
    // returned.
    load_text(&loaded, "name=before\nsoundtrack=a-little-boat\n");
    CHECK(!strcmp(loaded.name, "before") && loaded.soundtrack == BOAT_MUSIC_AUTO);
    boat_title_save(&loaded);
    CHECK(file_contains("soundtrack=auto\n"));
    load_text(&loaded, "name=before\nsoundtrack=acid-wake\n");
    CHECK(!strcmp(loaded.name, "before") && loaded.soundtrack == BOAT_MUSIC_ACID_WAKE);
    load_text(&loaded, "name=badmusic\nsoundtrack=bogus-track\n");
    CHECK(loaded.soundtrack == BOAT_MUSIC_AUTO);
}

static void check_language(void)
{
    BoatTitleSettings saved, loaded;
    boat_title_defaults(&saved);
    CHECK(saved.language == WAKE_LANGUAGE_ENGLISH);
    saved.language = WAKE_LANGUAGE_SWEDISH;
    boat_title_save(&saved);
    CHECK(file_contains("language=sv\n"));
    boat_title_load(&loaded, NULL);
    CHECK(loaded.language == WAKE_LANGUAGE_SWEDISH);
    load_text(&loaded, "name=before\nlanguage=xx\n"); // From a later release, say.
    CHECK(!strcmp(loaded.name, "before") && loaded.language == WAKE_LANGUAGE_ENGLISH);
}

static void press(HostInput *input, HostKey key)
{
    host_input_apply_key(input, key, true, false);
    host_input_apply_key(input, key, false, false);
}

// Multiplayer, the name: typing, a paste cut to the 16 letters a name may have, and the shortcut's
// own letter left out. Then Escape twice, which exits.
static void name_script(int frame, HostInput *input)
{
    static const HostKey keys[] = { HOST_KEY_DOWN, HOST_KEY_DOWN, HOST_KEY_ENTER, HOST_KEY_DOWN,
        HOST_KEY_DOWN, HOST_KEY_DOWN, HOST_KEY_ENTER };
    if (frame < 7)
        press(input, keys[frame]);
    else if (frame == 7)
        host_input_apply_text(input, 'C');
    else if (frame == 8) {
        host_input_apply_key(input, HOST_KEY_LEFT_CONTROL, true, false);
        host_input_apply_text(input, 'v');
        press(input, HOST_KEY_V);
    } else if (frame == 9) {
        host_input_apply_key(input, HOST_KEY_LEFT_CONTROL, false, false);
        host_input_apply_text(input, 'x'); // Full.
    } else if (frame == 10)
        press(input, HOST_KEY_ENTER);
    else
        press(input, HOST_KEY_ESCAPE);
}

static void check_typing(void)
{
    BoatTitleSettings settings;
    WakeWindow window = { .width = 960, .height = 600 };
    boat_title_defaults(&settings);
    snprintf(settings.name, sizeof(settings.name), "AB");
    script = name_script;
    script_frame = 0;
    CHECK(boat_title_run(&settings, &window, NULL) == BOAT_TITLE_EXIT);
    CHECK(!strcmp(settings.name, "ABCfjord.example"));
    CHECK(!script_text_input[6] && script_text_input[7] && script_text_input[10]);
    CHECK(!script_text_input[11] && !window.text_input && script_frame == 13);
}

// Click Settings in a letterboxed window. With the pointer stationary, toggle Mouse,
// visit Graphics twice via its remembered row, and back out to the main menu.
static void settings_script(int frame, HostInput *input)
{
    if (!frame) {
        host_input_apply_motion(input, 20 + 3 * 80, 50 + 3 * 148, 0, 0);
        host_input_apply_left_button(input, true);
        host_input_apply_left_button(input, false);
        return;
    }
    static const HostKey keys[] = { HOST_KEY_DOWN, HOST_KEY_ENTER, HOST_KEY_DOWN, HOST_KEY_DOWN,
        HOST_KEY_ENTER, HOST_KEY_RIGHT, HOST_KEY_ESCAPE, HOST_KEY_ENTER, HOST_KEY_RIGHT,
        HOST_KEY_ESCAPE, HOST_KEY_ESCAPE, HOST_KEY_ESCAPE };
    CHECK(frame <= (int)(sizeof(keys) / sizeof(keys[0])));
    press(input, keys[frame - 1]);
}

static void check_navigation(void)
{
    BoatTitleSettings settings;
    WakeWindow window = { .width = 1000, .height = 700 };
    boat_title_defaults(&settings);
    bool mouse = settings.mouse_steering;
    script = settings_script;
    script_frame = 0;
    CHECK(boat_title_run(&settings, &window, NULL) == BOAT_TITLE_EXIT);
    CHECK(script_frame == 13 && settings.mouse_steering != mouse);
    CHECK(settings.resolution == BOAT_RESOLUTION_HIGH);
}

// Worlds & Places -> Your Worlds: rename the selected made world, refuse and then confirm its
// deletion, and leave.
static void world_script(int frame, HostInput *input)
{
    static const HostKey keys[] = { HOST_KEY_DOWN, HOST_KEY_ENTER, HOST_KEY_ENTER, HOST_KEY_DOWN,
        HOST_KEY_DOWN, HOST_KEY_ENTER, HOST_KEY_BACKSPACE, HOST_KEY_BACKSPACE, HOST_KEY_BACKSPACE };
    static const HostKey rest[] = { HOST_KEY_ENTER, HOST_KEY_DOWN, HOST_KEY_ENTER, HOST_KEY_ENTER,
        HOST_KEY_ENTER, HOST_KEY_ESCAPE, HOST_KEY_ENTER, HOST_KEY_RIGHT, HOST_KEY_ENTER };
    enum { KEYS = sizeof(keys) / sizeof(keys[0]), REST = sizeof(rest) / sizeof(rest[0]) };
    static const char typed[] = "-d  2/";
    if (frame < KEYS)
        press(input, keys[frame]);
    else if (frame < KEYS + 6) { // The letter keys do not turn the row while typing.
        if (typed[frame - KEYS] == 'd')
            press(input, HOST_KEY_D);
        host_input_apply_text(input, (uint32_t)typed[frame - KEYS]);
    } else if (frame < KEYS + 6 + REST) {
        if (frame == KEYS + 6 + 1)
            CHECK(file_contains("location=made/ald-2\n"));
        if (frame == KEYS + 6 + 5 || frame == KEYS + 6 + 8)
            CHECK(file_contains("location=made/ald-2\n")); // Asked, not deleted.
        press(input, rest[frame - KEYS - 6]);
    } else
        press(input, HOST_KEY_ESCAPE);
}

// The same by touch at 320x692, where a row is 48 apart: SETUP -> WORLDS & PLACES -> YOUR WORLDS
// (row 0), WORLD (row 0), second page (MORE), N10 (index 3), then DELETE (row 2) -> CANCEL,
// DELETE -> DELETE.
static const BoatTitleSettings *touched;
static void touch_script(int frame, HostInput *input)
{
    enum { ROW = 88, NEXT = 48, SETUP = 508, MORE = ROW + 7 * NEXT };
    static const int taps[] = { SETUP, ROW, ROW, MORE, ROW + 3 * NEXT, ROW + 2 * NEXT, ROW + NEXT,
        ROW + 2 * NEXT, ROW };
    enum { TAPS = sizeof(taps) / sizeof(taps[0]) };
    if (frame == 5) // Second page index 3 is N10 (7 worlds N00..N06 on page 0).
        CHECK(!strcmp(boat_title_place(touched), "N10"));
    if (frame == 7) // The sheet's CANCEL.
        CHECK(!strcmp(boat_title_place(touched), "N10") && touched->worlds->count == 12);
    if (frame >= TAPS) {
        press(input, HOST_KEY_ESCAPE);
        return;
    }
    host_input_apply_motion(input, 160, (float)taps[frame], 0, 0);
    host_input_apply_left_button(input, true);
    host_input_apply_left_button(input, false);
}

static void check_touch_worlds(const char *folder, const void *pack, size_t size)
{
    WakeWorlds worlds = { 0 };
    BoatTitleSettings s;
    char name[8];
    for (int i = 0; i < 12; ++i) {
        snprintf(name, sizeof(name), "N%02d", i);
        CHECK(!boat_made_worlds_add(folder, name, pack, size));
    }
    boat_title_load(&s, &worlds);
    s.touch = true;
    touched = &s;
    WakeWindow window = { .width = 320, .height = 692 };
    script = touch_script;
    script_frame = 0;
    CHECK(boat_title_run(&s, &window, NULL) == BOAT_TITLE_EXIT);
    CHECK(worlds.count == 11 && !strcmp(boat_title_place(&s), "N11"));
    BoatMadeWorld left[BOAT_MADE_WORLDS];
    for (unsigned i = 0, n = boat_made_worlds_list(folder, left, BOAT_MADE_WORLDS); i < n; ++i)
        CHECK(strcmp(left[i].id, "n10") && boat_made_worlds_delete(folder, left[i].id));
    remove(settings_file);
}

// WB7: the player's own worlds in the title.
static void check_made_worlds(void)
{
    char folder[1100];
    WakeWorlds worlds;
    static const char text[] = "a|KIRKVIK|a.pack|X\n";
    static const char pack[40] = { 'P', 'W', 'L', 'D', '\r', '\n', 0x1A, '\n', 1, [32] = 1 };
    BoatMadeWorld old[BOAT_MADE_WORLDS];
    BoatTitleSettings s;
    CHECK(boat_made_worlds_folder(directory, folder, sizeof(folder)));
    for (unsigned i = 0, n = boat_made_worlds_list(folder, old, BOAT_MADE_WORLDS); i < n; ++i)
        CHECK(boat_made_worlds_delete(folder, old[i].id));
    CHECK(!boat_made_worlds_add(folder, "ALNES", pack, sizeof(pack)));
    CHECK(!boat_made_worlds_add(folder, "STORA VIK", pack, sizeof(pack)));
    wake_worlds_parse(&worlds, text, sizeof(text) - 1);
    boat_title_load(&s, &worlds);
    CHECK(worlds.count == 3 && boat_title_select_world(&s, "made/stora-vik"));
    CHECK(!strcmp(boat_title_place(&s), "STORA VIK"));
    boat_title_turn_place(&s, 1);
    CHECK(s.location == BOAT_LOCATION_BASIN);
    boat_title_turn_place(&s, -2);
    CHECK(!strcmp(boat_title_place(&s), "ALNES"));
    // Another one made meanwhile moves the index, not the choice.
    CHECK(!boat_made_worlds_add(folder, "AKER", pack, sizeof(pack)));
    boat_title_list_worlds(&s);
    CHECK(worlds.count == 4 && !strcmp(boat_title_place(&s), "ALNES"));
    CHECK(!boat_title_rename_world(&s, "Aker") && strstr(s.message, "ANOTHER WORLD"));
    CHECK(!boat_title_rename_world(&s, "a/b") && strstr(s.message, "LETTERS"));
    CHECK(boat_made_worlds_delete(folder, "aker"));

    s.message[0] = 0;
    boat_title_save(&s);
    boat_title_load(&s, &worlds);
    CHECK(!strcmp(boat_title_place(&s), "ALNES"));
    WakeWindow window = { .width = 960, .height = 600 };
    script = world_script;
    script_frame = 0;
    CHECK(boat_title_run(&s, &window, NULL) == BOAT_TITLE_EXIT);
    // Its neighbour took its place in the list, and is remembered.
    CHECK(worlds.count == 2 && !strcmp(boat_title_place(&s), "STORA VIK"));
    CHECK(file_contains("location=made/stora-vik\n"));
    // One deleted outside the game gives the default place; registry worlds cannot be deleted.
    CHECK(boat_made_worlds_delete(folder, "stora-vik"));
    boat_title_load(&s, &worlds);
    CHECK(s.location == BOAT_LOCATION_OUTER && worlds.count == 1);
    CHECK(boat_title_select_world(&s, "a") && !boat_title_delete_world(&s));
    CHECK(!boat_title_rename_world(&s, "B") && worlds.count == 1);
    remove(settings_file);
    check_touch_worlds(folder, pack, sizeof(pack));
}

// WB8: NEW WORLD. Keys by letter: U D L R arrows, E Enter, X Escape, B Backspace, . nothing, and
// digits and lower-case letters are typed.
static const char *keys;
static void key_script(int frame, HostInput *input)
{
    CHECK(frame < (int)strlen(keys)); // It should have ended.
    static const char names[] = "UDLREXB";
    static const HostKey codes[] = { HOST_KEY_UP, HOST_KEY_DOWN, HOST_KEY_LEFT, HOST_KEY_RIGHT,
        HOST_KEY_ENTER, HOST_KEY_ESCAPE, HOST_KEY_BACKSPACE };
    const char *name = strchr(names, keys[frame]);
    if (name)
        press(input, codes[name - names]);
    else if (keys[frame] != '.')
        host_input_apply_text(input, (uint32_t)keys[frame]);
}

static BoatTitleChoice run_keys(BoatTitleSettings *s, const char *text)
{
    WakeWindow window = { .width = 960, .height = 600, .frame_time = .1f };
    keys = text;
    script = key_script;
    script_frame = 0;
    const BoatTitleChoice choice = boat_title_run(s, &window, NULL);
    CHECK(!job.open && script_frame == (int)strlen(text));
    return choice;
}

static void check_new_world(void)
{
    // Worlds & Places (row 1) -> YOUR WORLDS (row 0 when no HALVFEM) -> NEW WORLD (row 0 when
    // empty, row 4 when a made world exists), which opens on MAKE IT.
#define PAGE_EMPTY "DEEE"
#define PAGE_MADE "DEEDDDDE"
#define SEED_7 "UUUEBBBBBB7E" // Whatever was rolled has at most six digits.
#define NAME "UEBBBBBBBBBBBBBBBBBBBBBBB"
    char folder[1100], path[1200];
    WakeWorlds worlds = { 0 };
    BoatTitleSettings s;
    CHECK(boat_made_worlds_folder(directory, folder, sizeof(folder)));
    job.needed = 3;
    job.result = WAKE_WORLD_MADE;
    boat_title_load(&s, &worlds);
    s.location = BOAT_LOCATION_BASIN; // Without the CONTENT row.
    // Seed 7, low mountains and many villages, under a name of the player's.
    CHECK(run_keys(&s,
              PAGE_EMPTY SEED_7 NAME "ny viE"
                                     "DDLDRDE"
                                     "...E")
        == BOAT_TITLE_SINGLE);
    CHECK(job.starts == 1 && job.seed == 7 && !job.stopped);
    CHECK(job.mountains == STYLE_LOW_MOUNTAINS && job.villages == STYLE_MANY_VILLAGES);
    CHECK(!strcmp(boat_title_place(&s), "NY VI") && file_contains("location=made/ny-vi\n"));
    CHECK(boat_made_worlds_path(folder, "ny-vi", path, sizeof(path)));

    // SET SAIL from YOUR WORLDS launches the selected made world.
    CHECK(run_keys(&s, "DEEDE") == BOAT_TITLE_SINGLE);
    CHECK(!strcmp(boat_title_place(&s), "NY VI"));

    // Its name is taken now, so nothing starts.
    CHECK(run_keys(&s,
              PAGE_MADE SEED_7 NAME "ny viE"
                                    "DDDDE"
                                    "XXXX")
        == BOAT_TITLE_EXIT);
    CHECK(job.starts == 1);

    // The first Escape gives a world up, which takes until the job has ended; nothing is kept.
    CHECK(run_keys(&s,
              PAGE_MADE "E"
                        "X.."
                        "XXXX")
        == BOAT_TITLE_EXIT);
    CHECK(job.starts == 2 && job.stopped && worlds.count == 1);

    // Once it is kept, Escape stays ashore on YOUR WORLDS with it chosen.
    CHECK(run_keys(&s,
              PAGE_MADE SEED_7 "DDDE"
                               "...X"
                               "XXX")
        == BOAT_TITLE_EXIT);
    CHECK(job.starts == 3 && worlds.count == 2 && strcmp(boat_title_place(&s), "NY VI"));

    // A seed without a world ends the film and says so on the page.
    job.result = WAKE_WORLD_NONE;
    CHECK(run_keys(&s,
              PAGE_MADE "E"
                        "..............................."
                        "XXXX")
        == BOAT_TITLE_EXIT);
    CHECK(strstr(s.message, "TRY ANOTHER"));
    CHECK(job.starts == 4 && worlds.count == 2);

    BoatMadeWorld left[BOAT_MADE_WORLDS];
    for (unsigned i = 0, n = boat_made_worlds_list(folder, left, BOAT_MADE_WORLDS); i < n; ++i)
        CHECK(boat_made_worlds_delete(folder, left[i].id));
    remove(settings_file);
#undef PAGE_EMPTY
#undef PAGE_MADE
#undef SEED_7
#undef NAME
}

static void check_halvfem_default(void)
{
    WakeWorlds worlds;
    static const char text[] = "lofoten|HALVFEM|lofoten.pack|MOUNTAINS OVER NARROW SOUNDS\n";
    wake_worlds_parse(&worlds, text, sizeof(text) - 1);
    BoatTitleSettings s;
    remove(settings_file);
    boat_title_load(&s, &worlds);
    CHECK(boat_title_world(&s) == &worlds.worlds[0] && !strcmp(boat_title_place(&s), "HALVFEM"));
    write_text("name=fresh\nwaves=on\n");
    boat_title_load(&s, &worlds);
    CHECK(boat_title_world(&s) == &worlds.worlds[0] && !strcmp(s.name, "fresh"));
    // SET SAIL (row 0 on PANEL_MAIN) launches single-player immediately.
    CHECK(run_keys(&s, "E") == BOAT_TITLE_SINGLE);
    write_text("location=basin\n");
    boat_title_load(&s, &worlds);
    CHECK(s.location == BOAT_LOCATION_BASIN && !boat_title_world(&s));
    remove(settings_file);
}

static void write_file_text(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    size_t size = strlen(text);
    CHECK(fwrite(text, 1, size, file) == size);
    CHECK(fclose(file) == 0);
}

static void check_halvfem_reset(void)
{
    WakeWorlds worlds;
    static const char text[] = "lofoten|HALVFEM|lofoten.pack|MOUNTAINS OVER NARROW SOUNDS\n";
    wake_worlds_parse(&worlds, text, sizeof(text) - 1);
    char fav[1100], fav_bak[1120], chart[1100], chart_bak[1120];
    CHECK(boat_world_file(directory, "lofoten", false, BOAT_MADE_FAVOURS, fav, sizeof(fav)));
    CHECK(boat_world_file(directory, "lofoten", false, BOAT_MADE_CHART, chart, sizeof(chart)));
    snprintf(fav_bak, sizeof(fav_bak), "%s.bak", fav);
    snprintf(chart_bak, sizeof(chart_bak), "%s.bak", chart);
    remove(fav);
    remove(fav_bak);
    remove(chart);
    remove(chart_bak);
    remove(settings_file);

    // Fresh profile: WORLDS & PLACES -> HALVFEM launches directly without a sub-panel.
    BoatTitleSettings s;
    boat_title_load(&s, &worlds);
    CHECK(run_keys(&s, "DEE") == BOAT_TITLE_SINGLE);
    CHECK(!strcmp(boat_title_place(&s), "HALVFEM"));

    // With saved HALVFEM progress: WORLDS & PLACES -> HALVFEM opens PANEL_HALVFEM.
    write_file_text(fav, "saved\n");
    write_file_text(fav_bak, "saved-bak\n");
    write_file_text(chart, "chart\n");
    write_file_text(chart_bak, "chart-bak\n");
    scene_refreshes = 0;

    // Declining inline confirmation (default NO) keeps the save files intact.
    boat_title_load(&s, &worlds);
    CHECK(run_keys(&s, "DEEDEEXXX") == BOAT_TITLE_EXIT);
    CHECK(scene_refreshes == 0);
    CHECK(boat_file_exists(fav) && boat_file_exists(fav_bak));
    CHECK(boat_file_exists(chart) && boat_file_exists(chart_bak));

    // Confirming RESET PROGRESS -> YES deletes all four files, refreshes the live scene,
    // selects SET SAIL, and Enter launches HALVFEM cleanly.
    boat_title_load(&s, &worlds);
    CHECK(run_keys(&s, "DEEDEREE") == BOAT_TITLE_SINGLE);
    CHECK(!strcmp(boat_title_place(&s), "HALVFEM"));
    CHECK(scene_refreshes == 1);
    CHECK(!boat_file_exists(fav) && !boat_file_exists(fav_bak));
    CHECK(!boat_file_exists(chart) && !boat_file_exists(chart_bak));

    // After reset, WORLDS & PLACES -> HALVFEM launches directly again.
    boat_title_load(&s, &worlds);
    CHECK(run_keys(&s, "DEE") == BOAT_TITLE_SINGLE);
    remove(settings_file);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    snprintf(directory, sizeof(directory), "%s", argv[1]);
    snprintf(settings_file, sizeof(settings_file), "%s/title.txt", directory);
    remove(settings_file);

    check_missing_and_old();
    check_resolution();
    check_graphics();
    check_nordic();
    check_fps();
    check_legacy_and_hours();
    check_rejected();
    check_invalid_enum();
    check_cli();
    check_cli_priority();
    check_other_fields();
    check_archipelago_selection();
    check_worlds();
    check_made_worlds();
    check_new_world();
    check_halvfem_default();
    check_halvfem_reset();
    check_soundtrack();
    check_language();
    check_typing();
    check_navigation();
    printf("boat title settings checks passed\n");
    return 0;
}
