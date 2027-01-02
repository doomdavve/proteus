#include "core/boat.h"
#include "core/boat_generated_world.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/boat_model.h"
#include "core/boat_pose.h"
#include "core/boat_steering.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_outer.h"
#include "core/waterfront_traffic.h"

#include <assert.h>
#include <math.h>

// Normalized mass and world units: these are handling parameters, not a calibrated hull.
static const float MAX_ENGINE_ANGLE = 0.55f;
static const float ENGINE_RESPONSE_RATE = 3.5f;
// Overdamped spring return when steering is released; larger values centre faster (1/seconds).
static const float WHEEL_RETURN_RATE = 3.0f;
static const float YAW_INERTIA = 2.2f;
static const float HULL_DRAG_LINEAR = 0.22f;
static const float HULL_DRAG_QUADRATIC = 0.025f;
// Planing is a deliberately simple horizontal handling approximation.  The separate thresholds
// prevent a noisy speed trace from repeatedly changing modes; the state itself is rate-limited.
static const float PLANING_ENTER_SPEED = 6.5f;
static const float PLANING_EXIT_SPEED = 5.0f;
static const float PLANING_RISE_RATE = 0.85f;
static const float PLANING_FALL_RATE = 3.0f;
static const float PLANING_DRAG_MULTIPLIER = 0.62f;
// Let the bow hold a water-relative arc while stern thrust initiates the turn.
// Equal station scaling avoids adding a forward force-centre/yaw feedback term.
static const float PLANING_LATERAL_GRIP_MULTIPLIER = 3.0f;
// Planing redistributes the support reference; it does not add a second cosmetic rotation.
static const float TRIM_TRANSITION_PITCH = 8 * BOAT_DEG2RAD;
static const float TRIM_CRUISE_PITCH = 3 * BOAT_DEG2RAD;
// Normalized mass=1. Six unilateral supports include weight preload, spring and local damping.
static const float GRAVITY = 9.81f;
static const float BUOYANCY_STIFFNESS = 64.0f;
static const float BUOYANCY_DAMPING = 13.0f;
static const float PITCH_INERTIA = 2.0f;
static const float ROLL_INERTIA = .45f;
static const float PLANING_HEIGHT = .05f;
// Modest encounter damping: at cruise the local normal resistance grows by at most 35%.
static const float WAVE_DAMPING_GAIN = .35f;
static const float WAVE_CRUISE_SPEED = 12.0f;
static const float WAVE_SPRAY_ENTRY_SPEED = 1.2f;
static const float WAVE_SPRAY_RESPONSE = 8.0f;
static const float SKEG_RESISTANCE = 0.10f;
// One-way lateral-load coupling into the existing physical roll integration.
static const float TURN_ROLL_LOW_GAIN = .12f;
// Keep ordinary turns below sustained saturation so fading load can unwind the bank.
static const float TURN_ROLL_PLANING_GAIN = .28f;
static const float TURN_ROLL_SPEED_START = 1;
static const float TURN_ROLL_SPEED_FULL = 6;
static const float TURN_ROLL_RESPONSE_SECONDS = .06f;
static const float TURN_ROLL_SCALE = 12 * BOAT_DEG2RAD;
static const float ROLL_GUARD_START = 25 * BOAT_DEG2RAD;
static const float ROLL_GUARD_BLEND = 5 * BOAT_DEG2RAD;
static const float ROLL_GUARD_STIFFNESS = 180;
static const float ROLL_GUARD_DAMPING = 12;
// Arcade tuning: resist uncommanded wake tumbles and recover toward an upright landing.
static const float ARCADE_AIR_ROLL_RESPONSE = 6;
static const float ARCADE_AIR_ROLL_RECOVERY = 12;
static const float ARCADE_WET_ROLL_RECOVERY = 14;
static const float ARCADE_WET_ROLL_DAMPING = 5;
// Landing weight: while a hull lands, supports plunging into the water faster than the free
// entry speed scrub water-relative horizontal speed by the squared excess, so hard and
// bow-first landings cost more while small hops and wave bobbing stay free.
static const float LANDING_SCRUB = .14f;
static const float LANDING_FREE_ENTRY = 2.5f;
// Contact samples form an intentionally simple, forgiving hull footprint.
static const float HULL_BOW = 2.0f;
static const float HULL_STERN = 1.6f;
static const float HULL_HALF_BEAM = .75f;
static const float HULL_SHORE_CLEARANCE = .35f;
// HULL_BOW, HULL_STERN, HULL_HALF_BEAM and YAW_INERTIA, spelled out: MSVC's C rejects const
// variables in a static initializer.
static const BoatHull SPEEDBOAT_HULL = { 2.0f, 1.6f, .75f, 2.2f };
#define HULL_SAMPLES_MAX 32
#define HULL_SIDE_SPACING 2.0f

static const BoatHull *hull_of(const BoatHandling *handling)
{
    return handling && handling->hull ? handling->hull : &SPEEDBOAT_HULL;
}

// Contact samples in hull coordinates (x right, y forward). The speedboat keeps its six: bow and
// stern centres and corners. A longer hull adds side samples at most HULL_SIDE_SPACING apart.
static size_t hull_samples(const BoatHull *hull, float margin, BoatVec2 *out)
{
    float bow = hull->bow + margin, stern = hull->stern + margin, beam = hull->half_beam + margin;
    size_t n = 0;
    out[n++] = (BoatVec2) { 0, bow };
    out[n++] = (BoatVec2) { -beam, bow };
    out[n++] = (BoatVec2) { beam, bow };
    out[n++] = (BoatVec2) { 0, -stern };
    out[n++] = (BoatVec2) { -beam, -stern };
    out[n++] = (BoatVec2) { beam, -stern };
    if (hull == &SPEEDBOAT_HULL)
        return n;
    int sections = (int)ceilf((bow + stern) / HULL_SIDE_SPACING);
    for (int i = 1; i < sections && n + 2 <= HULL_SAMPLES_MAX; ++i) {
        float y = -stern + (bow + stern) * (float)i / (float)sections;
        out[n++] = (BoatVec2) { -beam, y };
        out[n++] = (BoatVec2) { beam, y };
    }
    return n;
}
static const float CONTACT_FRICTION = .15f;
static const float SHORE_RESTITUTION = .90f;
static const float SHORE_FRICTION = .02f;
static const float SHORE_DOCK_SPEED = .5f;
static const float SHORE_BOUNCE_SPEED = 3;
static const float SHORE_TURN_ARM = .70f;
static const float SHORE_EXIT_DAMPING = 6;
static const float SHORE_EXIT_MARGIN = 3;

void boat_reset(Boat *boat) { *boat = (Boat) { .position = { 0, 10 } }; }

void boat_reset_location(Boat *boat, const BoatWorldDefinition *definition)
{
    boat_reset(boat);
    boat->position = definition->spawn;
    const BoatGeneratedWorld *generated = boat_generated_world(definition->map);
    if (generated) {
        boat->position = generated->spawn;
        boat->heading = generated->spawn_heading;
    }
}

typedef struct {
    BoatVec2 local, normal, velocity;
    bool shore;
} HullContact;

