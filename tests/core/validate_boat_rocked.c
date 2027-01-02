// Whom the player's wake rocks: each is told of once a visit, slow boats spare them, those aboard
// go with their boat, and the player's own crew never minds.
#include "core/boat_rocked.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "rocked check failed at %d: %s\n", __LINE__, #x);                      \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static BoatCast cast;
static BoatWakeObjects wakes;
static BoatRocked rocked;
static BoatCastAfloat afloat[BOAT_CAST_BOATS];
static uint64_t tick;
static unsigned wet, spared, cross; // News of each, by index into IDS, and frames of fists.
static const char *const ids[] = { "on the quay", "skipper", "wife", "far away", "smack" };

static void sail(float from, float to, float speed)
{
    float along = from;
    for (int i = 0; from == to ? i < 120 * 60 : along < to; ++i) {
        ++tick;
        boat_wake_objects_advance(&wakes);
        const BoatVec2 at = { along += speed / 120, 0 };
        CHECK(boat_wake_objects_track(&wakes, 0, at, speed, 1));
        if (tick % 2)
            continue;
        BoatCastView view = { .cast = &cast, .people = { 15 }, .afloat = afloat };
        BoatRockedNews news[BOAT_ROCKED_NEWS];
        const unsigned n
            = boat_rocked_update(&rocked, &view, &wakes, at, speed, (double)tick / 120, news);
        for (unsigned k = 0; k < n; ++k)
            for (unsigned w = 0; w < 5; ++w)
                if (!strcmp(news[k].id, ids[w]))
                    *(news[k].rocked ? &wet : &spared) += 1u << 4 * w; // Four bits count each.
        cross |= (unsigned)view.cross[0];
    }
}

// The highest piece of wake behind a boat of SCALE that has gone SPEED for a while.
static float crest(float speed, float scale)
{
    CHECK(boat_wake_objects_init(&wakes, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    for (int i = 0; i < 6 * 120; ++i) {
        boat_wake_objects_advance(&wakes);
        const BoatVec2 at = { (float)i * speed / 120, 0 };
        CHECK(boat_wake_objects_track_scaled(&wakes, 0, at, speed, 1, scale));
    }
    float most = 0;
    for (unsigned i = 0; i < BOAT_OBJECT_PER_BOAT; ++i)
        most = fmaxf(most, wakes.objects[i].amplitude);
    return most;
}

static void forget(void) { wet = spared = cross = 0; }

int main(void)
{
    CHECK(boat_cast_create(&cast, 4, 0, 0, 1, 0));
    cast.person_count = 4;
    cast.boat_count = 1;
    for (int i = 0; i < 4; ++i)
        snprintf(cast.people[i].id, sizeof(cast.people[i].id), "%s", ids[i]);
    snprintf(cast.boats[0].id, sizeof(cast.boats[0].id), "smack");
    cast.people[0].spot = (BoatCastSpot) { .x = 100, .y = 1.6f, .z = 14 };
    snprintf(cast.people[1].aboard, sizeof(cast.people[1].aboard), "smack");
    snprintf(cast.people[2].aboard, sizeof(cast.people[2].aboard), "plan_b"); // The player's.
    cast.people[3].spot = (BoatCastSpot) { .x = 100, .z = 400 };
    afloat[0] = (BoatCastAfloat) { .shown = true, .hull = 1, .position = { 120, -18 } };
    CHECK(boat_wake_objects_init(&wakes, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));

    sail(0, 220, 12); // Fast: both sides, the skipper with the boat, and nobody else.
    sail(220, 220, 0);
    CHECK(wet == 0x10001 && !spared && cross == 3);
    forget();
    sail(0, 220, 4); // Slowly, and nobody is cross any longer.
    sail(220, 220, 0);
    CHECK(!wet && spared == 0x10001 && !cross);
    forget();
    sail(0, 220, 12); // Another visit is another matter.
    sail(220, 220, 0);
    CHECK(wet == 0x10001 && !spared);
    forget();
    sail(100, 100, 0); // One who only lies there does not go by.
    CHECK(!wet && !spared);
    tick += 120 * 60; // Time leaps: nothing is owed from before.
    wakes.tick = tick;
    BoatCastView none = { 0 };
    BoatRockedNews news[BOAT_ROCKED_NEWS];
    CHECK(!boat_rocked_update(&rocked, &none, &wakes, (BoatVec2) { 0 }, 9, 1, news));
    // A heavy boat is minded from a lower speed, and a light one from a higher.
    CHECK(crest(5.5f, 1.6f) > BOAT_ROCKED_CREST && crest(5.5f, 1) < BOAT_ROCKED_CREST);
    CHECK(crest(6.5f, 1) > BOAT_ROCKED_CREST && crest(6.5f, .8f) < BOAT_ROCKED_CREST);
    CHECK(fabsf(crest(20, 1.6f) - 1.6f * BOAT_OBJECT_DEFAULT_HEIGHT) < .05f);
    wakes.crest_height = 2.5f;
    CHECK(!boat_wake_objects_track_scaled(&wakes, 1, (BoatVec2) { 0 }, 9, 1, 0));
    puts("rocked: once a visit, spared by the slow, aboard with the boat");
    return 0;
}
