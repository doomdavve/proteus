#include "core/boat_water.h"
#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/boat_model.h"

#include <math.h>
#include <stdlib.h>

// Internal queries borrow the settings: BoatWater carries its whole wake history by value.
static BoatWaterSample query(const BoatWater *water, BoatVec2 position, double time);

BoatWaterSample boat_water_query_borrowed(const BoatWater *water, BoatVec2 position, double time)
{
    return query(water, position, time);
}

static float pose_height(const BoatWater *water, BoatVec3 p, double time)
{
    return query(water, (BoatVec2) { -p.x, p.z }, time).height;
}

Transform3D boat_water_pose(
    BoatWater water, double time, BoatVec3 p, float yaw, float length, float beam)
{
    BoatMat4 heading = boat_mat4_rotate_y(yaw);
    BoatVec3 fore
        = boat_vec3_add(p, boat_vec3_transform((BoatVec3) { 0, 0, -length * .35f }, heading));
    BoatVec3 aft
        = boat_vec3_add(p, boat_vec3_transform((BoatVec3) { 0, 0, length * .35f }, heading));
    BoatVec3 left
        = boat_vec3_add(p, boat_vec3_transform((BoatVec3) { -beam * .35f, 0, 0 }, heading));
    BoatVec3 right
        = boat_vec3_add(p, boat_vec3_transform((BoatVec3) { beam * .35f, 0, 0 }, heading));
    float f = pose_height(&water, fore, time), a = pose_height(&water, aft, time);
    float l = pose_height(&water, left, time), r = pose_height(&water, right, time);
    p.y = (f + a + l + r) * .25f;
    float pitch = atanf((f - a) / (length * .7f));
    float roll = atanf((r - l) / (beam * .7f));
    BoatMat4 rotation = boat_mat4_mul(
        boat_mat4_mul(boat_mat4_rotate_z(roll), boat_mat4_rotate_x(pitch)), heading);
    return (Transform3D) {
        .position = p, .rotation = boat_model_rotation(rotation), .scale = { 1, 1, 1 }
    };
}

// Three low crossing components. Frequencies approximate deep-water dispersion at this scale.
BoatWater boat_water_gentle(void)
{
    return (BoatWater) { .amplitude = .13f,
        .wavelength = 16,
        .angular_speed = 1.96f,
        .direction = { .6f, -.8f },
        .crossing = { { .amplitude = .06f,
                          .wavelength = 9,
                          .angular_speed = 2.62f,
                          .direction = { -.8f, -.6f } },
            { .amplitude = .025f,
                .wavelength = 5.5f,
                .angular_speed = 3.35f,
                .direction = { .96f, .28f } } } };
}

BoatWater boat_water_test(bool waves, bool current, bool wake)
{
    BoatWater water = waves ? boat_water_gentle() : (BoatWater) { 0 };
    if (current) {
        water.current = (BoatVec2) { .85f, -.25f };
        water.current_width = 32;
    }
    water.wake_amplitude = wake ? .38f : 0;
    return water;
}

static bool displaced(const BoatWater *water)
{
    return water->swell_scale > 0 || water->amplitude != 0 || water->wake_amplitude != 0
        || water->player_wake_enabled || water->objects || water->traffic_objects || water->crowd
        || water->vessel.height > 0 || water->radial != NULL
        || (water->storm.radius > 0 && water->storm.height > 0);
}

bool boat_water_displaced(BoatWater water) { return displaced(&water); }

void boat_water_emit_wake(
    BoatWater *water, BoatVec2 start, BoatVec2 end, double emitted, float duration, float speed)
{
    BoatVec2 delta = boat_vec2_sub(end, start);
    float distance = boat_vec2_len(delta);
    if (!water->player_wake_enabled || speed <= 2 || distance < .2f || duration <= 0)
        return;
    water->player_wake[water->player_wake_next]
        = (BoatWakeSegment) { .position = boat_vec2_scale(boat_vec2_add(start, end), .5f),
              .direction = boat_vec2_scale(delta, 1 / distance),
              .length = fmaxf(distance, 1.2f),
              .emitted = emitted - duration * .5f,
              .amplitude = .65f * boat_clamp((speed - 2) / 10, 0, 1),
              .inverse_speed = duration / distance };
    water->player_wake_next = (water->player_wake_next + 1) % BOAT_WAKE_SEGMENTS;
    if (water->player_wake_count < BOAT_WAKE_SEGMENTS)
        ++water->player_wake_count;
}

int boat_water_wake_uniforms(BoatWater water, double time, float *origins, float *parameters)
{
    int count = 0;
    if (!water.player_wake_enabled)
        return 0;
    for (int i = 0; i < water.player_wake_count; ++i) {
        BoatWakeSegment s = water.player_wake[i];
        double age = time - s.emitted; // Bounded by the gate below before narrowing.
        if (age > BOAT_WAKE_LIFETIME + 1)
            continue;
        float a[] = { -s.position.x, s.position.y, -s.direction.x, s.direction.y };
        float b[] = { s.length, (float)age, s.amplitude, s.inverse_speed };
        for (int j = 0; j < 4; ++j) {
            origins[count * 4 + j] = a[j];
            parameters[count * 4 + j] = b[j];
        }
        ++count;
    }
    return count;
}

