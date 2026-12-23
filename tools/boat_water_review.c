// Deterministic boat-level water audit. Uses the playable simulation, not a camera spline.
#include "platform/host_clock.h"
#include "support/boat_test_scenery.h"

#include "core/boat_fleet.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/waterfront_traffic.h"
#include "render/boat_screen_layout.h"
#include "render/boat_view.h"
#include "support/boat_test_maps.h"
#include "support/boat_test_session.h"
#include "tools/review_sdl_host.h"
#include "wake_velocity/boat_profile.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    BoatVec2 position; // Simulation X (west positive), Z (north positive).
} Stop;
static const Stop stops[] = { { "mouth", { -24, -70 } }, { "river", { -15, -180 } },
    { "bridge-approach", { 250, -500 } }, { "under-bridge", { 454, -678 } },
    { "past-bridge", { 650, -850 } }, { "beyond", { 1100, -950 } } };
// The outer map shares the river's frame: the river route, then out across the estuary, where the
// whole outer crop's terrain and buildings are in view.
static const Stop outer_stops[] = { { "mouth", { -24, -70 } }, { "river", { -15, -180 } },
    { "bridge-approach", { 250, -500 } }, { "under-bridge", { 454, -678 } },
    { "past-bridge", { 650, -850 } }, { "beyond", { 1100, -950 } }, { "estuary", { 1800, -1150 } },
    { "fjord", { 2700, -1500 } } };
typedef struct {
    const char *name; // Scenario and route name in benchmark reports.
    BoatLocationId location;
    const Stop *stops;
    size_t count;
} Route;
static const Route river_route
    = { "river-review", TEST_RIVER, stops, sizeof(stops) / sizeof(*stops) };
static const Route outer_route = { "outer-review", BOAT_LOCATION_OUTER, outer_stops,
    sizeof(outer_stops) / sizeof(*outer_stops) };
#define MAX_TICKS (240 * 120)

static void drive(BoatSession *session, const Route *route, size_t *destination)
{
    const Boat *boat = &session->boat;
    BoatVec2 delta = boat_vec2_sub(route->stops[*destination].position, boat->position);
    if (boat_vec2_len(delta) < 12 && *destination + 1 < route->count) {
        ++*destination;
        delta = boat_vec2_sub(route->stops[*destination].position, boat->position);
    }
    float target = atan2f(delta.x, -delta.y);
    float error = remainderf(target - boat->heading, 2 * BOAT_PI);
    float wheel = boat_clamp(1.5f * error - .8f * boat->yaw_velocity, -.65f, .65f);
    float thrust = fabsf(error) > .5f ? .25f : .6f;
    boat_session_step(session,
        (BoatInput) { .steering_rate = boat_clamp((wheel - boat->wheel) / BOAT_STEP, -1, 1),
            .throttle_rate = boat_clamp(
                (thrust - boat->throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1) });
}

static bool hull_clear(const Boat *boat, BoatLocationId location)
{
    BoatVec2 forward = { sinf(boat->heading), -cosf(boat->heading) };
    BoatVec2 right = { cosf(boat->heading), sinf(boat->heading) };
    // Conservative enclosing rectangle, larger than the playable hull footprint.
    for (int end = -1; end <= 1; end += 2)
        for (int side = -1; side <= 1; side += 2) {
            BoatVec2 p = boat_vec2_add(boat->position,
                boat_vec2_add(
                    boat_vec2_scale(forward, end * 2.5f), boat_vec2_scale(right, side * 1.2f)));
            if (!boat_map_water(&test_world(location)->map, p, .5f))
                return false;
        }
    return true;
}

// --lighting-hour: developer full-day hour.
static float review_hour;
static bool review_hour_set;
// --lighting-qualify: bounded developer fixed-vs-sampled-cycle full-frame audit.
#define QUALIFY_MIN_SAMPLES 25
#define QUALIFY_MAX_SAMPLES 3601
#define QUALIFY_DEFAULT_SAMPLES 241
#define QUALIFY_WARMUP 8
#define QUALIFY_DEADLINE_MS (1000.0 / 60.0)
static int qualify_samples = QUALIFY_DEFAULT_SAMPLES;
// --resolution and --hdr: the benchmark's presentation preset, sized for a 1280x800 window (low:
// 320x200; high: a 1280x800 scene). HDR follows the resolution unless set.
static BoatResolution review_resolution = BOAT_RESOLUTION_LOW;
static int review_hdr = -1;

static bool review_hdr_on(void)
{
    return review_hdr < 0 ? review_resolution != BOAT_RESOLUTION_LOW : review_hdr != 0;
}

static bool route_finished(const Boat *boat, const Route *route, size_t destination)
{
    return destination == route->count - 1
        && boat_vec2_dist(boat->position, route->stops[destination].position) < 12;
}

// Exact physical state shared by --check and --benchmark for same-build parity.
static void format_final_state(char *out, size_t size, const Boat *boat, int tick)
{
    snprintf(out, size,
        "tick=%d x=%a z=%a vx=%a vz=%a heading=%a yaw_velocity=%a height=%a "
        "vertical_velocity=%a pitch=%a roll=%a throttle=%a wheel=%a landings=%u",
        tick, (double)boat->position.x, (double)boat->position.y, (double)boat->velocity.x,
        (double)boat->velocity.y, (double)boat->heading, (double)boat->yaw_velocity,
        (double)boat->height, (double)boat->vertical_velocity, (double)boat->pitch,
        (double)boat->roll, (double)boat->throttle, (double)boat->wheel, boat->landings);
}

// G0 four-boat stress: four fleet boats on the open basin, each circling its own centre so all
// four wake emitters fill, plus a saturated scenery traffic pool. The basin keeps the fixture
// collision-safe and independent of shoreline variation; the ordinary river route remains the
// submission/triangle measurement. Production physics is unchanged; only the scripted inputs
// and the review camera are fixtures.
#define STRESS_PREROLL_TICKS 2400
#define STRESS_WARMUP_FRAMES 120
#define STRESS_MEASURED_FRAMES 900
#define STRESS_FRAMES (STRESS_WARMUP_FRAMES + STRESS_MEASURED_FRAMES)
#define STRESS_TICKS_PER_FRAME 2

typedef struct {
    BoatFleet fleet;
    BoatPresentation presentations[BOAT_FLEET_SLOTS];
    BoatWakeObjects traffic; // The scenery traffic pool; the player shader samples both pools.
    bool traffic_ready;
    uint64_t ticks; // Fixture tick, including the pre-roll.
} StressFixture;

static const BoatVec2 stress_centres[BOAT_FLEET_SLOTS]
    = { { -60, -40 }, { 60, -40 }, { -60, 40 }, { 60, 40 } };
#define STRESS_CIRCLE_RADIUS 20.0f

static BoatInput stress_input(const Boat *boat, unsigned slot, uint64_t tick)
{
    float phase = (float)tick * .0028f + (float)slot * (2 * BOAT_PI / BOAT_FLEET_SLOTS);
    BoatVec2 target = boat_vec2_add(stress_centres[slot],
        (BoatVec2) { STRESS_CIRCLE_RADIUS * cosf(phase), STRESS_CIRCLE_RADIUS * sinf(phase) });
    BoatVec2 delta = boat_vec2_sub(target, boat->position);
    float desired = atan2f(delta.x, -delta.y);
    float error = remainderf(desired - boat->heading, 2 * BOAT_PI);
    float wheel = boat_clamp(1.6f * error - .8f * boat->yaw_velocity, -.8f, .8f);
    float thrust = .72f;
    return (BoatInput) { .steering_rate = boat_clamp((wheel - boat->wheel) / BOAT_STEP, -1, 1),
        .throttle_rate
        = boat_clamp((thrust - boat->throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1) };
}

static bool stress_init(StressFixture *fixture, bool waves)
{
    *fixture = (StressFixture) { 0 };
    const BoatWorldDefinition *basin = test_location(BOAT_LOCATION_BASIN);
    if (!boat_fleet_init(&fixture->fleet, test_world(BOAT_LOCATION_BASIN),
            boat_world_test_water(basin, waves, false, false), BOAT_OBJECT_LIFE_TICKS,
            BOAT_OBJECT_DEFAULT_HEIGHT))
        return false;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        boat_fleet_place(&fixture->fleet, i,
            (Boat) { .position = stress_centres[i],
                .heading = (float)i * (2 * BOAT_PI / BOAT_FLEET_SLOTS),
                .throttle = .55f });
        boat_presentation_reset(&fixture->presentations[i]);
    }
    fixture->traffic_ready = waterfront_traffic_wakes_init(&fixture->traffic, 0);
    return fixture->traffic_ready;
}

// One fixed tick for every boat, then the traffic pool and cosmetic followers. The pool holds
// each emitter's thirty-two live pieces, so a completed pre-roll proves saturated counts.
static bool stress_step(StressFixture *fixture)
{
    BoatInput inputs[BOAT_FLEET_SLOTS];
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        inputs[i] = stress_input(&fixture->fleet.state.slots[i].boat, i, fixture->fleet.state.tick);
    if (!boat_fleet_step(&fixture->fleet, inputs) || fixture->fleet.stats.emission_failures)
        return false;
    double now = boat_fleet_time(&fixture->fleet);
    if (!waterfront_traffic_wakes_step(&fixture->traffic, now))
        return false;
    BoatWorld world = boat_fleet_world(&fixture->fleet);
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        boat_presentation_step(
            &fixture->presentations[i], &fixture->fleet.state.slots[i].boat, &world, now);
    ++fixture->ticks;
    return true;
}

static bool stress_advance(StressFixture *fixture, unsigned ticks)
{
    for (unsigned i = 0; i < ticks; ++i)
        if (!stress_step(fixture))
            return false;
    return true;
}

// The player view of slot 0 and the other three slots as rivals; WORLD borrows both pools.
static BoatWorld stress_world(const StressFixture *fixture)
{
    BoatWorld world = boat_fleet_world(&fixture->fleet);
    world.water.traffic_objects = &fixture->traffic;
    return world;
}

static BoatViewState stress_view(const StressFixture *fixture)
{
    return (BoatViewState) { .boat = fixture->fleet.state.slots[0].boat,
        .time = boat_fleet_time(&fixture->fleet) };
}

static BoatRivals stress_rivals(const StressFixture *fixture)
{
    BoatRivals rivals = { 0 };
    for (unsigned i = 1; i < BOAT_FLEET_SLOTS; ++i) {
        rivals.boats[rivals.count++]
            = (BoatRival) { .view = { .boat = fixture->fleet.state.slots[i].boat,
                                .time = boat_fleet_time(&fixture->fleet),
                                .skin = i },
                  .presentation = &fixture->presentations[i] };
    }
    return rivals;
}

// Exact fleet digest and per-slot pose. The wake counts prove the stress load reached capacity.
static void format_stress_state(char *out, size_t size, const StressFixture *fixture)
{
    int used = snprintf(out, size,
        "tick=%llu hash=%016llx wake_live=%u wake_peak=%u "
        "wake_emitted=%llu wake_expired=%llu traffic_live=%u traffic_peak=%u traffic_emitted=%llu",
        (unsigned long long)fixture->fleet.state.tick,
        (unsigned long long)boat_fleet_hash(&fixture->fleet.state), fixture->fleet.state.wakes.live,
        fixture->fleet.state.wakes.peak_live,
        (unsigned long long)fixture->fleet.state.wakes.emitted,
        (unsigned long long)fixture->fleet.state.wakes.expired, fixture->traffic.live,
        fixture->traffic.peak_live, (unsigned long long)fixture->traffic.emitted);
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS && used > 0 && (size_t)used < size; ++i) {
        const Boat *boat = &fixture->fleet.state.slots[i].boat;
        used += snprintf(out + used, size - (size_t)used, " slot%u=%a,%a,%a,%a", i,
            (double)boat->position.x, (double)boat->position.y, (double)boat->heading,
            (double)boat->velocity.x);
    }
}

