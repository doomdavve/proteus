#include "audio/boat_radio_audio.h"
#include "boat_version.h"
#include "core/boat_clock.h"
#include "core/boat_convoy.h"
#include "core/boat_generated_world.h"
#include "core/boat_helm.h"
#include "core/boat_hour.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "core/boat_reset_hold.h"
#include "core/boat_steering.h"
#include "core/boat_throttle.h"
#include "core/waterfront_service.h"
#include "platform/boat_assets.h"
#include "platform/boat_capture.h"
#include "platform/boat_file.h"
#include "platform/boat_image.h"
#include "plugins/boat_music_catalog.h"
#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin_catalog.h"
#include "plugins/boat_plugin_io.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_cargo_view.h"
#include "render/boat_course_hud.h"
#include "render/boat_course_view.h"
#include "render/boat_dinghy.h"
#include "render/boat_hud.h"
#include "render/boat_hud_layout.h"
#include "render/boat_minimap.h"
#include "render/boat_quay_view.h"
#include "render/boat_radio_view.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_view.h"
#include "render/boat_voyage_view.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_water_atlas.h"
#include "session/boat_calls_save.h"
#include "session/boat_chart_save.h"
#include "session/boat_made_worlds.h"
#include "session/boat_radio_log.h"
#include "session/boat_replay.h"
#include "session/boat_session.h"
#include "session/boat_time_control.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/boat_profile.h"
#include "wake_velocity/wake_command.h"
#include "wake_velocity/wake_console.h"
#include "wake_velocity/wake_console_bridge.h"
#include "wake_velocity/wake_cpu_mirror.h"
#include "wake_velocity/wake_language.h"
#include "wake_velocity/wake_sdl_host.h"
#include "wake_velocity/wake_title_scene.h"
#include "wake_velocity/wake_touch_controls.h"
#include "wake_velocity/wake_velocity_app.h"
#include "wake_velocity/wake_velocity_assets.h"
#include "wake_velocity/wake_velocity_bridge.h"
#include "wake_velocity/wake_velocity_controls.h"
#include "wake_velocity/wake_velocity_discovery.h"
#include "wake_velocity/wake_velocity_drive.h"
#include "wake_velocity/wake_velocity_harbour.h"
#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_lighting_review.h"
#include "wake_velocity/wake_velocity_menu.h"
#include "wake_velocity/wake_velocity_music.h"
#include "wake_velocity/wake_velocity_options.h"
#include "wake_velocity/wake_velocity_performance.h"
#include "wake_velocity/wake_velocity_plugin.h"
#include "wake_velocity/wake_velocity_sdl.h"
#include "wake_velocity/wake_velocity_servers.h"
#include "wake_velocity/wake_velocity_sound.h"
#include "wake_velocity/wake_velocity_work.h"
#include "wake_velocity/wake_velocity_worlds.h"
#include "wake_velocity/wake_village_boat.h"
#include "wake_velocity/wake_village_pilot.h"
#include "wake_velocity/wake_wave_trial.h"
#ifdef PROTEUS_BOAT_NET
#include "room/boat_server.h"
#include "wake_velocity/wake_velocity_host.h"
#include "wake_velocity/wake_velocity_local.h"
#include "wake_velocity/wake_velocity_net.h"
#endif
#include "platform/frame_pacer.h"
#include "render/profiler.h"
#include "wake_velocity/boat_title.h"
#include "wake_velocity/wake_window.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static WakeWindow app_window; // The one window; sessions borrow the title's.
static bool touch_screen; // --touch-menu: the picture fills the window and has buttons for fingers.
static WakeSdlHost *app_host; // Its SDL side; NULL before it opens.
static const BoatColor letterbox = { 14, 23, 32, 255 }; // Around the integer-scaled frame.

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
    View3D camera = boat_view_camera(boat, presentation, world, view->time, settings);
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

// The game's window needs a GPU, whichever renderer draws the scene.
static void report_no_gpu(const char *reason)
{
    fprintf(stderr,
        "Cannot open the game window with an SDL_GPU device: %s\n"
        "Playing needs a supported GPU driver. --renderer cpu --screenshot FILE still writes a\n"
        "still image without one.\n",
        reason);
}

// One frame of progress text in the open window.
static void draw_loading(const char *text)
{
    int sw = app_window.width, sh = app_window.height;
    int scale = sh / 200 > 1 ? sh / 200 : 1;
    BoatUiThemePalette palette = boat_ui_theme_palette();
    if (!wake_sdl_host_begin_frame(app_host))
        return;
    BoatUiCanvas *canvas
        = gpu_sdl_ui_begin_swapchain(app_host->ui, true, palette.panel, NULL, NULL);
    if (canvas) { // None while the window is minimised.
        boat_ui_canvas_text(canvas, text,
            (sw - boat_ui_canvas_text_width(canvas, text, 8 * scale)) / 2, sh / 2 - 4 * scale,
            8 * scale, palette.text);
        (void)gpu_sdl_ui_end_swapchain(app_host->ui);
    }
    wake_window_present();
}

static bool scenery_ready(const BoatWorldDefinition *location)
{
    return !location->mapped || boat_scenery_of(location->map);
}

static BoatWater session_water(const WakeLaunchOptions *options)
{
    if (options->trial.sea)
        return wake_wave_water(options->trial);
    if (options->story_coast)
        return (BoatWater) { .swell_scale = 1, .coast = options->story_coast };
    BoatWater water = boat_world_test_water(
        options->location, options->waves, options->current, options->crossing_wake);
    water.player_wake_enabled = options->player_wake;
    return water; // A solo session's voyage adds its exposure; rooms keep calm water.
}

static void draw_help(BoatUiCanvas *canvas, int width, int height, bool course, bool voyage,
    bool minimap, bool minimap_zoom, bool deathmatch, bool race, bool networked, bool plugin,
    bool work, bool villages, bool pip)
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
        "R: time and speed | Shift+R: repeat radio call",
        work         ? "Work: TAB crane/helm | F hook | L lash | G moor"
            : voyage ? "Hold Backspace 1 s: back to last shelter"
                     : "Hold Backspace 1 s: reset / restart",
        villages ? "E: moor at visitors' quay / talk | F: cast off" : "",
        pip ? "1: Pip steers where he knows the way | 2: other / skip" : "",
        work ? "Crane: A/D slew | W/S reach | Q/E hoist | 1/2/3 aim" : "",
        work ? "J: next site | Space: brake | menu: return crate" : "",
        plugin ? "F5: reload plugin | F6: undo | F7: apply" : "",
        plugin ? "F2 or `: live console (/help, /save)" : "",
        deathmatch ? "Space: water | E: stern wave | Q: torpedo | Tab: scores"
            : race ? "Hold Tab: race standings"
                   : "",
        deathmatch ? "V: toggle rearview mirror (starts hidden)" : "",
        minimap ? (minimap_zoom ? "N: map | scroll/Z: zoom | drag: pan" : "N: map") : "",
        villages ? "J: open / fold the notebook" : "",
        "H: hide / show the instruments and everything else",
        "+/-: zoom | PgUp/PgDn: height",
        "C: reset camera | F3: profiler | F4: performance report",
        networked ? "" : "[ / ] or , / .: time 0.25x..8x | \\ or 0: 1x",
        "F11: fullscreen",
        course ? "Altered live time: practice, no best/export" : "",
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

