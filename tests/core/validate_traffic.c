#include "core/boat_clock.h"
#include "core/boat_map.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_route.h"
#include "core/waterfront_traffic.h"
#include "core/waterfront_upstream.h"
#include "render/boat_view.h"
#include "support/boat_test_session.h"

#include "core/boat_math.h"
#include "raylib.h"
#include "render/boat_raylib_types.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "Traffic check failed at %d: %s\n", __LINE__, #test);                  \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int check_vertical_contacts(void)
{
    BoatWater water = { 0 };
    for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        WaterfrontVesselMotion ship = waterfront_traffic_motion(i, 40);
        BoatVec2 p = { -ship.position.x, ship.position.z };
        CHECK(waterfront_traffic_contact_height(p, 0, 2, 1.6f, .75f, -.4f, 2, water, 40, NULL));
        CHECK(!waterfront_traffic_contact_height(p, 0, 2, 1.6f, .75f, 30, 32, water, 40, NULL));
        CHECK(!waterfront_traffic_contact_height(p, 0, 2, 1.6f, .75f, -30, -28, water, 40, NULL));
    }
    const WaterfrontBerth *berths = waterfront_harbor_berths();
    for (int i = 0; i < WATERFRONT_HARBOR_BOATS; ++i) {
        BoatVec2 p = { -berths[i].position.x, berths[i].position.z };
        CHECK(waterfront_harbor_contact_height(p, .35f, -.4f, 2, water, 0, NULL));
        CHECK(!waterfront_harbor_contact_height(p, .35f, 30, 32, water, 0, NULL));
        BoatModelSpec spec = waterfront_harbor_spec(i);
        if (spec.mast_height > 5)
            CHECK(waterfront_harbor_contact_height(p, .35f, 4, 5, water, 0, NULL));
    }
    // Quay remains solid above a low pontoon's clearance height.
    CHECK(waterfront_harbor_contact_height((BoatVec2) { 27.55f, 182 }, .35f, 3, 4, water, 0, NULL));
    CHECK(!waterfront_harbor_contact_height((BoatVec2) { 20, 182 }, .35f, 3, 4, water, 0, NULL));
    return 0;
}

static bool near(BoatVec3 a, BoatVec3 b, float tolerance)
{
    return boat_vec3_dist(a, b) < tolerance;
}

static bool footprints_overlap(
    BoatVec2 a, float ah, float al, float ab, BoatVec2 b, float bh, float bl, float bb)
{
    // Independent projection of the four physical rectangle vertices onto both frames.
    BoatVec2 points[2][4], axes[4];
    float headings[] = { ah, bh }, lengths[] = { al, bl }, beams[] = { ab, bb };
    BoatVec2 centers[] = { a, b };
    for (int hull = 0; hull < 2; ++hull) {
        BoatVec2 right = { cosf(headings[hull]), -sinf(headings[hull]) };
        BoatVec2 forward = { -sinf(headings[hull]), -cosf(headings[hull]) };
        axes[hull * 2] = right;
        axes[hull * 2 + 1] = forward;
        for (int corner = 0; corner < 4; ++corner)
            points[hull][corner] = boat_vec2_add(centers[hull],
                boat_vec2_add(boat_vec2_scale(right, (corner & 1 ? 1 : -1) * beams[hull] * .5f),
                    boat_vec2_scale(forward, (corner & 2 ? 1 : -1) * lengths[hull] * .5f)));
    }
    for (int i = 0; i < 4; ++i) {
        float low[2] = { INFINITY, INFINITY }, high[2] = { -INFINITY, -INFINITY };
        for (int hull = 0; hull < 2; ++hull)
            for (int corner = 0; corner < 4; ++corner) {
                float value = boat_vec2_dot(points[hull][corner], axes[i]);
                low[hull] = fminf(low[hull], value);
                high[hull] = fmaxf(high[hull], value);
            }
        if (high[0] <= low[1] || high[1] <= low[0])
            return false;
    }
    return true;
}

static bool hulls_clear(const Boat *boat, double time)
{
    // Player geometry is offset 0.2 m toward its 2.0 m bow / 1.6 m stern.
    BoatVec2 center = { -boat->position.x - .2f * sinf(boat->heading),
        boat->position.y - .2f * cosf(boat->heading) };
    for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        BoatModelSpec s = waterfront_traffic_spec(i);
        WaterfrontVesselMotion m = waterfront_traffic_motion(i, time);
        if (footprints_overlap(center, boat->heading, 3.6f, 1.5f,
                (BoatVec2) { m.position.x, m.position.z }, m.heading, s.length, s.beam))
            return false;
    }
    return test_river_water(boat->position, .5f);
}

// Exercise the boating snapshot as well as the authored paths: both renderers must
// receive the same flock, and moving stimuli must not introduce frame-history dependence.
// Day-long sessions keep exact route periodicity, smooth motion, and contact/render agreement.
static int check_long_session(void)
{
    const double epochs[] = { 3600.3, 86400.3, 30 * 86400.3 };
    WaterfrontTrafficFrame frame;
    WaterfrontSceneFrame gulls = { 0 }, next = { 0 };
    BoatVec3 far = { 10000, 0, 10000 };
    for (int e = 0; e < 3; ++e) {
        double time = epochs[e];
        waterfront_traffic_evaluate(boat_water_gentle(), time, &frame);
        for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
            double period = waterfront_traffic_period(i);
            WaterfrontVesselMotion m = waterfront_traffic_motion(i, time);
            WaterfrontVesselMotion lap
                = waterfront_traffic_motion(i, time - floor(time / period) * period);
            CHECK(near(m.position, lap.position, .001f) && near(m.velocity, lap.velocity, .001f));
            BoatVec3 finite_difference
                = boat_vec3_scale(boat_vec3_sub(waterfront_traffic_motion(i, time + .01).position,
                                      waterfront_traffic_motion(i, time - .01).position),
                    50);
            CHECK(near(m.velocity, finite_difference, .03f));
            // Rendered pose, moving contact, and route sample use one time evaluation.
            const WaterfrontVesselState *vessel = &frame.vessels[i];
            CHECK(!memcmp(&vessel->motion, &m, sizeof(m)));
            CHECK(
                vessel->pose.position.x == m.position.x && vessel->pose.position.z == m.position.z);
            WaterfrontTrafficContact contact;
            CHECK(waterfront_traffic_contact((BoatVec2) { -m.position.x, m.position.z }, m.heading,
                2, 1.6f, .75f, time, &contact));
            if (contact.vessel != i)
                fprintf(stderr, "contact i=%d actual=%d\n", i, contact.vessel);
            CHECK(contact.vessel == i);
        }
        for (int j = 0; j < frame.wake_count; ++j)
            CHECK(test_river_water(
                (BoatVec2) { -frame.wakes[j].pose.position.x, frame.wakes[j].pose.position.z },
                .5f));
        waterfront_boating_gulls(time, boat_vec3_to_rl(far), (Vector3) { 0 }, &gulls);
        waterfront_boating_gulls(time + 1 / 120.0, boat_vec3_to_rl(far), (Vector3) { 0 }, &next);
        for (int i = 0; i < gulls.gull_count; ++i) {
            float step = boat_vec3_dist(gulls.gulls[i][0].position, next.gulls[i][0].position);
            // Fastest followers fly about 13 m/s; float time would freeze or jump at 30 days.
            CHECK(step > 1e-4f && step < .25f);
            CHECK(fabsf(gulls.gulls[i][1].rotation.x - next.gulls[i][1].rotation.x) < .2f);
        }
    }
    return 0;
}

// L4.1 independent reference: the compiled four-group equations before extraction. It uses
// only explicit time and the default traffic evaluator, so it catches phase, cue, conversion
// and avoidance drift rather than repeating the new evaluator.
static BoatVec3 legacy_gull_path(int index, double time, float *alarm)
{
    int group = index / 8, bird = index % 8;
    static const BoatVec3 roosts[]
        = { { 15, 0, 38 }, { 16, 0, -20 }, { -70, 0, -245 }, { 135, 0, -235 } };
    double social_time = time - bird * .21f;
    float cue = .5f + .5f * sinf(boat_phase(.31f, social_time) + group * 1.9f);
    float feeding = powf(cue, 6);
    float startle = fmaxf(0, sinf(boat_phase(.47f, social_time) + group * 2.3f));
    *alarm = powf(startle, 8);
    float circling = (.29f + group * .025f) * (group % 2 ? -1 : 1);
    float angle = boat_phase(circling, time) + bird * (2 * PI / 8)
        + .14f * sinf(boat_phase(.61f, social_time) + group)
        + .18f * sinf(boat_phase(.23f, time) + bird * 1.3f);
    float radius = 13 + (bird % 3) * 3.2f + 5 * feeding + 7 * *alarm
        + 1.2f * sinf(boat_phase(.37f, time) + bird * 2.1f);
    BoatVec3 center = roosts[group];
    if (group == 2) {
        WaterfrontVesselMotion boat = waterfront_traffic_motion(1, time);
        center = boat_vec3_sub(boat.position, boat_vec3_scale(boat_vec3_norm(boat.velocity), 18));
    }
    return (BoatVec3) { center.x + radius * cosf(angle),
        5 + group * 2 + (bird % 3) * 1.1f + 1.1f * sinf(boat_phase(.83f, time) + bird * 1.7f)
            - 2.5f * feeding + 6 * *alarm,
        center.z + radius * .75f * sinf(angle) };
}

static BoatVec3 legacy_avoid(
    BoatVec3 p, BoatVec3 source, float radius, float strength, float *alarm)
{
    BoatVec3 away = { p.x - source.x, 0, p.z - source.z };
    float response = expf(-boat_vec3_len_sqr(away) / (radius * radius));
    *alarm = fmaxf(*alarm, response * strength);
    p = boat_vec3_add(p, boat_vec3_scale(away, response * strength * .4f));
    p.y += response * strength * 7;
    return p;
}