// Display-free fixture state for the benchmark contract: the same pre-roll and measured ticks.
static int stress_state(void)
{
    StressFixture fixture;
    char state[1024];
    // The benchmark draws frame zero without stepping, then two ticks per later frame.
    if (!stress_init(&fixture, true) || !stress_advance(&fixture, STRESS_PREROLL_TICKS)
        || !stress_advance(&fixture, (STRESS_FRAMES - 1) * STRESS_TICKS_PER_FRAME))
        return 1;
    format_stress_state(state, sizeof(state), &fixture);
    printf("stress_state %s\n", state);
    test_worlds_close();
    return 0;
}

#define BENCH_WARMUP 120
#define BENCH_FRAMES (MAX_TICKS / 2 + 2)

typedef struct {
    int first_tick, end_tick;
    size_t destination;
    float x, z, heading;
    float simulation_ms, render_ms, present_ms, frame_ms, interval_ms;
    bool has_interval;
    unsigned submissions, instances, stamp_pieces, stamp_outside, history_substeps;
    size_t triangles;
} BenchFrame;

static void json_string(FILE *out, const char *text)
{
    fputc('"', out);
    for (; text && *text; ++text) {
        unsigned char c = (unsigned char)*text;
        if (c == '"' || c == '\\')
            fprintf(out, "\\%c", c);
        else if (c < 0x20)
            fprintf(out, "\\u%04x", c);
        else
            fputc(c, out);
    }
    fputc('"', out);
}

// Statistics over measured frames that have a value; null when none has one.
static void json_stats(FILE *out, const char *name, const BenchFrame *frames, int count,
    float *scratch, bool (*select)(const BenchFrame *, float *))
{
    int n = 0;
    for (int i = BENCH_WARMUP; i < count; ++i)
        n += select(&frames[i], &scratch[n]);
    fprintf(out, "  \"%s\":", name);
    if (!n) {
        fputs("null,\n", out);
        return;
    }
    BoatMetricStats s = boat_metric_stats_sort(scratch, n);
    fprintf(out,
        "{\"samples\":%d,\"mean\":%.9g,\"p50\":%.9g,\"p95\":%.9g,\"p99\":%.9g,\"max\":%.9g},\n", n,
        (double)s.mean, (double)s.p50, (double)s.p95, (double)s.p99, (double)s.maximum);
}

#define BENCH_SELECT(name, field, present)                                                         \
    static bool bench_##name(const BenchFrame *frame, float *value)                                \
    {                                                                                              \
        *value = frame->field;                                                                     \
        return present;                                                                            \
    }
BENCH_SELECT(simulation, simulation_ms, true)
BENCH_SELECT(render, render_ms, true)
BENCH_SELECT(present, present_ms, true)
BENCH_SELECT(frame, frame_ms, true)
BENCH_SELECT(interval, interval_ms, frame->has_interval)
BENCH_SELECT(submissions, submissions, true)
BENCH_SELECT(instances, instances, true)
BENCH_SELECT(triangles, triangles, true)
BENCH_SELECT(stamp_pieces, stamp_pieces, true)
BENCH_SELECT(stamp_outside, stamp_outside, true)
BENCH_SELECT(history_substeps, history_substeps, true)

static int bench_fail(const char *message)
{
    fprintf(stderr, "boat_water_review: %s\n", message);
    return 1;
}

// Continuous river route at two ticks per rendered frame. Timed work is simulation, scene
// submission and presentation; route checks, GPU polling and report writing are outside it.
// Visible pacing: "cap" is raylib's SetTargetFPS(60) (the A0.4 baseline), "deadline" the game's
// 60 Hz pacer without vsync and "vsync" the game default (vsync with the pacer as a backstop).
// Prepares a view's scenery at TILE_SIZE before its first draw; drawing keeps a ready scenery
// of the same map. Zero keeps the default size.

// T2c developer qualification: the same finite physical trajectory and camera are drawn twice,
// once at a fixed hour and once with an injected 900 s virtual cycle sampled N times. This is an
// audit input, not a game clock; pose ticks advance independently of the light hour.
typedef struct {
    BoatSession session;
    StressFixture stress;
    size_t destination;
    int tick;
} QualRun;

typedef struct {
    float hour, elapsed_s;
    float simulation_ms, submission_ms, frame_ms;
    int submissions;
    size_t triangles;
    unsigned long long sky_reference, sky_draw, sky_reused, sky_calls, sky_generations;
} QualFrame;

static float wrap_hour(double hour)
{
    double wrapped = fmod(hour, 24.0);
    if (wrapped < 0)
        wrapped += 24;
    return (float)wrapped;
}

static bool qualification_init(QualRun *run, const Route *route, bool waves)
{
    *run = (QualRun) { 0 };
    if (route) {
        boat_session_init(&run->session, test_world(route->location),
            waves ? boat_water_gentle() : (BoatWater) { 0 });
        return true;
    }
    if (!stress_init(&run->stress, waves) || !stress_advance(&run->stress, STRESS_PREROLL_TICKS))
        return false;
    run->tick = (int)run->stress.fleet.state.tick;
    return true;
}

static bool qualification_advance(QualRun *run, const Route *route)
{
    if (!route)
        return stress_advance(&run->stress, STRESS_TICKS_PER_FRAME);
    for (int i = 0; i < STRESS_TICKS_PER_FRAME; ++i) {
        drive(&run->session, route, &run->destination);
        ++run->tick;
    }
    return true;
}

static void qualification_state(char *out, size_t size, const QualRun *run, const Route *route)
{
    if (route)
        format_final_state(out, size, &run->session.boat, run->tick);
    else
        format_stress_state(out, size, &run->stress);
}

static bool qualification_draw(QualRun *run, const Route *route, Renderer3D *cpu,
    BoatCpuView *cpu_view, BoatColor *pixels, float hour, const BoatCamera *camera)
{
    cpu_view->hour = hour;
    cpu_view->hour_set = true;
    if (route)
        return boat_draw(cpu, cpu_view, pixels, 320, 200, SESSION_VIEW(&run->session),
            &run->session.presentation, &run->session.world, *camera);
    BoatWorld world = stress_world(&run->stress);
    BoatViewState view = stress_view(&run->stress);
    BoatRivals rivals = stress_rivals(&run->stress);
    return boat_draw_scene(cpu, cpu_view, pixels, 320, 200, &view, &run->stress.presentations[0],
        &world, *camera, &rivals, NULL, NULL, 0);
}

static bool prepare_location_tiles(WaterfrontScenery *scenery, BoatLocationId location)
{
    return waterfront_scenery_init(scenery, test_location(location)->map);
}

typedef enum {
    Q_SIMULATION,
    Q_SUBMISSION,
    Q_FRAME,
    Q_SUBMISSIONS,
    Q_TRIANGLES,
    Q_SKY_DRAW
} QualMetric;

