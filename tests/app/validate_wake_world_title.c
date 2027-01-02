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

// Use the title's START path all the way through the map check and local simulation.
// The active hull fits alongside the quay even when a free launch's 2.5 m circle would not.
static int moored_launches(const char *directory)
{
    char path[1100];
    CHECK(boat_file_make_directories(directory));
    CHECK(boat_world_file(directory, "lofoten", false, BOAT_MADE_FAVOURS, path, sizeof(path)));
    CHECK(boat_file_remove_save(path));
    snprintf(shot, sizeof(shot), "%s/moored.png", directory);
    BoatTitleSettings settings;
    boat_title_defaults(&settings);
    settings.data_dir = directory;
    settings.worlds = registry();
    CHECK(boat_title_select_world(&settings, "lofoten"));
    CHECK(!start(&settings, NULL, NULL));

    // The title reuses these hosts between launches. Save a landing in Saltvika's circle.
    WakePlay play = bind_play(&(WakeLaunchOptions) { 0 }, NULL, NULL);
    BoatCalls *calls = play.calls;
    CHECK(calls->rescue && !calls->anchored && calls->quay_count);
    const char *boats[] = { "", "fishing", "plan_b" };
    for (unsigned i = 0; i < sizeof(boats) / sizeof(*boats); ++i) {
        calls->anchored = true;
        calls->anchor = calls->circles[0].position;
        // The script keeps the loan in its own state and reissues boat.take on world.opened.
        if (boats[i][0]) {
            char source[256];
            snprintf(source, sizeof(source),
                "return { init = function() return {}, {} end, "
                "update = function(c, s) s.boat = '%s' return s, {} end }",
                boats[i]);
            BoatPluginDiagnostic d = { 0 };
            CHECK(boat_plugin_objective_step(&calls->objective, source, strlen(source),
                      BOAT_PLUGIN_OBJECTIVE_UPDATE, calls->objective.tick + 12, NULL, 0, NULL, &d)
                == BOAT_PLUGIN_OK);
        }
        ++calls->changes;
        boat_calls_keep(play.calls_save, calls);
        CHECK(!play.calls_save->failed && !start(&settings, NULL, NULL));
        CHECK(calls->returned && boat_calls_moored(calls) && calls->anchor_place == 0);
        const BoatCargoWorkboat *shown = wake_village_boat_shown(play.village_boat);
        CHECK(shown && !strcmp(shown->id, boats[i]));
    }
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

    char *story[] = { "game", "--world", "lofoten", "--start", "5170,-1850,-70" };
    CHECK(wake_launch_parse(&options, 5, story) == WAKE_LAUNCH_SESSION);
    BoatCoast coast = { 0 };
    options.story_coast = &coast;
    CHECK(!options.trial.sea && session_water(&options).swell_scale == 1
        && session_water(&options).coast == &coast);
    WakeVillageBoat hull;
    static BoatSession session;
    session.handling = &boat_handling_speedboat;
    WakePlay play = { .options = &options, .village_boat = &hull };
    wake_village_boat_open_dinghy(&hull, &session);
    const BoatCamera own = options.camera_default;
    CHECK(!own.close && own.distance == options.location->camera_distance);
    adjust_boat_camera(&play);
    CHECK(options.camera_default.close && options.camera_settings.close
        && options.camera_settings.distance == BOAT_DINGHY_DISTANCE);
    // PLAN B's view, from as much farther off as the player had the last one.
    options.camera_settings.distance += 3;
    hull.lent = true;
    hull.boat.visual.length = 9.4f;
    hull.boat.handling.thrust = 5.5f;
    adjust_boat_camera(&play);
    const float plan_b = options.camera_default.distance;
    CHECK(options.camera_settings.close && plan_b > BOAT_DINGHY_DISTANCE && plan_b < own.distance
        && fabsf(options.camera_settings.distance - plan_b - 3) < 1e-4f);
    options.camera_settings.fixed_fov = true;
    hull.lent = false;
    options.camera_height_set = true;
    options.camera_settings.height = 9;
    adjust_boat_camera(&play);
    CHECK(options.camera_default.close && options.camera_settings.fixed_fov
        && options.camera_default.height == BOAT_DINGHY_HEIGHT
        && options.camera_settings.height == 9);
    // A player whose own boat is not the dinghy gets the usual view back.
    hull.own.hull = NULL;
    adjust_boat_camera(&play);
    CHECK(!options.camera_settings.close && options.camera_default.distance == own.distance);

    char *trial[] = { "game", "--world", "lofoten", "--wave-trial", "A" };
    CHECK(wake_launch_parse(&options, 5, trial) == WAKE_LAUNCH_SESSION);
    CHECK(options.trial.throttle == 1 && !options.trial.plan_b && options.start_set);
    CHECK(options.camera_settings.close && options.camera_settings.distance == BOAT_DINGHY_DISTANCE
        && options.camera_settings.height == BOAT_DINGHY_HEIGHT);
    char *custom[] = { "game", "--world", "lofoten", "--wave-trial", "D", "--camera-distance", "14",
        "--camera-height", "6" };
    WakeLaunchOptions camera;
    CHECK(wake_launch_parse(&camera, 9, custom) == WAKE_LAUNCH_SESSION);
    CHECK(camera.camera_settings.close && camera.camera_settings.distance == 14
        && camera.camera_settings.height == 6
        && camera.camera_default.distance == BOAT_DINGHY_DISTANCE);
    BoatWater water = session_water(&options);
    CHECK(water.storm.height == 1.6f && water.storm.centre.x == options.start.x
        && water.storm.centre.y == options.start.y);
    char *swell[] = { "game", "--trial-boat", "plan-b", "--wave-trial", "B", "--world", "lofoten",
        "--start", "5170,-1850,-50", "--trial-throttle", "0.4", "--demo", "--trial-scale", "1.5" };
    CHECK(wake_launch_parse(&options, 14, swell) == WAKE_LAUNCH_SESSION);
    CHECK(!options.camera_settings.close);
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
    CHECK(water.swell_scale == 1 && boat_water_displaced(water) && !options.trial.wind_set
        && !options.trial.wind_shift_set);
    char *wind_ok[] = { "game", "--world", "lofoten", "--wave-trial", "D", "--trial-wind", "180",
        "--trial-wind-shift", "270,2,20" };
    CHECK(wake_launch_parse(&options, 7, wind_ok) == WAKE_LAUNCH_SESSION);
    CHECK(
        options.trial.wind_set && options.trial.wind_deg == 180.f && !options.trial.wind_shift_set);
    water = session_water(&options);
    BoatVec2 wd = boat_water_swell_wind(&water, 0, NULL);
    CHECK(fabsf(wd.x) < 1e-4f && fabsf(wd.y - 1.f) < 1e-4f);
    CHECK(wake_launch_parse(&options, 9, wind_ok) == WAKE_LAUNCH_SESSION);
    CHECK(options.trial.wind_set && options.trial.wind_shift_set
        && options.trial.wind_to_deg == 270.f && options.trial.wind_shift_start == 2.f
        && options.trial.wind_shift_duration == 20.f);
    water = session_water(&options);
    BoatVec2 wd_end = boat_water_swell_wind(&water, 25.0, NULL);
    CHECK(fabsf(wd_end.x + 1.f) < 1e-4f && fabsf(wd_end.y) < 1e-4f);
    // Wind options require --wave-trial D and valid ranges.
    wind_ok[4] = "C";
    CHECK(wake_launch_parse(&options, 7, wind_ok) == WAKE_LAUNCH_ERROR);
    wind_ok[4] = "D";
    wind_ok[6] = "400";
    CHECK(wake_launch_parse(&options, 7, wind_ok) == WAKE_LAUNCH_ERROR);
    wind_ok[6] = "180";
    wind_ok[8] = "270,2,0";
    CHECK(wake_launch_parse(&options, 9, wind_ok) == WAKE_LAUNCH_ERROR);
    wind_ok[8] = "270,2,20,extra";
    CHECK(wake_launch_parse(&options, 9, wind_ok) == WAKE_LAUNCH_ERROR);
    char *wind_alone[] = { "game", "--world", "lofoten", "--trial-wind", "90" };
    CHECK(wake_launch_parse(&options, 5, wind_alone) == WAKE_LAUNCH_ERROR);
    trial[4] = "C";
    char *pilot[] = { "game", "--world", "lofoten", "--pilot-trial", "plan-b", "--pilot-go",
        "KIRKEVIK", "--pilot-cut" };
    CHECK(wake_launch_parse(&options, 8, pilot) == WAKE_LAUNCH_SESSION);
    CHECK(!strcmp(options.pilot.boat, "plan_b") && !strcmp(options.pilot.go, "KIRKEVIK")
        && options.pilot.cut);
    pilot[4] = "plan-a";
    CHECK(wake_launch_parse(&options, 7, pilot) == WAKE_LAUNCH_SESSION);
    CHECK(!strcmp(options.pilot.boat, "plan_a"));
    pilot[2] = "archipelago"; // Only HALVFEM has the two villages.
    CHECK(wake_launch_parse(&options, 7, pilot) != WAKE_LAUNCH_SESSION);
    char *no_pilot[] = { "game", "--world", "lofoten", "--pilot-go", "KIRKEVIK" };
    CHECK(wake_launch_parse(&options, 5, no_pilot) != WAKE_LAUNCH_SESSION);
    char *feel[] = { "game", "--world", "lofoten", "--boat-feel", "sharp" };
    CHECK(wake_launch_parse(&options, 5, feel) == WAKE_LAUNCH_SESSION && options.boat_feel == 1);
    feel[4] = "blunt";
    CHECK(wake_launch_parse(&options, 5, feel) == WAKE_LAUNCH_ERROR);
    feel[4] = "fast", feel[2] = "archipelago"; // Only HALVFEM lends these boats.
    CHECK(wake_launch_parse(&options, 5, feel) == WAKE_LAUNCH_ERROR);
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
    CHECK(!options.trial.sea && !options.camera_settings.close && !options.start_set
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
    // The opening run to Båtvik bends around the island. A clear upwind ray
    // through the narrows used to give these three points full offshore swell.
    const BoatVec2 sound[] = { { 24, 140 }, { -120, 320 }, { -185, 330 } };
    for (size_t i = 0; i < sizeof(sound) / sizeof(sound[0]); ++i) {
        BoatCoastSample channel = boat_coast_sample(&coast, sound[i]);
        CHECK(channel.gain > .1f && channel.gain < .3f && channel.exposure < .3f);
    }
    BoatCoastSample near = boat_coast_sample(&coast, (BoatVec2) { 4862, -1482 });
    CHECK(near.gain > 0 && near.gain < .4f && near.advance > 0 && near.exposure < .25f);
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

    // Exposed rocky headland vs sheltered lee bank: breaking/surf foam and rock splash.
    float swell_params[BOAT_SWELL_COUNT * 4];
    boat_water_swell_uniforms(1.f, 0, swell_params);
    BoatVec2 swell_dir = boat_vec2_norm((BoatVec2) { -swell_params[0], swell_params[1] });
    BoatVec2 exposed_mid = { 0 }, exposed_normal = { 0 }, exposed_boat = { 0 };
    bool found_exposed = false;
    for (size_t i = 0; i < map->shore_count && !found_exposed; i++) {
        BoatVec3 va = v[map->shore[i].a], vb = v[map->shore[i].b];
        BoatVec2 a = { -va.x, va.z }, b = { -vb.x, vb.z };
        BoatVec2 m = boat_vec2_scale(boat_vec2_add(a, b), .5f);
        if (boat_ocean_clearance(map->description->ocean, m, NULL) < 120)
            continue;
        BoatVec2 t = boat_vec2_sub(b, a);
        float len = boat_vec2_len(t);
        if (len < 3.f)
            continue;
        BoatVec2 n = { -t.y / len, t.x / len };
        if (!boat_map_physical_water(map, boat_vec2_add(m, boat_vec2_scale(n, 2.f)), 0))
            n = boat_vec2_scale(n, -1.f);
        if (!boat_map_physical_water(map, boat_vec2_add(m, boat_vec2_scale(n, 2.f)), 0))
            continue;
        if (-boat_vec2_dot(n, swell_dir) < .75f)
            continue;
        BoatCoastSample cs = boat_coast_sample(&coast, boat_vec2_add(m, boat_vec2_scale(n, 3.f)));
        BoatVec2 view_pos = boat_vec2_add(m, boat_vec2_scale(n, 36.f));
        if (cs.exposure > .85f && boat_map_water(map, view_pos, 10.f)) {
            exposed_mid = m;
            exposed_normal = n;
            exposed_boat = view_pos;
            found_exposed = true;
        }
    }
    CHECK(found_exposed);
    float exposed_shore_foam = 0, exposed_shoal_foam = 0, lee_foam = 0;
    BoatVec2 exposed_shore_pt = boat_vec2_add(exposed_mid, boat_vec2_scale(exposed_normal, 2.f));
    BoatVec2 exposed_shoal_pt = boat_vec2_add(exposed_mid, boat_vec2_scale(exposed_normal, 14.f));
    for (int step = 0; step < 36; ++step) {
        double t = 2.0 + step * .25;
        exposed_shore_foam
            = fmaxf(exposed_shore_foam, boat_water_query(waterD, exposed_shore_pt, t).crest_foam);
        exposed_shoal_foam
            = fmaxf(exposed_shoal_foam, boat_water_query(waterD, exposed_shoal_pt, t).crest_foam);
        lee_foam
            = fmaxf(lee_foam, boat_water_query(waterD, (BoatVec2) { 4862, -1482 }, t).crest_foam);
    }
    CHECK(exposed_shore_foam > .45f && exposed_shoal_foam > .25f && lee_foam < .02f);
    // Open-water Lofoten point matches uncoasted swell identically; exposed headland shoaling
    // band has active reflection with matching analytic spatial/time derivatives.
    BoatWater waterD_open = waterD;
    waterD_open.coast = NULL;
    BoatWaterSample open_c = boat_water_query(waterD, (BoatVec2) { 5170, -1850 }, 4.25);
    BoatWaterSample open_raw = boat_water_query(waterD_open, (BoatVec2) { 5170, -1850 }, 4.25);
    CHECK(fabsf(open_c.height - open_raw.height) < 1e-6f
        && fabsf(open_c.velocity.y - open_raw.velocity.y) < 1e-6f
        && boat_vec3_equals(open_c.normal, open_raw.normal));
    BoatVec2 refl_pt = boat_vec2_add(exposed_mid, boat_vec2_scale(exposed_normal, 26.f));
    // Snap to the centre of a 4 m coast cell so central finite differences stay inside one cell.
    float gx = floorf((-refl_pt.x - coast.origin.x) / 4.f) + .5f;
    float gz = floorf((refl_pt.y - coast.origin.y) / 4.f) + .5f;
    refl_pt = (BoatVec2) { -(coast.origin.x + gx * 4.f), coast.origin.y + gz * 4.f };
    BoatCoastSample rcs = boat_coast_sample(&coast, refl_pt);
    CHECK(rcs.gain > .25f && rcs.advance > .5f);
    BoatWaterSample rq = boat_water_query(waterD, refl_pt, 4.25);
    float rfd = .05f, rdt = .01f;
    float rdx
        = (boat_water_query(waterD, (BoatVec2) { refl_pt.x + rfd, refl_pt.y }, 4.25).height
              - boat_water_query(waterD, (BoatVec2) { refl_pt.x - rfd, refl_pt.y }, 4.25).height)
        / (2 * rfd);
    float rdz
        = (boat_water_query(waterD, (BoatVec2) { refl_pt.x, refl_pt.y + rfd }, 4.25).height
              - boat_water_query(waterD, (BoatVec2) { refl_pt.x, refl_pt.y - rfd }, 4.25).height)
        / (2 * rfd);
    float rvy = (boat_water_query(waterD, refl_pt, 4.25 + rdt).height
                    - boat_water_query(waterD, refl_pt, 4.25 - rdt).height)
        / (2 * rdt);
    CHECK(fabsf(rq.normal.x / rq.normal.y + rdx) < .003f
        && fabsf(rq.normal.z / rq.normal.y + rdz) < .003f && fabsf(rq.velocity.y - rvy) < .003f);

    // Rock splash particles: active and deterministic on exposed banks, zero in Badehus lee
    // or when Trial D swell / coast is disabled, and never starving boat spray slots.
    BoatWorld worldD;
    boat_world_init(&worldD, &wake_world()->resources, waterD);
    Boat probe_boat = { .position = exposed_boat, .heading = 0 };
    BoatPresentation pres_a, pres_b;
    boat_presentation_reset(&pres_a);
    boat_presentation_reset(&pres_b);
    for (int i = 0; i < BOAT_WATER_PARTICLES; ++i)
        pres_a.water[i] = (BoatWaterParticle) { .position = exposed_boat,
            .height = 50.f,
            .lift = 40.f,
            .lifetime = 10.f,
            .size = .3f,
            .spray = true };
    pres_b = pres_a;
    int peak_splash = 0;
    float max_splash_h = 0;
    for (int tick = 1; tick <= 600; ++tick) {
        double now = boat_tick_seconds((uint64_t)tick);
        boat_presentation_step(&pres_a, &probe_boat, NULL, &worldD, now);
        boat_presentation_step(&pres_b, &probe_boat, NULL, &worldD, now);
        int live = 0;
        for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i)
            if (pres_a.coast_splash[i].lifetime > 0) {
                ++live;
                CHECK(pres_a.coast_splash[i].spray);
                max_splash_h = fmaxf(max_splash_h, pres_a.coast_splash[i].height);
            }
        if (live > peak_splash)
            peak_splash = live;
    }
    CHECK(peak_splash >= 6 && max_splash_h > .8f);
    CHECK(memcmp(pres_a.coast_splash, pres_b.coast_splash, sizeof(pres_a.coast_splash)) == 0);
    // Boat spray array was not touched by rock splash emission.
    int boat_water_live = 0;
    for (int i = 0; i < BOAT_WATER_PARTICLES; ++i)
        if (pres_a.water[i].lifetime > 0)
            ++boat_water_live;
    CHECK(boat_water_live == BOAT_WATER_PARTICLES);
    // Sheltered Badehus lee, sheltered Saltvik bay, swell_scale == 0, and coast == NULL stay dry.
    BoatVec2 dry_spots[] = { { 4862, -1482 }, { -11, -138 } };
    for (unsigned s_i = 0; s_i < 2; ++s_i) {
        Boat dry_boat = { .position = dry_spots[s_i] };
        BoatPresentation dry_pres;
        boat_presentation_reset(&dry_pres);
        for (int tick = 1; tick <= 600; ++tick) {
            boat_presentation_step(
                &dry_pres, &dry_boat, NULL, &worldD, boat_tick_seconds((uint64_t)tick));
            for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i)
                CHECK(dry_pres.coast_splash[i].lifetime <= 0);
        }
    }
    BoatWorld world_no_swell = worldD;
    world_no_swell.water.swell_scale = 0;
    BoatWorld world_no_coast = worldD;
    world_no_coast.water.coast = NULL;
    BoatWorld *off_worlds[] = { &world_no_swell, &world_no_coast };
    for (unsigned w_i = 0; w_i < 2; ++w_i) {
        BoatPresentation off_pres;
        boat_presentation_reset(&off_pres);
        for (int tick = 1; tick <= 360; ++tick) {
            boat_presentation_step(
                &off_pres, &probe_boat, NULL, off_worlds[w_i], boat_tick_seconds((uint64_t)tick));
            for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i)
                CHECK(off_pres.coast_splash[i].lifetime <= 0);
        }
    }
    printf("coastal_surf=ok headland=(%.0f,%.0f) boat=(%.0f,%.0f) shore_foam=%.2f shoal_foam=%.2f "
           "lee_foam=%.3f splash_peak=%d splash_h=%.2f\n",
        exposed_mid.x, exposed_mid.y, exposed_boat.x, exposed_boat.y, exposed_shore_foam,
        exposed_shoal_foam, lee_foam, peak_splash, max_splash_h);

    // Generalized 360-degree upwind sweep across cardinal, diagonal, and opposite bearings:
    // every navigable shore midpoint keeps gain == 0, open water reaches full gain, and a
    // 180-degree reversal swaps the exposed headland into shelter and silences its rock splash.
    const BoatVec2 bearings[]
        = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 }, { .7f, .7f }, { -.27f, .32f } };
    BoatCoast coast_opp = { 0 };
    for (unsigned bi = 0; bi < 6; ++bi) {
        BoatCoast bc = { 0 };
        CHECK(boat_coast_init_wind(&bc, map, bearings[bi].x, bearings[bi].y));
        for (size_t i = 0; i < sizeof(sound) / sizeof(sound[0]); ++i)
            CHECK(boat_coast_sample(&bc, sound[i]).gain < .3f);
        size_t zero_shores = 0;
        for (size_t i = 0; i < map->shore_count; i++) {
            BoatVec3 a = v[map->shore[i].a], b = v[map->shore[i].b];
            BoatVec2 p = { -.5f * (a.x + b.x), .5f * (a.z + b.z) };
            if (boat_ocean_clearance(map->description->ocean, p, NULL) < 0)
                continue;
            CHECK(boat_coast_sample(&bc, p).gain == 0);
            ++zero_shores;
        }
        CHECK(zero_shores > 1000);
        // Far upwind open-ocean perimeter reaches full gain == 1.
        BoatVec2 open_pt = { -bc.origin.x - 20.f, bc.origin.y + 20.f };
        BoatVec2 open_far
            = { -(bc.origin.x + (bc.width - 5) * 4.f), bc.origin.y + (bc.height - 5) * 4.f };
        CHECK(boat_coast_sample(&bc, open_pt).gain == 1
            || boat_coast_sample(&bc, open_far).gain == 1);
        if (bi == 5)
            coast_opp = bc;
        else
            boat_coast_destroy(&bc);
    }
    BoatVec2 head_probe = boat_vec2_add(exposed_mid, boat_vec2_scale(exposed_normal, 3.f));
    BoatCoastSample head_before = boat_coast_sample(&coast, head_probe);
    BoatCoastSample head_after = boat_coast_sample(&coast_opp, head_probe);
    BoatCoastSample head_mid = boat_coast_sample_blend(&coast, &coast_opp, .5f, head_probe);
    CHECK(head_before.exposure > .85f && head_after.exposure < .25f
        && head_mid.exposure > head_after.exposure && head_mid.exposure < head_before.exposure);
    // Rock splash and shore surf at the formerly windward headland shut off once the wind
    // shifts 180 degrees to leeward.
    BoatWater water_shift = { .swell_scale = 1.f, .coast = &coast, .coast_next = &coast_opp };
    boat_water_set_swell_wind_shift(
        &water_shift, (BoatVec2) { .27f, -.32f }, (BoatVec2) { -.27f, .32f }, 4.0, 2.0f, 0);
    float pre_surf = 0, post_surf = 0;
    for (int step = 0; step < 16; ++step) {
        pre_surf = fmaxf(
            pre_surf, boat_water_query(water_shift, exposed_shore_pt, 0.5 + step * .2).crest_foam);
        post_surf = fmaxf(
            post_surf, boat_water_query(water_shift, exposed_shore_pt, 7.0 + step * .2).crest_foam);
    }
    CHECK(pre_surf > .45f && post_surf < .02f);
    BoatWorld world_shift;
    boat_world_init(&world_shift, &wake_world()->resources, water_shift);
    BoatPresentation shift_pres;
    boat_presentation_reset(&shift_pres);
    int pre_near = 0, post_near = 0;
    for (int tick = 1; tick <= 1200; ++tick) {
        double now = boat_tick_seconds((uint64_t)tick);
        boat_presentation_step(&shift_pres, &probe_boat, NULL, &world_shift, now);
        int near_live = 0;
        for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i)
            if (shift_pres.coast_splash[i].lifetime > 0
                && boat_vec2_dist(shift_pres.coast_splash[i].position, exposed_mid) < 25.f)
                ++near_live;
        if (now < 3.8 && near_live > pre_near)
            pre_near = near_live;
        if (now > 8.5 && near_live > post_near)
            post_near = near_live;
    }
    CHECK(pre_near >= 1 && post_near == 0);
    boat_coast_destroy(&coast_opp);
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
    // A foaming lip about 39 m from the dinghy at t=10 travels onto its
    // port beam at t=13.25. Turning two seconds after the cue still saves it.
    BoatWaterSample cue = boat_water_query(waterD, (BoatVec2) { 5100.1f, -1840.8f }, 10);
    CHECK(cue.breaking_lip > .1f && cue.crest_foam > .8f);
    for (int dodge = 0; dodge <= 1; ++dodge) {
        WakeLaunchOptions options
            = { .trial = { .sea = 'D', .scale = 1, .coast = &coast, .throttle = 1 } };
        waterD.objects = &wakes;
        boat_session_init(&s, &wake_world()->resources, waterD);
        WakeVillageBoat village;
        wake_wave_boat(&village, &s, options.trial);
        s.boat.position = (BoatVec2) { 5170, -1850 };
        s.boat.heading = -70 * BOAT_DEG2RAD;
        WakeWaveLog log;
        wake_wave_begin(&log, &local, &options, &s);
        for (uint64_t tick = 1; tick <= 20 * BOAT_TICK_HZ; ++tick) {
            BoatInput input = local.script->command(local.script->context, &s.boat, tick);
            if (dodge && tick > 12 * BOAT_TICK_HZ && tick <= 15 * BOAT_TICK_HZ)
                input.steering_rate = -1;
            boat_session_set_tick(&s, tick);
            boat_step_handling(&s.boat, &s.world, boat_session_time(&s), input, s.handling);
            local.traced(local.traced_context, &s, NULL);
            if (tick == 12 * BOAT_TICK_HZ)
                CHECK(log.peak_roll < 30);
            if (!dodge && tick == 13 * BOAT_TICK_HZ + BOAT_TICK_HZ / 4)
                CHECK(boat_water_query(waterD, s.boat.position, 13.25).breaking_lip > .5f);
        }
        CHECK((s.boat.motion_state == BOAT_CAPSIZED) == !dodge);
        CHECK(dodge ? log.peak_roll < 45 : log.peak_roll > 150);
    }
    boat_coast_destroy(&coast);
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
    if (argc == 3 && !strcmp(argv[1], "--moored"))
        return moored_launches(argv[2]);
    if (argc != 2 || launches(argv[1]))
        return 1;
    printf("wake_world_title=ok\n");
    return 0;
}
