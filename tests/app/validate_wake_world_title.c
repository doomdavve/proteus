/* G5i: the title's own launches of pack worlds, through the game's session function and back, with
 * the CPU renderer and no window. Argument: a directory with a worlds/ directory holding the
 * registry, a.pack, b.pack and tiny.pack (tests/app/world_cli_check.py makes it). */
#define main wake_velocity_main
#include "wake_velocity/wake_velocity.c"
#undef main

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s (%s)\n", __FILE__, __LINE__, #test, session_failure);       \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static bool none_open(void)
{
    static struct {
        BoatGeneratedWorld world;
        BoatMapDescription map, surface;
    } all[BOAT_GENERATED_WORLDS];
    bool ok = true;
    memset(all, 0, sizeof(all));
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i) {
        all[i].world.map = &all[i].map;
        all[i].world.water_surface = &all[i].surface;
        all[i].map.generated = &all[i].world;
        ok = ok && boat_generated_world_open(&all[i].world, &all[i].map, &all[i].surface);
    }
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        ok = boat_generated_world_close(&all[i].world) && ok;
    return ok;
}

static char shot[2048];

static int start(const BoatTitleSettings *settings, char *option, char *value)
{
    char *extra[] = { "--renderer", "cpu", "--screenshot", shot, "--time", "0.25", option, value };
    return title_single(settings, option ? 8 : 6, extra);
}

static int launches(const char *directory)
{
    BoatTitleSettings settings;
    char assets[2048];
    snprintf(assets, sizeof(assets), "%s/", directory);
    snprintf(shot, sizeof(shot), "%s/title.png", directory);
    WakeWorlds *worlds = wake_worlds(assets, true); // Before the game would read its own.
    CHECK(registry() == worlds && worlds->count == 4);
    boat_title_defaults(&settings);
    settings.worlds = worlds;
    CHECK(boat_title_select_world(&settings, "a"));
    for (int i = 0; i < 10; ++i) {
        CHECK(!start(&settings, NULL, NULL) && !session_failure[0]);
        CHECK(!wake_world() && none_open() && !boat_scenery_of(&waterfront_outer_map));
    }
    static const char *const route[] = { "a", "b", "a", "b" };
    for (int i = 0; i < 4; ++i) {
        CHECK(boat_title_select_world(&settings, route[i]));
        CHECK(!start(&settings, i % 2 ? "--start" : NULL, "FAR") && !wake_world() && none_open());
        settings.location = BOAT_LOCATION_ARCHIPELAGO; // A built-in place between two worlds.
        CHECK(i != 1 || !start(&settings, NULL, NULL));
    }
    // A session that stops early leaves its world too.
    CHECK(boat_title_select_world(&settings, "a"));
    CHECK(start(&settings, "--start", "NOWHERE") && strstr(session_failure, "No start named"));
    CHECK(!wake_world() && none_open() && boat_title_world(&settings)->offered);
    // The pack of "late" passes the format and is refused when it loads: back to the title with
    // the reason, and the place is not offered again.
    CHECK(!strcmp(worlds->worlds[2].id, "late") && worlds->worlds[2].offered);
    CHECK(boat_title_select_world(&settings, "late"));
    CHECK(start(&settings, NULL, NULL) && strstr(session_failure, "LATE: life: routes"));
    CHECK(!wake_world() && none_open());
    boat_title_check_place(&settings);
    CHECK(settings.location == BOAT_LOCATION_OUTER && !boat_title_select_world(&settings, "late"));
    CHECK(!boat_title_select_world(&settings, "gone") && !worlds->worlds[3].offered);
    CHECK(boat_title_select_world(&settings, "b") && !start(&settings, NULL, NULL));
    CHECK(!session_failure[0] && !wake_world() && none_open());
    return 0;
}

