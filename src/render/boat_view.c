#include "render/boat_view.h"
#include "core/boat_combat.h"
#include "core/boat_generated_world.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "core/boat_race.h"
#include "core/waterfront_outer.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_cargo_view.h"
#include "render/boat_cast_view.h"
#include "render/boat_course_view.h"
#include "render/boat_grodan.h"
#include "render/waterfront.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static const float CAMERA_BASE_FOV = 55 * BOAT_DEG2RAD;
static const float CAMERA_SPEED_FOV = 7 * BOAT_DEG2RAD;
static const BoatColor color_raywhite = { 245, 245, 245, 255 };
static const BoatColor color_orange = { 255, 161, 0, 255 };
static const BoatColor color_darkgray = { 80, 80, 80, 255 };
static const float CAMERA_SPEED_START = 4.0f;
static const float CAMERA_SPEED_FULL = 18.0f;
// GH2: under a bridge the eye keeps its line to a point this high over the boat this far below
// the deck, and never drops below the last height.
static const float CAMERA_BOAT_SIGHT = .9f, CAMERA_DECK_MARGIN = .3f, CAMERA_LOWEST = 1.0f;
// Metres the eye climbs per metre it travels clear of a deck (GH2, after the user's drive).
static const float CAMERA_RISE = .5f;
// TW4b: in a generated world the arm shortens in front of land that rises over the line from the
// eye to the sight point (CAMERA_BOAT_SIGHT over the boat). Land counts from CAMERA_LAND_MARGIN
// below the line, fully once CAMERA_LAND_BAND higher; the eye then stays CAMERA_LAND_PAD in front
// of it, never nearer the boat than CAMERA_NEAREST. The arm is CAMERA_ARM_WIDTH wide at the eye
// (narrower near the boat), sampled every CAMERA_ARM_STEP and refined at each shore it crosses.
static const float CAMERA_LAND_MARGIN = 1.0f, CAMERA_LAND_BAND = 4.0f, CAMERA_LAND_PAD = 1.0f;
static const float CAMERA_NEAREST = 3.0f, CAMERA_ARM_WIDTH = 1.0f, CAMERA_ARM_STEP = 1.0f;
// Keep the eye and near plane above local wave crests, easing smoothly into the lift so a rising
// wave face does not snap the vertical velocity.
static const float CAMERA_WATER_CLEARANCE = .75f, CAMERA_WATER_BLEND = .50f;

static float smooth_max(float a, float b, float band)
{
    float d = fabsf(a - b);
    if (d >= band)
        return fmaxf(a, b);
    float t = (band - d) / band;
    return fmaxf(a, b) + .25f * band * t * t;
}

static float camera_water_floor(const BoatWorld *world, BoatVec3 eye, BoatVec3 forward, double time)
{
    if (!boat_world_displaced(world))
        return -INFINITY;
    float h = boat_water_query_borrowed(&world->water, (BoatVec2) { -eye.x, eye.z }, time).height;
    const float offsets[] = { .35f, .75f };
    for (int i = 0; i < 2; ++i) {
        BoatVec3 p = boat_vec3_add(eye, boat_vec3_scale(forward, offsets[i]));
        h = fmaxf(
            h, boat_water_query_borrowed(&world->water, (BoatVec2) { -p.x, p.z }, time).height);
    }
    return h + CAMERA_WATER_CLEARANCE;
}

void boat_player_pose(
    const BoatViewState *view, const BoatFlag *flag, WaterfrontPlayerState *player)
{
    const Boat *boat = &view->boat;
    player->skin = boat_skin_index(view->skin);
    double time = view->time;
    if (flag && flag->initialized) {
        player->flag = flag->surface;
    } else {
        BoatFlag rest = { 0 };
        boat_flag_reset(&rest, boat_pose_hull(boat), boat_pose_velocity(boat), time);
        player->flag = rest.surface;
    }
    BoatPoseParts parts = boat_pose_parts(boat);
    player->hull = parts.hull;
    player->cabin = parts.cabin;
    player->engine = parts.engine;
    if (player->skin == BOAT_SKIN_CABIN) {
        // The recovered hull has more freeboard than the speedboat. Lower the visual
        // craft, including its cloth, along its own up axis without changing physics.
        BoatVec3 offset = boat_vec3_transform((BoatVec3) { 0, -.40f, 0 }, boat_pose_rotation(boat));
        player->hull.position = boat_vec3_add(player->hull.position, offset);
        player->cabin.position = boat_vec3_add(player->cabin.position, offset);
        for (int i = 0; i < BOAT_FLAG_POINTS; ++i)
            player->flag.points[i] = boat_vec3_add(player->flag.points[i], offset);
    } else if (player->skin == BOAT_SKIN_GRODAN) {
        // The ensign flies from the long hull's stern staff, 6 m aft of the speedboat's.
        BoatVec3 offset = boat_vec3_transform(
            (BoatVec3) { 0, 0, BOAT_GRODAN_FLAG_AFT }, boat_pose_rotation(boat));
        for (int i = 0; i < BOAT_FLAG_POINTS; ++i)
            player->flag.points[i] = boat_vec3_add(player->flag.points[i], offset);
    }
}

static void box(Renderer3D *renderer, BoatVec3 position, BoatVec3 scale, BoatColor color)
{
    renderer3d_draw_box(renderer, (Transform3D) { .position = position, .scale = scale }, color);
}

// TW4b: one point B metres along the arm. Water (with the arm's width there) stands for no land.
static bool arm_water(const BoatMap *map, BoatVec3 boat, BoatVec3 follow, float b)
{
    BoatVec3 p = boat_vec3_sub(boat, boat_vec3_scale(follow, b));
    return boat_map_physical_water(map, (BoatVec2) { -p.x, p.z }, fminf(CAMERA_ARM_WIDTH, b * .1f));
}

// The arm length that keeps the eye out of, and its line to the boat clear of, a generated
// world's land: DISTANCE in open water. The ground table is conservative (core/
// boat_generated_world.h) and the physical water decides where land starts, so land well
// below the line, such as a quay, does not move the eye. The result is a continuous function of the
// pose: each sample's limit eases in with its height over the line, and shore crossings are
// bisected.
static float terrain_arm(
    const BoatWorld *world, BoatVec3 boat, BoatVec3 follow, float distance, float height)
{
    const BoatGeneratedWorld *generated = boat_generated_world(world->definition->map);
    const BoatMap *map = world->resources ? &world->resources->map : NULL;
    if (!generated || !map || !boat_map_ready(map))
        return distance;
    float arm = distance, slope = (height - CAMERA_BOAT_SIGHT) / distance;
    bool water = true;
    for (float b = CAMERA_ARM_STEP; b <= distance + CAMERA_LAND_PAD; b += CAMERA_ARM_STEP) {
        float at = b;
        if (arm_water(map, boat, follow, b)) {
            water = true;
            continue;
        }
        if (water) {
            // Bisect the shore between the last water sample and this land one.
            float lo = b - CAMERA_ARM_STEP;
            for (int i = 0; i < 6; ++i) {
                float mid = (lo + at) * .5f;
                if (arm_water(map, boat, follow, mid))
                    lo = mid;
                else
                    at = mid;
            }
        }
        water = false;
        BoatVec3 p = boat_vec3_sub(boat, boat_vec3_scale(follow, at));
        float ground = boat_generated_ground(&generated->ground, (BoatVec2) { -p.x, p.z });
        float over
            = (ground + CAMERA_LAND_MARGIN - (CAMERA_BOAT_SIGHT + slope * at)) / CAMERA_LAND_BAND;
        if (over <= 0)
            continue;
        over = fminf(over, 1);
        over = over * over * (3 - 2 * over);
        arm = fminf(arm, distance - over * (distance - (at - CAMERA_LAND_PAD)));
    }
    return fmaxf(arm, fminf(CAMERA_NEAREST, distance));
}