static BoatVec3 legacy_gull_position(
    int index, double time, BoatVec3 player, BoatVec3 velocity, float *alarm)
{
    BoatVec3 p = legacy_gull_path(index, time, alarm);
    BoatVec3 separation = { 0 };
    for (int neighbor = index / 8 * 8; neighbor < index / 8 * 8 + 8; ++neighbor) {
        if (neighbor == index)
            continue;
        float ignored;
        BoatVec3 delta = boat_vec3_sub(p, legacy_gull_path(neighbor, time, &ignored));
        separation = boat_vec3_add(
            separation, boat_vec3_scale(delta, 2 * expf(-boat_vec3_len_sqr(delta) / 16)));
    }
    p = boat_vec3_add(p, separation);
    float speed = boat_vec3_len(velocity);
    p = legacy_avoid(p, boat_vec3_add(player, boat_vec3_scale(velocity, .8f)),
        10 + fminf(speed, 12), .45f + fminf(speed * .08f, .9f), alarm);
    for (int vessel = 0; vessel < WATERFRONT_TRAFFIC_VESSELS; ++vessel) {
        WaterfrontVesselMotion boat = waterfront_traffic_motion(vessel, time);
        p = legacy_avoid(p, boat.position, vessel == 3 ? 23 : 9, .65f, alarm);
    }
    return p;
}

static void legacy_gulls(
    double time, BoatVec3 player, BoatVec3 velocity, Transform3D out[WATERFRONT_HARBOR_GULLS][3])
{
    for (int i = 0; i < WATERFRONT_HARBOR_GULLS; ++i) {
        float alarm, ignored;
        BoatVec3 p = legacy_gull_position(i, time, player, velocity, &alarm);
        const float dt = .06f;
        BoatVec3 before = legacy_gull_position(
            i, time - dt, boat_vec3_sub(player, boat_vec3_scale(velocity, dt)), velocity, &ignored);
        BoatVec3 after = legacy_gull_position(
            i, time + dt, boat_vec3_add(player, boat_vec3_scale(velocity, dt)), velocity, &ignored);
        BoatVec3 forward = boat_vec3_norm(boat_vec3_sub(after, before));
        BoatVec3 incoming = boat_vec3_norm(boat_vec3_sub(p, before));
        BoatVec3 outgoing = boat_vec3_norm(boat_vec3_sub(after, p));
        float yaw = atan2f(-forward.z, forward.x);
        float pitch = asinf(boat_clamp(forward.y, -.8f, .8f));
        float bank = boat_clamp(-boat_vec3_cross(incoming, outgoing).y * 22, -.65f, .65f);
        float beat = boat_phase(BOAT_TWO_PI * (1.7f + (i % 5) * .09f), time);
        float phase = beat + i * 1.37f * 2 * PI;
        float effort = .5f + .5f * sinf(boat_phase(.72f, time) + i * 2.1f);
        effort = boat_clamp((effort - .58f) * 2.4f + alarm * .9f + fmaxf(0, forward.y), 0, 1);
        float flap = .65f * effort * sinf(phase);
        float size = .78f + (i % 5) * .045f;
        for (int part = 0; part < 3; ++part) {
            float trim = .035f * sinf(boat_phase(1.9f, time) + i);
            float wing = part == 1 ? -.12f - flap + trim : part == 2 ? .12f + flap + trim : 0;
            out[i][part] = (Transform3D) { .position = p,
                .rotation = { bank + wing, yaw, pitch },
                .scale = { size, size, size } };
        }
    }
}

static int check_gulls(void)
{
    WaterfrontSceneFrame previous = { 0 }, frame = { 0 }, sought = { 0 };
    BoatVec3 far = { 10000, 0, 10000 };
    for (int t = 0; t <= 12; ++t) {
        Transform3D legacy[WATERFRONT_HARBOR_GULLS][3];
        legacy_gulls(t * 7.25, far, (BoatVec3) { 0 }, legacy);
        waterfront_boating_gulls(t * 7.25, boat_vec3_to_rl(far), (Vector3) { 0 }, &frame);
        for (int i = 0; i < WATERFRONT_HARBOR_GULLS; ++i)
            for (int part = 0; part < 3; ++part) {
                CHECK(near(legacy[i][part].position, frame.gulls[i][part].position, 1e-5f));
                CHECK(near(legacy[i][part].rotation, frame.gulls[i][part].rotation, 1e-3f));
                CHECK(near(legacy[i][part].scale, frame.gulls[i][part].scale, 1e-5f));
            }
    }
    waterfront_boating_gulls(0, boat_vec3_to_rl(far), (Vector3) { 0 }, &previous);
    for (int tick = 0; tick <= 2400; ++tick) {
        float time = tick / 20.0f;
        waterfront_boating_gulls(time, boat_vec3_to_rl(far), (Vector3) { 0 }, &frame);
        waterfront_boating_gulls(120 - time, boat_vec3_to_rl(far), (Vector3) { 0 }, &sought);
        waterfront_boating_gulls(time, boat_vec3_to_rl(far), (Vector3) { 0 }, &sought);
        CHECK(frame.gull_count == WATERFRONT_HARBOR_GULLS);
        for (int i = 0; i < frame.gull_count; ++i) {
            BoatVec3 p = frame.gulls[i][0].position;
            CHECK(isfinite(p.x) && isfinite(p.y) && isfinite(p.z) && p.y > 1);
            CHECK(boat_vec3_dist(p, previous.gulls[i][0].position) < 1.5f);
            for (int j = i / 8 * 8; j < i; ++j)
                CHECK(boat_vec3_dist(p, frame.gulls[j][0].position) > 2);
            for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part) {
                Transform3D a = frame.gulls[i][part], b = sought.gulls[i][part];
                CHECK(near(a.position, b.position, 1e-6f) && near(a.rotation, b.rotation, 1e-6f));
                CHECK(near(a.position, p, 1e-6f));
                CHECK(isfinite(a.rotation.x) && isfinite(a.rotation.y) && isfinite(a.rotation.z));
            }
        }
        previous = frame;
    }
    // A player crosses the nearby flock at speed, testing the avoidance envelope's
    // entry/exit rather than only undisturbed flight.
    for (int tick = 0; tick <= 800; ++tick) {
        float time = tick / 40.0f;
        waterfront_boating_gulls(
            time, (Vector3) { -25 + time * 4, 0, 38 }, (Vector3) { 4, 0, 0 }, &frame);
        if (tick)
            for (int i = 0; i < frame.gull_count; ++i)
                CHECK(
                    boat_vec3_dist(frame.gulls[i][0].position, previous.gulls[i][0].position) < 1);
        previous = frame;
    }
    waterfront_boating_gulls(3, boat_vec3_to_rl(far), (Vector3) { 0 }, &frame);
    BoatVec3 stimulus = frame.gulls[0][0].position;
    stimulus.y = 0;
    waterfront_boating_gulls(3, boat_vec3_to_rl(stimulus), (Vector3) { 0 }, &sought);
    CHECK(sought.gulls[0][0].position.y > frame.gulls[0][0].position.y + 2);
    float idle_height = sought.gulls[0][0].position.y;
    waterfront_boating_gulls(3, boat_vec3_to_rl(stimulus), (Vector3) { 8, 0, 0 }, &sought);
    CHECK(sought.gulls[0][0].position.y > idle_height + 1);
    BoatSession boat;
    boat_session_init(&boat, test_world(TEST_RIVER), (BoatWater) { 0 });
    boat_scene_frame(
        SESSION_VIEW(&boat), &boat.presentation, &boat.world, BOAT_CAMERA_DEFAULT, &frame);
    waterfront_boating_gulls(boat_session_time(&boat), boat_vec3_to_rl(frame.player.hull.position),
        (Vector3) { -boat.boat.velocity.x, 0, boat.boat.velocity.y }, &sought);
    CHECK(frame.gull_count == WATERFRONT_HARBOR_GULLS);
    CHECK(!memcmp(frame.gulls, sought.gulls, sizeof(frame.gulls)));
    boat_session_init(&boat, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
    boat_scene_frame(
        SESSION_VIEW(&boat), &boat.presentation, &boat.world, BOAT_CAMERA_DEFAULT, &frame);
    CHECK(frame.gull_count == 0);
    puts("harbor_gulls=ok birds=32 continuity=120s seeks=ok player_stimuli=ok snapshot=ok");
    return 0;
}

