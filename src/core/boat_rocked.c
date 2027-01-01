#include "core/boat_rocked.h"

#include "core/boat_math.h"

#include <math.h>
#include <string.h>

typedef struct {
    const BoatWakeObjects *wakes;
    BoatVec2 player;
    float speed, seconds;
    BoatRockedNews *news;
    unsigned count;
} Passing;

static void one(Passing *p, BoatRockedOne *o, const char *id, BoatVec2 at)
{
    const float away = boat_vec2_dist(at, p->player);
    const bool wave = away < 100
        && fabsf(boat_wake_objects_query_emitter(p->wakes, 0, at).height) >= BOAT_ROCKED_CREST;
    const bool near = away < BOAT_ROCKED_REACH && p->speed > BOAT_ROCKED_SPEED;
    o->since = wave || near ? 0 : o->since + p->seconds;
    o->cross = wave ? BOAT_ROCKED_CROSS : fmaxf(0, o->cross - p->seconds);
    o->met |= near;
    if (p->count == BOAT_ROCKED_NEWS)
        return;
    if (wave && !o->rocked) {
        o->rocked = true;
        p->news[p->count++] = (BoatRockedNews) { id, true };
    } else if (o->since > BOAT_ROCKED_WAIT) {
        if (o->met && !o->rocked)
            p->news[p->count++] = (BoatRockedNews) { id, false };
        *o = (BoatRockedOne) { 0 };
    }
}

static int boat_of(const BoatCast *cast, const char *id)
{
    for (unsigned i = 0; i < cast->boat_count; ++i)
        if (!strcmp(cast->boats[i].id, id))
            return (int)i;
    return -1;
}

unsigned boat_rocked_update(BoatRocked *r, BoatCastView *view, const BoatWakeObjects *wakes,
    BoatVec2 position, float speed, double time, BoatRockedNews news[BOAT_ROCKED_NEWS])
{
    const BoatCast *cast = view->cast;
    memset(view->cross, 0, sizeof(view->cross));
    if (!cast || !wakes)
        return 0;
    const double seconds = time - r->time;
    if (r->cast != cast || !(seconds >= 0 && seconds < 1)) {
        *r = (BoatRocked) { .cast = cast, .time = time };
        for (unsigned i = 0; i < cast->person_count; ++i)
            r->aboard[i] = (short)boat_of(cast, cast->people[i].aboard);
        return 0;
    }
    r->time = time;
    Passing p = { wakes, position, speed, (float)seconds, news, 0 };
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        const BoatCastAfloat *a = view->afloat ? &view->afloat[i] : NULL;
        if (a && a->shown && a->hull)
            one(&p, &r->boats[i], cast->boats[i].id, a->position);
        else
            r->boats[i] = (BoatRockedOne) { 0 };
    }
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *who = &cast->people[i];
        BoatRockedOne *o = &r->people[i];
        const bool there = boat_cast_here(view, i);
        if (who->aboard[0]) {
            const int boat = r->aboard[i];
            *o = (BoatRockedOne) { .cross = there && boat >= 0 ? r->boats[boat].cross : 0 };
        } else if (there)
            one(&p, o, who->id, (BoatVec2) { who->spot.x, who->spot.z });
        else
            *o = (BoatRockedOne) { 0 };
        if (o->cross > 0)
            view->cross[i / 64] |= UINT64_C(1) << i % 64;
    }
    return p.count;
}
