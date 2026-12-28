#include "wake_velocity/wake_velocity_options.h"
#include "core/boat_generated_world.h"
#include "net/boat_net_protocol.h"
#include "platform/cli_usage.h"
#include "render/boat_skin.h"
#include "render/waterfront_lighting.h"
#include "session/boat_replay.h"
#include "session/boat_time_control.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_velocity_plugin.h"
#include "wake_velocity/wake_velocity_work.h"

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
    cli_usage_line(stdout, "--map corner|chart", "Start with the map open, as N does");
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

static WakeLaunchResult validate_launch(WakeLaunchOptions *o, int argc)
{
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
    // A pack world is free boating in its own water: every other mode names its reason.
    o->pack_world = o->world_id || o->world_file;
    if (o->terrain && !o->pack_world) {
        fprintf(stderr, "--terrain-patch requires --world or --world-pack.\n");
        return WAKE_LAUNCH_ERROR;
    }
    if (o->world_id && o->world_file) {
        fprintf(stderr, "--world names a registered world; it cannot take --world-pack.\n");
        goto invalid;
    }
    if (o->pack_world) {
        const char *refusal = wake_world_refusal(&(WakeWorldModes) { .location = o->location_set,
            .room = o->connect_to || o->host_mode || o->host_port,
            .course = o->course,
            .recording = o->data_dir || o->export_path,
            .plugin = o->plugin_path || o->bridge_path,
            .package = o->package_id,
            .work = o->save_path || o->fresh_work || o->save_now,
            .study = o->player_wake_set || o->object_crossing });
        if (refusal) {
            fprintf(stderr, "%s\n", refusal);
            return WAKE_LAUNCH_ERROR;
        }
        // What the options below are checked against, until the pack replaces it.
        o->location = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    }
    // A working harbour is a package like any other: a free package with work sites, named by
    // --plugin DIR or --package ID, runs the work session.
    if (o->plugin_path && o->package_id) {
        fprintf(stderr, "--plugin is the file-based authoring path; it cannot take --package.\n");
        goto invalid;
    }
    o->work_mode = o->plugin_path ? wake_work_probe_directory(o->plugin_path)
                                  : o->package_id && wake_work_probe_catalog(o->package_id);
    if ((o->time_set && !o->screenshot && !o->save_now) || (o->screenshot && o->frame_limit))
        goto invalid;
    if (o->demo_idle
        && (!(o->screenshot || o->demo) || o->connect_to || o->host_mode || o->work_mode
            || o->replay_path || o->ghost_path || o->course || o->object_crossing)) {
        fprintf(stderr, "--demo-idle needs a solo free/voyage --demo or --screenshot.\n");
        goto invalid;
    }
    if (o->clock_set && (o->connect_to || o->host_mode)) {
        fprintf(stderr, "--clock is for solo live play; a room keeps its own time.\n");
        goto invalid;
    }
    if (o->time_scale_set && (o->connect_to || o->host_mode)) {
        fprintf(stderr, "--time-scale is for solo live play; a room keeps its own time.\n");
        goto invalid;
    }
    if (o->host_mode && !boat_net_room_location(o->location->id)) {
        fprintf(stderr, "%s is solo-only; it cannot be hosted.\n", o->location->name);
        return WAKE_LAUNCH_ERROR;
    }
    if (o->host_mode) {
#if defined(PROTEUS_BOAT_NET)
        if (o->connect_to || o->net_token[0]) {
            fprintf(stderr, "--host joins its own room; it cannot take --connect or --token.\n");
            goto invalid;
        }
        bool fixed = !strcmp(o->host_mode, "race") || !strcmp(o->host_mode, "hunt");
        if (fixed && o->location_set && o->location->id != BOAT_LOCATION_OUTER) {
            fprintf(stderr, "--host %s runs on the outer location.\n", o->host_mode);
            goto invalid;
        }
        // The room's water: what follows joins it like --connect.
        o->host_options = (NetHostOptions) { .mode = o->host_mode,
            .location = o->location->name,
            .waves = o->waves,
            .port = (uint16_t)(o->host_port ? o->host_port : BOAT_NET_PORT) };
        snprintf(o->host_endpoint, sizeof(o->host_endpoint), "127.0.0.1:%u",
            (unsigned)o->host_options.port);
        o->connect_to = o->host_endpoint;
        o->location = boat_location(BOAT_LOCATION_BASIN);
        o->waves = false;
#else
        fprintf(stderr, "--host is only available in native builds.\n");
        goto invalid;
#endif
    }
    if (o->host_port && !o->host_mode) {
        fprintf(stderr, "--port sets the room --host starts.\n");
        goto invalid;
    }
    if (!o->connect_to && (strcmp(o->net_name, "player") != 0 || o->net_token[0])) {
        fprintf(stderr, "--name and --token require --connect or --host.\n");
        goto invalid;
    }
    if (o->connect_to) {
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
            goto invalid;
        }
        if (o->skin_set) {
            fprintf(stderr,
                "--skin does not apply with --connect: each room slot has its own country "
                "(1 Sweden, 2 Finland, 3 Denmark, 4 Norway) on every client.\n");
            goto invalid;
        }
        if (strlen(o->net_name) > BOAT_NET_NAME_BYTES
            || strlen(o->net_token) > BOAT_NET_TOKEN_BYTES) {
            fprintf(stderr, "--name is at most %d and --token at most %d characters.\n",
                BOAT_NET_NAME_BYTES, BOAT_NET_TOKEN_BYTES);
            goto invalid;
        }
        o->player_wake = false;
        o->player_wake_set = true; // No local wake mode: the room's pool is drawn instead.
#else
        fprintf(stderr, "--connect is only available in native builds.\n");
        goto invalid;
#endif
    }
    if ((!o->course && ((o->data_dir && !o->work_mode) || o->export_path))
        || (o->replay_path && o->ghost_path))
        goto invalid;
    if (o->bridge_path && (!o->plugin_path || o->screenshot)) {
        fprintf(stderr, "--plugin-bridge needs --plugin and a window (no --screenshot).\n");
        goto invalid;
    }
    if ((o->save_path || o->fresh_work || o->save_now) && !o->work_mode) {
        fprintf(stderr, "--save, --new and --save-now belong to a working-harbour package.\n");
        goto invalid;
    }
    if (o->save_now
        && (!(o->save_path || o->data_dir) || o->screenshot || o->frame_limit || o->demo)) {
        fprintf(stderr, "--save-now needs --save or --data-dir and no screenshot or demo.\n");
        goto invalid;
    }
    if (o->work_mode
        && (o->connect_to || o->host_mode || o->course || o->replay_path || o->ghost_path
            || o->wake_objects || o->player_wake_set || o->current || o->crossing_wake || o->waves
            || o->start_set || o->skin_set)) {
        fprintf(stderr,
            "A working-harbour package runs its own session; it cannot be combined with "
            "room, course, replay, wake, water, start or skin options.\n");
        goto invalid;
    }
    if (o->package_id && o->connect_to) {
        fprintf(stderr, "--package applies to solo sessions; rooms use their own package.\n");
        goto invalid;
    }
    if (o->plugin_path) {
        // Rooms carry no package revisions, and recordings pin the standard course.
        if (o->connect_to || o->course || o->replay_path || o->ghost_path) {
            fprintf(stderr,
                "--plugin is solo free boating; it cannot join or host a room or use the "
                "course, replay or ghost.\n");
            goto invalid;
        }
        const BoatWorldDefinition *named = o->work_mode ? wake_plugin_location_work(o->plugin_path)
                                                        : wake_plugin_location(o->plugin_path);
        if (!named)
            return WAKE_LAUNCH_ERROR;
        if (o->location_set && named != o->location) {
            fprintf(stderr, "--plugin %s belongs to --location %s.\n", o->plugin_path, named->name);
            goto invalid;
        }
        o->location = named;
    }
    // A bundled package names its own location, as a plugin directory does. An explicit
    // --location must agree (checked below).
    if (o->package_id && !o->plugin_path && !o->connect_to && !o->location_set) {
        const BoatPluginCatalogEntry *named = boat_plugin_catalog_find(o->package_id);
        const BoatWorldDefinition *found = named ? boat_location_find(named->location) : NULL;
        if (found)
            o->location = found;
    }
    // Every solo session starts from a build-time catalog entry. Explicit --package IDs must
    // name this location's kind.
    if (!o->pack_world && !o->plugin_path && !o->connect_to && !(o->work_mode && !o->package_id)) {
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
            return WAKE_LAUNCH_ERROR;
        }
        BoatPluginKind found = boat_plugin_kind_parse(o->catalog->kind);
        if (strcmp(o->catalog->location, o->location->name)) {
            fprintf(stderr, "--package %s belongs to --location %s.\n", o->catalog->id,
                o->catalog->location);
            return WAKE_LAUNCH_ERROR;
        }
        if (found != kind) {
            fprintf(stderr, "--package %s is a %s package; this session needs %s.\n",
                o->catalog->id, o->catalog->kind, boat_plugin_kind_name(kind));
            return WAKE_LAUNCH_ERROR;
        }
    }
    // A full Skerry Reach day can be captured directly; other modes keep their bounded limits.
    double capture_limit = o->replay_path        ? BOAT_REPLAY_MAX_SECONDS
        : boat_generated_world(o->location->map) ? 900
                                                 : 60;
    if (o->time > capture_limit)
        goto invalid;
    if (o->start_set
        && (!o->location->mapped || o->course || o->replay_path || o->ghost_path
            || o->connect_to)) {
        fprintf(stderr, "--start places the boat in a mapped location's free boating.\n");
        goto invalid;
    }
    if (o->start_name && !boat_generated_world(o->location->map)) {
        fprintf(stderr, "--start NAME names a start of a generated world such as archipelago.\n");
        goto invalid;
    }
    if (o->visible_report && o->screenshot)
        goto invalid;
    if (o->frame_capture && (!o->frame_limit || o->screenshot)) {
        fprintf(stderr, "--frame-capture needs --frames and no --screenshot.\n");
        goto invalid;
    }
    if (o->water_style == WATER_NORDIC
        && (!o->gpu_enabled || !wake_supports_nordic(o->location, o->pack_world))) {
        fprintf(stderr,
            "--water-style nordic needs the GPU renderer in basin, outer or a world pack.\n");
        goto invalid;
    }
    if (o->resolution != BOAT_RESOLUTION_LOW && (!o->gpu_enabled || o->gpu_aa)) {
        fprintf(stderr, "--resolution %s needs the GPU renderer and replaces --gpu-aa.\n",
            boat_resolution_name(o->resolution));
        goto invalid;
    }
    if (o->gpu_enabled && o->resolution != BOAT_RESOLUTION_LOW)
        o->hud_scale = 2;
    o->hdr = o->hdr_option < 0 ? o->resolution != BOAT_RESOLUTION_LOW : o->hdr_option;
    if (o->hdr && (!o->gpu_enabled || o->gpu_aa)) {
        fprintf(stderr, "--hdr on needs the GPU renderer without --gpu-aa.\n");
        goto invalid;
    }
    if (o->course && (o->location->mapped || o->demo)) {
        fprintf(stderr, "--course requires the basin and cannot be combined with --demo.\n");
        goto invalid;
    }
    if ((o->current || o->crossing_wake) && (o->course || o->ghost_path)) {
        fprintf(stderr,
            "--current and --crossing-wake require free boating, without course/replay/ghost "
            "modes.\n");
        goto invalid;
    }
    if (o->player_wake_set && o->player_wake && (o->course || o->ghost_path)) {
        fprintf(
            stderr, "--player-wake requires free boating, without course/replay/ghost modes.\n");
        goto invalid;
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
        goto invalid;
    }
    if (o->wake_objects)
        o->player_wake = false;
    if (o->course || o->ghost_path)
        o->player_wake = false; // Courses and replays never use the legacy trail.
    o->camera_default
        = (BoatCamera) { .distance = o->location->camera_distance, .height = BOAT_CAMERA_HEIGHT };
    if (o->skin == BOAT_SKIN_GRODAN && !o->connect_to) {
        // The 15 m Grodan needs the camera clear of its stern and high enough to see over it.
        o->camera_default.distance += 12;
        o->camera_default.height += 4;
    }
    o->camera_default.fixed_fov = o->camera_settings.fixed_fov;
    if (!o->camera_distance_set)
        o->camera_settings.distance = o->camera_default.distance;
    if (!o->camera_height_set)
        o->camera_settings.height = o->camera_default.height;

    return WAKE_LAUNCH_SESSION;
