#include "render/waterfront_lighting.h"
#include "core/boat_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// All three presets share the daytime sun's bearing; only its elevation falls.
static BoatVec3 sun_at(float elevation)
{
    BoatVec2 bearing = boat_vec2_norm((BoatVec2) { .10f, -.87f });
    return (BoatVec3) { bearing.x * cosf(elevation), sinf(elevation), bearing.y * cosf(elevation) };
}

// Day keeps the established scene light, with the deeper-blue sky selected for play review.
static WaterfrontLighting day(void)
{
    return (WaterfrontLighting) {
        .phase = WATERFRONT_DAYLIGHT_DAY,
        .sun_direction = boat_vec3_norm((BoatVec3) { .10f, .48f, -.87f }),
        .ambient = { .48f, .57f, .65f },
        .direct = { 1.0f, .92f, .74f },
        .direct_intensity = .65f,
        .cpu_ambient = .30f,
        .cpu_direct = .70f,
        .cpu_tint = { 1, 1, 1 },
        .sky_horizon = { 160, 213, 242 },
        .sky_zenith = { 22, 91, 190 },
        .sky_gradient = .65f,
        .sun_halo = { 255, 237, 165 },
        .sun_disc = { 255, 244, 184 },
        .halo_strength = .24f,
        .halo_radius = .16f,
        .disc_strength = 1,
        .cloud_underside = { 225, 242, 244 },
        .cloud_rim = { 205, 225, 238 },
        .fog = { 186.0f / 255.0f, 229.0f / 255.0f, 244.0f / 255.0f },
        .fog_start = 145.0f,
        .fog_end = 620.0f,
        .fog_opacity = .38f,
        .water = { 1, 1, 1 },
        .water_shadow = .55f,
        .glint = { 1.0f, .96f, .84f },
        .highlight = { 1, 1, 1 },
        .glint_sparkle = .55f,
        .glint_speed = .55f,
        .window_dark = { 1, 1, 1 },
        .unlit = { 1, 1, 1 },
        .moon_direction = { 0, -1, 0 },
    };
}

// A low sun's glitter is calm: a soft road of light with a few slow sparkles. Dusk keeps the
// same character, so blends from sunset change only its colour.
#define SUNSET_SHEEN .55f
#define SUNSET_SPARKLE .30f
#define SUNSET_SPEED .40f

// Warm, low sun: long shadows, a glowing horizon under it and a glitter path toward it.
static WaterfrontLighting sunset(void)
{
    return (WaterfrontLighting) {
        .phase = WATERFRONT_DAYLIGHT_SUNSET,
        .sun_direction = sun_at(7 * BOAT_DEG2RAD),
        .ambient = { .40f, .38f, .50f },
        .direct = { 1.0f, .62f, .34f },
        .direct_intensity = .95f,
        .cpu_ambient = .24f,
        .cpu_direct = .72f,
        .cpu_tint = { 1.0f, .78f, .62f },
        .sky_horizon = { 252, 176, 116 },
        .sky_zenith = { 60, 86, 156 },
        .sky_gradient = .45f,
        .sun_halo = { 255, 190, 110 },
        .sun_disc = { 255, 234, 172 },
        .horizon_glow = { 255, 132, 72 },
        .halo_strength = .55f,
        .halo_radius = .32f,
        .disc_strength = 1,
        .glow_strength = .70f,
        .cloud_underside = { 240, 152, 128 },
        .cloud_rim = { 192, 114, 120 },
        .fog = { 228.0f / 255.0f, 164.0f / 255.0f, 128.0f / 255.0f },
        .fog_start = 130.0f,
        .fog_end = 600.0f,
        .fog_opacity = .42f,
        .water = { .72f, .68f, .86f },
        .water_shadow = .70f,
        .glint = { 1.0f, .70f, .38f },
        .highlight = { 1.0f, .62f, .34f },
        .glint_sheen = SUNSET_SHEEN,
        .glint_sparkle = SUNSET_SPARKLE,
        .glint_speed = SUNSET_SPEED,
        .window_light = .25f,
        .window_lit = { 1.0f, .80f, .48f },
        .window_dark = { .92f, .82f, .80f },
        .unlit = { .92f, .76f, .68f },
        .moon_direction = { 0, -1, 0 },
    };
}

