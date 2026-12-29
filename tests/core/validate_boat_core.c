/* S4 basin slice: the boating core library alone. Links only proteus_boat_core, so it cannot
 * draw, open a window or audio, or reach session/replay persistence; it steps boats through
 * boat_step and the course sweep exactly as BoatSession orders them (validate_boat_world checks
 * that order against the session). */
#include "core/boat.h"
#include "core/boat_course.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/waterfront_city.h"
#include "core/waterfront_harbor.h"
#include "support/boat_fixtures.h"
#include "support/boat_test_world.h"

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

enum { TICKS = 2400, WORLDS = 3 };

// Physical state only: what a headless server would own per boat and world.
typedef struct {
    BoatWorld world;
    Boat boat;
    uint64_t tick;
    BoatCourse course;
} CoreRun;

static void core_step(CoreRun *run, float wheel_change, float throttle_change)
{
    BoatVec2 previous = run->boat.position;
    ++run->tick;
    boat_step(&run->boat, &run->world, boat_tick_seconds(run->tick),
        (BoatInput) { .steering_rate = wheel_change, .throttle_rate = throttle_change });
    boat_course_step(&run->course, previous, run->boat.position, BOAT_TICK_SECONDS);
}

// Powered loop through the boat's own wake; the same inputs for every world.
static void drive(CoreRun *run, int tick)
{
    float throttle = tick < 1440 ? 1 : 0;
    float wheel = tick >= 420 && tick < 1440 ? 1 : 0;
    core_step(run, boat_clamp((wheel - run->boat.wheel) / BOAT_STEP, -1, 1),
        boat_clamp(
            (throttle - run->boat.throttle) / (BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP), -1, 1));
}

static void start(CoreRun *run, int index)
{
    const BoatWorldDefinition *basin = boat_location(BOAT_LOCATION_BASIN);
    const BoatWorldDefinition *definition = index == 2 ? test_location(TEST_RIVER) : basin;
    BoatWater water = { .player_wake_enabled = true };
    if (index == 1) {
        water = boat_world_test_water(basin, true, true, false);
        water.player_wake_enabled = true;
    } else if (index == 2) {
        water = boat_water_gentle();
    }
    *run = (CoreRun) { 0 };
    boat_world_init(&run->world, test_world(definition->id), water);
    boat_reset_location(&run->boat, definition);
}

static bool same(const CoreRun *a, const CoreRun *b)
{
    return a->tick == b->tick && a->world.definition == b->world.definition
        && memcmp(&a->boat, &b->boat, sizeof(a->boat)) == 0
        && memcmp(&a->world.water, &b->world.water, sizeof(a->world.water)) == 0
        && memcmp(&a->course, &b->course, sizeof(a->course)) == 0;
}

// Solo references, then the same worlds stepped interleaved in one process.
static int interleaved(void)
{
    static CoreRun solo[WORLDS], live[WORLDS];
    for (int i = 0; i < WORLDS; ++i) {
        start(&solo[i], i);
        for (int tick = 0; tick < TICKS; ++tick)
            drive(&solo[i], tick);
        start(&live[i], i);
    }
    for (int tick = 0; tick < TICKS; ++tick)
        for (int i = WORLDS - 1; i >= 0; --i)
            drive(&live[i], tick);
    for (int i = 0; i < WORLDS; ++i)
        CHECK(same(&solo[i], &live[i]));
    CHECK(live[0].world.water.player_wake_count > 0 && live[1].world.water.player_wake_count > 0);
    CHECK(boat_vec2_dist(live[0].boat.position, live[1].boat.position) > 1);
    CHECK(live[2].world.definition->mapped && !live[0].world.definition->mapped);
    printf(
        "interleaved=ok worlds=basin-calm-d3,basin-waves-current-d3,river-waves ticks=%d\n", TICKS);
    return 0;
}