// A directional spectrum around the trials' 40 m swell. Independent starting phases
// keep the components from all meeting at the map origin. Amplitudes give roughly the
// same mean square height as C. Short waves spread a little further around the wind.
static const struct {
    float wavelength, amplitude, phase;
    BoatVec2 direction;
} swell[BOAT_SWELL_COUNT] = {
    { 40, 1.00f, 0, { .27f, -.32f } },
    { 33, .71f, 2.3f, { .56f, -.83f } },
    { 48, .55f, 4.1f, { .71f, -.70f } },
    { 27, .44f, 1.2f, { .76f, -.65f } },
    { 56, .38f, 5.3f, { .60f, -.80f } },
    { 22, .28f, 3.7f, { .51f, -.86f } },
    { 17, .20f, .8f, { .68f, -.73f } },
    { 12, .14f, 4.6f, { .47f, -.88f } },
    { 8, .09f, 1.9f, { .79f, -.61f } },
    { 5, .05f, 5.9f, { .59f, -.81f } },
};

// Staggered midpoints in [0, 1] for wind-shift amplitude crossfades: shorter waves turn first
// and the dominant components cross zero at separated times so sea energy never collapses.
static const float swell_shift_mid[BOAT_SWELL_COUNT]
    = { .60f, .32f, .76f, .46f, .80f, .40f, .34f, .28f, .24f, .20f };
static const float SWELL_SHIFT_HALF = .20f;

static BoatVec2 swell_default_dir(void) { return boat_vec2_norm(swell[0].direction); }

static BoatVec2 swell_norm_or_default(BoatVec2 dir)
{
    return boat_vec2_len_sqr(dir) > 1e-6f ? boat_vec2_norm(dir) : swell_default_dir();
}

static BoatVec2 rotate_from_default(BoatVec2 base_dir, BoatVec2 target_dir, BoatVec2 v)
{
    float cs = base_dir.x * target_dir.x + base_dir.y * target_dir.y;
    float sn = base_dir.x * target_dir.y - base_dir.y * target_dir.x;
    return (BoatVec2) { cs * v.x - sn * v.y, sn * v.x + cs * v.y };
}

void boat_water_set_swell_wind(BoatWater *water, BoatVec2 direction)
{
    if (!water)
        return;
    BoatVec2 dir = swell_norm_or_default(direction);
    water->swell_wind = (BoatSwellWind) { .from = dir, .to = dir };
}

void boat_water_set_swell_wind_shift(
    BoatWater *water, BoatVec2 from, BoatVec2 to, double start, float duration, float static_shift)
{
    if (!water)
        return;
    water->swell_wind = (BoatSwellWind) { .from = swell_norm_or_default(from),
        .to = swell_norm_or_default(to),
        .start = start,
        .duration = duration > 0 ? duration : 0,
        .shift = boat_clamp(static_shift, 0, 1) };
}

static float swell_shift_fraction(const BoatWater *water, double time, float *dshift_dt)
{
    if (dshift_dt)
        *dshift_dt = 0;
    if (!water)
        return 0;
    const BoatSwellWind *w = &water->swell_wind;
    if (w->duration > 0) {
        double u = (time - w->start) / (double)w->duration;
        if (u <= 0)
            return 0;
        if (u >= 1)
            return 1;
        if (dshift_dt)
            *dshift_dt = 1.f / w->duration;
        return (float)u;
    }
    return boat_clamp(w->shift, 0, 1);
}

static BoatVec2 swell_wind_eval(
    const BoatWater *water, double time, float out_render_angles[3], BoatVec2 *dwind_dt)
{
    if (dwind_dt)
        *dwind_dt = (BoatVec2) { 0 };
    BoatVec2 from = water ? swell_norm_or_default(water->swell_wind.from) : swell_default_dir();
    BoatVec2 to = (water && boat_vec2_len_sqr(water->swell_wind.to) > 1e-6f)
        ? boat_vec2_norm(water->swell_wind.to)
        : from;
    float a0 = atan2f(from.y, -from.x);
    float a1_raw = atan2f(to.y, -to.x);
    float delta = remainderf(a1_raw - a0, BOAT_TWO_PI);
    if (fabsf(delta) > BOAT_PI - 1e-5f)
        delta = BOAT_PI;
    float a1 = a0 + delta;
    float du_dt = 0;
    float u = swell_shift_fraction(water, time, &du_dt);
    float s = u * u * (3 - 2 * u);
    float ds_dt = (u > 0 && u < 1) ? 6 * u * (1 - u) * du_dt : 0;
    float angle = a0 + delta * s;
    if (out_render_angles) {
        out_render_angles[0] = a0;
        out_render_angles[1] = a1;
        out_render_angles[2] = angle;
    }
    if (dwind_dt && ds_dt != 0 && delta != 0) {
        float da = delta * ds_dt;
        *dwind_dt = (BoatVec2) { sinf(angle) * da, cosf(angle) * da };
    }
    return (BoatVec2) { -cosf(angle), sinf(angle) };
}

BoatVec2 boat_water_swell_wind(const BoatWater *water, double time, float out_render_angles[3])
{
    return swell_wind_eval(water, time, out_render_angles, NULL);
}