invalid:
    usage();
    return WAKE_LAUNCH_ERROR;
}

WakeLaunchResult wake_launch_parse(WakeLaunchOptions *o, int argc, char **argv)
{
    *o = (WakeLaunchOptions) {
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
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0) {
            usage();
            return WAKE_LAUNCH_HELP;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            o->verbose = true;
        } else if (strcmp(argv[i], "--soundtrack") == 0 && i + 1 < argc) {
            if (!boat_music_parse(argv[++i], &o->soundtrack))
                goto invalid;
            if (strcmp(argv[i], boat_music(o->soundtrack)->id) != 0)
                fprintf(stderr, "--soundtrack %s is retired; using %s.\n", argv[i],
                    boat_music(o->soundtrack)->id);
        } else if (strcmp(argv[i], "--skin") == 0 && i + 1 < argc) {
            if (!boat_skin_parse(argv[++i], &o->skin))
                goto invalid;
            o->skin_set = true;
        } else if (strcmp(argv[i], "--location") == 0 && i + 1 < argc) {
            o->location = boat_location_find(argv[++i]);
            if (!o->location && !strcmp(argv[i], "river")) {
                fprintf(
                    stderr, "The river location is retired; --location outer holds its water.\n");
                return WAKE_LAUNCH_ERROR;
            }
            if (!o->location)
                goto invalid;
            o->location_set = true;
        } else if (!strcmp(argv[i], "--harbour-inspect")) {
            o->harbour.inspect = true;
        } else if (!strncmp(argv[i], "--harbour-", 10)) {
            if (i + 1 >= argc || !wake_harbour_option(&o->harbour, argv[i], argv[i + 1])) {
                fprintf(stderr, "Invalid harbour option or value for %s.\n", argv[i]);
                return WAKE_LAUNCH_ERROR;
            }
            ++i;
        } else if (strcmp(argv[i], "--world") == 0 && i + 1 < argc) {
            o->world_id = argv[++i];
        } else if (strcmp(argv[i], "--world-pack") == 0 && i + 1 < argc) {
            o->world_file = argv[++i];
        } else if (strcmp(argv[i], "--terrain-patch") == 0 && i + 1 < argc) {
            o->terrain = argv[++i];
        } else if (strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            const char *name = argv[++i];
            if (!strcmp(name, "gpu") || !strcmp(name, "sdl")) // SDL: its name while OpenGL existed.
                o->gpu_enabled = true;
            else if (!strcmp(name, "cpu"))
                o->gpu_enabled = false;
            else
                goto invalid;
        } else if (strcmp(argv[i], "--gpu") == 0) {
            o->gpu_enabled = true;
        } else if (strcmp(argv[i], "--gpu-aa") == 0) {
            o->gpu_aa = true;
        } else if (strcmp(argv[i], "--no-hdr") == 0) {
            o->hdr_option = 0;
        } else if (!strncmp(argv[i], "--nordic-", 9) && i + 1 < argc) {
            if (!boat_nordic_parse(&o->nordic, argv[i], argv[i + 1]))
                goto invalid;
            ++i;
        } else if (strcmp(argv[i], "--water-style") == 0 && i + 1 < argc) {
            const char *style = argv[++i];
            if (!strcmp(style, "default") || !strcmp(style, "classic"))
                o->water_style = WATER_CLASSIC;
            else if (!strcmp(style, "nordic"))
                o->water_style = WATER_NORDIC;
            else
                goto invalid;
        } else if (strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            if (!boat_resolution_parse(argv[++i], &o->resolution))
                goto invalid;
        } else if (strcmp(argv[i], "--hdr") == 0 && i + 1 < argc) {
            const char *value = argv[++i];
            if (strcmp(value, "on") && strcmp(value, "off"))
                goto invalid;
            o->hdr_option = !strcmp(value, "on");
        } else if (strcmp(argv[i], "--daylight") == 0 && i + 1 < argc) {
            if (!waterfront_daylight_parse(argv[++i], &o->daylight_phase))
                goto invalid;
            o->daylight_set = true;
        } else if (strcmp(argv[i], "--lighting-hour") == 0 && i + 1 < argc) {
            if (!waterfront_hour_parse(argv[++i], &o->lighting_hour))
                goto invalid;
            o->lighting_hour_set = true;
        } else if (strcmp(argv[i], "--no-far-detail") == 0) {
            o->far_detail = false;
        } else if (strcmp(argv[i], "--profiler") == 0) {
            o->profiler_visible = true;
        } else if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) {
            ++i;
            if (strcmp(argv[i], "corner") == 0)
                o->map = BOAT_MINIMAP_CORNER;
            else if (strcmp(argv[i], "chart") == 0)
                o->map = BOAT_MINIMAP_CHART;
            else
                goto invalid;
        } else if ((strcmp(argv[i], "--performance-report") == 0
                       || strcmp(argv[i], "--visible-performance-report") == 0)
            && i + 1 < argc) {
            o->visible_report = strcmp(argv[i], "--visible-performance-report") == 0;
            o->performance_report = argv[++i];
            if (!*o->performance_report)
                goto invalid;
        } else if (strcmp(argv[i], "--no-performance-capture") == 0) {
            o->performance_capture = false;
        } else if (strcmp(argv[i], "--no-vsync") == 0) {
            o->fps = BOAT_FPS_60;
        } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
            if (!boat_fps_parse(argv[++i], &o->fps))
                goto invalid;
        } else if (study_option(argv[i])) {
            fprintf(stderr,
                "%s is a developer study: run it with wake_study, built beside wake_velocity "
                "(./build/wake_study %s).\n",
                argv[i], argv[i]);
            return WAKE_LAUNCH_ERROR;
        } else if (strcmp(argv[i], "--wake-objects") == 0) {
            o->wake_objects = true;
        } else if (strcmp(argv[i], "--wake-objects-crossing") == 0) {
            o->wake_objects = o->object_crossing = true;
        } else if (strcmp(argv[i], "--wake-life-ticks") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            long parsed = strtol(value, &end, 10);
            if (end == value || *end || parsed < 240 || parsed > BOAT_OBJECT_LIFE_TICKS)
                goto invalid;
            o->object_life = (unsigned)parsed;
            o->object_tuning = true;
        } else if (strcmp(argv[i], "--wake-height") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            float parsed = strtof(value, &end);
            if (end == value || *end || !isfinite(parsed) || parsed < .1f || parsed > 3)
                goto invalid;
            o->object_height = parsed;
            o->object_tuning = true;
        } else if (strcmp(argv[i], "--player-wake") == 0) {
            o->player_wake = true;
            o->player_wake_set = true;
        } else if (strcmp(argv[i], "--no-player-wake") == 0) {
            o->player_wake = false;
            o->player_wake_set = true;
        } else if (strcmp(argv[i], "--current") == 0) {
            o->current = true;
        } else if (strcmp(argv[i], "--crossing-wake") == 0) {
            o->crossing_wake = true;
        } else if (strcmp(argv[i], "--waves") == 0) {
            o->waves = true;
        } else if (strcmp(argv[i], "--replay") == 0 && i + 1 < argc) {
            o->replay_path = argv[++i];
            o->course = true;
        } else if (strcmp(argv[i], "--ghost") == 0 && i + 1 < argc) {
            o->ghost_path = argv[++i];
            o->course = true;
        } else if (strcmp(argv[i], "--save-run") == 0 && i + 1 < argc) {
            o->export_path = argv[++i];
        } else if (strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            o->data_dir = argv[++i];
        } else if (strcmp(argv[i], "--course") == 0) {
            o->course = true;
        } else if (strcmp(argv[i], "--mouse-steering") == 0) {
            o->mouse_steering = true;
        } else if (strcmp(argv[i], "--start") == 0 && i + 1 < argc) {
            const char *argument = argv[++i];
            if (strchr(argument, ',')) {
                float values[3] = { 0 };
                int count = sscanf(argument, "%f,%f,%f", &values[0], &values[1], &values[2]);
                if (count < 2 || !isfinite(values[0]) || !isfinite(values[1])
                    || !isfinite(values[2]))
                    goto invalid;
                o->start = (BoatVec3) { values[0], values[1], values[2] };
            } else {
                o->start_name = argument; // A generated world's named start.
            }
            o->start_set = true;
        } else if (strcmp(argv[i], "--plugin") == 0 && i + 1 < argc) {
            o->plugin_path = argv[++i];
        } else if (strcmp(argv[i], "--package") == 0 && i + 1 < argc) {
            o->package_id = argv[++i];
        } else if (strcmp(argv[i], "--plugin-bridge") == 0 && i + 1 < argc) {
            o->bridge_path = argv[++i];
        } else if (strcmp(argv[i], "--save") == 0 && i + 1 < argc) {
            o->save_path = argv[++i];
        } else if (strcmp(argv[i], "--new") == 0) {
            o->fresh_work = true;
        } else if (strcmp(argv[i], "--save-now") == 0) {
            o->save_now = true;
        } else if (strcmp(argv[i], "--demo") == 0) {
            o->demo = true;
        } else if (strcmp(argv[i], "--demo-idle") == 0) {
            o->demo_idle = true;
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            o->screenshot = argv[++i];
        } else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            o->time = strtof(value, &end);
            if (end == value || *end || !isfinite(o->time) || o->time < 0 || o->time > 900)
                goto invalid;
            o->time_set = true;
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
            o->time_speed_index = matched;
            o->time_scale_set = true;
        } else if (strcmp(argv[i], "--clock") == 0 && i + 1 < argc) {
            if (!parse_clock_seconds(argv[++i], &o->clock_seconds))
                goto invalid;
            o->clock_set = true;
        } else if (strcmp(argv[i], "--fixed-fov") == 0) {
            o->camera_settings.fixed_fov = true;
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
                o->camera_settings.distance = parsed;
                o->camera_distance_set = true;
            } else {
                o->camera_settings.height = parsed;
                o->camera_height_set = true;
            }
        } else if (strcmp(argv[i], "--connect") == 0 && i + 1 < argc) {
            o->connect_to = argv[++i];
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            o->host_port = strtol(value, &end, 10);
            if (end == value || *end || o->host_port < 1 || o->host_port > 65535)
                goto invalid;
        } else if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            o->host_mode = argv[++i];
            if (strcmp(o->host_mode, "free") != 0 && strcmp(o->host_mode, "deathmatch") != 0
                && strcmp(o->host_mode, "race") != 0 && strcmp(o->host_mode, "hunt") != 0)
                goto invalid;
        } else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            o->net_name = argv[++i];
        } else if (strcmp(argv[i], "--token") == 0 && i + 1 < argc) {
            o->net_token = argv[++i];
        } else if (strcmp(argv[i], "--frame-capture") == 0 && i + 1 < argc) {
            o->frame_capture = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            char *end;
            const char *value = argv[++i];
            long count = strtol(value, &end, 10);
            if (end == value || *end || count <= 0 || count > 10000000)
                goto invalid;
            o->frame_limit = (int)count;
        } else {
            goto invalid;
        }
    }

    return validate_launch(o, argc);
invalid:
    usage();
    return WAKE_LAUNCH_ERROR;
}
