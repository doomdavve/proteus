#include "core/boat_convoy.h"

#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/waterfront_service.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(BOAT_CONVOY_AWAKE + BOAT_SCENE_VESSELS <= BOAT_CROWD_BOATS, "a wake for each");

enum { GONE, LYING, UNDER_WAY, ON_ROUTE };

#define DT ((float)BOAT_CONVOY_STEP)
static const float FASTEST = 14, GATHER = 1.8f, SLOW_DOWN = 3; // m/s, and m/s2.
static const float FIRST = 14, SPACING = 9; // Metres along the trail behind the player.
static const float APART = 3; // Seconds between two that turn off to their berths.
// Seconds without getting on, after which a boat on its way in, or on its route, pushes; and how
// many seconds of its route the latter gets on before it stops.
static const float HELD = 5, PUSHES = 6;
static const float NEAR_BERTH = 160; // So near the player is when followers go to their berths.
static const float ROUTE_GATHER = .4f;
static const int SMOOTH = 4; // Crumbs to each side.

static BoatVec2 ahead(float heading) { return (BoatVec2) { sinf(heading), -cosf(heading) }; }
static BoatVec2 beside(BoatVec2 way) { return (BoatVec2) { -way.y, way.x }; } // To starboard.
static BoatVec2 plus(BoatVec2 a, BoatVec2 b, float scale)
{
    return boat_vec2_add(a, boat_vec2_scale(b, scale));
}
static BoatVec2 between(BoatVec2 a, BoatVec2 b, float t) { return plus(a, boat_vec2_sub(b, a), t); }
static BoatVec2 no_longer(BoatVec2 v, float most)
{
    const float length = boat_vec2_len(v);
    return length > most ? boat_vec2_scale(v, most / length) : v;
}
static BoatVec2 unit(BoatVec2 v, BoatVec2 otherwise)
{
    const float length = boat_vec2_len(v);
    return length > 1e-4f ? boat_vec2_scale(v, 1 / length) : otherwise;
}
static float ease(float t, float begin, float end)
{
    const float u = boat_clamp((t - begin) / (end - begin), 0, 1);
    return u * u * (3 - 2 * u);
}

// --- hulls ------------------------------------------------------------------------------------

static float to_line(BoatVec2 p, BoatVec2 a, BoatVec2 b)
{
    const BoatVec2 way = boat_vec2_sub(b, a);
    const float square = boat_vec2_len_sqr(way);
    const float t
        = square > 0 ? boat_clamp(boat_vec2_dot(boat_vec2_sub(p, a), way) / square, 0, 1) : 0;
    return boat_vec2_dist(p, plus(a, way, t));
}

// A hull is a line with half its beam all round it.
float boat_convoy_gap(BoatVec2 a, float heading_a, float length_a, float beam_a, BoatVec2 b,
    float heading_b, float length_b, float beam_b)
{
    const BoatVec2 u = boat_vec2_scale(ahead(heading_a), (length_a - beam_a) / 2);
    const BoatVec2 v = boat_vec2_scale(ahead(heading_b), (length_b - beam_b) / 2);
    const BoatVec2 a0 = boat_vec2_sub(a, u), a1 = boat_vec2_add(a, u);
    const BoatVec2 b0 = boat_vec2_sub(b, v), b1 = boat_vec2_add(b, v);
    float least = fminf(fminf(to_line(a0, b0, b1), to_line(a1, b0, b1)),
        fminf(to_line(b0, a0, a1), to_line(b1, a0, a1)));
    // Lines that cross have no ends near each other.
    const BoatVec2 r = boat_vec2_sub(a1, a0), s = boat_vec2_sub(b1, b0), q = boat_vec2_sub(b0, a0);
    const float cross = r.x * s.y - r.y * s.x;
    if (fabsf(cross) > 1e-6f) {
        const float t = (q.x * s.y - q.y * s.x) / cross, w = (q.x * r.y - q.y * r.x) / cross;
        if (t >= 0 && t <= 1 && w >= 0 && w <= 1)
            least = 0;
    }
    return least - (beam_a + beam_b) / 2;
}

// Water with nothing within ROOM metres of P: no land, no piers and nobody at a mooring.
static bool clear(const BoatConvoyWater *water, BoatVec2 p, float room)
{
    if (!boat_map_water(water->map, p, room))
        return false;
    const BoatSceneDefinition *life = water->life;
    for (unsigned i = 0; life && life->berths_present && i < life->berth_count; ++i) {
        const BoatSceneBerth *b = &life->berths[i];
        const float dx = b->x - p.x, dz = b->z - p.y;
        if (dx * dx + dz * dz > (room + 12) * (room + 12))
            continue;
        const BoatModelSpec hull = boat_scene_berth_resolve(b);
        const BoatVec2 at = { b->x, b->z };
        const BoatVec2 half = boat_vec2_scale(ahead(b->heading), (hull.length - hull.beam) / 2);
        if (to_line(p, boat_vec2_sub(at, half), boat_vec2_add(at, half)) < room + hull.beam / 2)
            return false;
    }
    return true;
}

// The same all the way from BERTH to a point at sea. By the berth itself it may be close.
static bool clear_line(
    const BoatConvoyWater *water, BoatVec2 berth, BoatVec2 sea, const BoatModelSpec *look)
{
    const float length = boat_vec2_dist(berth, sea);
    for (float at = 1; at < length; at += 1.5f) {
        const float room = look->beam * (.35f + .5f * ease(at, 1, look->length + 3));
        if (!clear(water, between(berth, sea, at / length), room))
            return false;
    }
    return clear(water, sea, look->beam * .6f);
}

// --- the trail --------------------------------------------------------------------------------

static unsigned slot(long crumb) { return (unsigned)(crumb % BOAT_CONVOY_CRUMBS); }
static double along_of(long crumb) { return (double)crumb * BOAT_CONVOY_CRUMB; }

// Round the corner at crumb N as far as there is water, and no more than one step differently
// from its neighbours.
static void smooth(BoatConvoy *c, const BoatConvoyWater *water, long n)
{
    const BoatVec2 raw = c->trail[slot(n)];
    BoatVec2 mean = { 0, 0 };
    float sum = 0;
    for (int k = -SMOOTH; k <= SMOOTH; ++k) {
        const long at = n + k < c->tail ? c->tail : n + k;
        const float weight = (float)(SMOOTH + 1 - (k < 0 ? -k : k));
        mean = plus(mean, c->trail[slot(at)], weight);
        sum += weight;
    }
    mean = boat_vec2_scale(mean, 1 / sum);
    float most = 1;
    while (most > 0 && !clear(water, between(raw, mean, most), 1.6f))
        most -= .25f;
    if (n > c->tail)
        most = fminf(most, c->smooth[slot(n - 1)] + .25f);
    c->smooth[slot(n)] = most;
    c->path[slot(n)] = between(raw, mean, most);
    for (long back = n - 1; back >= c->tail && back > n - 4; --back) {
        const float limit = c->smooth[slot(back + 1)] + .25f;
        if (c->smooth[slot(back)] <= limit)
            break;
        // Undo a part of it: the mean lies as far beyond the point as it was drawn.
        const BoatVec2 corner = c->trail[slot(back)];
        c->path[slot(back)] = between(corner, c->path[slot(back)], limit / c->smooth[slot(back)]);
        c->smooth[slot(back)] = limit;
    }
}