static BoatVec2 hull_point(BoatVec2 forward, BoatVec2 right, BoatVec2 position, BoatVec2 local)
{
    return boat_vec2_add(position,
        boat_vec2_add(boat_vec2_scale(forward, local.y), boat_vec2_scale(right, local.x)));
}

static void hull_vertical_bounds(const Boat *boat, const BoatHull *hull, float *bottom, float *top)
{
    // Physical hull plus cabin. Transform all corners so sideways/inverted jumps count.
    // The speedboat keeps its literal 3.6 x 1.5 m so its trace stays bit for bit.
    bool speedboat = hull == &SPEEDBOAT_HULL;
    BoatModelSpec spec = { .length = speedboat ? 3.6f : hull->bow + hull->stern,
        .beam = speedboat ? 1.5f : 2 * hull->half_beam,
        .draft = .35f,
        .freeboard = .35f,
        .cabin_height = .8f };
    Transform3D pose = { .position = { 0, boat->height, 0 },
        .rotation = boat_model_rotation(boat_pose_rotation(boat)),
        .scale = { 1, 1, 1 } };
    boat_model_vertical_bounds(spec, pose, bottom, top);
}

static bool hull_contact(const Boat *boat, const BoatHull *hull, const BoatWorld *world,
    double time, HullContact *contact)
{
    float bottom, top;
    hull_vertical_bounds(boat, hull, &bottom, &top);
    BoatVec2 samples[HULL_SAMPLES_MAX];
    size_t count = hull_samples(hull, 0, samples);
    const BoatGeneratedWorld *generated = boat_generated_world(world->definition->map);
    BoatVec2 forward = { sinf(boat->heading), -cosf(boat->heading) };
    BoatVec2 right = { cosf(boat->heading), sinf(boat->heading) };
    for (size_t i = 0; i < count; ++i) {
        BoatVec2 point = hull_point(forward, right, boat->position, samples[i]);
        BoatVec2 normal = { 0 };
        bool water, shore;
        if (world->definition->mapped) {
            water = boat_map_water_contact(
                &world->resources->map, point, HULL_SHORE_CLEARANCE, &normal);
            shore = !water;
            if (water && waterfront_map_has_river_kit(world->definition->map)
                && waterfront_harbor_contact_height_scene(world->scene, point, HULL_SHORE_CLEARANCE,
                    bottom, top, world->water, time, &normal))
                water = false;
            if (water && generated
                && waterfront_harbor_berths_contact_height_scene(generated->life, point,
                    HULL_SHORE_CLEARANCE, bottom, top, world->water, time, &normal))
                water = false;
        } else {
            BoatVec2 half = world->definition->half_extent;
            water = fabsf(point.x) <= half.x - HULL_SHORE_CLEARANCE
                && fabsf(point.y) <= half.y - HULL_SHORE_CLEARANCE;
            shore = !water;
            if (!water) {
                if (fabsf(point.x) - (half.x - HULL_SHORE_CLEARANCE)
                    > fabsf(point.y) - (half.y - HULL_SHORE_CLEARANCE))
                    normal.x = point.x < 0 ? 1 : -1;
                else
                    normal.y = point.y < 0 ? 1 : -1;
            }
        }
        if (!water) {
            *contact = (HullContact) { .local = samples[i], .normal = normal, .shore = shore };
            return true;
        }
    }
    return false;
}

static void resolve_hull_contact(
    Boat *boat, const BoatHull *hull, BoatVec2 safe_position, HullContact contact)
{
    const float inertia = hull->yaw_inertia;
    const bool shore = contact.shore;
    boat->position = safe_position;
    BoatVec2 forward = { sinf(boat->heading), -cosf(boat->heading) };
    BoatVec2 right = { cosf(boat->heading), sinf(boat->heading) };
    BoatVec2 arm = boat_vec2_add(
        boat_vec2_scale(right, contact.local.x), boat_vec2_scale(forward, contact.local.y));
    // Shore impacts favour a readable bank shot over spinning around a hull corner.
    // Use the same shortened lever for contact speed, effective mass and yaw impulse:
    // this retains the dissipative impulse model rather than adding a free turning kick.
    if (shore)
        arm = boat_vec2_scale(arm, fminf(1, SHORE_TURN_ARM / fmaxf(boat_vec2_len(arm), .001f)));
    BoatVec2 point_velocity = boat_vec2_add(
        boat->velocity, (BoatVec2) { -boat->yaw_velocity * arm.y, boat->yaw_velocity * arm.x });
    float normal_speed
        = boat_vec2_dot(boat_vec2_sub(point_velocity, contact.velocity), contact.normal);
    if (normal_speed < 0) {
        float arm_cross_normal = arm.x * contact.normal.y - arm.y * contact.normal.x;
        // Gentle docking absorbs the impact; firm hits return 70% of normal speed.
        float blend = boat_clamp(
            (-normal_speed - SHORE_DOCK_SPEED) / (SHORE_BOUNCE_SPEED - SHORE_DOCK_SPEED), 0, 1);
        float restitution = shore ? SHORE_RESTITUTION * blend * blend * (3 - 2 * blend)
                                  : BOAT_CONTACT_RESTITUTION;
        float impulse = -(1 + restitution) * normal_speed
            / (1 + arm_cross_normal * arm_cross_normal / inertia);
        boat->velocity = boat_vec2_add(boat->velocity, boat_vec2_scale(contact.normal, impulse));
        boat->yaw_velocity += arm_cross_normal * impulse / inertia;
        // Limit tangential friction by impact strength so shallow scrapes retain momentum.
        float tangent_speed = boat_vec2_dot(boat_vec2_sub(boat->velocity, contact.velocity),
            (BoatVec2) { -contact.normal.y, contact.normal.x });
        float friction
            = fminf(fabsf(tangent_speed), (shore ? SHORE_FRICTION : CONTACT_FRICTION) * impulse);
        boat->velocity = boat_vec2_sub(boat->velocity,
            boat_vec2_scale((BoatVec2) { -contact.normal.y, contact.normal.x },
                copysignf(friction, tangent_speed)));
    }
}

// Keep a disc enclosing every heading inside the convex rope. Its straight sweep
// is safe whenever both endpoints are inside, even as the hull turns.
static float ocean_radius(const BoatHull *hull)
{
    return hypotf(fmaxf(hull->bow, hull->stern), hull->half_beam) + HULL_SHORE_CLEARANCE;
}

static void ease_ocean_approach(Boat *boat, const BoatHull *hull, const BoatOceanLimit *limit)
{
    BoatVec2 inward;
    float gap = boat_ocean_clearance(limit, boat->position, &inward) - ocean_radius(hull);
    // Brake at 6 m/s² (about 43 m from full speed). Ignore sub-millimetre
    // residuals at large world coordinates so a stopped boat stays stopped.
    float cap = gap > .001f ? sqrtf(12 * gap) : 0;
    float excess = -boat_vec2_dot(boat->velocity, inward) - cap;
    if (excess > 0)
        boat->velocity = boat_vec2_add(boat->velocity, boat_vec2_scale(inward, excess));
}