// Swept gate crossings at known fractions, in order, ending in a finish.
static int course(void)
{
    BoatCourse course = { .definition = &boat_fixture_course_default };
    BoatVec2 start = boat_fixture_course_default.start;
    boat_course_step(&course, start, (BoatVec2) { 0, 30 }, 1);
    CHECK(course.next_gate == 0 && course.crossing[0] == -1);
    course.enabled = true;
    boat_course_step(&course, (BoatVec2) { 13, 40 }, (BoatVec2) { 13, 30 }, 1);
    CHECK(course.next_gate == 0 && course.elapsed == 0); // Outside the first gate's half-width.
    boat_course_step(&course, start, (BoatVec2) { 0, 30 }, 1);
    CHECK(course.next_gate == 1 && course.crossing[0] == .75 && course.splits[0] == 0);
    CHECK(course.elapsed == .25);
    BoatVec2 previous = { 0, 30 };
    for (int gate = 1; gate < BOAT_COURSE_GATES; ++gate) {
        BoatVec2 centre = boat_fixture_course_gates[gate].centre;
        BoatVec2 before = { centre.x, centre.y + 1 }, after = { centre.x, centre.y - 1 };
        boat_course_step(&course, previous, before, 1);
        boat_course_step(&course, before, after, 1);
        CHECK(course.next_gate == gate + 1 && course.crossing[gate] == .5);
        CHECK(course.splits[gate] > course.splits[gate - 1]);
        previous = after;
    }
    CHECK(course.elapsed == course.splits[BOAT_COURSE_GATES - 1]);
    double finished = course.elapsed;
    boat_course_step(&course, previous, (BoatVec2) { 0, -80 }, 1);
    CHECK(course.elapsed == finished && course.crossing[0] == -1);
    printf("course=ok elapsed=%.2f\n", finished);
    return 0;
}