View3D boat_view_camera(const Boat *boat, const BoatPresentation *presentation,
    const BoatWorld *world, double time, BoatCamera camera_settings)
{
    const BoatWorldDefinition *definition = world->definition;
    if (camera_settings.rear_view) {
        BoatVec3 aft = { sinf(boat->heading), 0, cosf(boat->heading) };
        BoatVec3 eye = { -boat->position.x + aft.x * 2.4f, boat->height + 2.4f,
            boat->position.y + aft.z * 2.4f };
        float water_floor = camera_water_floor(world, eye, aft, time);
        if (isfinite(water_floor))
            eye.y = smooth_max(eye.y, water_floor, CAMERA_WATER_BLEND);
        BoatVec3 target = boat_vec3_add(eye, boat_vec3_scale(aft, 40));
        target.y = boat->height + .3f;
        return (View3D) { .position = eye,
            .target = target,
            .up = { 0, 1, 0 },
            .vertical_fov = 50 * BOAT_DEG2RAD,
            .near_plane = .15f,
            .far_plane = fminf(200, definition->far_plane) };
    }
    // A small, bounded lens change accompanies forward travel. Derive it from recorded
    // pose/velocity so seeking a replay gives the same view without hidden camera history.
    // Ground speed matches scenery passing the camera; reverse/docking retain the base lens.
    BoatVec2 forward = { sinf(boat->heading), -cosf(boat->heading) };
    float speed = boat_vec2_dot(boat->velocity, forward);
    const float full_speed
        = camera_settings.lens_speed > 0 ? camera_settings.lens_speed : CAMERA_SPEED_FULL;
    const float lens
        = camera_settings.lens > 0 ? camera_settings.lens * BOAT_DEG2RAD : CAMERA_SPEED_FOV;
    float travel = camera_settings.fixed_fov
        ? 0
        : boat_clamp((speed - CAMERA_SPEED_START) / (full_speed - CAMERA_SPEED_START), 0, 1);
    travel = travel * travel * (3 - 2 * travel);
    BoatVec3 boat_position = { -boat->position.x - camera_settings.aside.x, 0,
        boat->position.y + camera_settings.aside.y };
    BoatVec3 follow
        = { -sinf(presentation->camera_heading), 0, -cosf(presentation->camera_heading) };
    // TW4b: in front of land the eye comes in over the water, losing height more slowly than
    // the arm (square root) so a short arm looks down on the boat; the deck bounds below then use
    // the shortened arm.
    float arm = terrain_arm(
        world, boat_position, follow, camera_settings.distance, camera_settings.height);
    if (arm < camera_settings.distance) {
        camera_settings.height = CAMERA_BOAT_SIGHT
            + (camera_settings.height - CAMERA_BOAT_SIGHT) * sqrtf(arm / camera_settings.distance);
        camera_settings.distance = arm;
    }
    BoatVec3 eye = boat_vec3_sub(boat_position, boat_vec3_scale(follow, camera_settings.distance));
    eye.y = camera_settings.height;
    // GH2: under a canal bridge the eye drops until its line to the boat passes below the deck.
    // Each covered point B metres aft bounds the eye's height; the bound loosens smoothly to
    // nothing as the deck reaches the boat. Behind the eye, a deck the eye has left still holds
    // it down, rising CAMERA_RISE per metre, so it climbs back gradually rather than snapping up.
    // The bounds come from the pose alone, so the view needs no history.
    WaterfrontOverhead overhead = waterfront_overhead(definition->map);
    float reach = camera_settings.distance + camera_settings.height / CAMERA_RISE;
    float deck_ceiling = INFINITY;
    for (float b = .5f; overhead && b <= reach; b += .5f) {
        BoatVec3 p = boat_vec3_sub(boat_position, boat_vec3_scale(follow, b));
        float under = overhead(p.x, p.z) - CAMERA_DECK_MARGIN;
        if (!isfinite(under))
            continue;
        float bound = b <= camera_settings.distance
            ? CAMERA_BOAT_SIGHT + (under - CAMERA_BOAT_SIGHT) * camera_settings.distance / b
            : under + (b - camera_settings.distance) * CAMERA_RISE;
        deck_ceiling = fminf(deck_ceiling, bound);
    }
    eye.y = fminf(eye.y, deck_ceiling);
    eye.y = fmaxf(eye.y, CAMERA_LOWEST);
    BoatVec3 look_at = boat_vec3_add(boat_position, boat_vec3_scale(follow, 5));
    look_at.y = 0.6f;
    const float close
        = camera_settings.close ? 1 - camera_settings.unsettled : camera_settings.unsettled;
    if (close > 0) {
        const float eye_y = eye.y;
        const BoatVec3 aim = look_at;
        // Keep the horizon level. The eye follows some heave and the aim follows the
        // crew, so a climb out of a trough cannot carry the boat behind the gauges.
        eye.y = fmaxf(CAMERA_LOWEST, eye.y + .68f * boat->height);
        look_at = boat_vec3_add(boat_position, boat_vec3_scale(follow, 1.0f));
        look_at.y = boat->height + .16f;
        if (close < 1) {
            eye.y = boat_lerp(eye_y, eye.y, close);
            look_at = boat_vec3_lerp(aim, look_at, close);
        }
    }
    float water_floor = camera_water_floor(world, eye, follow, time);
    if (isfinite(water_floor)) {
        float lifted = smooth_max(eye.y, water_floor, CAMERA_WATER_BLEND);
        if (isfinite(deck_ceiling))
            lifted = fminf(lifted, fmaxf(deck_ceiling, fmaxf(eye.y, water_floor)));
        eye.y = lifted;
    }
    return (View3D) { .position = eye,
        .target = look_at,
        .up = { 0, 1, 0 },
        .vertical_fov = CAMERA_BASE_FOV + lens * travel,
        .near_plane = 0.3f,
        .far_plane = definition->far_plane };
}

bool boat_view_project(const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera settings, BoatVec3 point, int width, int height,
    BoatVec2 *screen)
{
    View3D camera = boat_view_camera(&view->boat, presentation, world, view->time, settings);
    BoatVec3 forward = boat_vec3_norm(boat_vec3_sub(camera.target, camera.position));
    BoatVec3 right = boat_vec3_norm(boat_vec3_cross(camera.up, forward));
    BoatVec3 up = boat_vec3_cross(forward, right);
    BoatVec3 delta = boat_vec3_sub(point, camera.position);
    float depth = boat_vec3_dot(delta, forward);
    if (depth < camera.near_plane || depth > camera.far_plane)
        return false;
    float focal = (float)height / (2 * tanf(camera.vertical_fov * .5f));
    *screen = (BoatVec2) { (float)width * .5f + boat_vec3_dot(delta, right) * focal / depth,
        (float)height * .5f - boat_vec3_dot(delta, up) * focal / depth };
    return screen->x >= 8 && screen->x < (float)width - 8 && screen->y >= 4
        && screen->y < (float)height - 50;
}

static float water_particle_size(const BoatWaterParticle *water)
{
    if (water->spray)
        return water->size;
    float life = water->age / water->lifetime;
    if (water->wash)
        return (water->size + water->age * .9f) * (1 - .85f * life * life);
    return (water->size + water->age * .22f) * (1 - .45f * life * life);
}

static float coast_splash_size(const BoatWaterParticle *water)
{
    float life = boat_clamp(water->age / water->lifetime, 0, 1);
    float grow = boat_clamp(life * 5.f, .45f, 1.f);
    float shrink = 1.f - .65f * life * life;
    return water->size * grow * shrink;
}

static BoatColor coast_splash_color(const BoatWaterParticle *water)
{
    float life = boat_clamp(water->age / water->lifetime, 0, 1);
    float bright = 1.f - .16f * life * life;
    return (BoatColor) { (uint8_t)(242 * bright), (uint8_t)(249 * bright), (uint8_t)(253 * bright),
        255 };
}

static BoatColor water_particle_color(
    const BoatWorldDefinition *definition, const BoatWaterParticle *water)
{
    float fade = 1 - water->age / water->lifetime;
    if (!water->spray)
        fade *= (.68f + .32f * water->variation) * fade;
    BoatColor base = definition->particle_water;
    return (BoatColor) { (uint8_t)(base.r + (226 - base.r) * fade),
        (uint8_t)(base.g + (239 - base.g) * fade), (uint8_t)(base.b + (244 - base.b) * fade), 255 };
}

static Transform3D water_particle_pose(
    double time, const BoatWorld *world, const BoatWaterParticle *water, float size)
{
    Transform3D pose = { .position = { -water->position.x, water->height, water->position.y },
        .scale = { size, water->spray ? size : .015f, size } };
    if (!water->spray && boat_world_displaced(world)) {
        BoatVec3 normal = boat_water_query(world->water, water->position, time).normal;
        normal.x = -normal.x;
        pose.rotation = boat_pose_euler(
            boat_quat_to_mat4(boat_quat_from_vec3_to_vec3((BoatVec3) { 0, 1, 0 }, normal)));
    }
    return pose;
}

// Shared authored current cues and scripted wake source for CPU/GPU views in all locations.
static void vessel_box(BoatCourseBoxDraw draw, void *context, BoatVec2 position, float heading,
    BoatVec3 local, BoatVec3 size, BoatColor color)
{
    BoatVec3 p = boat_vec3_transform(local, boat_mat4_rotate_y(heading));
    p = boat_vec3_add(p, (BoatVec3) { -position.x, 0, position.y });
    draw(context, (Transform3D) { .position = p, .rotation = { 0, heading, 0 }, .scale = size },
        color);
}

