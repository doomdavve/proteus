#include "wake_velocity/wake_village_pilot.h"

#include "core/boat_math.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define HERE 60.0f // Metres from a quay within which the boat is already there.
#define NEAR 150.0f // Metres of way that are not worth setting out for.
#define SETTLED 4.0f // Seconds of calm water before he offers again.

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
    v->looked = boat->position;
}

// %s is the village, if any.
static void say(WakeVillagePilot *v, const char *english, const char *swedish)
{
    const bool sv = !strcmp(boat_calls_language(v->calls), "sv");
    snprintf(
        v->words, sizeof(v->words), sv ? swedish : english, v->to >= 0 ? name_of(v, v->to) : "");
}

static void offer(WakeVillagePilot *v)
{
    say(v, "%s? I know the way. Press 1 and I steer.", "%s? Dit hittar jag. Tryck 1 så styr jag.");
}

static bool worth_it(const WakeVillagePilot *v)
{
    return v->to >= 0 && (v->pilot.until > NEAR || !boat_pilot_hands_over(&v->pilot));
}

void wake_village_pilot_watch(WakeVillagePilot *v, const Boat *boat, const BoatHandling *handling,
    bool chart_open, float seconds, double time, double now)
{
    if (!v->open)
        return;
    boat_chart_look(&v->water, boat->position, now);
    const bool moored = boat_calls_moored(v->calls);
    const float swell = boat_pilot_swell(&v->pilot, boat->position);
    v->calm = swell < BOAT_PILOT_CALM ? v->calm + seconds : 0;
    if (!v->pilot.active) {
        const int goal = goal_of(v), wish = v->picked || v->waiting ? v->to : goal;
        const bool again = !v->thought || (moored && !v->moored) || (chart_open && !v->asked)
            || (v->waiting && v->calm > SETTLED
                && boat_vec2_dist(boat->position, v->looked) > NEAR);
        v->waiting &= !moored;
        if (again)
            think(v, boat, handling, time);
        if (goal != v->goal) {
            v->goal = goal;
            v->picked = v->waiting = false;
            (void)head_for(v, goal, handling, time);
        } else if (again) {
            const int before = v->to;
            v->picked = head_for(v, wish, handling, time) && v->picked;
            if (v->waiting) {
                if (worth_it(v)) {
                    say(v, "Calmer now. Press 1 and I steer to %s.",
                        "Lugnare nu. Tryck 1 så styr jag till %s.");
                    v->waiting = false;
                } else
                    v->to = before; // Still where they are going.
            } else if (v->to < 0)
                (void)head_for(v, goal, handling, time);
        }
        if (v->moored && !moored && worth_it(v))
            offer(v);
        else if (chart_open && !v->asked && !v->told[0] && v->to < 0) {
            bool any = false;
            for (unsigned i = 0; i < v->calls->quay_count; ++i)
                any |= v->knows[i];
            if (any) {
                say(v, "I know some of this water. Press 2 and I name a village.",
                    "En del här känner jag till. Tryck 2 så säger jag en by.");
                v->told[0] = true;
            }
        }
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
            v->waiting = false;
            v->told[0] = true;
            offer(v);
            return true;
        }
    }
    if (v->to >= 0)
        offer(v);
    else
        say(v, "I know no way from here yet. Show me one.",
            "Jag hittar ingenstans härifrån än. Visa mig.");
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
    if (to < 0) {
        if (v->goal >= 0)
            say(v, "I have not been that way. Show me once.",
                "Den vägen har jag aldrig varit. Visa mig en gång.");
        else
            say(v, "Where to? Press 2 and I name a village.",
                "Vart då? Tryck 2 så säger jag en by.");
        return false;
    }
    think(v, boat, handling, time); // The boat may have come a long way since.
    const bool found = head_for(v, to, handling, time);
    if (!found || !worth_it(v)) {
        v->to = to;
        v->waiting = true;
        if (found)
            say(v, "Too rough here for a robot with no arms. You steer.",
                "För grov sjö för en robot utan armar. Du styr.");
        else
            say(v, "I do not know this bit. Show me, and I take over.",
                "Den här biten kan jag inte. Visa, så tar jag över sen.");
        return false;
    }
    v->waiting = false;
    say(v, v->told[1] ? "I have her." : "I have her. Steer to take over, or press 2 to skip ahead.",
        v->told[1] ? "Jag tar den."
                   : "Jag tar den. Styr för att ta över, eller tryck 2 för att hoppa fram.");
    v->told[1] = true;
    // A little under what each makes at full throttle.
    const BoatSceneWorkBoat *lent = boat_calls_boat(v->calls);
    const float cruise = !lent ? 4.5f : !strcmp(lent->id, "fishing") ? 7.8f : 11.5f;
    boat_pilot_start(&v->pilot, boat, handling, cruise, length, time);
    return true;
}

void wake_village_pilot_stop(WakeVillagePilot *v, WakePilotEnd end)
{
    const bool rough = end == WAKE_PILOT_THERE && boat_pilot_hands_over(&v->pilot);
    float heading;
    v->looked = boat_pilot_end(&v->pilot, &heading);
    boat_pilot_stop(&v->pilot);
    v->words[0] = 0;
    if (rough) {
        v->waiting = true;
        say(v, "Heavy sea ahead. This bit is yours, skipper.",
            "Grov sjö framför oss. Den här biten är din, skeppare.");
    } else if (end == WAKE_PILOT_THERE) {
        v->to = -1;
        v->picked = false;
    } else if (end == WAKE_PILOT_STUCK)
        say(v, "I am stuck. Your turn.", "Jag sitter fast. Din tur.");
}

const BoatVisitorQuay *wake_village_pilot_to(const WakeVillagePilot *v)
{
    return v->open && v->to >= 0 ? &v->calls->quays[v->to] : NULL;
}

bool wake_village_pilot_says(WakeVillagePilot *v, char out[BOAT_RADIO_TEXT])
{
    if (!v->open || !v->words[0])
        return false;
    memcpy(out, v->words, sizeof(v->words));
    v->words[0] = 0;
    return true;
}
