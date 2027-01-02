#include "session/boat_calls.h"

#include "core/boat_clock.h"
#include "core/boat_math.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { TICKS = 120, CADENCE = 12 }; // The objective's clock (docs/PLUGIN_API.md).

// Whether the place called NAME is there, near (X, Z): the index, or -1.
static int home_at(const BoatCalls *calls, const char *name, float x, float z)
{
    for (unsigned i = 0; i < calls->place_count; ++i)
        if (!strcmp(calls->places[i].name, name)
            && hypotf(x - calls->circles[i].position.x, z - calls->circles[i].position.y)
                < BOAT_CAST_REACH)
            return (int)i;
    return -1;
}

// The place where RESIDENT lives, the nearest within reach of it, or -1.
static int home_of(const BoatCalls *calls, const BoatArchipelagoResident *resident)
{
    float least = 350;
    int home = -1;
    for (unsigned i = 0; i < calls->place_count; ++i) {
        const BoatVec2 p = calls->circles[i].position;
        const float away = hypotf(resident->start.x - p.x, resident->start.z - p.y);
        if (away < least) {
            least = away;
            home = (int)i;
        }
    }
    return home;
}

static void sync_clock_hour(BoatCalls *calls)
{
    if (!calls || !calls->world_tick_set)
        return;
    calls->objective.clock_hour_set = true;
    if (calls->objective.hour.held) {
        double h = fmod((double)calls->objective.hour.hour, 24.0);
        if (h < 0)
            h += 24.0;
        calls->objective.clock_hour = (unsigned)floor(h) % 24u;
    } else {
        calls->objective.clock_hour = boat_local_tick(calls->world_tick) / BOAT_HOUR_TICKS;
    }
}

static bool step(BoatCalls *calls, BoatPluginTransition transition, BoatPluginDiagnostic *d)
{
    int64_t tick = 0;
    calls->objective.story = calls->rescue;
    sync_clock_hour(calls);
    if (transition == BOAT_PLUGIN_OBJECTIVE_UPDATE) {
        tick = (int64_t)(calls->seconds * TICKS) / CADENCE * CADENCE;
        if (tick <= calls->objective.tick)
            tick = (calls->objective.tick / CADENCE + 1) * CADENCE;
        for (unsigned i = 0; i < calls->event_count; ++i)
            calls->events[i].tick = tick;
    }
    return boat_plugin_objective_step_places(&calls->objective, calls->revision->source,
               calls->revision->source_size, transition, tick, calls->events, calls->event_count,
               calls->places, calls->place_count, calls->revision->texts, d)
        == BOAT_PLUGIN_OK;
}

static float outside(const BoatCalls *calls, int place, BoatVec2 position);

static int match_anchor_place(const BoatCalls *calls, BoatVec2 p)
{
    for (unsigned k = 0; k < calls->quay_count; ++k) {
        const BoatVisitorQuay *q = &calls->quays[k];
        if (q->valid && hypotf(p.x - q->wall.x, p.y - q->wall.y) <= 25.0f)
            return q->place;
    }
    for (unsigned i = 0; i < calls->place_count; ++i)
        if (outside(calls, (int)i, p) <= 0)
            return (int)i;
    return -1;
}

bool boat_calls_start(BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, BoatPluginDiagnostic *diagnostic)
{
    *calls = (BoatCalls) { .near = -1,
        .at = -1,
        .anchor_place = -1,
        .ready_quay = -1,
        .moored_quay = -1,
        .greeter_cast = -1,
        .cast_off_quay = -1 };
    BoatPluginDiagnostic local = { 0 };
    if (!diagnostic)
        diagnostic = &local;
    if (!revision || !world || !revision->manifest.places)
        return false;
    for (size_t n = 0; world->places && n < world->place_count; ++n) {
        const BoatArchipelagoPlace *place = &world->places[n];
        if (calls->place_count == BOAT_CALLS_PLACES)
            break;
        if (!place->name || !place->name[0] || strlen(place->name) >= BOAT_PLUGIN_TEXT
            || !(place->radius > 0))
            continue;
        const unsigned at = calls->place_count++;
        calls->circles[at].position = place->position;
        calls->circles[at].radius = place->radius;
        BoatPluginPlace *p = &calls->places[at];
        snprintf(p->name, sizeof(p->name), "%s", place->name);
        p->east = (int64_t)lroundf(-place->position.x);
        p->north = (int64_t)lroundf(place->position.y);
    }
    calls->world = world;
    for (size_t n = 0; world->residents && n < world->resident_count; ++n) {
        const int home = home_of(calls, &world->residents[n]);
        if (home >= 0)
            ++calls->places[home].people;
    }
    // The cast belongs to one world; in another its places are elsewhere, or not there at all.
    const BoatCast *cast = &revision->free.cast;
    calls->cast.cast = cast;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        calls->homes[i] = p->aboard[0] ? -1 : home_at(calls, p->place, p->spot.x, p->spot.z);
    }
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        bool here = true;
        for (unsigned k = 0; k < cast->boats[i].berth_count; ++k) {
            const BoatCastBerth *b = &cast->boats[i].berths[k];
            here = here && home_at(calls, b->place, b->position.x, b->position.y) >= 0;
        }
        if (here)
            calls->cast.here[i / 64] |= UINT64_C(1) << i % 64;
    }
    for (unsigned i = 0; i < cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->flags[i];
        if (home_at(calls, f->place, f->spot.x, f->spot.z) >= 0)
            calls->cast.flags |= 1u << i;
    }
    calls->revision = revision;
    calls->objective = (BoatPluginObjective) { .generation = 1,
        .rng = world->identity.seed_set && world->identity.seed ? world->identity.seed : 12345,
        .places_enabled = true,
        .state_version = revision->manifest.state_version };
    if (!step(calls, BOAT_PLUGIN_OBJECTIVE_INIT, diagnostic)) {
        calls->revision = NULL;
        return false;
    }
    return true;
}