// The borrowed query is the same function; flat water is level and still.
static int water(void)
{
    BoatWater waves = boat_world_test_water(boat_location(BOAT_LOCATION_BASIN), true, true, true);
    BoatWater flat = { 0 };
    for (int i = 0; i < 64; ++i) {
        BoatVec2 p = { -60 + 1.9f * i, 40 - 1.3f * i };
        double time = .37 * i;
        BoatWaterSample a = boat_water_query(waves, p, time);
        BoatWaterSample b = boat_water_query_borrowed(&waves, p, time);
        CHECK(memcmp(&a, &b, sizeof(a)) == 0);
        BoatWaterSample still = boat_water_query(flat, p, time);
        CHECK(still.height == 0 && boat_vec3_equals(still.normal, (BoatVec3) { 0, 1, 0 }));
    }
    CHECK(boat_water_displaced(waves) && !boat_water_displaced(flat));
    // Deep-water dispersion, with the short components close to the dominant bearing.
    BoatWater swell = { .swell_scale = 1.25f };
    float start[4 * BOAT_SWELL_COUNT], later[4 * BOAT_SWELL_COUNT];
    boat_water_swell_uniforms(swell.swell_scale, 0, start);
    boat_water_swell_uniforms(swell.swell_scale, .5, later);
    float longest = 0, shortest = 100;
    for (int i = 0; i < BOAT_SWELL_COUNT * 4; i += 4) {
        float k = hypotf(start[i], start[i + 1]);
        float omega = 2 * (later[i + 3] - start[i + 3]);
        CHECK(k > 0 && start[i + 2] > 0 && fabsf(omega * omega - 9.81f * k) < .0001f);
        float alignment
            = (start[0] * start[i] + start[1] * start[i + 1]) / (hypotf(start[0], start[1]) * k);
        CHECK(alignment > .97f);
        longest = fmaxf(longest, 2 * BOAT_PI / k);
        shortest = fminf(shortest, 2 * BOAT_PI / k);
    }
    CHECK(shortest < 6 && longest > 50);
    // Check the derivatives that drive buoyancy, including the sharper crest term.
    for (int i = 0; i < 32; ++i) {
        BoatVec2 p = { 2.5f * i, -i * .5f };
        double t = i * .79;
        float d = .005f;
        BoatWaterSample q = boat_water_query(swell, p, t);
        float vy
            = (boat_water_query(swell, p, t + d).height - boat_water_query(swell, p, t - d).height)
            / (2 * d);
        CHECK(fabsf(q.velocity.y - vy) < .001f);
        float dx = (boat_water_query(swell, (BoatVec2) { p.x + d, p.y }, t).height
                       - boat_water_query(swell, (BoatVec2) { p.x - d, p.y }, t).height)
            / (2 * d);
        CHECK(fabsf(q.normal.x / q.normal.y + dx) < .001f);
    }
    // Coastal shoreline wake taper: zero at the bank (advance == 5 m), full strength offshore
    // (advance <= 3.75 m) even in sheltered water (gain == 0), with matching derivatives.
    uint16_t coast_nodes[16 * 16];
    for (int z = 0; z < 16; ++z)
        for (int x = 0; x < 16; ++x) {
            int adv = x <= 6 ? 255 : x >= 10 ? 0 : 255 - (x - 6) * 32;
            coast_nodes[z * 16 + x]
                = (uint16_t)(adv << 8); // Zero swell gain everywhere (sheltered).
        }
    BoatCoast coast = { { -32, -32 }, 16, 16, coast_nodes, NULL };
    BoatWater coastal_wake = { .wake_amplitude = .6f, .coast = &coast };
    BoatWater open_wake = { .wake_amplitude = .6f };
    // Sim X = 12 (render X = -12, cell x = 5, advance = 5 m): open wake is active, coastal is zero.
    BoatWaterSample shore_open = boat_water_query(open_wake, (BoatVec2) { 12, 0 }, 12.0);
    BoatWaterSample shore_w = boat_water_query(coastal_wake, (BoatVec2) { 12, 0 }, 12.0);
    CHECK(fabsf(shore_open.height) > .1f && shore_w.height == 0 && shore_w.velocity.y == 0
        && boat_vec3_equals(shore_w.normal, (BoatVec3) { 0, 1, 0 }));
    // Sim X = -12 (render X = 12, cell x = 11, advance = 0 m, gain = 0): full wake in sheltered
    // bay.
    BoatWaterSample open_ref = boat_water_query(open_wake, (BoatVec2) { -12, 0 }, 6.0);
    BoatWaterSample bay_w = boat_water_query(coastal_wake, (BoatVec2) { -12, 0 }, 6.0);
    CHECK(fabsf(open_ref.height) > .1f && fabsf(bay_w.height - open_ref.height) < 1e-6f);
    // Sim X = 3 (render X = -3, cell x = 7.25, inside the taper band): check analytic derivatives.
    BoatVec2 tp = { 3, 0 };
    double tt = 9.75;
    float dd = .005f;
    BoatWaterSample tq = boat_water_query(coastal_wake, tp, tt);
    BoatWaterSample topen = boat_water_query(open_wake, tp, tt);
    float tdx = (boat_water_query(coastal_wake, (BoatVec2) { tp.x + dd, tp.y }, tt).height
                    - boat_water_query(coastal_wake, (BoatVec2) { tp.x - dd, tp.y }, tt).height)
        / (2 * dd);
    float tdz = (boat_water_query(coastal_wake, (BoatVec2) { tp.x, tp.y + dd }, tt).height
                    - boat_water_query(coastal_wake, (BoatVec2) { tp.x, tp.y - dd }, tt).height)
        / (2 * dd);
    float tvy = (boat_water_query(coastal_wake, tp, tt + dd).height
                    - boat_water_query(coastal_wake, tp, tt - dd).height)
        / (2 * dd);
    CHECK(fabsf(tq.height) > .01f && fabsf(tq.height) < fabsf(topen.height)
        && fabsf(tq.normal.x / tq.normal.y + tdx) < .002f
        && fabsf(tq.normal.z / tq.normal.y + tdz) < .002f && fabsf(tq.velocity.y - tvy) < .002f);
    // Coastal breaking/surf foam reacts to exposure while leaving sheltered banks calm and
    // preserving exact zero height at the shoreline.
    uint8_t exp_high[16 * 16], exp_zero[16 * 16];
    for (int i = 0; i < 16 * 16; ++i) {
        exp_high[i] = 255;
        exp_zero[i] = 0;
    }
    BoatCoast exposed_coast = { { -32, -32 }, 16, 16, coast_nodes, exp_high };
    BoatCoast sheltered_coast = { { -32, -32 }, 16, 16, coast_nodes, exp_zero };
    BoatWater swell_exposed = { .swell_scale = 1.f, .coast = &exposed_coast };
    BoatWater swell_sheltered = { .swell_scale = 1.f, .coast = &sheltered_coast };
    float peak_exposed = 0, peak_sheltered = 0;
    for (int step = 0; step < 32; ++step) {
        double t = step * .25;
        BoatWaterSample se = boat_water_query(swell_exposed, (BoatVec2) { 12, 0 }, t);
        BoatWaterSample ss = boat_water_query(swell_sheltered, (BoatVec2) { 12, 0 }, t);
        CHECK(se.height == 0 && ss.height == 0 && boat_vec3_equals(se.normal, ss.normal));
        peak_exposed = fmaxf(peak_exposed, se.crest_foam);
        peak_sheltered = fmaxf(peak_sheltered, ss.crest_foam);
    }
    CHECK(peak_exposed > .5f && peak_sheltered == 0);
    // Coastal reflected swell: zero in open water (advance == 0), zero at shore (gain == 0),
    // zero in sheltered lees (gain <= 0.20), active in exposed shoaling zones, with exact
    // analytic spatial and time derivatives across both envelope ramps.
    uint16_t refl_nodes[16 * 16];
    for (int z = 0; z < 16; ++z)
        for (int x = 0; x < 16; ++x) {
            int g = x <= 2 ? 0
                : x <= 5   ? 46 // gain ~ 0.18 (sheltered lee)
                : x <= 11  ? 46 + (x - 5) * 34 // ramps through 0.20..0.68..0.98
                           : 255;
            int a = x <= 3 ? 255
                : x <= 6   ? 128 // advance ~ 2.5 m
                : x <= 11  ? 128 - (x - 6) * 25 // ramps down through 2.5..0 m
                           : 0;
            refl_nodes[z * 16 + x] = (uint16_t)((g > 255 ? 255 : g) | ((a < 0 ? 0 : a) << 8));
        }
    BoatCoast refl_coast = { { -32, -32 }, 16, 16, refl_nodes, NULL };
    BoatWater swell_open = { .swell_scale = 1.f };
    BoatWater swell_refl = { .swell_scale = 1.f, .coast = &refl_coast };
    // Open water (render X = 20 -> cell x = 13: gain = 1, advance = 0): matches uncoasted swell.
    for (int step = 0; step < 8; ++step) {
        double t = 1.2 + step * .6;
        BoatWaterSample o = boat_water_query(swell_open, (BoatVec2) { -20, 4 }, t);
        BoatWaterSample c = boat_water_query(swell_refl, (BoatVec2) { -20, 4 }, t);
        CHECK(fabsf(o.height - c.height) < 1e-6f && fabsf(o.velocity.y - c.velocity.y) < 1e-6f
            && boat_vec3_equals(o.normal, c.normal));
    }
    // Shore edge (render X = -28 -> cell x = 1: gain = 0, advance = 5): strictly flat y = 0.
    for (int step = 0; step < 8; ++step) {
        BoatWaterSample sh = boat_water_query(swell_refl, (BoatVec2) { 28, 4 }, 1.2 + step * .6);
        CHECK(sh.height == 0 && sh.velocity.y == 0
            && boat_vec3_equals(sh.normal, (BoatVec3) { 0, 1, 0 }));
    }
    // Sheltered lee (render X = -16 -> cell x = 4: uniform gain = 46/255 ~ 0.18, adv = 128*5/255):
    // reflection is strictly off, so height equals gain * phase-warped incident swell.
    BoatVec2 wind_dir = boat_vec2_norm((BoatVec2) { -start[0], start[1] });
    float lee_gain = 46.f / 255.f, lee_adv = 128.f * 5.f / 255.f;
    for (int step = 0; step < 8; ++step) {
        double t = 1.2 + step * .6;
        BoatVec2 p = { 16, 4 };
        BoatWaterSample lee = boat_water_query(swell_refl, p, t);
        BoatWaterSample inc
            = boat_water_query(swell_open, boat_vec2_add(p, boat_vec2_scale(wind_dir, lee_adv)), t);
        CHECK(fabsf(lee.height - lee_gain * inc.height) < 1e-5f);
    }
    // Exposed shoaling band (render X = 0 -> cell x = 8, where gain ~ 0.58 and advance ~ 1.53 m
    // both vary across the cell): reflection adds measurable rebound and derivatives match FD.
    float max_refl_diff = 0;
    for (int step = 0; step < 16; ++step) {
        double t = .5 + step * .45;
        BoatVec2 p = { -1.5f, 3.25f }; // Render X = 1.5 -> cell x = 8.375 (interior of cell 8).
        BoatCoastSample cs = boat_coast_sample(&refl_coast, p);
        BoatWaterSample q = boat_water_query(swell_refl, p, t);
        BoatWaterSample inc = boat_water_query(
            swell_open, boat_vec2_add(p, boat_vec2_scale(wind_dir, cs.advance)), t);
        max_refl_diff = fmaxf(max_refl_diff, fabsf(q.height - cs.gain * inc.height));
        float rdx = (boat_water_query(swell_refl, (BoatVec2) { p.x + dd, p.y }, t).height
                        - boat_water_query(swell_refl, (BoatVec2) { p.x - dd, p.y }, t).height)
            / (2 * dd);
        float rdz = (boat_water_query(swell_refl, (BoatVec2) { p.x, p.y + dd }, t).height
                        - boat_water_query(swell_refl, (BoatVec2) { p.x, p.y - dd }, t).height)
            / (2 * dd);
        float rvy = (boat_water_query(swell_refl, p, t + dd).height
                        - boat_water_query(swell_refl, p, t - dd).height)
            / (2 * dd);
        CHECK(fabsf(q.normal.x / q.normal.y + rdx) < .002f
            && fabsf(q.normal.z / q.normal.y + rdz) < .002f && fabsf(q.velocity.y - rvy) < .002f);
    }
    CHECK(max_refl_diff > .12f);
    // Paired coastal field crossfade: exact node parity with BoatCoastWindow and analytic
    // spatial gradients, plus staggered swell wind shift with zero phase whipping at 5.5 km.
    uint16_t nodes_b[16 * 16];
    uint8_t exp_b[16 * 16];
    for (int z = 0; z < 16; ++z)
        for (int x = 0; x < 16; ++x) {
            int g = 255 - x * 14;
            int a = z * 16;
            nodes_b[z * 16 + x] = (uint16_t)((g < 0 ? 0 : g) | ((a > 255 ? 255 : a) << 8));
            exp_b[z * 16 + x] = (uint8_t)(255 - z * 15);
        }
    BoatCoast coast_a = { { -32, -32 }, 16, 16, refl_nodes, exp_high };
    BoatCoast coast_b = { { -32, -32 }, 16, 16, nodes_b, exp_b };
    const float blends[] = { 0.f, .37f, .73f, 1.f };
    for (unsigned bi = 0; bi < 4; ++bi) {
        float bl = blends[bi];
        BoatCoastWindow win;
        boat_coast_window_blend(&win, &coast_a, &coast_b, bl, (BoatVec2) { 0, 0 });
        BoatVec2 p = { -1.5f, 3.25f }; // Render X = 1.5, Z = 3.25 (inside one 4 m cell).
        BoatCoastSample sb = boat_coast_sample_blend(&coast_a, &coast_b, bl, p);
        float gx = (-p.x - win.rect[0]) * win.rect[2], gz = (p.y - win.rect[1]) * win.rect[2];
        int ci = (int)floorf(gx), cj = (int)floorf(gz);
        float fx = gx - ci, fz = gz - cj;
        uint16_t wn[4];
        for (int dj = 0; dj < 2; ++dj)
            for (int di = 0; di < 2; ++di) {
                unsigned idx = (unsigned)((cj + dj) * 48 + (ci + di));
                uint32_t pair = win.nodes[idx / 2];
                wn[dj * 2 + di] = (uint16_t)(pair >> (16u * (idx % 2u)));
            }
        float wg = boat_lerp(boat_lerp((wn[0] & 255) / 255.f, (wn[1] & 255) / 255.f, fx),
            boat_lerp((wn[2] & 255) / 255.f, (wn[3] & 255) / 255.f, fx), fz);
        float wa = boat_lerp(boat_lerp((wn[0] >> 8) * 5.f / 255.f, (wn[1] >> 8) * 5.f / 255.f, fx),
            boat_lerp((wn[2] >> 8) * 5.f / 255.f, (wn[3] >> 8) * 5.f / 255.f, fx), fz);
        CHECK(fabsf(sb.gain - wg) < 1e-6f && fabsf(sb.advance - wa) < 1e-6f);
        float sdx
            = (boat_coast_sample_blend(&coast_a, &coast_b, bl, (BoatVec2) { p.x + dd, p.y }).gain
                  - boat_coast_sample_blend(&coast_a, &coast_b, bl, (BoatVec2) { p.x - dd, p.y })
                      .gain)
            / (2 * dd);
        float sdz
            = (boat_coast_sample_blend(&coast_a, &coast_b, bl, (BoatVec2) { p.x, p.y + dd }).gain
                  - boat_coast_sample_blend(&coast_a, &coast_b, bl, (BoatVec2) { p.x, p.y - dd })
                      .gain)
            / (2 * dd);
        CHECK(fabsf(sb.gain_gradient.x - sdx) < 1e-4f && fabsf(sb.gain_gradient.y - sdz) < 1e-4f);
        if (bl == 0.f)
            CHECK(fabsf(sb.exposure - 1.f) < 1e-5f);
        else if (bl == 1.f)
            CHECK(sb.exposure < .8f);
    }
    // Rotated steady wind and staggered crossfade across zero-amplitude component flip.
    BoatWater shifted = { .swell_scale = 1.f };
    boat_water_set_swell_wind(&shifted, (BoatVec2) { -1, 0 });
    float rot_params[4 * BOAT_SWELL_COUNT];
    boat_water_swell_water_uniforms(&shifted, 1.5, rot_params);
    for (int i = 0; i < BOAT_SWELL_COUNT * 4; i += 4) {
        float k = hypotf(rot_params[i], rot_params[i + 1]);
        // Render direction for sim (-1, 0) is (+1, 0).
        CHECK(k > 0 && rot_params[i] / k > .97f);
    }
    // Static mid-shift right at waveParameters[0].z == 0 (shift = 0.60) and at 0.37:
    // continuous height across the flip, healthy crossing sea energy, and exact FD derivatives.
    BoatWater cross = { .swell_scale = 1.f, .coast = &coast_a, .coast_next = &coast_b };
    boat_water_set_swell_wind_shift(
        &cross, (BoatVec2) { .27f, -.32f }, (BoatVec2) { -.27f, .32f }, 0, 0, .60f);
    cross.coast_blend = .60f;
    boat_water_swell_water_uniforms(&cross, 4.25, rot_params);
    CHECK(rot_params[2] == 0.f && rot_params[4 + 2] > .5f);
    BoatVec2 far_p = { 5170, -1850 };
    BoatWater cross_minus = cross, cross_plus = cross;
    cross_minus.coast = cross_plus.coast = cross_minus.coast_next = cross_plus.coast_next = NULL;
    cross_minus.swell_wind.shift = .59999f;
    cross_plus.swell_wind.shift = .60001f;
    CHECK(fabsf(boat_water_query(cross_minus, far_p, 4.25).height
              - boat_water_query(cross_plus, far_p, 4.25).height)
        < 1e-4f);
    BoatVec2 cp = { -1.5f, 3.25f };
    BoatWaterSample cq = boat_water_query(cross, cp, 4.25);
    float cdx = (boat_water_query(cross, (BoatVec2) { cp.x + dd, cp.y }, 4.25).height
                    - boat_water_query(cross, (BoatVec2) { cp.x - dd, cp.y }, 4.25).height)
        / (2 * dd);
    float cdz = (boat_water_query(cross, (BoatVec2) { cp.x, cp.y + dd }, 4.25).height
                    - boat_water_query(cross, (BoatVec2) { cp.x, cp.y - dd }, 4.25).height)
        / (2 * dd);
    float cvy = (boat_water_query(cross, cp, 4.25 + dd).height
                    - boat_water_query(cross, cp, 4.25 - dd).height)
        / (2 * dd);
    CHECK(fabsf(cq.normal.x / cq.normal.y + cdx) < .002f
        && fabsf(cq.normal.z / cq.normal.y + cdz) < .002f && fabsf(cq.velocity.y - cvy) < .002f);
    // Active time-varying wind shift: exact analytic dh/dt near origin and zero phase whipping
    // at 5.5 km from origin (where continuous k(t) rotation would produce >100 m/s velocity error).
    BoatWater live_shift = { .swell_scale = 1.f };
    boat_water_set_swell_wind_shift(
        &live_shift, (BoatVec2) { .27f, -.32f }, (BoatVec2) { -.27f, .32f }, 2.0, 20.0f, 0);
    BoatVec2 near_p = { 48.f, -21.f };
    for (int step = 0; step < 8; ++step) {
        double t = 4.5 + step * 2.1;
        BoatWaterSample nq = boat_water_query(live_shift, near_p, t);
        float nvy = (boat_water_query(live_shift, near_p, t + dd).height
                        - boat_water_query(live_shift, near_p, t - dd).height)
            / (2 * dd);
        CHECK(fabsf(nq.velocity.y - nvy) < .002f);
        BoatWaterSample lq = boat_water_query(live_shift, far_p, t);
        float ldt = .02f;
        float lvy = (boat_water_query(live_shift, far_p, t + ldt).height
                        - boat_water_query(live_shift, far_p, t - ldt).height)
            / (2 * ldt);
        CHECK(fabsf(lq.velocity.y - lvy) < .02f);
    }
    puts("water=ok");
    return 0;
}

