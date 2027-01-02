// Pip at the wheel in HALVFEM: what he knows, the ways he finds and how he sails them.
#include "core/boat_coast.h"
#include "core/boat_helm.h"
#include "core/boat_math.h"
#include "core/boat_pilot.h"
#include "core/boat_quay.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_service.h"
#include "core/waterfront_traffic.h"
#include "plugins/boat_plugin_catalog.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_calls.h"
#include "session/boat_session.h"
#include "support/boat_test_cases.h"
#include "wake_velocity/wake_village_boat.h"
#include "wake_velocity/wake_village_pilot.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static BoatWorldPack lofoten;
static BoatCoast coast;
static BoatPluginRevision revision;
static BoatCalls calls;
static BoatSession session;
static WakeVillageBoat village;
static BoatExplored known;
static BoatPilot pilot;

static int begin(const char *boat)
{
    CHECK(boat_world_pack_load(
        &lofoten, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    CHECK(boat_coast_init(&coast, &lofoten.resources.map));
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    BoatPluginDiagnostic d = { 0 };
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    CHECK(boat_calls_start(&calls, &revision, &lofoten.world, NULL));
    calls.rescue = true;
    boat_calls_begin(&calls);
    snprintf(calls.objective.boat, sizeof(calls.objective.boat), "%s", boat);
    boat_session_init(
        &session, &lofoten.resources, (BoatWater) { .swell_scale = 1, .coast = &coast });
    wake_village_boat_resume(&village, &session, &calls);
    CHECK(boat_calls_bind_world(&calls, &session.world) == 12);
    const BoatRect all = { -2500, -4000, 8192, 8192 };
    CHECK(boat_explored_init_sailed(&known, all));
    CHECK(boat_pilot_open(&pilot, &session.world, &known));
    return 0;
}

static void end(void)
{
    boat_pilot_close(&pilot);
    boat_session_destroy(&session);
    boat_plugin_revision_release(&revision);
    boat_coast_destroy(&coast);
    (void)boat_world_pack_leave(&lofoten);
}

static void forget(void)
{
    memset(known.seen, 0, sizeof(known.seen));
    known.looked = false;
    known.count = 0;
}

static BoatVec2 gate_of(const BoatVisitorQuay *q, double time)
{
    return boat_pilot_gate(q, &session.world, session.handling, time);
}

typedef struct {
    float metres, seconds, roll, least; // LEAST: metres to the nearest hull that was under way.
    unsigned touched;
    bool handed; // He left the rest, and the track, to the player.
} Trip;

static float to_others(const Boat *b, double time)
{
    const BoatSceneDefinition *life = lofoten.world.life;
    float least = INFINITY;
    for (unsigned n = 0; life->traffic_present && n < life->traffic.actor_count; ++n) {
        if (waterfront_service_for_route(life, n) >= 0)
            continue;
        const WaterfrontVesselMotion m
            = waterfront_traffic_motion_routes(&life->traffic, (int)n, time);
        const BoatModelSpec spec = waterfront_traffic_spec_routes(&life->traffic, (int)n);
        least = fminf(least,
            hypotf(-m.position.x - b->position.x, m.position.z - b->position.y) - spec.length / 2);
    }
    for (unsigned n = 0; life->services_present && n < life->vessel_count; ++n) {
        WaterfrontServiceHull h;
        if (waterfront_service_hull(life, n, time, &h))
            least = fminf(least,
                hypotf(-h.position.x - b->position.x, h.position.z - b->position.y)
                    - h.spec.length / 2);
    }
    return least;
}

// Sail the track that is laid for FAR metres, from TIME. Nothing may be touched on the way.
static int sail(const char *boat, float far, Boat *b, double *time, Trip *trip)
{
    const BoatCargoWorkboat *hull = wake_village_boat_shown(&village);
    boat_pilot_start(
        &pilot, b, session.handling, wake_village_pilot_cruise(boat), hull->visual.length, *time);
    *trip = (Trip) { .metres = pilot.until, .least = INFINITY };
    const double from = *time;
    unsigned ticks = 0;
    while (!boat_pilot_there(&pilot, b) && pilot.done < far) {
        // As in the game, between two frames.
        if (ticks++ % 2 == 0)
            (void)boat_pilot_haul(&pilot, b, &village.handling, 2 * BOAT_TICK_SECONDS);
        boat_step_handling(
            b, &session.world, *time, boat_pilot_helm(&pilot, b, *time), session.handling);
        *time += BOAT_TICK_SECONDS;
        trip->roll = fmaxf(trip->roll, fabsf(remainderf(b->roll, 2 * BOAT_PI)));
        if (fmod(*time, .25) < BOAT_TICK_SECONDS) {
            trip->least = fminf(trip->least, to_others(b, *time));
            trip->touched += !boat_handling_clear(b, &session.world, session.handling, *time);
        }
        if (b->motion_state == BOAT_CAPSIZED || boat_pilot_stuck(&pilot)
            || *time - from > 200 + 4 * trip->metres / wake_village_pilot_cruise(boat)) {
            fprintf(stderr, "%s at %.0f,%.0f, %.0f m of %.0f left after %.0f s\n",
                b->motion_state == BOAT_CAPSIZED ? "Capsized" : "Stuck", b->position.x,
                b->position.y, boat_pilot_left(&pilot), trip->metres, *time - from);
            boat_pilot_stop(&pilot);
            return 1;
        }
    }
    trip->seconds = (float)(*time - from);
    trip->handed = far == INFINITY && boat_pilot_hands_over(&pilot);
    if (!trip->handed)
        boat_pilot_stop(&pilot);
    return 0;
}

// A boat tied up at QUAY, as a player's is when it casts off.
static int tied_up(const BoatVisitorQuay *quay, bool turned, double time, Boat *b)
{
    boat_session_respawn(&session);
    *b = session.boat;
    CHECK(boat_quay_berth_pose(quay, &session.world, session.handling,
        quay->heading + (turned ? BOAT_PI : 0), time, &b->position, &b->heading));
    const BoatWaterSample w = boat_water_query_borrowed(&session.world.water, b->position, time);
    b->height = w.height;
    b->vertical_velocity = w.velocity.y;
    b->velocity = (BoatVec2) { 0, 0 };
    return 0;
}

// Know only the water along the shortest way to GATE, whatever the sea there, as if a player had
// once sailed it.
static int learn(BoatVec2 from, BoatVec2 gate)
{
    const size_t cells = (size_t)known.columns * (size_t)known.rows;
    const float swell = session.world.water.swell_scale;
    memset(known.seen, 0xFF, sizeof(known.seen));
    memset(pilot.sea, 0, cells);
    session.world.water.swell_scale = 0;
    const bool laid = boat_pilot_survey(&pilot, from) && boat_pilot_lay(&pilot, gate);
    session.world.water.swell_scale = swell;
    memset(pilot.sea, 0, cells);
    CHECK(laid);
    forget();
    unsigned k = 1;
    for (float on = 0; on < pilot.length; on += 4) {
        while (k + 1 < pilot.count && pilot.along[k] < on)
            ++k;
        const float t = (on - pilot.along[k - 1]) / (pilot.along[k] - pilot.along[k - 1]);
        boat_explored_look(&known, boat_vec2_lerp(pilot.track[k - 1], pilot.track[k], t));
    }
    boat_explored_look(&known, pilot.track[pilot.count - 1]);
    return 0;
}

// To where it has been calm for 200 m, further on along the track, or to its end.
static int past_heavy_sea(Boat *b, double time)
{
    float on = pilot.until, calm = 0;
    BoatVec2 position = b->position, next = position;
    unsigned k = 1;
    for (bool heavy = false; on < pilot.length && !(heavy && calm >= 200); on += 8) {
        while (k + 1 < pilot.count && pilot.along[k] < on)
            ++k;
        const float t = (on - pilot.along[k - 1]) / (pilot.along[k] - pilot.along[k - 1]);
        position = boat_vec2_lerp(pilot.track[k - 1], pilot.track[k], t);
        next = pilot.track[k];
        const float swell = boat_pilot_swell(&pilot, position);
        heavy |= swell > BOAT_PILOT_WILD;
        calm = swell < BOAT_PILOT_CALM ? calm + 8 : 0;
    }
    const BoatVec2 way = boat_vec2_sub(next, position);
    b->position = position;
    b->heading = atan2f(way.x, -way.y);
    b->velocity = (BoatVec2) { 0, 0 };
    b->height = boat_water_query_borrowed(&session.world.water, position, time).height;
    boat_pilot_stop(&pilot);
    return 0;
}

// Every way from the quays that are N modulo OF to all others, over water that is all known.
static int all_pairs(const char *boat, int part, int parts, bool narrow)
{
    CHECK(begin(boat) == 0);
    memset(known.seen, 0xFF, sizeof(known.seen));
    int failed = 0, trips = 0, pair = 0;
    double time = 100;
    for (unsigned i = 0; i < calls.quay_count; ++i) {
        const BoatVisitorQuay *from = &calls.quays[i];
        if (!from->valid)
            continue;
        for (unsigned j = i; j < calls.quay_count; ++j) { // Turned round every other time.
            const BoatVisitorQuay *to = &calls.quays[j];
            if (j == i || !to->valid)
                continue;
            if (pair++ % parts != part)
                continue;
            Boat b;
            Trip trip;
            time += 37;
            const double began = time; // Meet the others elsewhere each time.
            CHECK(tied_up(from, trips % 2, time, &b) == 0);
            if (narrow)
                CHECK(learn(b.position, gate_of(to, time)) == 0);
            CHECK(boat_pilot_survey(&pilot, b.position));
            if (!boat_pilot_lay(&pilot, gate_of(to, time))) {
                fprintf(stderr, "No way %s to %s\n", calls.places[from->place].name,
                    calls.places[to->place].name);
                ++failed;
                continue;
            }
            ++trips;
            int bad = sail(boat, INFINITY, &b, &time, &trip), handed = 0;
            while (!bad && trip.handed) { // The player takes it past there.
                CHECK(past_heavy_sea(&b, time) == 0);
                if (!boat_pilot_survey(&pilot, b.position)
                    || !boat_pilot_lay(&pilot, gate_of(to, time))) {
                    bad = 1;
                    break;
                }
                const Trip before = trip;
                bad = sail(boat, INFINITY, &b, &time, &trip);
                trip.metres += before.metres;
                trip.seconds += before.seconds;
                trip.roll = fmaxf(trip.roll, before.roll);
                trip.least = fminf(trip.least, before.least);
                trip.touched += before.touched;
                ++handed;
            }
            printf("%-11s %-11s %5.0f m %5.0f s roll %2.0f other %4.0f m handed %d from %.3f%s\n",
                calls.places[from->place].name, calls.places[to->place].name, trip.metres,
                trip.seconds, trip.roll / BOAT_DEG2RAD, trip.least, handed, began,
                bad ? " FAILED"
                    : trip.touched ? " TOUCHED"
                                   : "");
            failed += bad || trip.touched;
        }
    }
    printf("%d trips, %d failed\n", trips, failed);
    end();
    return failed != 0;
}

// Across the two roughest waters, on sixteen headings and at four times: how many capsize.
static int rough(const char *boat, int part, int parts, int runs)
{
    static const BoatVec2 middles[] = { { 850, -300 }, { 4300, 1500 } };
    CHECK(begin(boat) == 0);
    memset(known.seen, 0xFF, sizeof(known.seen));
    int over = 0, sailed = 0;
    for (int n = 0; n < runs; ++n) {
        if (n % parts != part)
            continue;
        const float heading = (float)(n / 2 % 16) * BOAT_PI / 8;
        const BoatVec2 way = { sinf(heading), -cosf(heading) }, mid = middles[n % 2];
        Boat b;
        CHECK(tied_up(&calls.quays[0], false, 100, &b) == 0);
        double time = 100 + 41.3 * (n / 32);
        b.position = boat_vec2_sub(mid, boat_vec2_scale(way, 200));
        b.heading = heading;
        b.velocity = boat_vec2_scale(way, 4);
        b.height = boat_water_query_borrowed(&session.world.water, b.position, time).height;
        pilot.track[0] = b.position;
        pilot.track[1] = boat_vec2_add(mid, boat_vec2_scale(way, 200));
        pilot.along[0] = 0;
        pilot.length = pilot.until = pilot.along[1] = 400;
        pilot.count = 2;
        pilot.done = 0;
        Trip trip;
        ++sailed;
        over += sail(boat, 380, &b, &time, &trip) != 0;
    }
    printf("%d of %d over\n", over, sailed);
    end();
    return over != 0;
}

// Casting off from every quay, lying either way, for every other village.
static int departures(const char *boat)
{
    CHECK(begin(boat) == 0);
    memset(known.seen, 0xFF, sizeof(known.seen));
    int failed = 0, trips = 0;
    double time = 100;
    for (unsigned i = 0; i < 2 * calls.quay_count; ++i) {
        const BoatVisitorQuay *from = &calls.quays[i / 2];
        Boat tied;
        CHECK(tied_up(from, i % 2, time, &tied) == 0);
        CHECK(boat_pilot_survey(&pilot, tied.position));
        for (unsigned j = 0; j < calls.quay_count; ++j) {
            const BoatVisitorQuay *to = &calls.quays[j];
            if (to == from)
                continue;
            time += 37;
            Boat b = tied;
            Trip trip;
            CHECK(boat_pilot_lay(&pilot, gate_of(to, time)));
            const int bad = sail(boat, 90, &b, &time, &trip);
            ++trips;
            failed += bad || trip.touched;
            if (bad || trip.touched || trip.seconds > 60)
                printf("%-11s %s for %-11s %3.0f s %s touched %u\n", calls.places[from->place].name,
                    i % 2 ? "turned" : "", calls.places[to->place].name, trip.seconds,
                    bad ? "FAILED" : "", trip.touched);
        }
    }
    printf("%d departures, %d failed\n", trips, failed);
    end();
    return failed != 0;
}

// Which cells there are round each gate, and which quays the others can be reached from.
static int chart(void)
{
    CHECK(begin("fishing") == 0);
    memset(known.seen, 0xFF, sizeof(known.seen));
    for (unsigned i = 0; i < calls.quay_count; ++i) {
        const BoatVisitorQuay *q = &calls.quays[i];
        const BoatVec2 g = gate_of(q, 100);
        const bool found = boat_pilot_survey(&pilot, g);
        int cells = 0, reached = 0;
        for (int c = 0; c < known.columns * known.rows; ++c)
            cells += isfinite(pilot.cost[c]);
        for (unsigned j = 0; found && j < calls.quay_count; ++j)
            reached += boat_pilot_reaches(&pilot, gate_of(&calls.quays[j], 100));
        float room = 0;
        while (room < 60 && boat_map_water(&lofoten.resources.map, g, room))
            room += .5f;
        printf("%-11s wall %.0f,%.0f gate %.0f,%.0f room %.1f cells %d reaches %d\n",
            calls.places[q->place].name, q->wall.x, q->wall.y, g.x, g.y, room, cells, reached);
    }
    end();
    return 0;
}

static const BoatVisitorQuay *quay_at(const char *name)
{
    for (unsigned i = 0; i < calls.quay_count; ++i)
        if (!strcmp(calls.places[calls.quays[i].place].name, name))
            return &calls.quays[i];
    return NULL;
}

// He knows the way to where the player has been, and to nowhere else.
static int learned(void)
{
    CHECK(begin("fishing") == 0);
    const BoatVisitorQuay *from = quay_at("SALTVIKA"), *to = quay_at("BÅTVIK");
    CHECK(from && to);
    Boat b;
    CHECK(tied_up(from, false, 100, &b) == 0);
    boat_explored_look(&known, b.position);
    CHECK(boat_pilot_survey(&pilot, b.position));
    CHECK(
        !boat_pilot_reaches(&pilot, gate_of(to, 100)) && !boat_pilot_lay(&pilot, gate_of(to, 100)));
    CHECK(learn(b.position, gate_of(to, 100)) == 0);
    CHECK(boat_pilot_survey(&pilot, b.position));
    unsigned reached = 0;
    for (unsigned i = 0; i < calls.quay_count; ++i)
        reached += boat_pilot_reaches(&pilot, gate_of(&calls.quays[i], 100));
    printf("%u quays known\n", reached);
    CHECK(boat_pilot_reaches(&pilot, gate_of(to, 100)) && reached < calls.quay_count / 2);
    end();
    return 0;
}

// A short trip over no more than the water that the player knows. Halfway the player takes the
// wheel for a while, and then gives it back.
static int short_trip(const char *boat)
{
    CHECK(begin(boat) == 0);
    const BoatVisitorQuay *from = quay_at("SALTVIKA"), *to = quay_at("BÅTVIK");
    double time = 400;
    Boat b;
    Trip trip;
    CHECK(tied_up(from, false, time, &b) == 0);
    CHECK(learn(b.position, gate_of(to, time)) == 0);
    CHECK(boat_pilot_survey(&pilot, b.position) && boat_pilot_lay(&pilot, gate_of(to, time)));
    CHECK(sail(boat, pilot.length / 2, &b, &time, &trip) == 0 && !trip.touched);
    for (int n = 0; n < 5 * 120; ++n) {
        boat_step_handling(&b, &session.world, time,
            boat_helm_input(&b, (BoatInput) { 0 }, .4f, .5f), session.handling);
        time += BOAT_TICK_SECONDS;
        boat_explored_look(&known, b.position);
    }
    CHECK(boat_pilot_survey(&pilot, b.position) && boat_pilot_lay(&pilot, gate_of(to, time)));
    CHECK(sail(boat, INFINITY, &b, &time, &trip) == 0 && !trip.touched);
    CHECK(boat_vec2_dist(b.position, gate_of(to, time)) < 30);
    printf("%.0f m, roll %.0f\n", trip.metres, trip.roll / BOAT_DEG2RAD);
    end();
    return 0;
}

// A heavy sea on the way is the player's. He says so, does not want it, and offers again after it.
static int hands_over(void)
{
    CHECK(begin("fishing") == 0);
    static WakeVillagePilot pip;
    const BoatRect all = { -2500, -4000, 8192, 8192 };
    char line[BOAT_RADIO_TEXT];
    double time = 400;
    Boat b;
    CHECK(wake_village_pilot_open(&pip, &calls, &session.world, all, "", true, 0));
    CHECK(tied_up(quay_at("SALTVIKA"), false, time, &b) == 0);
    wake_village_pilot_watch(&pip, &b, session.handling, NULL, false, .1f, time, 0);
    CHECK(wake_village_pilot_pick(&pip, "KIRKEVIK", session.handling, time));
    const float length = wake_village_boat_shown(&village)->visual.length;
    CHECK(wake_village_pilot_go(&pip, &b, session.handling, length, time));
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "I have her"));
    const float way = pip.pilot.length;
    CHECK(boat_pilot_hands_over(&pip.pilot) && boat_pilot_left(&pip.pilot) < way - 300);
    while (!boat_pilot_there(&pip.pilot, &b)) {
        CHECK(time < 2000 && b.motion_state != BOAT_CAPSIZED);
        (void)boat_pilot_haul(&pip.pilot, &b, &village.handling, BOAT_TICK_SECONDS);
        boat_step_handling(
            &b, &session.world, time, boat_pilot_helm(&pip.pilot, &b, time), session.handling);
        time += BOAT_TICK_SECONDS;
    }
    CHECK(boat_pilot_swell(&pip.pilot, b.position) < BOAT_PILOT_WILD);
    wake_village_pilot_stop(&pip, WAKE_PILOT_THERE);
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "yours, skipper"));
    for (int n = 0; n < 100; ++n) // It does not nag while the boat lies there.
        wake_village_pilot_watch(&pip, &b, session.handling, NULL, false, .1f, time, 0);
    CHECK(!wake_village_pilot_says(&pip, line));
    CHECK(!wake_village_pilot_go(&pip, &b, session.handling, length, time));
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "Too rough"));

    b.position = (BoatVec2) { 850, -460 }; // The roughest there is, and then beyond all of it.
    wake_village_pilot_watch(&pip, &b, session.handling, NULL, false, .1f, time, 0);
    CHECK(!wake_village_pilot_go(&pip, &b, session.handling, length, time));
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "Too rough"));
    CHECK(wake_village_pilot_to(&pip) == quay_at("KIRKEVIK")); // Still where they are going.
    b.position = gate_of(quay_at("SEILHAVN"), time); // In the lee, and a calm way off.
    pip.to = (int)(quay_at("SILDVIK") - calls.quays);
    for (int n = 0; n < 60; ++n)
        wake_village_pilot_watch(&pip, &b, session.handling, NULL, false, .1f, time, 0);
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "steer to SILDVIK"));
    CHECK(wake_village_pilot_go(&pip, &b, session.handling, length, time));
    CHECK(!boat_pilot_hands_over(&pip.pilot));
    wake_village_pilot_close(&pip);
    end();
    return 0;
}