unsigned boat_calls_bind_world(BoatCalls *calls, const BoatWorld *world)
{
    if (!calls || !calls->revision || !calls->world || !world)
        return 0;
    BoatVisitorQuay resolved[BOAT_QUAYS_MAX] = { 0 };
    const unsigned found = boat_quay_resolve(calls->world, world, &calls->cast, resolved);
    calls->quay_count = 0;
    for (unsigned k = 0; k < found; ++k) {
        const int wi = resolved[k].place;
        if (wi < 0 || (size_t)wi >= calls->world->place_count)
            continue;
        const char *name = calls->world->places[wi].name;
        int mapped = -1;
        for (unsigned i = 0; i < calls->place_count; ++i) {
            if (!strcmp(calls->places[i].name, name)) {
                mapped = (int)i;
                break;
            }
        }
        if (mapped < 0)
            continue;
        resolved[k].place = mapped;
        calls->quays[calls->quay_count++] = resolved[k];
    }
    if (calls->anchored && calls->anchor_place < 0)
        calls->anchor_place = match_anchor_place(calls, calls->anchor);
    return calls->quay_count;
}

// FAV2 adds three little-endian binary32 values ahead of the same objective as FAV1.
// FAV3 adds flags (1 byte: bit 0 = anchored, bit 1 = world_tick), three binary32 anchor values
// (12 bytes) and one little-endian uint64 world_tick (8 bytes) ahead of the objective (25 bytes).
static void put_float(unsigned char *out, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    for (unsigned i = 0; i < 4; ++i)
        out[i] = (unsigned char)(bits >> (8 * i));
}

static float get_float(const unsigned char *in)
{
    uint32_t bits = 0;
    for (unsigned i = 0; i < 4; ++i)
        bits |= (uint32_t)in[i] << (8 * i);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static void put_u64(unsigned char *out, uint64_t value)
{
    for (unsigned i = 0; i < 8; ++i)
        out[i] = (unsigned char)(value >> (8 * i));
}

static uint64_t get_u64(const unsigned char *in)
{
    uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i)
        value |= (uint64_t)in[i] << (8 * i);
    return value;
}

size_t boat_calls_encode(const BoatCalls *calls, unsigned char *out, size_t capacity)
{
    const size_t header = calls->world_tick_set ? 25 : calls->anchored ? 16 : 4;
    size_t size = 0;
    if (!calls->revision || capacity < header
        || !boat_plugin_objective_encode(&calls->objective, out + header, capacity - header, &size))
        return 0;
    if (calls->world_tick_set) {
        memcpy(out, "FAV3", 4);
        out[4] = (unsigned char)((calls->anchored ? 1u : 0u) | 2u);
        put_float(out + 5, calls->anchored ? calls->anchor.x : 0.0f);
        put_float(out + 9, calls->anchored ? calls->anchor.y : 0.0f);
        put_float(out + 13, calls->anchored ? calls->heading : 0.0f);
        put_u64(out + 17, calls->world_tick);
    } else {
        memcpy(out, calls->anchored ? "FAV2" : "FAV1", 4);
        if (calls->anchored) {
            put_float(out + 4, calls->anchor.x);
            put_float(out + 8, calls->anchor.y);
            put_float(out + 12, calls->heading);
        }
    }
    return header + size;
}

bool boat_calls_decode(BoatCalls *calls, const unsigned char *bytes, size_t size)
{
    static BoatPluginObjective next; // Large.
    const int64_t most = INT64_C(1) << 50;
    if (!calls->revision || size < 4)
        return false;
    const bool fav3 = !memcmp(bytes, "FAV3", 4);
    const bool fav2 = !memcmp(bytes, "FAV2", 4);
    const bool fav1 = !memcmp(bytes, "FAV1", 4);
    const size_t header = fav3 ? 25 : fav2 ? 16 : 4;
    if ((!fav1 && !fav2 && !fav3) || size <= header || (fav3 && (bytes[4] & ~3u))
        || !boat_plugin_objective_decode(bytes + header, size - header, &next) || !next.initialized
        || !next.places_enabled || next.timers_enabled || next.work_enabled
        || next.music_control_enabled || next.tick < 0 || next.tick > most || next.acknowledged < 0
        || next.acknowledged > most || !next.rng || !next.generation)
        return false;
    const unsigned version = calls->revision->manifest.state_version;
    BoatPluginDiagnostic d = { 0 };
    if (next.state_version != version
        && (next.state_version > version || next.generation == UINT32_MAX
            || boat_plugin_objective_migrate_texts(&next, calls->revision->source,
                   calls->revision->source_size, version, next.generation + 1, false, next.tick,
                   calls->revision->texts, &d)
                != BOAT_PLUGIN_OK))
        return false;
    next.quarantined = false; // An error lasts for the session that had it.
    // A changed shoreline or a damaged pose must never cost a favour.
    calls->anchored = false;
    calls->anchor_place = -1;
    calls->world_tick = 0;
    calls->world_tick_set = false;
    calls->sleep = (BoatPluginSleep) { 0 };
    if (fav2 || (fav3 && (bytes[4] & 1u))) {
        const size_t off = fav3 ? 5 : 4;
        const BoatVec2 p = { get_float(bytes + off), get_float(bytes + off + 4) };
        const float heading = get_float(bytes + off + 8);
        // Keep the initial local snapshot within the protocol angle limit.
        if (isfinite(p.x) && isfinite(p.y) && fabsf(heading) <= 1e6f) {
            const int place = match_anchor_place(calls, p);
            if (place >= 0) {
                calls->anchored = true;
                calls->anchor = p;
                calls->heading = heading;
                calls->anchor_place = place;
            }
        }
    }
    if (fav3 && (bytes[4] & 2u)) {
        const uint64_t wt = get_u64(bytes + 17);
        if (wt <= (uint64_t)most) {
            calls->world_tick = wt;
            calls->world_tick_set = true;
        }
    }
    calls->objective = next;
    sync_clock_hour(calls);
    calls->sequence = next.acknowledged;
    calls->seconds = (double)next.tick / TICKS;
    return true;
}

