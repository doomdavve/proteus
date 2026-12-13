/* G5e: a generated world's launch, reset and named starts. R returns to the start a run was
 * launched with, with --clock kept; a start that is not clear water is reported and replaced by the
 * spawn; borrow counts balance across repeated resets. Virtual time, no window. */
#include "core/boat_generated_world.h"
#include "support/boat_test_cases.h"
#include "support/boat_test_generated.h"
#include "support/boat_test_world.h"
#include "wake_velocity/wake_velocity_local.h"

#include "core/boat_raylib_bridge.h"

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

enum { DRIVE = 240, CLOCK_START = 705 * 120 };

static bool at_rest(const Boat *boat, BoatVec2 position, float heading)
{
    Boat rest;
    boat_reset(&rest);
    return boat->position.x == position.x && boat->position.y == position.y
        && boat->heading == heading && boat->velocity.x == 0 && boat->velocity.y == 0
        && boat->throttle == rest.throttle && boat->engine_response == rest.engine_response
        && boat->planing == rest.planing && boat->height == rest.height
        && boat->vertical_velocity == rest.vertical_velocity && boat->wheel == rest.wheel
        && boat->yaw_velocity == rest.yaw_velocity && boat->roll == rest.roll
        && boat->pitch == rest.pitch && boat->motion_state == rest.motion_state;
}

static BoatWater water_of(const BoatWorldResources *resources)
{
    return boat_world_test_water(resources->definition, false, false, false);
}

// Drive away: full throttle with a steady turn.
static void drive_away(BoatSession *session)
{
    for (int i = 0; i < DRIVE; ++i)
        boat_session_step(session, (BoatInput) { .throttle_rate = 1, .steering_rate = i < 30 });
}

// A place of the compiled Skerry Reach that is clear water, other than its spawn.
static BoatVec2 compiled_start(const BoatWorldResources *resources)
{
    const BoatGeneratedWorld *world = boat_generated_world(resources->definition->map);
    for (size_t i = 1; i < world->place_count; ++i) {
        BoatGeneratedStart start = { "place", world->places[i].position, 1.2f };
        if (boat_world_start_valid(resources, &start))
            return start.position;
    }
    return (BoatVec2) { NAN, NAN };
}

// The --start regression: R returns to the launched start, not the snapshot spawn.
static int reset_returns_to_start(void)
{
    const BoatWorldResources *resources = test_world(BOAT_LOCATION_ARCHIPELAGO);
    const BoatGeneratedWorld *world = boat_generated_world(resources->definition->map);
    BoatVec2 where = compiled_start(resources);
    CHECK(isfinite(where.x) && !boat_vec2_equals(where, world->spawn));
    static BoatSession session;
    boat_session_init(&session, resources, water_of(resources));
    CHECK(at_rest(&session.boat, world->spawn, world->spawn_heading));
    boat_session_set_launch(&session, where, 1.2f);
    CHECK(at_rest(&session.boat, where, 1.2f));
    for (int i = 0; i < 3; ++i) {
        drive_away(&session);
        CHECK(!at_rest(&session.boat, where, 1.2f));
        boat_session_restart(&session, water_of(resources));
        CHECK(at_rest(&session.boat, where, 1.2f) && session.tick == 0);
    }
    // Without a launch a reset still returns to the spawn.
    boat_session_init(&session, resources, water_of(resources));
    drive_away(&session);
    boat_session_restart(&session, water_of(resources));
    CHECK(at_rest(&session.boat, world->spawn, world->spawn_heading));
    boat_session_destroy(&session);
    return 0;
}

// The --clock regression: the local authority keeps its start tick across R, so the restarted run
// is the launched run again, tick for tick.
typedef struct {
    BoatSession session;
    ObjectStudy objects;
} Play;