// Odd has moved his nets on the way from Båtvik. Pip stops before him, also in a skip, does not
// skip while somebody like that is under way, and steers nothing that the package keeps from him.
static int story_trip(void)
{
    CHECK(begin("fishing") == 0);
    static WakeVillagePilot pip;
    static BoatCastAfloat afloat[BOAT_CAST_BOATS];
    const BoatRect all = { -2500, -4000, 8192, 8192 };
    char line[BOAT_RADIO_TEXT];
    double time = 400;
    Boat b;
    CHECK(wake_village_pilot_open(&pip, &calls, &session.world, all, "", true, 0));
    CHECK(tied_up(quay_at("BÅTVIK"), false, time, &b) == 0);
    const BoatCast *cast = calls.cast.cast;
    unsigned odd = 0;
    while (odd < cast->boat_count && strcmp(cast->boats[odd].id, "sprat"))
        ++odd;
    CHECK(odd < cast->boat_count && calls.objective.boat_count < BOAT_PLUGIN_BOATS);
    BoatCastAfloat *nets = &afloat[odd];
    *nets = (BoatCastAfloat) { .shown = true, .position = cast->boats[odd].berths[1].position };
    BoatPluginBoat *order = &calls.objective.boats[calls.objective.boat_count++];
    *order = (BoatPluginBoat) { .id = "sprat", .order = { .errand = BOAT_CAST_LIES }, .near = 85 };
    const float length = wake_village_boat_shown(&village)->visual.length;

    wake_village_pilot_watch(&pip, &b, session.handling, afloat, false, .1f, time, 0);
    CHECK(wake_village_pilot_pick(&pip, "SALTVIKA", session.handling, time));
    strcpy(calls.objective.pilot_held, "Not with soup.");
    CHECK(!wake_village_pilot_go(&pip, &b, session.handling, length, time));
    CHECK(wake_village_pilot_says(&pip, line) && !strcmp(line, "Not with soup."));
    CHECK(!wake_village_pilot_next(&pip, session.handling, time));
    CHECK(wake_village_pilot_says(&pip, line) && !strcmp(line, "Not with soup."));
    memset(calls.objective.pilot_held, 0, sizeof(calls.objective.pilot_held));

    CHECK(wake_village_pilot_go(&pip, &b, session.handling, length, time));
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "I have her"));
    CHECK(pip.pilot.meets && boat_pilot_hands_over(&pip.pilot));
    float heading;
    const float off = boat_vec2_dist(boat_pilot_end(&pip.pilot, &heading), nets->position);
    CHECK(off > 55 && off < 85); // A skip comes out here, where they meet.
    nets->speed = 5;
    CHECK(!wake_village_pilot_may_skip(&pip));
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "who that is"));
    nets->speed = 0;
    CHECK(wake_village_pilot_may_skip(&pip));
    while (!boat_calls_meet(&calls, &b, afloat)) {
        CHECK(time < 2000 && !boat_pilot_there(&pip.pilot, &b));
        (void)boat_pilot_haul(&pip.pilot, &b, &village.handling, BOAT_TICK_SECONDS);
        boat_step_handling(
            &b, &session.world, time, boat_pilot_helm(&pip.pilot, &b, time), session.handling);
        time += BOAT_TICK_SECONDS;
    }
    wake_village_pilot_stop(&pip, WAKE_PILOT_MET);
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "Somebody ahead"));
    CHECK(wake_village_pilot_to(&pip) == quay_at("SALTVIKA"));
    b.position = gate_of(quay_at("SKJÆRVIK"), time); // Well past him.
    pip.to = (int)(quay_at("FISKEVÆR") - calls.quays);
    for (int n = 0; n < 60; ++n)
        wake_village_pilot_watch(&pip, &b, session.handling, afloat, false, .1f, time, 0);
    CHECK(wake_village_pilot_says(&pip, line) && strstr(line, "That went well"));
    wake_village_pilot_close(&pip);
    end();
    return 0;
}

