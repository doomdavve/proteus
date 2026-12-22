#if !defined(__EMSCRIPTEN__)
#include "external/glad.h"
#endif

#include "audio/boat_audio.h"
#include "boat_version.h"
#include "core/boat_generated_world.h"
#include "core/boat_helm.h"
#include "core/boat_reset_hold.h"
#include "core/boat_steering.h"
#include "core/boat_throttle.h"
#include "platform/boat_assets.h"
#include "platform/boat_capture.h"
#include "platform/boat_image.h"
#include "platform/cli_usage.h"
#include "plugins/boat_music_catalog.h"
#if !defined(__EMSCRIPTEN__)
#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin_io.h"
#endif
#include "plugins/boat_plugin_catalog.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_course_hud.h"
#include "render/boat_course_view.h"
#include "render/boat_gpu.h"
#include "render/boat_hud.h"
#include "render/boat_minimap.h"
#include "render/boat_raylib_types.h"
#include "render/boat_rearview.h"
#include "render/boat_ui.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_ui_canvas_rl.h"
#include "render/boat_view.h"
#include "render/boat_voyage_view.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_water_atlas.h"
#include "session/boat_replay.h"
#include "session/boat_session.h"
#include "session/boat_time_control.h"
#include "wake_velocity/boat_gpu_timer.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/boat_profile.h"
#include "wake_velocity/wake_command.h"
#include "wake_velocity/wake_console.h"
#include "wake_velocity/wake_console_bridge.h"
#include "wake_velocity/wake_velocity_app.h"
#include "wake_velocity/wake_velocity_controls.h"
#include "wake_velocity/wake_velocity_discovery.h"
#include "wake_velocity/wake_velocity_drive.h"
#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_lighting_review.h"
#include "wake_velocity/wake_velocity_menu.h"
#include "wake_velocity/wake_velocity_music.h"
#include "wake_velocity/wake_velocity_performance.h"
#include "wake_velocity/wake_velocity_plugin.h"
#include "wake_velocity/wake_velocity_scenery.h"
#include "wake_velocity/wake_velocity_servers.h"
#include "wake_velocity/wake_velocity_work.h"
#include "wake_velocity/wake_velocity_worlds.h"
#ifndef __EMSCRIPTEN__
#include "wake_velocity/wake_velocity_harbour.h"
#include "wake_velocity/wake_velocity_sdl.h"
#endif
#if !defined(__EMSCRIPTEN__)
#include "wake_velocity/wake_velocity_bridge.h"
#endif
#ifdef PROTEUS_BOAT_NET
#include "room/boat_server.h"
#if !defined(__EMSCRIPTEN__)
#include "wake_velocity/wake_velocity_host.h"
#endif
#include "wake_velocity/wake_velocity_local.h"
#include "wake_velocity/wake_velocity_net.h"
#endif
#include "platform/frame_pacer.h"
#include "raylib.h"
#include "raymath.h"
#include "render/boat_screen.h"
#include "render/profiler.h"
#include "rlgl.h"
#include "wake_velocity/boat_title.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__EMSCRIPTEN__)
#include "wake_velocity/wake_velocity_plugin_web.h"
#endif

// Draw into the game's low-resolution frame. Publish these exact hit rectangles to the
// browser, which captures each finger and delivers ordinary pedal/steering inputs to C.
static void draw_touch_controls(
    int width, int height, Rectangle destination, bool enabled, int buttons, int button_height)
{
    int state = wake_touch_state();
    if (!(state & 1))
        return;
    int steering_width = button_height > 30 ? button_height : 30;
    int menu_width = button_height > 36 ? button_height : 36;
    Rectangle bounds[8] = {
        { width - 56, height - 2 * button_height - 8, 52, button_height },
        { width - 56, height - button_height - 4, 52, button_height },
        { 4, height - button_height - 4, steering_width, button_height },
        { steering_width + 8, height - button_height - 4, steering_width, button_height },
        { 4, 4, menu_width, button_height }, // Menu, tilt, recenter, fullscreen.
        { menu_width + 8, 4, 56, button_height },
        { menu_width + 68, 4, 50, button_height },
        { menu_width + (state & 2 ? 122 : 68), 4, 66, button_height },
    };
    const char *labels[8] = { "FORWARD", "REVERSE", "LEFT", "RIGHT", "MENU",
        state & 4       ? "WAIT..."
            : state & 2 ? "USE TOUCH"
                        : "TILT",
        "RECENTER", state & 16 ? "EXIT FULL" : "FULLSCREEN" };
    if (!(state & 2))
        bounds[6].width = 0;
    if (!(state & 8))
        bounds[7].width = 0;
    float regions[8][4];
    BoatUiThemePalette palette = boat_ui_theme_palette();
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    for (int i = 0; i < 8; ++i) {
        Rectangle box = bounds[i];
        regions[i][0] = (destination.x + box.x * destination.width / width) / GetScreenWidth();
        regions[i][1] = (destination.y + box.y * destination.height / height) / GetScreenHeight();
        regions[i][2] = box.width * destination.width / width / GetScreenWidth();
        regions[i][3] = box.height * destination.height / height / GetScreenHeight();
        if (!box.width)
            continue;
        bool held = i < 4 && (buttons & (1 << i));
        BoatColor fill = held ? (BoatColor) { 66, 103, 121, 235 } : (BoatColor) { 20, 38, 47, 210 };
        BoatRect box_r = { box.x, box.y, box.width, box.height };
        boat_ui_canvas_fill_rect(&canvas, box_r, fill);
        boat_ui_canvas_stroke_rect(&canvas, box_r, 1.0f, palette.edge);
        BoatColor text = i < 4 && !enabled ? palette.hint : palette.text;
        boat_ui_canvas_text(&canvas, labels[i],
            (int)(box.x + (box.width - boat_ui_canvas_text_width(&canvas, labels[i], 10)) / 2),
            (int)box.y + (button_height - 10) / 2, 10, text);
    }
    wake_touch_layout(&regions[0][0]);
    char status[128];
    wake_touch_status(status, sizeof(status));
    boat_ui_canvas_text(&canvas, status, 4, button_height + 7, 10, palette.text);
}

// D6 (ledger L8): developer studies run on the direct path in their own executable, wake_study,
// built from this file; the game names it instead of running them.
// The world clock of --clock: SECONDS (decimals allowed) or MM:SS, at most one day.
static bool parse_clock_seconds(const char *text, double *seconds)
{
    char *end;
    double minutes = 0, value = strtod(text, &end);
    if (end == text || !isfinite(value) || value < 0)
        return false;
    if (*end == ':') {
        const char *rest = end + 1;
        minutes = value;
        value = strtod(rest, &end);
        if (end == rest || *end || !isfinite(value) || value < 0 || value >= 60
            || minutes != floor(minutes))
            return false;
    } else if (*end) {
        return false;
    }
    double total = minutes * 60 + value;
    if (total > 86400)
        return false;
    *seconds = total;
    return true;
}

static bool study_option(const char *argument)
{
#ifdef WAKE_VELOCITY_STUDY
    (void)argument;
    return false;
#else
    static const char *const study_options[]
        = { "--player-wake", "--no-player-wake", "--wake-objects-crossing" };
    for (size_t i = 0; i < sizeof(study_options) / sizeof(study_options[0]); ++i)
        if (!strcmp(argument, study_options[i]))
            return true;
    return false;
#endif
}

static void usage(void)
{
    puts("Usage: wake_velocity [MODE] [OPTIONS]\n"
         "       wake_velocity --serve [boat_server options]\n"
         "\n"
         "Starts the title with no arguments. Explicit options start a session at once.");

    cli_usage_section(stdout, "MODES");
    cli_usage_line(stdout, "(no arguments)", "Open the title screen: single player, multiplayer,");
    cli_usage_line(stdout, "", "settings and credits");
    cli_usage_line(stdout, "--title", "Open the title screen explicitly");
    cli_usage_line(
        stdout, "--title --touch-menu", "Use the large touch title layout (review/captures)");
    cli_usage_line(
        stdout, "--title-start PLACE", "Start a PLACE as the title's START does (tests)");
    cli_usage_line(stdout, "--course", "Timed S course in the basin");
    cli_usage_line(stdout, "--replay FILE", "Watch a saved course run");
    cli_usage_line(stdout, "--ghost FILE", "Race a compatible saved run");
    cli_usage_line(
        stdout, "--host MODE", "Start a LAN room (free, deathmatch, race, hunt) and join it");
    cli_usage_line(stdout, "--connect HOST:PORT", "Join a boat_server room");
    cli_usage_line(stdout, "--serve", "Run only a room; see --serve --help");

    cli_usage_section(stdout, "WORLD");
    cli_usage_line(
        stdout, "--location basin|outer|archipelago", "Water map (archipelago is solo-only)");
    cli_usage_line(stdout, "--world ID", "A world of the registry (solo free boating only)");
#ifndef __EMSCRIPTEN__
    cli_usage_line(stdout, "--harbour-trace SECONDS",
        "With --world lofoten, replay 0..86400 seconds as JSONL without a window");
    cli_usage_line(stdout, "--harbour-inspect",
        "With --world lofoten, show fish stocks and decisions (F10, J/K history)");
    cli_usage_line(stdout, "--harbour-seed N", "Catch seed (uint32, default 2)");
    cli_usage_line(stdout, "", "--harbour-ground/--harbour-landing/--harbour-rack N (1..12)");
    cli_usage_line(stdout, "--harbour-hold N", "Hold capacity in fish (1..3)");
#endif
    cli_usage_line(stdout, "--world-pack FILE", "A world pack file named explicitly (developers)");
    cli_usage_line(stdout, "--terrain-patch FILE",
        "Experimental native solo terrain for a matching world pack");
    cli_usage_line(stdout, "--start X,Z[,DEGREES]|NAME",
        "Place the boat on mapped water (heading 0 faces -Z)");
    cli_usage_line(stdout, "", "NAME is a generated world's named start; R returns to it");
    cli_usage_line(stdout, "--skin NAME", "sweden|finland|denmark|norway|explorer|cabin|grodan");
    cli_usage_line(stdout, "", "default sweden; explorer and cabin have their own engines");
    cli_usage_line(
        stdout, "--soundtrack NAME", "a-little-boat|acid-wake|auto|off (default a-little-boat)");
    cli_usage_line(stdout, "--mouse-steering", "Start with captured mouse steering");
    cli_usage_line(stdout, "--plugin DIR", "Solo voyage or working harbour from a Lua plugin");
    cli_usage_line(stdout, "", "Saves reload; F5 reload, F6 undo, F7 apply migration/restart");
    cli_usage_line(
        stdout, "--package ID", "Bundled solo package or working harbour (title content row)");
    cli_usage_line(stdout, "--waves", "Gentle crossing waves and a floating hull");

    cli_usage_section(stdout, "WATER AND WAKES");
    cli_usage_line(stdout, "--wake-objects", "Rideable arcade wakes (default in free boating)");
    cli_usage_line(stdout, "--wake-height M", "Crest scale 0.1..3 (default 1.2)");
    cli_usage_line(stdout, "--wake-life-ticks N", "Lifetime at 120 Hz, 240..1920 (default 1920)");
    cli_usage_line(stdout, "--current", "Authored current, not measured local conditions");
    cli_usage_line(stdout, "--crossing-wake", "Scripted passing boat and physical wake");
#ifdef WAKE_VELOCITY_STUDY
    cli_usage_section(stdout, "DEVELOPER STUDIES (wake_study only)");
    cli_usage_line(
        stdout, "--wake-objects-crossing", "Basin rival sharing wakes and hull contacts");
    cli_usage_line(stdout, "--no-player-wake", "Visual-only player trail");
    cli_usage_line(stdout, "--player-wake", "Legacy D3 trail (research)");
#endif

    cli_usage_section(stdout, "CAMERA AND DISPLAY");
    cli_usage_line(stdout, "--camera-distance N", "8..48 (default 20; outer 12)");
    cli_usage_line(stdout, "--camera-height N", "4..36 (default 14; outer 6)");
    cli_usage_line(stdout, "--fixed-fov", "Hold the 55-degree view instead of widening with speed");
    cli_usage_line(stdout, "--no-audio", "Disable all music and sound effects for this run");
#if defined(__EMSCRIPTEN__)
    cli_usage_line(stdout, "--renderer gpu|cpu", "Renderer (default gpu)");
#else
    cli_usage_line(stdout, "--renderer gpu|cpu|sdl", "Renderer (default gpu; sdl uses SDL_GPU)");
#endif
    cli_usage_line(stdout, "--gpu", "Alias for --renderer gpu");
    cli_usage_line(
        stdout, "--nordic-reflections auto|half|full", "Reflection detail on Nordic water");
    cli_usage_line(stdout, "--nordic-ripples normal|soft|strong", "Nordic ripple strength");
    cli_usage_line(stdout, "--nordic-glints normal|dim|off", "Nordic sun glints");
    cli_usage_line(stdout, "--nordic-colour teal|blue|green", "Nordic water tint");
    cli_usage_line(stdout, "--nordic-stepping normal|fine|smooth", "Nordic pixel stepping");
    cli_usage_line(stdout, "--water-style classic|nordic",
        "Nordic by default on GPU in basin and outer only. 'default' aliases classic.");
    cli_usage_line(stdout, "--gpu-aa", "4x supersampling");
    cli_usage_line(stdout, "--resolution low|2x|high",
        "320x200 (default), up to 640x400 or 1280x800. 2x and high need GPU without --gpu-aa");
    cli_usage_line(stdout, "--hdr on|off",
        "HDR scene with restrained bloom and grade (default: on at 2x and high)");
    cli_usage_line(stdout, "--daylight day|sunset|dusk", "Fixed lighting (default day)");
    cli_usage_line(
        stdout, "--lighting-hour H", "Fixed full-day hour override; --time stays drive time");
    cli_usage_line(
        stdout, "--no-far-detail", "Draw distant scenery at full detail, for comparison");
    cli_usage_line(stdout, "--fps MODE", "Native gameplay: sync (default), 60, 120 or uncapped");
    cli_usage_line(stdout, "--no-vsync", "Alias for --fps 60");
    cli_usage_line(stdout, "--profiler", "Show the debug profiler at startup");
    cli_usage_line(stdout, "--performance-report PATH",
        "Write a performance bundle at exit (PATH must not exist)");
    cli_usage_line(stdout, "--no-performance-capture", "Disable the rolling live capture");
    cli_usage_line(stdout, "--verbose", "Log startup and world pack screenshot poses");

    cli_usage_section(stdout, "CAPTURES AND AUTOMATION");
    cli_usage_line(stdout, "--screenshot FILE", "Save a deterministic scripted frame");
    cli_usage_line(stdout, "", "CPU screenshots need no window; GPU ones need a context");
    cli_usage_line(stdout, "--title --screenshot FILE [OPTIONS]", "Capture the title screen");
    cli_usage_line(stdout, "--solo --ask --content NAME --save-mode MODE --data-dir DIR",
        "Title capture options; --save-mode is continue, new or delete");
    cli_usage_line(
        stdout, "--time SECONDS", "Screenshot: 0..60; generated worlds 0..900; replay 0..600");
    cli_usage_line(
        stdout, "--clock SECONDS", "Start solo play with the world clock advanced (or MM:SS)");
    cli_usage_line(
        stdout, "--time-scale N", "Initial solo live speed 0.25, 0.5, 1, 2, 4 or 8 (default 1)");
    cli_usage_line(stdout, "--frames COUNT", "Stop a smoke run after COUNT frames");
    cli_usage_line(
        stdout, "--frame-capture FILE", "Save the window, HUD included, at the last of --frames");
    cli_usage_line(stdout, "--demo", "Run the scripted screenshot drive in a window");
    cli_usage_line(
        stdout, "--demo-idle", "Neutral helm in solo --demo or --screenshot; world time runs");

    cli_usage_section(stdout, "RECORDINGS");
    cli_usage_line(stdout, "--save-run FILE", "Export each finish");
    cli_usage_line(stdout, "--data-dir DIR", "Override personal-best storage");

    cli_usage_section(stdout, "PLUGIN AUTHORING");
    cli_usage_line(
        stdout, "--plugin-bridge DIR", "With --plugin, let tools/plugin_author.py live-inspect,");
    cli_usage_line(stdout, "", "stage, apply and undo revisions through the private directory");
    cli_usage_line(stdout, "", "(saved files are then held until F5 or a tool stages them)");

    cli_usage_section(stdout, "MULTIPLAYER");
    cli_usage_line(stdout, "--name TEXT", "Player name");
    cli_usage_line(stdout, "--token TEXT", "Room token");
    cli_usage_line(stdout, "--port N", "Host UDP port (default 24680)");
    cli_usage_line(
        stdout, "", "--location and --waves configure the hosted room (race and hunt: outer)");
    cli_usage_line(stdout, "", "Leaving closes a room started with --host");

    cli_usage_section(stdout, "CONTROLS");
    cli_usage_line(stdout, "Left/Right, A/D", "Adjust wheel");
    cli_usage_line(stdout, "W/Up, S/Down", "Forward, reverse (release: neutral); Shift: precision");
    cli_usage_line(stdout, "M", "Capture/release mouse steering (move to turn; stop to hold)");
    cli_usage_line(stdout, "Wheel", "Keyboard springs to centre; mouse holds");
    cli_usage_line(stdout, "Arcade jumps", "Automatic aerial stabilization; steering retains yaw");
    cli_usage_line(stdout, "P, Esc", "Menu: steering, controls, leave (solo pauses, rooms run)");
    cli_usage_line(
        stdout, "Backspace (hold 1 s)", "Reset, restart run/passage, or a new multiplayer life");
    cli_usage_line(stdout, "+/-, PageUp/PageDown", "Camera closer/farther, higher/lower");
    cli_usage_line(stdout, "C", "Reset view");
    cli_usage_line(stdout, "F3", "Toggle the debug profiler");
    cli_usage_line(stdout, "F4", "Export the recent performance report");
    cli_usage_line(stdout, "F5 / F6 / F7", "Plugin: reload / undo / apply migration or restart");
    cli_usage_line(stdout, "F2 or `", "Live console: edits apply without a reset; /help, /save");
    puts("");
    cli_usage_line(
        stdout, "Course", "G ghost on/off | L/B last/best replay | Space pause | Enter restart");
    cli_usage_line(
        stdout, "Solo", "[ / ] speed 0.25x..8x | backslash normal time (altered is practice)");
    cli_usage_line(stdout, "Replay", "Left/Right seek 1 s (Shift 5 s) | Home/End | [ / ] speed");
    cli_usage_line(stdout, "", "Click/drag the replay timeline to seek and pause; Space resumes");

    puts("\nSee docs/COMMAND_LINE.md for examples, restrictions and defaults.");
}

// stderr diagnostics for a generated world: its identity (unset parts say so) and every named
// start its water refuses, with the reason. Compiled maps have no identity, so they print "unset".
static void report_generated_world(
    const BoatWorldDefinition *location, const BoatWorldResources *resources)
{
    const BoatGeneratedWorld *world = boat_generated_world(location->map);
    if (!world)
        return;
    const BoatGeneratedIdentity *id = &world->identity;
    char seed[16] = "unset", recipe[16] = "unset", hash[16] = "unset";
    if (id->seed_set)
        snprintf(seed, sizeof(seed), "%u", (unsigned)id->seed);
    if (id->recipe)
        snprintf(recipe, sizeof(recipe), "%u", id->recipe);
    if (id->content_sha256[0])
        snprintf(hash, sizeof(hash), "%.12s", id->content_sha256);
    fprintf(stderr, "Generated world %s: seed %s, recipe %s, hash %s\n", location->name, seed,
        recipe, hash);
    BoatStartRefusal refused[16];
    size_t count = boat_world_refused_starts(resources, refused, 16);
    for (size_t i = 0; i < count && i < 16; ++i)
        fprintf(stderr, "Start \"%s\" %s.\n", refused[i].name ? refused[i].name : "(unnamed)",
            boat_start_reason_text(refused[i].reason));
    if (count > 16)
        fprintf(stderr, "%zu more starts are refused.\n", count - 16);
}

// tools/world_review.py pairs shots by the actual camera, including land clearance.
static void report_world_shot(const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera settings)
{
    const BoatMapDescription *map = world->definition->map;
    const BoatGeneratedIdentity *id = &boat_generated_world(map)->identity;
    const Boat *boat = &view->boat;
    View3D camera = boat_view_camera(boat, presentation, world, settings);
    char overlay[48] = "";
    if (wake_world()->terrain_version)
        snprintf(
            overlay, sizeof(overlay), ",\"terrain_version\":%u", wake_world()->terrain_version);
    char seed[16] = "null";
    if (id->seed_set)
        snprintf(seed, sizeof(seed), "%u", (unsigned)id->seed);
    fprintf(stderr,
        "World shot: {\"world\":{\"seed\":%s,\"recipe\":%u,\"content_sha256\":\"%s\"%s},"
        "\"atlas_loaded\":%s,\"time\":%.17g,\"boat_xzh\":[%.9g,%.9g,%.9g],"
        "\"eye\":[%.9g,%.9g,%.9g],\"target\":[%.9g,%.9g,%.9g],\"vertical_fov\":%.9g}\n",
        seed, id->recipe, id->content_sha256, overlay, boat_water_atlas_of(map) ? "true" : "false",
        view->time, boat->position.x, boat->position.y, boat->heading, camera.position.x,
        camera.position.y, camera.position.z, camera.target.x, camera.target.y, camera.target.z,
        camera.vertical_fov);
}

// One frame of progress text in the open window.
static void draw_loading(const char *text)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    int scale = sh / 200 > 1 ? sh / 200 : 1;
    BoatUiThemePalette palette = boat_ui_theme_palette();
    BeginDrawing();
    ClearBackground(boat_color_to_rl(palette.panel));
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(sw, sh);
    boat_ui_canvas_text(&canvas, text,
        (sw - boat_ui_canvas_text_width(&canvas, text, 8 * scale)) / 2, sh / 2 - 4 * scale,
        8 * scale, palette.text);
    EndDrawing();
}

// LOCATION's scenery, loaded now if it is not yet. Acquisition (wake_velocity_scenery.h) is
// immediate in native builds, which read every pack at start; the browser fetches the outer pack
// when a session there first needs it, and this draws its progress until it arrives. The river
// kit's layout pack is bundled with the page. False if it cannot be acquired or loaded.
static bool scenery_ready(const BoatWorldDefinition *location, const char *assets)
{
    if (!location->mapped || boat_scenery_of(location->map))
        return true;
    if (!wake_scenery_request(location, assets))
        return false;
    float progress = 0;
    WakeSceneryStatus status;
    while ((status = wake_scenery_poll(location, &progress)) == WAKE_SCENERY_PENDING
        && !WindowShouldClose()) {
        char text[64];
        snprintf(text, sizeof(text), "LOADING %s %d%%", location->title, (int)(100 * progress));
        draw_loading(text); // Yields to the page, which receives the pack meanwhile.
    }
    if (status != WAKE_SCENERY_READY)
        return false;
    return boat_scenery_load_location(location, assets);
}

static BoatWater study_water(
    const BoatWorldDefinition *location, bool waves, bool current, bool crossing, bool player)
{
    BoatWater water = boat_world_test_water(location, waves, current, crossing);
    water.player_wake_enabled = player;
    return water; // A solo session's voyage adds its exposure; rooms keep calm water.
}

