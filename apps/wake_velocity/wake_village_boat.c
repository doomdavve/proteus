#include "wake_velocity/wake_village_boat.h"

#include "core/boat_convoy.h"
#include "core/boat_math.h"

#include <stdio.h>
#include <string.h>

BoatCargoWorkboat wake_village_boat_feel(BoatCargoWorkboat boat, WakeBoatFeel feel)
{
    BoatHandling *h = &boat.handling;
    if (feel == WAKE_FEEL_NORMAL)
        return boat;
    h->response = 2;
    if (feel == WAKE_FEEL_FAST) { // Thrust and drag meet at 1.5 times the speed.
        h->thrust *= 1.5f;
        // A wider turn that keeps her speed: as long for 90 degrees as with SHARP.
        h->max_engine_angle = .58f * (h->max_engine_angle > 0 ? h->max_engine_angle : .55f);
        h->drag_quadratic = (h->drag_quadratic > 0 ? h->drag_quadratic : .025f) / 1.5f;
    }
    return boat;
}

static BoatCargoWorkboat lent_boat(const WakeVillageBoat *v, const BoatSceneWorkBoat *entry)
{
    return wake_village_boat_feel(boat_cargo_workboat_from(entry), v->feel);
}

void wake_village_boat_open(WakeVillageBoat *v, BoatSession *session)
{
    *v = (WakeVillageBoat) { .feel = v->feel, .own = *session->handling, .open = true };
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
        .planing_mode = BOAT_SCENE_PLANING_DISPLACEMENT,
        .hull_color = { 224, 159, 87, 255 } }; // Her planks, for the chart: she is drawn by hand.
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
        v->boat = lent_boat(v, entry);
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

// The boat that ID names. False: unknown.
static bool named_boat(
    const WakeVillageBoat *v, const BoatCalls *calls, const char *id, BoatCargoWorkboat *out)
{
    if (!id[0] || !strcmp(id, BOAT_PLUGIN_OWN_BOAT)) {
        const BoatSceneWorkBoat own = { .model = BOAT_SCENE_WORK_MODEL_SPEEDBOAT };
        *out = v->own.hull == &v->dinghy.hull ? v->dinghy : boat_cargo_workboat_from(&own);
        out->id[0] = 0;
        return true;
    }
    for (unsigned i = 0; i < calls->revision->free.boat_count; ++i)
        if (!strcmp(calls->revision->free.boats[i].id, id)) {
            *out = lent_boat(v, &calls->revision->free.boats[i]);
            return true;
        }
    return false;
}

static WakeLeftBoat *left_boat(WakeVillageBoat *v, const char *id)
{
    for (unsigned i = 0; i < v->left_count; ++i)
        if (!strcmp(v->left[i].boat.id, id))
            return &v->left[i];
    return NULL;
}

static BoatLyingHull lying_hull(const WakeLeftBoat *b)
{
    return (BoatLyingHull) { b->position, b->heading, b->boat.visual.length, b->boat.visual.beam };
}

