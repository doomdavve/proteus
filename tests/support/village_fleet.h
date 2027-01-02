#ifndef VILLAGE_FLEET_H
#define VILLAGE_FLEET_H

// Every boat that the player has is in one place: they are in it, or it lies at one that people
// live in. Include it after CHECK.
#include "session/boat_calls.h"

#include <string.h>

// The place where CALLS has the boat ID ("own", "fishing", "plan_b", "plan_a"), or NULL: in use, or
// none yet.
static const char *fleet_place(const BoatCalls *calls, const char *id)
{
    for (unsigned i = 0; i < calls->objective.berth_count; ++i)
        if (!strcmp(calls->objective.berths[i].id, id))
            return calls->objective.berths[i].place;
    return NULL;
}

static inline bool fleet_lies(const BoatCalls *calls, const char *id, const char *place)
{
    const char *at = fleet_place(calls, id);
    return at && !strcmp(at, place);
}

static inline bool fleet_charted(const BoatCalls *calls, const char *id)
{
    for (unsigned i = 0; i < calls->objective.berth_count; ++i)
        if (!strcmp(calls->objective.berths[i].id, id))
            return calls->objective.berths[i].mark;
    return false;
}

// The invariant, once the package has been asked anything.
static void fleet_check(const BoatCalls *calls)
{
    static const char *const ids[] = { BOAT_PLUGIN_OWN_BOAT, "fishing", "plan_b", "plan_a" };
    const char *now = calls->objective.boat[0] ? calls->objective.boat : BOAT_PLUGIN_OWN_BOAT;
    unsigned known = 0;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned places = !strcmp(ids[i], now);
        for (unsigned k = 0; k < calls->objective.berth_count; ++k) {
            const BoatPluginBerth *berth = &calls->objective.berths[k];
            if (strcmp(berth->id, ids[i]))
                continue;
            ++places;
            ++known;
            unsigned at = 0;
            while (at < calls->place_count && strcmp(calls->places[at].name, berth->place))
                ++at;
            CHECK(at < calls->place_count && calls->places[at].people > 0);
        }
        CHECK(places == 1 || (!places && i >= 2)); // PLAN B and PLAN A only once earned.
    }
    CHECK(known == calls->objective.berth_count);
}

#endif