// Exercise launch defaults and borrowed strings without opening a world or starting a server.
static int launch_options(void)
{
    WakeLaunchOptions options;
#ifdef PROTEUS_BOAT_NET
    char *host[] = { "game", "--location", "outer", "--waves", "--host", "free", "--port", "9123" };
    CHECK(wake_launch_parse(&options, 8, host) == WAKE_LAUNCH_SESSION);
    CHECK(options.connect_to == options.host_endpoint
        && !strcmp(options.connect_to, "127.0.0.1:9123"));
    CHECK(options.host_options.waves && !strcmp(options.host_options.location, "outer"));
    CHECK(!options.waves && !options.wake_objects && !options.player_wake);
#endif
    char *solo[] = { "game", "--camera-height", "9", "--skin", "grodan", "--clock", "2:03.5" };
    CHECK(wake_launch_parse(&options, 7, solo) == WAKE_LAUNCH_SESSION);
    CHECK(!options.connect_to && options.wake_objects && !options.player_wake);
    CHECK(options.camera_settings.height == 9
        && options.camera_settings.distance == options.location->camera_distance + 12);
    CHECK(options.clock_seconds == 123.5);
    // Values consume the next token even when it looks like an option. Later overrides
    // of flags and values must be applied before deriving the display defaults.
    char *capture[] = { "game", "--screenshot", "--help", "--renderer", "cpu", "--gpu",
        "--resolution", "2x", "--no-hdr", "--hdr", "on", "--time", "60" };
    CHECK(wake_launch_parse(&options, 13, capture) == WAKE_LAUNCH_SESSION);
    CHECK(options.screenshot == capture[2] && options.time == 60);
    CHECK(options.gpu_enabled && options.hud_scale == 2 && options.hdr);

    char *replay[] = { "game", "--time", "90", "--screenshot", "run.png", "--replay", "run" };
    CHECK(wake_launch_parse(&options, 7, replay) == WAKE_LAUNCH_SESSION);
    CHECK(options.course && options.replay_path == replay[6] && options.wake_objects);
    CHECK(options.hud_scale == 1 && !options.hdr);

    char *help[] = { "game", "--course", "--demo", "--help", "--bogus" };
    CHECK(wake_launch_parse(&options, 5, help) == WAKE_LAUNCH_HELP);
    char *missing[] = { "game", "--camera-height", "--help" };
    CHECK(wake_launch_parse(&options, 3, missing) == WAKE_LAUNCH_ERROR);

    char *trial[] = { "game", "--world", "lofoten", "--wave-trial", "A" };
    CHECK(wake_launch_parse(&options, 5, trial) == WAKE_LAUNCH_SESSION);
    CHECK(options.trial.throttle == 1 && !options.trial.plan_b && options.start_set);
    CHECK(options.camera_settings.dinghy && options.camera_settings.distance == BOAT_DINGHY_DISTANCE
        && options.camera_settings.height == BOAT_DINGHY_HEIGHT);
    char *custom[] = { "game", "--world", "lofoten", "--wave-trial", "D", "--camera-distance", "14",
        "--camera-height", "6" };
    WakeLaunchOptions camera;
    CHECK(wake_launch_parse(&camera, 9, custom) == WAKE_LAUNCH_SESSION);
    CHECK(camera.camera_settings.dinghy && camera.camera_settings.distance == 14
        && camera.camera_settings.height == 6
        && camera.camera_default.distance == BOAT_DINGHY_DISTANCE);
    BoatWater water = session_water(&options);
    CHECK(water.storm.height == 1.6f && water.storm.centre.x == options.start.x
        && water.storm.centre.y == options.start.y);
    char *swell[] = { "game", "--trial-boat", "plan-b", "--wave-trial", "B", "--world", "lofoten",
        "--start", "5170,-1850,-50", "--trial-throttle", "0.4", "--demo", "--trial-scale", "1.5" };
    CHECK(wake_launch_parse(&options, 14, swell) == WAKE_LAUNCH_SESSION);
    CHECK(!options.camera_settings.dinghy);
    CHECK(options.trial.plan_b && options.trial.throttle == .4f && options.start.z == -50);
    water = session_water(&options);
    CHECK(!water.storm.height && !water.crossing[0].amplitude && water.wavelength == 40);
    // Check the scaled crest and waterline a quarter period later.
    const BoatVec2 crest = boat_vec2_scale(water.direction, 10);
    CHECK(fabsf(boat_water_query(water, crest, 0).height - 1.92f) < .001f);
    CHECK(fabsf(boat_water_query(water, crest, 1.25).height) < .001f);
    trial[4] = "C";
    CHECK(wake_launch_parse(&options, 5, trial) == WAKE_LAUNCH_SESSION);
    water = session_water(&options);
    CHECK(water.crossing[0].amplitude && water.crossing[1].amplitude);
    float terms[12];
    boat_water_wave_uniforms(water, 3.25, terms);
    float height = 0;
    for (int i = 0; i < 12; i += 4)
        height += terms[i + 2] * sinf(-crest.x * terms[i] + crest.y * terms[i + 1] - terms[i + 3]);
    CHECK(fabsf(boat_water_query(water, crest, 3.25).height - height) < .001f);
    trial[4] = "D";
    CHECK(wake_launch_parse(&options, 5, trial) == WAKE_LAUNCH_SESSION);
    water = session_water(&options);
    CHECK(water.swell_scale == 1 && boat_water_displaced(water));
    trial[4] = "C";
    char *turn[] = { "game", "--world", "lofoten", "--wave-trial", "C", "--trial-capsize",
        "--trial-turn", "starboard", "--demo", "--trial-boat", "plan-b" };
    CHECK(wake_launch_parse(&options, 9, turn) == WAKE_LAUNCH_SESSION);
    CHECK(options.trial.capsize && options.trial.turn == 1);
    CHECK(wake_launch_parse(&options, 11, turn) == WAKE_LAUNCH_ERROR);
    CHECK(wake_launch_parse(&options, 8, turn) == WAKE_LAUNCH_ERROR);
    turn[7] = "port";
    CHECK(wake_launch_parse(&options, 9, turn) == WAKE_LAUNCH_SESSION && options.trial.turn == -1);
    turn[7] = "wrong";
    CHECK(wake_launch_parse(&options, 9, turn) == WAKE_LAUNCH_ERROR);
    trial[2] = "made/other";
    CHECK(wake_launch_parse(&options, 5, trial) == WAKE_LAUNCH_ERROR);
    trial[2] = "lofoten";
    trial[3] = "--trial-boat";
    trial[4] = "dinghy";
    CHECK(wake_launch_parse(&options, 5, trial) == WAKE_LAUNCH_ERROR);
    CHECK(wake_launch_parse(&options, 3, trial) == WAKE_LAUNCH_SESSION);
    CHECK(!options.trial.sea && !options.camera_settings.dinghy && !options.start_set
        && !boat_water_displaced(session_water(&options)));

    char *trace[] = { "game", "--world", "lofoten", "--harbour-trace", "10" };
    CHECK(wake_launch_parse(&options, 5, trace) == WAKE_LAUNCH_TRACE);
    CHECK(options.world_id == trace[2] && !options.clock_set && !options.catalog);
    return 0;
}