static void qual_json_stats(FILE *out, const char *name, const QualFrame *frames, int count,
    float *scratch, QualMetric metric, bool comma)
{
    int n = 0;
    for (int i = QUALIFY_WARMUP; i < count; ++i) {
        float value;
        switch (metric) {
        case Q_SIMULATION:
            value = frames[i].simulation_ms;
            break;
        case Q_SUBMISSION:
            value = frames[i].submission_ms;
            break;
        case Q_FRAME:
            value = frames[i].frame_ms;
            break;
        case Q_SUBMISSIONS:
            value = (float)frames[i].submissions;
            break;
        case Q_TRIANGLES:
            value = (float)frames[i].triangles;
            break;
        default:
            value = (float)frames[i].sky_draw;
            break;
        }
        scratch[n++] = value;
    }
    fprintf(out, "  \"%s\":", name);
    if (!n) {
        fprintf(out, "null%s\n", comma ? "," : "");
        return;
    }
    BoatMetricStats s = boat_metric_stats_sort(scratch, n);
    fprintf(out,
        "{\"samples\":%d,\"mean\":%.9g,\"p50\":%.9g,\"p95\":%.9g,\"p99\":%.9g,\"max\":%.9g}%s\n", n,
        (double)s.mean, (double)s.p50, (double)s.p95, (double)s.p99, (double)s.maximum,
        comma ? "," : "");
}

static void qualification_totals(const QualFrame *frames, int count, bool *bins, int *bin_count,
    int *misses, double *sky_reference, double *sky_draw, double *sky_reused, double *sky_calls,
    double *sky_generations)
{
    for (int i = 0; i < 24; ++i)
        bins[i] = false;
    *bin_count = 0;
    *misses = 0;
    *sky_reference = *sky_draw = *sky_reused = *sky_calls = *sky_generations = 0;
    for (int i = QUALIFY_WARMUP; i < count; ++i) {
        const QualFrame *f = &frames[i];
        int bin = (int)floorf(f->hour) % 24;
        bin = bin < 0 ? bin + 24 : bin;
        if (!bins[bin]) {
            bins[bin] = true;
            ++*bin_count;
        }
        *sky_reference += (double)f->sky_reference;
        *sky_draw += (double)f->sky_draw;
        *sky_reused += (double)f->sky_reused;
        *sky_calls += (double)f->sky_calls;
        *sky_generations += (double)f->sky_generations;
        *misses += f->frame_ms > QUALIFY_DEADLINE_MS;
    }
}

static int lighting_qualify(const char *prefix, bool waves, int samples, const Route *route)
{
    bool stress = !route;
    char csv_path[4096], json_path[4096];
    snprintf(csv_path, sizeof(csv_path), "%s.csv", prefix);
    snprintf(json_path, sizeof(json_path), "%s.json", prefix);
    FILE *csv = fopen(csv_path, "w"), *json = csv ? fopen(json_path, "w") : NULL;
    if (!csv || !json) {
        if (csv) {
            fclose(csv);
            remove(csv_path);
        }
        return bench_fail("cannot create qualification report (the parent directory must exist)");
    }
    int total = samples + QUALIFY_WARMUP;
    QualFrame *fixed = calloc((size_t)total, sizeof(*fixed));
    QualFrame *cycle = calloc((size_t)total, sizeof(*cycle));
    float *scratch = calloc((size_t)total, sizeof(*scratch));
    Renderer3D cpu = { 0 };
    BoatCpuView cpu_view = { 0 };
    QualRun fixed_run, cycle_run;
    BoatColor pixels[320 * 200];
    const BoatCamera camera = route
        ? (BoatCamera) { .distance = test_location(route->location)->camera_distance,
              .height = test_location(route->location)->camera_height }
        : (BoatCamera) { .distance = 26, .height = 16 };
    char fixed_state[1024] = "", cycle_state[1024] = "";
    const char *error = NULL;
    bool success = false, states_match = false;
    bool fixed_ready = false, cycle_ready = false;
    int hour_bins = 0;
    double start_hour = review_hour_set ? (double)review_hour : 12.0;
    double stride = 900.0 / (double)(samples - 1);
    double initialization_ms = 0;
    if (!fixed || !cycle || !scratch) {
        error = "allocation failed";
        goto cleanup;
    }
    double initialization_start = host_clock_now();
    if (route && !prepare_location_tiles(&cpu_view.scenery, route->location)) {
        error = "scenery initialization failed";
        goto cleanup;
    }
    fixed_ready = qualification_init(&fixed_run, route, waves);
    if (!fixed_ready) {
        error = "qualification fixture failed";
        goto cleanup;
    }
    cycle_ready = qualification_init(&cycle_run, route, waves);
    if (!cycle_ready) {
        error = "qualification fixture failed";
        goto cleanup;
    }
    initialization_ms = (host_clock_now() - initialization_start) * 1000;
    for (int pass = 0; pass < 2; ++pass) {
        QualRun *run = pass ? &cycle_run : &fixed_run;
        QualFrame *frames = pass ? cycle : fixed;
        for (int i = 0; i < total; ++i) {
            double begin = host_clock_now();
            if (i > 0 && !qualification_advance(run, route)) {
                error = "qualification fixture failed";
                goto cleanup;
            }
            double simulated = host_clock_now();
            int measured = i - QUALIFY_WARMUP;
            double elapsed = measured > 0 ? measured * stride : 0;
            double hour
                = pass ? wrap_hour(start_hour + elapsed * 24.0 / 900.0) : wrap_hour(start_hour);
            QualFrame *frame = &frames[i];
            frame->hour = (float)hour;
            frame->elapsed_s = (float)elapsed;
            WaterfrontSkyStats sky_before = waterfront_sky_stats();
            if (!qualification_draw(run, route, &cpu, &cpu_view, pixels, (float)hour, &camera)) {
                error = "scene draw failed";
                goto cleanup;
            }
            double drawn = host_clock_now();
            WaterfrontSkyStats sky_after = waterfront_sky_stats();
            frame->simulation_ms = (float)((simulated - begin) * 1000);
            frame->submission_ms = (float)((drawn - simulated) * 1000);
            frame->frame_ms = (float)((drawn - begin) * 1000);
            frame->sky_reference = sky_after.reference_samples - sky_before.reference_samples;
            frame->sky_draw = sky_after.draw_samples - sky_before.draw_samples;
            frame->sky_reused = sky_after.draw_reused - sky_before.draw_reused;
            frame->sky_calls = sky_after.draw_calls - sky_before.draw_calls;
            frame->sky_generations = sky_after.draw_generations - sky_before.draw_generations;
            frame->submissions = cpu.stats.meshes;
            frame->triangles = cpu.stats.triangles;
        }
        qualification_state(pass ? cycle_state : fixed_state,
            pass ? sizeof(cycle_state) : sizeof(fixed_state), run, route);
    }
    states_match = strcmp(fixed_state, cycle_state) == 0;
    bool wrapped = fabsf(cycle[QUALIFY_WARMUP + samples - 1].hour - wrap_hour(start_hour)) < 1e-5f;
    int fixed_bins, cycle_bins, fixed_misses, cycle_misses;
    double fr, fd, freuse, fcalls, fgen, cr, cd, creuse, ccalls, cgen;
    bool fixed_seen[24], cycle_seen[24];
    qualification_totals(
        fixed, total, fixed_seen, &fixed_bins, &fixed_misses, &fr, &fd, &freuse, &fcalls, &fgen);
    qualification_totals(
        cycle, total, cycle_seen, &cycle_bins, &cycle_misses, &cr, &cd, &creuse, &ccalls, &cgen);
    hour_bins = cycle_bins;
    bool cycle_hours_complete = cycle_bins == 24;
    if (!states_match) {
        error = "fixed and cycle runs ended in different physical states";
        goto cleanup;
    }
    if (!cycle_hours_complete || !wrapped) {
        error = "sampled cycle did not visit every hour and wrap";
        goto cleanup;
    }
    // Write rows sample-major so a pair shares one physical trajectory position.
    fputs("run,sample,warmup,virtual_elapsed_s,hour,simulation_ms,submission_ms,"
          "frame_ms,app_submissions,scene_triangles,sky_reference_samples,"
          "sky_draw_samples,sky_draw_reused,sky_draw_calls,sky_draw_generations\n",
        csv);
    for (int i = 0; i < total; ++i) {
        const QualFrame *pair[2] = { &fixed[i], &cycle[i] };
        const char *names[2] = { "fixed", "cycle" };
        for (int pass = 0; pass < 2; ++pass) {
            const QualFrame *f = pair[pass];
            fprintf(csv, "%s,%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%d,%zu,%llu,%llu,%llu,%llu,%llu\n",
                names[pass], i, i < QUALIFY_WARMUP, (double)f->elapsed_s, (double)f->hour,
                (double)f->simulation_ms, (double)f->submission_ms, (double)f->frame_ms,
                f->submissions, f->triangles, f->sky_reference, f->sky_draw, f->sky_reused,
                f->sky_calls, f->sky_generations);
        }
    }
    fprintf(json,
        "{\n  \"schema_revision\":2,\"tool\":\"boat_water_review\","
        "\"mode\":\"lighting_qualification\",\n  \"build\":\"%s\",\"platform\":\"%s\","
        "\"renderer\":\"cpu\",\"scenario\":\"%s\",\"waves\":%s,\n"
        "  \"resolution\":[320,200],\"tile_size\":%.9g",
        BOAT_BENCH_BUILD, BOAT_BENCH_PLATFORM, stress ? "stress-basin" : route->name,
        waves ? "true" : "false", route ? (double)cpu_view.scenery.tile_size : 0.0);
    fprintf(json,
        ",\n  \"sample_count\":%d,\"warmup_samples\":%d,\"measured_samples\":%d,"
        "\"frame_rows\":%d,\"virtual_cycle_seconds\":900,\"sample_stride_seconds\":%.9g,"
        "\"initialization_ms\":%.9g,"
        "\"cadence_note\":\"%d measured samples span virtual elapsed 0..900 s; warmup and first "
        "draw are reported separately\",\n"
        "  \"start_hour\":%.9g,\"fixed_hour\":%.9g,\"cycle_final_hour\":%.9g,"
        "\"cycle_hours_complete\":%s,\"cycle_wraps\":%s,\"final_state_match\":%s,\n"
        "  \"deadline_ms\":%.9g,\"deadline_rule\":\"value > deadline_ms\","
        "\"clock\":\"injected virtual elapsed; no wall-clock waits\",\n"
        "  \"note\":\"fixed and cycle runs share the same independent physical trajectory; "
        "frame_ms is simulation plus CPU render\",\n"
        "  \"counter_semantics\":\"renderer3d mesh submissions and submitted triangles\",\n"
        "  \"runs\":{\n",
        samples, QUALIFY_WARMUP, samples, total, stride, initialization_ms, samples, start_hour,
        wrap_hour(start_hour), (double)cycle[QUALIFY_WARMUP + samples - 1].hour,
        cycle_hours_complete ? "true" : "false", wrapped ? "true" : "false",
        states_match ? "true" : "false", QUALIFY_DEADLINE_MS);
    fprintf(json, "  \"fixed\":{\"final_state\":");
    json_string(json, fixed_state);
    fprintf(json,
        ",\"hour_bins_visited\":%d,\"deadline_misses\":%d,"
        "\"first_draw_ms\":%.9g,\"first_measured_ms\":%.9g,"
        "\"sky\":{\"reference_samples\":%.0f,\"draw_samples\":%.0f,\"draw_reused\":%.0f,"
        "\"draw_calls\":%.0f,\"draw_generations\":%.0f},\n",
        fixed_bins, fixed_misses, (double)fixed[0].frame_ms, (double)fixed[QUALIFY_WARMUP].frame_ms,
        fr, fd, freuse, fcalls, fgen);
    qual_json_stats(json, "simulation_ms", fixed, total, scratch, Q_SIMULATION, true);
    qual_json_stats(json, "submission_ms", fixed, total, scratch, Q_SUBMISSION, true);
    qual_json_stats(json, "frame_ms", fixed, total, scratch, Q_FRAME, true);
    qual_json_stats(json, "app_submissions", fixed, total, scratch, Q_SUBMISSIONS, true);
    qual_json_stats(json, "scene_triangles", fixed, total, scratch, Q_TRIANGLES, true);
    qual_json_stats(json, "sky_draw_samples", fixed, total, scratch, Q_SKY_DRAW, false);
    fprintf(json, "  },\n  \"cycle\":{\"final_state\":");
    json_string(json, cycle_state);
    fprintf(json,
        ",\"hour_bins_visited\":%d,\"deadline_misses\":%d,"
        "\"first_draw_ms\":%.9g,\"first_measured_ms\":%.9g,"
        "\"sky\":{\"reference_samples\":%.0f,\"draw_samples\":%.0f,\"draw_reused\":%.0f,"
        "\"draw_calls\":%.0f,\"draw_generations\":%.0f},\n",
        cycle_bins, cycle_misses, (double)cycle[0].frame_ms, (double)cycle[QUALIFY_WARMUP].frame_ms,
        cr, cd, creuse, ccalls, cgen);
    qual_json_stats(json, "simulation_ms", cycle, total, scratch, Q_SIMULATION, true);
    qual_json_stats(json, "submission_ms", cycle, total, scratch, Q_SUBMISSION, true);
    qual_json_stats(json, "frame_ms", cycle, total, scratch, Q_FRAME, true);
    qual_json_stats(json, "app_submissions", cycle, total, scratch, Q_SUBMISSIONS, true);
    qual_json_stats(json, "scene_triangles", cycle, total, scratch, Q_TRIANGLES, true);
    qual_json_stats(json, "sky_draw_samples", cycle, total, scratch, Q_SKY_DRAW, false);
    fputs("  }\n  }\n}\n", json);
    if (ferror(csv) || ferror(json)) {
        error = "cannot write qualification report";
        goto cleanup;
    }
    int csv_close = fclose(csv);
    int json_close = fclose(json);
    if (csv_close || json_close) {
        csv = json = NULL;
        error = "cannot write qualification report";
        goto cleanup;
    }
    csv = json = NULL;
    success = true;
cleanup:
    if (!success && error)
        fprintf(stderr, "boat_water_review: %s\n", error);
    boat_cpu_view_destroy(&cpu_view);
    renderer3d_destroy(&cpu);
    if (fixed_ready && route)
        boat_session_destroy(&fixed_run.session);
    if (cycle_ready && route)
        boat_session_destroy(&cycle_run.session);
    if (csv)
        fclose(csv);
    if (json)
        fclose(json);
    if (!success) {
        remove(csv_path);
        remove(json_path);
    }
    free(fixed);
    free(cycle);
    free(scratch);
    test_worlds_close();
    if (success) {
        printf("lighting_qualify scenario=%s renderer=cpu samples=%d warmup=%d stride_s=%.9g "
               "hours=%d final_state_match=%s\n",
            stress ? "stress-basin" : route->name, samples, QUALIFY_WARMUP, stride, hour_bins,
            states_match ? "yes" : "no");
        printf("final_state %s\n", fixed_state);
        return 0;
    }
    return bench_fail(error ? error : "qualification failed");
}
static bool sdl_images_equal(const BoatImage *a, const BoatImage *b)
{
    if (!boat_image_is_valid(a) || !boat_image_is_valid(b))
        return false;
    if (a->width != b->width || a->height != b->height)
        return false;
    return memcmp(a->pixels, b->pixels, (size_t)a->width * (size_t)a->height * 4u) == 0;
}