static BoatVec2 on_track(float metres)
{
    unsigned k = 1;
    while (k + 1 < pilot.count && pilot.along[k] < metres)
        ++k;
    return boat_vec2_lerp(pilot.track[k - 1], pilot.track[k],
        (metres - pilot.along[k - 1]) / (pilot.along[k] - pilot.along[k - 1]));
}

static bool clear_way(BoatVec2 from, BoatVec2 to)
{
    for (float t = 0; t <= 1; t += .1f)
        if (!boat_map_water(&lofoten.resources.map, boat_vec2_lerp(from, to, t), 2.5f))
            return false;
    return true;
}

// Like a player with a hurry and a chart: THROTTLE along the track to the gate, and then slowly in.
// SECONDS go by from the cast-off until the boat lies still beside the quay, and FLOWN metres in
// the longest leap of .4 s or more, as boat.leapt has them.
static int by_hand(const char *from, const char *to, const char *boat, float throttle,
    double *seconds, float *flown)
{
    CHECK(begin(boat) == 0);
    const BoatVisitorQuay *q = quay_at(to);
    double time = 400;
    Boat b;
    CHECK(tied_up(quay_at(from), false, time, &b) == 0);
    memset(known.seen, 0xFF, sizeof(known.seen));
    CHECK(boat_pilot_survey(&pilot, b.position) && boat_pilot_lay(&pilot, gate_of(q, time)));
    boat_pilot_start(&pilot, &b, session.handling, wake_village_pilot_cruise(boat),
        wake_village_boat_shown(&village)->visual.length, time);
    const BoatVec2 wall = boat_vec2_add(q->wall, boat_vec2_scale(q->outward, 4));
    const double start = time;
    float done = 0, air = 0, off = 0;
    *flown = 0;
    for (bool there = false; !there;) {
        CHECK(time - start < 900 && b.motion_state != BOAT_CAPSIZED);
        const float speed = boat_vec2_len(b.velocity), left = pilot.length - done;
        BoatInput in;
        if (pilot.active) { // He takes her off the quay.
            (void)boat_pilot_haul(&pilot, &b, &village.handling, BOAT_TICK_SECONDS);
            in = boat_pilot_helm(&pilot, &b, time);
            done = pilot.done;
            pilot.active = done < 40;
        } else {
            BoatVec2 on = wall;
            for (float next = done; next < fminf(pilot.length, done + 20); ++next)
                if (boat_vec2_dist(on_track(next), b.position) < 14)
                    done = next;
            if (left > 6) { // No corner is cut over the land inside it.
                float look = 6 + 1.1f * speed;
                do
                    on = on_track(fminf(pilot.length, done + look));
                while ((look -= 2) > 6 && !clear_way(b.position, on));
            }
            const BoatVec2 d = boat_vec2_sub(on, b.position);
            const float error = remainderf(atan2f(d.x, -d.y) - b.heading, 2 * BOAT_PI);
            const float target = left > 6 ? fminf(5, 1.3f + .1f * left)
                                          : boat_clamp(.15f * boat_vec2_len(d), 1, 2);
            const float gas = left > 60
                ? throttle
                : fminf(throttle, boat_clamp(.08f * target + .6f * (target - speed), 0, 1));
            in = boat_helm_input(
                &b, (BoatInput) { 0 }, gas, boat_clamp(3 * error - .7f * b.yaw_velocity, -1, 1));
            there = left <= 6 && boat_vec2_dist(wall, b.position) < 8 && speed < 1.5f;
        }
        boat_step_handling(&b, &session.world, time, in, session.handling);
        time += BOAT_TICK_SECONDS;
        const bool up = b.motion_state == BOAT_AIRBORNE;
        air = up ? air + (float)BOAT_TICK_SECONDS : 0;
        off = up ? off + boat_vec2_len(b.velocity) * (float)BOAT_TICK_SECONDS : 0;
        if (air >= BOAT_CALLS_LEAP)
            *flown = fmaxf(*flown, off);
    }
    *seconds = time - start + 4; // And the lines, and somebody to come down.
    printf("%s in %s at %.0f%%: %.0f m in %.0f s, %.0f m through the air at once\n", to,
        boat[0] ? boat : "dinghy", 100 * throttle, pilot.length, *seconds, *flown);
    end();
    return 0;
}