// L4.1: counts, simultaneous definitions, direct seeks, explicit cues and authored traffic
// avoidance are all explicit-time functions of the caller's inputs.
static int check_flock_definition(void)
{
    const WaterfrontFlockDefinition *defaults = waterfront_flock_defaults();
    WaterfrontFlockDiagnostic diagnostic;
    CHECK(defaults->flock_count == WATERFRONT_FLOCKS);
    CHECK(waterfront_flock_validate(defaults, &diagnostic));
    CHECK(waterfront_flock_has_content(defaults));
    WaterfrontFlockFrame frame, other, direct;
    BoatVec3 far = { 10000, 0, 10000 }, zero = { 0 };
    waterfront_flock_evaluate(defaults, NULL, 17.25, far, zero, &frame);
    CHECK(frame.count == WATERFRONT_FLOCK_MAX_BIRDS);
    for (int i = 0; i < frame.count; ++i)
        CHECK(frame.birds[i][0].position.y > 1);
    WaterfrontFlockDefinition empty = { 0 };
    CHECK(waterfront_flock_validate(&empty, &diagnostic));
    waterfront_flock_evaluate(&empty, NULL, 17.25, far, zero, &other);
    CHECK(other.count == 0);

    // A separate scene remains independent while the compiled definition is evaluated too.
    WaterfrontFlockDefinition custom = { .flock_count = 1 };
    WaterfrontFlock *f = &custom.flocks[0];
    strcpy(f->id, "near_player");
    f->x = -4;
    f->z = 6;
    f->count = 3;
    f->radius = 4;
    f->height = 3;
    f->rate = .5f;
    f->follow_actor = -1;
    f->implicit_cues = false;
    f->cue_count = 2;
    f->cues[0] = (WaterfrontFlockCue) { 0, 240, 30, WATERFRONT_FLOCK_CUE_FEEDING, .8f };
    f->cues[1] = (WaterfrontFlockCue) { 120, 240, 30, WATERFRONT_FLOCK_CUE_ALARM, 1 };
    CHECK(waterfront_flock_validate(&custom, &diagnostic));
    waterfront_flock_evaluate(&custom, NULL, 1.0, far, zero, &other);
    CHECK(other.count == 3);
    waterfront_flock_evaluate(defaults, NULL, 1.0, far, zero, &direct);
    CHECK(direct.count == WATERFRONT_FLOCK_MAX_BIRDS);
    for (int i = 0; i < 3; ++i)
        CHECK(!near(other.birds[i][0].position, direct.birds[i][0].position, .1f));
    // Feeding lowers the flock; the later alarm climbs above the undisturbed path.
    waterfront_flock_evaluate(&custom, NULL, .1, far, zero, &other);
    float feeding_y = other.birds[0][0].position.y;
    waterfront_flock_evaluate(&custom, NULL, 1.2, far, zero, &other);
    CHECK(other.birds[0][0].position.y > feeding_y + 1);
    // Player proximity raises nearby birds; authored traffic does the same.
    waterfront_flock_evaluate(&custom, NULL, 3, far, zero, &other);
    float idle = other.birds[0][0].position.y;
    BoatVec3 player = other.birds[0][0].position;
    player.y = 0;
    waterfront_flock_evaluate(&custom, NULL, 3, player, zero, &other);
    CHECK(other.birds[0][0].position.y > idle + 1);
    WaterfrontRouteDefinition traffic = { .actor_count = 1 };
    CHECK(waterfront_route_preset("marina_pass", &traffic.actors[0]));
    custom.flocks[0].x = -waterfront_traffic_motion_routes(&traffic, 0, 3).position.x;
    custom.flocks[0].z = waterfront_traffic_motion_routes(&traffic, 0, 3).position.z;
    waterfront_flock_evaluate(&custom, NULL, 3, far, zero, &other);
    float without = other.birds[0][0].position.y;
    waterfront_flock_evaluate(&custom, &traffic, 3, far, zero, &other);
    CHECK(other.birds[0][0].position.y > without + .2f);
    // Forward, backward and direct seeks agree at every sampled time.
    for (int tick = 0; tick <= 2400; ++tick) {
        double time = tick / 40.0;
        waterfront_flock_evaluate(defaults, NULL, time, far, zero, &frame);
        waterfront_flock_evaluate(defaults, NULL, 60 - time, far, zero, &other);
        waterfront_flock_evaluate(defaults, NULL, time, far, zero, &other);
        CHECK(!memcmp(&frame, &other, sizeof(frame)));
        if (tick)
            for (int i = 0; i < frame.count; ++i)
                CHECK(boat_vec3_dist(frame.birds[i][0].position, direct.birds[i][0].position) < 4);
        direct = frame;
    }
    return 0;
}

// Drive a full timetable with virtual time: hulls stay in water, stopping remains smooth,
// the raised bridge clears both schooner passages, and contacts are outer-only.
static int check_upstream(void)
{
    const BoatMap *map = &test_world(BOAT_LOCATION_OUTER)->map;
    BoatVec2 axis
        = boat_vec2_norm(boat_vec2_sub(WATERFRONT_HISINGSBRON_SOUTH, WATERFRONT_HISINGSBRON_NORTH));
    int passages = 0;
    for (int i = WATERFRONT_TRAFFIC_VESSELS; i < WATERFRONT_TRAFFIC_ALL; ++i) {
        BoatModelSpec spec = waterfront_traffic_spec(i);
        const Mesh3D *mesh = waterfront_traffic_mesh(i);
        CHECK(mesh && mesh->triangle_count > 0);
        WaterfrontVesselMotion previous = waterfront_traffic_motion(i, -1);
        bool stopped = false;
        for (int tick = 0; tick <= (int)WATERFRONT_UPSTREAM_PERIOD; ++tick) {
            double t = tick;
            WaterfrontVesselMotion m = waterfront_traffic_motion(i, t);
            WaterfrontVesselMotion repeat
                = waterfront_traffic_motion(i, t + WATERFRONT_UPSTREAM_PERIOD);
            CHECK(near(m.position, repeat.position, .01f));
            CHECK(near(m.velocity, repeat.velocity, .01f));
            CHECK(boat_vec3_dist(m.position, previous.position) < 6.1f);
            CHECK(boat_vec3_dist(m.velocity, previous.velocity) < 1.7f);
            stopped |= boat_vec3_len(m.velocity) < .001f;
            Transform3D pose
                = { .position = m.position, .rotation = { 0, m.heading, 0 }, .scale = { 1, 1, 1 } };
            for (int corner = 0; corner < 4; ++corner) {
                BoatVec3 p = boat_model_point(pose,
                    (BoatVec3) { (corner & 1 ? 1 : -1) * spec.beam * .5f, 0,
                        (corner & 2 ? 1 : -1) * spec.length * .5f });
                CHECK(boat_map_water(map, (BoatVec2) { -p.x, p.z }, 2));
            }
            if (i == WATERFRONT_TRAFFIC_VESSELS + WATERFRONT_UPSTREAM_SCHOONER) {
                BoatVec2 d = { m.position.x - WATERFRONT_HISINGSBRON_NORTH.x,
                    m.position.z - WATERFRONT_HISINGSBRON_NORTH.y };
                float across = axis.x * d.y - axis.y * d.x;
                // Include half the hull and the width of the deck in the clearance check.
                if (fabsf(across) < spec.length * .5f + WATERFRONT_LIFT_SPAN_WIDTH * .5f) {
                    CHECK(WATERFRONT_LIFT_UNDERSIDE + waterfront_upstream_lift(t)
                        > spec.mast_height + 1);
                    ++passages;
                }
            }
            previous = m;
        }
        CHECK(stopped == (i < WATERFRONT_TRAFFIC_ALL - 1));
        WaterfrontVesselMotion m = waterfront_traffic_motion(i, 300);
        BoatVec2 p = { -m.position.x, m.position.z };
        WaterfrontTrafficContact contact;
        CHECK(!waterfront_traffic_contact_height(
            p, 0, 2, 1.6f, .75f, -.4f, 2, (BoatWater) { 0 }, 300, NULL));
        CHECK(waterfront_traffic_contact_height(
            p, 0, 2, 1.6f, .75f, -.4f, 2, (BoatWater) { .upstream = true }, 300, &contact));
        CHECK(contact.vessel == i);
    }
    CHECK(passages > 0);
    WaterfrontTrafficFrame frame;
    waterfront_traffic_evaluate((BoatWater) { .upstream = true }, 300, &frame);
    CHECK(frame.vessel_count == WATERFRONT_TRAFFIC_ALL && frame.lift);
    CHECK(frame.wake_count <= WATERFRONT_TRAFFIC_WAKE_CAPACITY);
    waterfront_traffic_evaluate((BoatWater) { 0 }, 300, &frame);
    CHECK(frame.vessel_count == WATERFRONT_TRAFFIC_VESSELS && !frame.lift);
    puts("upstream=ok timetable=1200s hull_clearance=2m contacts=outer_only lift_clearance=ok");
    return 0;
}

