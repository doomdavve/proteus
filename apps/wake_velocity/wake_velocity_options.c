#include "wake_velocity/wake_velocity_options.h"
#include "core/boat_generated_world.h"
#include "net/boat_net_protocol.h"
#include "platform/cli_usage.h"
#include "render/boat_skin.h"
#include "render/waterfront_lighting.h"
#include "session/boat_replay.h"
#include "session/boat_time_control.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_language.h"
#include "wake_velocity/wake_velocity_plugin.h"
#include "wake_velocity/wake_velocity_work.h"
#include "wake_velocity/wake_village_boat.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

// D6 (ledger L8): developer studies run on the direct path in their own executable, wake_study,
// built from this file; the game names it instead of running them.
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
    cli_usage_line(stdout, "--touch-menu", "Use the layout and driving buttons for touch screens");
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
    cli_usage_line(stdout, "--world made/NAME", "A world you have made, e.g. made/stor-vik");
    cli_usage_line(stdout, "--wave-trial A|B|C|D",
        "With --world lofoten, compare storm, swell, sets and natural swell");
    cli_usage_line(stdout, "--trial-boat dinghy|plan-b", "Handling profile (default dinghy)");
    cli_usage_line(stdout, "--trial-scale N", "Wave amplitude multiplier (0.25..2, default 1)");
    cli_usage_line(stdout, "--trial-capsize", "Expose dinghy sides to waves (default in D)");
    cli_usage_line(stdout, "--trial-turn port|starboard", "Script a hard turn from 4 to 7 seconds");
    cli_usage_line(stdout, "--trial-throttle N", "Scripted trial throttle (0..1, default 1)");
    cli_usage_line(stdout, "--trial-wind DEG",
        "Trial D swell travel bearing in degrees (0 faces -Z, matching --start)");
    cli_usage_line(stdout, "--trial-wind-shift TO,START,DUR",
        "Trial D smooth wind shift to TO deg starting at START s over DUR s");
    cli_usage_line(stdout, "--pilot-trial dinghy|fishing|plan-b|plan-a",
        "HALVFEM with Pip knowing all the water; keeps nothing");
    cli_usage_line(stdout, "--boat-feel normal|sharp|fast",
        "HALVFEM: how the boats you are lent answer the helm; a trial");
    cli_usage_line(stdout, "--pilot-go PLACE", "Let him steer there without a key");
    cli_usage_line(stdout, "--pilot-cut", "And skip the rest after a few seconds");
    cli_usage_line(stdout, "--harbour-trace SECONDS",
        "With --world lofoten, replay 0..86400 seconds as JSONL without a window");
    cli_usage_line(stdout, "--harbour-inspect",
        "With --world lofoten, show fish stocks and decisions (F10, J/K history)");
    cli_usage_line(stdout, "--harbour-seed N", "Catch seed (uint32, default 2)");
    cli_usage_line(stdout, "", "--harbour-ground/--harbour-landing/--harbour-rack N (1..12)");
    cli_usage_line(stdout, "--harbour-hold N", "Hold capacity in fish (1..3)");
    cli_usage_line(stdout, "--world-pack FILE", "A world pack file named explicitly (developers)");
    cli_usage_line(stdout, "--terrain-patch FILE",
        "Experimental native solo terrain for a matching world pack");
    cli_usage_line(stdout, "--start X,Z[,DEGREES]|NAME",
        "Place the boat on mapped water (heading 0 faces -Z)");
    cli_usage_line(stdout, "", "NAME is a generated world's named start; R returns to it");
    cli_usage_line(stdout, "--skin NAME", "sweden|finland|denmark|norway|explorer|cabin|grodan");
    cli_usage_line(stdout, "", "default sweden; explorer and cabin have their own engines");
    cli_usage_line(stdout, "--soundtrack NAME",
        "auto|acid-wake|off (default auto: this place's music, else A little boat)");
    cli_usage_line(stdout, "--language en|sv", "What people speak in the villages (default en)");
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
    cli_usage_line(stdout, "--camera-height N", "4..36 (default 5)");
    cli_usage_line(stdout, "--fixed-fov", "Hold the 55-degree view instead of widening with speed");
    cli_usage_line(
        stdout, "--radio voice|captions|off", "Pip's radio (default voice with captions)");
    cli_usage_line(stdout, "--no-audio", "Disable all music and sound effects for this run");
    cli_usage_line(stdout, "--renderer gpu|cpu",
        "Renderer (default gpu, through SDL_GPU; sdl is the same). cpu is a slow reference");
    cli_usage_line(stdout, "--gpu", "Alias for --renderer gpu");
    cli_usage_line(
        stdout, "--nordic-reflections auto|half|full", "Reflection detail on Nordic water");
    cli_usage_line(stdout, "--nordic-ripples normal|soft|strong", "Nordic ripple strength");
    cli_usage_line(stdout, "--nordic-glints normal|dim|off", "Nordic sun glints");
    cli_usage_line(stdout, "--nordic-colour teal|blue|green", "Nordic water tint");
    cli_usage_line(stdout, "--nordic-stepping normal|fine|smooth", "Nordic pixel stepping");
    cli_usage_line(stdout, "--water-style classic|nordic",
        "Nordic by default on GPU in basin, outer and world packs. 'default' aliases classic.");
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
    cli_usage_line(stdout, "--map chart|close", "Start with the map open, as N does");
    cli_usage_line(stdout, "--ashore", "Go ashore by itself when calling at a place");
    cli_usage_line(stdout, "--performance-report PATH",
        "Write a performance bundle at exit (PATH must not exist)");
    cli_usage_line(stdout, "--visible-performance-report PATH",
        "Write the same bundle from a visible window with normal pacing");
    cli_usage_line(stdout, "--no-performance-capture", "Disable the rolling live capture");
    cli_usage_line(stdout, "--verbose",
        "Log startup, the window and GPU drivers, and world pack screenshot poses");

    cli_usage_section(stdout, "CAPTURES AND AUTOMATION");
    cli_usage_line(stdout, "--screenshot FILE", "Save a deterministic scripted frame");
    cli_usage_line(stdout, "", "CPU screenshots need no window; GPU ones need a context");
    cli_usage_line(stdout, "--title --screenshot FILE [OPTIONS]", "Capture the title screen");
    cli_usage_line(stdout, "--solo --ask --content NAME --world ID --save-mode MODE --data-dir DIR",
        "Title capture options; --save-mode is continue, new or delete");
    cli_usage_line(stdout, "--make --film SECONDS --seed N",
        "Title capture of NEW WORLD, or of a world being made after so long");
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
    cli_usage_line(stdout, "--data-dir DIR", "Keep runs, saves and charts here");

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
    cli_usage_line(stdout, "R, Shift+R", "Radio time and speed, repeat last call");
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

