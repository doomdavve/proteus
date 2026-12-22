#include "render/waterfront_scene.h"

#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/waterfront_service.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

const Mesh3D *waterfront_player_hull_mesh(void)
{
    return boat_skin_mesh(BOAT_SKIN_SWEDEN, BOAT_SKIN_HULL);
}

const Mesh3D *waterfront_player_cabin_mesh(void)
{
    return boat_skin_mesh(BOAT_SKIN_SWEDEN, BOAT_SKIN_COCKPIT);
}

const Mesh3D *waterfront_player_engine_mesh(void)
{
    return boat_skin_mesh(BOAT_SKIN_SWEDEN, BOAT_SKIN_ENGINE);
}

static float sky_smooth(float t)
{
    t = boat_clamp(t, 0, 1);
    return t * t * (3 - 2 * t);
}

static BoatVec3 sky_mix(BoatVec3 a, BoatVec3 b, float t) { return boat_vec3_lerp(a, b, sky_smooth(t)); }

static float moon_spot(float u, float v, float cx, float cy, float outer, float inner)
{
    float d = sqrtf((u - cx) * (u - cx) + (v - cy) * (v - cy));
    return sky_smooth((outer - d) / (outer - inner));
}

// A shallow cloud deck sampled in world X/Z, receding toward the horizon.
static float cloud_hash(int x, int z)
{
    uint32_t seed = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
    seed = (seed ^ (seed >> 13)) * 1274126177u;
    return (float)((seed ^ (seed >> 16)) & 65535u) / 65535;
}

// Smooth interpolation removes the coarse square sampling grid while retaining the original
// broad cloud patches. A little continuous fine detail keeps the boundaries irregular.
static float cloud_noise(float x, float z)
{
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float tx = x - ix, tz = z - iz;
    tx = tx * tx * (3 - 2 * tx);
    tz = tz * tz * (3 - 2 * tz);
    float a = boat_lerp(cloud_hash(ix, iz), cloud_hash(ix + 1, iz), tx);
    float b = boat_lerp(cloud_hash(ix, iz + 1), cloud_hash(ix + 1, iz + 1), tx);
    return boat_lerp(a, b, tz);
}

static float cloud_density(float x, float z)
{
    // A slower field gathers the existing patches into banks, leaving broad clear regions.
    // Keep local detail dominant so banks contain separate clouds rather than one solid slab.
    float bank = cloud_noise(x / 3.6f + 23.4f, z / 3.6f - 17.8f);
    float patch = cloud_noise(x / .8f, z / .8f);
    float detail = cloud_noise(x / .16f + 137, z / .16f - 59);
    return patch * .72f + bank * .22f + detail * .06f + .035f;
}

enum { SKY_WIDTH = 1024, SKY_HEIGHT = 512 };

// A repeating world-plane field, uploaded once. Coordinates cover 32 deck-height units.
static float cloud_periodic_density(float x, float z)
{
    float tx = boat_clamp((x - 12) / 4, 0, 1), tz = boat_clamp((z - 12) / 4, 0, 1);
    tx = tx * tx * (3 - 2 * tx);
    tz = tz * tz * (3 - 2 * tz);
    return boat_lerp(boat_lerp(cloud_density(x, z), cloud_density(x - 32, z), tx),
        boat_lerp(cloud_density(x, z - 32), cloud_density(x - 32, z - 32), tx), tz);
}

BoatImage waterfront_sky_cloud_mask(void)
{
    enum { WIDTH = 1024, HEIGHT = 512 };
    static BoatColor pixels[WIDTH * HEIGHT];
    static bool ready;
    if (!ready) {
        for (int y = 0; y < HEIGHT; ++y)
            for (int x = 0; x < WIDTH; ++x) {
                float cx = ((float)x + .5f) / WIDTH * 32 - 16;
                float cz = ((float)y + .5f) / HEIGHT * 32 - 16;
                float density = cloud_periodic_density(cx, cz);
                float terrace = cloud_periodic_density(cx + .10f, cz - .12f);
                uint8_t underside = density > .68f ? 255 : 0;
                uint8_t tone = underside ? (terrace > .80f          ? 255
                                                   : terrace > .74f ? 170
                                                                    : 85)
                                         : 0;
                pixels[y * WIDTH + x] = (BoatColor) { underside, underside, tone, 255 };
            }
        ready = true;
    }
    return (BoatImage) { .width = WIDTH, .height = HEIGHT, .pixels = (uint8_t *)pixels };
}

