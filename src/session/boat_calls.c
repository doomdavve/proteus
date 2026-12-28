#include "session/boat_calls.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { TICKS = 120, CADENCE = 12 }; // The objective's clock (docs/PLUGIN_API.md).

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
               calls->places, calls->place_count, d)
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
    // Everyone lives at the nearest place, within reach of it.
    for (size_t n = 0; world->residents && n < world->resident_count; ++n) {
        const BoatVec3 home = world->residents[n].start;
        float least = 350;
        BoatPluginPlace *nearest = NULL;
        for (unsigned i = 0; i < calls->place_count; ++i) {
            const BoatVec2 p = calls->circles[i].position;
            const float away = hypotf(home.x - p.x, home.z - p.y);
            if (away < least) {
                least = away;
                nearest = &calls->places[i];
            }
        }
        if (nearest)
            ++nearest->people;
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

static void dispatch(BoatCalls *calls, const char *kind, const char *id)
{
    BoatPluginEvent *event = &calls->events[calls->event_count++];
    *event = (BoatPluginEvent) { .sequence = ++calls->sequence };
    snprintf(event->kind, sizeof(event->kind), "%s", kind);
    snprintf(event->id, sizeof(event->id), "%s", id);
    BoatPluginDiagnostic d = { 0 };
    if (!step(calls, BOAT_PLUGIN_OBJECTIVE_UPDATE, &d)) {
        fprintf(stderr, "Package %s stopped: %s\n", calls->revision->manifest.id, d.message);
        calls->revision = NULL;
        calls->open = false;
    }
    calls->event_count = 0;
}

static float outside(const BoatCalls *calls, int place, BoatVec2 position)
{
    const BoatVec2 p = calls->circles[place].position;
    return hypotf(position.x - p.x, position.y - p.y) - calls->circles[place].radius;
}

void boat_calls_update(
    BoatCalls *calls, BoatVec2 position, float speed, const BoatExplored *explored, double seconds)
{
    if (!calls->revision || !(seconds > 0) || !isfinite(position.x) || !isfinite(position.y))
        return;
    calls->seconds += seconds;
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
    if (near < 0 || calls->still < BOAT_CALLS_SECONDS)
        return;
    for (unsigned i = 0; i < calls->place_count; ++i)
        calls->places[i].seen
            = !explored || boat_explored_seen(explored, calls->circles[i].position);
    calls->at = near;
    calls->still = 0;
    calls->selected = 0;
    dispatch(calls, "place.called", calls->places[near].name);
    calls->open = calls->eager && boat_calls_quay(calls);
}

const BoatPluginQuay *boat_calls_quay(const BoatCalls *calls)
{
    const BoatPluginQuay *quay = &calls->objective.quay;
    return calls->revision && calls->at >= 0 && quay->text[0] ? quay : NULL;
}

const char *boat_calls_place(const BoatCalls *calls)
{
    return calls->revision && calls->at >= 0 ? calls->places[calls->at].name : NULL;
}

// The row called "bye" closes the menu by itself; so does a choice that leaves nothing to say.
bool boat_calls_input(BoatCalls *calls, BoatCallsInput input)
{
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
    else if (calls->selected >= quay->row_count)
        calls->selected = 0;
    return true;
}
