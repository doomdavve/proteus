// R0 fixture: a shortened river route and one independently owned physical ferry wake.
#include "core/boat_fleet.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/boat_race.h"
#include "core/boat_throttle.h"
#include "core/waterfront_traffic.h"
#include "platform/boat_image.h"
#include "plugins/boat_plugin_catalog.h"
#include "render/boat_view.h"
#include "scenery/boat_scenery.h"
#include "session/boat_session.h"
#include "support/boat_test_world.h"
#include "tools/boat_race_plugin.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x);                                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

typedef struct {
    BoatWakeObjects wakes;
    BoatWakeObjects traffic;
    bool traffic_enabled;
} TrialWakes;

static RacePlugin plugin;
static const char *plugin_path;
static bool plugin_enabled;

static void load_scenery(void)
{
    if (boat_scenery_load_all("assets/")
        && boat_scenery_load_location(&test_river_definition, "assets/"))
        return;
    if (!boat_scenery_load_all(PROTEUS_SOURCE_DIR "/assets/")
        || !boat_scenery_load_location(&test_river_definition, PROTEUS_SOURCE_DIR "/assets/")) {
        fprintf(stderr,
            "Cannot load the scenery packs from " PROTEUS_SOURCE_DIR "/assets/geometry/.\n");
        exit(1);
    }
}

static void trial_wakes_reset(TrialWakes *objects, BoatSession *session)
{
    *objects = (TrialWakes) { 0 };
    CHECK(boat_wake_objects_init(
        &objects->wakes, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    session->world.water.objects = &objects->wakes;
}

static void trial_step(BoatSession *session, BoatInput input, TrialWakes *objects)
{
    if (objects)
        boat_wake_objects_advance(&objects->wakes);
    if (objects && objects->traffic_enabled)
        CHECK(waterfront_traffic_wakes_step(
            &objects->traffic, boat_session_time(session) + BOAT_TICK_SECONDS));
    boat_session_step(session, input);
    if (objects) {
        double now = boat_session_time(session);
        BoatWakeStern s = boat_wake_stern(&session->boat, &session->world, now);
        CHECK(boat_wake_objects_track(&objects->wakes, 0, (BoatVec2) { (float)s.x, (float)s.z },
            (float)hypot(s.vx, s.vz), (float)s.wet));
    }
}

static const BoatRaceCourse *bundled_course(void)
{
    static BoatPluginRevision revision;
    static bool ready;
    if (!ready) {
        const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.river-sprint");
        BoatPluginDiagnostic diagnostic = { 0 };
        CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &diagnostic));
        ready = true;
    }
    return &revision.race.course;
}

static const BoatRaceCourse *preview_course(void)
{
    return plugin_enabled ? &boat_plugin_host_active(&plugin.host)->race.course : bundled_course();
}

static const BoatVec2 route[]
    = { { -180, -250 }, { -40, -360 }, { 220, -510 }, { 454, -678 }, { 600, -800 } };
#define ROUTE_COUNT (sizeof(route) / sizeof(*route))

static BoatVesselWake ferry(void)
{
    BoatVec2 direction = boat_vec2_norm((BoatVec2) { 110, 140 });
    return (BoatVesselWake) { .origin
        = boat_vec2_sub((BoatVec2) { -30, -385 }, boat_vec2_scale(direction, 144)),
        .direction = direction,
        .started = -12,
        .speed = 12,
        .height = 3,
        .duration = 24,
        .lifetime = 40,
        .wavelength = 8,
        .spread = 3,
        .half_width = 14 };
}

static float heading_to(BoatVec2 a, BoatVec2 b) { return atan2f(b.x - a.x, a.y - b.y); }

static void start(BoatSession *session, TrialWakes *objects, bool source, double delay)
{
    BoatWater water = { 0 };
    if (source)
        water.vessel = ferry();
    boat_session_init(session, test_world(BOAT_LOCATION_OUTER), water);
    session->boat.position = route[0];
    session->boat.heading = heading_to(route[0], route[1]);
    boat_session_set_tick(session, (uint64_t)llround(delay * BOAT_TICK_HZ));
    trial_wakes_reset(objects, session);
    objects->wakes.tick = session->tick;
    objects->traffic_enabled = source;
    if (source) {
        CHECK(waterfront_traffic_wakes_init(&objects->traffic, boat_session_time(session)));
        session->world.water.traffic_objects = &objects->traffic;
    }
    boat_presentation_reset(&session->presentation);
    session->presentation.camera_heading = session->boat.heading;
}

