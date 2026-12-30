#include "wake_velocity/wake_village_boat.h"

#include <string.h>

void wake_village_boat_open(WakeVillageBoat *v, BoatSession *session)
{
    *v = (WakeVillageBoat) { .own = *session->handling, .open = true };
    v->handling = v->own;
    session->handling = &v->handling;
}

void wake_village_boat_open_dinghy(WakeVillageBoat *v, BoatSession *session)
{
    // This is the player's own hull. Keep its package ID empty even while a loan is active.
    const BoatSceneWorkBoat dinghy = { .model = BOAT_SCENE_WORK_MODEL_SKIFF,
        .length = 3.2f,
        .beam = 1.5f,
        .engines = 1,
        .thrust = 1.65f,
        .support_fore = 1,
        .support_across = .48f,
        .pitch_inertia = 1.3f,
        .roll_inertia = .32f,
        .engine_arm = 1.45f,
        .wake_scale = .35f,
        .planing_mode = BOAT_SCENE_PLANING_DISPLACEMENT };
    wake_village_boat_open(v, session);
    v->dinghy = boat_cargo_workboat_from(&dinghy);
    v->own = boat_cargo_handling(&v->dinghy);
    v->own.open_rail = true;
    v->handling = v->own;
}

bool wake_village_boat_is_dinghy(const WakeVillageBoat *v)
{
    return v->open && !v->lent && v->own.hull == &v->dinghy.hull;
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
    if (wake_village_boat_is_dinghy(v))
        return &v->dinghy;
    return v->open && v->lent ? &v->boat : NULL;
}

BoatVec2 wake_village_boat_camera(const WakeVillageBoat *v)
{
    const float more = v->open && v->lent ? fmaxf(0, v->boat.visual.length - 4) : 0;
    return (BoatVec2) { more * .9f, more * .32f };
}
