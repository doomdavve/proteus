#include "core/boat_math.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_flag.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            fprintf(stderr, "Flag check line %d: %s\n", __LINE__, #c);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int trial(BoatVec3 velocity, bool turning)
{
    BoatFlag flag = { 0 }, repeat = { 0 };
    Transform3D hull = { .position = { 0, 0, 10 }, .scale = { 1, 1, 1 } };
    BoatVec3 average = { 0 };
    float motion = 0;
    for (int tick = 0; tick < 1440; ++tick) {
        float t = tick * BOAT_FLAG_STEP;
        hull.position = boat_vec3_add(hull.position, boat_vec3_scale(velocity, BOAT_FLAG_STEP));
        if (turning)
            hull.rotation = (BoatVec3) { .1f * sinf(t), .9f * t, .23f * sinf(t * 1.3f) };
        BoatVec3 before = flag.surface.points[BOAT_FLAG_COLS - 1];
        boat_flag_step(&flag, hull, velocity, t);
        boat_flag_step(&repeat, hull, velocity, t);
        CHECK(memcmp(&flag, &repeat, sizeof(flag)) == 0);
        for (int y = 0; y < BOAT_FLAG_ROWS; ++y) {
            int root = y * BOAT_FLAG_COLS;
            CHECK(
                boat_vec3_dist(flag.surface.points[root], boat_flag_attachment(hull, y)) < .00001f);
            for (int x = 0; x < BOAT_FLAG_COLS; ++x) {
                BoatVec3 p = flag.surface.points[root + x];
                CHECK(isfinite(p.x) && isfinite(p.y) && isfinite(p.z));
                CHECK(boat_vec3_dist(p, flag.surface.points[root]) < BOAT_FLAG_WIDTH + .001f);
            }
        }
        if (tick > 1200) {
            BoatVec3 tip = flag.surface.points[BOAT_FLAG_COLS - 1];
            average = boat_vec3_add(average, boat_vec3_sub(tip, flag.surface.points[0]));
            motion += boat_vec3_len(boat_vec3_sub(
                boat_vec3_sub(tip, before), boat_vec3_scale(velocity, BOAT_FLAG_STEP)));
        }
    }
    BoatVec3 air = boat_vec3_sub(boat_flag_wind(hull.position, 12), velocity);
    float alignment = boat_vec3_dot(boat_vec3_norm((BoatVec3) { average.x, 0, average.z }),
        boat_vec3_norm((BoatVec3) { air.x, 0, air.z }));
    printf("Flag velocity=(%.0f,%.0f,%.0f) turn=%d alignment=%.3f tip motion=%.3fm mean "
           "tip=(%.3f,%.3f,%.3f)\n",
        velocity.x, velocity.y, velocity.z, turning, alignment, motion, average.x / 239,
        average.y / 239, average.z / 239);
    if (boat_vec3_len(velocity) > .1f)
        CHECK(alignment > .8f);
    CHECK(motion > .001f); // Gentle movement at rest, sustained flutter under way.
    if (boat_vec3_len(velocity) < .1f) {
        BoatVec3 tip = boat_vec3_scale(average, 1.0f / 239);
        CHECK(tip.y < -.85f * BOAT_FLAG_WIDTH);
        CHECK(hypotf(tip.x, tip.z) < .35f * BOAT_FLAG_WIDTH);
    }
    return 0;
}

static int stopping(void)
{
    BoatFlag flag = { 0 };
    Transform3D hull = { .scale = { 1, 1, 1 } };
    for (int tick = 0; tick < 1200; ++tick) {
        BoatVec3 velocity = tick < 240 ? (BoatVec3) { 0, 0, -18 } : (BoatVec3) { 0 };
        hull.position = boat_vec3_add(hull.position, boat_vec3_scale(velocity, BOAT_FLAG_STEP));
        boat_flag_step(&flag, hull, velocity, tick * BOAT_FLAG_STEP);
    }
    BoatVec3 tip = boat_vec3_sub(flag.surface.points[BOAT_FLAG_COLS - 1], flag.surface.points[0]);
    printf("Stopped flag: fly drop=%.3fm, horizontal reach=%.3fm\n", -tip.y, hypotf(tip.x, tip.z));
    CHECK(tip.y < -.85f * BOAT_FLAG_WIDTH);
    CHECK(hypotf(tip.x, tip.z) < .35f * BOAT_FLAG_WIDTH);
    return 0;
}

