#include "core/boat_cast.h"

#include "core/boat_math.h"
#include "core/boat_text.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct BoatCastOwners {
    unsigned count, box_room;
};

static void *list(unsigned count, size_t size, bool *ok)
{
    void *room = count ? calloc(count, size) : NULL;
    *ok &= room || !count;
    return room;
}

static void discard(BoatCast *cast)
{
    free(cast->people);
    free(cast->things);
    free(cast->flags);
    free(cast->boats);
    free(cast->boxes);
    free(cast->owners);
    *cast = (BoatCast) { 0 };
}

bool boat_cast_create(BoatCast *cast, unsigned people, unsigned things, unsigned flags,
    unsigned boats, unsigned boxes)
{
    *cast = (BoatCast) { 0 };
    if (people > BOAT_CAST_PEOPLE || things > BOAT_CAST_THINGS || flags > BOAT_CAST_FLAGS
        || boats > BOAT_CAST_BOATS || boxes > BOAT_CAST_BOXES)
        return false;
    bool ok = true;
    cast->owners = list(1, sizeof(*cast->owners), &ok);
    cast->people = list(people, sizeof(*cast->people), &ok);
    cast->things = list(things, sizeof(*cast->things), &ok);
    cast->flags = list(flags, sizeof(*cast->flags), &ok);
    cast->boats = list(boats, sizeof(*cast->boats), &ok);
    cast->boxes = list(boxes, sizeof(*cast->boxes), &ok);
    if (!ok) {
        discard(cast);
        return false;
    }
    *cast->owners = (struct BoatCastOwners) { .count = 1, .box_room = boxes };
    return true;
}

bool boat_cast_box_room(BoatCast *cast, unsigned count)
{
    if (!cast->owners || count < cast->box_count || count > BOAT_CAST_BOXES)
        return false;
    if (count == cast->owners->box_room)
        return true;
    BoatCastBox *boxes = NULL;
    if (count) {
        boxes = realloc(cast->boxes, count * sizeof(*boxes));
        if (!boxes)
            return false;
    } else
        free(cast->boxes);
    cast->boxes = boxes;
    if (count > cast->owners->box_room)
        memset(
            &boxes[cast->owners->box_room], 0, (count - cast->owners->box_room) * sizeof(*boxes));
    cast->owners->box_room = count;
    return true;
}

void boat_cast_retain(const BoatCast *cast)
{
    if (cast->owners)
        ++cast->owners->count;
}

void boat_cast_release(BoatCast *cast)
{
    if (cast->owners && --cast->owners->count)
        *cast = (BoatCast) { 0 };
    else if (cast->owners)
        discard(cast);
}

size_t boat_cast_bytes(const BoatCast *cast)
{
    return cast->person_count * sizeof(*cast->people) + cast->thing_count * sizeof(*cast->things)
        + cast->flag_count * sizeof(*cast->flags) + cast->boat_count * sizeof(*cast->boats)
        + cast->box_count * sizeof(*cast->boxes);
}

static const char *const manners[BOAT_CAST_MANNERS] = { "waits", "stirs", "polishes", "practises",
    "fishes", "conducts", "chats", "stands", "sits", "sleeps", "rows", "dances" };

const char *boat_cast_manner_name(BoatCastManner manner)
{
    return (unsigned)manner < BOAT_CAST_MANNERS ? manners[manner] : NULL;
}

static bool within(float v, float low, float high) { return v >= low && v <= high; }

static bool text(const char *s)
{
    return memchr(s, 0, BOAT_CAST_TEXT) && s[0] && boat_text_printable(s, strlen(s), true);
}

static bool spot(const BoatCastSpot *s)
{
    return within(s->x, -20000, 20000) && within(s->z, -20000, 20000) && within(s->y, -5, 500)
        && within(s->heading, -7, 7);
}

static bool boxes(const BoatCast *cast, BoatCastBoxes b)
{
    return b.first <= cast->box_count && b.count <= cast->box_count - b.first;
}

static bool fail(const char **why, const char *text)
{
    if (why)
        *why = text;
    return false;
}

const char *boat_cast_errand_name(BoatCastErrand errand)
{
    static const char *const names[BOAT_CAST_ERRANDS] = { "away", "lies", "follows", "sails" };
    return (unsigned)errand < BOAT_CAST_ERRANDS ? names[errand] : NULL;
}

// Somebody or something is at a place, or aboard a boat.
static bool somewhere(const char *place, const char *aboard, const BoatCastSpot *at, float sinks)
{
    if (!aboard[0])
        return text(place) && spot(at) && sinks == 0;
    return !place[0] && text(aboard) && within(at->x, -5, 5) && within(at->y, -2, 12)
        && within(at->z, -10, 10) && within(at->heading, -7, 7) && within(sinks, 0, BOAT_CAST_SINK);
}

