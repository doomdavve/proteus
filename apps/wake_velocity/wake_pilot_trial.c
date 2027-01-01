#include "wake_velocity/wake_pilot_trial.h"

#include "core/boat_helm.h"
#include "core/boat_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CLEARANCE 12.0
#define APRON 150.0
#define NEAR 220.0f // Metres from a quay that are at the village.
#define LANDFALL 7.0f // Seconds that the last stretch takes, as time slows down.
#define TAIL 10.0f // Metres from the end where time is back to normal.

static BoatInput command(void *context, const Boat *predicted, uint64_t tick)
{
    (void)tick;
    return wake_pilot_helm(context, predicted);
}

bool wake_pilot_open(WakePilot *p, const BoatCalls *calls, const BoatWorld *world, float wanted)
{
    *p = (WakePilot) { .world = world, .wanted = wanted, .rate = 1 };
    static const char *const names[2] = { "SALTVIKA", "GRYTHOLMEN" };
    for (unsigned i = 0; i < calls->quay_count; ++i)
        for (int end = 0; end < 2; ++end)
            if (calls->quays[i].valid
                && !strcmp(calls->places[calls->quays[i].place].name, names[end]))
                p->ends[end] = &calls->quays[i];
    if (!p->ends[0] || !p->ends[1])
        return false;
    const BoatVec2 spawn = world->definition->spawn;
    p->chart = boat_route_chart_create_map(
        &world->resources->map, (BoatRoutePoint) { spawn.x, spawn.y });
    p->to = p->ends[1];
    return p->open = p->chart != NULL;
}

void wake_pilot_close(WakePilot *p)
{
    boat_route_chart_destroy(p->chart);
    *p = (WakePilot) { 0 };
}

float wake_pilot_cruise(const BoatCalls *calls)
{
    // A little under what each makes at full throttle.
    const BoatSceneWorkBoat *lent = boat_calls_boat(calls);
    return !lent ? 4.5f : !strcmp(lent->id, "fishing") ? 7.8f : 11.5f;
}

const BoatVisitorQuay *wake_pilot_bound(const WakePilot *p, BoatVec2 position)
{
    for (int end = 0; end < 2; ++end)
        if (boat_vec2_dist(position, p->ends[end]->wall) < NEAR)
            return p->ends[!end];
    return p->to;
}

static void add(WakePilot *p, BoatVec2 point)
{
    const float step = p->count ? boat_vec2_dist(p->track[p->count - 1], point) : 0;
    if (p->count && step < .5f)
        return;
    p->track[p->count] = point;
    p->along[p->count] = p->count ? p->along[p->count - 1] + step : 0;
    ++p->count;
}

bool wake_pilot_start(
    WakePilot *p, const Boat *boat, const BoatHandling *handling, float cruise, double time)
{
    enum { PATH = 8192 };
    if (!p->open)
        return false;
    const BoatVisitorQuay *to = wake_pilot_bound(p, boat->position);
    BoatVec2 gate;
    float heading;
    if (!boat_quay_approach_launch(to, p->world, handling, time, &gate, &heading))
        return false;
    BoatRoutePoint *path = malloc(2 * PATH * sizeof(*path));
    size_t count = 0;
    const BoatRouteQuery query = { .start = { boat->position.x, boat->position.y },
        .goal = { gate.x, gate.y },
        .clearance = CLEARANCE,
        .start_apron = APRON,
        .goal_apron = APRON };
    bool ok = path
        && boat_route_chart_search(p->chart, &query, path, PATH, &count) == BOAT_ROUTE_SEARCH_FOUND;
    if (ok) {
        BoatRoutePoint *straight = path + PATH;
        // In the aprons the search accepts less room than this; there it keeps its small steps.
        count = boat_route_chart_straighten(p->chart, path, count, CLEARANCE, 60, straight);
        ok = count + 2 <= WAKE_PILOT_POINTS;
        p->count = 0;
        if (ok) {
            add(p, boat->position);
            // Its ends are the lattice's nearest points, which may lie behind the boat.
            for (size_t i = 1; i + 1 < count; ++i)
                add(p, (BoatVec2) { (float)straight[i].x, (float)straight[i].z });
            add(p, gate);
        }
    }
    free(path);
    if (!ok)
        return false;
    p->to = to;
    p->active = true;
    p->script = (BoatLocalScript) { p, command };
    p->cruise = cruise;
    p->done = 0;
    p->length = p->along[p->count - 1];
    p->rate = 1;
    p->real = p->simulated = p->frame_sum = p->frame_worst = 0;
    p->fastest = 1;
    p->peak_roll = 0;
    p->frames = 0;
    p->landings = boat->landings;
    return true;
}