float boat_water_coast_blend(const BoatWater *water, double time)
{
    if (!water || !water->coast_next)
        return 0;
    if (water->swell_wind.duration > 0) {
        float u = swell_shift_fraction(water, time, NULL);
        return u * u * (3 - 2 * u);
    }
    return boat_clamp(water->coast_blend, 0, 1);
}

BoatCoastSample boat_water_coast_sample(const BoatWater *water, BoatVec2 position, double time)
{
    if (!water || (!water->coast && !water->coast_next))
        return (BoatCoastSample) { .gain = 1, .exposure = 1 };
    return boat_coast_sample_blend(
        water->coast, water->coast_next, boat_water_coast_blend(water, time), position);
}

void boat_water_coast_window(
    BoatCoastWindow *out, const BoatWater *water, BoatVec2 render_center, double time)
{
    if (!water || (!water->coast && !water->coast_next)) {
        *out = (BoatCoastWindow) { 0 };
        return;
    }
    boat_coast_window_blend(
        out, water->coast, water->coast_next, boat_water_coast_blend(water, time), render_center);
}

static BoatWave swell_component_at(const BoatWater *water, int i, double time, float *out_da_dt)
{
    if (out_da_dt)
        *out_da_dt = 0;
    float length = swell[i].wavelength;
    float scale = water ? water->swell_scale : 0;
    BoatVec2 base_dir = swell_default_dir();
    BoatVec2 from = water ? swell_norm_or_default(water->swell_wind.from) : base_dir;
    BoatVec2 to = (water && boat_vec2_len_sqr(water->swell_wind.to) > 1e-6f)
        ? boat_vec2_norm(water->swell_wind.to)
        : from;
    bool shifting = boat_vec2_dist_sqr(from, to) > 1e-8f;
    float gain = 1, dgain_dt = 0;
    BoatVec2 wind_for_i = from;
    if (shifting) {
        float dshift_dt = 0;
        float shift = swell_shift_fraction(water, time, &dshift_dt);
        float u = (shift - swell_shift_mid[i]) / SWELL_SHIFT_HALF;
        if (u >= 0) {
            wind_for_i = to;
            if (u < 1) {
                gain = u * u * (3 - 2 * u);
                dgain_dt = 6 * u * (1 - u) * (dshift_dt / SWELL_SHIFT_HALF);
            }
        } else {
            wind_for_i = from;
            if (u > -1) {
                float s = -u;
                gain = s * s * (3 - 2 * s);
                dgain_dt = -6 * s * (1 - s) * (dshift_dt / SWELL_SHIFT_HALF);
            }
        }
    }
    BoatVec2 comp_dir = boat_vec2_norm(swell[i].direction);
    if (boat_vec2_dist_sqr(wind_for_i, base_dir) > 1e-8f)
        comp_dir = boat_vec2_norm(rotate_from_default(base_dir, wind_for_i, comp_dir));
    if (out_da_dt)
        *out_da_dt = swell[i].amplitude * scale * dgain_dt;
    return (BoatWave) { .wavelength = length,
        .amplitude = swell[i].amplitude * scale * gain,
        .direction = comp_dir,
        .angular_speed = sqrtf(9.81f * (2 * BOAT_PI / length)) };
}

void boat_water_swell_water_uniforms(
    const BoatWater *water, double time, float parameters[BOAT_SWELL_COUNT * 4])
{
    for (int i = 0; i < BOAT_SWELL_COUNT; ++i) {
        BoatWave w = swell_component_at(water, i, time, NULL);
        float k = 2 * BOAT_PI / w.wavelength;
        parameters[i * 4] = -k * w.direction.x;
        parameters[i * 4 + 1] = k * w.direction.y;
        parameters[i * 4 + 2] = w.amplitude;
        parameters[i * 4 + 3] = boat_phase(w.angular_speed, time) + swell[i].phase;
    }
}

void boat_water_swell_uniforms(float scale, double time, float parameters[BOAT_SWELL_COUNT * 4])
{
    BoatWater water = { .swell_scale = scale };
    boat_water_swell_water_uniforms(&water, time, parameters);
}

void boat_water_wave_uniforms(BoatWater water, double time, float *parameters)
{
    const BoatWave waves[]
        = { { water.amplitude, water.wavelength, water.angular_speed, water.direction },
              water.crossing[0], water.crossing[1] };
    for (int i = 0; i < 3; ++i) {
        float k = waves[i].wavelength > 0 ? 2 * BOAT_PI / waves[i].wavelength : 0;
        parameters[i * 4] = -k * waves[i].direction.x; // Simulation X is reflected.
        parameters[i * 4 + 1] = k * waves[i].direction.y;
        parameters[i * 4 + 2] = waves[i].wavelength > 0 ? waves[i].amplitude : 0;
        parameters[i * 4 + 3] = boat_phase(waves[i].angular_speed, time);
    }
}

static float crossing_clock(const BoatWater *water, double time)
{
    // Emission ends at 12 s and each packet lives 12 s; later times are permanently calm.
    return water->wake_amplitude != 0 && time > 0 && time < 24 ? (float)time : -1;
}

float boat_water_crossing_clock(BoatWater water, double time)
{
    return crossing_clock(&water, time);
}