static unsigned sdl_images_changed_pixels(const BoatImage *a, const BoatImage *b)
{
    if (!boat_image_is_valid(a) || !boat_image_is_valid(b) || a->width != b->width
        || a->height != b->height)
        return 0;
    unsigned changed = 0;
    size_t count = (size_t)a->width * (size_t)a->height;
    for (size_t i = 0; i < count; ++i) {
        if (memcmp(a->pixels + i * 4u, b->pixels + i * 4u, 4u) != 0)
            ++changed;
    }
    return changed;
}

static BoatColor sdl_image_pixel(const BoatImage *img, int x, int y)
{
    const uint8_t *p = img->pixels + ((size_t)y * (size_t)img->width + (size_t)x) * 4u;
    return (BoatColor) { p[0], p[1], p[2], p[3] };
}

static bool sdl_all_opaque(const BoatImage *img)
{
    if (!boat_image_is_valid(img))
        return false;
    size_t count = (size_t)img->width * (size_t)img->height;
    for (size_t i = 0; i < count; ++i) {
        if (img->pixels[i * 4u + 3u] != 255)
            return false;
    }
    return true;
}

// Checks the renderer's switches, counts and repeatability on fixed views, then MODE's own part.
static const char *const check_modes[] = { "light-clusters", "water-history", "scene-depth",
    "wake-stamp", "culling", "detail", "presentation", "lifecycle" };

