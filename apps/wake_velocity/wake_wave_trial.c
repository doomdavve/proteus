#include "wake_velocity/wake_wave_trial.h"

#include <math.h>
#include <stdio.h>

static BoatVec2 wind_from_deg(float deg)
{
    float rad = deg * BOAT_DEG2RAD;
    return (BoatVec2) { sinf(rad), -cosf(rad) };
}

BoatWater wake_wave_water(WakeWaveTrial trial)
{
    BoatWater water = { 0 };
    if (trial.sea == 'D') {
        water.swell_scale = trial.scale;
        water.coast = trial.coast;
        water.coast_next = trial.coast_next;
        BoatVec2 from = trial.wind_set ? wind_from_deg(trial.wind_deg) : (BoatVec2) { 0 };
        if (trial.wind_shift_set) {
            boat_water_set_swell_wind_shift(&water, from, wind_from_deg(trial.wind_to_deg),
                trial.wind_shift_start, trial.wind_shift_duration, 0);
        } else if (trial.wind_set) {
            boat_water_set_swell_wind(&water, from);
        }
        return water;
    }
    if (trial.sea == 'A') {
        // Långedrag at full strength. Keep the patch fixed even on a different --start.
        water.storm = (BoatStorm) {
            .centre = { 5170, -1850 }, .radius = 700, .height = 1.6f * trial.scale
        };
        return water;
    }
    // Same peak amplitude and heading as the storm's strongest sine. These components feed
    // both the hull samples and the existing water shaders, including their time derivatives.
    water.amplitude = 1.28f * trial.scale;
    water.direction = boat_vec2_norm((BoatVec2) { .27f, -.32f });
    water.wavelength = 40;
    water.angular_speed = 2 * BOAT_PI / 5;
    if (trial.sea == 'C') {
        // In phase every 20 seconds at rest. The two trains travel together at 8 m/s,
        // so the sets hold their shape as the player turns and runs with them.
        water.crossing[0] = (BoatWave) { .amplitude = .75f * trial.scale,
            .direction = water.direction,
            .wavelength = 32,
            .angular_speed = 2 * BOAT_PI / 4 };
        water.crossing[1] = (BoatWave) { .amplitude = .14f * trial.scale,
            .direction = { .96f, -.28f },
            .wavelength = 7,
            .angular_speed = 2 * BOAT_PI / 2.1f };
    }
    return water;
}

void wake_wave_boat(WakeVillageBoat *v, BoatSession *session, WakeWaveTrial trial)
{
    // Frozen test profiles so changes to the village package cannot alter the comparison.
    const BoatSceneWorkBoat dinghy = { .id = "dinghy",
        .model = BOAT_SCENE_WORK_MODEL_SKIFF,
        .length = 3.2f,
        .beam = 1.5f,
        .engines = 1,
        .thrust = 1.65f,
        .support_fore = 1,
        .support_across = .48f,
        .pitch_inertia = 1.3f,
        .roll_inertia = .32f,
        .engine_arm = 1.45f,
        .wake_scale = .35f,
        .planing_mode = BOAT_SCENE_PLANING_DISPLACEMENT };
    const BoatSceneWorkBoat work = { .id = "plan_b",
        .name = "PLAN B",
        .model = BOAT_SCENE_WORK_MODEL_WORKBOAT,
        .length = 9.4f,
        .beam = 3.2f,
        .engines = -1,
        .hull_color = { 196, 58, 44, 255 },
        .deck_color = { 206, 172, 118, 255 },
        .trim_color = { 250, 240, 214, 255 },
        .thrust = 5.5f,
        .yaw_inertia = 4,
        .support_fore = 2.6f,
        .support_across = .9f,
        .pitch_inertia = 6.5f,
        .roll_inertia = 1.2f,
        .engine_arm = 3.9f,
        .lateral_grip = .8f,
        .max_engine_angle = .62f,
        .wake_scale = 1.3f,
        .planing_enter = 7.5f,
        .planing_exit = 6 };
    wake_village_boat_open(v, session);
    v->lent = true;
    v->boat = boat_cargo_workboat_from(trial.plan_b ? &work : &dinghy);
    v->handling = boat_cargo_handling(&v->boat);
    v->handling.open_rail = trial.capsize || (trial.sea == 'D' && !trial.plan_b);
}

