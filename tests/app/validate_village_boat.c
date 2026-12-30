// The boat a village lets the player have, in a running session: when it may be changed, that both
// endpoints of the local authority follow, and what the bundled boats can do.
#include "plugins/boat_plugin_catalog.h"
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

int main(int argc, char **argv)
{
    static const TestCase cases[] = { { "change", change, false }, { "fishing", fishing, false } };
    int result = test_cases_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
    test_worlds_close();
    return result;
}
