#include "core/boat_wake_crowd.h"
#include "core/boat_math.h"

#include <math.h>

// How far from its line a piece is ever felt: see the recipe in boat_wake_objects.c.
#define REACH (.9f + 2.4f * BOAT_OBJECT_LIFE_TICKS / 120.0f + 2)
#define LEAP 4.0f // Metres between two moves: more than any boat sails.

static void surround(BoatWakeCrowdBoat *b)
{
    b->low = (BoatVec2) { INFINITY, INFINITY };
    b->high = (BoatVec2) { -INFINITY, -INFINITY };
    b->live = 0;
    for (unsigned i = 0; i < BOAT_CROWD_PIECES; ++i) {
        const BoatWakeObject *o = &b->pieces[i];
        if (!o->amplitude)
            continue;
        const float room = o->length + REACH;
        ++b->live;
        b->low.x = fminf(b->low.x, o->position.x - room);
        b->low.y = fminf(b->low.y, o->position.y - room);
        b->high.x = fmaxf(b->high.x, o->position.x + room);
        b->high.y = fmaxf(b->high.y, o->position.y + room);
    }
}

void boat_wake_crowd_advance(BoatWakeCrowd *c, uint64_t tick)
{
    c->tick = tick > c->tick ? tick : c->tick;
    for (unsigned i = 0; i < BOAT_CROWD_BOATS; ++i) {
        BoatWakeCrowdBoat *b = &c->boats[i];
        bool gone = false;
        for (unsigned k = 0; b->live && k < BOAT_CROWD_PIECES; ++k)
            if (b->pieces[k].amplitude && c->tick - b->pieces[k].born >= BOAT_OBJECT_LIFE_TICKS) {
                b->pieces[k].amplitude = 0;
                gone = true;
            }
        if (gone)
            surround(b);
    }
}

static void begin(BoatWakeCrowdBoat *b, BoatVec2 stern, uint64_t tick)
{
    b->start = stern;
    b->started = tick;
    b->sum = 0;
    b->moves = 0;
}

void boat_wake_crowd_move(BoatWakeCrowd *c, unsigned boat, BoatVec2 stern, float crest)
{
    if (boat >= BOAT_CROWD_BOATS || !isfinite(stern.x) || !isfinite(stern.y) || !isfinite(crest))
        return;
    BoatWakeCrowdBoat *b = &c->boats[boat];
    const uint64_t ticks = c->tick - b->started;
    const BoatVec2 way = boat_vec2_sub(stern, b->start);
    const float length = boat_vec2_len(way);
    if (crest <= 0) {
        b->under_way = false;
        return;
    }
    if (!b->under_way || length > LEAP * (float)(b->moves + 1)) {
        b->under_way = true;
        begin(b, stern, c->tick);
        return;
    }
    b->sum += crest;
    ++b->moves;
    // No sooner than every half second: that is what there is room for.
    if (ticks < BOAT_OBJECT_EMIT_TICKS || length < BOAT_CROWD_SHORTEST)
        return;
    b->pieces[b->next]
        = (BoatWakeObject) { .position = boat_vec2_scale(boat_vec2_add(b->start, stern), .5f),
              .direction = boat_vec2_scale(way, 1 / length),
              .length = length,
              .amplitude = b->sum / (float)b->moves,
              .inverse_speed = (float)ticks / (120 * length),
              .born = c->tick };
    b->next = (b->next + 1) % BOAT_CROWD_PIECES;
    surround(b);
    begin(b, stern, c->tick);
}

float boat_wake_crowd_crest(float length, float speed)
{
    return .11f * boat_clamp(length, 2, 12) * boat_clamp((speed - 1) / 5, 0, 1);
}

static float clock_of(const BoatWakeObject *o, double time)
{
    return (float)(time - (double)o->born / 120);
}

BoatWakeObjectSample boat_wake_crowd_query(const BoatWakeCrowd *c, BoatVec2 p, double time)
{
    BoatWakeObjectSample s = { 0 };
    for (unsigned i = 0; i < BOAT_CROWD_BOATS; ++i) {
        const BoatWakeCrowdBoat *b = &c->boats[i];
        if (!b->live || p.x < b->low.x || p.x > b->high.x || p.y < b->low.y || p.y > b->high.y)
            continue;
        for (unsigned k = 0; k < BOAT_CROWD_PIECES; ++k)
            if (b->pieces[k].amplitude)
                boat_wake_object_add(&b->pieces[k], BOAT_OBJECT_LIFE_TICKS / 120.0f,
                    clock_of(&b->pieces[k], time), p, &s);
    }
    return s;
}

int boat_wake_crowd_pack(const BoatWakeCrowd *c, BoatVec2 centre, float half, double time,
    float *origins, float *parameters, int most)
{
    int count = 0;
    for (unsigned i = 0; i < BOAT_CROWD_BOATS; ++i) {
        const BoatWakeCrowdBoat *b = &c->boats[i];
        if (!b->live || b->low.x > centre.x + half || b->high.x < centre.x - half
            || b->low.y > centre.y + half || b->high.y < centre.y - half)
            continue;
        for (unsigned k = 0; k < BOAT_CROWD_PIECES && count < most; ++k) {
            const BoatWakeObject *o = &b->pieces[k];
            const float clock = clock_of(o, time);
            const float room = o->length + 2.9f + 2.4f * (clock + o->length * o->inverse_speed);
            if (!o->amplitude || clock <= 0 || fabsf(o->position.x - centre.x) > half + room
                || fabsf(o->position.y - centre.y) > half + room)
                continue;
            float *a = origins + 4 * count, *q = parameters + 4 * count;
            a[0] = -o->position.x;
            a[1] = o->position.y;
            a[2] = -o->direction.x;
            a[3] = o->direction.y;
            q[0] = o->length;
            q[1] = clock;
            q[2] = o->amplitude;
            q[3] = o->inverse_speed;
            ++count;
        }
    }
    return count;
}