// Catch the final fraction of a tick, curved glancing motion and traffic pushes
// before they can trigger shore restitution. Slide along the new tangent.
static void constrain_ocean(Boat *boat, const BoatHull *hull, const BoatOceanLimit *limit)
{
    if (!limit)
        return;
    BoatVec2 inward;
    float gap = boat_ocean_clearance(limit, boat->position, &inward) - ocean_radius(hull);
    if (gap > 0)
        return;
    boat->position = boat_vec2_add(boat->position, boat_vec2_scale(inward, .001f - gap));
    float outward = -boat_vec2_dot(boat->velocity, inward);
    if (outward > 0)
        boat->velocity = boat_vec2_add(boat->velocity, boat_vec2_scale(inward, outward));
}

// Settle the exaggerated turn while rebounding into open water near a shore.
// Derive this from pose and velocity so prediction/replays need no extra timed state.
// A conservative hull radius covers bow/stern contacts for every handling recipe.
static void damp_shore_exit(Boat *boat, const BoatHull *hull, const BoatWorld *world)
{
    if (fabsf(boat->yaw_velocity) < .001f)
        return;
    float clearance = fmaxf(hull->bow, hull->stern) + hull->half_beam + HULL_SHORE_CLEARANCE
        + SHORE_EXIT_MARGIN;
    BoatVec2 normal = { 0 };
    if (world->definition->mapped) {
        // The ocean apron is open water, so no rebound needs damping here.
        if (boat_ocean_clearance(world->definition->map->ocean, boat->position, NULL) < clearance)
            return;
        if (boat_map_water_contact(&world->resources->map, boat->position, clearance, &normal))
            return;
    } else {
        BoatVec2 half = world->definition->half_extent;
        float x_gap = half.x - fabsf(boat->position.x);
        float z_gap = half.y - fabsf(boat->position.y);
        if (fminf(x_gap, z_gap) >= clearance)
            return;
        if (x_gap < z_gap)
            normal.x = boat->position.x < 0 ? 1 : -1;
        else
            normal.y = boat->position.y < 0 ? 1 : -1;
    }
    float exit_speed = boat_vec2_dot(boat->velocity, normal);
    float blend = boat_clamp(
        (exit_speed - SHORE_DOCK_SPEED) / (SHORE_BOUNCE_SPEED - SHORE_DOCK_SPEED), 0, 1);
    boat->yaw_velocity *= expf(-SHORE_EXIT_DAMPING * blend * BOAT_STEP);
}

static void resolve_traffic(Boat *boat, const BoatHull *hull, const BoatWorld *world, double time)
{
    const BoatGeneratedWorld *generated = boat_generated_world(world->definition->map);
    if (!generated && !waterfront_map_has_river_kit(world->definition->map))
        return;
    const BoatSceneDefinition *scene = generated ? generated->life : world->scene;
    float bottom, top;
    hull_vertical_bounds(boat, hull, &bottom, &top);
    // Separate the full hull footprints, then match contact velocity against the moving hull.
    // Multiple passes cover a rare simultaneous contact without advancing traffic time.
    for (int pass = 0; pass < 4; ++pass) {
        WaterfrontTrafficContact traffic;
        if (!waterfront_traffic_contact_height_scene(scene, boat->position, boat->heading,
                hull->bow, hull->stern, hull->half_beam, bottom, top, world->water, time, &traffic))
            break;
        BoatVec2 previous = boat->position;
        BoatVec2 shifted
            = boat_vec2_add(previous, boat_vec2_scale(traffic.normal, traffic.penetration + .002f));
        resolve_hull_contact(boat, hull, shifted,
            (HullContact) {
                .local = traffic.local, .normal = traffic.normal, .velocity = traffic.velocity });
        constrain_ocean(boat, hull, world->definition->map->ocean);
        HullContact shore;
        if (hull_contact(boat, hull, world, time, &shore))
            resolve_hull_contact(boat, hull, previous, shore);
    }
}

bool boat_scene_clear(const Boat *boat, const BoatWorld *world, const BoatSceneDefinition *scene,
    double time, float margin)
{
    if (!scene)
        return true;
    if (!waterfront_map_has_river_kit(world->definition->map))
        return !boat_scene_has_content(scene);
    float bottom, top;
    hull_vertical_bounds(boat, &SPEEDBOAT_HULL, &bottom, &top);
    BoatVec2 forward = { sinf(boat->heading), -cosf(boat->heading) };
    BoatVec2 right = { cosf(boat->heading), sinf(boat->heading) };
    const float clearance = HULL_SHORE_CLEARANCE + (margin > 0 ? margin : 0);
    const BoatVec2 samples[] = { { 0, HULL_BOW }, { -HULL_HALF_BEAM, HULL_BOW },
        { HULL_HALF_BEAM, HULL_BOW }, { 0, -HULL_STERN }, { -HULL_HALF_BEAM, -HULL_STERN },
        { HULL_HALF_BEAM, -HULL_STERN } };
    for (size_t i = 0; i < sizeof(samples) / sizeof(*samples); ++i) {
        BoatVec2 point = hull_point(forward, right, boat->position, samples[i]);
        BoatVec2 normal = { 0 };
        if (waterfront_harbor_contact_height_scene(
                scene, point, clearance, bottom, top, world->water, time, &normal))
            return false;
    }
    WaterfrontTrafficContact contact;
    return !waterfront_traffic_contact_height_scene(scene, boat->position, boat->heading,
        HULL_BOW + (margin > 0 ? margin : 0), HULL_STERN + (margin > 0 ? margin : 0),
        HULL_HALF_BEAM + (margin > 0 ? margin : 0), bottom, top, world->water, time, &contact);
}

bool boat_pair_contact(const Boat *a, const Boat *b, BoatPairContact *contact)
{
    float low_a, high_a, low_b, high_b;
    hull_vertical_bounds(a, &SPEEDBOAT_HULL, &low_a, &high_a);
    hull_vertical_bounds(b, &SPEEDBOAT_HULL, &low_b, &high_b);
    if (low_a > high_b || low_b > high_a)
        return false;
    BoatVec2 forward[2]
        = { { sinf(a->heading), -cosf(a->heading) }, { sinf(b->heading), -cosf(b->heading) } };
    BoatVec2 right[2]
        = { { cosf(a->heading), sinf(a->heading) }, { cosf(b->heading), sinf(b->heading) } };
    BoatVec2 center[2] = { boat_vec2_add(a->position, boat_vec2_scale(forward[0], .2f)),
        boat_vec2_add(b->position, boat_vec2_scale(forward[1], .2f)) };
    BoatVec2 delta = boat_vec2_sub(center[0], center[1]);
    BoatVec2 normal = { 0 };
    float depth = INFINITY;
    for (int axis = 0; axis < 4; ++axis) {
        BoatVec2 n = axis % 2 ? right[axis / 2] : forward[axis / 2];
        float radius = 0;
        for (int hull = 0; hull < 2; ++hull)
            radius += 1.8f * fabsf(boat_vec2_dot(n, forward[hull]))
                + HULL_HALF_BEAM * fabsf(boat_vec2_dot(n, right[hull]));
        float distance = boat_vec2_dot(delta, n);
        float overlap = radius - fabsf(distance);
        if (overlap <= 0)
            return false;
        if (overlap < depth) {
            depth = overlap;
            normal = boat_vec2_scale(n, distance < 0 ? -1 : 1);
        }
    }
    BoatVec2 point = boat_vec2_scale(boat_vec2_add(center[0], center[1]), .5f);
    *contact = (BoatPairContact) { .normal = normal,
        .arm_a = boat_vec2_sub(point, a->position),
        .arm_b = boat_vec2_sub(point, b->position),
        .depth = depth };
    return true;
}

