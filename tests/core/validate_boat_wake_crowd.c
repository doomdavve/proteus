// The wakes of the boats that nobody steers: the same waves as a player's, for many boats, found
// again by the renderer, and cheap where there are none.
#include "core/boat.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "core/boat_wake_crowd.h"
#include "core/boat_water.h"
#include "core/boat_world.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "wake crowd check failed at %d: %s\n", __LINE__, #x);                  \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

enum { STEP = 4 }; // Ticks between two moves, as in boat_convoy.
static BoatWakeCrowd crowd;

static double seconds(uint64_t tick) { return (double)tick / 120; }

// Everyone in rings about their own middles, some fast and some slow.
static BoatVec2 stern(unsigned boat, uint64_t tick, float *speed)
{
    const float radius = 30 + 2.0f * (float)(boat % 7);
    *speed = 2 + .5f * (float)(boat % 9);
    const float turn = (float)(seconds(tick) * *speed / radius) + (float)boat;
    return (BoatVec2) { 150 * (float)(boat % 8) + radius * cosf(turn),
        150 * (float)(boat / 8) + radius * sinf(turn) };
}

static void sail(uint64_t from, uint64_t to, unsigned boats)
{
    for (uint64_t tick = from; tick <= to; tick += STEP) {
        boat_wake_crowd_advance(&crowd, tick);
        for (unsigned i = 0; i < boats; ++i) {
            float speed;
            const BoatVec2 at = stern(i, tick, &speed);
            boat_wake_crowd_move(&crowd, i, at, boat_wake_crowd_crest(5.5f, speed));
        }
    }
}

// What the player's own pool would make of the same record.
static void same_waves(void)
{
    static BoatWakeObjects one;
    CHECK(boat_wake_objects_init(&one, BOAT_OBJECT_LIFE_TICKS, 1));
    one.objects[0] = crowd.boats[3].pieces[2];
    one.tick = crowd.tick;
    static BoatWakeCrowd lone;
    lone.tick = crowd.tick;
    lone.boats[9] = crowd.boats[3];
    for (unsigned k = 0; k < BOAT_CROWD_PIECES; ++k)
        if (k != 2)
            lone.boats[9].pieces[k].amplitude = 0;
    const BoatVec2 middle = one.objects[0].position;
    float most = 0;
    for (int i = 0; i < 1600; ++i) {
        const BoatVec2 p
            = { middle.x + (float)(i % 40) * 2 - 40, middle.y + (float)(i / 40) * 2 - 40 };
        const BoatWakeObjectSample a = boat_wake_objects_query(&one, p),
                                   b = boat_wake_crowd_query(&lone, p, seconds(one.tick));
        most = fmaxf(most, fabsf(a.height));
        CHECK(fabsf(a.height - b.height) < 1e-3f && fabsf(a.crest_foam - b.crest_foam) < 1e-3f);
        CHECK(boat_vec2_dist(a.gradient, b.gradient) < 2e-3f);
        CHECK(fabsf(a.vertical_velocity - b.vertical_velocity) < 5e-3f);
    }
    CHECK(most > .05f);
}

// The boxes about each wake leave nothing out, and what is packed for the renderer is all there is.
static void nothing_lost(void)
{
    enum { MOST = BOAT_CROWD_BOATS * BOAT_CROWD_PIECES };
    static float origins[4 * MOST], parameters[4 * MOST];
    const BoatVec2 centre = { 300, 300 };
    const float half = 128;
    for (unsigned late = 0; late <= 12; late += 6) { // Ticks since the boats last moved.
        const double time = seconds(crowd.tick + late);
        const int count
            = boat_wake_crowd_pack(&crowd, centre, half, time, origins, parameters, MOST);
        CHECK(count > 20 && count < MOST / 2);
        float most = 0;
        for (int i = 0; i < 2500; ++i) {
            const BoatVec2 p = { centre.x - half + 2 * half * (float)(i % 50) / 49,
                centre.y - half + 2 * half * (float)(i / 50) / 49 };
            BoatWakeObjectSample all = { 0 }, packed = { 0 };
            for (unsigned b = 0; b < BOAT_CROWD_BOATS; ++b)
                for (unsigned k = 0; k < BOAT_CROWD_PIECES; ++k) {
                    const BoatWakeObject *o = &crowd.boats[b].pieces[k];
                    if (o->amplitude)
                        boat_wake_object_add(o, 16, (float)(time - seconds(o->born)), p, &all);
                }
            for (int k = 0; k < count; ++k) {
                const float *a = origins + 4 * k, *q = parameters + 4 * k;
                const BoatWakeObject o = { .position = { -a[0], a[1] },
                    .direction = { -a[2], a[3] },
                    .length = q[0],
                    .amplitude = q[2],
                    .inverse_speed = q[3] };
                boat_wake_object_add(&o, 16, q[1], p, &packed);
            }
            const float height = boat_wake_crowd_query(&crowd, p, time).height;
            most = fmaxf(most, fabsf(height));
            CHECK(fabsf(all.height - height) < 1e-5f && fabsf(packed.height - height) < 1e-4f);
        }
        CHECK(most > .1f);
    }
    CHECK(boat_wake_crowd_pack(&crowd, centre, half, seconds(crowd.tick), origins, parameters, 5)
        == 5);
}

