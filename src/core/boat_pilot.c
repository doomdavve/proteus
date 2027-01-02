#include "core/boat_pilot.h"

#include "core/boat_generated_world.h"
#include "core/boat_helm.h"
#include "core/boat_math.h"
#include "core/boat_scene_definition.h"
#include "core/boat_water.h"
#include "core/waterfront_service.h"
#include "core/waterfront_traffic.h"

#include <stdlib.h>
#include <string.h>

enum { UNASKED, NONE, TIGHT, WIDE }; // Room in a cell.

// Between cells there may be less room than in the middle of them. In the wide ones it is enough.
#define BETWEEN 3.0f
#define SNAP 28.0f // Metres from a boat or a gate to the water that is searched.
#define CLOSE 10.0f // Metres from the end where it lets the boat run out.
#define LANDFALL 7.0f // Seconds that the last stretch takes, as time slows down.
#define TAIL 10.0f // Metres from the end where time is back to normal.

static BoatVec2 ahead(float heading) { return (BoatVec2) { sinf(heading), -cosf(heading) }; }

static BoatVec2 plus(BoatVec2 a, BoatVec2 way, float metres)
{
    return boat_vec2_add(a, boat_vec2_scale(way, metres));
}

static BoatVec2 between(BoatVec2 a, BoatVec2 b)
{
    return boat_vec2_scale(boat_vec2_add(a, b), .5f);
}

// From P to the hull at AT, which is round at both ends.
static float to_hull(BoatVec2 p, BoatVec2 at, float heading, float length, float beam)
{
    const BoatVec2 way = ahead(heading);
    const float half = fmaxf(0, (length - beam) / 2);
    const float t = boat_clamp(boat_vec2_dot(boat_vec2_sub(p, at), way), -half, half);
    return boat_vec2_dist(p, plus(at, way, t)) - beam / 2;
}

// --- known water ------------------------------------------------------------------------------

// Boats at their moorings, pontoons and gangways.
static bool moored_near(const BoatSceneDefinition *life, BoatVec2 p, float room)
{
    for (unsigned i = 0; life && life->berths_present && i < life->berth_count; ++i) {
        const BoatSceneBerth *b = &life->berths[i];
        const float dx = b->x - p.x, dz = b->z - p.y;
        if (b->empty || dx * dx + dz * dz > (room + 20) * (room + 20))
            continue;
        const BoatModelSpec hull = boat_scene_berth_resolve(b);
        if (to_hull(p, (BoatVec2) { b->x, b->z }, b->heading, hull.length, hull.beam) < room)
            return true;
    }
    for (unsigned i = 0; life && life->modules_present && i < life->module_count; ++i) {
        const BoatSceneModule *m = &life->modules[i];
        const BoatVec2 off = boat_vec2_sub(p, (BoatVec2) { m->x, m->z }), way = ahead(m->heading);
        const float along = fabsf(boat_vec2_dot(off, way)) - m->length / 2;
        const float across = fabsf(off.x * way.y - off.y * way.x) - m->width / 2;
        if (hypotf(fmaxf(along, 0), fmaxf(across, 0)) < room)
            return true;
    }
    return false;
}

static const BoatSceneDefinition *life_of(const BoatWorld *world)
{
    const BoatGeneratedWorld *made = boat_generated_world(world->definition->map);
    return made ? made->life : NULL;
}

static BoatVec2 centre(const BoatExplored *k, int cell)
{
    return (BoatVec2) { k->x + ((float)(cell % k->columns) + .5f) * k->cell,
        k->z + ((float)(cell / k->columns) + .5f) * k->cell };
}

static int cell_at(const BoatExplored *k, BoatVec2 p)
{
    const float column = floorf((p.x - k->x) / k->cell), row = floorf((p.y - k->z) / k->cell);
    return column >= 0 && row >= 0 && column < (float)k->columns && row < (float)k->rows
        ? (int)row * k->columns + (int)column
        : -1;
}

static bool clear_at(const BoatPilot *p, BoatVec2 at, float room)
{
    return boat_map_water(&p->world->resources->map, at, room)
        && !moored_near(life_of(p->world), at, room);
}

static bool clear_between(const BoatPilot *p, BoatVec2 from, BoatVec2 to)
{
    const float off = boat_vec2_dist(from, to);
    for (float way = 3; way < off; way += 3)
        if (!clear_at(p, plus(from, boat_vec2_sub(to, from), way / off), BETWEEN))
            return false;
    return true;
}

