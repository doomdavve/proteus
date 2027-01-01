// The boats of a cast under way in the shipped Lofoten: behind a player who wanders, stops, backs,
// turns round and sprints, along a route, and to and from their berths. All on a virtual clock.
#include "core/boat_clock.h"
#include "core/boat_convoy.h"
#include "core/boat_math.h"
#include "scenery/boat_world_pack.h"
#include "support/boat_test_cases.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "convoy check failed at %d, %.2f s: %s\n", __LINE__, now, #condition); \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

enum { FLEET = 12 };
static BoatWorldPack pack;
static BoatCast cast;
static BoatCastView view;
static BoatConvoy convoy;
static BoatConvoyWater water;
static BoatConvoyPlayer player;
static float speed; // The player's.
static double now, frame_seconds = 1.0 / 60;
static struct {
    float beside, between; // The smallest gaps between hulls.
    float jump, spin; // The most metres and radians a second.
    unsigned hidden; // Frames of boats that are not there.
} seen;

static bool open_water(BoatVec2 p, float room) { return boat_map_water(water.map, p, room); }

static BoatVec2 ahead(float heading, float metres)
{
    return (BoatVec2) { metres * sinf(heading), -metres * cosf(heading) };
}

static float gap_to_player(unsigned i)
{
    const BoatCastAfloat *a = &convoy.shown[i];
    return boat_convoy_gap(player.position, player.heading, player.length, player.beam, a->position,
        a->heading, cast.boats[i].look.length, cast.boats[i].look.beam);
}

// One frame, and what must hold in every one of them.
static void frame(void)
{
    BoatCastAfloat before[BOAT_CAST_BOATS];
    memcpy(before, convoy.shown, sizeof(before));
    now += frame_seconds;
    boat_convoy_update(&convoy, &view, &water, player, now);
    for (unsigned i = 0; i < cast.boat_count; ++i) {
        const BoatCastAfloat *a = &convoy.shown[i];
        if (!a->shown) {
            ++seen.hidden;
            continue;
        }
        const BoatModelSpec *look = &cast.boats[i].look;
        CHECK(open_water(a->position, .3f * look->beam));
        seen.beside = fminf(seen.beside, gap_to_player(i));
        for (unsigned k = 0; k < i; ++k) {
            const BoatCastAfloat *b = &convoy.shown[k];
            if (b->shown)
                seen.between = fminf(seen.between,
                    boat_convoy_gap(a->position, a->heading, look->length, look->beam, b->position,
                        b->heading, cast.boats[k].look.length, cast.boats[k].look.beam));
        }
        // Who is lost out of sight comes again from nearer by.
        const float moved = boat_vec2_dist(a->position, before[i].position);
        if (!before[i].shown
            || (moved > 50
                && boat_vec2_dist(before[i].position, player.position) > BOAT_CONVOY_UNSEEN - 5))
            continue;
        seen.jump = fmaxf(
            seen.jump, boat_vec2_dist(a->position, before[i].position) / (float)frame_seconds);
        seen.spin = fmaxf(seen.spin,
            fabsf(remainderf(a->heading - before[i].heading, 2 * BOAT_PI)) / (float)frame_seconds);
    }
}

// SECONDS at SPEED, turning by TURN a second, and away from land. Negative speed backs.
static void sail(float seconds, float wanted, float turn)
{
    for (double end = now + seconds; now < end;) {
        const float dt = (float)frame_seconds;
        speed += boat_clamp(wanted - speed, -6 * dt, 4 * dt);
        float turning = turn;
        if (wanted > 0) {
            const float far = 14 + 2.2f * speed;
            float room[3] = { 0 };
            for (int side = -1; side <= 1; ++side)
                while (room[side + 1] < far
                    && open_water(
                        boat_vec2_add(player.position,
                            ahead(player.heading + .5f * (float)side, room[side + 1] + 4)),
                        5))
                    room[side + 1] += 4;
            if (room[1] < far || room[0] < far || room[2] < far)
                turning = room[2] >= room[0] ? 1.1f : -1.1f;
            if (room[1] < 14)
                speed = fminf(speed, 2.5f);
        }
        player.heading += turning * dt;
        const BoatVec2 next = boat_vec2_add(player.position, ahead(player.heading, speed * dt));
        if (open_water(next, 3))
            player.position = next;
        else
            speed = 0;
        frame();
    }
}