static void play_prepare(Play *p, const BoatWorldResources *resources, BoatVec2 where)
{
    boat_session_init(&p->session, resources, water_of(resources));
    boat_session_set_launch(&p->session, where, 1.2f);
    object_study_reset(
        &p->objects, &p->session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
}

static int reset_keeps_clock(void)
{
    const BoatWorldResources *resources = test_world(BOAT_LOCATION_ARCHIPELAGO);
    BoatVec2 where = compiled_start(resources);
    CHECK(isfinite(where.x));
    static WakeLocal local;
    static Play fresh, again;
    Boat boats[2];
    for (int run = 0; run < 2; ++run) {
        local = (WakeLocal) { .start_tick = CLOCK_START };
        Play *p = run ? &again : &fresh;
        play_prepare(p, resources, where);
        CHECK(wake_local_open(&local, &p->session, &p->objects, test_worlds, 100));
        if (run) { // R after wandering off.
            CHECK(wake_local_scripted_drive(&local, &p->session, &p->objects, CLOCK_START + 300));
            CHECK(!at_rest(&p->session.boat, where, 1.2f));
            boat_session_restart(&p->session, water_of(resources));
            object_study_reset(&p->objects, &p->session, false, BOAT_OBJECT_LIFE_TICKS,
                BOAT_OBJECT_DEFAULT_HEIGHT);
            CHECK(at_rest(&p->session.boat, where, 1.2f));
            CHECK(wake_local_restart(&local, &p->session, &p->objects, 200));
            CHECK(local.local.tick == CLOCK_START);
        }
        CHECK(wake_local_scripted_drive(&local, &p->session, &p->objects, CLOCK_START + DRIVE));
        CHECK(p->session.tick == CLOCK_START + DRIVE);
        boats[run] = p->session.boat;
        wake_local_close(&local);
        boat_session_destroy(&p->session);
    }
    CHECK(boats[0].position.x == boats[1].position.x && boats[0].position.y == boats[1].position.y);
    CHECK(boats[0].heading == boats[1].heading && boats[0].velocity.x == boats[1].velocity.x);
    return 0;
}

// A world with several starts: three good, and the bad ones below.
static const BoatGeneratedStart GOOD[] = { { "Harbour", { 0, 0 }, 0.5f },
    { "North Strait", { 60, -80 }, -1.0f }, { "South Reef", { -90, 70 }, 2.5f } };

static int open_runtime(TestGenerated *w, const BoatGeneratedStart *starts, size_t count)
{
    test_generated_fill(w, 0);
    w->world.starts = starts;
    w->world.start_count = count;
    CHECK(boat_generated_world_open(&w->world, &w->map, &w->surface));
    return 0;
}

static int runtime_starts(void)
{
    static TestGenerated w;
    CHECK(!open_runtime(&w, GOOD, 3));
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &w.definition));
    static BoatSession session;
    boat_session_init(&session, &resources, water_of(&resources));
    const char *names[] = { "Harbour", "north strait", "SOUTH REEF" };
    for (int i = 0; i < 3; ++i) {
        BoatLaunch launch;
        const char *rejected = (const char *)1;
        CHECK(boat_world_launch(&resources, names[i], &launch, &rejected) && !rejected);
        CHECK(launch.name == GOOD[i].name);
        CHECK(launch.position.x == GOOD[i].position.x && launch.heading == GOOD[i].heading);
        boat_session_set_launch(&session, launch.position, launch.heading);
        CHECK(at_rest(&session.boat, GOOD[i].position, GOOD[i].heading));
        drive_away(&session);
        CHECK(!at_rest(&session.boat, GOOD[i].position, GOOD[i].heading));
        boat_session_restart(&session, water_of(&resources));
        CHECK(at_rest(&session.boat, GOOD[i].position, GOOD[i].heading));
    }
    BoatLaunch launch;
    CHECK(!boat_world_launch(&resources, "Nowhere", &launch, NULL));
    CHECK(boat_world_launch(&resources, NULL, &launch, NULL) && !launch.name);
    CHECK(launch.position.x == w.world.spawn.x && launch.heading == w.world.spawn_heading);
    boat_session_destroy(&session);
    boat_world_resources_destroy(&resources);
    CHECK(boat_generated_world_close(&w.world));
    test_generated_free(&w);
    return 0;
}