static void draw_help_canvas(BoatUiCanvas *canvas, int width, int height, bool course, bool voyage,
    bool minimap, bool deathmatch, bool race, bool networked, bool plugin, bool work)
{
    if (!canvas)
        return;
    const char *lines[] = {
        "BOATING / KEYBOARD",
        "Left/Right or A/D: steer (keyboard mode)",
        "M: toggle mouse / keyboard steering",
        "Mouse: move to turn; stop to hold wheel",
        "In air: automatic upright assistance",
        "P/Esc: menu (steering, controls, leave)",
        "Hold W/Up: forward | S/Down: reverse",
        "Release keyboard steering: centre wheel",
        "Release thrust keys: neutral / coast",
        "Hold Shift: low-power maneuvering",
        work         ? "Work: TAB crane/helm | F hook | L lash | G moor"
            : voyage ? "Hold Backspace 1 s: back to last shelter"
                     : "Hold Backspace 1 s: reset / restart",
        work ? "Crane: A/D slew | W/S reach | Q/E hoist | 1/2/3 aim" : "",
        work ? "J: next site | Space: brake | menu: return crate" : "",
        plugin ? "F5: reload plugin | F6: undo | F7: apply" : "",
        plugin ? "F2 or `: live console (/help, /save)" : "",
        deathmatch ? "Space: water | E: stern wave | Q: torpedo | Tab: scores"
            : race ? "Hold Tab: race standings"
                   : "",
        deathmatch ? "V: toggle rearview mirror (starts hidden)" : "",
        minimap ? "N: map in corner / large chart / off" : "",
        "+/-: zoom | PgUp/PgDn: height",
        "C: reset camera | F3: profiler | F4: performance report",
        networked ? "" : "[ / ] or , / .: time 0.25x..8x | \\ or 0: 1x",
        "F11: fullscreen",
        course ? "Altered live time: practice, no best/export" : "",
#if defined(__EMSCRIPTEN__)
        "P: menu in fullscreen | Back to title: setup",
#endif
        course ? "G: ghost | L/B: replay last/best" : "",
        course ? "Replay: Space pause | Enter restart" : "",
        course ? "Left/Right: seek | Shift: 5 seconds" : "",
        course ? "Home/End: start/end | [ / ] or , / .: speed" : "",
        course ? "Click/drag timeline: seek and pause" : "",
        "?, P or Esc: dismiss help",
    };
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, width, height, (BoatColor) { 8, 15, 22, 220 });
    int font = height < 300 ? 8 : width < 600 || height < 500 ? 10 : 20;
    int spacing = font + (height < 300 ? 3 : 6);
    int count = (int)(sizeof(lines) / sizeof(lines[0]));
    int visible = 0;
    for (int i = 0; i < count; ++i)
        visible += lines[i][0] != '\0';
    int y = (height - visible * spacing) / 2;
    BoatColor white = { 245, 245, 245, 255 };
    for (int i = 0; i < count; ++i) {
        if (!lines[i][0])
            continue;
        boat_ui_canvas_text(canvas, lines[i],
            (width - boat_ui_canvas_text_width(canvas, lines[i], font)) / 2, y, font, white);
        y += spacing;
    }
}

static void draw_help(bool course, bool voyage, bool minimap, bool deathmatch, bool race,
    bool networked, bool plugin, bool work)
{
    int width = GetScreenWidth(), height = GetScreenHeight();
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    draw_help_canvas(
        &canvas, width, height, course, voyage, minimap, deathmatch, race, networked, plugin, work);
}

static Rectangle replay_timeline(int width)
{
    return (Rectangle) { 16, 160, fminf(416, width - 32), 12 };
}

static void course_runs_hud_canvas(BoatUiCanvas *canvas, const BoatReplayRuns *runs,
    const BoatViewState *view, const BoatViewState *ghost, int width)
{
    if (!canvas || !runs || !view)
        return;
    BoatColor cyan = { 90, 240, 255, 255 };
    BoatColor white = { 245, 245, 245, 255 };
    BoatColor light_gray = { 200, 200, 200, 255 };
    char buf[96];
    boat_ui_canvas_fill_rect_i(canvas, 8, 72, width > 460 ? 440 : width - 16,
        runs->playing ? 120 : 84, (BoatColor) { 14, 23, 32, 245 });
    if (runs->best.complete) {
        snprintf(buf, sizeof(buf), "BEST %.2fs", runs->best.splits[BOAT_COURSE_GATES - 1]);
        boat_ui_canvas_text(canvas, buf, 16, 76, 16, cyan);
    }
    if (!runs->playing && runs->opponent.complete && view->course.next_gate > 1) {
        int gate = view->course.next_gate - 1;
        snprintf(buf, sizeof(buf), "Split %+.2fs",
            view->course.splits[gate] - runs->opponent.splits[gate]);
        boat_ui_canvas_text(canvas, buf, 16, 96, 16, white);
    }
    if (runs->playing) {
        double duration = runs->playing->splits[BOAT_COURSE_GATES - 1];
        snprintf(buf, sizeof(buf), "REPLAY %s %.2gx  %.2f / %.2fs", runs->paused ? "PAUSED" : "",
            boat_replay_speed(runs), runs->replay_time, duration);
        boat_ui_canvas_text(canvas, buf, 16, 116, 16, cyan);
        Rectangle bar = replay_timeline(width);
        boat_ui_canvas_fill_rect(canvas, (BoatRect) { bar.x, bar.y, bar.width, bar.height },
            (BoatColor) { 40, 58, 68, 255 });
        float playhead = bar.x + bar.width * (float)(runs->replay_time / duration);
        boat_ui_canvas_fill_rect(canvas, (BoatRect) { bar.x, bar.y, playhead - bar.x, bar.height },
            (BoatColor) { 46, 130, 146, 255 });
        for (int i = 0; i < BOAT_COURSE_GATES; ++i) {
            int x = (int)(bar.x + bar.width * (float)(runs->playing->splits[i] / duration));
            boat_ui_canvas_draw_line_i(
                canvas, x, (int)bar.y - 2, x, (int)(bar.y + bar.height), light_gray);
            if (i == 0)
                snprintf(buf, sizeof(buf), "S");
            else if (i == BOAT_COURSE_GATES - 1)
                snprintf(buf, sizeof(buf), "F");
            else
                snprintf(buf, sizeof(buf), "%d", i);
            boat_ui_canvas_text(canvas, buf, x - 3, (int)(bar.y + bar.height + 3), 10, light_gray);
        }
        boat_ui_canvas_fill_circle(
            canvas, (BoatVec2) { playhead, bar.y + bar.height / 2.0f }, 3.0f, cyan);
    } else {
        if (runs->notice)
            boat_ui_canvas_text(canvas, runs->notice, 16, 138, 12, white);
    }
    if (ghost && width >= 368) {
        int left = width - 128;
        int x = left + 60 + (int)fmaxf(-54, fminf(54, ghost->boat.position.x));
        int y = 38 + (int)fmaxf(0, fminf(112, ghost->boat.position.y + 60));
        boat_ui_canvas_stroke_circle(canvas, (BoatVec2) { (float)x, (float)y }, 4.0f, cyan);
    }
}

#ifdef PROTEUS_BOAT_NET
static WakeRoom wake_room; // Outlives a session so the title can show why it ended.
#if !defined(__EMSCRIPTEN__)
static NetHost net_host; // The room this session started with --host, if any.
#endif
#endif

// The steering mode a session ended in, so the title remembers changes made in game.
static bool study_mouse_steering;
static bool study_no_audio;
// The latest session launch's diagnostic, for the title's message line.
static char study_failure[192];

// One session with explicit options. Uses the title's window when one is open and then leaves it
// open; the Escape menu's last row ends the session.
static bool console_save(
    void *context, const WakePlugin *plugin, const char *directory, char *message, size_t capacity)
{
    (void)context;
#if defined(__EMSCRIPTEN__)
    (void)directory;
    WakePlugin *mutable_plugin = (WakePlugin *)plugin;
    if (!plugin->authoring && !wake_plugin_promote(mutable_plugin)) {
        snprintf(message, capacity, "cannot export this package");
        return false;
    }
    const char *manifest = NULL, *source = NULL, *asset = NULL;
    size_t manifest_size = wake_plugin_manifest(plugin, &manifest);
    size_t source_size = wake_plugin_source(plugin, &source);
    size_t asset_size = wake_plugin_asset(plugin, &asset);
    if (!manifest_size || !source_size
        || !wake_web_plugin_export((const unsigned char *)manifest, (unsigned)manifest_size,
            (const unsigned char *)source, (unsigned)source_size, (const unsigned char *)asset,
            (unsigned)asset_size)) {
        snprintf(message, capacity, "the browser export is unavailable");
        return false;
    }
    snprintf(message, capacity, "EXPORTED voyage.wake-plugin.json");
    return true;
#else
    return wake_plugin_save(plugin, directory, message, capacity);
#endif
}

// The `/work` console requests of a working-harbour run: developer review tools that used to be
// command-line options. They act on the running session between frames.
typedef struct {
    WakeWork *work;
    BoatSession *session;
    WakeLightingReview *review;
    WaterfrontGpuScene *scene; // NULL for the CPU renderer.
} WorkRequests;

static bool work_request(
    void *context, const char *name, const char *argument, char *message, size_t capacity)
{
    WorkRequests *r = context;
    if (!strcmp(name, "pose")) {
        if (strcmp(argument, "swing") && strcmp(argument, "deck") && strcmp(argument, "approach")) {
            snprintf(message, capacity, "pose is swing, deck or approach");
            return false;
        }
        if (!wake_work_review_pose(r->work, r->session, argument, GetTime())) {
            snprintf(message, capacity, "the %s pose is not reachable from here", argument);
            return false;
        }
        snprintf(message, capacity, "POSED %s", argument);
        return true;
    }
    if (!strcmp(name, "clock-report")) {
        if (!strcmp(argument, "stop")) {
            if (!r->review->state) {
                snprintf(message, capacity, "no clock report is running");
                return false;
            }
            bool ok = wake_lighting_review_end(r->review);
            snprintf(message, capacity, ok ? "CLOCK REPORT WRITTEN" : "the report was not written");
            return ok;
        }
        if (!*argument) {
            snprintf(message, capacity, "usage: clock-report FILE|stop");
            return false;
        }
        if (r->review->state) {
            snprintf(message, capacity, "a clock report is running; clock-report stop first");
            return false;
        }
        if (!wake_lighting_review_begin(r->review, argument, r->scene)) {
            snprintf(message, capacity, "cannot start the report (native builds only)");
            return false;
        }
        snprintf(message, capacity, "CLOCK REPORT RUNNING; clock-report stop writes it");
        return true;
    }
    snprintf(message, capacity, "unknown request %s", name);
    return false;
}

// The personal best of the session's course, from DATA_DIR or the default data directory.
static void select_course_best(BoatSession *session, const char *data_dir, bool waves)
{
    char directory[1800];
    session->runs.best_path[0] = 0;
    if (!data_dir && !boat_replay_data_directory(directory, sizeof(directory))) {
        boat_replay_destroy(&session->runs.best);
        return;
    }
    if (!boat_replay_runs_select_best(&session->runs, data_dir ? data_dir : directory, waves,
            boat_course_digest(session->course_definition)))
        fprintf(stderr, "%s: %s\n", session->runs.notice, session->runs.best_path);
}

typedef struct {
    BoatCapture *capture;
    WakeLightingReview *lighting;
} PerformanceQueryContext;

static void performance_query_complete(void *context, unsigned long long frame, double milliseconds)
{
    PerformanceQueryContext *query = context;
    if (query->lighting)
        wake_lighting_review_gpu(query->lighting, frame, milliseconds);
    BoatCaptureSample *sample = boat_capture_sample(query->capture, frame);
    if (!sample)
        return; // The sample left the rolling window before its query completed.
    sample->gpu_ms = (float)milliseconds;
    sample->has_gpu = true;
    sample->gpu_pending = false;
}

// Snapshot the retained samples before writing, and never wait for a pending GPU query: the
// export itself is outside the measured window and cannot become the hitch it describes.
static bool export_performance(BoatCapture *capture, const WakePerformanceInfo *info,
    const char *destination, char *notice, size_t notice_size)
{
    char written[4096], error[512];
    bool ok = wake_performance_export(
        capture, info, destination, written, sizeof(written), error, sizeof(error));
    if (ok)
        snprintf(notice, notice_size, "Performance report: %s (F4 again for another)", written);
    else
        snprintf(notice, notice_size, "Performance report failed: %s", error);
    return ok;
}

// Graphics review (Batch B): F8 steps back through the water layers on the GPU renderer.
static const char *const water_layer_names[] = { "WATER: ALL", "WATER: NO FAR LIFE",
    "WATER: G3 ONLY", "WATER: STAMP ONLY", "WATER: ANALYTIC WAKES" };
#define WATER_LAYERS (int)(sizeof(water_layer_names) / sizeof(*water_layer_names))

static void apply_water_layer(BoatGpu *gpu, int layer)
{
    waterfront_gpu_scene_set_far_water_enabled(&gpu->scene, layer < 1);
    waterfront_gpu_scene_set_water_atlas_enabled(&gpu->scene, layer < 2);
    waterfront_gpu_scene_set_scene_depth_enabled(&gpu->scene, layer < 2);
    waterfront_gpu_scene_set_water_history_enabled(&gpu->scene, layer < 3);
    waterfront_gpu_scene_set_wake_stamp_enabled(&gpu->scene, layer < 4);
}

// The performance capture's preset: default, gpu-aa, high (with HDR), high-ldr or hdr.
static const char *presentation_preset(bool aa, BoatResolution resolution, const BoatGpu *gpu)
{
    bool hdr = boat_gpu_hdr_active(gpu);
    if (aa)
        return "gpu-aa";
    if (resolution == BOAT_RESOLUTION_2X)
        return hdr ? "2x" : "2x-ldr";
    if (resolution == BOAT_RESOLUTION_HIGH)
        return hdr ? "high" : "high-ldr";
    return hdr ? "hdr" : "default";
}

static bool supports_nordic(const BoatWorldDefinition *location)
{
    return location->id == BOAT_LOCATION_BASIN || location->id == BOAT_LOCATION_OUTER;
}

// Size the GPU scene and its reflection for LAYOUT; failure keeps the previous targets.
static bool apply_screen_layout(
    BoatGpu *gpu, BoatScreenLayout layout, bool nordic_harbour, int reflections)
{
    // Resolve the skyline at least once per desktop logical pixel, even under SSAA.
    if (nordic_harbour && layout.scene_scale == 1) {
        layout.reflection_width = 320;
        layout.reflection_height = 200;
    }
    if (gpu->scene.nordic_ripples.id) {
        if (reflections == 1) {
            layout.reflection_width /= 2;
            layout.reflection_height /= 2;
        } else if (reflections == 2) {
            layout.reflection_width = layout.scene_width;
            layout.reflection_height = layout.scene_height;
        }
    }
    return boat_gpu_resize(gpu, layout.scene_width, layout.scene_height)
        && waterfront_gpu_scene_set_reflection_size(
            &gpu->scene, layout.reflection_width, layout.reflection_height);
}

#ifdef PROTEUS_BOAT_NET
// L1b: the plugin's local authority. The host commits revisions and asks for inspections through
// these; the authority resolves revisions in the host's table.
typedef struct {
    WakeLocal *local;
    ObjectStudy *objects;
} LocalAuthority;

static bool local_commit(void *context, BoatSession *session, const BoatPluginRevision *revision,
    BoatPluginChange change, bool moved)
{
    LocalAuthority *a = context;
    return wake_local_commit(a->local, session, a->objects, revision, change, moved);
}

static bool local_cancel(void *context, BoatSession *session, unsigned revision)
{
    LocalAuthority *a = context;
    return wake_local_cancel(a->local, session, revision);
}

static bool local_inspect(void *context)
{
    LocalAuthority *a = context;
    return wake_local_inspect(a->local);
}

static const BoatPluginRevision *local_revision(void *context, unsigned number)
{
    return wake_plugin_revision(context, number);
}

// Before an open or restart: the plugin's active voyage revision runs on the authority as the
// generation the host has reached.
static void local_plugin(WakeLocal *local, const WakePlugin *plugin, bool active)
{
    local->revision = active && plugin->host.depth && plugin->host.kind == BOAT_PLUGIN_KIND_VOYAGE
        ? boat_plugin_host_active(&plugin->host)
        : NULL;
    local->generation = plugin->run.generation;
    local->resolve = active ? local_revision : NULL;
    local->resolve_context = (void *)plugin;
}

// After a local frame: the authority's objective and inspection as the client received them.
static void local_view(WakePluginAuthority *authority, const WakeLocal *local)
{
    authority->view = local->objective;
    size_t size;
    uint64_t count;
    authority->inspection = boat_local_inspection(&local->local, &size, &count);
    authority->inspection_size = size;
    authority->inspections = count;
}
#endif

#ifdef PROTEUS_BOAT_NET
static BoatInput idle_demo_input(void *context, const Boat *boat, uint64_t tick)
{
    (void)context;
    (void)boat;
    (void)tick;
    return (BoatInput) { 0 };
}

static void sync_room_music(WakeMusic *music, BoatMusicCatalog *catalog, const WakeRoom *net,
    BoatPluginMusic **room_music, uint32_t *last_revision, uint64_t *last_digest)
{
    if (!net)
        return;
    uint32_t revision = boat_net_client_revision(&net->client);
    uint64_t digest = net->client.room_digest;
    if (*last_revision == revision && *last_digest == digest)
        return;
    *last_revision = revision;
    *last_digest = digest;
    const BoatRoomDefinition *room = boat_net_client_room(&net->client);
    BoatPluginMusic *next = NULL;
    if (room && room->music.present) {
        BoatMusicCatalogResolution res = boat_music_catalog_resolve(catalog, &room->music);
        if (res.status == BOAT_MUSIC_CATALOG_RESOLVED && res.music) {
            next = res.music;
            TraceLog(LOG_INFO, "Room music resolved: %s (%s)", room->music.package_id,
                room->music.cue_id);
        } else {
            TraceLog(LOG_WARNING,
                "Room music %s (%s) unavailable (%s): %s; falling back to default soundtrack",
                room->music.package_id, room->music.cue_id,
                boat_music_catalog_status_name(res.status), res.detail);
        }
    }
    wake_music_set_room_music(music, next);
    boat_plugin_music_release(*room_music);
    *room_music = next;
}
#endif

// The worlds the game offers beside its built-in places.
static WakeWorlds *registry(void)
{
    char assets[4096];
    return wake_worlds(boat_asset_path(assets, sizeof(assets), "") ? assets : "");
}

// Load the world of a pack: registry entry ID, or FILE as named. Loading blocks, so it is announced
// before: in the title's window, or on stderr when the session has not opened one yet. False with
// study_failure set and nothing loaded.
static bool enter_world(const char *id, const char *file, const char *terrain)
{
    char path[4096];
    WakeWorld named = wake_world_file(), *world = &named;
    if (id) {
        WakeWorlds *worlds = registry();
        world = wake_worlds_find(worlds, id);
        if (!world || !world->offered || !wake_worlds_path(worlds, world, path, sizeof(path))) {
            if (world)
                snprintf(study_failure, sizeof(study_failure), "World %s is not offered: %s.", id,
                    world->refusal);
            else
                snprintf(study_failure, sizeof(study_failure), "No world called \"%s\".", id);
            fprintf(stderr, "%s\n", study_failure);
            return false;
        }
    }
    if (IsWindowReady() && boat_ui_load())
        draw_loading(TextFormat("LOADING %s", world->title));
    else
        fprintf(stderr, "Loading world %s.\n", file ? file : id);
    if (wake_world_enter(world, file ? file : path, terrain, study_failure, sizeof(study_failure)))
        return true;
    fprintf(stderr, "%s\n", study_failure);
    if (IsWindowReady())
        boat_ui_unload();
    return false;
}

// Load a pack world's dedicated adaptive music package when one is configured (e.g. Fjords for
// Lofoten). Returns a retained BoatPluginMusic* for the caller to release, or NULL on absence or
// failure (missing music never blocks entering a world).
static BoatPluginMusic *load_world_music(const char *world_id, const char *world_file)
{
#if defined(__EMSCRIPTEN__)
    (void)world_id;
    (void)world_file;
    return NULL;
#else
    const char *dir = wake_world_music_package(world_id, world_file);
    if (!dir)
        return NULL;
    BoatPluginFiles *files = malloc(sizeof(*files));
    BoatMusicPackage *pkg = calloc(1, sizeof(*pkg));
    if (!files || !pkg) {
        free(pkg);
        free(files);
        return NULL;
    }
    BoatPluginManifest manifest = { 0 };
    BoatPluginDiagnostic diag = { 0 };
    BoatPluginStatus status = boat_plugin_read(dir, NULL, files, &diag);
    if (status == BOAT_PLUGIN_OK)
        status = boat_plugin_parse_manifest(
            files->manifest, files->manifest_size, NULL, &manifest, &diag);
    if (status == BOAT_PLUGIN_OK && manifest.music_define) {
        BoatPluginBundle bundle = boat_plugin_bundle(files);
        status = boat_music_package_decode_manifest(
            &manifest, &bundle, files->asset, files->asset_size, pkg, &diag);
    } else if (status == BOAT_PLUGIN_OK) {
        status = BOAT_PLUGIN_MANIFEST;
    }
    BoatPluginMusic *loaded = NULL;
    if (status == BOAT_PLUGIN_OK)
        loaded = boat_plugin_music_create(pkg, files->asset, files->asset_size);
    if (loaded)
        TraceLog(LOG_INFO, "World music loaded: %s (%s) from %s", loaded->package.id,
            loaded->package.cue, dir);
    else
        TraceLog(LOG_WARNING, "World music %s unavailable: %s", dir,
            diag.message[0] ? diag.message : boat_plugin_status_name(status));
    free(pkg);
    free(files);
    return loaded;
#endif
}

