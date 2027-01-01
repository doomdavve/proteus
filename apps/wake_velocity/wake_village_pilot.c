#include "wake_velocity/wake_village_pilot.h"

#include "core/boat_math.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define HERE 60.0f // Metres from a quay within which the boat is already there.
#define OFFER 20.0f // Seconds that he offers after casting off, or after the player took over.

static BoatInput command(void *context, const Boat *predicted, uint64_t tick)
{
    return boat_pilot_helm(context, predicted, boat_tick_seconds(tick));
}

bool wake_village_pilot_open(WakeVillagePilot *v, const BoatCalls *calls, const BoatWorld *world,
    BoatRect extent, const char *path, bool everywhere, double now)
{
    memset(v, 0, sizeof(*v));
    boat_chart_open_sailed(&v->water, extent, path, now);
    if (everywhere)
        memset(v->water.explored.seen, 0xFF, sizeof(v->water.explored.seen));
    if (!boat_pilot_open(&v->pilot, world, &v->water.explored))
        return false;
    v->calls = calls;
    v->goal = v->to = -1;
    v->script = (BoatLocalScript) { &v->pilot, command };
    v->open = true;
    return true;
}

void wake_village_pilot_close(WakeVillagePilot *v)
{
    if (!v->open)
        return;
    boat_chart_close(&v->water);
    boat_pilot_close(&v->pilot);
    v->open = false;
}

static const char *name_of(const WakeVillagePilot *v, int quay)
{
    return v->calls->places[v->calls->quays[quay].place].name;
}

static int quay_of(const WakeVillagePilot *v, const char *place)
{
    for (unsigned i = 0; i < v->calls->quay_count; ++i)
        if (v->calls->quays[i].valid && !strcmp(name_of(v, (int)i), place))
            return (int)i;
    return -1;
}

// The package's, unless that is not anywhere with a quay.
static int goal_of(const WakeVillagePilot *v)
{
    const BoatStandings all = boat_calls_standings(v->calls);
    for (size_t i = 0; i < all.count; ++i)
        if (all.places[i].goal)
            return quay_of(v, all.places[i].name);
    return -1;
}

static bool head_for(WakeVillagePilot *v, int quay, const BoatHandling *handling, double time)
{
    v->to = quay >= 0 && v->knows[quay]
            && boat_pilot_lay(
                &v->pilot, boat_pilot_gate(&v->calls->quays[quay], v->pilot.world, handling, time))
        ? quay
        : -1;
    return v->to >= 0;
}

static void think(WakeVillagePilot *v, const Boat *boat, const BoatHandling *handling, double time)
{
    const bool found = boat_pilot_survey(&v->pilot, boat->position);
    for (unsigned i = 0; i < v->calls->quay_count; ++i) {
        const BoatVisitorQuay *q = &v->calls->quays[i];
        v->knows[i] = found && q->valid && boat_vec2_dist(q->wall, boat->position) > HERE
            && boat_pilot_reaches(&v->pilot, boat_pilot_gate(q, v->pilot.world, handling, time));
    }
    v->thought = true;
}

void wake_village_pilot_watch(WakeVillagePilot *v, const Boat *boat, const BoatHandling *handling,
    bool chart_open, float seconds, double time, double now)
{
    if (!v->open)
        return;
    boat_chart_look(&v->water, boat->position, now);
    const bool moored = boat_calls_moored(v->calls);
    if (!v->pilot.active) {
        const int goal = goal_of(v), wish = v->picked ? v->to : goal;
        const bool again = !v->thought || (moored && !v->moored) || (chart_open && !v->asked);
        if (again)
            think(v, boat, handling, time);
        if (goal != v->goal) {
            v->goal = goal;
            v->picked = false;
            (void)head_for(v, goal, handling, time);
        } else if (again) {
            v->picked = head_for(v, wish, handling, time) && v->picked;
            if (v->to < 0)
                (void)head_for(v, goal, handling, time);
        }
        v->offer = moored ? OFFER : fmaxf(v->offer - seconds, 0);
    }
    v->moored = moored;
    v->asked = chart_open;
}

bool wake_village_pilot_next(WakeVillagePilot *v, const BoatHandling *handling, double time)
{
    const int count = (int)v->calls->quay_count;
    for (int n = 1; n <= count; ++n) {
        const int quay = (v->to + n) % count;
        if (quay != v->to && v->knows[quay] && head_for(v, quay, handling, time)) {
            v->picked = quay != v->goal;
            return true;
        }
    }
    return false;
}

bool wake_village_pilot_pick(
    WakeVillagePilot *v, const char *place, const BoatHandling *handling, double time)
{
    const int quay = quay_of(v, place);
    return v->picked = head_for(v, quay, handling, time);
}

bool wake_village_pilot_go(
    WakeVillagePilot *v, const Boat *boat, const BoatHandling *handling, float length, double time)
{
    const int to = v->to;
    if (to < 0)
        return false;
    think(v, boat, handling, time); // The boat may have come a long way since.
    if (!head_for(v, to, handling, time))
        return false;
    // A little under what each makes at full throttle.
    const BoatSceneWorkBoat *lent = boat_calls_boat(v->calls);
    const float cruise = !lent ? 4.5f : !strcmp(lent->id, "fishing") ? 7.8f : 11.5f;
    boat_pilot_start(&v->pilot, boat, handling, cruise, length, time);
    return true;
}

void wake_village_pilot_stop(WakeVillagePilot *v, bool here)
{
    boat_pilot_stop(&v->pilot);
    v->offer = here ? 0 : OFFER;
    if (here) {
        v->to = -1;
        v->picked = false;
    }
}

const BoatVisitorQuay *wake_village_pilot_to(const WakeVillagePilot *v)
{
    return v->open && v->to >= 0 ? &v->calls->quays[v->to] : NULL;
}

bool wake_village_pilot_label(const WakeVillagePilot *v, char *out, size_t size)
{
    if (!v->open)
        return false;
    const bool sv = !strcmp(boat_calls_language(v->calls), "sv");
    if (v->pilot.active) {
        snprintf(
            out, size, sv ? "PIP STYR %.0fX  2 HOPPA" : "PIP STEERS %.0fX  2 SKIP", v->pilot.rate);
        return true;
    }
    if (!(v->offer > 0) && !v->asked)
        return false;
    int others = 0;
    for (unsigned i = 0; i < v->calls->quay_count; ++i)
        others += v->knows[i] && (int)i != v->to;
    if (v->to >= 0)
        snprintf(out, size,
            others ? (sv ? "1 PIP: %s  2 ANNAN" : "1 PIP: %s  2 OTHER") : "1 PIP: %s",
            name_of(v, v->to));
    else if (others)
        snprintf(out, size, "%s", sv ? "2 PIP: VART?" : "2 PIP: WHERE TO?");
    return v->to >= 0 || others;
}