// The mapped spawn is open water in the compiled crop, far points are not, and harbor
// envelopes block berths.
static int shoreline(void)
{
    const BoatWorldDefinition *definition = test_location(TEST_RIVER);
    BoatWorldResources river;
    CHECK(boat_world_resources_init(&river, definition));
    BoatVec2 normal = { 0 };
    CHECK(definition->mapped && boat_map_water(&river.map, definition->spawn, 2));
    CHECK(!boat_map_water_contact(&river.map, (BoatVec2) { 5000, 5000 }, 2, &normal));
    CHECK(fabsf(boat_vec2_len(normal) - 1) < 1e-4f);
    boat_world_resources_destroy(&river);
    WaterfrontBerth berth = waterfront_harbor_berths()[0];
    CHECK(
        waterfront_harbor_contact((BoatVec2) { -berth.position.x, berth.position.z }, 1, &normal));
    puts("shoreline=ok");
    return 0;
}

// Drive actual integration into both basin ends: fast bank shots, docking, scrapes,
// and sustained throttle all use the production contact path.
static int shore_bounce(void)
{
    for (int stern = 0; stern < 2; ++stern)
        for (int slow = 0; slow < 2; ++slow)
            for (int scrape = 0; scrape < 2; ++scrape) {
                BoatWorld world;
                boat_world_init(&world, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
                float sign = stern ? 1 : -1;
                float speed = slow ? .2f : 10;
                Boat boat = { .position
                    = { 0, sign * (BOAT_BASIN_HALF_Z - .35f - (stern ? 1.6f : 2.0f) - .0001f) },
                    .velocity = { scrape ? 2 : 0, sign * speed } };
                CHECK(boat_hull_clear(&boat, &world, 0));
                boat_step(&boat, &world, BOAT_STEP, (BoatInput) { 0 });
                CHECK(boat_hull_clear(&boat, &world, BOAT_STEP));
                float returned = -sign * boat.velocity.y;
                if (slow)
                    CHECK(fabsf(returned) < .01f);
                else
                    CHECK(returned > 8.5f && returned < 9.1f);
                if (scrape)
                    CHECK(boat.velocity.x > (slow ? 1.8f : 1.4f));
                CHECK(fabsf(boat.yaw_velocity) < (scrape ? 1 : .01f));
                float energy = boat_vec2_len_sqr(boat.velocity);
                for (int tick = 2; tick < 120; ++tick) {
                    boat_step(&boat, &world, tick * BOAT_STEP, (BoatInput) { 0 });
                    CHECK(boat_hull_clear(&boat, &world, tick * BOAT_STEP));
                    CHECK(boat_vec2_len_sqr(boat.velocity) <= energy + .001f);
                    energy = boat_vec2_len_sqr(boat.velocity);
                }
            }
    // Oblique bow corner hits turn a little, without consuming the whole rebound.
    BoatWorld world;
    boat_world_init(&world, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
    Boat corner = { .heading = .3f,
        .position = { 0, -BOAT_BASIN_HALF_Z + .35f + 2 * cosf(.3f) + .75f * sinf(.3f) + .0001f },
        .velocity = { 2, -10 } };
    CHECK(boat_hull_clear(&corner, &world, 0));
    boat_step(&corner, &world, BOAT_STEP, (BoatInput) { 0 });
    CHECK(corner.velocity.y > 8 && corner.velocity.x > 1.4f);
    CHECK(fabsf(corner.yaw_velocity) > .3f && fabsf(corner.yaw_velocity) < 2);
    CHECK(boat_vec2_len_sqr(corner.velocity) + 2.2f * corner.yaw_velocity * corner.yaw_velocity
        < 104);
    // A receding boat settles its spin faster near shore than in open water.
    Boat near = { .position = corner.position, .velocity = { 0, 8 }, .yaw_velocity = 1 };
    Boat open = near;
    open.position = (BoatVec2) { 0 };
    float kick = fabsf(near.yaw_velocity);
    for (int tick = 2; tick <= 31; ++tick) {
        boat_step(&near, &world, tick * BOAT_STEP, (BoatInput) { 0 });
        boat_step(&open, &world, tick * BOAT_STEP, (BoatInput) { 0 });
        CHECK(boat_hull_clear(&near, &world, tick * BOAT_STEP));
    }
    CHECK(fabsf(near.yaw_velocity) < kick * .3f);
    CHECK(fabsf(near.yaw_velocity) < fabsf(open.yaw_velocity) * .6f);
    corner.throttle = 1;
    for (int tick = 2; tick < 1200; ++tick) {
        boat_step(&corner, &world, tick * BOAT_STEP, (BoatInput) { 0 });
        CHECK(boat_hull_clear(&corner, &world, tick * BOAT_STEP));
        CHECK(isfinite(corner.yaw_velocity) && boat_vec2_len(corner.velocity) < 30);
    }
    puts("shore_bounce=ok");
    return 0;
}

static int ocean_limit(void)
{
    static const BoatVec3 vertices[]
        = { { -400, 0, -400 }, { 400, 0, -400 }, { 400, 0, 400 }, { -400, 0, 400 } };
    static const Triangle3D triangles[]
        = { { .vertices = { 0, 2, 1 } }, { .vertices = { 0, 3, 2 } } };
    static const Mesh3D mesh = { vertices, triangles, 2 };
    const BoatOceanLimit limit = { .half_width = 300, .radius = 192 };
    const BoatMapDescription map = { .mesh = &mesh, .bridge_first_triangle = 2, .ocean = &limit };
    BoatWorldDefinition definition = *boat_location(BOAT_LOCATION_BASIN);
    definition.mapped = true;
    definition.map = &map;
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, &definition));
    BoatWorld world;
    boat_world_init(&world, &resources, (BoatWater) { 0 });
    Boat boat = {
        .position = { 0, -240 }, .velocity = { 0, -22.6f }, .throttle = 1, .engine_response = 1
    };
    for (int tick = 1; tick <= 1200; ++tick) {
        boat_step(&boat, &world, tick * BOAT_STEP, (BoatInput) { 0 });
        CHECK(boat_hull_clear(&boat, &world, tick * BOAT_STEP));
        CHECK(boat.velocity.y <= .001f);
        if (tick == 240)
            CHECK(boat.velocity.y > -20 && boat.velocity.y < -10);
    }
    CHECK(boat.position.y < -297 && fabsf(boat.velocity.y) < .01f);
    Boat turn = boat;
    for (int tick = 1201; tick <= 1440; ++tick) {
        boat_step(&boat, &world, tick * BOAT_STEP, (BoatInput) { .throttle_rate = -1 });
        boat_step(&turn, &world, tick * BOAT_STEP, (BoatInput) { .steering_rate = 1 });
        CHECK(boat_hull_clear(&turn, &world, tick * BOAT_STEP));
    }
    CHECK(boat.position.y > -295 && boat.velocity.y > 1);
    CHECK(boat_vec2_len(turn.velocity) > 1 && fabsf(turn.heading) > .5f);

    boat = (Boat) { .position = { 0, -297.6f },
        .velocity = { 12, -12 },
        .heading = BOAT_PI / 4,
        .throttle = 1,
        .engine_response = 1 };
    boat_step(&boat, &world, BOAT_STEP, (BoatInput) { 0 });
    CHECK(boat.velocity.x > 11 && fabsf(boat.velocity.y) < 2);
    boat = (Boat) { .position = { 210, -210 },
        .velocity = { 16, -16 },
        .heading = BOAT_PI / 4,
        .throttle = 1,
        .engine_response = 1 };
    for (int tick = 1; tick <= 2400; ++tick) {
        boat_step(&boat, &world, tick * BOAT_STEP, (BoatInput) { 0 });
        CHECK(boat_hull_clear(&boat, &world, tick * BOAT_STEP));
    }
    CHECK(boat_ocean_clearance(&limit, boat.position, NULL) < 3
        && boat_vec2_len(boat.velocity) < .1f);
    boat_world_resources_destroy(&resources);
    return 0;
}

int main(void)
{
    CHECK(interleaved() == 0);
    CHECK(course() == 0);
    CHECK(water() == 0);
    CHECK(shoreline() == 0);
    CHECK(shore_bounce() == 0);
    CHECK(ocean_limit() == 0);
    puts("boat_core=ok");
    return 0;
}