static int study(int argc, char **argv)
{
#ifndef __EMSCRIPTEN__
    WakeHarbour harbour = { .config = saltvik_defaults() };
#endif
    study_failure[0] = 0;
    WakeLightingReview lighting_review = { 0 };
    // Read by cleanup:, which early exits reach before the capture setup below.
    BoatGpuTimer performance_timer = { 0 };
    const char *screenshot = NULL;
    unsigned int skin = BOAT_SKIN_SWEDEN;
    unsigned soundtrack = BOAT_MUSIC_LITTLE_BOAT;
    bool skin_set = false;
    const char *replay_path = NULL, *ghost_path = NULL, *data_dir = NULL, *export_path = NULL;
    float time = 0;
    BoatCamera camera_settings = BOAT_CAMERA_DEFAULT;
    bool camera_distance_set = false, camera_height_set = false;
    bool time_set = false, demo = false, demo_idle = false, mouse_steering = false;
    const BoatWorldDefinition *location = boat_location(BOAT_LOCATION_BASIN);
    bool course = false, waves = false;
    bool current = false, crossing_wake = false, player_wake = true;
    bool player_wake_set = false;
    bool wake_objects = false, object_crossing = false, object_tuning = false;
    unsigned object_life = BOAT_OBJECT_LIFE_TICKS;
    float object_height = BOAT_OBJECT_DEFAULT_HEIGHT;
    BoatNordic nordic = { 0 };
    enum { WATER_AUTO, WATER_CLASSIC, WATER_NORDIC } water_style = WATER_AUTO;
    bool gpu_enabled = true, sdl_enabled = false, gpu_aa = false, far_detail = true;
    BoatResolution resolution = BOAT_RESOLUTION_LOW;
    int hud_scale = 1; // High resolution draws the HUD on a finer grid so it takes less room.
    int hdr_option = -1; // --hdr; unset follows the resolution.
    float daylight_phase = WATERFRONT_DAYLIGHT_DAY;
    float lighting_hour = 0;
    bool lighting_hour_set = false;
    bool daylight_set = false;
    int time_speed_index = BOAT_TIME_NORMAL; // Solo live play; --time-scale sets its start.
    bool time_scale_set = false;
    double clock_seconds = 0; // Solo world clock at the start; --clock.
    bool clock_set = false;
    bool profiler_visible = false;
    const char *performance_report = NULL;
    bool performance_capture = true;
    BoatFps fps = BOAT_FPS_SYNC;
    bool verbose = false;
    int frame_limit = 0;
    const char *frame_capture = NULL; // Saved from the window at the last of --frames.
    const char *connect_to = NULL, *net_name = "player", *net_token = "";
    bool networked = false; // Joined a room with --connect (native builds only).
    const char *host_mode = NULL; // --host: the room this session starts and joins.
    bool location_set = false;
    const char *world_id = NULL, *world_file = NULL, *terrain = NULL;
    bool start_set = false;
    Vector3 start = { 0 }; // --start: simulation X, Z and heading in degrees.
    const char *start_name = NULL; // --start NAME: a generated world's named start instead.
    long host_port = 0; // --port: the hosted room's UDP port.
    const char *plugin_path = NULL; // --plugin: the solo voyage's Lua package.
    const char *package_id = NULL; // --package: a bundled catalog entry in runtime mode.
    const char *bridge_path = NULL; // --plugin-bridge: the live tool bridge's mailbox.
    bool work_mode = false; // The package has work sites: the working-harbour session (SV1f).
    const char *save_path = NULL; // --save: the work session's file (default: the data directory).
    bool fresh_work = false, save_now = false; // --new ignores a save; --save-now (tests).
#ifdef PROTEUS_BOAT_NET
    WakeRoom *net = NULL;
#endif
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0) {
            usage();
            return 0;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else if (strcmp(argv[i], "--soundtrack") == 0 && i + 1 < argc) {
            if (!boat_music_parse(argv[++i], &soundtrack))
                goto invalid;
        } else if (strcmp(argv[i], "--skin") == 0 && i + 1 < argc) {
            if (!boat_skin_parse(argv[++i], &skin))
                goto invalid;
            skin_set = true;
        } else if (strcmp(argv[i], "--location") == 0 && i + 1 < argc) {
            location = boat_location_find(argv[++i]);
            if (!location && !strcmp(argv[i], "river")) {
                fprintf(
                    stderr, "The river location is retired; --location outer holds its water.\n");
                return 1;
            }
            if (!location)
                goto invalid;
            location_set = true;
#ifndef __EMSCRIPTEN__
        } else if (!strcmp(argv[i], "--harbour-inspect")) {
            harbour.inspect = true;
        } else if (!strncmp(argv[i], "--harbour-", 10)) {
            if (i + 1 >= argc || !wake_harbour_option(&harbour, argv[i], argv[i + 1])) {
                fprintf(stderr, "Invalid harbour option or value for %s.\n", argv[i]);
                return 1;
            }
            ++i;
#endif
        } else if (strcmp(argv[i], "--world") == 0 && i + 1 < argc) {
            world_id = argv[++i];
        } else if (strcmp(argv[i], "--world-pack") == 0 && i + 1 < argc) {
            world_file = argv[++i];
        } else if (strcmp(argv[i], "--terrain-patch") == 0 && i + 1 < argc) {
            terrain = argv[++i];
        } else if (strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            const char *name = argv[++i];
            if (strcmp(name, "gpu") == 0) {
                gpu_enabled = true;
                sdl_enabled = false;
            } else if (strcmp(name, "cpu") == 0) {
                gpu_enabled = false;
                sdl_enabled = false;
#if !defined(__EMSCRIPTEN__)
            } else if (strcmp(name, "sdl") == 0) {
                gpu_enabled = true;
                sdl_enabled = true;
#endif
            } else
                goto invalid;
        } else if (strcmp(argv[i], "--gpu") == 0) {
            gpu_enabled = true;
            sdl_enabled = false;
        } else if (strcmp(argv[i], "--gpu-aa") == 0) {
            gpu_aa = true;
        } else if (strcmp(argv[i], "--no-hdr") == 0) {
            hdr_option = 0;
        } else if (!strncmp(argv[i], "--nordic-", 9) && i + 1 < argc) {
            if (!boat_nordic_parse(&nordic, argv[i], argv[i + 1]))
                goto invalid;
            ++i;
        } else if (strcmp(argv[i], "--water-style") == 0 && i + 1 < argc) {
            const char *style = argv[++i];
            if (!strcmp(style, "default") || !strcmp(style, "classic"))
                water_style = WATER_CLASSIC;
            else if (!strcmp(style, "nordic"))
                water_style = WATER_NORDIC;
            else
                goto invalid;
        } else if (strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            if (!boat_resolution_parse(argv[++i], &resolution))
                goto invalid;
        } else if (strcmp(argv[i], "--hdr") == 0 && i + 1 < argc) {
            const char *value = argv[++i];
            if (strcmp(value, "on") && strcmp(value, "off"))
                goto invalid;
            hdr_option = !strcmp(value, "on");
        } else if (strcmp(argv[i], "--daylight") == 0 && i + 1 < argc) {
            if (!waterfront_daylight_parse(argv[++i], &daylight_phase))
                goto invalid;
            daylight_set = true;
        } else if (strcmp(argv[i], "--lighting-hour") == 0 && i + 1 < argc) {
            if (!waterfront_hour_parse(argv[++i], &lighting_hour))
                goto invalid;
            lighting_hour_set = true;
        } else if (strcmp(argv[i], "--no-far-detail") == 0) {
            far_detail = false;
        } else if (strcmp(argv[i], "--profiler") == 0) {
            profiler_visible = true;
        } else if (strcmp(argv[i], "--performance-report") == 0 && i + 1 < argc) {
            performance_report = argv[++i];
            if (!*performance_report)
                goto invalid;
        } else if (strcmp(argv[i], "--no-performance-capture") == 0) {
            performance_capture = false;
        } else if (strcmp(argv[i], "--no-vsync") == 0) {
            fps = BOAT_FPS_60;
        } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
            if (!boat_fps_parse(argv[++i], &fps))
                goto invalid;
        } else if (study_option(argv[i])) {
            fprintf(stderr,
                "%s is a developer study: run it with wake_study, built beside wake_velocity "
                "(./build/wake_study %s).\n",
                argv[i], argv[i]);
            return 1;
        } else if (strcmp(argv[i], "--wake-objects") == 0) {
            wake_objects = true;
        } else if (strcmp(argv[i], "--wake-objects-crossing") == 0) {
            wake_objects = object_crossing = true;
        } else if (strcmp(argv[i], "--wake-life-ticks") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            long parsed = strtol(value, &end, 10);
            if (end == value || *end || parsed < 240 || parsed > BOAT_OBJECT_LIFE_TICKS)
                goto invalid;
            object_life = (unsigned)parsed;
            object_tuning = true;
        } else if (strcmp(argv[i], "--wake-height") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            float parsed = strtof(value, &end);
            if (end == value || *end || !isfinite(parsed) || parsed < .1f || parsed > 3)
                goto invalid;
            object_height = parsed;
            object_tuning = true;
        } else if (strcmp(argv[i], "--player-wake") == 0) {
            player_wake = true;
            player_wake_set = true;
        } else if (strcmp(argv[i], "--no-player-wake") == 0) {
            player_wake = false;
            player_wake_set = true;
        } else if (strcmp(argv[i], "--current") == 0) {
            current = true;
        } else if (strcmp(argv[i], "--crossing-wake") == 0) {
            crossing_wake = true;
        } else if (strcmp(argv[i], "--waves") == 0) {
            waves = true;
        } else if (strcmp(argv[i], "--replay") == 0 && i + 1 < argc) {
            replay_path = argv[++i];
            course = true;
        } else if (strcmp(argv[i], "--ghost") == 0 && i + 1 < argc) {
            ghost_path = argv[++i];
            course = true;
        } else if (strcmp(argv[i], "--save-run") == 0 && i + 1 < argc) {
            export_path = argv[++i];
        } else if (strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (strcmp(argv[i], "--course") == 0) {
            course = true;
        } else if (strcmp(argv[i], "--mouse-steering") == 0) {
            mouse_steering = true;
        } else if (strcmp(argv[i], "--start") == 0 && i + 1 < argc) {
            const char *argument = argv[++i];
            if (strchr(argument, ',')) {
                float values[3] = { 0 };
                int count = sscanf(argument, "%f,%f,%f", &values[0], &values[1], &values[2]);
                if (count < 2 || !isfinite(values[0]) || !isfinite(values[1])
                    || !isfinite(values[2]))
                    goto invalid;
                start = (Vector3) { values[0], values[1], values[2] };
            } else {
                start_name = argument; // A generated world's named start.
            }
            start_set = true;
        } else if (strcmp(argv[i], "--plugin") == 0 && i + 1 < argc) {
            plugin_path = argv[++i];
        } else if (strcmp(argv[i], "--package") == 0 && i + 1 < argc) {
            package_id = argv[++i];
        } else if (strcmp(argv[i], "--plugin-bridge") == 0 && i + 1 < argc) {
            bridge_path = argv[++i];
        } else if (strcmp(argv[i], "--save") == 0 && i + 1 < argc) {
            save_path = argv[++i];
        } else if (strcmp(argv[i], "--new") == 0) {
            fresh_work = true;
        } else if (strcmp(argv[i], "--save-now") == 0) {
            save_now = true;
        } else if (strcmp(argv[i], "--demo") == 0) {
            demo = true;
        } else if (strcmp(argv[i], "--demo-idle") == 0) {
            demo_idle = true;
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
        } else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            time = strtof(value, &end);
            if (end == value || *end || !isfinite(time) || time < 0 || time > 900)
                goto invalid;
            time_set = true;
        } else if (strcmp(argv[i], "--time-scale") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            double parsed = strtod(value, &end);
            if (end == value || *end || !isfinite(parsed))
                goto invalid;
            int matched = -1;
            for (int index = 0; index <= BOAT_TIME_MAX_INDEX; ++index)
                if (parsed == (double)boat_time_rate(index))
                    matched = index;
            if (matched < 0)
                goto invalid;
            time_speed_index = matched;
            time_scale_set = true;
        } else if (strcmp(argv[i], "--clock") == 0 && i + 1 < argc) {
            if (!parse_clock_seconds(argv[++i], &clock_seconds))
                goto invalid;
            clock_set = true;
        } else if (strcmp(argv[i], "--fixed-fov") == 0) {
            camera_settings.fixed_fov = true;
        } else if ((strcmp(argv[i], "--camera-distance") == 0
                       || strcmp(argv[i], "--camera-height") == 0)
            && i + 1 < argc) {
            bool distance = strcmp(argv[i], "--camera-distance") == 0;
            char *end;
            const char *value = argv[++i];
            float parsed = strtof(value, &end);
            if (end == value || *end || !isfinite(parsed) || parsed < (distance ? 8 : 4)
                || parsed > (distance ? 48 : 36))
                goto invalid;
            if (distance) {
                camera_settings.distance = parsed;
                camera_distance_set = true;
            } else {
                camera_settings.height = parsed;
                camera_height_set = true;
            }
        } else if (strcmp(argv[i], "--connect") == 0 && i + 1 < argc) {
            connect_to = argv[++i];
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            host_port = strtol(value, &end, 10);
            if (end == value || *end || host_port < 1 || host_port > 65535)
                goto invalid;
        } else if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host_mode = argv[++i];
            if (strcmp(host_mode, "free") != 0 && strcmp(host_mode, "deathmatch") != 0
                && strcmp(host_mode, "race") != 0 && strcmp(host_mode, "hunt") != 0)
                goto invalid;
        } else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            net_name = argv[++i];
        } else if (strcmp(argv[i], "--token") == 0 && i + 1 < argc) {
            net_token = argv[++i];
        } else if (strcmp(argv[i], "--frame-capture") == 0 && i + 1 < argc) {
            frame_capture = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            long count = strtol(value, &end, 10);
            if (end == value || *end || count <= 0 || count > 10000000)
                goto invalid;
            frame_limit = (int)count;
        } else {
            goto invalid;
        }
    }
#ifndef __EMSCRIPTEN__
    if ((harbour.options || harbour.inspect)
        && (!world_id || strcmp(world_id, "lofoten") || (!harbour.trace && !harbour.inspect))) {
        fprintf(stderr, "Use --world lofoten with --harbour-trace SECONDS or --harbour-inspect.\n");
        return 1;
    }
    if (harbour.trace) {
        // Only the world pair and harbour pairs are meaningful here. main removes --no-audio.
        if (harbour.inspect || (unsigned)argc != 3 + 2 * harbour.options) {
            fprintf(stderr, "--harbour-trace takes only --world lofoten and harbour settings.\n");
            return 1;
        }
        SetTraceLogLevel(LOG_NONE);
        if (!enter_world(world_id, NULL, NULL))
            return 1;
        // The trace option itself does not change the default itinerary.
        if (harbour.options > 1 && !wake_world_saltvik(harbour.config)) {
            fprintf(stderr, "Harbour trace requires a compatible Saltvik service.\n");
            wake_world_leave();
            return 1;
        }
        bool ok = wake_harbour_trace(&harbour, &wake_world()->life);
        return wake_world_leave() && ok ? 0 : 1;
    }
#endif
    // A pack world is free boating in its own water: every other mode names its reason.
    const bool pack_world = world_id || world_file;
    if (terrain && !pack_world) {
        fprintf(stderr, "--terrain-patch requires --world or --world-pack.\n");
        return 1;
    }
    if (world_id && world_file) {
        fprintf(stderr, "--world names a registered world; it cannot take --world-pack.\n");
        goto invalid;
    }
    if (pack_world) {
        const char *refusal = wake_world_refusal(&(WakeWorldModes) { .location = location_set,
            .room = connect_to || host_mode || host_port,
            .course = course,
            .recording = data_dir || export_path,
            .plugin = plugin_path || bridge_path,
            .package = package_id,
            .work = save_path || fresh_work || save_now,
            .study = player_wake_set || object_crossing });
        if (refusal) {
            fprintf(stderr, "%s\n", refusal);
            return 1;
        }
        // What the options below are checked against, until the pack replaces it.
        location = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    }
    // A working harbour is a package like any other: a free package with work sites, named by
    // --plugin DIR or --package ID, runs the work session.
    if (plugin_path && package_id) {
        fprintf(stderr, "--plugin is the file-based authoring path; it cannot take --package.\n");
        goto invalid;
    }
    work_mode = plugin_path ? wake_work_probe_directory(plugin_path)
                            : package_id && wake_work_probe_catalog(package_id);
    if ((time_set && !screenshot && !save_now) || (screenshot && frame_limit))
        goto invalid;
    if (demo_idle
        && (!(screenshot || demo) || connect_to || host_mode || work_mode || replay_path
            || ghost_path || course || object_crossing)) {
        fprintf(stderr, "--demo-idle needs a solo free/voyage --demo or --screenshot.\n");
        goto invalid;
    }
    if (clock_set && (connect_to || host_mode)) {
        fprintf(stderr, "--clock is for solo live play; a room keeps its own time.\n");
        goto invalid;
    }
    if (time_scale_set && (connect_to || host_mode)) {
        fprintf(stderr, "--time-scale is for solo live play; a room keeps its own time.\n");
        goto invalid;
    }
#if defined(PROTEUS_BOAT_NET) && !defined(__EMSCRIPTEN__)
    NetHostOptions host_options = { 0 };
    char host_endpoint[32];
#endif
    if (host_mode && !boat_net_room_location(location->id)) {
        fprintf(stderr, "%s is solo-only; it cannot be hosted.\n", location->name);
        return 1;
    }
    if (host_mode) {
#if defined(PROTEUS_BOAT_NET) && !defined(__EMSCRIPTEN__)
        if (connect_to || net_token[0]) {
            fprintf(stderr, "--host joins its own room; it cannot take --connect or --token.\n");
            goto invalid;
        }
        bool fixed = !strcmp(host_mode, "race") || !strcmp(host_mode, "hunt");
        if (fixed && location_set && location->id != BOAT_LOCATION_OUTER) {
            fprintf(stderr, "--host %s runs on the outer location.\n", host_mode);
            goto invalid;
        }
        // The room's water: what follows joins it like --connect.
        host_options = (NetHostOptions) { .mode = host_mode,
            .location = location->name,
            .waves = waves,
            .port = (uint16_t)(host_port ? host_port : BOAT_NET_PORT) };
        snprintf(host_endpoint, sizeof(host_endpoint), "127.0.0.1:%u", (unsigned)host_options.port);
        connect_to = host_endpoint;
        location = boat_location(BOAT_LOCATION_BASIN);
        waves = false;
#else
        fprintf(stderr, "--host is only available in native builds.\n");
        goto invalid;
#endif
    }
    if (host_port && !host_mode) {
        fprintf(stderr, "--port sets the room --host starts.\n");
        goto invalid;
    }
    if (!connect_to && (strcmp(net_name, "player") != 0 || net_token[0])) {
        fprintf(stderr, "--name and --token require --connect or --host.\n");
        goto invalid;
    }
    if (connect_to) {
#ifdef PROTEUS_BOAT_NET
        // Any option that the room's own settings replace.
        bool other_mode = course || ghost_path || replay_path || wake_objects || object_tuning
            || player_wake_set || current || crossing_wake || waves || demo || screenshot
            || location->id != BOAT_LOCATION_BASIN;
        if (other_mode) {
            fprintf(stderr,
                "--connect takes its water, location and wakes from the room; it cannot be "
                "combined with course, replay, wake, water, location, demo or screenshot "
                "options.\n");
            goto invalid;
        }
        if (skin_set) {
            fprintf(stderr,
                "--skin does not apply with --connect: each room slot has its own country "
                "(1 Sweden, 2 Finland, 3 Denmark, 4 Norway) on every client.\n");
            goto invalid;
        }
        if (strlen(net_name) > BOAT_NET_NAME_BYTES || strlen(net_token) > BOAT_NET_TOKEN_BYTES) {
            fprintf(stderr, "--name is at most %d and --token at most %d characters.\n",
                BOAT_NET_NAME_BYTES, BOAT_NET_TOKEN_BYTES);
            goto invalid;
        }
        player_wake = false;
        player_wake_set = true; // No local wake mode: the room's pool is drawn instead.
#else
        fprintf(stderr, "--connect is only available in native builds.\n");
        goto invalid;
#endif
    }
    if ((!course && ((data_dir && !work_mode) || export_path)) || (replay_path && ghost_path))
        goto invalid;
#if defined(__EMSCRIPTEN__)
    if (bridge_path) {
        fprintf(stderr, "--plugin-bridge is only available in native builds.\n");
        goto invalid;
    }
#endif
    if (bridge_path && (!plugin_path || screenshot)) {
        fprintf(stderr, "--plugin-bridge needs --plugin and a window (no --screenshot).\n");
        goto invalid;
    }
    if ((save_path || fresh_work || save_now) && !work_mode) {
        fprintf(stderr, "--save, --new and --save-now belong to a working-harbour package.\n");
        goto invalid;
    }
    if (save_now && (!(save_path || data_dir) || screenshot || frame_limit || demo)) {
        fprintf(stderr, "--save-now needs --save or --data-dir and no screenshot or demo.\n");
        goto invalid;
    }
    if (work_mode
        && (connect_to || host_mode || course || replay_path || ghost_path || wake_objects
            || player_wake_set || current || crossing_wake || waves || start_set || skin_set)) {
        fprintf(stderr,
            "A working-harbour package runs its own session; it cannot be combined with "
            "room, course, replay, wake, water, start or skin options.\n");
        goto invalid;
    }
    if (package_id && connect_to) {
        fprintf(stderr, "--package applies to solo sessions; rooms use their own package.\n");
        goto invalid;
    }
    if (plugin_path) {
        // Rooms carry no package revisions, and recordings pin the standard course.
        if (connect_to || course || replay_path || ghost_path) {
            fprintf(stderr,
                "--plugin is solo free boating; it cannot join or host a room or use the "
                "course, replay or ghost.\n");
            goto invalid;
        }
        const BoatWorldDefinition *named = work_mode ? wake_plugin_location_work(plugin_path)
                                                     : wake_plugin_location(plugin_path);
        if (!named)
            return 1;
        if (location_set && named != location) {
            fprintf(stderr, "--plugin %s belongs to --location %s.\n", plugin_path, named->name);
            goto invalid;
        }
        location = named;
    }
    // A bundled package names its own location, as a plugin directory does. An explicit
    // --location must agree (checked below).
    if (package_id && !plugin_path && !connect_to && !location_set) {
        const BoatPluginCatalogEntry *named = boat_plugin_catalog_find(package_id);
        const BoatWorldDefinition *found = named ? boat_location_find(named->location) : NULL;
        if (found)
            location = found;
    }
    // Every solo session starts from a build-time catalog entry. Explicit --package IDs must
    // name this location's kind. The browser builds the same catalog into the game Wasm.
    const BoatPluginCatalogEntry *catalog = NULL;
    if (!pack_world && !plugin_path && !connect_to && !(work_mode && !package_id)) {
        BoatPluginKind kind = work_mode           ? BOAT_PLUGIN_KIND_FREE
            : course                              ? BOAT_PLUGIN_KIND_COURSE
            : location->id == BOAT_LOCATION_OUTER ? BOAT_PLUGIN_KIND_VOYAGE
                                                  : BOAT_PLUGIN_KIND_FREE;
        catalog = package_id ? boat_plugin_catalog_find(package_id)
                             : boat_plugin_catalog_default(kind, location->name);
        if (!catalog) {
            fprintf(stderr,
                package_id ? "--package %s is not a bundled package.\n"
                           : "No bundled package is available for %s %s.\n",
                package_id ? package_id : boat_plugin_kind_name(kind), location->name);
            return 1;
        }
        BoatPluginKind found = boat_plugin_kind_parse(catalog->kind);
        if (strcmp(catalog->location, location->name)) {
            fprintf(
                stderr, "--package %s belongs to --location %s.\n", catalog->id, catalog->location);
            return 1;
        }
        if (found != kind) {
            fprintf(stderr, "--package %s is a %s package; this session needs %s.\n", catalog->id,
                catalog->kind, boat_plugin_kind_name(kind));
            return 1;
        }
    }
    // A full Skerry Reach day can be captured directly; other modes keep their bounded limits.
    double capture_limit = replay_path        ? BOAT_REPLAY_MAX_SECONDS
        : boat_generated_world(location->map) ? 900
                                              : 60;
    if (time > capture_limit)
        goto invalid;
    if (start_set && (!location->mapped || course || replay_path || ghost_path || connect_to)) {
        fprintf(stderr, "--start places the boat in a mapped location's free boating.\n");
        goto invalid;
    }
    if (start_name && !boat_generated_world(location->map)) {
        fprintf(stderr, "--start NAME names a start of a generated world such as archipelago.\n");
        goto invalid;
    }
    if (frame_capture && (!frame_limit || screenshot)) {
        fprintf(stderr, "--frame-capture needs --frames and no --screenshot.\n");
        goto invalid;
    }
    if (water_style == WATER_NORDIC && (!gpu_enabled || !supports_nordic(location))) {
        fprintf(stderr, "--water-style nordic needs the GPU renderer in basin or outer.\n");
        goto invalid;
    }
    if (resolution != BOAT_RESOLUTION_LOW && (!gpu_enabled || gpu_aa)) {
        fprintf(stderr, "--resolution %s needs the GPU renderer and replaces --gpu-aa.\n",
            boat_resolution_name(resolution));
        goto invalid;
    }
    if (gpu_enabled && resolution != BOAT_RESOLUTION_LOW)
        hud_scale = 2;
    bool hdr = hdr_option < 0 ? resolution != BOAT_RESOLUTION_LOW : hdr_option;
    if (hdr && (!gpu_enabled || gpu_aa)) {
        fprintf(stderr, "--hdr on needs the GPU renderer without --gpu-aa.\n");
        goto invalid;
    }
    if (course && (location->mapped || demo)) {
        fprintf(stderr, "--course requires the basin and cannot be combined with --demo.\n");
        goto invalid;
    }
    if ((current || crossing_wake) && (course || ghost_path)) {
        fprintf(stderr,
            "--current and --crossing-wake require free boating, without course/replay/ghost "
            "modes.\n");
        goto invalid;
    }
    if (player_wake_set && player_wake && (course || ghost_path)) {
        fprintf(
            stderr, "--player-wake requires free boating, without course/replay/ghost modes.\n");
        goto invalid;
    }
    // Choose the default after parsing so explicit alternatives remain independent of argument
    // order. Time trials ride the same arcade wake pool as free boating and rooms.
    if (!wake_objects && !player_wake_set && !work_mode)
        wake_objects = true;
    if ((object_tuning && !wake_objects)
        || (wake_objects
            && ((player_wake_set && player_wake)
                || (object_crossing && (location->mapped || course))))) {
        fprintf(stderr,
            "Wake objects cannot be combined with another player-wake mode; "
            "the scripted crossing boat requires basin free boating.\n");
        goto invalid;
    }
    if (wake_objects)
        player_wake = false;
#if defined(__EMSCRIPTEN__)
    fps = BOAT_FPS_SYNC; // The browser owns scheduling.
    (void)location_set;