void wake_pilot_stop(WakePilot *p)
{
    p->active = false;
    p->rate = 1;
}

bool wake_pilot_there(const WakePilot *p, const Boat *boat)
{
    return p->active && wake_pilot_left(p) < 3 && boat_vec2_len(boat->velocity) < 1.6f;
}

float wake_pilot_left(const WakePilot *p) { return p->count ? p->length - p->done : 0; }

static BoatVec2 at(const WakePilot *p, float metres)
{
    unsigned i = 1;
    while (i + 1 < p->count && p->along[i] < metres)
        ++i;
    const float t = (metres - p->along[i - 1]) / (p->along[i] - p->along[i - 1]);
    return boat_vec2_add(p->track[i - 1],
        boat_vec2_scale(boat_vec2_sub(p->track[i], p->track[i - 1]), boat_clamp(t, 0, 1)));
}

// Advance DONE to the nearest point of the track a little way ahead.
static void follow(WakePilot *p, BoatVec2 position)
{
    float best = boat_vec2_dist(at(p, p->done), position), found = p->done;
    for (float ahead = .5f; ahead <= 12; ahead += .5f) {
        const float d = boat_vec2_dist(at(p, p->done + ahead), position);
        if (d < best)
            best = d, found = p->done + ahead;
    }
    p->done = fminf(found, p->length);
}

BoatInput wake_pilot_helm(WakePilot *p, const Boat *b)
{
    follow(p, b->position);
    const float speed = boat_vec2_len(b->velocity), left = wake_pilot_left(p);
    const BoatVec2 d
        = boat_vec2_sub(at(p, fminf(p->length, p->done + 6 + 1.6f * speed)), b->position);
    const float error = remainderf(atan2f(d.x, -d.y) - b->heading, 2 * BOAT_PI);
    const float wheel = boat_clamp(3 * error - .7f * b->yaw_velocity, -1, 1);
    // Slowly round the sharp corners and up to the end.
    const float corner = boat_clamp(1.35f - fabsf(error), .3f, 1);
    const float target = fminf(p->cruise * corner, fmaxf(1.3f, .17f * left));
    const float throttle = boat_clamp(.08f * target + .6f * (target - speed), 0, 1);
    return boat_helm_input(b, (BoatInput) { 0 }, throttle, wheel);
}

float wake_pilot_rate(WakePilot *p, double seconds, double budget_ms)
{
    const float left = wake_pilot_left(p);
    // Whatever makes the boat slower than it cruises is made up for on the way.
    const float over = p->wanted - LANDFALL - (float)p->real;
    float goal = p->real < WAKE_PILOT_LEAD ? 1 : left / p->cruise / fmaxf(1, over);
    goal = fminf(goal, 1 + .25f * fmaxf(0, left - TAIL));
    if (p->tick_ms > 0 && seconds > 0)
        goal = fminf(goal, (float)(budget_ms / p->tick_ms / (seconds * BOAT_TICK_HZ)));
    goal = fminf(goal, (float)(BOAT_LOCAL_MAX_GRANT / (fmax(seconds, 1e-3) * BOAT_TICK_HZ)));
    goal = fmaxf(1, goal);
    // Ease in the logarithm, so that going from 1 to 2 takes as long as from 8 to 16.
    const float ease = 1 - expf(-(float)seconds * (goal > p->rate ? 2.2f : 6));
    p->rate *= powf(goal / p->rate, ease);
    return p->rate;
}

void wake_pilot_note(WakePilot *p, const Boat *b, double seconds, unsigned ticks, double physics_ms)
{
    p->real += seconds;
    p->simulated += ticks * BOAT_TICK_SECONDS;
    p->frame_sum += seconds;
    p->frame_worst = fmax(p->frame_worst, seconds);
    ++p->frames;
    p->fastest = fmaxf(p->fastest, p->rate);
    p->peak_roll = fmaxf(p->peak_roll, fabsf(remainderf(b->roll, 2 * BOAT_PI)));
    if (ticks) {
        const double cost = physics_ms / ticks;
        p->tick_ms = p->tick_ms > 0 ? p->tick_ms + .1 * (cost - p->tick_ms) : cost;
    }
}