BoatVec2 waterfront_cloud_offset(double time)
{
    // One deck-height unit per five minutes; a common period keeps long sessions bounded.
    double phase = isfinite(time) ? fmod(time, 19200.0) / 300.0 : 0;
    return (BoatVec2) { (float)phase, (float)(phase * .5) };
}

static BoatColor cloud_sample(const BoatColor *mask, float x, float z)
{
    float u = (x + 16) / 32, v = (z + 16) / 32;
    int ix = (int)floorf((u - floorf(u)) * 1024);
    int iz = (int)floorf((v - floorf(v)) * 512);
    return mask[iz * 1024 + ix];
}

static WaterfrontSkyStats sky_stats;

WaterfrontSkyStats waterfront_sky_stats(void) { return sky_stats; }

// One panorama texel of the light-only sky recipe, excluding the weather squall. The static
// cloud flags come from waterfront_sky_cloud_mask so the full reference and the visible-sample
// cache evaluate exactly the same recipe in the same order.
static BoatColor sky_texel(
    const WaterfrontLighting *l, const BoatColor *cloud_mask, int x, int y, BoatVec2 offset)
{
    float elevation = 1 - 2 * ((float)y + .5f) / SKY_HEIGHT;
    float azimuth = (((float)x + .5f) / SKY_WIDTH - .5f) * 2 * BOAT_PI;
    BoatVec3 sun = l->sun_direction;
    float sun_azimuth = atan2f(sun.x, sun.z);
    BoatVec3 color = sky_mix(l->sky_horizon, l->sky_zenith, elevation / l->sky_gradient);
    float bearing = remainderf(azimuth - sun_azimuth, 2 * BOAT_PI);
    if (l->glow_strength > 0) {
        // Low sunlight along the horizon, strongest under the sun and fading around to the
        // opposite sky.
        float along = boat_clamp(1 - fabsf(bearing) / 1.7f, 0, 1);
        float low = boat_clamp(1 - fabsf(elevation - fmaxf(sun.y, 0)) / .28f, 0, 1);
        color = sky_mix(color, l->horizon_glow, l->glow_strength * along * along * low * low);
    }
    float sun_x = bearing * sqrtf(1 - sun.y * sun.y);
    float sun_y = (elevation - sun.y) / sqrtf(1 - sun.y * sun.y);
    float sun_distance = sqrtf(sun_x * sun_x + sun_y * sun_y);
    // A warm, crisp disc with a quiet halo, anchored to the lighting direction. The 3D sea and
    // terrain occlude the sinking disc directly so no floating horizon gap opens near world edges.
    color = sky_mix(
        color, l->sun_halo, l->halo_strength * (1 - boat_clamp(sun_distance / l->halo_radius, 0, 1)));
    color = sky_mix(
        color, l->sun_disc, l->disc_strength * boat_clamp((.047f - sun_distance) / .004f, 0, 1));
    if (l->moon_halo_strength > 0 || l->moon_disc_strength > 0) {
        BoatVec3 moon = l->moon_direction;
        float moon_azimuth = atan2f(moon.x, moon.z);
        float moon_bearing = remainderf(azimuth - moon_azimuth, 2 * BOAT_PI);
        float moon_width = sqrtf(fmaxf(1 - moon.y * moon.y, 1e-6f));
        float moon_x = moon_bearing * moon_width;
        float moon_y = (elevation - moon.y) / moon_width;
        float moon_distance = sqrtf(moon_x * moon_x + moon_y * moon_y);
        if (l->moon_halo_strength > 0 && l->moon_halo_radius > 0) {
            float h = 1 - boat_clamp(moon_distance / l->moon_halo_radius, 0, 1);
            color = sky_mix(color, l->moon_halo, l->moon_halo_strength * h * h);
        }
        if (l->moon_disc_strength > 0) {
            float disc = boat_clamp((.042f - moon_distance) / .0035f, 0, 1);
            if (disc > 0) {
                float mu = moon_x / .042f;
                float mv = moon_y / .042f;
                float r2 = fminf(mu * mu + mv * mv, 1.0f);
                float mz = sqrtf(fmaxf(1.0f - r2, 0.0f));
                // Gentle spherical relief and asymmetric cool-silver maria sweeping across the
                // upper-left to right arc, leaving the southern highlands bright with soft detail.
                float relief = boat_clamp(mu * .38f + mv * .32f + mz * .87f, 0, 1);
                float shade = .84f + .16f * relief;
                float mare = moon_spot(mu, mv, -.32f, .24f, .44f, .18f);
                mare = fmaxf(mare, moon_spot(mu, mv, -.50f, -.04f, .36f, .14f) * .88f);
                mare = fmaxf(mare, moon_spot(mu, mv, .14f, .30f, .30f, .12f) * .78f);
                mare = fmaxf(mare, moon_spot(mu, mv, .38f, .06f, .34f, .14f) * .85f);
                mare = fmaxf(mare, moon_spot(mu, mv, .48f, -.22f, .24f, .10f) * .72f);
                float crater_pit = moon_spot(mu, mv, -.06f, -.44f, .18f, .06f);
                float crater_rim = moon_spot(mu, mv, .02f, -.38f, .17f, .05f) * (1.0f - crater_pit);
                float ridge = moon_spot(mu, mv, -.04f, .04f, .24f, .08f);
                mare = boat_clamp(mare - ridge * .30f, 0, 1);
                BoatVec3 mare_color
                    = { l->moon_disc.x * .77f, l->moon_disc.y * .80f, l->moon_disc.z * .87f };
                BoatVec3 face = boat_vec3_lerp(l->moon_disc, mare_color, mare);
                face = boat_vec3_scale(face, shade * (1.0f - .09f * crater_pit));
                face = boat_vec3_lerp(face, (BoatVec3) { 255, 255, 255 }, .22f * crater_rim);
                color = sky_mix(color, face, l->moon_disc_strength * disc);
            }
        }
    }
    if (elevation > .075f) {
        // Looking up through a shallow slab: its underside covers the distant rim. Two
        // ray/plane samples give the cloud deck a little visible thickness.
        float horizontal = sqrtf(1 - elevation * elevation) / elevation;
        float cx = sinf(azimuth) * horizontal, cz = cosf(azimuth) * horizontal;
        BoatColor flags = cloud_sample(cloud_mask, cx - offset.x, cz - offset.y);
        flags.g = cloud_sample(cloud_mask, cx * 1.035f - offset.x, cz * 1.035f - offset.y).r;
        bool underside = flags.r != 0;
        bool rim = flags.g != 0;
        if (underside || rim) {
            // Three broad contour layers survive water distortion without fine texture noise.
            BoatVec3 cloud = boat_vec3_scale(l->cloud_rim, .92f);
            if (flags.b >= 170)
                cloud = boat_vec3_lerp(l->cloud_rim, l->cloud_underside, .45f);
            if (!underside || flags.b == 255)
                cloud = boat_vec3_scale(l->cloud_underside, 1.035f);
            color = sky_mix(color, cloud, (elevation - .075f) / .10f);
        }
    }
    // Subtle ordered grain at panorama resolution, fixed to the sky itself.
    float grain = ((x & 1) == (y & 1)) ? .6f : -.6f;
    return (BoatColor) { (uint8_t)roundf(boat_clamp(color.x + grain, 0, 255)),
        (uint8_t)roundf(boat_clamp(color.y + grain, 0, 255)),
        (uint8_t)roundf(boat_clamp(color.z + grain, 0, 255)), 255 };
}