float boat_pair_speed(const Boat *a, const Boat *b, BoatPairContact contact)
{
    BoatVec2 arm_a = contact.arm_a, arm_b = contact.arm_b;
    BoatVec2 va = boat_vec2_add(
        a->velocity, (BoatVec2) { -a->yaw_velocity * arm_a.y, a->yaw_velocity * arm_a.x });
    BoatVec2 vb = boat_vec2_add(
        b->velocity, (BoatVec2) { -b->yaw_velocity * arm_b.y, b->yaw_velocity * arm_b.x });
    return boat_vec2_dot(boat_vec2_sub(va, vb), contact.normal);
}

float boat_pair_impulse(BoatPairContact contact, float mass_a, float mass_b, float change)
{
    assert(mass_a > 0 && mass_b > 0);
    float inverse_a = 1 / mass_a, inverse_b = 1 / mass_b;
    float inverse_sum = inverse_a + inverse_b;
    BoatVec2 normal = contact.normal, arm_a = contact.arm_a, arm_b = contact.arm_b;
    float ca = arm_a.x * normal.y - arm_a.y * normal.x;
    float cb = arm_b.x * normal.y - arm_b.y * normal.x;
    return change
        / (inverse_sum + ca * ca * inverse_a / YAW_INERTIA + cb * cb * inverse_b / YAW_INERTIA);
}

void boat_pair_apply(Boat *a, float mass_a, Boat *b, float mass_b, BoatPairContact contact,
    float impulse, float separation)
{
    assert(mass_a > 0 && mass_b > 0);
    float inverse_a = 1 / mass_a, inverse_b = 1 / mass_b;
    float inverse_sum = inverse_a + inverse_b;
    BoatVec2 normal = contact.normal, arm_a = contact.arm_a, arm_b = contact.arm_b;
    if (impulse != 0) {
        float ca = arm_a.x * normal.y - arm_a.y * normal.x;
        float cb = arm_b.x * normal.y - arm_b.y * normal.x;
        a->velocity = boat_vec2_add(a->velocity, boat_vec2_scale(normal, impulse * inverse_a));
        b->velocity = boat_vec2_sub(b->velocity, boat_vec2_scale(normal, impulse * inverse_b));
        a->yaw_velocity += ca * impulse * inverse_a / YAW_INERTIA;
        b->yaw_velocity -= cb * impulse * inverse_b / YAW_INERTIA;
    }
    if (separation != 0) {
        float shift = (contact.depth + .002f) * separation;
        a->position
            = boat_vec2_add(a->position, boat_vec2_scale(normal, shift * inverse_a / inverse_sum));
        b->position
            = boat_vec2_sub(b->position, boat_vec2_scale(normal, shift * inverse_b / inverse_sum));
    }
}

bool boat_collide_pair(Boat *a, float mass_a, Boat *b, float mass_b)
{
    assert(mass_a > 0 && mass_b > 0);
    BoatPairContact contact;
    if (!boat_pair_contact(a, b, &contact))
        return false;
    float speed = boat_pair_speed(a, b, contact);
    float impulse = speed < 0
        ? boat_pair_impulse(contact, mass_a, mass_b, -(1 + BOAT_CONTACT_RESTITUTION) * speed)
        : 0;
    boat_pair_apply(a, mass_a, b, mass_b, contact, impulse, 1);
    return true;
}

bool boat_hull_clear(const Boat *boat, const BoatWorld *world, double time)
{
    HullContact contact;
    return !hull_contact(boat, &SPEEDBOAT_HULL, world, time, &contact);
}

bool boat_handling_clear(
    const Boat *boat, const BoatWorld *world, const BoatHandling *handling, double time)
{
    HullContact contact;
    return !hull_contact(boat, hull_of(handling), world, time, &contact);
}

float boat_handling_wake(const BoatHandling *handling)
{
    return handling && handling->wake_scale > 0 ? handling->wake_scale : 1;
}

static float handling_support_fore(const BoatHandling *handling)
{
    return handling && handling->support_fore > 0 ? handling->support_fore : 1.4f;
}

static float handling_support_across(const BoatHandling *handling)
{
    return handling && handling->support_across > 0 ? handling->support_across : .65f;
}

static float handling_engine_arm(const BoatHandling *handling)
{
    return handling && handling->engine_arm > 0 ? handling->engine_arm : BOAT_ENGINE_ARM;
}

static BoatWakeStern wake_stern_with(const Boat *boat, const BoatWorld *world, double time,
    float engine_arm, float support_fore, float support_across)
{
    BoatVec3 p = boat_pose_attachment(boat, (BoatVec3) { 0, 0, engine_arm });
    BoatPoseMotion motion = boat_pose_motion(boat, (BoatVec3) { 0, 0, engine_arm });
    BoatWaterSample water = boat_water_query(world->water, (BoatVec2) { -p.x, p.z }, time);
    double wet = 0;
    float trim = 4 * boat->planing * (1 - boat->planing) * TRIM_TRANSITION_PITCH
        + boat->planing * TRIM_CRUISE_PITCH;
    for (int side = -1; side <= 1; side += 2) {
        BoatVec3 q
            = boat_pose_attachment(boat, (BoatVec3) { side * support_across, 0, support_fore });
        BoatWaterSample s = boat_water_query(world->water, (BoatVec2) { -q.x, q.z }, time);
        float support = GRAVITY / 6
            + BUOYANCY_STIFFNESS / 6
                * (s.height + PLANING_HEIGHT * boat->planing - support_fore * sinf(trim) - q.y);
        wet += .5 * boat_clamp(support / (GRAVITY / 6), 0, 1);
    }
    return (BoatWakeStern) { -p.x, p.z, -motion.velocity.x - water.velocity.x,
        motion.velocity.z - water.velocity.z, wet };
}

BoatWakeStern boat_wake_stern(const Boat *boat, const BoatWorld *world, double time)
{
    return wake_stern_with(boat, world, time, BOAT_ENGINE_ARM, 1.4f, .65f);
}

// Use the same six support locations and preload as buoyancy, rather than stern dryness.
static float hull_wet(
    const Boat *boat, const BoatWorld *world, double time, float support_fore, float support_across)
{
    float trim = 4 * boat->planing * (1 - boat->planing) * TRIM_TRANSITION_PITCH
        + boat->planing * TRIM_CRUISE_PITCH;
    int wet = 0;
    for (int end = -1; end <= 1; ++end) {
        for (int side = -1; side <= 1; side += 2) {
            float fore = end * support_fore;
            BoatVec3 point
                = boat_pose_attachment(boat, (BoatVec3) { side * support_across, 0, -fore });
            BoatWaterSample water
                = boat_water_query(world->water, (BoatVec2) { -point.x, point.z }, time);
            float depth = water.height + PLANING_HEIGHT * boat->planing + fore * sinf(trim)
                + GRAVITY / BUOYANCY_STIFFNESS - point.y;
            wet += depth > 0;
        }
    }
    return wet / 6.0f;
}