// Blue dusk after the sun has set: no direct light, a fading afterglow on the horizon, deep
// blue scenery and warm occupied windows.
static WaterfrontLighting dusk(void)
{
    return (WaterfrontLighting) {
        .phase = WATERFRONT_DAYLIGHT_DUSK,
        .sun_direction = sun_at(-5 * BOAT_DEG2RAD),
        .ambient = { .16f, .25f, .42f },
        .direct = { .90f, .50f, .40f },
        .direct_intensity = 0,
        .cpu_ambient = .55f,
        .cpu_direct = .25f,
        .cpu_tint = { .30f, .46f, .74f },
        .sky_horizon = { 104, 118, 168 },
        .sky_zenith = { 22, 36, 84 },
        .sky_gradient = .80f,
        .sun_halo = { 220, 130, 120 },
        .sun_disc = { 255, 200, 150 },
        .horizon_glow = { 236, 130, 96 },
        .halo_strength = .30f,
        .halo_radius = .45f,
        .glow_strength = .50f,
        .cloud_underside = { 70, 78, 120 },
        .cloud_rim = { 58, 64, 104 },
        .fog = { 96.0f / 255.0f, 108.0f / 255.0f, 152.0f / 255.0f },
        .fog_start = 100.0f,
        .fog_end = 520.0f,
        .fog_opacity = .50f,
        .water = { .46f, .70f, .94f },
        .water_shadow = 1,
        .glint_sheen = SUNSET_SHEEN,
        .glint_sparkle = SUNSET_SPARKLE,
        .glint_speed = SUNSET_SPEED,
        .window_light = 1,
        .window_lit = { 1.0f, .80f, .45f },
        .window_dark = { .30f, .40f, .60f },
        .unlit = { .40f, .50f, .72f },
        .moon_direction = { 0, -1, 0 },
    };
}

// The full-day recipes reuse the approved palettes at day, sunset and dusk, with new sun
// bearings supplied by the hour path. Night and dawn are their own recipes so night is not dusk
// with the light removed.
static WaterfrontLighting night(void)
{
    return (WaterfrontLighting) {
        .phase = WATERFRONT_DAYLIGHT_DAY,
        .sun_direction = { 0, 0, 1 },
        .ambient = { .11f, .16f, .28f },
        .direct = { .62f, .76f, 1.0f },
        .direct_intensity = 0,
        .cpu_ambient = .26f,
        .cpu_direct = 0,
        .cpu_tint = { .40f, .52f, .76f },
        .sky_horizon = { 34, 48, 80 },
        .sky_zenith = { 6, 13, 34 },
        .sky_gradient = .90f,
        .sun_halo = { 90, 110, 150 },
        .sun_disc = { 120, 140, 180 },
        .halo_strength = 0,
        .halo_radius = .35f,
        .disc_strength = 0,
        .cloud_underside = { 24, 34, 58 },
        .cloud_rim = { 56, 74, 112 },
        .fog = { 24.0f / 255.0f, 34.0f / 255.0f, 58.0f / 255.0f },
        .fog_start = 90,
        .fog_end = 460,
        .fog_opacity = .50f,
        .water = { .38f, .52f, .76f },
        .water_shadow = 1,
        .glint = { 0 },
        .highlight = { 0 },
        .glint_speed = .35f,
        .window_light = 1,
        .window_lit = { 1.0f, .82f, .52f },
        .window_dark = { .26f, .34f, .50f },
        .unlit = { .42f, .52f, .72f },
        .moon_direction = { 0, -1, 0 },
    };
}