static void order(BoatCastErrand errand, bool at_once)
{
    for (unsigned i = 0; i < cast.boat_count; ++i)
        view.orders[i] = (BoatCastOrder) { .errand = (unsigned char)errand, .now = at_once };
}

static void begin(void)
{
    convoy = (BoatConvoy) { 0 };
    player = (BoatConvoyPlayer) { pack.definition.spawn, 0, 9.4f, 3.2f };
    speed = 0;
    now = 100;
    seen.beside = seen.between = INFINITY;
    seen.jump = seen.spin = 0;
    seen.hidden = 0;
}

static void report(const char *what)
{
    if (getenv("CONVOY_REPORT"))
        fprintf(stderr, "%s: to the player %.2f m, between %.2f m, %.1f m/s, %.2f rad/s, away %u\n",
            what, seen.beside, seen.between, seen.jump, seen.spin, seen.hidden);
}

static void check_motion(const char *what)
{
    report(what);
    CHECK(seen.beside > 0);
    CHECK(seen.between > 0);
    CHECK(seen.jump < 20 && seen.spin < 1.3f);
}

static double behind(unsigned i) { return convoy.player_along - convoy.boats[i].along; }

static int follows(void)
{
    begin();
    order(BOAT_CAST_FOLLOWS, false);
    frame();
    CHECK(seen.hidden == FLEET); // A session that is opened again: there is no trail yet.
    sail(90, 8, .05f);
    unsigned there = 0;
    for (unsigned i = 0; i < FLEET; ++i)
        there += convoy.shown[i].shown;
    CHECK(there == FLEET);
    for (int leg = 0; leg < 12; ++leg) // Wandering.
        sail(9, 8, .35f * sinf((float)leg * 1.7f));
    check_motion("wander");
    CHECK(seen.beside > .5f && seen.between > 1.5f); // Also where the player turns at once.
    double last = 0;
    for (unsigned i = 0; i < FLEET; ++i) {
        CHECK(behind(i) > 12 && behind(i) < 190);
        last = fmax(last, behind(i));
    }
    CHECK(last > 80); // One after another.
    sail(25, 22, 0);
    CHECK(behind(0) > 60); // They cannot keep up...
    sail(60, 8, .04f);
    check_motion("sprint");
    for (unsigned i = 0; i < FLEET; ++i)
        CHECK(behind(i) < 200); // ...and are there again.
    sail(45, 0, 0); // Stopping, they come nearer and lie still.
    check_motion("stop");
    for (unsigned i = 0; i < FLEET; ++i)
        CHECK(fabsf(convoy.shown[i].speed) < .5f);
    sail(8, -2.5f, 0); // Backing into them, and round through them.
    check_motion("back");
    sail(30, 5, .5f);
    check_motion("round");
    sail(40, 9, 0);
    sail(6, 0, .8f);
    sail(40, 14, -.1f);
    check_motion("away");
    return 0;
}

// The same input, the same boats; and a slower screen shows the same voyage.
static int steady(void)
{
    BoatCastAfloat first[BOAT_CAST_BOATS];
    for (int run = 0; run < 2; ++run) {
        begin();
        order(BOAT_CAST_FOLLOWS, false);
        sail(50, 9, .1f);
        if (!run)
            memcpy(first, convoy.shown, sizeof(first));
    }
    CHECK(!memcmp(first, convoy.shown, sizeof(first)));
    // Time that leaps, or goes back, begins anew.
    now += 100;
    frame();
    CHECK(!convoy.shown[0].shown);
    now -= 50;
    frame();
    CHECK(!convoy.shown[0].shown && convoy.steps < 4);
    return 0;
}

static int berths(void)
{
    begin();
    order(BOAT_CAST_LIES, false);
    frame();
    for (unsigned i = 0; i < FLEET; ++i) // There at once, as they lie.
        CHECK(convoy.shown[i].shown
            && boat_vec2_dist(convoy.shown[i].position, cast.boats[i].berths[0].position) < .01f);
    sail(5, 6, 0);
    order(BOAT_CAST_FOLLOWS, false);
    sail(60, 5, .03f);
    check_motion("leave");
    unsigned under_way = 0;
    for (unsigned i = 0; i < FLEET; ++i)
        under_way
            += boat_vec2_dist(convoy.shown[i].position, cast.boats[i].berths[0].position) > 20;
    CHECK(under_way >= FLEET - 2);
    order(BOAT_CAST_LIES, false);
    sail(60, 0, 0);
    check_motion("return");
    order(BOAT_CAST_LIES, true); // At once.
    frame();
    for (unsigned i = 0; i < FLEET; ++i)
        CHECK(boat_vec2_dist(convoy.shown[i].position, cast.boats[i].berths[0].position) < .01f);
    order(BOAT_CAST_AWAY, false);
    frame();
    frame();
    CHECK(!convoy.shown[0].shown && !convoy.shown[FLEET - 1].shown);
    view.here[0] = 0; // Another world.
    order(BOAT_CAST_LIES, false);
    frame();
    frame();
    CHECK(!convoy.shown[0].shown);
    view.here[0] = (1u << FLEET) - 1;
    return 0;
}

