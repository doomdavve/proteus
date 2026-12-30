// The boat a village lets the player have, in a running session: when it may be changed, that both
// endpoints of the local authority follow, and what the bundled boats can do.
#include "audio/boat_audio.h"
#include "core/boat_math.h"
#include "core/boat_quay.h"
#include "plugins/boat_plugin_catalog.h"
#include "scenery/boat_world_pack.h"
#include "support/boat_test_cases.h"
#include "support/boat_test_world.h"
#include "wake_velocity/wake_velocity_local.h"
#include "wake_velocity/wake_village_boat.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static BoatPluginRevision revision;
static BoatCalls calls;
static BoatSession session;
static ObjectStudy objects;
static WakeLocal local;
static WakeVillageBoat village;
static double now;

static void want(const char *id) { snprintf(calls.objective.boat, BOAT_PLUGIN_TEXT, "%s", id); }

static bool drive(double seconds, float throttle)
{
    for (int i = 0; i < (int)(seconds * 60); ++i) {
        double accumulator = 2 * BOAT_TICK_SECONDS;
        now += 1. / 60;
        if (!wake_local_frame(&local, &session, &objects, &accumulator, (BoatInput) { 0 }, throttle,
                0, now, NULL))
            return false;
    }
    return true;
}

static int prepare(const BoatWorldResources *resources)
{
    const BoatWater water = boat_world_test_water(resources->definition, false, false, false);
    BoatPluginDiagnostic d = { 0 };
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    CHECK(revision.free.boat_count == 2);
    CHECK(
        boat_calls_start(&calls, &revision, boat_generated_world(resources->definition->map), &d));
    boat_session_init(&session, resources, water);
    object_study_reset(
        &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
    now = 100;
    return 0;
}

static int change(void)
{
    const BoatWorldResources *resources = test_world(BOAT_LOCATION_ARCHIPELAGO);
    CHECK(prepare(resources) == 0);
    const Boat start = session.boat;
    CHECK(session.handling->thrust == boat_handling_speedboat.thrust);
    wake_village_boat_open(&village, &session);
    CHECK(!wake_village_boat_update(&village, &calls, &session)); // Nothing asked.
    CHECK(!wake_village_boat_shown(&village));
    CHECK(wake_local_open(&local, &session, &objects, test_worlds, now));
    CHECK(drive(1, 0));

    // Under way, among the rocks, or a boat that nobody has: no, and the package hears of it.
    const int64_t told = calls.sequence;
    session.boat.velocity = (BoatVec2) { 0, 4 };
    want("plan_b");
    CHECK(!wake_village_boat_update(&village, &calls, &session));
    CHECK(calls.revision && calls.sequence == told + 1 && !calls.objective.boat[0]);
    session.boat = start;
    want("submarine");
    CHECK(!wake_village_boat_update(&village, &calls, &session) && calls.sequence == told + 2);
    const BoatCargoWorkboat big = boat_cargo_workboat_from(&revision.free.boats[0]);
    const BoatHandling handling = boat_cargo_handling(&big);
    bool tight = false; // Somewhere there is room for the own boat and not for the bigger one.
    for (int i = 0; i < 4000 && !tight; ++i) {
        session.boat.position = (BoatVec2) { start.position.x + (float)(i % 50) * 8 - 200,
            start.position.y + (float)(i / 50) * 8 - 320 };
        tight = boat_hull_clear(&session.boat, &session.world, 0)
            && !boat_handling_clear(&session.boat, &session.world, &handling, 0);
    }
    CHECK(tight);
    const BoatVec2 narrow = session.boat.position;
    want("plan_b");
    CHECK(!wake_village_boat_update(&village, &calls, &session) && calls.sequence == told + 3);
    session.boat = start;

    want("plan_b");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(wake_village_boat_shown(&village) && calls.sequence == told + 3);
    CHECK(session.handling->thrust == handling.thrust && session.handling->hull->bow > 4);
    CHECK(wake_village_boat_camera(&village).x > 2);
    CHECK(!wake_village_boat_update(&village, &calls, &session));
    // The authority and the prediction both sail her: no correction to speak of.
    CHECK(drive(12, 1));
    const float knots = boat_vec2_len(session.boat.velocity) * 1.94384449f;
    const float error = local.local.client.prediction.stats.max_error;
    printf("plan_b: %.1f knots, largest correction %.4f m\n", knots, error);
    CHECK(knots > 21 && knots < 30 && error < .05f);

    // She is not left at speed.
    want("");
    CHECK(!wake_village_boat_update(&village, &calls, &session)); // Too fast to change back.
    CHECK(!strcmp(calls.objective.boat, "plan_b"));

    // She turns, and leans no more than a loaded deck should.
    const float heading = session.boat.heading;
    float lean = 0, turned = 0;
    for (int i = 0; i < 6 * 60; ++i) {
        double accumulator = 2 * BOAT_TICK_SECONDS;
        now += 1. / 60;
        CHECK(wake_local_frame(
            &local, &session, &objects, &accumulator, (BoatInput) { 0 }, .8f, .7f, now, NULL));
        lean = fmaxf(lean, fabsf(session.boat.roll));
        turned = fmaxf(turned, fabsf(remainderf(session.boat.heading - heading, 6.2831853f)));
    }
    printf(
        "plan_b: turned up to %.0f degrees in 6 s, leaning %.0f\n", turned * 57.3f, lean * 57.3f);
    CHECK(turned > 1.8f && lean < .35f);

    CHECK(drive(25, 0));
    // The turn ends at the shore, so change back where there was room.
    session.boat = start;
    want("");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(!wake_village_boat_shown(&village) && !session.handling->hull);
    CHECK(session.handling->thrust == boat_handling_speedboat.thrust);
    // A wreck before the first call uses the launch. Later, both endpoints resume at the quay.
    calls.rescue = true;
    boat_session_respawn(&session);
    boat_calls_return(&calls, &session.boat, &session.world, session.handling, 0);
    CHECK(!calls.returned && session.boat.position.x == start.position.x);
    CHECK(calls.place_count > 0);
    session.boat.position = calls.circles[0].position;
    session.boat.heading = .75f;
    for (int i = 0; i < 15; ++i)
        boat_calls_update(&calls, session.boat.position, 0, BOAT_WATERBORNE, NULL, .1);
    CHECK(calls.at >= 0);
    boat_calls_land(&calls, &session.boat, &session.world, session.handling, 0);
    CHECK(calls.anchored && calls.heading == .75f);
    boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 9, BOAT_WATERBORNE, NULL, .1);
    boat_calls_update(&calls, start.position, 0, BOAT_CAPSIZED, NULL, BOAT_CALLS_RESCUE_SECONDS);
    const int64_t seq = calls.sequence;
    boat_session_respawn(&session);
    boat_calls_return(
        &calls, &session.boat, &session.world, session.handling, boat_session_time(&session));
    CHECK(calls.returned && !calls.wreck && session.boat.heading == .75f);
    local.start_tick = session.tick;
    CHECK(wake_local_restart(&local, &session, &objects, now));
    CHECK(drive(1, 0) && session.tick == local.start_tick + BOAT_TICK_HZ);
    CHECK(boat_vec2_len(boat_vec2_sub(session.boat.position, calls.anchor)) < .1f);
    for (int i = 0; i < 15; ++i)
        boat_calls_update(&calls, session.boat.position, 0, BOAT_WATERBORNE, NULL, .1);
    CHECK(calls.sequence == seq && calls.at < 0);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    boat_calls_update(&calls, session.boat.position, 0, BOAT_WATERBORNE, NULL, .1);
    CHECK(calls.at >= 0 && calls.sequence == seq + 1);
    calls.anchor = (BoatVec2) { 1e5f, 1e5f };
    boat_session_respawn(&session);
    boat_calls_return(&calls, &session.boat, &session.world, session.handling, 0);
    CHECK(!calls.returned && session.boat.position.x == start.position.x);
    // Reload with both the landing and default spawn too narrow for the saved loan.
    // Even a pending party must not receive boat.refused on the way back in.
    BoatMapDescription map = *resources->definition->map;
    BoatGeneratedWorld generated = *boat_generated_world(resources->definition->map);
    generated.spawn = narrow;
    generated.map = &map;
    map.generated = &generated;
    BoatWorldDefinition definition = *resources->definition;
    definition.map = &map;
    session.world.definition = &definition;
    boat_session_respawn(&session);
    want("plan_b");
    const int64_t saved = calls.sequence;
    calls.anchor = narrow;
    calls.heading = session.boat.heading;
    wake_village_boat_resume(&village, &session, &calls);
    CHECK(boat_handling_clear(&session.boat, &session.world, &village.own, 0));
    CHECK(!boat_handling_clear(&session.boat, &session.world, session.handling, 0));
    boat_calls_return(&calls, &session.boat, &session.world, session.handling, 0);
    CHECK(!calls.returned && !wake_village_boat_update(&village, &calls, &session));
    CHECK(wake_village_boat_launch(&session, 0));
    CHECK(boat_handling_clear(&session.boat, &session.world, session.handling, 0));
    CHECK(calls.sequence == saved && !strcmp(calls.objective.boat, "plan_b") && village.lent);
    session.world.definition = resources->definition;
    calls.revision = NULL; // A package that has stopped changes nothing.
    want("plan_b");
    CHECK(!wake_village_boat_update(&village, &calls, &session));
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    return 0;
}