static void motion_step(Boat *boat, float wet)
{
    if (boat->motion_state == BOAT_CAPSIZED)
        return; // Latched until an explicit reset; waves still move the hull.
    if (wet == 0) {
        boat->dry_time += BOAT_STEP;
        boat->inverted_contact_time = 0;
        boat->landing_time = 0;
        if (boat->dry_time >= .05f)
            boat->motion_state = BOAT_AIRBORNE;
    } else {
        if (boat->motion_state == BOAT_AIRBORNE) {
            boat->motion_state = BOAT_LANDING;
            boat->landing_time = .35f;
            ++boat->landings;
        }
        boat->dry_time = 0;
        boat->landing_time = fmaxf(0, boat->landing_time - BOAT_STEP);
        if (boat->landing_time == 0)
            boat->motion_state = BOAT_WATERBORNE;
        // World-up dot product handles either flip axis and any number of rotations.
        boat->inverted_contact_time
            = boat_pose_up(boat) < -.25f ? boat->inverted_contact_time + BOAT_STEP : 0;
        if (boat->inverted_contact_time >= .6f) {
            boat->motion_state = BOAT_CAPSIZED;
            boat->throttle = boat->engine_response = 0;
        }
    }
}

static void buoyancy_step(Boat *boat, const BoatHull *hull, const BoatHandling *handling,
    const BoatWorld *world, double time, float turn_moment)
{
    float support_fore = handling_support_fore(handling);
    float support_across = handling_support_across(handling);
    float pitch_inertia
        = handling && handling->pitch_inertia > 0 ? handling->pitch_inertia : PITCH_INERTIA;
    float roll_inertia
        = handling && handling->roll_inertia > 0 ? handling->roll_inertia : ROLL_INERTIA;
    float wave_yaw_inertia
        = handling && (handling->support_fore > 0 || handling->support_across > 0)
        ? hull->yaw_inertia
        : YAW_INERTIA;
    float trim = 4 * boat->planing * (1 - boat->planing) * TRIM_TRANSITION_PITCH
        + boat->planing * TRIM_CRUISE_PITCH;
    float bank = remainderf(boat->roll, 2 * BOAT_PI);
    float excess = fmaxf(fabsf(bank) - ROLL_GUARD_START, 0);
    float guard_mix = boat_clamp(excess / ROLL_GUARD_BLEND, 0, 1);
    guard_mix = guard_mix * guard_mix * (3 - 2 * guard_mix);
    float guard = -ROLL_GUARD_STIFFNESS * excess * copysignf(1, bank)
        - ROLL_GUARD_DAMPING * guard_mix * boat->roll_velocity;
    float wet = hull_wet(boat, world, time, support_fore, support_across);
    // The ordinary turn guard belongs to wet, upright turns. Arcade air control is separate
    // below; both use wrapped angles so complete rotations do not accumulate spring torque.
    float upright = boat_clamp((boat_pose_up(boat) - .5f) / .25f, 0, 1);
    guard *= (wet > 0) * upright * (boat->motion_state != BOAT_CAPSIZED);
    if (handling && handling->open_rail && wet > 0 && boat->motion_state != BOAT_CAPSIZED) {
        // A rising face lifts the exposed side. Project the surface gradient onto the
        // hull's local +X (opposite simulation right). A head sea contributes no heel.
        // It is for the sea: a small boat that passes may rock this one but not roll it over.
        BoatWater sea = world->water;
        sea.crowd = NULL;
        BoatWaterSample face = boat_water_query_borrowed(&sea, boat->position, time);
        float slope = (face.normal.x * cosf(boat->heading) + face.normal.z * sinf(boat->heading))
            / face.normal.y;
        float steepness = boat_clamp((fabsf(slope) - .25f) / .35f, 0, 1);
        float rise = boat_clamp(face.velocity.y / 3, 0, 1);
        float moment = copysignf(16 * steepness * rise, slope);
        if (face.breaking_lip > 0) {
            // The lip strikes the windward rail. Turning the bow or stern into
            // the swell removes its leverage, even at full throttle.
            BoatVec2 wind = boat_water_swell_wind(&world->water, time, NULL);
            float beam = wind.x * cosf(boat->heading) + wind.y * sinf(boat->heading);
            float leverage = boat_clamp((fabsf(beam) - .55f) / .35f, 0, 1);
            moment += copysignf(26 * face.breaking_lip * leverage, beam);
        }
        // Keep the wet and airborne recovery below. The wave can overcome it, but only
        // sustained inverted contact in motion_step can actually latch a capsize.
        guard = 0;
        turn_moment += moment * boat_clamp(boat_pose_up(boat) + .4f, 0, 1);
    }
    float acceleration = -GRAVITY, pitch_torque = 0, roll_torque = turn_moment + guard;
    if (world->water.objects && boat->motion_state != BOAT_CAPSIZED) {
        float recovery = boat_clamp((boat_pose_up(boat) + .2f) / .7f, 0, 1);
        if (wet == 0) {
            // Steering retains modest yaw, but cannot command a roll. Automatic recovery
            // stays identical for keyboard and held-wheel mouse turns, including wake takeoff.
            roll_torque += roll_inertia
                * (-ARCADE_AIR_ROLL_RESPONSE * boat->roll_velocity
                    - ARCADE_AIR_ROLL_RECOVERY * recovery * sinf(bank));
            pitch_torque
                += pitch_inertia * (-5 * recovery * sinf(boat->pitch) - 3 * boat->pitch_velocity);
        } else {
            // Recover further into a sideways landing, but leave an inverted hull capsizable.
            float upset = boat_clamp((fabsf(bank) - 15 * BOAT_DEG2RAD) / (15 * BOAT_DEG2RAD), 0, 1);
            roll_torque += roll_inertia * recovery
                * (-ARCADE_WET_ROLL_RECOVERY * upset * sinf(bank)
                    - ARCADE_WET_ROLL_DAMPING * boat->roll_velocity);
        }
    }
    float sp = sinf(boat->pitch), cp = cosf(boat->pitch);
    float sr = sinf(boat->roll), cr = cosf(boat->roll);
    BoatVec3 wave_force = { 0 };
    float wave_yaw = 0, bow_entry = 0, plunge = 0;
    bool waves = boat_world_displaced(world);
    for (int end = -1; end <= 1; ++end) {
        for (int side = -1; side <= 1; side += 2) {
            float fore = end * support_fore, across = side * support_across;
            BoatVec3 point = boat_pose_attachment(boat, (BoatVec3) { across, 0, -fore });
            BoatWaterSample water
                = boat_water_query(world->water, (BoatVec2) { -point.x, point.z }, time);
            // Exact vertical Jacobians of local roll, then pitch; heading leaves Y unchanged.
            float jp = fore * cp - across * sr * sp;
            float jr = across * cr * cp;
            float speed = boat->vertical_velocity + jp * boat->pitch_velocity
                + jr * boat->roll_velocity - water.velocity.y;
            float support_height
                = water.height + PLANING_HEIGHT * boat->planing + fore * sinf(trim);
            float force = GRAVITY / 6 + BUOYANCY_STIFFNESS / 6 * (support_height - point.y);
            float entry = fmaxf(0, -speed - LANDING_FREE_ENTRY);
            if (force > 0)
                plunge += entry * entry / 6;
            if (waves) {
                BoatPoseMotion motion = boat_pose_motion(boat, (BoatVec3) { across, 0, -fore });
                BoatVec3 velocity = { -motion.velocity.x, motion.velocity.y, motion.velocity.z };
                BoatVec3 relative = boat_vec3_sub(velocity, water.velocity);
                float travel = hypotf(relative.x, relative.z);
                float damping = BUOYANCY_DAMPING / 6
                    * (1 + WAVE_DAMPING_GAIN * boat_clamp(travel / WAVE_CRUISE_SPEED, 0, 1));
                BoatVec3 resistance = boat_water_resistance(water, velocity, damping, force);
                BoatVec3 rendered = { -resistance.x, resistance.y, resistance.z };
                wave_force = boat_vec3_add(wave_force, resistance);
                pitch_torque += boat_vec3_dot(rendered, motion.pitch);
                roll_torque += boat_vec3_dot(rendered, motion.roll);
                wave_yaw += boat_vec3_dot(rendered, motion.yaw);
                if (end == 1 && force > 0)
                    bow_entry += .5f * fmaxf(0, -boat_vec3_dot(relative, water.normal));
                force = fmaxf(0, force); // Hydrostatic support; damping is applied as a 3D force.
            } else {
                // Retain the accepted C2 flat-water support and damping exactly.
                if (force > 0)
                    force = fmaxf(0, force - BUOYANCY_DAMPING / 6 * speed);
                else
                    force = 0;
            }
            acceleration += force;
            pitch_torque += jp * force;
            roll_torque += jr * force;
        }
    }
    boat->velocity.x += wave_force.x * BOAT_STEP;
    boat->velocity.y += wave_force.z * BOAT_STEP;
    if (boat->motion_state == BOAT_LANDING && plunge > 0) {
        BoatVec2 flow = boat_water_current(world->water, boat->position);
        BoatVec2 relative = boat_vec2_sub(boat->velocity, flow);
        float keep = expf(-LANDING_SCRUB * plunge * BOAT_STEP);
        boat->velocity = boat_vec2_add(flow, boat_vec2_scale(relative, keep));
    }
    boat->yaw_velocity += wave_yaw / wave_yaw_inertia * BOAT_STEP;
    acceleration += wave_force.y;
    float spray_target = boat_clamp(bow_entry / WAVE_SPRAY_ENTRY_SPEED, 0, 1);
    boat->wave_spray = waves
        ? boat_lerp(boat->wave_spray, spray_target, 1 - expf(-WAVE_SPRAY_RESPONSE * BOAT_STEP))
        : 0;
    boat->vertical_velocity += acceleration * BOAT_STEP;
    boat->pitch_velocity += pitch_torque / pitch_inertia * BOAT_STEP;
    boat->roll_velocity += roll_torque / roll_inertia * BOAT_STEP;
    boat->height += boat->vertical_velocity * BOAT_STEP;
    boat->pitch += boat->pitch_velocity * BOAT_STEP;
    boat->roll += boat->roll_velocity * BOAT_STEP;
}