static BoatInput pilot(const Boat *boat, BoatVec2 target, float thrust)
{
    float error = remainderf(heading_to(boat->position, target) - boat->heading, 2 * BOAT_PI);
    float wheel = boat_clamp(1.5f * error - .8f * boat->yaw_velocity, -.6f, .6f);
    return (BoatInput) { .steering_rate = boat_clamp((wheel - boat->wheel) / BOAT_STEP, -1, 1),
        .throttle_rate = boat_throttle_rate(boat->throttle, thrust) };
}

static void advance_target(const Boat *boat, unsigned *next)
{
    if (*next >= ROUTE_COUNT)
        return;
    BoatVec2 delta = boat_vec2_sub(route[*next], route[*next - 1]);
    // A forward half-plane finish supports a swept crossing without a proximity slowdown.
    if (boat_vec2_dot(boat_vec2_sub(boat->position, route[*next]), delta) >= 0)
        ++*next;
}

// Count actual positive local maxima across one side of a fully developed packet.
// This catches extra small crests as well as a reversed centre/outer height taper.
static void crest_profile(BoatVesselWake w)
{
    BoatVec2 side = { -w.direction.y, w.direction.x };
    float emitted = w.duration * .5f, age = w.lifetime * .5f;
    double time = w.started + emitted + age;
    float peaks[4] = { 0 }, previous = 0, before = 0;
    unsigned count = 0;
    for (int i = 0; i <= 4000; ++i) {
        float q = -w.half_width - .1f + (2 * w.half_width + .2f) * i / 4000;
        float radius = w.spread * age + q;
        CHECK(radius > 2);
        float across = sqrtf(radius * radius - 4);
        BoatVec2 p = boat_vec2_add(w.origin,
            boat_vec2_add(
                boat_vec2_scale(w.direction, w.speed * emitted), boat_vec2_scale(side, across)));
        float height = boat_vessel_wake_query(w, p, time).height;
        if (previous > 0 && previous > before && previous >= height) {
            CHECK(count < 4);
            peaks[count++] = previous;
        }
        before = previous;
        previous = height;
    }
    CHECK(count == 3);
    CHECK(peaks[1] > peaks[0] * 2 && peaks[1] > peaks[2] * 2);
    CHECK(peaks[0] > peaks[1] * .15f && peaks[2] > peaks[1] * .15f);
    CHECK(fabsf(peaks[0] - peaks[2]) < .001f);
    printf("ferry_crest_profile count=%u heights=%.3f,%.3f,%.3f\n", count, peaks[0], peaks[1],
        peaks[2]);
}