#endif
    if (course || ghost_path)
        player_wake = false; // Courses and replays never use the legacy trail.
    BoatCamera camera_default
        = { .distance = location->camera_distance, .height = location->camera_height };
    if (skin == BOAT_SKIN_GRODAN && !connect_to) {
        // The 15 m Grodan needs the camera clear of its stern and high enough to see over it.
        camera_default.distance += 12;
        camera_default.height += 4;
    }
    camera_default.fixed_fov = camera_settings.fixed_fov;
    if (!camera_distance_set)
        camera_settings.distance = camera_default.distance;
    if (!camera_height_set)
        camera_settings.height = camera_default.height;

    SetTraceLogLevel(verbose ? LOG_INFO : LOG_WARNING);
    if (pack_world) {
        if (!enter_world(world_id, world_file, terrain))
            return 1;
        if (terrain)
            fprintf(stderr, "Terrain overlay v%u: %s\n", wake_world()->terrain_version, terrain);
        location = &wake_world()->definition;
#ifndef __EMSCRIPTEN__
        if ((harbour.options && !wake_world_saltvik(harbour.config))
            || !wake_harbour_start(&harbour, &wake_world()->life)) {
            fprintf(stderr, "Harbour inspection requires a compatible Saltvik service.\n");
            wake_world_leave();
            return 1;
        }
#endif
    }
    int width = 320, height = 200;
    BoatColor *pixels = malloc(width * height * sizeof(*pixels));
    if (!pixels) {
        wake_world_leave();
        return 1;
    }
    // Every location's physical resources: a joined room picks its own. Sessions, fleets and
    // replay views borrow them until shutdown.
    static BoatWorldResources worlds[BOAT_LOCATION_COUNT];
    // A pack world stands in for the archipelago, whose own entry stays unready.
    for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
        if (!(pack_world && i == BOAT_LOCATION_ARCHIPELAGO)
            && !boat_world_resources_init(&worlds[i], boat_location((BoatLocationId)i))) {
            fprintf(
                stderr, "Cannot prepare the %s world.\n", boat_location((BoatLocationId)i)->name);
            while (i--)
                boat_world_resources_destroy(&worlds[i]);
            wake_world_leave();
            free(pixels);
            return 1;
        }
    const BoatWorldResources *resources
        = pack_world ? &wake_world()->resources : &worlds[location->id];
    // The mapped locations' scenery packs, which every view draws (the core uses only their
    // compiled water). The browser fetches the outer pack the first time it is needed.
    char assets[4096];
    if (!boat_asset_path(assets, sizeof(assets), "") || !wake_scenery_startup(assets)) {
        const char *failed = "a map";
        for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
            if (boat_location((BoatLocationId)i)->mapped
                && !boat_scenery_of(boat_location((BoatLocationId)i)->map)) {
                failed = boat_location((BoatLocationId)i)->name;
                break;
            }
        fprintf(stderr, "Cannot load the %s scenery from %sgeometry/: %s.\n", failed, assets,
            boat_scenery_cause_text(boat_scenery_last_cause()));
        for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
            boat_world_resources_destroy(&worlds[i]);
        wake_world_leave();
        free(pixels);
        return 1;
    }
    Renderer3D renderer = { 0 };
    BoatCpuView cpu_view = { 0 }; // The GPU view owns its own water mesh and scenery.
    cpu_view.daylight = daylight_phase;
    cpu_view.hour = lighting_hour;
    cpu_view.hour_set = lighting_hour_set;
    BoatGpu gpu = { 0 };
    int water_layer = 0, review_label_frames = 0; // F8 and F9; label frames left.
    const char *review_label = NULL;
    BoatRearview mirror = { 0 };
    // Every mapped location, solo or room; hidden until N.
    BoatMinimap minimap = { 0 };
    Texture2D minimap_textures[BOAT_MINIMAP_MODES] = { 0 };
    BoatMinimapMode minimap_mode = BOAT_MINIMAP_HIDDEN;
    Texture2D texture = { 0 };
    RenderTexture2D frame_target = { 0 };
    bool window_ready = false, window_owned = false, mouse_captured = false;
    BoatAudio audio = { 0 };
    static WakeMusic wake_music;
    memset(&wake_music, 0, sizeof(wake_music));
    BoatMusicCatalog music_catalog = { 0 };
    BoatPluginMusic *room_music = NULL;
    BoatPluginMusic *world_music = NULL;
    float thrust_target = 0;
    BoatResetHold reset_hold = { 0 };
    BoatSession session;
    boat_session_init(
        &session, resources, study_water(location, waves, current, crossing_wake, player_wake));
    session.runs.ghost_visible = true;
    session.runs.export_path = export_path;
    ObjectStudy object_world = { 0 };
    ObjectStudy *objects = wake_objects ? &object_world : NULL;
    int result = 1;
    bool plugin_active = false;
    // Owns the revisions the session borrows, so it outlives the session (static, like WORLDS).
    static WakePlugin plugin;
    static WakeConsole console;
    static WakeCommand command;
    static WorkRequests work_requests;
    wake_console_init(&console);
    wake_command_init(&command, wake_console_print, wake_console_clear, console_save, &console);
    report_generated_world(location, resources);
    if (start_set || boat_generated_world(location->map)) {
        BoatLaunch launch = { .position = { start.x, start.y }, .heading = start.z * DEG2RAD };
        if (start_name) {
            const char *rejected = NULL;
            if (!boat_world_launch(resources, start_name, &launch, &rejected)) {
                snprintf(study_failure, sizeof(study_failure), "No start named \"%s\" in %s.",
                    start_name, location->name);
                fprintf(stderr, "%s\n", study_failure);
                goto cleanup;
            }
            if (rejected)
                fprintf(stderr, "Start \"%s\" is not clear water; launching from the spawn.\n",
                    rejected);
        }
        if (start_set) {
            // A generated world's reset returns here; the other locations keep the definition's.
            if (boat_generated_world(location->map)) {
                boat_session_set_launch(&session, launch.position, launch.heading);
            } else {
                session.boat.position = launch.position;
                session.boat.heading = launch.heading;
            }
        }
    }
    if (plugin_path) {
        if (!wake_plugin_open(&plugin, plugin_path, &session, wake_app_now())) {
            snprintf(study_failure, sizeof(study_failure), "%s", plugin.host.diagnostic.message);
            goto cleanup;
        }
        plugin_active = true;
    } else if (catalog) {
        if (!wake_plugin_open_catalog(&plugin, catalog, &session)) {
            snprintf(study_failure, sizeof(study_failure), "%s", plugin.host.diagnostic.message);
            goto cleanup;
        }
        plugin_active = true;
    }
    static WakeWork work;
    if (work_mode
        && !wake_work_open(&work, &session, &worlds[location->id],
            boat_plugin_host_active(&plugin.host), study_failure, sizeof(study_failure)))
        goto cleanup;
    if (work_mode) {
        // The session clock keeps running and saving; only presentation yields to an explicit
        // fixed daylight or hour option.
        work.lighting_cycle = !daylight_set && !lighting_hour_set;
        // Only interactive play reads or writes the game's data directory unasked; scripted runs
        // use a save only when told which one (--save or --data-dir).
        // A package from disk is under authoring and never touches the player's save unasked.
        bool plain = !screenshot && !demo && !frame_limit && !save_now && !plugin_path;
        wake_work_save_open(&work, &session, save_path, data_dir, plain, fresh_work);
    }
    work_requests = (WorkRequests) { &work, &session, &lighting_review, NULL };
    if (work_mode)
        wake_command_work(&command, work_request, &work_requests);
    if (save_now) {
        // Test fixture: the scripted drive, then one save and exit.
        bool ok = wake_work_script(&work, &session, (uint64_t)round(time / BOAT_TICK_SECONDS))
            && wake_work_save_now(&work);
        result = ok ? 0 : 1;
        goto cleanup;
    }
#if !defined(__EMSCRIPTEN__)
    static char stage_executable[2048];
    snprintf(stage_executable, sizeof(stage_executable), "%s%s", GetApplicationDirectory(),
        GetFileName(argv[0]));
    if (plugin_active)
        plugin.stage_executable = stage_executable;
    static WakeBridge bridge;
    if (bridge_path && !wake_bridge_open(&bridge, bridge_path, GetTime()))
        goto cleanup;
    if (bridge_path) {
        wake_bridge_commands(&bridge, &command);
        wake_plugin_hold_saves(&plugin);
    }
#endif
    // An imported course package is still a time trial: use the same start, best-run path and
    // practice latch as the bundled course.
    if (plugin_active && plugin.host.kind == BOAT_PLUGIN_KIND_COURSE)
        course = true;
    if (course && demo_idle) {
        fprintf(stderr, "--demo-idle cannot run a course package.\n");
        goto cleanup;
    }
    if (course)
        boat_session_start_course(&session);
    else if (!connect_to && skin == BOAT_SKIN_EXPLORER)
        session.handling = &boat_handling_explorer;
    else if (!connect_to && skin == BOAT_SKIN_CABIN)
        session.handling = &boat_handling_cabin;
    else if (!connect_to && skin == BOAT_SKIN_GRODAN)
        session.handling = &boat_handling_grodan;
    if (objects)
        object_study_reset(objects, &session, object_crossing, object_life, object_height);
    // A replay or ghost is recorded against one exact course; only the standard course
    // may be replayed while other course packages remain playable.
    if ((replay_path || ghost_path)
        && (!session.course_definition
            || boat_course_digest(session.course_definition) != BOAT_COURSE_STANDARD_DIGEST)) {
        fprintf(stderr, "--replay and --ghost need the standard time-trial course.\n");
        goto cleanup;
    }
    BoatReplayFlag playback_flag = { 0 }, ghost_flag = { 0 };
#ifdef PROTEUS_BOAT_NET
#if !defined(__EMSCRIPTEN__)
    if (host_mode
        && !net_host_start(
            &net_host, &host_options, wake_room.failure, sizeof(wake_room.failure))) {
        fprintf(stderr, "%s\n", wake_room.failure);
        goto cleanup;
    }
#endif
    if (connect_to) {
        if (!wake_room_connect(&wake_room, connect_to, net_name, net_token, worlds, &session))
            goto cleanup;
        net = &wake_room;
        networked = true;
        location = session.world.definition;
        waves = wake_room.client.accept.waves;
        camera_default.distance = location->camera_distance;
        camera_default.height = location->camera_height;
        if (!camera_distance_set)
            camera_settings.distance = camera_default.distance;
        if (!camera_height_set)
            camera_settings.height = camera_default.height;
    }
#endif
    if (replay_path) {
        if (!boat_replay_load(&session.runs.last, replay_path)
            || (waves && !session.runs.last.waves)) {
            fprintf(stderr, "Invalid or incompatible course replay: %s\n", replay_path);
            goto cleanup;
        }
        waves = session.runs.last.waves;
        session.world.water = study_water(location, waves, current, crossing_wake, player_wake);
    }
    if (course) {
        select_course_best(&session, data_dir, waves);
        if (ghost_path
            && (!boat_replay_load(&session.runs.reference, ghost_path)
                || session.runs.reference.waves != waves)) {
            fprintf(stderr, "Invalid or incompatible course ghost: %s\n", ghost_path);
            goto cleanup;
        }
        boat_replay_runs_reset(&session.runs);
        if (replay_path)
            boat_replay_play(&session.runs, &session.runs.last);
    }
    if (location->mapped
        && !boat_map_water(&session.world.resources->map, session.boat.position, 2.5f)) {
        fprintf(stderr, "Map spawn is not navigable.\n");
        goto cleanup;
    }
#ifdef PROTEUS_BOAT_NET
    // AR6 (L0), L6, L2, L1 and L1b: plain free boating, the time trial (bundled or a course
    // package), voyages and tours with or without an objective, and `--plugin` authoring of each,
    // live, scripted (`--demo`) or captured, run as a local authority and client. The working
    // harbour, rooms, replay viewing and the developer studies keep the direct path until their
    // ledger rows migrate them. L4a/L4b: the browser runs the same sessions, authoring included,
    // its authority evaluating objectives and migrations on the isolated worker.
    static WakeLocal local;
    static const BoatLocalScript idle_script = { NULL, idle_demo_input };
    uint64_t clock_tick = (uint64_t)llround(clock_seconds * BOAT_TICK_HZ);
    local.start_tick = clock_tick;
    (void)clock_tick;
    local.script = demo_idle ? &idle_script : NULL;
#ifdef __EMSCRIPTEN__
    static const WakeObjectiveWorker web_worker = { wake_web_objective_start,
        wake_web_objective_status, wake_web_objective_read, wake_web_objective_close };
    local.worker = &web_worker;
#endif
    // L1b: the plugin's objective and commits run on the local authority while it is active.
    static WakePluginAuthority plugin_authority;
    static LocalAuthority local_authority;
    local_authority = (LocalAuthority) { &local, objects };
    plugin_authority = (WakePluginAuthority) {
        .context = &local_authority,
        .commit = local_commit,
        .inspect = local_inspect,
        .cancel = local_cancel,
    };
#define LOCAL_ELIGIBLE()                                                                           \
    (!networked && !work_mode && objects && !objects->crossing && !session.runs.playing            \
        && (pack_world                                                                             \
            || (plugin_active                                                                      \
                && (course ? plugin.host.kind == BOAT_PLUGIN_KIND_COURSE                           \
                           : plugin.host.kind == BOAT_PLUGIN_KIND_FREE                             \
                            || (plugin.host.kind == BOAT_PLUGIN_KIND_VOYAGE                        \
                                && session.voyage_route)))))
    if (clock_set) {
        if (!LOCAL_ELIGIBLE()) {
            fprintf(stderr, "--clock needs a solo free boating or voyage session.\n");
            goto cleanup;
        }
        boat_session_set_tick(&session, clock_tick);
    }
#endif
    // A neutral review starts looking along the placed hull immediately, including tick zero.
    if (demo_idle)
        session.presentation.camera_heading = session.boat.heading;
    // A replay is viewed in its own recorded water, never by writing into the live session.
    const bool archipelago_cycle = boat_generated_world(location->map) && !daylight_set
        && !lighting_hour_set && !work_mode && !course;
    BoatViewProps archipelago_light = { 0 };
    BoatViewState live_view, playback;
    BoatPresentation playback_presentation;
    BoatWorld playback_world;
    const BoatViewState *view = &live_view;
    const BoatPresentation *view_presentation = &session.presentation;
    const BoatWorld *view_world = &session.world;
    if (screenshot && session.runs.playing) {
        boat_replay_sample(session.runs.playing, time, &playback, &playback_presentation);
        boat_replay_animate_flag(
            session.runs.playing, &playback, &playback_flag, &playback_presentation.flag);
        boat_world_init(
            &playback_world, session.world.resources, boat_replay_water(session.runs.playing));
        view = &playback;
        view_presentation = &playback_presentation;
        view_world = &playback_world;
    } else if (screenshot && work_mode) {
        // The scripted work drive: idle at the berth, and the landing delivery after 10 s.
        if (!wake_work_script(&work, &session, (uint64_t)round(time / BOAT_TICK_SECONDS))) {
            fprintf(stderr, "The scripted landing delivery did not complete.\n");
            goto cleanup;
        }
        // L3: the capture presents the local authority's checkpoint of the scripted session.
        if (!wake_work_start(&work, &session, 0)) {
            fprintf(stderr, "Working harbour could not start: %s.\n", work.local.failure);
            goto cleanup;
        }
    } else if (screenshot) {
        bool scripted_local = false;
#ifdef PROTEUS_BOAT_NET
        // L6: the capture's scripted drive runs through the local session on virtual time.
        scripted_local = LOCAL_ELIGIBLE();
        if (scripted_local) {
            local_plugin(&local, &plugin, plugin_active);
            if (plugin_active)
                wake_plugin_attach(&plugin, &plugin_authority);
        }
        if (scripted_local
            && (!wake_local_open(&local, &session, objects, worlds, 0)
                || !wake_local_scripted_drive(&local, &session, objects,
                    clock_tick + (uint64_t)round(time / BOAT_TICK_SECONDS)))) {
            fprintf(stderr, "Single player could not start: %s.\n", local.local.failure);
            goto cleanup;
        }
        if (scripted_local)
            local_view(&plugin_authority, &local);
#endif
        for (int tick = 0; !scripted_local && tick < (int)round(time / BOAT_TICK_SECONDS); ++tick) {
            if (plugin_active)
                wake_plugin_before_tick(&plugin);
            if (demo_idle)
                timed_boat_step(&session, (BoatInput) { 0 }, NULL, objects);
            else
                demo_step(&session, tick, NULL, objects);
            if (plugin_active)
                wake_plugin_after_tick(&plugin, &session);
        }
    }
    live_view = boat_session_view(&session);
#ifndef __EMSCRIPTEN__
    live_view.saltvik = wake_harbour_view(&harbour, live_view.time);
    if (verbose && screenshot && harbour.inspect)
        wake_harbour_report(live_view.saltvik);