static void drop(BoatConvoy *c, const BoatConvoyWater *water, BoatVec2 p)
{
    if (c->head - c->tail == BOAT_CONVOY_CRUMBS)
        ++c->tail;
    c->trail[slot(c->head)] = p;
    c->path[slot(c->head)] = p;
    c->smooth[slot(c->head)] = 0;
    ++c->head;
    while (c->done + SMOOTH < c->head)
        smooth(c, water, c->done++);
}

static void begin_trail(BoatConvoy *c, const BoatConvoyWater *water, BoatVec2 p)
{
    c->tail = c->done = c->head;
    c->player_speed = 0;
    if (clear(water, p, 0))
        drop(c, water, p);
    c->player_along = along_of(c->head);
}

static bool wet_between(const BoatConvoyWater *water, BoatVec2 a, BoatVec2 b)
{
    for (int i = 1; i <= 4; ++i)
        if (!boat_map_water(water->map, between(a, b, (float)i / 4), 0))
            return false;
    return true;
}

// The player is at P now.
static void lay_trail(BoatConvoy *c, const BoatConvoyWater *water, BoatVec2 p)
{
    if (c->head == c->tail) {
        begin_trail(c, water, p);
        return;
    }
    // Backing takes the trail in again, unless somebody is already there.
    double foremost = 0;
    for (unsigned i = 0; i < BOAT_CAST_BOATS; ++i)
        if (c->boats[i].state == UNDER_WAY)
            foremost = fmax(foremost, c->boats[i].along);
    while (c->head - c->tail > 1 && c->head > c->done
        && boat_vec2_dist(p, c->trail[slot(c->head - 2)]) < BOAT_CONVOY_CRUMB
        && along_of(c->head - 2) > foremost + 6)
        --c->head;
    BoatVec2 last = c->trail[slot(c->head - 1)];
    float away = boat_vec2_dist(last, p);
    if (away > 15) { // Put back somewhere else.
        begin_trail(c, water, p);
        return;
    }
    while (away >= BOAT_CONVOY_CRUMB) {
        const BoatVec2 next = between(last, p, BOAT_CONVOY_CRUMB / away);
        if (!wet_between(water, last, next)) { // Over land. Nobody follows there.
            begin_trail(c, water, p);
            return;
        }
        drop(c, water, next);
        last = next;
        away = boat_vec2_dist(last, p);
    }
    const double now = along_of(c->head - 1) + away;
    const float speed = boat_clamp((float)(now - c->player_along) / DT, 0, 30);
    c->player_speed += (speed - c->player_speed) * DT / .8f;
    c->player_along = now;
}

static BoatVec2 trail_at(const BoatConvoy *c, double along)
{
    const double at = boat_clamp(
        (float)(along / BOAT_CONVOY_CRUMB - (double)c->tail), 0, (float)(c->head - 1 - c->tail));
    const long n = (long)at, next = n + 1 + c->tail < c->head ? n + 1 : n;
    return between(c->path[slot(c->tail + n)], c->path[slot(c->tail + next)], (float)(at - n));
}

// --- paths ------------------------------------------------------------------------------------

static BoatVec2 path_at(const BoatConvoy *c, const BoatConvoyBoat *b, double along)
{
    if (b->joining && along < b->join) {
        const BoatVec2 sea = trail_at(c, b->join);
        const BoatVec2 way = unit(boat_vec2_sub(b->from, sea), (BoatVec2) { 0, 1 });
        return plus(sea, way, (float)(b->join - along));
    }
    if (b->leaving && along > b->leave) {
        const BoatVec2 sea = trail_at(c, b->leave);
        const BoatVec2 first = b->round ? b->by : b->to;
        const float gone = (float)(along - b->leave), length = boat_vec2_dist(sea, first);
        if (gone < length || !b->round)
            return between(sea, first, length > 0 ? fminf(1, gone / length) : 1);
        const float rest = boat_vec2_dist(first, b->to);
        return between(first, b->to, rest > 0 ? fminf(1, (gone - length) / rest) : 1);
    }
    return trail_at(c, along);
}

static BoatVec2 path_way(const BoatConvoy *c, const BoatConvoyBoat *b, double along)
{
    return unit(
        boat_vec2_sub(path_at(c, b, along + 5), path_at(c, b, along - 5)), ahead(b->heading));
}

static float route_length(const BoatCastBoat *b)
{
    float length = 0;
    for (unsigned i = 1; i < b->route.count; ++i)
        length += boat_vec2_dist(b->route.points[i - 1], b->route.points[i]);
    return length;
}

static BoatVec2 route_corner(const BoatCastBoat *b, float along)
{
    for (unsigned i = 1; i < b->route.count; ++i) {
        const float length = boat_vec2_dist(b->route.points[i - 1], b->route.points[i]);
        if (along <= length || i + 1 == b->route.count)
            return between(
                b->route.points[i - 1], b->route.points[i], boat_clamp(along / length, 0, 1));
        along -= length;
    }
    return b->route.points[0];
}

// With its corners rounded, but for the ends.
static BoatVec2 route_at(const BoatCastBoat *b, float along, float length)
{
    static const float weights[] = { 1, 2, 3, 2, 1 };
    const float reach = fminf(4, fminf(along, length - along) / 2);
    BoatVec2 sum = { 0, 0 };
    for (int k = 0; k < 5; ++k)
        sum = plus(sum, route_corner(b, along + (float)(k - 2) * reach), weights[k] / 9);
    return sum;
}

static double route_leg(const BoatCastBoat *b, float length)
{
    const double v = b->route.speed, ramp = v / ROUTE_GATHER;
    return v * ramp >= length ? 2 * sqrt(length / ROUTE_GATHER) : length / v + ramp;
}

// Seconds of rest at the first point. With an HOUR a round is a whole number of days.
static double route_home(const BoatCastBoat *b, float length)
{
    const double busy = 2 * route_leg(b, length) + b->route.rest;
    return b->route.hour > 0 ? BOAT_DAY_SECONDS * ceil((busy + 20) / BOAT_DAY_SECONDS) - busy
                             : b->route.rest;
}

// The clock when it leaves the first point, or the last one; and at the end of its round.
static double route_leaves(const BoatCastBoat *b, float length, bool last)
{
    return route_home(b, length) + (last ? route_leg(b, length) + b->route.rest : 0);
}
static double route_round(const BoatCastBoat *b, float length)
{
    return route_leaves(b, length, true) + route_leg(b, length);
}

// The clock that brings it to the last point at its HOUR, TIME seconds into the world.
static double route_timed(const BoatCastBoat *b, float length, double time)
{
    const double due = (b->route.hour - BOAT_START_HOUR) / 24 * BOAT_DAY_SECONDS;
    const double round = route_round(b, length);
    const double clock
        = fmod(time - due + route_leaves(b, length, false) + route_leg(b, length), round);
    return clock < 0 ? clock + round : clock;
}

// Metres from the first point at CLOCK: a rest, there, a rest, and back.
static float route_along(const BoatCastBoat *b, float length, double clock)
{
    const double leg = route_leg(b, length);
    double t = fmod(clock, route_round(b, length));
    const bool back = t >= route_leaves(b, length, false) + leg;
    t = fmax(0, t - route_leaves(b, length, back));
    const double ramp = fmin(leg / 2, b->route.speed / ROUTE_GATHER), left = leg - t;
    double along;
    if (t < ramp)
        along = .5 * ROUTE_GATHER * t * t;
    else if (left < ramp)
        along = length - .5 * ROUTE_GATHER * left * left;
    else
        along = .5 * ROUTE_GATHER * ramp * ramp + b->route.speed * (t - ramp);
    along = fmin(fmax(along, 0), length);
    return (float)(back ? length - along : along);
}