// The soup stays hot for as long as `warm` in modules/favours.lua says: a mistake or a way round
// is allowed in HALV FEM, PLAN B makes it when sailed well, and nobody does who dawdles.
static int soup(void)
{
    const double hot = 195;
    double s = 0;
    float flown;
    CHECK(by_hand("GRYTHOLMEN", "SKJÆRVIK", "fishing", 1, &s, &flown) == 0 && s < hot - 45);
    CHECK(by_hand("GRYTHOLMEN", "SKJÆRVIK", "fishing", .4f, &s, &flown) == 0 && s > hot + 15);
    CHECK(by_hand("GRYTHOLMEN", "SKJÆRVIK", "plan_b", 1, &s, &flown) == 0 && s < hot - 15);
    CHECK(by_hand("GRYTHOLMEN", "SKJÆRVIK", "plan_b", .7f, &s, &flown) == 0 && s > hot);
    CHECK(by_hand("GRYTHOLMEN", "SKJÆRVIK", "plan_a", 1, &s, &flown) == 0 && s < hot - 80);
    CHECK(by_hand("GRYTHOLMEN", "SKJÆRVIK", "", 1, &s, &flown) == 0 && s > hot + 120);
    return 0;
}

static bool answer(const char *id)
{
    const BoatPluginQuay *q = boat_calls_quay(&calls);
    for (unsigned i = 0; calls.open && q && i <= q->row_count; ++i) {
        if (calls.selected < q->row_count && !strcmp(q->rows[calls.selected].id, id)) {
            (void)boat_calls_input(&calls, (BoatCallsInput) { .confirm = true });
            boat_calls_update(
                &calls, lofoten.world.places[0].position, 0, BOAT_WATERBORNE, NULL, 0);
            return true;
        }
        (void)boat_calls_input(&calls, (BoatCallsInput) { .down = true });
    }
    return false;
}