#endif
    live_view.skin = skin;
    if (work_mode)
        live_view.props = wake_work_props(&work);
    else if (archipelago_cycle) {
        archipelago_light = boat_archipelago_lighting(live_view.time);
        live_view.props = &archipelago_light;
    }
    if (view == &playback)
        playback.skin = skin;
    if (verbose && screenshot && pack_world)
        report_world_shot(view, view_presentation, view_world, camera_settings);
    // Course attempts record from here on; screenshots above never save a run.
    session.record_runs = course;
    BoatViewState ghost, other_view;
    BoatFlag ghost_cloth;
    const BoatViewState *ghost_view = NULL;
    const BoatFlag *ghost_view_flag = NULL;
    float ghost_opacity = 0;
    if (objects && objects->crossing) {
        other_view
            = (BoatViewState) { .boat = *object_study_other(objects), .time = live_view.time };
        ghost_view = &other_view;
        ghost_view_flag = &objects->other_presentation.flag;
        ghost_opacity = 1;
    }
    if (course && !session.runs.playing && session.runs.opponent.complete
        && boat_replay_sample(&session.runs.opponent, view->course.elapsed, &ghost, NULL)) {
        boat_replay_animate_flag(&session.runs.opponent, &ghost, &ghost_flag, &ghost_cloth);
        ghost_view = &ghost;
        ghost_view_flag = &ghost_cloth;
        ghost_opacity = .5f;
    }
    // The browser's mapped scenery registry is filled by scenery_ready() below, after the
    // window exists (wake_scenery_deferred). Defer the initial CPU draw and its screenshot
    // export until then.
    bool scenery_deferred = wake_scenery_deferred();
    bool initial_cpu_draw_pending = !gpu_enabled && scenery_deferred;
    if (!gpu_enabled && !scenery_deferred
        && !boat_draw_with_ghost(&renderer, &cpu_view, pixels, width, height, view,
            view_presentation, view_world, camera_settings, ghost_view, ghost_view_flag,
            ghost_opacity))
        goto cleanup;
    Image image = { pixels, width, height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    if (screenshot && !gpu_enabled && !scenery_deferred) {
        result
            = boat_image_write_png_rgba(screenshot, width, height, (const uint8_t *)pixels) ? 0 : 1;
        goto cleanup;
    }

#if !defined(__EMSCRIPTEN__)
    if (sdl_enabled) {
        bool sdl_nordic = water_style != WATER_CLASSIC && supports_nordic(location);
        WakeSdlConfig sdl_cfg = {
            .title = "Wake Velocity",
            .logical_width = width,
            .logical_height = height,
            .window_width = 0,
            .window_height = 0,
            .hidden = screenshot != NULL,
            .resizable = screenshot == NULL,
            .resolution = resolution,
            .gpu_aa = gpu_aa,
            .hdr = hdr,
            .nordic = sdl_nordic,
            .nordic_options
            = { (float)nordic.value[NORDIC_RIPPLES], (float)nordic.value[NORDIC_GLINTS],
                (float)nordic.value[NORDIC_COLOUR], (float)nordic.value[NORDIC_STEPPING] },
            .far_detail = far_detail,
            .daylight = daylight_phase,
            .hour = lighting_hour,
            .hour_set = lighting_hour_set,
        };
        char sdl_err[256] = "";
        WakeSdlRenderer *sdl = wake_sdl_renderer_create(&sdl_cfg, sdl_err, sizeof(sdl_err));
        if (!sdl) {
            fprintf(stderr, "SDL GPU renderer init failed: %s\n", sdl_err);
            goto cleanup;
        }
        bool sdl_minimap_ok = boat_minimap_init(&minimap, location)
            && wake_sdl_renderer_init_minimap(sdl, &minimap);
        // SDL_GPU has no GPU elapsed-time query API: report unsupported (has_gpu = false).
        boat_gpu_timer_init_unsupported(&performance_timer);
        // GLAD spies are OpenGL-only: leave work_requests.scene NULL under --renderer sdl.
        work_requests.scene = NULL;

        BoatColor sdl_clear = { 14, 23, 32, 255 };
        BoatColor sdl_hint_ink = { 218, 223, 202, 255 };
        BoatColor sdl_amber = { 233, 180, 104, 255 };
        BoatColor sdl_skyblue = { 102, 191, 255, 255 };
        BoatColor sdl_orange = { 255, 161, 0, 255 };

        if (screenshot) {
            BoatRivals sdl_rivals = { 0 };
            bool sdl_mirror = false;
            if (!wake_sdl_renderer_begin_frame(sdl)) {
                wake_sdl_renderer_destroy(sdl);
                goto cleanup;
            }
            if (!wake_sdl_renderer_draw_scene(sdl, view, view_presentation, view_world,
                    camera_settings, &sdl_rivals, ghost_view, ghost_view_flag, ghost_opacity,
                    sdl_mirror)) {
                (void)wake_sdl_renderer_end_frame(sdl);
                wake_sdl_renderer_destroy(sdl);
                goto cleanup;
            }
            int hw = 0, hh = 0;
            BoatUiCanvas *ov = wake_sdl_renderer_begin_overlay(sdl, &hw, &hh);
            if (!ov) {
                (void)wake_sdl_renderer_end_frame(sdl);
                wake_sdl_renderer_destroy(sdl);
                goto cleanup;
            }
            boat_hud_draw_canvas(ov,
                (BoatHudTelemetry) {
                    .speed_mps = hypotf(view->boat.velocity.x, view->boat.velocity.y),
                    .thrust = view->boat.throttle,
                    .steering = view->boat.wheel,
                    .precision = false,
                    .reset_progress = 0.0f },
                hw, hh);
            if (work_mode) {
                wake_work_hud_canvas(ov, &work,
                    &(WakeWorkProjection) { .view = view,
                        .presentation = view_presentation,
                        .world = view_world,
                        .camera = camera_settings },
                    hw, hh);
            }
            if (sdl_minimap_ok && minimap_mode != BOAT_MINIMAP_HIDDEN) {
                minimap.room_marks = live_view.marks;
                const BoatImage *chart = boat_minimap_compose(&minimap, minimap_mode,
                    networked ? NULL : &session.voyage, view->boat.position, view->boat.heading);
                if (chart) {
                    BoatRect bounds = boat_minimap_bounds(&minimap, minimap_mode, hw, hh);
                    BoatUiTexture mtex = wake_sdl_renderer_update_minimap(sdl, minimap_mode, chart);
                    if (boat_ui_texture_valid(mtex)) {
                        boat_ui_canvas_draw_texture(ov, mtex,
                            (BoatRect) { 0, 0, (float)mtex.width, (float)mtex.height }, bounds,
                            (BoatColor) { 255, 255, 255, 255 }, false);
                    }
                }
            }
            if (sdl_mirror) {
                BoatUiTexture rtex = wake_sdl_renderer_rearview_texture(sdl);
                if (boat_ui_texture_valid(rtex)) {
                    boat_hud_draw_rearview_canvas(ov, rtex, hw, false, false);
                }
            }
            int hint_top = sdl_mirror ? BOAT_REARVIEW_BOTTOM + 12 : 4;
            boat_ui_canvas_text(ov, "P: MENU", 4, hint_top, 10, sdl_hint_ink);
            if (!wake_sdl_renderer_end_overlay(sdl)
                || !wake_sdl_renderer_compose_screenshot(sdl, true, sdl_clear)) {
                (void)wake_sdl_renderer_end_frame(sdl);
                wake_sdl_renderer_destroy(sdl);
                goto cleanup;
            }
            BoatScreenMetrics shot_ml = wake_sdl_renderer_layout(sdl);
            int cw = shot_ml.scene_width, ch = shot_ml.scene_height;
            if (cw >= 640 || (plugin_active && plugin.authoring) || harbour.inspect
                || profiler_visible) {
                BoatUiCanvas *comp_ov = wake_sdl_renderer_begin_composite_overlay(sdl, &cw, &ch);
                if (comp_ov) {
                    if (cw >= 640) {
                        boat_course_hud_canvas(comp_ov, &view->course, view->boat.position, cw);
                        if (!networked) {
                            boat_voyage_hud_canvas(
                                comp_ov, &session.voyage, &session.boat, live_view.time, cw);
                        }
                        if (course) {
                            course_runs_hud_canvas(comp_ov, &session.runs, view, ghost_view, cw);
                        }
                    }
                    if (plugin_active && plugin.authoring) {
                        wake_plugin_draw_canvas(comp_ov, &plugin, 12, ch - 48);
                    }
                    if (harbour.inspect && !profiler_visible) {
                        BoatScreenMetrics ml = wake_sdl_renderer_layout(sdl);
                        wake_harbour_draw_canvas(
                            comp_ov, &harbour, ml.scene_scale, boat_time_rate(time_speed_index));
                    }
                    if (profiler_visible) {
                        Profiler sdl_prof = { 0 };
                        BoatProfile sdl_bprof = { 0 };
                        BoatProfileSnapshot sdl_bsnap = boat_profile_snapshot(&sdl_bprof);
                        ProfilerSnapshot sdl_snap = profiler_snapshot_ex(&sdl_prof,
                            (float)live_view.time, (VirtualSize) { width, height },
                            (BoatRect) { 0, 0, (float)cw, (float)ch },
                            (ProfilerHostInfo) { .fps = 60,
                                .monitor_refresh_rate = 60,
                                .window_width = cw,
                                .window_height = ch,
                                .render_width = cw,
                                .render_height = ch });
                        sdl_snap.scene_label = location->name;
                        sdl_snap.renderer_label = wake_sdl_renderer_label(sdl);
                        sdl_snap.texture_upload_kib = objects ? 4 : 0;
                        profiler_draw_canvas(
                            comp_ov, &sdl_prof, &sdl_snap, (VirtualSize) { width, height });
                        boat_profile_draw_canvas(comp_ov, &sdl_bsnap, 12, 355);
                    }
                    (void)wake_sdl_renderer_end_composite_overlay(sdl);
                }
            }
            bool shot_ok = wake_sdl_renderer_end_frame_readback_png(sdl, screenshot);
            wake_sdl_renderer_destroy(sdl);
            result = shot_ok ? 0 : 1;
            goto cleanup;
        }

        // Windowed --renderer sdl (--demo --frames N or interactive preview over SDL3).
        double sdl_accumulator = 0.0;
        int sdl_frames = 0, sdl_demo_tick = 0;
        WakeDiscovery sdl_discoveries = { 0 };
        Profiler sdl_profiler = { 0 };
        BoatProfile sdl_boat_profile = { 0 };
        BoatProfileSnapshot sdl_boat_snapshot = { 0 };
        ProfilerSnapshot sdl_snapshot = { 0 };
        VirtualSize sdl_size = { width, height };
        static BoatCapture sdl_capture;
        memset(&sdl_capture, 0, sizeof(sdl_capture));
        unsigned long long sdl_perf_serial = 0;
        double sdl_prev_perf_start = -1.0;
        double sdl_frame_started_at = wake_sdl_renderer_now_seconds();
        double sdl_next_snapshot_time = 0.0;
        int sdl_perf_seg_map = -1;
        if (work_mode && !work.local.running
            && !wake_work_start(&work, &session, wake_sdl_renderer_now_seconds())) {
            snprintf(study_failure, sizeof(study_failure), "%s", work.local.failure);
            fprintf(stderr, "Local session: %s\n", work.local.failure);
            wake_sdl_renderer_destroy(sdl);
            goto cleanup;
        }
        result = 0;
        for (;;) {
            int win_w = 0, win_h = 0;
            bool minimized = false;
            if (!wake_sdl_renderer_poll(sdl, &win_w, &win_h, &minimized)) {
                break;
            }
            if (frame_limit && sdl_frames >= frame_limit) {
                break;
            }
            double cur_start = wake_sdl_renderer_now_seconds();
            double raw_delta = cur_start - sdl_frame_started_at;
            if (raw_delta < 0.0) {
                raw_delta = 0.0;
            }
            sdl_frame_started_at = cur_start;
            BoatFrameMetrics sdl_metrics = { 0 };
            sdl_metrics.discarded_active_ms = boat_profile_discarded_seconds(raw_delta, true);

            double sim_start = wake_sdl_renderer_now_seconds();
            double step_dt = raw_delta > 0.05 ? 0.05 : raw_delta;
            if (demo && step_dt <= 0.0) {
                step_dt = 1.0 / 60.0;
            }
            if (!work_mode && !networked) {
                sdl_accumulator += step_dt * (double)boat_time_rate(time_speed_index);
                int steps = 0;
                while (sdl_accumulator >= BOAT_TICK_SECONDS && steps < 8) {
                    double phys_t0 = wake_sdl_renderer_now_seconds();
                    if (plugin_active) {
                        wake_plugin_before_tick(&plugin);
                    }
                    if (demo) {
                        if (demo_idle) {
                            timed_boat_step(&session, (BoatInput) { 0 }, NULL, objects);
                        } else {
                            demo_step(&session, sdl_demo_tick++, NULL, objects);
                        }
                    } else {
                        timed_boat_step(&session, (BoatInput) { 0 }, NULL, objects);
                    }
                    if (plugin_active) {
                        wake_plugin_after_tick(&plugin, &session);
                    }
                    float pms = (float)((wake_sdl_renderer_now_seconds() - phys_t0) * 1000.0);
                    sdl_metrics.physics_ms += pms;
                    if (pms > sdl_metrics.physics_max_ms) {
                        sdl_metrics.physics_max_ms = pms;
                    }
                    sdl_accumulator -= BOAT_TICK_SECONDS;
                    ++sdl_metrics.ticks;
                    ++steps;
                }
            } else if (work_mode) {
                sdl_accumulator += step_dt * (double)boat_time_rate(time_speed_index);
                BoatWorkFrame wf = { 0 };
                if (!wake_work_frame(&work, &session, &sdl_accumulator, &wf, cur_start)) {
                    snprintf(study_failure, sizeof(study_failure), "%s", work.local.failure);
                    result = 1;
                    break;
                }
            }
            sdl_metrics.simulation_ms
                = (float)((wake_sdl_renderer_now_seconds() - sim_start) * 1000.0);

            live_view = boat_session_view(&session);
            live_view.saltvik = wake_harbour_view(&harbour, live_view.time);
            live_view.skin = skin;
            if (work_mode) {
                live_view.props = wake_work_props(&work);
            } else if (archipelago_cycle) {
                archipelago_light = boat_archipelago_lighting(live_view.time);
                live_view.props = &archipelago_light;
            }
            view = &live_view;
            view_presentation = &session.presentation;
            view_world = &session.world;

            BoatRivals sdl_rivals = { 0 };
            bool sdl_mirror = false;
            double render_t0 = wake_sdl_renderer_now_seconds();
            if (!wake_sdl_renderer_begin_frame(sdl)) {
                result = 1;
                break;
            }
            if (!wake_sdl_renderer_draw_scene(sdl, view, view_presentation, view_world,
                    camera_settings, &sdl_rivals, ghost_view, ghost_view_flag, ghost_opacity,
                    sdl_mirror)) {
                (void)wake_sdl_renderer_end_frame(sdl);
                result = 1;
                break;
            }
            sdl_metrics.snapshot_render_ms
                = (float)((wake_sdl_renderer_now_seconds() - render_t0) * 1000.0);

            BoatScreenMetrics ml = wake_sdl_renderer_layout(sdl);
            if (profiler_visible && cur_start >= sdl_next_snapshot_time) {
                sdl_snapshot = profiler_snapshot_ex(&sdl_profiler, (float)live_view.time, sdl_size,
                    ml.destination,
                    (ProfilerHostInfo) { .fps = raw_delta > 0.0 ? (int)(1.0 / raw_delta) : 60,
                        .monitor_refresh_rate = 60,
                        .window_width = win_w,
                        .window_height = win_h,
                        .render_width = win_w,
                        .render_height = win_h });
                sdl_boat_snapshot = boat_profile_snapshot(&sdl_boat_profile);
                sdl_snapshot.scene_label = location->name;
                sdl_snapshot.renderer_label = wake_sdl_renderer_label(sdl);
                sdl_snapshot.texture_upload_kib = objects ? 4 : 0;
                sdl_next_snapshot_time = cur_start + 0.25;
            }

            double present_t0 = wake_sdl_renderer_now_seconds();
            int hw = 0, hh = 0;
            BoatUiCanvas *ov = wake_sdl_renderer_begin_overlay(sdl, &hw, &hh);
            if (!ov) {
                (void)wake_sdl_renderer_end_frame(sdl);
                result = 1;
                break;
            }
            boat_hud_draw_canvas(ov,
                (BoatHudTelemetry) {
                    .speed_mps = hypotf(view->boat.velocity.x, view->boat.velocity.y),
                    .thrust = view->boat.throttle,
                    .steering = view->boat.wheel,
                    .precision = false,
                    .reset_progress = 0.0f },
                hw, hh);
            if (work_mode) {
                wake_work_hud_canvas(ov, &work,
                    &(WakeWorkProjection) { .view = view,
                        .presentation = view_presentation,
                        .world = view_world,
                        .camera = camera_settings },
                    hw, hh);
            }
            if (sdl_minimap_ok && minimap_mode != BOAT_MINIMAP_HIDDEN) {
                minimap.room_marks = live_view.marks;
                const BoatImage *chart = boat_minimap_compose(&minimap, minimap_mode,
                    networked ? NULL : &session.voyage, view->boat.position, view->boat.heading);
                if (chart) {
                    BoatRect bounds = boat_minimap_bounds(&minimap, minimap_mode, hw, hh);
                    BoatUiTexture mtex = wake_sdl_renderer_update_minimap(sdl, minimap_mode, chart);
                    if (boat_ui_texture_valid(mtex)) {
                        boat_ui_canvas_draw_texture(ov, mtex,
                            (BoatRect) { 0, 0, (float)mtex.width, (float)mtex.height }, bounds,
                            (BoatColor) { 255, 255, 255, 255 }, false);
                    }
                }
            }
            if (sdl_mirror) {
                BoatUiTexture rtex = wake_sdl_renderer_rearview_texture(sdl);
                if (boat_ui_texture_valid(rtex)) {
                    boat_hud_draw_rearview_canvas(ov, rtex, hw, false, false);
                }
            }
            int hint_top = sdl_mirror ? BOAT_REARVIEW_BOTTOM + 12 : 4;
            boat_ui_canvas_text(ov, "P: MENU", 4, hint_top, 10, sdl_hint_ink);
            if (!networked && !session.runs.playing
                && (time_speed_index != BOAT_TIME_NORMAL || session.runs.practice)) {
                char tlabel[64];
                snprintf(tlabel, sizeof(tlabel), "TIME %.2gx%s", boat_time_rate(time_speed_index),
                    session.runs.practice ? " / PRACTICE" : "");
                boat_ui_canvas_text(ov, tlabel, 4, hh - 64, 10, sdl_amber);
            }
            if (!wake_sdl_renderer_end_overlay(sdl)) {
                (void)wake_sdl_renderer_end_frame(sdl);
                result = 1;
                break;
            }

            const char *discovered = !networked
                ? wake_discovery_update(
                      &sdl_discoveries, location->map, view->boat.position, live_view.time)
                : NULL;
            if (!minimized) {
                if (!wake_sdl_renderer_present(sdl, true, sdl_clear)) {
                    (void)wake_sdl_renderer_end_frame(sdl);
                    result = 1;
                    break;
                }
                int sw = 0, sh = 0;
                BoatUiCanvas *sc
                    = wake_sdl_renderer_begin_swapchain(sdl, false, sdl_clear, &sw, &sh);
                if (sc) {
                    boat_course_hud_canvas(sc, &view->course, view->boat.position, sw);
                    if (!networked) {
                        boat_voyage_hud_canvas(
                            sc, &session.voyage, &session.boat, live_view.time, sw);
                    }
                    if (plugin_active && plugin.authoring) {
                        wake_plugin_draw_canvas(
                            sc, &plugin, 12, (int)ml.destination.y + (height - 48) * ml.scale - 20);
                    }
                    if (discovered) {
                        char dline[128];
                        snprintf(dline, sizeof(dline), "%s / %s", location->title, discovered);
                        boat_ui_canvas_text(sc, dline, 12, 64, 16, sdl_skyblue);
                    }
                    if (view->boat.motion_state == BOAT_CAPSIZED) {
                        boat_ui_canvas_text(
                            sc, "CAPSIZED / HOLD BACKSPACE 1s", 12, 36, 20, sdl_orange);
                    } else if (view->boat.motion_state == BOAT_AIRBORNE) {
                        boat_ui_canvas_text(sc, "AIRBORNE", 12, 36, 16, sdl_skyblue);
                    } else if (view->boat.motion_state == BOAT_LANDING) {
                        boat_ui_canvas_text(sc, "LANDING", 12, 36, 16, sdl_skyblue);
                    }
                    if (course) {
                        course_runs_hud_canvas(sc, &session.runs, view, ghost_view, sw);
                    }
                    if (harbour.inspect && !profiler_visible) {
                        wake_harbour_draw_canvas(
                            sc, &harbour, ml.scale, boat_time_rate(time_speed_index));
                    }
                    if (profiler_visible) {
                        profiler_draw_canvas(sc, &sdl_profiler, &sdl_snapshot, sdl_size);
                        boat_profile_draw_canvas(sc, &sdl_boat_snapshot, 12, 355);
                    }
                    (void)wake_sdl_renderer_end_swapchain(sdl);
                }
            }

            bool do_capture = frame_capture && sdl_frames + 1 == frame_limit;
            bool frame_ok = false;
            if (do_capture) {
                if (wake_sdl_renderer_compose_screenshot(sdl, true, sdl_clear)) {
                    frame_ok = wake_sdl_renderer_end_frame_readback_png(sdl, frame_capture);
                } else {
                    (void)wake_sdl_renderer_end_frame(sdl);
                }
            } else {
                frame_ok = wake_sdl_renderer_end_frame(sdl);
            }
            if (!frame_ok) {
                result = 1;
                break;
            }

            double now_end = wake_sdl_renderer_now_seconds();
            sdl_metrics.present_ms = (float)((now_end - present_t0) * 1000.0);
            sdl_metrics.frame_ms = (float)((now_end - cur_start) * 1000.0);
            profiler_add(&sdl_profiler, sdl_metrics.frame_ms, sdl_metrics.snapshot_render_ms,
                sdl_metrics.present_ms);
            boat_profile_add(&sdl_boat_profile, sdl_metrics);
            if (performance_capture) {
                if (sdl_perf_seg_map < 0) {
                    sdl_perf_seg_map = (int)view_world->definition->id;
                } else if (sdl_perf_seg_map != (int)view_world->definition->id) {
                    sdl_perf_seg_map = (int)view_world->definition->id;
                    boat_capture_segment(&sdl_capture);
                }
                BoatCaptureSample sample = {
                    .time = now_end,
                    .serial = sdl_perf_serial++,
                    .interval_ms = sdl_prev_perf_start >= 0.0
                        ? (float)((cur_start - sdl_prev_perf_start) * 1000.0)
                        : 0.0f,
                    .frame_ms = sdl_metrics.frame_ms,
                    .simulation_ms = sdl_metrics.simulation_ms,
                    .physics_ms = sdl_metrics.physics_ms,
                    .audio_ms = 0.0f,
                    .render_ms = sdl_metrics.snapshot_render_ms,
                    .present_ms = sdl_metrics.present_ms,
                    .discarded_ms = sdl_metrics.discarded_active_ms,
                    .ticks = sdl_metrics.ticks,
                    .map = view_world->definition->id,
                    .preset = gpu_aa                         ? 1
                        : resolution == BOAT_RESOLUTION_2X   ? 3
                        : resolution == BOAT_RESOLUTION_HIGH ? 2
                                                             : 0,
                    .segment = sdl_capture.segment,
                    .x = session.boat.position.x,
                    .z = session.boat.position.y,
                    .heading = session.boat.heading,
                    .camera_heading = session.presentation.camera_heading,
                    .has_gpu = false,
                };
                boat_capture_add(&sdl_capture, &sample);
                sdl_prev_perf_start = cur_start;
            }
            ++sdl_frames;
        }
        if (work_mode) {
            wake_work_save_leave(&work);
            wake_work_stop(&work);
        }
        if (performance_report) {
            if (!performance_capture || !sdl_capture.count) {
                fprintf(
                    stderr, "No performance samples were captured; the report was not written.\n");
                result = 1;
            } else {
                BoatScreenMetrics ml = wake_sdl_renderer_layout(sdl);
                WakePerformanceInfo info = {
                    .capture_kind = demo || frame_limit ? "scripted" : "live",
                    .map_name = view_world->definition->name,
                    .preset_name = wake_sdl_renderer_label(sdl),
                    .vsync = fps == BOAT_FPS_SYNC,
                    .aa = gpu_aa,
                    .fullscreen = false,
                    .waves = waves,
                    .wake_objects = objects != NULL,
                    .lighting = true,
                    .shadows = true,
                    .reflections = true,
                    .window_width = (int)ml.destination.width,
                    .window_height = (int)ml.destination.height,
                    .render_width = (int)ml.destination.width,
                    .render_height = (int)ml.destination.height,
                    .scene_width = ml.scene_width,
                    .scene_height = ml.scene_height,
                    .reflection_width = ml.reflection_width,
                    .reflection_height = ml.reflection_height,
                    .monitor_refresh_hz = 60,
                };
                char written[4096], error[512];
                if (wake_performance_export(&sdl_capture, &info, performance_report, written,
                        sizeof(written), error, sizeof(error))) {
                    printf("performance_report %s\n", written);
                } else {
                    fprintf(stderr, "Performance report failed: %s\n", error);
                    result = 1;
                }
            }
        }
        wake_sdl_renderer_destroy(sdl);
        goto cleanup;
    }
#else
    (void)sdl_enabled;
#endif

    if (!IsWindowReady()) {
        SetConfigFlags(wake_app_window_flags(screenshot || performance_report));
        int window_scale = boat_resolution_window_scale(resolution);
        InitWindow(width * window_scale, height * window_scale, "Wake Velocity");
        if (!IsWindowReady())
            goto cleanup;
        window_owned = true;
        SetWindowMinSize(width, height);
    }
    window_ready = true;
    wake_app_session_canvas(resolution, width, height);
    if (!boat_ui_load())
        goto cleanup;
    bool vsync = fps == BOAT_FPS_SYNC;
    wake_app_session_open(vsync);
    if (scenery_deferred && !scenery_ready(location, assets)) {
        fprintf(stderr, "Cannot load the %s scenery: %s.\n", location->name,
            boat_scenery_cause_text(boat_scenery_last_cause()));
        goto cleanup;
    }
    if (initial_cpu_draw_pending) {
        if (!boat_draw_with_ghost(&renderer, &cpu_view, pixels, width, height, view,
                view_presentation, view_world, camera_settings, ghost_view, ghost_view_flag,
                ghost_opacity))
            goto cleanup;
        if (screenshot) {
            result = boat_image_write_png_rgba(screenshot, width, height, (const uint8_t *)pixels)
                ? 0
                : 1;
            goto cleanup;
        }
    }
    FramePacer pacer;
    if (vsync)
        frame_pacer_init_window(&pacer);
    else
        frame_pacer_init(&pacer, fps == BOAT_FPS_60 ? 60 : fps == BOAT_FPS_120 ? 120 : 0);
    // A joined room can replace the launch location before GPU allocation.
    bool nordic_harbour = false;
    if (gpu_enabled) {
        if (!boat_gpu_init(&gpu, gpu_aa)) {
            fprintf(stderr, "Could not initialize GPU boating resources.\n");
            goto cleanup;
        }
        if (water_style != WATER_CLASSIC && supports_nordic(location)) {
            if (waterfront_gpu_scene_enable_nordic(&gpu.scene)) {
                nordic_harbour = location->id == BOAT_LOCATION_OUTER;
                gpu.scene.nordic_options = (Vector4) { (float)nordic.value[NORDIC_RIPPLES],
                    (float)nordic.value[NORDIC_GLINTS], (float)nordic.value[NORDIC_COLOUR],
                    (float)nordic.value[NORDIC_STEPPING] };
            } else if (water_style == WATER_NORDIC) {
                fprintf(stderr, "Could not load Nordic ripples.\n");
                goto cleanup;
            } else
                fprintf(stderr, "Could not load Nordic ripples. Using classic water.\n");
        }
        waterfront_gpu_scene_set_detail_enabled(&gpu.scene, far_detail);
        gpu.daylight = daylight_phase;
        gpu.hour = lighting_hour;
        gpu.hour_set = lighting_hour_set;
        if (!apply_screen_layout(&gpu,
                boat_screen_layout(resolution, width, height, GetScreenWidth(), GetScreenHeight()),
                nordic_harbour, nordic.value[NORDIC_REFLECTIONS])) {
            fprintf(stderr, "Could not allocate the %s-resolution scene.\n",
                boat_resolution_name(resolution));
            goto cleanup;
        }
        if (hdr && !boat_gpu_set_hdr(&gpu, true))
            fprintf(stderr, "HDR is unavailable here; presenting the 8-bit scene.\n");
        texture = gpu.target.texture;
        if (screenshot) {
            boat_gpu_draw_with_ghost(&gpu, view, view_presentation, view_world, camera_settings,
                ghost_view, ghost_view_flag, ghost_opacity);
            if (gpu.failed) {
                fprintf(stderr, "Wake render allocation failed.\n");
                goto cleanup;
            }
            Image capture = LoadImageFromTexture(texture);
            // CPU camera basis is horizontally mirrored relative to native OpenGL.
            // Normalize X here (and in presentation) to preserve steering and map alignment.
            ImageFlipVertical(&capture);
            ImageFlipHorizontal(&capture);
            result = ExportImage(capture, screenshot) ? 0 : 1;
            UnloadImage(capture);
            goto cleanup;
        }
    } else {
        texture = LoadTextureFromImage(image);
        if (!IsTextureValid(texture))
            goto cleanup;
    }
    SetTextureFilter(texture, TEXTURE_FILTER_POINT);
    frame_target = LoadRenderTexture(width * hud_scale, height * hud_scale);
    if (!IsRenderTextureValid(frame_target))
        goto cleanup;
    SetTextureFilter(frame_target.texture, TEXTURE_FILTER_POINT);
    if (boat_minimap_init(&minimap, location)) {
        for (int mode = BOAT_MINIMAP_CORNER; mode < BOAT_MINIMAP_MODES; ++mode) {
            minimap_textures[mode]
                = LoadTextureFromImage(boat_image_to_rl(minimap.layers[mode].frame));
            if (!IsTextureValid(minimap_textures[mode]))
                goto cleanup;
            SetTextureFilter(minimap_textures[mode], TEXTURE_FILTER_POINT);
        }
    }
    if (!study_no_audio)
        boat_audio_init(&audio, BOAT_ENGINE_DEFAULT);
    wake_music_init(&wake_music, soundtrack, study_no_audio);
    boat_music_catalog_init(&music_catalog,
        &(BoatMusicCatalogConfig) {
            .plugins_dir = "plugins",
            .bundled = boat_plugin_catalog_table,
            .bundled_count = boat_plugin_catalog_count,
        });
    uint32_t last_room_music_revision = 0;
    uint64_t last_room_music_digest = 0;
#ifdef PROTEUS_BOAT_NET
    sync_room_music(&wake_music, &music_catalog, net, &room_music, &last_room_music_revision,
        &last_room_music_digest);
#else
    (void)last_room_music_revision;
    (void)last_room_music_digest;
#endif
    uint64_t last_music_plugin_epoch = plugin_active ? plugin.host.epoch : 0;
    unsigned last_music_plugin_number = plugin_active && boat_plugin_host_active(&plugin.host)
        ? boat_plugin_host_active(&plugin.host)->number
        : 0;
    unsigned last_music_plugin_requests = plugin_active ? plugin.requests : 0;
    int64_t last_music_objective_tick = -1;
    if (plugin_active) {
        const BoatPluginRevision *active_rev = boat_plugin_host_active(&plugin.host);
        wake_music_set_session_music(&wake_music,
            active_rev && active_rev->has_music ? active_rev->music : NULL, plugin.host.epoch,
            false);
    } else if (pack_world) {
        world_music = load_world_music(world_id, world_file);
        if (world_music)
            wake_music_set_session_music(&wake_music, world_music, 1, false);
    }
    double accumulator = 0;
    bool work_was_active = false;
    bool net_ready_sent = !networked;
    int frames = 0, demo_tick = 0;
    WakeDiscovery discoveries = { 0 };
    bool plugin_reset_pending = false;
    bool replay_dragging = false;
    bool help_visible = false;
    BoatMenu menu = { .can_leave = true,
        .return_label = work_mode ? "RETURN CRATE" : NULL,
        .reset_hint = work_mode ? "STARTS THE JOB OVER; THE SAVE FOLLOWS" : NULL,
        .reset_label = work_mode   ? "RESTART JOB"
            : networked            ? "REQUEST RESET"
            : course               ? "RESTART RUN"
            : session.voyage.route ? "RECOVER BOAT"
                                   : "RESET BOAT",
        .leave_label = host_mode ? "CLOSE ROOM"
            : networked          ? "LEAVE ROOM"
            : window_owned       ? "QUIT"
                                 : "BACK TO TITLE",
        .room_hint = host_mode ? "YOU HOST: CLOSING ENDS THE ROOM" : NULL };
#if defined(__EMSCRIPTEN__)
    menu.can_leave = !window_owned;
#endif
    float mouse_wheel = session.boat.wheel;
    bool mouse_unavailable = false;
    wake_touch_session(true);
    SetExitKey(KEY_NULL);
    Profiler profiler = { 0 };
    BoatProfile boat_profile = { 0 };
    BoatProfileSnapshot boat_snapshot = { 0 };
    ProfilerSnapshot snapshot = { 0 };
    VirtualSize size = { width, height };
    double frame_started_at = boat_profile_time(true);
    double next_snapshot_time = 0;
    // G0w: live capture is independent of the F3 overlay. Its ring, GPU queries and the export
    // path belong to the application, not the simulation or network.
    // Static, like the other large application state: its ~370 KB ring would otherwise sit in
    // this frame, which must fit Windows' 1 MB main-thread stack in MSVC Debug builds. study()
    // runs again from the title, so clear it here.
    static BoatCapture capture;
    memset(&capture, 0, sizeof(capture));
    unsigned long long performance_serial = 0;
    double previous_performance_start = -1;
    double performance_notice_until = 0;
    int performance_segment_map = -1;
    char performance_notice[512] = "";
    PerformanceQueryContext performance_query
        = { .capture = &capture, .lighting = &lighting_review };
    if (performance_capture && gpu_enabled)
        boat_gpu_timer_init(&performance_timer);
    work_requests.scene = gpu_enabled ? &gpu.scene : NULL;
    result = 0;
    if (work_mode) {
        wake_work_autosave(&work, true);
        // L3: a capture's work session already started (after its scripted drive).
        if (!work.local.running && !wake_work_start(&work, &session, GetTime())) {
            snprintf(study_failure, sizeof(study_failure), "Working harbour could not start: %s.",
                work.local.failure);
            fprintf(stderr, "%s\n", study_failure);
            result = 1;
            goto cleanup;
        }
    }
#ifdef PROTEUS_BOAT_NET
    // A capture's local session already ran its scripted drive (L6).
    if (!local.active && LOCAL_ELIGIBLE()) {
        local_plugin(&local, &plugin, plugin_active);
        if (plugin_active)
            wake_plugin_attach(&plugin, &plugin_authority);
        if (!wake_local_open(&local, &session, objects, worlds, GetTime())) {
            snprintf(study_failure, sizeof(study_failure), "Single player could not start: %s.",
                local.local.failure);
            fprintf(stderr, "%s\n", study_failure);
            result = 1;
            goto cleanup;
        }
    }
#endif
    while (!WindowShouldClose() && (!frame_limit || frames < frame_limit)) {
        // The browser supplies a bounded low-resolution viewport after resizing settles.
        int next_width = width, next_height = height;
        if (wake_app_viewport(&next_width, &next_height) && gpu_enabled
            && (next_width != width || next_height != height)) {
            RenderTexture2D next_frame
                = LoadRenderTexture(next_width * hud_scale, next_height * hud_scale);
            int window_scale = wake_app_canvas_scale(resolution, next_width, next_height);
            BoatScreenLayout next_layout = boat_screen_layout(resolution, next_width, next_height,
                next_width * window_scale, next_height * window_scale);
            if (!IsRenderTextureValid(next_frame)
                || !apply_screen_layout(
                    &gpu, next_layout, nordic_harbour, nordic.value[NORDIC_REFLECTIONS])) {
                if (next_frame.id)
                    UnloadRenderTexture(next_frame);
                result = 1;
                break;
            }
            UnloadRenderTexture(frame_target);
            frame_target = next_frame;
            SetTextureFilter(frame_target.texture, TEXTURE_FILTER_POINT);
            width = next_width;
            height = next_height;
            texture = gpu.target.texture;
            size = (VirtualSize) { width, height };
            SetWindowSize(width * window_scale, height * window_scale);
            wake_app_canvas_fit();
        }
        double current_frame_started_at = boat_profile_time(true);
        frame_started_at = current_frame_started_at;
        BoatFrameMetrics metrics = { 0 }; // Reset once before any tick in this frame.
        BoatAppInput app_input = boat_app_input_sample();
        int character;
        bool help_pressed = false;
        // Bracket and backslash sit behind AltGr on many layouts, so time keys also match the
        // typed character, and , . 0 serve as layout-independent alternatives.
        int time_direction = 0;
        bool time_normal = false;
        bool plugin_restart = false;
        char console_line[WAKE_CONSOLE_INPUT] = { 0 };
        // PC: the live console owns typed input while it is open. It is unavailable in rooms
        // (no package), replays, demos and screenshots.
        bool console_was_open = false;
        bool console_just_opened = false;
        console_was_open = console.open;
        bool console_available = false;
        // Desktop browsers with a physical keyboard get the same console; touch-only phones do
        // not, because the panel would cover the game and has no text-entry affordance.
        console_available = plugin_active && !networked && !demo && !screenshot
            && !session.runs.playing && !menu.open && !help_visible
            && wake_console_bridge_text_entry();
        bool console_open_key
            = IsKeyPressed(KEY_GRAVE) || IsKeyPressed(KEY_F2) || IsKeyPressed(161);
        if (console_available && !console.open && console_open_key && IsWindowFocused()) {
            wake_console_open(&console, PROTEUS_VERSION);
            console_was_open = true; // Consume the opening key's own character this frame.
            console_just_opened = true;
            plugin_restart |= wake_command_frame(&command, &plugin, &session, wake_app_now());
        }
        wake_console_bridge_state(console.open, console_available, IsWindowFocused());
        if (console.open && !console_just_opened
            && wake_console_update(&console, width, height, console_line, sizeof(console_line))) {
            wake_console_begin_command(&console, console_line);
            if (course)
                session.runs.practice = true;
            plugin_restart
                |= wake_command_submit(&command, &plugin, &session, console_line, wake_app_now());
        }
        while ((character = GetCharPressed()) != 0) {
            if (console.open || console_was_open)
                continue;
            help_pressed |= character == '?';
            time_direction
                += (character == ']' || character == '.') - (character == '[' || character == ',');
            time_normal |= character == '\\' || character == '0';
        }
        if (!console.open) {
            time_direction += (int)app_input.bracket_right - (int)app_input.bracket_left;
            time_normal |= app_input.backslash;
            time_direction = time_direction > 0 ? 1 : time_direction < 0 ? -1 : 0;
            if (help_pressed)
                help_visible = !help_visible;
        }
        // Menu shortcuts release capture without changing steering mode. P preserves fullscreen.
        bool reset_requested = false;
        bool menu_was_open = menu.open;
        bool menu_pressed
            = !console.open && !console_was_open && (app_input.back || app_input.pause);
        if (wake_fullscreen_key_pressed())
            ToggleBorderlessWindowed();
        menu_pressed |= wake_touch_menu_pressed();
        if (menu_pressed) {
            if (help_visible)
                help_visible = false;
            else if (menu.open)
                menu.open = false;
            else
                boat_menu_open(&menu);
        }
        bool menu_gate = boat_menu_gate(menu_was_open, menu.open, help_visible, IsWindowFocused());
        if (menu_gate)
            boat_app_input_poll_touch(&app_input);
        BoatScreenLayout layout
            = boat_screen_layout(resolution, width, height, GetScreenWidth(), GetScreenHeight());
        int scale = layout.scale;
        Rectangle destination = layout.destination;
        // A failed high-resolution reallocation keeps drawing at the previous size.
        if (gpu_enabled && (resolution != BOAT_RESOLUTION_LOW || hdr)
            && apply_screen_layout(&gpu, layout, nordic_harbour, nordic.value[NORDIC_REFLECTIONS]))
            texture = gpu.target.texture;
        // High resolution draws the menu at the HUD's finer grid (never below one pixel).
        int menu_zoom = scale / hud_scale < 1 ? 1 : scale / hud_scale;
        Camera2D menu_camera = { .offset = { destination.x + (width * scale - 320 * menu_zoom) / 2,
                                     destination.y + (height * scale - 200 * menu_zoom) / 2 },
            .zoom = menu_zoom };
        if (menu_gate) {
            BoatMenuChoice choice
                = boat_menu_update(&menu, &app_input, menu_camera, GetFrameTime());
            if (choice == BOAT_MENU_RESUME)
                menu.open = false;
            else if (choice == BOAT_MENU_CONTROLS)
                help_visible = true;
            else if (choice == BOAT_MENU_RETURN) {
                wake_work_return_crate(&work);
                menu.open = false;
            } else if (choice == BOAT_MENU_RESET) {
                reset_requested = true;
                menu.open = false;
            } else if (choice == BOAT_MENU_LEAVE)
                break;
            else if (choice == BOAT_MENU_FULLSCREEN)
                ToggleBorderlessWindowed();
            else if (choice == BOAT_MENU_STEERING) {
                mouse_unavailable = false;
                mouse_steering = !mouse_steering;
                if (mouse_steering)
                    mouse_wheel = session.boat.wheel;
            }
        }
        // A click that resumes play is not also a replay-timeline click.
        bool active = IsWindowFocused() && !help_visible && !menu.open && !menu_was_open;
        if (console.open || console_was_open)
            active = false;
        if (plugin_path && wake_plugin_editing())
            active = false;
        bool mouse_toggle_pressed = wake_mouse_toggle_pressed();
        bool toggle_mouse = active && !demo && !session.runs.playing && mouse_toggle_pressed;
        if (toggle_mouse) {
            mouse_unavailable = false;
            mouse_steering = !mouse_steering;
            if (mouse_steering)
                mouse_wheel = session.boat.wheel;
        }
        float mobile_target = NAN;
        int mobile_buttons = 0;
        int mobile_button_height = 26;
        mobile_buttons = wake_touch_buttons(active && !demo && !session.runs.playing);
        mobile_target = wake_touch_target();
        mobile_button_height = wake_touch_button_height(width);
        bool keyboard_steering = app_input.helm_right || app_input.helm_left;
        bool mobile_driving = (mobile_buttons & 16) || isfinite(mobile_target);
        bool mouse_driving = mouse_steering && !demo && !session.runs.playing && !mobile_driving;
        int capture_state = wake_mouse_capture(active && mouse_driving,
            active && !demo && !session.runs.playing && !mobile_driving, mouse_captured);
        if (capture_state & 4) {
            // Denied or missing capture falls back to the keyboard.
            mouse_unavailable = true;
            mouse_steering = mouse_driving = false;
        } else if (capture_state & 2) {
            // The browser's own Escape (or focus loss) unlocked: open the menu, keep mouse mode.
            if (!menu.open)
                boat_menu_open(&menu);
            active = false;
        }
        if (capture_state & 6)
            capture_state = wake_mouse_capture(
                false, active && !demo && !session.runs.playing, mouse_captured);
        bool capture_mouse = (capture_state & 1) != 0;
        bool capture_changed = capture_mouse != mouse_captured;
        mouse_captured = capture_mouse;
        float mouse_delta = wake_mouse_movement(app_input.pointer_delta.x);
        // Capture warps the native cursor; discard that frame's delta. Stop moving to
        // hold this target, rather than deriving steering from a screen position.
        if (mouse_captured && !capture_changed)
            mouse_wheel = boat_mouse_wheel(mouse_wheel, mouse_delta);
        if (!active && networked)
            mouse_wheel = 0; // The authority neutralizes inactive controls too.
        float steering_target = mouse_driving ? mouse_wheel
            : !keyboard_steering              ? mobile_target
                                              : NAN;
        float steering_rate = keyboard_steering
            ? (float)((int)app_input.helm_right - (int)app_input.helm_left)
            : (float)(((mobile_buttons & 8) != 0) - ((mobile_buttons & 4) != 0));
        // The open console takes typed input, but the world keeps running with a neutral helm.
        bool console_simulating = false;
        console_simulating = console.open && !networked && !demo && !session.runs.playing;
        if (console_simulating) {
            steering_target = 0;
            steering_rate = 0;
        }
#ifndef __EMSCRIPTEN__
        if (active && harbour.enabled)
            wake_harbour_input(&harbour);
#endif
        if (active && IsKeyPressed(KEY_F3)) {
            profiler_visible = !profiler_visible;
            next_snapshot_time = 0;
        }
        if (active && gpu_enabled && IsKeyPressed(KEY_F8)) {
            water_layer = (water_layer + 1) % WATER_LAYERS;
            apply_water_layer(&gpu, water_layer);
            review_label = water_layer_names[water_layer];
            review_label_frames = 180;
        }
        if (active && gpu_enabled && IsKeyPressed(KEY_F9)) {
            // Graphics review (Batch C): the map's baked ambient occlusion on or off.
            gpu.scene.ambient_occlusion_disabled = !gpu.scene.ambient_occlusion_disabled;
            review_label = gpu.scene.ambient_occlusion_disabled ? "AMBIENT OCCLUSION: OFF"
                                                                : "AMBIENT OCCLUSION: ON";
            review_label_frames = 180;
        }
        bool performance_request = active && IsKeyPressed(KEY_F4);
        if (active && boat_minimap_ready(&minimap) && IsKeyPressed(KEY_N))
            minimap_mode = boat_minimap_next(minimap_mode);
#ifdef PROTEUS_BOAT_NET
        if (active && net && wake_room_deathmatch(net) && IsKeyPressed(KEY_V))
            mirror.enabled = !mirror.enabled;
#endif
        if (active) {
            float dt = fminf(GetFrameTime(), 0.1f);
            int zoom = (IsKeyDown(KEY_MINUS) || IsKeyDown(KEY_KP_SUBTRACT))
                - (IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_KP_ADD));
            int elevation = IsKeyDown(KEY_PAGE_UP) - IsKeyDown(KEY_PAGE_DOWN);
            camera_settings.distance
                = fmaxf(8, fminf(48, camera_settings.distance + zoom * 12 * dt));
            camera_settings.height
                = fmaxf(4, fminf(36, camera_settings.height + elevation * 8 * dt));
            if (IsKeyPressed(KEY_C))
                camera_settings = camera_default;
        }
        bool precision = active && !demo && !session.runs.playing && app_input.precision;
        thrust_target = active && !demo && !session.runs.playing
            ? boat_pedal_target(app_input.throttle_up || (mobile_buttons & 1),
                  app_input.throttle_down || (mobile_buttons & 2), precision)
            : 0;
        bool replay_adjusted = false;
        if (!active)
            replay_dragging = false;
        double course_input_started_at = boat_profile_time(true);
        if (course && active) {
            if (IsKeyPressed(KEY_G))
                session.runs.ghost_visible = !session.runs.ghost_visible;
            if (session.course.next_gate == 0 || session.course.next_gate == BOAT_COURSE_GATES
                || session.runs.playing) {
                const BoatReplay *selected = IsKeyPressed(KEY_L) ? &session.runs.last
                    : IsKeyPressed(KEY_B)                        ? &session.runs.best
                                                                 : NULL;
                if (selected && boat_replay_play(&session.runs, selected)) {
                    accumulator = 0;
                    replay_dragging = false;
                    replay_adjusted = true;
                }
            }
            if (session.runs.playing) {
                double duration = session.runs.playing->splits[BOAT_COURSE_GATES - 1];
                if (IsKeyPressed(KEY_SPACE)) {
                    if (session.runs.replay_time == duration)
                        boat_replay_seek(&session.runs, 0);
                    session.runs.paused = !session.runs.paused;
                }
                if (IsKeyPressed(KEY_ENTER)) {
                    boat_replay_seek(&session.runs, 0);
                    session.runs.paused = false;
                    replay_adjusted = true;
                }
                if (time_direction)
                    boat_replay_speed_step(&session.runs, time_direction);
                int seek = (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))
                    - (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT));
                bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
                if (seek) {
                    boat_replay_seek(
                        &session.runs, session.runs.replay_time + seek * (shift ? 5 : 1));
                    replay_adjusted = true;
                }
                if (IsKeyPressed(KEY_HOME) || IsKeyPressed(KEY_END)) {
                    boat_replay_seek(&session.runs, IsKeyPressed(KEY_END) ? duration : 0);
                    replay_adjusted = true;
                }
                Rectangle bar = replay_timeline(GetScreenWidth());
                Rectangle hit = { bar.x - 4, bar.y - 6, bar.width + 8, bar.height + 12 };
                // On the web a consumed touch tap may have overwritten the app's pointer values,
                // but only while the menu is open, when this replay block is inactive.
                if (app_input.pointer_pressed && CheckCollisionPointRec(app_input.pointer, hit))
                    replay_dragging = true;
                if (replay_dragging) {
                    boat_replay_seek(
                        &session.runs, (app_input.pointer.x - bar.x) / bar.width * duration);
                    session.runs.paused = true;
                    replay_adjusted = true;
                    if (!app_input.pointer_down)
                        replay_dragging = false;
                }
            }
        }
        if (active && !networked) {
            if (session.runs.playing) {
                if (time_normal)
                    session.runs.replay_speed_index = BOAT_TIME_NORMAL;
            } else {
                time_speed_index = boat_time_speed_step(time_speed_index, time_direction);
                if (time_normal)
                    time_speed_index = BOAT_TIME_NORMAL;
            }
        }
        metrics.course_replay_ms
            += (float)((boat_profile_time(true) - course_input_started_at) * 1000.0);
        reset_requested |= boat_reset_hold_update(&reset_hold, app_input.backspace_down,
            active && !session.runs.playing && !work_mode, GetFrameTime());
        // A plugin revision changes between this frame's ticks; a new exposure restarts below.