// The mean way from the hoist to the fly of a boat's flag at rest in BREEZE, in flag lengths.
static BoatVec3 at_rest(BoatVec3 breeze)
{
    enum { SETTLED = 1200, TICKS = 3600 };
    BoatFlag flag = { .breeze = breeze };
    Transform3D hull = { .scale = { 1, 1, 1 } };
    BoatVec3 average = { 0 };
    for (int tick = 0; tick < TICKS; ++tick) {
        boat_flag_step(&flag, hull, (BoatVec3) { 0 }, tick * BOAT_FLAG_STEP);
        const BoatVec3 *row = &flag.surface.points[2 * BOAT_FLAG_COLS];
        if (tick >= SETTLED)
            average = boat_vec3_add(average,
                boat_vec3_scale(boat_vec3_sub(row[BOAT_FLAG_COLS - 1], row[0]),
                    1 / (BOAT_FLAG_WIDTH * (TICKS - SETTLED))));
    }
    return average;
}

// The same for a village's flag, from its first piece of cloth to its last.
static BoatVec3 on_pole(BoatVec3 breeze)
{
    enum { TIMES = 200, BANDS = 3 }; // A piece's bands are drawn from the bottom up.
    const BoatColor cloth = { 1, 2, 3, 255 },
                    colors[BOAT_CAST_FLAG_COLORS] = { cloth, cloth, cloth };
    static WaterfrontSceneFrame frame;
    BoatVec3 average = { 0 };
    for (int n = 0; n < TIMES; ++n) {
        frame = (WaterfrontSceneFrame) { .breeze = breeze };
        boat_archipelago_flag(&frame, (BoatVec3) { 0, 9, 0 }, 2.4f, colors, 6, n * .1);
        const int last = frame.scenery_count - 1;
        BoatVec3 way = boat_vec3_sub(
            frame.scenery[last].transform.position, frame.scenery[BANDS - 1].transform.position);
        // Between the middles of the first and last pieces.
        average
            = boat_vec3_add(average, boat_vec3_scale(way, 1 / (2.4f * (1 - 2.375f / 16) * TIMES)));
    }
    return average;
}

// Villages have a wind, which falls asleep at night. Their flags and a resting boat's show the
// same.
static int village(void)
{
    const BoatWorldDefinition *place = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    CHECK(boat_vec3_len(boat_archipelago_breeze(boat_location(BOAT_LOCATION_OUTER), 12)) == 0);
    CHECK(boat_vec3_len(boat_archipelago_breeze(place, NAN)) == 0);
    const float noon = boat_vec3_len(boat_archipelago_breeze(place, 12));
    CHECK(fabsf(boat_vec3_len(boat_archipelago_breeze(place, 12 + 48)) - noon) < .001f);
    CHECK(fabsf(boat_vec3_len(boat_archipelago_breeze(place, 12 - 48)) - noon) < .001f);
    for (float hour = 0; hour < 24; hour += .05f) { // No sudden squalls, and none at midnight.
        const float now = boat_vec3_len(boat_archipelago_breeze(place, hour));
        CHECK(now <= noon + .001f && (now < .5f || (hour > 5 && hour < 21)));
        CHECK(fabsf(boat_vec3_len(boat_archipelago_breeze(place, hour + .05f)) - now) < .3f);
    }
    static const float hours[] = { 0, 6, 6.5f, 12, 19.5f, 22 };
    for (size_t i = 0; i < sizeof(hours) / sizeof(hours[0]); ++i) {
        const BoatVec3 breeze = boat_archipelago_breeze(place, hours[i]);
        const BoatVec3 boat = at_rest(breeze), pole = on_pole(breeze);
        const float reach = hypotf(boat.x, boat.z), theirs = hypotf(pole.x, pole.z);
        printf("Flags at %04.1f: boat reach=%.2f drop=%.2f, village reach=%.2f drop=%.2f\n",
            hours[i], reach, -boat.y, theirs, -pole.y);
        CHECK(fabsf(reach - theirs) < .25f && fabsf(boat.y - pole.y) < .25f);
        if (hours[i] == 12) {
            CHECK(reach > .55f && theirs > .55f);
            CHECK((boat.x * pole.x + boat.z * pole.z) / (reach * theirs) > .95f);
        }
        if (hours[i] == 0 || hours[i] == 22)
            CHECK(reach < .5f && theirs < .5f && boat.y < -.7f && pole.y < -.7f);
    }
    return 0;
}