static BoatVec2 current_at(const BoatWater *water, BoatVec2 position)
{
    float weight = 1;
    if (water->current_width > 0) {
        float x = (position.x - water->current_center) / water->current_width;
        weight = fmaxf(0, 1 - x * x);
        weight *= weight;
    }
    return boat_vec2_scale(water->current, weight);
}

BoatVec2 boat_water_current(BoatWater water, BoatVec2 position)
{
    return current_at(&water, position);
}

bool boat_water_wake_source(BoatWater water, double time, BoatVec2 *position)
{
    float t = (float)fmin(fmax(time, 0), 12); // Inactive positions are clamped to the path.
    *position = boat_vec2_add(water.wake_offset, (BoatVec2) { -24 + 4 * t, -8 });
    return water.wake_amplitude != 0 && time >= 0 && time <= 12;
}

// Compact wave packet with analytic spatial/time derivatives. Keep the matching HLSL
// recipe in assets/shaders/sdl/water.vert/frag.hlsl in sync. It is a scripted wake, not fluid
// simulation.
static void crossing_wake(const BoatWater *water, BoatVec2 p, double time, float *height,
    BoatVec2 *gradient, float *vertical_speed)
{
    float clock = crossing_clock(water, time);
    if (clock < 0)
        return;
    p = boat_vec2_sub(p, water->wake_offset);
    float emitted = (p.x + 24) / 4;
    float age = clock - emitted;
    if (emitted <= 0 || emitted >= 12 || age <= 0 || age >= 12)
        return;
    float radius = sqrtf((p.y + 8) * (p.y + 8) + .25f);
    float q = radius - 2.4f * age;
    if (fabsf(q) >= 5)
        return;
    float k = 2 * BOAT_PI / 6;
    float edge = 1 - q * q / 25;
    float f = sinf(k * q) * edge * edge * edge;
    float df = k * cosf(k * q) * edge * edge * edge - sinf(k * q) * 6 * q / 25 * edge * edge;
    float window = sinf(BOAT_PI * emitted / 12), envelope = sinf(BOAT_PI * age / 12);
    float dw = BOAT_PI / 12 * sinf(2 * BOAT_PI * emitted / 12);
    float de = BOAT_PI / 12 * sinf(2 * BOAT_PI * age / 12);
    window *= window;
    envelope *= envelope;
    float a = water->wake_amplitude;
    *height += a * window * envelope * f;
    gradient->x += a / 4 * ((dw * envelope - window * de) * f + window * envelope * df * 2.4f);
    gradient->y += a * window * envelope * df * (p.y + 8) / radius;
    *vertical_speed += a * window * (de * f - envelope * df * 2.4f);
}

static float wake_smooth(float start, float end, float x, float *derivative)
{
    float t = boat_clamp((x - start) / (end - start), 0, 1);
    *derivative = 6 * t * (1 - t) / (end - start);
    return t * t * (3 - 2 * t);
}

// A path-aligned packet expands from both sides of each travelled segment. Smooth
// normalization bounds overlapping/looped wakes, including all derivative terms.
static void player_wake(const BoatWater *water, BoatVec2 p, double time, float *height,
    BoatVec2 *gradient, float *vertical_speed)
{
    if (!water->player_wake_enabled)
        return;
    float sum = 0, weight = 0, sum_t = 0, weight_t = 0;
    BoatVec2 sum_g = { 0 }, weight_g = { 0 };
    for (int i = 0; i < water->player_wake_count; ++i) {
        const BoatWakeSegment *s = &water->player_wake[i];
        double elapsed = time - s->emitted;
        if (elapsed < -1 || elapsed > BOAT_WAKE_LIFETIME + 1)
            continue;
        float clock = (float)elapsed;
        BoatVec2 delta = boat_vec2_sub(p, s->position);
        BoatVec2 normal = { -s->direction.y, s->direction.x };
        float u = boat_vec2_dot(delta, s->direction);
        if (fabsf(u) >= s->length)
            continue;
        float age = clock - u * s->inverse_speed;
        if (age <= .4f || age >= BOAT_WAKE_LIFETIME)
            continue;
        float v = boat_vec2_dot(delta, normal);
        float radius = sqrtf(v * v + .25f);
        float q = radius - .9f - 1.6f * age;
        if (fabsf(q) >= 4.5f)
            continue;
        float a = 1 - u * u / (s->length * s->length), b = 1 - q * q / 20.25f;
        float wl = a * a * a, wq = b * b * b;
        float dl = -6 * u / (s->length * s->length) * a * a;
        float dq = -6 * q / 20.25f * b * b;
        BoatVec2 age_g = boat_vec2_scale(s->direction, -s->inverse_speed);
        BoatVec2 q_g
            = boat_vec2_sub(boat_vec2_scale(normal, v / radius), boat_vec2_scale(age_g, 1.6f));
        float w = wl * wq, wt = -1.6f * wl * dq;
        BoatVec2 wg
            = boat_vec2_add(boat_vec2_scale(s->direction, dl * wq), boat_vec2_scale(q_g, wl * dq));
        float dr, df;
        float rise = wake_smooth(.4f, 1.4f, age, &dr);
        float fall = 1 - wake_smooth(14, BOAT_WAKE_LIFETIME, age, &df);
        float envelope = rise * fall, de = dr * fall - rise * df;
        // Crests outrun the packet: phase speed 3 m/s, envelope speed 1.6 m/s.
        float phase = q - 1.4f * age;
        BoatVec2 phase_g = boat_vec2_sub(q_g, boat_vec2_scale(age_g, 1.4f));
        float k = 2 * BOAT_PI / 6, wave = sinf(k * phase), slope = k * cosf(k * phase);
        float value = s->amplitude * envelope * wave;
        BoatVec2 value_g = boat_vec2_scale(boat_vec2_add(boat_vec2_scale(age_g, de * wave),
                                               boat_vec2_scale(phase_g, envelope * slope)),
            s->amplitude);
        sum += w * value;
        sum_g = boat_vec2_add(
            sum_g, boat_vec2_add(boat_vec2_scale(wg, value), boat_vec2_scale(value_g, w)));
        sum_t += wt * value + w * s->amplitude * (de * wave - 3.0f * envelope * slope);
        weight += w;
        weight_g = boat_vec2_add(weight_g, wg);
        weight_t += wt;
    }
    float divisor = sqrtf(1 + weight * weight);
    float correction = sum * weight / (1 + weight * weight);
    *height += sum / divisor;
    *gradient = boat_vec2_add(*gradient,
        boat_vec2_scale(boat_vec2_sub(sum_g, boat_vec2_scale(weight_g, correction)), 1 / divisor));
    *vertical_speed += (sum_t - correction * weight_t) / divisor;
}

