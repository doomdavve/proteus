#include "render/boat_presentation.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "render/boat_archipelago_view.h"

#include <math.h>

void boat_presentation_reset(BoatPresentation *presentation)
{
    *presentation = (BoatPresentation) { 0 };
}

BoatVec3 boat_presentation_breeze(
    const BoatPresentation *presentation, const BoatWorldDefinition *location, double time)
{
    if (presentation->flag.initialized)
        return presentation->flag.breeze;
    return boat_archipelago_breeze(
        location, boat_archipelago_hour(time) + presentation->light_ahead);
}

void boat_presentation_step_flag(BoatFlag *flag, const Boat *boat, double time)
{
    boat_flag_step(flag, boat_pose_hull(boat), boat_pose_velocity(boat), time);
}

// Integer hash gives each foam birth its own identity without disturbing spray variation.
static float wake_variation(BoatPresentation *presentation)
{
    unsigned int bits = ++presentation->wake_emission * 747796405u + 2891336453u;
    bits = ((bits >> ((bits >> 28u) + 4u)) ^ bits) * 277803737u;
    return (float)((bits >> 22u) & 1023u) / 1023;
}

static void water_emit(
    BoatPresentation *presentation, const BoatWorld *world, double time, BoatWaterParticle particle)
{
    if (!particle.spray)
        particle.height = boat_water_query(world->water, particle.position, time).height + .015f;
    // Prefer expired slots. Foam may replace foam, but never shorten airborne spray.
    for (unsigned int offset = 0; offset < BOAT_WATER_PARTICLES; ++offset) {
        unsigned int slot = (presentation->next_particle + offset) % BOAT_WATER_PARTICLES;
        if (presentation->water[slot].lifetime <= 0) {
            presentation->water[slot] = particle;
            presentation->next_particle = (slot + 1) % BOAT_WATER_PARTICLES;
            return;
        }
    }
    for (unsigned int offset = 0; offset < BOAT_WATER_PARTICLES; ++offset) {
        unsigned int slot = (presentation->next_particle + offset) % BOAT_WATER_PARTICLES;
        if (!presentation->water[slot].spray) {
            presentation->water[slot] = particle;
            presentation->next_particle = (slot + 1) % BOAT_WATER_PARTICLES;
            return;
        }
    }
}

// Where spray leaves a hull of HALF_BEAM: OUT is the distance that suits the 1.5 m wide boats.
static float spray_side(float out, float half_beam) { return out + (half_beam - .75f); }