static bool brought_out(const BoatPluginObjective *o, const char *id)
{
    for (unsigned k = 0; k < o->thing_count; ++k)
        if (!strcmp(o->things[k], id))
            return true;
    return false;
}

// Whether this world has the boat ID. One that the player is lent goes anywhere.
static bool afloat(const BoatCalls *calls, const char *id)
{
    const BoatCast *cast = calls->cast.cast;
    for (unsigned i = 0; i < cast->boat_count; ++i)
        if (!strcmp(cast->boats[i].id, id))
            return boat_cast_floats(&calls->cast, i);
    return true;
}

static void send_boats(BoatCalls *calls)
{
    const BoatPluginObjective *o = &calls->objective;
    const BoatCast *cast = calls->cast.cast;
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        BoatCastOrder order = { .errand = b->hidden ? BOAT_CAST_AWAY
                : b->sails                          ? BOAT_CAST_SAILS
                                                    : BOAT_CAST_LIES };
        for (unsigned k = 0; k < o->boat_count; ++k)
            if (!strcmp(o->boats[k].id, cast->boats[i].id))
                order = o->boats[k].order;
        calls->cast.orders[i] = order;
    }
}

// Bring IN up to date for somebody at SPOT, or aboard the boat ABOARD, who go ashore at its first
// berth. True when it changes.
static bool keep_hour(const BoatCalls *calls, BoatCastHours hours, const BoatCastSpot *spot,
    const char *aboard, const BoatVec2 *player, uint64_t *in, unsigned i)
{
    enum { UNSEEN = 260 }; // Metres.
    const uint64_t bit = UINT64_C(1) << i % 64;
    const bool was_in = in[i / 64] & bit;
    if (was_in != boat_cast_out_at(hours, calls->objective.clock_hour))
        return false;
    BoatVec2 at = { spot->x, spot->z };
    const BoatCast *cast = calls->cast.cast;
    for (unsigned k = 0; aboard[0] && k < cast->boat_count; ++k)
        if (!strcmp(cast->boats[k].id, aboard))
            at = cast->boats[k].berths[0].position;
    if (player && boat_vec2_dist(*player, at) < UNSEEN)
        return false;
    in[i / 64] ^= bit;
    return true;
}

static bool keep_hours(BoatCalls *calls, const BoatVec2 *player)
{
    const BoatCast *cast = calls->cast.cast;
    bool changed = false;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if (!boat_cast_always(p->hours))
            changed |= keep_hour(calls, p->hours, &p->spot, p->aboard, player, calls->people_in, i);
    }
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        if (!boat_cast_always(t->hours))
            changed |= keep_hour(calls, t->hours, &t->spot, t->aboard, player, calls->things_in, i);
    }
    return changed;
}

static void show_cast(BoatCalls *calls)
{
    const BoatPluginObjective *o = &calls->objective;
    const BoatCast *cast = calls->cast.cast;
    memset(calls->cast.people, 0, sizeof(calls->cast.people));
    memset(calls->cast.things, 0, sizeof(calls->cast.things));
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if ((p->aboard[0] ? afloat(calls, p->aboard) : calls->homes[i] >= 0)
            && (!p->hidden || brought_out(o, p->id)) && !(calls->people_in[i / 64] >> i % 64 & 1))
            calls->cast.people[i / 64] |= UINT64_C(1) << i % 64;
    }
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        if ((!t->hidden || brought_out(o, t->id)) && !(calls->things_in[i / 64] >> i % 64 & 1)
            && (t->aboard[0] ? afloat(calls, t->aboard)
                             : home_at(calls, t->place, t->spot.x, t->spot.z) >= 0))
            calls->cast.things[i / 64] |= UINT64_C(1) << i % 64;
    }
    send_boats(calls);
}

static void show_standings(BoatCalls *calls)
{
    const BoatPluginObjective *o = &calls->objective;
    for (unsigned i = 0; i < calls->place_count; ++i) {
        BoatPlaceStanding *shown = &calls->standings[i];
        *shown = (BoatPlaceStanding) { .name = calls->places[i].name,
            .position = calls->circles[i].position };
        for (unsigned k = 0; k < o->standing_count; ++k)
            if (!strcmp(o->standings[k].place, shown->name)) {
                shown->regard = o->standings[k].regard;
                shown->radio = o->standings[k].radio[0] ? o->standings[k].radio : NULL;
                shown->goal = o->standings[k].goal;
            }
    }
}

BoatStandings boat_calls_standings(const BoatCalls *calls)
{
    return calls->revision ? (BoatStandings) { calls->standings, calls->place_count }
                           : (BoatStandings) { 0 };
}

BoatCastView boat_calls_cast(const BoatCalls *calls)
{
    if (!calls->revision)
        return (BoatCastView) { 0 };
    BoatCastView view = calls->cast;
    const BoatSceneWorkBoat *boat = boat_calls_boat(calls);
    view.sails = boat ? boat->id : NULL;
    return view;
}

BoatHourWish boat_calls_hour(const BoatCalls *calls)
{
    return calls->revision ? calls->objective.hour : (BoatHourWish) { 0 };
}

void boat_calls_set_world_tick(BoatCalls *calls, uint64_t tick, bool mark_changed)
{
    if (!calls)
        return;
    calls->world_tick = tick;
    calls->world_tick_set = true;
    sync_clock_hour(calls);
    if (mark_changed)
        ++calls->changes;
}

bool boat_calls_take_sleep(BoatCalls *calls, BoatPluginSleep *out)
{
    if (!calls || !calls->sleep.requested)
        return false;
    if (calls->objective.hour.held) {
        calls->sleep = (BoatPluginSleep) { 0 };
        return false;
    }
    if (out)
        *out = calls->sleep;
    calls->sleep = (BoatPluginSleep) { 0 };
    return true;
}