// Compact smooth crest: q=1-((distance-radius)/2)^2, height=A*q^2.
// The radius envelope and its time derivative both vanish at the configured range limit.
BoatStormSample boat_water_radial_query(BoatRadialWave w, BoatVec2 position, double time)
{
    BoatStormSample out = { 0 };
    double age = time - boat_tick_seconds(w.born);
    if (!w.active || age < 0 || w.range <= 0)
        return out;
    float radius = (float)age * w.speed;
    if (radius >= w.range)
        return out;
    BoatVec2 delta = boat_vec2_sub(position, w.centre);
    float distance = boat_vec2_len(delta), x = (distance - radius) / 2;
    if (fabsf(x) >= 1)
        return out;
    float q = 1 - x * x, fade = 1 - radius / w.range;
    float slope = -2 * w.height * fade * fade * x * q;
    out.height = w.height * fade * fade * q * q;
    out.gradient = distance > 1e-5f ? boat_vec2_scale(delta, slope / distance) : (BoatVec2) { 0 };
    out.vertical_velocity = -w.speed * slope - 2 * w.height * fade * w.speed / w.range * q * q;
    return out;
}

void boat_water_radial_uniforms(const BoatRadialWave *waves, double time, float p[32])
{
    for (unsigned i = 0; i < BOAT_RADIAL_WAVES; ++i) {
        BoatRadialWave w = waves ? waves[i] : (BoatRadialWave) { 0 };
        float radius = (float)(time - boat_tick_seconds(w.born)) * w.speed;
        p[8 * i] = -w.centre.x;
        p[8 * i + 1] = w.centre.y;
        p[8 * i + 2] = radius;
        p[8 * i + 3] = w.active && radius >= 0 && radius < w.range ? w.height : 0;
        p[8 * i + 4] = w.speed;
        p[8 * i + 5] = w.range;
        p[8 * i + 6] = p[8 * i + 7] = 0;
    }
}

BoatVec2 boat_water_storm_centre(BoatStorm storm, double time)
{
    double age = time - storm.started;
    return (BoatVec2) { storm.centre.x + (float)(storm.velocity.x * age),
        storm.centre.y + (float)(storm.velocity.y * age) };
}

float boat_water_storm_grown(BoatStorm storm, double time, float *rate)
{
    if (rate)
        *rate = 0;
    if (storm.build <= 0)
        return 1;
    double age = time - storm.started;
    if (age <= 0)
        return 0;
    if (age >= storm.build)
        return 1;
    float u = (float)(age / storm.build);
    if (rate)
        *rate = 6 * u * (1 - u) / storm.build;
    return u * u * (3 - 2 * u);
}

void boat_water_storm_uniforms(BoatStorm storm, double time, float parameters[12])
{
    BoatVec2 centre = boat_water_storm_centre(storm, time);
    parameters[0] = -centre.x;
    parameters[1] = centre.y;
    parameters[2] = storm.radius;
    // The shaders take the grown height; its growth rate only matters to hull physics.
    parameters[3] = storm.height * boat_water_storm_grown(storm, time, NULL);
    parameters[4] = boat_phase(3.2f, time - storm.started);
    parameters[5] = boat_phase(3.75f, time - storm.started);
    parameters[6] = boat_phase(2.45f, time - storm.started);
    parameters[7] = boat_phase(4.15f, time - storm.started);
    parameters[8] = -storm.velocity.x;
    parameters[9] = storm.velocity.y;
    parameters[10] = boat_phase(.37f, time - storm.started);
    parameters[11] = 0;
}