static int fishing(void)
{
    CHECK(prepare(test_world(BOAT_LOCATION_ARCHIPELAGO)) == 0);
    wake_village_boat_open_dinghy(&village, &session);
    CHECK(wake_village_boat_is_dinghy(&village));
    CHECK(wake_local_open(&local, &session, &objects, test_worlds, now));
    want("fishing");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(wake_village_boat_is_fishing(&village));
    CHECK(session.handling->hull->bow == 2.75f && !session.handling->open_rail);
    CHECK(wake_village_boat_camera(&village).x < 0);
    want("plan_b");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(!wake_village_boat_is_fishing(&village) && session.handling->hull->bow > 4);
    want("fishing");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    want("");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(wake_village_boat_is_dinghy(&village) && session.handling->open_rail);
    want("fishing");
    wake_village_boat_resume(&village, &session, &calls);
    CHECK(wake_village_boat_is_fishing(&village) && session.handling->hull->bow == 2.75f);
    CHECK(drive(15, 1));
    const float knots = boat_vec2_len(session.boat.velocity) * 1.94384449f;
    const float error = local.local.client.prediction.stats.max_error;
    printf("fishing: %.2f knots, largest correction %.4f m\n", knots, error);
    CHECK(knots > 15 && knots < 17 && error < .05f);
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    return 0;
}