bool boat_convoy_route_clear(const BoatCastBoat *boat, const BoatConvoyWater *water)
{
    const float length = route_length(boat), quay = boat->look.length + 3;
    if (!boat->route.count)
        return false;
    for (float along = 0; along <= length; along += 1) {
        const float room
            = boat->look.beam * (.35f + .65f * ease(fminf(along, length - along), 0, quay));
        if (!clear(water, route_at(boat, along, length), room))
            return false;
    }
    return true;
}

// --- one step ---------------------------------------------------------------------------------

typedef struct {
    BoatVec2 at, velocity;
    float heading, length, beam;
} Hull;

typedef struct {
    BoatConvoy *c;
    const BoatCastView *cast;
    const BoatConvoyWater *water;
    Hull vessels[BOAT_SCENE_VESSELS]; // The world's own, on their services.
    unsigned vessel_count;
} Step;

static Hull player_hull(const BoatConvoy *c)
{
    const BoatConvoyPlayer *p = &c->player;
    return (Hull) { p->position, c->player_velocity, p->heading, p->length, p->beam };
}

static Hull hull_of(const BoatConvoy *c, unsigned i)
{
    const BoatConvoyBoat *b = &c->boats[i];
    const BoatModelSpec *look = &c->cast->boats[i].look;
    return (Hull) { b->at, b->velocity, b->heading, look->length, look->beam };
}

static float gap(const Hull *a, const Hull *b, float seconds)
{
    return boat_convoy_gap(plus(a->at, a->velocity, seconds), a->heading, a->length, a->beam,
        plus(b->at, b->velocity, seconds), b->heading, b->length, b->beam);
}

// Whom boat I makes way for: the player, those at rest and those before it. NEXT continues.
static bool in_the_way(const Step *s, unsigned i, unsigned *next, Hull *other)
{
    const BoatConvoy *c = s->c;
    if (*next == 0) {
        *next = 1;
        *other = player_hull(c);
        return true;
    }
    while (*next <= c->awake_count) {
        const unsigned k = c->awake[(*next)++ - 1];
        const unsigned char mine = c->boats[i].state, state = c->boats[k].state;
        if (k == i || state == GONE || mine == LYING)
            continue;
        if (state == LYING || k < i) {
            *other = hull_of(c, k);
            return true;
        }
    }
    const unsigned vessel = *next - 1 - c->awake_count;
    if (c->boats[i].state == LYING || vessel >= s->vessel_count)
        return false;
    ++*next;
    *other = s->vessels[vessel];
    return true;
}

static void find_vessels(Step *s)
{
    const BoatSceneDefinition *life = s->water->life;
    s->vessel_count = 0;
    for (unsigned v = 0; life && life->services_present && v < life->vessel_count; ++v) {
        WaterfrontServiceHull hull;
        if (waterfront_service_hull(life, v, s->c->time, &hull))
            s->vessels[s->vessel_count++] = (Hull) { { -hull.position.x, hull.position.z },
                { -hull.velocity.x, hull.velocity.z }, hull.heading, hull.spec.length,
                hull.spec.beam };
    }
}

// How boat I should move aside, in metres. URGENT, 0 to 1, is how soon.
static BoatVec2 give_way(const Step *s, unsigned i, float *urgent)
{
    const bool lying = s->c->boats[i].state == LYING;
    const Hull me = hull_of(s->c, i);
    BoatVec2 aside = { 0, 0 };
    Hull other;
    *urgent = 0;
    for (unsigned next = 0; in_the_way(s, i, &next, &other);) {
        const bool player = next == 1;
        const float wanted = lying ? .6f : player ? 4.5f : 1.8f;
        if (boat_vec2_dist(me.at, other.at) > 70)
            continue;
        float worst = 0, when = 0;
        for (float t = 0; t <= (lying ? 1.2f : 2.8f); t += .4f) {
            const float short_of = (wanted - gap(&me, &other, t)) / wanted * (1 - .2f * t);
            if (short_of > worst) {
                worst = short_of;
                when = t;
            }
        }
        if (!(worst > 0))
            continue;
        const BoatVec2 closing = boat_vec2_sub(me.velocity, other.velocity);
        const BoatVec2 from
            = boat_vec2_sub(plus(me.at, me.velocity, when), plus(other.at, other.velocity, when));
        BoatVec2 way = unit(from, beside(ahead(other.heading)));
        if (boat_vec2_len(closing) > 1.5f) { // Across the way it is coming.
            const BoatVec2 across = beside(unit(closing, way));
            const float side = boat_vec2_dot(from, across);
            way = unit(plus(boat_vec2_scale(across, side < 0 ? -1.f : 1.f), way, .4f), way);
        }
        worst = fminf(worst, 1.5f);
        aside = plus(aside, way, worst * (wanted + (me.beam + other.beam) / 2));
        *urgent = fmaxf(*urgent, fminf(1, worst));
    }
    return no_longer(aside, 9);
}

// Whether being at P would bring boat I closer to somebody than it should be.
static bool crowds(const Step *s, unsigned i, BoatVec2 p)
{
    const Hull now = hull_of(s->c, i);
    Hull then = now, other;
    // In a jam they pass closer by.
    const float near = s->c->boats[i].stuck > 4 ? .3f : .8f;
    then.at = p;
    for (unsigned next = 0; in_the_way(s, i, &next, &other);) {
        if (boat_vec2_dist(p, other.at) > 30)
            continue;
        const float left = gap(&then, &other, 0);
        if (left < near && left < gap(&now, &other, 0) - 1e-4f)
            return true;
    }
    // Two that wait for each other would do so for ever: then those after it are nudged aside.
    if (s->c->boats[i].held > HELD)
        return false;
    // Those that make way for it do not get out of its way at once.
    const float least = s->c->boats[i].state == ON_ROUTE ? fmaxf(near / 2, .25f) : near / 2;
    for (unsigned n = 0; n < s->c->awake_count; ++n) {
        const unsigned k = s->c->awake[n];
        if (k <= i || s->c->boats[k].state == GONE || boat_vec2_dist(p, s->c->boats[k].at) > 30)
            continue;
        other = hull_of(s->c, k);
        const float left = gap(&then, &other, 0);
        if (left < least && left < gap(&now, &other, 0) - 1e-4f)
            return true;
    }
    return false;
}

static void turn_to(BoatConvoyBoat *b, float heading, float most)
{
    const float off = remainderf(heading - b->heading, 2 * BOAT_PI);
    const float wanted = boat_clamp(off * 2.2f, -most, most);
    b->turning += boat_clamp(wanted - b->turning, -2.5f * DT, 2.5f * DT);
    b->heading = remainderf(b->heading + b->turning * DT, 2 * BOAT_PI);
}

// The bow follows where it goes; at a berth, and until it has backed out of one, it does not.
static void steer(BoatConvoyBoat *b, const BoatCastBoat *cast, BoatVec2 from)
{
    const BoatVec2 v = boat_vec2_scale(boat_vec2_sub(b->at, from), 1 / DT);
    b->velocity = plus(b->velocity, boat_vec2_sub(v, b->velocity), DT / .3f);
    b->left += boat_vec2_dist(b->at, from);
    const float speed = boat_vec2_len(b->velocity);
    if (b->state == LYING) {
        turn_to(b, cast->berths[b->berth].heading, .35f);
        return;
    }
    if (b->left > cast->look.length + 2)
        b->astern = false;
    if (speed < .5f || b->astern)
        turn_to(b, b->heading, 0);
    else
        turn_to(b, atan2f(b->velocity.x, -b->velocity.y), .35f + .75f * ease(speed, .5f, 3));
}