// L3.1: the caller-owned definition must reproduce the compiled queries, and its own route
// evaluation must be periodic, finite and structurally bounded.
static int check_route_definition(void)
{
    const WaterfrontRouteDefinition *defaults = waterfront_route_defaults();
    WaterfrontRouteDiagnostic diagnostic;
    CHECK(defaults && defaults->actor_count == WATERFRONT_ROUTE_ACTORS);
    CHECK(waterfront_route_validate(defaults, &diagnostic));
    CHECK(waterfront_route_has_content(defaults) && waterfront_route_has_bridge(defaults));

    const double times[] = { -320.75, -1, 0, .001, 40.3, 300, 1200, 86400.3 };
    for (int i = 0; i < WATERFRONT_ROUTE_ACTORS; ++i) {
        double period = waterfront_traffic_period(i);
        CHECK(waterfront_route_period(defaults, i) == period);
        CHECK(!strcmp(waterfront_route_recipe_name(defaults->actors[i].recipe),
            waterfront_route_recipe_name(defaults->actors[i].recipe)));
        for (unsigned t = 0; t < sizeof(times) / sizeof(times[0]); ++t) {
            WaterfrontVesselMotion a = waterfront_traffic_motion(i, times[t]);
            WaterfrontVesselMotion b = waterfront_traffic_motion_routes(defaults, i, times[t]);
            CHECK(!memcmp(&a, &b, sizeof(a)));
            CHECK(isfinite(b.position.x) && isfinite(b.position.z) && isfinite(b.velocity.x));
            if (period > 0) {
                WaterfrontVesselMotion wrapped = waterfront_traffic_motion(i, times[t] + period);
                CHECK(near(wrapped.position, a.position, .002f));
                CHECK(near(wrapped.velocity, a.velocity, .002f));
            }
        }
        // Direct seek and a stepped evaluation use the same pure time input.
        WaterfrontVesselMotion direct = waterfront_traffic_motion(i, 137.25);
        WaterfrontVesselMotion stepped = direct;
        for (int tick = 0; tick <= 13725; ++tick)
            stepped = waterfront_traffic_motion(i, tick / 100.0);
        CHECK(near(direct.position, stepped.position, .002f)
            && near(direct.velocity, stepped.velocity, .002f));
    }
    for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        BoatVec2 default_stops[8], route_stops[8];
        int a = waterfront_upstream_stops(i, default_stops, 8);
        int b = waterfront_route_stops(defaults, WATERFRONT_TRAFFIC_VESSELS + i, route_stops, 8);
        CHECK(a == b);
        for (int k = 0; k < a; ++k)
            CHECK(boat_vec2_dist(default_stops[k], route_stops[k]) < 1e-5f);
    }
    for (int step = 0; step <= 1200; ++step)
        CHECK(
            fabsf(waterfront_route_lift(defaults, step) - waterfront_upstream_lift(step)) < 1e-5f);

    WaterfrontTrafficFrame compiled, selected;
    waterfront_traffic_evaluate((BoatWater) { .upstream = true }, 300, &compiled);
    waterfront_traffic_evaluate_routes(defaults, (BoatWater) { .upstream = true }, 300, &selected);
    CHECK(compiled.vessel_count == selected.vessel_count);
    CHECK(compiled.lift == selected.lift && compiled.wake_count == selected.wake_count);
    CHECK(!memcmp(compiled.vessels, selected.vessels, sizeof(compiled.vessels)));
    CHECK(!memcmp(compiled.wakes, selected.wakes, sizeof(selected.wakes)));
    CHECK(compiled.routes == NULL && selected.routes == defaults);

    // A bounded authored loop: four corners, no stops, period provided without an explicit
    // cruise speed. It must close, and each structural failure must be rejected.
    WaterfrontRouteDefinition custom = { .actor_count = 1 };
    WaterfrontRouteActor *a = &custom.actors[0];
    strcpy(a->id, "passing");
    a->shape = WATERFRONT_ROUTE_POINTS;
    a->recipe = WATERFRONT_CRAFT_RUNABOUT;
    a->period = 40;
    a->point_count = 4;
    a->points[0] = (WaterfrontRoutePoint) { 0, 0, 2 };
    a->points[1] = (WaterfrontRoutePoint) { 40, 0, 2 };
    a->points[2] = (WaterfrontRoutePoint) { 40, 40, 2 };
    a->points[3] = (WaterfrontRoutePoint) { 0, 40, 2 };
    CHECK(waterfront_route_validate(&custom, &diagnostic));
    WaterfrontVesselMotion start = waterfront_route_motion(&custom, 0, 0);
    WaterfrontVesselMotion lap = waterfront_route_motion(&custom, 0, 40);
    CHECK(near(start.position, lap.position, .01f) && near(start.velocity, lap.velocity, .01f));
    CHECK(waterfront_route_period(&custom, 0) == 40);
    CHECK(waterfront_route_mesh(&custom, 0) && waterfront_route_mesh(&custom, 0)->triangle_count);

    custom.actors[1] = custom.actors[0];
    custom.actor_count = 2;
    CHECK(!waterfront_route_validate(&custom, &diagnostic));
    CHECK(!strcmp(diagnostic.field, "scene.traffic.vessels[2].id"));
    custom.actor_count = WATERFRONT_ROUTE_ACTORS + 1;
    CHECK(!waterfront_route_validate(&custom, &diagnostic));
    custom.actor_count = 1;
    a->points[1].radius = 100;
    CHECK(!waterfront_route_validate(&custom, &diagnostic));
    a->points[1].radius = 2;
    a->speed = 4;
    a->period = 30;
    CHECK(!waterfront_route_validate(&custom, &diagnostic));
    a->speed = 0;
    a->period = 40;
    a->stop_count = 1;
    a->stops[0] = (WaterfrontRouteStop) { .id = "pier", .segment = 9, .dwell = 2 };
    CHECK(!waterfront_route_validate(&custom, &diagnostic));
    a->stop_count = 0;
    a->bridge = true;
    CHECK(!waterfront_route_validate(&custom, &diagnostic));
    a->bridge = false;
    CHECK(waterfront_route_validate(&custom, &diagnostic));
    printf("route_definition actors=%u storage=%zu points=%zu stops=%zu\n",
        (unsigned)WATERFRONT_ROUTE_ACTORS, sizeof(WaterfrontRouteDefinition),
        sizeof(WaterfrontRoutePoint) * WATERFRONT_ROUTE_POINT_CAPACITY,
        sizeof(WaterfrontRouteStop) * WATERFRONT_ROUTE_STOPS);
    return 0;
}

// Marina M3: one internal straight open leg. The actor uses the shared simulation tick with no
// phase or stops, and route motion reflects simulation X into renderer X exactly like traffic.
static int check_open_leg(void)
{
    WaterfrontRouteDefinition def = { .actor_count = 1 };
    WaterfrontRouteActor *a = &def.actors[0];
    strcpy(a->id, "open_pass");
    a->shape = WATERFRONT_ROUTE_OPEN_LEG;
    a->recipe = WATERFRONT_CRAFT_RUNABOUT;
    a->retain = 0xff;
    a->period = 10;
    a->phase = 0;
    a->open_leg = (BoatRouteLeg) { .start_x = 0,
        .start_z = 0,
        .end_x = 30,
        .end_z = 40,
        .duration_ticks = 1200,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 10,
        .max_acceleration = 10 };
    WaterfrontRouteDiagnostic diagnostic;
    CHECK(waterfront_route_validate(&def, &diagnostic));

    // Negative, zero, middle, end and after-duration seeks, including a huge finite time that
    // must clamp without overflowing the tick product.
    const double times[] = { -1e300, -1, 0, 5, 10, 10.5, 1e300 };
    for (unsigned i = 0; i < sizeof(times) / sizeof(times[0]); ++i) {
        double time = times[i];
        uint64_t tick = 0;
        if (time > 0) {
            double scaled = time * BOAT_TICK_HZ;
            tick = !isfinite(scaled) || scaled >= 1200 ? 1200 : (uint64_t)floor(scaled);
        }
        BoatRoutePose pose;
        CHECK(boat_route_leg_evaluate(&a->open_leg, tick, &pose));
        WaterfrontVesselMotion m = waterfront_route_motion(&def, 0, time);
        CHECK(fabs(m.position.x - (float)-pose.x) < 1e-6f);
        CHECK(fabs(m.position.z - (float)pose.z) < 1e-6f);
        CHECK(m.position.y == 0 && m.yaw_rate == 0);
        CHECK(fabs(m.heading - (float)pose.heading) < 1e-7f);
        CHECK(fabs(m.velocity.x - (float)(-sin(pose.heading) * pose.speed)) < 1e-6f);
        CHECK(fabs(m.velocity.z - (float)(-cos(pose.heading) * pose.speed)) < 1e-6f);
        CHECK(m.velocity.y == 0);
    }

    // The smoothstep midpoint and both clamped endpoints are explicit.
    WaterfrontVesselMotion start = waterfront_route_motion(&def, 0, 0);
    CHECK(fabs(start.position.x) < 1e-6f && fabs(start.position.z) < 1e-6f);
    CHECK(boat_vec3_len(start.velocity) < 1e-6f);
    BoatRoutePose tick_pose;
    CHECK(boat_route_leg_evaluate(&a->open_leg, 123, &tick_pose));
    WaterfrontVesselMotion tick_motion = waterfront_route_motion(&def, 0, boat_tick_seconds(123));
    CHECK(fabs(tick_motion.position.x + (float)tick_pose.x) < 1e-6f);
    CHECK(fabs(tick_motion.position.z - (float)tick_pose.z) < 1e-6f);
    WaterfrontVesselMotion middle = waterfront_route_motion(&def, 0, 5);
    CHECK(fabs(middle.position.x + 15) < 1e-5f && fabs(middle.position.z - 20) < 1e-5f);
    CHECK(fabs(boat_vec3_len(middle.velocity) - 7.5f) < 1e-5f);
    WaterfrontVesselMotion end = waterfront_route_motion(&def, 0, 10);
    CHECK(fabs(end.position.x + 30) < 1e-5f && fabs(end.position.z - 40) < 1e-5f);
    CHECK(boat_vec3_len(end.velocity) < 1e-6f);
    WaterfrontVesselMotion late = waterfront_route_motion(&def, 0, 10.5);
    CHECK(near(late.position, end.position, 1e-6f));

    // Every structurally invalid variant is rejected: retained, bridge, stops, phase, tick
    // cadence, period mismatch and an invalid leg.
    WaterfrontRouteActor saved = *a;
    *a = saved;
    a->phase = .5f;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->open_leg.tick_seconds = 1.0 / 60.0;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->period = 10.5;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->stop_count = 1;
    a->stops[0] = (WaterfrontRouteStop) { .id = "pier", .segment = 0, .dwell = 1 };
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->retain = 0;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->bridge = true;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->open_leg.duration_ticks = 0;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->open_leg.end_x = 0;
    a->open_leg.end_z = 0;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    a->open_leg.max_speed = .1;
    CHECK(!waterfront_route_validate(&def, &diagnostic));
    *a = saved;
    CHECK(waterfront_route_validate(&def, &diagnostic));

    // Cached identity must include every open-leg field, even though no wire encodes it.
    uint64_t digest = waterfront_route_digest(&def);
    WaterfrontRouteDefinition changed = def;
    changed.actors[0].open_leg.start_x += 1;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.start_z += 1;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.end_x += 1;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.end_z += 1;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.duration_ticks += 1;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.tick_seconds += 1e-9;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.max_speed += 1;
    CHECK(waterfront_route_digest(&changed) != digest);
    changed = def;
    changed.actors[0].open_leg.max_acceleration += 1;
    CHECK(waterfront_route_digest(&changed) != digest);

    // Existing compiled routes still validate and evaluate through the shared traffic path.
    const WaterfrontRouteDefinition *defaults = waterfront_route_defaults();
    CHECK(waterfront_route_validate(defaults, &diagnostic));
    for (int i = 0; i < WATERFRONT_ROUTE_ACTORS; ++i)
        CHECK(defaults->actors[i].shape != WATERFRONT_ROUTE_OPEN_LEG);
    WaterfrontVesselMotion compiled = waterfront_traffic_motion(0, 3);
    WaterfrontVesselMotion authored = waterfront_traffic_motion_routes(defaults, 0, 3);
    CHECK(!memcmp(&compiled, &authored, sizeof(compiled)));
    printf("open_leg=ok tick_hz=%d period=10s digest_fields=8\n", BOAT_TICK_HZ);
    return 0;
}