static bool boats(const BoatCast *cast, const char **why)
{
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        if (!text(b->id) || !boxes(cast, b->boxes))
            return fail(why, "boats need an id of 1 to 23 characters");
        for (unsigned k = 0; k < i; ++k)
            if (!strcmp(b->id, cast->boats[k].id))
                return fail(why, "boats have ids of their own");
        if (!boat_model_spec_valid(b->look) || b->look.length > 10)
            return fail(why, "a boat is out of proportion, or longer than 10 m");
        if (b->berth_count < 1 || b->berth_count > BOAT_CAST_BERTHS)
            return fail(why, "a boat has 1 to 4 berths");
        for (unsigned k = 0; k < b->berth_count; ++k) {
            const BoatCastBerth *berth = &b->berths[k];
            const BoatCastSpot at = { berth->position.x, 0, berth->position.y, berth->heading };
            if (!text(berth->place) || !spot(&at))
                return fail(why, "berths need a place of 1 to 23 characters, inside the world");
            if (berth->round
                && (!within(berth->by.x, -20000, 20000) || !within(berth->by.y, -20000, 20000)
                    || boat_vec2_dist(berth->by, berth->position) > 200))
                return fail(why, "the way in to a berth is at most 200 m long");
        }
        if (b->sails && (b->hidden || !b->route.count))
            return fail(why, "a boat that sails has a route, and is not hidden");
        if (!b->route.count)
            continue;
        if (b->route.count < 2 || b->route.count > BOAT_CAST_ROUTE
            || !within(b->route.speed, .5f, 10) || !within(b->route.rest, 0, 3600)
            || !(b->route.hour >= 0 && b->route.hour < 24))
            return fail(why,
                "a route has 2 to 24 points, a speed of .5 to 10 m/s, a rest of 0 to 3600 s and an "
                "hour below 24");
        for (unsigned k = 0; k < b->route.count; ++k) {
            const BoatVec2 p = b->route.points[k];
            if (!within(p.x, -20000, 20000) || !within(p.y, -20000, 20000)
                || (k
                    && hypotf(p.x - b->route.points[k - 1].x, p.y - b->route.points[k - 1].y) < 5))
                return fail(why, "the points of a route are in the world, at least 5 m apart");
        }
    }
    return true;
}

// Aboard, only where the boat has a home of its own to go ashore at.
static bool hours(const BoatCast *cast, BoatCastHours h, const char *aboard)
{
    if (!aboard[0] || boat_cast_always(h))
        return h.from < 24 && h.to < 24;
    for (unsigned i = 0; i < cast->boat_count; ++i)
        if (!strcmp(cast->boats[i].id, aboard))
            return h.from < 24 && h.to < 24;
    return false;
}

