#include "wake_velocity/wake_village_boat.h"

#include "core/boat_convoy.h"
#include "core/boat_math.h"

#include <stdio.h>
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

WakeTransferHull wake_village_boat_hull(const WakeVillageBoat *v, const BoatCargoWorkboat *boat)
{
    if (!strcmp(boat->id, "fishing"))
        return WAKE_TRANSFER_HULL_FISHING;
    return !boat->id[0] && v->dinghy.hull.bow > 0 ? WAKE_TRANSFER_HULL_DINGHY
                                                  : WAKE_TRANSFER_HULL_NONE;
}

// The boat that ID names, or NULL: unknown, or the speedboat, which has no model of this kind.
static bool named_boat(
    const WakeVillageBoat *v, const BoatCalls *calls, const char *id, BoatCargoWorkboat *out)
{
    if (!id[0] || !strcmp(id, BOAT_PLUGIN_OWN_BOAT)) {
        if (v->own.hull != &v->dinghy.hull)
            return false;
        *out = v->dinghy;
        return true;
    }
    for (unsigned i = 0; i < calls->revision->free.boat_count; ++i)
        if (!strcmp(calls->revision->free.boats[i].id, id)) {
            *out = boat_cargo_workboat_from(&calls->revision->free.boats[i]);
            return true;
        }
    return false;
}

// Moor BOAT beside the player's own at their quay. False, with nothing there, without room.
static bool moor_beside(WakeVillageBoat *v, const BoatCalls *calls, const BoatSession *session,
    const BoatCargoWorkboat *boat)
{
    v->alongside = (WakeMooredBoat) {
        .boat = *boat, .quay = calls->moored_quay, .heading = calls->moor_heading
    };
    const BoatHandling handling = boat_cargo_handling(&v->alongside.boat);
    return v->alongside.active = boat_quay_beside_pose(&calls->quays[calls->moored_quay],
               &session->world, calls->cast.cast, &handling, &v->handling, calls->moor_pos,
               calls->moor_heading, boat_session_time(session), &v->alongside.position);
}

// The player's boat and the one beside it change places. False when that cannot be.
static bool step_over(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session,
    const BoatSceneWorkBoat *entry, const char *wanted)
{
    BoatCargoWorkboat next, last;
    if (!wake_village_boat_shown(v) || !named_boat(v, calls, wanted, &next))
        return false;
    last = *wake_village_boat_shown(v);
    const bool there = v->alongside.active && v->alongside.quay == calls->moored_quay
        && !strcmp(v->alongside.boat.id, next.id);
    if (!there && !moor_beside(v, calls, session, &next))
        return false;
    const WakeMooredBoat to = v->alongside;
    const Boat seat = { .position = to.position, .heading = to.heading };
    const BoatHandling handling = boat_cargo_handling(&next);
    if (!boat_handling_clear(&seat, &session->world, &handling, boat_session_time(session)))
        return false;
    const BoatVisitorQuay *q = &calls->quays[calls->moored_quay];
    v->alongside = (WakeMooredBoat) { .active = true,
        .boat = last,
        .quay = calls->moored_quay,
        .position = calls->moor_pos,
        .heading = calls->moor_heading };
    v->transfer = (WakeBoatTransfer) { .active = true,
        .from_hull = wake_village_boat_hull(v, &last),
        .to_hull = wake_village_boat_hull(v, &next),
        .duration = WAKE_TRANSFER_SECONDS,
        .from = calls->moor_pos,
        .to = to.position,
        .quay_wall = q->wall,
        .quay_outward = q->outward,
        .quay_deck_y = q->deck_y,
        .quay_half_length = q->half_length };
    v->lent = entry;
    if (entry)
        v->boat = next;
    v->handling = entry ? boat_cargo_handling(&v->boat) : v->own;
    v->handling.moor_seated = true; // Until the crew has settled in.
    boat_calls_reseat(calls, to.position, to.heading);
    boat_calls_sync_handling(calls, &v->handling);
    return true;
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
        if (b->motion_state == BOAT_WATERBORNE && step_over(v, calls, session, entry, wanted))
            return true;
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
        v->alongside = (WakeMooredBoat) { 0 };
        v->transfer = (WakeBoatTransfer) { 0 };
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
    v->transfer = (WakeBoatTransfer) { 0 };
    return true;
}