// The room in CELL, whether or not anybody has been there.
static int room_in(BoatPilot *p, int cell)
{
    if (p->room[cell] == UNASKED) {
        const BoatVec2 at = centre(p->known, cell);
        p->room[cell] = WIDE;
        if (!clear_at(p, at, BOAT_PILOT_WIDE))
            p->room[cell] = clear_at(p, at, BOAT_PILOT_TIGHT) ? TIGHT : NONE;
    }
    return p->room[cell];
}

// The same on water that the player has been on; elsewhere NONE.
static int known_room(BoatPilot *p, int cell)
{
    return cell >= 0 && (p->known->seen[cell / 8] >> (cell % 8) & 1) ? room_in(p, cell) : NONE;
}

bool boat_pilot_open(BoatPilot *p, const BoatWorld *world, const BoatExplored *known)
{
    boat_pilot_close(p);
    const size_t cells = (size_t)known->columns * (size_t)known->rows;
    if (!cells)
        return false;
    p->world = world;
    p->known = known;
    p->rate = 1;
    p->room = calloc(cells, sizeof(*p->room));
    p->sea = calloc(cells, sizeof(*p->sea));
    p->cost = malloc(cells * sizeof(*p->cost));
    p->from = malloc(cells * sizeof(*p->from));
    if (p->room && p->sea && p->cost && p->from) {
        for (size_t i = 0; i < cells; ++i)
            p->cost[i] = INFINITY;
        return true;
    }
    boat_pilot_close(p);
    return false;
}

void boat_pilot_close(BoatPilot *p)
{
    free(p->room);
    free(p->sea);
    free(p->cost);
    free(p->from);
    free(p->heap);
    memset(p, 0, sizeof(*p));
}

// --- the way ----------------------------------------------------------------------------------

static bool push(BoatPilot *p, float cost, int cell)
{
    if (p->heap_size == p->heap_room) {
        const int room = p->heap_room ? 2 * p->heap_room : 4096;
        BoatPilotReach *heap = realloc(p->heap, (size_t)room * sizeof(*heap));
        if (!heap)
            return false;
        p->heap = heap;
        p->heap_room = room;
    }
    int n = p->heap_size++;
    for (; n && p->heap[(n - 1) / 2].cost > cost; n = (n - 1) / 2)
        p->heap[n] = p->heap[(n - 1) / 2];
    p->heap[n] = (BoatPilotReach) { cost, cell };
    return true;
}

static BoatPilotReach pop(BoatPilot *p)
{
    const BoatPilotReach top = p->heap[0], last = p->heap[--p->heap_size];
    int n = 0;
    for (;;) {
        int next = 2 * n + 1;
        if (next >= p->heap_size)
            break;
        next += next + 1 < p->heap_size && p->heap[next + 1].cost < p->heap[next].cost;
        if (p->heap[next].cost >= last.cost)
            break;
        p->heap[n] = p->heap[next];
        n = next;
    }
    p->heap[n] = last;
    return top;
}

// The nearest cell to AT that can be searched, or with REACHED that the survey came to; else -1.
static int nearest(BoatPilot *p, BoatVec2 at, bool reached)
{
    const BoatExplored *k = p->known;
    const int reach = (int)ceilf(SNAP / k->cell);
    float least = INFINITY;
    int best = -1;
    for (int down = -reach; down <= reach; ++down)
        for (int across = -reach; across <= reach; ++across) {
            const BoatVec2 near = { at.x + (float)across * k->cell, at.y + (float)down * k->cell };
            const int cell = cell_at(k, near);
            if (cell < 0 || (reached ? !isfinite(p->cost[cell]) : known_room(p, cell) == NONE))
                continue;
            const BoatVec2 to = centre(k, cell);
            const float far = boat_vec2_dist(at, to);
            if (far > SNAP || far >= least)
                continue;
            // Rather with nothing between them, though there may be a quay right beside AT.
            float away = far;
            for (float on = 6; on < far; on += 2)
                if (!clear_at(p, plus(at, boat_vec2_sub(to, at), on / far), 2))
                    away = far + SNAP;
            if (away < least)
                least = away, best = cell;
        }
    return best;
}

// How much further it would rather go in the lee than through CELL.
static float rough(BoatPilot *p, int cell)
{
    if (!p->sea[cell]) {
        const float gain = p->world->water.swell_scale
            * boat_water_coast_sample(&p->world->water, centre(p->known, cell), 0).gain;
        p->sea[cell] = (unsigned char)(1 + lroundf(200 * boat_clamp(gain, 0, 1)));
    }
    const float gain = (float)(p->sea[cell] - 1) / 200;
    return 1 + 3 * gain * gain;
}

