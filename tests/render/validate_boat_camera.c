/* TW4b: the chase camera in a generated world (the compiled SKERRY REACH bake). In open water it
 * is exactly the plain arm (the view without the land query); with its arm swung into high land the
 * eye comes in over the water, out of the ground and with its line to the boat clear; and it moves
 * smoothly, with no snap, as the arm sweeps across the shore. No wall-clock time is read. */
#include "core/boat_generated_world.h"
#include "core/boat_world.h"
#include "raylib.h"
#include "raymath.h"
#include "render/boat_raylib_types.h"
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
static float land(Vector2 p)
{
    BoatVec2 bp = boat_vec2_from_rl(p);
    return boat_map_water(map, bp, 0) ? 0 : boat_generated_ground(ground, bp);
}

// The camera heading whose arm points from the boat along simulation direction D.
static float heading_towards(Vector2 d) { return atan2f(-d.x, d.y); }

static View3D camera(const BoatWorld *world, Vector2 position, float camera_heading)
{
    Boat boat = { .position = boat_vec2_from_rl(position), .heading = camera_heading };
    BoatPresentation presentation = { .camera_heading = camera_heading };
    return boat_view_camera(&boat, &presentation, world, BOAT_CAMERA_DEFAULT);
}

static Vector2 sim(Vector3 p) { return (Vector2) { -p.x, p.z }; }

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
    Vector2 spawn = boat_vec2_to_rl(location->spawn);
    for (int i = 0; i < 16; ++i) {
        float h = (float)i * PI / 8;
        Vector2 d = { -sinf(h), cosf(h) };
        bool clear = true;
        for (float b = 0; b <= plain.distance + 2 && clear; b += .25f)
            clear
                = boat_map_water(map, boat_vec2_from_rl(Vector2Add(spawn, Vector2Scale(d, b))), 3);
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
    Vector2 at = { 0 }, toward = { 0 };
    bool found = false;
    for (int j = 1; j < ground->rows - 1 && !found; ++j)
        for (int i = 1; i < ground->columns - 1 && !found; ++i) {
            Vector2 p
                = { ground->x0 + (float)i * ground->step, ground->z0 + (float)j * ground->step };
            if (!boat_map_water(map, boat_vec2_from_rl(p), 4))
                continue;
            for (int k = 0; k < 16 && !found; ++k) {
                Vector2 d = { cosf((float)k * PI / 8), sinf((float)k * PI / 8) };
                bool water = true;
                for (float b = 0; b <= 8 && water; b += .5f)
                    water = boat_map_water(
                        map, boat_vec2_from_rl(Vector2Add(p, Vector2Scale(d, b))), 1);
                Vector2 eye = Vector2Add(p, Vector2Scale(d, plain.distance));
                found = water && land(eye) > plain.height + 10;
                at = p, toward = d;
            }
        }
    CHECK(found);
    float h = heading_towards(toward);
    View3D view = camera(&world, at, h);
    Vector3 sight = { -at.x, .9f, at.y };
    Vector3 view_pos = boat_vec3_to_rl(view.position);
    float arm = Vector2Distance(sim(view_pos), at);
    printf("cliff=(%.0f,%.0f) toward=(%.2f,%.2f) arm=%.2f eye_y=%.2f\n", at.x, at.y, toward.x,
        toward.y, arm, view.position.y);
    CHECK(arm >= 3 - 1e-3f && arm < plain.distance - 2);
    CHECK(land(sim(view_pos)) < view.position.y - .5f);
    // The line from the eye to the sight point over the boat stays above the land.
    for (float t = 0; t <= 1; t += 1.0f / 64) {
        Vector3 p = Vector3Lerp(view_pos, sight, t);
        CHECK(land(sim(p)) < p.y);
    }

    // Sweep the arm from open water into the land in small steps: the eye never jumps.
    float start = h + PI / 2, largest = 0;
    Vector3 last = boat_vec3_to_rl(camera(&world, at, start).position);
    for (int i = 1; i <= 1000; ++i) {
        Vector3 eye
            = boat_vec3_to_rl(camera(&world, at, start - PI / 2 * (float)i / 1000).position);
        largest = fmaxf(largest, Vector3Distance(eye, last));
        last = eye;
    }
    // The plain arm's tip moves 20 m * (pi/2) / 1000 = 0.031 m per step.
    printf("sweep largest_step=%.3f\n", largest);
    CHECK(largest < .25f);

    boat_world_resources_destroy(&resources);
    puts("boat_camera=ok");
    return 0;
}