static int bad_starts(void)
{
    static TestGenerated w;
    const BoatGeneratedStart bad[] = { { "Land", { 170, 0 }, 0 }, // In the shore strip.
        { "Far", { 5000, 5000 }, 0 }, // Outside the map.
        { "Shore", { 147, 0 }, 0 }, // Water, but inside hull clearance.
        { "NaNx", { NAN, 0 }, 0 }, { "NaNz", { 0, NAN }, 0 }, { "NaNh", { 0, 0 }, NAN },
        { "Inf", { INFINITY, 0 }, 0 }, { "", { 0, 0 }, 0 }, { NULL, { 0, 0 }, 0 },
        { "Fine", { 0, 0 }, 1 } };
    CHECK(!open_runtime(&w, bad, sizeof(bad) / sizeof(bad[0])));
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &w.definition));
    for (size_t i = 0; i + 1 < sizeof(bad) / sizeof(bad[0]); ++i) {
        CHECK(!boat_world_start_valid(&resources, &bad[i]));
        if (!bad[i].name || !bad[i].name[0])
            continue; // Never chosen by name.
        BoatLaunch launch = { 0 };
        const char *rejected = NULL;
        CHECK(boat_world_launch(&resources, bad[i].name, &launch, &rejected));
        CHECK(rejected == bad[i].name && !launch.name); // Reported by name, replaced by the spawn.
        CHECK(launch.position.x == w.world.spawn.x && launch.position.y == w.world.spawn.y);
        CHECK(
            boat_world_start_valid(&resources, &(BoatGeneratedStart) { "s", launch.position, 0 }));
    }
    BoatLaunch launch;
    const char *rejected = NULL;
    CHECK(boat_world_start_valid(&resources, &bad[9]));
    CHECK(boat_world_launch(&resources, "fine", &launch, &rejected) && !rejected
        && launch.name == bad[9].name);
    boat_world_resources_destroy(&resources);
    CHECK(boat_generated_world_close(&w.world));
    test_generated_free(&w);
    return 0;
}

// The reasons the app prints: each refusal is named, counted and explained; good starts and
// worlds without starts or generation report nothing.
static int start_reasons(void)
{
    static TestGenerated w;
    const BoatGeneratedStart mixed[] = { { "Fine", { 0, 0 }, 1 }, { "Land", { 170, 0 }, 0 },
        { "NaNx", { NAN, 0 }, 0 }, { "", { 0, 0 }, 0 }, { NULL, { 0, 0 }, 0 },
        { "Good", { 0, 0 }, 2 }, { "Inf", { 0, 0 }, INFINITY } };
    CHECK(!open_runtime(&w, mixed, sizeof(mixed) / sizeof(mixed[0])));
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &w.definition));
    CHECK(boat_world_start_reason(&resources, &mixed[0]) == BOAT_START_OK);
    CHECK(boat_world_start_reason(&resources, &mixed[1]) == BOAT_START_NOT_WATER);
    CHECK(boat_world_start_reason(&resources, &mixed[2]) == BOAT_START_NOT_FINITE);
    CHECK(boat_world_start_reason(&resources, &mixed[3]) == BOAT_START_UNNAMED);
    CHECK(boat_world_start_reason(&resources, &mixed[4]) == BOAT_START_UNNAMED);
    CHECK(boat_world_start_reason(&resources, NULL) == BOAT_START_UNNAMED);
    CHECK(boat_world_start_reason(NULL, &mixed[0]) == BOAT_START_NO_WORLD);
    BoatStartRefusal refused[8];
    CHECK(boat_world_refused_starts(&resources, refused, 8) == 5);
    CHECK(!strcmp(refused[0].name, "Land") && refused[0].reason == BOAT_START_NOT_WATER);
    CHECK(!strcmp(refused[1].name, "NaNx") && refused[1].reason == BOAT_START_NOT_FINITE);
    CHECK(refused[2].reason == BOAT_START_UNNAMED && !strcmp(refused[2].name, ""));
    CHECK(refused[3].reason == BOAT_START_UNNAMED && !refused[3].name);
    CHECK(refused[4].reason == BOAT_START_NOT_FINITE);
    // A short buffer still counts every refusal and writes only what fits.
    CHECK(boat_world_refused_starts(&resources, refused, 1) == 5);
    CHECK(boat_world_refused_starts(&resources, NULL, 0) == 5);
    for (int i = 1; i <= 4; ++i)
        CHECK(strlen(boat_start_reason_text((BoatStartReason)i)) > 4);
    boat_world_resources_destroy(&resources);
    CHECK(boat_generated_world_close(&w.world));
    test_generated_free(&w);
    // Nothing is refused where there is nothing to refuse.
    CHECK(!open_runtime(&w, GOOD, 3));
    CHECK(boat_world_resources_init(&resources, &w.definition));
    CHECK(boat_world_refused_starts(&resources, refused, 8) == 0);
    boat_world_resources_destroy(&resources);
    CHECK(boat_generated_world_close(&w.world));
    test_generated_free(&w);
    CHECK(boat_world_refused_starts(test_world(BOAT_LOCATION_BASIN), refused, 8) == 0);
    CHECK(boat_world_refused_starts(test_world(BOAT_LOCATION_ARCHIPELAGO), refused, 8) == 0);
    return 0;
}