bool boat_pilot_survey(BoatPilot *p, BoatVec2 position)
{
    static const int ways[8][2]
        = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };
    const BoatExplored *k = p->known;
    if (!p->cost)
        return false;
    const int cells = k->columns * k->rows;
    for (int i = 0; i < cells; ++i)
        p->cost[i] = INFINITY;
    p->heap_size = 0;
    p->surveyed = position;
    const int start = nearest(p, position, false);
    if (start < 0 || !push(p, 0, start))
        return false;
    p->cost[start] = 0;
    p->from[start] = -1;
    while (p->heap_size) {
        const BoatPilotReach at = pop(p);
        if (at.cost > p->cost[at.cell])
            continue;
        const int column = at.cell % k->columns, row = at.cell / k->columns;
        for (int n = 0; n < 8; ++n) {
            const int c = column + ways[n][0], r = row + ways[n][1];
            if (c < 0 || r < 0 || c >= k->columns || r >= k->rows)
                continue;
            const int next = r * k->columns + c, room = known_room(p, next);
            if (room == NONE)
                continue;
            if (room != WIDE && !clear_at(p, between(centre(k, at.cell), centre(k, next)), BETWEEN))
                continue;
            const float cost = at.cost
                + k->cell * (n < 4 ? 1 : 1.41421356f) * (room == WIDE ? 1 : 2) * rough(p, next);
            if (cost < p->cost[next]) {
                p->cost[next] = cost;
                p->from[next] = at.cell;
                if (!push(p, cost, next))
                    return false;
            }
        }
    }
    return true;
}

BoatVec2 boat_pilot_gate(
    const BoatVisitorQuay *quay, const BoatWorld *world, const BoatHandling *handling, double time)
{
    BoatVec2 gate;
    float heading;
    if (boat_quay_approach_launch(quay, world, handling, time, &gate, &heading))
        return gate;
    return plus(quay->wall, quay->outward, 16); // Somebody is there, or it is narrow.
}

bool boat_pilot_reaches(const BoatPilot *p, BoatVec2 gate)
{
    return p->cost && nearest((BoatPilot *)p, gate, true) >= 0; // Asks for no room, so no change.
}

static void add(BoatPilot *p, BoatVec2 point)
{
    const float step = p->count ? boat_vec2_dist(p->track[p->count - 1], point) : 0;
    if ((p->count && step < .5f) || p->count == BOAT_PILOT_POINTS)
        return;
    p->track[p->count] = point;
    p->along[p->count] = p->count ? p->along[p->count - 1] + step : 0;
    ++p->count;
}

// Whether the straight line has ROOM and known water all the way.
static bool straight(BoatPilot *p, BoatVec2 a, BoatVec2 b, int room)
{
    const float length = boat_vec2_dist(a, b);
    for (float on = 0; on < length; on += p->known->cell / 3) {
        const BoatVec2 point = plus(a, boat_vec2_sub(b, a), on / length);
        const int there = known_room(p, cell_at(p->known, point));
        if (there < room || (there != WIDE && !clear_at(p, point, BETWEEN)))
            return false;
    }
    return true;
}

static BoatVec2 at(const BoatPilot *p, float metres, BoatVec2 *way)
{
    unsigned i = 1;
    while (i + 1 < p->count && p->along[i] < metres)
        ++i;
    const float length = p->along[i] - p->along[i - 1];
    const BoatVec2 d = boat_vec2_scale(boat_vec2_sub(p->track[i], p->track[i - 1]), 1 / length);
    if (way)
        *way = d;
    return plus(p->track[i - 1], d, boat_clamp(metres - p->along[i - 1], 0, length));
}

// Where the first heavy sea on the track begins: back where it was still calm, if that is near. A
// corner of it that he is through in a moment does not count.
static void find_heavy_sea(BoatPilot *p)
{
    enum { STEP = 8, BACK = 160, LEAST = 40 };
    float calm = 0, heavy = 0;
    p->until = p->length;
    p->meets = false;
    for (float on = 0; p->count && on < p->length; on += STEP) {
        const float swell = boat_pilot_swell(p, at(p, on, NULL));
        if (swell < BOAT_PILOT_CALM)
            calm = on, heavy = 0;
        heavy += swell > BOAT_PILOT_WILD ? STEP : 0;
        if (heavy >= LEAST) {
            p->until = fmaxf(calm, on - BACK);
            return;
        }
    }
}

void boat_pilot_meet(BoatPilot *p, BoatVec2 position, float radius)
{
    enum { STEP = 4, INSIDE = 15 }; // He comes to rest a little inside.
    bool outside = false;
    for (float on = p->done; p->count && on < p->until; on += STEP) {
        const float away = boat_vec2_dist(at(p, on, NULL), position);
        outside |= away > radius;
        if (outside && away < fmaxf(radius - INSIDE, radius / 2)) {
            p->until = on;
            p->meets = true;
            return;
        }
    }
}