// Full-panorama reference in separate storage, painted once per distinct sky. It is also the
// comparison baseline for the draw path and is never freed.
BoatImage waterfront_sky_image(const WaterfrontLighting *lighting)
{
    return waterfront_sky_image_at(lighting, 0);
}

BoatImage waterfront_sky_image_at(const WaterfrontLighting *lighting, double time)
{
    BoatVec2 offset = waterfront_cloud_offset(time);
    static BoatColor pixels[SKY_WIDTH * SKY_HEIGHT];
    static bool ready;
    static WaterfrontLighting painted;
    static BoatVec2 previous;
    if (!ready || !waterfront_lighting_same_sky(&painted, lighting) || offset.x != previous.x
        || offset.y != previous.y) {
        previous = offset;
        const BoatColor *mask = (const BoatColor *)waterfront_sky_cloud_mask().pixels;
        for (int y = 0; y < SKY_HEIGHT; ++y)
            for (int x = 0; x < SKY_WIDTH; ++x) {
                pixels[y * SKY_WIDTH + x] = sky_texel(lighting, mask, x, y, offset);
                ++sky_stats.reference_samples;
            }
        painted = *lighting;
        ready = true;
    }
    return (BoatImage) { .width = SKY_WIDTH, .height = SKY_HEIGHT, .pixels = (uint8_t *)pixels };
}

