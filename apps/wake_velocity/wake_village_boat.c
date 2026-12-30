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

void wake_village_boat_resume(WakeVillageBoat *v, BoatSession *session, const BoatCalls *calls)
{
    wake_village_boat_open_dinghy(v, session);
    const BoatSceneWorkBoat *entry = boat_calls_boat(calls);
    if (entry) {
        v->boat = boat_cargo_workboat_from(entry);
        v->handling = boat_cargo_handling(&v->boat);
        v->lent = true;
    }
}

bool wake_village_boat_launch(BoatSession *session, double time)
{
    Boat *boat = &session->boat;
    if (boat_handling_clear(boat, &session->world, session->handling, time))
        return true;
    session->launch_set = false;
    boat_session_respawn(session);
    if (boat_handling_clear(boat, &session->world, session->handling, time))
        return true;

    // A spawn clear for the dinghy can be too narrow for PLAN B. Try nearby water.
    const BoatVec2 spawn = boat->position;
    for (int radius = 4; radius <= 64; radius += 4)
        for (int i = 0; i < 16; ++i) {
            const float a = i * (360.f / 16) * BOAT_DEG2RAD;
            boat->position = (BoatVec2) { spawn.x + radius * cosf(a), spawn.y + radius * sinf(a) };
            if (boat_map_water(&session->world.resources->map, boat->position, 2.5f)
                && boat_handling_clear(boat, &session->world, session->handling, time))
                return true;
        }
    boat->position = spawn;
    return false;
}

bool wake_village_boat_is_fishing(const WakeVillageBoat *v)
{
    return v->open && v->lent && !strcmp(v->boat.id, "fishing");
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
    if (wanted[0] && !entry) {
        boat_calls_refuse_boat(calls, now);
        return false;
    }
    if (boat_calls_moored(calls)) {
        const BoatVisitorQuay *q = &calls->quays[calls->moored_quay];
        BoatVec2 seated = { 0 };
        float seated_hdg = calls->moor_heading;
        if (b->motion_state != BOAT_WATERBORNE
            || !boat_quay_berth_pose(q, &session->world, &handling, calls->moor_heading,
                boat_session_time(session), &seated, &seated_hdg)) {
            boat_calls_refuse_boat(calls, now);
            return false;
        }
        v->lent = entry;
        v->boat = boat;
        v->handling = entry ? boat_cargo_handling(&v->boat) : v->own;
        boat_calls_reseat(calls, seated, seated_hdg);
        boat_calls_sync_handling(calls, &v->handling);
        return true;
    }
    if (boat_vec2_len(b->velocity) > BOAT_CARGO_MOOR_SPEED || b->motion_state != BOAT_WATERBORNE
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
    if (wake_village_boat_is_fishing(v))
        return (BoatVec2) { -2, -1 }; // Keep the open boat and its crew in view.
    const float more = v->open && v->lent ? fmaxf(0, v->boat.visual.length - 4) : 0;
    return (BoatVec2) { more * .9f, more * .32f };
}