static int mooring(void)
{
    static BoatWorldPack pack;
    static unsigned char saved[BOAT_CALLS_BYTES];
    CHECK(
        boat_world_pack_load(&pack, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    CHECK(prepare(&pack.resources) == 0);
    calls.rescue = true;
    boat_calls_begin(&calls);
    wake_village_boat_open_dinghy(&village, &session);

    // 1. All 12 inhabited Lofoten villages resolve a validated physical visitor quay clear for
    // dinghy (3.2x1.5), HALV FEM (5.5x2.1), and PLAN B (9.4x3.2) in both directions.
    const unsigned qcount = boat_calls_bind_world(&calls, &session.world);
    CHECK(qcount == 12);
    const BoatCargoWorkboat wb_fish = boat_cargo_workboat_from(&revision.free.boats[1]);
    const BoatCargoWorkboat wb_planb = boat_cargo_workboat_from(&revision.free.boats[0]);
    const BoatHandling h_fish = boat_cargo_handling(&wb_fish);
    const BoatHandling h_planb = boat_cargo_handling(&wb_planb);
    for (unsigned i = 0; i < calls.place_count; ++i) {
        const BoatVisitorQuay *q = boat_quay_for_place(calls.quays, calls.quay_count, (int)i);
        if (!calls.places[i].people) {
            CHECK(!q); // Uninhabited BADEHUS / NOTHUS keep no visitor quay.
            continue;
        }
        CHECK(q && q->valid);
        const BoatHandling *hulls[3] = { &village.own, &h_fish, &h_planb };
        for (int h = 0; h < 3; ++h) {
            BoatVec2 p0 = { 0 }, p1 = { 0 };
            float h0 = 0, h1 = 0;
            CHECK(boat_quay_berth_pose(q, &session.world, hulls[h], q->heading, 0, &p0, &h0));
            CHECK(boat_quay_berth_pose(q, &session.world, hulls[h],
                remainderf(q->heading + BOAT_PI, 2 * BOAT_PI), 0, &p1, &h1));
            CHECK(fabsf(remainderf(h1 - h0 - BOAT_PI, 2 * BOAT_PI)) < 0.05f);
        }
    }

    // 2. Initial Saltvika approach launch faces Saltvika's visitors' quay at a clear short
    // distance.
    const BoatVisitorQuay *sv = boat_quay_for_place(calls.quays, calls.quay_count, 0);
    CHECK(sv && !strcmp(calls.places[sv->place].name, "SALTVIKA"));
    BoatVec2 launch_pos = { 0 };
    float launch_hdg = 0;
    CHECK(boat_quay_approach_launch(
        sv, &session.world, session.handling, 0, &launch_pos, &launch_hdg));
    CHECK(boat_vec2_dist(launch_pos, sv->wall) > 15.0f
        && boat_vec2_dist(launch_pos, sv->wall) < 40.0f);
    session.boat.position = launch_pos;
    session.boat.heading = launch_hdg;
    CHECK(wake_local_open(&local, &session, &objects, test_worlds, now));

    // 3. Approach tolerances: passing nearby at speed, bad angle, and out-of-box never trigger
    // mooring, place.called, deliveries, or a rescue checkpoint.
    const int64_t seq0 = calls.sequence;
    Boat probe = { .motion_state = BOAT_WATERBORNE };
    // Passing fast right past Saltvika's visitors' quay.
    probe.position = boat_vec2_add(sv->wall, boat_vec2_scale(sv->outward, 2.2f));
    probe.heading = sv->heading;
    probe.velocity = boat_vec2_scale(sv->tangent, 4.5f);
    for (int i = 0; i < 30; ++i)
        boat_calls_update_pose(
            &calls, &probe, session.handling, &session.world, NULL, 0.1, i * 0.1);
    CHECK(
        calls.moor == BOAT_MOOR_FREE && calls.at < 0 && calls.sequence == seq0 && !calls.anchored);
    // Slow but nose-in (90 deg bad angle).
    probe.velocity = (BoatVec2) { 0 };
    probe.heading = remainderf(sv->heading + BOAT_PI * 0.5f, 2 * BOAT_PI);
    boat_calls_update_pose(&calls, &probe, session.handling, &session.world, NULL, 0.1, 3.1);
    CHECK(calls.moor == BOAT_MOOR_FREE);
    // Slow and aligned, but too far out (12 m).
    probe.heading = sv->heading;
    probe.position = boat_vec2_add(sv->wall, boat_vec2_scale(sv->outward, 12.0f));
    boat_calls_update_pose(&calls, &probe, session.handling, &session.world, NULL, 0.1, 3.2);
    CHECK(calls.moor == BOAT_MOOR_FREE);
    // Generous slow approach (30 deg off, 3.5 m out, 1.5 m/s) in BOTH directions -> READY!
    for (int dir = 0; dir < 2; ++dir) {
        const float base_h = dir ? remainderf(sv->heading + BOAT_PI, 2 * BOAT_PI) : sv->heading;
        probe.position = boat_vec2_add(boat_vec2_add(sv->wall, boat_vec2_scale(sv->outward, 3.5f)),
            boat_vec2_scale(sv->tangent, dir ? -4.0f : 4.0f));
        probe.heading = remainderf(base_h + 0.5f, 2 * BOAT_PI); // ~29 deg off parallel.
        probe.velocity = boat_vec2_scale(sv->tangent, 1.5f);
        boat_calls_update_pose(
            &calls, &probe, session.handling, &session.world, NULL, 0.1, 4.0 + dir);
        CHECK(calls.moor == BOAT_MOOR_READY && calls.ready_quay >= 0);
        // Backing away cancels READY cleanly without triggering anything.
        probe.position = boat_vec2_add(sv->wall, boat_vec2_scale(sv->outward, 14.0f));
        boat_calls_update_pose(
            &calls, &probe, session.handling, &session.world, NULL, 0.1, 4.5 + dir);
        CHECK(calls.moor == BOAT_MOOR_FREE && calls.at < 0 && calls.sequence == seq0);
    }

    // 4. Moor at Saltvika (reversed heading!), greet, talk, stay moored on bye, cast off via menu.
    const float rev_h = remainderf(sv->heading + BOAT_PI, 2 * BOAT_PI);
    session.boat.position = boat_vec2_add(sv->wall, boat_vec2_scale(sv->outward, 3.0f));
    session.boat.heading = rev_h;
    session.boat.velocity = (BoatVec2) { 0 };
    local.start_tick = session.tick;
    CHECK(wake_local_restart(&local, &session, &objects, now));
    boat_calls_update_pose(&calls, &session.boat, session.handling, &session.world, NULL, 0.1,
        boat_session_time(&session));
    CHECK(calls.moor == BOAT_MOOR_READY);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    CHECK(calls.moor == BOAT_MOOR_GREETING && boat_calls_moored(&calls));
    boat_calls_land(
        &calls, &session.boat, &session.world, session.handling, boat_session_time(&session));
    CHECK(calls.anchored && calls.anchor_place == sv->place);
    boat_calls_sync_handling(&calls, &village.handling);
    CHECK(session.handling->moored);
    // Advance simulation with full throttle held while moored -> engine stays off, boat pulls in!
    for (int i = 0; i < 15; ++i) {
        CHECK(drive(0.1, 1.0f));
        boat_calls_update_pose(&calls, &session.boat, session.handling, &session.world, NULL, 0.1,
            boat_session_time(&session));
    }
    CHECK(calls.moor == BOAT_MOOR_TIED && calls.open && boat_calls_place(&calls)
        && !strcmp(boat_calls_place(&calls), "SALTVIKA"));
    CHECK(session.boat.throttle == 0 && session.boat.engine_response == 0);
    CHECK(boat_vec2_dist(session.boat.position, calls.moor_pos) < 0.35f);
    CHECK(fabsf(remainderf(session.boat.heading - rev_h, 2 * BOAT_PI)) < 0.15f);
    // Check mooring view has active ropes and greeter (Tore at Saltvika!).
    const BoatMooringView mv = boat_calls_mooring_view(&calls, 3.2f, 1.5f, 0.42f);
    CHECK(mv.moored && mv.greeter_active && mv.greeter_progress >= 0.99f
        && mv.greeter_cast_index >= 0);
    // Closing talk (Escape) leaves the boat moored; pressing throttle hints cast-off.
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .back = true }));
    CHECK(!calls.open && boat_calls_moored(&calls) && calls.at >= 0);
    boat_calls_note_throttle(&calls);
    CHECK(calls.throttle_hint > 0);
    // Re-open talk and cast off via the explicit CAST OFF row (index row_count).
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    CHECK(calls.open);
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    CHECK(quay && quay->row_count > 0);
    calls.selected = quay->row_count;
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .confirm = true }));
    CHECK(
        !boat_calls_moored(&calls) && calls.moor == BOAT_MOOR_FREE && calls.at < 0 && !calls.open);
    boat_calls_sync_handling(&calls, &village.handling);
    CHECK(!session.handling->moored);

    // 5. Engine audio cut when engine_off = true.
    BoatAudio audio;
    boat_audio_reset(&audio, BOAT_ENGINE_DEFAULT);
    float samples[4096];
    float rms_on = 0, rms_off = 0;
    for (int b = 0; b < 6; ++b)
        boat_audio_render(
            &audio, (BoatAudioInput) { .thrust = 0, .engine_off = false }, samples, 4096);
    for (int i = 0; i < 4096; ++i)
        rms_on += samples[i] * samples[i];
    for (int b = 0; b < 12; ++b)
        boat_audio_render(
            &audio, (BoatAudioInput) { .thrust = 0, .engine_off = true }, samples, 4096);
    for (int i = 0; i < 4096; ++i)
        rms_off += samples[i] * samples[i];
    CHECK(rms_on > 1e-4f && rms_off < rms_on * 0.02f);

    // 6. Moor at Båtvik, test hull swaps while moored (dinghy -> HALV FEM -> PLAN B -> dinghy),
    // save/reload (FAV2 + legacy FAV2 + FAV1), and rescue return!
    int batvik_idx = -1;
    for (unsigned i = 0; i < calls.place_count; ++i)
        if (!strcmp(calls.places[i].name, "BÅTVIK"))
            batvik_idx = (int)i;
    CHECK(batvik_idx >= 0);
    const BoatVisitorQuay *bv = boat_quay_for_place(calls.quays, calls.quay_count, batvik_idx);
    CHECK(bv && bv->valid);
    BoatVec2 bv_pos = { 0 };
    float bv_hdg = 0;
    CHECK(boat_quay_berth_pose(
        bv, &session.world, session.handling, bv->heading, 0, &bv_pos, &bv_hdg));
    session.boat.position = bv_pos;
    session.boat.heading = bv_hdg;
    session.boat.velocity = (BoatVec2) { 0 };
    local.start_tick = session.tick;
    CHECK(wake_local_restart(&local, &session, &objects, now));
    calls.cast_off_cooldown = 0;
    boat_calls_update_pose(&calls, &session.boat, session.handling, &session.world, NULL, 0.1,
        boat_session_time(&session));
    CHECK(calls.moor == BOAT_MOOR_READY);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    boat_calls_land(
        &calls, &session.boat, &session.world, session.handling, boat_session_time(&session));
    boat_calls_sync_handling(&calls, &village.handling);
    // Swap dinghy -> HALV FEM -> PLAN B -> dinghy while moored: never refused, always clear,
    // and stages a deterministic moored crew+Pip transfer that ends cleanly on time or cast-off!
    const char *swaps[] = { "fishing", "plan_b", "" };
    for (int s = 0; s < 3; ++s) {
        const int64_t before = calls.sequence;
        want(swaps[s]);
        CHECK(wake_village_boat_update(&village, &calls, &session));
        CHECK(calls.sequence == before && session.handling->moored);
        CHECK(wake_village_boat_transfer_active(&village));
        CHECK(wake_village_boat_transfer_shows_fishing(&village) == (s != 2));
        CHECK(wake_village_boat_transfer_progress(&village) < 0.01f);
        wake_village_boat_step_transfer(&village, 1.2, true);
        CHECK(wake_village_boat_transfer_active(&village)
            && fabsf(wake_village_boat_transfer_progress(&village) - 0.5f) < 0.02f);
        wake_village_boat_step_transfer(&village, 1.3, true);
        CHECK(!wake_village_boat_transfer_active(&village));
        CHECK(drive(0.8, 0));
        CHECK(boat_handling_clear(
            &session.boat, &session.world, session.handling, boat_session_time(&session)));
        CHECK(boat_vec2_dist(session.boat.position, calls.moor_pos) < 0.35f);
        CHECK(local.local.client.prediction.stats.max_error < 0.05f);
    }
    // Swapping while moored and casting off early cancels transfer cleanly (no frozen state).
    want("fishing");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(wake_village_boat_transfer_active(&village));
    wake_village_boat_step_transfer(&village, 0.5, true);
    CHECK(wake_village_boat_transfer_active(&village));
    // Cast off via F key!
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .cast_off = true }));
    CHECK(!boat_calls_moored(&calls));
    wake_village_boat_step_transfer(&village, 0.05, boat_calls_moored(&calls));
    CHECK(!wake_village_boat_transfer_active(&village));
    boat_calls_sync_handling(&calls, &village.handling);
    CHECK(!session.handling->moored);
    // Save FAV3 (with world_tick + anchor), reload, and verify clean moored return at Båtvik.
    const size_t sz = boat_calls_encode(&calls, saved, sizeof(saved));
    CHECK(sz > 25 && !memcmp(saved, "FAV3", 4));
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    calls.rescue = true;
    CHECK(boat_calls_decode(&calls, saved, sz));
    boat_calls_begin(&calls);
    CHECK(boat_calls_bind_world(&calls, &session.world) == 12);
    CHECK(calls.anchored && calls.anchor_place == batvik_idx && calls.world_tick_set);
    boat_calls_return(&calls, &session.boat, &session.world, &h_planb, 0);
    CHECK(calls.returned && boat_calls_moored(&calls) && calls.at < 0);
    CHECK(boat_handling_clear(&session.boat, &session.world, &h_planb, 0));
    // Legacy FAV2 save with off-berth anchor inside Båtvik's place circle still returns safely
    // moored at Båtvik's visitor quay!
    calls.world_tick_set = false;
    calls.anchor = calls.circles[batvik_idx].position;
    calls.heading = 0.2f;
    const size_t lsz = boat_calls_encode(&calls, saved, sizeof(saved));
    CHECK(lsz > 16 && !memcmp(saved, "FAV2", 4));
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    calls.rescue = true;
    CHECK(boat_calls_decode(&calls, saved, lsz));
    boat_calls_begin(&calls);
    CHECK(boat_calls_bind_world(&calls, &session.world) == 12);
    boat_calls_return(&calls, &session.boat, &session.world, &village.own, 0);
    CHECK(calls.returned && boat_calls_moored(&calls)
        && calls.quays[calls.moored_quay].place == batvik_idx);
    // FAV1 save (before any landing) decodes with !anchored.
    calls.anchored = false;
    calls.world_tick_set = false;
    const size_t f1sz = boat_calls_encode(&calls, saved, sizeof(saved));
    CHECK(f1sz > 4 && !memcmp(saved, "FAV1", 4));
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    CHECK(boat_calls_decode(&calls, saved, f1sz) && !calls.anchored);

    // 6b. LV3: morning jump + WakeLocal sync + rescue preserves hot soup & advances to morning
    // unless an authored light hold (hour.held) is active.
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    calls.rescue = true;
    boat_calls_begin(&calls);
    CHECK(boat_calls_bind_world(&calls, &session.world) == 12);
    const uint64_t late_night = 14 * BOAT_HOUR_TICKS; // 09:00 + 14h = 23:00
    boat_session_set_tick(&session, late_night);
    boat_calls_set_world_tick(&calls, late_night, false);
    // Moor at Grytholmen, pick up hot soup, sail out, capsize for 3s, rescue to next morning!
    int gryt_idx = -1;
    for (unsigned i = 0; i < calls.place_count; ++i)
        if (!strcmp(calls.places[i].name, "GRYTHOLMEN"))
            gryt_idx = (int)i;
    CHECK(gryt_idx >= 0);
    const BoatVisitorQuay *gq = boat_quay_for_place(calls.quays, calls.quay_count, gryt_idx);
    CHECK(gq
        && boat_quay_berth_pose(gq, &session.world, &village.own, gq->heading, 0,
            &session.boat.position, &session.boat.heading));
    session.boat.velocity = (BoatVec2) { 0 };
    session.boat.motion_state = BOAT_WATERBORNE;
    boat_calls_update_pose(&calls, &session.boat, &village.own, &session.world, NULL, 0.1,
        boat_session_time(&session));
    CHECK(calls.moor == BOAT_MOOR_READY);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    boat_calls_update_pose(&calls, &session.boat, &village.own, &session.world, NULL, 2.0,
        boat_session_time(&session));
    CHECK(boat_calls_moored(&calls) && calls.open);
    boat_calls_land(
        &calls, &session.boat, &session.world, &village.own, boat_session_time(&session));
    // Pick up hot soup (help -> yes).
    const BoatPluginQuay *qmenu = boat_calls_quay(&calls);
    CHECK(qmenu);
    for (unsigned r = 0; r < qmenu->row_count; ++r)
        if (!strcmp(qmenu->rows[r].id, "help"))
            calls.selected = r;
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .confirm = true }));
    qmenu = boat_calls_quay(&calls);
    for (unsigned r = 0; r < qmenu->row_count; ++r)
        if (!strcmp(qmenu->rows[r].id, "yes"))
            calls.selected = r;
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .confirm = true }));
    CHECK(boat_calls_aboard(&calls) && strstr(boat_calls_aboard(&calls)->label, "SOUP"));
    // Cast off, capsize for 3 active seconds, rescue to morning (07:30).
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .cast_off = true }));
    session.boat.motion_state = BOAT_CAPSIZED;
    boat_calls_update_pose(&calls, &session.boat, &village.own, &session.world, NULL,
        BOAT_CALLS_RESCUE_SECONDS, boat_session_time(&session));
    CHECK(calls.wreck >= BOAT_CALLS_RESCUE_SECONDS);
    uint64_t morning_tick = session.tick;
    CHECK(boat_calls_advance_morning(&calls, session.tick, BOAT_MORNING_HOUR, &morning_tick));
    CHECK(morning_tick > late_night
        && fabsf(boat_local_hour(morning_tick) - BOAT_MORNING_HOUR) < 1e-4f);
    boat_session_respawn(&session);
    boat_session_set_tick(&session, morning_tick);
    boat_calls_return(
        &calls, &session.boat, &session.world, &village.own, boat_session_time(&session));
    CHECK(calls.returned && boat_calls_moored(&calls)
        && calls.quays[calls.moored_quay].place == gryt_idx);
    // Sync WakeLocal to the new morning tick and verify authority + prediction agree!
    boat_calls_sync_handling(&calls, &village.handling);
    local.start_tick = session.tick;
    CHECK(wake_local_restart(&local, &session, &objects, now));
    CHECK(drive(0.5, 0) && session.tick == morning_tick + BOAT_TICK_HZ / 2);
    CHECK(boat_calls_aboard(&calls) && strstr(boat_calls_aboard(&calls)->label, "SOUP"));
    // Deliver soup right away (at Skjærvik) -> still HOT after rescue!
    int skj_idx = -1;
    for (unsigned i = 0; i < calls.place_count; ++i)
        if (!strcmp(calls.places[i].name, "SKJÆRVIK"))
            skj_idx = (int)i;
    CHECK(skj_idx >= 0);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .cast_off = true }));
    const BoatVisitorQuay *sq = boat_quay_for_place(calls.quays, calls.quay_count, skj_idx);
    CHECK(sq
        && boat_quay_berth_pose(sq, &session.world, &village.own, sq->heading,
            boat_session_time(&session), &session.boat.position, &session.boat.heading));
    session.boat.velocity = (BoatVec2) { 0 };
    boat_calls_update_pose(&calls, &session.boat, &village.own, &session.world, NULL, 0.1,
        boat_session_time(&session));
    CHECK(calls.moor == BOAT_MOOR_READY);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    boat_calls_update_pose(&calls, &session.boat, &village.own, &session.world, NULL, 2.0,
        boat_session_time(&session));
    qmenu = boat_calls_quay(&calls);
    CHECK(qmenu);
    for (unsigned r = 0; r < qmenu->row_count; ++r)
        if (!strcmp(qmenu->rows[r].id, "business"))
            calls.selected = r;
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .confirm = true }));
    CHECK(boat_calls_quay(&calls) && !strstr(boat_calls_quay(&calls)->text, "Cold"));
    // Authored light hold prevents morning skip on rescue.
    calls.objective.hour = (BoatHourWish) { .held = true, .hour = 22.0f, .over = 6.0f };
    uint64_t held_tick = session.tick;
    CHECK(!boat_calls_advance_morning(&calls, session.tick, BOAT_MORNING_HOUR, &held_tick)
        && held_tick == session.tick);

    // 7. Non-Lofoten generated world (Skerry Reach) binds cleanly without crashing or breaking.
    wake_local_close(&local);
    boat_session_destroy(&session);
    const BoatWorldResources *arch = test_world(BOAT_LOCATION_ARCHIPELAGO);
    boat_session_init(&session, arch, boat_world_test_water(arch->definition, false, false, false));
    CHECK(boat_calls_start(&calls, &revision, boat_generated_world(arch->definition->map), NULL));
    boat_calls_begin(&calls);
    const unsigned arch_quays = boat_calls_bind_world(&calls, &session.world);
    printf("mooring: Lofoten %u/12 quays, Skerry Reach %u quays passed\n", qcount, arch_quays);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = { { "change", change, false }, { "fishing", fishing, false },
        { "mooring", mooring, false } };
    int result = test_cases_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
    test_worlds_close();
    return result;
}