// Bounded visible-sample cache for the CPU draw path: one snapshot of colour for the current
// sky plus a generation stamp per panorama texel. A changed sky starts a new generation, so no
// old colours are used and no large array is cleared; each sampled texel is evaluated at most
// once until the next light or wind-offset change. The storage is static (about 4 MiB); drawing is
// single-threaded, like the renderer.
static struct {
    BoatColor colors[SKY_WIDTH * SKY_HEIGHT];
    uint32_t stamps[SKY_WIDTH * SKY_HEIGHT];
    uint32_t generation;
    bool ready;
    WaterfrontLighting painted;
    BoatVec2 offset;
} sky_draw_cache;

static const WaterfrontLighting *sky_draw_prepare(
    const WaterfrontLighting *lighting, BoatVec2 offset)
{
    if (!sky_draw_cache.ready || !waterfront_lighting_same_sky(&sky_draw_cache.painted, lighting)
        || offset.x != sky_draw_cache.offset.x || offset.y != sky_draw_cache.offset.y) {
        sky_draw_cache.offset = offset;
        if (sky_draw_cache.generation == UINT32_MAX) {
            memset(sky_draw_cache.stamps, 0, sizeof(sky_draw_cache.stamps));
            sky_draw_cache.generation = 1;
        } else {
            ++sky_draw_cache.generation;
        }
        sky_draw_cache.painted = *lighting;
        sky_draw_cache.ready = true;
        ++sky_stats.draw_generations;
    }
    return &sky_draw_cache.painted;
}

void waterfront_sky_draw(
    BoatColor *pixels, int width, int height, View3D camera, const WaterfrontLighting *lighting)
{
    waterfront_sky_draw_squall(pixels, width, height, camera, (WaterfrontSquall) { 0 }, lighting);
}

// The cloud's edge at height fraction H (0 at the base, 1 at the tops), relative to the radius:
// full width low down, narrowing and billowing upward.
static float squall_edge(float angle, float h)
{
    return 1 - .5f * h * h + .07f * sinf(5 * angle + 7 * h) + .05f * sinf(13 * angle + 3);
}

