// The boat a village lets the player have, in a running session: when it may be changed, that both
// endpoints of the local authority follow, and what the bundled boats can do.
#include "audio/boat_audio.h"
#include "core/boat_coast.h"
#include "core/boat_convoy.h"
#include "core/boat_helm.h"
#include "core/boat_math.h"
#include "core/boat_quay.h"
#include "core/boat_rocked.h"
#include "plugins/boat_plugin_catalog.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_radio_log.h"
#include "support/boat_test_cases.h"
#include "support/boat_test_world.h"
#include "wake_velocity/wake_velocity_local.h"
#include "wake_velocity/wake_village_boat.h"
#include "wake_velocity/wake_village_pilot.h"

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

#define KNOTS 1.94384449f // In a metre a second.

static BoatPluginRevision revision;
static BoatCalls calls;
static BoatSession session;
static ObjectStudy objects;
static WakeLocal local;
static WakeVillageBoat village;
static double now;

static void want(const char *id) { snprintf(calls.objective.boat, BOAT_PLUGIN_TEXT, "%s", id); }

// As the package says it: ID lies at PLACE, or nowhere.
static void leave(const char *id, const char *place)
{
    BoatPluginObjective *o = &calls.objective;
    unsigned at = 0;
    while (at < o->berth_count && strcmp(o->berths[at].id, id))
        ++at;
    if (!place) {
        if (at < o->berth_count)
            o->berths[at] = o->berths[--o->berth_count];
        return;
    }
    o->berth_count += at == o->berth_count;
    o->berths[at] = (BoatPluginBerth) { .mark = true };
    snprintf(o->berths[at].id, BOAT_PLUGIN_TEXT, "%s", id);
    snprintf(o->berths[at].place, BOAT_PLUGIN_TEXT, "%s", place);
}

static const char *id_of(const char *boat) { return boat[0] ? boat : BOAT_PLUGIN_OWN_BOAT; }

// The player asks for ID at PLACE, where it lies, and leaves theirs there.
static void change_to(const char *id, const char *place)
{
    leave(id_of(calls.objective.boat), place);
    leave(id_of(id), NULL);
    want(id);
}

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
    CHECK(revision.free.boat_count == 3);
    CHECK(
        boat_calls_start(&calls, &revision, boat_generated_world(resources->definition->map), &d));
    boat_session_init(&session, resources, water);
    object_study_reset(
        &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
    now = 100;
    return 0;
}

// Put the boat where there is nothing ahead for METRES, as near START as that is.
static bool open_water(BoatVec2 start, float metres)
{
    const BoatMap *map = &session.world.resources->map;
    for (int n = 0; n < 8000; ++n) {
        const BoatVec2 from = { start.x + (float)(n / 16 % 25) * 30 - 360,
            start.y + (float)(n / 16 / 25) * 30 - 300 };
        const float heading = (float)(n % 16) * BOAT_PI / 8;
        float on = 0;
        while (on < metres
            && boat_map_water(map,
                boat_vec2_add(
                    from, boat_vec2_scale((BoatVec2) { sinf(heading), -cosf(heading) }, on)),
                12))
            on += 6;
        if (on < metres)
            continue;
        session.boat.position = from;
        session.boat.heading = heading;
        session.boat.velocity = (BoatVec2) { 0 };
        local.start_tick = session.tick;
        return wake_local_restart(&local, &session, &objects, now);
    }
    return false;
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
    CHECK(!wake_village_boat_update(&village, &calls, &session));
    // The authority and the prediction both sail her: no correction to speak of.
    CHECK(open_water(start.position, 260) && drive(14, 1));
    const float knots = boat_vec2_len(session.boat.velocity) * 1.94384449f;
    const float error = local.local.client.prediction.stats.max_error;
    printf("plan_b: %.1f knots, largest correction %.4f m\n", knots, error);
    CHECK(knots > 36 && knots < 37.5f && error < .05f);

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
    CHECK(turned > 1.4f && lean < .35f);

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
    // Off the line: on the plane before a slow boat is at full speed.
    double planed = 0;
    for (; planed < 4 && session.boat.planing < 1; planed += .1)
        CHECK(drive(.1, 1));
    CHECK(planed < 1.8);
    CHECK(drive(12, 1));
    const float knots = boat_vec2_len(session.boat.velocity) * 1.94384449f;
    const float error = local.local.client.prediction.stats.max_error;
    printf(
        "fishing: planed in %.1f s, %.2f knots, largest correction %.4f m\n", planed, knots, error);
    CHECK(knots > 46 && knots < 48 && session.boat.planing == 1 && error < .05f);
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    return 0;
}

// PLAN A makes seventy-five knots in calm water, soon, and both endpoints agree where she is.
static int racer(void)
{
    CHECK(prepare(test_world(BOAT_LOCATION_ARCHIPELAGO)) == 0);
    wake_village_boat_open_dinghy(&village, &session);
    CHECK(wake_local_open(&local, &session, &objects, test_worlds, now));
    want("plan_a");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(!wake_village_boat_is_fishing(&village) && wake_village_boat_shown(&village));
    CHECK(open_water(session.boat.position, 330));
    double planed = 0;
    for (; planed < 4 && session.boat.planing < 1; planed += .1)
        CHECK(drive(.1, 1));
    CHECK(planed < 1.8);
    float knots = 0;
    for (int n = 0; n < 9; ++n) {
        CHECK(drive(1, 1));
        knots = fmaxf(knots, boat_vec2_len(session.boat.velocity) * 1.94384449f);
    }
    const float error = local.local.client.prediction.stats.max_error;
    printf(
        "plan_a: planed in %.1f s, %.1f knots, largest correction %.4f m\n", planed, knots, error);
    CHECK(knots > 74 && knots < 77 && error < .05f);
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    return 0;
}

// Each boat goes by the water faster than the one before, as the player sees it: the view stays
// close and widens to the top speed of that very boat.
static int camera(void)
{
    CHECK(prepare(test_world(BOAT_LOCATION_ARCHIPELAGO)) == 0);
    const BoatCamera own = { .distance = 12, .height = 5 };
    wake_village_boat_open_dinghy(&village, &session);
    const BoatCamera dinghy = wake_village_boat_camera(&village, own);
    CHECK(dinghy.close && dinghy.distance == BOAT_DINGHY_DISTANCE && !dinghy.lens);
    village.lent = true;
    village.boat = boat_cargo_workboat_from(&revision.free.boats[1]);
    const BoatCamera fishing = wake_village_boat_camera(&village, own);
    village.boat = boat_cargo_workboat_from(&revision.free.boats[0]);
    const BoatCamera plan_b = wake_village_boat_camera(&village, own);
    printf("camera: fishing %.1f m and %.1f degrees wider at %.1f m/s, plan_b %.1f, %.1f, %.1f\n",
        fishing.distance, fishing.lens, fishing.lens_speed, plan_b.distance, plan_b.lens,
        plan_b.lens_speed);
    CHECK(fishing.close && fishing.distance < 8 && fishing.height < 4);
    CHECK(fishing.lens_speed / fishing.distance > 2 && fishing.lens > 10);
    CHECK(plan_b.close && plan_b.distance < own.distance && plan_b.distance > 9.4f);
    CHECK(plan_b.lens_speed / plan_b.distance > 1 && plan_b.lens < fishing.lens);
    village.boat = boat_cargo_workboat_from(&revision.free.boats[2]);
    const BoatCamera racer = wake_village_boat_camera(&village, own);
    CHECK(racer.lens == 18 && fishing.lens == 18 && racer.lens_speed > 35);
    CHECK(racer.close && racer.distance > village.boat.visual.length);
    printf("camera: plan_a %.1f m and %.1f degrees wider at %.1f m/s\n", racer.distance, racer.lens,
        racer.lens_speed);
    CHECK(racer.lens_speed / racer.distance > fishing.lens_speed / fishing.distance);
    // PLAN B lies astern of her at the quay: the view goes over the wheelhouse, and sinks back
    // without a leap when the boat leaves. Ahead, and out of line, she is in nobody's way.
    village.left_count = 1;
    village.left[0] = (WakeLeftBoat) { .boat = boat_cargo_workboat_from(&revision.free.boats[0]),
        .lying = true };
    const float above = wake_village_boat_camera_over(&village, (BoatVec2) { 0, -9.5f }, 0, racer);
    CHECK(above > racer.height + 1 && above < racer.distance);
    CHECK(
        wake_village_boat_camera_over(&village, (BoatVec2) { 0, 9.5f }, 0, racer) == racer.height);
    CHECK(
        wake_village_boat_camera_over(&village, (BoatVec2) { 6, -9.5f }, 0, racer) == racer.height);
    float before = above;
    for (float gone = 0; gone < 12; gone += .1f) {
        const float then = wake_village_boat_camera_over(
            &village, (BoatVec2) { .3f * gone, -9.5f - gone }, 0, racer);
        CHECK(fabsf(then - before) < .35f);
        before = then;
    }
    CHECK(before == racer.height);
    village.left_count = 0;
    village.lent = false;
    village.own.hull = NULL; // The player's own speedboat.
    CHECK(!wake_village_boat_camera(&village, own).close);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    return 0;
}