// Skill gates have tall endpoint markers and an open passage. Start/finish retain rows
// across the water: white start, teal cleared, yellow next, orange later, chequered finish.
static void race_visit(
    const BoatViewState *view, const BoatMap *map, BoatCourseBoxDraw draw, void *context)
{
    const BoatRaceCourse *course = view->race.course;
    if (!course)
        return;
    for (unsigned k = 0; k <= course->gate_count; ++k) {
        const BoatRaceGate *gate = k ? &course->gates[k - 1] : &course->start;
        BoatVec2 across = { -gate->direction.y, gate->direction.x };
        BoatColor color = k == 0            ? color_raywhite
            : k <= view->race.next_gate     ? (BoatColor) { 86, 157, 150, 255 }
            : k == view->race.next_gate + 1 ? (BoatColor) { 255, 216, 93, 255 }
                                            : color_orange;
        bool finish = k == course->gate_count;
        if (k && !finish) {
            for (int side = -1; side <= 1; side += 2) {
                BoatVec2 p = boat_vec2_add(
                    gate->centre, boat_vec2_scale(across, (float)side * gate->half_width));
                if (boat_vec2_dist(p, view->boat.position) > 450)
                    continue;
                draw(context,
                    (Transform3D) { .position = { -p.x, .8f, p.y }, .scale = { 3, 2.2f, 3 } },
                    color);
                draw(context,
                    (Transform3D) { .position = { -p.x, 4.5f, p.y }, .scale = { .5f, 7, .5f } },
                    color_raywhite);
                // Flags point into the opening, leaving the gate centre unobstructed.
                float inward = (float)side * 1.5f;
                draw(context,
                    (Transform3D) {
                        .position = { -p.x + across.x * inward, 7, p.y - across.y * inward },
                        .rotation = { 0, atan2f(across.y, across.x), 0 },
                        .scale = { 3, 1.8f, .25f } },
                    color);
            }
            continue;
        }
        for (int n = -(int)(gate->half_width / 12); n <= (int)(gate->half_width / 12); ++n) {
            BoatVec2 p = boat_vec2_add(gate->centre, boat_vec2_scale(across, 12.0f * (float)n));
            if (boat_vec2_dist(p, view->boat.position) > 450 || !boat_map_water(map, p, 1))
                continue;
            BoatColor buoy = finish ? (n % 2 ? color_darkgray : color_raywhite) : color;
            draw(context,
                (Transform3D) { .position = { -p.x, .5f, p.y }, .scale = { 1.6f, 1.4f, 1.6f } },
                buoy);
            if (n % 4)
                continue;
            draw(context,
                (Transform3D) { .position = { -p.x, 2.8f, p.y }, .scale = { .3f, 4, .3f } },
                color_raywhite);
            draw(context,
                (Transform3D) { .position = { -p.x - .8f, 4.2f, p.y }, .scale = { 1.6f, 1, .15f } },
                finish ? color_darkgray : color);
        }
    }
}

// P5d: each room mark is a ring of buoys on its circle (alternating orange and white) around a
// tall mast with a flag, so the circle reads from afar and its edge is visible when close.
static void marks_visit(const BoatViewState *view, BoatCourseBoxDraw draw, void *context)
{
    const BoatMarkSet *set = view->marks;
    for (unsigned i = 0; set && i < set->count; ++i) {
        const BoatMark *mark = &set->items[i];
        BoatVec2 centre = { mark->x, mark->z };
        if (boat_vec2_dist(centre, view->boat.position) > 450 + mark->radius)
            continue;
        const BoatColor flag = { 255, 128, 48, 255 };
        draw(context,
            (Transform3D) { .position = { -centre.x, 5, centre.y }, .scale = { .4f, 10, .4f } },
            color_raywhite);
        draw(context,
            (Transform3D) {
                .position = { -centre.x - 1.4f, 9, centre.y }, .scale = { 2.8f, 1.8f, .2f } },
            flag);
        unsigned count = (unsigned)boat_clamp(mark->radius * 6.2831853f / 8, 12, 40);
        for (unsigned k = 0; k < count; ++k) {
            float angle = (float)k * 6.2831853f / (float)count;
            BoatVec2 p
                = { centre.x + cosf(angle) * mark->radius, centre.y + sinf(angle) * mark->radius };
            draw(context,
                (Transform3D) { .position = { -p.x, .5f, p.y }, .scale = { 1.6f, 1.4f, 1.6f } },
                k % 2 ? color_raywhite : flag);
            if (k % 4)
                continue;
            draw(context,
                (Transform3D) { .position = { -p.x, 2.6f, p.y }, .scale = { .3f, 3.6f, .3f } },
                color_raywhite);
        }
    }
}

static float storm_rain_hash(uint32_t seed)
{
    seed ^= seed >> 16;
    seed *= UINT32_C(0x7feb352d);
    seed ^= seed >> 15;
    seed *= UINT32_C(0x846ca68b);
    seed ^= seed >> 16;
    return (float)(seed & UINT32_C(0x00ffffff)) / 16777216.0f;
}

// Independent drop cycles break up the placement grid and stagger speeds, gaps and streak
// sizes. Reposition only at the top of a fall; seeking/replays need no particle state.
static void storm_rain_drop(const BoatViewState *view, BoatStorm storm, double clock, float top,
    float span, unsigned x, unsigned z, bool upper, BoatCourseBoxDraw draw, void *context)
{
    // Concentrate the low curtain around the viewer on a storm-relative 5 m lattice.
    // Hash actual cell coordinates so following the boat never relocates existing drops.
    int cell_x = (int)x, cell_z = (int)z;
    if (!upper) {
        cell_x += (int)floorf((view->boat.position.x - storm.centre.x) / 5) - 10;
        cell_z += (int)floorf((view->boat.position.y - storm.centre.y) / 5) - 10;
    }
    uint32_t seed = (uint32_t)cell_x * UINT32_C(0x9e3779b9)
        ^ (uint32_t)cell_z * UINT32_C(0x85ebca6b)
        ^ (upper ? UINT32_C(0xa511e9b3) : UINT32_C(0x63d83595));
    float speed = 18 + 22 * storm_rain_hash(seed + 1);
    double travel = clock * speed + storm_rain_hash(seed + 2) * span;
    double cycle = floor(travel / span);
    float fall = (float)(travel - cycle * span);
    uint32_t drop = seed ^ (uint32_t)(int64_t)cycle * UINT32_C(0x27d4eb2d);
    if (storm_rain_hash(drop + 3) < .20f)
        return;
    BoatVec2 p = { ((float)x - 11.5f + storm_rain_hash(drop + 4) - .5f) * storm.radius / 12,
        ((float)z - 11.5f + storm_rain_hash(drop + 5) - .5f) * storm.radius / 12 };
    if (!upper)
        p = (BoatVec2) { ((float)cell_x + storm_rain_hash(drop + 4)) * 5,
            ((float)cell_z + storm_rain_hash(drop + 5)) * 5 };
    if (boat_vec2_len(p) > storm.radius * .90f)
        return;
    float gust = sinf((float)fmod(clock * .7, 2 * BOAT_PI) + p.x * .017f + p.y * .011f);
    p.x += 4 * gust;
    p = boat_vec2_add(storm.centre, p);
    if (boat_vec2_dist(view->boat.position, p) > 210)
        return;
    float slant = .10f + .22f * storm_rain_hash(drop + 6) + .08f * gust;
    // Fine exposure streaks rather than metre-scale solid bars. Ease their ends into
    // each fall so a new cycle does not pop a full-length streak into the cloud/water.
    float life = fall / span;
    float fade = boat_clamp(fminf(life, 1 - life) * 12, 0, 1);
    float width = (.035f + .045f * storm_rain_hash(drop + 7)) * fade;
    float length = ((upper ? 2.0f : .9f) + 2.2f * storm_rain_hash(drop + 8)) * fade;
    uint8_t brightness = (uint8_t)(185 + 35 * storm_rain_hash(drop + 9));
    if (fade < .05f)
        return;
    draw(context,
        (Transform3D) { .position = { -p.x, top - fall, p.y },
            .rotation = { .05f * gust, 0, -slant },
            .scale = { width, length, width } },
        (BoatColor) { brightness, (uint8_t)(brightness + 17), (uint8_t)(brightness + 30), 255 });
}