BoatColor waterfront_squall_sky(BoatColor sky, BoatVec3 eye, BoatVec3 ray, WaterfrontSquall q)
{
    if (q.grown <= 0 || q.radius <= 0)
        return sky;
    float horizontal = fmaxf(sqrtf(ray.x * ray.x + ray.z * ray.z), 1e-4f);
    BoatVec2 direction = { ray.x / horizontal, ray.z / horizontal };
    float slope = ray.y / horizontal; // Height gained per horizontal metre.
    BoatVec2 to = { q.centre.x - eye.x, q.centre.y - eye.z };
    float along = to.x * direction.x + to.y * direction.y;
    float miss = to.x * to.x + to.y * to.y - along * along;
    if (miss >= q.radius * q.radius)
        return sky;
    float half = sqrtf(q.radius * q.radius - miss);
    float near = fmaxf(along - half, 0), far = along + half;
    if (far <= 0)
        return sky;
    // Below the base: rain over the inner disk, its shafts taken at the middle of the path.
    float rain = 0;
    float base = slope > 0 ? (q.base - eye.y) / slope : INFINITY; // Distance to the base.
    float inner = q.radius * q.radius * .85f * .85f;
    if (miss < inner) {
        float chord = sqrtf(inner - miss);
        float from = fmaxf(along - chord, 0), to = fminf(along + chord, base);
        if (to > from) {
            float t = (from + to) * .5f;
            BoatVec2 p
                = { eye.x + direction.x * t - q.centre.x, eye.z + direction.y * t - q.centre.y };
            float shafts = .5f
                + .5f * sinf(5 * atan2f(p.y, p.x) + 4 * sqrtf(p.x * p.x + p.y * p.y) / q.radius);
            float showers = boat_clamp((q.grown - .3f) / .4f, 0, 1);
            rain = 1.6f * (to - from) / q.radius * showers * (.35f + .65f * shafts);
        }
    }
    // Above it: march the cloud between the base and its billowing edge.
    float ceiling = q.base + (q.top - q.base) * q.grown;
    float from = fmaxf(near, base == INFINITY ? far : base);
    const int steps = 16;
    float step = (far - from) / steps;
    for (int i = 0; i < steps && step > 0; ++i) {
        float t = from + step * ((float)i + .5f);
        BoatVec2 p = { eye.x + direction.x * t - q.centre.x, eye.z + direction.y * t - q.centre.y };
        float h = (eye.y + slope * t - q.base) / fmaxf(ceiling - q.base, 1);
        if (h > 1)
            break; // Rising away above the tops.
        float reach = sqrtf(p.x * p.x + p.y * p.y) / q.radius;
        float edge = squall_edge(atan2f(p.y, p.x), h);
        if (reach > edge)
            continue;
        // Dark underneath, lit toward the tops; soft at the rim.
        float lit = boat_clamp(h, 0, 1);
        float cover = boat_clamp((edge - reach) * 8, 0, 1) * boat_clamp(q.grown * 3, 0, 1);
        BoatColor cloud = { (uint8_t)(64 + 92 * lit), (uint8_t)(72 + 90 * lit),
            (uint8_t)(84 + 86 * lit), 255 };
        sky = boat_color_lerp(sky, cloud, cover);
        break;
    }
    return boat_color_lerp(sky, (BoatColor) { 98, 108, 120, 255 }, fminf(rain, .85f));
}

void waterfront_sky_draw_squall(BoatColor *pixels, int width, int height, View3D camera,
    WaterfrontSquall squall, const WaterfrontLighting *lighting)
{
    waterfront_sky_draw_at(pixels, width, height, camera, squall, lighting, 0);
}

void waterfront_sky_draw_at(BoatColor *pixels, int width, int height, View3D camera,
    WaterfrontSquall squall, const WaterfrontLighting *lighting, double time)
{
    BoatVec2 offset = waterfront_cloud_offset(time);
    ++sky_stats.draw_calls;
    const WaterfrontLighting *l = sky_draw_prepare(lighting, offset);
    const BoatColor *mask = (const BoatColor *)waterfront_sky_cloud_mask().pixels;
    BoatVec3 forward = boat_vec3_norm(boat_vec3_sub(camera.target, camera.position));
    BoatVec3 right = boat_vec3_norm(boat_vec3_cross(camera.up, forward));
    BoatVec3 up = boat_vec3_cross(forward, right);
    float scale = 2 * tanf(camera.vertical_fov * .5f) / height;
    for (int y = 0; y < height; ++y) {
        BoatVec3 row = boat_vec3_add(forward, boat_vec3_scale(up, (height * .5f - y - .5f) * scale));
        for (int x = 0; x < width; ++x) {
            BoatVec3 ray = boat_vec3_norm(
                boat_vec3_add(row, boat_vec3_scale(right, (x + .5f - width * .5f) * scale)));
            float u = atan2f(ray.x, ray.z) / (2 * BOAT_PI) + .5f;
            int sx = (int)(u * SKY_WIDTH) % SKY_WIDTH;
            int sy = (int)boat_clamp((1 - ray.y) * .5f * SKY_HEIGHT, 0, SKY_HEIGHT - 1);
            size_t index = (size_t)sy * SKY_WIDTH + (size_t)sx;
            if (sky_draw_cache.stamps[index] != sky_draw_cache.generation) {
                sky_draw_cache.colors[index] = sky_texel(l, mask, sx, sy, offset);
                sky_draw_cache.stamps[index] = sky_draw_cache.generation;
                ++sky_stats.draw_samples;
            } else {
                ++sky_stats.draw_reused;
            }
            pixels[y * width + x]
                = waterfront_squall_sky(sky_draw_cache.colors[index], camera.position, ray, squall);
        }
    }
}