#if !defined(__EMSCRIPTEN__)
        // Tool requests arrive whether or not the window has focus.
        if (bridge_path)
            plugin_restart |= wake_bridge_frame(&bridge, &plugin, &session, GetTime());
#endif
        if (plugin_active && plugin.authoring) {
#ifdef __EMSCRIPTEN__
            plugin.actions = wake_web_plugin_actions(); // The page's Stage, Undo, Apply, Cancel.
#endif
            plugin_restart |= wake_plugin_frame(&plugin, &session, active && IsKeyPressed(KEY_F5),
                active && IsKeyPressed(KEY_F6), active && IsKeyPressed(KEY_F7), wake_app_now());
            wake_plugin_publish(&plugin, &session);
        }
        if (plugin_active)
            plugin_restart |= wake_command_frame(&command, &plugin, &session, wake_app_now());
#ifdef PROTEUS_BOAT_NET
        // L1b: authoring runs on the local authority too; a request it could not take stops the
        // session (D10).
        if (plugin_authority.failed) {
            snprintf(study_failure, sizeof(study_failure), "Single player stopped: %s.",
                local.local.failure);
            fprintf(stderr, "%s\n", study_failure);
            result = 1;
            break;
        }
#endif
        // L4b: the local authority's isolated evaluation holds a reset until its result.
        bool local_waiting = false;
#ifdef PROTEUS_BOAT_NET
        local_waiting = wake_local_waiting(&local);
#endif
        if (plugin_active && local_waiting) {
            plugin_reset_pending |= reset_requested;
            reset_requested = false; // The local frame below still services the authority.
        } else if (plugin_reset_pending) {
            reset_requested = true;
            plugin_reset_pending = false;
        }
#ifdef __EMSCRIPTEN__
        if (plugin_active && plugin.authoring)
            wake_web_plugin_controls(plugin_reset_pending, menu.open);
#endif
        if (reset_requested) {
            thrust_target = 0;
            mouse_wheel = 0;
            steering_target = mouse_driving ? 0 : NAN;
        }
        double simulation_started_at = boat_profile_time(true);
        bool work_active = active || console_simulating;
        // L3: the work session's keys and helm targets for this frame, which its local authority
        // applies before the frame's ticks. Sent with the grant below, or alone (grant zero) on a
        // paused frame; a restart frame drops them, as the reset discarded their effects.
        BoatWorkFrame work_frame = { 0 };
        bool work_frame_sent = !work_mode;
        if (work_mode)
            work_frame = wake_work_frame_input(
                &work, active && !demo, demo, steering_target, steering_rate, thrust_target);
        if (networked) {
#ifdef PROTEUS_BOAT_NET
            BoatInput input = { 0 };
            if (active)
                input = (BoatInput) {
                    .steering_rate = steering_rate,
                };
            // No multiplayer pause: the room keeps running while help or focus is away.
            uint32_t previous_life = net->own_life;
            if (!wake_room_frame(net, &session, input, thrust_target, steering_target, active,
                    reset_requested)) {
                result = 1;
                break;
            }
#if !defined(__EMSCRIPTEN__)
            if (net_host.running && !net_host_poll(&net_host, net->failure, sizeof(net->failure))) {
                fprintf(stderr, "%s\n", net->failure);
                result = 1;
                break;
            }
#endif
            if (net->own_life != previous_life) {
                thrust_target = 0;
                mouse_wheel = 0;
            }
#endif
        } else if (reset_requested && session.voyage.route && !plugin_restart) {
            // The outing continues: back to the last shelter, clock, water and wakes running.
            thrust_target = 0;
#ifdef PROTEUS_BOAT_NET
            if (local.active) {
                // L1: the authority places the same recovery before the next frame's first tick.
                if (!wake_local_recover(&local, &session, objects)) {
                    snprintf(study_failure, sizeof(study_failure), "Single player stopped: %s.",
                        local.local.failure);
                    fprintf(stderr, "%s\n", study_failure);
                    result = 1;
                    break;
                }
            } else
#endif
                boat_session_recover(&session);
            if (plugin_active)
                wake_plugin_after_tick(&plugin, &session);
            accumulator = 0;
        } else if (reset_requested || plugin_restart) {
            thrust_target = 0;
            boat_session_restart(
                &session, study_water(location, waves, current, crossing_wake, player_wake));
            if (course && plugin_restart) {
                // An applied course edit is another course: its runs and bests are its own.
                boat_replay_destroy(&session.runs.last);
                boat_replay_destroy(&session.runs.reference);
                select_course_best(&session, data_dir, waves);
                boat_replay_runs_reset(&session.runs);
            }
            work_frame_sent = true;
            if (work_mode && plugin_restart && plugin_active)
                wake_work_use(&work, boat_plugin_host_active(&plugin.host));
            if (work_mode
                && !wake_work_reset(
                    &work, &session, plugin_restart && !reset_requested, GetTime())) {
                // D10: back to the title; the leave-time save below still runs.
                snprintf(study_failure, sizeof(study_failure), "Working harbour stopped: %s.",
                    work.local.failure);
                fprintf(stderr, "%s\n", study_failure);
                result = 1;
                break;
            }
            if (objects)
                object_study_reset(objects, &session, object_crossing, object_life, object_height);
            accumulator = 0;
#ifdef PROTEUS_BOAT_NET
            // A revision that no longer runs on the local authority continues on the direct path
            // from the reset session, which starts its own objective below.
            if (local.active && !LOCAL_ELIGIBLE()) {
                wake_local_close(&local);
                wake_plugin_attach(&plugin, NULL);
            }
#endif
            if (plugin_active)
                wake_plugin_reset_objective(&plugin, &session);
#ifdef PROTEUS_BOAT_NET
            // A restart recreates both endpoints with a new generation.
            if (local.active)
                local_plugin(&local, &plugin, plugin_active); // The revision may be new.
            if (local.active && !wake_local_restart(&local, &session, objects, GetTime())) {
                snprintf(study_failure, sizeof(study_failure), "Single player stopped: %s.",
                    local.local.failure);
                fprintf(stderr, "%s\n", study_failure);
                result = 1;
                break;
            } else if (!local.active && LOCAL_ELIGIBLE()) {
                // L7: a session that started by viewing a replay (--replay) runs no authority;
                // its restart is the first live run, which starts the local session.
                local_plugin(&local, &plugin, plugin_active);
                if (plugin_active)
                    wake_plugin_attach(&plugin, &plugin_authority);
                if (!wake_local_open(&local, &session, objects, worlds, GetTime())) {
                    snprintf(study_failure, sizeof(study_failure),
                        "Single player could not start: %s.", local.local.failure);
                    fprintf(stderr, "%s\n", study_failure);
                    result = 1;
                    break;
                }
            }
#endif
            demo_tick = 0;
            replay_dragging = false;
        } else if (session.runs.playing) {
            accumulator = 0;
            double course_started_at = boat_profile_time(true);
            boat_replay_advance(&session.runs, replay_adjusted ? 0 : GetFrameTime(), active);
            metrics.course_replay_ms
                += (float)((boat_profile_time(true) - course_started_at) * 1000.0);
        } else if (work_active) {
            BoatInput input = {
                .steering_rate = steering_rate,
            };
            double raw_active_delta = GetFrameTime();
            metrics.discarded_active_ms
                = boat_profile_discarded_seconds(raw_active_delta, true) * 1000.0f;
            if (course && time_speed_index != BOAT_TIME_NORMAL && !session.runs.finished)
                session.runs.practice = true;
            accumulator += work_mode
                ? boat_time_work_frame_seconds(raw_active_delta, time_speed_index, work_was_active)
                : boat_time_frame_seconds(raw_active_delta, time_speed_index);
            if (work_mode) {
                // L3: the frame's keys and its grant run on the work session's local authority.
                work_frame_sent = true;
                if (!wake_work_frame(&work, &session, &accumulator, &work_frame, GetTime())) {
                    snprintf(study_failure, sizeof(study_failure), "Working harbour stopped: %s.",
                        work.local.failure);
                    fprintf(stderr, "%s\n", study_failure);
                    result = 1;
                    break;
                }
            }
#ifdef PROTEUS_BOAT_NET
            // The grant is the same accumulator arithmetic; the client derives each tick's rates
            // from its predicted boat as the loop below does from the session's.
            bool local_ok = !local.active
                || (demo ? wake_local_scripted_frame(
                               &local, &session, objects, &accumulator, GetTime(), &metrics)
                         : wake_local_frame(&local, &session, objects, &accumulator, input,
                               thrust_target, steering_target, GetTime(), &metrics));
            if (!local_ok) {
                // D10: no save applies to free boating; back to the title with the reason.
                snprintf(study_failure, sizeof(study_failure), "Single player stopped: %s.",
                    local.local.failure);
                fprintf(stderr, "%s\n", study_failure);
                result = 1;
                break;
            }
            if (local.active)
                local_view(&plugin_authority, &local);
#endif
#ifdef PROTEUS_BOAT_NET
            // L0's removal point: a local session's ticks never fall back to the direct path;
            // a grant above BOAT_LOCAL_MAX_GRANT waits in the accumulator for the next frame.
            bool direct_ticks = !local.active && !work_mode;
#else
            bool direct_ticks = !work_mode;
#endif
            while (direct_ticks && accumulator >= BOAT_TICK_SECONDS) {
                if (plugin_active)
                    wake_plugin_before_tick(&plugin);
                if (demo && demo_idle)
                    timed_boat_step(&session, (BoatInput) { 0 }, &metrics, objects);
                else if (demo)
                    demo_step(&session, demo_tick++, &metrics, objects);
                else
                    timed_boat_step(&session,
                        boat_helm_input(&session.boat, input, thrust_target, steering_target),
                        &metrics, objects);
                if (plugin_active)
                    wake_plugin_after_tick(&plugin, &session);
                accumulator -= BOAT_TICK_SECONDS;
            }
        } else {
            accumulator = 0;
#ifdef PROTEUS_BOAT_NET
            // L4b: a paused frame (menu, help, focus, the browser's authoring panel) grants no
            // tick but still lets the authority take the host's requests (commits, cancels,
            // inspections) and collect its isolated evaluations, as a paused work frame does.
            if (local.active) {
                double none = 0;
                if (!wake_local_frame(&local, &session, objects, &none, (BoatInput) { 0 }, 0, NAN,
                        GetTime(), NULL)) {
                    snprintf(study_failure, sizeof(study_failure), "Single player stopped: %s.",
                        local.local.failure);
                    fprintf(stderr, "%s\n", study_failure);
                    result = 1;
                    break;
                }
                local_view(&plugin_authority, &local);
            }
#endif
        }
        if (!work_frame_sent) {
            // A paused frame still delivers its actions (RETURN CRATE, the released brake).
            double none = 0;
            if (!wake_work_frame(&work, &session, &none, &work_frame, GetTime())) {
                snprintf(study_failure, sizeof(study_failure), "Working harbour stopped: %s.",
                    work.local.failure);
                fprintf(stderr, "%s\n", study_failure);
                result = 1;
                break;
            }
        }
        if (work_mode)
            work_was_active = work_active;
        metrics.paused
            = (!active && !console_simulating) || (session.runs.playing && session.runs.paused);
        metrics.simulation_ms = (float)((boat_profile_time(true) - simulation_started_at) * 1000.0);
        // Course saves wait until the frame's ticks are done.
        double flush_started_at = boat_profile_time(true);
        if (work_mode) {
            wake_work_sync(&work, &session);
            wake_work_save_frame(&work, menu.open || help_visible, IsWindowFocused());
        }
        boat_session_flush(&session);
        metrics.course_replay_ms += (float)((boat_profile_time(true) - flush_started_at) * 1000.0);
        double audio_started_at = boat_profile_time(true);
        live_view = boat_session_view(&session);