static BoatRect replay_timeline(int width)
{
    return (BoatRect) { 16, 160, fminf(416, width - 32), 12 };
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
        BoatRect bar = replay_timeline(width);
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
static NetHost net_host; // The room this session started with --host, if any.
#endif

// The steering mode a session ended in, so the title remembers changes made in game.
static bool session_mouse_steering;
static bool session_no_audio;
static bool session_verbose; // --verbose.
// The latest session launch's diagnostic, for the title's message line.
static char session_failure[192];
static enum { RADIO_VOICE, RADIO_CAPTIONS, RADIO_OFF } radio_mode;

typedef struct {
    BoatRadio log;
    BoatRadioAudio *audio;
    double now;
    bool voice_started, begun;
} WakeRadio;

static BoatRadioView update_radio(WakeRadio *radio, const BoatMapDescription *map,
    const BoatViewState *view, BoatCalls *calls, double later, bool work_mode, bool paused,
    bool shift, WakeSound *sound, WakeMusic *music)
{
    if (radio_mode == RADIO_OFF)
        return (BoatRadioView) { 0 };
    boat_radio_audio_pause(radio->audio, paused);
    if (paused)
        return (BoatRadioView) { 0 };

    // Use listening time so fast-forward and replay seeking cannot cut a call short.
    float dt = fminf(app_window.frame_time, .1f);
    radio->now += dt;
    double now = radio->now;
    // The F10 clock keeps running under a fixed sky, but a package that holds the light holds
    // Pip's watch too: it is LATER by so many hours. Work has its own saved clock.
    uint64_t tick = waterfront_service_tick(view->time);
    float hour = work_mode && view->props
        ? (float)fmod(view->props->lighting_hours, 24.0)
        : boat_hour_later((double)boat_local_tick(tick) / BOAT_HOUR_TICKS, later);
    float speed = hypotf(view->boat.velocity.x, view->boat.velocity.y);
    BoatRadio *log = &radio->log;
    uint64_t serial = log->serial;
    if (!radio->begun) // Opening a trip is not arriving.
        boat_radio_begin(log, map, view->boat.position);
    radio->begun = true;
    boat_radio_arrivals(
        log, map, view->boat.position, speed, hour, boat_calls_standings(calls), now);
    boat_radio_antics(log, view->boat.motion_state, now);
    log->foreign = strcmp(boat_calls_language(calls), "en") != 0;
    char words[BOAT_PLUGIN_RADIO_TEXT];
    if (boat_calls_radio(calls, words))
        boat_radio_say(log, words, now);
    if (host_input_key_pressed(&app_window.input, HOST_KEY_R)) {
        if (shift)
            boat_radio_replay(log, now);
        else
            boat_radio_report(log, speed, hour, now);
    }
    const BoatRadioMessage *message = boat_radio_update(log, now);
    if (message && serial != log->serial) {
        radio->voice_started = false;
        if (!message->silent)
            boat_radio_audio_play(radio->audio,
                message->spoken_text[0] ? message->spoken_text : message->text, false);
    }
    float level = 0;
    float remaining = boat_radio_audio_update(radio->audio, &level);
    if (remaining > 0)
        radio->voice_started = true;
    // Keep the caption alive while the voice worker prepares the clip.
    if (remaining != 0)
        boat_radio_bind(log, now, remaining > 0 ? remaining : .1);
    wake_sound_duck(sound, &music->adaptive, remaining > 0, dt);
    float elapsed = (float)(now - log->started);
    if (message && remaining == 0 && !radio->voice_started && now + .5 < log->until) {
        // Animate silent calls, including failed speech. Leave the reading tail still.
        float beat = .5f + .5f * sinf(24 * elapsed);
        level = beat * (.44f + .2f * sinf(7 * elapsed));
    }
    return (BoatRadioView) { .text = message ? message->text : NULL,
        .elapsed = elapsed,
        .remaining = (float)(log->until - now),
        .level = level };
}

static bool console_save(
    void *context, const WakePlugin *plugin, const char *directory, char *message, size_t capacity)
{
    (void)context;
    return wake_plugin_save(plugin, directory, message, capacity);
}

// The `/work` console requests of a working-harbour run: developer review tools that used to be
// command-line options. They act on the running session between frames.
typedef struct {
    WakeWork *work;
    BoatSession *session;
    WakeLightingReview *review;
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
        if (!wake_work_review_pose(r->work, r->session, argument, wake_app_now())) {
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
        if (!wake_lighting_review_begin(r->review, argument)) {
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

// Snapshot the retained samples before writing: the
// export itself is outside the measured window and cannot become the hitch it describes.
static bool export_performance(BoatCapture *capture, const WakePerformanceInfo *info,
    const char *destination, char *notice, size_t notice_size)
{
    char written[4096] = { 0 }, error[512];
    bool ok = wake_performance_export(
        capture, info, destination, written, sizeof(written), error, sizeof(error));
    if (ok) {
        printf("performance_report %s\n", written);
        fflush(stdout);
        if (notice)
            snprintf(notice, notice_size, "Performance report: %s (F4 again for another)", written);
    } else {
        fprintf(stderr, "Performance report failed: %s\n", error);
        if (written[0])
            fprintf(stderr, "Retained report folder: %s\n", written);
        if (notice)
            snprintf(notice, notice_size, "Performance report failed: %s", error);
    }
    return ok;
}

// Graphics review (Batch B): F8 steps back through the water layers on the GPU renderer.
static const char *const water_layer_names[] = { "WATER: ALL", "WATER: NO FAR LIFE",
    "WATER: G3 ONLY", "WATER: STAMP ONLY", "WATER: ANALYTIC WAKES" };
#define WATER_LAYERS (int)(sizeof(water_layer_names) / sizeof(*water_layer_names))

// The performance capture's preset: default, gpu-aa, high (with HDR), high-ldr or hdr.
static const char *presentation_preset(bool aa, BoatResolution resolution, bool hdr)
{
    if (aa)
        return "gpu-aa";
    if (resolution == BOAT_RESOLUTION_2X)
        return hdr ? "2x" : "2x-ldr";
    if (resolution == BOAT_RESOLUTION_HIGH)
        return hdr ? "high" : "high-ldr";
    return hdr ? "hdr" : "default";
}

// Adapt the layout's reflection size to the Nordic water and its --nordic-reflections choice.
static void nordic_reflection_size(int *width, int *height, int scene_scale, int scene_width,
    int scene_height, bool nordic, bool skyline, int reflections)
{
    // Resolve the skyline at least once per desktop logical pixel, even under SSAA.
    if (skyline && scene_scale == 1) {
        *width = 320;
        *height = 200;
    }
    if (nordic && reflections == 1) {
        *width /= 2;
        *height /= 2;
    } else if (nordic && reflections == 2) {
        *width = scene_width;
        *height = scene_height;
    }
}

// Size the scene and its reflection for LAYOUT; failure keeps the previous targets. Mapped Nordic
// places keep the finer reflection for skyline detail.
static bool apply_screen_layout(
    WakeSdlRenderer *sdl, BoatScreenMetrics metrics, bool nordic, bool mapped, int reflections)
{
    nordic_reflection_size(&metrics.reflection_width, &metrics.reflection_height,
        metrics.scene_scale, metrics.scene_width, metrics.scene_height, nordic, nordic && mapped,
        reflections);
    return wake_sdl_renderer_resize(sdl, &metrics);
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
            if (session_verbose)
                fprintf(stderr, "Room music resolved: %s (%s)\n", room->music.package_id,
                    room->music.cue_id);
        } else {
            fprintf(stderr, "Room music %s (%s) unavailable (%s): %s; using local music\n",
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
    return wake_worlds(
        boat_asset_path(assets, sizeof(assets), "") ? assets : "", wake_assets_installed());
}

// Load the world of a pack: registry entry ID, or FILE as named. Loading blocks, so it is announced
// before: in the title's window, or on stderr when the session has not opened one yet. False with
// session_failure set and nothing loaded.
static bool enter_world(const char *id, const char *file, const char *terrain)
{
    char path[4096];
    WakeWorld named = wake_world_file(), *world = &named;
    if (id) {
        WakeWorlds *worlds = registry();
        world = wake_worlds_find(worlds, id);
        // The title has listed the made worlds; --world has not.
        char data[1024], folder[1024];
        if (!world && !strncmp(id, WAKE_WORLDS_MADE, strlen(WAKE_WORLDS_MADE))
            && boat_replay_data_directory(data, sizeof(data))
            && boat_made_worlds_folder(data, folder, sizeof(folder))) {
            wake_worlds_made(worlds, folder);
            world = wake_worlds_find(worlds, id);
        }
        if (!world || !world->offered || !wake_worlds_path(worlds, world, path, sizeof(path))) {
            if (world)
                snprintf(session_failure, sizeof(session_failure), "World %s is not offered: %s.",
                    id, world->refusal);
            else
                snprintf(session_failure, sizeof(session_failure), "No world called \"%s\".", id);
            fprintf(stderr, "%s\n", session_failure);
            return false;
        }
    }
    if (id && !strcmp(id, "lofoten") && !file && !terrain) {
        BoatWorldPack *staged = wake_title_scene_take_pack();
        if (staged) {
            if (wake_world_adopt(world, &staged, session_failure, sizeof(session_failure)))
                return true;
            wake_title_scene_discard_handoff();
            (void)boat_world_pack_leave(staged);
            free(staged);
            fprintf(stderr, "%s\n", session_failure);
            return false;
        }
    }
    wake_title_scene_discard_handoff();
    if (app_host) {
        char text[128];
        snprintf(text, sizeof(text), "LOADING %s", world->title);
        draw_loading(text);
    } else
        fprintf(stderr, "Loading world %s.\n", file ? file : id);
    if (id && !world->made)
        wake_assets_need_world(path);
    if (wake_world_enter(
            world, file ? file : path, terrain, session_failure, sizeof(session_failure)))
        return true;
    fprintf(stderr, "%s\n", session_failure);
    return false;
}

// Load the music package bundled at PACKAGE in the assets, which may be NULL. Returns a retained
// BoatPluginMusic* for the caller to release, or NULL on absence or failure (missing music never
// blocks play).
static BoatPluginMusic *load_music(const char *package)
{
    char dir[4096];
    if (!package || !boat_asset_path(dir, sizeof(dir), package))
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
    if (!loaded)
        fprintf(stderr, "Music %s unavailable: %s\n", dir,
            diag.message[0] ? diag.message : boat_plugin_status_name(status));
    else if (session_verbose)
        fprintf(stderr, "Music loaded: %s (%s) from %s\n", loaded->package.id, loaded->package.cue,
            dir);
    free(pkg);
    free(files);
    return loaded;
}

#define WAKE_TITLE_INTRO_DURATION 1.4f
#define WAKE_TITLE_INTRO_MAX_DISTANCE 120.0f

typedef struct {
    bool active;
    float elapsed; // Virtual seconds (dt <= 0.1f; never wall-clock sleep).
    float duration;
    float start_heading;
    float start_distance;
    float start_height;
    BoatVec2 start_focus; // Title camera's 2D world focus (title boat_pos + title aside).
} WakeTitleIntro;

typedef struct {
    bool active, rescue, swapped, open_quay, travel;
    float elapsed; // Virtual seconds (dt <= 0.1f; never wall-clock sleep).
    float target_hour;
    char caption[BOAT_PLUGIN_RADIO_TEXT];
} WakeNightFade;

// The active simulation borrows the session and its long-lived authority and plugin hosts.
typedef struct {
    WakeLaunchOptions *options;
    BoatSession *session;
    ObjectStudy *objects;
    WakeWork *work;
    WakePlugin *plugin;
    WakeBridge *bridge;
    WakeCommand *command;
    WakeConsole *console;
    BoatCalls *calls; // Going ashore in a generated world.
    BoatCallsSave *calls_save;
    WakeVillageBoat *village_boat;
    WakeVillagePilot *pilot; // Open in HALVFEM only.
    BoatCamera camera_left; // The view of the boat that the crew is leaving.
    WakeWaveLog wave_log;
    BoatConvoy *convoy; // The boats of the calls' package.
    BoatRocked *rocked; // Whom of it the player's wake reaches.
    BoatHourHold hour; // And its light.
    WakeTitleIntro title_intro; // Smooth camera glide from the live HALVFEM title backdrop.
    WakeNightFade night_fade; // Overnight rorbu sleep and morning rescue transition.
    char morning_radio[BOAT_PLUGIN_RADIO_TEXT]; // Pip's morning rescue line after fade-in.
    bool plugin_active, networked;
#ifdef PROTEUS_BOAT_NET
    WakeRoom *net;
    WakeLocal *local;
    WakePluginAuthority *plugin_authority;
#endif
    BoatWorldResources *worlds;
    double accumulator;
    int demo_tick;
    bool work_was_active, plugin_reset_pending;
} WakePlay;

// No wakes yet. The boats of a package leave theirs in the same water, but in a room they are
// not there: everybody has to feel the same waves.
static void still_water(WakePlay *play)
{
    const WakeLaunchOptions *options = play->options;
    if (play->objects)
        object_study_reset(play->objects, play->session, options->object_crossing,
            options->object_life, options->object_height);
    play->session->world.water.crowd = options->connect_to ? NULL : &play->convoy->wakes;
}

#ifdef PROTEUS_BOAT_NET
static bool local_eligible(const WakePlay *play)
{
    const WakeLaunchOptions *options = play->options;
    if (play->networked || options->work_mode || !play->objects || play->objects->crossing
        || play->session->runs.playing)
        return false;
    if (options->pack_world)
        return true;
    if (!play->plugin_active)
        return false;
    if (options->course)
        return play->plugin->host.kind == BOAT_PLUGIN_KIND_COURSE;
    return play->plugin->host.kind == BOAT_PLUGIN_KIND_FREE
        || (play->plugin->host.kind == BOAT_PLUGIN_KIND_VOYAGE && play->session->voyage_route);
}
#endif

// Step the camera to the boat that the player has now, and keep how far they have zoomed.
static void adjust_boat_camera(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatCamera *base = &options->camera_default, *camera = &options->camera_settings;
    const BoatCamera last = *base, asked = *camera;
    *base = wake_village_boat_camera(play->village_boat, options->camera_own);
    base->fixed_fov = last.fixed_fov;
    *camera = *base;
    camera->fixed_fov = asked.fixed_fov;
    camera->distance = options->camera_distance_set
        ? asked.distance
        : boat_clamp(
              base->distance + (asked.distance - last.distance), fminf(8, base->distance), 48);
    camera->height = options->camera_height_set
        ? asked.height
        : boat_clamp(base->height + (asked.height - last.height), fminf(4, base->height), 36);
}

// Change to the boat a village lets the player have, or back.
static void follow_village_boat(WakePlay *play)
{
    if (!wake_village_boat_update(play->village_boat, play->calls, play->session))
        return;
    play->camera_left = play->options->camera_settings;
    adjust_boat_camera(play);
}

static bool piloted(const WakePlay *play) { return play->pilot->open && play->pilot->pilot.active; }

// 0 at normal speed to 1 at 12x and more, while Pip steers.
static float pilot_haste(const WakePlay *play)
{
    return piloted(play) ? boat_clamp(log2f(play->pilot->pilot.rate) / log2f(12), 0, 1) : 0;
}

static float title_intro_progress(const WakePlay *play)
{
    if (!play->title_intro.active || play->title_intro.duration <= 0.0f)
        return 1.0f;
    float u = boat_clamp(play->title_intro.elapsed / play->title_intro.duration, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

static void step_title_intro(WakePlay *play, bool active, float dt)
{
    if (!play->title_intro.active || !active)
        return;
    play->title_intro.elapsed += fminf(dt, 0.1f);
    if (play->title_intro.elapsed >= play->title_intro.duration)
        play->title_intro.active = false;
}

// The player's camera, on its way over with the crew while they change boats,
// or gliding down from the live HALVFEM title vantage on launch.
static BoatCamera view_camera(const WakePlay *play)
{
    BoatCamera camera = play->options->camera_settings;
    if (play->title_intro.active && !play->session->runs.playing) {
        const float s = title_intro_progress(play);
        const BoatVec2 start_aside
            = boat_vec2_sub(play->title_intro.start_focus, play->session->boat.position);
        camera.aside = boat_vec2_scale(start_aside, 1.0f - s);
        camera.distance = boat_lerp(play->title_intro.start_distance, camera.distance, s);
        camera.height = boat_lerp(play->title_intro.start_height, camera.height, s);
        camera.fixed_fov = true;
        if (camera.close)
            camera.unsettled = 1.0f - s;
        return camera;
    }
    const float fast = pilot_haste(play);
    if (fast > 0) { // Farther off and steadier the faster the time goes.
        camera.distance = boat_lerp(camera.distance, 25, fast);
        camera.height = boat_lerp(camera.height, 9, fast);
        camera.unsettled = camera.close ? fast : 0;
        return camera;
    }
    const Boat *boat = &play->session->boat;
    if (play->session->runs.playing)
        return camera;
    if (!wake_village_boat_transfer_active(play->village_boat)) {
        camera.height = wake_village_boat_camera_over(
            play->village_boat, boat->position, boat->heading, camera);
        return camera;
    }
    float left;
    const BoatVec2 at = wake_village_boat_transfer_view(play->village_boat, &left);
    camera.aside = boat_vec2_sub(at, boat->position);
    camera.distance = boat_lerp(camera.distance, play->camera_left.distance, left);
    camera.height = boat_lerp(camera.height, play->camera_left.height, left);
    camera.unsettled = camera.close != play->camera_left.close ? left : 0;
    camera.height = wake_village_boat_camera_over(play->village_boat, at, boat->heading, camera);
    return camera;
}

typedef struct {
    BoatMenu menu;
    bool help_visible, mouse_captured, replay_dragging;
    float mouse_wheel;
    BoatResetHold reset_hold;
    WakeTouchControls touch_controls;
    WakeTouchLayout touch_layout;
} WakeControls;

typedef struct {
    int width, height;
    char assets[4096];
    BoatColor *pixels;
    Renderer3D renderer;
    BoatCpuView cpu_view;
    WakeCpuMirror cpu_mirror;
    WakeSdlRenderer *sdl;
    bool nordic_water, nordic_mapped;
    BoatMinimap minimap;
    BoatMinimapMode minimap_mode;
    float minimap_zoom;
    BoatRect minimap_screen;
    bool minimap_dragging;
    BoatVec2 minimap_drag_anchor;
    BoatChartSave chart; // What the player has seen of a generated world.
    WakeDiscovery discoveries;
    bool mirror_enabled, ambient_occlusion;
    bool hud_hidden, notes_folded; // The player's wish: H and J. A trip begins with a folded one.
    bool notes_known; // The lines from the last trip are no news.
    unsigned notes_read; // boat_quay_notes_mark of the lines that the player last saw.
    int water_layer, review_label_frames;
    const char *review_label;
    bool hidden, vsync, window_owned, window_ready;
    int paced_refresh_rate;
    FramePacer pacer, minimized_pacer;
} WakeDisplay;

typedef struct {
    WakeSound sound;
    WakeRadio radio;
    WakeMusic music;
    BoatMusicCatalog catalog;
    char music_plugins[4096]; // Borrowed by the catalog.
    BoatPluginMusic *room_music, *world_music, *default_music;
    uint32_t room_revision;
    uint64_t room_digest, plugin_epoch;
    unsigned plugin_number, plugin_requests;
    int64_t objective_tick;
} WakeAudio;

typedef struct {
    Profiler profiler;
    BoatProfile boat_profile;
    BoatProfileSnapshot boat_snapshot;
    ProfilerSnapshot snapshot;
    VirtualSize size;
    double next_snapshot_time;
    BoatCapture capture;
    WakePerformanceInfo info;
    double previous_start, notice_until;
    int segment_map;
    char notice[512], device[192];
    WakeLightingReview lighting_review;
} WakeProfiling;

// Reuse the backing storage for screenshots and live frames. Replay flags carry animation
// across frames. The selected pointers borrow this storage or the live simulation.
typedef struct {
    BoatViewState live, playback, ghost, other;
    BoatPresentation playback_presentation;
    BoatWorld playback_world;
    BoatViewProps archipelago_light;
    BoatModel aboard; // What the player carries for somebody, and the boat somebody let them have.
    Mesh3D solids; // That and their other boats.
    BoatMinimapBoat charted[BOAT_QUAY_LEFT];
    bool archipelago_cycle;
    BoatReplayFlag playback_flag, ghost_flag;
    BoatFlag ghost_cloth;
    const BoatViewState *view, *ghost_view;
    const BoatPresentation *presentation;
    const BoatWorld *world;
    const BoatFlag *ghost_view_flag;
    float ghost_opacity;
    BoatRivals rivals;
    bool mirror_visible;
    BoatRadioView radio_view;
} WakeScene;

// Fresh for each trip through the window loop, including frames that grant no ticks.
typedef struct {
    WakeScene *scene;
    BoatAppInput app_input;
    BoatScreenMetrics layout;
    BoatMenuPlacement menu_placement;
    BoatRect minimap_bounds;
    int time_direction;
    bool time_normal, menu_was_open, active, console_simulating;
    bool mouse_driving, precision, replay_adjusted;
    bool plugin_restart, reset_requested, performance_request;
    float steering_target, steering_rate, thrust_target;
    bool hdr_active, capture_frame, capture_failed;
    unsigned long long serial;
    BoatFrameMetrics metrics;
    double started_at, present_started_at, compose_start, screen_end;
} WakeFrame;

static void replay_input(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    if (!frame->active)
        controls->replay_dragging = false;
    double course_input_started_at = wake_app_now();
    if (options->course && frame->active) {
        if (host_input_key_pressed(&app_window.input, HOST_KEY_G))
            session->runs.ghost_visible = !session->runs.ghost_visible;
        if (session->course.next_gate == 0 || session->course.next_gate == BOAT_COURSE_GATES
            || session->runs.playing) {
            const BoatReplay *selected = host_input_key_pressed(&app_window.input, HOST_KEY_L)
                ? &session->runs.last
                : host_input_key_pressed(&app_window.input, HOST_KEY_B) ? &session->runs.best
                                                                        : NULL;
            if (selected && boat_replay_play(&session->runs, selected)) {
                play->accumulator = 0;
                controls->replay_dragging = false;
                frame->replay_adjusted = true;
            }
        }
        if (session->runs.playing) {
            double duration = session->runs.playing->splits[BOAT_COURSE_GATES - 1];
            if (host_input_key_pressed(&app_window.input, HOST_KEY_SPACE)) {
                if (session->runs.replay_time == duration)
                    boat_replay_seek(&session->runs, 0);
                session->runs.paused = !session->runs.paused;
            }
            if (host_input_key_pressed(&app_window.input, HOST_KEY_ENTER)) {
                boat_replay_seek(&session->runs, 0);
                session->runs.paused = false;
                frame->replay_adjusted = true;
            }
            if (frame->time_direction)
                boat_replay_speed_step(&session->runs, frame->time_direction);
            int seek = (host_input_key_pressed(&app_window.input, HOST_KEY_RIGHT)
                           || host_input_key_repeated(&app_window.input, HOST_KEY_RIGHT))
                - (host_input_key_pressed(&app_window.input, HOST_KEY_LEFT)
                    || host_input_key_repeated(&app_window.input, HOST_KEY_LEFT));
            bool shift = host_input_key_down(&app_window.input, HOST_KEY_LEFT_SHIFT)
                || host_input_key_down(&app_window.input, HOST_KEY_RIGHT_SHIFT);
            if (seek) {
                boat_replay_seek(
                    &session->runs, session->runs.replay_time + seek * (shift ? 5 : 1));
                frame->replay_adjusted = true;
            }
            if (host_input_key_pressed(&app_window.input, HOST_KEY_HOME)
                || host_input_key_pressed(&app_window.input, HOST_KEY_END)) {
                boat_replay_seek(&session->runs,
                    host_input_key_pressed(&app_window.input, HOST_KEY_END) ? duration : 0);
                frame->replay_adjusted = true;
            }
            BoatRect bar = replay_timeline(app_window.width);
            BoatRect hit = { bar.x - 4, bar.y - 6, bar.width + 8, bar.height + 12 };
            if (frame->app_input.pointer_pressed
                && boat_rect_contains(hit, frame->app_input.pointer))
                controls->replay_dragging = true;
            if (controls->replay_dragging) {
                boat_replay_seek(
                    &session->runs, (frame->app_input.pointer.x - bar.x) / bar.width * duration);
                session->runs.paused = true;
                frame->replay_adjusted = true;
                if (!frame->app_input.pointer_down)
                    controls->replay_dragging = false;
            }
        }
    }
    if (frame->active && !play->networked) {
        if (session->runs.playing) {
            if (frame->time_normal)
                session->runs.replay_speed_index = BOAT_TIME_NORMAL;
        } else {
            options->time_speed_index
                = boat_time_speed_step(options->time_speed_index, frame->time_direction);
            if (frame->time_normal)
                options->time_speed_index = BOAT_TIME_NORMAL;
        }
    }
    frame->metrics.course_replay_ms += (float)((wake_app_now() - course_input_started_at) * 1000.0);
}

// Whether the talk on the quay took this frame's keys.
static bool frame_ashore(
    WakePlay *play, const WakeControls *controls, const WakeFrame *frame, bool console)
{
    if (!app_window.focused || controls->menu.open || controls->help_visible || console
        || play->night_fade.active)
        return false;
    const HostInput *input = &app_window.input;
    BoatCallsInput keys = { .toggle = host_input_key_pressed(input, HOST_KEY_E),
        .back = frame->app_input.back,
        .up = frame->app_input.up,
        .down = frame->app_input.down,
        .confirm = frame->app_input.activate,
        .cast_off = host_input_key_pressed(input, HOST_KEY_F) };
    return boat_calls_input(play->calls, keys);
}

static bool menu_input(
    WakePlay *play, WakeControls *controls, WakeDisplay *display, WakeFrame *frame)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    WakeConsole *console = play->console;
    if (touch_screen && options->gpu_enabled) {
        // A phone may have been turned.
        wake_touch_frame(app_window.width, app_window.height, &display->width, &display->height);
        bool weapons = false;
#ifdef PROTEUS_BOAT_NET
        weapons = play->net && wake_room_deathmatch(play->net);
#endif
        controls->touch_layout = wake_touch_layout(display->width, display->height, weapons);
        BoatRect touch_bounds = boat_screen_metrics(options->resolution, display->width,
            display->height, app_window.width, app_window.height)
                                    .destination;
        wake_touch_update(&controls->touch_controls, &app_window.input, &controls->touch_layout,
            touch_bounds,
            !controls->menu.open && !controls->help_visible && !options->demo
                && !session->runs.playing);
        options->mouse_steering = false; // The first finger would steer as well.
    }
    frame->app_input = boat_app_input_sample(&app_window.input);
    uint32_t character;
    bool help_pressed = false;
    char console_line[WAKE_CONSOLE_INPUT] = { 0 };
    // PC: the live console owns typed input while it is open. It is unavailable in rooms
    // (no package), replays, demos and screenshots.
    bool console_just_opened = false;
    bool console_was_open = console->open;
    bool console_available = play->plugin_active && !play->networked && !options->demo
        && !options->screenshot && !session->runs.playing && !controls->menu.open
        && !controls->help_visible;
    if (console_available && !console->open && wake_console_open_pressed(&app_window.input)
        && app_window.focused) {
        wake_console_open(console, PROTEUS_VERSION);
        console_was_open = true; // Consume the opening key's own character this frame.
        console_just_opened = true;
        frame->plugin_restart
            |= wake_command_frame(play->command, play->plugin, session, wake_app_now());
    }
    if (console->open && !console_just_opened
        && wake_console_update(console, &app_window.input, display->width, display->height,
            console_line, sizeof(console_line))) {
        wake_console_begin_command(console, console_line);
        if (options->course)
            session->runs.practice = true;
        frame->plugin_restart |= wake_command_submit(
            play->command, play->plugin, session, console_line, wake_app_now());
    }
    // Bracket and backslash sit behind AltGr on many layouts, so time keys also match the
    // typed character, and , . 0 serve as layout-independent alternatives.
    while ((character = host_input_next_text(&app_window.input)) != 0) {
        if (console->open || console_was_open)
            continue;
        help_pressed |= character == '?';
        frame->time_direction
            += (character == ']' || character == '.') - (character == '[' || character == ',');
        frame->time_normal |= character == '\\' || character == '0';
    }
    app_window.text_input = console->open;
    if (!console->open) {
        frame->time_direction
            += (int)frame->app_input.bracket_right - (int)frame->app_input.bracket_left;
        frame->time_normal |= frame->app_input.backslash;
        frame->time_direction = frame->time_direction > 0 ? 1 : frame->time_direction < 0 ? -1 : 0;
        if (help_pressed)
            controls->help_visible = !controls->help_visible;
    }
    // Ashore, the menu's keys do not steer, and Escape only ends the talk.
    if (frame_ashore(play, controls, frame, console->open || console_was_open)) {
        frame->app_input = (BoatAppInput) { .pointer = frame->app_input.pointer,
            .pause = frame->app_input.pause };
        frame->time_direction = 0;
        frame->time_normal = false;
    }
    // Menu shortcuts release capture without changing steering mode. P preserves fullscreen.
    frame->menu_was_open = controls->menu.open;
    bool menu_pressed
        = !console->open && !console_was_open && (frame->app_input.back || frame->app_input.pause);
    if (wake_fullscreen_key_pressed(&app_window.input))
        wake_window_toggle_fullscreen(&app_window);
    if (menu_pressed) {
        if (controls->help_visible)
            controls->help_visible = false;
        else if (controls->menu.open)
            controls->menu.open = false;
        else
            boat_menu_open(&controls->menu);
    }
    bool menu_gate = boat_menu_gate(
        frame->menu_was_open, controls->menu.open, controls->help_visible, app_window.focused);
    frame->layout = boat_screen_metrics(
        options->resolution, display->width, display->height, app_window.width, app_window.height);
    int scale = frame->layout.scale;
    BoatRect destination = frame->layout.destination;
    // A failed high-resolution reallocation keeps drawing at the previous size.
    (void)apply_screen_layout(display->sdl, frame->layout, display->nordic_water,
        display->nordic_mapped, options->nordic.value[NORDIC_REFLECTIONS]);
    // High resolution draws the menu at the HUD's finer grid (never below one pixel).
    int menu_zoom = scale / options->hud_scale < 1 ? 1 : scale / options->hud_scale;
    frame->menu_placement = (BoatMenuPlacement) { .x
        = destination.x + (float)((display->width * scale - 320 * menu_zoom) / 2),
        .y = destination.y + (float)((display->height * scale - 200 * menu_zoom) / 2),
        .zoom = (float)menu_zoom };
    if (touch_screen) // At most 48 window units each, and all four rows fit.
        controls->menu.row_height
            = (int)fminf(48, (float)(display->height * scale - 60) / 4) / menu_zoom;
    if (menu_gate) {
        BoatMenuChoice choice = boat_menu_update(
            &controls->menu, &frame->app_input, frame->menu_placement, app_window.frame_time);
        if (choice == BOAT_MENU_RESUME)
            controls->menu.open = false;
        else if (choice == BOAT_MENU_CONTROLS)
            controls->help_visible = true;
        else if (choice == BOAT_MENU_RETURN) {
            wake_work_return_crate(play->work);
            controls->menu.open = false;
        } else if (choice == BOAT_MENU_RESET) {
            frame->reset_requested = true;
            controls->menu.open = false;
        } else if (choice == BOAT_MENU_LEAVE)
            return false;
        else if (choice == BOAT_MENU_FULLSCREEN)
            wake_window_toggle_fullscreen(&app_window);
        else if (choice == BOAT_MENU_STEERING) {
            options->mouse_steering = !options->mouse_steering;
            if (options->mouse_steering)
                controls->mouse_wheel = session->boat.wheel;
        }
    }
    // A click that resumes play is not also a replay-timeline click.
    frame->active = app_window.focused && !controls->help_visible && !controls->menu.open
        && !frame->menu_was_open;
    if (console->open || console_was_open)
        frame->active = false;
    return true;
}

// World X/Z focus that keeps simulation point ANCHOR at minimap frame pixel PX at ZOOM.
static BoatVec2 minimap_focus_for_anchor(
    const BoatMinimap *minimap, BoatVec2 anchor, BoatVec2 px, float zoom)
{
    const BoatMinimapLayer *chart = &minimap->layers[BOAT_MINIMAP_CHART];
    const float new_scale = chart->scale * zoom;
    const float cx = (float)BOAT_MINIMAP_TRIM + (float)chart->base.width * 0.5f;
    const float cy = (float)BOAT_MINIMAP_TRIM + (float)chart->base.height * 0.5f;
    return (BoatVec2) { anchor.x - (cx - px.x) / new_scale, anchor.y - (cy - px.y) / new_scale };
}

static bool frame_input(WakePlay *play, WakeControls *controls, WakeDisplay *display,
    WakeProfiling *profile, WakeFrame *frame)
{
    if (!menu_input(play, controls, display, frame))
        return false;
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    bool mouse_toggle_pressed = wake_mouse_toggle_pressed(&app_window.input);
    bool toggle_mouse
        = frame->active && !options->demo && !session->runs.playing && mouse_toggle_pressed;
    if (toggle_mouse) {
        options->mouse_steering = !options->mouse_steering;
        if (options->mouse_steering)
            controls->mouse_wheel = session->boat.wheel;
    }
    frame->mouse_driving = options->mouse_steering && !options->demo && !session->runs.playing;
    bool capture_mouse = frame->active && frame->mouse_driving;
    wake_mouse_capture(&app_window, capture_mouse, controls->mouse_captured);
    bool capture_changed = capture_mouse != controls->mouse_captured;
    controls->mouse_captured = capture_mouse;
    // Capture warps the native cursor; discard that frame's delta. Stop moving to
    // hold this target, rather than deriving steering from a screen position.
    if (controls->mouse_captured && !capture_changed)
        controls->mouse_wheel
            = boat_mouse_wheel(controls->mouse_wheel, frame->app_input.pointer_delta.x);
    if (!frame->active && play->networked)
        controls->mouse_wheel = 0; // The authority neutralizes inactive controls too.
    frame->steering_target = frame->mouse_driving ? controls->mouse_wheel : NAN;
    frame->steering_rate
        = (float)((int)frame->app_input.helm_right - (int)frame->app_input.helm_left);
    // The open console takes typed input, but the world keeps running with a neutral helm.
    frame->console_simulating
        = play->console->open && !play->networked && !options->demo && !session->runs.playing;
    if (frame->console_simulating) {
        frame->steering_target = 0;
        frame->steering_rate = 0;
    }
    if (frame->active && options->harbour.enabled)
        wake_harbour_input(&options->harbour, &app_window.input);
    if (frame->active && host_input_key_pressed(&app_window.input, HOST_KEY_F3)) {
        options->profiler_visible = !options->profiler_visible;
        profile->next_snapshot_time = 0;
    }
    if (frame->active && options->gpu_enabled
        && host_input_key_pressed(&app_window.input, HOST_KEY_F8)) {
        display->water_layer = (display->water_layer + 1) % WATER_LAYERS;
        wake_sdl_renderer_set_water_layer(display->sdl, display->water_layer);
        display->review_label = water_layer_names[display->water_layer];
        display->review_label_frames = 180;
    }
    if (frame->active && options->gpu_enabled
        && host_input_key_pressed(&app_window.input, HOST_KEY_F9)) {
        // Graphics review (Batch C): the map's baked ambient occlusion on or off.
        display->ambient_occlusion = !display->ambient_occlusion;
        wake_sdl_renderer_set_ambient_occlusion(display->sdl, display->ambient_occlusion);
        display->review_label
            = display->ambient_occlusion ? "AMBIENT OCCLUSION: ON" : "AMBIENT OCCLUSION: OFF";
        display->review_label_frames = 180;
    }
    frame->performance_request
        = frame->active && host_input_key_pressed(&app_window.input, HOST_KEY_F4);
    if (!frame->active || controls->mouse_captured || display->hud_hidden
        || display->minimap_mode == BOAT_MINIMAP_HIDDEN)
        display->minimap_dragging = false;
    if (frame->active && boat_minimap_ready(&display->minimap)) {
        const bool can_zoom = boat_minimap_can_zoom(&display->minimap);
        if (host_input_key_pressed(&app_window.input, HOST_KEY_N)) {
            const bool open = display->hud_hidden || display->minimap_mode == BOAT_MINIMAP_HIDDEN;
            display->minimap_dragging = false;
            if (!open)
                display->minimap_mode = BOAT_MINIMAP_HIDDEN;
            else if ((display->minimap_zoom > 1.0f || display->minimap.pinned) && can_zoom) {
                display->minimap.zoom = display->minimap_zoom;
                display->minimap_mode = BOAT_MINIMAP_CLOSE;
            } else {
                display->minimap_mode = BOAT_MINIMAP_CHART;
            }
        } else if (!display->hud_hidden && display->minimap_mode != BOAT_MINIMAP_HIDDEN
            && can_zoom) {
            const BoatRect r = display->minimap_screen;
            const float mx = app_window.input.mouse_x, my = app_window.input.mouse_y;
            const bool over_chart = !controls->mouse_captured && r.width > 0 && r.height > 0
                && mx >= r.x && mx < r.x + r.width && my >= r.y && my < r.y + r.height;
            const BoatRect bounds = boat_minimap_bounds(&display->minimap, display->minimap_mode);
            const BoatVec2 cursor_px = r.width > 0 && r.height > 0
                ? (BoatVec2) { (mx - r.x) * bounds.width / r.width,
                      (my - r.y) * bounds.height / r.height }
                : (BoatVec2) { 0 };
            if (host_input_key_pressed(&app_window.input, HOST_KEY_Z)) {
                display->minimap_dragging = false;
                display->minimap.pinned = false;
                if (display->minimap_mode == BOAT_MINIMAP_CLOSE) {
                    display->minimap_zoom = 1.0f;
                    display->minimap.zoom = 1.0f;
                    display->minimap_mode = BOAT_MINIMAP_CHART;
                } else {
                    display->minimap_zoom = (float)BOAT_MINIMAP_CLOSER;
                    display->minimap.zoom = display->minimap_zoom;
                    display->minimap_mode = BOAT_MINIMAP_CLOSE;
                }
            } else {
                // Click-drag on the chart pans freely across the world.
                if (over_chart && app_window.input.left_pressed) {
                    display->minimap_dragging = true;
                    display->minimap_drag_anchor = boat_minimap_unproject(
                        &display->minimap, display->minimap_mode, cursor_px);
                }
                if (display->minimap_dragging) {
                    if (!app_window.input.left_down)
                        display->minimap_dragging = false;
                    else {
                        const BoatVec2 focus = minimap_focus_for_anchor(&display->minimap,
                            display->minimap_drag_anchor, cursor_px, display->minimap_zoom);
                        const BoatMinimapLayer *chart
                            = &display->minimap.layers[BOAT_MINIMAP_CHART];
                        const BoatVec2 centre = boat_minimap_unproject(&display->minimap,
                            BOAT_MINIMAP_CHART,
                            (BoatVec2) { (float)BOAT_MINIMAP_TRIM + (float)chart->base.width * 0.5f,
                                (float)BOAT_MINIMAP_TRIM + (float)chart->base.height * 0.5f });
                        if (display->minimap_zoom <= 1.0f
                            && fabsf((focus.x - centre.x) * chart->scale) <= 6.0f
                            && fabsf((focus.y - centre.y) * chart->scale) <= 6.0f) {
                            display->minimap.pinned = false;
                            display->minimap_mode = BOAT_MINIMAP_CHART;
                        } else {
                            display->minimap.focus = focus;
                            display->minimap.pinned = true;
                            display->minimap.zoom = display->minimap_zoom;
                            display->minimap_mode = BOAT_MINIMAP_CLOSE;
                        }
                    }
                }
                // Vertical scroll zooms smoothly; when hovering the chart it zooms toward the
                // cursor and keeps that center even when zoomed all the way out to 1x.
                const float wheel = app_window.input.wheel_y;
                if (wheel != 0) {
                    float next = fmaxf(1.0f,
                        fminf((float)BOAT_MINIMAP_CLOSER,
                            display->minimap_zoom * expf(wheel * 0.25f)));
                    if (next < 1.02f && wheel < 0)
                        next = 1.0f;
                    if (over_chart) {
                        const BoatVec2 anchor = boat_minimap_unproject(
                            &display->minimap, display->minimap_mode, cursor_px);
                        display->minimap.focus
                            = minimap_focus_for_anchor(&display->minimap, anchor, cursor_px, next);
                        display->minimap.pinned = true;
                        if (display->minimap_dragging)
                            display->minimap_drag_anchor = anchor;
                    }
                    display->minimap_zoom = next;
                    display->minimap.zoom = next;
                    display->minimap_mode = next <= 1.0f && !display->minimap.pinned
                        ? BOAT_MINIMAP_CHART
                        : BOAT_MINIMAP_CLOSE;
                }
            }
        }
    }
    if (frame->active && play->calls->revision && !options->harbour.inspect
        && host_input_key_pressed(&app_window.input, HOST_KEY_J))
        display->notes_folded = !display->hud_hidden && !display->notes_folded;
    if (frame->active && host_input_key_pressed(&app_window.input, HOST_KEY_H))
        display->hud_hidden = !display->hud_hidden;
    else if (frame->active
        && (host_input_key_pressed(&app_window.input, HOST_KEY_N)
            || host_input_key_pressed(&app_window.input, HOST_KEY_J)))
        display->hud_hidden = false; // What was asked for is seen.
#ifdef PROTEUS_BOAT_NET
    if (frame->active && play->net && wake_room_deathmatch(play->net)
        && host_input_key_pressed(&app_window.input, HOST_KEY_V))
        display->mirror_enabled = !display->mirror_enabled;
#endif
    if (frame->active) {
        float dt = fminf(app_window.frame_time, 0.1f);
        int zoom = (host_input_key_down(&app_window.input, HOST_KEY_MINUS)
                       || host_input_key_down(&app_window.input, HOST_KEY_KP_SUBTRACT))
            - (host_input_key_down(&app_window.input, HOST_KEY_EQUAL)
                || host_input_key_down(&app_window.input, HOST_KEY_KP_ADD));
        int elevation = host_input_key_down(&app_window.input, HOST_KEY_PAGE_UP)
            - host_input_key_down(&app_window.input, HOST_KEY_PAGE_DOWN);
        options->camera_settings.distance = fmaxf(fminf(8, options->camera_default.distance),
            fminf(48, options->camera_settings.distance + zoom * 12 * dt));
        options->camera_settings.height = fmaxf(fminf(4, options->camera_default.height),
            fminf(36, options->camera_settings.height + elevation * 8 * dt));
        if (host_input_key_pressed(&app_window.input, HOST_KEY_C))
            options->camera_settings = options->camera_default;
    }
    frame->precision
        = frame->active && !options->demo && !session->runs.playing && frame->app_input.precision;
    frame->thrust_target = frame->active && !options->demo && !session->runs.playing
        ? boat_pedal_target(
              frame->app_input.throttle_up, frame->app_input.throttle_down, frame->precision)
        : 0;
    replay_input(play, controls, frame);
    frame->reset_requested
        |= boat_reset_hold_update(&controls->reset_hold, frame->app_input.backspace_down,
            frame->active && !session->runs.playing && !options->work_mode, app_window.frame_time);
    return true;
}

static bool authority_error(const char *message, const char *reason)
{
    snprintf(session_failure, sizeof(session_failure), "%s: %s.", message, reason);
    fprintf(stderr, "%s\n", session_failure);
    return false;
}

static bool plugin_input(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    WakePlugin *plugin = play->plugin;
    // A plugin revision changes between this frame's ticks; a new exposure restarts below.
    // Tool requests arrive whether or not the window has focus.
    if (options->bridge_path)
        frame->plugin_restart |= wake_bridge_frame(play->bridge, plugin, session, wake_app_now());
    if (play->plugin_active && plugin->authoring) {
        frame->plugin_restart |= wake_plugin_frame(plugin, session,
            frame->active && host_input_key_pressed(&app_window.input, HOST_KEY_F5),
            frame->active && host_input_key_pressed(&app_window.input, HOST_KEY_F6),
            frame->active && host_input_key_pressed(&app_window.input, HOST_KEY_F7),
            wake_app_now());
    }
    if (play->plugin_active)
        frame->plugin_restart |= wake_command_frame(play->command, plugin, session, wake_app_now());
#ifdef PROTEUS_BOAT_NET
    // L1b: authoring runs on the local authority too; a request it could not take stops the
    // session (D10).
    if (play->plugin_authority->failed) {
        return authority_error("Single player stopped", play->local->local.failure);
    }
#endif
    // L4b: the local authority's isolated evaluation holds a reset until its result.
    bool local_waiting = false;
#ifdef PROTEUS_BOAT_NET
    local_waiting = wake_local_waiting(play->local);
#endif
    if (play->plugin_active && local_waiting) {
        play->plugin_reset_pending |= frame->reset_requested;
        frame->reset_requested = false; // The local frame below still services the authority.
    } else if (play->plugin_reset_pending) {
        frame->reset_requested = true;
        play->plugin_reset_pending = false;
    }
    if (frame->reset_requested) {
        frame->thrust_target = 0;
        controls->mouse_wheel = 0;
        frame->steering_target = frame->mouse_driving ? 0 : NAN;
    }
    return true;
}

// Keep a saved landing or explicit launch only if the active hull fits there. Start on
// the moving surface so the first tick in an exposed trough cannot count as a leap.
static bool settle_story_boat(WakePlay *play, double time)
{
    BoatSession *s = play->session;
    Boat *b = &s->boat;
    if (!wake_village_boat_launch(s, time)) {
        fprintf(stderr, "No clear launch for the HALVFEM boat.\n");
        return false;
    }
    const BoatWaterSample water = boat_water_query_borrowed(&s->world.water, b->position, time);
    b->height = water.height;
    b->vertical_velocity = water.velocity.y;
    s->presentation.camera_heading = b->heading;
    return true;
}

static void seat_story_approach(WakePlay *play, double time)
{
    BoatSession *session = play->session;
    const BoatVisitorQuay *home
        = boat_quay_for_place(play->calls->quays, play->calls->quay_count, 0);
    BoatVec2 pos = { 0 };
    float hdg = 0;
    if (home
        && boat_quay_approach_launch(home, &session->world, session->handling, time, &pos, &hdg)) {
        boat_session_set_launch(session, pos, hdg);
        session->boat.position = pos;
        session->boat.heading = hdg;
    }
}

static bool restart_session(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    WakePlugin *plugin = play->plugin;
#ifdef PROTEUS_BOAT_NET
    WakeLocal *local = play->local;
    const uint64_t start_tick = local->start_tick;
#endif
    if (piloted(play))
        wake_village_pilot_stop(play->pilot, WAKE_PILOT_TAKEN);
    frame->thrust_target = 0;
    play->title_intro.active = false;
    if (options->trial.sea)
        wake_wave_report(&play->wave_log, session, options->trial);
    const bool rescue = play->calls->rescue && session->boat.motion_state == BOAT_CAPSIZED;
    if (rescue) {
        boat_session_respawn(session);
        uint64_t woke_tick = session->tick;
        if (!options->lighting_hour_set && !options->daylight_set
            && boat_calls_advance_morning(play->calls, session->tick,
                play->night_fade.active ? play->night_fade.target_hour : BOAT_MORNING_HOUR,
                &woke_tick))
            boat_session_set_tick(session, woke_tick);
        boat_calls_return(play->calls, &session->boat, &session->world, session->handling,
            boat_session_time(session));
        if (!play->calls->anchored && !options->start_set)
            seat_story_approach(play, boat_session_time(session));
#ifdef PROTEUS_BOAT_NET
        local->start_tick = session->tick;
#endif
    } else {
        boat_session_restart(session, session_water(options));
        if (play->calls->revision) {
            play->calls->moor = BOAT_MOOR_FREE;
            play->calls->moored_quay = play->calls->ready_quay = -1;
            play->calls->open = false;
            play->calls->at = -1;
        }
    }
    if (play->village_boat->open)
        boat_calls_sync_handling(play->calls, &play->village_boat->handling);
    if (play->calls->rescue
        && !settle_story_boat(play, rescue ? boat_session_time(session) : options->clock_seconds))
        return false;
    if (options->trial.sea)
        wake_wave_begin(&play->wave_log, play->local, options, session);
    if (options->course && frame->plugin_restart) {
        // An applied course edit is another course: its runs and bests are its own.
        boat_replay_destroy(&session->runs.last);
        boat_replay_destroy(&session->runs.reference);
        select_course_best(session, options->data_dir, options->waves);
        boat_replay_runs_reset(&session->runs);
    }
    if (options->work_mode && frame->plugin_restart && play->plugin_active)
        wake_work_use(play->work, boat_plugin_host_active(&plugin->host));
    if (options->work_mode
        && !wake_work_reset(play->work, session, frame->plugin_restart && !frame->reset_requested,
            wake_app_now())) {
        // D10: back to the title; the leave-time save below still runs.
        return authority_error("Working harbour stopped", play->work->local.failure);
    }
    still_water(play);
    play->accumulator = 0;
#ifdef PROTEUS_BOAT_NET
    // A revision that no longer runs on the local authority continues on the direct path
    // from the reset session, which starts its own objective below.
    if (local->active && !local_eligible(play)) {
        wake_local_close(local);
        wake_plugin_attach(plugin, NULL);
    }
#endif
    if (play->plugin_active)
        wake_plugin_reset_objective(plugin, session);
#ifdef PROTEUS_BOAT_NET
    // A restart recreates both endpoints with a new generation.
    if (local->active)
        local_plugin(local, plugin, play->plugin_active); // The revision may be new.
    if (local->active && !wake_local_restart(local, session, play->objects, wake_app_now())) {
        return authority_error("Single player stopped", local->local.failure);
    } else if (!local->active && local_eligible(play)) {
        // L7: a session that started by viewing a replay (--replay) runs no authority;
        // its restart is the first live run, which starts the local session.
        local_plugin(local, plugin, play->plugin_active);
        if (play->plugin_active)
            wake_plugin_attach(plugin, play->plugin_authority);
        if (!wake_local_open(local, session, play->objects, play->worlds, wake_app_now())) {
            return authority_error("Single player could not start", local->local.failure);
        }
    }
    local->start_tick = rescue ? session->tick : start_tick;
#endif
    play->demo_tick = 0;
    controls->replay_dragging = false;
    return true;
}

static float night_fade_alpha(const WakeNightFade *fade)
{
    if (!fade || !fade->active)
        return 0.0f;
    const float t = fade->elapsed;
    if (t < 0.60f) {
        const float u = boat_clamp(t / 0.60f, 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    }
    if (t < 1.45f)
        return 1.0f;
    const float u = boat_clamp((t - 1.45f) / 0.70f, 0.0f, 1.0f);
    return 1.0f - u * u * (3.0f - 2.0f * u);
}

static void begin_sleep_fade(WakePlay *play, const BoatPluginSleep *sleep)
{
    if (!play || !sleep || play->night_fade.active)
        return;
    const bool sv = !strcmp(boat_calls_language(play->calls), "sv");
    play->night_fade = (WakeNightFade) { .active = true,
        .rescue = false,
        .open_quay = boat_calls_quay(play->calls) != NULL,
        .target_hour = sleep->hour };
    if (sleep->caption[0])
        snprintf(play->night_fade.caption, sizeof(play->night_fade.caption), "%s", sleep->caption);
    else
        snprintf(play->night_fade.caption, sizeof(play->night_fade.caption), "%s",
            sv ? "En varm koj i rorbun. Vågorna kluckar stilla."
               : "A warm bunk in the rorbu. The sea turns quiet.");
}

static void begin_rescue_fade(WakePlay *play)
{
    if (!play || play->night_fade.active)
        return;
    const bool sv = !strcmp(boat_calls_language(play->calls), "sv");
    const bool held = boat_calls_hour(play->calls).held;
    play->night_fade
        = (WakeNightFade) { .active = true, .rescue = true, .target_hour = BOAT_MORNING_HOUR };
    snprintf(play->night_fade.caption, sizeof(play->night_fade.caption), "%s",
        held ? (sv ? "Uppdragen i land. Tryggt tillbaka vid kajen."
                   : "Pulled ashore. Safe back at the quay.")
             : (sv ? "Uppdragen i land. Trygg vid kajen till morgonen."
                   : "Pulled ashore. Safe at the quay by morning."));
}

static bool apply_night_midpoint(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    BoatSession *session = play->session;
    WakeLaunchOptions *options = play->options;
    if (play->night_fade.rescue) {
        const bool sv = !strcmp(boat_calls_language(play->calls), "sv");
        const bool held = boat_calls_hour(play->calls).held;
        if (!restart_session(play, controls, frame))
            return false;
        boat_calls_keep(play->calls_save, play->calls);
        snprintf(play->morning_radio, sizeof(play->morning_radio), "%s",
            held ? (sv ? "Tillbaka vid kajen med hel båt. Redo när du är."
                       : "Back at the quay in one piece. Ready when you are.")
                 : (sv ? "God morgon. Torra strumpor och hel båt. Redo när du är."
                       : "Morning. Dry socks, boat's in one piece. Ready when you are."));
        return true;
    }
    uint64_t woke_tick = session->tick;
    if (boat_calls_advance_morning(
            play->calls, session->tick, play->night_fade.target_hour, &woke_tick)) {
        boat_session_set_tick(session, woke_tick);
        session->boat.velocity = (BoatVec2) { 0 };
        session->boat.yaw_velocity = 0;
        session->boat.throttle = session->boat.engine_response = 0;
        if (play->calls->rescue && !settle_story_boat(play, boat_session_time(session)))
            return false;
        if (play->objects)
            object_study_reset(play->objects, session, options->object_crossing,
                options->object_life, options->object_height);
        play->accumulator = 0;
#ifdef PROTEUS_BOAT_NET
        if (play->local->active) {
            play->local->start_tick = session->tick;
            if (!wake_local_restart(play->local, session, play->objects, wake_app_now()))
                return authority_error("Single player stopped", play->local->local.failure);
        }
#endif
        wake_village_boat_lie_by_morning(play->village_boat, play->calls, session);
        boat_calls_keep(play->calls_save, play->calls);
    }
    return true;
}

static void begin_travel_fade(WakePlay *play, const char *to)
{
    play->night_fade = (WakeNightFade) { .active = true, .travel = true };
    const bool sv = !strcmp(boat_calls_language(play->calls), "sv");
    snprintf(play->night_fade.caption, sizeof(play->night_fade.caption),
        sv ? "På väg mot %s." : "Under way to %s.", to);
}

// The cut: the boat lies off the quay it was bound for, and the clock has run for as long as the
// rest of the crossing would have taken.
static bool apply_travel_midpoint(WakePlay *play)
{
    BoatSession *session = play->session;
    BoatPilot *pilot = &play->pilot->pilot;
    const BoatVisitorQuay *to = wake_village_pilot_to(play->pilot);
    if (!pilot->active || !to)
        return true;
    const float left = boat_pilot_left(pilot);
    const double seconds = left / pilot->cruise;
    const uint64_t tick = session->tick + (uint64_t)llround(seconds * BOAT_TICK_HZ);
    const double time = boat_tick_seconds(tick);
    BoatVec2 position;
    float heading;
    if (boat_pilot_hands_over(pilot)) { // No farther than to the heavy sea.
        position = boat_pilot_end(pilot, &heading);
        Boat there = session->boat;
        there.position = position;
        there.heading = heading;
        if (!boat_handling_clear(&there, &session->world, session->handling, time))
            return true;
    } else if (!boat_quay_approach_launch(
                   to, &session->world, session->handling, time, &position, &heading)) {
        return true; // Somebody is in the way. Carry on from here.
    }
    boat_session_respawn(session);
    session->boat.position = position;
    session->boat.heading = heading;
    boat_session_set_tick(session, tick);
    play->calls->seconds += seconds;
    if (!settle_story_boat(play, time))
        return false;
    if (play->objects)
        object_study_reset(play->objects, session, play->options->object_crossing,
            play->options->object_life, play->options->object_height);
    play->accumulator = 0;
#ifdef PROTEUS_BOAT_NET
    if (play->local->active) {
        play->local->start_tick = tick;
        if (!wake_local_restart(play->local, session, play->objects, wake_app_now()))
            return authority_error("Single player stopped", play->local->local.failure);
    }
#endif
    if (play->options->pilot.boat)
        fprintf(stderr, "pilot=cut to=%s metres=%.0f skipped=%.0f s\n",
            play->calls->places[to->place].name, left, seconds);
    wake_village_pilot_stop(play->pilot, WAKE_PILOT_THERE);
    return true;
}

static bool step_night_fade(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    WakeNightFade *fade = &play->night_fade;
    if (!fade->active)
        return true;
    fade->elapsed += fminf(app_window.frame_time, 0.1f);
    if (!fade->swapped && fade->elapsed >= 0.65f) {
        fade->swapped = true;
        if (!(fade->travel ? apply_travel_midpoint(play)
                           : apply_night_midpoint(play, controls, frame)))
            return false;
    }
    if (fade->elapsed >= 2.15f) {
        const bool reopen = fade->open_quay && boat_calls_quay(play->calls) != NULL;
        *fade = (WakeNightFade) { 0 };
        if (reopen) {
            play->calls->open = true;
            play->calls->selected = 0;
        }
    }
    return true;
}

static void direct_ticks(WakePlay *play, WakeFrame *frame, BoatInput input)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    ObjectStudy *objects = play->objects;
    while (play->accumulator >= BOAT_TICK_SECONDS) {
        if (play->plugin_active)
            wake_plugin_before_tick(play->plugin);
        if (options->demo && options->demo_idle)
            timed_boat_step(session, (BoatInput) { 0 }, &frame->metrics, objects);
        else if (options->demo)
            demo_step(session, play->demo_tick++, &frame->metrics, objects);
        else if (piloted(play))
            timed_boat_step(session,
                boat_pilot_helm(
                    &play->pilot->pilot, &session->boat, boat_tick_seconds(session->tick + 1)),
                &frame->metrics, objects);
        else
            timed_boat_step(session,
                boat_helm_input(
                    &session->boat, input, frame->thrust_target, frame->steering_target),
                &frame->metrics, objects);
        if (play->plugin_active)
            wake_plugin_after_tick(play->plugin, session);
        play->accumulator -= BOAT_TICK_SECONDS;
    }
}

#ifdef PROTEUS_BOAT_NET
static bool local_ticks(WakePlay *play, WakeFrame *frame, BoatInput input)
{
    WakeLocal *local = play->local;
    bool ok = play->options->demo
        ? wake_local_scripted_frame(local, play->session, play->objects, &play->accumulator,
              wake_app_now(), &frame->metrics)
        : wake_local_frame(local, play->session, play->objects, &play->accumulator, input,
              frame->thrust_target, frame->steering_target, wake_app_now(), &frame->metrics);
    if (!ok)
        return authority_error("Single player stopped", local->local.failure);
    local_view(play->plugin_authority, local);
    return true;
}
#endif

static bool pilot_ticks(WakePlay *play, WakeFrame *frame)
{
    WakeVillagePilot *pilot = play->pilot;
    const uint64_t tick = play->session->tick;
#ifdef PROTEUS_BOAT_NET
    WakeLocal *local = play->local;
    if (local->active) {
        const BoatLocalScript *before = local->script;
        local->script = &pilot->script;
        const bool ok = wake_local_scripted_frame(local, play->session, play->objects,
            &play->accumulator, wake_app_now(), &frame->metrics);
        local->script = before;
        if (!ok)
            return authority_error("Single player stopped", local->local.failure);
        local_view(play->plugin_authority, local);
    } else
#endif
        direct_ticks(play, frame, (BoatInput) { 0 });
    // What does not fit is dropped: a slow machine sails more slowly, and never falls behind.
    play->accumulator = fmin(play->accumulator, BOAT_TICK_SECONDS);
    boat_pilot_note(&pilot->pilot, fmin(app_window.frame_time, .1),
        (unsigned)(play->session->tick - tick), frame->metrics.physics_ms);
    return true;
}

static bool send_work_frame(WakePlay *play, const BoatWorkFrame *work_frame, double *accumulator)
{
    if (!wake_work_frame(play->work, play->session, accumulator, work_frame, wake_app_now()))
        return authority_error("Working harbour stopped", play->work->local.failure);
    return true;
}

static bool active_ticks(WakePlay *play, WakeFrame *frame, const BoatWorkFrame *work_frame)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    double raw_active_delta = app_window.frame_time;
    frame->metrics.discarded_active_ms
        = boat_profile_discarded_seconds(raw_active_delta, true) * 1000.0f;
    if (options->course && options->time_speed_index != BOAT_TIME_NORMAL && !session->runs.finished)
        session->runs.practice = true;
    if (piloted(play))
        play->accumulator += fmin(raw_active_delta, .1) * play->pilot->pilot.rate;
    else
        play->accumulator += options->work_mode
            ? boat_time_work_frame_seconds(
                  raw_active_delta, options->time_speed_index, play->work_was_active)
            : boat_time_frame_seconds(raw_active_delta, options->time_speed_index);

    // Only one owner spends the accumulated time. Any excess over an authority's
    // grant limit stays in the accumulator for the next frame.
    if (options->work_mode)
        return send_work_frame(play, work_frame, &play->accumulator);
    BoatInput input = { .steering_rate = frame->steering_rate };
    if (piloted(play))
        return pilot_ticks(play, frame);
#ifdef PROTEUS_BOAT_NET
    if (play->local->active)
        return local_ticks(play, frame, input);
#endif
    direct_ticks(play, frame, input);
    return true;
}

#ifdef PROTEUS_BOAT_NET
static bool advance_room(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    WakeRoom *net = play->net;
    BoatInput input = { .steering_rate = frame->active ? frame->steering_rate : 0 };
    // No multiplayer pause: the room keeps running while help or focus is away.
    uint32_t previous_life = net->own_life;
    if (!wake_room_frame(net, play->session, &app_window, input, frame->thrust_target,
            frame->steering_target, frame->active, frame->reset_requested))
        return false;
    if (net_host.running && !net_host_poll(&net_host, net->failure, sizeof(net->failure))) {
        fprintf(stderr, "%s\n", net->failure);
        return false;
    }
    if (net->own_life != previous_life) {
        frame->thrust_target = 0;
        controls->mouse_wheel = 0;
    }
    return true;
}
#endif

static bool recover_voyage(WakePlay *play, WakeFrame *frame)
{
    BoatSession *session = play->session;
    // The outing continues: back to the last shelter, clock, water and wakes running.
    frame->thrust_target = 0;
#ifdef PROTEUS_BOAT_NET
    WakeLocal *local = play->local;
    if (local->active) {
        // L1: the authority places the same recovery before the next frame's first tick.
        if (!wake_local_recover(local, session, play->objects)) {
            return authority_error("Single player stopped", local->local.failure);
        }
    } else
#endif
        boat_session_recover(session);
    if (play->plugin_active)
        wake_plugin_after_tick(play->plugin, session);
    play->accumulator = 0;
    return true;
}

static void advance_replay(WakePlay *play, WakeFrame *frame)
{
    BoatSession *session = play->session;
    play->accumulator = 0;
    double course_started_at = wake_app_now();
    boat_replay_advance(
        &session->runs, frame->replay_adjusted ? 0 : app_window.frame_time, frame->active);
    frame->metrics.course_replay_ms += (float)((wake_app_now() - course_started_at) * 1000.0);
}

static bool pause_simulation(WakePlay *play)
{
    play->accumulator = 0;
#ifdef PROTEUS_BOAT_NET
    // Service pending plugin requests and results without granting ticks.
    WakeLocal *local = play->local;
    if (local->active) {
        double none = 0;
        if (!wake_local_frame(local, play->session, play->objects, &none, (BoatInput) { 0 }, 0, NAN,
                wake_app_now(), NULL)) {
            return authority_error("Single player stopped", local->local.failure);
        }
        local_view(play->plugin_authority, local);
    }
#endif
    return true;
}

static void flush_session(WakePlay *play, const WakeControls *controls, WakeFrame *frame)
{
    BoatSession *session = play->session;
    // Course saves wait until the frame's ticks are done.
    double flush_started_at = wake_app_now();
    if (play->options->work_mode) {
        wake_work_sync(play->work, session);
        wake_work_save_frame(
            play->work, controls->menu.open || controls->help_visible, app_window.focused);
    }
    boat_session_flush(session);
    frame->metrics.course_replay_ms += (float)((wake_app_now() - flush_started_at) * 1000.0);
}

static bool update_frame(WakePlay *play, WakeControls *controls, WakeFrame *frame)
{
    if (frame->active && !play->night_fade.active
        && play->session->boat.motion_state == BOAT_CAPSIZED
        && play->calls->wreck >= BOAT_CALLS_RESCUE_SECONDS)
        begin_rescue_fade(play);
    if (!plugin_input(play, controls, frame))
        return false;

    if (play->night_fade.active) {
        frame->thrust_target = 0;
        if (!step_night_fade(play, controls, frame))
            return false;
        return pause_simulation(play);
    }

    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    double simulation_started_at = wake_app_now();
    bool simulating = frame->active || frame->console_simulating;

    // Collect work actions before dispatch. A restart discards them, active ticks
    // carry them with the grant, and other frames send them alone below.
    BoatWorkFrame work_frame = { 0 };
    bool work_pending = options->work_mode;
    if (work_pending)
        work_frame
            = wake_work_frame_input(play->work, &app_window.input, frame->active && !options->demo,
                options->demo, frame->steering_target, frame->steering_rate, frame->thrust_target);

    if (play->networked) {
#ifdef PROTEUS_BOAT_NET
        if (!advance_room(play, controls, frame))
            return false;
#endif
    } else if (frame->reset_requested && session->voyage.route && !frame->plugin_restart) {
        if (!recover_voyage(play, frame))
            return false;
    } else if (frame->reset_requested || frame->plugin_restart) {
        work_pending = false;
        if (!restart_session(play, controls, frame))
            return false;
    } else if (session->runs.playing) {
        advance_replay(play, frame);
    } else if (simulating) {
        work_pending = false;
        if (!active_ticks(play, frame, &work_frame))
            return false;
    } else if (!pause_simulation(play)) {
        return false;
    }

    if (work_pending) {
        // Even while paused, deliver actions such as RETURN CRATE or releasing the brake.
        double none = 0;
        if (!send_work_frame(play, &work_frame, &none))
            return false;
    }
    if (options->work_mode)
        play->work_was_active = simulating;
    frame->metrics.paused = !simulating || (session->runs.playing && session->runs.paused);
    frame->metrics.simulation_ms = (float)((wake_app_now() - simulation_started_at) * 1000.0);
    flush_session(play, controls, frame);
    return true;
}

static void update_audio(
    WakePlay *play, const WakeControls *controls, WakeAudio *audio, WakeFrame *frame)
{
    WakeScene *scene = frame->scene;
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    WakePlugin *plugin = play->plugin;
#ifdef PROTEUS_BOAT_NET
    WakeRoom *net = play->net;
#endif
    const BoatViewState *view = scene->view;
    const BoatPresentation *view_presentation = scene->presentation;
    const BoatWorld *view_world = scene->world;
    BoatVec2 flow = boat_water_current(view_world->water, view->boat.position);
    float water_speed = hypotf(view->boat.velocity.x - flow.x, view->boat.velocity.y - flow.y);
    BoatAudioInput audio_input = { .thrust = view->boat.engine_response,
        .engine_off = boat_calls_moored(play->calls),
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
    if (play->plugin_active) {
        const BoatPluginRevision *active_rev = boat_plugin_host_active(&plugin->host);
        if (plugin->host.epoch != audio->plugin_epoch) {
            unsigned rev_number = active_rev ? active_rev->number : 0;
            bool is_undo = rev_number < audio->plugin_number;
            wake_music_set_session_music(&audio->music,
                active_rev && active_rev->has_music ? active_rev->music : NULL, plugin->host.epoch,
                is_undo);
            audio->plugin_epoch = plugin->host.epoch;
            audio->plugin_number = rev_number;
        } else if (plugin->requests != audio->plugin_requests && !plugin->staging && plugin->alert
            && plugin->outcome && strcmp(plugin->outcome, "rejected") == 0) {
            wake_music_note_reload_failure(&audio->music);
            audio->plugin_requests = plugin->requests;
        }
        if (!plugin->staging)
            audio->plugin_requests = plugin->requests;
        if (!plugin->authority && plugin->run.objective.initialized
            && plugin->run.objective.music_control_enabled
            && plugin->run.objective.command_count > 0
            && plugin->run.objective.tick != audio->objective_tick) {
            wake_music_consume_objective(
                &audio->music, &plugin->run.objective, audio->plugin_number);
            audio->objective_tick = plugin->run.objective.tick;
        }
    }
    bool room_race = false;
    bool room_racing = false;
    bool room_deathmatch = false;
#ifdef PROTEUS_BOAT_NET
    if (net) {
        sync_room_music(&audio->music, &audio->catalog, net, &audio->room_music,
            &audio->room_revision, &audio->room_digest);
        room_race = wake_room_race(net);
        room_racing = room_race && net->client.race.phase == BOAT_RACE_RACING;
        room_deathmatch = wake_room_deathmatch(net);
    }
#endif
    bool course_racing = options->course && !session->runs.playing && session->course.enabled
        && session->course.next_gate >= 1 && session->course.next_gate < BOAT_COURSE_GATES;
    bool music_paused = controls->help_visible || controls->menu.open || frame->menu_was_open
        || (session->runs.playing && session->runs.paused);
    BoatMusicContext music_context = wake_music_build_context(view_world->definition->id,
        view->boat.position, water_speed, view->boat.planing, view->boat.wave_spray,
        view->boat.engine_response, session->voyage.exposed, options->work_mode, options->course,
        course_racing, room_race, room_racing, room_deathmatch, music_paused, app_window.focused);
    BoatMusicSelectDecision music_decision = wake_music_update(
        &audio->music, &music_context, fmin((double)app_window.frame_time, 0.1));
    if (play->morning_radio[0] && !play->night_fade.active && radio_mode != RADIO_OFF
        && frame->active && !music_paused) {
        boat_radio_say(&audio->radio.log, play->morning_radio, audio->radio.now);
        play->morning_radio[0] = 0;
    }
    char answer[BOAT_RADIO_TEXT];
    if (wake_village_pilot_says(play->pilot, answer) && radio_mode != RADIO_OFF)
        boat_radio_answer(&audio->radio.log, answer,
            strcmp(boat_calls_language(play->calls), "en") != 0, audio->radio.now);
    scene->radio_view = update_radio(&audio->radio, options->location->map, view, play->calls,
        scene->archipelago_cycle ? scene->archipelago_light.lighting_shift : 0, options->work_mode,
        !frame->active || music_paused, frame->app_input.precision, &audio->sound, &audio->music);
    wake_sound_update(&audio->sound, audio_input,
        music_decision.allow_sfx && (frame->active || frame->console_simulating)
            && (!session->runs.playing || !session->runs.paused));
}

static BoatCrewHull crew_hull_of(WakeTransferHull h)
{
    if (h == WAKE_TRANSFER_HULL_FISHING)
        return BOAT_CREW_HULL_FISHING;
    if (h == WAKE_TRANSFER_HULL_DINGHY)
        return BOAT_CREW_HULL_DINGHY;
    return BOAT_CREW_HULL_NONE;
}

// B at rest on the waves where it lies.
static Boat left_pose(const WakePlay *play, const WakeLeftBoat *b)
{
    Boat boat = { .position = b->position, .heading = b->heading };
    const float fore = b->boat.visual.length * .35f, side = b->boat.visual.beam * .35f;
    const BoatVec3 points[4] = { { 0, 0, -fore }, { 0, 0, fore }, { -side, 0, 0 }, { side, 0, 0 } };
    float height[4];
    for (int i = 0; i < 4; ++i) {
        const BoatVec3 p = boat_pose_attachment(&boat, points[i]);
        height[i] = boat_water_query_borrowed(
            &play->session->world.water, (BoatVec2) { -p.x, p.z }, boat_session_time(play->session))
                        .height;
    }
    boat.height = (height[0] + height[1] + height[2] + height[3]) / 4;
    boat.pitch = atanf((height[0] - height[1]) / (2 * fore));
    boat.roll = atanf((height[3] - height[2]) / (2 * side));
    return boat;
}

// Large, and there is one scene: the player's other boats, and everything in scene->solids.
static BoatModel left_boats;
static BoatVec3 solid_vertices[2 * 3 * BOAT_MODEL_MAX_TRIANGLES];
static Triangle3D solid_triangles[2 * BOAT_MODEL_MAX_TRIANGLES];

// The player's other boats where they lie, and their ropes. Not the one that the crew is leaving.
static void show_left_boats(const WakePlay *play, WakeScene *scene)
{
    const WakeVillageBoat *v = play->village_boat;
    const bool transfer = wake_village_boat_transfer_active(v);
    boat_model_begin(&left_boats);
    for (unsigned i = 0; i < v->left_count; ++i) {
        const WakeLeftBoat *b = &v->left[i];
        if (!b->lying)
            continue;
        const Boat pose = left_pose(play, b);
        if (b->tied) {
            BoatMooringView *mooring = &scene->live.mooring;
            const unsigned at = mooring->left_count++;
            mooring->left[at].quay = b->quay;
            mooring->left[at].boat = pose;
            mooring->left[at].length = b->boat.visual.length;
            mooring->left[at].beam = b->boat.visual.beam;
        }
        if (transfer && !strcmp(b->boat.id, v->transfer.left))
            continue;
        const size_t before = left_boats.mesh.triangle_count;
        const BoatCrewHull hull = crew_hull_of(wake_village_boat_hull(v, &b->boat));
        if (hull == BOAT_CREW_HULL_NONE)
            boat_cargo_view_moored(&left_boats, &pose, &b->boat);
        else
            boat_crew_hull_moored(&left_boats, hull, &pose);
        if (left_boats.overflow) { // Rather not there than half of it.
            left_boats.mesh.triangle_count = before;
            break;
        }
    }
}

static void add_solids(WakeScene *scene, const Mesh3D *from)
{
    const size_t first = scene->solids.triangle_count;
    memcpy(solid_vertices + 3 * first, from->vertices, 3 * from->triangle_count * sizeof(BoatVec3));
    for (size_t i = 0; i < from->triangle_count; ++i) {
        Triangle3D t = from->triangles[i];
        for (int k = 0; k < 3; ++k)
            t.vertices[k] += (unsigned int)(3 * first);
        solid_triangles[first + i] = t;
    }
    scene->solids.triangle_count += from->triangle_count;
}

// The wind calms with the night that VIEW shows, also when a package or an option has chosen it.
static void follow_light(
    const WakeLaunchOptions *options, const BoatViewState *view, BoatPresentation *presentation)
{
    float shown;
    double glitter;
    if (options->lighting_hour_set)
        shown = options->lighting_hour;
    else if (options->daylight_set)
        shown = boat_lerp(12, 22, options->daylight_phase);
    else if (!boat_view_lighting_clock(view, &shown, &glitter))
        shown = 12;
    presentation->light_ahead = shown - boat_archipelago_hour(view->time);
}

static void show_village_boat(const WakePlay *play, WakeScene *scene)
{
    const BoatCargoWorkboat *boat = wake_village_boat_shown(play->village_boat);
    const bool aboard = boat_calls_aboard(play->calls);
    if (!scene->archipelago_cycle && scene->live.props == &scene->archipelago_light)
        scene->live.props = NULL; // From the frame before.
    show_left_boats(play, scene);
    if (!boat && !aboard && !left_boats.mesh.triangle_count)
        return;
    Boat laden = scene->live.boat;
    laden.height -= boat_cast_sink(&scene->live.cast, scene->live.cast.sails);
    bool fishing = wake_village_boat_is_fishing(play->village_boat);
    const bool crewed = fishing || wake_village_boat_is_dinghy(play->village_boat);
    const WakeLeftBoat *beside = wake_village_boat_transfer_active(play->village_boat)
        ? wake_village_boat_left(play->village_boat, play->village_boat->transfer.left)
        : NULL;
    const bool transfer = beside;
    if (transfer) {
        const WakeBoatTransfer *tr = &play->village_boat->transfer;
        const Boat other = left_pose(play, beside);
        laden.position = tr->to; // Already, in the frame before the authority has it there.
        const BoatTransferVisual tv = {
            .from_hull = crew_hull_of(tr->from_hull),
            .to_hull = crew_hull_of(tr->to_hull),
            .old_boat = other,
            .new_boat = laden,
            .quay_wall = tr->quay_wall,
            .quay_outward = tr->quay_outward,
            .quay_deck_y = tr->quay_deck_y,
            .quay_half_length = tr->quay_half_length,
            .progress = wake_village_boat_transfer_progress(play->village_boat),
            .parcel = aboard,
        };
        if (!crewed)
            boat_cargo_view_boat(&scene->aboard, &laden, boat, aboard);
        boat_transfer_mesh(&scene->aboard, &tv, scene->live.time, crewed);
        if (tr->from_hull == WAKE_TRANSFER_HULL_NONE)
            boat_cargo_view_moored(&scene->aboard, &other, &beside->boat);
    } else if (fishing) {
        boat_cargo_view_fishing(&scene->aboard, &laden, scene->live.time, aboard);
    } else if (crewed) {
        boat_cargo_view_dinghy(&scene->aboard, &laden, scene->live.time, aboard);
    } else if (boat || aboard) {
        boat_cargo_view_boat(&scene->aboard, &laden, boat, aboard);
        if (boat)
            boat_crew_cockpit(&scene->aboard, &laden, scene->live.time, &boat->visual);
    } else {
        boat_model_begin(&scene->aboard);
    }
    if (crewed) {
        const BoatFlag *flag = &play->session->presentation.flag;
        BoatFlag rest;
        if (!flag->initialized) {
            rest.breeze = boat_presentation_breeze(
                &play->session->presentation, play->session->world.definition, scene->live.time);
            boat_flag_reset(
                &rest, boat_pose_hull(&laden), boat_pose_velocity(&laden), scene->live.time);
            flag = &rest;
        }
        boat_crew_flag(&scene->aboard, &laden, &flag->surface, fishing);
    }
    scene->solids = (Mesh3D) { solid_vertices, solid_triangles, 0 };
    add_solids(scene, &scene->aboard.mesh);
    add_solids(scene, &left_boats.mesh);
    scene->archipelago_light.solids = &scene->solids;
    scene->archipelago_light.hide_player = boat;
    scene->live.props = &scene->archipelago_light;
}

// What the package has put into the world, and its light.
static void show_calls(WakePlay *play, WakeScene *scene)
{
    BoatViewState *live = &scene->live;
    live->standings = boat_calls_standings(play->calls);
    live->cast = boat_calls_cast(play->calls);
    if (scene->archipelago_cycle)
        scene->archipelago_light.lighting_shift = boat_hour_follow(&play->hour,
            boat_calls_hour(play->calls), scene->archipelago_light.lighting_hours, live->time);
    const BoatWorldResources *world = play->session->world.resources;
    const BoatCargoWorkboat *lent = wake_village_boat_shown(play->village_boat);
    const BoatGeneratedWorld *generated = boat_generated_world(play->options->location->map);
    const BoatConvoyWater water = { &world->map, generated ? generated->life : NULL };
    const BoatConvoyPlayer player = { live->boat.position, live->boat.heading,
        lent ? lent->visual.length : 4.4f, lent ? lent->visual.beam : 1.7f };
    boat_convoy_update(play->convoy, &live->cast, &water, player, live->time);
    live->cast.afloat = play->convoy->shown;
    BoatRockedNews news[BOAT_ROCKED_NEWS];
    const BoatVec2 way = live->boat.velocity;
    const unsigned rocked
        = boat_rocked_update(play->rocked, &live->cast, play->session->world.water.objects,
            live->boat.position, hypotf(way.x, way.y), live->time, news);
    boat_calls_rocked(play->calls, news, piloted(play) ? 0 : rocked); // Pip's wake, not theirs.
    live->mooring = boat_calls_mooring_view(play->calls, lent ? lent->visual.length : 3.6f,
        lent ? lent->visual.beam : 1.5f, lent ? fmaxf(0.38f, lent->visual.beam * 0.24f) : 0.35f);
    show_village_boat(play, scene);
}

static void prepare_view(WakePlay *play, const WakeControls *controls, const WakeDisplay *display,
    WakeAudio *audio, WakeFrame *frame)
{
    WakeScene *scene = frame->scene;
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
#ifdef PROTEUS_BOAT_NET
    WakeRoom *net = play->net;
#else
    (void)display;
#endif
    double audio_started_at = wake_app_now();
    scene->live = boat_session_view(session);
    if (piloted(play)) {
        const float steady = 1 - .65f * pilot_haste(play); // In fast time the swell only shakes it.
        scene->live.boat.roll = remainderf(scene->live.boat.roll, 2 * BOAT_PI) * steady;
        scene->live.boat.pitch *= steady;
    }
    scene->live.saltvik = wake_harbour_view(&options->harbour, scene->live.time);
    scene->view = &scene->live;
    scene->presentation = &session->presentation;
    scene->world = &session->world;
    if (session->runs.playing
        && boat_replay_sample(session->runs.playing, session->runs.replay_time, &scene->playback,
            &scene->playback_presentation)) {
        boat_replay_animate_flag(session->runs.playing, &scene->playback, &scene->playback_flag,
            &scene->playback_presentation.flag);
        boat_world_init(&scene->playback_world, session->world.resources,
            boat_replay_water(session->runs.playing));
        scene->view = &scene->playback;
        scene->presentation = &scene->playback_presentation;
        scene->world = &scene->playback_world;
    }
    scene->live.skin = options->skin;
    if (options->work_mode)
        scene->live.props = wake_work_props(play->work);
    else if (scene->archipelago_cycle) {
        scene->archipelago_light = boat_archipelago_lighting(scene->live.time);
        scene->live.props = &scene->archipelago_light;
    }
    show_calls(play, scene);
    follow_light(options, &scene->live, &session->presentation);
#ifdef PROTEUS_BOAT_NET
    if (net) {
        scene->live.skin = wake_room_skin(net->client.slot); // Every client agrees.
        wake_room_race_view(net, &scene->live);
        wake_room_marks_view(net, &scene->live);
    }
#endif
    if (scene->view == &scene->playback)
        scene->playback.skin = options->skin;
    update_audio(play, controls, audio, frame);
    frame->metrics.audio_ms = (float)((wake_app_now() - audio_started_at) * 1000.0);
    double ghost_started_at = wake_app_now();
    scene->ghost_view = NULL;
    scene->ghost_view_flag = NULL;
    scene->ghost_opacity = 0;
    if (play->objects && play->objects->crossing) {
        scene->other = (BoatViewState) { .boat = *object_study_other(play->objects),
            .time = scene->live.time };
        scene->ghost_view = &scene->other;
        scene->ghost_view_flag = &play->objects->other_presentation.flag;
        scene->ghost_opacity = 1;
    }
    scene->rivals = (BoatRivals) { 0 };
    scene->mirror_visible = false;
#ifdef PROTEUS_BOAT_NET
    if (net) {
        wake_room_rivals(net, scene->live.time, &scene->rivals);
        // The chart takes the mirror's place while it is open.
        scene->mirror_visible = display->mirror_enabled && wake_room_deathmatch(net)
            && net->own_visible && display->minimap_mode == BOAT_MINIMAP_HIDDEN;
    }
#endif
    if (options->course && !session->runs.playing && session->runs.ghost_visible
        && session->runs.opponent.complete) {
        double fade = 1
            - fmax(
                0, session->course.elapsed - session->runs.opponent.splits[BOAT_COURSE_GATES - 1]);
        if (fade > 0
            && boat_replay_sample(
                &session->runs.opponent, session->course.elapsed, &scene->ghost, NULL)) {
            boat_replay_animate_flag(
                &session->runs.opponent, &scene->ghost, &scene->ghost_flag, &scene->ghost_cloth);
            scene->ghost_view = &scene->ghost;
            scene->ghost_view_flag = &scene->ghost_cloth;
            scene->ghost_opacity = .5f * (float)fade;
        }
    }
    frame->metrics.course_replay_ms += (float)((wake_app_now() - ghost_started_at) * 1000.0);
}

static bool render_scene(
    WakePlay *play, WakeDisplay *display, WakeProfiling *profile, WakeFrame *frame)
{
    WakeScene *scene = frame->scene;
    WakeLaunchOptions *options = play->options;
    WakeSdlRenderer *sdl = display->sdl;
    const BoatViewState *view = scene->view;
    const BoatWorld *view_world = scene->world;
    const BoatPresentation *view_presentation = scene->presentation;
    BoatPresentation intro_presentation;
    if (play->title_intro.active && !play->session->runs.playing) {
        intro_presentation = *view_presentation;
        const float s = title_intro_progress(play);
        const float delta = remainderf(
            view_presentation->camera_heading - play->title_intro.start_heading, 2 * BOAT_PI);
        intro_presentation.camera_heading
            = remainderf(play->title_intro.start_heading + delta * s, 2 * BOAT_PI);
        view_presentation = &intro_presentation;
    }
    double scene_started_at = wake_app_now();
    // A joined room may select a location whose pack is not loaded yet.
    if (!scenery_ready(view_world->definition)
        && !wake_assets_load_map(view_world->definition, display->assets)) {
        fprintf(stderr, "Cannot load the %s scenery: %s.\n", view_world->definition->name,
            boat_scenery_cause_text(boat_scenery_last_cause()));
        return false;
    }
    if (!options->gpu_enabled) {
        if (!boat_draw_scene(&display->renderer, &display->cpu_view, display->pixels,
                display->width, display->height, view, view_presentation, view_world,
                view_camera(play), &scene->rivals, scene->ghost_view, scene->ghost_view_flag,
                scene->ghost_opacity)
            || (scene->mirror_visible
                && !wake_cpu_mirror_update(
                    &display->cpu_mirror, view, view_presentation, view_world, &scene->rivals)))
            return false;
    }
    if (!wake_sdl_host_begin_frame(app_host))
        return false;
    if (options->gpu_enabled) {
        if (!wake_sdl_renderer_draw_scene(sdl, view, view_presentation, view_world,
                view_camera(play), &scene->rivals, scene->ghost_view, scene->ghost_view_flag,
                scene->ghost_opacity, scene->mirror_visible))
            return false;
    } else {
        BoatImage cpu_frame = {
            .width = display->width, .height = display->height, .pixels = (uint8_t *)display->pixels
        };
        BoatImage rearview = wake_cpu_mirror_image(&display->cpu_mirror);
        if (!wake_sdl_renderer_cpu_scene(sdl, &cpu_frame, scene->mirror_visible ? &rearview : NULL))
            return false;
    }
    frame->metrics.snapshot_render_ms = (float)((wake_app_now() - scene_started_at) * 1000.0);
    frame->hdr_active = wake_sdl_renderer_hdr_active(sdl);
    if (options->profiler_visible && frame->started_at >= profile->next_snapshot_time) {
        profile->snapshot = profiler_snapshot_ex(&profile->profiler, (float)scene->live.time,
            profile->size, frame->layout.destination,
            (ProfilerHostInfo) {
                .target_fps = options->fps == BOAT_FPS_60 ? 60
                    : options->fps == BOAT_FPS_120        ? 120
                                                          : 0,
                .monitor_refresh_rate = app_window.refresh_rate,
                .window_width = app_window.width,
                .window_height = app_window.height,
                .render_width = app_window.pixel_width,
                .render_height = app_window.pixel_height,
            });
        profile->boat_snapshot = boat_profile_snapshot(&profile->boat_profile);
        profile->snapshot.scene_label = options->location->name;
        profile->snapshot.renderer_label = wake_sdl_renderer_label(sdl);
        profile->snapshot.texture_upload_kib
            = options->gpu_enabled ? (play->objects ? 4 : 0) : profile->snapshot.framebuffer_kib;
        profile->next_snapshot_time = frame->started_at + 0.25;
    }
    return true;
}

typedef struct {
    BoatQuayNote notes[BOAT_PLUGIN_HUD];
    unsigned count;
    bool aboard;
} QuayBook;

static QuayBook quay_book(const BoatCalls *calls)
{
    QuayBook book = { 0 };
    if (!calls->revision)
        return book;
    const BoatPluginObjective *told = &calls->objective;
    book.count = told->hud_count;
    for (unsigned i = 0; i < told->hud_count; ++i) {
        unsigned line = 0; // In the order of their IDs.
        for (unsigned k = 0; k < told->hud_count; ++k)
            line += strcmp(told->hud[k].id, told->hud[i].id) < 0;
        const bool aboard = !strcmp(told->hud[i].id, BOAT_CALLS_ABOARD);
        book.notes[line] = (BoatQuayNote) {
            .text = told->hud[i].label, .value = (long long)told->hud[i].value, .aboard = aboard
        };
        book.aboard |= aboard;
    }
    return book;
}

// Nobody there leaves no place in it. FIGURE is kept while the talk is drawn.
static BoatQuayView quay_talk(const BoatCalls *calls, BoatFigure *figure)
{
    if (calls->moor == BOAT_MOOR_READY)
        return (BoatQuayView) {
            .place = boat_calls_moor_place(calls), .primary_key = "E", .primary_label = "MOOR"
        };
    if (calls->moor == BOAT_MOOR_GREETING)
        return (BoatQuayView) { .place = boat_calls_moor_place(calls),
            .primary_label = "TYING UP...",
            .secondary_key = "F",
            .secondary_label = "CAST OFF",
            .highlight_secondary = calls->throttle_hint > 0 };
    if (boat_calls_moored(calls) && (!calls->open || calls->returned || !boat_calls_quay(calls)))
        return (BoatQuayView) { .place = boat_calls_moor_place(calls),
            .primary_key = "E",
            .primary_label = "TALK",
            .secondary_key = "F",
            .secondary_label = "CAST OFF",
            .highlight_secondary = calls->throttle_hint > 0 };
    const BoatPluginQuay *quay = boat_calls_quay(calls);
    if (!quay)
        return (BoatQuayView) { 0 };
    BoatQuayView talk = { .place = boat_calls_place(calls),
        .who = quay->who,
        .text = quay->text,
        .row_count = quay->row_count,
        .selected = calls->selected,
        .regard = quay->regard,
        .open = calls->open };
    for (unsigned i = 0; i < quay->row_count; ++i)
        talk.rows[i] = quay->rows[i].label;
    if (boat_calls_moored(calls) && talk.open && talk.row_count < BOAT_QUAY_VIEW_ROWS)
        talk.rows[talk.row_count++] = "CAST OFF";
    const BoatCast *cast = boat_calls_cast(calls).cast;
    const BoatCastPerson *person = boat_cast_named(cast, quay->face[0] ? quay->face : quay->who);
    if (person) {
        *figure = boat_figure_of(cast, person);
        talk.figure = figure;
    }
    return talk;
}

// One line of text is a window too.
static void want_line(
    BoatHudLayout *layout, const BoatUiCanvas *canvas, BoatHudWindow window, const char *text)
{
    if (text)
        boat_hud_layout_want(layout, window, boat_ui_canvas_text_width(canvas, text, 10) + 4, 11);
}

static void draw_line(const BoatHudLayout *layout, BoatUiCanvas *canvas, BoatHudWindow window,
    const char *text, BoatColor color)
{
    BoatRect at;
    if (text && boat_hud_layout_at(layout, window, &at))
        boat_ui_canvas_text(canvas, text, (int)at.x + 1, (int)at.y + 1, 10, color);
}

// What the touch buttons, the working harbour and the panels in window pixels take.
static void reserve_hud(BoatHudLayout *layout, const WakePlay *play, const WakeControls *controls,
    const WakeFrame *frame, int height)
{
    const WakeLaunchOptions *options = play->options;
    const float grid = (float)options->hud_scale;
    if (controls->touch_layout.frame_height)
        for (int i = 0; i < WAKE_TOUCH_BUTTONS; ++i) {
            const BoatRect b = controls->touch_layout.bounds[i];
            boat_hud_layout_reserve(
                layout, (BoatRect) { b.x * grid, b.y * grid, b.width * grid, b.height * grid });
        }
    if (options->work_mode) {
        const BoatWorkSession *work = wake_work_view(play->work);
        const unsigned rows = 1 + (work->revision ? work->objective.hud_count + 1 : 0);
        boat_hud_layout_reserve(
            layout, (BoatRect) { 4, 17, 150, fminf((float)rows * 14 + 2, (float)height / 2) });
    }
    const int width = app_window.width;
    BoatRect panels[4] = { 0 };
    if (!play->networked && play->session->voyage.route)
        panels[0] = (BoatRect) { (float)width / 2 - 150, 8, 300, 52 };
    if (frame->scene->view->course.enabled) {
        panels[1] = (BoatRect) { 8, 8, 224, 62 };
        if (width >= 368)
            panels[2] = (BoatRect) { (float)width - 128, 8, 120, 148 };
    }
    if (options->course)
        panels[3] = (BoatRect) { 8, 72, fminf(440, (float)width - 16),
            play->session->runs.playing ? 120 : 84 };
    const BoatRect inside = frame->layout.destination;
    const float pixels = (float)frame->layout.scale / grid;
    for (int i = 0; i < 4; ++i)
        boat_hud_layout_reserve(layout,
            (BoatRect) { (panels[i].x - inside.x) / pixels, (panels[i].y - inside.y) / pixels,
                panels[i].width / pixels, panels[i].height / pixels });
}

// The one thing to say about now. A room has words of its own.
static const char *hud_notice(WakePlay *play, const WakeControls *controls, WakeDisplay *display,
    const BoatViewState *view, double now, char *text, size_t size, bool *urgent)
{
    const WakeLaunchOptions *options = play->options;
    const char *place = play->networked ? NULL
                                        : wake_discovery_update(&display->discoveries,
                                              options->location->map, view->boat.position, now);
#ifdef PROTEUS_BOAT_NET
    if (play->networked && wake_room_notice(play->net))
        return NULL;
#endif
    *urgent = true;
    if (view->boat.motion_state == BOAT_CAPSIZED && play->calls->rescue)
        return "CAPSIZED / RESCUE ON THE WAY";
    if (view->boat.motion_state == BOAT_CAPSIZED)
        return touch_screen ? "CAPSIZED / RECOVER IN MENU" : "CAPSIZED / HOLD BACKSPACE 1s";
    if (!play->networked && !app_window.focused && !controls->menu.open)
        return "PAUSED";
    *urgent = false;
    if (place && radio_mode == RADIO_OFF) { // Otherwise Pip says it.
        snprintf(text, size, "%s", place);
        return text;
    }
    return NULL;
}

// Where the package says that the player's other boats lie, for the chart.
static unsigned chart_boats(const WakePlay *play, BoatMinimapBoat out[BOAT_QUAY_LEFT])
{
    const BoatCalls *calls = play->calls;
    const WakeVillageBoat *v = play->village_boat;
    unsigned count = 0;
    for (unsigned i = 0; calls->revision && v->open && i < v->left_count; ++i)
        for (unsigned k = 0; k < calls->objective.berth_count; ++k) {
            const BoatPluginBerth *told = &calls->objective.berths[k];
            const char *id = strcmp(told->id, BOAT_PLUGIN_OWN_BOAT) ? told->id : "";
            if (told->mark && !strcmp(id, v->left[i].boat.id))
                out[count++] = (BoatMinimapBoat) { calls->circles[v->left[i].place].position,
                    v->left[i].boat.visual.hull };
        }
    return count;
}

static bool render_hud(
    WakePlay *play, const WakeControls *controls, WakeDisplay *display, WakeFrame *frame)
{
    WakeScene *scene = frame->scene;
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
#ifdef PROTEUS_BOAT_NET
    WakeRoom *net = play->net;
#endif
    WakeSdlRenderer *sdl = display->sdl;
    const BoatViewState *view = scene->view;
    frame->present_started_at = wake_app_now();
    // High resolution draws the HUD over a transparent frame, accumulating premultiplied
    // alpha, and composites it over the full-size scene; low draws the scene into the frame.
    int hw = display->width * options->hud_scale,
        hh = display->height * options->hud_scale; // The HUD's own grid.
    BoatUiCanvas *hud = wake_sdl_renderer_begin_hud(sdl);
    if (!hud)
        return false;
    if (play->title_intro.active && !controls->menu.open && !controls->help_visible)
        return wake_sdl_renderer_end_hud(display->sdl);
    BoatUiCanvas hud_canvas = *hud;
    int instruments_bottom = controls->touch_layout.frame_height
        ? controls->touch_layout.instruments_bottom * options->hud_scale
        : hh > hw ? hh - 80
                  : hh;
    display->minimap.room_marks = scene->live.marks;
    if (display->minimap.explored)
        boat_chart_look(&display->chart, view->boat.position, wake_app_now());
    display->minimap.time = view->time;
    display->minimap.clock += frame->active ? fminf(app_window.frame_time, .1f) : 0;

    // First what there is to show and where it goes; then the drawing.
    const bool covered = controls->menu.open || controls->help_visible;
    const bool resetting = controls->reset_hold.seconds > 0;
    BoatHudLayout layout;
    boat_hud_layout_begin(&layout, hw, hh, instruments_bottom, display->hud_hidden && !resetting);
    reserve_hud(&layout, play, controls, frame, hh);
    BoatQuayView talk = { 0 };
    BoatFigure figure;
    QuayBook book = { 0 };
    int wide, high;
    if (!covered) {
        talk = quay_talk(play->calls, &figure);
        boat_quay_view_size(&hud_canvas, &talk, hw, &wide, &high);
        boat_hud_layout_want(&layout, talk.open ? BOAT_HUD_TALK : BOAT_HUD_SIGN, wide, high);
        book = quay_book(play->calls);
        if (!display->notes_known)
            display->notes_read = boat_quay_notes_mark(book.notes, book.count);
        display->notes_known = true;
        boat_quay_notes_size(&hud_canvas, book.notes, book.count, &wide, &high);
        boat_hud_layout_want(&layout, BOAT_HUD_NOTES, wide, high);
        boat_hud_layout_fold(&layout, BOAT_HUD_NOTES, book.count ? BOAT_QUAY_TAB_WIDTH : 0,
            BOAT_QUAY_TAB_HEIGHT, display->notes_folded);
    }
    BoatRect at = boat_minimap_bounds(&display->minimap, display->minimap_mode);
    boat_hud_layout_want(&layout, BOAT_HUD_MAP, (int)at.width, (int)at.height);
    if (scene->mirror_visible)
        boat_hud_layout_want(
            &layout, BOAT_HUD_MIRROR, BOAT_HUD_REARVIEW_WIDTH + 6, BOAT_HUD_REARVIEW_HEIGHT + 6);
    const char *hint = !controls->menu.open && frame->mouse_driving && !controls->mouse_captured
        ? "MOUSE / CLICK TO CAPTURE"
        : NULL;
    want_line(&layout, &hud_canvas, BOAT_HUD_MENU, hint);
    char time_label[96];
    const bool timed = !play->networked && !session->runs.playing
        && (options->time_speed_index != BOAT_TIME_NORMAL || session->runs.practice);
    snprintf(time_label, sizeof(time_label), "TIME %.2gx%s",
        boat_time_rate(options->time_speed_index), session->runs.practice ? " / PRACTICE" : "");
    want_line(&layout, &hud_canvas, BOAT_HUD_TIME, timed ? time_label : NULL);
    const char *review = display->review_label_frames > 0 ? display->review_label : NULL;
    display->review_label_frames -= review != NULL;
    want_line(&layout, &hud_canvas, BOAT_HUD_REVIEW, review);
    char discovery[128];
    bool urgent = false;
    const char *notice = hud_notice(
        play, controls, display, view, scene->live.time, discovery, sizeof(discovery), &urgent);
    if (urgent || !display->hud_hidden)
        want_line(&layout, &hud_canvas, BOAT_HUD_NOTICE, notice);
    boat_hud_layout_solve(&layout);

    if (boat_hud_layout_at(&layout, BOAT_HUD_CASE, NULL))
        boat_hud_draw_canvas(&hud_canvas,
            (BoatHudTelemetry) { .speed_mps = hypotf(view->boat.velocity.x, view->boat.velocity.y),
                .thrust = view->boat.throttle,
                .steering = view->boat.wheel,
                .dial_knots = wake_village_boat_dial(play->village_boat),
                .precision = frame->precision,
                .radio = scene->radio_view,
                .reset_progress = controls->reset_hold.seconds / BOAT_RESET_HOLD_SECONDS },
            hw, instruments_bottom);
    if (options->work_mode && !display->hud_hidden)
        wake_work_hud_canvas(&hud_canvas, play->work,
            &(WakeWorkProjection) { .view = view,
                .presentation = scene->presentation,
                .world = scene->world,
                .camera = options->camera_settings },
            hw, hh);
    const WakeVillagePilot *pilot = play->pilot;
    const BoatVisitorQuay *bound = wake_village_pilot_to(pilot);
    bound = bound || !pilot->open || pilot->goal < 0 ? bound : &play->calls->quays[pilot->goal];
    display->minimap.sailed = pilot->open ? &pilot->water.explored : NULL;
    display->minimap.way = pilot->open && pilot->to >= 0 ? pilot->pilot.track : NULL;
    display->minimap.way_count = pilot->pilot.count;
    display->minimap.bound = bound ? play->calls->places[bound->place].name : NULL;
    display->minimap.boats = scene->charted;
    display->minimap.boat_count = chart_boats(play, scene->charted);
    const BoatImage *chart = boat_minimap_compose(&display->minimap, display->minimap_mode,
        play->networked ? NULL : &session->voyage, view->boat.position, view->boat.heading);
    if (boat_hud_layout_at(&layout, BOAT_HUD_MAP, &frame->minimap_bounds) && chart) {
        BoatUiTexture mtex = wake_sdl_renderer_update_minimap(sdl, display->minimap_mode, chart);
        boat_ui_canvas_draw_texture(&hud_canvas, mtex,
            (BoatRect) { 0, 0, (float)mtex.width, (float)mtex.height }, frame->minimap_bounds,
            (BoatColor) { 255, 255, 255, 255 }, false);
    }
    if (boat_hud_layout_at(&layout, BOAT_HUD_NOTES, &at)) {
        const unsigned mark = boat_quay_notes_mark(book.notes, book.count);
        if (layout.windows[BOAT_HUD_NOTES].folded)
            boat_quay_tab_draw(
                &hud_canvas, (int)at.x, (int)at.y, book.aboard, display->notes_read != mark);
        else {
            boat_quay_notes_draw(&hud_canvas, (int)at.x, (int)at.y, book.notes, book.count);
            display->notes_read = mark;
        }
    }
    if (boat_hud_layout_at(&layout, BOAT_HUD_SIGN, &at)
        || boat_hud_layout_at(&layout, BOAT_HUD_TALK, &at))
        boat_quay_view_draw(&hud_canvas, (int)at.x, (int)at.y, hw, &talk);
#ifdef PROTEUS_BOAT_NET
    if (net && !display->hud_hidden)
        wake_room_combat_hud_canvas(&hud_canvas, net, hw, hh,
            touch_screen ? instruments_bottom : hh, touch_screen, view, scene->presentation,
            scene->world, options->camera_settings);
#endif
    if (boat_hud_layout_at(&layout, BOAT_HUD_MIRROR, NULL))
        wake_sdl_renderer_draw_rearview(sdl, &hud_canvas, hw);
    BoatColor amber_ink = { 233, 180, 104, 255 };
    draw_line(&layout, &hud_canvas, BOAT_HUD_MENU, hint, (BoatColor) { 218, 223, 202, 255 });
    draw_line(&layout, &hud_canvas, BOAT_HUD_TIME, time_label, amber_ink);
    draw_line(&layout, &hud_canvas, BOAT_HUD_REVIEW, review, amber_ink);
    if (boat_hud_layout_at(&layout, BOAT_HUD_NOTICE, &at)) // It may lie over the map.
        boat_ui_canvas_fill_rect(&hud_canvas, at, (BoatColor) { 14, 23, 32, 190 });
    draw_line(&layout, &hud_canvas, BOAT_HUD_NOTICE, notice,
        urgent ? (BoatColor) { 255, 161, 0, 255 } : (BoatColor) { 102, 191, 255, 255 });
    if (controls->touch_layout.frame_height) {
        BoatUiCanvas canvas = boat_ui_canvas_view(&hud_canvas, 0, 0, (float)options->hud_scale);
        wake_touch_draw(&canvas, &controls->touch_controls, &controls->touch_layout,
            !controls->menu.open && !controls->help_visible && !options->demo
                && !session->runs.playing);
    }
    return wake_sdl_renderer_end_hud(display->sdl);
}

static bool render_screen(WakePlay *play, const WakeControls *controls, WakeDisplay *display,
    WakeProfiling *profile, WakeFrame *frame)
{
    WakeScene *scene = frame->scene;
    int scale = frame->layout.scale;
    BoatRect destination = frame->layout.destination;
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
#ifdef PROTEUS_BOAT_NET
    WakeRoom *net = play->net;
#endif
    WakeSdlRenderer *sdl = display->sdl;
    const BoatViewState *view = scene->view;
    int sw = app_window.width, sh = app_window.height;
    const float hud_to_win = (float)scale / (float)options->hud_scale;
    display->minimap_screen = frame->minimap_bounds.width > 0 && frame->minimap_bounds.height > 0
        ? (BoatRect) { destination.x + frame->minimap_bounds.x * hud_to_win,
              destination.y + frame->minimap_bounds.y * hud_to_win,
              frame->minimap_bounds.width * hud_to_win, frame->minimap_bounds.height * hud_to_win }
        : (BoatRect) { 0 };
    int notice_left = 12, notice_top = 36, header_top = 12;
    if (controls->touch_layout.frame_height) { // Beside MENU.
        BoatRect corner = controls->touch_layout.bounds[WAKE_TOUCH_MENU];
        if (display->width > display->height)
            notice_left += (int)(destination.x + (corner.x + corner.width) * (float)scale);
        else { // Too narrow for that: below it.
            header_top = (int)(destination.y + (corner.y + corner.height) * (float)scale) + 8;
            notice_top = header_top + 28;
        }
    }
    frame->compose_start = wake_app_now();
    BoatUiCanvas *screen = wake_sdl_renderer_begin_screen(sdl, frame->capture_frame, letterbox);
    frame->metrics.compose_ms = (float)((wake_app_now() - frame->compose_start) * 1000.0);
    // Without one (a minimised window) the drawing below goes nowhere.
    BoatUiCanvas screen_canvas = screen
        ? *screen
        : (BoatUiCanvas) { .width = sw, .height = sh, .fonts = &app_host->fonts };
    const char *notice = NULL;
#ifdef PROTEUS_BOAT_NET
    if (play->networked) {
        float fade = wake_room_fade(net);
        if (fade > 0)
            boat_ui_canvas_fill_rect_i(&screen_canvas, 0, 0, sw, sh,
                (BoatColor) {
                    14, 23, 32, (uint8_t)roundf(fminf(fmaxf(fade, 0.0f), 1.0f) * 255.0f) });
        notice = wake_room_notice(net);
    }
#endif
    if (play->night_fade.active) {
        const float alpha = night_fade_alpha(&play->night_fade);
        if (alpha > 0.0f)
            boat_ui_canvas_fill_rect_i(&screen_canvas, 0, 0, sw, sh,
                (BoatColor) {
                    10, 16, 26, (uint8_t)roundf(fminf(fmaxf(alpha, 0.0f), 1.0f) * 255.0f) });
        if (alpha > 0.70f && play->night_fade.caption[0]) {
            const float text_a = boat_clamp((alpha - 0.70f) / 0.25f, 0.0f, 1.0f);
            const int font = sh < 300 ? 10 : 20;
            const int tw
                = boat_ui_canvas_text_width(&screen_canvas, play->night_fade.caption, font);
            boat_ui_canvas_text(&screen_canvas, play->night_fade.caption, (sw - tw) / 2,
                sh / 2 - font / 2, font,
                (BoatColor) { 238, 232, 214, (uint8_t)roundf(text_a * 255.0f) });
        }
    }
    BoatColor skyblue = { 102, 191, 255, 255 }, orange = { 255, 161, 0, 255 },
              white = { 245, 245, 245, 255 };
    const bool shown = !display->hud_hidden
        && !(play->title_intro.active && !controls->menu.open && !controls->help_visible);
    if (shown)
        boat_course_hud_canvas(&screen_canvas, &view->course, view->boat.position, sw);
    if (shown && !play->networked)
        boat_voyage_hud_canvas(
            &screen_canvas, &session->voyage, &session->boat, scene->live.time, sw);
    if (play->plugin_active && play->plugin->authoring)
        wake_plugin_draw_canvas(&screen_canvas, play->plugin, 12,
            (int)destination.y + (display->height - 48) * scale - 20);
    if (notice)
        boat_ui_canvas_text(&screen_canvas, notice, notice_left, notice_top, 20, orange);
    if (options->course && (shown || session->runs.playing))
        course_runs_hud_canvas(&screen_canvas, &session->runs, view, scene->ghost_view, sw);
    if (play->networked && shown) {
#ifdef PROTEUS_BOAT_NET
        if (!touch_screen) // The buttons are there.
            boat_ui_canvas_text(&screen_canvas, wake_room_status(net), 12,
                (int)destination.y + (display->height - 48) * scale - 16, 12, skyblue);
        int match_top = scene->mirror_visible
            ? (int)destination.y + (GPU_SDL_REARVIEW_BOTTOM + 2) * scale / options->hud_scale
            : header_top;
        int roster_top = scene->mirror_visible || header_top > 12 ? match_top + 28 : 12;
        int feed_top = wake_room_draw_roster_canvas(&screen_canvas, net, sw - 12, roster_top);
        int objective_bottom
            = wake_room_draw_objective_canvas(&screen_canvas, net, sw - 12, feed_top + 8);
        feed_top = objective_bottom > feed_top + 8 ? objective_bottom : feed_top;
        wake_room_draw_match_canvas(&screen_canvas, net, sw, sh, match_top, feed_top + 8,
            frame->active && host_input_key_down(&app_window.input, HOST_KEY_TAB));
        wake_room_draw_race_canvas(&screen_canvas, net, sw, sh, header_top, feed_top + 8,
            frame->active && host_input_key_down(&app_window.input, HOST_KEY_TAB));
#endif
    }
    if (options->harbour.inspect && !options->profiler_visible && !controls->menu.open
        && !controls->help_visible)
        wake_harbour_draw_canvas(
            &screen_canvas, &options->harbour, scale, boat_time_rate(options->time_speed_index));
    if (options->profiler_visible)
        profiler_draw_canvas(&screen_canvas, &profile->profiler, &profile->snapshot, profile->size);
    if (options->profiler_visible)
        boat_profile_draw_canvas(&screen_canvas, &profile->boat_snapshot, 12, 296);
    if (profile->notice[0] && wake_app_now() < profile->notice_until)
        boat_ui_canvas_text(&screen_canvas, profile->notice, 12, 40, 10, white);
    if (controls->menu.open) {
        boat_ui_canvas_fill_rect_i(&screen_canvas, 0, 0, sw, sh, (BoatColor) { 8, 15, 22, 120 });
        BoatUiCanvas menu_canvas = boat_ui_canvas_view(&screen_canvas, frame->menu_placement.x,
            frame->menu_placement.y, frame->menu_placement.zoom);
        boat_menu_draw_canvas(&menu_canvas, &controls->menu, options->mouse_steering,
            play->networked, app_window.fullscreen);
    }
    if (controls->help_visible) {
        bool deathmatch = false, race = false;
#ifdef PROTEUS_BOAT_NET
        deathmatch = play->networked && wake_room_deathmatch(net);
        race = play->networked && wake_room_race(net);
#endif
        draw_help(&screen_canvas, sw, sh, options->course,
            !play->networked && session->voyage.route, boat_minimap_ready(&display->minimap),
            boat_minimap_can_zoom(&display->minimap), deathmatch, race, play->networked,
            play->plugin_active && play->plugin->authoring, options->work_mode,
            play->calls->revision, play->pilot->open);
    }
    if (play->console->open) {
        // Console stays above the HUD, in the same integer-scaled pixel grid as the frame.
        // High resolution's frame holds only the HUD, so there is no low-resolution scene
        // to blur beneath the panel.
        BoatUiCanvas console_canvas
            = boat_ui_canvas_view(&screen_canvas, destination.x, destination.y, scale);
        BoatUiTexture backdrop = wake_sdl_renderer_frame_texture(sdl);
        wake_console_draw_canvas(
            &console_canvas, play->console, display->width, display->height, &backdrop, false);
    }
    if (screen_canvas.ops && !wake_sdl_renderer_end_screen(sdl))
        return false;
    frame->screen_end = wake_app_now();
    return true;
}

static bool render_frame(WakePlay *play, const WakeControls *controls, WakeDisplay *display,
    WakeProfiling *profile, WakeFrame *frame)
{
    return render_scene(play, display, profile, frame) && render_hud(play, controls, display, frame)
        && render_screen(play, controls, display, profile, frame);
}

static void record_frame(
    WakePlay *play, WakeDisplay *display, WakeProfiling *profile, const WakeFrame *frame)
{
    const WakeScene *scene = frame->scene;
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    WakeWork *work = play->work;
    ObjectStudy *objects = play->objects;
    WakeSdlRenderer *sdl = display->sdl;
    const BoatWorld *view_world = scene->world;
    if (options->performance_capture) {
        if (profile->segment_map < 0)
            profile->segment_map = (int)view_world->definition->id;
        else if (profile->segment_map != (int)view_world->definition->id) {
            profile->segment_map = (int)view_world->definition->id;
            boat_capture_segment(&profile->capture);
        }
        GpuSdlPresentTimes times = gpu_sdl_device_present_times(app_host->device);
        float screen_ms = (float)((frame->screen_end - frame->compose_start) * 1000.0);
        BoatCaptureSample sample = {
            .time = wake_app_now(),
            .serial = frame->serial,
            .interval_ms = profile->previous_start >= 0
                ? (float)((frame->started_at - profile->previous_start) * 1000.0)
                : 0,
            .frame_ms = frame->metrics.frame_ms,
            .simulation_ms = frame->metrics.simulation_ms,
            .physics_ms = frame->metrics.physics_ms,
            .audio_ms = frame->metrics.audio_ms,
            .render_ms = frame->metrics.snapshot_render_ms,
            .present_ms = frame->metrics.present_ms,
            .hud_ms = (float)((frame->compose_start - frame->present_started_at) * 1000.0),
            .acquire_ms = times.acquire_ms,
            .compose_ms = fmaxf(0, screen_ms - times.acquire_ms),
            .pacer_ms = frame->metrics.pacer_ms,
            .submit_ms = times.submit_ms,
            .swapchain_wait_ms = times.swapchain_wait_ms,
            .discarded_ms = frame->metrics.discarded_active_ms,
            .ticks = frame->metrics.ticks,
            .map = view_world->definition->id,
            .preset = options->gpu_aa                         ? 1
                : options->resolution == BOAT_RESOLUTION_2X   ? 3
                : options->resolution == BOAT_RESOLUTION_HIGH ? 2
                                                              : 0,
            .segment = profile->capture.segment,
            .x = session->boat.position.x,
            .z = session->boat.position.y,
            .heading = session->boat.heading,
            .camera_heading = session->presentation.camera_heading,
            .speed = boat_vec2_len(session->boat.velocity),
            .focused = app_window.focused,
            .active = frame->active,
            .paused = !frame->active,
        };
        wake_sdl_renderer_counts(sdl, &sample.app_submissions, &sample.scene_triangles);
        const BoatWakeObjects *pool = objects ? object_study_wakes(objects) : NULL;
        if (pool) {
            sample.wake_live = pool->live;
            sample.wake_peak_live = pool->peak_live;
            sample.wake_emitters = BOAT_OBJECT_BOATS;
        }
        sample.traffic_wake_live = objects && objects->traffic_enabled ? objects->traffic.live : 0;
        boat_capture_add(&profile->capture, &sample);
        if (profile->lighting_review.state)
            wake_lighting_review_frame(&profile->lighting_review, &sample,
                wake_work_view(work)->tick, wake_work_view(work)->lighting_hours,
                wake_work_view(work)->lighting_cycle_seconds,
                boat_time_rate(options->time_speed_index), work->lighting_cycle,
                options->gpu_enabled ? wake_sdl_renderer_light(sdl)
                                     : display->renderer.light_direction);
        profile->previous_start = frame->started_at;
        profile->info = (WakePerformanceInfo) {
            .capture_kind
            = options->demo || options->screenshot || options->frame_limit ? "scripted" : "live",
            .map_name = view_world->definition->name,
            .preset_name
            = presentation_preset(options->gpu_aa, options->resolution, frame->hdr_active),
            .device_name = profile->device,
            .vsync = display->vsync,
            .aa = options->gpu_aa,
            .fullscreen = app_window.fullscreen,
            .waves = options->waves,
            .wake_objects = objects != NULL,
            .lighting = options->gpu_enabled,
            .shadows = options->gpu_enabled,
            .reflections = options->gpu_enabled,
            .window_width = app_window.width,
            .window_height = app_window.height,
            .render_width = app_window.pixel_width,
            .render_height = app_window.pixel_height,
            .scene_width = frame->layout.scene_width,
            .scene_height = frame->layout.scene_height,
            .monitor_refresh_hz = app_window.refresh_rate,
            .display_scale = app_window.display_scale,
        };
        wake_sdl_renderer_reflection_size(
            sdl, &profile->info.reflection_width, &profile->info.reflection_height);
        if (frame->performance_request) {
            char directory[4096], destination[4096];
            if (!wake_performance_default_directory(directory, sizeof(directory)))
                snprintf(directory, sizeof(directory), ".");
            wake_performance_default_name(directory, destination, sizeof(destination), true);
            export_performance(&profile->capture, &profile->info, destination, profile->notice,
                sizeof(profile->notice));
            profile->notice_until = wake_app_now() + 10;
        }
    } else if (frame->performance_request) {
        snprintf(profile->notice, sizeof(profile->notice),
            "Performance capture is disabled (--no-performance-capture)");
        profile->notice_until = wake_app_now() + 6;
    }
    boat_profile_add(&profile->boat_profile, frame->metrics);
    profiler_add(&profile->profiler, frame->metrics.frame_ms, frame->metrics.snapshot_render_ms,
        frame->metrics.present_ms);
}

static bool present_frame(
    WakePlay *play, WakeDisplay *display, WakeProfiling *profile, WakeFrame *frame)
{
    WakeLaunchOptions *options = play->options;
    // Even a failed capture finishes the presentation and records the last frame.
    frame->capture_failed
        = frame->capture_frame && !wake_sdl_host_end_capture(app_host, options->frame_capture);
    if (display->vsync && !display->hidden
        && app_window.refresh_rate != display->paced_refresh_rate) {
        display->paced_refresh_rate
            = app_window.refresh_rate; // The window moved to another display.
        frame_pacer_init_vsync(&display->pacer, display->paced_refresh_rate);
    }
    double pacer_start = wake_app_now();
    frame_pacer_wait(
        app_window.minimized ? &display->minimized_pacer : &display->pacer, pacer_start);
    double swap_start = wake_app_now();
    if (!wake_window_present())
        return false;
    double frame_end = wake_app_now();
    frame->metrics.pacer_ms = (float)((swap_start - pacer_start) * 1000.0);
    frame->metrics.swap_ms = (float)((frame_end - swap_start) * 1000.0);
    frame->metrics.present_ms = (float)((frame_end - frame->present_started_at) * 1000.0);
    frame->metrics.frame_ms = (float)((frame_end - frame->started_at) * 1000.0);
    record_frame(play, display, profile, frame);
#ifdef PROTEUS_BOAT_NET
    // Let the room spawn the boat only after the first frame has warmed up the renderer.
    // READY makes the authority queue reliable spawn and roster traffic; it must not land
    // during that first frame's shader and presentation work.
    if (play->networked && frame->serial == 0 && !wake_room_ready(play->net))
        return false;
#endif
    return true;
}

static void sync_calls_before_ticks(WakePlay *play, const WakeDisplay *display, WakeFrame *frame)
{
    if (!play->calls->revision)
        return;
    BoatPluginSleep sleep_req = { 0 };
    if (boat_calls_take_sleep(play->calls, &sleep_req))
        begin_sleep_fade(play, &sleep_req);
    if (play->night_fade.active) {
        frame->thrust_target = 0;
        return;
    }
    if (frame->active && !play->calls->open && boat_calls_moored(play->calls)
        && (frame->app_input.throttle_up || frame->app_input.throttle_down))
        boat_calls_note_throttle(play->calls);
    const bool was_moored = boat_calls_moored(play->calls);
    const int previous_call = play->calls->at;
    if (frame->active)
        boat_calls_update_pose(play->calls, &play->session->boat, play->session->handling,
            &play->session->world, display->minimap.explored,
            fminf(app_window.frame_time, .1f) * (piloted(play) ? play->pilot->pilot.rate : 1),
            boat_session_time(play->session));
    if (frame->active && play->convoy->cast == play->calls->cast.cast)
        if (boat_calls_meet(play->calls, &play->session->boat, play->convoy->shown)
            && piloted(play))
            wake_village_pilot_stop(play->pilot, WAKE_PILOT_MET);
    follow_village_boat(play);
    wake_village_boat_lie(play->village_boat, play->calls, play->session);
    wake_village_boat_step_transfer(play->village_boat,
        frame->active ? fmin((double)app_window.frame_time, 0.1) : 0.0,
        boat_calls_moored(play->calls));
    if ((!was_moored && boat_calls_moored(play->calls))
        || (previous_call < 0 && play->calls->at >= 0))
        boat_calls_land(play->calls, &play->session->boat, &play->session->world,
            play->session->handling, boat_session_time(play->session));
    if (play->village_boat->open)
        boat_calls_sync_handling(play->calls, &play->village_boat->handling);
    if (piloted(play) && frame->active)
        (void)boat_pilot_haul(&play->pilot->pilot, &play->session->boat,
            &play->village_boat->handling, fmin(app_window.frame_time, .1));
    if (boat_calls_moored(play->calls))
        frame->thrust_target = 0;
    boat_calls_keep(play->calls_save, play->calls);
}

#define PILOT_BUDGET_MS 9 // Of a frame, for the ticks of fast time.

// Pip steers: 1 sets out, 2 picks another village, or skips the rest of the way. The wheel and the
// throttle take over.
static void pilot_input(
    WakePlay *play, const WakeControls *controls, const WakeDisplay *display, WakeFrame *frame)
{
    WakeVillagePilot *pilot = play->pilot;
    BoatCalls *calls = play->calls;
    if (!pilot->open || !frame->active || play->night_fade.active)
        return;
    const Boat *boat = &play->session->boat;
    const BoatHandling *handling = play->session->handling;
    const HostInput *keys = &app_window.input;
    const double time = boat_session_time(play->session);
    BoatPilot *helm = &pilot->pilot;
    wake_village_pilot_watch(pilot, boat, handling,
        play->convoy->cast == calls->cast.cast ? play->convoy->shown : NULL,
        display->minimap_mode != BOAT_MINIMAP_HIDDEN, fminf(app_window.frame_time, .1f), time,
        wake_app_now());
    if (helm->active) {
        const bool there = boat_pilot_there(helm, boat);
        const bool taken = frame->app_input.throttle_up || frame->app_input.throttle_down
            || frame->app_input.helm_left || frame->app_input.helm_right;
        const bool over = boat->motion_state == BOAT_CAPSIZED;
        const bool held = boat_calls_pilot_held(calls) != NULL;
        if (there || taken || over || held || boat_pilot_stuck(helm)) {
            if (play->options->pilot.boat)
                fprintf(stderr,
                    "pilot=%s metres=%.0f left=%.0f real=%.1f s simulated=%.0f s "
                    "fastest=%.1fx tick=%.3f ms\n",
                    there && helm->meets                       ? "met"
                        : there && boat_pilot_hands_over(helm) ? "rough"
                        : there                                ? "there"
                        : taken                                ? "taken"
                        : over                                 ? "capsized"
                        : held                                 ? "held"
                                                               : "stuck",
                    helm->length, boat_pilot_left(helm), helm->real, helm->simulated, helm->fastest,
                    helm->tick_ms);
            wake_village_pilot_stop(pilot,
                there               ? WAKE_PILOT_THERE
                    : taken || over ? WAKE_PILOT_TAKEN
                    : held          ? WAKE_PILOT_HELD
                                    : WAKE_PILOT_STUCK);
            return;
        }
    }
    bool go = host_input_key_pressed(keys, HOST_KEY_ONE);
    bool other = host_input_key_pressed(keys, HOST_KEY_TWO);
    WakePilotTrial *trial = &play->options->pilot;
    if (trial->go && frame->serial > 30) {
        go = wake_village_pilot_pick(pilot, trial->go, handling, time);
        trial->go = NULL;
        if (!go)
            fprintf(stderr, "pilot=no way\n");
    }
    if (trial->cut && helm->active && helm->real > 4) {
        other = true;
        trial->cut = false;
    }
    if (!(go || other) || calls->open || controls->menu.open || boat->motion_state == BOAT_CAPSIZED
        || wake_village_boat_transfer_active(play->village_boat))
        return;
    if (other && helm->active) {
        if (wake_village_pilot_may_skip(pilot))
            begin_travel_fade(play, calls->places[wake_village_pilot_to(pilot)->place].name);
    } else if (other)
        (void)wake_village_pilot_next(pilot, handling, time);
    else if (!helm->active
        && wake_village_pilot_go(
            pilot, boat, handling, wake_village_boat_shown(play->village_boat)->visual.length, time)
        && boat_calls_moored(calls)) {
        boat_calls_input(calls, (BoatCallsInput) { .cast_off = true });
        boat_calls_sync_handling(calls, &play->village_boat->handling);
    }
}

static int run_frames(WakePlay *play, WakeControls *controls, WakeDisplay *display,
    WakeAudio *audio, WakeProfiling *profile, WakeScene *scene)
{
    const WakeLaunchOptions *options = play->options;
    int result = 0;
    int frames = 0;
    while (wake_window_begin_frame(&app_window)
        && (!options->frame_limit || frames < options->frame_limit)) {
        WakeFrame frame = { .scene = scene,
            .started_at = wake_app_now(),
            .serial = frames,
            .capture_frame = options->frame_capture && frames + 1 == options->frame_limit };
        if (!frame_input(play, controls, display, profile, &frame))
            break; // Leave via the menu.
        if (frame.serial > 0)
            step_title_intro(play, frame.active, app_window.frame_time);
        pilot_input(play, controls, display, &frame);
        if (piloted(play) && frame.active)
            boat_pilot_rate(&play->pilot->pilot, fmin(app_window.frame_time, .1), PILOT_BUDGET_MS,
                BOAT_LOCAL_MAX_GRANT);
        sync_calls_before_ticks(play, display, &frame);
        if (!update_frame(play, controls, &frame))
            return 1;
        prepare_view(play, controls, display, audio, &frame);
        if (!render_frame(play, controls, display, profile, &frame)
            || !present_frame(play, display, profile, &frame))
            return 1;
        if (frame.capture_failed)
            result = 1;
        ++frames;
    }
    return result;
}

static int run_trace(WakeLaunchOptions *options)
{
    if (!enter_world(options->world_id, NULL, NULL))
        return 1;
    // The trace option itself does not change the default itinerary.
    if (options->harbour.options > 1 && !wake_world_saltvik(options->harbour.config)) {
        fprintf(stderr, "Harbour trace requires a compatible Saltvik service.\n");
        wake_world_leave();
        return 1;
    }
    bool ok = wake_harbour_trace(&options->harbour, &wake_world()->life);
    return wake_world_leave() && ok ? 0 : 1;
}

static bool prepare_worlds(WakePlay *play, WakeDisplay *display)
{
    WakeLaunchOptions *options = play->options;
    if (options->pack_world) {
        if (!enter_world(options->world_id, options->world_file, options->terrain))
            return false;
        if (options->terrain)
            fprintf(stderr, "Terrain overlay v%u: %s\n", wake_world()->terrain_version,
                options->terrain);
        options->location = &wake_world()->definition;
        if ((options->harbour.options && !wake_world_saltvik(options->harbour.config))
            || !wake_harbour_start(&options->harbour, &wake_world()->life)) {
            fprintf(stderr, "Harbour inspection requires a compatible Saltvik service.\n");
            wake_title_scene_discard_handoff();
            wake_world_leave();
            return false;
        }
    }
    display->pixels = malloc(display->width * display->height * sizeof(*display->pixels));
    if (!display->pixels) {
        wake_title_scene_discard_handoff();
        wake_world_leave();
        return false;
    }
    // Every location's physical resources: a joined room picks its own. Sessions, fleets and
    // replay views borrow them until shutdown.
    // A pack world stands in for the archipelago, whose own entry stays unready.
    for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
        if (!(options->pack_world && i == BOAT_LOCATION_ARCHIPELAGO)
            && !boat_world_resources_init(&play->worlds[i], boat_location((BoatLocationId)i))) {
            fprintf(
                stderr, "Cannot prepare the %s world.\n", boat_location((BoatLocationId)i)->name);
            while (i--)
                boat_world_resources_destroy(&play->worlds[i]);
            wake_title_scene_discard_handoff();
            wake_world_leave();
            free(display->pixels);
            return false;
        }
    // The mapped locations' scenery packs, which every view draws (the core uses only their
    // compiled water).
    if (!boat_asset_path(display->assets, sizeof(display->assets), "")
        || !wake_assets_load_map(options->location, display->assets)) {
        const char *failed = options->location->name;
        for (int i = 0; scenery_ready(options->location) && i < BOAT_LOCATION_COUNT; ++i)
            if (boat_location((BoatLocationId)i)->mapped
                && !boat_scenery_of(boat_location((BoatLocationId)i)->map)) {
                failed = boat_location((BoatLocationId)i)->name;
                break;
            }
        fprintf(stderr, "Cannot load the %s scenery from %sgeometry/: %s.\n", failed,
            display->assets, boat_scenery_cause_text(boat_scenery_last_cause()));
        snprintf(session_failure, sizeof(session_failure), "Could not load the map. Try again.");
        for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
            boat_world_resources_destroy(&play->worlds[i]);
        wake_title_scene_discard_handoff();
        wake_world_leave();
        free(display->pixels);
        return false;
    }
    display->cpu_view.daylight = options->daylight_phase;
    display->cpu_view.hour = options->lighting_hour;
    display->cpu_view.hour_set = options->lighting_hour_set;

    display->cpu_mirror.view = display->cpu_view;
    return true;
}

static bool init_session(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    const BoatWorldResources *resources
        = options->pack_world ? &wake_world()->resources : &play->worlds[options->location->id];
    boat_session_init(session, resources, session_water(options));
    session->runs.ghost_visible = true;
    session->runs.export_path = options->export_path;
    wake_console_init(play->console);
    wake_command_init(
        play->command, wake_console_print, wake_console_clear, console_save, play->console);
    report_generated_world(options->location, resources);
    if (options->start_set || boat_generated_world(options->location->map)) {
        BoatLaunch launch = { .position = { options->start.x, options->start.y },
            .heading = options->start.z * BOAT_DEG2RAD };
        if (options->start_name) {
            const char *rejected = NULL;
            if (!boat_world_launch(resources, options->start_name, &launch, &rejected)) {
                snprintf(session_failure, sizeof(session_failure), "No start named \"%s\" in %s.",
                    options->start_name, options->location->name);
                fprintf(stderr, "%s\n", session_failure);
                return false;
            }
            if (rejected)
                fprintf(stderr, "Start \"%s\" is not clear water; launching from the spawn.\n",
                    rejected);
        }
        if (options->start_set) {
            // A generated world's reset returns here; the other locations keep the definition's.
            if (boat_generated_world(options->location->map)) {
                boat_session_set_launch(session, launch.position, launch.heading);
            } else {
                session->boat.position = launch.position;
                session->boat.heading = launch.heading;
            }
        }
    }
    return true;
}

// Where the player's file with EXTENSION for a generated world is, or "". Only interactive play
// writes to the game's own folder unasked: a scripted run keeps things only below --data-dir, and a
// pack named by its file has no name to keep them under.
static void world_file(
    const WakeLaunchOptions *options, const char *extension, char *path, size_t size)
{
    char data[1024] = "";
    const bool plain = !options->demo && !options->demo_idle && !options->frame_limit;
    if (options->trial.sea || options->pilot.boat) {
        path[0] = 0;
        return;
    }
    if (options->data_dir)
        snprintf(data, sizeof(data), "%s", options->data_dir);
    else if (!plain || !boat_file_data_directory(data, sizeof(data)))
        data[0] = 0;
    const char *id = options->pack_world ? options->world_id : options->location->name;
    const bool made = id && !strncmp(id, WAKE_WORLDS_MADE, strlen(WAKE_WORLDS_MADE));
    if (!data[0] || !id
        || !boat_world_file(
            data, made ? id + strlen(WAKE_WORLDS_MADE) : id, made, extension, path, size))
        path[0] = 0;
}

// Who lives in a generated world comes from a bundled package. Without it the world is only quiet.
// Touch has no key to go ashore with yet, and the browser's catalogue leaves the package out: no
// Lua runs beside the game there.
static void open_calls(WakePlay *play, bool title_defaults)
{
    static BoatPluginRevision revision;
    static bool decoded;
    const BoatGeneratedWorld *world = boat_generated_world(play->options->location->map);
    *play->calls = (BoatCalls) { .near = -1, .at = -1 };
    *play->calls_save = (BoatCallsSave) { 0 };
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    if (!world || !entry || touch_screen || play->networked || play->options->demo
        || play->options->trial.sea)
        return;
    BoatPluginDiagnostic d = { 0 };
    if (!decoded)
        decoded = boat_plugin_catalog_decode(entry, &revision, &d);
    if (decoded)
        boat_plugin_catalog_language(entry, &revision, wake_language(play->options->language)->id);
    char path[1100];
    world_file(play->options, BOAT_MADE_FAVOURS, path, sizeof(path));
    const WakeLaunchOptions *o = play->options;
    const bool story = o->world_id && !strcmp(o->world_id, "lofoten") && !o->harbour.inspect
        && !o->current && !o->crossing_wake && (title_defaults || (!o->skin_set && !o->waves));
    if (!decoded
        || !boat_calls_open(play->calls_save, play->calls, &revision, world, path, story, &d))
        fprintf(stderr, "Nobody to call on: %s\n", d.message);
    play->calls->eager = o->ashore;
    if (play->calls->revision && !play->options->clock_set && play->calls->world_tick_set)
        play->options->clock_seconds = boat_tick_seconds(play->calls->world_tick);
}

static bool open_scenario(WakePlay *play, WakeProfiling *profile)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    static WorkRequests work_requests;
    if (options->plugin_path) {
        if (!wake_plugin_open(play->plugin, options->plugin_path, session, wake_app_now())) {
            snprintf(session_failure, sizeof(session_failure), "%s",
                play->plugin->host.diagnostic.message);
            return false;
        }
        play->plugin_active = true;
    } else if (options->catalog) {
        if (!wake_plugin_open_catalog(play->plugin, options->catalog, session)) {
            snprintf(session_failure, sizeof(session_failure), "%s",
                play->plugin->host.diagnostic.message);
            return false;
        }
        play->plugin_active = true;
    }
    if (options->work_mode
        && !wake_work_open(play->work, session, &play->worlds[options->location->id],
            boat_plugin_host_active(&play->plugin->host), session_failure, sizeof(session_failure)))
        return false;
    if (options->work_mode) {
        // The session clock keeps running and saving; only presentation yields to an explicit
        // fixed daylight or hour option.
        play->work->lighting_cycle = !options->daylight_set && !options->lighting_hour_set;
        // Only interactive play reads or writes the game's data directory unasked; scripted runs
        // use a save only when told which one (--save or --data-dir).
        // A package from disk is under authoring and never touches the player's save unasked.
        bool plain = !options->screenshot && !options->demo && !options->frame_limit
            && !options->save_now && !options->plugin_path;
        wake_work_save_open(
            play->work, session, options->save_path, options->data_dir, plain, options->fresh_work);
    }
    work_requests = (WorkRequests) { play->work, session, &profile->lighting_review };
    if (options->work_mode)
        wake_command_work(play->command, work_request, &work_requests);
    return true;
}

static bool configure_play(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    // Reloading an authored plugin runs this program again. In a browser it has no path.
    static char stage_executable[2048];
    bool can_stage = boat_file_executable(stage_executable, sizeof(stage_executable));
    if (!can_stage && options->plugin_path) {
        fprintf(stderr, "Cannot find this program's own path.\n");
        return false;
    }
    if (play->plugin_active && can_stage)
        play->plugin->stage_executable = stage_executable;
    if (options->bridge_path
        && !wake_bridge_open(play->bridge, options->bridge_path, wake_app_now()))
        return false;
    if (options->bridge_path) {
        wake_bridge_commands(play->bridge, play->command);
        wake_plugin_hold_saves(play->plugin);
    }
    // An imported course package is still a time trial: use the same start, best-run path and
    // practice latch as the bundled course.
    if (play->plugin_active && play->plugin->host.kind == BOAT_PLUGIN_KIND_COURSE)
        options->course = true;
    if (options->course && options->demo_idle) {
        fprintf(stderr, "--demo-idle cannot run a course package.\n");
        return false;
    }
    if (options->course)
        boat_session_start_course(session);
    else if (!options->connect_to && options->skin == BOAT_SKIN_EXPLORER)
        session->handling = &boat_handling_explorer;
    else if (!options->connect_to && options->skin == BOAT_SKIN_CABIN)
        session->handling = &boat_handling_cabin;
    else if (!options->connect_to && options->skin == BOAT_SKIN_GRODAN)
        session->handling = &boat_handling_grodan;
    *play->village_boat = (WakeVillageBoat) { 0 };
    if (options->trial.sea) {
        wake_wave_boat(play->village_boat, session, options->trial);
        adjust_boat_camera(play);
    } else if (play->calls->revision) {
        if (options->pilot.boat && strcmp(options->pilot.boat, "own"))
            snprintf(play->calls->objective.boat, sizeof(play->calls->objective.boat), "%s",
                options->pilot.boat);
        if (play->calls->rescue) {
            wake_village_boat_resume(play->village_boat, session, play->calls);
            adjust_boat_camera(play);
        } else
            wake_village_boat_open(play->village_boat, session);
        boat_calls_bind_world(play->calls, &session->world);
        if (!options->start_set) {
            boat_calls_return(play->calls, &session->boat, &session->world, session->handling,
                options->clock_seconds);
            if (play->calls->rescue && !play->calls->anchored)
                seat_story_approach(play, options->clock_seconds);
        }
        follow_village_boat(play); // The one they had the last time.
        if (play->village_boat->open)
            boat_calls_sync_handling(play->calls, &play->village_boat->handling);
        if (play->calls->rescue && !settle_story_boat(play, options->clock_seconds))
            return false;
    }
    if (options->pilot.boat && !play->calls->rescue) {
        fprintf(stderr, "The pilot trial needs HALVFEM and its villagers.\n");
        return false;
    }
    still_water(play);
    // A replay or ghost is recorded against one exact course; only the standard course
    // may be replayed while other course packages remain playable.
    if ((options->replay_path || options->ghost_path)
        && (!session->course_definition
            || boat_course_digest(session->course_definition) != BOAT_COURSE_STANDARD_DIGEST)) {
        fprintf(stderr, "--replay and --ghost need the standard time-trial course.\n");
        return false;
    }
    return true;
}

#ifdef PROTEUS_BOAT_NET
static bool connect_room(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    if (options->host_mode
        && !net_host_start(
            &net_host, &options->host_options, wake_room.failure, sizeof(wake_room.failure))) {
        fprintf(stderr, "%s\n", wake_room.failure);
        return false;
    }
    if (options->connect_to) {
        if (!wake_room_connect(&wake_room, options->connect_to, options->net_name,
                options->net_token, play->worlds, session))
            return false;
        play->net = &wake_room;
        play->networked = true;
        options->location = session->world.definition;
        options->waves = wake_room.client.accept.waves;
        options->camera_default.distance = options->location->camera_distance;
        options->camera_default.height = BOAT_CAMERA_HEIGHT;
        if (!options->camera_distance_set)
            options->camera_settings.distance = options->camera_default.distance;
        if (!options->camera_height_set)
            options->camera_settings.height = options->camera_default.height;
    }
    return true;
}

#endif

static bool prepare_runs(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    if (options->replay_path) {
        if (!boat_replay_load(&session->runs.last, options->replay_path)
            || (options->waves && !session->runs.last.waves)) {
            fprintf(stderr, "Invalid or incompatible course replay: %s\n", options->replay_path);
            return false;
        }
        options->waves = session->runs.last.waves;
        session->world.water = session_water(options);
    }
    if (options->course) {
        select_course_best(session, options->data_dir, options->waves);
        if (options->ghost_path
            && (!boat_replay_load(&session->runs.reference, options->ghost_path)
                || session->runs.reference.waves != options->waves)) {
            fprintf(stderr, "Invalid or incompatible course ghost: %s\n", options->ghost_path);
            return false;
        }
        boat_replay_runs_reset(&session->runs);
        if (options->replay_path)
            boat_replay_play(&session->runs, &session->runs.last);
    }
    // A restored visitor berth already passed boat_quay_berth_pose for this hull. The
    // extra turning room for a free launch can overlap the quay while safely tied up.
    if (options->location->mapped && !boat_calls_moored(play->calls)
        && !boat_map_water(&session->world.resources->map, session->boat.position, 2.5f)) {
        fprintf(stderr, "Map spawn is not navigable.\n");
        return false;
    }
    return true;
}

#ifdef PROTEUS_BOAT_NET
static bool configure_local(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    // AR6 (L0), L6, L2, L1 and L1b: plain free boating, the time trial (bundled or a course
    // package), voyages and tours with or without an objective, and `--plugin` authoring of each,
    // live, scripted (`--demo`) or captured, run as a local authority and client. The working
    // harbour, rooms, replay viewing and the developer studies keep the direct path until their
    // ledger rows migrate them.
    static const BoatLocalScript idle_script = { NULL, idle_demo_input };
    uint64_t clock_tick = (uint64_t)llround(options->clock_seconds * BOAT_TICK_HZ);
    play->local->start_tick = clock_tick;
    play->local->script = options->demo_idle ? &idle_script : NULL;
    play->local->traced = NULL;
    play->local->traced_context = NULL;
    if (options->trial.sea)
        wake_wave_begin(&play->wave_log, play->local, options, session);
    // L1b: the plugin's objective and commits run on the local authority while it is active.
    static LocalAuthority local_authority;
    local_authority = (LocalAuthority) { play->local, play->objects };
    *play->plugin_authority = (WakePluginAuthority) {
        .context = &local_authority,
        .commit = local_commit,
        .inspect = local_inspect,
        .cancel = local_cancel,
    };

    if (options->clock_set || (play->calls->revision && play->calls->world_tick_set)) {
        if (options->clock_set && !local_eligible(play)) {
            fprintf(stderr, "--clock needs a solo free boating or voyage session.\n");
            return false;
        }
        boat_session_set_tick(session, clock_tick);
    }
    if (play->calls->revision)
        boat_calls_set_world_tick(play->calls, clock_tick, false);
    return true;
}
#endif

static bool drive_capture(WakePlay *play, WakeScene *scene)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    if (session->runs.playing) {
        boat_replay_sample(
            session->runs.playing, options->time, &scene->playback, &scene->playback_presentation);
        boat_replay_animate_flag(session->runs.playing, &scene->playback, &scene->playback_flag,
            &scene->playback_presentation.flag);
        boat_world_init(&scene->playback_world, session->world.resources,
            boat_replay_water(session->runs.playing));
        scene->view = &scene->playback;
        scene->presentation = &scene->playback_presentation;
        scene->world = &scene->playback_world;
    } else if (options->work_mode) {
        // The scripted work drive: idle at the berth, and the landing delivery after 10 s.
        if (!wake_work_script(
                play->work, session, (uint64_t)round(options->time / BOAT_TICK_SECONDS))) {
            fprintf(stderr, "The scripted landing delivery did not complete.\n");
            return false;
        }
        // L3: the capture presents the local authority's checkpoint of the scripted session.
        if (!wake_work_start(play->work, session, 0)) {
            fprintf(stderr, "Working harbour could not start: %s.\n", play->work->local.failure);
            return false;
        }
    } else {
        bool scripted_local = false;
#ifdef PROTEUS_BOAT_NET
        // L6: the capture's scripted drive runs through the local session on virtual time.
        scripted_local = local_eligible(play);
        if (scripted_local) {
            local_plugin(play->local, play->plugin, play->plugin_active);
            if (play->plugin_active)
                wake_plugin_attach(play->plugin, play->plugin_authority);
        }
        if (scripted_local
            && (!wake_local_open(play->local, session, play->objects, play->worlds, 0)
                || !wake_local_scripted_drive(play->local, session, play->objects,
                    play->local->start_tick
                        + (uint64_t)round(options->time / BOAT_TICK_SECONDS)))) {
            fprintf(stderr, "Single player could not start: %s.\n", play->local->local.failure);
            return false;
        }
        if (scripted_local)
            local_view(play->plugin_authority, play->local);
#endif
        for (int tick = 0; !scripted_local && tick < (int)round(options->time / BOAT_TICK_SECONDS);
            ++tick) {
            if (play->plugin_active)
                wake_plugin_before_tick(play->plugin);
            if (options->demo_idle)
                timed_boat_step(session, (BoatInput) { 0 }, NULL, play->objects);
            else
                demo_step(session, tick, NULL, play->objects);
            if (play->plugin_active)
                wake_plugin_after_tick(play->plugin, session);
        }
    }
    return true;
}

static bool prepare_scene(WakePlay *play, WakeScene *scene)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    // A neutral review starts looking along the placed hull immediately, including tick zero.
    if (options->demo_idle)
        session->presentation.camera_heading = session->boat.heading;
    // A replay is viewed in its own recorded water, never by writing into the live session.
    scene->view = &scene->live;
    scene->presentation = &session->presentation;
    scene->world = &session->world;
    scene->archipelago_cycle = boat_generated_world(options->location->map)
        && !options->daylight_set && !options->lighting_hour_set && !options->work_mode
        && !options->course;
    if (options->lighting_hour_set || options->daylight_set) { // From the capture's first tick on.
        const BoatViewState first = { .time = boat_session_time(session) };
        follow_light(options, &first, &session->presentation);
    }
    if (options->screenshot && !drive_capture(play, scene))
        return false;
    scene->live = boat_session_view(session);
    scene->live.saltvik = wake_harbour_view(&options->harbour, scene->live.time);
    if (options->verbose && options->screenshot && options->harbour.inspect)
        wake_harbour_report(scene->live.saltvik);
    scene->live.skin = options->skin;
    if (options->work_mode)
        scene->live.props = wake_work_props(play->work);
    else if (scene->archipelago_cycle) {
        scene->archipelago_light = boat_archipelago_lighting(scene->live.time);
        scene->live.props = &scene->archipelago_light;
    }
    show_calls(play, scene);
    follow_light(options, &scene->live, &session->presentation);
    if (scene->view == &scene->playback)
        scene->playback.skin = options->skin;
    if (options->verbose && options->screenshot && options->pack_world)
        report_world_shot(scene->view, scene->presentation, scene->world, options->camera_settings);
    // Course attempts record from here on; screenshots above never save a run.
    session->record_runs = options->course;
    if (play->objects && play->objects->crossing) {
        scene->other = (BoatViewState) { .boat = *object_study_other(play->objects),
            .time = scene->live.time };
        scene->ghost_view = &scene->other;
        scene->ghost_view_flag = &play->objects->other_presentation.flag;
        scene->ghost_opacity = 1;
    }
    if (options->course && !session->runs.playing && session->runs.opponent.complete
        && boat_replay_sample(
            &session->runs.opponent, scene->view->course.elapsed, &scene->ghost, NULL)) {
        boat_replay_animate_flag(
            &session->runs.opponent, &scene->ghost, &scene->ghost_flag, &scene->ghost_cloth);
        scene->ghost_view = &scene->ghost;
        scene->ghost_view_flag = &scene->ghost_cloth;
        scene->ghost_opacity = .5f;
    }
    return true;
}

static bool open_renderer(const WakeLaunchOptions *options, WakeDisplay *display)
{
    display->hidden
        = options->screenshot || (options->performance_report && !options->visible_report);
    char sdl_error[256] = "";
    if (!app_host) {
        int window_scale = boat_resolution_window_scale(options->resolution);
        app_host = wake_sdl_host_open(display->width * window_scale, display->height * window_scale,
            display->hidden, sdl_error, sizeof(sdl_error));
        if (!app_host) {
            report_no_gpu(sdl_error);
            return false;
        }
        display->window_owned = true;
        app_window = (WakeWindow) { 0 };
    }
    app_window.unattended = display->hidden || options->frame_limit > 0;
    display->nordic_water = options->gpu_enabled && options->water_style != WATER_CLASSIC
        && wake_supports_nordic(options->location, options->pack_world);
    display->nordic_mapped = display->nordic_water && options->location->mapped;
    if (touch_screen && options->gpu_enabled && !display->hidden) {
        wake_window_attach(app_host);
        wake_window_refresh(&app_window);
        wake_touch_frame(app_window.width, app_window.height, &display->width, &display->height);
    }
    WakeSdlConfig sdl_config = {
        .logical_width = display->width,
        .logical_height = display->height,
        .cpu = !options->gpu_enabled,
        .resolution = options->resolution,
        .gpu_aa = options->gpu_aa,
        .hdr = options->hdr,
        .nordic = display->nordic_water,
        .nordic_options = { (float)options->nordic.value[NORDIC_RIPPLES],
            (float)options->nordic.value[NORDIC_GLINTS],
            (float)options->nordic.value[NORDIC_COLOUR],
            (float)options->nordic.value[NORDIC_STEPPING] },
        .daylight = options->daylight_phase,
        .hour = options->lighting_hour,
        .hour_set = options->lighting_hour_set,
    };
    display->sdl = wake_title_scene_take_renderer(&sdl_config);
    if (display->sdl) {
        wake_sdl_renderer_set_lighting(
            display->sdl, sdl_config.daylight, sdl_config.hour, sdl_config.hour_set);
    } else {
        display->sdl
            = wake_sdl_renderer_create(app_host, &sdl_config, sdl_error, sizeof(sdl_error));
    }
    if (!display->sdl) {
        fprintf(stderr, "Could not initialize GPU boating resources: %s\n", sdl_error);
        return false;
    }
    if (options->verbose) { // The Linux smoke checks match this line (tests/lint/check_wayland.sh).
        char device[300];
        wake_sdl_renderer_device(display->sdl, device, sizeof(device));
        fprintf(stderr, "Window: SDL %s, %s\n", proteus_sdl_video_driver(), device);
    }
    wake_sdl_renderer_set_far_detail(display->sdl, options->far_detail);
    return true;
}

static bool capture_gpu(
    const WakeLaunchOptions *options, WakeDisplay *display, const WakeScene *scene)
{
    // The window loop sizes the scene each frame; a capture has no loop.
    return apply_screen_layout(display->sdl,
               boat_screen_metrics(options->resolution, display->width, display->height,
                   display->width * boat_resolution_window_scale(options->resolution),
                   display->height * boat_resolution_window_scale(options->resolution)),
               display->nordic_water, display->nordic_mapped,
               options->nordic.value[NORDIC_REFLECTIONS])
        && wake_sdl_host_begin_frame(app_host)
        && wake_sdl_renderer_draw_scene(display->sdl, scene->view, scene->presentation,
            scene->world, options->camera_settings, NULL, scene->ghost_view, scene->ghost_view_flag,
            scene->ghost_opacity, false)
        && wake_sdl_renderer_compose_screenshot(display->sdl, letterbox)
        && wake_sdl_host_end_capture(app_host, options->screenshot);
}

// The chart of a generated world starts blank and remembers.
static void open_chart(const WakeLaunchOptions *options, WakeDisplay *display)
{
    if (!boat_minimap_ready(&display->minimap) || !boat_generated_world(options->location->map))
        return;
    char path[1100];
    world_file(options, BOAT_MADE_CHART, path, sizeof(path));
    boat_chart_open(&display->chart, display->minimap.extent, path, wake_app_now());
    if (options->pilot.boat)
        memset(display->chart.explored.seen, 0xFF, sizeof(display->chart.explored.seen));
    display->minimap.explored = &display->chart.explored;
}

// Pip watches over the same water as the chart shows.
static bool open_pilot(WakePlay *play, const WakeDisplay *display)
{
    const WakeLaunchOptions *options = play->options;
    if (!play->calls->rescue || play->networked || options->demo || options->demo_idle
        || options->trial.sea || !display->minimap.explored)
        return true;
    char path[1100];
    world_file(options, BOAT_MADE_SAILED, path, sizeof(path));
    return wake_village_pilot_open(play->pilot, play->calls, &play->session->world,
        display->minimap.extent, path, options->pilot.boat != NULL, wake_app_now());
}

static bool prepare_window(const WakeLaunchOptions *options, WakeDisplay *display)
{
    wake_window_attach(app_host);
    wake_console_use_fonts(&app_host->fonts);
    (void)proteus_sdl_shell_set_min_size(&app_host->shell, display->width, display->height);
    display->window_ready = true;
    wake_window_refresh(&app_window);
    display->vsync = options->fps == BOAT_FPS_SYNC;
    if (!wake_sdl_host_set_vsync(app_host, display->vsync && !display->hidden))
        return false;
    if (display->vsync && !(display->window_owned && display->hidden))
        frame_pacer_init_vsync(&display->pacer, app_window.refresh_rate);
    else if (display->vsync)
        frame_pacer_init(&display->pacer, FRAME_PACER_HZ); // A hidden window has no display sync.
    else
        frame_pacer_init(&display->pacer,
            options->fps == BOAT_FPS_60        ? 60
                : options->fps == BOAT_FPS_120 ? 120
                                               : 0);
    display->paced_refresh_rate = app_window.refresh_rate;
    frame_pacer_init(&display->minimized_pacer, FRAME_PACER_HZ);
    display->minimap_mode = options->map;
    if (boat_minimap_init(&display->minimap, options->location)
        && !wake_sdl_renderer_init_minimap(display->sdl, &display->minimap))
        return false;
    if (display->minimap_mode == BOAT_MINIMAP_CLOSE && !boat_minimap_can_zoom(&display->minimap))
        display->minimap_mode = BOAT_MINIMAP_CHART;
    display->minimap_zoom
        = display->minimap_mode == BOAT_MINIMAP_CLOSE ? (float)BOAT_MINIMAP_CLOSER : 1.0f;
    display->minimap.zoom = display->minimap_zoom;
    open_chart(options, display);
    return true;
}

static void open_audio(const WakePlay *play, WakeAudio *audio)
{
    WakeLaunchOptions *options = play->options;
    if (!session_no_audio)
        wake_sound_open(&audio->sound, BOAT_ENGINE_DEFAULT);
    if (session_verbose)
        fprintf(stderr, "Audio driver: %s\n",
            audio->sound.device.driver ? audio->sound.device.driver : "none");
    if (radio_mode == RADIO_VOICE && audio->sound.device.device)
        audio->radio.audio = boat_radio_audio_open(&audio->sound.device);
    wake_music_init(&audio->music, &audio->sound.device, options->soundtrack, session_no_audio);
    // A room's cue may be any local package: the working directory's, else the bundled ones.
    strcpy(audio->music_plugins, "plugins");
    if (!boat_file_directory_exists(audio->music_plugins))
        (void)boat_asset_path(audio->music_plugins, sizeof(audio->music_plugins), "plugins");
    boat_music_catalog_init(&audio->catalog,
        &(BoatMusicCatalogConfig) {
            .plugins_dir = audio->music_plugins,
            .bundled = boat_plugin_catalog_table,
            .bundled_count = boat_plugin_catalog_count,
        });
#ifdef PROTEUS_BOAT_NET
    sync_room_music(&audio->music, &audio->catalog, play->net, &audio->room_music,
        &audio->room_revision, &audio->room_digest);
#endif
    audio->plugin_epoch = play->plugin_active ? play->plugin->host.epoch : 0;
    audio->plugin_number = play->plugin_active && boat_plugin_host_active(&play->plugin->host)
        ? boat_plugin_host_active(&play->plugin->host)->number
        : 0;
    audio->plugin_requests = play->plugin_active ? play->plugin->requests : 0;
    audio->objective_tick = -1;
    if (play->plugin_active) {
        const BoatPluginRevision *active_rev = boat_plugin_host_active(&play->plugin->host);
        wake_music_set_session_music(&audio->music,
            active_rev && active_rev->has_music ? active_rev->music : NULL,
            play->plugin->host.epoch, false);
    } else if (options->pack_world) {
        audio->world_music = load_music(wake_world_music());
        if (audio->world_music)
            wake_music_set_session_music(&audio->music, audio->world_music, 1, false);
    }
    if (options->soundtrack != BOAT_MUSIC_OFF && audio->sound.device.device) {
        audio->default_music = load_music(boat_music(options->soundtrack)->package);
        if (!audio->default_music && options->soundtrack != BOAT_MUSIC_AUTO)
            audio->default_music = load_music(boat_music(BOAT_MUSIC_AUTO)->package);
        wake_music_set_default_music(&audio->music, audio->default_music);
    }
}

static void prepare_controls(
    const WakePlay *play, WakeControls *controls, const WakeDisplay *display)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    controls->menu = (BoatMenu) { .can_leave = true,
        .return_label = options->work_mode ? "RETURN CRATE" : NULL,
        .reset_hint = options->work_mode ? "STARTS THE JOB OVER; THE SAVE FOLLOWS" : NULL,
        .reset_label = options->work_mode ? "RESTART JOB"
            : play->networked             ? "REQUEST RESET"
            : options->course             ? "RESTART RUN"
            : session->voyage.route       ? "RECOVER BOAT"
                                          : "RESET BOAT",
        .leave_label = options->host_mode ? "CLOSE ROOM"
            : play->networked             ? "LEAVE ROOM"
            : display->window_owned       ? "QUIT"
                                          : "BACK TO TITLE",
        .room_hint = options->host_mode ? "YOU HOST: CLOSING ENDS THE ROOM" : NULL };
    controls->mouse_wheel = session->boat.wheel;
}

static bool start_simulation(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
    if (options->work_mode) {
        wake_work_autosave(play->work, true);
        // L3: a capture's work session already started (after its scripted drive).
        if (!play->work->local.running && !wake_work_start(play->work, session, wake_app_now())) {
            snprintf(session_failure, sizeof(session_failure),
                "Working harbour could not start: %s.", play->work->local.failure);
            fprintf(stderr, "%s\n", session_failure);
            return false;
        }
    }
#ifdef PROTEUS_BOAT_NET
    // A capture's local session already ran its scripted drive (L6).
    if (!play->local->active && local_eligible(play)) {
        local_plugin(play->local, play->plugin, play->plugin_active);
        if (play->plugin_active)
            wake_plugin_attach(play->plugin, play->plugin_authority);
        if (!wake_local_open(play->local, session, play->objects, play->worlds, wake_app_now())) {
            snprintf(session_failure, sizeof(session_failure), "Single player could not start: %s.",
                play->local->local.failure);
            fprintf(stderr, "%s\n", session_failure);
            return false;
        }
    }
#endif
    return true;
}

static bool finish_frames(WakePlay *play, WakeProfiling *profile)
{
    WakeLaunchOptions *options = play->options;
    if (options->work_mode) {
        wake_work_save_leave(play->work); // Quitting, closing the window or returning to the title.
        wake_work_stop(play->work);
    }
    if (options->performance_report) {
        if (!options->performance_capture || !profile->capture.count) {
            fprintf(stderr, "No performance samples were captured; the report was not written.\n");
            return false;
        } else if (!export_performance(
                       &profile->capture, &profile->info, options->performance_report, NULL, 0)) {
            return false;
        }
    }
    return true;
}

static bool stop_simulation(WakePlay *play, WakeProfiling *profile)
{
    wake_work_stop(play->work); // Idempotent; the window loop's exit already stopped it.
#ifdef PROTEUS_BOAT_NET
    if (play->local->local.stats.frames)
        fprintf(stdout,
            "Local session: generation %u, %llu ticks in %llu chunks (at most %u per frame), "
            "%llu restarts\n",
            (unsigned)play->local->local.generation,
            (unsigned long long)play->local->local.stats.ticks,
            (unsigned long long)play->local->local.stats.chunks,
            play->local->local.stats.max_chunks,
            (unsigned long long)play->local->local.stats.restarts);
    wake_local_close(play->local);
    if (play->plugin->authority)
        wake_plugin_attach(play->plugin, NULL);
    play->local->local.stats = (BoatLocalStats) { 0 };
#endif
    bool ok
        = !profile->lighting_review.state || wake_lighting_review_end(&profile->lighting_review);
    session_mouse_steering = play->options->mouse_steering;
    if (play->objects) {
        const BoatWakeObjects *pool = object_study_wakes(play->objects);
        fprintf(stdout,
            "Wake objects: %llu ticks; %u live (peak %u / %d); %llu emitted, "
            "%llu expired; %zu bytes; lifetime %u ticks, crest %.2f m\n",
            (unsigned long long)pool->tick, pool->live, pool->peak_live, BOAT_OBJECT_CAPACITY,
            (unsigned long long)pool->emitted, (unsigned long long)pool->expired, sizeof(*pool),
            play->options->object_life, play->options->object_height);
    }

    return ok;
}

static void close_audio(WakeAudio *audio)
{
    boat_radio_audio_close(audio->radio.audio);
    wake_music_close(&audio->music);
    boat_plugin_music_release(audio->default_music);
    audio->default_music = NULL;
    boat_plugin_music_release(audio->world_music);
    audio->world_music = NULL;
    boat_plugin_music_release(audio->room_music);
    audio->room_music = NULL;
    boat_music_catalog_destroy(&audio->catalog);
    wake_sound_close(&audio->sound);
}

static void close_session(WakePlay *play)
{
    WakeLaunchOptions *options = play->options;
    BoatSession *session = play->session;
#ifdef PROTEUS_BOAT_NET
    if (play->net)
        wake_room_close(play->net);
    net_host_stop(&net_host); // After leaving, so the room says goodbye to the others only.
#endif
    if (options->bridge_path)
        wake_bridge_close(play->bridge);
    if (play->plugin_active) {
        wake_plugin_close(play->plugin, session);
        boat_plugin_host_destroy(&play->plugin->host);
    }
    boat_session_flush(session);
    boat_session_destroy(session);
}

static void close_display(WakeDisplay *display, WakeControls *controls)
{
    app_window.text_input = false;
    if (display->window_ready) {
        wake_mouse_capture(&app_window, false, controls->mouse_captured);
        wake_console_use_fonts(NULL);
    }
    wake_sdl_renderer_destroy(display->sdl);
    wake_title_scene_discard_handoff();
    if (display->window_owned) {
        wake_window_attach(NULL);
        wake_sdl_host_close(app_host);
        app_host = NULL;
    } else if (app_host)
        (void)wake_sdl_host_set_vsync(app_host, true); // The title always follows the display.
    wake_cpu_mirror_destroy(&display->cpu_mirror);
    boat_chart_close(&display->chart);
    boat_minimap_destroy(&display->minimap);
    boat_cpu_view_destroy(&display->cpu_view);
}

static bool release_worlds(WakePlay *play, WakeDisplay *display)
{
    for (int i = 0; i < BOAT_LOCATION_COUNT; ++i)
        boat_world_resources_destroy(&play->worlds[i]);
    bool ok = wake_world_leave(); // After every session, view and chart of it; reports the bug.
    if (!boat_scenery_unload()) // After every view that borrowed it.
        fprintf(stderr, "Scenery release refused: %s.\n",
            boat_scenery_cause_text(boat_scenery_last_cause()));
    renderer3d_destroy(&display->renderer);
    free(display->pixels);
    return ok;
}

// Sessions run one at a time. Bind fresh per-launch state to the reusable hosts.
static WakePlay bind_play(WakeLaunchOptions *options, BoatSession *session, ObjectStudy *objects)
{
    static BoatWorldResources worlds[BOAT_LOCATION_COUNT];
    // Owns the revisions the session borrows, so it outlives the session (static, like WORLDS).
    static WakePlugin plugin;
    static WakeConsole console;
    static WakeCommand command;
    static WakeWork work;
    static WakeBridge bridge;
    static BoatCalls calls;
    static BoatCallsSave calls_save;
    static WakeVillageBoat village_boat;
    static WakeVillagePilot pilot;
    static BoatConvoy convoy;
    static BoatRocked rocked;

    WakePlay play = { .session = session,
        .options = options,
        .objects = options->wake_objects ? objects : NULL,
        .worlds = worlds,
        .work = &work,
        .plugin = &plugin,
        .bridge = &bridge,
        .calls = &calls,
        .calls_save = &calls_save,
        .village_boat = &village_boat,
        .pilot = &pilot,
        .convoy = &convoy,
        .rocked = &rocked,
        .console = &console,
        .command = &command };
#ifdef PROTEUS_BOAT_NET
    static WakeLocal local;
    static WakePluginAuthority plugin_authority;
    play.local = &local;
    play.plugin_authority = &plugin_authority;
#endif

    return play;
}

// One session with explicit options. Uses the title's window when one is open and then leaves it
// open; the Escape menu's last row ends the session.
static int run_session(
    int argc, char **argv, bool title_defaults, const WakeTitleHandoff *title_handoff)
{
    session_failure[0] = 0;
    WakeLaunchOptions options;
    WakeLaunchResult launch = wake_launch_parse(&options, argc, argv);
    if (launch == WAKE_LAUNCH_ERROR || launch == WAKE_LAUNCH_HELP)
        return launch == WAKE_LAUNCH_ERROR ? 1 : 0;
    if (launch == WAKE_LAUNCH_TRACE)
        return run_trace(&options);
    session_verbose = options.verbose;

    // Keep the ~370 KB capture ring and the music player off the stack.
    // Each launch from the title starts a fresh session.
    static WakeProfiling profile;
    static WakeAudio audio;
    memset(&profile, 0, sizeof(profile));
    memset(&audio, 0, sizeof(audio));
    WakeControls controls = { 0 };
    WakeDisplay display = { .width = 320,
        .height = 200,
        .ambient_occlusion = true,
        .notes_folded = true,
        .minimap_mode = BOAT_MINIMAP_HIDDEN };
    BoatSession session;
    ObjectStudy object_world = { 0 };
    WakePlay play = bind_play(&options, &session, &object_world);

    if (!prepare_worlds(&play, &display))
        return 1;
    open_calls(&play, title_defaults);
    BoatCoast coast = { 0 }, coast_next = { 0 };
    const bool story_swell = play.calls->rescue && (!title_defaults || options.waves);
    if (story_swell || options.trial.sea == 'D') {
        bool ok = options.trial.wind_set
            ? boat_coast_init_wind(&coast, &wake_world()->resources.map,
                  sinf(options.trial.wind_deg * BOAT_DEG2RAD),
                  -cosf(options.trial.wind_deg * BOAT_DEG2RAD))
            : boat_coast_init(&coast, &wake_world()->resources.map);
        if (ok && options.trial.wind_shift_set)
            ok = boat_coast_init_wind(&coast_next, &wake_world()->resources.map,
                sinf(options.trial.wind_to_deg * BOAT_DEG2RAD),
                -cosf(options.trial.wind_to_deg * BOAT_DEG2RAD));
        if (!ok) {
            fprintf(stderr, "Cannot build the HALVFEM coastal swell field.\n");
            boat_coast_destroy(&coast);
            boat_coast_destroy(&coast_next);
            wake_title_scene_discard_handoff();
            release_worlds(&play, &display);
            return 1;
        }
        if (story_swell)
            options.story_coast = &coast;
        else
            options.trial.coast = &coast;
        if (options.trial.wind_shift_set)
            options.trial.coast_next = &coast_next;
    }
    int result = 1;
    if (!init_session(&play) || !open_scenario(&play, &profile))
        goto cleanup;
    if (options.save_now) {
        // Test fixture: the scripted drive, then one save and exit.
        bool ok = wake_work_script(
                      play.work, &session, (uint64_t)round(options.time / BOAT_TICK_SECONDS))
            && wake_work_save_now(play.work);
        result = ok ? 0 : 1;
        goto cleanup;
    }

    if (!configure_play(&play))
        goto cleanup;
    if (title_handoff && title_handoff->valid && !options.screenshot && !options.demo
        && !options.demo_idle && !options.frame_limit && !options.performance_report
        && !play.networked && !options.course && !options.work_mode && options.pack_world
        && options.world_id && !strcmp(options.world_id, "lofoten")) {
        BoatVec2 delta = boat_vec2_sub(session.boat.position, title_handoff->boat_position);
        if (boat_vec2_len(delta) <= WAKE_TITLE_INTRO_MAX_DISTANCE) {
            play.title_intro = (WakeTitleIntro) {
                .active = true,
                .elapsed = 0.0f,
                .duration = WAKE_TITLE_INTRO_DURATION,
                .start_heading = title_handoff->camera_heading,
                .start_distance = title_handoff->distance,
                .start_height = title_handoff->height,
                .start_focus = boat_vec2_add(title_handoff->boat_position, title_handoff->aside),
            };
        } else {
            const float start_heading = session.boat.heading - 0.55f;
            const BoatVec2 aside = { -cosf(start_heading) * 4.5f, -sinf(start_heading) * 4.5f };
            play.title_intro = (WakeTitleIntro) {
                .active = true,
                .elapsed = 0.0f,
                .duration = WAKE_TITLE_INTRO_DURATION,
                .start_heading = start_heading,
                .start_distance = 19.5f,
                .start_height = 6.0f,
                .start_focus = boat_vec2_add(session.boat.position, aside),
            };
        }
    }
#ifdef PROTEUS_BOAT_NET
    if (!connect_room(&play))
        goto cleanup;
#endif
    if (!prepare_runs(&play))
        goto cleanup;
#ifdef PROTEUS_BOAT_NET
    if (!configure_local(&play))
        goto cleanup;
#endif

    WakeScene scene = { 0 };
    if (!prepare_scene(&play, &scene))
        goto cleanup;
    if (!options.gpu_enabled) {
        if (!boat_draw_with_ghost(&display.renderer, &display.cpu_view, display.pixels,
                display.width, display.height, scene.view, scene.presentation, scene.world,
                options.camera_settings, scene.ghost_view, scene.ghost_view_flag,
                scene.ghost_opacity))
            goto cleanup;
        if (options.screenshot) {
            result = boat_image_write_png_rgba(options.screenshot, display.width, display.height,
                         (const uint8_t *)display.pixels)
                ? 0
                : 1;
            goto cleanup;
        }
    }

    if (!open_renderer(&options, &display))
        goto cleanup;
    if (options.screenshot) {
        result = capture_gpu(&options, &display, &scene) ? 0 : 1;
        goto cleanup;
    }
    if (!prepare_window(&options, &display) || !open_pilot(&play, &display))
        goto cleanup;
    open_audio(&play, &audio);
    prepare_controls(&play, &controls, &display);
    profile.size = (VirtualSize) { display.width, display.height };
    profile.previous_start = -1;
    profile.segment_map = -1;
    wake_sdl_renderer_device(display.sdl, profile.device, sizeof(profile.device));

    if (!start_simulation(&play))
        goto cleanup;
    result = run_frames(&play, &controls, &display, &audio, &profile, &scene);

    if (!finish_frames(&play, &profile))
        result = 1;

cleanup:
    if (play.calls->revision
        && (play.calls->changes > 0 || play.calls->anchored
            || (play.calls_save->path[0] && boat_file_exists(play.calls_save->path)))) {
        boat_calls_set_world_tick(play.calls, session.tick, true);
        boat_calls_keep(play.calls_save, play.calls);
    }
    if (options.trial.sea && play.wave_log.ticks)
        wake_wave_report(&play.wave_log, &session, options.trial);
    if (!stop_simulation(&play, &profile))
        result = 1;
    close_audio(&audio);
    wake_village_pilot_close(play.pilot);
    close_session(&play);
    close_display(&display, &controls);
    boat_coast_destroy(&coast);
    boat_coast_destroy(&coast_next);
    if (!release_worlds(&play, &display))
        result = 1;
    return result;
}

// Reserve space for the common graphics choices in addition to the session options.
enum { TITLE_SESSION_ARGS = 22 };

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
        if (settings->data_dir) {
            arguments[count++] = "--data-dir";
            arguments[count++] = (char *)settings->data_dir;
        }
    } else if (settings->location >= BOAT_LOCATION_COUNT)
        arguments[count++] = "--course";
    else {
        if (settings->location != BOAT_LOCATION_ARCHIPELAGO) {
            arguments[count++] = "--current";
            arguments[count++] = "--crossing-wake";
        } else if (settings->data_dir) {
            arguments[count++] = "--data-dir";
            arguments[count++] = (char *)settings->data_dir;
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
    arguments[count++] = "--language";
    arguments[count++] = (char *)wake_language(settings->language)->id;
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
    session_mouse_steering = settings->mouse_steering;
    // The title supplies its saved skin and WAVES setting even when the story owns the boat.
    bool defaults = true;
    for (int i = 0; i < extra_count; ++i)
        if (!strcmp(extra[i], "--skin") || !strcmp(extra[i], "--waves"))
            defaults = false;
    const WakeWorld *world = boat_title_world(settings);
    const WakeTitleHandoff *handoff
        = (settings->handoff.valid && world && !strcmp(world->id, "lofoten") && extra_count == 0)
        ? &settings->handoff
        : NULL;
    int result = run_session(count, arguments, defaults, handoff);
    wake_title_scene_discard_handoff();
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
    boat_title_list_worlds(&settings);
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
    // Low smoothing is only a default. Let run_session validate the original options, including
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
    session_mouse_steering = settings->mouse_steering;
    int result = run_session(count, arguments, false, NULL);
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
        if (!strcmp(argv[i], "--radio")) {
            if (i + 1 < argc && !strcmp(argv[i + 1], "voice"))
                radio_mode = RADIO_VOICE;
            else if (i + 1 < argc && !strcmp(argv[i + 1], "captions"))
                radio_mode = RADIO_CAPTIONS;
            else if (i + 1 < argc && !strcmp(argv[i + 1], "off"))
                radio_mode = RADIO_OFF;
            else {
                fprintf(stderr, "--radio expects voice, captions or off.\n");
                return 1;
            }
            for (int j = i; j + 1 < argc; ++j)
                argv[j] = argv[j + 2];
            argc -= 2;
            continue;
        }
        if (strcmp(argv[i], "--no-audio") != 0) {
            ++i;
            continue;
        }
        session_no_audio = true;
        for (int j = i; j < argc; ++j)
            argv[j] = argv[j + 1];
        --argc;
    }
    for (int i = 1; i < argc;) {
        if (strcmp(argv[i], "--touch-menu") != 0) {
            ++i;
            continue;
        }
        touch_screen = true;
        for (int j = i; j < argc; ++j)
            argv[j] = argv[j + 1];
        --argc;
    }
    if (argc == 2 && !strcmp(argv[1], "--plugin-stage-worker"))
        return boat_plugin_stage_worker();
    if (argc == 2 && !strcmp(argv[1], "--plugin-query-worker"))
        return boat_plugin_query_worker();
#if defined(PROTEUS_BOAT_NET)
    if (argc > 1 && !strcmp(argv[1], "--serve"))
        return boat_server_main(argc - 1, argv + 1); // A hosted room: no window, audio or assets.
#endif
    if (argc > 2 && !strcmp(argv[1], "--title-start"))
        return title_start(argc, argv);
    // --title takes the renderer's names too, before or after it: the title has only one.
    bool title = false;
    for (int i = 1; i < argc; ++i)
        title |= !strcmp(argv[i], "--title");
    for (int i = 1; title && i + 1 < argc;) {
        if (strcmp(argv[i], "--renderer")
            || (strcmp(argv[i + 1], "gpu") && strcmp(argv[i + 1], "sdl"))) {
            ++i;
            continue;
        }
        for (int j = i; j + 1 < argc; ++j)
            argv[j] = argv[j + 2];
        argc -= 2;
    }
    bool capture = argc >= 4 && !strcmp(argv[1], "--title") && !strcmp(argv[2], "--screenshot");
    if (argc != 1 && !(argc == 2 && !strcmp(argv[1], "--title")) && !capture)
        return run_session(argc, argv, false, NULL);
    BoatTitleSettings settings;
    boat_title_load(&settings, registry());
    settings.touch = touch_screen;
    BoatTitleCapture capture_options = { 0 };
    const char *capture_world = NULL;
    double capture_time = 2.5;
    if (capture) {
        for (int i = 4; i < argc; ++i) {
            if (!strcmp(argv[i], "--graphics"))
                capture_options.graphics = true;
            else if (!strcmp(argv[i], "--settings"))
                capture_options.settings = true;
            else if (!strcmp(argv[i], "--language") && i + 1 < argc) {
                if (!wake_language_parse(argv[++i], &settings.language))
                    return 1;
            } else if (!strcmp(argv[i], "--nordic"))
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
            } else if (!strcmp(argv[i], "--data-dir") && i + 1 < argc)
                settings.data_dir = argv[++i];
            else if (!strcmp(argv[i], "--world") && i + 1 < argc)
                capture_world = argv[++i];
            else if (!strcmp(argv[i], "--make"))
                capture_options.make = true;
            else if (!strcmp(argv[i], "--film") && i + 1 < argc) {
                capture_options.film = true;
                capture_time = strtod(argv[++i], NULL);
                if (!(capture_time >= 0 && capture_time <= 600)) {
                    fprintf(stderr, "--title --screenshot: --film takes 0 to 600 seconds.\n");
                    return 1;
                }
            } else if (!strcmp(argv[i], "--time") && i + 1 < argc) {
                capture_time = strtod(argv[++i], NULL);
                if (!(capture_time >= 0 && capture_time <= 3600)) {
                    fprintf(stderr, "--title --screenshot: --time takes 0 to 3600 seconds.\n");
                    return 1;
                }
            } else if (!strcmp(argv[i], "--seed") && i + 1 < argc)
                capture_options.seed = (unsigned)strtoul(argv[++i], NULL, 10);
            else {
                fprintf(stderr, "--title --screenshot: unknown option %s.\n", argv[i]);
                return 1;
            }
        }
    }
    if (capture_world) {
        boat_title_list_worlds(&settings); // Of --data-dir, if that was given.
        capture_options.solo = true;
        if (!boat_title_select_world(&settings, capture_world)) {
            fprintf(stderr, "--title --screenshot: unknown world %s.\n", capture_world);
            return 1;
        }
    }
    if (capture)
        return boat_title_screenshot(
                   &settings, capture_time, argv[3], argc > 4 ? &capture_options : NULL)
            ? 0
            : 1;
    int title_scale = boat_resolution_window_scale(settings.resolution);
    char sdl_error[256] = "";
    app_host = wake_sdl_host_open(
        320 * title_scale, 200 * title_scale, false, sdl_error, sizeof(sdl_error));
    if (!app_host) {
        report_no_gpu(sdl_error);
        return 1;
    }
    wake_window_attach(app_host);
    wake_servers_start();
    (void)proteus_sdl_shell_set_min_size(&app_host->shell, 320, 200);
    wake_window_refresh(&app_window);
    draw_loading("WAKING THE HARBOUR ...");
    for (BoatTitleChoice choice;
        (choice = boat_title_run(&settings, &app_window, app_host)) != BOAT_TITLE_EXIT;) {
        boat_title_save(&settings);
        if (choice == BOAT_TITLE_SINGLE && title_single(&settings, 0, NULL))
            snprintf(settings.message, sizeof(settings.message), "%s",
                session_failure[0] ? session_failure : "Single player stopped.");
        boat_title_check_place(&settings); // A world whose pack was refused is no longer offered.
#ifdef PROTEUS_BOAT_NET
        if (choice == BOAT_TITLE_JOIN || choice == BOAT_TITLE_HOST)
            title_join(&settings, choice == BOAT_TITLE_HOST);
#else
        if (choice == BOAT_TITLE_JOIN || choice == BOAT_TITLE_HOST)
            snprintf(settings.message, sizeof(settings.message), "No multiplayer in this build.");
#endif
        settings.mouse_steering = session_mouse_steering; // Esc menu or M changes are remembered.
        if (app_window.closing)
            break;
        wake_window_attach(app_host); // The title's animation starts now, not with the session.
    }
    boat_title_save(&settings); // Also keep settings changed just before Exit.
    wake_title_scene_discard_handoff();
    wake_servers_stop();
    wake_window_attach(NULL);
    wake_sdl_host_close(app_host);
    app_host = NULL;
    return 0;
}
