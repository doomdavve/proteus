#ifndef PROTEUS_WATERFRONT_LIGHTING_H
#define PROTEUS_WATERFRONT_LIGHTING_H

#include "core/boat_types.h"

#include <stdbool.h>

// Fixed daylight phases. Zero is the original daytime look and the zero-initialized default.
#define WATERFRONT_DAYLIGHT_DAY 0.0f
#define WATERFRONT_DAYLIGHT_SUNSET 0.5f
#define WATERFRONT_DAYLIGHT_DUSK 1.0f

// The presentation light of one frame: sky, sun, fill, haze, water and window light that agree
// about the time of day. Evaluated from an explicit normalized daylight phase, never the wall
// clock, and owned by the caller, which hands the same value to the sky panorama and to the CPU
// and GPU renderers with their water and reflections. Colours are 0..1 unless noted.
typedef struct {
    float phase; // Clamped 0 (day) .. 1 (dusk) phase this was evaluated from.
    BoatVec3 sun_direction; // Unit, toward the sun; also the shadow and glitter direction.
    // GPU shading: ambient fill plus the sun's colour times its intensity.
    BoatVec3 ambient, direct;
    float direct_intensity;
    // CPU flat shading: brightness is ambient + direct * N.L, times the tint.
    float cpu_ambient, cpu_direct;
    BoatVec3 cpu_tint;
    // Sky panorama, in 0..255 channel values: the vertical gradient reaches the zenith at
    // sky_gradient elevation; a halo and disc around the sun; a warm glow along the horizon
    // under the sun (none by day); the cloud deck's light and shade palette.
    BoatVec3 sky_horizon, sky_zenith;
    float sky_gradient;
    BoatVec3 sun_halo, sun_disc, horizon_glow;
    float halo_strength, halo_radius, disc_strength, glow_strength;
    BoatVec3 cloud_underside, cloud_rim;
    // Distance haze over scenery.
    BoatVec3 fog;
    float fog_start, fog_end, fog_opacity;
    // Water: multiplies the body colour and foam; the brightness left in sun shadow (1 casts
    // none); sun glitter colour (zero hides it); and a multiplier on the specular highlight.
    BoatVec3 water;
    float water_shadow;
    BoatVec3 glint, highlight;
    // Glitter character: a road of reflected sun (0 by day), the share of single-pixel sparkles
    // kept (below 1 they also fade out with distance) and their wave speed.
    float glint_sheen, glint_sparkle, glint_speed;
    // Windows: 0 shows daytime glass; 1 lights occupied windows in window_lit and multiplies
    // the others by window_dark.
    float window_light;
    BoatVec3 window_lit, window_dark;
    // Multiplies self-coloured surfaces that are not lights, such as gulls and traffic wakes.
    BoatVec3 unlit;
    // Moon panorama, in 0..255 channel values: unit direction toward the moon, soft cool halo
    // and crisp disc. Zero strengths hide the moon (legacy fixed day/sunset/dusk phases).
    BoatVec3 moon_direction;
    BoatVec3 moon_halo, moon_disc;
    float moon_halo_strength, moon_halo_radius, moon_disc_strength;
    // 0 when the sun drives directional shading/shadows/glitter; >0 when the moon does.
    float moonlight;
    // The clock behind the window light, from waterfront_lighting_hour: lit windows then follow
    // their schedule (building_window_lit) at WINDOW_MINUTE, the minute of the day. A fixed
    // daylight phase has none and lights every occupied window.
    bool window_clock;
    int window_minute;
} WaterfrontLighting;

// Active directional light: the moon at night when moonlight > 0, otherwise the sun.
static inline BoatVec3 waterfront_lighting_light_direction(const WaterfrontLighting *lighting)
{
    return lighting->moonlight > 0 ? lighting->moon_direction : lighting->sun_direction;
}

// Shared window blend: daylight glass toward occupied warm light or dark unoccupied glass.
// LIT is a lit share in 0..1 (also used for reveal bands by the Outer renderer).
BoatColor waterfront_window_tint(BoatColor glass, float lit, const WaterfrontLighting *lighting);

// The minute building_window_lit takes: the lighting's clock, or -1 without one.
static inline int waterfront_window_minute(const WaterfrontLighting *lighting)
{
    return lighting->window_clock ? lighting->window_minute : -1;
}

// The light at PHASE (clamped to 0..1), interpolating day, sunset and dusk. Each fixed phase
// returns its preset exactly; phase zero reproduces the original daytime constants.
WaterfrontLighting waterfront_lighting(float phase);
// True when A and B paint the same sky panorama.
bool waterfront_lighting_same_sky(const WaterfrontLighting *a, const WaterfrontLighting *b);
// A daylight phase named day, sunset or dusk, or a number in 0..1. False otherwise.
bool waterfront_daylight_parse(const char *text, float *phase);

// Full-day presentation time. Finite HOUR values wrap into [0,24): 24 and -0 become 0, -1 is
// 23, and 25 is 1. Non-finite input (NAN or an infinity) is invalid. On failure the output is
// left untouched.
bool waterfront_hour_normalize(float hour, float *wrapped);
bool waterfront_hour_parse(const char *text, float *hour);
// Evaluate the artistic day at HOUR. The legacy PHASE member is always WATERFRONT_DAYLIGHT_DAY;
// a clock hour is never stored there or passed to waterfront_grade(phase). Invalid HOUR returns
// false and leaves *lighting untouched. Anchors and the sun path are provisional art.
bool waterfront_lighting_hour(float hour, WaterfrontLighting *lighting);

// Explicit presentation timeline for sun glitter, measured in seconds. Playtest ticks advance this
// integral directly, so its value can be seeked, saved and resumed independently of history. This
// is distinct from the fixed-light compatibility path where authored glint_speed scales wave time:
// this clock integrates that same speed over the day and scales the
// integral by cycle_seconds per full day. Zero is anchored at unwrapped hour 12, and finite hours
// may be negative or span multiple days. The period must be finite and positive. Returns false
// and leaves *seconds untouched for invalid input or a non-finite result.
bool waterfront_glitter_clock(double unwrapped_hour, double cycle_seconds, double *seconds);

#endif