// Authored traffic follows retained Monsungatan and Ostindiefararen centreline vertices.
// Speeds, lane offsets, lamps and occupancy are artistic, not geographic source data.
static const BoatVec3 west_street[] = { { -99.4f, 3.56f, 308.7f }, { -86.9f, 3.56f, 186.7f },
    { -80.6f, 3.56f, 116.5f }, { -73.9f, 3.56f, 53.6f }, { -68.8f, 3.56f, -5.7f },
    { -64.8f, 3.56f, -35.8f }, { -61.5f, 3.56f, -69.6f } };
static const BoatVec3 east_street[] = { { 67.4f, 3.56f, 406.2f }, { 82.5f, 3.56f, 269.5f },
    { 92.7f, 3.56f, 167.2f }, { 95.6f, 3.56f, 133.7f }, { 103.7f, 3.56f, 67.1f } };

static void evaluate_life(
    double time, float (*ground)(float x, float z), WaterfrontSceneFrame *frame)
{
    static const BoatColor colors[] = { { 153, 69, 57, 255 }, { 170, 178, 181, 255 },
        { 51, 88, 117, 255 }, { 183, 142, 72, 255 } };
    frame->lamp_count = 0;
    for (int street = 0; street < 2; ++street) {
        WaterfrontStreet route = waterfront_scene_street(street);
        float length = 0;
        for (int i = 1; i < route.point_count; ++i)
            length += boat_vec3_dist(route.points[i - 1], route.points[i]);
        int lamp_index = 0;
        for (float distance = 20; distance < length - 12; distance += 27, ++lamp_index) {
            // Capacity covers the two authored routes; validated by the scene test.
            if (frame->lamp_count == WATERFRONT_MAX_LAMPS)
                break;
            BoatVec3 direction;
            BoatVec3 p = waterfront_scene_street_position(route, distance, &direction);
            BoatVec3 side = { direction.z, 0, -direction.x };
            p = boat_vec3_add(p, boat_vec3_scale(side, 2.6f));
            float lift = ground ? ground(p.x, p.z) - 3.5f : 0;
            p.y += lift;
            frame->lamps[frame->lamp_count++]
                = (WaterfrontLampState) { .id = 100 + street * 100 + lamp_index,
                      .street = street,
                      .position = p,
                      .pool_direction = boat_vec3_neg(side),
                      .pole = { .position = { p.x, 6 + lift, p.z }, .scale = { .16f, 5, .16f } },
                      .lens = { p.x, 8.5f + lift, p.z } };
        }
        for (int car = 0; car < 10; ++car) {
            int sign = car % 2 ? 1 : -1;
            // Reduce lane travel in double, then keep the original phase, lane and float wrap.
            float travel = boat_cycle(5.5f + street, time, length);
            float distance = fmodf(car * length / 10 + travel * sign + length, length);
            if (distance < 0)
                distance += length;
            BoatVec3 forward;
            BoatVec3 p = waterfront_scene_street_position(route, distance, &forward);
            forward = boat_vec3_scale(forward, (float)sign);
            BoatVec3 right = { forward.z, 0, -forward.x };
            p = boat_vec3_add(p, boat_vec3_scale(right, 1.25f));
            float lift = ground ? ground(p.x, p.z) - 3.5f : 0;
            p.y += lift;
            float yaw = atan2f(forward.x, forward.z);
            WaterfrontCarState *out = &frame->cars[street * 10 + car];
            *out = (WaterfrontCarState) { .id = 1000 + street * 100 + car * 2,
                .street = street,
                .position = p,
                .forward = forward,
                .right = right,
                .body = { .position = { p.x, 4.2f + lift, p.z },
                    .rotation = { 0, yaw, 0 },
                    .scale = { 1.7f, .9f, 3.9f } },
                .cabin = { .position = { p.x, 4.9f + lift, p.z },
                    .rotation = { 0, yaw, 0 },
                    .scale = { 1.4f, .65f, 1.9f } },
                .color = colors[car % 4],
                .headlight_direction
                = boat_vec3_norm(boat_vec3_add(forward, (BoatVec3) { 0, -.22f, 0 })),
                .pool_position = boat_vec3_add(p, boat_vec3_scale(forward, 2.05f)) };
            for (int end = -1; end <= 1; end += 2)
                for (int side = -1; side <= 1; side += 2) {
                    BoatVec3 lens = boat_vec3_add(p,
                        boat_vec3_add(
                            boat_vec3_scale(forward, end * 2.0f), boat_vec3_scale(right, side * .6f)));
                    lens.y = 4.3f + lift;
                    out->lenses[end > 0][side > 0] = lens;
                }
        }
    }
}