static WaterfrontLighting dawn(void)
{
    return (WaterfrontLighting) {
        .phase = WATERFRONT_DAYLIGHT_DAY,
        .sun_direction = { 0, 0, 1 },
        .ambient = { .22f, .25f, .40f },
        .direct = { .90f, .60f, .50f },
        .direct_intensity = 0,
        .cpu_ambient = .42f,
        .cpu_direct = 0,
        .cpu_tint = { .42f, .50f, .70f },
        .sky_horizon = { 92, 88, 132 },
        .sky_zenith = { 18, 28, 64 },
        .sky_gradient = .70f,
        .sun_halo = { 220, 130, 120 },
        .sun_disc = { 255, 190, 150 },
        .horizon_glow = { 200, 110, 90 },
        .halo_strength = .25f,
        .halo_radius = .50f,
        .glow_strength = .35f,
        .cloud_underside = { 55, 58, 90 },
        .cloud_rim = { 48, 52, 84 },
        .fog = { 70.0f / 255.0f, 78.0f / 255.0f, 112.0f / 255.0f },
        .fog_start = 110,
        .fog_end = 500,
        .fog_opacity = .45f,
        .water = { .45f, .58f, .82f },
        .water_shadow = 1,
        .glint = { 1.0f, .60f, .40f },
        .highlight = { 1.0f, .60f, .45f },
        .glint_sheen = SUNSET_SHEEN,
        .glint_sparkle = SUNSET_SPARKLE,
        .glint_speed = SUNSET_SPEED,
        .window_light = .75f,
        .window_lit = { 1.0f, .80f, .48f },
        .window_dark = { .45f, .50f, .66f },
        .unlit = { .55f, .60f, .76f },
        .moon_direction = { 0, -1, 0 },
    };
}

static WaterfrontLighting sunrise(void)
{
    return (WaterfrontLighting) {
        .phase = WATERFRONT_DAYLIGHT_DAY,
        .sun_direction = { 0, 0, 1 },
        .ambient = { .35f, .34f, .44f },
        .direct = { 1.0f, .55f, .32f },
        .direct_intensity = .90f,
        .cpu_ambient = .34f,
        .cpu_direct = .60f,
        .cpu_tint = { 1.0f, .80f, .68f },
        .sky_horizon = { 250, 170, 130 },
        .sky_zenith = { 55, 90, 160 },
        .sky_gradient = .48f,
        .sun_halo = { 255, 180, 110 },
        .sun_disc = { 255, 234, 172 },
        .horizon_glow = { 255, 120, 80 },
        .halo_strength = .50f,
        .halo_radius = .35f,
        .disc_strength = 1,
        .glow_strength = .60f,
        .cloud_underside = { 235, 150, 135 },
        .cloud_rim = { 180, 110, 120 },
        .fog = { 210.0f / 255.0f, 150.0f / 255.0f, 130.0f / 255.0f },
        .fog_start = 125,
        .fog_end = 600,
        .fog_opacity = .40f,
        .water = { .70f, .68f, .88f },
        .water_shadow = .70f,
        .glint = { 1.0f, .65f, .35f },
        .highlight = { 1.0f, .60f, .32f },
        .glint_sheen = SUNSET_SHEEN,
        .glint_sparkle = SUNSET_SPARKLE,
        .glint_speed = SUNSET_SPEED,
        .window_light = .18f,
        .window_lit = { 1.0f, .80f, .48f },
        .window_dark = { .90f, .82f, .82f },
        .unlit = { .90f, .76f, .70f },
        .moon_direction = { 0, -1, 0 },
    };
}

static WaterfrontLighting morning(void)
{
    WaterfrontLighting l = day();
    l.ambient = (BoatVec3) { .46f, .55f, .63f };
    l.direct = (BoatVec3) { 1.0f, .91f, .75f };
    l.sky_horizon = (BoatVec3) { 200, 230, 242 };
    l.sky_zenith = (BoatVec3) { 64, 148, 216 };
    l.sky_gradient = .85f;
    l.fog = (BoatVec3) { 200.0f / 255.0f, 230.0f / 255.0f, 242.0f / 255.0f };
    return l;
}

static WaterfrontLighting afternoon(void)
{
    WaterfrontLighting l = day();
    l.ambient = (BoatVec3) { .50f, .53f, .58f };
    l.direct = (BoatVec3) { 1.0f, .86f, .62f };
    l.cpu_tint = (BoatVec3) { 1.0f, .97f, .92f };
    l.sky_horizon = (BoatVec3) { 208, 224, 228 };
    l.sky_zenith = (BoatVec3) { 70, 150, 210 };
    l.sky_gradient = .85f;
    l.fog = (BoatVec3) { 200.0f / 255.0f, 218.0f / 255.0f, 226.0f / 255.0f };
    l.water = (BoatVec3) { 1.0f, .98f, .94f };
    l.unlit = (BoatVec3) { .98f, .92f, .86f };
    return l;
}