// Weather systems, unlike the race's compact travelling squall, are seen from afar.
#define WEATHER_RADIUS 400.0f

WaterfrontSquall boat_view_squall(const BoatWorld *world, double time)
{
    BoatStorm storm = world->water.storm;
    if (storm.radius < WEATHER_RADIUS || storm.height <= 0)
        return (WaterfrontSquall) { 0 };
    BoatVec2 centre = boat_water_storm_centre(storm, time);
    return (WaterfrontSquall) { .centre = { -centre.x, centre.y },
        .radius = storm.radius * 1.2f,
        .base = 200,
        .top = 520,
        .grown = boat_water_storm_grown(storm, time, NULL) };
}

// A travelling world-space squall: its cloud, rain curtain and bolts advertise the physical
// patch from outside it. All animation is a function of the shared race clock.
static void storm_visit(
    const BoatViewState *view, const BoatWorld *world, BoatCourseBoxDraw draw, void *context)
{
    BoatStorm storm = world->water.storm;
    storm.centre = boat_water_storm_centre(storm, view->time);
    if (storm.radius <= 0 || storm.height <= 0
        || boat_water_storm_grown(storm, view->time, NULL) <= 0
        || boat_vec2_dist(view->boat.position, storm.centre) > storm.radius + 350)
        return;
    double clock = view->time - storm.started;
    bool flash = fmod(fmax(0, clock), 9.0) < .16 && clock > 1;
    const float cloud_height = 180;
    BoatColor cloud = flash ? (BoatColor) { 168, 182, 193, 255 } : (BoatColor) { 48, 60, 73, 255 };
    // A weather patch's cloud is in the sky (boat_view_squall).
    for (int z = -1; z <= 1 && storm.radius < WEATHER_RADIUS; ++z)
        for (int x = -1; x <= 1; ++x)
            draw(context,
                (Transform3D) { .position = { -storm.centre.x + (float)x * 52,
                                    cloud_height + (float)((x + z + 4) % 3) * 6,
                                    storm.centre.y + (float)z * 52 },
                    .scale = { 68, 12, 68 } },
                cloud);
    // Jittered, independently cycling drops near the boat, plus a sparse upper curtain.
    // Counts remain bounded below the shared scenery capacity even during lightning.
    for (unsigned z = 0; z < 24; ++z)
        for (unsigned x = 0; x < 24; ++x) {
            if (x < 20 && z < 20)
                storm_rain_drop(view, storm, clock, 32, 30, x, z, false, draw, context);
            if (x % 2 == 0 && z % 2 == 0)
                storm_rain_drop(view, storm, clock, cloud_height - 8, cloud_height - 44, x, z, true,
                    draw, context);
        }
    if (flash) {
        float x = -storm.centre.x - 42;
        float segment = (cloud_height - 4) / 10;
        for (int i = 0; i < 10; ++i)
            draw(context,
                (Transform3D) {
                    .position = { x + (float)(i % 2) * 3,
                        cloud_height - 4 - ((float)i + .5f) * segment, storm.centre.y + 25 },
                    .rotation = { 0, 0, i % 2 ? -.18f : .18f },
                    .scale = { 1.4f, segment + 2, 1.4f } },
                (BoatColor) { 235, 246, 255, 255 });
    }
}

// The body and inset opening share the physical muzzle attachment, including hull roll/pitch.
static void cannon_visit(const Boat *boat, BoatCourseBoxDraw draw, void *context)
{
    Transform3D part = boat_pose_hull(boat);
    // The hull mesh cancels its pose's 1.4 scale: the actual foredeck is about .78 m high.
    // Keep all four flange corners inside that mesh, with its top overlapping the housing.
    part.position = boat_pose_attachment(
        boat, (BoatVec3) { BOAT_CANNON_MUZZLE_SIDE, .78f, -BOAT_CANNON_MUZZLE_FORWARD + .25f });
    part.scale = (BoatVec3) { .40f, .10f, .50f };
    draw(context, part, (BoatColor) { 39, 56, 63, 255 });
    part.position = boat_pose_attachment(boat,
        (BoatVec3) { BOAT_CANNON_MUZZLE_SIDE, BOAT_CANNON_MUZZLE_HEIGHT,
            -BOAT_CANNON_MUZZLE_FORWARD + .25f });
    part.scale = (BoatVec3) { .30f, .25f, .45f };
    draw(context, part, (BoatColor) { 67, 91, 99, 255 });
    part.position = boat_pose_attachment(boat,
        (BoatVec3) { BOAT_CANNON_MUZZLE_SIDE, BOAT_CANNON_MUZZLE_HEIGHT,
            -BOAT_CANNON_MUZZLE_FORWARD + .01f });
    part.scale = (BoatVec3) { .22f, .19f, .03f };
    draw(context, part, (BoatColor) { 24, 50, 61, 255 });
    part.position = boat_combat_cannon_muzzle(boat);
    part.scale = (BoatVec3) { .14f, .14f, .015f };
    draw(context, part, (BoatColor) { 91, 191, 215, 255 });
}

static void torpedo_visit(const BoatCombatObject *t, BoatCourseBoxDraw draw, void *context)
{
    // Overlapping cross-sections round off the body and nose without a needle-like tip.
    static const struct {
        float along;
        BoatVec3 size;
        BoatColor color;
    } parts[] = {
        { -.05f, { .40f, .30f, 1.05f }, { 221, 166, 91, 255 } },
        { -.05f, { .48f, .20f, 1.05f }, { 221, 166, 91, 255 } },
        { .54f, { .36f, .24f, .24f }, { 239, 193, 122, 255 } },
        { .69f, { .22f, .16f, .18f }, { 239, 193, 122, 255 } },
        { -.65f, { .25f, .22f, .20f }, { 56, 78, 80, 255 } },
        { -.73f, { .70f, .07f, .28f }, { 56, 78, 80, 255 } },
        { -.73f, { .07f, .40f, .28f }, { 56, 78, 80, 255 } },
    };
    for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); ++i) {
        BoatVec2 p = boat_vec2_add(t->position, boat_vec2_scale(t->direction, parts[i].along));
        draw(context,
            (Transform3D) { .position = { -p.x, t->height, p.y },
                .rotation = { 0, -atan2f(t->direction.x, -t->direction.y), 0 },
                .scale = parts[i].size },
            parts[i].color);
    }
}

// Cosmetic pieces use the same boxes, depth testing and integer-scaled target on CPU/GPU.
static void combat_visit(
    const BoatViewState *view, const BoatWorld *world, BoatCourseBoxDraw draw, void *context)
{
    const BoatCombat *c = world->combat;
    if (!c || !c->enabled)
        return;
    uint64_t tick = (uint64_t)llround(view->time * BOAT_TICK_HZ);
    for (unsigned i = 0; i < BOAT_COMBAT_BULLETS; ++i) {
        const BoatCombatObject *b = &c->bullets[i];
        if (!b->born || tick < b->born)
            continue;
        if (b->active) {
            // A narrow outlet emits a small cube which opens into the full-sized water packet.
            float size = .14f + .41f * boat_clamp((float)(tick - b->born) / 10, 0, 1);
            draw(context,
                (Transform3D) { .position = { -b->position.x, b->height, b->position.y },
                    .rotation = { 0, -atan2f(b->direction.x, -b->direction.y), 0 },
                    .scale = { size, size, size } },
                tick - b->born < 4 ? (BoatColor) { 218, 244, 250, 255 }
                                   : (BoatColor) { 142, 220, 240, 255 });
        } else if (b->ended && tick - b->ended < 27) {
            // Brief deterministic impact sparkle/splash at the terminal point.
            float age = (float)(tick - b->ended) * BOAT_STEP;
            if (age < .22f)
                for (unsigned k = 0; k < 3; ++k)
                    draw(context,
                        (Transform3D) { .position = { -b->position.x + ((float)k - 1) * age,
                                            b->height + age * (float)(k + 1), b->position.y },
                            .scale = { .14f, .14f, .14f } },
                        (BoatColor) { 230, 239, 222, 255 });
        }
    }
    for (unsigned i = 0; i < BOAT_COMBAT_TORPEDOES; ++i) {
        const BoatCombatObject *t = &c->torpedoes[i];
        if (!t->born || tick < t->born)
            continue;
        if (t->active) {
            torpedo_visit(t, draw, context);
            for (unsigned j = 1; j <= 8; ++j) {
                BoatVec2 p
                    = boat_vec2_sub(t->position, boat_vec2_scale(t->direction, (float)j * .65f));
                float water = boat_water_query_borrowed(&world->water, p, view->time).height;
                draw(context,
                    (Transform3D) { .position = { -p.x, water + .08f, p.y },
                        .scale = { .3f + (float)j * .03f, .1f, .4f } },
                    (BoatColor) { 216, 237, 229, 255 });
            }
        } else if (t->ended && tick - t->ended < 45) {
            float age = (float)(tick - t->ended) * BOAT_STEP;
            for (unsigned j = 0; j < 7; ++j) {
                float angle = (float)j * 2 * BOAT_PI / 7;
                draw(context,
                    (Transform3D) {
                        .position = { -t->position.x + sinf(angle) * age * 5,
                            t->height + sinf(age * 6) * 2, t->position.y + cosf(angle) * age * 5 },
                        .scale = { .3f, .8f, .3f } },
                    (BoatColor) { 224, 242, 235, 255 });
            }
        }
    }
    for (unsigned i = 0; i < BOAT_COMBAT_GRENADES; ++i) {
        const BoatCombatObject *g = &c->grenades[i];
        if (!g->active || tick < g->born)
            continue;
        float age = (float)(tick - g->born) * BOAT_STEP;
        float flight = (float)c->rules.splash_ticks * BOAT_STEP;
        float t = boat_clamp(age / flight, 0, 1);
        BoatVec2 p = boat_vec2_sub(
            g->position, boat_vec2_scale(g->direction, c->rules.grenade_distance * (1 - t)));
        float y = t < 1 ? (1 - t) * g->height + 4 * 5 * t * (1 - t) : .2f;
        BoatColor color = ((tick / 8) % 2) ? (BoatColor) { 255, 92, 54, 255 }
                                           : (BoatColor) { 255, 215, 116, 255 };
        draw(context, (Transform3D) { .position = { -p.x, y, p.y }, .scale = { .45f, .45f, .45f } },
            color);
    }
}