bool boat_pilot_lay(BoatPilot *p, BoatVec2 gate)
{
    enum { FURTHEST = 80 }; // Cells in one straight line.
    const int goal = p->cost ? nearest(p, gate, true) : -1;
    if (goal < 0 || p->active)
        return false;
    int steps = 0;
    for (int cell = goal; cell >= 0; cell = p->from[cell])
        ++steps;
    int *path = malloc((size_t)steps * sizeof(*path));
    if (!path)
        return false;
    int n = steps;
    for (int cell = goal; cell >= 0; cell = p->from[cell])
        path[--n] = cell;
    p->count = 0;
    add(p, p->surveyed);
    add(p, centre(p->known, path[0]));
    for (int at = 0; at + 1 < steps;) {
        int best = at + 1, room = WIDE;
        for (int next = at; next < steps && next <= at + FURTHEST; ++next) {
            room = known_room(p, path[next]) < room ? known_room(p, path[next]) : room;
            if (next > at + 1
                && straight(p, centre(p->known, path[at]), centre(p->known, path[next]), room))
                best = next;
        }
        at = best;
        if (at + 1 < steps)
            add(p, centre(p->known, path[at]));
    }
    free(path);
    const bool fits = p->count + 1 < BOAT_PILOT_POINTS;
    const int last = cell_at(p->known, gate);
    add(p, last >= 0 && room_in(p, last) != NONE ? gate : centre(p->known, goal));
    p->length = p->along[p->count - 1];
    p->done = 0;
    if (!fits || p->count < 2)
        p->count = 0;
    find_heavy_sea(p);
    return p->count > 0;
}

// --- the helm ---------------------------------------------------------------------------------

void boat_pilot_stop(BoatPilot *p)
{
    p->active = false;
    p->count = 0;
    p->rate = 1;
}

float boat_pilot_left(const BoatPilot *p) { return p->count ? p->until - p->done : 0; }

bool boat_pilot_hands_over(const BoatPilot *p) { return p->count && p->until < p->length; }

float boat_pilot_swell(const BoatPilot *p, BoatVec2 position)
{
    const BoatWater *water = &p->world->water;
    return boat_clamp(water->swell_scale * boat_water_coast_sample(water, position, 0).gain, 0, 1);
}

BoatVec2 boat_pilot_end(const BoatPilot *p, float *heading)
{
    BoatVec2 way;
    const BoatVec2 end = at(p, p->until, &way);
    *heading = atan2f(way.x, -way.y);
    return end;
}

bool boat_pilot_there(const BoatPilot *p, const Boat *boat)
{
    return p->active && boat_pilot_left(p) < CLOSE && boat_vec2_len(boat->velocity) < 1.6f;
}

bool boat_pilot_stuck(const BoatPilot *p) { return p->active && p->waited > 60; }

static BoatVec2 beside(const BoatPilot *p, float metres, float side)
{
    BoatVec2 way;
    const BoatVec2 on = at(p, metres, &way);
    return plus(on, (BoatVec2) { -way.y, way.x }, side);
}

// Advance DONE to the nearest point of the track a little way ahead.
static void follow(BoatPilot *p, BoatVec2 position)
{
    float best = INFINITY, found = p->done;
    for (float on = 0; on <= 12; on += .5f) {
        const float d
            = boat_vec2_dist(beside(p, fminf(p->done + on, p->length), p->side), position);
        if (d < best - 1e-3f)
            best = d, found = p->done + on;
    }
    p->done = fminf(found, p->length);
}

// --- out of a berth ---------------------------------------------------------------------------

// Whether the boat can lie at AT and turn there by SWEEP.
static bool can_swing(const BoatPilot *p, const Boat *b, BoatVec2 at, float sweep, double time)
{
    Boat on = *b;
    on.position = at;
    const int steps = 1 + (int)(fabsf(sweep) / .4f);
    for (int n = 0; n <= steps; ++n) {
        on.heading = b->heading + sweep * (float)n / (float)steps;
        if (!boat_handling_clear(&on, p->world, p->handling, time))
            return false;
    }
    return true;
}

// Whether it can be hauled sideways from FROM to TO as it lies.
static bool can_slide(const BoatPilot *p, const Boat *b, BoatVec2 to, double time)
{
    Boat on = *b;
    const float length = boat_vec2_dist(b->position, to);
    for (float at = 1; at < length; at += 1) {
        on.position = plus(b->position, boat_vec2_sub(to, b->position), at / length);
        if (!boat_handling_clear(&on, p->world, p->handling, time))
            return false;
    }
    return true;
}