bool boat_calls_advance_morning(
    BoatCalls *calls, uint64_t current_tick, float target_hour, uint64_t *next_tick)
{
    if (next_tick)
        *next_tick = current_tick;
    if (!calls || boat_calls_hour(calls).held)
        return false;
    const uint64_t woke = boat_next_hour_tick(current_tick, target_hour);
    boat_calls_set_world_tick(calls, woke, true);
    calls->hours_kept = false; // Nobody saw them go to bed.
    if (next_tick)
        *next_tick = woke;
    return true;
}

static void add_event(BoatCalls *calls, const char *kind, const char *id)
{
    BoatPluginEvent *event = &calls->events[calls->event_count++];
    *event = (BoatPluginEvent) { .sequence = ++calls->sequence };
    snprintf(event->kind, sizeof(event->kind), "%s", kind);
    snprintf(event->id, sizeof(event->id), "%s", id);
}

static void tell(BoatCalls *calls)
{
    BoatPluginDiagnostic d = { 0 };
    if (!step(calls, BOAT_PLUGIN_OBJECTIVE_UPDATE, &d)) {
        fprintf(stderr, "Package %s stopped: %s\n", calls->revision->manifest.id, d.message);
        calls->revision = NULL;
        calls->open = false;
    } else
        ++calls->changes;
    calls->event_count = 0;
    show_standings(calls);
    show_cast(calls);
    if (calls->revision && calls->objective.radio[0])
        memcpy(calls->radio, calls->objective.radio, sizeof(calls->radio));
    if (calls->revision && calls->objective.sleep.requested) {
        if (!calls->objective.hour.held) {
            calls->sleep = calls->objective.sleep;
            calls->open = false;
        }
        calls->objective.sleep = (BoatPluginSleep) { 0 };
    }
}

static void dispatch(BoatCalls *calls, const char *kind, const char *id)
{
    add_event(calls, kind, id);
    tell(calls);
}

bool boat_calls_meet(BoatCalls *calls, const Boat *player, const BoatCastAfloat *afloat)
{
    if (!calls->revision || !afloat || calls->moor != BOAT_MOOR_FREE || calls->at >= 0
        || player->motion_state == BOAT_CAPSIZED)
        return false;
    const BoatCast *cast = calls->cast.cast;
    for (unsigned k = 0; k < calls->objective.boat_count; ++k) {
        BoatPluginBoat *order = &calls->objective.boats[k];
        if (!order->near)
            continue;
        for (unsigned i = 0; i < cast->boat_count; ++i) {
            if (!afloat[i].shown || strcmp(cast->boats[i].id, order->id))
                continue;
            if (boat_vec2_dist(player->position, afloat[i].position) <= (float)order->near) {
                order->near = 0;
                dispatch(calls, "boat.near", cast->boats[i].id);
                return true; // A callback can change the entire cast's orders.
            }
        }
    }
    return false;
}

void boat_calls_rocked(BoatCalls *calls, const BoatRockedNews *news, unsigned count)
{
    if (!calls->revision || !count)
        return;
    for (unsigned i = 0; i < count && calls->event_count < BOAT_PLUGIN_EVENTS; ++i)
        add_event(calls, news[i].rocked ? "wake.rocked" : "wake.spared", news[i].id);
    char before[BOAT_PLUGIN_RADIO_TEXT]; // What the story had to say this very moment goes first.
    memcpy(before, calls->radio, sizeof(before));
    tell(calls);
    if (before[0])
        memcpy(calls->radio, before, sizeof(before));
}

bool boat_calls_radio(BoatCalls *calls, char out[BOAT_PLUGIN_RADIO_TEXT])
{
    if (!calls->radio[0])
        return false;
    memcpy(out, calls->radio, sizeof(calls->radio));
    calls->radio[0] = 0;
    return true;
}

void boat_calls_begin(BoatCalls *calls)
{
    if (!calls->revision)
        return;
    const unsigned changes = calls->changes;
    dispatch(calls, "world.opened", "world");
    calls->changes = changes; // Nothing to keep.
}

const BoatSceneWorkBoat *boat_calls_boat(const BoatCalls *calls)
{
    const char *wanted = calls->objective.boat;
    for (unsigned i = 0; calls->revision && wanted[0] && i < calls->revision->free.boat_count; ++i)
        if (!strcmp(calls->revision->free.boats[i].id, wanted))
            return &calls->revision->free.boats[i];
    return NULL;
}

void boat_calls_refuse_boat(BoatCalls *calls, const char *id)
{
    if (!calls->revision)
        return;
    calls->radio[0] = 0; // A refused swap must not play the new boat's radio remark.
    char wanted[BOAT_PLUGIN_TEXT];
    snprintf(wanted, sizeof(wanted), "%s",
        calls->objective.boat[0] ? calls->objective.boat : BOAT_PLUGIN_OWN_BOAT);
    memset(calls->objective.boat, 0, sizeof(calls->objective.boat));
    snprintf(calls->objective.boat, sizeof(calls->objective.boat), "%s", id ? id : "");
    dispatch(calls, "boat.refused", wanted);
}

static float beside(BoatVec2 p, BoatVec3 a, BoatVec3 b)
{
    const float x = b.x - a.x, y = b.z - a.z, length = x * x + y * y;
    const float along
        = length > 0 ? fmaxf(0, fminf(1, ((p.x - a.x) * x + (p.y - a.z) * y) / length)) : 0;
    return hypotf(p.x - a.x - along * x, p.y - a.z - along * y);
}