// L3.2: one authored craft flows through the shared scene frame, contact and camera queries.
// Reordering preserves each actor's identity; removing the collection removes every consumer.
static int check_open_path(void)
{
    WaterfrontRouteDefinition def = { 0 };
    def.actor_count = 1;
    WaterfrontRouteActor *a = &def.actors[0];
    strcpy(a->id, "path");
    a->shape = WATERFRONT_ROUTE_OPEN_PATH;
    a->recipe = WATERFRONT_CRAFT_RUNABOUT;
    a->retain = 0xff;
    a->period = 5;
    a->open_path.count = 2;
    BoatRouteLeg line = { .start_x = 0,
        .start_z = 0,
        .end_x = 0,
        .end_z = -10,
        .duration_ticks = 240,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 20,
        .max_acceleration = 100 };
    a->open_path.pieces[0].shape.line = line;
    a->open_path.pieces[0].dwell_ticks = 120;
    line.start_z = -10;
    line.end_z = -20;
    a->open_path.pieces[1].shape.line = line;
    WaterfrontRouteDiagnostic d;
    CHECK(waterfront_route_validate(&def, &d));
    WaterfrontVesselMotion stop = waterfront_route_motion(&def, 0, 2.5);
    CHECK(fabsf(stop.position.z + 10) < 1e-5f && boat_vec3_len(stop.velocity) == 0);
    WaterfrontVesselMotion end = waterfront_route_motion(&def, 0, 5);
    CHECK(fabsf(end.position.z + 20) < 1e-5f && boat_vec3_len(end.velocity) == 0);
    uint64_t hash = waterfront_route_digest(&def);
    a->open_path.pieces[1].shape.line.end_z = -21;
    CHECK(waterfront_route_digest(&def) != hash);
    a->open_path.pieces[1].shape.line.start_z = -11;
    CHECK(!waterfront_route_validate(&def, &d));
    // A tangent line, left turn and line preserve the same pose across both joins.
    a->open_path.count = 3;
    a->open_path.pieces[0].dwell_ticks = 0;
    a->open_path.pieces[1] = (BoatRoutePathPiece) { .kind = BOAT_ROUTE_PATH_ARC,
        .shape.arc = { .centre_x = 10,
            .centre_z = -10,
            .radius = 10,
            .start_angle = PI,
            .sweep = PI / 2,
            .duration_ticks = 240,
            .tick_seconds = BOAT_TICK_SECONDS,
            .max_speed = 20,
            .max_acceleration = 100 } };
    a->open_path.pieces[2] = (BoatRoutePathPiece) { .kind = BOAT_ROUTE_PATH_LINE,
        .shape.line = { .start_x = 10,
            .start_z = -20,
            .end_x = 20,
            .end_z = -20,
            .duration_ticks = 240,
            .tick_seconds = BOAT_TICK_SECONDS,
            .max_speed = 20,
            .max_acceleration = 100 } };
    a->period = 6;
    CHECK(waterfront_route_validate(&def, &d));
    WaterfrontVesselMotion before_join = waterfront_route_motion(&def, 0, boat_tick_seconds(239));
    WaterfrontVesselMotion after_join = waterfront_route_motion(&def, 0, boat_tick_seconds(240));
    CHECK(boat_vec3_len(before_join.velocity) > 1 && boat_vec3_len(after_join.velocity) > 1);
    CHECK(boat_vec3_dist(before_join.velocity, after_join.velocity) < .2f);
    WaterfrontVesselMotion turning = waterfront_route_motion(&def, 0, 3);
    CHECK(turning.yaw_rate > 0 && boat_vec3_len(turning.velocity) > 0);
    BoatSceneDefinition scene
        = { .version = BOAT_SCENE_VERSION, .traffic_present = true, .traffic = def };
    BoatWater water = { .upstream = true };
    WaterfrontSceneFrame frame;
    waterfront_scene_evaluate_scene(&scene, 3, water, &frame);
    CHECK(frame.traffic.vessel_count == 1 && frame.traffic.wake_count > 0);
    CHECK(!memcmp(&frame.traffic.vessels[0].motion, &turning, sizeof(turning)));
    WaterfrontTrafficContact contact;
    BoatVec2 point = { -turning.position.x, turning.position.z };
    CHECK(waterfront_traffic_contact_height_scene(
              &scene, point, turning.heading, 2, 1.6f, .75f, -.4f, 2, water, 3, &contact)
        && contact.vessel == 0);
    CHECK(!waterfront_traffic_camera_clear_scene(
        &scene, (BoatVec3) { turning.position.x, 1, turning.position.z }, 3, 0));
    WaterfrontVesselMotion previous = waterfront_route_motion(&def, 0, 0);
    for (unsigned tick = 1; tick <= 720; ++tick) {
        WaterfrontVesselMotion current = waterfront_route_motion(&def, 0, boat_tick_seconds(tick));
        CHECK(boat_vec3_len(current.velocity) <= 20.01f);
        CHECK(boat_vec3_dist(current.velocity, previous.velocity) / BOAT_TICK_SECONDS < 100.5f);
        previous = current;
    }
    WaterfrontVesselMotion turn = waterfront_route_motion(&def, 0, 4);
    CHECK(fabsf(turn.position.x + 10) < 1e-4f && fabsf(turn.position.z + 20) < 1e-4f);
    a->open_path.pieces[1].dwell_ticks = UINT64_MAX;
    CHECK(!waterfront_route_validate(&def, &d));

    a->open_path = (BoatRoutePath) { .count = 2, .loop = true };
    BoatRouteArc loop = { .centre_x = 0,
        .centre_z = 0,
        .radius = 10,
        .start_angle = 0,
        .sweep = BOAT_TWO_PI * .5,
        .duration_ticks = 600,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 10,
        .max_acceleration = 20 };
    a->open_path.pieces[0].kind = BOAT_ROUTE_PATH_ARC;
    a->open_path.pieces[0].shape.arc = loop;
    loop.start_angle = BOAT_TWO_PI * .5;
    a->open_path.pieces[1].kind = BOAT_ROUTE_PATH_ARC;
    a->open_path.pieces[1].shape.arc = loop;
    a->period = 10;
    CHECK(waterfront_route_validate(&def, &d));
    WaterfrontVesselMotion loop_start = waterfront_route_motion(&def, 0, 0);
    WaterfrontVesselMotion loop_end = waterfront_route_motion(&def, 0, 10);
    CHECK(boat_vec3_dist(loop_start.position, loop_end.position) < 1e-4f);
    CHECK(boat_vec3_dist(loop_start.velocity, loop_end.velocity) < 1e-4f);
    CHECK(boat_vec3_len(loop_start.velocity) > 1);
    a->open_path.pieces[1].shape.arc.sweep *= .5;
    CHECK(!waterfront_route_validate(&def, &d));
    return 0;
}

// Composed paths must depend on the requested tick, including when calls skip across
// pieces, dwell intervals and loop wraps. Compare fields, never C structure padding.
static bool same_path_motion(WaterfrontVesselMotion a, WaterfrontVesselMotion b)
{
    return a.position.x == b.position.x && a.position.y == b.position.y
        && a.position.z == b.position.z && a.velocity.x == b.velocity.x
        && a.velocity.y == b.velocity.y && a.velocity.z == b.velocity.z && a.heading == b.heading
        && a.yaw_rate == b.yaw_rate;
}

static int check_path_seek_order(const WaterfrontRouteDefinition *def, unsigned last_tick)
{
    static WaterfrontVesselMotion reference[5000];
    static BoatRoutePose poses[5000];
    static double yaw_rates[5000];
    CHECK(last_tick < sizeof(reference) / sizeof(reference[0]));
    const BoatRoutePath *path = &def->actors[0].open_path;
    for (unsigned tick = 0; tick <= last_tick; ++tick) {
        CHECK(boat_route_path_evaluate(path, tick, &poses[tick], &yaw_rates[tick]));
        reference[tick] = waterfront_route_motion(def, 0, boat_tick_seconds(tick));
        CHECK(reference[tick].position.x == (float)-poses[tick].x);
        CHECK(reference[tick].position.z == (float)poses[tick].z);
        CHECK(reference[tick].heading == (float)poses[tick].heading);
        CHECK(reference[tick].yaw_rate == (float)yaw_rates[tick]);
        CHECK(same_path_motion(
            reference[tick], waterfront_route_motion(def, 0, (double)tick * BOAT_TICK_SECONDS)));
    }
    const unsigned strides[] = { 1, 7, 31 };
    for (unsigned cadence = 0; cadence < sizeof(strides) / sizeof(strides[0]); ++cadence) {
        unsigned stride = strides[cadence];
        for (unsigned tick = 0;; tick = last_tick - tick < stride ? last_tick : tick + stride) {
            WaterfrontVesselMotion motion
                = waterfront_route_motion(def, 0, boat_tick_seconds(tick));
            CHECK(same_path_motion(reference[tick], motion));
            if (tick == last_tick)
                break;
        }
    }
    WaterfrontRouteDefinition translated = *def;
    for (unsigned i = 0; i < translated.actors[0].open_path.count; ++i) {
        BoatRoutePathPiece *piece = &translated.actors[0].open_path.pieces[i];
        if (piece->kind == BOAT_ROUTE_PATH_LINE) {
            piece->shape.line.start_x += 37;
            piece->shape.line.end_x += 37;
            piece->shape.line.start_z -= 19;
            piece->shape.line.end_z -= 19;
        } else {
            piece->shape.arc.centre_x += 37;
            piece->shape.arc.centre_z -= 19;
        }
    }
    // Reverse and alternating far/near seeks cross every boundary in both directions.
    for (unsigned sample = 0; sample <= last_tick; ++sample) {
        unsigned ticks[] = { last_tick - sample, sample % 2 ? last_tick - sample / 2 : sample / 2 };
        for (unsigned i = 0; i < sizeof(ticks) / sizeof(ticks[0]); ++i) {
            unsigned tick = ticks[i];
            WaterfrontVesselMotion other
                = waterfront_route_motion(&translated, 0, boat_tick_seconds(tick));
            CHECK(fabsf(other.position.x - reference[tick].position.x + 37) < 1e-5f);
            CHECK(fabsf(other.position.z - reference[tick].position.z + 19) < 1e-5f);
            BoatRoutePose pose;
            double yaw_rate;
            CHECK(boat_route_path_evaluate(path, tick, &pose, &yaw_rate));
            CHECK(pose.x == poses[tick].x && pose.z == poses[tick].z
                && pose.heading == poses[tick].heading && pose.speed == poses[tick].speed
                && yaw_rate == yaw_rates[tick]);
            CHECK(same_path_motion(
                reference[tick], waterfront_route_motion(def, 0, boat_tick_seconds(tick))));
        }
    }
    return 0;
}