static BoatVec3 mix3(BoatVec3 a, BoatVec3 b, float t) { return boat_vec3_lerp(a, b, t); }

static WaterfrontLighting mix(WaterfrontLighting a, WaterfrontLighting b, float t, float phase)
{
    float elevation = boat_lerp(asinf(a.sun_direction.y), asinf(b.sun_direction.y), t);
    return (WaterfrontLighting) {
        .phase = phase,
        .sun_direction = sun_at(elevation),
        .ambient = mix3(a.ambient, b.ambient, t),
        .direct = mix3(a.direct, b.direct, t),
        .direct_intensity = boat_lerp(a.direct_intensity, b.direct_intensity, t),
        .cpu_ambient = boat_lerp(a.cpu_ambient, b.cpu_ambient, t),
        .cpu_direct = boat_lerp(a.cpu_direct, b.cpu_direct, t),
        .cpu_tint = mix3(a.cpu_tint, b.cpu_tint, t),
        .sky_horizon = mix3(a.sky_horizon, b.sky_horizon, t),
        .sky_zenith = mix3(a.sky_zenith, b.sky_zenith, t),
        .sky_gradient = boat_lerp(a.sky_gradient, b.sky_gradient, t),
        .sun_halo = mix3(a.sun_halo, b.sun_halo, t),
        .sun_disc = mix3(a.sun_disc, b.sun_disc, t),
        .horizon_glow = mix3(a.horizon_glow, b.horizon_glow, t),
        .halo_strength = boat_lerp(a.halo_strength, b.halo_strength, t),
        .halo_radius = boat_lerp(a.halo_radius, b.halo_radius, t),
        .disc_strength = boat_lerp(a.disc_strength, b.disc_strength, t),
        .glow_strength = boat_lerp(a.glow_strength, b.glow_strength, t),
        .cloud_underside = mix3(a.cloud_underside, b.cloud_underside, t),
        .cloud_rim = mix3(a.cloud_rim, b.cloud_rim, t),
        .fog = mix3(a.fog, b.fog, t),
        .fog_start = boat_lerp(a.fog_start, b.fog_start, t),
        .fog_end = boat_lerp(a.fog_end, b.fog_end, t),
        .fog_opacity = boat_lerp(a.fog_opacity, b.fog_opacity, t),
        .water = mix3(a.water, b.water, t),
        .water_shadow = boat_lerp(a.water_shadow, b.water_shadow, t),
        .glint = mix3(a.glint, b.glint, t),
        .highlight = mix3(a.highlight, b.highlight, t),
        .glint_sheen = boat_lerp(a.glint_sheen, b.glint_sheen, t),
        .glint_sparkle = boat_lerp(a.glint_sparkle, b.glint_sparkle, t),
        .glint_speed = boat_lerp(a.glint_speed, b.glint_speed, t),
        .window_light = boat_lerp(a.window_light, b.window_light, t),
        .window_lit = mix3(a.window_lit, b.window_lit, t),
        .window_dark = mix3(a.window_dark, b.window_dark, t),
        .unlit = mix3(a.unlit, b.unlit, t),
        .moon_direction = a.moon_direction,
        .moon_halo = mix3(a.moon_halo, b.moon_halo, t),
        .moon_disc = mix3(a.moon_disc, b.moon_disc, t),
        .moon_halo_strength = boat_lerp(a.moon_halo_strength, b.moon_halo_strength, t),
        .moon_halo_radius = boat_lerp(a.moon_halo_radius, b.moon_halo_radius, t),
        .moon_disc_strength = boat_lerp(a.moon_disc_strength, b.moon_disc_strength, t),
        .moonlight = boat_lerp(a.moonlight, b.moonlight, t),
    };
}