typedef struct {
    int airborne, ticks, landings;
    double roll2;
    float roll; // Most, in radians.
} Ride;

// BOAT at full throttle in the open sea off Badehus, every way the sea can come from, straight on
// and then with the wheel hard over. She comes down the right way up.
static int ride(const BoatWorldResources *world, const BoatCoast *coast, int at, Ride *r)
{
    const BoatCargoWorkboat boat = boat_cargo_workboat_from(&revision.free.boats[at]);
    const BoatHandling handling = boat_cargo_handling(&boat);
    *r = (Ride) { 0 };
    for (int way = 0; way < 6; ++way) {
        boat_session_destroy(&session);
        boat_session_init(&session, world, (BoatWater) { .swell_scale = 1, .coast = coast });
        object_study_reset(
            &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
        session.handling = &handling;
        Boat *b = &session.boat;
        boat_session_set_launch(
            &session, (BoatVec2) { 5170, -1850 }, (float)way * 60 * BOAT_DEG2RAD);
        const BoatWaterSample water
            = boat_water_query_borrowed(&session.world.water, b->position, 0);
        b->height = water.height;
        b->vertical_velocity = water.velocity.y;
        const unsigned landings = b->landings;
        for (int tick = 0; tick < 18 * BOAT_TICK_HZ; ++tick, ++r->ticks) {
            BoatFrameMetrics metrics = { 0 };
            b->throttle = 1;
            timed_boat_step(&session,
                (BoatInput) { .steering_rate = tick > 12 * BOAT_TICK_HZ ? 1 : 0 }, &metrics,
                &objects);
            CHECK(b->motion_state != BOAT_CAPSIZED);
            r->airborne += b->motion_state == BOAT_AIRBORNE;
            const float roll = fabsf(remainderf(b->roll, 2 * BOAT_PI));
            r->roll = fmaxf(r->roll, roll);
            r->roll2 += roll * roll;
        }
        r->landings += (int)(b->landings - landings);
    }
    printf(
        "swell: %s airborne %.0f%% of %d s, %d landings, rolled %.0f degrees at most, %.1f rms\n",
        revision.free.boats[at].id, 100. * r->airborne / r->ticks, r->ticks / BOAT_TICK_HZ,
        r->landings, r->roll / BOAT_DEG2RAD, sqrt(r->roll2 / r->ticks) / BOAT_DEG2RAD);
    return 0;
}

// HALV FEM leaves the water, PLAN B stays flatter and drier in the same sea, and PLAN A is the one
// that leaps.
static int swell(void)
{
    static BoatWorldPack pack;
    CHECK(
        boat_world_pack_load(&pack, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    BoatCoast coast = { 0 };
    CHECK(boat_coast_init(&coast, &pack.resources.map));
    CHECK(prepare(&pack.resources) == 0);
    Ride plan_b, fishing, plan_a;
    CHECK(ride(&pack.resources, &coast, 0, &plan_b) == 0);
    CHECK(ride(&pack.resources, &coast, 1, &fishing) == 0);
    CHECK(ride(&pack.resources, &coast, 2, &plan_a) == 0);
    CHECK(fishing.airborne > fishing.ticks / 20 && fishing.roll < 60 * BOAT_DEG2RAD);
    CHECK(plan_b.airborne < .7f * fishing.airborne && plan_b.landings < fishing.landings);
    CHECK(plan_b.roll < fishing.roll && plan_b.roll2 < .6 * fishing.roll2);
    CHECK(plan_a.airborne > 1.2f * fishing.airborne && plan_a.roll < 60 * BOAT_DEG2RAD);
    boat_coast_destroy(&coast);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

typedef struct {
    float top, left; // m/s, and what is left of it after the turn.
    // Seconds to 10 m/s, to full wheel, and for 90 degrees at speed and from rest at low throttle.
    double quick, lock, turn, berth;
    float lag, aside; // The view's in the turn: radians, and parts of half the picture.
} Answer;

static int answer(const BoatWorldResources *world, int at, Answer *a)
{
    const BoatCargoWorkboat boat = boat_cargo_workboat_from(&revision.free.boats[at]);
    const BoatHandling handling = boat_cargo_handling(&boat);
    boat_session_destroy(&session);
    boat_session_init(&session, world, (BoatWater) { 0 });
    session.handling = &handling;
    boat_session_set_launch(&session, (BoatVec2) { 5170, -1850 }, 60 * BOAT_DEG2RAD);
    Boat *b = &session.boat;
    *a = (Answer) { 0 };
    float before = -1;
    for (int tick = 0; tick < 40 * BOAT_TICK_HZ; ++tick) {
        if (tick % BOAT_TICK_HZ == 0) { // Until a second more adds next to nothing.
            if (tick > 3 * BOAT_TICK_HZ && boat_vec2_len(b->velocity) - before < .06f)
                break;
            before = boat_vec2_len(b->velocity);
        }
        CHECK(boat_session_step(&session, (BoatInput) { .throttle_rate = 1 }));
        if (!a->quick && boat_vec2_len(b->velocity) >= 10)
            a->quick = boat_tick_seconds(tick + 1);
    }
    a->top = boat_vec2_len(b->velocity);
    const float from = b->heading;
    for (int tick = 0; tick < 8 * BOAT_TICK_HZ && !a->turn; ++tick) {
        CHECK(boat_session_step(&session, (BoatInput) { .steering_rate = 1, .throttle_rate = 1 }));
        if (!a->lock && b->wheel >= .999f)
            a->lock = boat_tick_seconds(tick + 1);
        if (fabsf(remainderf(b->heading - from, 2 * BOAT_PI)) >= BOAT_PI / 2)
            a->turn = boat_tick_seconds(tick + 1);
    }
    a->left = boat_vec2_len(b->velocity);
    // Round and round, the view comes after her: she stays in the middle half of the picture.
    const BoatCamera camera = wake_village_boat_camera(
        &(WakeVillageBoat) { .open = true, .lent = true, .boat = boat }, (BoatCamera) { 0 });
    for (int tick = 0; tick < 6 * BOAT_TICK_HZ; ++tick) {
        CHECK(boat_session_step(&session, (BoatInput) { .steering_rate = 1, .throttle_rate = 1 }));
        const BoatViewState view = { .boat = *b, .time = boat_session_time(&session) };
        const BoatVec2 ahead = { sinf(b->heading), -cosf(b->heading) };
        const float lag
            = fabsf(remainderf(b->heading - session.presentation.camera_heading, 2 * BOAT_PI));
        a->lag = fmaxf(a->lag, lag);
        for (int end = -1; end <= 1; end += 2) {
            const BoatVec2 at
                = boat_vec2_add(b->position, boat_vec2_scale(ahead, (float)end * boat.hull.bow));
            BoatVec2 screen;
            CHECK(boat_view_project(&view, &session.presentation, &session.world, camera,
                (BoatVec3) { -at.x, b->height + .4f, at.y }, 640, 360, &screen));
            a->aside = fmaxf(a->aside, fabsf(screen.x - 320) / 320);
        }
    }
    boat_session_restart(&session, (BoatWater) { 0 });
    const float rest = b->heading;
    for (int tick = 0; tick < 20 * BOAT_TICK_HZ && !a->berth; ++tick) {
        b->throttle = .25f;
        CHECK(boat_session_step(&session, (BoatInput) { .steering_rate = 1 }));
        if (fabsf(remainderf(b->heading - rest, 2 * BOAT_PI)) >= BOAT_PI / 2)
            a->berth = boat_tick_seconds(tick + 1);
    }
    printf(
        "%s: %.1f knots, 10 m/s in %.2f s, wheel over in %.2f s, 90 degrees in %.2f s, %.1f knots "
        "after; from rest at a quarter throttle %.1f s; the view is %.0f degrees behind, and she "
        "%.0f%% "
        "off its middle\n",
        revision.free.boats[at].id, a->top * KNOTS, a->quick, a->lock, a->turn, a->left * KNOTS,
        a->berth, a->lag / BOAT_DEG2RAD, 100 * a->aside);
    return 0;
}

// How the three boats answer is what the user drove and chose on 2027-01-02, and not by chance:
// docs/HALVFEM_BOATS_PLAN.md, HB6. In calm water off Badehus.
static int handling(void)
{
    static BoatWorldPack pack;
    static const struct {
        float knots, after;
        double quick, turn;
    } chosen[] = { { 36.6f, 26.7f, 1.48, 2.17 }, { 46.9f, 38.0f, .78, 1.11 },
        { 75.4f, 66.6f, .38, 1.15 } };
    CHECK(
        boat_world_pack_load(&pack, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    CHECK(prepare(&pack.resources) == 0);
    for (int at = 0; at < 3; ++at) {
        Answer a;
        CHECK(answer(&pack.resources, at, &a) == 0);
        CHECK(fabsf(a.top * KNOTS - chosen[at].knots) < .15f);
        CHECK(fabsf(a.left * KNOTS - chosen[at].after) < .15f);
        CHECK(fabs(a.quick - chosen[at].quick) < .02 && fabs(a.turn - chosen[at].turn) < .02);
        CHECK(a.lock < .52 && a.berth < 5 && a.aside < .5f);
    }
    // The dinghy answers as she always has.
    wake_village_boat_open_dinghy(&village, &session);
    CHECK(!session.handling->response && !session.handling->drag_quadratic);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

// Whichever boat the player comes in, the three others have a berth each at Q: clear of each
// other, of the middle of the quay, of land and traffic, and of what the cast moors there.
static int whole_fleet(const BoatVisitorQuay *q)
{
    const char *name = calls.places[q->place].name;
    static const char *const ids[] = { "", "plan_b", "fishing", "plan_a" };
    const BoatCalls kept = calls;
    const Boat boat = session.boat;
    for (int mine = 0; mine < 4; ++mine) {
        calls.objective.berth_count = 0;
        village.left_count = 0;
        village.lent = mine;
        if (mine)
            village.boat = boat_cargo_workboat_from(&revision.free.boats[mine - 1]);
        village.handling = mine ? boat_cargo_handling(&village.boat) : village.own;
        for (int i = 0; i < 4; ++i)
            if (i != mine)
                leave(id_of(ids[i]), name);
        session.boat.position = boat_vec2_add(q->wall, boat_vec2_scale(q->outward, 300));
        wake_village_boat_lie(&village, &calls, &session);
        CHECK(village.left_count == 3);
        BoatLyingHull there[4] = { boat_quay_kept_berth(q, &village.handling) };
        for (int i = 0; i < 3; ++i) {
            const WakeLeftBoat *b = &village.left[i];
            CHECK(b->lying && b->quay == (int)(q - calls.quays));
            there[i + 1] = (BoatLyingHull) { b->position, b->heading, b->boat.visual.length,
                b->boat.visual.beam };
        }
        for (int i = 1; i < 4; ++i) {
            const BoatLyingHull *a = &there[i];
            const BoatVec2 d = boat_vec2_sub(a->position, q->wall);
            printf("%s, in %d: %.1f m boat %+.1f m along, %+.1f m out\n", name, mine, a->length,
                boat_vec2_dot(d, q->tangent), boat_vec2_dot(d, q->outward));
            for (int k = 0; k < i; ++k)
                CHECK(boat_convoy_gap(a->position, a->heading, a->length, a->beam,
                          there[k].position, there[k].heading, there[k].length, there[k].beam)
                    > .3f);
            for (unsigned c = 0; c < calls.cast.cast->boat_count; ++c) {
                const BoatCastBoat *other = &calls.cast.cast->boats[c];
                for (unsigned k = 0; k < other->berth_count; ++k)
                    CHECK(boat_convoy_gap(a->position, a->heading, a->length, a->beam,
                              other->berths[k].position, other->berths[k].heading,
                              other->look.length, other->look.beam)
                        > .25f);
            }
        }
        // Coming in moves none of them, and the player gets the middle.
        calls.moor = BOAT_MOOR_TIED;
        calls.moored_quay = (int)(q - calls.quays);
        CHECK(boat_quay_berth_pose(q, &session.world, &village.handling, q->heading,
            boat_session_time(&session), &calls.moor_pos, &calls.moor_heading));
        const BoatVec2 seat = calls.moor_pos;
        session.boat.position = seat;
        wake_village_boat_lie(&village, &calls, &session);
        CHECK(boat_vec2_dist(seat, calls.moor_pos) == 0);
        for (int i = 0; i < 3; ++i)
            CHECK(village.left[i].lying
                && boat_vec2_dist(village.left[i].position, there[i + 1].position) == 0);
        calls = kept;
    }
    session.boat = boat;
    village.lent = false;
    village.handling = village.own;
    village.left_count = 0;
    return 0;
}

// The player sleeps at Q in each boat, and in the night one of the others is sailed over. She has
// her berth there when it gets light, and none anywhere else, and they have not been moved.
static int sailed_over(const BoatVisitorQuay *q)
{
    static const char *const ids[] = { "", "plan_b", "fishing", "plan_a" };
    const char *name = calls.places[q->place].name;
    const BoatCalls kept = calls;
    const Boat boat = session.boat;
    for (int mine = 0; mine < 4; ++mine) {
        const int one = (mine + 1 + (int)(q - calls.quays) % 3) % 4; // All pairs, over the quays.
        calls.objective.berth_count = 0;
        village.left_count = 0;
        village.lent = mine;
        if (mine)
            village.boat = boat_cargo_workboat_from(&revision.free.boats[mine - 1]);
        village.handling = mine ? boat_cargo_handling(&village.boat) : village.own;
        for (int i = 0; i < 4; ++i)
            if (i != mine)
                leave(id_of(ids[i]), i == one ? "GJESTEHAVN" : name);
        if (!strcmp(name, "GJESTEHAVN"))
            leave(id_of(ids[one]), "SEILHAVN");
        calls.moor = BOAT_MOOR_TIED;
        calls.moored_quay = (int)(q - calls.quays);
        CHECK(boat_quay_berth_pose(q, &session.world, &village.handling, q->heading,
            boat_session_time(&session), &calls.moor_pos, &calls.moor_heading));
        session.boat.position = calls.moor_pos;
        wake_village_boat_lie(&village, &calls, &session);
        const BoatVec2 seat = calls.moor_pos;
        const WakeLeftBoat *before = wake_village_boat_left(&village, ids[one]);
        CHECK(!before || before->quay != calls.moored_quay);
        leave(id_of(ids[one]), name);
        wake_village_boat_lie_by_morning(&village, &calls, &session);
        const WakeLeftBoat *b = wake_village_boat_left(&village, ids[one]);
        CHECK(b && b->lying && b->quay == calls.moored_quay && village.left_count == 3);
        CHECK(boat_vec2_dist(seat, calls.moor_pos) == 0);
        const BoatLyingHull own = boat_quay_kept_berth(q, &village.handling);
        CHECK(boat_convoy_gap(b->position, b->heading, b->boat.visual.length, b->boat.visual.beam,
                  seat, calls.moor_heading, own.length, own.beam)
            > .3f);
        calls = kept;
    }
    session.boat = boat;
    village.lent = false;
    village.handling = village.own;
    village.left_count = 0;
    return 0;
}

// The dinghy stays at the quay after cast-off. Coming back, HALV FEM ties up next to it. Out of
// sight it is moved clear of the middle, where the next one comes in.
static int return_to_taken_berth(const BoatVisitorQuay *q)
{
    wake_village_boat_lie(&village, &calls, &session);
    const WakeLeftBoat *left = wake_village_boat_left(&village, "");
    CHECK(left);
    const BoatCalls kept = calls;
    const BoatVec2 dinghy = left->position, boat = session.boat.position;
    const float heading = left->heading;
    calls.moor = BOAT_MOOR_TIED;
    calls.moored_quay = (int)(q - calls.quays);
    calls.moor_pos = dinghy; // As a boat that comes in is given the middle of the quay.
    calls.moor_heading = heading;
    wake_village_boat_lie(&village, &calls, &session);
    left = wake_village_boat_left(&village, "");
    CHECK(left && boat_vec2_dist(left->position, dinghy) == 0);
    CHECK(
        boat_convoy_gap(calls.moor_pos, calls.moor_heading, 5.5f, 2.1f, dinghy, heading, 3.2f, 1.5f)
        > .3f);
    calls = kept;
    session.boat.position = boat_vec2_add(dinghy, (BoatVec2) { WAKE_LEFT_FAR + 50, 0 });
    wake_village_boat_lie(&village, &calls, &session);
    CHECK(!wake_village_boat_left(&village, ""));
    session.boat.position = boat_vec2_add(dinghy, (BoatVec2) { WAKE_LEFT_NEAR - 50, 0 });
    for (int frame = 0; frame < 60; ++frame) // It looks at the timetable first.
        wake_village_boat_lie(&village, &calls, &session);
    left = wake_village_boat_left(&village, "");
    CHECK(left);
    const BoatLyingHull middle = boat_quay_kept_berth(q, &village.handling);
    CHECK(boat_convoy_gap(left->position, left->heading, 3.2f, 1.5f, middle.position,
              middle.heading, middle.length, middle.beam)
        > .3f);
    session.boat.position = boat;
    return 0;
}

static int overnight(void)
{
    static BoatWorldPack pack;
    CHECK(
        boat_world_pack_load(&pack, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    CHECK(prepare(&pack.resources) == 0);
    calls.rescue = true;
    boat_calls_begin(&calls);
    wake_village_boat_open_dinghy(&village, &session);
    CHECK(boat_calls_bind_world(&calls, &session.world) == 12);
    for (unsigned i = 0; i < calls.quay_count; ++i)
        CHECK(sailed_over(&calls.quays[i]) == 0);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    CHECK(boat_world_pack_leave(&pack));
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
    // dinghy (3.2x1.5), HALV FEM (5.5x2.1), PLAN B (9.4x3.2) and PLAN A (7.2x2) in both directions.
    const unsigned qcount = boat_calls_bind_world(&calls, &session.world);
    CHECK(qcount == 12);
    const BoatCargoWorkboat wb_fish = boat_cargo_workboat_from(&revision.free.boats[1]);
    const BoatCargoWorkboat wb_planb = boat_cargo_workboat_from(&revision.free.boats[0]);
    const BoatHandling h_fish = boat_cargo_handling(&wb_fish);
    const BoatHandling h_planb = boat_cargo_handling(&wb_planb);
    const BoatCargoWorkboat wb_plana = boat_cargo_workboat_from(&revision.free.boats[2]);
    const BoatHandling h_plana = boat_cargo_handling(&wb_plana);
    for (unsigned i = 0; i < calls.place_count; ++i) {
        const BoatVisitorQuay *q = boat_quay_for_place(calls.quays, calls.quay_count, (int)i);
        if (!calls.places[i].people) {
            CHECK(!q); // Uninhabited BADEHUS / NOTHUS keep no visitor quay.
            continue;
        }
        CHECK(q && q->valid);
        const BoatHandling *hulls[4] = { &village.own, &h_fish, &h_planb, &h_plana };
        for (int h = 0; h < 4; ++h) {
            BoatVec2 p0 = { 0 }, p1 = { 0 };
            float h0 = 0, h1 = 0;
            CHECK(boat_quay_berth_pose(q, &session.world, hulls[h], q->heading, 0, &p0, &h0));
            CHECK(boat_quay_berth_pose(q, &session.world, hulls[h],
                remainderf(q->heading + BOAT_PI, 2 * BOAT_PI), 0, &p1, &h1));
            CHECK(fabsf(remainderf(h1 - h0 - BOAT_PI, 2 * BOAT_PI)) < 0.05f);
        }
        CHECK(whole_fleet(q) == 0);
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

    // 6. Moor at Båtvik, test hull swaps while moored (dinghy -> HALV FEM -> PLAN B -> PLAN A ->
    // dinghy), save/reload (FAV2 + legacy FAV2 + FAV1), and rescue return!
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
    // Swap dinghy -> HALV FEM -> PLAN B -> PLAN A -> dinghy while moored: never refused, always
    // clear, and stages a deterministic moored crew+Pip transfer that ends cleanly on time or
    // cast-off!
    calls.objective.berth_count = 0;
    leave("fishing", "BÅTVIK");
    leave("plan_b", "BÅTVIK");
    leave("plan_a", "BÅTVIK");
    wake_village_boat_lie(&village, &calls, &session);
    const char *swaps[] = { "fishing", "plan_b", "plan_a", "" };
    for (int s = 0; s < 4; ++s) {
        const int64_t before = calls.sequence;
        const BoatVec2 left = calls.moor_pos;
        const char *old = s ? swaps[s - 1] : "";
        calls.open = true;
        change_to(swaps[s], "BÅTVIK");
        CHECK(wake_village_boat_update(&village, &calls, &session));
        CHECK(!calls.open && calls.sequence == before && session.handling->moored);
        CHECK(wake_village_boat_transfer_active(&village));
        CHECK(wake_village_boat_transfer_progress(&village) < 0.01f);
        // The boat they leave stays exactly where it lay, and the next one is somewhere else. The
        // view starts at the one and ends at the other.
        wake_village_boat_lie(&village, &calls, &session);
        const WakeLeftBoat *beside = wake_village_boat_left(&village, old);
        CHECK(beside && boat_vec2_dist(beside->position, left) == 0 && village.left_count == 3);
        CHECK(!wake_village_boat_left(&village, swaps[s]));
        CHECK(boat_vec2_dist(calls.moor_pos, left) > 2);
        float rest;
        CHECK(boat_vec2_dist(wake_village_boat_transfer_view(&village, &rest), left) < .01f);
        CHECK(rest > .99f);
        CHECK(drive(1. / 60, 0)); // One frame puts both endpoints there: no sliding through.
        CHECK(boat_vec2_dist(session.boat.position, calls.moor_pos) < .001f);
        wake_village_boat_step_transfer(&village, 1.8, true);
        CHECK(wake_village_boat_transfer_active(&village) && session.handling->moor_seated
            && fabsf(wake_village_boat_transfer_progress(&village) - 0.5f) < 0.02f);
        wake_village_boat_step_transfer(&village, 1.9, true);
        CHECK(!wake_village_boat_transfer_active(&village) && !session.handling->moor_seated);
        CHECK(boat_vec2_dist(wake_village_boat_transfer_view(&village, &rest), calls.moor_pos)
            < .01f);
        wake_village_boat_lie(&village, &calls, &session);
        beside = wake_village_boat_left(&village, old);
        CHECK(beside && boat_vec2_dist(beside->position, left) == 0);
        CHECK(drive(0.8, 0));
        CHECK(boat_handling_clear(
            &session.boat, &session.world, session.handling, boat_session_time(&session)));
        CHECK(boat_vec2_dist(session.boat.position, calls.moor_pos) < 0.35f);
        CHECK(local.local.client.prediction.stats.max_error < 0.05f);
    }
    // Swapping while moored and casting off early cancels transfer cleanly (no frozen state).
    change_to("fishing", "BÅTVIK");
    CHECK(wake_village_boat_update(&village, &calls, &session));
    CHECK(wake_village_boat_transfer_active(&village));
    wake_village_boat_step_transfer(&village, 0.5, true);
    CHECK(wake_village_boat_transfer_active(&village));
    // Cast off via F key!
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .cast_off = true }));
    CHECK(!boat_calls_moored(&calls));
    wake_village_boat_step_transfer(&village, 0.05, boat_calls_moored(&calls));
    CHECK(!wake_village_boat_transfer_active(&village) && !session.handling->moor_seated);
    boat_calls_sync_handling(&calls, &village.handling);
    CHECK(!session.handling->moored);
    CHECK(return_to_taken_berth(bv) == 0);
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

// LV5: run the opening through the local authority. Only the launch and a saved
// landing supply a pose. Every metre between them comes from the helm and throttle.
// Airborne spray stays outside the hull it comes from, for every boat, running straight and
// turning.
// The swinging stern of a long hull may graze the edge of a block, by less than can be seen.
static int spray(void)
{
    const BoatWorldResources *resources = test_world(BOAT_LOCATION_ARCHIPELAGO);
    CHECK(prepare(resources) == 0);
    const Boat start = session.boat;
    wake_village_boat_open_dinghy(&village, &session);
    BoatHandling hulls[3] = { village.own };
    BoatCargoWorkboat lent[2];
    for (int i = 0; i < 2; ++i) {
        lent[i] = boat_cargo_workboat_from(&revision.free.boats[i]);
        hulls[i + 1] = boat_cargo_handling(&lent[i]);
    }
    for (int h = 0; h < 3; ++h) {
        const BoatHull *hull = hulls[h].hull;
        session.handling = &hulls[h];
        for (int way = -1; way <= 1; ++way) {
            session.boat = start;
            session.boat.throttle = 1;
            boat_presentation_reset(&session.presentation);
            int seen = 0, inside = 0;
            float deepest = 0;
            for (int tick = 0; tick < 12 * BOAT_TICK_HZ; ++tick) {
                const float wheel = tick < 5 * BOAT_TICK_HZ ? 0 : (float)way;
                boat_session_step(&session, (BoatInput) { .steering_rate = wheel });
                const Boat *b = &session.boat;
                const BoatVec2 right = { cosf(b->heading), sinf(b->heading) };
                const BoatVec2 forward = { sinf(b->heading), -cosf(b->heading) };
                for (int i = 0; i < BOAT_WATER_PARTICLES; ++i) {
                    const BoatWaterParticle *p = &session.presentation.water[i];
                    if (p->lifetime <= 0 || !p->spray)
                        continue;
                    ++seen;
                    const BoatVec2 d = boat_vec2_sub(p->position, b->position);
                    const float along = boat_vec2_dot(d, forward);
                    const float in = hull->half_beam + p->size / 2 - fabsf(boat_vec2_dot(d, right));
                    if (along < hull->bow && along > -hull->stern && in > .05f) {
                        ++inside;
                        deepest = fmaxf(deepest, in);
                    }
                }
            }
            printf("beam %.2f turn %+d: %d of %d inside, up to %.2f m\n", 2 * hull->half_beam, way,
                inside, seen, deepest);
            CHECK(!inside && (!way || seen > 1000));
        }
    }
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    return 0;
}

static BoatWorldPack lofoten;
static BoatConvoy convoy;
static unsigned meetings;
static double departure, metres;
static const char *lent = ""; // What start_story begins in.

static int start_story(BoatCoast *coast, bool resume)
{
    static unsigned char saved[BOAT_CALLS_BYTES];
    const uint64_t tick = resume ? session.tick : 0;
    size_t size = 0;
    if (resume) {
        boat_calls_set_world_tick(&calls, tick, true);
        size = boat_calls_encode(&calls, saved, sizeof(saved));
        CHECK(size && !memcmp(saved, "FAV3", 4));
        wake_local_close(&local);
        boat_session_destroy(&session);
    }
    CHECK(boat_calls_start(&calls, &revision, &lofoten.world, NULL));
    if (resume)
        CHECK(boat_calls_decode(&calls, saved, size) && calls.world_tick == tick);
    calls.rescue = true;
    boat_calls_begin(&calls);
    if (lent[0])
        want(lent);
    boat_session_init(
        &session, &lofoten.resources, (BoatWater) { .swell_scale = 1, .coast = coast });
    boat_session_set_tick(&session, tick);
    wake_village_boat_resume(&village, &session, &calls);
    CHECK(boat_calls_bind_world(&calls, &session.world) == 12);
    Boat *b = &session.boat;
    const double t = boat_session_time(&session);
    if (resume) {
        boat_calls_return(&calls, b, &session.world, session.handling, t);
        CHECK(calls.returned && boat_calls_moored(&calls) && calls.anchor_place == 0);
        boat_calls_sync_handling(&calls, &village.handling);
    } else {
        const BoatVisitorQuay *home = boat_quay_for_place(calls.quays, calls.quay_count, 0);
        BoatVec2 pos;
        float heading;
        CHECK(home
            && boat_quay_approach_launch(
                home, &session.world, session.handling, t, &pos, &heading));
        boat_session_set_launch(&session, pos, heading);
    }
    CHECK(boat_handling_clear(b, &session.world, session.handling, t));
    const BoatWaterSample water = boat_water_query_borrowed(&session.world.water, b->position, t);
    b->height = water.height;
    b->vertical_velocity = water.velocity.y;
    object_study_reset(
        &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
    convoy = (BoatConvoy) { 0 };
    local.start_tick = tick;
    CHECK(wake_local_open(&local, &session, &objects, test_worlds, now));
    return 0;
}

// As in the game, check proximity against the last convoy poses before steering.
static int story_frame(float throttle, float wheel)
{
    const Boat *b = &session.boat;
    const double t = boat_session_time(&session);
    const int before = calls.at;
    boat_calls_update_pose(&calls, b, session.handling, &session.world, NULL, 1. / 60, t);
    const unsigned changes = calls.changes;
    if (convoy.cast == calls.cast.cast)
        boat_calls_meet(&calls, b, convoy.shown);
    if (calls.changes != changes) {
        const char *en[] = { "Liv", "Odd is", "Odd moved" };
        const char *sv[] = { "Liv", "Odd drar", "Odd har" };
        const char **words = !strcmp(boat_calls_language(&calls), "sv") ? sv : en;
        char line[BOAT_PLUGIN_RADIO_TEXT];
        CHECK(boat_calls_radio(&calls, line) && meetings < 3 && strstr(line, words[meetings]));
        printf("%.1f s after cast-off: %s\n", t - departure, line);
        ++meetings;
    }
    wake_village_boat_update(&village, &calls, &session);
    wake_village_boat_lie(&village, &calls, &session);
    wake_village_boat_step_transfer(&village, 1. / 60, boat_calls_moored(&calls));
    if (before < 0 && calls.at >= 0)
        boat_calls_land(&calls, b, &session.world, session.handling, t);
    boat_calls_sync_handling(&calls, &village.handling);
    const BoatVec2 from = b->position;
    const uint64_t tick = session.tick;
    double accumulator = 2 * BOAT_TICK_SECONDS;
    now += 1. / 60;
    CHECK(wake_local_frame(
        &local, &session, &objects, &accumulator, (BoatInput) { 0 }, throttle, wheel, now, NULL));
    CHECK(session.tick == tick + 2);
    metres += boat_vec2_dist(from, b->position);
    CHECK(calls.revision && b->motion_state != BOAT_CAPSIZED);
    CHECK(boat_handling_clear(b, &session.world, session.handling, boat_session_time(&session)));
    const BoatConvoyWater water = { &lofoten.resources.map, lofoten.world.life };
    const BoatCargoWorkboat *hull = wake_village_boat_shown(&village);
    CHECK(hull);
    const BoatConvoyPlayer player
        = { b->position, b->heading, hull->visual.length, hull->visual.beam };
    boat_convoy_update(&convoy, &calls.cast, &water, player, boat_session_time(&session));
    return 0;
}

static int choose(const char *id)
{
    const BoatPluginQuay *q = boat_calls_quay(&calls);
    CHECK(calls.open && q);
    for (unsigned i = 0; i <= q->row_count; ++i) {
        if (calls.selected < q->row_count && !strcmp(q->rows[calls.selected].id, id)) {
            CHECK(boat_calls_input(&calls, (BoatCallsInput) { .confirm = true }));
            return story_frame(0, 0);
        }
        CHECK(boat_calls_input(&calls, (BoatCallsInput) { .down = true }));
    }
    fprintf(stderr, "%s missing from %s\n", id, q->text);
    return 1;
}

// Make nine knots in the sound. Slow down for the berth and turn alongside
// Saltvika's quay (the launch and the return both approach it nearly bow-on).
static int steer(BoatVec2 goal, const BoatVisitorQuay *quay)
{
    for (int i = 0; i < 60 * 40; ++i) {
        const Boat *b = &session.boat;
        BoatVec2 d = boat_vec2_sub(goal, b->position);
        const float distance = boat_vec2_len(d);
        CHECK(!calls.open && calls.at < 0);
        if (quay ? calls.moor == BOAT_MOOR_READY : distance < 10)
            return 0;
        if (quay && quay->place == 0 && distance < 14)
            d = boat_vec2_add(d, boat_vec2_scale(quay->tangent, 14));
        const float error = remainderf(atan2f(d.x, -d.y) - b->heading, 2 * BOAT_PI);
        const float wheel = boat_clamp(3 * error - .7f * b->yaw_velocity, -1, 1);
        const float target = quay ? boat_clamp(distance * .15f, 1.3f, 4.63f) : 4.63f;
        const float throttle
            = boat_clamp(.2f * target + .6f * (target - boat_vec2_len(b->velocity)), 0, 1);
        CHECK(story_frame(throttle, wheel) == 0);
    }
    fprintf(stderr, "Did not reach %.1f,%.1f from %.1f,%.1f\n", goal.x, goal.y,
        session.boat.position.x, session.boat.position.y);
    return 1;
}

static int moor_at(const BoatVisitorQuay *q)
{
    CHECK(steer(boat_vec2_add(q->wall, boat_vec2_scale(q->outward, 4)), q) == 0);
    CHECK(calls.ready_quay >= 0 && calls.quays[calls.ready_quay].place == q->place);
    const double elapsed = boat_session_time(&session) - departure;
    if (departure > 0)
        printf("%s to %s: %.1f m in %.1f s (%+.1f s vs 150 s), %.2f kt average\n",
            boat_calls_language(&calls), calls.places[q->place].name, metres, elapsed,
            elapsed - 150, metres / elapsed * 1.94384449);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    CHECK(calls.moor == BOAT_MOOR_GREETING);
    for (int i = 0; i < 120; ++i)
        CHECK(story_frame(0, 0) == 0);
    CHECK(calls.moor == BOAT_MOOR_TIED && calls.open && calls.at == q->place
        && calls.anchor_place == q->place);
    CHECK(session.handling->moored && boat_vec2_dist(session.boat.position, calls.anchor) < .35f);
    return 0;
}

static int round_trip(const char *language)
{
    CHECK(boat_world_pack_load(
        &lofoten, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    BoatCoast coast = { 0 };
    CHECK(boat_coast_init(&coast, &lofoten.resources.map));
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    BoatPluginDiagnostic d = { 0 };
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    CHECK(boat_plugin_catalog_language(entry, &revision, language));
    now = 100;
    meetings = 0;
    departure = 0;
    CHECK(start_story(&coast, false) == 0);
    CHECK(wake_village_boat_is_dinghy(&village) && !strcmp(boat_calls_language(&calls), language));
    const BoatVisitorQuay *home = boat_quay_for_place(calls.quays, calls.quay_count, 0);
    const BoatVisitorQuay *away = NULL;
    for (unsigned i = 0; i < calls.quay_count; ++i)
        if (!strcmp(calls.places[calls.quays[i].place].name, "BÅTVIK"))
            away = &calls.quays[i];
    CHECK(home && away && !strcmp(calls.places[home->place].name, "SALTVIKA"));
    CHECK(moor_at(home) == 0);
    const BoatVec2 track[] = { { 25, 70 }, { 25, 148 }, { -21, 221 }, { -115, 294 }, { -181, 309 },
        { -250, 299 }, { -349, 248 }, { -443, 232 } };
    const int n = sizeof(track) / sizeof(track[0]);
    const bool sv = !strcmp(language, "sv");
    const char *cargo[] = { sv ? "KLOCKA" : "CLOCK", sv ? "NYCKEL" : "KEY" };
    for (int leg = 0; leg < 2; ++leg) {
        CHECK(choose("help") == 0 && choose("yes") == 0 && choose("bye") == 0);
        CHECK(boat_calls_aboard(&calls) && strstr(boat_calls_aboard(&calls)->label, cargo[leg]));
        CHECK(boat_calls_input(&calls, (BoatCallsInput) { .cast_off = true }));
        departure = boat_session_time(&session);
        metres = 0;
        for (int i = 0; i < n; ++i)
            CHECK(steer(track[leg ? n - 1 - i : i], NULL) == 0);
        CHECK(moor_at(leg ? home : away) == 0);
        CHECK(meetings == (leg ? 3u : 2u) && boat_calls_aboard(&calls));
        CHECK(strstr(boat_calls_aboard(&calls)->label, cargo[leg]));
        CHECK(choose("business") == 0 && !boat_calls_aboard(&calls));
    }

    CHECK(choose("keep_dinghy") == 0 && wake_village_boat_is_dinghy(&village));
    CHECK(start_story(&coast, true) == 0 && wake_village_boat_is_dinghy(&village));
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }) && story_frame(0, 0) == 0);
    // HALV FEM lies there all the time, and that is where the player ends up.
    CHECK(wake_village_boat_left(&village, "fishing"));
    const BoatVec2 dinghy = calls.moor_pos;
    const BoatVec2 seen = wake_village_boat_left(&village, "fishing")->position;
    CHECK(boat_vec2_dist(seen, dinghy) > 2);
    CHECK(choose("fishing") == 0 && wake_village_boat_is_fishing(&village));
    CHECK(boat_vec2_dist(session.boat.position, seen) < .001f);
    CHECK(wake_village_boat_left(&village, "")
        && boat_vec2_dist(wake_village_boat_left(&village, "")->position, dinghy) == 0);
    // The HUD reads Pip after the physical swap. The panel must be gone for the whole walk.
    CHECK(!calls.open && wake_village_boat_transfer_active(&village));
    char line[BOAT_PLUGIN_RADIO_TEXT];
    BoatRadio radio = { .foreign = sv };
    CHECK(boat_calls_radio(&calls, line) && boat_radio_say(&radio, line, now));
    for (int i = 0; i < 230; ++i) {
        const BoatRadioMessage *message = boat_radio_update(&radio, now);
        CHECK(!calls.open && message && strstr(message->text, sv ? "ratt" : "wheel"));
        CHECK(story_frame(0, 0) == 0);
    }
    CHECK(!wake_village_boat_transfer_active(&village) && session.handling->moored);
    CHECK(boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }) && calls.open);
    CHECK(strstr(boat_calls_quay(&calls)->text, "HALV FEM"));
    CHECK(start_story(&coast, true) == 0 && wake_village_boat_is_fishing(&village));
    CHECK(story_frame(0, 0) == 0 && !wake_village_boat_transfer_active(&village));
    const WakeLeftBoat *kept = wake_village_boat_left(&village, ""); // Still there.
    CHECK(kept && kept->quay == calls.moored_quay && kept->tied);
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    boat_coast_destroy(&coast);
    CHECK(boat_world_pack_leave(&lofoten));
    return 0;
}

static BoatVec2 on_track(const BoatPilot *pilot, float metres)
{
    unsigned k = 1;
    while (k + 1 < pilot->count && pilot->along[k] < metres)
        ++k;
    return boat_vec2_lerp(pilot->track[k - 1], pilot->track[k],
        (metres - pilot->along[k - 1]) / (pilot->along[k] - pilot->along[k - 1]));
}

// Come in to QUAY in BOAT at full throttle, along Pip's track from the village FROM, and slow down
// SOON metres off. How many people and boats does her wake rock there, up to 60 m out? Who is under
// way farther out is not at the quay, and is to be given room like anybody at sea.
static int come_in(const char *boat, const BoatVisitorQuay *from, const BoatVisitorQuay *quay,
    float soon, BoatPilot *pilot, int *rocked)
{
    *rocked = 0;
    boat_session_respawn(&session);
    double time = boat_session_time(&session);
    Boat *b = &session.boat;
    CHECK(boat_pilot_survey(pilot, boat_pilot_gate(from, &session.world, session.handling, time)));
    CHECK(boat_pilot_lay(pilot, boat_pilot_gate(quay, &session.world, session.handling, time)));
    float done = fmaxf(0, pilot->length - 320);
    const BoatVec2 way = boat_vec2_sub(on_track(pilot, done + 2), on_track(pilot, done));
    b->position = on_track(pilot, done);
    b->heading = atan2f(way.x, -way.y);
    b->height = boat_water_query_borrowed(&session.world.water, b->position, time).height;
    object_study_reset(
        &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
    static BoatRocked who;
    who = (BoatRocked) { 0 };
    convoy = (BoatConvoy) { 0 };
    BoatCastView view = calls.cast;
    const BoatConvoyWater water = { &lofoten.resources.map, lofoten.world.life };
    const BoatCargoWorkboat *hull = wake_village_boat_shown(&village);
    const BoatVec2 wall = boat_vec2_add(quay->wall, boat_vec2_scale(quay->outward, 4));
    float fastest = 0;
    int still = 0;
    for (int frame = 0; still < 12 * 60; ++frame) { // Long enough for the last wave to get there.
        CHECK(frame < 240 * 60 && b->motion_state != BOAT_CAPSIZED);
        const float speed = boat_vec2_len(b->velocity), left = pilot->length - done;
        fastest = fmaxf(fastest, speed);
        for (float next = done; next < fminf(pilot->length, done + 30); ++next)
            if (boat_vec2_dist(on_track(pilot, next), b->position) < 14)
                done = next;
        const BoatVec2 on
            = left > 6 ? on_track(pilot, fminf(pilot->length, done + 6 + 1.1f * speed)) : wall;
        const BoatVec2 d = boat_vec2_sub(on, b->position);
        const float error = remainderf(atan2f(d.x, -d.y) - b->heading, 2 * BOAT_PI);
        const float off = boat_vec2_dist(wall, b->position);
        const float target = fminf(4.5f, fmaxf(1.2f, .1f * off));
        const float gas = off > soon ? 1 : boat_clamp(.08f * target + .6f * (target - speed), 0, 1);
        const bool there = still || (left <= 6 && off < 8);
        still += there;
        for (int n = 0; n < 2; ++n) {
            BoatFrameMetrics metrics = { 0 };
            timed_boat_step(&session,
                boat_helm_input(b, (BoatInput) { 0 }, there ? 0 : gas,
                    there ? 0 : boat_clamp(3 * error - .7f * b->yaw_velocity, -1, 1)),
                &metrics, &objects);
        }
        time = boat_session_time(&session);
        const BoatConvoyPlayer player
            = { b->position, b->heading, hull->visual.length, hull->visual.beam };
        boat_convoy_update(&convoy, &view, &water, player, time);
        view.afloat = convoy.shown;
        BoatRockedNews news[BOAT_ROCKED_NEWS];
        const unsigned told = boat_rocked_update(
            &who, &view, session.world.water.objects, b->position, speed, time, news);
        for (unsigned i = 0; i < told; ++i)
            if (news[i].rocked) {
                const BoatCast *cast = view.cast;
                BoatVec2 at = { 0 };
                for (unsigned k = 0; k < cast->boat_count; ++k)
                    if (!strcmp(cast->boats[k].id, news[i].id))
                        at = view.afloat[k].position;
                for (unsigned k = 0; k < cast->person_count; ++k)
                    if (!strcmp(cast->people[k].id, news[i].id))
                        at = (BoatVec2) { cast->people[k].spot.x, cast->people[k].spot.z };
                const float out = boat_vec2_dist(at, wall);
                *rocked += out < 60;
                printf("%s at %s, from %.0f m: %s, %.0f m off the quay\n", boat,
                    calls.places[quay->place].name, soon, news[i].id, out);
            }
    }
    CHECK(fastest > 15);
    return 0;
}

// Somebody who slows down 130 m off rocks nobody in any village, and somebody who waits until 30 m
// does.
static int manners(const char *boat)
{
    CHECK(boat_world_pack_load(
        &lofoten, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    BoatCoast coast = { 0 };
    CHECK(boat_coast_init(&coast, &lofoten.resources.map));
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    BoatPluginDiagnostic d = { 0 };
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    now = 100;
    lent = boat;
    CHECK(start_story(&coast, false) == 0);
    static BoatExplored known;
    static BoatPilot pilot;
    CHECK(boat_explored_init_sailed(&known, (BoatRect) { -2500, -4000, 8192, 8192 }));
    memset(known.seen, 0xFF, sizeof(known.seen));
    CHECK(boat_pilot_open(&pilot, &session.world, &known));
    int late = 0;
    for (unsigned i = 0; i < calls.quay_count; ++i) {
        const BoatVisitorQuay *quay = &calls.quays[i];
        const BoatVisitorQuay *from = &calls.quays[(i + 5) % calls.quay_count];
        int rocked;
        CHECK(come_in(boat, from, quay, 130, &pilot, &rocked) == 0 && !rocked);
        const char *name = calls.places[quay->place].name; // People at the water's edge.
        if (!strcmp(name, "SEILHAVN") || !strcmp(name, "SILDVIK")) {
            CHECK(come_in(boat, from, quay, 30, &pilot, &rocked) == 0);
            late += rocked;
        }
    }
    CHECK(late);
    boat_pilot_close(&pilot);
    wake_local_close(&local);
    boat_session_destroy(&session);
    lent = "";
    boat_plugin_revision_release(&revision);
    boat_coast_destroy(&coast);
    CHECK(boat_world_pack_leave(&lofoten));
    return 0;
}

static int manners_fishing(void) { return manners("fishing"); }
static int manners_plan_b(void) { return manners("plan_b"); }
static int manners_plan_a(void) { return manners("plan_a"); }

static void pilot_watch(WakeVillagePilot *pip, bool chart)
{
    wake_village_pilot_watch(pip, &session.boat, session.handling, NULL, chart, 1.f / 60,
        boat_session_time(&session), now);
}

static bool pilot_go(WakeVillagePilot *pip)
{
    return wake_village_pilot_go(pip, &session.boat, session.handling,
        wake_village_boat_shown(&village)->visual.length, boat_session_time(&session));
}

// Pip sails BOAT from Saltvika to Grytholmen and back in fast time, as the game has him do it.
static int pilot_trip(const char *boat)
{
    CHECK(boat_world_pack_load(
        &lofoten, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    BoatCoast coast = { 0 };
    CHECK(boat_coast_init(&coast, &lofoten.resources.map));
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    BoatPluginDiagnostic d = { 0 };
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    now = 100;
    lent = boat;
    CHECK(start_story(&coast, false) == 0);
    static WakeVillagePilot pip;
    BoatPilot *pilot = &pip.pilot;
    const BoatRect all = { -2500, -4000, 8192, 8192 };
    CHECK(wake_village_pilot_open(&pip, &calls, &session.world, all, "", true, now));
    // Another one knows nothing, and only watches the first leg.
    static WakeVillagePilot pupil;
    const char *path = boat[0] ? "pilot_plan_b.sailed" : "pilot_dinghy.sailed";
    const char *backup = boat[0] ? "pilot_plan_b.sailed.bak" : "pilot_dinghy.sailed.bak";
    (void)remove(path);
    (void)remove(backup);
    CHECK(wake_village_pilot_open(&pupil, &calls, &session.world, all, path, false, now));
    pilot_watch(&pupil, true);
    CHECK(!wake_village_pilot_next(&pupil, session.handling, boat_session_time(&session)));
    const Boat *b = &session.boat;
    for (int leg = 0; leg < 2; ++leg) {
        static const char *const places[] = { "GRYTHOLMEN", "SALTVIKA" };
        char line[BOAT_RADIO_TEXT] = "";
        if (leg) { // From here on it is the pupil, out of its file, and it knows one village.
            wake_village_pilot_close(&pupil);
            wake_village_pilot_close(&pip);
            CHECK(wake_village_pilot_open(&pip, &calls, &session.world, all, path, false, now));
        }
        pilot_watch(&pip, true); // The player looks at the chart.
        CHECK(!wake_village_pilot_to(&pip) && wake_village_pilot_says(&pip, line));
        CHECK(strstr(line, "Press 2") && !wake_village_pilot_says(&pip, line));
        CHECK(wake_village_pilot_next(&pip, session.handling, boat_session_time(&session)));
        CHECK(pip.to >= 0 && pip.picked && wake_village_pilot_says(&pip, line));
        CHECK(strstr(line, "Press 1") && (!leg || strstr(line, places[leg])));
        const double time = boat_session_time(&session);
        CHECK(wake_village_pilot_pick(&pip, places[leg], session.handling, time));
        pilot_watch(&pip, false);
        CHECK(pilot_go(&pip) && !boat_pilot_hands_over(pilot));
        CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "I have her"));
        CHECK(pilot->length > 1900 && pilot->length < 3600);
        local.script = &pip.script;
        bool resumed = false;
        for (int frame = 0;; ++frame) {
            if (leg && !resumed && boat_pilot_left(pilot) < pilot->length / 2) {
                // The player took over halfway, and asks him to go on: to the same place.
                const BoatVisitorQuay *to = wake_village_pilot_to(&pip);
                wake_village_pilot_stop(&pip, WAKE_PILOT_TAKEN);
                pilot_watch(&pip, false);
                CHECK(!wake_village_pilot_says(&pip, line)); // They know.
                CHECK(pilot_go(&pip) && wake_village_pilot_to(&pip) == to);
                CHECK(pilot->length < 1900);
                resumed = true;
            }
            if (frame >= 60 * 60) {
                const BoatVec2 wall = wake_village_pilot_to(&pip)->wall;
                fprintf(stderr,
                    "Stuck %.1f m from the end at %.1f,%.1f, %.1f m/s; quay %.1f,%.1f\n",
                    boat_pilot_left(pilot), b->position.x, b->position.y,
                    boat_vec2_len(b->velocity), wall.x, wall.y);
                return 1;
            }
            // As on a 60 Hz screen whose machine keeps up: only the authority's limit holds it.
            const float rate = boat_pilot_rate(pilot, 1. / 60, INFINITY, BOAT_LOCAL_MAX_GRANT);
            CHECK(rate >= 1 && rate <= 48.001f);
            boat_calls_update_pose(&calls, b, session.handling, &session.world, NULL, rate / 60,
                boat_session_time(&session));
            boat_calls_sync_handling(&calls, &village.handling);
            (void)boat_pilot_haul(pilot, b, &village.handling, 1. / 60);
            pilot_watch(&pip, false);
            if (!leg)
                pilot_watch(&pupil, false);
            if (boat_pilot_there(pilot, b))
                break;
            double accumulator = rate / 60 + .5 * BOAT_TICK_SECONDS;
            const uint64_t tick = session.tick;
            now += 1. / 60;
            CHECK(wake_local_scripted_frame(&local, &session, &objects, &accumulator, now, NULL));
            CHECK(session.tick > tick && session.tick <= tick + BOAT_LOCAL_MAX_GRANT);
            boat_pilot_note(pilot, 1. / 60, (unsigned)(session.tick - tick), 0);
            if (b->motion_state == BOAT_CAPSIZED
                || !boat_handling_clear(
                    b, &session.world, session.handling, boat_session_time(&session))) {
                fprintf(stderr, "Wrecked %.0f m from the quay at %.0f,%.0f\n",
                    boat_pilot_left(pilot), b->position.x, b->position.y);
                return 1;
            }
            const BoatConvoyWater water = { &lofoten.resources.map, lofoten.world.life };
            const BoatCargoWorkboat *hull = wake_village_boat_shown(&village);
            const BoatConvoyPlayer player
                = { b->position, b->heading, hull->visual.length, hull->visual.beam };
            boat_convoy_update(&convoy, &calls.cast, &water, player, boat_session_time(&session));
        }
        printf("%s leg %d: %.0f m in %.1f s for %.0f simulated, up to %.1fx\n",
            boat[0] ? boat : "dinghy", leg, pilot->length, pilot->real, pilot->simulated,
            pilot->fastest);
        CHECK(pilot->real > 8 && pilot->real < 40 && pilot->fastest > 4);
        // The gate is 28 m off, and he may end 10 m before it.
        CHECK(boat_vec2_dist(b->position, wake_village_pilot_to(&pip)->wall) < 39);
        wake_village_pilot_stop(&pip, WAKE_PILOT_THERE);
        CHECK(!wake_village_pilot_to(&pip) && !wake_village_pilot_says(&pip, line));
    }
    wake_village_pilot_close(&pip);
    (void)remove(path);
    (void)remove(backup);
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    boat_coast_destroy(&coast);
    return 0;
}

static int pilot_dinghy(void) { return pilot_trip(""); }
static int pilot_plan_b(void) { return pilot_trip("plan_b"); }
static int pilot_plan_a(void) { return pilot_trip("plan_a"); }

static int sailing_en(void) { return round_trip("en"); }
static int sailing_sv(void) { return round_trip("sv"); }

int main(int argc, char **argv)
{
    static const TestCase cases[] = { SLOW_CASE(change), SLOW_CASE(fishing), SLOW_CASE(racer),
        SLOW_CASE(handling), { "camera", camera, false }, SLOW_CASE(swell),
        SLOW_CASE(manners_fishing), SLOW_CASE(manners_plan_b), SLOW_CASE(manners_plan_a),
        SLOW_CASE(mooring), SLOW_CASE(spray), SLOW_CASE(overnight), SLOW_CASE(sailing_en),
        SLOW_CASE(pilot_dinghy), SLOW_CASE(pilot_plan_b), SLOW_CASE(pilot_plan_a),
        SLOW_CASE(sailing_sv) };
    int result = test_cases_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
    test_worlds_close();
    return result;
}