void wake_village_boat_offer(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session)
{
    WakeMooredBoat *beside = &v->alongside;
    if (!v->open || !calls->revision) {
        beside->active = false;
        return;
    }
    if (beside->active
        && boat_vec2_dist(session->boat.position, beside->position) > WAKE_MOORED_UNSEEN)
        beside->active = false;
    const BoatCargoWorkboat *mine = wake_village_boat_shown(v);
    if (!mine || !boat_calls_moored(calls) || v->transfer.active)
        return;
    if (beside->active && beside->quay == calls->moored_quay
        && boat_convoy_gap(calls->moor_pos, calls->moor_heading, mine->visual.length,
               mine->visual.beam, beside->position, beside->heading, beside->boat.visual.length,
               beside->boat.visual.beam)
            < 0) {
        // Back at the quay, where the berth is taken by the boat they left.
        const BoatHandling other = boat_cargo_handling(&beside->boat);
        BoatVec2 seat;
        if (boat_quay_beside_pose(&calls->quays[calls->moored_quay], &session->world,
                calls->cast.cast, &v->handling, &other, beside->position, calls->moor_heading,
                boat_session_time(session), &seat))
            boat_calls_reseat(calls, seat, calls->moor_heading);
        else
            beside->active = false;
    }
    const BoatPluginQuay *talk = calls->open ? boat_calls_quay(calls) : NULL;
    const char *offered = NULL;
    for (unsigned i = 0; talk && i < talk->row_count; ++i)
        if (talk->rows[i].boat[0] && (!offered || i == calls->selected))
            offered = talk->rows[i].boat;
    // Moving between other answers does not move the boat that is there.
    const bool chosen = offered && calls->selected < talk->row_count
        && offered == talk->rows[calls->selected].boat;
    BoatCargoWorkboat boat;
    if (!offered || !named_boat(v, calls, offered, &boat) || !strcmp(boat.id, mine->id))
        return;
    if (beside->active && beside->quay == calls->moored_quay
        && (!chosen || !strcmp(beside->boat.id, boat.id)))
        return;
    if (v->no_room_quay == calls->moored_quay + 1 && !strcmp(v->no_room, boat.id))
        return; // Tried before.
    if (!moor_beside(v, calls, session, &boat)) {
        v->no_room_quay = calls->moored_quay + 1;
        snprintf(v->no_room, sizeof(v->no_room), "%s", boat.id);
    }
}

const WakeMooredBoat *wake_village_boat_alongside(const WakeVillageBoat *v)
{
    return v && v->open && v->alongside.active ? &v->alongside : NULL;
}

bool wake_village_boat_alongside_is_fishing(const WakeVillageBoat *v)
{
    const WakeMooredBoat *beside = wake_village_boat_alongside(v);
    return beside && wake_village_boat_hull(v, &beside->boat) == WAKE_TRANSFER_HULL_FISHING;
}

void wake_village_boat_step_transfer(WakeVillageBoat *v, double dt, bool moored)
{
    if (!v || !v->transfer.active)
        return;
    if (dt > 0)
        v->transfer.elapsed += (float)dt;
    if (!moored || v->transfer.elapsed >= v->transfer.duration)
        v->transfer.active = v->handling.moor_seated = false;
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

BoatVec2 wake_village_boat_transfer_view(const WakeVillageBoat *v, float *left)
{
    const float p = wake_village_boat_transfer_progress(v);
    const float gone = p * p * (3 - 2 * p);
    *left = 1 - gone;
    return boat_vec2_lerp(v->transfer.from, v->transfer.to, gone);
}

const BoatCargoWorkboat *wake_village_boat_shown(const WakeVillageBoat *v)
{
    if (wake_village_boat_is_dinghy(v))
        return &v->dinghy;
    return v->open && v->lent ? &v->boat : NULL;
}

// What a planing hull makes at full throttle on calm water, in m/s. See add_hull_resistance().
static float top_speed(const BoatHandling *h)
{
    const float linear = h->drag_linear > 0 ? h->drag_linear : .22f;
    const float quadratic = h->drag_quadratic > 0 ? h->drag_quadratic : .025f;
    const float thrust = h->displacement ? h->thrust : h->thrust / .62f;
    return (sqrtf(linear * linear + 4 * quadratic * thrust) - linear) / (2 * quadratic);
}

BoatCamera wake_village_boat_camera(const WakeVillageBoat *v, BoatCamera own)
{
    if (wake_village_boat_is_dinghy(v))
        return BOAT_CAMERA_DINGHY;
    if (!v->open || !v->lent)
        return own;
    // Only the hull's length moves the eye back. Speed widens the view instead, so that the water
    // goes by faster in a faster boat.
    const float length = v->boat.visual.length, top = top_speed(&v->boat.handling);
    return (BoatCamera) { .distance = 2 + .95f * length,
        .height = 1.5f + .27f * length,
        .close = true,
        .lens = boat_clamp(top - 4, 7, 18),
        .lens_speed = fmaxf(.95f * top, 8) };
}