static BoatInput drive(void *context, const Boat *boat, uint64_t tick)
{
    const WakeWaveLog *log = context;
    const WakeWaveTrial *trial = &log->trial;
    uint64_t elapsed = tick - log->start_tick;
    bool turning = elapsed > 4 * BOAT_TICK_HZ && elapsed <= 7 * BOAT_TICK_HZ;
    return (BoatInput) { .steering_rate = turning ? trial->turn : 0,
        .throttle_rate = boat_clamp(
            (trial->throttle - boat->throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1) };
}

static void observe(void *context, const BoatSession *s, const BoatFleet *view)
{
    (void)view;
    WakeWaveLog *log = context;
    const Boat *b = &s->boat;
    // Sample the incident sea at the moving boat, excluding its own wake.
    BoatWater water = s->world.water;
    water.objects = NULL;
    float height = boat_water_query_borrowed(&water, b->position, boat_session_time(s)).height;
    if (log->rising && height < log->previous_height && log->previous_height > .25f) {
        if (!log->crests)
            log->first_crest = log->ticks;
        log->last_crest = log->ticks;
        ++log->crests;
    }
    log->rising = height > log->previous_height;
    log->previous_height = height;
    float roll = fabsf(remainderf(b->roll, 2 * BOAT_PI)) / BOAT_DEG2RAD;
    log->peak_roll = fmaxf(log->peak_roll, roll);
    if (b->motion_state == BOAT_AIRBORNE)
        ++log->airborne;
    if (b->landings > log->landings) {
        log->landings = b->landings;
        log->landing_speed = fmaxf(log->landing_speed, -log->previous_vy);
        if (!log->recovering)
            log->landing = log->ticks;
        log->recovering = true;
    }
    if (log->recovering && b->motion_state == BOAT_WATERBORNE && roll < 10) {
        uint64_t elapsed = log->ticks - log->landing;
        if (elapsed > log->recovery)
            log->recovery = elapsed;
        log->recovering = false;
    }
    log->previous_vy = b->vertical_velocity;
    ++log->ticks;
}

void wake_wave_begin(
    WakeWaveLog *log, WakeLocal *local, WakeLaunchOptions *options, BoatSession *session)
{
    // A restart uses the same waterline and camera as the first frame. Dropping the
    // boat from y=0 into a trough would record a spurious flight and hard landing.
    Boat *b = &session->boat;
    BoatWaterSample water = boat_water_query_borrowed(
        &session->world.water, b->position, boat_tick_seconds(local->start_tick));
    b->height = water.height;
    b->vertical_velocity = water.velocity.y;
    session->presentation.camera_heading = b->heading;
    *log = (WakeWaveLog) { .script = { log, drive },
        .trial = options->trial,
        .start_tick = local->start_tick,
        .previous_height = water.height,
        .previous_vy = b->vertical_velocity };
    local->traced = observe;
    local->traced_context = log;
    if (!options->demo_idle)
        local->script = &log->script;
}

void wake_wave_report(const WakeWaveLog *log, const BoatSession *s, WakeWaveTrial trial)
{
    const Boat *b = &s->boat;
    double period = log->crests > 1
        ? boat_tick_seconds(log->last_crest - log->first_crest) / (log->crests - 1)
        : 0;
    fprintf(stderr,
        "wave_trial=%c boat=%s scale=%.2f seconds=%.2f x=%.1f z=%.1f knots=%.1f "
        "crests=%u interval_s=%.2f roll_deg=%.1f airborne_s=%.2f landings=%u "
        "descent_mps=%.2f recovery_s=%.2f recovering=%d capsized=%d\n",
        trial.sea, trial.plan_b ? "plan-b" : "dinghy", trial.scale, boat_tick_seconds(log->ticks),
        b->position.x, b->position.y, boat_vec2_len(b->velocity) * 1.94384f, log->crests, period,
        log->peak_roll, boat_tick_seconds(log->airborne), b->landings, log->landing_speed,
        boat_tick_seconds(log->recovery), log->recovering, b->motion_state == BOAT_CAPSIZED);
}