// The player's boat and the one beside it change places. False when that cannot be.
static bool step_over(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session,
    const BoatSceneWorkBoat *entry, const char *wanted)
{
    WakeLeftBoat *there = left_boat(v, wanted);
    if (!wake_village_boat_shown(v) || !there || !there->lying || there->quay != calls->moored_quay)
        return false;
    const BoatCargoWorkboat next = there->boat, last = *wake_village_boat_shown(v);
    const Boat seat = { .position = there->position, .heading = there->heading };
    const BoatHandling handling = boat_cargo_handling(&next);
    if (!boat_handling_clear(&seat, &session->world, &handling, boat_session_time(session)))
        return false;
    const BoatVisitorQuay *q = &calls->quays[calls->moored_quay];
    *there = (WakeLeftBoat) { .boat = last,
        .place = q->place,
        .quay = calls->moored_quay,
        .tried = true,
        .found = true,
        .lying = true,
        .tied = true,
        .position = calls->moor_pos,
        .heading = calls->moor_heading };
    v->transfer = (WakeBoatTransfer) { .active = true,
        .from_hull = wake_village_boat_hull(v, &last),
        .to_hull = wake_village_boat_hull(v, &next),
        .duration = WAKE_TRANSFER_SECONDS,
        .from = calls->moor_pos,
        .to = seat.position,
        .quay_wall = q->wall,
        .quay_outward = q->outward,
        .quay_deck_y = q->deck_y,
        .quay_half_length = q->half_length };
    snprintf(v->transfer.left, sizeof(v->transfer.left), "%s", last.id);
    v->lent = entry;
    if (entry)
        v->boat = next;
    v->handling = entry ? boat_cargo_handling(&v->boat) : v->own;
    v->handling.moor_seated = true; // Until the crew has settled in.
    boat_calls_reseat(calls, seat.position, seat.heading);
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
        boat = lent_boat(v, entry);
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

static BoatVec2 place_of(const BoatCalls *calls, const WakeLeftBoat *b)
{
    return b->quay >= 0 ? calls->quays[b->quay].wall : calls->circles[b->place].position;
}

// Find B a berth, clear of the player, of the others and, if it can be, of the middle of the quay.
static void find_berth(const WakeVillageBoat *v, WakeLeftBoat *b, const BoatCalls *calls,
    const BoatSession *session, const BoatLyingHull *mine, bool mine_moored)
{
    BoatLyingHull there[BOAT_QUAY_LEFT + 2 + WAKE_LEFT_REFUSED];
    unsigned count = 0;
    const BoatVisitorQuay *quay = b->quay >= 0 ? &calls->quays[b->quay] : NULL;
    if (quay && !(mine_moored && calls->moored_quay == b->quay))
        there[count++] = boat_quay_kept_berth(quay, &v->handling);
    there[count++] = *mine;
    for (unsigned i = 0; i < v->left_count; ++i)
        if (&v->left[i] != b && v->left[i].lying)
            there[count++] = lying_hull(&v->left[i]);
    for (unsigned i = 0; i < b->refused_count; ++i)
        there[count++] = b->refused[i];
    const BoatHandling handling = boat_cargo_handling(&b->boat);
    const double time = boat_session_time(session);
    b->tried = true;
    b->checked = 0;
    b->heading = quay ? there[0].heading : 0;
    b->found = quay ? boat_quay_lying_pose(quay, &session->world, calls->cast.cast, &handling,
                          there, count, false, time, &b->position)
                    : boat_quay_anchored_pose(place_of(calls, b), b->heading, &session->world,
                          calls->cast.cast, &handling, there, count, time, &b->position);
    const BoatVec2 off = quay ? boat_vec2_sub(b->position, quay->wall) : (BoatVec2) { 0 };
    b->tied = b->found && quay && boat_vec2_dot(off, quay->outward) < 8
        && fabsf(boat_vec2_dot(off, quay->tangent)) < 14; // As far as a rope goes.
}

// Look at SAMPLES more of the timetable for the berth that B was found, and let it lie there when
// that was the last, or look for another. True when there is nothing more to do.
static bool check_berth(WakeLeftBoat *b, const BoatSession *session, int samples)
{
    if (!b->found || b->lying)
        return true;
    const BoatHandling handling = boat_cargo_handling(&b->boat);
    if (!boat_quay_timetable_clear(
            &session->world, &handling, b->position, b->heading, &b->checked, samples)) {
        b->found = false;
        b->tried = b->refused_count == WAKE_LEFT_REFUSED;
        if (!b->tried)
            b->refused[b->refused_count++] = lying_hull(b);
        return b->tried;
    }
    b->lying = b->checked > BOAT_QUAY_TIMETABLE;
    return b->lying;
}

static void forget_berth(WakeLeftBoat *b) { b->lying = b->found = b->tried = false; }

// Take over from CALLS which boats lie where.
static void follow_berths(WakeVillageBoat *v, const BoatCalls *calls)
{
    const char *now = v->lent ? v->boat.id : "";
    WakeLeftBoat next[BOAT_QUAY_LEFT];
    unsigned count = 0;
    for (unsigned i = 0; i < calls->objective.berth_count; ++i) {
        const BoatPluginBerth *told = &calls->objective.berths[i];
        WakeLeftBoat b = { .place = -1, .quay = -1 };
        for (unsigned p = 0; p < calls->place_count; ++p)
            if (!strcmp(calls->places[p].name, told->place))
                b.place = (int)p;
        if (b.place < 0 || !named_boat(v, calls, told->id, &b.boat) || !strcmp(b.boat.id, now))
            continue;
        for (unsigned q = 0; q < calls->quay_count; ++q)
            if (calls->quays[q].valid && calls->quays[q].place == b.place)
                b.quay = (int)q;
        const WakeLeftBoat *before = left_boat(v, b.boat.id);
        next[count++] = before && before->place == b.place ? *before : b;
    }
    memcpy(v->left, next, count * sizeof(next[0]));
    v->left_count = count;
}

// FRESH: at once. Otherwise a little a frame.
static void lie(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session, bool fresh)
{
    if (!v->open || !calls->revision) {
        v->left_count = 0;
        return;
    }
    follow_berths(v, calls);
    BoatCargoWorkboat own;
    const BoatCargoWorkboat *shown = wake_village_boat_shown(v);
    if (!shown && named_boat(v, calls, "", &own))
        shown = &own;
    const bool moored = boat_calls_moored(calls);
    BoatLyingHull mine = { moored ? calls->moor_pos : session->boat.position,
        moored ? calls->moor_heading : session->boat.heading, shown->visual.length,
        shown->visual.beam };
    // At a quay where the berth is taken, tie up next to the boat that has it.
    BoatLyingHull there[BOAT_QUAY_LEFT];
    unsigned count = 0;
    bool taken = false;
    for (unsigned i = 0; moored && !v->transfer.active && i < v->left_count; ++i) {
        if (!v->left[i].lying)
            continue;
        there[count] = lying_hull(&v->left[i]);
        if (boat_convoy_gap(mine.position, mine.heading, mine.length, mine.beam,
                there[count].position, there[count].heading, there[count].length, there[count].beam)
            < 0) {
            const BoatLyingHull first = there[0];
            there[0] = there[count];
            there[count] = first;
            taken = true;
        }
        ++count;
    }
    if (taken) {
        there[0].heading = mine.heading; // Along the same line, whichever way she points.
        BoatVec2 seat;
        int second = 0;
        if (boat_quay_lying_pose(&calls->quays[calls->moored_quay], &session->world,
                calls->cast.cast, &v->handling, there, count, true, boat_session_time(session),
                &seat)
            && boat_quay_timetable_clear(
                &session->world, &v->handling, seat, mine.heading, &second, BOAT_QUAY_TIMETABLE)) {
            boat_calls_reseat(calls, seat, mine.heading);
            mine.position = seat;
        } else // No room for one more: they have moved theirs up.
            for (unsigned i = 0; i < v->left_count; ++i)
                if (v->left[i].quay == calls->moored_quay)
                    forget_berth(&v->left[i]);
    }
    for (unsigned i = 0; i < v->left_count; ++i) {
        WakeLeftBoat *b = &v->left[i];
        const float away = boat_vec2_dist(mine.position, place_of(calls, b));
        if (away > WAKE_LEFT_FAR) {
            forget_berth(b);
            b->refused_count = 0;
            continue;
        }
        bool done = true;
        do {
            if (!b->tried && away < WAKE_LEFT_NEAR)
                find_berth(v, b, calls, session, &mine, moored);
            done = check_berth(b, session, fresh ? BOAT_QUAY_TIMETABLE : 30);
        } while (fresh && !done);
        if (!done)
            break; // One after the other, for the next must keep clear of it.
    }
}

void wake_village_boat_lie(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session)
{
    lie(v, calls, session, !v->left_count); // At the start nobody sees them come.
}

void wake_village_boat_lie_by_morning(
    WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session)
{
    lie(v, calls, session, true);
}

const WakeLeftBoat *wake_village_boat_left(const WakeVillageBoat *v, const char *id)
{
    for (unsigned i = 0; v && v->open && i < v->left_count; ++i)
        if (v->left[i].lying && !strcmp(v->left[i].boat.id, id))
            return &v->left[i];
    return NULL;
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

float wake_village_boat_camera_over(
    const WakeVillageBoat *v, BoatVec2 position, float heading, BoatCamera camera)
{
    const float sight = .8f; // Metres above the water, on the boat that is looked at.
    const BoatVec2 ahead = { sinf(heading), -cosf(heading) }, side = { -ahead.y, ahead.x };
    float height = camera.height;
    for (unsigned i = 0; i < v->left_count; ++i) {
        const WakeLeftBoat *b = &v->left[i];
        if (!b->lying)
            continue;
        const BoatModelSpec *hull = &b->boat.visual;
        const BoatVec2 off = boat_vec2_sub(position, b->position);
        const float same = sinf(b->heading) * ahead.x - cosf(b->heading) * ahead.y;
        const float middle = boat_vec2_dot(off, ahead) + hull->cabin_offset * same;
        const float half = .5f * (hull->cabin_height > 0 ? hull->cabin_length : hull->length);
        // Where the line of sight first meets her, and how far she is out of line.
        const float near = middle - half, far = middle + half;
        const float aside = fabsf(boat_vec2_dot(off, side)) - .5f * hull->beam;
        const float top = hull->freeboard + hull->cabin_height + .5f;
        const float over = sight + (top - sight) * camera.distance / fmaxf(near, 2);
        const float in_line = boat_clamp(1.5f - aside, 0, 1)
            * boat_clamp(.5f * (camera.distance + 2 - near), 0, 1) * boat_clamp(far - 1, 0, 1);
        height = fmaxf(height, boat_lerp(camera.height, fminf(over, camera.distance), in_line));
    }
    return height;
}