static float highest(BoatVec2 middle, double time)
{
    float most = 0;
    for (int i = 0; i < 3600; ++i)
        most = fmaxf(most,
            boat_wake_crowd_query(&crowd,
                (BoatVec2) { middle.x + (float)(i % 60) - 30, middle.y + (float)(i / 60) - 30 },
                time)
                .height);
    return most;
}

// The village's dinghy, whose rail is open to the sea, lies in the way of the longest boat of a
// package at each heading. It is thrown about, and never rolled over.
static void rocked_not_rolled(void)
{
    static BoatWorldResources basin;
    CHECK(boat_world_resources_init(&basin, boat_location(BOAT_LOCATION_BASIN)));
    const BoatHandling dinghy = { .thrust = 1.65f,
        .support_fore = 1,
        .support_across = .48f,
        .pitch_inertia = 1.3f,
        .roll_inertia = .32f,
        .engine_arm = 1.45f,
        .displacement = true,
        .open_rail = true };
    float most = 0;
    for (int run = 0; run < 24; ++run) {
        static BoatWakeCrowd passing;
        memset(&passing, 0, sizeof(passing));
        BoatWorld world;
        boat_world_init(&world, &basin, (BoatWater) { .crowd = &passing });
        Boat boat;
        boat_reset(&boat);
        boat.position = (BoatVec2) { 0, run & 1 ? 6 : 9 };
        boat.heading = (float)(run / 2) * BOAT_PI / 6;
        for (uint64_t tick = 1; tick < 120 * 12; ++tick) {
            if (tick % STEP == 0) {
                boat_wake_crowd_advance(&passing, tick);
                boat_wake_crowd_move(&passing, 0, (BoatVec2) { 7 * (float)seconds(tick) - 25, 0 },
                    boat_wake_crowd_crest(8.2f, 7));
            }
            boat_step_handling(&boat, &world, seconds(tick), (BoatInput) { 0 }, &dinghy);
            CHECK(boat.motion_state != BOAT_CAPSIZED);
            most = fmaxf(most, acosf(boat_clamp(boat_pose_up(&boat), -1, 1)));
        }
    }
    CHECK(most > 10 * BOAT_DEG2RAD && most < 60 * BOAT_DEG2RAD);
    boat_world_resources_destroy(&basin);
}

int main(void)
{
    rocked_not_rolled();
    BoatWater water = { .crowd = &crowd };
    CHECK(boat_water_displaced(water));
    CHECK(boat_water_query(water, (BoatVec2) { 3, 4 }, 9).height == 0);

    // Longer than a wake lasts, so that every ring goes round, with the whole crowd.
    sail(0, 6000, BOAT_CROWD_BOATS);
    unsigned live = 0;
    for (unsigned i = 0; i < BOAT_CROWD_BOATS; ++i) {
        CHECK(crowd.boats[i].live > 8 && crowd.boats[i].live <= BOAT_CROWD_PIECES);
        live += crowd.boats[i].live;
    }
    same_waves();
    nothing_lost();

    // Hulls feel it, and it goes on between two moves of the boats.
    float speed;
    const BoatVec2 behind = stern(8, crowd.tick - 360, &speed);
    float moved = 0;
    for (int i = 0; i < 80; ++i) {
        const BoatVec2 p = { behind.x + (float)i * .5f - 20, behind.y };
        const double now = seconds(crowd.tick);
        const BoatWaterSample a = boat_water_query(water, p, now);
        const float later = boat_water_query(water, p, now + 1.0 / 120).height;
        CHECK(fabsf((later - a.height) * 120 - a.velocity.y) < .25f);
        moved = fmaxf(moved, fabsf(a.velocity.y));
    }
    CHECK(moved > .05f);

    // One that lies still, sails backwards or has gone raises nothing; one that leaps, no wall.
    CHECK(boat_wake_crowd_crest(6, .5f) == 0 && boat_wake_crowd_crest(6, -3) == 0);
    CHECK(boat_wake_crowd_crest(6, 4) > .3f && boat_wake_crowd_crest(6, 4) < .6f);
    const uint64_t end = crowd.tick;
    boat_wake_crowd_advance(&crowd, end + BOAT_OBJECT_LIFE_TICKS);
    for (unsigned i = 0; i < BOAT_CROWD_BOATS; ++i)
        CHECK(crowd.boats[i].live == 0);
    boat_wake_crowd_move(&crowd, 0, (BoatVec2) { 5000, 0 }, .4f);
    for (unsigned k = 1; k <= 60; ++k) {
        boat_wake_crowd_advance(&crowd, crowd.tick + STEP);
        boat_wake_crowd_move(
            &crowd, 0, (BoatVec2) { (k < 30 ? 5000 : 7000) + .15f * (float)k, 0 }, .4f);
    }
    CHECK(crowd.boats[0].live > 0);
    for (unsigned k = 0; k < BOAT_CROWD_PIECES; ++k)
        CHECK(crowd.boats[0].pieces[k].length < 4);
    CHECK(highest((BoatVec2) { 6000, 0 }, seconds(crowd.tick + 240)) == 0);
    printf("Wake crowd: %u pieces of %d boats, %zu bytes\n", live, BOAT_CROWD_BOATS, sizeof(crowd));
    return 0;
}