// Metres along the track of its point nearest to P, not far from its beginning.
static float join(const BoatPilot *p, BoatVec2 point)
{
    float least = INFINITY, found = 0;
    for (float along = 0; along < fminf(60, p->length); along += 1) {
        const float off = boat_vec2_dist(at(p, along, NULL), point);
        if (off < least)
            least = off, found = along;
    }
    return found;
}

// How far a boat at FROM has to turn to go on along the track.
static float swing(const BoatPilot *p, BoatVec2 from, float heading)
{
    const BoatVec2 d = boat_vec2_sub(at(p, fminf(p->length, join(p, from) + 16), NULL), from);
    return remainderf(atan2f(d.x, -d.y) - heading, 2 * BOAT_PI);
}

static void begin_haul(BoatPilot *p, const Boat *b, double time)
{
    p->haul = 0;
    if (can_swing(p, b, b->position, 2 * BOAT_PI, time)) {
        p->done = p->mark = join(p, b->position);
        return;
    }
    // The nearest place well off where it can turn all the way, or else far enough, and of those as
    // near the one that is most on the way.
    static const float ways[] = { 12, 15, 18, 21, 24, 28, 9, 6, 3 };
    for (int k = 0; k < 18 && p->haul == 0; ++k) {
        float least = INFINITY;
        for (int n = 0; n < 32; ++n) {
            const BoatVec2 to = plus(b->position, ahead((float)n * BOAT_PI / 16), ways[k % 9]);
            const float off = boat_vec2_dist(to, p->track[1]);
            const float sweep = k < 9 ? 2 * BOAT_PI : swing(p, to, b->heading);
            if (off < least && can_swing(p, b, to, sweep, time) && can_slide(p, b, to, time)) {
                least = off;
                p->haul_to = to;
                p->haul = BOAT_PILOT_HAUL;
            }
        }
    }
    p->haul_from = b->position;
    p->haul_heading = b->heading;
}

bool boat_pilot_haul(BoatPilot *p, const Boat *b, BoatHandling *handling, double seconds)
{
    if (!p->active || p->haul <= 0)
        return false;
    const float away = boat_vec2_dist(p->haul_from, p->haul_to);
    const float slow = 1.6f, turning = .7f; // Metres and radians a second.
    p->haul -= (float)seconds;
    const float on = fminf(away, (BOAT_PILOT_HAUL - p->haul) * slow);
    if (on >= away) {
        p->done = p->mark = join(p, p->haul_to); // Which may begin behind it.
        const float error = swing(p, p->haul_to, p->haul_heading);
        p->haul_heading += boat_clamp(error, -turning * (float)seconds, turning * (float)seconds);
        if (fabsf(error) < .1f
            && fabsf(remainderf(b->heading - p->haul_heading, 2 * BOAT_PI)) < .4f)
            p->haul = 0;
    }
    handling->moored = p->haul > 0;
    handling->moor_position
        = plus(p->haul_from, boat_vec2_sub(p->haul_to, p->haul_from), on / away);
    handling->moor_heading = p->haul_heading;
    return p->haul > 0;
}

void boat_pilot_start(BoatPilot *p, const Boat *boat, const BoatHandling *handling, float cruise,
    float hull, double time)
{
    if (!p->count)
        return;
    p->active = true;
    p->handling = handling;
    p->backing = p->pushing = 0;
    p->patience = 2.5f;
    p->held = p->track[0];
    p->cruise = p->usual = cruise;
    p->hull = hull / 2;
    p->done = p->mark = 0;
    p->aside = p->side = p->off = p->heavy = 0;
    p->pace = 1;
    p->looked = -INFINITY;
    p->waited = 0;
    p->rate = p->fastest = 1;
    p->swell = 0;
    p->real = p->simulated = 0;
    p->wanted = 10 + p->until / 275; // 18 seconds for 2.2 km.
    begin_haul(p, boat, time);
}

// --- others -----------------------------------------------------------------------------------

enum { GLANCES = 16, OTHERS = 8 };
#define GLANCE 1.5f // Seconds between them.
#define BERTH 6.0f // Metres between hulls that it is content with.

typedef struct {
    float length, beam;
    BoatVec2 at[GLANCES];
    float heading[GLANCES];
    bool there[GLANCES];
} Other;

static bool other_at(const BoatSceneDefinition *life, unsigned n, double time, Other *other, int g)
{
    const unsigned actors = life->traffic_present ? life->traffic.actor_count : 0;
    if (n < actors) {
        const WaterfrontVesselMotion m
            = waterfront_traffic_motion_routes(&life->traffic, (int)n, time);
        other->at[g] = (BoatVec2) { -m.position.x, m.position.z };
        other->heading[g] = m.heading;
        return true;
    }
    WaterfrontServiceHull hull;
    if (!waterfront_service_hull(life, n - actors, time, &hull))
        return false;
    other->at[g] = (BoatVec2) { -hull.position.x, hull.position.z };
    other->heading[g] = hull.heading;
    other->length = hull.spec.length;
    other->beam = hull.spec.beam;
    return true;
}