// Metres outside PLACE: of its circle, or of the quays and lanes where its people walk, since a
// village is longer than its circle.
static float outside(const BoatCalls *calls, int place, BoatVec2 position)
{
    const BoatVec2 p = calls->circles[place].position;
    const BoatGeneratedWorld *world = calls->world;
    const float centre = hypotf(position.x - p.x, position.y - p.y);
    float least = centre - calls->circles[place].radius;
    if (least <= 0 || centre > 1000)
        return least;
    for (unsigned i = 0; i < calls->cast.cast->person_count; ++i) {
        const BoatCastSpot *spot = &calls->cast.cast->people[i].spot;
        if (calls->homes[i] == place)
            least = fminf(
                least, hypotf(position.x - spot->x, position.y - spot->z) - BOAT_CALLS_QUAY);
    }
    for (size_t n = 0; world->residents && n < world->resident_count; ++n) {
        const BoatArchipelagoResident *r = &world->residents[n];
        if (home_of(calls, r) != place)
            continue;
        if (!r->point_count)
            least = fminf(least, beside(position, r->start, r->end) - BOAT_CALLS_QUAY);
        for (unsigned i = 1; i < r->point_count; ++i)
            least
                = fminf(least, beside(position, r->points[i - 1], r->points[i]) - BOAT_CALLS_QUAY);
    }
    return least;
}

const BoatPluginHud *boat_calls_aboard(const BoatCalls *calls)
{
    for (unsigned i = 0; calls->revision && i < calls->objective.hud_count; ++i)
        if (!strcmp(calls->objective.hud[i].id, BOAT_CALLS_ABOARD))
            return &calls->objective.hud[i];
    return NULL;
}

bool boat_calls_moored(const BoatCalls *calls)
{
    return calls && (calls->moor == BOAT_MOOR_GREETING || calls->moor == BOAT_MOOR_TIED)
        && calls->moored_quay >= 0 && (unsigned)calls->moored_quay < calls->quay_count;
}

void boat_calls_sync_handling(const BoatCalls *calls, BoatHandling *handling)
{
    if (!handling)
        return;
    if (boat_calls_moored(calls)) {
        handling->moored = true;
        handling->moor_position = calls->moor_pos;
        handling->moor_heading = calls->moor_heading;
    } else {
        handling->moored = false;
    }
}

void boat_calls_reseat(BoatCalls *calls, BoatVec2 position, float heading)
{
    if (!calls || !boat_calls_moored(calls))
        return;
    // The swap succeeded. Clear the panel before Pip speaks and keep the reply for E.
    calls->open = false;
    calls->moor_pos = position;
    calls->moor_heading = heading;
    if (calls->rescue) {
        calls->anchor = position;
        calls->heading = heading;
        calls->anchor_place = calls->quays[calls->moored_quay].place;
        calls->anchored = true;
        ++calls->changes;
    }
}

void boat_calls_note_throttle(BoatCalls *calls)
{
    if (calls && boat_calls_moored(calls))
        calls->throttle_hint = 2.0;
}

const char *boat_calls_moor_place(const BoatCalls *calls)
{
    if (!calls || !calls->revision)
        return NULL;
    if (boat_calls_moored(calls)) {
        const int place = calls->quays[calls->moored_quay].place;
        return place >= 0 && (unsigned)place < calls->place_count ? calls->places[place].name
                                                                  : NULL;
    }
    if (calls->moor == BOAT_MOOR_READY && calls->ready_quay >= 0
        && (unsigned)calls->ready_quay < calls->quay_count) {
        const int place = calls->quays[calls->ready_quay].place;
        return place >= 0 && (unsigned)place < calls->place_count ? calls->places[place].name
                                                                  : NULL;
    }
    return NULL;
}

BoatMooringView boat_calls_mooring_view(
    const BoatCalls *calls, float hull_length, float hull_beam, float hull_freeboard)
{
    if (!calls || !calls->quay_count)
        return (BoatMooringView) { 0 };
    const bool moored = boat_calls_moored(calls);
    const BoatVisitorQuay *q = moored ? &calls->quays[calls->moored_quay] : NULL;
    const bool greeter = moored && !calls->returned;
    float progress = 1.0f;
    if (calls->moor == BOAT_MOOR_GREETING && calls->greet_duration > 0)
        progress = boat_clamp((float)(calls->greet_elapsed / calls->greet_duration), 0.0f, 1.0f);
    int gcast = -1;
    if (greeter && calls->greeter_cast >= 0
        && boat_cast_here(&calls->cast, (unsigned)calls->greeter_cast))
        gcast = calls->greeter_cast;
    return (BoatMooringView) { .quays = calls->quays,
        .quay_count = calls->quay_count,
        .moored = moored,
        .moored_quay = moored ? calls->moored_quay : -1,
        .pin_position = calls->moor_pos,
        .pin_heading = calls->moor_heading,
        .hull_length = hull_length > 0 ? hull_length : 3.6f,
        .hull_beam = hull_beam > 0 ? hull_beam : 1.5f,
        .hull_freeboard = hull_freeboard > 0 ? hull_freeboard : 0.42f,
        .greeter_active = greeter,
        .greeter_progress = progress,
        .greeter_cast_index = gcast,
        .greeter_coat = q ? q->greeter_coat : (BoatColor) { 58, 92, 124, 255 } };
}

static bool clear_landing(
    const Boat *boat, const BoatWorld *world, const BoatHandling *handling, double time)
{
    return boat_map_water(&world->resources->map, boat->position, 2.5f)
        && boat_handling_clear(boat, world, handling, time);
}

void boat_calls_land(BoatCalls *calls, const Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, double time)
{
    if (!calls->rescue || boat->motion_state != BOAT_WATERBORNE)
        return;
    if (boat_calls_moored(calls)) {
        calls->anchor = calls->moor_pos;
        calls->heading = calls->moor_heading;
        calls->anchor_place = calls->quays[calls->moored_quay].place;
        calls->anchored = true;
        ++calls->changes;
        return;
    }
    if (calls->at < 0 || !clear_landing(boat, world, handling, time))
        return;
    calls->anchor = boat->position;
    calls->heading = boat->heading;
    calls->anchor_place = calls->at;
    calls->anchored = true;
    ++calls->changes;
}

