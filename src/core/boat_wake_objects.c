#include "core/boat_wake_objects.h"
#include "core/boat_math.h"
#include <math.h>
#include <string.h>

bool boat_wake_objects_init(BoatWakeObjects *w, unsigned life, float height)
{
    if (!w || life < 240 || life > BOAT_OBJECT_LIFE_TICKS || !isfinite(height) || height < .1f
        || height > 3)
        return false;
    *w = (BoatWakeObjects) { .life_ticks = life, .crest_height = height };
    return true;
}

void boat_wake_objects_advance(BoatWakeObjects *w)
{
    ++w->tick;
    for (unsigned i = 0; i < BOAT_OBJECT_CAPACITY; ++i) {
        BoatWakeObject *o = &w->objects[i];
        if (o->amplitude && w->tick - o->born >= w->life_ticks) {
            o->amplitude = 0;
            --w->live;
            ++w->expired;
        }
    }
}

bool boat_wake_objects_track(
    BoatWakeObjects *w, unsigned boat, BoatVec2 stern, float speed, float wet)
{
    return boat_wake_objects_track_scaled(w, boat, stern, speed, wet, 1);
}

bool boat_wake_objects_track_scaled(
    BoatWakeObjects *w, unsigned boat, BoatVec2 stern, float speed, float wet, float scale)
{
    if (!w || boat >= BOAT_OBJECT_BOATS || !isfinite(stern.x) || !isfinite(stern.y)
        || !isfinite(speed) || speed < 0 || !isfinite(wet) || wet < 0 || wet > 1 || !isfinite(scale)
        || scale <= 0)
        return false;
    BoatWakeObjectEmitter *e = &w->emitters[boat];
    if (e->initialized && e->tracked == w->tick)
        return false;
    bool restart = !e->initialized || w->tick - e->tracked != 1 || speed <= 3 || wet <= .05f;
    const float height = scale == 1 ? w->crest_height // Any height is allowed without a scale.
                                    : fminf(w->crest_height * scale, BOAT_OBJECT_MAX_HEIGHT);
    float target = height * boat_clamp((speed - 3) / 12, 0, 1) * wet;
    e->tracked = w->tick;
    e->initialized = true;
    if (restart) {
        e->start = stern;
        e->started = w->tick;
        e->strength = speed > 3 && wet > .05f ? target : 0;
        e->strength_sum = 0;
        return true;
    }
    // Brief wetness/speed fluctuations must not cut a notch into an entire piece.
    e->strength += (target - e->strength) * (1 - expf(-1 / (120 * .35f)));
    e->strength_sum += e->strength;
    if (w->tick - e->started < BOAT_OBJECT_EMIT_TICKS)
        return true;
    BoatVec2 delta = boat_vec2_sub(stern, e->start);
    float length = boat_vec2_len(delta);
    if (length >= .5f) {
        BoatWakeObject *o = &w->objects[boat * BOAT_OBJECT_PER_BOAT + e->next];
        if (o->amplitude != 0)
            return false; // A caller violated the emission/lifetime capacity contract.
        *o = (BoatWakeObject) { .position = boat_vec2_scale(boat_vec2_add(e->start, stern), .5f),
            .direction = boat_vec2_scale(delta, 1 / length),
            .length = fmaxf(length, 2),
            .amplitude = e->strength_sum / (float)(w->tick - e->started),
            .inverse_speed = (float)(w->tick - e->started) / (120 * length),
            .born = w->tick };
        e->next = (e->next + 1) % BOAT_OBJECT_PER_BOAT;
        ++w->emitted;
        ++w->live;
        if (w->live > w->peak_live)
            w->peak_live = w->live;
    }
    e->start = stern;
    e->started = w->tick;
    e->strength_sum = 0;
    return true;
}

static float smooth(float t, float *derivative)
{
    t = boat_clamp(t, 0, 1);
    *derivative = 6 * t * (1 - t);
    return t * t * (3 - 2 * t);
}

static float bump(float q, float width, float *slope)
{
    float x = q / width;
    if (fabsf(x) >= 1) {
        *slope = 0;
        return 0;
    }
    float a = 1 - x * x;
    *slope = -6 * x / width * a * a;
    return a * a * a;
}

/* BEGIN OBJECT RECIPE. Matching height/gradient recipe is in both water shaders.
 * Age is relative integer ticks. The crest moves at 2.4 m/s, with a steeper outer
 * launch face and a broad inner landing slope followed by a smaller signed trough.
 * Pieces are independent: there is no connected ribbon inversion at tight turns. */