const BoatHandling boat_handling_speedboat = { .thrust = 11.0f };
const BoatHandling boat_handling_explorer = { .thrust = 18.0f };
const BoatHandling boat_handling_cabin = { .thrust = 4.45f };
// GH3: a 15 x 4.2 m open canal boat (dimensions estimated from its 73-92 seats; no published
// figures). Low thrust for about 4 m/s (8 knots) flat out, and a long hull's yaw inertia.
static const BoatHull GRODAN_HULL = { 7.6f, 7.4f, 2.1f, 30 };
const BoatHandling boat_handling_grodan = { .thrust = 1.45f, .hull = &GRODAN_HULL };

void boat_step(Boat *boat, BoatWorld *world, double now, BoatInput input)
{
    boat_step_handling(boat, world, now, input, &boat_handling_speedboat);
}

static float handling_response(const BoatHandling *handling)
{
    return handling && handling->response > 0 ? handling->response : 1;
}

static void helm_step(Boat *boat, BoatInput input, const BoatHandling *handling)
{
    // Time at the helm passes this much faster.
    const float step = BOAT_STEP * handling_response(handling);
    float wheel_change = input.steering_rate;
    float throttle_change = input.throttle_rate;
    float max_angle = handling && handling->max_engine_angle > 0 ? handling->max_engine_angle
                                                                 : MAX_ENGINE_ANGLE;
    if (boat->motion_state == BOAT_CAPSIZED || (handling && handling->moored))
        throttle_change = 0;
    if (handling && handling->moored) {
        wheel_change = 0;
        boat->throttle = 0;
        boat->engine_response = 0;
    }
    // One second from centre to either lock. Countersteering spends only 1/3 second
    // unwinding full lock; any time left in this tick uses the normal turn-in rate.
    // Splitting at centre keeps the faster rate from overshooting into the new turn.
    if (wheel_change != 0) {
        float rate = boat_clamp(wheel_change, -1, 1);
        float remaining = step;
        if (rate * boat->wheel < 0) {
            float unwind = fminf(remaining, fabsf(boat->wheel / rate) / BOAT_WHEEL_UNWIND_RATE);
            boat->wheel += rate * BOAT_WHEEL_UNWIND_RATE * unwind;
            remaining -= unwind;
        }
        boat->wheel = boat_clamp(boat->wheel + rate * remaining, -1, 1);
    } else {
        boat->wheel *= expf(-WHEEL_RETURN_RATE * step);
        if (fabsf(boat->wheel) < 0.001f)
            boat->wheel = 0;
    }
    // Fast command travel through neutral; integrate on fixed ticks, not keyboard repeat.
    boat->throttle = boat_clamp(boat->throttle
            + boat_clamp(throttle_change, -1, 1) * BOAT_THROTTLE_COMMAND_RATE * BOAT_STEP,
        -1, 1);
    float engine_target = boat->throttle;
    boat->engine_response += boat_clamp(engine_target - boat->engine_response,
        -ENGINE_RESPONSE_RATE * step, ENGINE_RESPONSE_RATE * step);
    // The outboard follows the wheel as it turns or springs back to centre.
    float target_angle = boat->wheel * max_angle;
    boat->engine_angle += boat_clamp(target_angle - boat->engine_angle, -2 * step, 2 * step);
}

static void planing_step(Boat *boat, const BoatHandling *handling, float wet, float along)
{
    float planing_enter
        = handling && handling->planing_enter > 0 ? handling->planing_enter : PLANING_ENTER_SPEED;
    float planing_exit
        = handling && handling->planing_exit > 0 ? handling->planing_exit : PLANING_EXIT_SPEED;
    // Only forward water-relative motion can establish plane (disabled for displacement hulls).
    float planing_target = 0;
    if (!(handling && handling->displacement) && wet > 0
        && along > (boat->planing > 0 ? planing_exit : planing_enter))
        planing_target = 1;
    float planing_rate = planing_target > boat->planing ? PLANING_RISE_RATE : PLANING_FALL_RATE;
    boat->planing = boat_clamp(boat->planing
            + boat_clamp(planing_target - boat->planing, -planing_rate * BOAT_STEP,
                planing_rate * BOAT_STEP),
        0, 1);
}

