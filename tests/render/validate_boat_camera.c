/* TW4b: the chase camera in a generated world (the compiled SKERRY REACH bake). In open water it
 * is exactly the plain arm (the view without the land query); with its arm swung into high land the
 * eye comes in over the water, out of the ground and with its line to the boat clear; and it moves
 * smoothly, with no snap, as the arm sweeps across the shore. No wall-clock time is read. */
#include "core/boat_generated_world.h"
#include "core/boat_math.h"
#include "core/boat_world.h"
#include "render/boat_view.h"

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

static const BoatMap *map;
static const BoatGeneratedGround *ground;

// Land height under simulation X/Z: zero on navigable water, the conservative table on land.
static float land(BoatVec2 p)
{
    BoatVec2 bp = p;
    return boat_map_water(map, bp, 0) ? 0 : boat_generated_ground(ground, bp);
}

// The camera heading whose arm points from the boat along simulation direction D.
static float heading_towards(BoatVec2 d) { return atan2f(-d.x, d.y); }

static View3D camera(const BoatWorld *world, BoatVec2 position, float camera_heading)
{
    Boat boat = { .position = position, .heading = camera_heading };
    BoatPresentation presentation = { .camera_heading = camera_heading };
    return boat_view_camera(&boat, &presentation, world, 0, BOAT_CAMERA_DEFAULT);
}

static BoatVec2 sim(BoatVec3 p) { return (BoatVec2) { -p.x, p.z }; }