bool wake_supports_nordic(const BoatWorldDefinition *location, bool pack_world)
{
    return location->id == BOAT_LOCATION_BASIN || location->id == BOAT_LOCATION_OUTER || pack_world;
}

// Some diagnostics stand alone. For syntax and combination errors also show the usage.
static bool usage_error(void)
{
    usage();
    return false;
}

static bool resolve_world(WakeLaunchOptions *o)
{
    // A pack world is free boating in its own water: every other mode names its reason.
    o->pack_world = o->world_id || o->world_file;
    if (o->terrain && !o->pack_world) {
        fprintf(stderr, "--terrain-patch requires --world or --world-pack.\n");
        return false;
    }
    if (o->world_id && o->world_file) {
        fprintf(stderr, "--world names a registered world; it cannot take --world-pack.\n");
        return usage_error();
    }
    if (o->pack_world) {
        const char *refusal = wake_world_refusal(&(WakeWorldModes) { .location = o->location_set,
            .room = o->connect_to || o->host_mode || o->host_port,
            .course = o->course,
            .recording = o->export_path,
            .plugin = o->plugin_path || o->bridge_path,
            .package = o->package_id,
            .work = o->save_path || o->fresh_work || o->save_now,
            .study = o->player_wake_set || o->object_crossing });
        if (refusal) {
            fprintf(stderr, "%s\n", refusal);
            return false;
        }
        // What the options below are checked against, until the pack replaces it.
        o->location = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    }
    return true;
}

static bool resolve_work_mode(WakeLaunchOptions *o)
{
    // A working harbour is a package like any other: a free package with work sites, named by
    // --plugin DIR or --package ID, runs the work session.
    if (o->plugin_path && o->package_id) {
        fprintf(stderr, "--plugin is the file-based authoring path; it cannot take --package.\n");
        return usage_error();
    }
    o->work_mode = o->plugin_path ? wake_work_probe_directory(o->plugin_path)
                                  : o->package_id && wake_work_probe_catalog(o->package_id);
    return true;
}

static bool check_session_time(const WakeLaunchOptions *o)
{
    if ((o->time_set && !o->screenshot && !o->save_now) || (o->screenshot && o->frame_limit))
        return usage_error();
    if (o->demo_idle
        && (!(o->screenshot || o->demo) || o->connect_to || o->host_mode || o->work_mode
            || o->replay_path || o->ghost_path || o->course || o->object_crossing)) {
        fprintf(stderr, "--demo-idle needs a solo free/voyage --demo or --screenshot.\n");
        return usage_error();
    }
    if (o->clock_set && (o->connect_to || o->host_mode)) {
        fprintf(stderr, "--clock is for solo live play; a room keeps its own time.\n");
        return usage_error();
    }
    if (o->time_scale_set && (o->connect_to || o->host_mode)) {
        fprintf(stderr, "--time-scale is for solo live play; a room keeps its own time.\n");
        return usage_error();
    }
    return true;
}

static bool resolve_host(WakeLaunchOptions *o)
{
    if (!o->host_mode)
        return true;
    if (!boat_net_room_location(o->location->id)) {
        fprintf(stderr, "%s is solo-only; it cannot be hosted.\n", o->location->name);
        return false;
    }
#ifdef PROTEUS_BOAT_NET
    if (o->connect_to || o->net_token[0]) {
        fprintf(stderr, "--host joins its own room; it cannot take --connect or --token.\n");
        return usage_error();
    }
    bool fixed = !strcmp(o->host_mode, "race") || !strcmp(o->host_mode, "hunt");
    if (fixed && o->location_set && o->location->id != BOAT_LOCATION_OUTER) {
        fprintf(stderr, "--host %s runs on the outer location.\n", o->host_mode);
        return usage_error();
    }
    // The room's water: what follows joins it like --connect.
    o->host_options = (NetHostOptions) { .mode = o->host_mode,
        .location = o->location->name,
        .waves = o->waves,
        .port = (uint16_t)(o->host_port ? o->host_port : BOAT_NET_PORT) };
    snprintf(
        o->host_endpoint, sizeof(o->host_endpoint), "127.0.0.1:%u", (unsigned)o->host_options.port);
    o->connect_to = o->host_endpoint;
    o->location = boat_location(BOAT_LOCATION_BASIN);
    o->waves = false;
    return true;
#else
    fprintf(stderr, "--host is only available in native builds.\n");
    return usage_error();
#endif
}