static int check_water(const char *mode)
{
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig cfg = {
        .title = "Proteus SDL water verification",
        .width = 320,
        .height = 200,
        .hidden = true,
        .present_flip_x = true,
        .with_scene = true,
        .with_rearview = true,
    };
    if (!review_sdl_host_init(&host, &cfg)) {
        fprintf(stderr, "boat_water_review SDL init failed: %s\n", host.error);
        return 1;
    }
    GpuSdlDeviceInfo info = gpu_sdl_device_info(host.device);
    int result = 1;
    BoatSession river = { 0 }, basin = { 0 }, outer = { 0 };
    bool sessions = false;

    // 1. Quiet basin water probe (no reflections/shadows/far-water).
    BoatWater quiet = boat_water_gentle();
    quiet.amplitude = 1e-8f;
    quiet.crossing[0].amplitude = quiet.crossing[1].amplitude = 0;
    boat_session_init(&basin, test_world(BOAT_LOCATION_BASIN), quiet);
    boat_session_init(&river, test_world(TEST_RIVER), boat_water_gentle());
    boat_session_init(&outer, test_world(BOAT_LOCATION_OUTER), boat_water_gentle());
    sessions = true;

    gpu_sdl_scene_set_reflections_enabled(host.scene, false);
    gpu_sdl_scene_set_shadows_enabled(host.scene, false);
    gpu_sdl_scene_set_far_water_enabled(host.scene, false);
    const BoatCamera probe_cam = { .distance = 48, .height = 36 };
    BoatImage img_a = { 0 }, img_b = { 0 };
    GpuSdlSceneStats st_a = { 0 }, st_b = { 0 };
    if (!review_sdl_host_capture_world_image(&host, SESSION_VIEW(&basin), &basin.presentation,
            &basin.world, probe_cam, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY, 0.0f, false,
            true, &img_a, &st_a)
        || !sdl_all_opaque(&img_a) || st_a.water_draw_calls == 0) {
        fprintf(stderr, "SDL water check: quiet basin capture failed\n");
        goto cleanup;
    }
    BoatColor mid = sdl_image_pixel(&img_a, 160, 120);
    if (mid.b <= mid.r) {
        fprintf(stderr, "SDL water check: unexpected basin water pixel rgb=%u,%u,%u\n", mid.r,
            mid.g, mid.b);
        goto cleanup;
    }
    boat_image_free(&img_a);

    // 2. River with full reflections, shadows, wake stamp, water history, scene depth.
    gpu_sdl_scene_set_reflections_enabled(host.scene, true);
    gpu_sdl_scene_set_shadows_enabled(host.scene, true);
    gpu_sdl_scene_set_far_water_enabled(host.scene, true);
    river.boat.position = (BoatVec2) { -24, -70 };
    river.boat.heading = 0.0f;
    river.presentation.camera_heading = 0.0f;
    BoatViewState river_view = boat_session_view(&river);
    river_view.time = 12.0;

    if (!review_sdl_host_capture_world_image(&host, &river_view, &river.presentation, &river.world,
            BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true,
            &img_a, &st_a)
        || !review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
            &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY,
            0.0f, false, true, &img_b, &st_b)) {
        fprintf(stderr, "SDL water check: river classic capture failed\n");
        goto cleanup;
    }
    if (!sdl_images_equal(&img_a, &img_b) || st_a.draw_calls == 0 || st_a.shadow_draw_calls == 0
        || st_a.water_draw_calls == 0 || !st_a.reflections_active || st_a.reflection_draw_calls == 0
        || st_a.instances < st_a.draw_calls || st_a.triangles == 0) {
        fprintf(stderr,
            "SDL water check: river classic stats/repeat failed (draws=%u inst=%u tris=%u "
            "shadow=%u water=%u refl=%u/%d)\n",
            st_a.draw_calls, st_a.instances, st_a.triangles, st_a.shadow_draw_calls,
            st_a.water_draw_calls, st_a.reflection_draw_calls, st_a.reflections_active ? 1 : 0);
        goto cleanup;
    }
    boat_image_free(&img_b);

    // 3. Reflections toggle changes water pixels observably.
    gpu_sdl_scene_set_reflections_enabled(host.scene, false);
    if (!review_sdl_host_capture_world_image(&host, &river_view, &river.presentation, &river.world,
            BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true,
            &img_b, &st_b)
        || st_b.reflections_active || sdl_images_changed_pixels(&img_a, &img_b) == 0) {
        fprintf(stderr, "SDL water check: disabling reflections had no observable effect\n");
        goto cleanup;
    }
    gpu_sdl_scene_set_reflections_enabled(host.scene, true);
    boat_image_free(&img_b);

    // 4. Nordic water mode: nordic_active=true, visibly distinct from classic, 0-diff repeat.
    gpu_sdl_scene_set_nordic_enabled(host.scene, true);
    BoatImage nordic_a = { 0 }, nordic_b = { 0 };
    GpuSdlSceneStats st_nordic = { 0 };
    bool nordic_ok = review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                         &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                         WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &nordic_a, &st_nordic)
        && review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
            &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY,
            0.0f, false, true, &nordic_b, NULL)
        && st_nordic.nordic_active && sdl_images_equal(&nordic_a, &nordic_b)
        && sdl_images_changed_pixels(&img_a, &nordic_a) > 20;
    boat_image_free(&nordic_a);
    boat_image_free(&nordic_b);
    gpu_sdl_scene_set_nordic_enabled(host.scene, false);
    if (!nordic_ok) {
        fprintf(stderr, "SDL water check: Nordic water parity/repeat failed\n");
        goto cleanup;
    }

    // 5. Water history progression on stepped time + disable toggle.
    BoatViewState step_view = river_view;
    step_view.time = 12.25;
    GpuSdlSceneStats st_hist = { 0 };
    if (!review_sdl_host_capture_world_image(&host, &step_view, &river.presentation, &river.world,
            BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true,
            &img_b, &st_hist)
        || st_hist.history_substeps == 0) {
        fprintf(stderr, "SDL water check: water history did not advance (substeps=%u)\n",
            st_hist.history_substeps);
        goto cleanup;
    }
    boat_image_free(&img_b);
    if (strcmp(mode, "water-history") == 0) {
        gpu_sdl_scene_set_water_history_enabled(host.scene, false);
        GpuSdlSceneStats st_no_hist = { 0 };
        bool ok = review_sdl_host_capture_world_image(&host, &step_view, &river.presentation,
                      &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                      WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &img_b, &st_no_hist)
            && st_no_hist.history_substeps == 0;
        gpu_sdl_scene_set_water_history_enabled(host.scene, true);
        boat_image_free(&img_b);
        if (!ok) {
            fprintf(stderr, "SDL water check: disabling water history failed\n");
            goto cleanup;
        }
    }

    // 6. HDR + forced RGBA8 fallback + 4x4 AA + rearview presentation checks.
    bool hdr_ok = gpu_sdl_scene_set_hdr_enabled(host.scene, true);
    GpuSdlSceneStats st_hdr = { 0 }, st_fb = { 0 }, st_aa = { 0 };
    if (info.rgba16f_supported && !hdr_ok) {
        fprintf(stderr, "SDL water check: expected HDR support on RGBA16F device\n");
        goto cleanup;
    }
    if (hdr_ok) {
        BoatImage h1 = { 0 }, h2 = { 0 };
        bool ok = review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                      &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                      WATERFRONT_DAYLIGHT_DUSK, 0.0f, false, true, &h1, &st_hdr)
            && review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DUSK,
                0.0f, false, true, &h2, NULL)
            && st_hdr.hdr_active && st_hdr.post_draw_calls > 0 && sdl_images_equal(&h1, &h2);
        boat_image_free(&h1);
        boat_image_free(&h2);
        if (!ok) {
            fprintf(stderr, "SDL water check: HDR capture/repeat failed\n");
            goto cleanup;
        }
    }
    if (!gpu_sdl_scene_set_force_rgba8_fallback(host.scene, true)
        || !review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
            &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DUSK,
            0.0f, false, true, &img_b, &st_fb)
        || !st_fb.rgba8_hdr_fallback || st_fb.hdr_active) {
        fprintf(stderr, "SDL water check: forced RGBA8 fallback check failed\n");
        goto cleanup;
    }
    boat_image_free(&img_b);
    (void)gpu_sdl_scene_set_force_rgba8_fallback(host.scene, false);

    // 4x4 AA takes precedence over HDR.
    if (!gpu_sdl_scene_set_aa_enabled(host.scene, true)
        || !review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
            &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY,
            0.0f, false, true, &img_b, &st_aa)
        || !st_aa.aa_active || st_aa.hdr_active || st_aa.post_draw_calls == 0) {
        fprintf(stderr, "SDL water check: 4x4 AA check failed\n");
        goto cleanup;
    }
    boat_image_free(&img_b);
    (void)gpu_sdl_scene_set_aa_enabled(host.scene, false);
    (void)gpu_sdl_scene_set_hdr_enabled(host.scene, false);

    // 7. Rearview readback check (112x40).
    BoatImage rv_img = { 0 };
    bool rv_rendered = false;
    const Mesh3D *wm = review_sdl_host_water_mesh(&host, &river.world, river_view.boat.position);
    if (!gpu_sdl_device_begin_frame(host.device)
        || !gpu_sdl_rearview_update(host.rearview, host.scene, &river_view, &river.presentation,
            &river.world, NULL, wm, WATERFRONT_DAYLIGHT_DAY, 0.0f, false, &rv_rendered)
        || !gpu_sdl_device_end_frame(host.device) || !rv_rendered
        || !gpu_sdl_rearview_readback(host.rearview, &rv_img)
        || rv_img.width != GPU_SDL_REARVIEW_WIDTH || rv_img.height != GPU_SDL_REARVIEW_HEIGHT
        || !sdl_all_opaque(&rv_img)) {
        boat_image_free(&rv_img);
        fprintf(stderr, "SDL water check: rearview readback failed\n");
        goto cleanup;
    }
    boat_image_free(&rv_img);

    // 8. Mode-specific observable stats & readback checks.
    if (strcmp(mode, "light-clusters") == 0) {
        gpu_sdl_scene_set_light_clusters_enabled(host.scene, true);
        GpuSdlSceneStats st_cl = { 0 }, st_lf = { 0 };
        BoatImage cl = { 0 }, lf = { 0 };
        bool ok = review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
            &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DUSK,
            0.0f, false, true, &cl, &st_cl);
        gpu_sdl_scene_set_light_clusters_enabled(host.scene, false);
        ok = ok
            && review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DUSK,
                0.0f, false, true, &lf, &st_lf)
            && !st_lf.light_clusters_active && sdl_all_opaque(&cl) && sdl_all_opaque(&lf);
        gpu_sdl_scene_set_light_clusters_enabled(host.scene, true);
        boat_image_free(&cl);
        boat_image_free(&lf);
        if (!ok) {
            fprintf(stderr, "SDL water check: light cluster/fallback check failed\n");
            goto cleanup;
        }
    }
    if (strcmp(mode, "scene-depth") == 0) {
        if (st_a.scene_depth_active != info.scene_depth_supported) {
            fprintf(stderr, "SDL water check: scene_depth_active mismatch\n");
            goto cleanup;
        }
        gpu_sdl_scene_set_scene_depth_enabled(host.scene, false);
        GpuSdlSceneStats st_sd = { 0 };
        bool ok = review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                      &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                      WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &img_b, &st_sd)
            && !st_sd.scene_depth_active;
        gpu_sdl_scene_set_scene_depth_enabled(host.scene, true);
        boat_image_free(&img_b);
        if (!ok) {
            fprintf(stderr, "SDL water check: disabling scene depth failed\n");
            goto cleanup;
        }
    }
    if (strcmp(mode, "wake-stamp") == 0) {
        static StressFixture wake_fix;
        if (!stress_init(&wake_fix, true) || !stress_advance(&wake_fix, STRESS_PREROLL_TICKS)) {
            fprintf(stderr, "SDL water check: wake-stamp stress fixture init failed\n");
            goto cleanup;
        }
        BoatWorld sw = stress_world(&wake_fix);
        BoatViewState sv = stress_view(&wake_fix);
        BoatRivals sr = stress_rivals(&wake_fix);
        GpuSdlSceneStats st_w = { 0 };
        bool ok = review_sdl_host_capture_world_image(&host, &sv, &wake_fix.presentations[0], &sw,
                      (BoatCamera) { .distance = 26, .height = 16 }, &sr, NULL, NULL, 0.0f,
                      WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &img_b, &st_w)
            && st_w.wake_pieces > 0 && sdl_all_opaque(&img_b);
        boat_image_free(&img_b);
        if (!ok) {
            fprintf(stderr, "SDL water check: wake-stamp stress check failed\n");
            goto cleanup;
        }
    }
    if (strcmp(mode, "culling") == 0 || strcmp(mode, "detail") == 0) {
        outer.boat.position = (BoatVec2) { 1800, -1150 };
        outer.boat.heading = 0.0f;
        outer.presentation.camera_heading = 0.0f;
        BoatViewState outer_view = boat_session_view(&outer);
        outer_view.time = 12.0;
        GpuSdlSceneStats st_out = { 0 };
        bool ok = review_sdl_host_capture_world_image(&host, &outer_view, &outer.presentation,
                      &outer.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                      WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &img_b, &st_out)
            && st_out.draw_calls > 0 && st_out.water_draw_calls > 0 && st_out.tiles_drawn > 0
            && sdl_all_opaque(&img_b) && !sdl_images_equal(&img_a, &img_b);
        if (ok && strcmp(mode, "culling") == 0 && st_out.tiles_culled == 0) {
            fprintf(stderr, "SDL water check: outer culling reported 0 culled tiles\n");
            ok = false;
        }
        boat_image_free(&img_b);
        if (ok && strcmp(mode, "detail") == 0) {
            uint32_t triangles[2] = { 0 }, far_cells[2] = { 0 };
            // West of the detailed river buildings: some of their cells are far from here.
            outer_view.boat.position = (BoatVec2) { 400, -1150 };
            for (int i = 0; ok && i < 8; ++i) { // Four headings, with distance detail off and on.
                GpuSdlSceneStats st = { 0 };
                gpu_sdl_scene_set_detail_enabled(host.scene, i % 2 != 0);
                outer.presentation.camera_heading = (float)(i / 2) * BOAT_PI / 2;
                ok = review_sdl_host_capture_world_image(&host, &outer_view, &outer.presentation,
                    &outer.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                    WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &img_b, &st);
                triangles[i % 2] += st.triangles;
                far_cells[i % 2] += st.detail_far_cells;
                boat_image_free(&img_b);
            }
            printf("detail triangles off=%u on=%u far_cells off=%u on=%u\n", triangles[0],
                triangles[1], far_cells[0], far_cells[1]);
            ok = ok && far_cells[0] == 0 && far_cells[1] > 0 && triangles[1] < triangles[0];
        }
        if (ok) {
            ok = review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                     &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f,
                     WATERFRONT_DAYLIGHT_DAY, 0.0f, false, true, &img_b, NULL)
                && sdl_images_equal(&img_a, &img_b);
            boat_image_free(&img_b);
        }
        if (!ok) {
            fprintf(stderr, "SDL water check: %s map/culling check failed\n", mode);
            goto cleanup;
        }
    }
    if (strcmp(mode, "presentation") == 0) {
        bool ok = review_sdl_host_resize(&host, 640, 400)
            && review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY,
                0.0f, false, true, &img_b, NULL)
            && img_b.width == 640 && img_b.height == 400 && sdl_all_opaque(&img_b)
            && review_sdl_host_resize(&host, 320, 200);
        boat_image_free(&img_b);
        if (!ok) {
            fprintf(stderr, "SDL water check: 2x presentation resize failed\n");
            goto cleanup;
        }
    }
    if (strcmp(mode, "lifecycle") == 0) {
        review_sdl_host_destroy(&host);
        if (!review_sdl_host_init(&host, &cfg)
            || !review_sdl_host_capture_world_image(&host, &river_view, &river.presentation,
                &river.world, BOAT_CAMERA_DEFAULT, NULL, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY,
                0.0f, false, true, &img_b, NULL)
            || !sdl_images_equal(&img_a, &img_b)) {
            fprintf(stderr, "SDL water check: destroy/reinit lifecycle repeat failed\n");
            goto cleanup;
        }
        boat_image_free(&img_b);
    }

    printf(
        "sdl_water_%s=ok driver=%s device=\"%s\" draws=%u instances=%u shadows=%u water=%u "
        "refl=%u scene_depth=%d wake_rgba16f=%d hist_rgba16f=%d hist_substeps=%u hdr=%d(post=%u) "
        "fallback=%d aa=%d\n",
        mode, info.driver, info.device_name, st_a.draw_calls, st_a.instances,
        st_a.shadow_draw_calls, st_a.water_draw_calls, st_a.reflection_draw_calls,
        st_a.scene_depth_active ? 1 : 0, st_a.wake_stamp_rgba16f ? 1 : 0,
        st_a.water_history_rgba16f ? 1 : 0, st_hist.history_substeps, st_hdr.hdr_active ? 1 : 0,
        st_hdr.post_draw_calls, st_fb.rgba8_hdr_fallback ? 1 : 0, st_aa.aa_active ? 1 : 0);
    result = 0;