static int routes(void)
{
    begin();
    CHECK(boat_convoy_route_clear(&cast.boats[0], &water));
    BoatCastBoat ashore = cast.boats[0];
    ashore.route.points[1] = (BoatVec2) { 0, 0 };
    for (float x = 0; open_water(ashore.route.points[1], 2) && x < 9000; x += 50)
        ashore.route.points[1].x = x;
    CHECK(!boat_convoy_route_clear(&ashore, &water));
    order(BOAT_CAST_AWAY, false);
    view.orders[0] = (BoatCastOrder) { .errand = BOAT_CAST_SAILS };
    const BoatVec2 ends[] = { cast.boats[0].route.points[0],
        cast.boats[0].route.points[cast.boats[0].route.count - 1] };
    player.position = boat_vec2_add(ends[0], (BoatVec2) { 700, 700 }); // It is awake.
    unsigned calls[2] = { 0 }, still = 0;
    int at = -1;
    for (int n = 0; n < 60 * 700; ++n) {
        frame();
        const BoatCastAfloat *a = &convoy.shown[0];
        still += fabsf(a->speed) < .05f;
        for (int end = 0; end < 2; ++end)
            if (boat_vec2_dist(a->position, ends[end]) < .5f && at != end) {
                ++calls[end];
                at = end;
            }
    }
    report("route");
    CHECK(calls[0] >= 2 && calls[1] >= 2);
    CHECK(still > 60 * 60 && still < 60 * 500);
    CHECK(seen.jump < 7 && seen.spin < 1.2f);
    // Somebody lies in its way: it waits or goes round, and never through.
    for (int n = 0; n < 60 * 200; ++n) {
        const BoatCastAfloat *a = &convoy.shown[0];
        if (n % 1500 == 0 && a->speed > 2)
            player.position = boat_vec2_add(a->position, ahead(a->heading, 25));
        frame();
    }
    check_motion("in the way");
    return 0;
}

// With an hour to keep it comes to the far end then, whenever the world was opened, and is on time
// again when somebody has held it up on the way.
static int on_time(void)
{
    BoatCastBoat *b = &cast.boats[0];
    const BoatCastBoat before = *b;
    b->route.hour = 18;
    const BoatVec2 far_end = b->route.points[b->route.count - 1];
    const double due = (18. - BOAT_START_HOUR) / 24 * BOAT_DAY_SECONDS;
    for (int start = 0; start < 2; ++start) {
        begin();
        frame_seconds = .1;
        now = 100 + 400 * start;
        order(BOAT_CAST_AWAY, false);
        view.orders[0] = (BoatCastOrder) { .errand = BOAT_CAST_SAILS };
        player.position
            = boat_vec2_add(b->route.points[0], (BoatVec2) { 700, 700 }); // It is awake.
        unsigned calls = 0;
        double late = 0;
        bool there = true, held = false;
        for (int n = 0; n < 3 * BOAT_DAY_SECONDS / frame_seconds && calls < (start ? 1 : 3); ++n) {
            frame();
            const BoatCastAfloat *a = &convoy.shown[0];
            const bool at = boat_vec2_dist(a->position, far_end) < 1;
            if (at && !there) {
                const double off_by = remainder(now - due, BOAT_DAY_SECONDS);
                late = fmax(late, off_by);
                CHECK(fabs(off_by) < 8 || (held && calls == 1));
                ++calls;
            }
            there = at;
            if (!start && calls == 1 && !held && a->speed > 2 && now > due + 600) {
                held = true; // As if it had waited for somebody on its way out.
                convoy.boats[0].clock -= 30;
            }
        }
        CHECK(start ? calls == 1 : calls == 3 && late > 10);
    }
    frame_seconds = 1.0 / 60;
    *b = before;
    return 0;
}