static BoatVec3 rope_point(const BoatWorld *world, BoatVec2 p, double time)
{
    float y = boat_water_query_borrowed(&world->water, p, time).height;
    return (BoatVec3) { -p.x, y + .33f, p.y };
}

// Keep the spacing uniform across the closing link. Only evaluate waves on nearby spans.
static void ocean_visit(const BoatViewState *view, const BoatWorld *world, BoatCourseBoxDraw draw,
    BoatCourseBoxDraw light, void *context)
{
    if (!world->definition->map)
        return;
    const BoatOceanLimit *limit = world->definition->map->ocean;
    BoatVec2 eye = view->boat.position;
    if (!limit || boat_ocean_clearance(limit, eye, NULL) > 400)
        return;
    float length = boat_ocean_length(limit);
    int count = 4 * (int)ceilf(length / 32);
    float spacing = length / (float)count;
    const BoatColor orange = { 255, 87, 18, 255 }, gold = { 255, 201, 49, 255 };
    BoatVec2 p = boat_ocean_point(limit, 0);
    for (int i = 0; i < count; ++i) {
        BoatVec2 next = boat_ocean_point(limit, (float)(i + 1) * spacing);
        if (boat_vec2_dist_sqr(p, eye) <= 400 * 400) {
            BoatVec3 a = rope_point(world, p, view->time), b = rope_point(world, next, view->time);
            BoatVec3 d = boat_vec3_sub(b, a);
            float run = hypotf(d.y, d.z);
            draw(context,
                (Transform3D) { .position = boat_vec3_lerp(a, b, .5f),
                    .rotation = { atan2f(-d.y, d.z), atan2f(d.x, run), 0 },
                    .scale = { .15f, .15f, boat_vec3_len(d) } },
                gold);
            bool tall = i % 4 == 0;
            float size = tall ? 1.65f : .89f;
            draw(context, (Transform3D) { .position = a, .scale = { size, size, size } }, orange);
            if (tall) {
                draw(context,
                    (Transform3D) {
                        .position = { a.x, a.y + 1.6f, a.z }, .scale = { .48f, 1.8f, .48f } },
                    color_raywhite);
                light(context,
                    (Transform3D) {
                        .position = { a.x, a.y + 2.7f, a.z }, .scale = { .8f, .65f, .8f } },
                    orange);
            }
        }
        p = next;
    }
}

static void environment_visit(
    const BoatViewState *view, const BoatWorld *world, BoatCourseBoxDraw draw, void *context)
{
    if (view->race.enabled && world->definition->mapped)
        race_visit(view, &world->resources->map, draw, context);
    marks_visit(view, draw, context);
    storm_visit(view, world, draw, context);
    combat_visit(view, world, draw, context);
    const Boat *boat = &view->boat;
    double time = view->time;
    if (boat_vec2_len_sqr(world->water.current) > 0) {
        for (int x = -24; x <= 24; x += 8)
            for (int z = -48; z <= 48; z += 16) {
                float phase = (float)fmod(time + (float)(x + z + 80) * .11f, 8);
                float fade = sinf(BOAT_PI * phase / 8);
                float center_z = world->definition->mapped ? roundf(boat->position.y / 16) * 16 : 0;
                BoatVec2 p = { x + world->water.current_center, z + center_z };
                BoatVec2 flow = boat_water_current(world->water, p);
                if (boat_vec2_len_sqr(flow) < .01f || fade < .02f)
                    continue;
                p = boat_vec2_add(p, boat_vec2_scale(flow, phase));
                if (world->definition->mapped
                    && !boat_map_physical_water(&world->resources->map, p, .2f))
                    continue;
                float height = boat_water_query(world->water, p, time).height;
                draw(context,
                    (Transform3D) { .position = { -p.x, height + .025f, p.y },
                        .rotation = { 0, atan2f(-flow.x, flow.y), 0 },
                        .scale = { .12f * fade, .015f, 1.5f * fade } },
                    (BoatColor) { 113, 171, 177, 255 });
            }
    }
    BoatVec2 source;
    if (boat_vessel_wake_position(world->water.vessel, time, &source)) {
        float heading = atan2f(world->water.vessel.direction.x, -world->water.vessel.direction.y);
        BoatColor hull = { 41, 75, 99, 255 }, deck = { 221, 224, 209, 255 };
        vessel_box(draw, context, source, heading, (BoatVec3) { 0, .2f, 0 },
            (BoatVec3) { BOAT_VESSEL_BEAM, 2.8f, BOAT_VESSEL_LENGTH }, hull);
        vessel_box(draw, context, source, heading, (BoatVec3) { 0, 2.6f, 0 },
            (BoatVec3) { 9, 2, 28 }, deck);
        vessel_box(draw, context, source, heading, (BoatVec3) { 0, 4.2f, -7 },
            (BoatVec3) { 8, 1.2f, 12 }, deck);
        vessel_box(draw, context, source, heading, (BoatVec3) { 0, 4.4f, -13.05f },
            (BoatVec3) { 7, .6f, .1f }, hull);
        vessel_box(draw, context, source, heading, (BoatVec3) { 0, 5.3f, 8 },
            (BoatVec3) { 2, 3.5f, 3 }, (BoatColor) { 202, 138, 49, 255 });
        for (int side = -1; side <= 1; side += 2)
            for (int z = -11; z <= 11; z += 3)
                vessel_box(draw, context, source, heading, (BoatVec3) { side * 4.55f, 2.8f, z },
                    (BoatVec3) { .1f, .8f, 1.6f }, hull);
    }
    if (boat_water_wake_source(world->water, time, &source)) {
        float height = boat_water_query(world->water, source, time).height;
        draw(context,
            (Transform3D) {
                .position = { -source.x, height + .25f, source.y }, .scale = { 4.2f, .5f, 1.5f } },
            (BoatColor) { 205, 151, 64, 255 });
        draw(context,
            (Transform3D) { .position = { -source.x + .5f, height + .8f, source.y },
                .scale = { 1.4f, .7f, 1.15f } },
            (BoatColor) { 226, 222, 202, 255 });
    }
}

static void environment_draw(void *context, Transform3D transform, BoatColor color)
{
    renderer3d_draw_box(context, transform, color);
}

static void basin_box(void *context, Transform3D transform, BoatColor color)
{
    WaterfrontSceneFrame *frame = context;
    assert(frame->scenery_count < (int)(sizeof(frame->scenery) / sizeof(*frame->scenery)));
    int i = frame->scenery_count++;
    frame->scenery[i].transform = transform;
    frame->scenery[i].color = color;
}

static void marker_light(void *context, Transform3D transform, BoatColor color)
{
    WaterfrontSceneFrame *frame = context;
    basin_box(context, transform, color);
    frame->scenery[frame->scenery_count - 1].emissive = true;
}

static void draw_marker_light(void *context, Transform3D transform, BoatColor color)
{
    renderer3d_draw_emissive_box(context, transform, color);
}

