#include "wake_velocity/wake_velocity_drive.h"
#include "core/boat_math.h"
#include "core/waterfront_traffic.h"
#include "platform/host_clock.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
void object_study_reset(
    ObjectStudy *study, BoatSession *session, bool crossing, unsigned life, float height)
{
    *study = (ObjectStudy) { .crossing = crossing };
    boat_wake_objects_init(&study->wakes, life, height);
    session->world.water.objects = &study->wakes;
    if (!crossing)
        return;
    if (!boat_fleet_init(
            &study->fleet, session->world.resources, session->world.water, life, height)) {
        fprintf(stderr, "The crossing boat requires a basin fleet.\n");
        exit(1);
    }
    boat_fleet_place(&study->fleet, 0, session->boat);
    Boat other;
    boat_reset(&other);
    other.position = (BoatVec2) { -65, -12 };
    other.heading = BOAT_PI / 2;
    boat_fleet_place(&study->fleet, 1, other);
    study->other_life = study->fleet.state.slots[1].life;
    boat_presentation_reset(&study->other_presentation);
    session->world.water.objects = &study->fleet.state.wakes;
}

const BoatWakeObjects *object_study_wakes(const ObjectStudy *study)
{
    return study->crossing ? &study->fleet.state.wakes : &study->wakes;
}

const Boat *object_study_other(const ObjectStudy *study)
{
    return study->crossing ? &study->fleet.state.slots[1].boat : NULL;
}

static void object_track(ObjectStudy *study, const Boat *boat, const BoatHandling *handling,
    const BoatWorld *world, double time, unsigned id)
{
    BoatWakeStern s = boat_wake_stern(boat, world, time);
    if (!boat_wake_objects_track_scaled(&study->wakes, id, (BoatVec2) { (float)s.x, (float)s.z },
            (float)hypot(s.vx, s.vz), (float)s.wet, boat_handling_wake(handling))) {
        fprintf(stderr, "Wake object emission contract failed.\n");
        exit(1);
    }
}

// The rival laps four waypoints. Two seconds after a capsize it asks the fleet for a reset,
// which waits for a safe, calm candidate away from every hull.
static BoatInput rival_input(ObjectStudy *study)
{
    static const BoatVec2 route[] = { { 60, -12 }, { 0, -55 }, { -60, -12 }, { 0, 45 } };
    BoatFleetSlot *slot = &study->fleet.state.slots[1];
    const Boat *other = &slot->boat;
    if (slot->life != study->other_life) {
        study->other_life = slot->life;
        study->waypoint = 0;
        study->recovery_time = 0;
        boat_presentation_reset(&study->other_presentation);
    }
    if (other->motion_state == BOAT_CAPSIZED) {
        study->recovery_time += BOAT_STEP;
        if (study->recovery_time >= 2)
            boat_fleet_request_spawn(&study->fleet, 1);
    }
    BoatVec2 delta = boat_vec2_sub(route[study->waypoint], other->position);
    if (boat_vec2_len(delta) < 16)
        study->waypoint = (study->waypoint + 1) % 4;
    float target = atan2f(delta.x, -delta.y);
    float error = remainderf(target - other->heading, 2 * BOAT_PI);
    float wheel = boat_clamp(2 * error - other->yaw_velocity, -1, 1);
    return (BoatInput) { .steering_rate = boat_clamp((wheel - other->wheel) / BOAT_STEP, -1, 1),
        .throttle_rate
        = boat_clamp((.75f - other->throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1) };
}

// The session keeps the player for R, views and audio; the fleet steps it with the rival.
static void crossing_step(BoatSession *session, BoatInput input, ObjectStudy *study)
{
    BoatFleet *fleet = &study->fleet;
    fleet->state.slots[0].boat = session->boat;
    BoatInput inputs[BOAT_FLEET_SLOTS] = { input, rival_input(study) };
    if (!boat_fleet_step(fleet, inputs) || fleet->stats.emission_failures) {
        fprintf(stderr, "Wake object emission contract failed.\n");
        exit(1);
    }
    session->boat = fleet->state.slots[0].boat;
    boat_session_set_tick(session, fleet->state.tick);
    if (!session->presentation_enabled)
        return;
    double now = boat_fleet_time(fleet);
    BoatWorld world = boat_fleet_world(fleet);
    boat_presentation_step(&session->presentation, &session->boat, NULL, &world, now);
    boat_presentation_step(
        &study->other_presentation, &fleet->state.slots[1].boat, NULL, &world, now);
}

void timed_boat_step(
    BoatSession *session, BoatInput input, BoatFrameMetrics *metrics, ObjectStudy *objects)
{
    Boat *boat = &session->boat;
    double started = host_clock_now();
    if (objects && objects->crossing) {
        crossing_step(session, input, objects);
    } else {
        if (objects)
            boat_wake_objects_advance(&objects->wakes);
        if (objects && objects->traffic_enabled
            && !waterfront_traffic_wakes_step(
                &objects->traffic, boat_session_time(session) + BOAT_TICK_SECONDS)) {
            fprintf(stderr, "Traffic wake emission contract failed.\n");
            exit(1);
        }
        boat_session_step(session, input);
        double now = boat_session_time(session);
        if (objects)
            object_track(objects, boat, session->handling, &session->world, now, 0);
    }
    float elapsed = (float)((host_clock_now() - started) * 1000.0);
    if (metrics) {
        metrics->physics_ms += elapsed;
        metrics->physics_max_ms = fmaxf(metrics->physics_max_ms, elapsed);
        ++metrics->ticks;
    }
}

BoatInput demo_input(const Boat *boat, const BoatWater *water, bool studies, int tick)
{
    if (studies || water->player_wake_enabled) {
        float throttle = tick < 1440 ? 1 : 0;
        float wheel = tick >= 420 && tick < 1440 ? 1 : 0;
        return (BoatInput) { .steering_rate = boat_clamp((wheel - boat->wheel) / BOAT_STEP, -1, 1),
            .throttle_rate = boat_clamp(
                (throttle - boat->throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1) };
    }
    if (water->wake_amplitude != 0 || boat_vec2_len_sqr(water->current) > 0) {
        // Let the source become visible, approach its spreading wake, then recover in neutral.
        float target = tick < 720 ? 0 : tick < 1200 ? .65f : 0;
        return (BoatInput) { .throttle_rate
            = boat_clamp(
                (target - boat->throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1) };
    }
    // Ease through neutral into reverse with the same held steering.
    float target_wheel = tick >= 360 ? 0.65f : 0;
    float wheel_change = fmaxf(-1, fminf(1, (target_wheel - boat->wheel) / BOAT_STEP));
    float throttle_change = tick < 240 ? 1 : tick < 480 ? 0 : tick < 960 ? -1 : 0;
    return (BoatInput) { .steering_rate = wheel_change, .throttle_rate = throttle_change };
}

void demo_step(BoatSession *session, int tick, BoatFrameMetrics *metrics, ObjectStudy *objects)
{
    timed_boat_step(session,
        demo_input(&session->boat, &session->world.water, objects != NULL, tick), metrics, objects);
}