cleanup:
    boat_image_free(&img_a);
    boat_image_free(&img_b);
    if (sessions) {
        boat_session_destroy(&outer);
        boat_session_destroy(&river);
        boat_session_destroy(&basin);
    }
    review_sdl_host_destroy(&host);
    test_worlds_close();
    return result;
}

// Continuous route or stress scenario at two ticks per rendered frame, unpaced. Timed work is
// simulation, scene submission and frame completion; route checks and reports are outside it.
static int benchmark(const char *prefix, bool waves, bool aa, const Route *route)
{
    char json_path[4096], csv_path[4096];
    if (snprintf(json_path, sizeof(json_path), "%s.json", prefix) >= (int)sizeof(json_path)
        || snprintf(csv_path, sizeof(csv_path), "%s.csv", prefix) >= (int)sizeof(csv_path))
        return bench_fail("benchmark prefix is too long");
    FILE *json = fopen(json_path, "w");
    FILE *csv = json ? fopen(csv_path, "w") : NULL;
    if (!json || !csv) {
        if (json) {
            fclose(json);
            remove(json_path);
        }
        if (csv)
            fclose(csv);
        return bench_fail("cannot create report (parent directory must exist)");
    }

    bool stress = route == NULL;
    BoatScreenMetrics layout = boat_screen_metrics(review_resolution, 320, 200, 1280, 800);
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig cfg = {
        .title = "Proteus / SDL_GPU benchmark",
        .width = layout.scene_width,
        .height = layout.scene_height,
        .window_width = 960,
        .window_height = 600,
        .hidden = true,
        .present_flip_x = true,
        .with_scene = true,
        .aa = aa,
        .hdr = !aa && review_hdr_on(),
    };

    BoatSession session = { 0 };
    static StressFixture stress_fixture;
    BenchFrame *frames = calloc(BENCH_FRAMES, sizeof(*frames));
    float *scratch = calloc(BENCH_FRAMES, sizeof(*scratch));
    bool has_session = false;
    bool ok = false;
    const char *error = NULL;
    int count = 0;

    if (!frames || !scratch || !review_sdl_host_init(&host, &cfg)) {
        error = host.error[0] ? host.error : "SDL benchmark init failed";
        goto cleanup;
    }

    if (stress) {
        if (!stress_init(&stress_fixture, waves)
            || !stress_advance(&stress_fixture, STRESS_PREROLL_TICKS)) {
            error = "stress fixture failed";
            goto cleanup;
        }
    } else {
        boat_session_init(
            &session, test_world(route->location), waves ? boat_water_gentle() : (BoatWater) { 0 });
        has_session = true;
    }

    const BoatCamera camera = stress
        ? (BoatCamera) { .distance = 26, .height = 16 }
        : (BoatCamera) { .distance = test_location(route->location)->camera_distance,
              .height = test_location(route->location)->camera_height };

    int tick = stress ? (int)stress_fixture.fleet.state.tick : 0;
    size_t destination = 0;
    double previous_start = 0.0;
    bool finished = false;
    for (;;) {
        BenchFrame *frame = &frames[count];
        frame->first_tick = tick;
        double start = review_sdl_host_now_seconds();
        if (stress) {
            if (count > 0 && !stress_advance(&stress_fixture, STRESS_TICKS_PER_FRAME)) {
                error = "stress fixture failed";
                goto cleanup;
            }
            tick = (int)stress_fixture.fleet.state.tick;
            finished = count + 1 >= STRESS_FRAMES;
        } else if (count > 0) {
            do {
                drive(&session, route, &destination);
                ++tick;
                finished = route_finished(&session.boat, route, destination);
            } while (tick % 2 && !finished);
        }
        double simulated = review_sdl_host_now_seconds();
        GpuSdlSceneStats st = { 0 };
        bool drew = gpu_sdl_device_begin_frame(host.device);
        if (drew) {
            if (stress) {
                BoatWorld world = stress_world(&stress_fixture);
                BoatViewState view = stress_view(&stress_fixture);
                BoatRivals rivals = stress_rivals(&stress_fixture);
                drew = review_sdl_host_draw_world(&host, &view, &stress_fixture.presentations[0],
                    &world, camera, &rivals, NULL, NULL, 0.0f, WATERFRONT_DAYLIGHT_DAY, review_hour,
                    review_hour_set, &st);
            } else {
                drew = review_sdl_host_draw_world(&host, SESSION_VIEW(&session),
                    &session.presentation, &session.world, camera, NULL, NULL, NULL, 0.0f,
                    WATERFRONT_DAYLIGHT_DAY, review_hour, review_hour_set, &st);
            }
        }
        double submitted = review_sdl_host_now_seconds();
        if (drew) {
            drew = gpu_sdl_device_end_frame(host.device);
        }
        if (!drew) {
            error = host.error[0] ? host.error : "SDL render failed";
            goto cleanup;
        }
        double presented = review_sdl_host_now_seconds();

        frame->end_tick = tick;
        frame->destination = destination;
        frame->x = stress ? stress_fixture.fleet.state.slots[0].boat.position.x
                          : session.boat.position.x;
        frame->z = stress ? stress_fixture.fleet.state.slots[0].boat.position.y
                          : session.boat.position.y;
        frame->heading
            = stress ? stress_fixture.fleet.state.slots[0].boat.heading : session.boat.heading;
        frame->simulation_ms = (float)((simulated - start) * 1000.0);
        frame->render_ms = (float)((submitted - simulated) * 1000.0);
        frame->present_ms = (float)((presented - submitted) * 1000.0);
        frame->frame_ms = (float)((presented - start) * 1000.0);
        frame->has_interval = count > 0;
        frame->interval_ms = count > 0 ? (float)((start - previous_start) * 1000.0) : 0.0f;
        frame->submissions = st.draw_calls + st.shadow_draw_calls + st.reflection_draw_calls
            + st.water_draw_calls + st.post_draw_calls;
        frame->instances = st.instances;
        frame->triangles = (size_t)st.triangles + (size_t)st.shadow_triangles;
        frame->stamp_pieces = st.wake_pieces;
        frame->stamp_outside = st.wake_outside;
        frame->history_substeps = st.history_substeps;
        previous_start = start;
        ++count;
        if (!stress && !hull_clear(&session.boat, route->location)) {
            error = "route too close to shore";
            goto cleanup;
        }
        if (finished)
            break;
        if (!stress && (tick >= MAX_TICKS || count == BENCH_FRAMES)) {
            error = "route did not finish";
            goto cleanup;
        }
    }

    if (count <= BENCH_WARMUP) {
        error = "route finished during warmup";
        goto cleanup;
    }

    fputs("frame,warmup,first_tick,end_tick,ticks,destination,x,z,heading,simulation_ms,"
          "render_submit_ms,present_ms,frame_ms,frame_interval_ms,gpu_ms,"
          "app_submissions,app_instances,scene_triangles,"
          "wake_stamp_pieces,wake_stamp_outside,water_history_substeps\n",
        csv);
    for (int i = 0; i < count; ++i) {
        const BenchFrame *f = &frames[i];
        char interval[32] = "";
        if (f->has_interval)
            snprintf(interval, sizeof(interval), "%.9g", (double)f->interval_ms);
        fprintf(csv,
            "%d,%d,%d,%d,%d,%zu,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%s,,%u,%u,%zu,%u,%u,%u\n", i,
            i < BENCH_WARMUP, f->first_tick, f->end_tick, f->end_tick - f->first_tick,
            f->destination, (double)f->x, (double)f->z, (double)f->heading,
            (double)f->simulation_ms, (double)f->render_ms, (double)f->present_ms,
            (double)f->frame_ms, interval, f->submissions, f->instances, f->triangles,
            f->stamp_pieces, f->stamp_outside, f->history_substeps);
    }

    GpuSdlDeviceInfo info = gpu_sdl_device_info(host.device);
    char renderer_label[320];
    snprintf(
        renderer_label, sizeof(renderer_label), "SDL_GPU/%s (%s)", info.driver, info.device_name);
    char state[512];
    if (stress)
        format_stress_state(state, sizeof(state), &stress_fixture);
    else
        format_final_state(state, sizeof(state), &session.boat, tick);

    fprintf(json,
        "{\n  \"schema_revision\":8,\"tool\":\"boat_water_review\",\"mode\":\"benchmark\",\n"
        "  \"scenario\":\"%s\",\"route\":\"%s\",\"physics_revision\":%d,\n"
        "  \"build\":\"%s\",\"platform\":\"%s\",\n  \"gl_renderer\":",
        stress ? "stress-basin" : route->name, stress ? "stress-basin" : route->name,
        BOAT_PHYSICS_REVISION, BOAT_BENCH_BUILD, BOAT_BENCH_PLATFORM);
    json_string(json, renderer_label);
    fputs(",\"sdl_driver\":", json);
    json_string(json, info.driver);
    fputs(",\"sdl_device\":", json);
    json_string(json, info.device_name);
    fprintf(json,
        ",\n  \"renderer\":\"sdl\",\"aa\":\"%s\",\"preset\":\"%s\",\"window\":\"hidden\","
        "\"pacing\":\"unpaced\",\"resolution\":\"%s\",\"hdr\":%s,\n"
        "  \"frames\":%d,\"warmup_frames\":%d,\"measured_frames\":%d,\"total_ticks\":%d,"
        "\"warmup_end_tick\":%d,\"tick_hz\":120,\"ticks_per_frame\":2,"
        "\"internal_resolution\":[%d,%d],\n"
        "  "
        "\"run_completed\":true,\"route_completed\":%s,\"destination\":%zu,\"final_state\":\"%s\","
        "\n",
        aa ? "4x4" : "off", waves ? "waves" : "flat", boat_resolution_name(review_resolution),
        gpu_sdl_scene_hdr_active(host.scene) ? "true" : "false", count, BENCH_WARMUP,
        count - BENCH_WARMUP, tick, frames[BENCH_WARMUP - 1].end_tick, aa ? 1280 : cfg.width,
        aa ? 800 : cfg.height, stress ? "false" : "true", destination, state);
    json_stats(json, "simulation_ms", frames, count, scratch, bench_simulation);
    json_stats(json, "render_submit_ms", frames, count, scratch, bench_render);
    json_stats(json, "present_ms", frames, count, scratch, bench_present);
    json_stats(json, "frame_ms", frames, count, scratch, bench_frame);
    json_stats(json, "frame_interval_ms", frames, count, scratch, bench_interval);
    fputs("  \"gpu_ms\":null,\n", json); // The SDL renderer has no GPU timer.
    json_stats(json, "app_submissions", frames, count, scratch, bench_submissions);
    json_stats(json, "app_instances", frames, count, scratch, bench_instances);
    json_stats(json, "scene_triangles", frames, count, scratch, bench_triangles);
    json_stats(json, "wake_stamp_pieces", frames, count, scratch, bench_stamp_pieces);
    json_stats(json, "wake_stamp_outside", frames, count, scratch, bench_stamp_outside);
    json_stats(json, "water_history_substeps", frames, count, scratch, bench_history_substeps);
    fputs("  \"gpu_timer\":null\n}\n", json);

    int measured = count - BENCH_WARMUP;
    for (int i = 0; i < measured; ++i)
        scratch[i] = frames[BENCH_WARMUP + i].frame_ms;
    BoatMetricStats frame_stats = boat_metric_stats_sort(scratch, measured);
    printf("sdl_benchmark scenario=%s driver=%s aa=%s preset=%s frames=%d measured=%d "
           "frame_ms_p50=%.3f frame_ms_p95=%.3f frame_ms_max=%.3f\n",
        stress ? "stress-basin" : route->name, info.driver, aa ? "4x4" : "off",
        waves ? "waves" : "flat", count, measured, (double)frame_stats.p50, (double)frame_stats.p95,
        (double)frame_stats.maximum);
    printf("final_state %s\n", state);
    ok = !ferror(csv) && !ferror(json);

cleanup:
    free(frames);
    free(scratch);
    if (has_session)
        boat_session_destroy(&session);
    review_sdl_host_destroy(&host);
    test_worlds_close();
    if (fclose(json) || fclose(csv))
        ok = false;
    if (!ok) {
        remove(json_path);
        remove(csv_path);
    }
    return ok ? 0 : bench_fail(error ? error : "SDL benchmark failed");
}