static bool resolve_connection(WakeLaunchOptions *o)
{
    if (o->host_port && !o->host_mode) {
        fprintf(stderr, "--port sets the room --host starts.\n");
        return usage_error();
    }
    if (!o->connect_to && (strcmp(o->net_name, "player") != 0 || o->net_token[0])) {
        fprintf(stderr, "--name and --token require --connect or --host.\n");
        return usage_error();
    }
    if (!o->connect_to)
        return true;
#ifdef PROTEUS_BOAT_NET
    // Any option that the room's own settings replace.
    bool other_mode = o->course || o->ghost_path || o->replay_path || o->wake_objects
        || o->object_tuning || o->player_wake_set || o->current || o->crossing_wake || o->waves
        || o->demo || o->screenshot || o->location->id != BOAT_LOCATION_BASIN;
    if (other_mode) {
        fprintf(stderr,
            "--connect takes its water, location and wakes from the room; it cannot be "
            "combined with course, replay, wake, water, location, demo or screenshot "
            "options.\n");
        return usage_error();
    }
    if (o->skin_set) {
        fprintf(stderr,
            "--skin does not apply with --connect: each room slot has its own country "
            "(1 Sweden, 2 Finland, 3 Denmark, 4 Norway) on every client.\n");
        return usage_error();
    }
    if (strlen(o->net_name) > BOAT_NET_NAME_BYTES || strlen(o->net_token) > BOAT_NET_TOKEN_BYTES) {
        fprintf(stderr, "--name is at most %d and --token at most %d characters.\n",
            BOAT_NET_NAME_BYTES, BOAT_NET_TOKEN_BYTES);
        return usage_error();
    }
    o->player_wake = false;
    o->player_wake_set = true; // No local wake mode: the room's pool is drawn instead.
    return true;
#else
    fprintf(stderr, "--connect is only available in native builds.\n");
    return usage_error();
#endif
}

static bool check_package_options(const WakeLaunchOptions *o)
{
    // Courses keep runs there, the working harbour its save and generated worlds their charts.
    const bool charted
        = o->pack_world || (o->location && o->location->id == BOAT_LOCATION_ARCHIPELAGO);
    if ((!o->course && ((o->data_dir && !o->work_mode && !charted) || o->export_path))
        || (o->replay_path && o->ghost_path))
        return usage_error();
    if (o->bridge_path && (!o->plugin_path || o->screenshot)) {
        fprintf(stderr, "--plugin-bridge needs --plugin and a window (no --screenshot).\n");
        return usage_error();
    }
    if ((o->save_path || o->fresh_work || o->save_now) && !o->work_mode) {
        fprintf(stderr, "--save, --new and --save-now belong to a working-harbour package.\n");
        return usage_error();
    }
    if (o->save_now
        && (!(o->save_path || o->data_dir) || o->screenshot || o->frame_limit || o->demo)) {
        fprintf(stderr, "--save-now needs --save or --data-dir and no screenshot or demo.\n");
        return usage_error();
    }
    if (o->work_mode
        && (o->connect_to || o->host_mode || o->course || o->replay_path || o->ghost_path
            || o->wake_objects || o->player_wake_set || o->current || o->crossing_wake || o->waves
            || o->start_set || o->skin_set)) {
        fprintf(stderr,
            "A working-harbour package runs its own session; it cannot be combined with "
            "room, course, replay, wake, water, start or skin options.\n");
        return usage_error();
    }
    if (o->package_id && o->connect_to) {
        fprintf(stderr, "--package applies to solo sessions; rooms use their own package.\n");
        return usage_error();
    }
    return true;
}

static bool resolve_plugin(WakeLaunchOptions *o)
{
    if (!o->plugin_path)
        return true;
    // Rooms carry no package revisions, and recordings pin the standard course.
    if (o->connect_to || o->course || o->replay_path || o->ghost_path) {
        fprintf(stderr,
            "--plugin is solo free boating; it cannot join or host a room or use the "
            "course, replay or ghost.\n");
        return usage_error();
    }
    const BoatWorldDefinition *named = o->work_mode ? wake_plugin_location_work(o->plugin_path)
                                                    : wake_plugin_location(o->plugin_path);
    if (!named)
        return false;
    if (o->location_set && named != o->location) {
        fprintf(stderr, "--plugin %s belongs to --location %s.\n", o->plugin_path, named->name);
        return usage_error();
    }
    o->location = named;
    return true;
}