static void evaluate_actors(const BoatSceneDefinition *scene, double time, BoatWater water,
    float (*ground)(float x, float z), WaterfrontSceneFrame *frame)
{
    frame->time = time;
    evaluate_life(time, ground, frame);
    waterfront_harbor_evaluate_scene(scene, water, time, ground, &frame->harbor);
    waterfront_traffic_evaluate_scene(scene, water, time, &frame->traffic);
}

void waterfront_scene_evaluate_actors(double time, BoatWater water, WaterfrontSceneFrame *frame)
{
    evaluate_actors(NULL, time, water, NULL, frame);
}

void waterfront_scene_evaluate(double time, BoatWater water, WaterfrontSceneFrame *frame)
{
    waterfront_scene_evaluate_ground(time, water, NULL, frame);
}

void waterfront_scene_evaluate_ground(
    double time, BoatWater water, float (*ground)(float x, float z), WaterfrontSceneFrame *frame)
{
    waterfront_scene_evaluate_ground_scene(NULL, time, water, ground, frame);
}

void waterfront_scene_evaluate_scene(
    const BoatSceneDefinition *scene, double time, BoatWater water, WaterfrontSceneFrame *frame)
{
    waterfront_scene_evaluate_ground_scene(scene, time, water, NULL, frame);
}

void waterfront_scene_evaluate_ground_scene(const BoatSceneDefinition *scene, double time,
    BoatWater water, float (*ground)(float x, float z), WaterfrontSceneFrame *frame)
{
    *frame = (WaterfrontSceneFrame) { 0 };
    frame->bridge = (Transform3D) {
        .position = { 11, 7, 126 }, .rotation = { 0, -.08f, 0 }, .scale = { 68, 1, 3 }
    };
    frame->bridge_color = (BoatColor) { 119, 128, 145, 255 };
    frame->lighting = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
    evaluate_actors(scene, time, water, ground, frame);
}

WaterfrontStreet waterfront_scene_street(int index)
{
    return index
        ? (WaterfrontStreet) { east_street, (int)(sizeof(east_street) / sizeof(east_street[0])) }
        : (WaterfrontStreet) { west_street, (int)(sizeof(west_street) / sizeof(west_street[0])) };
}

BoatVec3 waterfront_scene_street_position(
    WaterfrontStreet street, float distance, BoatVec3 *direction)
{
    for (int i = 1; i < street.point_count; ++i) {
        BoatVec3 delta = boat_vec3_sub(street.points[i], street.points[i - 1]);
        float length = boat_vec3_len(delta);
        if (distance <= length || i == street.point_count - 1) {
            *direction = boat_vec3_scale(delta, 1 / length);
            return boat_vec3_add(street.points[i - 1], boat_vec3_scale(*direction, distance));
        }
        distance -= length;
    }
    return street.points[0];
}