static void water_step(BoatPresentation *presentation, const Boat *boat, float half_beam,
    const BoatWorld *world, double time)
{
    for (int i = 0; i < BOAT_WATER_PARTICLES; ++i) {
        BoatWaterParticle *p = &presentation->water[i];
        if (p->lifetime <= 0)
            continue;
        p->age += BOAT_STEP;
        BoatVec2 velocity = p->velocity;
        if (!p->spray)
            velocity = boat_vec2_add(velocity, boat_water_current(world->water, p->position));
        p->position = boat_vec2_add(p->position, boat_vec2_scale(velocity, BOAT_STEP));
        if (p->spray) {
            p->lift -= 12 * BOAT_STEP;
            p->height += p->lift * BOAT_STEP;
        }
        float surface = boat_water_query(world->water, p->position, time).height;
        if (!p->spray)
            p->height = surface + .015f;
        if (p->age >= p->lifetime || (p->spray && p->height < surface)
            || (!world->definition->mapped
                && (fabsf(p->position.x) > world->definition->half_extent.x - 0.3f
                    || fabsf(p->position.y) > world->definition->half_extent.y - 0.3f)))
            p->lifetime = 0;
    }

    BoatVec2 relative
        = boat_vec2_sub(boat->velocity, boat_water_current(world->water, boat->position));
    float speed = boat_vec2_len(relative);
    BoatVec2 right = { cosf(boat->heading), sinf(boat->heading) };
    BoatVec3 stern_world = boat_pose_attachment(boat, (BoatVec3) { 0, 0, BOAT_ENGINE_ARM });
    BoatVec2 stern = { -stern_world.x, stern_world.z };
    // Propeller wash moves opposite the force applied to the stern, even before the hull moves.
    if (fabsf(boat->engine_response) > 0.02f) {
        presentation->propeller_time += BOAT_STEP;
        if (presentation->propeller_time >= 0.075f) {
            presentation->propeller_time -= 0.075f;
            float variation = wake_variation(presentation);
            float power = fabsf(boat->engine_response);
            // Unequal lobes separate as they travel aft, opening gaps instead of a solid stripe.
            for (int side = -1; side <= 1; side += 2) {
                float v = side < 0 ? variation : wake_variation(presentation);
                water_emit(presentation, world, time,
                    (BoatWaterParticle) { .position
                        = boat_vec2_add(stern, boat_vec2_scale(right, side * (.12f + .18f * v))),
                        .velocity = boat_vec2_add(boat_vec2_scale(boat_pose_thrust_direction(boat),
                                                      -(3.0f + 3.0f * v) * boat->engine_response),
                            boat_vec2_scale(right, side * (.3f + .65f * v) * power)),
                        .lifetime = .55f + .65f * v,
                        .size = (.28f + .38f * v) * (.5f + .5f * power),
                        .wash = true,
                        .variation = v });
            }
        }
    } else {
        presentation->propeller_time = 0;
    }
    if (speed > 0.8f) {
        // Distance spacing leaves a curved history in the water, independent of render rate.
        presentation->wake_distance += speed * BOAT_STEP;
        float spacing = .48f + .24f * (float)(presentation->wake_emission % 7u) / 6;
        if (presentation->wake_distance >= spacing) {
            presentation->wake_distance -= spacing;
            for (int side = -1; side <= 1; side += 2) {
                float v = wake_variation(presentation);
                water_emit(presentation, world, time,
                    (BoatWaterParticle) { .position
                        = boat_vec2_add(stern, boat_vec2_scale(right, side * (.55f + .25f * v))),
                        .velocity = boat_vec2_scale(right,
                            side * (0.45f + speed * 0.035f) * boat_lerp(1, 1.6f, boat->planing)
                                * (1 + .15f * boat->wave_spray) * (.75f + .5f * v)),
                        .height = 0.01f,
                        .lifetime = (1.6f + speed * 0.045f) * boat_lerp(1, 1.25f, boat->planing)
                            * (.75f + .35f * v),
                        .size = boat_lerp(.4f, .65f, boat->planing) * (.65f + .55f * v),
                        .variation = v });
            }
        }
    } else {
        presentation->wake_distance = 0;
    }

    // Planing adds symmetric low spray in straight running; turning slip still favours one side.
    float slip = boat_vec2_dot(relative, right);
    bool planing_spray = boat->planing > .05f && speed > 2;
    bool wave_spray = boat->wave_spray > .08f && speed > 2;
    if ((fabsf(slip) > 0.9f && speed > 2) || planing_spray || wave_spray) {
        presentation->spray_time += BOAT_STEP;
        if (presentation->spray_time >= 0.035f) {
            presentation->spray_time -= 0.035f;
            float strength = fabsf(slip) > .9f ? 1 : fmaxf(boat->planing, boat->wave_spray);
            int first_side = fabsf(slip) > .9f ? (slip > 0 ? 1 : -1) : -1;
            int last_side = fabsf(slip) > .9f ? first_side : 1;
            // Deterministic variation keeps screenshots repeatable and avoids shared RNG state.
            float variation = (float)((++presentation->emission * 37u) % 101u) / 100;
            for (int side = first_side; side <= last_side; side += 2) {
                BoatVec2 out = boat_vec2_scale(right, (float)side);
                BoatVec3 local = { -side * spray_side(1.05f, half_beam), .25f, -.4f };
                BoatVec3 origin = boat_pose_attachment(boat, local);
                BoatPoseMotion motion = boat_pose_motion(boat, local);
                water_emit(presentation, world, time,
                    (BoatWaterParticle) { .position = { -origin.x, origin.z },
                        .velocity = boat_vec2_add(boat_vec2_scale(boat->velocity, 0.25f),
                            boat_vec2_scale(out,
                                1.5f + fabsf(slip) * (0.45f + variation * 0.4f) + boat->planing)),
                        .height = fmaxf(
                            boat_water_query(world->water, (BoatVec2) { -origin.x, origin.z }, time)
                                    .height
                                + .03f,
                            origin.y),
                        .lift = (2.0f + variation * 2 + fminf(fabsf(slip) * 0.25f, 1.5f)) * strength
                            + motion.velocity.y
                            + (boat_world_displaced(world) ? boat->wave_spray : 0),
                        .lifetime = 1.1f,
                        .size
                        = (.22f + variation * .18f) * boat_lerp(1, 1.3f, boat->planing) * strength,
                        .spray = true });
            }
        }
    } else {
        presentation->spray_time = 0;
    }
}

