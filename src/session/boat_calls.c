#include "session/boat_calls.h"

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

static bool step(BoatCalls *calls, BoatPluginTransition transition, BoatPluginDiagnostic *d)
{
    int64_t tick = 0;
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

bool boat_calls_start(BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, BoatPluginDiagnostic *diagnostic)
{
    *calls = (BoatCalls) { .near = -1, .at = -1 };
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
            calls->cast.here |= 1u << i;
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

static float outside(const BoatCalls *calls, int place, BoatVec2 position);

// FAV2 adds three little-endian binary32 values ahead of the same objective as FAV1.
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

size_t boat_calls_encode(const BoatCalls *calls, unsigned char *out, size_t capacity)
{
    const size_t header = calls->anchored ? 16 : 4;
    size_t size = 0;
    if (!calls->revision || capacity < header
        || !boat_plugin_objective_encode(&calls->objective, out + header, capacity - header, &size))
        return 0;
    memcpy(out, calls->anchored ? "FAV2" : "FAV1", 4);
    if (calls->anchored) {
        put_float(out + 4, calls->anchor.x);
        put_float(out + 8, calls->anchor.y);
        put_float(out + 12, calls->heading);
    }
    return header + size;
}

bool boat_calls_decode(BoatCalls *calls, const unsigned char *bytes, size_t size)
{
    static BoatPluginObjective next; // Large.
    const int64_t most = INT64_C(1) << 50;
    if (!calls->revision || size < 4)
        return false;
    const size_t header = !memcmp(bytes, "FAV2", 4) ? 16 : 4;
    if (size <= header || (header == 4 && memcmp(bytes, "FAV1", 4))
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
    if (header == 16) {
        const BoatVec2 p = { get_float(bytes + 4), get_float(bytes + 8) };
        const float heading = get_float(bytes + 12);
        // Keep the initial local snapshot within the protocol angle limit.
        if (isfinite(p.x) && isfinite(p.y) && fabsf(heading) <= 1e6f)
            for (unsigned i = 0; i < calls->place_count; ++i)
                if (outside(calls, (int)i, p) <= 0) {
                    calls->anchored = true;
                    calls->anchor = p;
                    calls->heading = heading;
                    break;
                }
    }
    calls->objective = next;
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
            return calls->cast.here >> i & 1;
    return true;
}

static void send_boats(BoatCalls *calls)
{
    const BoatPluginObjective *o = &calls->objective;
    const BoatCast *cast = calls->cast.cast;
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        BoatCastOrder order = { .errand = cast->boats[i].hidden ? BOAT_CAST_AWAY : BOAT_CAST_LIES };
        for (unsigned k = 0; k < o->boat_count; ++k)
            if (!strcmp(o->boats[k].id, cast->boats[i].id))
                order = o->boats[k].order;
        calls->cast.orders[i] = order;
    }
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
            && (!p->hidden || brought_out(o, p->id)))
            calls->cast.people[i / 64] |= UINT64_C(1) << i % 64;
    }
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        if ((!t->hidden || brought_out(o, t->id))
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
}

static void dispatch(BoatCalls *calls, const char *kind, const char *id)
{
    add_event(calls, kind, id);
    tell(calls);
}

void boat_calls_rocked(BoatCalls *calls, const BoatRockedNews *news, unsigned count)
{
    if (!calls->revision || !count)
        return;
    for (unsigned i = 0; i < count && calls->event_count < BOAT_PLUGIN_EVENTS; ++i)
        add_event(calls, news[i].rocked ? "wake.rocked" : "wake.spared", news[i].id);
    tell(calls);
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

static bool clear_landing(
    const Boat *boat, const BoatWorld *world, const BoatHandling *handling, double time)
{
    return boat_map_water(&world->resources->map, boat->position, 2.5f)
        && boat_handling_clear(boat, world, handling, time);
}

void boat_calls_land(BoatCalls *calls, const Boat *boat, const BoatWorld *world,
    const BoatHandling *handling, double time)
{
    if (!calls->rescue || calls->at < 0 || boat->motion_state != BOAT_WATERBORNE
        || !clear_landing(boat, world, handling, time))
        return;
    calls->anchor = boat->position;
    calls->heading = boat->heading;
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
    calls->wreck = calls->still = 0;
    calls->call_again = false;
    calls->near = calls->at = -1;
    calls->open = calls->returned = false;
    if (!calls->anchored)
        return;
    Boat candidate = *boat;
    candidate.position = calls->anchor;
    candidate.heading = calls->heading;
    if (clear_landing(&candidate, world, handling, time)) {
        *boat = candidate;
        calls->returned = true;
    }
}

// What the boat does to a parcel. Without one nobody asks.
static void handle(BoatCalls *calls, BoatMotionState motion, double seconds)
{
    const bool capsized = motion == BOAT_CAPSIZED, told = calls->air < 0;
    calls->air = motion != BOAT_AIRBORNE ? 0 : told ? -1 : calls->air + seconds;
    const bool over = capsized && !calls->capsized, leapt = calls->air >= BOAT_CALLS_LEAP;
    calls->capsized = capsized;
    if (leapt)
        calls->air = -1;
    if ((over || leapt) && boat_calls_aboard(calls))
        dispatch(calls, over ? "boat.capsized" : "boat.leapt", BOAT_CALLS_ABOARD);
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
    } else
        handle(calls, motion, seconds);
    if (!calls->revision)
        return;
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

const BoatPluginQuay *boat_calls_quay(const BoatCalls *calls)
{
    const BoatPluginQuay *quay = &calls->objective.quay;
    return calls->revision && calls->at >= 0 && quay->text[0] ? quay : NULL;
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

// The row called "bye" closes the menu by itself; so does a choice that leaves nothing to say.
bool boat_calls_input(BoatCalls *calls, BoatCallsInput input)
{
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