// Who may come near within the next glances.
static int look_out(const BoatPilot *p, BoatVec2 position, double time, Other others[OTHERS])
{
    const BoatSceneDefinition *life = life_of(p->world);
    if (!life)
        return 0;
    const unsigned actors = life->traffic_present ? life->traffic.actor_count : 0;
    const unsigned all = actors + (life->services_present ? life->vessel_count : 0);
    const float far = GLANCES * GLANCE * 22;
    int count = 0;
    for (unsigned n = 0; n < all && count < OTHERS; ++n) {
        if (n < actors && waterfront_service_for_route(life, n) >= 0)
            continue;
        Other *o = &others[count];
        *o = (Other) { 0 };
        if (n < actors) {
            const BoatModelSpec spec = waterfront_traffic_spec_routes(&life->traffic, (int)n);
            o->length = spec.length;
            o->beam = spec.beam;
        }
        o->there[0] = other_at(life, n, time, o, 0);
        if (o->there[0] && boat_vec2_dist(o->at[0], position) > far)
            continue;
        bool any = o->there[0];
        for (int g = 1; g < GLANCES; ++g)
            any |= o->there[g] = other_at(life, n, time + g * GLANCE, o, g);
        count += any;
    }
    return count;
}

// How good it is to go ASIDE and keep PACE of its speed: lower is better, and below 50 is clear.
static float judge(
    BoatPilot *p, const Boat *b, const Other *others, int count, float aside, float pace)
{
    const float speed = boat_vec2_len(b->velocity), goal = p->usual * pace;
    // Content with less the longer it has waited, or two could wait for each other for ever.
    const float need = p->hull + fmaxf(2, BERTH - .2f * (float)p->waited);
    float worst = 0, now[OTHERS];
    for (int i = 0; i < count; ++i) { // Who lies close already may stay so, but come no closer.
        const Other *o = &others[i];
        now[i] = o->there[0]
            ? to_hull(b->position, o->at[0], o->heading[0], o->length, o->beam) - .5f
            : need;
    }
    for (int g = 0; g < GLANCES; ++g) {
        const float t = (float)g * GLANCE;
        // Its speed goes over to the new one in a couple of seconds.
        const float gone = goal * t + (speed - goal) * 2 * (1 - expf(-t / 2));
        const float turn = pace > 0 ? 2 * t : 0;
        const float side = p->side + boat_clamp(aside - p->side, -turn, turn);
        const float on = fminf(p->done + gone, p->length);
        const BoatVec2 me = g ? beside(p, on, side) : b->position;
        if (g && fabsf(side) > 1) {
            const int cell = cell_at(p->known, me);
            if (cell < 0 || room_in(p, cell) == NONE)
                return 1e6f;
        }
        for (int i = 0; i < count; ++i)
            if (others[i].there[g]) {
                const Other *o = &others[i];
                const float off = to_hull(me, o->at[g], o->heading[g], o->length, o->beam);
                // What is near in time counts most.
                worst = fmaxf(worst, (fminf(need, now[i]) - off) * (1.5f - (float)g / GLANCES));
            }
    }
    return (worst > 0 ? 50 + 50 * worst : 0) + .2f * fabsf(aside) + .1f * fabsf(aside - p->aside)
        + (12 + (float)p->waited) * (1 - pace)
        + (aside < 0 ? 1 : 0); // To starboard rather than to port.
}

static void keep_clear(BoatPilot *p, const Boat *b, double time)
{
    static const float sides[] = { 0, 12, -12, 20, -20, 30, -30, 45, -45 }, paces[] = { 1, .5f, 0 };
    Other others[OTHERS];
    const int count = look_out(p, b->position, time, others);
    float best = INFINITY;
    for (int s = 0; s < (int)(sizeof(sides) / sizeof(*sides)); ++s)
        for (int k = 0; k < 3; ++k) {
            if (sides[s] != 0 && paces[k] == 0)
                continue;
            const float cost = judge(p, b, others, count, sides[s], paces[k]);
            if (cost < best) {
                best = cost;
                p->aside = sides[s];
                p->pace = paces[k];
            }
            if (!s && !k && cost < 20)
                return; // Nobody in the way.
        }
}

// --- the sea ----------------------------------------------------------------------------------