int main(int argc, char **argv)
{
    test_scenery_load();
    const char *bench = NULL, *aa_name = NULL, *scenario = NULL, *qualify = NULL;
    bool lighting_samples_set = false;
    bool waves = false, check = false;
    const char *check_mode = NULL;
    bool stress_state_only = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--benchmark") == 0 && i + 1 < argc)
            bench = argv[++i];
        else if (strcmp(argv[i], "--scenario") == 0 && i + 1 < argc)
            scenario = argv[++i];
        else if (strcmp(argv[i], "--stress-state") == 0)
            stress_state_only = true;
        else if (strcmp(argv[i], "--lighting-qualify") == 0 && i + 1 < argc)
            qualify = argv[++i];
        else if (strcmp(argv[i], "--lighting-samples") == 0 && i + 1 < argc) {
            char *end = NULL;
            long value = strtol(argv[++i], &end, 10);
            if (!*argv[i] || *end || value < QUALIFY_MIN_SAMPLES || value > QUALIFY_MAX_SAMPLES) {
                fprintf(stderr, "--lighting-samples takes %d..%d.\n", QUALIFY_MIN_SAMPLES,
                    QUALIFY_MAX_SAMPLES);
                return 2;
            }
            qualify_samples = (int)value;
            lighting_samples_set = true;
        } else if (strcmp(argv[i], "--aa") == 0 && i + 1 < argc)
            aa_name = argv[++i];
        else if (strcmp(argv[i], "--waves") == 0)
            waves = true;
        else if (strcmp(argv[i], "--check") == 0)
            check = true;
        else if (strncmp(argv[i], "--check-", 8) == 0) {
            for (size_t m = 0; m < sizeof(check_modes) / sizeof(*check_modes); ++m)
                if (strcmp(argv[i] + 8, check_modes[m]) == 0)
                    check_mode = check_modes[m];
            if (!check_mode) {
                fprintf(stderr, "Unknown check: %s\n", argv[i]);
                return 2;
            }
        } else if (strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            if (!boat_resolution_parse(argv[++i], &review_resolution)) {
                fprintf(stderr, "--resolution takes low, 2x or high.\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--hdr") == 0 && i + 1 < argc) {
            const char *value = argv[++i];
            if (strcmp(value, "on") && strcmp(value, "off")) {
                fprintf(stderr, "--hdr takes on or off.\n");
                return 2;
            }
            review_hdr = strcmp(value, "on") == 0;
        } else if (strcmp(argv[i], "--lighting-hour") == 0 && i + 1 < argc) {
            if (!waterfront_hour_parse(argv[++i], &review_hour)) {
                fprintf(stderr, "--lighting-hour takes a finite hour (wrapped into 0..24).\n");
                return 2;
            }
            review_hour_set = true;
        } else {
            puts("Usage: boat_water_review --check [--waves] [--scenario river|outer]\n"
                 "       boat_water_review --stress-state\n"
                 "       boat_water_review --check-light-clusters | --check-water-history\n"
                 "                         | --check-scene-depth | --check-wake-stamp\n"
                 "                         | --check-culling | --check-detail\n"
                 "                         | --check-presentation | --check-lifecycle\n"
                 "       boat_water_review --benchmark PREFIX --aa off|4x4\n"
                 "                         [--resolution low|2x|high] [--hdr on|off]\n"
                 "                         [--lighting-hour H]\n"
                 "                         [--scenario river|outer|stress] [--waves]\n"
                 "       boat_water_review --lighting-qualify PREFIX [--waves]\n"
                 "                         [--lighting-samples 25..3601] [--lighting-hour H]\n"
                 "                         [--scenario river|outer|stress]\n");
            puts("--scenario river: river route; outer: outer-harbour route; stress: four basin\n"
                 "  boats with saturated boat and traffic wake pools (deterministic pre-roll).\n"
                 "--check-CASE and --benchmark draw with the game's GPU renderer in a hidden\n"
                 "  window; --lighting-qualify draws with the CPU renderer.\n"
                 "--stress-state prints the stress fixture's final physical state without a\n"
                 "  window; --benchmark --scenario stress must report the same state.\n"
                 "Benchmark writes PREFIX.json and PREFIX.csv: two ticks per frame, 120 warmup.\n"
                 "Map data (c) OpenStreetMap contributors, ODbL 1.0.");
            return strcmp(argv[i], "--help") == 0 ? 0 : 2;
        }
    }
    if (stress_state_only)
        return argc > 2 ? 2 : stress_state();
    bool route_check = check && !bench && !aa_name && scenario
        && (strcmp(scenario, "river") == 0 || strcmp(scenario, "outer") == 0);
    if (!qualify && (bench || aa_name || (scenario && !route_check))) {
        const char *problem = !bench
            ? "--aa and --scenario require --benchmark (--check: river or outer)"
            : !aa_name                                         ? "--benchmark requires --aa off|4x4"
            : strcmp(aa_name, "off") && strcmp(aa_name, "4x4") ? "--aa must be off or 4x4"
            : scenario && strcmp(scenario, "river") && strcmp(scenario, "outer")
                && strcmp(scenario, "stress")
            ? "--scenario must be river, outer or stress"
            : check || check_mode ? "--benchmark excludes --check and --check-CASE"
            : !*bench || strlen(bench) > 4000 || bench[strlen(bench) - 1] == '/'
            ? "--benchmark needs a file prefix of 1..4000 bytes"
            : (review_resolution != BOAT_RESOLUTION_LOW || review_hdr_on())
                && strcmp(aa_name, "off")
            ? "2x, high and HDR need --aa off"
            : NULL;
        if (problem) {
            fprintf(stderr, "boat_water_review: %s\n", problem);
            return 2;
        }
    }
    if (qualify) {
        const char *problem
            = !*qualify || strlen(qualify) > 4000 || qualify[strlen(qualify) - 1] == '/'
            ? "--lighting-qualify needs a file prefix of 1..4000 bytes"
            : bench || check || check_mode || aa_name
            ? "--lighting-qualify excludes benchmark and check modes"
            : scenario && strcmp(scenario, "river") && strcmp(scenario, "outer")
                && strcmp(scenario, "stress")
            ? "--scenario must be river, outer or stress"
            : NULL;
        if (problem) {
            fprintf(stderr, "boat_water_review: %s\n", problem);
            return 2;
        }
    } else if (lighting_samples_set) {
        fprintf(stderr, "boat_water_review: --lighting-samples requires --lighting-qualify.\n");
        return 2;
    }
    if ((review_resolution != BOAT_RESOLUTION_LOW || review_hdr >= 0) && !bench) {
        fprintf(stderr, "--resolution and --hdr apply to --benchmark.\n");
        return 2;
    }
    if (check_mode)
        return check || scenario || waves ? 2 : check_water(check_mode);
    if (!check && !bench && !qualify)
        return 2;
    // These samples distinguish navigable space under the deck from solid legs.
    if (!test_river_water((BoatVec2) { 454, -678 }, 8)
        || !test_river_water((BoatVec2) { 1100, -950 }, 8)
        || test_river_water((BoatVec2) { 517.2f, -536.8f }, 0)
        || test_river_water((BoatVec2) { 486.7f, -527.6f }, 0)
        || test_river_water((BoatVec2) { 381.5f, -949.2f }, 0)
        || test_river_water((BoatVec2) { 349.1f, -938.7f }, 0)
        || test_river_water((BoatVec2) { 2000, -950 }, 0)) {
        fprintf(stderr, "River support/water/crop checks failed.\n");
        return 1;
    }
    if (bench) {
        const Route *bench_route = !scenario || strcmp(scenario, "river") == 0 ? &river_route
            : strcmp(scenario, "outer") == 0                                   ? &outer_route
                                                                               : NULL;
        return benchmark(bench, waves, strcmp(aa_name, "4x4") == 0, bench_route);
    }
    if (qualify)
        return lighting_qualify(qualify, waves, qualify_samples,
            !scenario || strcmp(scenario, "river") == 0 ? &river_route
                : strcmp(scenario, "outer") == 0        ? &outer_route
                                                        : NULL);
    // Display-free route verification (--check).
    const Route *route = scenario && strcmp(scenario, "outer") == 0 ? &outer_route : &river_route;
    BoatSession session;
    boat_session_init(
        &session, test_world(route->location), waves ? boat_water_gentle() : (BoatWater) { 0 });
    const BoatWorld *world = &session.world;
    Boat *boat = &session.boat;
    BoatWater water = world->water;
    const BoatWave components[]
        = { { water.amplitude, water.wavelength, water.angular_speed, water.direction },
              water.crossing[0], water.crossing[1] };
    printf("preset=%s\n", waves ? "waves" : "flat");
    for (int i = 0; i < 3; ++i)
        printf("wave[%d] amplitude=%.6f wavelength=%.6f angular_speed=%.6f direction=%.6f,%.6f\n",
            i, components[i].amplitude, components[i].wavelength, components[i].angular_speed,
            components[i].direction.x, components[i].direction.y);
    size_t destination = 0, captured_destination = 0;
    int ticks = 0;
    int result = 1;
    for (ticks = 0; ticks <= MAX_TICKS; ++ticks) {
        if (!hull_clear(boat, route->location)) {
            fprintf(stderr, "Route too close to shore at tick %d: %.3f %.3f\n", ticks,
                boat->position.x, boat->position.y);
            goto cleanup;
        }
        bool arrival = destination != captured_destination;
        bool finished = route_finished(boat, route, destination);
        const char *name = ticks == 0 ? "dock"
            : finished                ? route->stops[route->count - 1].name
            : arrival                 ? route->stops[destination - 1].name
                                      : NULL;
        if (name) {
            printf("%s tick=%d time=%.3f x=%.3f z=%.3f heading=%.3f\n", name, ticks,
                ticks * (double)BOAT_STEP, boat->position.x, boat->position.y, boat->heading);
            captured_destination = destination;
        }
        if (finished)
            break;
        drive(&session, route, &destination);
    }
    if (ticks > MAX_TICKS) {
        fprintf(stderr, "Route did not finish; destination=%zu position=%.3f %.3f\n", destination,
            boat->position.x, boat->position.y);
        goto cleanup;
    }
    char state[512];
    format_final_state(state, sizeof(state), boat, ticks);
    printf("final_state %s\n", state);
    result = 0;
cleanup:
    boat_session_destroy(&session);
    test_worlds_close();
    return result;
}