static bool resolve_catalog(WakeLaunchOptions *o)
{
    // A bundled package names its own location, as a plugin directory does. An explicit
    // --location must agree (checked below).
    if (o->package_id && !o->plugin_path && !o->connect_to && !o->location_set) {
        const BoatPluginCatalogEntry *named = boat_plugin_catalog_find(o->package_id);
        const BoatWorldDefinition *found = named ? boat_location_find(named->location) : NULL;
        if (found)
            o->location = found;
    }
    // A built-in solo session needs a catalog entry matching the location and kind.
    if (o->pack_world || o->plugin_path || o->connect_to || (o->work_mode && !o->package_id))
        return true;
    BoatPluginKind kind = o->work_mode           ? BOAT_PLUGIN_KIND_FREE
        : o->course                              ? BOAT_PLUGIN_KIND_COURSE
        : o->location->id == BOAT_LOCATION_OUTER ? BOAT_PLUGIN_KIND_VOYAGE
                                                 : BOAT_PLUGIN_KIND_FREE;
    o->catalog = o->package_id ? boat_plugin_catalog_find(o->package_id)
                               : boat_plugin_catalog_default(kind, o->location->name);
    if (!o->catalog) {
        fprintf(stderr,
            o->package_id ? "--package %s is not a bundled package.\n"
                          : "No bundled package is available for %s %s.\n",
            o->package_id ? o->package_id : boat_plugin_kind_name(kind), o->location->name);
        return false;
    }
    BoatPluginKind found = boat_plugin_kind_parse(o->catalog->kind);
    if (strcmp(o->catalog->location, o->location->name)) {
        fprintf(stderr, "--package %s belongs to --location %s.\n", o->catalog->id,
            o->catalog->location);
        return false;
    }
    if (found != kind) {
        fprintf(stderr, "--package %s is a %s package; this session needs %s.\n", o->catalog->id,
            o->catalog->kind, boat_plugin_kind_name(kind));
        return false;
    }
    return true;
}

static bool check_capture_and_start(const WakeLaunchOptions *o)
{
    // A full Skerry Reach day can be captured directly; other modes keep their bounded limits.
    double capture_limit = o->replay_path        ? BOAT_REPLAY_MAX_SECONDS
        : boat_generated_world(o->location->map) ? 900
                                                 : 60;
    if (o->time > capture_limit)
        return usage_error();
    if (o->start_set
        && (!o->location->mapped || o->course || o->replay_path || o->ghost_path
            || o->connect_to)) {
        fprintf(stderr, "--start places the boat in a mapped location's free boating.\n");
        return usage_error();
    }
    if (o->start_name && !boat_generated_world(o->location->map)) {
        fprintf(stderr, "--start NAME names a start of a generated world such as archipelago.\n");
        return usage_error();
    }
    if (o->visible_report && o->screenshot)
        return usage_error();
    if (o->frame_capture && (!o->frame_limit || o->screenshot)) {
        fprintf(stderr, "--frame-capture needs --frames and no --screenshot.\n");
        return usage_error();
    }
    return true;
}

static bool resolve_display(WakeLaunchOptions *o)
{
    if (o->water_style == WATER_NORDIC
        && (!o->gpu_enabled || !wake_supports_nordic(o->location, o->pack_world))) {
        fprintf(stderr,
            "--water-style nordic needs the GPU renderer in basin, outer or a world pack.\n");
        return usage_error();
    }
    if (o->resolution != BOAT_RESOLUTION_LOW && (!o->gpu_enabled || o->gpu_aa)) {
        fprintf(stderr, "--resolution %s needs the GPU renderer and replaces --gpu-aa.\n",
            boat_resolution_name(o->resolution));
        return usage_error();
    }
    if (o->gpu_enabled && o->resolution != BOAT_RESOLUTION_LOW)
        o->hud_scale = 2;
    o->hdr = o->hdr_option < 0 ? o->resolution != BOAT_RESOLUTION_LOW : o->hdr_option;
    if (o->hdr && (!o->gpu_enabled || o->gpu_aa)) {
        fprintf(stderr, "--hdr on needs the GPU renderer without --gpu-aa.\n");
        return usage_error();
    }
    return true;
}

static bool resolve_wakes(WakeLaunchOptions *o)
{
    if (o->course && (o->location->mapped || o->demo)) {
        fprintf(stderr, "--course requires the basin and cannot be combined with --demo.\n");
        return usage_error();
    }
    if ((o->current || o->crossing_wake) && (o->course || o->ghost_path)) {
        fprintf(stderr,
            "--current and --crossing-wake require free boating, without course/replay/ghost "
            "modes.\n");
        return usage_error();
    }
    if (o->player_wake_set && o->player_wake && (o->course || o->ghost_path)) {
        fprintf(
            stderr, "--player-wake requires free boating, without course/replay/ghost modes.\n");
        return usage_error();
    }
    // Choose the default after parsing so explicit alternatives remain independent of argument
    // order. Time trials ride the same arcade wake pool as free boating and rooms.
    if (!o->wake_objects && !o->player_wake_set && !o->work_mode)
        o->wake_objects = true;
    if ((o->object_tuning && !o->wake_objects)
        || (o->wake_objects
            && ((o->player_wake_set && o->player_wake)
                || (o->object_crossing && (o->location->mapped || o->course))))) {
        fprintf(stderr,
            "Wake objects cannot be combined with another player-wake mode; "
            "the scripted crossing boat requires basin free boating.\n");
        return usage_error();
    }
    if (o->wake_objects)
        o->player_wake = false;
    if (o->course || o->ghost_path)
        o->player_wake = false; // Courses and replays never use the legacy trail.
    return true;
}