// Horizontal forces also supply the lateral load for banking before contacts.
typedef struct {
    BoatVec2 force;
    float torque;
    float side_load;
} HullLoads;

typedef struct {
    BoatVec2 forward, right;
    float along;
    float wet;
    float engine_arm;
    float propulsion;
    float yaw; // As the water meets it: a hull of twice the response turns twice as fast for it.
} HullFlow;

static HullLoads engine_loads(const Boat *boat, const BoatHandling *handling, HullFlow flow)
{
    float along = flow.along;
    float response = boat->engine_response;
    // S4 hook: reserve precision-speed cap prevents stranding while keeping gentle steering.
    if (handling && handling->precision_active && handling->precision_speed > 0 && response > 0
        && along > handling->precision_speed) {
        float headroom = boat_clamp(
            (handling->precision_speed * 1.15f - along) / (handling->precision_speed * .15f), 0, 1);
        response *= headroom;
    }
    BoatVec2 force = boat_vec2_scale(
        boat_pose_thrust_direction(boat), handling->thrust * response * flow.propulsion);
    float side_load = boat_vec2_dot(force, flow.right);
    // A portward stern force produces starboard yaw.
    return (HullLoads) {
        .force = force, .torque = -flow.engine_arm * side_load, .side_load = side_load
    };
}

static void add_hull_resistance(HullLoads *loads, const Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, HullFlow water)
{
    BoatVec2 forward = water.forward;
    BoatVec2 right = water.right;
    float along = water.along;
    float drag_linear
        = handling && handling->drag_linear > 0 ? handling->drag_linear : HULL_DRAG_LINEAR;
    float drag_quadratic
        = handling && handling->drag_quadratic > 0 ? handling->drag_quadratic : HULL_DRAG_QUADRATIC;
    float station_arm
        = handling && handling->support_fore > 0 ? handling->support_fore * (1.2f / 1.4f) : 1.2f;
    float drag_multiplier = boat_lerp(1, PLANING_DRAG_MULTIPLIER, boat->planing);
    float drag = drag_multiplier * (drag_linear + drag_quadratic * fabsf(along)) * along;
    loads->force = boat_vec2_sub(loads->force, boat_vec2_scale(forward, drag * water.wet));
    // Two hull stations resist their own lateral water velocity, including rotation.
    // This produces both lateral grip and yaw damping rather than prescribing a turn rate.
    for (int end = -1; end <= 1; end += 2) {
        float arm = end * station_arm;
        BoatVec2 station = boat_vec2_add(boat->position, boat_vec2_scale(forward, arm));
        BoatVec2 flow = boat_water_current(world->water, station);
        float lateral_speed
            = boat_vec2_dot(boat_vec2_sub(boat->velocity, flow), right) + water.yaw * arm;
        float grip = 0.7f + 0.055f * fabsf(along) + 0.10f * fabsf(lateral_speed);
        grip *= boat_lerp(1, PLANING_LATERAL_GRIP_MULTIPLIER, boat->planing);
        if (handling && handling->lateral_grip > 0)
            grip *= handling->lateral_grip;
        float lateral_force = -grip * lateral_speed * water.wet;
        loads->force = boat_vec2_add(loads->force, boat_vec2_scale(right, lateral_force));
        loads->torque += arm * lateral_force;
        loads->side_load += lateral_force;
    }
}

static void add_skeg_resistance(
    HullLoads *loads, const Boat *boat, const BoatWorld *world, HullFlow flow)
{
    BoatVec2 forward = flow.forward;
    BoatVec2 right = flow.right;
    float engine_arm = flow.engine_arm;
    // Outboard point velocity is relative to its local flow, including stern rotation.
    // The submerged outboard resists flow across its angled plane. Apply both components of
    // this force and its stern torque: it can redirect a coast, but cannot add kinetic energy.
    BoatVec2 stern_velocity = boat_vec2_sub(
        boat_vec2_sub(boat->velocity,
            boat_water_current(
                world->water, boat_vec2_sub(boat->position, boat_vec2_scale(forward, engine_arm)))),
        boat_vec2_scale(right, engine_arm * flow.yaw));
    BoatVec2 skeg_normal = boat_vec2_add(boat_vec2_scale(right, cosf(boat->engine_angle)),
        boat_vec2_scale(forward, sinf(boat->engine_angle)));
    float cross_flow = boat_vec2_dot(stern_velocity, skeg_normal);
    BoatVec2 skeg_force = boat_vec2_scale(skeg_normal,
        -SKEG_RESISTANCE * boat_vec2_len(stern_velocity) * cross_flow * flow.propulsion);
    loads->force = boat_vec2_add(loads->force, skeg_force);
    loads->torque -= engine_arm * boat_vec2_dot(skeg_force, right);
    loads->side_load += boat_vec2_dot(skeg_force, right);
}

static float turn_roll_step(
    Boat *boat, float along, float side_load, float support_across, float wet)
{
    // Snapshot water-relative forces before contacts; exclude drag and water-normal resistance.
    float forward_mix = boat_clamp(
        (along - TURN_ROLL_SPEED_START) / (TURN_ROLL_SPEED_FULL - TURN_ROLL_SPEED_START), 0, 1);
    forward_mix = forward_mix * forward_mix * (3 - 2 * forward_mix);
    float gain = boat_lerp(TURN_ROLL_LOW_GAIN, TURN_ROLL_PLANING_GAIN, boat->planing * forward_mix);
    boat->turn_roll_load += (gain * side_load - boat->turn_roll_load)
        * (1 - expf(-BOAT_STEP / TURN_ROLL_RESPONSE_SECONDS));
    float equivalent = TURN_ROLL_SCALE * tanhf((boat->turn_roll_load / GRAVITY) / TURN_ROLL_SCALE);
    // Sum of the six support stiffnesses times their squared across lever arms.
    return BUOYANCY_STIFFNESS * support_across * support_across * equivalent * wet
        * (boat->motion_state != BOAT_CAPSIZED)
        * boat_clamp((boat_pose_up(boat) - .5f) / .25f, 0, 1);
}

static void integrate_velocity(
    Boat *boat, const BoatHull *hull, HullLoads loads, float wet, float response)
{
    float torque = loads.torque;
    torque -= 0.45f * response * boat->yaw_velocity * wet;
    // Modest air yaw, .3 rad/s² at full wheel, without air thrust or hydrodynamic forces.
    // Object-wake flight also has the separate attitude controller in buoyancy_step().
    if (boat->motion_state != BOAT_CAPSIZED)
        torque += hull->yaw_inertia * .3f * boat->wheel * (1 - wet);
    boat->velocity = boat_vec2_add(boat->velocity, boat_vec2_scale(loads.force, BOAT_STEP));
    boat->yaw_velocity += torque / hull->yaw_inertia * BOAT_STEP;
}