// Fall speeds from 1.5 to 10.5 m/s map to strength 0..1 (about 0.3 to 6 m drops).
static const float LANDING_SOFT_SPEED = 1.5f;
static const float LANDING_HARD_SPEED = 10.5f;

static float landing_variation(unsigned serial, unsigned index)
{
    unsigned bits = (serial * 2654435761u) ^ (index * 2246822519u);
    bits = ((bits >> 15u) ^ bits) * 2246822519u;
    return (float)((bits >> 22u) & 1023u) / 1023;
}

// Thrown sheets along both sides and a foam ring that spreads from the hull.
static void landing_splash(BoatPresentation *presentation, const Boat *boat, float half_beam,
    const BoatWorld *world, double time)
{
    float strength = presentation->landing_strength;
    BoatVec2 right = { cosf(boat->heading), sinf(boat->heading) };
    BoatVec2 forward = { sinf(boat->heading), -cosf(boat->heading) };
    int sheets = 4 + (int)(10 * strength);
    for (int i = 0; i < sheets; ++i) {
        for (int side = -1; side <= 1; side += 2) {
            float v
                = landing_variation(presentation->landing_serial, (unsigned)(2 * i + (side > 0)));
            float along = ((float)i + .5f) / (float)sheets * 3.0f - 1.6f;
            BoatVec3 origin = boat_pose_attachment(
                boat, (BoatVec3) { -side * spray_side(.8f, half_beam), .1f, -along });
            BoatVec2 out = boat_vec2_scale(right, (float)side);
            water_emit(presentation, world, time,
                (BoatWaterParticle) { .position = { -origin.x, origin.z },
                    .velocity = boat_vec2_add(boat_vec2_scale(boat->velocity, .35f),
                        boat_vec2_add(
                            boat_vec2_scale(out, (1.5f + 3.5f * strength) * (.7f + .6f * v)),
                            boat_vec2_scale(forward, (v - .5f) * 1.5f))),
                    .height
                    = fmaxf(boat_water_query(world->water, (BoatVec2) { -origin.x, origin.z }, time)
                                .height
                            + .05f,
                        origin.y),
                    .lift = (2.5f + 5.5f * strength) * (.65f + .7f * v),
                    .lifetime = 1.4f,
                    .size = (.28f + .3f * strength) * (.75f + .5f * v),
                    .spray = true });
        }
    }
    int foam = 6 + (int)(10 * strength);
    for (int i = 0; i < foam; ++i) {
        float v = landing_variation(presentation->landing_serial, 64u + (unsigned)i);
        float angle = 2 * BOAT_PI * ((float)i + .5f * v) / (float)foam;
        BoatVec2 out = { cosf(angle), sinf(angle) };
        BoatVec2 at = boat_vec2_add(boat->position,
            boat_vec2_add(
                boat_vec2_scale(right, 1.0f * out.x), boat_vec2_scale(forward, 1.9f * out.y)));
        water_emit(presentation, world, time,
            (BoatWaterParticle) { .position = at,
                .velocity = boat_vec2_scale(out, (1.2f + 2.2f * strength) * (.8f + .4f * v)),
                .lifetime = (1.4f + 1.2f * strength) * (.8f + .4f * v),
                .size = (.45f + .45f * strength) * (.8f + .4f * v),
                .variation = v });
    }
}

static void landing_step(BoatPresentation *presentation, const Boat *boat, float half_beam,
    const BoatWorld *world, double time)
{
    presentation->landing_age = fminf(presentation->landing_age + BOAT_STEP, 10);
    if (presentation->seen_landings && boat->landings + 1 != presentation->seen_landings) {
        float strength = boat_clamp((presentation->fall_speed - LANDING_SOFT_SPEED)
                / (LANDING_HARD_SPEED - LANDING_SOFT_SPEED),
            0, 1);
        if (strength > 0) {
            presentation->landing_strength = strength;
            presentation->landing_age = 0;
            ++presentation->landing_serial;
            landing_splash(presentation, boat, half_beam, world, time);
        }
    }
    presentation->seen_landings = boat->landings + 1;
    presentation->fall_speed = fmaxf(0, -boat->vertical_velocity);
}

static float coast_smooth(float edge0, float edge1, float x)
{
    float t = boat_clamp((x - edge0) / (edge1 - edge0), 0, 1);
    return t * t * (3 - 2 * t);
}

static float coast_hash(uint32_t a, uint32_t b)
{
    uint32_t bits = (a * 2654435761u) ^ (b * 2246822519u);
    bits = ((bits >> 15u) ^ bits) * 2246822519u;
    bits ^= bits >> 13u;
    return (float)((bits >> 8u) & 1023u) / 1023.f;
}