static int check_composed_path_seeks(void)
{
    WaterfrontRouteDefinition def = { .actor_count = 1 };
    WaterfrontRouteActor *actor = &def.actors[0];
    strcpy(actor->id, "seek_path");
    actor->shape = WATERFRONT_ROUTE_OPEN_PATH;
    actor->recipe = WATERFRONT_CRAFT_RUNABOUT;
    actor->retain = 0xff;
    actor->period = 7;
    actor->open_path = (BoatRoutePath) { .count = 3,
        .pieces = { { .kind = BOAT_ROUTE_PATH_LINE,
                        .shape.line = { .start_x = 0,
                            .start_z = 0,
                            .end_x = 0,
                            .end_z = -10,
                            .duration_ticks = 240,
                            .tick_seconds = BOAT_TICK_SECONDS,
                            .max_speed = 20,
                            .max_acceleration = 100 } },
            { .kind = BOAT_ROUTE_PATH_ARC,
                .dwell_ticks = 120,
                .shape.arc = { .centre_x = 10,
                    .centre_z = -10,
                    .radius = 10,
                    .start_angle = BOAT_TWO_PI / 2,
                    .sweep = BOAT_TWO_PI / 4,
                    .duration_ticks = 240,
                    .tick_seconds = BOAT_TICK_SECONDS,
                    .max_speed = 20,
                    .max_acceleration = 100 } },
            { .kind = BOAT_ROUTE_PATH_LINE,
                .shape.line = { .start_x = 10,
                    .start_z = -20,
                    .end_x = 20,
                    .end_z = -20,
                    .duration_ticks = 240,
                    .tick_seconds = BOAT_TICK_SECONDS,
                    .max_speed = 20,
                    .max_acceleration = 100 } } } };
    WaterfrontRouteDiagnostic diagnostic;
    CHECK(waterfront_route_validate(&def, &diagnostic));
    CHECK(check_path_seek_order(&def, 960) == 0);
    // The line/arc join flows, the arc endpoint dwells for [480,600), and the
    // finite terminal pose clamps at tick 840. These expected states anchor the replay check.
    BoatRoutePose pose;
    double yaw_rate;
    CHECK(boat_route_path_evaluate(&actor->open_path, 240, &pose, &yaw_rate));
    CHECK(fabs(pose.x) < 1e-10 && fabs(pose.z + 10) < 1e-10 && pose.speed > 1);
    CHECK(yaw_rate > 0);
    for (unsigned tick = 480; tick <= 600; ++tick) {
        CHECK(boat_route_path_evaluate(&actor->open_path, tick, &pose, &yaw_rate));
        CHECK(fabs(pose.x - 10) < 1e-10 && fabs(pose.z + 20) < 1e-10);
        CHECK(pose.speed == 0 && yaw_rate == 0);
    }
    CHECK(boat_route_path_evaluate(&actor->open_path, 479, &pose, &yaw_rate));
    CHECK(pose.speed > 0 && yaw_rate > 0);
    CHECK(boat_route_path_evaluate(&actor->open_path, 601, &pose, &yaw_rate));
    CHECK(pose.x > 10 && pose.speed > 0 && yaw_rate == 0);
    WaterfrontVesselMotion start = waterfront_route_motion(&def, 0, 0);
    CHECK(same_path_motion(start, waterfront_route_motion(&def, 0, -1)));
    CHECK(start.position.x == 0 && start.position.z == 0 && boat_vec3_len(start.velocity) == 0
        && start.yaw_rate == 0);
    CHECK(boat_route_path_evaluate(&actor->open_path, 1, &pose, &yaw_rate));
    CHECK(pose.z < 0 && pose.speed > 0 && yaw_rate == 0);
    CHECK(boat_route_path_evaluate(&actor->open_path, 839, &pose, &yaw_rate));
    CHECK(pose.x < 20 && pose.speed > 0 && yaw_rate == 0);
    CHECK(boat_route_path_evaluate(&actor->open_path, 840, &pose, &yaw_rate));
    CHECK(pose.x == 20 && pose.z == -20 && pose.speed == 0 && yaw_rate == 0);
    CHECK(
        same_path_motion(waterfront_route_motion(&def, 0, 7), waterfront_route_motion(&def, 0, 8)));

    // Two tangent semicircles with stops at both endpoints exercise an internal dwell
    // and a dwell spanning the end of each loop. Total: 600+120+600+120 ticks.
    actor->period = 12;
    actor->open_path = (BoatRoutePath) { .count = 2, .loop = true };
    for (unsigned i = 0; i < 2; ++i) {
        actor->open_path.pieces[i] = (BoatRoutePathPiece) { .kind = BOAT_ROUTE_PATH_ARC,
            .dwell_ticks = 120,
            .shape.arc = { .centre_x = 0,
                .centre_z = 0,
                .radius = 10,
                .start_angle = i * BOAT_TWO_PI / 2,
                .sweep = BOAT_TWO_PI / 2,
                .duration_ticks = 600,
                .tick_seconds = BOAT_TICK_SECONDS,
                .max_speed = 10,
                .max_acceleration = 20 } };
    }
    CHECK(waterfront_route_validate(&def, &diagnostic));
    CHECK(check_path_seek_order(&def, 4321) == 0);
    // Between ticks, hold the preceding pose even across the wrap. Large finite
    // times stay bounded without an out-of-range integer conversion.
    for (unsigned tick = 1439; tick <= 1441; ++tick) {
        WaterfrontVesselMotion expected = waterfront_route_motion(&def, 0, boat_tick_seconds(tick));
        CHECK(same_path_motion(
            expected, waterfront_route_motion(&def, 0, ((double)tick + .25) / BOAT_TICK_HZ)));
        CHECK(same_path_motion(
            expected, waterfront_route_motion(&def, 0, ((double)tick + .75) / BOAT_TICK_HZ)));
    }
    const double huge_times[] = { DBL_MAX, -DBL_MAX, 0x1p52, -0x1p52 };
    for (unsigned i = 0; i < sizeof(huge_times) / sizeof(huge_times[0]); ++i) {
        WaterfrontVesselMotion motion = waterfront_route_motion(&def, 0, huge_times[i]);
        CHECK(isfinite(motion.position.x) && isfinite(motion.position.z) && isfinite(motion.heading)
            && isfinite(motion.yaw_rate));
        CHECK(fabsf(motion.position.x) <= 10 && fabsf(motion.position.z) <= 10);
        CHECK(boat_vec3_len(motion.velocity) <= 10);
    }
    CHECK(same_path_motion(waterfront_route_motion(&def, 0, -boat_tick_seconds(1)),
        waterfront_route_motion(&def, 0, boat_tick_seconds(1439))));
    for (unsigned cycle = 0; cycle < 3; ++cycle) {
        unsigned offset = cycle * 1440;
        const unsigned boundaries[] = { 600, 720, 1320, 1440 };
        for (unsigned b = 0; b < sizeof(boundaries) / sizeof(boundaries[0]); ++b)
            for (int delta = -1; delta <= 1; ++delta) {
                unsigned tick = boundaries[b] + delta;
                CHECK(same_path_motion(waterfront_route_motion(&def, 0, boat_tick_seconds(tick)),
                    waterfront_route_motion(&def, 0, boat_tick_seconds(offset + tick))));
            }
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 599, &pose, &yaw_rate));
        CHECK(pose.speed > 0 && yaw_rate > 0);
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 600, &pose, &yaw_rate));
        CHECK(fabs(pose.x + 10) < 1e-10 && fabs(pose.z) < 1e-10 && pose.speed == 0);
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 719, &pose, &yaw_rate));
        CHECK(pose.speed == 0 && yaw_rate == 0);
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 721, &pose, &yaw_rate));
        CHECK(pose.speed > 0 && yaw_rate > 0);
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 1439, &pose, &yaw_rate));
        CHECK(fabs(pose.x - 10) < 1e-10 && fabs(pose.z) < 1e-10 && pose.speed == 0);
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 1440, &pose, &yaw_rate));
        CHECK(pose.x == 10 && pose.z == 0 && pose.speed == 0 && yaw_rate == 0);
        CHECK(boat_route_path_evaluate(&actor->open_path, offset + 1441, &pose, &yaw_rate));
        CHECK(pose.speed > 0 && yaw_rate > 0);
    }
    puts("composed_path_seeks=ok cadences=1,7,31 finite_dwell=ok loop_cycles=3 reverse=ok");
    return 0;
}