int main(void)
{
    const BoatWorldDefinition *location = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    const BoatGeneratedWorld *generated = boat_generated_world(location->map);
    CHECK(generated);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, location));
    BoatWorld world;
    boat_world_init(&world, &resources, boat_water_gentle());
    map = &resources.map;
    ground = &generated->ground;
    BoatCamera plain = BOAT_CAMERA_DEFAULT;
    BoatWorld without_land = world;
    without_land.resources = NULL;

    // Open water: the spawn's water with the arm in every direction exactly the plain arm.
    int open = 0;
    BoatVec2 spawn = location->spawn;
    for (int i = 0; i < 16; ++i) {
        float h = (float)i * BOAT_PI / 8;
        BoatVec2 d = { -sinf(h), cosf(h) };
        bool clear = true;
        for (float b = 0; b <= plain.distance + 2 && clear; b += .25f)
            clear = boat_map_water(map, boat_vec2_add(spawn, boat_vec2_scale(d, b)), 3);
        if (!clear)
            continue;
        ++open;
        // The same pose without the collision map takes the plain arm (as before TW4b).
        View3D view = camera(&world, spawn, h);
        View3D before = camera(&without_land, spawn, h);
        CHECK(!memcmp(&view, &before, sizeof view));
        CHECK(view.position.y == plain.height);
    }
    CHECK(open >= 4);

    // A pose on water with high land a few metres behind: the plain eye would sit in the ground.
    BoatVec2 at = { 0 }, toward = { 0 };
    bool found = false;
    for (int j = 1; j < ground->rows - 1 && !found; ++j)
        for (int i = 1; i < ground->columns - 1 && !found; ++i) {
            BoatVec2 p
                = { ground->x0 + (float)i * ground->step, ground->z0 + (float)j * ground->step };
            if (!boat_map_water(map, p, 4))
                continue;
            for (int k = 0; k < 16 && !found; ++k) {
                BoatVec2 d = { cosf((float)k * BOAT_PI / 8), sinf((float)k * BOAT_PI / 8) };
                bool water = true;
                for (float b = 0; b <= 8 && water; b += .5f)
                    water = boat_map_water(map, boat_vec2_add(p, boat_vec2_scale(d, b)), 1);
                BoatVec2 eye = boat_vec2_add(p, boat_vec2_scale(d, plain.distance));
                found = water && land(eye) > plain.height + 10;
                at = p, toward = d;
            }
        }
    CHECK(found);
    float h = heading_towards(toward);
    View3D view = camera(&world, at, h);
    BoatVec3 sight = { -at.x, .9f, at.y };
    BoatVec3 view_pos = view.position;
    float arm = boat_vec2_dist(sim(view_pos), at);
    printf("cliff=(%.0f,%.0f) toward=(%.2f,%.2f) arm=%.2f eye_y=%.2f\n", at.x, at.y, toward.x,
        toward.y, arm, view.position.y);
    CHECK(arm >= 3 - 1e-3f && arm < plain.distance - 2);
    CHECK(land(sim(view_pos)) < view.position.y - .5f);
    // The line from the eye to the sight point over the boat stays above the land.
    for (float t = 0; t <= 1; t += 1.0f / 64) {
        BoatVec3 p = boat_vec3_lerp(view_pos, sight, t);
        CHECK(land(sim(p)) < p.y);
    }

    // Sweep the arm from open water into the land in small steps: the eye never jumps.
    float start = h + BOAT_PI / 2, largest = 0;
    BoatVec3 last = camera(&world, at, start).position;
    for (int i = 1; i <= 1000; ++i) {
        BoatVec3 eye = camera(&world, at, start - BOAT_PI / 2 * (float)i / 1000).position;
        largest = fmaxf(largest, boat_vec3_dist(eye, last));
        last = eye;
    }
    // The plain arm's tip moves 20 m * (pi/2) / 1000 = 0.031 m per step.
    printf("sweep largest_step=%.3f\n", largest);
    CHECK(largest < .25f);

    // Low dinghy camera over a steep Trial D wave set: never dips below the local water
    // surface at eye.xz (or just ahead toward the near plane) and rises smoothly.
    BoatWorld rough = without_land;
    rough.water = (BoatWater) { .swell_scale = 1.5f };
    BoatCamera dinghy
        = { .distance = BOAT_DINGHY_DISTANCE, .height = BOAT_DINGHY_HEIGHT, .dinghy = true };
    BoatCamera rear = { .rear_view = true };
    float worst_margin = INFINITY, max_step = 0, prev_y = NAN;
    int lifted = 0;
    const float headings[] = { -140 * BOAT_DEG2RAD, -50 * BOAT_DEG2RAD, 40 * BOAT_DEG2RAD };
    for (int hi = 0; hi < 3; ++hi) {
        prev_y = NAN;
        for (int step = 0; step <= 200; ++step) {
            double t = 140.0 + step * .05;
            BoatVec2 pos = { 5170, -1850 };
            Boat b = { .position = pos,
                .heading = headings[hi],
                .height = boat_water_query(rough.water, pos, t).height };
            BoatPresentation pres = { .camera_heading = headings[hi] };
            View3D v = boat_view_camera(&b, &pres, &rough, t, dinghy);
            BoatVec2 eye_sim = sim(v.position);
            float water_eye = boat_water_query(rough.water, eye_sim, t).height;
            float margin = v.position.y - water_eye;
            worst_margin = fminf(worst_margin, margin);
            CHECK(margin >= .74f);
            float raw_y = fmaxf(1.0f, BOAT_DINGHY_HEIGHT + .68f * b.height);
            if (v.position.y > raw_y + .2f)
                ++lifted;
            if (isfinite(prev_y))
                max_step = fmaxf(max_step, fabsf(v.position.y - prev_y));
            prev_y = v.position.y;
            View3D rv = boat_view_camera(&b, &pres, &rough, t, rear);
            float r_water = boat_water_query(rough.water, sim(rv.position), t).height;
            CHECK(rv.position.y - r_water >= .74f);
        }
    }
    printf("wave_cam worst_margin=%.3f lifted=%d max_step=%.3f\n", worst_margin, lifted, max_step);
    CHECK(lifted > 0 && max_step < .35f);

    boat_world_resources_destroy(&resources);
    puts("boat_camera=ok");
    return 0;
}