bool boat_cast_validate(const BoatCast *cast, const char **why)
{
    if (cast->person_count > BOAT_CAST_PEOPLE || cast->thing_count > BOAT_CAST_THINGS
        || cast->flag_count > BOAT_CAST_FLAGS || cast->boat_count > BOAT_CAST_BOATS
        || cast->box_count > BOAT_CAST_BOXES)
        return fail(why, "has too many people, things, flags, boats or boxes");
    for (unsigned i = 0; i < cast->box_count; ++i) {
        const BoatCastBox *b = &cast->boxes[i];
        if (!within(b->base.x, -20, 20) || !within(b->base.y, -20, 20)
            || !within(b->base.z, -20, 20) || !within(b->size.x, .01f, 20)
            || !within(b->size.y, .01f, 20) || !within(b->size.z, .01f, 20)
            || !within(b->lean, -3.2f, 3.2f))
            return fail(why, "boxes are .01 to 20 m, within 20 m, and lean at most 180 degrees");
    }
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if (!text(p->id) || !text(p->name) || (!p->aboard[0] && !text(p->place)))
            return fail(why, "people need an id, a name and a place of 1 to 23 characters");
        if (!somewhere(p->place, p->aboard, &p->spot, p->sinks) || !within(p->wide, .5f, 2)
            || !within(p->tall, .5f, 2) || !within(p->size, .5f, 2))
            return fail(why, "somebody stands outside the world, or is not .5 to 2 of a size");
        if ((unsigned)p->manner >= BOAT_CAST_MANNERS || !boxes(cast, p->head)
            || !boxes(cast, p->body) || !boxes(cast, p->hand))
            return fail(why, "somebody has no manner, or somebody else's boxes");
        if (!hours(cast, p->hours, p->aboard))
            return fail(why, "hours are 0 to 23, and aboard only for a boat of the cast");
        if (p->head.count + p->body.count + p->hand.count > BOAT_CAST_WORN)
            return fail(why, "somebody is made of more than 512 boxes");
        for (unsigned k = 0; k < i; ++k) {
            const BoatCastPerson *other = &cast->people[k];
            // The same person at different times.
            const bool changed = p->hidden && other->hidden;
            if (!strcmp(p->id, other->id) || (!strcmp(p->name, other->name) && !changed))
                return fail(why, "people have ids of their own, and names unless they are hidden");
        }
    }
    unsigned clearings = 0;
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        if (!text(t->id) || (!t->aboard[0] && !text(t->place)))
            return fail(why, "things need an id and a place of 1 to 23 characters");
        if (!somewhere(t->place, t->aboard, &t->spot, t->sinks) || !t->boxes.count
            || !boxes(cast, t->boxes))
            return fail(why, "a thing is outside the world, or made of nothing");
        if (!hours(cast, t->hours, t->aboard))
            return fail(why, "hours are 0 to 23, and aboard only for a boat of the cast");
        const BoatVec3 base = t->clears.base, size = t->clears.size;
        if (size.x || size.y || size.z) {
            if (t->aboard[0])
                return fail(why, "a thing aboard clears nothing");
            if (!within(base.x, -20, 20) || !within(base.y, -20, 20) || !within(base.z, -20, 20)
                || !within(size.x, .01f, 20) || !within(size.y, .01f, 20)
                || !within(size.z, .01f, 20))
                return fail(why, "a thing clears .01 to 20 m, within 20 m");
            if (++clearings > BOAT_CAST_CLEARINGS)
                return fail(why, "at most 8 things clear a space");
        }
        for (unsigned k = 0; k < i; ++k)
            if (!strcmp(t->id, cast->things[k].id))
                return fail(why, "things have ids of their own");
    }
    for (unsigned i = 0; i < cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->flags[i];
        if (!text(f->place) || !spot(&f->spot))
            return fail(why, "flags need a place of 1 to 23 characters, inside the world");
        const bool pole = f->tall != 0, dyes = f->reach != 0;
        if (pole == dyes || (pole && !(within(f->tall, 1, 20) && within(f->size, .5f, 6)))
            || (dyes && !within(f->reach, 1, 500)))
            return fail(why,
                "a flag has a pole, tall 1 to 20 m with size .5 to 6 m, or a reach of 1 to 500 m");
    }
    return boats(cast, why);
}

static void add(uint64_t *hash, uint64_t value)
{
    for (int i = 0; i < 8; ++i)
        *hash = (*hash ^ (value >> (8 * i) & 0xff)) * UINT64_C(1099511628211);
}

static void add_text(uint64_t *hash, const char *text)
{
    for (; *text; ++text)
        add(hash, (unsigned char)*text);
    add(hash, 0);
}

static void add_floats(uint64_t *hash, const float *values, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        const float v = values[i] == 0 ? 0 : values[i]; // -0 is 0.
        uint32_t bits;
        memcpy(&bits, &v, sizeof(bits));
        add(hash, bits);
    }
}

static void add_color(uint64_t *hash, BoatColor c)
{
    add(hash, (uint64_t)c.r << 24 | (uint64_t)c.g << 16 | (uint64_t)c.b << 8 | c.a);
}

static void add_spot(uint64_t *hash, const BoatCastSpot *s)
{
    add_floats(hash, (const float[]) { s->x, s->y, s->z, s->heading }, 4);
}

static void add_boxes(uint64_t *hash, BoatCastBoxes b)
{
    add(hash, (uint64_t)b.first << 16 | b.count);
}

static void add_aboard(uint64_t *hash, const char *aboard, float sinks)
{
    if (!aboard[0])
        return;
    add_text(hash, aboard);
    add_floats(hash, &sinks, 1);
}

static void add_boat(uint64_t *hash, const BoatCastBoat *b)
{
    const BoatModelSpec *s = &b->look;
    add_text(hash, b->id);
    add_floats(hash,
        (const float[]) { s->length, s->beam, s->draft, s->freeboard, s->bow_width, s->stern_width,
            s->cabin_length, s->cabin_height, s->cabin_offset, s->windshield_rake, s->mast_height },
        11);
    add(hash, (uint64_t)s->engines << 3 | s->work_deck << 2 | s->fenders << 1 | s->passenger_deck);
    add_color(hash, s->hull);
    add_color(hash, s->deck);
    add_color(hash, s->trim);
    add_text(hash, s->name);
    add_boxes(hash, b->boxes);
    add(hash, b->hidden);
    add(hash, b->berth_count);
    for (unsigned i = 0; i < b->berth_count; ++i) {
        const BoatCastBerth *berth = &b->berths[i];
        add_text(hash, berth->place);
        add_floats(
            hash, (const float[]) { berth->position.x, berth->position.y, berth->heading }, 3);
        if (berth->round)
            add_floats(hash, (const float[]) { berth->by.x, berth->by.y }, 2);
    }
    add(hash, b->route.count);
    for (unsigned i = 0; i < b->route.count; ++i)
        add_floats(hash, (const float[]) { b->route.points[i].x, b->route.points[i].y }, 2);
    if (b->route.count)
        add_floats(hash, (const float[]) { b->route.speed, b->route.rest }, 2);
    if (b->sails)
        add_text(hash, "sails");
    if (b->route.count && b->route.hour > 0)
        add_floats(hash, &b->route.hour, 1);
}