static int check_scene_traffic(void)
{
    BoatSceneDefinition scene = { .version = BOAT_SCENE_VERSION, .traffic_present = true };
    CHECK(waterfront_route_preset("marina_pass", &scene.traffic.actors[0]));
    CHECK(waterfront_route_preset("river_runabout", &scene.traffic.actors[1]));
    scene.traffic.actor_count = 2;
    WaterfrontRouteDiagnostic diagnostic;
    CHECK(waterfront_route_validate(&scene.traffic, &diagnostic));
    BoatWater water = { .upstream = true };
    WaterfrontSceneFrame frame, other;
    waterfront_scene_evaluate_scene(&scene, 12, water, &frame);
    CHECK(frame.traffic.routes == &scene.traffic && frame.traffic.vessel_count == 2);
    for (int i = 0; i < 2; ++i) {
        WaterfrontVesselMotion m = waterfront_traffic_motion_routes(&scene.traffic, i, 12);
        CHECK(!memcmp(&frame.traffic.vessels[i].motion, &m, sizeof(m)));
        CHECK(frame.traffic.vessels[i].pose.position.x == m.position.x);
        BoatVec2 p = { -m.position.x, m.position.z };
        WaterfrontTrafficContact contact;
        CHECK(waterfront_traffic_contact_height_scene(
            &scene, p, m.heading, 2, 1.6f, .75f, -.4f, 2, water, 12, &contact));
        CHECK(contact.vessel == i);
        CHECK(!waterfront_traffic_camera_clear_scene(
            &scene, (BoatVec3) { m.position.x, 1, m.position.z }, 12, 0));
    }
    BoatVec3 passing = frame.traffic.vessels[0].pose.position;
    CHECK(waterfront_traffic_camera_clear_scene(
        &scene, (BoatVec3) { passing.x, 50, passing.z }, 12, 0));
    CHECK(waterfront_traffic_camera_clear((BoatVec3) { 0, 50, 0 }, 12, 0));
    // Reordering arrays must not change identity or the pose drawn for either actor.
    BoatSceneDefinition reordered = scene;
    reordered.traffic.actors[0] = scene.traffic.actors[1];
    reordered.traffic.actors[1] = scene.traffic.actors[0];
    waterfront_scene_evaluate_scene(&reordered, 12, water, &other);
    for (int i = 0; i < 2; ++i) {
        WaterfrontVesselMotion m = waterfront_traffic_motion_routes(&reordered.traffic, i, 12);
        CHECK(!memcmp(&other.traffic.vessels[i].motion, &m, sizeof(m)));
    }
    // A present empty list disables travelling craft without falling back to compiled actors.
    BoatSceneDefinition removed = scene;
    removed.traffic.actor_count = 0;
    waterfront_scene_evaluate_scene(&removed, 12, water, &other);
    CHECK(other.traffic.vessel_count == 0 && other.traffic.wake_count == 0);
    WaterfrontVesselMotion m = waterfront_traffic_motion_routes(&reordered.traffic, 0, 12);
    CHECK(!waterfront_traffic_contact_height_scene(&removed,
        (BoatVec2) { -m.position.x, m.position.z }, m.heading, 2, 1.6f, .75f, -.4f, 2, water, 12,
        NULL));
    return 0;
}

// L3.3: named stops sit stationary through a dwell, depart on the native acceleration profile,
// wrap at the period and update one departure without rebuilding the whole timetable.
static int check_ferry_schedule(void)
{
    BoatSceneDefinition scene = { .version = BOAT_SCENE_VERSION, .traffic_present = true };
    CHECK(waterfront_route_preset("alvsnabben", &scene.traffic.actors[0]));
    scene.traffic.actor_count = 1;
    WaterfrontRouteActor *ferry = &scene.traffic.actors[0];
    WaterfrontRouteDiagnostic diagnostic;
    CHECK(waterfront_route_validate(&scene.traffic, &diagnostic));
    // One explicit dwell; the remaining two stops share the rest of the 1,200 s period.
    ferry->stops[0].dwell = 35;
    CHECK(waterfront_route_validate(&scene.traffic, &diagnostic));
    double arrive[3], depart[3];
    for (int k = 0; k < 3; ++k)
        CHECK(waterfront_route_stop_times(&scene.traffic, 0, k, &arrive[k], &depart[k]));
    CHECK(depart[0] - arrive[0] == 35);
    CHECK(arrive[1] > depart[0] && depart[1] >= arrive[1]);
    CHECK(arrive[2] > depart[1]);
    WaterfrontVesselMotion before
        = waterfront_traffic_motion_routes(&scene.traffic, 0, arrive[0] - 2);
    WaterfrontVesselMotion stopped = waterfront_traffic_motion_routes(&scene.traffic, 0, arrive[0]);
    WaterfrontVesselMotion dwell_end
        = waterfront_traffic_motion_routes(&scene.traffic, 0, depart[0] - .001);
    WaterfrontVesselMotion leaving
        = waterfront_traffic_motion_routes(&scene.traffic, 0, depart[0] + 2);
    CHECK(boat_vec3_len(before.velocity) > .05f);
    CHECK(boat_vec3_len(stopped.velocity) < .01f && boat_vec3_len(dwell_end.velocity) < .01f);
    CHECK(boat_vec3_len(leaving.velocity) > 0 && boat_vec3_len(leaving.velocity) < 3);
    CHECK(boat_vec3_dist(stopped.position, dwell_end.position) < .01f);
    BoatVec2 stop_position;
    CHECK(waterfront_route_stops(&scene.traffic, 0, &stop_position, 1) == 3);
    CHECK(
        hypotf(stopped.position.x - stop_position.x, stopped.position.z - stop_position.y) < .01f);
    WaterfrontVesselMotion lap = waterfront_traffic_motion_routes(&scene.traffic, 0, 1200);
    CHECK(boat_vec3_dist(
              lap.position, waterfront_traffic_motion_routes(&scene.traffic, 0, 0).position)
        < .01f);
    BoatWater water = { .upstream = true };
    WaterfrontTrafficContact contact;
    CHECK(waterfront_traffic_contact_height_scene(&scene,
        (BoatVec2) { -stopped.position.x, stopped.position.z }, stopped.heading, 2, 1.6f, .75f,
        -.4f, 2, water, arrive[0], &contact));
    CHECK(contact.vessel == 0);
    // Stationary trail segments fade out; the same explicit time reloads one identical frame.
    WaterfrontTrafficFrame at_stop, at_leg, repeated;
    waterfront_traffic_evaluate_routes(&scene.traffic, water, arrive[0], &at_stop);
    waterfront_traffic_evaluate_routes(&scene.traffic, water, depart[0] + 30, &at_leg);
    waterfront_traffic_evaluate_routes(&scene.traffic, water, arrive[0], &repeated);
    CHECK(at_stop.vessel_count == 1 && !memcmp(&at_stop, &repeated, sizeof(at_stop)));
    CHECK(at_stop.wake_count < at_leg.wake_count || at_leg.wake_count == 0);
    // A too-short period is rejected rather than truncating a leg or a dwell.
    ferry->period = 60;
    CHECK(!waterfront_route_validate(&scene.traffic, &diagnostic));
    ferry->period = 1200;
    CHECK(waterfront_route_validate(&scene.traffic, &diagnostic));
    return 0;
}

// L3.4: hull height, span station, lift transition and occupancy are one dependency group.
static int check_bridge_safety(void)
{
    const WaterfrontRouteDefinition *defaults = waterfront_route_defaults();
    WaterfrontRouteDiagnostic diagnostic;
    CHECK(waterfront_route_validate_bridge(
        defaults, WATERFRONT_LIFT_UNDERSIDE, WATERFRONT_LIFT_HEIGHT, &diagnostic));
    CHECK(!waterfront_route_validate_bridge(defaults, WATERFRONT_LIFT_UNDERSIDE, 4, &diagnostic));
    CHECK(strstr(diagnostic.message, "insufficient"));

    WaterfrontBridgeWindow windows[WATERFRONT_ROUTE_ACTORS * 2];
    int count = waterfront_route_bridge_windows(defaults, windows, WATERFRONT_ROUTE_ACTORS * 2);
    CHECK(count == 2);
    for (int i = 0; i < count; ++i) {
        WaterfrontBridgeWindow w = windows[i];
        CHECK(w.leave > w.entry && w.crossing > w.entry && w.crossing < w.leave);
        // Fully raised at entry and leave, ramping before/after the hold.
        CHECK(fabsf(waterfront_route_lift(defaults, w.entry) - WATERFRONT_LIFT_HEIGHT) < .1f);
        CHECK(fabsf(waterfront_route_lift(defaults, w.leave) - WATERFRONT_LIFT_HEIGHT) < .1f);
        CHECK(waterfront_route_lift(defaults, w.crossing - 50 - 40 - .1) == 0);
        CHECK(waterfront_route_lift(defaults, w.crossing + 30 + 40 + .1) == 0);
        float partial = waterfront_route_lift(defaults, w.crossing - 50 - 20);
        CHECK(partial > 0 && partial < WATERFRONT_LIFT_HEIGHT);
        // The rendered span pose and the hull contact use the same crossing time.
        Transform3D pose = waterfront_upstream_span_pose(w.crossing);
        CHECK(fabsf(pose.position.y - WATERFRONT_LIFT_HEIGHT) < .1f);
        WaterfrontVesselMotion m = waterfront_traffic_motion(
            WATERFRONT_TRAFFIC_VESSELS + WATERFRONT_UPSTREAM_SCHOONER, w.crossing);
        WaterfrontTrafficContact contact;
        CHECK(
            waterfront_traffic_contact_height((BoatVec2) { -m.position.x, m.position.z }, m.heading,
                2, 1.6f, .75f, -.4f, 2, (BoatWater) { .upstream = true }, w.crossing, &contact));
    }

    // A slow bridge actor would enter before the span has finished rising.
    WaterfrontRouteDefinition single = { .actor_count = 1 };
    CHECK(waterfront_route_preset("schooner", &single.actors[0]));
    strcpy(single.actors[0].id, "slow_schooner");
    single.actors[0].speed = 0;
    single.actors[0].period = 12000;
    CHECK(!waterfront_route_validate(&single, &diagnostic));
    CHECK(strstr(diagnostic.message, "before the lift is fully raised"));
    // Two tall vessels sharing one passage window are rejected atomically.
    WaterfrontRouteDefinition two = { .actor_count = 2 };
    CHECK(waterfront_route_preset("schooner", &two.actors[0]));
    CHECK(waterfront_route_preset("schooner", &two.actors[1]));
    strcpy(two.actors[0].id, "schooner_one");
    strcpy(two.actors[1].id, "schooner_two");
    CHECK(!waterfront_route_validate(&two, &diagnostic));
    CHECK(strstr(diagnostic.message, "overlapping"));
    // A route that never reaches the bridge cannot claim a lift dependency.
    WaterfrontRouteDefinition malformed = { .actor_count = 1 };
    CHECK(waterfront_route_preset("marina_pass", &malformed.actors[0]));
    strcpy(malformed.actors[0].id, "not_bridge");
    malformed.actors[0].bridge = true;
    CHECK(!waterfront_route_validate(&malformed, &diagnostic));
    CHECK(strstr(diagnostic.message, "does not cross"));
    return 0;
}