BoatStormSample boat_water_storm_query(BoatStorm storm, BoatVec2 position, double time)
{
    BoatStormSample sample = { 0 };
    float rate;
    float grown = boat_water_storm_grown(storm, time, &rate);
    if (storm.radius <= 0 || storm.height <= 0 || (grown <= 0 && rate <= 0))
        return sample;
    BoatVec2 p = boat_vec2_sub(position, boat_water_storm_centre(storm, time));
    float r2 = boat_vec2_len_sqr(p) / (storm.radius * storm.radius);
    if (r2 >= 1)
        return sample;
    float edge = 1 - r2, envelope = edge * edge * edge;
    BoatVec2 envelope_gradient
        = boat_vec2_scale(p, -6 * edge * edge / (storm.radius * storm.radius));
    // A directional, non-repeating mixture: nearby headings avoid an egg-carton crossing
    // grid, while long phase bends and asymmetric crests break up parallel regular ridges.
    // Keep the matching production shader recipe in sync.
    const BoatVec2 wave[] = { { .27f, -.32f }, { .38f, -.26f }, { .16f, -.30f }, { .47f, -.18f } };
    const float speed[] = { 3.2f, 3.75f, 2.45f, 4.15f };
    const float amplitude[] = { .8f, .4f, .22f, .12f };
    const float offset[] = { 0, 1.1f, 2.7f, 4.2f };
    const BoatVec2 bend_wave = { .013f, .017f };
    float bend_phase = boat_vec2_dot(p, bend_wave) - boat_phase(.37f, time - storm.started);
    for (int i = 0; i < 4; ++i) {
        float bend = bend_phase + offset[i] * .73f;
        float bend_slope = .85f * cosf(bend);
        float phase = boat_vec2_dot(p, wave[i]) + .85f * sinf(bend) + offset[i]
            - boat_phase(speed[i], time - storm.started);
        float h = storm.height * amplitude[i] * (sinf(phase) + .12f * sinf(2 * phase + .4f));
        float slope = storm.height * amplitude[i] * (cosf(phase) + .24f * cosf(2 * phase + .4f));
        BoatVec2 phase_gradient = boat_vec2_add(wave[i], boat_vec2_scale(bend_wave, bend_slope));
        sample.height += envelope * h;
        sample.gradient = boat_vec2_add(sample.gradient,
            boat_vec2_add(boat_vec2_scale(envelope_gradient, h),
                boat_vec2_scale(phase_gradient, envelope * slope)));
        sample.vertical_velocity -= envelope * slope * (speed[i] + .37f * bend_slope);
    }
    // Translating the compact envelope and its local crests also moves the surface at a
    // fixed world point. Include that term in the physical vertical velocity.
    sample.vertical_velocity -= boat_vec2_dot(sample.gradient, storm.velocity);
    // A growing patch also lifts its crests: d(grown * h)/dt adds rate * h.
    if (grown < 1) {
        sample.vertical_velocity = grown * sample.vertical_velocity + rate * sample.height;
        sample.height *= grown;
        sample.gradient = boat_vec2_scale(sample.gradient, grown);
    }
    return sample;
}

static float smooth_ramp(float edge0, float edge1, float x)
{
    float t = boat_clamp((x - edge0) / (edge1 - edge0), 0, 1);
    return t * t * (3 - 2 * t);
}

static float smooth_ramp_d(float edge0, float edge1, float x, float *derivative)
{
    float span = edge1 - edge0;
    float t = boat_clamp((x - edge0) / span, 0, 1);
    *derivative = t > 0 && t < 1 ? 6 * t * (1 - t) / span : 0;
    return t * t * (3 - 2 * t);
}

// Weak counter-propagating and oblique coastal rebound components derived from the
// incident swell spectrum (matching frequencies and phases). Keep in sync with
// assets/shaders/sdl/water_swell.hlsli.
static const struct {
    int index;
    float weight, phase, cos_rot, sin_rot;
} coast_reflection[4] = {
    { 0, .18f, 1.1f, -1.0f, 0.0f },
    { 3, .28f, 2.5f, -.927184f, .374607f },
    { 5, .38f, 4.0f, -.906308f, -.422618f },
    { 7, .55f, .7f, -.970296f, .241922f },
};

// Shoreline wake taper from coastal phase advance (5 m at shore -> 0, <= 3.75 m -> 1).
// Independent of upwind island shelter so sheltered bays keep healthy wakes.
static float coast_wake_gain(float advance, float *derivative)
{
    float s = boat_clamp(4 * (1 - advance / 5), 0, 1);
    *derivative = s > 0 && s < 1 ? -4.8f * s * (1 - s) : 0;
    return s * s * (3 - 2 * s);
}