static void move_hull(Boat *boat, const BoatHull *hull, const BoatHandling *handling,
    const BoatWorld *world, double time)
{
    if (handling && handling->moored && handling->moor_seated) {
        boat->position = handling->moor_position;
        boat->heading = handling->moor_heading;
        boat->velocity = (BoatVec2) { 0 };
        boat->yaw_velocity = 0;
        return;
    }
    if (handling && handling->moored) {
        const BoatVec2 delta = boat_vec2_sub(handling->moor_position, boat->position);
        const float dist = boat_vec2_len(delta);
        const float ang = remainderf(handling->moor_heading - boat->heading, 2 * BOAT_PI);
        // Critically-damped horizontal mooring spring: pulls the hull gently into the berth and
        // holds position/heading against waves and wakes while buoyancy still bobs naturally.
        boat->velocity = boat_vec2_add(boat->velocity,
            boat_vec2_scale(boat_vec2_sub(boat_vec2_scale(delta, 24.0f),
                                boat_vec2_scale(boat->velocity, 10.0f)),
                BOAT_STEP));
        boat->yaw_velocity += (ang * 24.0f - boat->yaw_velocity * 10.0f) * BOAT_STEP;
        BoatVec2 next_pos
            = boat_vec2_add(boat->position, boat_vec2_scale(boat->velocity, BOAT_STEP));
        const float next_dist = boat_vec2_dist(next_pos, handling->moor_position);
        const float max_slack = fmaxf(dist, 0.35f);
        if (next_dist > max_slack && next_dist > 0.001f)
            next_pos = boat_vec2_add(handling->moor_position,
                boat_vec2_scale(
                    boat_vec2_sub(next_pos, handling->moor_position), max_slack / next_dist));
        const float next_hdg
            = remainderf(boat->heading + boat->yaw_velocity * BOAT_STEP, 2 * BOAT_PI);
        Boat candidate = *boat;
        candidate.position = next_pos;
        candidate.heading = next_hdg;
        HullContact contact;
        if (!hull_contact(&candidate, hull, world, time, &contact)) {
            boat->position = next_pos;
            boat->heading = next_hdg;
        } else {
            // Re-seat smoothly toward the validated berth pose (e.g., on a wider-hull loan swap).
            candidate.position = boat_vec2_lerp(boat->position, handling->moor_position, 0.35f);
            candidate.heading = remainderf(boat->heading + ang * 0.35f, 2 * BOAT_PI);
            if (!hull_contact(&candidate, hull, world, time, &contact)) {
                boat->position = candidate.position;
                boat->heading = candidate.heading;
            } else {
                boat->position = handling->moor_position;
                boat->heading = handling->moor_heading;
            }
            boat->velocity = (BoatVec2) { 0 };
            boat->yaw_velocity = 0;
        }
        return;
    }
    const BoatOceanLimit *limit = world->definition->mapped ? world->definition->map->ocean : NULL;
    if (limit)
        ease_ocean_approach(boat, hull, limit);
    damp_shore_exit(boat, hull, world);
    // Accept translation and rotation separately. A rejected rotation must not leave a hull
    // sample on land, otherwise even an outward move can be rejected on the next tick.
    BoatVec2 previous = boat->position;
    boat->position = boat_vec2_add(previous, boat_vec2_scale(boat->velocity, BOAT_STEP));
    constrain_ocean(boat, hull, limit);
    HullContact contact;
    if (hull_contact(boat, hull, world, time, &contact))
        resolve_hull_contact(boat, hull, previous, contact);
    float previous_heading = boat->heading;
    boat->heading = remainderf(boat->heading + boat->yaw_velocity * BOAT_STEP, 2 * BOAT_PI);
    if (hull_contact(boat, hull, world, time, &contact)) {
        resolve_hull_contact(boat, hull, boat->position, contact);
        boat->heading = previous_heading;
    }
    resolve_traffic(boat, hull, world, time);
}

static void emit_physical_wake(Boat *boat, BoatWorld *world, double time,
    const BoatHandling *handling, BoatVec2 previous, BoatVec2 forward, float engine_arm)
{
    if (!world->water.player_wake_enabled || (handling && handling->moored))
        return;
    if (boat->physical_wake_time == 0)
        boat->physical_wake_start = previous;
    boat->physical_wake_time += BOAT_STEP;
    if (boat->physical_wake_time < .4f)
        return;
    BoatVec2 flow = boat_water_current(world->water, boat->position);
    float speed = boat_vec2_len(boat_vec2_sub(boat->velocity, flow));
    if (handling && handling->wake_scale > 0 && speed > 2)
        speed = 2 + (speed - 2) * handling->wake_scale;
    // Move the source behind the hull so fresh packets cannot lift their emitter.
    BoatVec2 offset = boat_vec2_scale(forward, -engine_arm);
    boat_water_emit_wake(&world->water, boat_vec2_add(boat->physical_wake_start, offset),
        boat_vec2_add(boat->position, offset), time, boat->physical_wake_time, speed);
    boat->physical_wake_time = 0;
}

void boat_step_handling(
    Boat *boat, BoatWorld *world, double now, BoatInput input, const BoatHandling *handling)
{
    const BoatHull *hull = hull_of(handling);
    float support_fore = handling_support_fore(handling);
    float support_across = handling_support_across(handling);
    const float response = handling_response(handling);
    HullFlow flow = {
        .forward = { sinf(boat->heading), -cosf(boat->heading) },
        .right = { cosf(boat->heading), sinf(boat->heading) },
        .engine_arm = handling_engine_arm(handling),
        .yaw = boat->yaw_velocity / response,
        .wet = hull_wet(boat, world, now, support_fore, support_across) > 0 ? 1 : 0,
    };
    motion_step(boat, flow.wet);
    helm_step(boat, input, handling);

    BoatVec2 relative
        = boat_vec2_sub(boat->velocity, boat_water_current(world->water, boat->position));
    flow.along = boat_vec2_dot(relative, flow.forward);
    planing_step(boat, handling, flow.wet, flow.along);
    // Stern immersion depends on the new planing trim. A dry stern cannot propel.
    BoatWakeStern stern
        = wake_stern_with(boat, world, now, flow.engine_arm, support_fore, support_across);
    flow.propulsion
        = stern.wet > 0 && boat_pose_up(boat) > 0 && boat->motion_state != BOAT_CAPSIZED;

    HullLoads loads = engine_loads(boat, handling, flow);
    add_hull_resistance(&loads, boat, world, handling, flow);
    add_skeg_resistance(&loads, boat, world, flow);
    // The same course at the same speed, on a scale so many times smaller: she gathers way, and
    // comes round, that much sooner.
    if (response != 1) {
        loads.force = boat_vec2_scale(loads.force, response);
        loads.torque *= response * response;
    }
    float turn_moment = turn_roll_step(boat, flow.along, loads.side_load, support_across, flow.wet);

    BoatVec2 previous = boat->position;
    integrate_velocity(boat, hull, loads, flow.wet, response);
    move_hull(boat, hull, handling, world, now);
    buoyancy_step(boat, hull, handling, world, now, turn_moment);
    // Offset both ends of the wake segment using the heading at tick start.
    emit_physical_wake(boat, world, now, handling, previous, flow.forward, flow.engine_arm);
}