// Go NEAR metres to the side of the path, if there is room.
static void drift(BoatConvoyBoat *b, BoatVec2 wanted, float urgent)
{
    const float most = .4f + .3f * b->speed + 3.6f * urgent;
    const BoatVec2 v
        = no_longer(boat_vec2_scale(boat_vec2_sub(wanted, b->off), .9f + urgent), fminf(most, 5));
    const BoatVec2 change = boat_vec2_sub(v, b->drift);
    b->drift = boat_vec2_add(b->drift, no_longer(change, (2 + 7 * urgent) * DT));
}

// Take the path point NEXT and the drift, or as much of both as there is water and room for.
// False when the boat has to stay where it is on its path.
static bool advance(const Step *s, unsigned i, BoatVec2 path, BoatVec2 next)
{
    BoatConvoyBoat *b = &s->c->boats[i];
    const BoatModelSpec *look = &s->cast->cast->boats[i].look;
    // On its way in it goes along the jetties, with its bow where it is going.
    const float room = b->leaving ? look->beam * .5f + .5f : look->length * .5f;
    const BoatVec2 off = plus(b->off, b->drift, DT);
    const struct {
        BoatVec2 path, off;
        bool on;
    } tries[] = { { next, off, true }, { next, b->off, true }, { path, off, false } };
    for (unsigned k = 0; k < 3; ++k) {
        const BoatVec2 p = boat_vec2_add(tries[k].path, tries[k].off);
        // On the path itself there is water: the player was there, or it was looked over.
        if (boat_vec2_len(tries[k].off) > .3f && !clear(s->water, p, room))
            continue;
        if (crowds(s, i, p))
            continue;
        b->off = tries[k].off;
        b->at = p;
        if (k == 1)
            b->drift = (BoatVec2) { 0, 0 };
        return tries[k].on;
    }
    b->drift = (BoatVec2) { 0, 0 };
    // Too near to something to go on: back towards the path.
    if (!clear(s->water, b->at, room)) {
        const float away = boat_vec2_len(b->off);
        const BoatVec2 nearer
            = boat_vec2_scale(b->off, away > 0 ? fmaxf(0, 1 - 2.5f * DT / away) : 0);
        const BoatVec2 p = boat_vec2_add(path, nearer);
        if (!crowds(s, i, p)) {
            b->off = nearer;
            b->at = p;
        }
    }
    return false;
}

// How much too near boat I would be at P to all the others, and to the player most of all. FAST is
// how soon it has to go from there.
static float squeeze(const Step *s, unsigned i, BoatVec2 p, float *fast)
{
    const BoatConvoy *c = s->c;
    Hull me = hull_of(c, i);
    float sum = 0;
    *fast = 1;
    me.at = p;
    for (unsigned n = 0; n <= c->awake_count; ++n) {
        const bool player = n == c->awake_count;
        const unsigned k = player ? 0 : c->awake[n];
        if (!player && (k == i || c->boats[k].state == GONE))
            continue;
        if (!player && k > i && c->boats[i].held > HELD && c->boats[k].state != LYING)
            continue; // That one has to move.
        const Hull other = player ? player_hull(c) : hull_of(c, k);
        if (boat_vec2_dist(p, other.at) > 40)
            continue;
        const float over = (player ? .35f : .2f) - gap(&me, &other, 0);
        if (over <= 0)
            continue;
        sum += player ? 4 * over : over;
        *fast = fmaxf(*fast, fminf(boat_vec2_len(other.velocity), player ? 30 : 6));
    }
    return sum;
}

// Nobody sails through a boat: whoever is run into is pushed away, wherever there is water.
static void shove(const Step *s, unsigned i)
{
    enum { PASSES = 3 };
    BoatConvoyBoat *b = &s->c->boats[i];
    const float room = s->cast->cast->boats[i].look.beam * .5f;
    for (int pass = 0; pass < PASSES; ++pass) {
        float fast, unused;
        float best = squeeze(s, i, b->at, &fast);
        if (!(best > 0))
            return;
        const float most = (fast + 3) * DT * 1.2f / PASSES;
        BoatVec2 to = b->at;
        for (int k = 0; k < 12; ++k) {
            const BoatVec2 p = plus(b->at, ahead((float)k * BOAT_PI / 6), most);
            const float then = squeeze(s, i, p, &unused);
            if (then < best - 1e-4f && clear(s->water, p, room)) {
                best = then;
                to = p;
            }
        }
        b->off = boat_vec2_add(b->off, boat_vec2_sub(to, b->at));
        b->at = to;
    }
}

static void put(BoatConvoyBoat *b, unsigned char state, BoatVec2 at, float heading)
{
    const BoatConvoyBoat old = *b;
    *b = (BoatConvoyBoat) { .state = state,
        .at = at,
        .was = at,
        .heading = heading,
        .heading_was = heading,
        .turn = old.turn,
        .clock = old.clock,
        .looked = old.looked,
        .hull = old.hull,
        .berth = old.berth };
}

static unsigned rank_of(const Step *s, unsigned i)
{
    unsigned rank = 0;
    for (unsigned k = 0; k < s->c->cast->boat_count; ++k)
        rank += k != i && s->c->boats[k].turn && s->c->boats[k].turn < s->c->boats[i].turn;
    return rank;
}

// The nearest crumb, from FROM on, with clear water in a straight line to P, and no player who lies
// across it; or -1.
static long way_to(const Step *s, unsigned i, BoatVec2 p, long from)
{
    const BoatConvoy *c = s->c;
    const BoatModelSpec *look = &c->cast->boats[i].look;
    const BoatConvoyPlayer *player = &c->player;
    const float berth = player->length * .5f + look->beam + 2;
    const bool around = c->player_speed < 1 && boat_vec2_dist(p, player->position) > 2 * berth;
    long best = -1;
    float least = 160;
    if (from < c->tail)
        from = c->tail;
    if (from < c->done - 260)
        from = c->done - 260;
    for (long n = from; n < c->done; n += 3) {
        const BoatVec2 sea = c->path[slot(n)];
        const float away = boat_vec2_dist(p, sea);
        if (away < least && !(around && to_line(player->position, p, sea) < berth)
            && clear_line(s->water, p, sea, look)) {
            least = away;
            best = n;
        }
    }
    return best;
}

// Come out of nowhere, far enough behind that nobody sees it.
static void appear(const Step *s, unsigned i)
{
    BoatConvoy *c = s->c;
    BoatConvoyBoat *b = &c->boats[i];
    unsigned before = 0;
    for (unsigned k = 0; k < c->cast->boat_count; ++k)
        before += k != i && c->boats[k].turn;
    const double behind = FIRST + SPACING * before + 45;
    const double along = fmax(along_of(c->tail), c->player_along - behind);
    if (c->done - c->tail < 4 || along > along_of(c->done - 2))
        return;
    const BoatVec2 p = trail_at(c, along);
    if (boat_vec2_dist(p, c->player.position) < 50)
        return;
    for (unsigned k = 0; k < c->cast->boat_count; ++k)
        if (k != i && c->boats[k].state != GONE && boat_vec2_dist(c->boats[k].at, p) < 14)
            return;
    const BoatVec2 way = boat_vec2_sub(trail_at(c, along + 4), p);
    put(b, UNDER_WAY, p, atan2f(way.x, -way.y));
    b->along = along;
    b->speed = fminf(c->player_speed, 6);
    b->left = 100;
    b->turn = ++c->turns;
}