static void resolve_camera(WakeLaunchOptions *o)
{
    o->camera_default
        = (BoatCamera) { .distance = o->location->camera_distance, .height = BOAT_CAMERA_HEIGHT };
    if (o->skin == BOAT_SKIN_GRODAN && !o->connect_to) {
        // The 15 m Grodan needs the camera clear of its stern and high enough to see over it.
        o->camera_default.distance += 12;
        o->camera_default.height += 4;
    }
    if (o->trial.sea && !o->trial.plan_b) {
        o->camera_default = BOAT_CAMERA_DINGHY;
    }
    o->camera_default.fixed_fov = o->camera_settings.fixed_fov;
    o->camera_own = o->camera_default;
    const BoatCamera asked = o->camera_settings;
    o->camera_settings = o->camera_default;
    if (o->camera_distance_set)
        o->camera_settings.distance = asked.distance;
    if (o->camera_height_set)
        o->camera_settings.height = asked.height;
}

static WakeLaunchResult validate_launch(WakeLaunchOptions *o, int argc)
{
    bool trial_wind = o->trial.wind_set || o->trial.wind_shift_set;
    if (o->trial.sea || o->trial.capsize || o->trial.turn || o->trial.boat_set || o->trial.scale
        || o->trial.throttle >= 0 || trial_wind) {
        if (!o->trial.sea || !o->world_id || strcmp(o->world_id, "lofoten") || o->harbour.trace
            || o->harbour.inspect || o->skin_set || o->ashore || o->waves || o->current
            || o->crossing_wake || (o->trial.capsize && o->trial.plan_b)
            || (trial_wind && o->trial.sea != 'D')
            || ((o->trial.turn || o->trial.throttle >= 0)
                && (o->demo_idle || (!o->demo && !o->screenshot)))) {
            fprintf(stderr,
                "Use --world lofoten --wave-trial A|B|C|D alone with its trial settings. "
                "--trial-capsize needs the dinghy. --trial-wind and --trial-wind-shift require "
                "--wave-trial D. --trial-throttle and --trial-turn require a non-idle demo or "
                "screenshot.\n");
            return WAKE_LAUNCH_ERROR;
        }
        if (!o->trial.scale)
            o->trial.scale = 1;
        if (o->trial.throttle < 0)
            o->trial.throttle = 1;
        if (!o->start_set) {
            o->start_set = true;
            o->start = (BoatVec3) { 5170, -1850, -140 };
        }
    }
    if (o->boat_feel && (!o->world_id || strcmp(o->world_id, "lofoten") || o->trial.sea)) {
        fprintf(stderr, "Use --world lofoten --boat-feel normal|sharp|fast.\n");
        return WAKE_LAUNCH_ERROR;
    }
    if (o->pilot.boat || o->pilot.go || o->pilot.cut) {
        if (!o->pilot.boat || !o->world_id || strcmp(o->world_id, "lofoten") || o->trial.sea
            || o->harbour.options || o->harbour.inspect || o->harbour.trace || o->skin_set
            || o->waves || o->current || o->crossing_wake || o->demo || o->screenshot) {
            fprintf(stderr,
                "Use --world lofoten --pilot-trial dinghy|fishing|plan-b|plan-a, in a window and "
                "without "
                "other trials.\n");
            return WAKE_LAUNCH_ERROR;
        }
    }
    if ((o->harbour.options || o->harbour.inspect)
        && (!o->world_id || strcmp(o->world_id, "lofoten")
            || (!o->harbour.trace && !o->harbour.inspect))) {
        fprintf(stderr, "Use --world lofoten with --harbour-trace SECONDS or --harbour-inspect.\n");
        return WAKE_LAUNCH_ERROR;
    }
    if (o->harbour.trace) {
        // Only the world pair and harbour pairs are meaningful here. main removes --no-audio.
        if (o->harbour.inspect || (unsigned)argc != 3 + 2 * o->harbour.options) {
            fprintf(stderr, "--harbour-trace takes only --world lofoten and harbour settings.\n");
            return WAKE_LAUNCH_ERROR;
        }
        return WAKE_LAUNCH_TRACE;
    }

    // Resolve in diagnostic order. Hosting becomes a connection, and packages can
    // change the location used by capture, rendering, wake and camera settings.
    if (!resolve_world(o) || !resolve_work_mode(o) || !check_session_time(o))
        return WAKE_LAUNCH_ERROR;
    if (!resolve_host(o) || !resolve_connection(o))
        return WAKE_LAUNCH_ERROR;
    if (!check_package_options(o) || !resolve_plugin(o) || !resolve_catalog(o))
        return WAKE_LAUNCH_ERROR;
    if (!check_capture_and_start(o) || !resolve_display(o) || !resolve_wakes(o))
        return WAKE_LAUNCH_ERROR;
    resolve_camera(o);
    return WAKE_LAUNCH_SESSION;
}

