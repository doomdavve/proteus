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

static WakeTransferHull current_transfer_hull(const WakeVillageBoat *v)
{
    if (wake_village_boat_is_fishing(v))
        return WAKE_TRANSFER_HULL_FISHING;
    if (wake_village_boat_is_dinghy(v))
        return WAKE_TRANSFER_HULL_DINGHY;
    return WAKE_TRANSFER_HULL_NONE;
}

static float transfer_hull_length(WakeTransferHull h)
{
    return h == WAKE_TRANSFER_HULL_FISHING ? 5.5f : h == WAKE_TRANSFER_HULL_DINGHY ? 3.2f : 9.4f;
}

static float transfer_hull_half_beam(WakeTransferHull h)
{
    return h == WAKE_TRANSFER_HULL_FISHING ? 1.05f : h == WAKE_TRANSFER_HULL_DINGHY ? 0.75f : 1.6f;
}

static BoatVec2 transfer_old_spot(const BoatVisitorQuay *q, const BoatWorld *world, BoatVec2 seated,
    float seated_hdg, WakeTransferHull from_hull, WakeTransferHull to_hull)
{
    const float old_len = transfer_hull_length(from_hull);
    const float new_len = transfer_hull_length(to_hull);
    const float old_hb = transfer_hull_half_beam(from_hull);
    const float new_hb = transfer_hull_half_beam(to_hull);
    const BoatVec2 fwd = { sinf(seated_hdg), -cosf(seated_hdg) };
    const float along_sep = 0.5f * (old_len + new_len) + 0.9f;
    const float base_along = boat_vec2_dot(boat_vec2_sub(seated, q->wall), fwd);
    const float old_out = old_hb + 0.75f;
    for (int dir = 0; dir < 2; ++dir) {
        const float sign = dir == 0 ? 1.0f : -1.0f;
        const BoatVec2 candidate
            = boat_vec2_add(boat_vec2_add(q->wall, boat_vec2_scale(q->outward, old_out)),
                boat_vec2_scale(fwd, base_along + sign * along_sep));
        if (world && world->resources
            && boat_map_water(&world->resources->map, candidate, old_hb + 0.25f))
            return candidate;
    }
    return boat_vec2_add(seated, boat_vec2_scale(q->outward, new_hb + old_hb + 1.0f));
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
        const WakeTransferHull from_hull = current_transfer_hull(v);
        v->lent = entry;
        v->boat = boat;
        v->handling = entry ? boat_cargo_handling(&v->boat) : v->own;
        const WakeTransferHull to_hull = current_transfer_hull(v);
        boat_calls_reseat(calls, seated, seated_hdg);
        boat_calls_sync_handling(calls, &v->handling);
        if (from_hull != WAKE_TRANSFER_HULL_NONE || to_hull != WAKE_TRANSFER_HULL_NONE) {
            v->transfer = (WakeBoatTransfer) {
                .active = true,
                .from_hull = from_hull,
                .to_hull = to_hull,
                .elapsed = 0.0f,
                .duration = 2.4f,
                .old_position
                = transfer_old_spot(q, &session->world, seated, seated_hdg, from_hull, to_hull),
                .old_heading = seated_hdg,
                .quay_wall = q->wall,
                .quay_outward = q->outward,
                .quay_deck_y = q->deck_y,
            };
        } else {
            v->transfer = (WakeBoatTransfer) { 0 };
        }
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
    v->transfer = (WakeBoatTransfer) { 0 };
    return true;
}

void wake_village_boat_step_transfer(WakeVillageBoat *v, double dt, bool moored)
{
    if (!v || !v->transfer.active)
        return;
    if (!moored) {
        v->transfer.active = false;
        return;
    }
    if (dt > 0)
        v->transfer.elapsed += (float)dt;
    if (v->transfer.elapsed >= v->transfer.duration)
        v->transfer.active = false;
}

bool wake_village_boat_transfer_active(const WakeVillageBoat *v) { return v && v->transfer.active; }

bool wake_village_boat_transfer_shows_fishing(const WakeVillageBoat *v)
{
    return v && v->transfer.active
        && (v->transfer.from_hull == WAKE_TRANSFER_HULL_FISHING
            || v->transfer.to_hull == WAKE_TRANSFER_HULL_FISHING);
}

float wake_village_boat_transfer_progress(const WakeVillageBoat *v)
{
    if (!v || !v->transfer.active || !(v->transfer.duration > 0))
        return 1.0f;
    return boat_clamp(v->transfer.elapsed / v->transfer.duration, 0.0f, 1.0f);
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