// A boat that lies at one end of its route and is told to lie at the other sails there by it, and
// lies still when it is there.
static int calls_in(void)
{
    begin();
    BoatCastBoat *b = &cast.boats[0];
    const BoatCastBoat before = *b;
    const BoatVec2 ends[] = { b->route.points[0], b->route.points[b->route.count - 1] };
    b->berth_count = 2;
    b->berths[0].position = ends[1];
    b->berths[1] = b->berths[0];
    b->berths[1].position = ends[0];
    order(BOAT_CAST_AWAY, false);
    player.position = boat_vec2_scale(boat_vec2_add(ends[0], ends[1]), .5f); // Within sight.
    player.position = boat_vec2_add(player.position, ahead(b->berths[0].heading + 1.6f, 25));
    view.orders[0] = (BoatCastOrder) { .errand = BOAT_CAST_LIES, .now = true };
    frame();
    CHECK(boat_vec2_dist(convoy.shown[0].position, ends[1]) < .01f);
    seen.jump = seen.spin = 0;
    for (int there = 0; there < 2; ++there) { // In, and out again.
        const float away = boat_vec2_dist(ends[0], ends[1]);
        view.orders[0] = (BoatCastOrder) { .errand = BOAT_CAST_LIES, .berth = !there };
        const double set_out = now;
        while (boat_vec2_dist(convoy.shown[0].position, ends[there]) > .5f) {
            frame();
            CHECK(now < set_out + 4 * away / b->route.speed); // Without the rest at its end.
        }
        CHECK(now > set_out + .7f * away / b->route.speed);
        for (int n = 0; n < 60 * 90; ++n)
            frame();
        CHECK(boat_vec2_dist(convoy.shown[0].position, ends[there]) < 1);
    }
    report("calls in");
    CHECK(seen.jump < 7 && seen.spin < 1.2f);
    *b = before;
    return 0;
}

// They follow until the player is near their berths, and stay there. One that is opened again on
// the way is behind the player, not in its berth.
static int into(void)
{
    const BoatVec2 spawn = pack.definition.spawn;
    begin();
    order(BOAT_CAST_AWAY, false);
    for (int n = 0; n < 60 && boat_vec2_dist(player.position, spawn) < 420; ++n)
        sail(5, 10, 0);
    CHECK(boat_vec2_dist(player.position, spawn) >= 420);
    order(BOAT_CAST_FOLLOWS, false);
    for (unsigned i = 0; i < FLEET; ++i)
        view.orders[i].into = true;
    unsigned behind_us = 0, there = 0;
    for (double end = now + 240; now < end && boat_vec2_dist(player.position, spawn) > 30;) {
        const BoatVec2 way = boat_vec2_sub(spawn, player.position);
        const float off = remainderf(atan2f(way.x, -way.y) - player.heading, 2 * BOAT_PI);
        sail(.5f, 7, boat_clamp(off, -.5f, .5f));
        if (boat_vec2_dist(player.position, spawn) > 310) {
            unsigned with = 0;
            for (unsigned i = 0; i < FLEET; ++i)
                with += convoy.boats[i].state == 2 && !convoy.boats[i].leaving;
            behind_us = behind_us > with ? behind_us : with;
        }
    }
    CHECK(boat_vec2_dist(player.position, spawn) <= 30 && behind_us >= FLEET / 2);
    sail(90, 0, 0);
    sail(30, 9, 0); // The player may leave again: they do not.
    for (unsigned i = 0; i < FLEET; ++i)
        there += boat_vec2_dist(convoy.shown[i].position, cast.boats[i].berths[0].position) < 3;
    report("into");
    if (getenv("CONVOY_REPORT"))
        fprintf(stderr, "into: %u behind, %u in their berths\n", behind_us, there);
    CHECK(there >= FLEET / 2 && seen.jump < 19 && seen.spin < 1.2f);
    return 0;
}