static void launch_defaults(WakeLaunchOptions *o)
{
    *o = (WakeLaunchOptions) {
        .trial.throttle = -1,
        .harbour = { .config = saltvik_defaults() },
        .skin = BOAT_SKIN_SWEDEN,
        .soundtrack = BOAT_MUSIC_AUTO,
        .camera_settings = BOAT_CAMERA_DEFAULT,
        .location = boat_location(BOAT_LOCATION_BASIN),
        .player_wake = true,
        .object_life = BOAT_OBJECT_LIFE_TICKS,
        .object_height = BOAT_OBJECT_DEFAULT_HEIGHT,
        .gpu_enabled = true,
        .far_detail = true,
        .resolution = BOAT_RESOLUTION_LOW,
        .hud_scale = 1,
        .hdr_option = -1,
        .daylight_phase = WATERFRONT_DAYLIGHT_DAY,
        .time_speed_index = BOAT_TIME_NORMAL,
        .performance_capture = true,
        .fps = BOAT_FPS_SYNC,
        .net_name = "player",
        .net_token = "",
    };
}

static bool parse_flag(WakeLaunchOptions *o, const char *name)
{
    if (!strcmp(name, "--verbose")) {
        o->verbose = true;
    } else if (!strcmp(name, "--harbour-inspect")) {
        o->harbour.inspect = true;
    } else if (!strcmp(name, "--gpu")) {
        o->gpu_enabled = true;
    } else if (!strcmp(name, "--gpu-aa")) {
        o->gpu_aa = true;
    } else if (!strcmp(name, "--no-hdr")) {
        o->hdr_option = 0;
    } else if (!strcmp(name, "--no-far-detail")) {
        o->far_detail = false;
    } else if (!strcmp(name, "--profiler")) {
        o->profiler_visible = true;
    } else if (!strcmp(name, "--no-performance-capture")) {
        o->performance_capture = false;
    } else if (!strcmp(name, "--no-vsync")) {
        o->fps = BOAT_FPS_60;
    } else if (!strcmp(name, "--wake-objects")) {
        o->wake_objects = true;
    } else if (!strcmp(name, "--wake-objects-crossing")) {
        o->wake_objects = o->object_crossing = true;
    } else if (!strcmp(name, "--player-wake")) {
        o->player_wake = true;
        o->player_wake_set = true;
    } else if (!strcmp(name, "--no-player-wake")) {
        o->player_wake = false;
        o->player_wake_set = true;
    } else if (!strcmp(name, "--current")) {
        o->current = true;
    } else if (!strcmp(name, "--crossing-wake")) {
        o->crossing_wake = true;
    } else if (!strcmp(name, "--waves")) {
        o->waves = true;
    } else if (!strcmp(name, "--course")) {
        o->course = true;
    } else if (!strcmp(name, "--mouse-steering")) {
        o->mouse_steering = true;
    } else if (!strcmp(name, "--new")) {
        o->fresh_work = true;
    } else if (!strcmp(name, "--save-now")) {
        o->save_now = true;
    } else if (!strcmp(name, "--pilot-cut")) {
        o->pilot.cut = true;
    } else if (!strcmp(name, "--demo")) {
        o->demo = true;
    } else if (!strcmp(name, "--trial-capsize")) {
        o->trial.capsize = true;
    } else if (!strcmp(name, "--demo-idle")) {
        o->demo_idle = true;
    } else if (!strcmp(name, "--ashore")) {
        o->ashore = true;
    } else if (!strcmp(name, "--fixed-fov")) {
        o->camera_settings.fixed_fov = true;
    } else {
        return false;
    }
    return true;
}

static bool parse_float(const char *text, float minimum, float maximum, float *value)
{
    char *end;
    float parsed = strtof(text, &end);
    if (end == text || *end || !isfinite(parsed) || parsed < minimum || parsed > maximum)
        return false;
    *value = parsed;
    return true;
}

static bool parse_integer(const char *text, long minimum, long maximum, long *value)
{
    char *end;
    long parsed = strtol(text, &end, 10);
    if (end == text || *end || parsed < minimum || parsed > maximum)
        return false;
    *value = parsed;
    return true;
}

static bool parse_wind_shift(WakeLaunchOptions *o, const char *value)
{
    float to_deg = 0, start = 0, duration = 0;
    char tail = 0;
    if (sscanf(value, "%f,%f,%f%c", &to_deg, &start, &duration, &tail) != 3 || !isfinite(to_deg)
        || !isfinite(start) || !isfinite(duration) || to_deg < -360.f || to_deg > 360.f
        || start < 0.f || start > 900.f || duration < 1.f || duration > 300.f)
        return false;
    o->trial.wind_shift_set = true;
    o->trial.wind_to_deg = to_deg;
    o->trial.wind_shift_start = start;
    o->trial.wind_shift_duration = duration;
    return true;
}

static bool parse_start(WakeLaunchOptions *o, const char *value)
{
    if (strchr(value, ',')) {
        float values[3] = { 0 };
        int count = sscanf(value, "%f,%f,%f", &values[0], &values[1], &values[2]);
        if (count < 2 || !isfinite(values[0]) || !isfinite(values[1]) || !isfinite(values[2]))
            return false;
        o->start = (BoatVec3) { values[0], values[1], values[2] };
    } else {
        o->start_name = value; // A generated world's named start.
    }
    o->start_set = true;
    return true;
}