// A sparse, low-poly gull: pointed body, swept wings, and charcoal outer feathers.
// Nose is local +X so wingbeats/banking rotate around X before heading around Y.
const Mesh3D *waterfront_gull_mesh(int part)
{
    static const BoatVec3 body[] = { { .65f, 0, 0 }, { -.55f, 0, 0 }, { 0, .16f, 0 },
        { 0, -.13f, 0 }, { 0, 0, .14f }, { 0, 0, -.14f } };
    static const Triangle3D body_faces[] = {
        { { 0, 2, 4 }, { 226, 225, 216, 255 } },
        { { 0, 5, 2 }, { 226, 225, 216, 255 } },
        { { 0, 4, 3 }, { 183, 190, 197, 255 } },
        { { 0, 3, 5 }, { 183, 190, 197, 255 } },
        { { 1, 4, 2 }, { 226, 225, 216, 255 } },
        { { 1, 2, 5 }, { 226, 225, 216, 255 } },
        { { 1, 3, 4 }, { 183, 190, 197, 255 } },
        { { 1, 5, 3 }, { 183, 190, 197, 255 } },
    };
    static const BoatVec3 left[] = { { .18f, 0, 0 }, { -.3f, 0, 0 }, { .08f, 0, -.8f },
        { -.34f, 0, -.9f }, { -.45f, 0, -1.35f } };
    static const BoatVec3 right[] = { { .18f, 0, 0 }, { -.3f, 0, 0 }, { .08f, 0, .8f },
        { -.34f, 0, .9f }, { -.45f, 0, 1.35f } };
    // Both sides are explicit so wings remain visible through a bank or upstroke.
    static const Triangle3D wing_faces[] = {
        { { 0, 1, 2 }, { 220, 222, 217, 255 } },
        { { 2, 1, 0 }, { 185, 195, 204, 255 } },
        { { 1, 3, 2 }, { 220, 222, 217, 255 } },
        { { 2, 3, 1 }, { 185, 195, 204, 255 } },
        { { 2, 3, 4 }, { 54, 63, 76, 255 } },
        { { 4, 3, 2 }, { 54, 63, 76, 255 } },
    };
    static const Mesh3D meshes[] = {
        { body, body_faces, sizeof(body_faces) / sizeof(body_faces[0]) },
        { left, wing_faces, sizeof(wing_faces) / sizeof(wing_faces[0]) },
        { right, wing_faces, sizeof(wing_faces) / sizeof(wing_faces[0]) },
    };
    return &meshes[part];
}

// L4.1: the caller-owned flock definition owns path, cues and avoidance. The scene frame
// copies the same transforms every render pass uses.
void waterfront_boating_gulls(
    double time, BoatVec3 player, BoatVec3 velocity, WaterfrontSceneFrame *frame)
{
    waterfront_boating_gulls_scene(NULL, time, player, velocity, frame);
}

// A serviced actor's route alone does not say where its vessel is: ask the service.
static int service_motion(const void *user, int actor, double time, WaterfrontVesselMotion *motion)
{
    const BoatSceneDefinition *scene = user;
    int service = waterfront_service_for_route(scene, (unsigned)actor);
    if (service < 0)
        return 0;
    for (unsigned v = 0; v < scene->vessel_count; ++v) {
        if (strncmp(scene->vessels[v].id, scene->services[service].vessel, BOAT_SCENE_TEXT))
            continue;
        WaterfrontServiceHull hull;
        if (!waterfront_service_hull(scene, v, time, &hull) || hull.service != (unsigned)service)
            return -1;
        *motion = (WaterfrontVesselMotion) { .position = hull.position,
            .velocity = hull.velocity,
            .heading = hull.heading,
            .yaw_rate = hull.yaw_rate };
        return 1;
    }
    return -1;
}

void waterfront_boating_gulls_scene(const BoatSceneDefinition *scene, double time, BoatVec3 player,
    BoatVec3 velocity, WaterfrontSceneFrame *frame)
{
    _Static_assert(WATERFRONT_FLOCK_MAX_BIRDS == WATERFRONT_HARBOR_GULLS,
        "flock and scene gull capacities must agree");
    _Static_assert(
        WATERFRONT_FLOCK_PARTS == WATERFRONT_GULL_PARTS, "flock and scene gull parts must agree");
    WaterfrontFlockFrame gulls;
    waterfront_flock_evaluate_with(scene && scene->gulls_present ? &scene->gulls : NULL,
        scene && scene->traffic_present ? &scene->traffic : NULL,
        scene && scene->services_present ? service_motion : NULL, scene, time, player, velocity,
        &gulls);
    frame->gull_count = gulls.count;
    memcpy(frame->gulls, gulls.birds, sizeof(gulls.birds));
}