// A boat that runs straight before the day's wind at half the dinghy's speed trails its flag.
static int before_the_wind(void)
{
    enum { SETTLED = 1200, TICKS = 2400 };
    const BoatVec3 breeze = boat_archipelago_breeze(boat_location(BOAT_LOCATION_ARCHIPELAGO), 12);
    const BoatVec3 ahead = boat_vec3_norm(breeze);
    for (float speed = 2.5f; speed < 5; speed += 1) {
        const BoatVec3 velocity = boat_vec3_scale(ahead, speed);
        BoatFlag flag = { .breeze = breeze };
        Transform3D hull = { .scale = { 1, 1, 1 } };
        float along = 0;
        for (int tick = 0; tick < TICKS; ++tick) {
            hull.position = boat_vec3_add(hull.position, boat_vec3_scale(velocity, BOAT_FLAG_STEP));
            boat_flag_step(&flag, hull, velocity, tick * BOAT_FLAG_STEP);
            const BoatVec3 *row = &flag.surface.points[2 * BOAT_FLAG_COLS];
            if (tick >= SETTLED)
                along += boat_vec3_dot(boat_vec3_sub(row[BOAT_FLAG_COLS - 1], row[0]), ahead)
                    / (BOAT_FLAG_WIDTH * (TICKS - SETTLED));
        }
        printf("Before the wind at %.1f m/s: fly %.2f ahead of the hoist\n", speed, along);
        CHECK(along < -.15f);
    }
    return 0;
}

int main(void)
{
    CHECK(before_the_wind() == 0);
    CHECK(village() == 0);
    CHECK(stopping() == 0);
    CHECK(trial((BoatVec3) { 0 }, false) == 0);
    CHECK(trial((BoatVec3) { 0, 0, -18 }, false) == 0);
    CHECK(trial((BoatVec3) { 0, 0, 8 }, false) == 0);
    CHECK(trial((BoatVec3) { 12, 0, 0 }, true) == 0);
    BoatFlag flag = { 0 };
    Transform3D hull = { .scale = { 1, 1, 1 } };
    boat_flag_step(&flag, hull, (BoatVec3) { 0 }, 0);
    hull.position = (BoatVec3) { 1000, 0, -300 };
    boat_flag_step(&flag, hull, (BoatVec3) { 0 }, 1);
    CHECK(boat_vec3_dist(flag.surface.points[8], hull.position) < 4); // Reset after teleport.
    Mesh3D mesh = boat_flag_mesh(&flag.surface);
    CHECK(mesh.triangle_count == 160);
    int yellow = 0;
    for (size_t i = 0; i < mesh.triangle_count; i += 2) {
        const Triangle3D *a = &mesh.triangles[i], *b = &mesh.triangles[i + 1];
        for (int j = 0; j < 3; ++j)
            CHECK(a->vertices[j] < BOAT_FLAG_POINTS && b->vertices[j] < BOAT_FLAG_POINTS);
        if (a->color.r == 255)
            yellow += 2;
    }
    CHECK(yellow == 48); // 8 cross cells + 4 additional hoist-band cells, both faces.
    puts("Swedish flag: deterministic cloth, attachments, wind/reverse/turn response and topology "
         "pass.");
    return 0;
}