static bool out_of_sight(const Step *s, BoatVec2 p)
{
    return boat_vec2_dist(p, s->c->player.position) > BOAT_CONVOY_UNSEEN;
}

static void lie(const Step *s, unsigned i, unsigned berth)
{
    BoatConvoyBoat *b = &s->c->boats[i];
    const BoatCastBerth *at = &s->cast->cast->boats[i].berths[berth];
    put(b, LYING, at->position, at->heading);
    b->berth = (unsigned char)berth;
}

// Where its timetable has boat I now, on the clock of its route. They do not all leave at once.
static double timetable(const BoatConvoy *c, unsigned i, float length)
{
    const BoatCastBoat *cast = &c->cast->boats[i];
    if (cast->route.hour > 0)
        return route_timed(cast, length, c->time);
    const double round = route_round(cast, length);
    return fmod(fmax(0, c->time) + round * fmod(.13 + .618034 * i, 1), round);
}

static void begin_route(const Step *s, unsigned i, double clock)
{
    BoatConvoyBoat *b = &s->c->boats[i];
    const BoatCastBoat *cast = &s->cast->cast->boats[i];
    const float length = route_length(cast);
    const float along = route_along(cast, length, clock);
    const float later = route_along(cast, length, clock + 1);
    const BoatVec2 p = route_at(cast, along, length);
    BoatVec2 way = boat_vec2_sub(route_at(cast, later, length), p);
    if (boat_vec2_len(way) < .01f) // At rest, as it came in.
        way = along < length / 2 ? boat_vec2_sub(cast->route.points[0], cast->route.points[1])
                                 : boat_vec2_sub(cast->route.points[cast->route.count - 1],
                                       cast->route.points[cast->route.count - 2]);
    put(b, ON_ROUTE, p, atan2f(way.x, -way.y));
    b->clock = clock;
    b->looked = s->c->time;
    b->left = later == along ? 0 : 100;
}

// It has not kept up, and nobody sees it.
static bool lost(const Step *s, unsigned i)
{
    const BoatConvoyBoat *b = &s->c->boats[i];
    return b->state == UNDER_WAY && !b->leaving && out_of_sight(s, b->at)
        && s->c->player_along - b->along > FIRST + SPACING * rank_of(s, i) + 150;
}

// Boat I, which is under way, turns off into BERTH if it sees a clear way there.
static void come_in(const Step *s, unsigned i, unsigned berth)
{
    BoatConvoy *c = s->c;
    BoatConvoyBoat *b = &c->boats[i];
    const BoatCastBerth *in = &c->cast->boats[i].berths[berth];
    if (boat_vec2_dist(c->player.position, in->position) > NEAR_BERTH
        || c->time < c->set_out + APART) // One after another, or they jam at the first corner.
        return;
    const long ahead_of = (long)ceil(b->along / BOAT_CONVOY_CRUMB) + 2;
    long at = way_to(s, i, in->position, ahead_of);
    b->round = at < 0 && in->round;
    if (b->round) {
        b->by = in->by;
        at = way_to(s, i, b->by, ahead_of);
    }
    // It has come past the last place from where it sees the way, and the player lies still: back.
    if (at < 0 && c->player_speed < .4f && b->speed < .4f) {
        at = way_to(s, i, in->round ? in->by : in->position, c->tail);
        const BoatVec2 sea = at < 0 ? b->at : c->path[slot(at)];
        if (at < 0 || !clear_line(s->water, b->at, sea, &c->cast->boats[i].look))
            return;
        b->from = b->at;
        b->joining = true;
        b->join = along_of(at);
        b->along = b->join - boat_vec2_dist(b->from, sea);
        b->off = b->drift = (BoatVec2) { 0, 0 };
        b->speed = 0;
    }
    // Behind the player for as long as that lasts.
    if (at < 0 || (c->player_speed > 1 && along_of(at) > b->along + 40))
        return;
    c->set_out = c->time;
    b->leaving = true;
    b->leave = along_of(at);
    b->to = in->position;
    b->berth = (unsigned char)berth;
}

// Begin what boat I has been told to do, as soon as that can be done decently.
static void take_order(const Step *s, unsigned i, BoatCastOrder order)
{
    BoatConvoy *c = s->c;
    BoatConvoyBoat *b = &c->boats[i];
    const BoatCastBoat *cast = &s->cast->cast->boats[i];
    // Once a second, and not all in the same step.
    const bool looks = c->steps % 32 == i % 32;
    const bool now = b->state == GONE || order.now;
    switch (order.errand) {
    case BOAT_CAST_LIES: {
        const unsigned berth = order.berth < cast->berth_count ? order.berth : 0;
        const BoatVec2 to = cast->berths[berth].position;
        // NOW does not hurry one that is on its way in, unless others keep it from there.
        if (b->berth == berth
            && (b->state == LYING || (b->leaving && !(order.now && b->stuck > 3))))
            return;
        if (now || (out_of_sight(s, b->at) && out_of_sight(s, to))) {
            lie(s, i, berth);
            return;
        }
        if (cast->route.count && b->state != UNDER_WAY) { // By its route, if that ends there.
            const BoatVec2 ends[]
                = { cast->route.points[0], cast->route.points[cast->route.count - 1] };
            const float length = route_length(cast);
            for (int end = 0; end < 2; ++end) {
                if (b->state == ON_ROUTE && boat_vec2_dist(ends[end], to) < 3
                    && boat_vec2_dist(b->at, ends[end]) < 3 && boat_vec2_len(b->velocity) < .1f) {
                    const BoatVec2 off = boat_vec2_sub(b->at, to);
                    const float heading = b->heading;
                    put(b, LYING, b->at, heading);
                    b->berth = (unsigned char)berth;
                    b->off = off;
                    return;
                }
                if (b->state == LYING && boat_vec2_dist(ends[1 - end], to) < 3
                    && boat_vec2_dist(b->at, ends[end]) < 3) {
                    const BoatVec2 off = boat_vec2_sub(b->at, ends[end]);
                    const float heading = b->heading;
                    begin_route(s, i, route_leaves(cast, length, end) - fmin(1, cast->route.rest));
                    put(b, ON_ROUTE, boat_vec2_add(ends[end], off), heading);
                    b->off = off;
                    return;
                }
            }
        }
        if (!looks || b->state != UNDER_WAY || b->leaving)
            return;
        come_in(s, i, berth);
        return;
    }
    case BOAT_CAST_FOLLOWS: {
        if (order.into) { // Until the player is there: then into that berth.
            const unsigned berth = order.berth < cast->berth_count ? order.berth : 0;
            const float off = boat_vec2_dist(c->player.position, cast->berths[berth].position);
            if (b->berth == berth && (b->state == LYING || b->leaving))
                return;
            if (now && off < NEAR_BERTH) {
                lie(s, i, berth);
                return;
            }
            if (looks && b->state == UNDER_WAY && !b->leaving && !lost(s, i))
                come_in(s, i, berth);
            if (b->leaving)
                return;
        }
        if (b->state == UNDER_WAY) {
            if (b->leaving && b->along <= b->leave)
                b->leaving = false;
            else if (lost(s, i)) {
                b->state = GONE; // It comes again from nearer by.
                b->turn = 0;
                appear(s, i);
            } else if (b->leaving && !b->round) { // Turn round, by way of the line it came on.
                b->from = b->at;
                b->joining = true;
                b->leaving = false;
                b->join = b->leave;
                b->along = b->join - boat_vec2_dist(b->at, trail_at(c, b->join));
                b->off = (BoatVec2) { 0, 0 };
                b->speed = 0;
            }
            return;
        }
        if (now || out_of_sight(s, b->at)) {
            b->state = GONE;
            appear(s, i);
            return;
        }
        // One after another.
        if (!looks || c->time < c->set_out + 2.2)
            return;
        const long at = way_to(s, i, b->at, c->tail);
        if (at < 0)
            return;
        const BoatVec2 from = b->at;
        const float heading = b->heading;
        put(b, UNDER_WAY, from, heading);
        b->turn = ++c->turns;
        c->set_out = c->time;
        b->joining = true;
        b->from = from;
        b->join = along_of(at);
        b->along = b->join - boat_vec2_dist(from, trail_at(c, b->join));
        const BoatVec2 way = boat_vec2_sub(trail_at(c, b->join), from);
        b->astern = boat_vec2_dot(way, ahead(heading)) < 0;
        return;
    }
    case BOAT_CAST_SAILS: {
        if (b->state == ON_ROUTE)
            return;
        if (!cast->route.count) {
            take_order(s, i, (BoatCastOrder) { .errand = BOAT_CAST_LIES, .now = order.now });
            return;
        }
        const float length = route_length(cast);
        const double clock = timetable(c, i, length);
        const BoatVec2 p = route_at(cast, route_along(cast, length, clock), length);
        if (now || (out_of_sight(s, b->at) && out_of_sight(s, p))) {
            begin_route(s, i, clock);
            return;
        }
        for (int end = 0; b->state == LYING && end < 2; ++end) {
            const BoatVec2 q = cast->route.points[end ? cast->route.count - 1 : 0];
            if (boat_vec2_dist(b->at, q) > 3)
                continue;
            const BoatVec2 off = boat_vec2_sub(b->at, q);
            const float heading = b->heading;
            begin_route(
                s, i, route_leaves(cast, length, end) - fmin(4 + 3 * (i % 5), cast->route.rest));
            put(b, ON_ROUTE, boat_vec2_add(q, off), heading);
            b->off = off;
            return;
        }
        return;
    }
    default:
        b->state = GONE;
        return;
    }
}