void boat_wake_object_add(
    const BoatWakeObject *o, float life, float clock, BoatVec2 p, BoatWakeObjectSample *s)
{
    BoatVec2 delta = boat_vec2_sub(p, o->position);
    float u = boat_vec2_dot(delta, o->direction);
    if (fabsf(u) >= o->length)
        return;
    BoatVec2 normal = { -o->direction.y, o->direction.x };
    float v = boat_vec2_dot(delta, normal), radius = sqrtf(v * v + .25f);
    float age = clock - u * o->inverse_speed;
    float q = radius - .9f - 2.4f * age;
    if (q <= -7 || q >= 2)
        return;
    float ds, dt;
    float shape = bump(q, q < 0 ? 4 : 2, &ds) - .28f * bump(q + 4.5f, 2.5f, &dt);
    ds -= .28f * dt;
    float dr, df, db;
    // Local age agrees across adjoining straight-running pieces. Finish fading
    // even the youngest supported point before the object's hard expiry tick.
    float rise = smooth(age / .65f, &dr);
    float fade_start = .75f * life - o->length * o->inverse_speed;
    float fall = 1 - smooth((age - fade_start) / (.25f * life), &df);
    float birth = smooth(clock / .3f, &db);
    float envelope = birth * rise * fall;
    float envelope_age = birth * (dr / .65f * fall - rise * df / (.25f * life));
    float envelope_t = db / .3f * rise * fall + envelope_age;
    float angle = BOAT_PI * u / (2 * o->length), c = cosf(angle);
    float window = c * c, window_u = -BOAT_PI / o->length * c * sinf(angle);
    BoatVec2 qg = boat_vec2_add(boat_vec2_scale(normal, v / radius),
        boat_vec2_scale(o->direction, 2.4f * o->inverse_speed));
    float a = o->amplitude;
    s->height += a * window * envelope * shape;
    float narrow = fmaxf(0, 1 - q * q / (.45f * .45f));
    float breakup = .55f + .225f * sinf(2.3f * u + 3 * age) + .225f * sinf(5.1f * u - 4.2f * age);
    s->crest_foam
        += fminf(1, fmaxf(0, a / 1.8f)) * window * envelope * narrow * narrow * narrow * breakup;
    BoatVec2 geometry
        = boat_vec2_scale(boat_vec2_add(boat_vec2_scale(o->direction, window_u * shape),
                              boat_vec2_scale(qg, window * ds)),
            envelope);
    BoatVec2 age_gradient = boat_vec2_scale(o->direction, -o->inverse_speed);
    s->gradient = boat_vec2_add(s->gradient,
        boat_vec2_scale(
            boat_vec2_add(geometry, boat_vec2_scale(age_gradient, window * shape * envelope_age)),
            a));
    s->vertical_velocity += a * window * (envelope_t * shape - envelope * ds * 2.4f);
}

BoatWakeObjectSample boat_wake_objects_query(const BoatWakeObjects *w, BoatVec2 p)
{
    return boat_wake_objects_query_at(w, p, w ? w->tick : 0);
}

static BoatWakeObjectSample query_range(
    const BoatWakeObjects *w, BoatVec2 p, uint64_t tick, unsigned first, unsigned end)
{
    BoatWakeObjectSample s = { 0 };
    if (!w || tick < w->tick)
        return s;
    float life = w->life_ticks / 120.0f;
    for (unsigned i = first; i < end; ++i) {
        const BoatWakeObject *o = &w->objects[i];
        if (!o->amplitude)
            continue;
        boat_wake_object_add(o, life, (float)(tick - o->born) / 120, p, &s);
    }
    return s;
}

BoatWakeObjectSample boat_wake_objects_query_at(const BoatWakeObjects *w, BoatVec2 p, uint64_t tick)
{
    return query_range(w, p, tick, 0, BOAT_OBJECT_CAPACITY);
}

BoatWakeObjectSample boat_wake_objects_query_emitter(
    const BoatWakeObjects *w, unsigned emitter, BoatVec2 p)
{
    if (emitter >= BOAT_OBJECT_BOATS)
        return (BoatWakeObjectSample) { 0 };
    return query_range(w, p, w ? w->tick : 0, emitter * BOAT_OBJECT_PER_BOAT,
        (emitter + 1) * BOAT_OBJECT_PER_BOAT);
}

int boat_wake_objects_pack(const BoatWakeObjects *w, float *origins, float *parameters)
{
    int count = 0;
    for (unsigned i = 0; i < BOAT_OBJECT_CAPACITY; ++i) {
        BoatWakeObject o = w->objects[i];
        if (!o.amplitude)
            continue;
        float a[] = { -o.position.x, o.position.y, -o.direction.x, o.direction.y };
        float b[] = { o.length, (float)(w->tick - o.born) / 120, o.amplitude, o.inverse_speed };
        memcpy(origins + count * 4, a, sizeof(a));
        memcpy(parameters + count * 4, b, sizeof(b));
        ++count;
    }
    return count;
}