static void contracts(void)
{
    BoatVesselWake w = ferry();
    CHECK(boat_vessel_wake_valid(w));
    crest_profile(w);
    crest_profile(bundled_course()->source);
    CHECK(!boat_vessel_wake_valid((BoatVesselWake) { 0 }));
    BoatVesselWake invalid = w;
    invalid.direction.x = NAN;
    CHECK(!boat_vessel_wake_valid(invalid));
    // Finite differences verify both spatial derivatives and surface velocity. Include
    // smooth support boundaries, a rotated track and a month-long world-clock translation.
    unsigned nonzero = 0;
    for (int ti = -13; ti <= 53; ti += 2)
        for (int x = -270; x < -30; x += 13)
            for (int z = -520; z < -180; z += 17) {
                BoatVec2 p = { x + .17f, z + .31f };
                BoatVesselWakeSample q = boat_vessel_wake_query(w, p, ti);
                float e = .02f;
                float dx = (boat_vessel_wake_query(w, (BoatVec2) { p.x + e, p.y }, ti).height
                               - boat_vessel_wake_query(w, (BoatVec2) { p.x - e, p.y }, ti).height)
                    / (2 * e);
                float dz = (boat_vessel_wake_query(w, (BoatVec2) { p.x, p.y + e }, ti).height
                               - boat_vessel_wake_query(w, (BoatVec2) { p.x, p.y - e }, ti).height)
                    / (2 * e);
                float dt = (boat_vessel_wake_query(w, p, ti + .001).height
                               - boat_vessel_wake_query(w, p, ti - .001).height)
                    / .002f;
                CHECK(isfinite(q.height) && fabsf(q.height) <= w.height);
                CHECK(fabsf(dx - q.gradient.x) < .004f);
                CHECK(fabsf(dz - q.gradient.y) < .004f);
                CHECK(fabsf(dt - q.vertical_velocity) < .004f);
                BoatVesselWake shifted = w;
                shifted.started += 2592000;
                BoatVesselWakeSample later = boat_vessel_wake_query(shifted, p, ti + 2592000.0);
                CHECK(q.height == later.height && q.vertical_velocity == later.vertical_velocity);
                if (fabsf(q.height) > .1f)
                    ++nonzero;
            }
    CHECK(nonzero > 100);
    // Restore the real fleet across the encounter, including all four ordinary player wakes.
    BoatFleet a, b;
    CHECK(boat_fleet_init(&a, test_world(BOAT_LOCATION_OUTER), (BoatWater) { .vessel = w },
        BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        Boat boat;
        boat_reset(&boat);
        boat.position = boat_vec2_add(route[0], (BoatVec2) { 0, (float)i * 12 });
        boat.heading = heading_to(route[0], route[1]);
        boat_fleet_place(&a, i, boat);
    }
    BoatFleetState checkpoint;
    for (int t = 0; t < 900; ++t) {
        BoatInput inputs[BOAT_FLEET_SLOTS];
        for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
            inputs[i] = pilot(&a.state.slots[i].boat, route[1], .8f);
        CHECK(boat_fleet_step(&a, inputs) && !a.stats.emission_failures);
    }
    boat_fleet_save(&a, &checkpoint);
    CHECK(boat_fleet_init(
        &b, a.world.resources, a.world.water, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
    boat_fleet_restore(&b, &checkpoint);
    for (int t = 0; t < 900; ++t) {
        BoatInput inputs[BOAT_FLEET_SLOTS];
        for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
            inputs[i] = pilot(&a.state.slots[i].boat, route[1], .8f);
        CHECK(boat_fleet_step(&a, inputs) && boat_fleet_step(&b, inputs));
        CHECK(!a.stats.emission_failures && !b.stats.emission_failures);
        CHECK(boat_fleet_hash(&a.state) == boat_fleet_hash(&b.state));
    }
    CHECK(a.state.wakes.emitted > 0);
    // Source hull contact is physical, including vertical separation.
    BoatVec2 ship;
    CHECK(boat_vessel_wake_position(w, 0, &ship));
    WaterfrontTrafficContact contact;
    CHECK(waterfront_traffic_contact_height(
        ship, 0, 2, 2, 1, -1, 1, (BoatWater) { .vessel = w }, 0, &contact));
    CHECK(contact.vessel == WATERFRONT_TRAFFIC_TRIAL);
    CHECK(!waterfront_traffic_contact_height(
        ship, 0, 2, 2, 1, 30, 32, (BoatWater) { .vessel = w }, 0, &contact));
}

static void traffic_contracts(void)
{
    BoatWakeObjects traffic, restored;
    CHECK(waterfront_traffic_wakes_init(&traffic, 0));
    restored = traffic;
    for (int t = 1; t <= 120; ++t) {
        CHECK(waterfront_traffic_wakes_step(&traffic, t / 120.0));
        CHECK(waterfront_traffic_wakes_step(&restored, t / 120.0));
        CHECK(memcmp(&traffic, &restored, sizeof(traffic)) == 0);
    }
    for (unsigned i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        float peak = 0;
        for (unsigned j = i * BOAT_OBJECT_PER_BOAT; j < (i + 1) * BOAT_OBJECT_PER_BOAT; ++j) {
            const BoatWakeObject *o = &traffic.objects[j];
            if (!o->amplitude)
                continue;
            float age = (traffic.tick - o->born) / 120.0f;
            BoatVec2 normal = { -o->direction.y, o->direction.x };
            BoatVec2 p = boat_vec2_add(o->position, boat_vec2_scale(normal, .9f + 2.4f * age));
            BoatWakeObjectSample q = boat_wake_objects_query_emitter(&traffic, i, p);
            peak = fmaxf(peak, fabsf(q.height));
            BoatWater water = { .traffic_objects = &traffic };
            BoatWaterSample sample = boat_water_query(water, p, 1);
            BoatWakeObjectSample all = boat_wake_objects_query(&traffic, p);
            CHECK(fabsf(sample.height - all.height) < .000001f);
            CHECK(fabsf(sample.velocity.y - all.vertical_velocity) < .000001f);
        }
        printf("scenery_emitter=%u peak_sampled_height=%.4f\n", i, peak);
        CHECK(peak > .01f); // Includes the 2.2 m/s passing runabout, below player wake threshold.
    }
    CHECK(traffic.live > 0 && traffic.live <= BOAT_OBJECT_CAPACITY);
    WaterfrontTrafficFrame ordinary, trial;
    waterfront_traffic_evaluate((BoatWater) { 0 }, 1, &ordinary);
    waterfront_traffic_evaluate(
        (BoatWater) { .traffic_objects = &traffic, .vessel = ferry() }, 1, &trial);
    CHECK(ordinary.wake_count == WATERFRONT_TRAFFIC_WAKES);
    CHECK(trial.wake_count > ordinary.wake_count
        && trial.wake_count <= WATERFRONT_TRAFFIC_WAKE_CAPACITY);
    CHECK(trial.wakes[0].pose.scale.x > ordinary.wakes[0].pose.scale.x);
}

typedef struct {
    double seconds, flight;
    float distance, min_clearance, max_height, min_source_distance, end_speed;
    unsigned jumps, landings, capsizes;
    float encounter_min_speed;
    bool finished;
} Report;

static Report measure(bool source, double delay, float thrust, float offset, bool player_wakes)
{
    BoatSession session;
    TrialWakes objects;
    start(&session, &objects, source, delay);
    session.presentation_enabled = false;
    if (!player_wakes) {
        session.world.water.objects = NULL;
        session.world.water.traffic_objects = NULL;
    }
    session.boat.position.y += offset;
    unsigned next = 1;
    Report r = { .min_clearance = 1000, .min_source_distance = 1000, .encounter_min_speed = 1000 };
    BoatMotionState previous = session.boat.motion_state;
    for (unsigned t = 0; t < 90 * BOAT_TICK_HZ && next < ROUTE_COUNT; ++t) {
        Boat before = session.boat;
        trial_step(
            &session, pilot(&session.boat, route[next], thrust), player_wakes ? &objects : NULL);
        advance_target(&session.boat, &next);
        r.seconds += BOAT_TICK_SECONDS;
        r.distance += boat_vec2_dist(before.position, session.boat.position);
        r.max_height = fmaxf(r.max_height, session.boat.height);
        if (r.seconds >= 8 && r.seconds <= 30)
            r.encounter_min_speed
                = fminf(r.encounter_min_speed, boat_vec2_len(session.boat.velocity));
        bool clear = boat_hull_clear(&session.boat, &session.world, boat_session_time(&session));
        if (!clear)
            r.min_clearance = 0;
        BoatVec2 ship;
        if (source && boat_vessel_wake_position(ferry(), boat_session_time(&session), &ship))
            r.min_source_distance
                = fminf(r.min_source_distance, boat_vec2_dist(ship, session.boat.position));
        if (session.boat.motion_state == BOAT_AIRBORNE) {
            r.flight += BOAT_TICK_SECONDS;
            if (previous != BOAT_AIRBORNE)
                ++r.jumps;
        }
        if (session.boat.motion_state == BOAT_CAPSIZED && previous != BOAT_CAPSIZED)
            ++r.capsizes;
        previous = session.boat.motion_state;
    }
    r.finished = next == ROUTE_COUNT;
    r.landings = session.boat.landings;
    r.end_speed = boat_vec2_len(session.boat.velocity);
    boat_session_destroy(&session);
    return r;
}

// A local straight approach isolates speed/angle from the route controller. No player
// emitter is installed in the first half; the second half includes a crossing player trail.
static void approaches(void)
{
    puts("approach_speed,angle,player_overlap,jumps,landings,flight_s,capsizes,min_hull_clear");
    BoatVesselWake w = ferry();
    BoatVec2 centre = { -30, -385 };
    BoatVec2 forward = boat_vec2_norm(boat_vec2_sub(route[1], route[0]));
    for (int speed = 12; speed <= 24; speed += 6)
        for (int angle = -20; angle <= 20; angle += 20)
            for (int overlap = 0; overlap <= 1; ++overlap) {
                BoatSession session;
                BoatWater water = { .vessel = w };
                BoatWakeObjects objects;
                CHECK(boat_wake_objects_init(
                    &objects, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT));
                // Seed a real, separately owned player-emitter trail crossing the ferry's crests.
                for (unsigned tick = 0; tick <= 600; ++tick) {
                    if (tick)
                        boat_wake_objects_advance(&objects);
                    CHECK(boat_wake_objects_track(
                        &objects, 3, (BoatVec2) { -170 + tick * .2f, -350 }, 24, 1));
                }
                if (overlap)
                    water.objects = &objects;
                boat_session_init(&session, test_world(BOAT_LOCATION_OUTER), water);
                session.presentation_enabled = false;
                boat_session_set_tick(&session, 600);
                BoatVec2 direction = boat_vec2_rotate(forward, angle * BOAT_DEG2RAD);
                session.boat.position = boat_vec2_sub(centre, boat_vec2_scale(direction, 80));
                session.boat.heading = atan2f(direction.x, -direction.y);
                session.boat.velocity = boat_vec2_scale(direction, (float)speed);
                session.boat.throttle = session.boat.engine_response = 1;
                BoatMotionState previous = session.boat.motion_state;
                unsigned jumps = 0, capsizes = 0;
                double flight = 0;
                bool clear = true;
                for (unsigned t = 0; t < 7 * BOAT_TICK_HZ; ++t) {
                    if (overlap)
                        boat_wake_objects_advance(&objects);
                    CHECK(boat_session_step(&session, (BoatInput) { 0 }));
                    if (session.boat.motion_state == BOAT_AIRBORNE) {
                        flight += BOAT_TICK_SECONDS;
                        if (previous != BOAT_AIRBORNE)
                            ++jumps;
                    }
                    if (session.boat.motion_state == BOAT_CAPSIZED && previous != BOAT_CAPSIZED)
                        ++capsizes;
                    previous = session.boat.motion_state;
                    clear &= boat_hull_clear(
                        &session.boat, &session.world, boat_session_time(&session));
                }
                printf("%d,%d,%d,%u,%u,%.3f,%u,%d\n", speed, angle, overlap, jumps,
                    session.boat.landings, flight, capsizes, clear);
                CHECK(jumps > 0 && session.boat.landings > 0 && !capsizes && clear);
                boat_session_destroy(&session);
            }
    Report alone = measure(true, 0, 1, 0, false);
    printf("source_without_player_wakes seconds=%.3f jumps=%u landings=%u\n", alone.seconds,
        alone.jumps, alone.landings);
    CHECK(alone.finished && alone.jumps > 0 && !alone.capsizes);
}

static void source_bounds(void)
{
    BoatVesselWake w = ferry();
    BoatVec2 side = { -w.direction.y, w.direction.x };
    float shore = 1000;
    for (int tick = 0; tick <= 24 * BOAT_TICK_HZ; ++tick) {
        BoatVec2 centre
            = boat_vec2_add(w.origin, boat_vec2_scale(w.direction, w.speed * tick / BOAT_TICK_HZ));
        // Full ferry footprint plus one metre of clearance to the shore and bridge legs.
        for (int end = -1; end <= 1; end += 2)
            for (int edge = -1; edge <= 1; edge += 2) {
                BoatVec2 p = boat_vec2_add(centre,
                    boat_vec2_add(boat_vec2_scale(w.direction, end * BOAT_VESSEL_LENGTH * .5f),
                        boat_vec2_scale(side, edge * BOAT_VESSEL_BEAM * .5f)));
                CHECK(test_outer_water(p, 1));
            }
        float lo = 0, hi = 200;
        for (int i = 0; i < 12; ++i) {
            float mid = (lo + hi) * .5f;
            if (test_outer_water(centre, mid))
                lo = mid;
            else
                hi = mid;
        }
        shore = fminf(shore, lo);
    }
    printf("source_centre_min_shore_m=%.2f source_bytes=%zu source_count=1 history_records=0\n",
        shore, sizeof(w));
    clock_t begin = clock();
    double sum = 0;
    for (int i = 0; i < 100000; ++i)
        sum += boat_vessel_wake_query(w, (BoatVec2) { -160 + (i % 150), -350 }, 10).height;
    printf("source_query_ns=%.1f checksum=%.6f\n", (double)(clock() - begin) / CLOCKS_PER_SEC * 1e4,
        sum);
}

static void checks(void)
{
    contracts();
    traffic_contracts();
    source_bounds();
    approaches();
    float length = 0;
    for (unsigned i = 1; i < ROUTE_COUNT; ++i) {
        length += boat_vec2_dist(route[i - 1], route[i]);
        for (int j = 0; j <= 100; ++j) {
            BoatVec2 p = boat_vec2_lerp(route[i - 1], route[i], j / 100.0f);
            CHECK(test_outer_water(p, 12));
        }
    }
    printf("prototype_polyline_m=%.2f required_average_55s=%.2f\n", length, length / 55);
    puts("source,delay,thrust,offset,finished,seconds,metres,mean_mps,jumps,landings,flight_s,max_"
         "height,capsizes,hull_clear,min_source_m,end_mps,encounter_min_mps");
    for (int source = 0; source <= 1; ++source)
        for (int arrival = 0; arrival <= (source ? 2 : 0); ++arrival)
            for (int speed = 0; speed <= 1; ++speed)
                for (int line = -1; line <= 1; ++line) {
                    Report r = measure(source, arrival * 3, speed ? 1 : .75f, line * 10, true);
                    printf("%d,%d,%.2f,%d,%d,%.3f,%.2f,%.2f,%u,%u,%.3f,%.3f,%u,%d,%.1f,%.2f,%.2f\n",
                        source, arrival * 3, speed ? 1.0 : .75, line * 10, r.finished, r.seconds,
                        r.distance, r.distance / r.seconds, r.jumps, r.landings, r.flight,
                        r.max_height, r.capsizes, r.min_clearance > 0, r.min_source_distance,
                        r.end_speed, r.encounter_min_speed);
                    CHECK(r.finished && !r.capsizes && r.min_clearance > 0);
                    CHECK(!source
                        || (r.min_source_distance > 30 && r.jumps > 0 && r.landings == r.jumps
                            && r.seconds >= 45 && r.seconds <= 60));
                }
    puts("boat_race_trial=ok");
}

// Keep the historical R0 checks intact; opt into the current race layout for visual previews.
static void preview_start(BoatSession *session, TrialWakes *objects, bool source, bool skill)
{
    start(session, objects, source, 0);
    if (skill) {
        objects->traffic_enabled = false;
        session->world.water.traffic_objects = NULL;
        session->world.water.vessel = source ? preview_course()->source : (BoatVesselWake) { 0 };
        session->world.water.storm = source ? preview_course()->storm : (BoatStorm) { 0 };
        // Start behind the buoy row at an authored grid slot, as a race entrant does.
        session->boat.position = preview_course()->grid[0];
        BoatVec2 direction = preview_course()->start.direction;
        session->boat.heading = atan2f(direction.x, -direction.y);
        boat_presentation_reset(&session->presentation);
        session->presentation.camera_heading = session->boat.heading;
    }
}

static BoatVec2 preview_target(unsigned next, bool skill)
{
    const BoatRaceCourse *course = preview_course();
    if (skill)
        return course->gates[next <= course->gate_count ? next - 1 : course->gate_count - 1].centre;
    return route[next < ROUTE_COUNT ? next : ROUTE_COUNT - 1];
}

static void preview_advance(const Boat *boat, BoatVec2 previous, unsigned *next, bool skill)
{
    if (!skill) {
        advance_target(boat, next);
        return;
    }
    const BoatRaceCourse *course = preview_course();
    while (*next <= course->gate_count
        && boat_race_cross(&course->gates[*next - 1], previous, boat->position) >= 0)
        ++*next;
}

static void usage(void)
{
    fprintf(stderr,
        "Usage: boat_race_trial --check | --output FILE [--time 0..90] [--skill-course] "
        "[--plugin DIR] [--no-source] [--wave-scale 0..4] [--renderer cpu]\n");
}

int main(int argc, char **argv)
{
    load_scenery();
    bool check = false, source = true, skill = false;
    const char *output = NULL;
    double seconds = 12;
    float wave_scale = 1;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--check"))
            check = true;
        else if (!strcmp(argv[i], "--plugin") && i + 1 < argc) {
            plugin_path = argv[++i];
            skill = true;
        } else if (!strcmp(argv[i], "--skill-course"))
            skill = true;
        else if (!strcmp(argv[i], "--no-source"))
            source = false;
        else if (!strcmp(argv[i], "--wave-scale") && i + 1 < argc) {
            char *end;
            wave_scale = strtof(argv[++i], &end);
            if (*end || !isfinite(wave_scale) || wave_scale < 0 || wave_scale > 4)
                return 2;
        } else if (!strcmp(argv[i], "--renderer") && i + 1 < argc) {
            const char *name = argv[++i];
            if (!strcmp(name, "gpu")) {
                fprintf(stderr,
                    "boat_race_trial is CPU-only; --renderer gpu is no longer supported.\n");
                usage();
                return 2;
            }
            if (strcmp(name, "cpu")) {
                usage();
                return 2;
            }
        } else if (!strcmp(argv[i], "--gpu-check") || !strcmp(argv[i], "--play")
            || !strcmp(argv[i], "--frames")) {
            fprintf(stderr, "boat_race_trial is CPU-only; %s is no longer supported.\n", argv[i]);
            usage();
            return 2;
        } else if (!strcmp(argv[i], "--output") && i + 1 < argc)
            output = argv[++i];
        else if (!strcmp(argv[i], "--time") && i + 1 < argc) {
            char *end;
            seconds = strtod(argv[++i], &end);
            if (*end || !isfinite(seconds) || seconds < 0 || seconds > 90)
                return 2;
        } else {
            usage();
            return 2;
        }
    }
    if (plugin_path && check) {
        fprintf(stderr,
            "--plugin is for local preview; use validate_boat_plugin_race for headless checks.\n");
        return 2;
    }
    if (plugin_path
        && !race_plugin_open(&plugin, plugin_path, test_world(BOAT_LOCATION_OUTER), 0.0)) {
        test_worlds_close();
        return 1;
    }
    plugin_enabled = plugin_path != NULL;
    if (check) {
        checks();
        test_worlds_close();
        return 0;
    }
    if (!output) {
        usage();
        test_worlds_close();
        return 2;
    }
    BoatSession session;
    TrialWakes objects;
    preview_start(&session, &objects, source, skill);
    unsigned next = 1;
    unsigned targets = skill ? preview_course()->gate_count : ROUTE_COUNT - 1;
    for (unsigned t = 0; t < (unsigned)llround(seconds * BOAT_TICK_HZ); ++t) {
        BoatVec2 previous = session.boat.position;
        trial_step(&session,
            pilot(&session.boat, preview_target(next, skill), skill && next > targets ? 0 : 1),
            &objects);
        preview_advance(&session.boat, previous, &next, skill);
    }
    // Captures keep the default driven path/camera so height comparisons share a view.
    session.world.water.storm.height *= wave_scale;
    session.world.water.vessel.height *= wave_scale;

    BoatViewState view = boat_session_view(&session);
    view.race.course = preview_course();
    view.race.enabled = true; // The race room's start, checkpoint and finish lines.
    if (skill)
        view.race.next_gate = (uint8_t)(next - 1);
    BoatCamera camera = { .distance = 40, .height = 14 };
    if (skill)
        camera = (BoatCamera) { .distance = session.world.definition->camera_distance,
            .height = session.world.definition->camera_height };

    Renderer3D cpu = { 0 };
    BoatCpuView cpu_view = { 0 };
    BoatColor pixels[320 * 200];
    CHECK(boat_draw(
        &cpu, &cpu_view, pixels, 320, 200, &view, &session.presentation, &session.world, camera));
    CHECK(boat_image_write_png_rgba(output, 320, 200, (const uint8_t *)pixels));

    boat_cpu_view_destroy(&cpu_view);
    renderer3d_destroy(&cpu);
    boat_session_destroy(&session);
    test_worlds_close();
    return 0;
}