static int no_starts(void)
{
    static TestGenerated w;
    BoatLaunch launch = { 0 };
    for (int pass = 0; pass < 2; ++pass) {
        CHECK(!open_runtime(&w, NULL, pass ? 3 : 0)); // A count without a list reads nothing.
        BoatWorldResources resources;
        CHECK(boat_world_resources_init(&resources, &w.definition));
        CHECK(boat_world_launch(&resources, NULL, &launch, NULL) && !launch.name);
        CHECK(boat_world_launch(&resources, "", &launch, NULL));
        CHECK(!boat_world_launch(&resources, "Harbour", &launch, NULL));
        boat_world_resources_destroy(&resources);
        CHECK(boat_generated_world_close(&w.world));
        test_generated_free(&w);
    }
    // The compiled basin is no generated world.
    CHECK(!boat_world_launch(test_world(BOAT_LOCATION_BASIN), NULL, &launch, NULL));
    // The compiled world's own spawn is clear water.
    const BoatWorldResources *compiled = test_world(BOAT_LOCATION_ARCHIPELAGO);
    const BoatGeneratedWorld *world = boat_generated_world(compiled->definition->map);
    CHECK(boat_world_start_valid(compiled, &(BoatGeneratedStart) { "spawn", world->spawn, 0 }));
    return 0;
}

static int reset_balance(void)
{
    static TestGenerated w;
    CHECK(!open_runtime(&w, GOOD, 3));
    uint64_t generation = boat_map_generation(&w.map);
    CHECK(generation && boat_generated_borrows(generation) == 0);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &w.definition));
    CHECK(boat_generated_borrows(generation) == 1);
    static BoatSession session;
    boat_session_init(&session, &resources, water_of(&resources));
    boat_session_set_launch(&session, GOOD[1].position, GOOD[1].heading);
    for (int i = 0; i < 20; ++i) {
        drive_away(&session);
        boat_session_restart(&session, water_of(&resources));
        CHECK(at_rest(&session.boat, GOOD[1].position, GOOD[1].heading));
        CHECK(boat_generated_borrows(generation) == 1); // Reuses the open resources.
        CHECK(!boat_generated_world_close(&w.world)); // Still borrowed.
    }
    boat_session_destroy(&session);
    boat_world_resources_destroy(&resources);
    CHECK(boat_generated_borrows(generation) == 0);
    CHECK(boat_generated_world_close(&w.world));
    test_generated_free(&w);
    return 0;
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = { { "reset_returns_to_start", reset_returns_to_start, false },
        { "reset_keeps_clock", reset_keeps_clock, false },
        { "runtime_starts", runtime_starts, false }, { "bad_starts", bad_starts, false },
        { "start_reasons", start_reasons, false }, { "no_starts", no_starts, false },
        { "reset_balance", reset_balance, false } };
    int result = test_cases_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
    test_worlds_close();
    return result;
}