static int counted_motion(const void *user, int actor, double time, WaterfrontVesselMotion *motion)
{
    ++*(int *)user;
    *motion = waterfront_traffic_motion(actor, time);
    return 1;
}

// A vessel's pose can cost a whole route validation: every bird of a frame shares the answers.
static int check_flock_motion_queries(void)
{
    int calls = 0;
    WaterfrontFlockFrame counted, plain;
    waterfront_flock_evaluate_with(NULL, NULL, counted_motion, &calls, 17.25,
        (BoatVec3) { 1e6f, 0, 1e6f }, (BoatVec3) { 0 }, &counted);
    CHECK(counted.count > 1);
    CHECK(calls > 0 && calls <= 3 * WATERFRONT_TRAFFIC_VESSELS);
    waterfront_flock_evaluate(
        NULL, NULL, 17.25, (BoatVec3) { 1e6f, 0, 1e6f }, (BoatVec3) { 0 }, &plain);
    CHECK(memcmp(&counted, &plain, sizeof(plain)) == 0);
    return 0;
}

int main(void)
{
    CHECK(check_vertical_contacts() == 0);
    CHECK(check_route_definition() == 0);
    CHECK(check_open_leg() == 0);
    CHECK(check_open_path() == 0);
    CHECK(check_composed_path_seeks() == 0);
    CHECK(check_scene_traffic() == 0);
    CHECK(check_ferry_schedule() == 0);
    CHECK(check_bridge_safety() == 0);
    CHECK(check_flock_definition() == 0);
    CHECK(check_flock_motion_queries() == 0);
    CHECK(check_upstream() == 0);
    if (check_gulls() || check_long_session())
        return 1;
    for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        BoatModelSpec spec = waterfront_traffic_spec(i);
        const Mesh3D *mesh = waterfront_traffic_mesh(i);
        CHECK(mesh && mesh->triangle_count > 0 && mesh->triangle_count <= BOAT_MODEL_MAX_TRIANGLES);
        float period = waterfront_traffic_period(i);
        for (int tick = 0; tick <= (int)ceilf(period * 12); ++tick) {
            float time = tick / 12.0f;
            WaterfrontVesselMotion m = waterfront_traffic_motion(i, time);
            float speed = boat_vec3_len(m.velocity);
            CHECK(speed > .5f && speed < 6.2f && fabsf(m.yaw_rate) < .2f);
            Transform3D pose
                = { .position = m.position, .rotation = { 0, m.heading, 0 }, .scale = { 1, 1, 1 } };
            for (int corner = 0; corner < 4; ++corner) {
                BoatVec3 p = boat_model_point(pose,
                    (BoatVec3) { (corner & 1 ? 1 : -1) * (spec.beam * .5f + 1.5f), 0,
                        (corner & 2 ? 1 : -1) * (spec.length * .5f + 1.5f) });
                CHECK(test_river_water((BoatVec2) { -p.x, p.z }, .5f));
                CHECK(!waterfront_harbor_contact((BoatVec2) { -p.x, p.z }, .5f, NULL));
            }
        }
    }
    for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        float period = waterfront_traffic_period(i);
        WaterfrontVesselMotion start = waterfront_traffic_motion(i, 0);
        WaterfrontVesselMotion end = waterfront_traffic_motion(i, period);
        CHECK(near(start.position, end.position, .002f));
        CHECK(near(start.velocity, end.velocity, .002f));
        CHECK(near(waterfront_traffic_motion(i, -.001f).position,
            waterfront_traffic_motion(i, .001f).position, .02f));
        // Velocity and heading follow the actual curve rather than interpolated key rotations.
        for (int tick = 0; tick < (int)period * 4; ++tick) {
            float t = tick / 4.0f;
            WaterfrontVesselMotion m = waterfront_traffic_motion(i, t);
            BoatVec3 finite_difference
                = boat_vec3_scale(boat_vec3_sub(waterfront_traffic_motion(i, t + .01f).position,
                                      waterfront_traffic_motion(i, t - .01f).position),
                    50);
            CHECK(near(m.velocity, finite_difference, .03f));
            BoatVec3 bow
                = boat_vec3_transform((BoatVec3) { 0, 0, -1 }, boat_mat4_rotate_y(m.heading));
            CHECK(boat_vec3_dot(bow, boat_vec3_norm(m.velocity)) > .9999f);
        }
    }
    // The two river periods repeat together after 4,160 s; all four corridors stay separated.
    for (int tick = 0; tick <= 8320; ++tick) {
        float time = tick * .5f;
        for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i)
            for (int j = i + 1; j < WATERFRONT_TRAFFIC_VESSELS; ++j) {
                BoatModelSpec a = waterfront_traffic_spec(i), b = waterfront_traffic_spec(j);
                WaterfrontVesselMotion ma = waterfront_traffic_motion(i, time);
                WaterfrontVesselMotion mb = waterfront_traffic_motion(j, time);
                CHECK(!footprints_overlap((BoatVec2) { ma.position.x, ma.position.z }, ma.heading,
                    a.length + 1, a.beam + .5f, (BoatVec2) { mb.position.x, mb.position.z },
                    mb.heading, b.length + 1, b.beam + .5f));
            }
    }
    WaterfrontTrafficFrame flat, waves, sought;
    for (int t = 0; t <= 320; ++t) {
        waterfront_traffic_evaluate((BoatWater) { 0 }, (float)t, &flat);
        waterfront_traffic_evaluate(boat_water_gentle(), (float)t, &waves);
        waterfront_traffic_evaluate(boat_water_gentle(), 320 - (float)t, &sought);
        waterfront_traffic_evaluate(boat_water_gentle(), (float)t, &sought);
        CHECK(!memcmp(&sought, &waves, sizeof(waves)));
        CHECK(waves.wake_count == WATERFRONT_TRAFFIC_WAKES);
        for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
            CHECK(waves.vessels[i].id == 3000 + i);
            CHECK(fabsf(waves.vessels[i].pose.position.y) < .22f);
            CHECK(flat.vessels[i].pose.position.y == 0);
            CHECK(near(flat.vessels[i].motion.position, waves.vessels[i].motion.position, 1e-6f));
        }
        for (int j = 0; j < waves.wake_count; ++j) {
            const WaterfrontTrafficWake *wake = &waves.wakes[j];
            CHECK(isfinite(wake->pose.rotation.x) && isfinite(wake->pose.rotation.z));
            CHECK(wake->pose.scale.z > 0 && wake->pose.scale.z < 5);
            CHECK(test_river_water(
                (BoatVec2) { -wake->pose.position.x, wake->pose.position.z }, .5f));
            CHECK(wake->color.a == 255);
        }
    }
    // A moving vessel catches a neutral boat; the player is separated and can power away.
    for (int i = 0; i < WATERFRONT_TRAFFIC_VESSELS; ++i) {
        WaterfrontVesselMotion ship = waterfront_traffic_motion(i, 60);
        BoatModelSpec spec = waterfront_traffic_spec(i);
        BoatSession boat;
        boat_session_init(&boat, test_world(TEST_RIVER), (BoatWater) { 0 });
        boat_session_set_tick(&boat, 7200);
        boat.boat.heading = boat.presentation.camera_heading = ship.heading;
        BoatVec3 p = boat_vec3_add(ship.position,
            boat_vec3_scale(boat_vec3_norm(ship.velocity), spec.length * .5f + 2.7f));
        boat.boat.position = (BoatVec2) { -p.x, p.z };
        BoatVec2 initial = boat.boat.position;
        for (int tick = 0; tick < 120 * 8; ++tick) {
            boat_session_step(&boat, (BoatInput) { 0 });
            CHECK(hulls_clear(&boat.boat, boat_session_time(&boat)));
            CHECK(boat_vec2_len(boat.boat.velocity) < 12 && fabsf(boat.boat.yaw_velocity) < 5);
        }
        CHECK(boat_vec2_dist(initial, boat.boat.position) > .5f);
        boat.boat.throttle = 1;
        for (int tick = 0; tick < 120 * 6; ++tick) {
            boat_session_step(&boat, (BoatInput) { 0 });
            CHECK(hulls_clear(&boat.boat, boat_session_time(&boat)));
        }
        // A deliberate beam-on crossing checks the full SAT hull and moving contact torque.
        ship = waterfront_traffic_motion(i, 40);
        BoatVec2 right = { cosf(ship.heading), sinf(ship.heading) };
        boat_session_init(&boat, test_world(TEST_RIVER), (BoatWater) { 0 });
        boat_session_set_tick(&boat, 4800);
        boat.boat.position = boat_vec2_add((BoatVec2) { -ship.position.x, ship.position.z },
            boat_vec2_scale(right, spec.beam * .5f + 3));
        boat.boat.heading = ship.heading - PI / 2;
        boat.presentation.camera_heading = boat.boat.heading;
        boat.boat.velocity
            = (BoatVec2) { sinf(boat.boat.heading) * 8, -cosf(boat.boat.heading) * 8 };
        for (int tick = 0; tick < 120 * 5; ++tick) {
            boat_session_step(&boat, (BoatInput) { 0 });
            CHECK(hulls_clear(&boat.boat, boat_session_time(&boat)));
            CHECK(boat_vec2_len(boat.boat.velocity) < 16 && fabsf(boat.boat.yaw_velocity) < 6);
        }
    }
    CHECK(waterfront_traffic_mesh(-1) == NULL);
    CHECK(waterfront_traffic_period(-1) == 0);
    puts("harbor_traffic=ok routes=4 pairwise_schedule=4160s visual_wakes=64 moving_contacts=ok "
         "long_session=30d");
    test_worlds_close();
    return 0;
}
