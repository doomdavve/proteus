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

// Villages have a wind: a boat at rest there flies its flag the way that theirs blow.
static int village(void)
{
    const BoatVec3 breeze = boat_archipelago_breeze(boat_location(BOAT_LOCATION_ARCHIPELAGO));
    CHECK(boat_vec3_len(boat_archipelago_breeze(boat_location(BOAT_LOCATION_OUTER))) == 0);
    BoatFlag flag = { .breeze = breeze };
    Transform3D hull = { .scale = { 1, 1, 1 } };
    BoatVec3 average = { 0 };
    for (int tick = 0; tick < 1440; ++tick) {
        boat_flag_step(&flag, hull, (BoatVec3) { 0 }, tick * BOAT_FLAG_STEP);
        if (tick >= 1200)
            average = boat_vec3_add(average,
                boat_vec3_scale(
                    boat_vec3_sub(flag.surface.points[BOAT_FLAG_COLS - 1], flag.surface.points[0]),
                    1 / 240.f));
    }
    const float reach = hypotf(average.x, average.z);
    printf("Village flag: reach=%.3fm, drop=%.3fm\n", reach, -average.y);
    CHECK(reach > .75f * BOAT_FLAG_WIDTH);
    CHECK((average.x * breeze.x + average.z * breeze.z) / (reach * boat_vec3_len(breeze)) > .95f);
    return 0;
}

int main(void)
{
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