// Runs against the open swell with the wedding cake, each up to 800 m long: at FULL all the
// way, and then at EASED from when Pip has warned. How many cakes are lower afterwards?
static int against_the_swell(const char *boat, float throttle, bool eases, float eased, int *broken)
{
    static const BoatVec2 open_sea[] = { { 5170, -1850 }, { 3864, -1044 } };
    static const float headings[2][3] = { { 180, 202.5f, 270 }, { 180, 225, 270 } };
    *broken = 0;
    CHECK(begin(boat) == 0);
    const BoatHandling handling = *session.handling;
    const BoatVisitorQuay quay = calls.quays[0];
    for (int run = 0; run < 6; ++run) {
        const double set_out = 400 + run * 71;
        double time = set_out;
        Boat b;
        CHECK(tied_up(&quay, false, time, &b) == 0);
        // The same people, but out at sea rather than at a quay that one has to tie up at.
        CHECK(boat_calls_start(&calls, &revision, &lofoten.world, NULL));
        calls.rescue = calls.eager = true;
        const BoatArchipelagoPlace *home = NULL;
        for (size_t i = 0; i < lofoten.world.place_count; ++i)
            if (!strcmp(lofoten.world.places[i].name, "KIRKEVIK"))
                home = &lofoten.world.places[i];
        CHECK(home);
        for (int i = 0; i < 20; ++i)
            boat_calls_update(&calls, home->position, 0, BOAT_WATERBORNE, NULL, .1);
        CHECK(answer("help") && answer("yes") && answer("bye"));
        CHECK(
            boat_calls_aboard(&calls) && !strcmp(boat_calls_aboard(&calls)->label, "WEDDING CAKE"));
        char line[BOAT_PLUGIN_RADIO_TEXT];

        const int spot = run % 2;
        const float heading = headings[spot][run / 2] * BOAT_DEG2RAD;
        const BoatVec2 dir = { sinf(heading), -cosf(heading) };
        b.position = open_sea[spot];
        for (int back = 0; back < 100; ++back) {
            const BoatVec2 p = boat_vec2_sub(b.position, boat_vec2_scale(dir, 5));
            if (!boat_map_water(&lofoten.resources.map, p, 14))
                break;
            b.position = p;
        }
        b.heading = heading;
        b.velocity = boat_vec2_scale(dir, 5);
        b.height = boat_water_query_borrowed(&session.world.water, b.position, time).height;
        const BoatVec2 start = b.position;
        boat_calls_update(&calls, b.position, 20, BOAT_WATERBORNE, NULL, 15);
        (void)boat_calls_radio(&calls, line);
        bool warned = false, told = false;
        unsigned ticks = 0;
        for (float gas = throttle; boat_vec2_dist(start, b.position) < 800 && time < set_out + 200
            && boat_map_water(&lofoten.resources.map, b.position, 12);) {
            boat_step_handling(&b, &session.world, time,
                boat_helm_input(&b, (BoatInput) { 0 }, gas, 0), &handling);
            time += BOAT_TICK_SECONDS;
            if (++ticks % 2)
                continue; // Once a frame, as in the game.
            boat_calls_update(&calls, b.position, boat_vec2_len(b.velocity), b.motion_state, NULL,
                2 * BOAT_TICK_SECONDS);
            const bool lower = strcmp(boat_calls_aboard(&calls)->label, "WEDDING CAKE");
            if (boat_calls_radio(&calls, line)) {
                warned |= strstr(line, "Ease off") != NULL;
                told |= strstr(line, "land after us") != NULL;
                gas = eases && warned ? eased : gas;
            }
            CHECK(!lower || warned); // Never without a word before.
            CHECK(!told || lower);
        }
        *broken += strcmp(boat_calls_aboard(&calls)->label, "WEDDING CAKE") != 0;
    }
    end();
    printf("%s at %.0f%%%s: %d of 6 cakes lower\n", boat, 100 * throttle, eases ? ", eased" : "",
        *broken);
    return 0;
}