WaterfrontLighting waterfront_lighting(float phase)
{
    if (!(phase > WATERFRONT_DAYLIGHT_DAY))
        return day();
    if (phase >= WATERFRONT_DAYLIGHT_DUSK)
        return dusk();
    if (phase == WATERFRONT_DAYLIGHT_SUNSET)
        return sunset();
    if (phase < WATERFRONT_DAYLIGHT_SUNSET)
        return mix(day(), sunset(), phase / WATERFRONT_DAYLIGHT_SUNSET, phase);
    return mix(sunset(), dusk(),
        (phase - WATERFRONT_DAYLIGHT_SUNSET)
            / (WATERFRONT_DAYLIGHT_DUSK - WATERFRONT_DAYLIGHT_SUNSET),
        phase);
}

// Artistic hours, not solar claims. Azimuth advances through the day so sunrise and sunset are
// opposite; each segment interpolates angle, never a direction vector through zero. The moon
// follows an opposite night arc, peaking at +12 deg / 180 deg at midnight so it is visible in the
// playable viewport over the water and casts clean long shadows.
typedef struct {
    float hour, elevation, azimuth; // Sun angles, in degrees.
    float moon_elevation, moon_azimuth; // Moon angles, in degrees.
    WaterfrontLighting (*recipe)(void);
} HourAnchor;

static const HourAnchor hour_anchors[] = {
    { 0, -35, 0, 6.5f, 180, night },
    { 4.5f, -12, 30, 1, 250, dawn },
    { 6, 0, 90, -9, 280, sunrise },
    { 9, 38, 135, -24, 320, morning },
    { 12, 58, 180, -35, 360, day },
    { 15, 38, 225, -24, 400, afternoon },
    { 18, 4, 270, -9, 440, sunset },
    { 19.5f, -6, 290, 1, 470, dusk },
    { 21.5f, -25, 320, 5, 505, night },
    { 24, -35, 360, 6.5f, 540, night },
};

static BoatVec3 sun_path(float elevation, float azimuth)
{
    float e = elevation * BOAT_DEG2RAD, a = azimuth * BOAT_DEG2RAD, horizontal = cosf(e);
    return (BoatVec3) { horizontal * sinf(a), sinf(e), horizontal * cosf(a) };
}

static float smooth(float t) { return t * t * (3 - 2 * t); }

// Three horizon gates keep the setting/rising sun disc visible until its upper limb sinks below
// the sea (even near finite water map edges) while turning off direct scene light at 0 degrees:
// - Direct light, CPU direct light and cast water shadow fade to zero over 5..0 degrees.
// - The sky sun disc stays at full strength down to -3.0 degrees and fades out below the horizon
//   over -3.0..-6.0 degrees before dusk at -6 degrees.
// - Water glint, highlight, sheen and sparkle fade smoothly as the disc crosses +2.7..-2.7 deg.
static void apply_horizon(WaterfrontLighting *lighting, float elevation_degrees)
{
    float sun_lit = elevation_degrees <= 0
        ? 0
        : smooth(boat_clamp(elevation_degrees / 5.0f, 0, 1)); // Five-degree fade, in degrees.
    float glint_visible = smooth(boat_clamp((elevation_degrees + 2.7f) / 5.4f, 0, 1));
    lighting->direct_intensity *= sun_lit;
    lighting->cpu_direct *= sun_lit;
    lighting->disc_strength = smooth(boat_clamp((elevation_degrees + 6.0f) / 3.0f, 0, 1));
    lighting->glint = boat_vec3_scale(lighting->glint, glint_visible);
    lighting->highlight = boat_vec3_scale(lighting->highlight, glint_visible);
    lighting->glint_sheen *= glint_visible;
    lighting->glint_sparkle *= glint_visible;
    lighting->water_shadow = boat_lerp(1, lighting->water_shadow, sun_lit);
}