#ifndef __EMSCRIPTEN__
        live_view.saltvik = wake_harbour_view(&harbour, live_view.time);
#endif
        view = &live_view;
        view_presentation = &session.presentation;
        view_world = &session.world;
        if (session.runs.playing
            && boat_replay_sample(session.runs.playing, session.runs.replay_time, &playback,
                &playback_presentation)) {
            boat_replay_animate_flag(
                session.runs.playing, &playback, &playback_flag, &playback_presentation.flag);
            boat_world_init(
                &playback_world, session.world.resources, boat_replay_water(session.runs.playing));
            view = &playback;
            view_presentation = &playback_presentation;
            view_world = &playback_world;
        }
        live_view.skin = skin;
        if (work_mode)
            live_view.props = wake_work_props(&work);
        else if (archipelago_cycle) {
            archipelago_light = boat_archipelago_lighting(live_view.time);
            live_view.props = &archipelago_light;
        }
#ifdef PROTEUS_BOAT_NET
        if (net) {
            live_view.skin = wake_room_skin(net->client.slot); // Every client agrees.
            wake_room_race_view(net, &live_view);
            wake_room_marks_view(net, &live_view);
        }
#endif
        if (view == &playback)
            playback.skin = skin;
        BoatVec2 flow = boat_water_current(view_world->water, view->boat.position);
        float water_speed = hypotf(view->boat.velocity.x - flow.x, view->boat.velocity.y - flow.y);
        BoatAudioInput audio_input = { .thrust = view->boat.engine_response,
            .speed = water_speed,
            .planing = view->boat.planing,
            .wave_entry = view->boat.wave_spray,
            .landing = view_presentation->landing_strength,
            .landing_serial = view_presentation->landing_serial };
#ifdef PROTEUS_BOAT_NET
        if (net && wake_room_deathmatch(net)) {
            const BoatFleet *f = boat_net_client_view(&net->client);
            const BoatCombat *c = &f->state.combat;
            for (unsigned i = 0; i < BOAT_COMBAT_BULLETS; ++i) {
                const BoatCombatObject *b = &c->bullets[i];
                if (b->owner == net->client.slot && b->born > audio_input.gun_tick)
                    audio_input.gun_tick = b->born;
            }
            for (unsigned i = 0; i < BOAT_COMBAT_TORPEDOES; ++i) {
                const BoatCombatObject *t = &c->torpedoes[i];
                if (t->born > audio_input.grenade_tick)
                    audio_input.grenade_tick = t->born;
                if (t->ended > audio_input.grenade_tick)
                    audio_input.grenade_tick = t->ended;
            }
            for (unsigned i = 0; i < BOAT_COMBAT_WAVES; ++i)
                if (c->waves[i].born > audio_input.grenade_tick)
                    audio_input.grenade_tick = c->waves[i].born;
        }
#endif
        if (plugin_active) {
            const BoatPluginRevision *active_rev = boat_plugin_host_active(&plugin.host);
            if (plugin.host.epoch != last_music_plugin_epoch) {
                unsigned rev_number = active_rev ? active_rev->number : 0;
                bool is_undo = rev_number < last_music_plugin_number;
                wake_music_set_session_music(&wake_music,
                    active_rev && active_rev->has_music ? active_rev->music : NULL,
                    plugin.host.epoch, is_undo);
                last_music_plugin_epoch = plugin.host.epoch;
                last_music_plugin_number = rev_number;
            } else if (plugin.requests != last_music_plugin_requests && !plugin.staging
                && plugin.alert && plugin.outcome && strcmp(plugin.outcome, "rejected") == 0) {
                wake_music_note_reload_failure(&wake_music);
                last_music_plugin_requests = plugin.requests;
            }
            if (!plugin.staging)
                last_music_plugin_requests = plugin.requests;
            if (!plugin.authority && plugin.run.objective.initialized
                && plugin.run.objective.music_control_enabled
                && plugin.run.objective.command_count > 0
                && plugin.run.objective.tick != last_music_objective_tick) {
                wake_music_consume_objective(
                    &wake_music, &plugin.run.objective, last_music_plugin_number);
                last_music_objective_tick = plugin.run.objective.tick;
            }
        }
        bool room_race = false;
        bool room_racing = false;
        bool room_deathmatch = false;
#ifdef PROTEUS_BOAT_NET
        if (net) {
            sync_room_music(&wake_music, &music_catalog, net, &room_music,
                &last_room_music_revision, &last_room_music_digest);
            room_race = wake_room_race(net);
            room_racing = room_race && net->client.race.phase == BOAT_RACE_RACING;
            room_deathmatch = wake_room_deathmatch(net);
        }
#endif
        bool course_racing = course && !session.runs.playing && session.course.enabled
            && session.course.next_gate >= 1 && session.course.next_gate < BOAT_COURSE_GATES;
        bool music_paused = help_visible || menu.open || menu_was_open
            || (session.runs.playing && session.runs.paused);
        BoatMusicContext music_context = wake_music_build_context(view_world->definition->id,
            boat_vec2_to_rl(view->boat.position), water_speed, view->boat.planing,
            view->boat.wave_spray, view->boat.engine_response, session.voyage.exposed, work_mode,
            course, course_racing, room_race, room_racing, room_deathmatch, music_paused,
            IsWindowFocused());
        BoatMusicSelectDecision music_decision
            = wake_music_update(&wake_music, &music_context, fmin((double)GetFrameTime(), 0.1));
        boat_audio_update(&audio, audio_input,
            music_decision.allow_sfx && (active || console_simulating)
                && (!session.runs.playing || !session.runs.paused));
        metrics.audio_ms = (float)((boat_profile_time(true) - audio_started_at) * 1000.0);
        double ghost_started_at = boat_profile_time(true);
        ghost_view = NULL;
        ghost_view_flag = NULL;
        ghost_opacity = 0;
        if (objects && objects->crossing) {
            other_view
                = (BoatViewState) { .boat = *object_study_other(objects), .time = live_view.time };
            ghost_view = &other_view;
            ghost_view_flag = &objects->other_presentation.flag;
            ghost_opacity = 1;
        }
        BoatRivals rivals = { 0 };
        bool mirror_visible = false;
#ifdef PROTEUS_BOAT_NET
        if (net) {
            wake_room_rivals(net, live_view.time, &rivals);
            // The large chart takes the mirror's place while it is open.
            mirror_visible = mirror.enabled && wake_room_deathmatch(net) && net->own_visible
                && minimap_mode != BOAT_MINIMAP_CHART;
        }
#endif
        if (course && !session.runs.playing && session.runs.ghost_visible
            && session.runs.opponent.complete) {
            double fade = 1
                - fmax(0,
                    session.course.elapsed - session.runs.opponent.splits[BOAT_COURSE_GATES - 1]);
            if (fade > 0
                && boat_replay_sample(
                    &session.runs.opponent, session.course.elapsed, &ghost, NULL)) {
                boat_replay_animate_flag(&session.runs.opponent, &ghost, &ghost_flag, &ghost_cloth);
                ghost_view = &ghost;
                ghost_view_flag = &ghost_cloth;
                ghost_opacity = .5f * (float)fade;
            }
        }
        metrics.course_replay_ms += (float)((boat_profile_time(true) - ghost_started_at) * 1000.0);
        double scene_started_at = boat_profile_time(true);
        unsigned long long performance_frame = performance_serial++;
        bool performance_timed = performance_capture && gpu_enabled
            && boat_gpu_timer_begin(&performance_timer, performance_frame);
        // A joined room may select a location whose pack the browser has not fetched yet.
        if (!scenery_ready(view_world->definition, assets)) {
            fprintf(stderr, "Cannot load the %s scenery: %s.\n", view_world->definition->name,
                boat_scenery_cause_text(boat_scenery_last_cause()));
            result = 1;
            break;
        }
        if (gpu_enabled) {
            boat_gpu_draw_scene(&gpu, view, view_presentation, view_world, camera_settings, &rivals,
                ghost_view, ghost_view_flag, ghost_opacity);
            if (gpu.failed) {
                fprintf(
                    stderr, "GPU renderer failed; see the message above. Try --renderer cpu.\n");
                result = 1;
                break;
            }
        } else if (!boat_draw_scene(&renderer, &cpu_view, pixels, width, height, view,
                       view_presentation, view_world, camera_settings, &rivals, ghost_view,
                       ghost_view_flag, ghost_opacity)) {
            result = 1;
            break;
        }
        if (performance_timed) {
            rlDrawRenderBatchActive();
            boat_gpu_timer_end();
        }
        if (!gpu_enabled)
            UpdateTexture(texture, pixels);
        if (mirror_visible) {
            boat_rearview_set_lighting(&mirror, daylight_phase, lighting_hour, lighting_hour_set);
            if (!boat_rearview_update(&mirror, gpu_enabled ? &gpu : NULL, view, view_presentation,
                    view_world, &rivals)) {
                result = 1;
                break;
            }
        }
        metrics.snapshot_render_ms = (float)((boat_profile_time(true) - scene_started_at) * 1000.0);
        if (profiler_visible && current_frame_started_at >= next_snapshot_time) {
            snapshot = profiler_snapshot_ex(&profiler, (float)live_view.time, size,
                boat_rect_from_rl(destination),
                (ProfilerHostInfo) {
                    .fps = GetFPS(),
                    .monitor_refresh_rate = GetMonitorRefreshRate(GetCurrentMonitor()),
                    .window_width = GetScreenWidth(),
                    .window_height = GetScreenHeight(),
                    .render_width = GetRenderWidth(),
                    .render_height = GetRenderHeight(),
                });
            boat_snapshot = boat_profile_snapshot(&boat_profile);
            snapshot.scene_label = location->name;
            snapshot.renderer_label = !gpu_enabled ? "CPU"
                : gpu_aa                           ? "GPU 4x SSAA"
                : resolution == BOAT_RESOLUTION_2X
                ? (boat_gpu_hdr_active(&gpu) ? "GPU 2x HDR" : "GPU 2x")
                : boat_gpu_hdr_active(&gpu) ? (resolution ? "GPU high HDR" : "GPU HDR")
                : resolution                ? "GPU high"
                                            : "GPU";
            snapshot.texture_upload_kib
                = gpu_enabled ? (objects ? 4 : 0) : snapshot.framebuffer_kib;
            next_snapshot_time = current_frame_started_at + 0.25;
        }
        double present_started_at = boat_profile_time(true);
        // High resolution draws the HUD over a transparent frame, accumulating premultiplied
        // alpha, and composites it over the full-size scene; low draws the scene into the frame.
        bool hud_overlay = gpu_enabled && resolution != BOAT_RESOLUTION_LOW;
        int hw = width * hud_scale, hh = height * hud_scale; // The HUD's own grid.
        BeginTextureMode(frame_target);
        if (hud_overlay) {
            boat_screen_begin_overlay();
        } else {
            ClearBackground((Color) { 14, 23, 32, 255 });
            DrawTexturePro(texture,
                (Rectangle) { 0, 0, gpu_enabled ? -width : width, gpu_enabled ? -height : height },
                (Rectangle) { 0, 0, width, height }, (Vector2) { 0 }, 0, WHITE);
        }
        BoatUiCanvas hud_canvas = boat_ui_canvas_rl_current(hw, hh);
        boat_hud_draw_canvas(&hud_canvas,
            (BoatHudTelemetry) { .speed_mps = hypotf(view->boat.velocity.x, view->boat.velocity.y),
                .thrust = view->boat.throttle,
                .steering = view->boat.wheel,
                .precision = precision,
                .reset_progress = reset_hold.seconds / BOAT_RESET_HOLD_SECONDS },
            hw, hh > hw ? hh - ((mobile_buttons & 16) ? 2 * mobile_button_height + 24 : 80) : hh);
        if (work_mode)
            wake_work_hud_canvas(&hud_canvas, &work,
                &(WakeWorkProjection) { .view = view,
                    .presentation = view_presentation,
                    .world = view_world,
                    .camera = camera_settings },
                hw, hh);
        minimap.room_marks = live_view.marks;
        const BoatImage *chart = boat_minimap_compose(&minimap, minimap_mode,
            networked ? NULL : &session.voyage, view->boat.position, view->boat.heading);
        Rectangle minimap_bounds
            = boat_rect_to_rl(boat_minimap_bounds(&minimap, minimap_mode, hw, hh));
        if (chart) {
            Rectangle bounds = minimap_bounds;
            UpdateTexture(minimap_textures[minimap_mode], chart->pixels);
            BoatUiTexture mtex = boat_ui_texture_from_rl(minimap_textures[minimap_mode]);
            boat_ui_canvas_draw_texture(&hud_canvas, mtex,
                (BoatRect) { 0, 0, (float)mtex.width, (float)mtex.height },
                (BoatRect) { bounds.x, bounds.y, bounds.width, bounds.height },
                (BoatColor) { 255, 255, 255, 255 }, false);
        }
#ifdef PROTEUS_BOAT_NET
        if (net)
            wake_room_combat_hud_canvas(
                &hud_canvas, net, hw, hh, view, view_presentation, view_world, camera_settings);
#endif
        if (mirror_visible)
            boat_rearview_draw(&mirror, hw);
        int hint_top = mirror_visible ? BOAT_REARVIEW_BOTTOM + 12 : 4;
        BoatColor hint_ink = { 218, 223, 202, 255 };
        BoatColor amber_ink = { 233, 180, 104, 255 };
        if (!(mobile_buttons & 16) && mouse_driving && !menu.open)
            boat_ui_canvas_text(&hud_canvas,
                mouse_captured ? "MOUSE / P: MENU" : "MOUSE / CLICK TO CAPTURE", 4, hint_top, 10,
                hint_ink);
        else if (!(mobile_buttons & 16) && !menu.open)
            boat_ui_canvas_text(&hud_canvas, "P: MENU", 4, hint_top, 10, hint_ink);
        if (mouse_unavailable)
            boat_ui_canvas_text(
                &hud_canvas, "MOUSE UNAVAILABLE / A/D / P: MENU", 4, hint_top, 10, hint_ink);
        if (review_label_frames > 0 && review_label) {
            --review_label_frames;
            boat_ui_canvas_text(&hud_canvas, review_label, 4, hh - 76, 10, amber_ink);
        }
        if (!networked && !session.runs.playing
            && (time_speed_index != BOAT_TIME_NORMAL || session.runs.practice)) {
            char time_label[64];
            snprintf(time_label, sizeof(time_label), "TIME %.2gx%s",
                boat_time_rate(time_speed_index), session.runs.practice ? " / PRACTICE" : "");
            boat_ui_canvas_text(&hud_canvas, time_label, 4, hh - 64, 10, amber_ink);
        }
        BeginMode2D((Camera2D) { .zoom = (float)hud_scale });
        draw_touch_controls(width, height, destination, active && !demo && !session.runs.playing,
            mobile_buttons, mobile_button_height);
        EndMode2D();
        if (hud_overlay)
            boat_screen_end_overlay();
        EndTextureMode();
        BeginDrawing();
        ClearBackground((Color) { 14, 23, 32, 255 });
        if (hud_overlay)
            boat_screen_present_overlay(&layout, texture, frame_target.texture);
        else
            DrawTexturePro(frame_target.texture, (Rectangle) { 0, 0, width, -height }, destination,
                (Vector2) { 0 }, 0, WHITE);
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        BoatUiCanvas screen_canvas = boat_ui_canvas_rl_current(sw, sh);
        const char *notice = NULL;
#ifdef PROTEUS_BOAT_NET
        if (networked) {
            float fade = wake_room_fade(net);
            if (fade > 0)
                boat_ui_canvas_fill_rect_i(&screen_canvas, 0, 0, sw, sh,
                    (BoatColor) {
                        14, 23, 32, (uint8_t)roundf(fminf(fmaxf(fade, 0.0f), 1.0f) * 255.0f) });
            notice = wake_room_notice(net);
        }
#endif
        BoatColor skyblue = { 102, 191, 255, 255 }, orange = { 255, 161, 0, 255 },
                  white = { 245, 245, 245, 255 };
        boat_course_hud_canvas(&screen_canvas, &view->course, view->boat.position, sw);
        if (!networked)
            boat_voyage_hud_canvas(
                &screen_canvas, &session.voyage, &session.boat, live_view.time, sw);
        if (plugin_active && plugin.authoring)
            wake_plugin_draw_canvas(
                &screen_canvas, &plugin, 12, (int)destination.y + (height - 48) * scale - 20);
        const char *discovered = !networked ? wake_discovery_update(&discoveries, location->map,
                                                  view->boat.position, live_view.time)
                                            : NULL;
        if (discovered) {
            char disc_line[128];
            snprintf(disc_line, sizeof(disc_line), "%s / %s", location->title, discovered);
            boat_ui_canvas_text(&screen_canvas, disc_line, 12, 64, 16, skyblue);
        }
        if (notice)
            boat_ui_canvas_text(&screen_canvas, notice, 12, 36, 20, orange);
        else if (view->boat.motion_state == BOAT_CAPSIZED)
            boat_ui_canvas_text(&screen_canvas, "CAPSIZED / HOLD BACKSPACE 1s", 12, 36, 20, orange);
        else if (view->boat.motion_state == BOAT_AIRBORNE)
            boat_ui_canvas_text(&screen_canvas, "AIRBORNE", 12, 36, 16, skyblue);
        else if (view->boat.motion_state == BOAT_LANDING)
            boat_ui_canvas_text(&screen_canvas, "LANDING", 12, 36, 16, skyblue);
        if (course)
            course_runs_hud_canvas(&screen_canvas, &session.runs, view, ghost_view, sw);
        if (networked) {
#ifdef PROTEUS_BOAT_NET
            boat_ui_canvas_text(&screen_canvas, wake_room_status(net), 12,
                (int)destination.y + (height - 48) * scale - 16, 12, skyblue);
            int match_top = mirror_visible
                ? (int)destination.y + (BOAT_REARVIEW_BOTTOM + 2) * scale / hud_scale
                : 12;
            int roster_top = mirror_visible ? match_top + 28 : 12;
            if (minimap_mode == BOAT_MINIMAP_CORNER) // The roster continues below the map.
                roster_top = (int)fmaxf((float)roster_top,
                    destination.y
                        + (minimap_bounds.y + minimap_bounds.height + 2) * scale / hud_scale);
            int feed_top = wake_room_draw_roster_canvas(&screen_canvas, net, sw - 12, roster_top);
            int objective_bottom
                = wake_room_draw_objective_canvas(&screen_canvas, net, sw - 12, feed_top + 8);
            feed_top = objective_bottom > feed_top + 8 ? objective_bottom : feed_top;
            wake_room_draw_match_canvas(
                &screen_canvas, net, sw, sh, match_top, feed_top + 8, active && IsKeyDown(KEY_TAB));
            wake_room_draw_race_canvas(
                &screen_canvas, net, sw, sh, feed_top + 8, active && IsKeyDown(KEY_TAB));
#endif
        } else if (!IsWindowFocused() && !menu.open)
            boat_ui_canvas_text(&screen_canvas, "PAUSED", 12, 12, 20, white);
#ifndef __EMSCRIPTEN__
        if (harbour.inspect && !profiler_visible && !menu.open && !help_visible)
            wake_harbour_draw_canvas(
                &screen_canvas, &harbour, scale, boat_time_rate(time_speed_index));