void boat_calls_return(
    BoatCalls *calls, Boat *boat, const BoatWorld *world, const BoatHandling *handling, double time)
{
    if (!calls->rescue)
        return;
    if (calls->revision && calls->at >= 0)
        dispatch(calls, "place.left", calls->places[calls->at].name);
    calls->wreck = calls->still = calls->air = calls->flown = calls->leap = calls->down = 0;
    calls->call_again = false;
    calls->near = calls->at = -1;
    calls->open = calls->returned = false;
    calls->moor = BOAT_MOOR_FREE;
    calls->ready_quay = calls->moored_quay = -1;
    calls->greeter_cast = -1;
    calls->cast_off_cooldown = 0;
    calls->cast_off_quay = -1;
    calls->throttle_hint = 0;
    if (!calls->anchored)
        return;
    // Prefer seating the boat safely moored at the last visited village's visitor quay.
    const int place
        = calls->anchor_place >= 0 ? calls->anchor_place : match_anchor_place(calls, calls->anchor);
    const BoatVisitorQuay *q
        = place >= 0 ? boat_quay_for_place(calls->quays, calls->quay_count, place) : NULL;
    if (q && world) {
        BoatVec2 pos = { 0 };
        float hdg = q->heading;
        if (boat_quay_berth_pose(q, world, handling, calls->heading, time, &pos, &hdg)) {
            boat->position = pos;
            boat->heading = hdg;
            boat->velocity = (BoatVec2) { 0 };
            boat->yaw_velocity = 0;
            boat->throttle = boat->engine_response = 0;
            boat->motion_state = BOAT_WATERBORNE;
            calls->moor = BOAT_MOOR_TIED;
            calls->moored_quay = (int)(q - calls->quays);
            calls->moor_pos = pos;
            calls->moor_heading = hdg;
            calls->anchor = pos;
            calls->heading = hdg;
            calls->anchor_place = place;
            calls->returned = true;
            return;
        }
    }
    Boat candidate = *boat;
    candidate.position = calls->anchor;
    candidate.heading = calls->heading;
    if (clear_landing(&candidate, world, handling, time)) {
        *boat = candidate;
        calls->returned = true;
    }
}

// What the boat does to a parcel. Without one nobody asks. A leap is told once she lies the right
// way up again: a wreck is no leap, and where there is rescue it costs nothing.
static void handle(BoatCalls *calls, BoatMotionState motion, double speed, double seconds)
{
    const bool capsized = motion == BOAT_CAPSIZED, over = capsized && !calls->capsized;
    calls->capsized = capsized;
    if (capsized)
        calls->air = calls->flown = calls->leap = calls->down = 0;
    else if (motion == BOAT_AIRBORNE) {
        calls->air += seconds;
        calls->flown += speed * seconds;
    } else {
        if (calls->air >= BOAT_CALLS_LEAP)
            calls->leap = fmax(calls->leap, fmax(1, calls->flown));
        calls->air = calls->flown = 0;
    }
    if (calls->leap > 0)
        calls->down += seconds;
    const bool leapt = calls->down >= BOAT_CALLS_SETTLE;
    const double leap = calls->leap;
    if (leapt)
        calls->leap = calls->down = 0;
    if (!boat_calls_aboard(calls))
        return;
    if (over && !calls->rescue)
        dispatch(calls, "boat.capsized", BOAT_CALLS_ABOARD);
    else if (leapt) {
        add_event(calls, "boat.leapt", BOAT_CALLS_ABOARD);
        calls->events[calls->event_count - 1].metres = (int64_t)llround(leap);
        tell(calls);
    }
}

static void cast_off(BoatCalls *calls)
{
    const int previous_quay = calls->moored_quay;
    calls->moor = BOAT_MOOR_FREE;
    calls->moored_quay = -1;
    calls->ready_quay = -1;
    calls->greeter_cast = -1;
    calls->open = false;
    calls->returned = false;
    calls->call_again = false;
    calls->throttle_hint = 0;
    calls->cast_off_cooldown = 2.5;
    calls->cast_off_quay = previous_quay;
    if (calls->revision && calls->at >= 0) {
        const char *left = calls->places[calls->at].name;
        calls->at = -1;
        dispatch(calls, "place.left", left);
    }
}

static void begin_mooring(BoatCalls *calls)
{
    const BoatVisitorQuay *q = &calls->quays[calls->ready_quay];
    calls->moor = BOAT_MOOR_GREETING;
    calls->moored_quay = calls->ready_quay;
    calls->moor_pos = calls->ready_pos;
    calls->moor_heading = calls->ready_heading;
    calls->greet_elapsed = 0;
    const float walk
        = hypotf(q->greet_stand.x - q->greet_start.x, q->greet_stand.z - q->greet_start.z);
    calls->greet_duration = boat_clamp(0.8f + walk * 0.12f, 0.9f, 1.8f);
    calls->greeter_cast
        = q->greeter_cast >= 0 && boat_cast_here(&calls->cast, (unsigned)q->greeter_cast)
        ? q->greeter_cast
        : -1;
    calls->returned = false;
    calls->call_again = false;
    calls->throttle_hint = 0;
    calls->cast_off_cooldown = 0;
    calls->cast_off_quay = -1;
    calls->still = 0;
    calls->near = -1;
}

static void finish_greeting(BoatCalls *calls, const BoatExplored *explored)
{
    const BoatVisitorQuay *q = &calls->quays[calls->moored_quay];
    for (unsigned i = 0; i < calls->place_count; ++i)
        calls->places[i].seen
            = !explored || boat_explored_seen(explored, calls->circles[i].position);
    calls->moor = BOAT_MOOR_TIED;
    calls->at = q->place;
    calls->selected = 0;
    calls->returned = false;
    dispatch(calls, "place.called", calls->places[q->place].name);
    calls->open = boat_calls_quay(calls) != NULL;
}