// How much of the way to a place SIDE metres to the side and FORTH ahead there is room for.
static float room_beside(
    const Step *s, const BoatConvoyBoat *b, float side, float forth, float room)
{
    const BoatConvoy *c = s->c;
    for (float open = 1; open > 0; open -= .25f) {
        bool all = true;
        for (float t = 0; all && t <= 3.2f; t += .8f) {
            const double there = b->along + b->speed * t + 1 + forth * open;
            const double along = fmin(there, along_of(c->done - 2));
            const BoatVec2 way = path_way(c, b, along);
            const BoatVec2 p = plus(path_at(c, b, along), way, (float)(there - along));
            all = clear(s->water, plus(p, beside(way), side * open), room);
        }
        if (all)
            return open;
    }
    return 0;
}

// How fast boat I may go for those right ahead of it, whoever they are.
static float headway(const Step *s, unsigned i)
{
    const BoatConvoy *c = s->c;
    const Hull me = hull_of(c, i);
    const BoatVec2 bow = ahead(me.heading);
    float most = FASTEST;
    for (unsigned n = 0; n <= c->awake_count; ++n) {
        const bool player = n == c->awake_count;
        const unsigned k = player ? 0 : c->awake[n];
        if (!player && (k == i || c->boats[k].state == GONE))
            continue;
        const Hull other = player ? player_hull(c) : hull_of(c, k);
        const BoatVec2 to = boat_vec2_sub(other.at, me.at);
        const float away = boat_vec2_len(to);
        if (away > 40 || boat_vec2_dot(to, bow) < .75f * away || gap(&me, &other, 1.5f) > 1)
            continue;
        const float on = boat_vec2_dot(other.velocity, bow), left = gap(&me, &other, 0) - 1.5f;
        most = fminf(most, fmaxf(.8f, on + left));
    }
    return most;
}

// Metres to the side that still look like sailing there where the path turns as it does here.
static float in_turn(const BoatConvoy *c, const BoatConvoyBoat *b, float side)
{
    const BoatVec2 in = path_way(c, b, b->along - 6), out = path_way(c, b, b->along + 6);
    const float bend = atan2f(in.x * out.y - in.y * out.x, boat_vec2_dot(in, out)) / 12;
    const float tight = 1.3f * side * bend;
    return side / (1 + tight * tight);
}

static void sail_on(const Step *s, unsigned i)
{
    BoatConvoy *c = s->c;
    BoatConvoyBoat *b = &c->boats[i];
    const BoatCastBoat *cast = &s->cast->cast->boats[i];
    const float room = cast->look.length * .5f;
    if (b->joining && b->along >= b->join)
        b->joining = false;
    if (!b->joining && b->along < along_of(c->tail)) // So far behind that nobody can see it.
        b->along = along_of(c->tail);
    const unsigned rank = rank_of(s, i);
    double to = fmin(c->player_along - FIRST - SPACING * (float)rank, along_of(c->done - 2));
    float most = FASTEST;
    const bool line = (b->joining && b->along < b->join) || (b->leaving && b->along >= b->leave);
    if (b->leaving) {
        const BoatVec2 sea = trail_at(c, b->leave);
        to = b->leave
            + (b->round ? boat_vec2_dist(sea, b->by) + boat_vec2_dist(b->by, b->to)
                        : boat_vec2_dist(sea, b->to));
        const float left = (float)(to - b->along);
        most = fminf(8, .15f + sqrtf(2 * .5f * fmaxf(0, left)));
        if (left < .25f) {
            const BoatVec2 at = b->at, was = b->was;
            const float heading = b->heading, heading_was = b->heading_was;
            const BoatVec2 berth = cast->berths[b->berth].position;
            lie(s, i, b->berth);
            b->at = at;
            b->was = was;
            b->off = boat_vec2_sub(at, berth);
            b->heading = heading;
            b->heading_was = heading_was;
            return;
        }
    }
    if (!b->leaving || fabs(b->along - b->got) > 2) {
        b->got = b->along;
        b->held = 0;
    }
    b->held += DT;
    const BoatVec2 way = path_way(c, b, b->along);
    // Turn first, then go.
    const float facing = boat_vec2_dot(way, ahead(b->heading));
    most = fminf(most, headway(s, i));
    if (b->left < 70) // Not at full speed among the piers.
        most = fminf(most, 6);
    most *= b->astern ? .15f : boat_clamp(.2f + .8f * facing, .15f, 1);
    if (b->held > HELD && !b->astern) // Slower than this it cannot turn to where it is going.
        most = fmaxf(most, .8f);
    const float behind = (float)(to - b->along);
    float speed = (b->leaving ? most : c->player_speed + .2f * behind);
    if (!b->leaving && c->player_speed < .4f && behind < 1.5f)
        speed = 0;
    speed = boat_clamp(speed, 0, most);
    b->speed += boat_clamp(speed - b->speed, -SLOW_DOWN * DT, GATHER * DT);

    // Each has a place of its own to the side, where there is room, and does not keep to it well.
    const float wander = sinf((float)fmod(c->time * (.21 + .017 * i) + i * 1.9, 2 * BOAT_PI));
    const float still = 1 - ease(b->speed, .5f, 4);
    float side = (rank % 2 ? -1.f : 1.f)
        * (9 + 2.6f * (float)(rank / 2 % 3) + 1.6f * wander * (1 - still) + 2 * still);
    // The first two sail nearly abreast of the player, who sees that there is somebody.
    const float steady = 1 - ease(fabsf(c->player_turning), .08f, .35f);
    const float forth
        = rank < 2 ? 11 * steady * (1 - still) * fabsf(in_turn(c, b, side) / side) : 0;
    side = in_turn(c, b, side);
    if (c->steps % 8 == i % 8)
        b->open = line ? 0 : room_beside(s, b, side, forth, room);
    float urgent;
    const BoatVec2 aside = give_way(s, i, &urgent);
    drift(b, plus(plus(aside, beside(way), side * b->open), way, forth * b->open), urgent);
    const BoatVec2 path = path_at(c, b, b->along);
    const double next = fmin(b->along + b->speed * DT, fmax(b->along, to));
    if (advance(s, i, path, path_at(c, b, next))) {
        b->along = next;
        b->stuck = fmaxf(0, b->stuck - 2 * DT);
    } else {
        b->stuck = fminf(6, b->stuck + DT);
        b->speed = fmaxf(0, b->speed - 2 * SLOW_DOWN * DT);
    }
}

