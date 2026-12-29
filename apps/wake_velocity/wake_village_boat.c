#include "wake_velocity/wake_village_boat.h"

#include <string.h>

void wake_village_boat_open(WakeVillageBoat *v, BoatSession *session)
{
    *v = (WakeVillageBoat) { .own = *session->handling, .open = true };
    v->handling = v->own;
    session->handling = &v->handling;
}

bool wake_village_boat_update(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session)
{
    if (!v->open || !calls->revision) // When the package has stopped, the boat stays.
        return false;
    const char *now = v->lent ? v->boat.id : "", *wanted = calls->objective.boat;
    if (!strcmp(now, wanted))
        return false;
    const BoatSceneWorkBoat *entry = boat_calls_boat(calls);
    BoatCargoWorkboat boat = { 0 };
    BoatHandling handling = v->own;
    if (entry) {
        boat = boat_cargo_workboat_from(entry);
        handling = boat_cargo_handling(&boat);
    }
    const Boat *b = &session->boat;
    if ((wanted[0] && !entry) || boat_vec2_len(b->velocity) > BOAT_CARGO_MOOR_SPEED
        || b->motion_state != BOAT_WATERBORNE
        || !boat_handling_clear(b, &session->world, &handling, boat_session_time(session))) {
        boat_calls_refuse_boat(calls, now);
        return false;
    }
    v->lent = entry;
    v->boat = boat;
    v->handling = entry ? boat_cargo_handling(&v->boat) : v->own; // Bound to V's own hull.
    return true;
}

const BoatCargoWorkboat *wake_village_boat_shown(const WakeVillageBoat *v)
{
    return v->open && v->lent ? &v->boat : NULL;
}

BoatVec2 wake_village_boat_camera(const WakeVillageBoat *v)
{
    const float more = v->open && v->lent ? fmaxf(0, v->boat.visual.length - 4) : 0;
    return (BoatVec2) { more * .9f, more * .32f };
}