// Moonlight takes over directional shading, soft shadows and silver water glitter once the moon
// rises above the sea horizon (after a brief dark handover lull while both sun and moon are down).
static void apply_moonlight(WaterfrontLighting *lighting, float moon_el)
{
    lighting->moon_disc = (BoatVec3) { 240, 246, 255 };
    lighting->moon_halo = (BoatVec3) { 108, 144, 210 };
    lighting->moon_halo_radius = .34f;
    lighting->moon_disc_strength = smooth(boat_clamp((moon_el + 6.0f) / 3.0f, 0, 1));
    lighting->moon_halo_strength = .44f * smooth(boat_clamp((moon_el + 6.0f) / 10.0f, 0, 1));
    float color_blend = smooth(boat_clamp((moon_el + 4.0f) / 6.0f, 0, 1));
    lighting->direct = mix3(lighting->direct, (BoatVec3) { .62f, .76f, 1.0f }, color_blend);
    float moon_lit = moon_el <= 0 ? 0 : smooth(boat_clamp(moon_el / 5.0f, 0, 1));
    lighting->moonlight = moon_lit;
    if (moon_lit > 0) {
        lighting->direct_intensity = .42f * moon_lit;
        lighting->cpu_direct = .42f * moon_lit;
        lighting->water_shadow = boat_lerp(1.0f, .72f, moon_lit);
        lighting->glint = boat_vec3_scale((BoatVec3) { .74f, .86f, 1.0f }, moon_lit);
        lighting->highlight = boat_vec3_scale((BoatVec3) { .66f, .78f, 1.0f }, moon_lit);
        lighting->glint_sheen = .48f * moon_lit;
        lighting->glint_sparkle = .26f * moon_lit;
    }
}

bool waterfront_hour_normalize(float hour, float *wrapped)
{
    if (!isfinite(hour))
        return false;
    double value = fmod((double)hour, 24.0);
    if (value < 0)
        value += 24.0;
    float result = (float)value;
    if (result >= 24.0f || result == 0)
        result = 0; // Also canonicalizes -0.
    *wrapped = result;
    return true;
}

bool waterfront_hour_parse(const char *text, float *hour)
{
    char *end;
    float value = strtof(text, &end);
    if (end == text || *end)
        return false;
    return waterfront_hour_normalize(value, hour);
}

bool waterfront_lighting_hour(float hour, WaterfrontLighting *lighting)
{
    float h;
    if (!waterfront_hour_normalize(hour, &h))
        return false;
    size_t i = 0;
    while (i + 2 < sizeof(hour_anchors) / sizeof(*hour_anchors) && h >= hour_anchors[i + 1].hour)
        ++i;
    const HourAnchor *a = &hour_anchors[i], *b = &hour_anchors[i + 1];
    float elevation = a->elevation, azimuth = a->azimuth;
    float moon_elevation = a->moon_elevation, moon_azimuth = a->moon_azimuth;
    WaterfrontLighting result;
    if (h == a->hour) {
        result = a->recipe();
    } else {
        float t = smooth((h - a->hour) / (b->hour - a->hour));
        result = mix(a->recipe(), b->recipe(), t, WATERFRONT_DAYLIGHT_DAY);
        elevation = boat_lerp(a->elevation, b->elevation, t);
        azimuth = boat_lerp(a->azimuth, b->azimuth, t);
        moon_elevation = boat_lerp(a->moon_elevation, b->moon_elevation, t);
        moon_azimuth = boat_lerp(a->moon_azimuth, b->moon_azimuth, t);
    }
    result.phase = WATERFRONT_DAYLIGHT_DAY;
    result.window_clock = true;
    result.window_minute = (int)floorf(h * 60.0f) % 1440;
    result.sun_direction = sun_path(elevation, azimuth);
    result.moon_direction = sun_path(moon_elevation, moon_azimuth);
    apply_horizon(&result, elevation);
    apply_moonlight(&result, moon_elevation);
    *lighting = result;
    return true;
}

// The authored glint_speed is linearly interpolated between consecutive anchors through the same
// smoothstep as the light. Its integral over an interval of D hours, T of the way in, is analytic:
// D * (a*T + (b - a)*(T^3 - T^4/2)). This reads each anchor's recipe, so the clock has no second
// copy of the artistic speed table and performs no per-frame sweep.
static double glint_interval_area(size_t i, double t)
{
    const HourAnchor *a = &hour_anchors[i], *b = &hour_anchors[i + 1];
    double d = (double)b->hour - (double)a->hour;
    double from = a->recipe().glint_speed, to = b->recipe().glint_speed;
    return d * (from * t + (to - from) * (t * t * t - .5 * t * t * t * t));
}