static BoatWaterSample query(const BoatWater *water, BoatVec2 position, double time)
{
    BoatWaterSample sample = { .normal = { 0, 1, 0 } };
    BoatVec2 current = current_at(water, position);
    sample.velocity.x = current.x;
    sample.velocity.z = current.y;
    if (!displaced(water))
        return sample;
    const BoatWave waves[]
        = { { water->amplitude, water->wavelength, water->angular_speed, water->direction },
              water->crossing[0], water->crossing[1] };
    BoatVec2 gradient = { 0 };
    bool natural = water->swell_scale > 0;
    bool has_coast = water->coast != NULL || water->coast_next != NULL;
    BoatCoastSample coast = { .gain = 1, .exposure = 1 };
    BoatVec2 wind = { 0 }, dwind_dt = { 0 }, sample_at = position;
    if (natural)
        wind = swell_wind_eval(water, time, NULL, &dwind_dt);
    if (has_coast) {
        coast = boat_water_coast_sample(water, position, time);
        if (natural)
            sample_at = boat_vec2_add(position, boat_vec2_scale(wind, coast.advance));
    }
    for (int i = 0; i < (natural ? BOAT_SWELL_COUNT : 3); ++i) {
        float da_dt = 0;
        BoatWave w = natural ? swell_component_at(water, i, time, &da_dt) : waves[i];
        if ((w.amplitude == 0 && da_dt == 0) || w.wavelength <= 0)
            continue;
        float k = 2 * BOAT_PI / w.wavelength;
        // The packed phase is shared with both shader stages; see boat_water_wave_uniforms.
        float phase = boat_phase(w.angular_speed, time);
        if (natural) {
            // Second-order deep-water profile, with matching derivatives for hull forces.
            // Use the packed wave vector before the dot product, as the shaders do.
            BoatVec2 v = boat_vec2_scale(w.direction, k);
            phase = boat_vec2_dot(v, sample_at) - (phase + swell[i].phase);
            float a = w.amplitude, sn = sinf(phase);
            float derivative = a * cosf(phase) * (1 + 2 * k * a * sn);
            sample.height += a * (sn + k * a * (sn * sn - .5f));
            gradient = boat_vec2_add(gradient, boat_vec2_scale(v, derivative));
            sample.velocity.y -= w.angular_speed * derivative;
            if (da_dt != 0)
                sample.velocity.y += da_dt * (sn + 2 * k * a * (sn * sn - .5f));
        } else {
            phase = k * boat_vec2_dot(w.direction, position) - phase;
            float slope = w.amplitude * k * cosf(phase);
            sample.height += w.amplitude * sinf(phase);
            gradient = boat_vec2_add(gradient, boat_vec2_scale(w.direction, slope));
            sample.velocity.y -= w.amplitude * w.angular_speed * cosf(phase);
        }
    }
    if (natural) {
        float raw_height = sample.height;
        BoatVec2 raw_gradient = gradient;
        if (has_coast) {
            if (coast.advance != 0 && (dwind_dt.x != 0 || dwind_dt.y != 0))
                sample.velocity.y += boat_vec2_dot(gradient, dwind_dt) * coast.advance;
            // Differentiate the phase warp and the amplitude envelope.
            gradient = boat_vec2_add(
                gradient, boat_vec2_scale(coast.advance_gradient, boat_vec2_dot(gradient, wind)));
            raw_gradient = gradient;
            gradient = boat_vec2_add(boat_vec2_scale(gradient, coast.gain),
                boat_vec2_scale(coast.gain_gradient, sample.height));
            sample.height *= coast.gain;
            sample.velocity.y *= coast.gain;
            // Weak reflected rebound off exposed rocky banks in the shoaling zone.
            // Strictly zero at shore edges (gain == 0) and open ocean (advance == 0),
            // and negligible in sheltered lees where gain stays low.
            float dg, da;
            float g_env = smooth_ramp_d(.20f, .68f, coast.gain, &dg);
            float a_env = smooth_ramp_d(0, 2.5f, coast.advance, &da);
            float env = g_env * a_env;
            if (env > 0) {
                float refl_h = 0, refl_vy = 0;
                BoatVec2 refl_g = { 0 };
                for (int r = 0; r < 4; ++r) {
                    int idx = coast_reflection[r].index;
                    float da_dt = 0;
                    BoatWave w = swell_component_at(water, idx, time, &da_dt);
                    if (w.amplitude == 0 && da_dt == 0)
                        continue;
                    float k = 2 * BOAT_PI / w.wavelength;
                    BoatVec2 v = boat_vec2_scale(w.direction, k);
                    float cr = coast_reflection[r].cos_rot, sr = coast_reflection[r].sin_rot;
                    BoatVec2 kr = { cr * v.x + sr * v.y, -sr * v.x + cr * v.y };
                    float ar = w.amplitude * coast_reflection[r].weight;
                    float phase = boat_vec2_dot(kr, sample_at)
                        - (boat_phase(w.angular_speed, time) + swell[idx].phase)
                        + coast_reflection[r].phase;
                    float cs = ar * cosf(phase);
                    float sn = sinf(phase);
                    refl_h += ar * sn;
                    refl_g = boat_vec2_add(refl_g, boat_vec2_scale(kr, cs));
                    refl_vy -= w.angular_speed * cs;
                    if (da_dt != 0)
                        refl_vy += da_dt * coast_reflection[r].weight * sn;
                }
                if (coast.advance != 0 && (dwind_dt.x != 0 || dwind_dt.y != 0))
                    refl_vy += boat_vec2_dot(refl_g, dwind_dt) * coast.advance;
                refl_g = boat_vec2_add(
                    refl_g, boat_vec2_scale(coast.advance_gradient, boat_vec2_dot(refl_g, wind)));
                BoatVec2 env_g = boat_vec2_add(boat_vec2_scale(coast.gain_gradient, dg * a_env),
                    boat_vec2_scale(coast.advance_gradient, g_env * da));
                sample.height += env * refl_h;
                gradient = boat_vec2_add(gradient,
                    boat_vec2_add(boat_vec2_scale(refl_g, env), boat_vec2_scale(env_g, refl_h)));
                sample.velocity.y += env * refl_vy;
            }
        }
        // CPU mesh uses the same high, steep forward faces as the shader. The GPU
        // additionally breaks up the lip and keeps its foam in the history texture.
        float face = -boat_vec2_dot(gradient, wind);
        sample.crest_foam = boat_clamp((face - .17f) / .22f, 0, 1)
            * boat_clamp((sample.height - .6f) / 1.1f, 0, 1);
        // Match whitecap() in water_swell.hlsli. Only the tallest incoming faces
        // carry a continuous lip. Ordinary whitecaps and wake foam stay harmless.
        sample.breaking_lip
            = smooth_ramp(1.45f, 2.25f, sample.height) * smooth_ramp(.06f, .22f, face);
        sample.crest_foam = fmaxf(sample.crest_foam, smooth_ramp(0, .15f, sample.breaking_lip));
        if (has_coast && coast.advance > .25f) {
            // Exposed banks shoal and break into surf bands; sheltered lee water stays calm.
            float exposed = smooth_ramp(.32f, .78f, coast.exposure);
            if (exposed > 0) {
                float raw_face = -boat_vec2_dot(raw_gradient, wind);
                float shoal = smooth_ramp(.35f, 4.2f, coast.advance) * exposed;
                float breaker = shoal * smooth_ramp(.09f, .30f, raw_face)
                    * smooth_ramp(.22f, 1.05f, raw_height);
                float near_shore = smooth_ramp(3.8f, 4.95f, coast.advance) * exposed;
                float surge = smooth_ramp(-.28f, .55f, raw_height);
                float surf = near_shore * surge * .85f;
                sample.crest_foam = fmaxf(sample.crest_foam, fmaxf(breaker, surf));
            }
        }
    }
    float wake_height = 0, wake_vy = 0;
    BoatVec2 wake_gradient = { 0 };
    float wake_scale = 1, wake_scale_dadv = 0;
    if (has_coast)
        wake_scale = coast_wake_gain(coast.advance, &wake_scale_dadv);
    if (water->radial)
        for (unsigned i = 0; i < BOAT_RADIAL_WAVES; ++i) {
            BoatStormSample ring = boat_water_radial_query(water->radial[i], position, time);
            wake_height += ring.height;
            wake_gradient = boat_vec2_add(wake_gradient, ring.gradient);
            wake_vy += ring.vertical_velocity;
            sample.crest_foam
                = fmaxf(sample.crest_foam, boat_clamp(wake_scale * ring.height / .8f, 0, 1));
        }
    if (water->storm.radius > 0 && water->storm.height > 0) {
        BoatStormSample storm = boat_water_storm_query(water->storm, position, time);
        wake_height += storm.height;
        wake_gradient = boat_vec2_add(wake_gradient, storm.gradient);
        wake_vy += storm.vertical_velocity;
        sample.crest_foam = boat_clamp(wake_scale * storm.height / .8f, 0, 1);
    }
    crossing_wake(water, position, time, &wake_height, &wake_gradient, &wake_vy);
    if (water->vessel.height > 0) {
        BoatVesselWakeSample q = boat_vessel_wake_query(water->vessel, position, time);
        wake_height += q.height;
        wake_gradient = boat_vec2_add(wake_gradient, q.gradient);
        wake_vy += q.vertical_velocity;
    }
    player_wake(water, position, time, &wake_height, &wake_gradient, &wake_vy);
    BoatWakeObjectSample wakes[3];
    unsigned pools = 0;
    if (water->objects)
        wakes[pools++] = boat_wake_objects_query(water->objects, position);
    if (water->traffic_objects)
        wakes[pools++] = boat_wake_objects_query(water->traffic_objects, position);
    if (water->crowd)
        wakes[pools++] = boat_wake_crowd_query(water->crowd, position, time);
    for (unsigned i = 0; i < pools; ++i) {
        wake_height += wakes[i].height;
        sample.crest_foam += wake_scale * wakes[i].crest_foam;
        wake_gradient = boat_vec2_add(wake_gradient, wakes[i].gradient);
        wake_vy += wakes[i].vertical_velocity;
    }
    sample.height += wake_scale * wake_height;
    gradient = boat_vec2_add(gradient,
        boat_vec2_add(boat_vec2_scale(wake_gradient, wake_scale),
            boat_vec2_scale(coast.advance_gradient, wake_scale_dadv * wake_height)));
    sample.velocity.y += wake_scale * wake_vy;
    // Material surface velocity includes the current's travel along the local slope.
    sample.velocity.y += boat_vec2_dot(current, gradient);
    sample.normal = boat_vec3_norm((BoatVec3) { -gradient.x, 1, -gradient.y });
    // Horizontal velocity is the authored current; waves add vertical surface motion.
    return sample;
}

BoatWaterSample boat_water_query(BoatWater water, BoatVec2 position, double time)
{
    return query(&water, position, time);
}

BoatVec3 boat_water_resistance(
    BoatWaterSample water, BoatVec3 point_velocity, float damping, float support)
{
    if (support <= 0 || damping <= 0 || water.normal.y <= 0)
        return (BoatVec3) { 0 };
    BoatVec3 relative = boat_vec3_sub(point_velocity, water.velocity);
    float force = -damping * boat_vec3_dot(relative, water.normal);
    force = fmaxf(force, -support / water.normal.y);
    return boat_vec3_scale(water.normal, force);
}