static bool parse_time_scale(WakeLaunchOptions *o, const char *value)
{
    char *end;
    double parsed = strtod(value, &end);
    if (end == value || *end || !isfinite(parsed))
        return false;
    for (int index = 0; index <= BOAT_TIME_MAX_INDEX; ++index) {
        if (parsed == (double)boat_time_rate(index)) {
            o->time_speed_index = index;
            o->time_scale_set = true;
            return true;
        }
    }
    return false;
}

static bool parse_display_value(WakeLaunchOptions *o, const char *name, const char *value)
{
    if (!strcmp(name, "--renderer")) {
        if (!strcmp(value, "gpu") || !strcmp(value, "sdl"))
            o->gpu_enabled = true;
        else if (!strcmp(value, "cpu"))
            o->gpu_enabled = false;
        else
            return false;
    } else if (!strncmp(name, "--nordic-", 9)) {
        return boat_nordic_parse(&o->nordic, name, value);
    } else if (!strcmp(name, "--water-style")) {
        if (!strcmp(value, "default") || !strcmp(value, "classic"))
            o->water_style = WATER_CLASSIC;
        else if (!strcmp(value, "nordic"))
            o->water_style = WATER_NORDIC;
        else
            return false;
    } else if (!strcmp(name, "--resolution")) {
        return boat_resolution_parse(value, &o->resolution);
    } else if (!strcmp(name, "--hdr")) {
        if (strcmp(value, "on") && strcmp(value, "off"))
            return false;
        o->hdr_option = !strcmp(value, "on");
    } else if (!strcmp(name, "--daylight")) {
        if (!waterfront_daylight_parse(value, &o->daylight_phase))
            return false;
        o->daylight_set = true;
    } else if (!strcmp(name, "--lighting-hour")) {
        if (!waterfront_hour_parse(value, &o->lighting_hour))
            return false;
        o->lighting_hour_set = true;
    } else if (!strcmp(name, "--camera-distance")) {
        if (!parse_float(value, 8, 48, &o->camera_settings.distance))
            return false;
        o->camera_distance_set = true;
    } else if (!strcmp(name, "--camera-height")) {
        if (!parse_float(value, 4, 36, &o->camera_settings.height))
            return false;
        o->camera_height_set = true;
    } else if (!strcmp(name, "--map")) {
        if (!strcmp(value, "chart"))
            o->map = BOAT_MINIMAP_CHART;
        else if (!strcmp(value, "close"))
            o->map = BOAT_MINIMAP_CLOSE;
        else
            return false;
    } else if (!strcmp(name, "--fps")) {
        return boat_fps_parse(value, &o->fps);
    } else if (!strcmp(name, "--performance-report")
        || !strcmp(name, "--visible-performance-report")) {
        o->visible_report = !strcmp(name, "--visible-performance-report");
        o->performance_report = value;
        return *value != '\0';
    } else {
        return false;
    }
    return true;
}

// Paths and identifiers borrow the argument string for the lifetime of the session.
static bool parse_string(WakeLaunchOptions *o, const char *name, const char *value)
{
    if (!strcmp(name, "--world")) {
        o->world_id = value;
    } else if (!strcmp(name, "--world-pack")) {
        o->world_file = value;
    } else if (!strcmp(name, "--terrain-patch")) {
        o->terrain = value;
    } else if (!strcmp(name, "--plugin")) {
        o->plugin_path = value;
    } else if (!strcmp(name, "--package")) {
        o->package_id = value;
    } else if (!strcmp(name, "--plugin-bridge")) {
        o->bridge_path = value;
    } else if (!strcmp(name, "--save")) {
        o->save_path = value;
    } else if (!strcmp(name, "--replay")) {
        o->replay_path = value;
        o->course = true;
    } else if (!strcmp(name, "--ghost")) {
        o->ghost_path = value;
        o->course = true;
    } else if (!strcmp(name, "--save-run")) {
        o->export_path = value;
    } else if (!strcmp(name, "--data-dir")) {
        o->data_dir = value;
    } else if (!strcmp(name, "--connect")) {
        o->connect_to = value;
    } else if (!strcmp(name, "--name")) {
        o->net_name = value;
    } else if (!strcmp(name, "--token")) {
        o->net_token = value;
    } else if (!strcmp(name, "--screenshot")) {
        o->screenshot = value;
    } else if (!strcmp(name, "--frame-capture")) {
        o->frame_capture = value;
    } else {
        return false;
    }
    return true;
}