static void basin_scenery(
    const BoatViewState *view, const BoatWorld *world, WaterfrontSceneFrame *frame)
{
    BoatVec2 half = world->definition->half_extent;
    frame->boating_basin = true;
    frame->lamp_count = 0;
    BoatColor quay = { 148, 151, 137, 255 };
    for (int side = -1; side <= 1; side += 2) {
        basin_box(frame,
            (Transform3D) {
                .position = { side * (half.x + 2), 0, 0 }, .scale = { 4, 1.8f, 2 * half.y + 8 } },
            quay);
        basin_box(frame,
            (Transform3D) {
                .position = { 0, 0, side * (half.y + 2) }, .scale = { 2 * half.x, 1.8f, 4 } },
            quay);
        if (!view->course.enabled) {
            basin_box(frame,
                (Transform3D) { .position = { side * 12, .4f, 0 }, .scale = { .8f, 1, .8f } },
                (BoatColor) { 232, 150, 65, 255 });
            basin_box(frame,
                (Transform3D) { .position = { side * 12, 1.1f, 0 }, .scale = { .25f, .5f, .25f } },
                (BoatColor) { 248, 225, 175, 255 });
        }
    }
    if (!boat_world_displaced(world))
        for (int z = -(int)half.y + 4; z < half.y; z += 8)
            for (int x = -(int)half.x + 4; x < half.x; x += 8)
                basin_box(frame,
                    (Transform3D) {
                        .position = { x + (z % 4), .01f, z }, .scale = { 1.3f, .04f, .12f } },
                    (BoatColor) { 62, 132, 142, 255 });
    boat_course_visit(&view->course, basin_box, frame);
    environment_visit(view, world, basin_box, frame);
}

// Live water particles of PRESENTATION as render pieces, at most CAPACITY.
static int pose_particles(const BoatPresentation *presentation, const BoatWorld *world, double time,
    bool include_coast, WaterfrontPlayerParticle *out, int capacity)
{
    int count = 0;
    for (int i = 0; i < BOAT_WATER_PARTICLES && count < capacity; ++i) {
        const BoatWaterParticle *water = &presentation->water[i];
        if (water->lifetime <= 0
            || (world->definition->mapped
                && !boat_map_physical_water(&world->resources->map, water->position, 0)))
            continue;
        float size = water_particle_size(water);
        out[count++] = (WaterfrontPlayerParticle) { .transform
            = water_particle_pose(time, world, water, size),
            .color = water_particle_color(world->definition, water),
            .spray = water->spray };
    }
    if (!include_coast)
        return count;
    for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES && count < capacity; ++i) {
        const BoatWaterParticle *splash = &presentation->coast_splash[i];
        if (splash->lifetime <= 0)
            continue;
        float size = coast_splash_size(splash);
        out[count++] = (WaterfrontPlayerParticle) { .transform
            = water_particle_pose(time, world, splash, size),
            .color = coast_splash_color(splash),
            .spray = true };
    }
    return count;
}

static void draw_skinned_boat(Renderer3D *renderer, const WaterfrontPlayerState *boat)
{
    renderer3d_draw_mesh(renderer, boat_skin_mesh(boat->skin, BOAT_SKIN_HULL), boat->hull);
    renderer3d_draw_mesh(renderer, boat_skin_mesh(boat->skin, BOAT_SKIN_COCKPIT), boat->cabin);
    for (int side = -1; boat_skin_outboards(boat->skin) && side <= 1; side += 2)
        renderer3d_draw_mesh(renderer, boat_skin_mesh(boat->skin, BOAT_SKIN_ENGINE),
            boat_skin_outboard_pose(boat->hull, boat->engine, side));
    BoatFlagMesh flag_storage;
    Mesh3D flag_mesh = boat_flag_skin_mesh(&boat->flag, boat->skin, &flag_storage);
    renderer3d_draw_mesh(renderer, &flag_mesh, (Transform3D) { .scale = { 1, 1, 1 } });
}

// The mirror looks over what the player's own boat carries: a piano must not hide who follows.
static BoatCastView cast_in(const BoatViewState *view, bool mirror)
{
    BoatCastView cast = view->cast;
    if (mirror)
        cast.sails = NULL;
    if (view->mooring.greeter_active && view->mooring.greeter_cast_index >= 0)
        cast.greeting_person = (unsigned)view->mooring.greeter_cast_index + 1u;
    return cast;
}

void boat_scene_frame(const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera camera, WaterfrontSceneFrame *frame)
{
    const Boat *boat = &view->boat;
    double time = view->time;
    _Static_assert(
        BOAT_WATER_PARTICLES + BOAT_COAST_SPLASH_PARTICLES <= WATERFRONT_PLAYER_PARTICLES,
        "Player particle capacity");
    bool map_only
        = world->definition->mapped && !waterfront_map_has_river_kit(world->definition->map);
    if (map_only) {
        WaterfrontLighting light = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
        float clock_hour = 0.0f;
        double glitter_seconds = 0.0;
        if (boat_view_lighting_clock(view, &clock_hour, &glitter_seconds))
            waterfront_lighting_hour(clock_hour, &light);
        *frame = (WaterfrontSceneFrame) { .time = time, .map_only = true, .lighting = light };
    } else
        waterfront_scene_evaluate_ground_scene(
            view->scene, time, world->water, waterfront_kit_ground(world->definition->map), frame);
    frame->camera = boat_view_camera(boat, presentation, world, time, camera);
    frame->breeze = boat_presentation_breeze(presentation, world->definition, time);
    frame->player_active = true;
    frame->hide_player = view->props && view->props->hide_player;
    if (!world->definition->mapped)
        basin_scenery(view, world, frame);
    else
        environment_visit(view, world, basin_box, frame);
    ocean_visit(view, world, basin_box, marker_light, frame);
    frame->player_water = world->water;
    frame->squall = boat_view_squall(world, time);
    WaterfrontPlayerState *p = &frame->player;
    boat_player_pose(view, &presentation->flag, p);
    if (world->combat && world->combat->enabled)
        cannon_visit(boat, basin_box, frame);
    if (waterfront_map_has_river_kit(world->definition->map))
        waterfront_boating_gulls_scene(view->scene, time, p->hull.position,
            (BoatVec3) { -boat->velocity.x, 0, boat->velocity.y }, frame);
    else if (boat_generated_world(world->definition->map))
        boat_archipelago_evaluate(boat_generated_world(world->definition->map), world->water, time,
            p->hull.position, (BoatVec3) { -boat->velocity.x, 0, boat->velocity.y }, view->saltvik,
            view->standings, &view->cast, frame);
    const BoatCastView cast = cast_in(view, camera.rear_view);
    boat_cast_evaluate(&cast, world->water, time, boat, frame);
    boat_archipelago_moorings_evaluate(&view->mooring, &cast, boat, time, frame);
    p->particle_count = pose_particles(
        presentation, world, time, true, p->particles, WATERFRONT_PLAYER_PARTICLES);
}

static int pose_rivals(const BoatRivals *rivals, const BoatWorld *world, double time,
    WaterfrontRivalState out[WATERFRONT_RIVALS])
{
    int count = 0;
    for (unsigned i = 0; rivals && i < rivals->count && i < WATERFRONT_RIVALS; ++i) {
        const BoatRival *rival = &rivals->boats[i];
        static WaterfrontPlayerState pose; // Large; drawing is single-threaded.
        pose = (WaterfrontPlayerState) { 0 };
        boat_player_pose(
            &rival->view, rival->presentation ? &rival->presentation->flag : NULL, &pose);
        WaterfrontRivalState *r = &out[count++];
        *r = (WaterfrontRivalState) {
            .hull = pose.hull, .cabin = pose.cabin, .engine = pose.engine, .skin = pose.skin
        };
        r->flag = pose.flag;
        if (rival->presentation)
            r->particle_count = pose_particles(
                rival->presentation, world, time, false, r->particles, WATERFRONT_RIVAL_PARTICLES);
    }
    return count;
}

void boat_scene_rivals(
    const BoatRivals *rivals, const BoatWorld *world, double time, WaterfrontSceneFrame *frame)
{
    frame->rival_count = pose_rivals(rivals, world, time, frame->rivals);
    if (world->combat && world->combat->enabled)
        for (unsigned i = 0; rivals && i < rivals->count && i < WATERFRONT_RIVALS; ++i)
            cannon_visit(&rivals->boats[i].view.boat, basin_box, frame);
}