// Twelve small boats, with berths by the spawn and a route from the first of them.
static void build(void)
{
    static const BoatSceneWorkModel models[] = { BOAT_SCENE_WORK_MODEL_SKIFF,
        BOAT_SCENE_WORK_MODEL_RUNABOUT, BOAT_SCENE_WORK_MODEL_WORKBOAT };
    const BoatVec2 spawn = pack.definition.spawn;
    CHECK(boat_cast_create(&cast, 0, 0, 0, FLEET, 0));
    cast.boat_count = FLEET;
    for (unsigned i = 0; i < FLEET; ++i) {
        BoatCastBoat *b = &cast.boats[i];
        snprintf(b->id, sizeof(b->id), "boat %u", i);
        const BoatSceneWorkBoat look = { .model = (unsigned char)models[i % 3],
            .length = 4.5f + .2f * (float)(i % 4),
            .beam = 1.7f,
            .engines = -1 };
        b->look = boat_cast_look(&look);
        CHECK(boat_model_spec_valid(b->look));
        b->berth_count = 1;
        snprintf(b->berths[0].place, sizeof(b->berths[0].place), "A");
    }
    // Berths in rings round the spawn, wherever there is water.
    unsigned found = 0;
    for (float r = 24; found < FLEET && r < 140; r += 9)
        for (float a = 0; found < FLEET && a < 6.2f; a += 11 / r) {
            const BoatVec2 p = boat_vec2_add(spawn, ahead(a, r));
            if (!open_water(p, 4))
                continue;
            cast.boats[found].berths[0].position = p;
            cast.boats[found++].berths[0].heading = a;
        }
    CHECK(found == FLEET);
    // As far as one can see from there, in the direction with the most water.
    float best = 0;
    for (float a = 0; a < 6.2f; a += .1f) {
        float r = 0;
        while (r < 400 && open_water(boat_vec2_add(spawn, ahead(a, r + 5)), 6))
            r += 5;
        if (r <= best)
            continue;
        best = r;
        cast.boats[0].route.count = 3;
        cast.boats[0].route.points[0] = spawn;
        cast.boats[0].route.points[1] = boat_vec2_add(spawn, ahead(a, r * .5f));
        cast.boats[0].route.points[2] = boat_vec2_add(spawn, ahead(a, r));
    }
    CHECK(best > 100);
    cast.boats[0].route.speed = 5;
    cast.boats[0].route.rest = 30;
    const char *why = NULL;
    CHECK(boat_cast_validate(&cast, &why));
    view = (BoatCastView) { .cast = &cast, .here = { (1u << FLEET) - 1 } };
}

// Far from the player a boat is where its timetable has it, whoever looks and when, and lays no
// waves. On the way there and back it is never seen to leap.
static int asleep(void)
{
    begin();
    frame_seconds = .1;
    order(BOAT_CAST_AWAY, false);
    view.orders[0] = (BoatCastOrder) { .errand = BOAT_CAST_SAILS };
    view.orders[1] = (BoatCastOrder) { .errand = BOAT_CAST_LIES };
    const BoatVec2 home = cast.boats[0].route.points[0];
    player.position = boat_vec2_add(home, (BoatVec2) { 2500, 0 });
    for (int n = 0; n < 3000; ++n) {
        frame();
        CHECK(convoy.shown[0].shown && !convoy.shown[0].hull && !convoy.shown[1].hull);
        CHECK(!convoy.awake_count && !convoy.wakes.boats[0].live);
    }
    const BoatVec2 there = convoy.shown[0].position;
    convoy = (BoatConvoy) { 0 }; // Opened again: it is in the same place, but for the last second.
    frame();
    CHECK(boat_vec2_dist(convoy.shown[0].position, there) < 1.5f * cast.boats[0].route.speed);
    // The player comes nearer, holds it up, and goes away again.
    BoatVec2 was = convoy.shown[0].position;
    unsigned woken = 0;
    for (float off = 2500; off > -2500; off -= 2) {
        const bool awake = convoy.shown[0].hull;
        player.position = boat_vec2_add(home, (BoatVec2) { fabsf(off), 40 });
        frame();
        const BoatCastAfloat *a = &convoy.shown[0];
        const float away = boat_vec2_dist(a->position, player.position);
        woken += a->hull && !awake;
        CHECK(a->hull ? away < BOAT_CONVOY_SLEEPS + 20 : away > BOAT_CONVOY_WAKES - 20);
        CHECK(away > BOAT_CONVOY_WAKES - 20 || boat_vec2_dist(a->position, was) < 2);
        was = a->position;
        if (off == 400) { // As if it had waited for somebody.
            convoy.boats[0].clock -= 20;
            frame();
            was = convoy.shown[0].position;
        }
    }
    CHECK(woken == 1 && !convoy.awake_count);
    frame_seconds = 1.0 / 60;
    return 0;
}