// To starboard of the line, so that those who come the other way have the other side of it.
static BoatVec2 keep_right(const Step *s, unsigned i, float along, float then, float length)
{
    const BoatCastBoat *cast = &s->cast->cast->boats[i];
    const float open = ease(fminf(along, length - along), 15, 45);
    const BoatVec2 at = route_at(cast, along, length);
    const BoatVec2 way = boat_vec2_sub(route_at(cast, then, length), at);
    if (!(open > 0) || boat_vec2_len(way) < 1e-4f)
        return (BoatVec2) { 0, 0 };
    const BoatVec2 side = boat_vec2_scale(beside(unit(way, way)), 2.6f * open);
    const float room = cast->look.length * .5f + .5f;
    return clear(s->water, boat_vec2_add(at, side), room) ? side : (BoatVec2) { 0, 0 };
}

// Held up for long where nobody sees it: it has got a little farther, if there is room there.
static void slip_past(const Step *s, unsigned i, float length)
{
    enum { AHEAD = 12 }; // Seconds of its route.
    const BoatConvoyBoat *b = &s->c->boats[i];
    const BoatCastBoat *cast = &s->cast->cast->boats[i];
    const double clock = fmod(b->clock + AHEAD, route_round(cast, length));
    const BoatVec2 p = route_at(cast, route_along(cast, length, clock), length);
    if (!out_of_sight(s, b->at) || !out_of_sight(s, p))
        return;
    for (unsigned n = 0; n < s->c->awake_count; ++n) {
        const unsigned k = s->c->awake[n];
        if (k != i && s->c->boats[k].state != GONE && boat_vec2_dist(s->c->boats[k].at, p) < 14)
            return;
    }
    begin_route(s, i, clock);
}

static void sail_route(const Step *s, unsigned i)
{
    BoatConvoyBoat *b = &s->c->boats[i];
    const BoatCastBoat *cast = &s->cast->cast->boats[i];
    const float length = route_length(cast);
    // Others may have held it up, but whoever has an hour to keep is on time again the next day.
    const double leaves = route_leaves(cast, length, false);
    if (cast->route.hour > 0 && b->clock < leaves) {
        const double timed = route_timed(cast, length, s->c->time);
        if (timed < leaves)
            b->clock = timed;
        else if (timed < route_round(cast, length) - 60) // It ought to have left.
            b->clock = fmax(b->clock, leaves - 15);
    }
    const float along = route_along(cast, length, b->clock);
    // SPEED is how fast its clock goes, 0 to 1, while it is on its route.
    const double next = b->clock + b->speed * DT;
    const float then = route_along(cast, length, next);
    float urgent;
    const BoatVec2 aside = give_way(s, i, &urgent);
    drift(b, boat_vec2_add(aside, keep_right(s, i, along, then, length)), urgent);
    const bool rests = along == then && fminf(along, length - along) < .01f;
    if (rests && boat_vec2_len(b->velocity) < .2f) {
        b->left = 0;
        b->astern = true;
    }
    if (advance(s, i, route_at(cast, along, length), route_at(cast, then, length))) {
        b->clock = fmod(next, route_round(cast, length));
        b->speed = fminf(1, b->speed + .5f * DT);
        b->stuck = fmaxf(0, b->stuck - 2 * DT);
    } else {
        b->speed = fmaxf(0, b->speed - DT);
        b->stuck = fminf(30, b->stuck + DT);
        if (b->held >= 20)
            slip_past(s, i, length);
    }
    // Two that are in each other's way creep now and then, which is not getting on.
    if (fabs(b->clock - b->got) > (b->held > HELD ? PUSHES : 1)) {
        b->got = b->clock;
        b->held = 0;
    }
    b->held += DT;
}

static void leave_wake(BoatConvoyBoat *b)
{
    BoatCastAfloat *w = &b->wake;
    w->wake_age += DT;
    if (w->wake_age < BOAT_CAST_WAKE_STEP)
        return;
    w->wake_age -= BOAT_CAST_WAKE_STEP;
    memmove(&w->wake[1], &w->wake[0], sizeof(w->wake) - sizeof(w->wake[0]));
    w->wake[0].position = b->at;
    w->wake[0].forward = ahead(b->heading);
    w->wake[0].speed = boat_vec2_dot(b->velocity, w->wake[0].forward);
}

// The waves it makes, which rock whoever is near.
static void raise_wake(BoatConvoy *c, unsigned i)
{
    const BoatConvoyBoat *b = &c->boats[i];
    const BoatVec2 way = ahead(b->heading);
    const float length = c->cast->boats[i].look.length;
    boat_wake_crowd_move(&c->wakes, b->hull - 1u, plus(b->at, way, -.5f * length),
        boat_wake_crowd_crest(length, boat_vec2_dot(b->velocity, way)));
}

static BoatCastOrder order_of(const BoatCastView *cast, unsigned i)
{
    return i < cast->cast->boat_count && boat_cast_floats(cast, i) ? cast->orders[i]
                                                                   : (BoatCastOrder) { 0 };
}

// --- who is awake -----------------------------------------------------------------------------

// Boat I, asleep on its route, gets as far as it would have by now: where its timetable has it, or,
// while the player could see that it is not there or it is on its way to a berth, as late as it
// was.
static void look_up(const Step *s, unsigned i)
{
    BoatConvoy *c = s->c;
    BoatConvoyBoat *b = &c->boats[i];
    const BoatCastBoat *cast = &c->cast->boats[i];
    const float length = route_length(cast);
    const double timed = timetable(c, i, length);
    const BoatVec2 p = route_at(cast, route_along(cast, length, timed), length);
    const double late = fmod(b->clock + c->time - b->looked, route_round(cast, length));
    const bool on_time = order_of(s->cast, i).errand == BOAT_CAST_SAILS
        && boat_vec2_dist(p, c->player.position) > BOAT_CONVOY_WAKES
        && boat_vec2_dist(b->at, c->player.position) > BOAT_CONVOY_WAKES;
    begin_route(s, i, on_time ? timed : late);
}

static void fall_asleep(const Step *s, unsigned i)
{
    BoatConvoy *c = s->c;
    BoatConvoyBoat *b = &c->boats[i];
    boat_wake_crowd_move(&c->wakes, b->hull - 1u, b->at, 0);
    b->hull = 0;
    if (b->state == LYING)
        lie(s, i, b->berth);
    b->velocity = (BoatVec2) { 0, 0 };
    b->was = b->at;
    b->looked = c->time;
}

typedef struct {
    float away;
    unsigned short boat;
} Near;

static int nearer(const void *a, const void *b)
{
    const Near *p = a, *q = b;
    return p->away != q->away ? (p->away > q->away) - (p->away < q->away) : p->boat - q->boat;
}