static double glint_day_area(void)
{
    double area = 0;
    size_t count = sizeof(hour_anchors) / sizeof(*hour_anchors);
    for (size_t i = 0; i + 1 < count; ++i)
        area += glint_interval_area(i, 1.0);
    return area;
}

// Integral of glint_speed from hour zero of the anchor table, with whole days handled analytically
// before walking the existing anchors once for the remainder.
static double glint_primitive(double hour)
{
    double days = floor(hour / 24.0);
    double remaining = hour - days * 24.0;
    double area = days * glint_day_area();
    size_t count = sizeof(hour_anchors) / sizeof(*hour_anchors);
    for (size_t i = 0; i + 1 < count; ++i) {
        double start = (double)hour_anchors[i].hour, end = (double)hour_anchors[i + 1].hour;
        if (remaining <= start)
            break;
        double t = remaining < end ? (remaining - start) / (end - start) : 1.0;
        area += glint_interval_area(i, t);
        if (remaining <= end)
            break;
    }
    return area;
}

bool waterfront_glitter_clock(double unwrapped_hour, double cycle_seconds, double *seconds)
{
    if (!isfinite(unwrapped_hour) || !isfinite(cycle_seconds) || !(cycle_seconds > 0))
        return false;
    double value = (glint_primitive(unwrapped_hour) - glint_primitive(12.0)) * cycle_seconds / 24.0;
    if (!isfinite(value))
        return false;
    *seconds = value;
    return true;
}

// Exact: boat_vec3_equals tolerates differences that would change the panorama.
static bool same3(BoatVec3 a, BoatVec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

bool waterfront_lighting_same_sky(const WaterfrontLighting *a, const WaterfrontLighting *b)
{
    return same3(a->sun_direction, b->sun_direction) && same3(a->sky_horizon, b->sky_horizon)
        && same3(a->sky_zenith, b->sky_zenith) && a->sky_gradient == b->sky_gradient
        && same3(a->sun_halo, b->sun_halo) && same3(a->sun_disc, b->sun_disc)
        && same3(a->horizon_glow, b->horizon_glow) && a->halo_strength == b->halo_strength
        && a->halo_radius == b->halo_radius && a->disc_strength == b->disc_strength
        && a->glow_strength == b->glow_strength && same3(a->cloud_underside, b->cloud_underside)
        && same3(a->cloud_rim, b->cloud_rim) && same3(a->moon_direction, b->moon_direction)
        && same3(a->moon_halo, b->moon_halo) && same3(a->moon_disc, b->moon_disc)
        && a->moon_halo_strength == b->moon_halo_strength
        && a->moon_halo_radius == b->moon_halo_radius
        && a->moon_disc_strength == b->moon_disc_strength;
}

bool waterfront_daylight_parse(const char *text, float *phase)
{
    static const struct {
        const char *name;
        float phase;
    } names[] = { { "day", WATERFRONT_DAYLIGHT_DAY }, { "sunset", WATERFRONT_DAYLIGHT_SUNSET },
        { "dusk", WATERFRONT_DAYLIGHT_DUSK } };
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i)
        if (strcmp(text, names[i].name) == 0) {
            *phase = names[i].phase;
            return true;
        }
    char *end;
    float value = strtof(text, &end);
    if (end == text || *end || !(value >= 0 && value <= 1))
        return false;
    *phase = value;
    return true;
}

BoatColor waterfront_window_tint(BoatColor glass, float lit, const WaterfrontLighting *lighting)
{
    float t = lighting->window_light;
    if (!(t > 0))
        return (BoatColor) { glass.r, glass.g, glass.b, 255 };
    BoatVec3 day = { glass.r, glass.g, glass.b };
    BoatVec3 night = boat_vec3_lerp(
        boat_vec3_mul(day, lighting->window_dark), boat_vec3_scale(lighting->window_lit, 255), lit);
    BoatVec3 c = boat_vec3_lerp(day, night, t);
    return (BoatColor) { (uint8_t)roundf(boat_clamp(c.x, 0, 255)),
        (uint8_t)roundf(boat_clamp(c.y, 0, 255)), (uint8_t)roundf(boat_clamp(c.z, 0, 255)), 255 };
}