void boat_cpu_view_destroy(BoatCpuView *cpu)
{
    boat_water_mesh_cache_destroy(&cpu->water_mesh);
    waterfront_scenery_destroy(&cpu->scenery);
    waterfront_harbor_models_destroy(&cpu->harbor);
}

void boat_cpu_view_release_map(BoatCpuView *cpu) { waterfront_scenery_bind(&cpu->scenery, NULL); }

bool boat_draw(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels, int width, int height,
    const BoatViewState *view, const BoatPresentation *presentation, const BoatWorld *world,
    BoatCamera camera_settings)
{
    return boat_draw_with_ghost(renderer, cpu, pixels, width, height, view, presentation, world,
        camera_settings, NULL, NULL, 0);
}

bool boat_draw_with_ghost(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels, int width,
    int height, const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera camera_settings, const BoatViewState *ghost,
    const BoatFlag *ghost_flag, float opacity)
{
    return boat_draw_scene(renderer, cpu, pixels, width, height, view, presentation, world,
        camera_settings, NULL, ghost, ghost_flag, opacity);
}

float boat_view_overcast(const BoatViewState *view, const BoatWorld *world)
{
    BoatStorm storm = world->water.storm;
    if (storm.radius < WEATHER_RADIUS || storm.height <= 0)
        return 0;
    float distance
        = boat_vec2_dist(view->boat.position, boat_water_storm_centre(storm, view->time));
    float near = storm.radius * .5f, far = storm.radius + 1800;
    float t = boat_clamp((far - distance) / (far - near), 0, 1);
    return BOAT_VIEW_OVERCAST * boat_water_storm_grown(storm, view->time, NULL) * t * t
        * (3 - 2 * t);
}

bool boat_view_lighting_clock(const BoatViewState *view, float *hour, double *glitter_seconds)
{
    if (!view || !view->props || !view->props->lighting_cycle || !hour || !glitter_seconds)
        return false;
    double hours = view->props->lighting_hours;
    double period = view->props->lighting_cycle_seconds;
    double shift = view->props->lighting_shift;
    if (!isfinite(hours) || !isfinite(shift) || !isfinite(period) || !(period > 0))
        return false;
    // Wrap in double before the float cast so a value just below 24 rounds through the same
    // midnight normalization as every explicit hour.
    double wrapped = fmod(hours + shift, 24.0);
    if (wrapped < 0)
        wrapped += 24.0;
    float normalized;
    if (!waterfront_hour_normalize((float)wrapped, &normalized))
        return false;
    double seconds;
    if (!waterfront_glitter_clock(hours, period, &seconds))
        return false;
    *hour = normalized;
    *glitter_seconds = seconds;
    return true;
}

static bool water_visible(void *renderer, BoatVec3 min, BoatVec3 max)
{
    return renderer3d_box_visible(renderer, min, max);
}

static WaterfrontLighting cpu_lighting(const BoatCpuView *cpu, const BoatViewState *view)
{
    WaterfrontLighting lighting;
    // Explicit CPU hour wins over the shared cycle.
    if (cpu->hour_set && waterfront_lighting_hour(cpu->hour, &lighting))
        return lighting;
    float hour = 0;
    double glitter_seconds = 0;
    if (boat_view_lighting_clock(view, &hour, &glitter_seconds)
        && waterfront_lighting_hour(hour, &lighting))
        return lighting;
    return waterfront_lighting(cpu->daylight);
}

static bool draw_cpu_background(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels,
    int width, int height, View3D camera, const BoatWorld *world, double time,
    const WaterfrontLighting *lighting)
{
    if (world->definition->mapped) {
        return waterfront_scenery_bind(&cpu->scenery, world->definition->map)
            && waterfront_draw_boating(renderer, &cpu->scenery, pixels, width, height, camera,
                boat_world_displaced(world), boat_view_squall(world, time), lighting, time);
    }
    BoatVec2 half = world->definition->half_extent;
    // The basin shares the mapped scene's sky, sun direction and CPU light. Its flat water
    // applies the frame water light once with the ordinary CPU shading, exactly as the
    // mapped flat-water path does; displaced water keeps its emissive water-tint path.
    waterfront_sky_draw_at(
        pixels, width, height, camera, boat_view_squall(world, time), lighting, time);
    if (!renderer3d_begin(
            renderer, pixels, width, height, camera, waterfront_lighting_light_direction(lighting)))
        return false;
    renderer->ambient = lighting->cpu_ambient;
    renderer->diffuse = lighting->cpu_direct;
    renderer->tint = lighting->cpu_tint;

    if (!boat_world_displaced(world)) {
        // Water light multiplies the frame tint around the flat body only, matching the
        // mapped path; the body colour itself stays the unchanged water model.
        BoatVec3 tint = renderer->tint;
        renderer->tint = boat_vec3_mul(tint, lighting->water);
        box(renderer, (BoatVec3) { 0, -0.6f, 0 }, (BoatVec3) { 2 * half.x, 1, 2 * half.y },
            (BoatColor) { 36, 107, 125, 255 });
        renderer->tint = tint;
        // Static water marks provide a speed reference.
        for (int z = -(int)half.y + 4; z < half.y; z += 8)
            for (int x = -(int)half.x + 4; x < half.x; x += 8)
                box(renderer, (BoatVec3) { x + (z % 4), -0.08f, z },
                    (BoatVec3) { 1.3f, 0.04f, 0.12f }, (BoatColor) { 62, 132, 142, 255 });
    }
    return true;
}

static bool draw_cpu_waves(Renderer3D *renderer, BoatCpuView *cpu, const BoatWorld *world,
    double time, BoatVec3 water_tint)
{
    const Mesh3D *surface = boat_water_surface_visible(
        &cpu->water_mesh, world->definition->map, world->water, time, water_visible, renderer);
    if (!surface)
        return false;
    renderer->emissive_tint = water_tint;
    renderer3d_draw_emissive_mesh(renderer, surface, (Transform3D) { .scale = { 1, 1, 1 } });
    renderer->emissive_tint = (BoatVec3) { 1, 1, 1 };
    return true;
}

static void draw_cpu_gulls(Renderer3D *renderer, const WaterfrontSceneFrame *frame)
{
    for (int i = 0; i < frame->gull_count; ++i)
        for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part)
            renderer3d_draw_emissive_mesh(
                renderer, waterfront_gull_mesh(part), frame->gulls[i][part]);
}

static bool draw_cpu_river_kit(Renderer3D *renderer, BoatCpuView *cpu, const BoatViewState *view,
    const BoatWorld *world, const WaterfrontLighting *lighting)
{
    const Boat *boat = &view->boat;
    double time = view->time;
    WaterfrontTrafficFrame traffic;
    waterfront_traffic_evaluate_scene(view->scene, world->water, time, &traffic);
    // Wakes and gulls share the frame's unlit tint; navigation lamps keep their own colour.
    renderer->emissive_tint = lighting->unlit;
    waterfront_draw_traffic(renderer, &traffic);
    static WaterfrontHarborFrame harbor; // Large frames stay off the stack (single-threaded).
    waterfront_harbor_evaluate_scene(
        view->scene, world->water, time, waterfront_kit_ground(world->definition->map), &harbor);
    if (!waterfront_draw_harbor(renderer, &cpu->harbor, &harbor))
        return false;
    static WaterfrontSceneFrame birds;
    birds = (WaterfrontSceneFrame) { 0 };
    waterfront_boating_gulls_scene(view->scene, time,
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y },
        (BoatVec3) { -boat->velocity.x, 0, boat->velocity.y }, &birds);
    draw_cpu_gulls(renderer, &birds);
    renderer->emissive_tint = (BoatVec3) { 1, 1, 1 };
    return true;
}

static bool draw_cpu_archipelago(Renderer3D *renderer, BoatCpuView *cpu, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world,
    const BoatGeneratedWorld *generated, bool mirror, const WaterfrontLighting *lighting)
{
    const Boat *boat = &view->boat;
    double time = view->time;
    static WaterfrontSceneFrame life;
    life = (WaterfrontSceneFrame) { 0 };
    life.camera = renderer->camera;
    life.lighting = *lighting;
    life.breeze = boat_presentation_breeze(presentation, world->definition, time);
    boat_archipelago_evaluate(generated, world->water, time,
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y },
        (BoatVec3) { -boat->velocity.x, 0, boat->velocity.y }, view->saltvik, view->standings,
        &view->cast, &life);
    const BoatCastView cast = cast_in(view, mirror);
    boat_cast_evaluate(&cast, world->water, time, boat, &life);
    boat_archipelago_moorings_evaluate(&view->mooring, &cast, boat, time, &life);
    boat_archipelago_lanterns_evaluate(generated, time, &life);
    boat_archipelago_windows_evaluate(generated, &life);
    boat_archipelago_rorbu_windows_evaluate(generated, &life);
    boat_cast_glow(&life);
    renderer->emissive_tint = lighting->unlit;
    waterfront_draw_traffic(renderer, &life.traffic);
    if (!waterfront_draw_harbor(renderer, &cpu->harbor, &life.harbor))
        return false;
    draw_cpu_gulls(renderer, &life);
    renderer->emissive_tint = (BoatVec3) { 1, 1, 1 };
    for (int i = 0; i < life.scenery_count; ++i) {
        if (life.scenery[i].emissive)
            renderer3d_draw_emissive_box(
                renderer, life.scenery[i].transform, life.scenery[i].color);
        else
            renderer3d_draw_box(renderer, life.scenery[i].transform, life.scenery[i].color);
    }
    return true;
}