// Who follows the player, then the nearest, as many as there are hulls for.
static void rouse(const Step *s)
{
    BoatConvoy *c = s->c;
    Near near[BOAT_CAST_BOATS];
    bool awake[BOAT_CAST_BOATS] = { false }, taken[BOAT_CONVOY_AWAKE] = { false };
    unsigned count = 0;
    for (unsigned i = 0; i < c->cast->boat_count; ++i) {
        const BoatConvoyBoat *b = &c->boats[i];
        const float away = boat_vec2_dist(b->at, c->player.position);
        if (b->state == UNDER_WAY)
            near[count++] = (Near) { -1, (unsigned short)i };
        else if (b->state != GONE && away < (b->hull ? BOAT_CONVOY_SLEEPS : BOAT_CONVOY_WAKES))
            near[count++] = (Near) { b->hull ? .9f * away : away, (unsigned short)i };
    }
    if (count > BOAT_CONVOY_AWAKE) {
        qsort(near, count, sizeof(*near), nearer);
        count = BOAT_CONVOY_AWAKE;
    }
    for (unsigned n = 0; n < count; ++n)
        awake[near[n].boat] = true;
    for (unsigned i = 0; i < c->cast->boat_count; ++i) {
        if (c->boats[i].hull && !awake[i])
            fall_asleep(s, i);
        else if (c->boats[i].hull)
            taken[c->boats[i].hull - 1] = true;
    }
    c->awake_count = 0;
    unsigned hull = 0;
    for (unsigned i = 0; i < c->cast->boat_count; ++i) {
        BoatConvoyBoat *b = &c->boats[i];
        if (!awake[i])
            continue;
        c->awake[c->awake_count++] = (unsigned short)i;
        if (b->hull)
            continue;
        while (taken[hull])
            ++hull;
        b->hull = (unsigned char)(++hull);
        if (b->state == ON_ROUTE && b->looked < c->time) {
            look_up(s, i);
            b->speed = 1; // It has been under way all the time.
        }
    }
}

static void step(Step *s, BoatVec2 player)
{
    BoatConvoy *c = s->c;
    const BoatVec2 moved = boat_vec2_sub(player, c->player.position);
    const bool leapt = boat_vec2_len(moved) > 15;
    c->player_velocity = leapt
        ? (BoatVec2) { 0, 0 }
        : plus(c->player_velocity,
              boat_vec2_sub(boat_vec2_scale(moved, 1 / DT), c->player_velocity), DT / .15f);
    const float turned = remainderf(c->player.heading - c->player_heading, 2 * BOAT_PI) / DT;
    c->player_turning += (boat_clamp(turned, -2, 2) - c->player_turning) * DT / .25f;
    c->player_heading = c->player.heading;
    c->player.position = player;
    c->time += BOAT_CONVOY_STEP;
    ++c->steps;
    boat_wake_crowd_advance(&c->wakes, (uint64_t)llround(fmax(0, c->time) * 120));
    const long tail = c->tail;
    lay_trail(c, s->water, player);
    find_vessels(s);
    const bool cut = c->tail > tail + 1; // A new trail: nobody is on it yet.
    for (unsigned i = 0; i < c->cast->boat_count; ++i) {
        BoatConvoyBoat *b = &c->boats[i];
        if (cut && b->state == UNDER_WAY)
            b->state = GONE;
        const BoatCastOrder order = order_of(s->cast, i);
        if (order.errand != BOAT_CAST_FOLLOWS || b->state != UNDER_WAY)
            b->turn = 0;
        b->was = b->at;
        b->heading_was = b->heading;
        take_order(s, i, order);
        if (b->state == ON_ROUTE && !b->hull && c->steps % 30 == i % 30)
            look_up(s, i);
    }
    rouse(s);
    for (unsigned n = 0; n < c->awake_count; ++n) {
        const unsigned i = c->awake[n];
        BoatConvoyBoat *b = &c->boats[i];
        const BoatVec2 from = b->at;
        if (b->state == UNDER_WAY)
            sail_on(s, i);
        else if (b->state == ON_ROUTE)
            sail_route(s, i);
        else {
            float urgent;
            const BoatVec2 aside = give_way(s, i, &urgent);
            const BoatVec2 berth = c->cast->boats[i].berths[b->berth].position;
            drift(b, aside, urgent);
            advance(s, i, berth, berth);
        }
        shove(s, i);
        steer(b, &c->cast->boats[i], from);
        leave_wake(b);
        raise_wake(c, i);
    }
    for (unsigned v = 0; v < BOAT_SCENE_VESSELS; ++v) { // The world's own, after the cast's.
        const Hull *h = &s->vessels[v];
        const float going = v < s->vessel_count ? boat_vec2_dot(h->velocity, ahead(h->heading)) : 0;
        boat_wake_crowd_move(&c->wakes, BOAT_CONVOY_AWAKE + v,
            v < s->vessel_count ? plus(h->at, ahead(h->heading), -.5f * h->length)
                                : (BoatVec2) { 0, 0 },
            v < s->vessel_count ? boat_wake_crowd_crest(h->length, going) : 0);
    }
}

// A step late, so that there is always one to go to.
static void show(BoatConvoy *c, double time)
{
    const float t = boat_clamp((float)((time - c->time) / BOAT_CONVOY_STEP), 0, 1);
    for (unsigned i = 0; i < c->cast->boat_count; ++i) {
        const BoatConvoyBoat *b = &c->boats[i];
        BoatCastAfloat *a = &c->shown[i];
        if (!b->hull) {
            a->shown = b->state != GONE;
            a->hull = 0;
            a->position = b->at;
            a->heading = b->heading;
            a->speed = a->turning = 0;
            continue;
        }
        *a = b->wake;
        a->hull = b->hull;
        a->shown = b->state != GONE;
        a->position = between(b->was, b->at, t);
        a->heading = b->heading_was + remainderf(b->heading - b->heading_was, 2 * BOAT_PI) * t;
        a->speed = boat_vec2_dot(b->velocity, ahead(b->heading));
        a->turning = b->turning;
        a->wake_age = fmaxf(0, b->wake.wake_age - (1 - t) * DT);
    }
}

void boat_convoy_update(BoatConvoy *c, const BoatCastView *cast, const BoatConvoyWater *water,
    BoatConvoyPlayer player, double time)
{
    if (!cast->cast || !cast->cast->boat_count || !isfinite(time) || !isfinite(player.position.x)
        || !isfinite(player.position.y) || !boat_map_ready(water->map)) {
        if (c->cast || c->started)
            memset(c, 0, sizeof(*c));
        return;
    }
    Step s = { .c = c, .cast = cast, .water = water };
    if (!c->started || c->cast != cast->cast || time < c->time - BOAT_CONVOY_STEP
        || time > c->time + 4) {
        memset(c, 0, sizeof(*c));
        c->cast = cast->cast;
        c->started = true;
        c->time = time - BOAT_CONVOY_STEP;
        c->player = player;
        c->player_heading = player.heading;
    }
    const BoatVec2 from = c->player.position;
    const int steps = (int)floor((time - c->time) / BOAT_CONVOY_STEP + 1e-6);
    const float heading = c->player.heading;
    const float turn = remainderf(player.heading - heading, 2 * BOAT_PI);
    c->player.length = player.length;
    c->player.beam = player.beam;
    for (int i = 1; i <= steps; ++i) {
        c->player.heading = heading + turn * (float)i / (float)steps;
        step(&s, between(from, player.position, (float)i / (float)steps));
    }
    show(c, time);
}
