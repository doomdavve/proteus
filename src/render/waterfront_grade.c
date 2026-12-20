#include "render/waterfront_grade.h"
#include "core/boat_math.h"
#include "render/waterfront_lighting.h"

// The approved sunset and dusk presets are shaded in full by WaterfrontLighting; their grades
// stay neutral until a reviewed change. Bloom is the only difference from the 8-bit look.
static WaterfrontGrade neutral(float phase)
{
    return (WaterfrontGrade) { .phase = phase,
        .exposure = 1,
        .contrast = 1,
        .saturation = 1,
        .gain = { 1, 1, 1 },
        .bloom_threshold = 1,
        .bloom_knee = .25f,
        .bloom_strength = .2f };
}

static WaterfrontGrade day(void) { return neutral(WATERFRONT_DAYLIGHT_DAY); }

static WaterfrontGrade sunset(void) { return neutral(WATERFRONT_DAYLIGHT_SUNSET); }

static WaterfrontGrade dusk(void) { return neutral(WATERFRONT_DAYLIGHT_DUSK); }

static WaterfrontGrade mix(WaterfrontGrade a, WaterfrontGrade b, float t, float phase)
{
    return (WaterfrontGrade) { .phase = phase,
        .exposure = boat_lerp(a.exposure, b.exposure, t),
        .contrast = boat_lerp(a.contrast, b.contrast, t),
        .saturation = boat_lerp(a.saturation, b.saturation, t),
        .lift = boat_vec3_lerp(a.lift, b.lift, t),
        .gain = boat_vec3_lerp(a.gain, b.gain, t),
        .bloom_threshold = boat_lerp(a.bloom_threshold, b.bloom_threshold, t),
        .bloom_knee = boat_lerp(a.bloom_knee, b.bloom_knee, t),
        .bloom_strength = boat_lerp(a.bloom_strength, b.bloom_strength, t) };
}

WaterfrontGrade waterfront_grade(float phase)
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

bool waterfront_grade_hour(float hour, WaterfrontGrade *grade)
{
    float wrapped;
    if (!waterfront_hour_normalize(hour, &wrapped))
        return false;
    (void)wrapped;
    *grade = neutral(WATERFRONT_DAYLIGHT_DAY);
    return true;
}

bool waterfront_grade_neutral(const WaterfrontGrade *grade)
{
    return grade->exposure == 1 && grade->contrast == 1 && grade->saturation == 1
        && grade->lift.x == 0 && grade->lift.y == 0 && grade->lift.z == 0 && grade->gain.x == 1
        && grade->gain.y == 1 && grade->gain.z == 1;
}