#endif
        if (profiler_visible)
            profiler_draw_canvas(&screen_canvas, &profiler, &snapshot, size);
        if (profiler_visible)
            boat_profile_draw_canvas(&screen_canvas, &boat_snapshot, 12, 355);
        if (performance_notice[0] && GetTime() < performance_notice_until)
            boat_ui_canvas_text(&screen_canvas, performance_notice, 12, 40, 10, white);
        if (menu.open) {
            boat_ui_canvas_fill_rect_i(
                &screen_canvas, 0, 0, sw, sh, (BoatColor) { 8, 15, 22, 120 });
            boat_menu_draw(&menu, menu_camera, mouse_steering, networked);
        }
        if (help_visible) {
            bool deathmatch = false, race = false;
#ifdef PROTEUS_BOAT_NET
            deathmatch = networked && wake_room_deathmatch(net);
            race = networked && wake_room_race(net);
#endif
            draw_help(course, !networked && session.voyage.route, boat_minimap_ready(&minimap),
                deathmatch, race, networked, plugin_active && plugin.authoring, work_mode);
        }
        if (console.open) {
            // Console stays above the HUD, in the same integer-scaled pixel grid as the frame.
            // High resolution's frame holds only the HUD, so there is no low-resolution scene
            // to blur beneath the panel.
            Camera2D console_camera = { .offset = { destination.x, destination.y }, .zoom = scale };
            BeginMode2D(console_camera);
            wake_console_draw(&console, width, height,
                gpu_enabled && !hud_overlay ? &frame_target.texture : NULL);
            EndMode2D();
        }
        if (frame_capture && frames + 1 == frame_limit) {
            rlDrawRenderBatchActive(); // Draw what is batched before reading it back.
            Image window = LoadImageFromScreen(); // The presented window, HUD included.
            if (!ExportImage(window, frame_capture))
                result = 1;
            UnloadImage(window);
        }
        frame_pacer_wait(&pacer);
        EndDrawing();
        metrics.present_ms = (float)((boat_profile_time(true) - present_started_at) * 1000.0);
        metrics.frame_ms = (float)((boat_profile_time(true) - frame_started_at) * 1000.0);
        if (performance_capture) {
            if (performance_segment_map < 0)
                performance_segment_map = (int)view_world->definition->id;
            else if (performance_segment_map != (int)view_world->definition->id) {
                performance_segment_map = (int)view_world->definition->id;
                boat_capture_segment(&capture);
            }
            BoatCaptureSample sample = {
                .time = boat_profile_time(true),
                .serial = performance_frame,
                .interval_ms = previous_performance_start >= 0
                    ? (float)((current_frame_started_at - previous_performance_start) * 1000.0)
                    : 0,
                .frame_ms = metrics.frame_ms,
                .simulation_ms = metrics.simulation_ms,
                .physics_ms = metrics.physics_ms,
                .audio_ms = metrics.audio_ms,
                .render_ms = metrics.snapshot_render_ms,
                .present_ms = metrics.present_ms,
                .discarded_ms = metrics.discarded_active_ms,
                .ticks = metrics.ticks,
                .map = view_world->definition->id,
                .preset = gpu_aa                         ? 1
                    : resolution == BOAT_RESOLUTION_2X   ? 3
                    : resolution == BOAT_RESOLUTION_HIGH ? 2
                                                         : 0,
                .segment = capture.segment,
                .x = session.boat.position.x,
                .z = session.boat.position.y,
                .heading = session.boat.heading,
                .camera_heading = session.presentation.camera_heading,
                .speed = Vector2Length(boat_vec2_to_rl(session.boat.velocity)),
                .focused = IsWindowFocused(),
                .active = active,
                .paused = !active,
                .gpu_pending = performance_timed,
            };
            if (gpu_enabled) {
                WaterfrontGpuCount total = waterfront_gpu_stats_total(&gpu.scene.stats);
                sample.app_submissions = total.submissions;
                sample.scene_triangles = total.triangles;
                for (int pass = 0; pass < WATERFRONT_GPU_PASS_COUNT && pass < BOAT_CAPTURE_PASSES;
                    ++pass)
                    for (int group = 0;
                        group < WATERFRONT_GPU_GROUP_COUNT && group < BOAT_CAPTURE_GROUPS;
                        ++group) {
                        WaterfrontGpuCount count = gpu.scene.stats.mesh[pass][group];
                        sample.pass_submissions[pass] += count.submissions;
                        sample.pass_triangles[pass] += count.triangles;
                        sample.group_submissions[group] += count.submissions;
                        sample.group_triangles[group] += count.triangles;
                    }
            }
            const BoatWakeObjects *pool = objects ? object_study_wakes(objects) : NULL;
            if (pool) {
                sample.wake_live = pool->live;
                sample.wake_peak_live = pool->peak_live;
                sample.wake_emitters = BOAT_OBJECT_BOATS;
            }
            sample.traffic_wake_live
                = objects && objects->traffic_enabled ? objects->traffic.live : 0;
            boat_capture_add(&capture, &sample);
            if (lighting_review.state)
                wake_lighting_review_frame(&lighting_review, &sample, wake_work_view(&work)->tick,
                    wake_work_view(&work)->lighting_hours,
                    wake_work_view(&work)->lighting_cycle_seconds, boat_time_rate(time_speed_index),
                    work.lighting_cycle, gpu_enabled ? NULL : &renderer);
            previous_performance_start = current_frame_started_at;
            boat_gpu_timer_poll(
                &performance_timer, performance_query_complete, &performance_query, false);
            if (performance_request) {
                char directory[4096], destination[4096];
                if (!wake_performance_default_directory(directory, sizeof(directory)))
                    snprintf(directory, sizeof(directory), ".");
                wake_performance_default_name(directory, destination, sizeof(destination), true);
                WakePerformanceInfo info = {
                    .capture_kind = demo || screenshot || frame_limit ? "scripted" : "live",
                    .map_name = view_world->definition->name,
                    .preset_name = presentation_preset(gpu_aa, resolution, &gpu),
                    .vsync = vsync,
                    .aa = gpu_aa,
                    .fullscreen = IsWindowFullscreen(),
                    .waves = waves,
                    .wake_objects = objects != NULL,
                    .lighting = gpu_enabled,
                    .shadows = gpu_enabled,
                    .reflections = gpu_enabled,
                    .window_width = GetScreenWidth(),
                    .window_height = GetScreenHeight(),
                    .render_width = GetRenderWidth(),
                    .render_height = GetRenderHeight(),
                    .scene_width = gpu_enabled ? gpu.target.texture.width : width,
                    .scene_height = gpu_enabled ? gpu.target.texture.height : height,
                    .reflection_width = gpu_enabled ? gpu.scene.reflection.texture.width : 0,
                    .reflection_height = gpu_enabled ? gpu.scene.reflection.texture.height : 0,
                    .monitor_refresh_hz = GetMonitorRefreshRate(GetCurrentMonitor()),
                };
                export_performance(
                    &capture, &info, destination, performance_notice, sizeof(performance_notice));
                performance_notice_until = GetTime() + 10;
            }
        } else if (performance_request) {
            snprintf(performance_notice, sizeof(performance_notice),
                "Performance capture is disabled (--no-performance-capture)");
            performance_notice_until = GetTime() + 6;
        }
        boat_profile_add(&boat_profile, metrics);
        profiler_add(&profiler, metrics.frame_ms, metrics.snapshot_render_ms, metrics.present_ms);
        ++frames;
#ifdef PROTEUS_BOAT_NET
        // Let the room spawn the boat only after the first frame has warmed up the renderer.
        // READY makes the authority queue reliable spawn and roster traffic; it must not land
        // during that first frame's shader and presentation work.
        if (networked && !net_ready_sent) {
            if (!wake_room_ready(net)) {
                result = 1;
                break;
            }
            net_ready_sent = true;
        }
#endif
    }
    if (work_mode) {
        wake_work_save_leave(&work); // Quitting, closing the window or returning to the title.
        wake_work_stop(&work);
    }
    if (performance_report) {
        if (!performance_capture || !capture.count) {
            fprintf(stderr, "No performance samples were captured; the report was not written.\n");
            result = 1;
        } else {
            WakePerformanceInfo info = {
                .capture_kind = demo || frame_limit ? "scripted" : "live",
                .map_name = view_world->definition->name,
                .preset_name = presentation_preset(gpu_aa, resolution, &gpu),
                .vsync = vsync,
                .aa = gpu_aa,
                .fullscreen = IsWindowFullscreen(),
                .waves = waves,
                .wake_objects = objects != NULL,
                .lighting = gpu_enabled,
                .shadows = gpu_enabled,
                .reflections = gpu_enabled,
                .window_width = GetScreenWidth(),
                .window_height = GetScreenHeight(),
                .render_width = GetRenderWidth(),
                .render_height = GetRenderHeight(),
                .scene_width = gpu_enabled ? gpu.target.texture.width : width,
                .scene_height = gpu_enabled ? gpu.target.texture.height : height,
                .reflection_width = gpu_enabled ? gpu.scene.reflection.texture.width : 0,
                .reflection_height = gpu_enabled ? gpu.scene.reflection.texture.height : 0,
                .monitor_refresh_hz = GetMonitorRefreshRate(GetCurrentMonitor()),
            };
            char written[4096], error[512];
            if (wake_performance_export(&capture, &info, performance_report, written,
                    sizeof(written), error, sizeof(error))) {
                printf("performance_report %s\n", written);
            } else {
                fprintf(stderr, "Performance report failed: %s\n", error);
                result = 1;
            }
        }
    }
cleanup:
    wake_work_stop(&work); // Idempotent; the window loop's exit already stopped it.
#ifdef PROTEUS_BOAT_NET
    if (local.local.stats.frames)
        fprintf(stdout,
            "Local session: generation %u, %llu ticks in %llu chunks (at most %u per frame), "
            "%llu restarts\n",
            (unsigned)local.local.generation, (unsigned long long)local.local.stats.ticks,
            (unsigned long long)local.local.stats.chunks, local.local.stats.max_chunks,
            (unsigned long long)local.local.stats.restarts);
    wake_local_close(&local);
    if (plugin.authority)
        wake_plugin_attach(&plugin, NULL);
    local.local.stats = (BoatLocalStats) { 0 };
#endif
    if (lighting_review.state) {
        if (performance_timer.supported)
            boat_gpu_timer_poll(
                &performance_timer, performance_query_complete, &performance_query, true);
        if (!wake_lighting_review_end(&lighting_review))
            result = 1;
    }
    study_mouse_steering = mouse_steering;
    if (objects) {
        const BoatWakeObjects *pool = object_study_wakes(objects);
        fprintf(stdout,
            "Wake objects: %llu ticks; %u live (peak %u / %d); %llu emitted, "
            "%llu expired; %zu bytes; lifetime %u ticks, crest %.2f m\n",
            (unsigned long long)pool->tick, pool->live, pool->peak_live, BOAT_OBJECT_CAPACITY,
            (unsigned long long)pool->emitted, (unsigned long long)pool->expired, sizeof(*pool),
            object_life, object_height);
    }
    wake_music_set_session_music(&wake_music, NULL, 0, false);
    boat_plugin_music_release(world_music);
    world_music = NULL;
    wake_music_set_room_music(&wake_music, NULL);
    boat_plugin_music_release(room_music);
    room_music = NULL;
    boat_music_catalog_destroy(&music_catalog);
    wake_music_close(&wake_music);
    boat_audio_destroy(&audio);
#ifdef PROTEUS_BOAT_NET
    if (net)
        wake_room_close(net);
#if !defined(__EMSCRIPTEN__)
    net_host_stop(&net_host); // After leaving, so the room says goodbye to the others only.
#endif
#endif
#if !defined(__EMSCRIPTEN__)
    if (bridge_path)
        wake_bridge_close(&bridge);
#endif
    if (plugin_active) {
        wake_plugin_close(&plugin, &session);
        boat_plugin_host_destroy(&plugin.host);
    }
    boat_session_flush(&session);
    boat_session_destroy(&session);
    if (performance_timer.supported)
        boat_gpu_timer_destroy(&performance_timer);
    if (window_ready) {
        wake_console_unload();
        boat_ui_unload();
        (void)wake_mouse_capture(false, false, mouse_captured);
        wake_touch_session(false);
        boat_rearview_destroy(&mirror);
        for (int mode = 0; mode < BOAT_MINIMAP_MODES; ++mode)
            if (minimap_textures[mode].id)
                UnloadTexture(minimap_textures[mode]);
        if (frame_target.id)
            UnloadRenderTexture(frame_target);
        if (gpu_enabled)
            boat_gpu_destroy(&gpu);
        else if (texture.id)
            UnloadTexture(texture);
        if (window_owned)
            CloseWindow();
        else
            wake_app_title_resume();
    }
    boat_minimap_destroy(&minimap);
    boat_cpu_view_destroy(&cpu_view);
    for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
        boat_world_resources_destroy(&worlds[i]);
    if (!wake_world_leave()) // After every session, view and chart of it; reports the bug.
        result = 1;
    if (!boat_scenery_unload()) // After every view that borrowed it.
        fprintf(stderr, "Scenery release refused: %s.\n",
            boat_scenery_cause_text(boat_scenery_last_cause()));
    renderer3d_destroy(&renderer);
    free(pixels);
    return result;
invalid:
    usage();
    return 1;
}

// Reserve space for the common graphics choices in addition to the session options.
enum { TITLE_SESSION_ARGS = 20 };

// Single player from the title: free boating, as the macOS app used to start, or the basin trial,
// which has no current or crossing wake. EXTRA options follow the title's own.
static int title_single(const BoatTitleSettings *settings, int extra_count, char **extra)
{
    char **arguments
        = calloc(TITLE_SESSION_ARGS + BOAT_TITLE_GRAPHICS_ARGS + (size_t)extra_count + 1,
            sizeof(*arguments));
    if (!arguments)
        return 1;
    arguments[0] = "wake_velocity";
    int count = 1;
    // WORKING HARBOUR runs its package's work session, which refuses the free-ride options.
    bool working_harbour = settings->location == BOAT_LOCATION_OUTER
        && settings->outer_content == BOAT_TITLE_OUTER_WORKING_HARBOUR;
    if (working_harbour) {
        // Starting New over an unavailable save sets it aside instead of overwriting it.
        if (settings->work_new) {
            BoatTitleSave slot;
            wake_work_title_scan(settings->data_dir, &slot);
            if (slot.present && !slot.available)
                wake_work_title_set_aside(&slot);
        }
        arguments[count++] = "--package"; // The package names its location.
        arguments[count++] = (char *)boat_title_outer_package(BOAT_TITLE_OUTER_WORKING_HARBOUR);
        if (settings->work_new)
            arguments[count++] = "--new";
        if (settings->data_dir) {
            arguments[count++] = "--data-dir";
            arguments[count++] = (char *)settings->data_dir;
        }
    } else if (boat_title_world(settings)) {
        arguments[count++] = "--world";
        arguments[count++] = boat_title_world(settings)->id;
    } else if (settings->location >= BOAT_LOCATION_COUNT)
        arguments[count++] = "--course";
    else {
        if (settings->location != BOAT_LOCATION_ARCHIPELAGO) {
            arguments[count++] = "--current";
            arguments[count++] = "--crossing-wake";
        }
        arguments[count++] = "--location";
        arguments[count++] = (char *)boat_location(settings->location)->name;
    }
    bool grodan = false;
    if (!working_harbour && settings->location == BOAT_LOCATION_OUTER && settings->outer_content) {
        arguments[count++] = "--package";
        arguments[count++] = (char *)boat_title_outer_package(settings->outer_content);
        grodan = settings->outer_content == BOAT_TITLE_OUTER_GRODAN;
    }
    if (!working_harbour && settings->waves)
        arguments[count++] = "--waves";
    count += boat_title_graphics_cli(settings, arguments + count);
    if (!working_harbour) {
        // GRODAN TOUR is the Grodan's, whatever livery the player keeps; CANAL TOUR keeps it.
        arguments[count++] = "--skin";
        arguments[count++] = (char *)boat_skin_name(grodan ? BOAT_SKIN_GRODAN : settings->skin);
    }
    arguments[count++] = "--soundtrack";
    arguments[count++] = (char *)boat_music(settings->soundtrack)->id;
    const char *lighting_option, *lighting_value;
    // Working Harbour owns a saved cycle. Skerry Reach uses a simulation-time cycle when
    // the title keeps the default Day choice; explicit CLI light and other title choices win.
    // So do the pack worlds.
    bool archipelago_default
        = (settings->location == BOAT_LOCATION_ARCHIPELAGO || boat_title_world(settings))
        && settings->lighting == BOAT_TITLE_LIGHTING_DAY;
    if (!working_harbour && !archipelago_default
        && boat_title_lighting_cli(
            settings->lighting, extra_count, extra, &lighting_option, &lighting_value)) {
        arguments[count++] = (char *)lighting_option;
        arguments[count++] = (char *)lighting_value;
    }
    if (settings->mouse_steering)
        arguments[count++] = "--mouse-steering";
    for (int i = 0; i < extra_count; ++i)
        arguments[count++] = extra[i];
    arguments[count] = NULL;
    study_mouse_steering = settings->mouse_steering;
    int result = study(count, arguments);
    free(arguments);
    return result;
}

// --title-start PLACE [OPTIONS]: the title's START with default settings and no menu, so a test
// proves that every PLACE the panel offers opens. PLACE is basin, outer, outer-standard,
// archipelago, outer-harbor-life, outer-grodan, outer-canal-tour, outer-working-harbour,
// basin-trial or a registered world's id.
static int title_start(int argc, char **argv)
{
    BoatTitleSettings settings;
    boat_title_defaults(&settings);
    settings.worlds = registry();
    const char *place = argv[2];
    const BoatWorldDefinition *location = boat_location_find(place);
    bool known = location != NULL;
    if (location)
        settings.location = location->id;
    else if (!strcmp(place, "basin-trial")) {
        settings.location = BOAT_LOCATION_COUNT;
        known = true;
    } else if (!strncmp(place, "outer-", 6))
        for (unsigned i = 0; i < BOAT_TITLE_OUTER_CONTENTS; ++i)
            if (!strcmp(place + 6, boat_title_outer_content(i))) {
                settings.location = BOAT_LOCATION_OUTER;
                settings.outer_content = i;
                known = true;
            }
    known = known || boat_title_select_world(&settings, place);
    if (!known) {
        fprintf(stderr, "--title-start: unknown place %s.\n", place);
        return 1;
    }
    // Low smoothing is only a default. Let study validate the original options, including
    // an explicit --gpu-aa in either order with enlarged resolution or HDR.
    BoatResolution resolution = settings.resolution;
    bool hdr = false;
    for (int i = 3; i + 1 < argc; ++i) {
        if (!strcmp(argv[i], "--resolution"))
            boat_resolution_parse(argv[++i], &resolution);
        else if (!strcmp(argv[i], "--hdr"))
            hdr = !strcmp(argv[++i], "on");
    }
    if (resolution != BOAT_RESOLUTION_LOW || hdr)
        settings.smooth_edges = false;
    return title_single(&settings, argc - 3, argv + 3);
}

#ifdef PROTEUS_BOAT_NET
// Join the address, or (HOST) start a room with the title's host settings and join that.
static int title_join(BoatTitleSettings *settings, bool host)
{
    char *arguments[TITLE_SESSION_ARGS + BOAT_TITLE_GRAPHICS_ARGS + 1] = { "wake_velocity",
        "--name", settings->name, "--soundtrack", (char *)boat_music(settings->soundtrack)->id };
    int count = 5;
    const char *lighting_option, *lighting_value;
    if (boat_title_lighting_cli(settings->lighting, 0, NULL, &lighting_option, &lighting_value)) {
        arguments[count++] = (char *)lighting_option;
        arguments[count++] = (char *)lighting_value;
    }
    if (host) {
        arguments[count++] = "--host";
        arguments[count++] = (char *)boat_title_host_mode(settings->host_mode);
        if (settings->host_mode != BOAT_TITLE_HOST_RACE
            && settings->host_mode != BOAT_TITLE_HOST_HUNT) {
            arguments[count++] = "--location";
            arguments[count++] = (char *)boat_location(settings->host_location)->name;
        }
        if (settings->host_waves)
            arguments[count++] = "--waves";
    } else {
        arguments[count++] = "--connect";
        arguments[count++] = settings->address;
    }
    if (settings->mouse_steering)
        arguments[count++] = "--mouse-steering";
    count += boat_title_graphics_cli(settings, arguments + count);
    wake_room.failure[0] = 0;
    study_mouse_steering = settings->mouse_steering;
    int result = study(count, arguments);
    if (wake_room.failure[0])
        snprintf(settings->message, sizeof(settings->message), "%s", wake_room.failure);
    else if (result)
        snprintf(settings->message, sizeof(settings->message),
            host ? "Could not host a room." : "Could not join that address.");
    return result;
}
#endif

// A launch without arguments (including Finder) opens the title; it returns there after each
// session. Explicit options enter their session directly, keeping scripted checks unchanged.
int main(int argc, char **argv)
{
    // Apply to every entry path, including sessions launched from the title.
    for (int i = 1; i < argc;) {
        if (strcmp(argv[i], "--no-audio") != 0) {
            ++i;
            continue;
        }
        study_no_audio = true;
        for (int j = i; j < argc; ++j)
            argv[j] = argv[j + 1];
        --argc;
    }
#if !defined(__EMSCRIPTEN__)
    if (argc == 2 && !strcmp(argv[1], "--plugin-stage-worker"))
        return boat_plugin_stage_worker();
    if (argc == 2 && !strcmp(argv[1], "--plugin-query-worker"))
        return boat_plugin_query_worker();
#endif
#if defined(PROTEUS_BOAT_NET) && !defined(__EMSCRIPTEN__)
    if (argc > 1 && !strcmp(argv[1], "--serve"))
        return boat_server_main(argc - 1, argv + 1); // A hosted room: no window, audio or assets.
#endif
    if (argc > 2 && !strcmp(argv[1], "--title-start"))
        return title_start(argc, argv);
#if !defined(__EMSCRIPTEN__)
    // Native --renderer sdl --title --screenshot FILE [OPTIONS] (in either order) renders the
    // title screen through proteus_sdl_shell + proteus_gpu_sdl without opening a raylib window.
    bool title_sdl = false;
    bool has_title_flag = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--title"))
            has_title_flag = true;
        else if (!strcmp(argv[i], "--renderer") && i + 1 < argc && !strcmp(argv[i + 1], "sdl")) {
            title_sdl = true;
            ++i;
        }
    }
    if (title_sdl && has_title_flag) {
        for (int i = 1; i < argc;) {
            if (!strcmp(argv[i], "--renderer") && i + 1 < argc && !strcmp(argv[i + 1], "sdl")) {
                for (int j = i; j + 1 < argc; ++j)
                    argv[j] = argv[j + 2];
                argc -= 2;
                continue;
            }
            ++i;
        }
    }
#endif
    bool capture = argc >= 4 && !strcmp(argv[1], "--title") && !strcmp(argv[2], "--screenshot");
    bool touch_menu = argc == 3 && !strcmp(argv[1], "--title") && !strcmp(argv[2], "--touch-menu");
    if (argc != 1 && !(argc == 2 && !strcmp(argv[1], "--title")) && !capture && !touch_menu)
        return study(argc, argv);
    BoatTitleSettings settings;
    boat_title_load(&settings, registry());
    settings.touch = touch_menu;
    BoatTitleCapture capture_options = { 0 };
    if (capture) {
        for (int i = 4; i < argc; ++i) {
            if (!strcmp(argv[i], "--graphics"))
                capture_options.graphics = true;
            else if (!strcmp(argv[i], "--nordic"))
                capture_options.nordic = true;
            else if (!strcmp(argv[i], "--resolution") && i + 1 < argc) {
                if (!boat_resolution_parse(argv[++i], &settings.resolution))
                    return 1;
            } else if (!strcmp(argv[i], "--solo"))
                capture_options.solo = true;
            else if (!strcmp(argv[i], "--ask")) {
                capture_options.ask = true;
                capture_options.solo = true;
            } else if (!strcmp(argv[i], "--save-mode") && i + 1 < argc) {
                const char *mode = argv[++i];
                if (!strcmp(mode, "continue"))
                    capture_options.save_mode = 0;
                else if (!strcmp(mode, "new"))
                    capture_options.save_mode = 1;
                else if (!strcmp(mode, "delete"))
                    capture_options.save_mode = 2;
                else {
                    fprintf(stderr, "--title --screenshot: unknown save mode %s.\n", mode);
                    return 1;
                }
            } else if (!strcmp(argv[i], "--content") && i + 1 < argc) {
                const char *name = argv[++i];
                bool found = false;
                for (unsigned content = 0; content < BOAT_TITLE_OUTER_CONTENTS; ++content)
                    if (!strcmp(name, boat_title_outer_content(content))) {
                        settings.location = BOAT_LOCATION_OUTER;
                        settings.outer_content = content;
                        found = true;
                        break;
                    }
                if (!found) {
                    fprintf(stderr, "--title --screenshot: unknown content %s.\n", name);
                    return 1;
                }
                capture_options.solo = true;
            } else if (!strcmp(argv[i], "--touch-menu"))
                settings.touch = true;
            else if (!strcmp(argv[i], "--data-dir") && i + 1 < argc)
                settings.data_dir = argv[++i];
            else {
                fprintf(stderr, "--title --screenshot: unknown option %s.\n", argv[i]);
                return 1;
            }
        }
    }
#if !defined(__EMSCRIPTEN__)
    if (title_sdl && capture) {
        bool ok = wake_sdl_title_screenshot(
            &settings, 2.5, argv[3], argc > 4 ? &capture_options : NULL);
        return ok ? 0 : 1;
    }
#endif
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(wake_app_window_flags(capture));
    int title_scale = boat_resolution_window_scale(settings.resolution);
    InitWindow(320 * title_scale, 200 * title_scale, "Wake Velocity");
    if (!IsWindowReady())
        return 1;
    if (capture) {
        bool ok = argc > 4 ? boat_title_screenshot_panel(&settings, 2.5, argv[3], &capture_options)
                           : boat_title_screenshot(&settings, 2.5, argv[3]);
        CloseWindow();
        return ok ? 0 : 1;
    }
    if (!study_no_audio)
        wake_app_title_open();
    wake_servers_start();
    SetWindowMinSize(320, 200);
    SetExitKey(KEY_NULL);
    for (BoatTitleChoice choice; (choice = boat_title_run(&settings)) != BOAT_TITLE_EXIT;) {
        boat_title_save(&settings);
        if (choice == BOAT_TITLE_SINGLE && title_single(&settings, 0, NULL))
            snprintf(settings.message, sizeof(settings.message), "%s",
                study_failure[0] ? study_failure : "Single player stopped.");
        boat_title_check_place(&settings); // A world whose pack was refused is no longer offered.
#ifdef PROTEUS_BOAT_NET
        if (choice == BOAT_TITLE_JOIN || choice == BOAT_TITLE_HOST)
            title_join(&settings, choice == BOAT_TITLE_HOST);
#else
        if (choice == BOAT_TITLE_JOIN || choice == BOAT_TITLE_HOST)
            snprintf(settings.message, sizeof(settings.message), "No multiplayer in this build.");
#endif
        settings.mouse_steering = study_mouse_steering; // Esc menu or M changes are remembered.
        if (WindowShouldClose())
            break;
    }
    boat_title_save(&settings); // Also keep settings changed just before Exit.
    wake_servers_stop();
    if (!study_no_audio)
        wake_app_title_close();
    CloseWindow();
    return 0;
}