static int cake(void)
{
    int broken = 0;
    CHECK(against_the_swell("fishing", 1, false, 1, &broken) == 0 && broken >= 4);
    CHECK(against_the_swell("plan_a", 1, false, 1, &broken) == 0 && broken >= 4);
    CHECK(against_the_swell("fishing", 1, true, .25f, &broken) == 0 && broken <= 1);
    CHECK(against_the_swell("plan_a", 1, true, .12f, &broken) == 0 && broken <= 1);
    // The sheltered way: HALV FEM may hurry, and PLAN A need not crawl. No leap is long enough to
    // spoil anything; `leapt` in the package's main.lua has 20 m.
    double s;
    float flown;
    CHECK(by_hand("KIRKEVIK", "HAVNHOLMEN", "fishing", 1, &s, &flown) == 0 && flown < 18);
    CHECK(by_hand("KIRKEVIK", "HAVNHOLMEN", "plan_a", .5f, &s, &flown) == 0 && flown < 18);
    return 0;
}

static int short_dinghy(void) { return short_trip(""); }
static int short_fishing(void) { return short_trip("fishing"); }
static int short_plan_b(void) { return short_trip("plan_b"); }
static int short_plan_a(void) { return short_trip("plan_a"); }
static int rough_dinghy(void) { return rough("", 0, 1, 12); }
static int rough_plan_b(void) { return rough("plan_b", 0, 1, 24); }
static int rough_plan_a(void) { return rough("plan_a", 0, 1, 24); }

// By hand, as they take minutes: BOAT PART PARTS [narrow|rough], BOAT departures, or chart.
int main(int argc, char **argv)
{
    static const TestCase cases[] = { SLOW_CASE(learned), SLOW_CASE(hands_over),
        SLOW_CASE(story_trip), SLOW_CASE(soup), SLOW_CASE(cake), SLOW_CASE(short_dinghy),
        SLOW_CASE(short_fishing), SLOW_CASE(short_plan_b), SLOW_CASE(short_plan_a),
        SLOW_CASE(rough_dinghy), SLOW_CASE(rough_plan_b), SLOW_CASE(rough_plan_a) };
    const char *boat = argc > 1 && strcmp(argv[1], "dinghy") ? argv[1] : "";
    if (argc == 5 && !strcmp(argv[4], "rough"))
        return rough(boat, atoi(argv[2]), atoi(argv[3]), 384);
    if (argc == 5 || (argc == 4 && argv[1][0] != '-'))
        return all_pairs(boat, atoi(argv[2]), atoi(argv[3]), argc == 5);
    if (argc == 3 && !strcmp(argv[2], "departures"))
        return departures(boat);
    if (argc == 2 && !strcmp(argv[1], "chart"))
        return chart();
    return test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
}