// What the sea does to the hull on the way COURSE for the next few seconds: how hard it heels it
// over, as boat_step has it for an open boat. A wave ahead or astern does nothing. If that leads
// ASTRAY, off the track, it is infinite where there is no room.
static float heeling(
    BoatPilot *p, const Boat *b, float course, float speed, double time, bool astray)
{
    const float step = .25f, turn = fminf(.11f * speed, 1) * step; // It answers to its speed.
    BoatWater sea = p->world->water;
    sea.crowd = NULL;
    BoatVec2 at = b->position;
    float heading = b->heading, sum = 0;
    for (int n = 1; n <= 24; ++n) {
        heading += boat_clamp(remainderf(course - heading, 2 * BOAT_PI), -turn, turn);
        at = plus(at, ahead(heading), speed * step);
        const double then = time + n * step;
        if (astray && n % 4 == 0) {
            const int cell = cell_at(p->known, at);
            if (cell < 0 || room_in(p, cell) == NONE)
                return INFINITY;
        }
        const BoatWaterSample face = boat_water_query_borrowed(&sea, at, then);
        const float slope
            = (face.normal.x * cosf(heading) + face.normal.z * sinf(heading)) / face.normal.y;
        const float rise = boat_clamp(face.velocity.y / 3, 0, 1);
        float moment = 16 * boat_clamp((fabsf(slope) - .2f) / .35f, 0, 1) * rise;
        if (face.breaking_lip > 0) {
            const BoatVec2 wind = boat_water_swell_wind(&p->world->water, then, NULL);
            const float beam = fabsf(wind.x * cosf(heading) + wind.y * sinf(heading));
            moment += 26 * face.breaking_lip * boat_clamp((beam - .45f) / .35f, 0, 1);
        }
        sum += moment * step;
    }
    return sum;
}

// Turn the bow or the stern to a steep sea in time, and otherwise keep on the way COURSE.
static void mind_the_sea(BoatPilot *p, const Boat *b, float course, float speed, double time)
{
    static const float turns[] = { .35f, -.35f, .7f, -.7f, 1.05f, -1.05f, 1.4f, -1.4f, 0,
        0 }; // The last two are right into the wind and before it.
    const float sailing = boat_clamp(speed + 1, 2, p->cruise), before = p->off;
    float best = heeling(p, b, course, sailing, time, false);
    p->off = 0;
    p->heavy = fmaxf(p->heavy - .25f, 0);
    if (best < .12f)
        return;
    p->heavy = 4;
    const BoatVec2 wind = boat_water_swell_wind(&p->world->water, time, NULL);
    const float into = remainderf(atan2f(wind.x, -wind.y) - course, 2 * BOAT_PI);
    const int all = (int)(sizeof(turns) / sizeof(*turns));
    for (int n = 0; n < all; ++n) {
        const float turn = n == all - 2 ? into
            : n == all - 1              ? remainderf(into + BOAT_PI, 2 * BOAT_PI)
                                        : turns[n];
        const float cost = heeling(p, b, course + turn, sailing, time, true)
            + (.6f + .04f * (float)p->waited) * fabsf(turn) // It has to get on, too.

            + (before * turn < 0 ? 1.5f : 0); // Not this way and that.
        if (cost < best)
            best = cost, p->off = turn;
    }
}

// Off the track, because of the sea or of others: on with it where it is nearest, if the way there
// is clear. A corner that it has passed is no longer worth the way back.
static void rejoin(BoatPilot *p, BoatVec2 position)
{
    const float now = boat_vec2_dist(at(p, p->done, NULL), position);
    if (now < 14)
        return;
    float least = now + (float)p->waited, found = p->done;
    for (float on = p->done + 4; on < fminf(p->done + 250, p->length); on += 4) {
        const BoatVec2 to = at(p, on, NULL);
        const float off = boat_vec2_dist(to, position);
        if (off < least && clear_between(p, position, to))
            least = off, found = on;
    }
    p->done = found;
}