static void add_hours(uint64_t *hash, BoatCastHours h)
{
    if (!boat_cast_always(h))
        add(hash, 0x686f75727300u + h.from * 24u + h.to);
}

// What a cast without boats or hours does not have leaves its digest as it was.
uint64_t boat_cast_digest(const BoatCast *cast)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    add(&hash, cast->person_count);
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        add_text(&hash, p->id);
        add_text(&hash, p->place);
        add_aboard(&hash, p->aboard, p->sinks);
        add_text(&hash, p->name);
        add_spot(&hash, &p->spot);
        add(&hash, (uint64_t)p->manner);
        add(&hash, p->hidden);
        add_hours(&hash, p->hours);
        add_color(&hash, p->coat);
        add_color(&hash, p->trousers);
        add_color(&hash, p->skin);
        add_floats(&hash, (const float[]) { p->wide, p->tall, p->size }, 3);
        add_boxes(&hash, p->head);
        add_boxes(&hash, p->body);
        add_boxes(&hash, p->hand);
    }
    add(&hash, cast->thing_count);
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        add_text(&hash, t->id);
        add_text(&hash, t->place);
        add_aboard(&hash, t->aboard, t->sinks);
        add_spot(&hash, &t->spot);
        add(&hash, t->hidden);
        add_hours(&hash, t->hours);
        add_boxes(&hash, t->boxes);
        add_floats(&hash,
            (const float[]) { t->clears.base.x, t->clears.base.y, t->clears.base.z,
                t->clears.size.x, t->clears.size.y, t->clears.size.z },
            6);
    }
    add(&hash, cast->flag_count);
    for (unsigned i = 0; i < cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->flags[i];
        add_text(&hash, f->place);
        add_spot(&hash, &f->spot);
        add_floats(&hash, (const float[]) { f->tall, f->size, f->reach }, 3);
        for (int k = 0; k < BOAT_CAST_FLAG_COLORS; ++k)
            add_color(&hash, f->colors[k]);
    }
    for (unsigned i = 0; i < cast->boat_count; ++i)
        add_boat(&hash, &cast->boats[i]);
    add(&hash, cast->box_count);
    for (unsigned i = 0; i < cast->box_count; ++i) {
        const BoatCastBox *b = &cast->boxes[i];
        add_floats(&hash,
            (const float[]) {
                b->base.x, b->base.y, b->base.z, b->size.x, b->size.y, b->size.z, b->lean },
            7);
        add_color(&hash, b->color);
        if (b->glows)
            add_text(&hash, "glows");
    }
    return hash;
}

const BoatCastPerson *boat_cast_named(const BoatCast *cast, const char *name)
{
    for (unsigned i = 0; cast && name && i < cast->person_count; ++i)
        if (!strcmp(cast->people[i].name, name))
            return &cast->people[i];
    return NULL;
}

float boat_cast_sink(const BoatCastView *view, const char *id)
{
    const BoatCast *cast = view->cast;
    float sink = 0;
    for (unsigned i = 0; cast && id && i < cast->person_count; ++i)
        if (boat_cast_here(view, i) && !strcmp(cast->people[i].aboard, id))
            sink += cast->people[i].sinks;
    for (unsigned i = 0; cast && id && i < cast->thing_count; ++i)
        if (boat_cast_has(view, i) && !strcmp(cast->things[i].aboard, id))
            sink += cast->things[i].sinks;
    return sink < BOAT_CAST_SINK ? sink : BOAT_CAST_SINK;
}

BoatModelSpec boat_cast_look(const BoatSceneWorkBoat *changes)
{
    const BoatSceneWorkBoat plain = { .model = changes->model, .engines = -1 };
    const BoatModelSpec made = boat_scene_work_boat_spec(&plain);
    BoatModelSpec look = boat_scene_work_boat_spec(changes);
    if (!(changes->length > 0) || !(made.length > 0))
        return look;
    // Somebody still has to stand in it: heights change less than lengths.
    const float along = look.length / made.length, up = sqrtf(along);
    if (!(changes->beam > 0))
        look.beam = made.beam * up;
    look.cabin_length *= along;
    look.cabin_offset *= along;
    look.cabin_height *= up;
    look.mast_height *= up;
    look.freeboard = fmaxf(.35f, look.freeboard * up);
    look.draft = fmaxf(.15f, look.draft * up);
    return look;
}