// Five hundred boats in the whole world, and a player who crosses it: as many are awake as there
// are hulls for, the nearest, each with one of its own that it keeps.
static int inhabited(void)
{
    const BoatCast few = cast;
    const BoatCastView before = view;
    enum { MANY = 500, SECONDS = 240 };
    CHECK(boat_cast_create(&cast, 0, 0, 0, MANY, 0));
    unsigned random = 1;
    const float span = 7000;
    while (cast.boat_count < MANY) {
        random = random * 1103515245u + 12345u;
        const float x = (float)(random >> 16) / 65535;
        random = random * 1103515245u + 12345u;
        const float z = (float)(random >> 16) / 65535;
        const BoatVec2 p = boat_vec2_add(
            pack.definition.spawn, (BoatVec2) { (x - .3f) * span, (z - .5f) * span });
        for (float a = 0; a < 6.2f; a += .8f) {
            float r = 0;
            while (r < 500 && open_water(boat_vec2_add(p, ahead(a, r)), 6))
                r += 5;
            if (r < 200)
                continue;
            BoatCastBoat *b = &cast.boats[cast.boat_count++];
            *b = few.boats[cast.boat_count % FLEET];
            snprintf(b->id, sizeof(b->id), "boat %u", cast.boat_count);
            b->berths[0].position = p;
            b->sails = cast.boat_count % 3; // Every third one lies there.
            b->route.count = 2;
            b->route.points[0] = p;
            b->route.points[1] = boat_vec2_add(p, ahead(a, r - 10));
            b->route.speed = 4;
            b->route.rest = 40;
            break;
        }
    }
    const char *why = NULL;
    CHECK(boat_cast_validate(&cast, &why));
    view = (BoatCastView) { .cast = &cast };
    memset(view.here, 255, sizeof(view.here));
    for (unsigned i = 0; i < MANY; ++i)
        view.orders[i].errand = cast.boats[i].sails ? BOAT_CAST_SAILS : BOAT_CAST_LIES;
    begin();
    unsigned most = 0, sum = 0;
    unsigned char hulls[MANY] = { 0 };
    const clock_t started = clock();
    for (int n = 0; n < SECONDS * 30; ++n) {
        now += 1.0 / 30;
        player.position = boat_vec2_add(
            pack.definition.spawn, (BoatVec2) { -1500 + 5000 * (float)n / (SECONDS * 30), 300 });
        boat_convoy_update(&convoy, &view, &water, player, now);
        bool taken[BOAT_CONVOY_AWAKE + 1] = { false };
        float awake_to = 0, asleep_from = INFINITY;
        unsigned awake = 0;
        for (unsigned i = 0; i < MANY; ++i) {
            const BoatCastAfloat *a = &convoy.shown[i];
            const float away = boat_vec2_dist(a->position, player.position);
            CHECK(a->shown && a->hull <= BOAT_CONVOY_AWAKE && (!a->hull || !taken[a->hull]));
            CHECK(!a->hull || !hulls[i] || a->hull == hulls[i]);
            hulls[i] = a->hull;
            taken[a->hull] = a->hull;
            awake += a->hull != 0;
            if (a->hull)
                awake_to = fmaxf(awake_to, away);
            else
                asleep_from = fminf(asleep_from, away);
        }
        CHECK(awake == convoy.awake_count);
        CHECK(asleep_from > BOAT_CONVOY_WAKES - 20
            || (awake == BOAT_CONVOY_AWAKE && asleep_from > .85f * awake_to));
        most = awake > most ? awake : most;
        sum += awake;
    }
    printf("%d boats, %u awake, at most %u: %.3f ms a step, %zu bytes\n", MANY,
        sum / (SECONDS * 30), most,
        1000. * (double)(clock() - started) / CLOCKS_PER_SEC / (SECONDS * 30), sizeof(convoy));
    boat_cast_release(&cast);
    cast = few;
    view = before;
    return 0;
}

static const TestCase cases[] = { TEST_CASE(follows), TEST_CASE(steady), TEST_CASE(berths),
    TEST_CASE(routes), TEST_CASE(on_time), TEST_CASE(calls_in), TEST_CASE(into), TEST_CASE(asleep),
    TEST_CASE(inhabited) };

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--list"))
        return test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
    CHECK(boat_world_pack_load(&pack, "assets/worlds/lofoten/world.pack", NULL));
    water = (BoatConvoyWater) { &pack.resources.map, pack.world.life };
    build();
    const int result = test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
    CHECK(boat_world_pack_leave(&pack));
    return result;
}