static void update_legacy(BoatCalls *calls, BoatVec2 position, float speed, BoatMotionState motion,
    const BoatExplored *explored, double seconds, bool skip_quayed)
{
    const bool again = calls->call_again;
    calls->call_again = false;
    if (calls->rescue) {
        if (motion != BOAT_WATERBORNE) {
            calls->still = 0;
            return;
        }
        // Returning is not a new visit. Sail away or press E to call again.
        if (calls->returned && !again && speed <= BOAT_CALLS_STILL
            && hypotf(position.x - calls->anchor.x, position.y - calls->anchor.y) < 5)
            return;
        calls->returned = false;
    }
    if (calls->at >= 0) {
        if (outside(calls, calls->at, position) <= BOAT_CALLS_AWAY)
            return;
        const char *left = calls->places[calls->at].name;
        calls->at = -1;
        calls->open = false;
        dispatch(calls, "place.left", left);
        return;
    }
    int near = -1;
    float least = 0;
    for (unsigned i = 0; i < calls->place_count; ++i) {
        if (skip_quayed && boat_quay_for_place(calls->quays, calls->quay_count, (int)i))
            continue;
        const float away = outside(calls, (int)i, position);
        if (away <= least) {
            least = away;
            near = (int)i;
        }
    }
    calls->still = near >= 0 && near == calls->near && speed <= BOAT_CALLS_STILL
        ? calls->still + seconds
        : 0;
    calls->near = near;
    if (near < 0 || (!again && calls->still < BOAT_CALLS_SECONDS))
        return;
    for (unsigned i = 0; i < calls->place_count; ++i)
        calls->places[i].seen
            = !explored || boat_explored_seen(explored, calls->circles[i].position);
    calls->at = near;
    calls->still = 0;
    calls->selected = 0;
    dispatch(calls, "place.called", calls->places[near].name);
    calls->open = (again || calls->eager) && boat_calls_quay(calls);
}

// Those with hours go out and in, seen from where the player is.
static void come_and_go(BoatCalls *calls, BoatVec2 player)
{
    if (!calls->objective.clock_hour_set)
        return;
    const bool changed = keep_hours(calls, calls->hours_kept ? &player : NULL);
    calls->hours_kept = true;
    if (changed)
        show_cast(calls);
}

void boat_calls_update(BoatCalls *calls, BoatVec2 position, float speed, BoatMotionState motion,
    const BoatExplored *explored, double seconds)
{
    if (!(seconds > 0) || !isfinite(position.x) || !isfinite(position.y))
        return;
    if (calls->rescue)
        calls->wreck = motion == BOAT_CAPSIZED ? calls->wreck + seconds : 0;
    if (!calls->revision)
        return;
    calls->seconds += seconds;
    handle(calls, motion, speed, seconds);
    if (!calls->revision)
        return;
    come_and_go(calls, position);
    update_legacy(calls, position, speed, motion, explored, seconds, false);
}

void boat_calls_update_pose(BoatCalls *calls, const Boat *boat, const BoatHandling *handling,
    const BoatWorld *world, const BoatExplored *explored, double seconds, double world_time)
{
    if (!calls || !boat || !(seconds > 0) || !isfinite(boat->position.x)
        || !isfinite(boat->position.y))
        return;
    if (isfinite(world_time) && world_time >= 0)
        boat_calls_set_world_tick(calls, (uint64_t)llround(world_time * BOAT_TICK_HZ), false);
    if (!calls->quay_count || !world) {
        boat_calls_update(calls, boat->position, hypotf(boat->velocity.x, boat->velocity.y),
            boat->motion_state, explored, seconds);
        return;
    }
    if (calls->rescue)
        calls->wreck = boat->motion_state == BOAT_CAPSIZED ? calls->wreck + seconds : 0;
    if (!calls->revision)
        return;
    calls->seconds += seconds;
    handle(calls, boat->motion_state, boat_vec2_len(boat->velocity), seconds);
    if (!calls->revision)
        return;
    come_and_go(calls, boat->position);
    if (calls->throttle_hint > 0)
        calls->throttle_hint = fmax(0.0, calls->throttle_hint - seconds);
    if (calls->cast_off_cooldown > 0) {
        calls->cast_off_cooldown = fmax(0.0, calls->cast_off_cooldown - seconds);
        if (calls->cast_off_cooldown <= 0)
            calls->cast_off_quay = -1;
    }

    // Moored state: greeting walk or tied up waiting for talk / explicit cast-off.
    if (calls->moor == BOAT_MOOR_GREETING) {
        calls->greet_elapsed += seconds;
        if (calls->greet_elapsed >= calls->greet_duration)
            finish_greeting(calls, explored);
        return;
    }
    if (calls->moor == BOAT_MOOR_TIED) {
        if (calls->call_again) {
            calls->call_again = false;
            finish_greeting(calls, explored);
        }
        return;
    }

    // Free or Ready: check physical visitor quays first.
    int best_q = -1;
    float best_d = 1e9f;
    BoatVec2 best_pos = { 0 };
    float best_hdg = 0;
    for (unsigned k = 0; k < calls->quay_count; ++k) {
        const BoatVisitorQuay *q = &calls->quays[k];
        if (!q->valid)
            continue;
        if (calls->cast_off_cooldown > 0 && (int)k == calls->cast_off_quay)
            continue;
        const float d = hypotf(boat->position.x - q->wall.x, boat->position.y - q->wall.y);
        if (d > 24.0f || d >= best_d)
            continue;
        BoatVec2 pos = { 0 };
        float hdg = 0;
        const bool was_ready = calls->moor == BOAT_MOOR_READY && calls->ready_quay == (int)k;
        if (boat_quay_approach(q, world, boat, handling, world_time, was_ready, &pos, &hdg)) {
            best_d = d;
            best_q = (int)k;
            best_pos = pos;
            best_hdg = hdg;
        }
    }
    if (best_q >= 0) {
        calls->moor = BOAT_MOOR_READY;
        calls->ready_quay = best_q;
        calls->ready_pos = best_pos;
        calls->ready_heading = best_hdg;
        // Close any non-quayed legacy call if we drifted into a visitor quay.
        if (calls->at >= 0) {
            const char *left = calls->places[calls->at].name;
            calls->at = -1;
            calls->open = false;
            dispatch(calls, "place.left", left);
        }
        return;
    }
    calls->moor = BOAT_MOOR_FREE;
    calls->ready_quay = -1;

    // Places without a physical visitor quay (e.g. uninhabited notes, or islands without docks)
    // keep the legacy slow-stop call fallback; places WITH a visitor quay never trigger here.
    update_legacy(calls, boat->position, hypotf(boat->velocity.x, boat->velocity.y),
        boat->motion_state, explored, seconds, true);
}