static void coast_splash_emit(BoatPresentation *presentation, BoatWaterParticle particle)
{
    for (unsigned int offset = 0; offset < BOAT_COAST_SPLASH_PARTICLES; ++offset) {
        unsigned int slot
            = (presentation->next_coast_splash + offset) % BOAT_COAST_SPLASH_PARTICLES;
        if (presentation->coast_splash[slot].lifetime <= 0) {
            presentation->coast_splash[slot] = particle;
            presentation->next_coast_splash = (slot + 1) % BOAT_COAST_SPLASH_PARTICLES;
            return;
        }
    }
    unsigned int oldest = presentation->next_coast_splash;
    float best_age = -1;
    for (unsigned int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i) {
        if (presentation->coast_splash[i].age > best_age) {
            best_age = presentation->coast_splash[i].age;
            oldest = i;
        }
    }
    presentation->coast_splash[oldest] = particle;
    presentation->next_coast_splash = (oldest + 1) % BOAT_COAST_SPLASH_PARTICLES;
}

// Deterministic rock splash plumes along exposed Trial D shores near the boat.
// Sheltered lee banks (low coast exposure or facing away from the swell) stay dry.
static void coast_splash_step(
    BoatPresentation *presentation, const Boat *boat, const BoatWorld *world, double time)
{
    for (int i = 0; i < BOAT_COAST_SPLASH_PARTICLES; ++i) {
        BoatWaterParticle *p = &presentation->coast_splash[i];
        if (p->lifetime <= 0)
            continue;
        p->age += BOAT_STEP;
        p->position = boat_vec2_add(p->position, boat_vec2_scale(p->velocity, BOAT_STEP));
        p->lift -= 12 * BOAT_STEP;
        p->height += p->lift * BOAT_STEP;
        float surface
            = fmaxf(0, boat_water_query_borrowed(&world->water, p->position, time).height);
        if (p->age >= p->lifetime || p->height < surface)
            p->lifetime = 0;
    }

    if (!(world->water.swell_scale > 0) || (!world->water.coast && !world->water.coast_next)
        || !world->definition->mapped || !world->resources
        || !boat_map_ready(&world->resources->map)) {
        presentation->coast_splash_time = 0;
        return;
    }
    presentation->coast_splash_time += BOAT_STEP;
    if (presentation->coast_splash_time < .05f)
        return;
    presentation->coast_splash_time -= .05f;

    BoatVec2 swell_dir = boat_water_swell_wind(&world->water, time, NULL);
    BoatWater incident
        = { .swell_scale = world->water.swell_scale, .swell_wind = world->water.swell_wind };

    const BoatMap *map = &world->resources->map;
    const BoatMapGrid *grid = &map->grid;
    const BoatVec3 *verts = map->description->mesh->vertices;
    const float range = 90.f;
    BoatVec2 map_pos = { -boat->position.x, boat->position.y };
    int col0 = (int)floorf((map_pos.x - range - grid->origin_x) / grid->cell_size);
    int col1 = (int)floorf((map_pos.x + range - grid->origin_x) / grid->cell_size);
    int row0 = (int)floorf((map_pos.y - range - grid->origin_z) / grid->cell_size);
    int row1 = (int)floorf((map_pos.y + range - grid->origin_z) / grid->cell_size);
    col0 = col0 < 0 ? 0 : col0;
    row0 = row0 < 0 ? 0 : row0;
    col1 = col1 >= grid->columns ? grid->columns - 1 : col1;
    row1 = row1 >= grid->rows ? grid->rows - 1 : row1;

    uint32_t bucket = (uint32_t)(int64_t)llround(time * 20.0);
    for (int row = row0; row <= row1; ++row)
        for (int col = col0; col <= col1; ++col) {
            size_t cell = (size_t)row * (size_t)grid->columns + (size_t)col;
            for (unsigned int k = grid->shore_start[cell]; k < grid->shore_start[cell + 1]; ++k) {
                uint32_t edge_id = grid->shore[k];
                BoatVec3 va = verts[map->shore[edge_id].a], vb = verts[map->shore[edge_id].b];
                float mx = .5f * (va.x + vb.x), mz = .5f * (va.z + vb.z);
                int mid_col = (int)floorf((mx - grid->origin_x) / grid->cell_size);
                int mid_row = (int)floorf((mz - grid->origin_z) / grid->cell_size);
                if (mid_col != col || mid_row != row)
                    continue;
                BoatVec2 a = { -va.x, va.z }, b = { -vb.x, vb.z }, mid = { -mx, mz };
                if (boat_vec2_dist_sqr(mid, boat->position) > range * range)
                    continue;
                if (boat_ocean_clearance(map->description->ocean, mid, NULL) < 0)
                    continue;
                BoatVec2 tangent = boat_vec2_sub(b, a);
                float len = boat_vec2_len(tangent);
                if (len < .5f)
                    continue;
                tangent = boat_vec2_scale(tangent, 1.f / len);
                BoatVec2 normal = { -tangent.y, tangent.x };
                if (!boat_map_physical_water(
                        map, boat_vec2_add(mid, boat_vec2_scale(normal, 1.5f)), 0)) {
                    normal = boat_vec2_scale(normal, -1.f);
                    if (!boat_map_physical_water(
                            map, boat_vec2_add(mid, boat_vec2_scale(normal, 1.5f)), 0))
                        continue;
                }
                float facing = -boat_vec2_dot(normal, swell_dir);
                if (facing <= .15f)
                    continue;
                BoatCoastSample cs = boat_water_coast_sample(
                    &world->water, boat_vec2_add(mid, boat_vec2_scale(normal, 3.f)), time);
                float exposed
                    = coast_smooth(.35f, .78f, cs.exposure) * coast_smooth(.15f, .70f, facing);
                if (exposed <= .01f)
                    continue;
                BoatWaterSample wave = boat_water_query_borrowed(
                    &incident, boat_vec2_add(mid, boat_vec2_scale(swell_dir, 5.f)), time);
                if (wave.height <= .30f)
                    continue;
                float face = (wave.normal.x * swell_dir.x + wave.normal.z * swell_dir.y)
                    / fmaxf(wave.normal.y, .1f);
                float crest = coast_smooth(.30f, 1.25f, wave.height)
                    * coast_smooth(-.30f, .80f, wave.velocity.y + 2.5f * fmaxf(face, 0));
                float impact = exposed * crest;
                if (impact <= .04f)
                    continue;
                float rock = .45f + .55f * coast_hash(edge_id, 0u);
                float chance = fminf(1.f, impact * rock * fminf(len / 5.f, 1.4f));
                if (coast_hash(edge_id, bucket * 7u + 1u) >= chance)
                    continue;
                int drops = 1 + (int)(2.5f * impact);
                for (int d = 0; d < drops; ++d) {
                    uint32_t seed = bucket * 31u + (uint32_t)d * 5u + 2u;
                    float u = coast_hash(edge_id, seed);
                    float v1 = coast_hash(edge_id, seed + 1u);
                    float v2 = coast_hash(edge_id, seed + 2u);
                    float v3 = coast_hash(edge_id, seed + 3u);
                    float v4 = coast_hash(edge_id, seed + 4u);
                    BoatVec2 origin = boat_vec2_add(
                        boat_vec2_lerp(a, b, u), boat_vec2_scale(normal, .35f + .65f * v1));
                    float out_speed = (.4f + 2.4f * impact) * (v2 - .15f);
                    float side_speed = (v3 - .5f) * (1.2f + 1.6f * impact);
                    coast_splash_emit(presentation,
                        (BoatWaterParticle) { .position = origin,
                            .velocity = boat_vec2_add(boat_vec2_scale(normal, out_speed),
                                boat_vec2_scale(tangent, side_speed)),
                            .height = .12f + .28f * v4,
                            .lift = (2.8f + 4.4f * impact) * (.60f + .60f * v1),
                            .lifetime = (.55f + .65f * impact) * (.75f + .45f * v4),
                            .size = (.20f + .24f * impact) * (.65f + .60f * v3),
                            .spray = true,
                            .variation = v2 });
                }
            }
        }
}

void boat_presentation_step(BoatPresentation *presentation, const Boat *boat,
    const BoatHandling *handling, const BoatWorld *world, double now)
{
    const float half_beam = handling && handling->hull ? handling->hull->half_beam : .75f;
    // Heading is final once contacts resolve; buoyancy and the cloth leave it unchanged.
    presentation->camera_heading = boat_camera_follow(presentation->camera_heading, boat->heading);
    presentation->flag.breeze = boat_archipelago_breeze(
        world->definition, boat_archipelago_hour(now) + presentation->light_ahead);
    boat_presentation_step_flag(&presentation->flag, boat, now);
    water_step(presentation, boat, half_beam, world, now);
    landing_step(presentation, boat, half_beam, world, now);
    coast_splash_step(presentation, boat, world, now);
}