static bool parse_session_value(WakeLaunchOptions *o, const char *name, const char *value)
{
    if (!strcmp(name, "--soundtrack")) {
        if (!boat_music_parse(value, &o->soundtrack))
            return false;
        const char *id = boat_music(o->soundtrack)->id;
        if (strcmp(value, id))
            fprintf(stderr, "--soundtrack %s is retired; using %s.\n", value, id);
    } else if (!strcmp(name, "--language")) {
        if (!wake_language_parse(value, &o->language))
            return false;
    } else if (!strcmp(name, "--skin")) {
        if (!boat_skin_parse(value, &o->skin))
            return false;
        o->skin_set = true;
    } else if (!strcmp(name, "--wave-trial")) {
        if (!value[0] || value[1] || !strchr("ABCD", value[0]))
            return false;
        o->trial.sea = value[0];
    } else if (!strcmp(name, "--trial-boat")) {
        o->trial.plan_b = !strcmp(value, "plan-b");
        o->trial.boat_set = true;
        return o->trial.plan_b || !strcmp(value, "dinghy");
    } else if (!strcmp(name, "--trial-scale")) {
        return parse_float(value, .25f, 2, &o->trial.scale);
    } else if (!strcmp(name, "--trial-turn")) {
        if (strcmp(value, "port") && strcmp(value, "starboard"))
            return false;
        o->trial.turn = !strcmp(value, "port") ? -1 : 1;
    } else if (!strcmp(name, "--trial-throttle")) {
        return parse_float(value, 0, 1, &o->trial.throttle);
    } else if (!strcmp(name, "--trial-wind")) {
        if (!parse_float(value, -360.f, 360.f, &o->trial.wind_deg))
            return false;
        o->trial.wind_set = true;
    } else if (!strcmp(name, "--trial-wind-shift")) {
        return parse_wind_shift(o, value);
    } else if (!strcmp(name, "--pilot-trial")) {
        o->pilot.boat = !strcmp(value, "dinghy") ? "own"
            : !strcmp(value, "fishing")          ? "fishing"
            : !strcmp(value, "plan-b")           ? "plan_b"
            : !strcmp(value, "plan-a")           ? "plan_a"
                                                 : NULL;
        return o->pilot.boat;
    } else if (!strcmp(name, "--boat-feel")) {
        o->boat_feel = !strcmp(value, "normal") ? WAKE_FEEL_NORMAL
            : !strcmp(value, "sharp")           ? WAKE_FEEL_SHARP
            : !strcmp(value, "fast")            ? WAKE_FEEL_FAST
                                                : -1;
        return o->boat_feel >= 0;
    } else if (!strcmp(name, "--pilot-go")) {
        o->pilot.go = value;
    } else if (!strcmp(name, "--start")) {
        return parse_start(o, value);
    } else if (!strcmp(name, "--wake-life-ticks")) {
        long ticks;
        if (!parse_integer(value, 240, BOAT_OBJECT_LIFE_TICKS, &ticks))
            return false;
        o->object_life = (unsigned)ticks;
        o->object_tuning = true;
    } else if (!strcmp(name, "--wake-height")) {
        if (!parse_float(value, .1f, 3, &o->object_height))
            return false;
        o->object_tuning = true;
    } else if (!strcmp(name, "--port")) {
        return parse_integer(value, 1, 65535, &o->host_port);
    } else if (!strcmp(name, "--host")) {
        o->host_mode = value;
        return !strcmp(value, "free") || !strcmp(value, "deathmatch") || !strcmp(value, "race")
            || !strcmp(value, "hunt");
    } else if (!strcmp(name, "--frames")) {
        long count;
        if (!parse_integer(value, 1, 10000000, &count))
            return false;
        o->frame_limit = (int)count;
    } else if (!strcmp(name, "--time")) {
        if (!parse_float(value, 0, 900, &o->time))
            return false;
        o->time_set = true;
    } else if (!strcmp(name, "--time-scale")) {
        return parse_time_scale(o, value);
    } else if (!strcmp(name, "--clock")) {
        if (!parse_clock_seconds(value, &o->clock_seconds))
            return false;
        o->clock_set = true;
    } else {
        return false;
    }
    return true;
}

// Harbour options and the retired river location have their own diagnostics.
static bool parse_pair(WakeLaunchOptions *o, const char *name, const char *value)
{
    if (!strncmp(name, "--harbour-", 10)) {
        if (!value || !wake_harbour_option(&o->harbour, name, value)) {
            fprintf(stderr, "Invalid harbour option or value for %s.\n", name);
            return false;
        }
    } else if (!value) {
        return usage_error();
    } else if (!strcmp(name, "--location")) {
        o->location = boat_location_find(value);
        if (!o->location && !strcmp(value, "river")) {
            fprintf(stderr, "The river location is retired; --location outer holds its water.\n");
            return false;
        }
        if (!o->location)
            return usage_error();
        o->location_set = true;
    } else if (!parse_string(o, name, value) && !parse_session_value(o, name, value)
        && !parse_display_value(o, name, value)) {
        return usage_error();
    }
    return true;
}

WakeLaunchResult wake_launch_parse(WakeLaunchOptions *o, int argc, char **argv)
{
    launch_defaults(o);
    for (int i = 1; i < argc; ++i) {
        const char *name = argv[i];
        if (!strcmp(name, "--help")) {
            usage();
            return WAKE_LAUNCH_HELP;
        }
        if (study_option(name)) {
            fprintf(stderr,
                "%s is a developer study: run it with wake_study, built beside wake_velocity "
                "(./build/wake_study %s).\n",
                name, name);
            return WAKE_LAUNCH_ERROR;
        }
        if (parse_flag(o, name))
            continue;

        // A value always consumes the next token, even if it starts with "--".
        const char *value = i + 1 < argc ? argv[++i] : NULL;
        if (!parse_pair(o, name, value))
            return WAKE_LAUNCH_ERROR;
    }
    return validate_launch(o, argc);
}