const BoatPluginQuay *boat_calls_quay(const BoatCalls *calls)
{
    const BoatPluginQuay *quay = &calls->objective.quay;
    return calls->revision && calls->at >= 0 && quay->text[0] ? quay : NULL;
}

bool boat_calls_line(
    const BoatCalls *calls, const char *name, const char *arg, char *out, size_t size)
{
    const BoatPluginTexts *texts = calls->revision ? calls->revision->texts : NULL;
    const char *line = texts ? boat_plugin_texts_line(texts, name, false) : NULL;
    if (!line)
        return false;
    const char *gap = strstr(line, "{1}");
    const int wrote = gap
        ? snprintf(out, size, "%.*s%s%s", (int)(gap - line), line, arg ? arg : "", gap + 3)
        : snprintf(out, size, "%s", line);
    return wrote >= 0 && (size_t)wrote < size;
}

const char *boat_calls_pilot_held(const BoatCalls *calls)
{
    return calls->revision && calls->objective.pilot_held[0] ? calls->objective.pilot_held : NULL;
}

const char *boat_calls_language(const BoatCalls *calls)
{
    const BoatPluginTexts *texts = calls->revision ? calls->revision->texts : NULL;
    return texts ? boat_plugin_texts_language(texts) : "en";
}

const char *boat_calls_place(const BoatCalls *calls)
{
    return calls->revision && calls->at >= 0 ? calls->places[calls->at].name : NULL;
}

// The row called "bye" closes the menu by itself; when physically moored, closing talk leaves the
// boat tied up, and an explicit CAST OFF row (or input.cast_off) unmoors and fires place.left.
bool boat_calls_input(BoatCalls *calls, BoatCallsInput input)
{
    if (!calls || !calls->revision)
        return false;
    if (calls->moor == BOAT_MOOR_READY) {
        if (input.toggle && calls->ready_quay >= 0
            && (unsigned)calls->ready_quay < calls->quay_count) {
            begin_mooring(calls);
            return true;
        }
        return false;
    }
    if (calls->moor == BOAT_MOOR_GREETING) {
        if (input.cast_off) {
            cast_off(calls);
            return true;
        }
        if (input.toggle) {
            calls->greet_elapsed = calls->greet_duration;
            return true;
        }
        return false;
    }
    if (boat_calls_moored(calls)) {
        if (input.cast_off) {
            cast_off(calls);
            return true;
        }
        if (calls->returned) {
            if (input.toggle) {
                calls->call_again = true;
                return true;
            }
            return false;
        }
        const BoatPluginQuay *quay = boat_calls_quay(calls);
        if (!quay) {
            calls->open = false;
            return false;
        }
        if (!calls->open) {
            if (!input.toggle)
                return false;
            calls->open = true;
            calls->selected = 0;
            return true;
        }
        if (input.toggle || input.back) {
            calls->open = false;
            return true;
        }
        // Row indices 0..row_count-1 are Lua's rows; index row_count is the explicit CAST OFF row.
        const unsigned total_rows = quay->row_count + 1;
        calls->selected = (calls->selected + total_rows + (unsigned)input.down - (unsigned)input.up)
            % total_rows;
        if (!input.confirm)
            return true;
        if (calls->selected == quay->row_count) {
            cast_off(calls);
            return true;
        }
        char id[BOAT_PLUGIN_TEXT];
        memcpy(id, quay->rows[calls->selected].id, sizeof(id));
        dispatch(calls, "quay.select", id);
        quay = boat_calls_quay(calls);
        if (!quay || !strcmp(id, "bye"))
            calls->open = false;
        else if (calls->selected >= quay->row_count || strcmp(id, quay->rows[calls->selected].id))
            calls->selected = 0;
        return true;
    }

    // Legacy non-quayed call input.
    if (calls->returned && input.toggle) {
        calls->call_again = true;
        return true;
    }
    const BoatPluginQuay *quay = boat_calls_quay(calls);
    if (!quay) {
        calls->open = false;
        return false;
    }
    if (!calls->open) {
        if (!input.toggle)
            return false;
        calls->open = true;
        calls->selected = 0;
        return true;
    }
    if (input.toggle || input.back) {
        calls->open = false;
        return true;
    }
    if (!quay->row_count)
        return true;
    calls->selected
        = (calls->selected + quay->row_count + (unsigned)input.down - (unsigned)input.up)
        % quay->row_count;
    if (!input.confirm)
        return true;
    char id[BOAT_PLUGIN_TEXT];
    memcpy(id, quay->rows[calls->selected].id, sizeof(id));
    dispatch(calls, "quay.select", id);
    quay = boat_calls_quay(calls);
    if (!quay || !strcmp(id, "bye"))
        calls->open = false;
    else if (calls->selected >= quay->row_count || strcmp(id, quay->rows[calls->selected].id))
        calls->selected = 0;
    return true;
}