BoatInput boat_pilot_helm(BoatPilot *p, const Boat *b, double time)
{
    if (p->haul > 0)
        return boat_helm_input(b, (BoatInput) { 0 }, 0, 0);
    const bool glance = !(time >= p->looked) || time - p->looked >= .25;
    if (glance) {
        p->looked = time;
        rejoin(p, b->position);
        keep_clear(p, b, time);
    }
    const float speed = boat_vec2_len(b->velocity);
    // Back on the track for the end of it.
    const float aside = boat_pilot_left(p) < 40 && p->pace > 0 ? 0 : p->aside;
    const float step = .35f * speed * (float)BOAT_TICK_SECONDS;
    p->side += boat_clamp(aside - p->side, -step, step);
    follow(p, b->position);
    p->waited += BOAT_TICK_SECONDS;
    if (p->done > p->mark + 1) {
        p->mark = p->done;
        p->waited = 0;
        if (p->backing <= 0 && speed > 2)
            p->patience = 2.5f;
    }
    const float left = boat_pilot_left(p);
    const float far = 6 + 1.6f * speed;
    if (glance) // A corner is not cut over the land inside it.
        for (p->look = far; p->look > 8; p->look -= 4)
            if (clear_between(
                    p, b->position, beside(p, fminf(p->length, p->done + p->look), p->side)))
                break;
    const float look = fminf(p->length, p->done + fminf(far, p->look));
    const BoatVec2 d = boat_vec2_sub(beside(p, look, p->side), b->position);
    const float course = atan2f(d.x, -d.y);
    if (glance)
        mind_the_sea(p, b, course, speed, time);
    const float error = remainderf(course + p->off - b->heading, 2 * BOAT_PI);
    if (p->pace == 0 || boat_vec2_dist(b->position, p->held) > 1) {
        p->held = b->position;
        p->pushing = 0;
    } else if (p->backing <= 0)
        p->pushing += (float)BOAT_TICK_SECONDS;
    if (p->pushing > 2) {
        p->backing = p->patience; // Further each time.
        p->patience = fminf(2 * p->patience, 12);
        p->pushing = 0;
    }
    if (p->backing > 0) {
        p->backing -= (float)BOAT_TICK_SECONDS;
        return boat_helm_input(b, (BoatInput) { 0 }, -.5f, boat_clamp(-3 * error, -1, 1));
    }
    const float wheel = boat_clamp(3 * error - .7f * b->yaw_velocity, -1, 1);
    // Slowly round the sharp corners, where it is narrow and up to the end.
    // In a heavy sea it needs its speed to turn at all.
    const float corner = p->heavy > 0 ? 1 : boat_clamp(1.35f - fabsf(error), .3f, 1);
    const int here = cell_at(p->known, b->position), next = cell_at(p->known, at(p, look, NULL));
    const bool narrow
        = here < 0 || next < 0 || room_in(p, here) != WIDE || room_in(p, next) != WIDE;
    p->usual = narrow ? fminf(p->cruise, 4.5f) : p->cruise;
    // Faster than this it leaps from crest to crest, and comes down on its side.
    if (here >= 0 && rough(p, here) > 1.5f)
        p->usual = fminf(p->usual, 5.5f);
    float target = fminf(p->usual * corner * p->pace, fmaxf(1.3f, .17f * left));
    if (p->pace == 0 || left < CLOSE)
        target = 0;
    const float throttle = boat_clamp(.08f * target + .6f * (target - speed), 0, 1);
    return boat_helm_input(b, (BoatInput) { 0 }, throttle, wheel);
}

// --- time -------------------------------------------------------------------------------------

float boat_pilot_rate(BoatPilot *p, double seconds, double budget_ms, unsigned most)
{
    const float left = boat_pilot_left(p);
    // Whatever makes the boat slower than it cruises is made up for on the way.
    const float over = p->wanted - LANDFALL - (float)p->real;
    float goal = p->real < BOAT_PILOT_LEAD || p->haul > 0 ? 1 : left / p->cruise / fmaxf(1, over);
    goal = fminf(goal, 1 + .25f * fmaxf(0, left - TAIL));
    // Waves look odd in a hurry: the more swell, the less so.
    // Slow to forget it, so that time does not come in fits and starts.
    const float swell = boat_pilot_swell(p, at(p, p->done, NULL)) / BOAT_PILOT_WILD;
    p->swell += (swell - p->swell) * (1 - expf(-(float)seconds * (swell > p->swell ? 4 : .4f)));
    goal = fminf(goal, boat_lerp(32, 6, boat_clamp(p->swell, 0, 1)));
    if (p->tick_ms > 0 && seconds > 0)
        goal = fminf(goal, (float)(budget_ms / p->tick_ms / (seconds * BOAT_TICK_HZ)));
    goal = fminf(goal, (float)(most / (fmax(seconds, 1e-3) * BOAT_TICK_HZ)));
    goal = fmaxf(1, goal);
    // Ease in the logarithm, so that going from 1 to 2 takes as long as from 8 to 16.
    const float ease = 1 - expf(-(float)seconds * (goal > p->rate ? 2.2f : 6));
    p->rate *= powf(goal / p->rate, ease);
    return p->rate;
}

void boat_pilot_note(BoatPilot *p, double seconds, unsigned ticks, double physics_ms)
{
    if (p->haul <= 0)
        p->real += seconds;
    p->simulated += ticks * BOAT_TICK_SECONDS;
    p->fastest = fmaxf(p->fastest, p->rate);
    if (ticks) {
        const double cost = physics_ms / ticks;
        p->tick_ms = p->tick_ms > 0 ? p->tick_ms + .1 * (cost - p->tick_ms) : cost;
    }
}