// Drive the trial script on the actual water and hull without rendering a frame per tick.
static int wave_turns(void)
{
    WakeWorld world = { .id = "lofoten", .title = "HALVFEM", .offered = true };
    CHECK(wake_world_enter(&world, "assets/worlds/lofoten/world.pack", NULL, session_failure,
        sizeof(session_failure)));
    const BoatMap *map = &wake_world()->resources.map;
    BoatCoast coast;
    CHECK(boat_coast_init(&coast, map));
    BoatWater waterD = wake_wave_water((WakeWaveTrial) { .sea = 'D', .scale = 1, .coast = &coast });
    CHECK(waterD.coast == &coast);
    CHECK(boat_coast_sample(&coast, (BoatVec2) { 5170, -1850 }).gain == 1);
    BoatCoastSample near = boat_coast_sample(&coast, (BoatVec2) { 4862, -1482 });
    CHECK(near.gain > 0 && near.gain < .4f && near.advance > 0);
    CHECK(boat_coast_sample(&coast, (BoatVec2) { -11, -138 }).gain < .4f);
    const BoatVec3 *v = map->description->mesh->vertices;
    size_t tested = 0;
    for (size_t i = 0; i < map->shore_count; i++) {
        BoatVec3 a = v[map->shore[i].a], b = v[map->shore[i].b];
        BoatVec2 at = { -.5f * (a.x + b.x), .5f * (a.z + b.z) };
        if (boat_ocean_clearance(map->description->ocean, at, NULL) < 0)
            continue;
        CHECK(boat_coast_sample(&coast, at).gain == 0);
        ++tested;
    }
    CHECK(tested > 1000);
    // Compare the phase-warped slope against a height difference between grid lines.
    BoatVec2 at = { 4861.5f, -1482.5f };
    BoatWaterSample q = boat_water_query(waterD, at, 3);
    float dx = (boat_water_query(waterD, (BoatVec2) { at.x + .125f, at.y }, 3).height
                   - boat_water_query(waterD, (BoatVec2) { at.x - .125f, at.y }, 3).height)
        / .25f;
    CHECK(fabsf(dx + q.normal.x / q.normal.y) < .003f);
    // An active object wake next to a Lofoten shore or quay cannot dip below y = 0 at the edge,
    // while sheltered bay water well off the shore retains its wake.
    BoatWakeObjects shore_wakes;
    CHECK(boat_wake_objects_init(&shore_wakes, 1920, 1.2f));
    BoatVec2 edge_mid = { 0 };
    bool found_edge = false;
    for (size_t i = 0; i < map->shore_count && !found_edge; i++) {
        BoatVec3 a = v[map->shore[i].a], b = v[map->shore[i].b];
        BoatVec2 m = { -.5f * (a.x + b.x), .5f * (a.z + b.z) };
        if (boat_ocean_clearance(map->description->ocean, m, NULL) >= 0) {
            edge_mid = m;
            found_edge = true;
        }
    }
    CHECK(found_edge);
    shore_wakes.tick = 180;
    shore_wakes.objects[0] = (BoatWakeObject) { .position = { edge_mid.x, edge_mid.y + 4 },
        .direction = { 1, 0 },
        .length = 12,
        .amplitude = 1.2f,
        .inverse_speed = .1f,
        .born = 60 };
    BoatWater wake_only = { .objects = &shore_wakes };
    BoatWater wake_coast = { .objects = &shore_wakes, .coast = &coast };
    CHECK(fabsf(boat_water_query(wake_only, edge_mid, 1.5).height) > .01f);
    CHECK(boat_water_query(wake_coast, edge_mid, 1.5).height == 0);
    // Sheltered open bay (-11, -138 has gain < 0.4, > 21 m from shore) keeps its wake.
    BoatVec2 bay = { -11, -138 };
    shore_wakes.objects[0].position = (BoatVec2) { bay.x, bay.y + 4 };
    float bay_raw = boat_water_query(wake_only, bay, 1.5).height;
    float bay_coastal = boat_water_query(wake_coast, bay, 1.5).height;
    CHECK(fabsf(bay_raw) > .01f && fabsf(bay_coastal - bay_raw) < 1e-5f);
    boat_coast_destroy(&coast);

    static WakeLocal local;
    static BoatSession s;
    BoatWakeObjects wakes;
    CHECK(boat_wake_objects_init(&wakes, 1920, 1.2f));
    const struct {
        int heading, turn, seconds;
        float throttle;
        bool exposed, capsized;
        float min_roll, max_roll;
    } runs[] = {
        // Head sea. A fast turn onto the beam can roll the exposed dinghy.
        { -140, 1, 12, 1, true, true, 150, 180 },
        { -140, 1, 12, .4f, true, false, 30, 80 },
        { -140, 0, 12, 1, true, false, 0, 30 },
        { -140, 1, 12, 1, false, false, 0, 30 },
        // Beam sea. Hold course through the set, slow down, or turn into it.
        { -50, 0, 20, 1, true, true, 150, 180 },
        { -50, 0, 20, .4f, true, false, 60, 110 },
        { -50, -1, 12, 1, true, false, 0, 30 },
    };
    for (unsigned i = 0; i < sizeof(runs) / sizeof(*runs); ++i) {
        WakeLaunchOptions options = { .trial = { .sea = 'C',
                                          .scale = 1.5f,
                                          .turn = runs[i].turn,
                                          .throttle = runs[i].throttle,
                                          .capsize = runs[i].exposed } };
        BoatWater water = wake_wave_water(options.trial);
        water.objects = &wakes;
        boat_session_init(&s, &wake_world()->resources, water);
        WakeVillageBoat village;
        wake_wave_boat(&village, &s, options.trial);
        s.boat.position = (BoatVec2) { 5170, -1850 };
        s.boat.heading = runs[i].heading * BOAT_DEG2RAD;
        WakeWaveLog log;
        wake_wave_begin(&log, &local, &options, &s);
        for (uint64_t tick = 1; tick <= (uint64_t)runs[i].seconds * BOAT_TICK_HZ; tick++) {
            BoatInput input = local.script->command(local.script->context, &s.boat, tick);
            boat_session_set_tick(&s, tick);
            boat_step_handling(&s.boat, &s.world, boat_session_time(&s), input, s.handling);
            local.traced(local.traced_context, &s, NULL);
        }
        CHECK((s.boat.motion_state == BOAT_CAPSIZED) == runs[i].capsized);
        CHECK(log.peak_roll >= runs[i].min_roll && log.peak_roll <= runs[i].max_roll);
        if (runs[i].capsized)
            CHECK(s.boat.throttle == 0 && s.boat.engine_response == 0);
        else if (runs[i].turn && runs[i].throttle < 1)
            CHECK(!log.recovering);
    }
    CHECK(wake_world_leave());
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--wave-turns"))
        return wave_turns();
    if (argc == 2 && !strcmp(argv[1], "--options"))
        return launch_options();
    session_no_audio = true;
    if (argc != 2 || launches(argv[1]))
        return 1;
    printf("wake_world_title=ok\n");
    return 0;
}