static void draw_cpu_work_props(
    Renderer3D *renderer, const BoatViewProps *props, const WaterfrontLighting *lighting)
{
    // The working harbour's own geometry, in renderer coordinates (identity transform). Only
    // these solids and the decal take the work ambient floor; restore the frame light after
    // so particles and other geometry keep the shared recipe.
    Transform3D identity = { .scale = { 1, 1, 1 } };
    WaterfrontLighting work = boat_cargo_view_work_lighting(*lighting);
    float ambient = renderer->ambient, diffuse = renderer->diffuse;
    BoatVec3 tint = renderer->tint;
    renderer->ambient = work.cpu_ambient;
    renderer->diffuse = work.cpu_direct;
    renderer->tint = work.cpu_tint;
    if (props->solids)
        renderer3d_draw_mesh(renderer, props->solids, identity);
    if (props->decal)
        renderer3d_draw_mesh(renderer, props->decal, identity);
    renderer->ambient = ambient;
    renderer->diffuse = diffuse;
    renderer->tint = tint;
}

static void draw_cpu_water_particles(
    Renderer3D *renderer, const BoatPresentation *presentation, const BoatWorld *world, double time)
{
    for (int i = 0; i < BOAT_WATER_PARTICLES; ++i) {
        const BoatWaterParticle *p = &presentation->water[i];
        if (p->lifetime <= 0)
            continue;
        if (world->definition->mapped
            && !boat_map_physical_water(&world->resources->map, p->position, 0))
            continue;
        renderer3d_draw_box(renderer, water_particle_pose(time, world, p, water_particle_size(p)),
            water_particle_color(world->definition, p));
    }
    for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i) {
        const BoatWaterParticle *p = &presentation->coast_splash[i];
        if (p->lifetime <= 0)
            continue;
        renderer3d_draw_box(renderer, water_particle_pose(time, world, p, coast_splash_size(p)),
            coast_splash_color(p));
    }
}

static void draw_cpu_basin_walls(Renderer3D *renderer, BoatVec2 half, bool course_enabled)
{
    BoatColor quay = { 148, 151, 137, 255 };
    for (int side = -1; side <= 1; side += 2) {
        box(renderer, (BoatVec3) { side * (half.x + 2), 0, 0 },
            (BoatVec3) { 4, 1.8f, 2 * half.y + 8 }, quay);
        box(renderer, (BoatVec3) { 0, 0, side * (half.y + 2) }, (BoatVec3) { 2 * half.x, 1.8f, 4 },
            quay);
    }
    // Only the basin walls collide in this sketch; markers are visual turning references.
    for (int side = -1; !course_enabled && side <= 1; side += 2) {
        box(renderer, (BoatVec3) { side * 12, 0.4f, 0 }, (BoatVec3) { 0.8f, 1, 0.8f },
            (BoatColor) { 232, 150, 65, 255 });
        box(renderer, (BoatVec3) { side * 12, 1.1f, 0 }, (BoatVec3) { 0.25f, 0.5f, 0.25f },
            (BoatColor) { 248, 225, 175, 255 });
    }
}

static void draw_cpu_boats(Renderer3D *renderer, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, const BoatRivals *rivals,
    const WaterfrontRivalState *others, int other_count, const BoatViewState *ghost,
    const BoatFlag *ghost_flag, float opacity)
{
    static WaterfrontPlayerState player; // Large; drawing is single-threaded.
    player = (WaterfrontPlayerState) { 0 };
    boat_player_pose(view, &presentation->flag, &player);
    if (!view->props || !view->props->hide_player)
        draw_skinned_boat(renderer, &player);
    if (world->combat && world->combat->enabled)
        cannon_visit(&view->boat, environment_draw, renderer);
    for (int i = 0; i < other_count; ++i) {
        const WaterfrontRivalState *r = &others[i];
        player.hull = r->hull;
        player.cabin = r->cabin;
        player.engine = r->engine;
        player.skin = r->skin;
        player.flag = r->flag;
        draw_skinned_boat(renderer, &player);
        if (world->combat && world->combat->enabled)
            cannon_visit(&rivals->boats[i].view.boat, environment_draw, renderer);
    }
    if (ghost && opacity > 0) {
        boat_player_pose(ghost, ghost_flag, &player);
        renderer->ghost_opacity = opacity;
        draw_skinned_boat(renderer, &player);
        renderer->ghost_opacity = 0;
    }
}

static void blend_cpu_overcast(BoatColor *pixels, int width, int height, float overcast)
{
    // The same blend toward the storm light as the GPU's alpha-blended full-frame quad.
    if (overcast > 0) {
        int alpha = (int)(overcast * 255 + .5f);
        BoatColor tint = BOAT_VIEW_STORM_LIGHT;
        for (int i = 0; i < width * height; ++i) {
            BoatColor *c = &pixels[i];
            c->r = (uint8_t)(c->r + ((tint.r - c->r) * alpha + 127) / 255);
            c->g = (uint8_t)(c->g + ((tint.g - c->g) * alpha + 127) / 255);
            c->b = (uint8_t)(c->b + ((tint.b - c->b) * alpha + 127) / 255);
        }
    }
}

bool boat_draw_scene(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels, int width,
    int height, const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera camera_settings, const BoatRivals *rivals,
    const BoatViewState *ghost, const BoatFlag *ghost_flag, float opacity)
{
    const Boat *boat = &view->boat;
    double time = view->time;
    for (int i = 0; i < width * height; ++i)
        pixels[i] = (BoatColor) { 21, 36, 48, 255 };
    View3D camera = boat_view_camera(boat, presentation, world, time, camera_settings);
    WaterfrontLighting lighting = cpu_lighting(cpu, view);
    WaterfrontClearing clearings[WATERFRONT_CLEARINGS];
    cpu->scenery.clearing_count = boat_cast_clearings(&view->cast, clearings);
    cpu->scenery.clearings = clearings;
    const bool drawn
        = draw_cpu_background(renderer, cpu, pixels, width, height, camera, world, time, &lighting);
    cpu->scenery.clearings = NULL;
    cpu->scenery.clearing_count = 0;
    if (!drawn)
        return false;
    if (boat_world_displaced(world) && !draw_cpu_waves(renderer, cpu, world, time, lighting.water))
        return false;
    if (waterfront_map_has_river_kit(world->definition->map)
        && !draw_cpu_river_kit(renderer, cpu, view, world, &lighting))
        return false;
    const BoatGeneratedWorld *generated = boat_generated_world(world->definition->map);
    if (generated
        && !draw_cpu_archipelago(renderer, cpu, view, presentation, world, generated,
            camera_settings.rear_view, &lighting))
        return false;
    if (view->props)
        draw_cpu_work_props(renderer, view->props, &lighting);

    draw_cpu_water_particles(renderer, presentation, world, time);
    // Pose rivals once for both the particles here and the hulls after the course.
    static WaterfrontRivalState others[WATERFRONT_RIVALS]; // Drawing is single-threaded.
    int other_count = pose_rivals(rivals, world, time, others);
    for (int i = 0; i < other_count; ++i)
        for (int k = 0; k < others[i].particle_count; ++k)
            renderer3d_draw_box(
                renderer, others[i].particles[k].transform, others[i].particles[k].color);

    if (!world->definition->mapped)
        draw_cpu_basin_walls(renderer, world->definition->half_extent, view->course.enabled);
    ocean_visit(view, world, environment_draw, draw_marker_light, renderer);
    environment_visit(view, world, environment_draw, renderer);
    boat_course_draw(&view->course, renderer);
    draw_cpu_boats(renderer, view, presentation, world, rivals, others, other_count, ghost,
        ghost_flag, opacity);
    blend_cpu_overcast(pixels, width, height, boat_view_overcast(view, world));
    return true;
}
