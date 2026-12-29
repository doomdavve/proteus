#include "core/boat_cast.h"

#include "core/boat_text.h"

#include <math.h>
#include <string.h>

static const char *const manners[BOAT_CAST_MANNERS] = { "waits", "stirs", "polishes", "practises",
    "fishes", "conducts", "chats", "stands", "sits", "sleeps" };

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

bool boat_cast_validate(const BoatCast *cast, const char **why)
{
    if (cast->person_count > BOAT_CAST_PEOPLE || cast->thing_count > BOAT_CAST_THINGS
        || cast->flag_count > BOAT_CAST_FLAGS || cast->box_count > BOAT_CAST_BOXES)
        return fail(why, "has too many people, things, flags or boxes");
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
        if (!text(p->id) || !text(p->name) || !text(p->place))
            return fail(why, "people need an id, a name and a place of 1 to 23 characters");
        if (!spot(&p->spot) || !within(p->wide, .5f, 2) || !within(p->tall, .5f, 2)
            || !within(p->size, .5f, 2))
            return fail(why, "somebody stands outside the world, or is not .5 to 2 of a size");
        if ((unsigned)p->manner >= BOAT_CAST_MANNERS || !boxes(cast, p->head)
            || !boxes(cast, p->body) || !boxes(cast, p->hand))
            return fail(why, "somebody has no manner, or somebody else's boxes");
        for (unsigned k = 0; k < i; ++k) {
            const BoatCastPerson *other = &cast->people[k];
            // The same person at different times.
            const bool changed = p->hidden && other->hidden && !strcmp(p->place, other->place);
            if (!strcmp(p->id, other->id) || (!strcmp(p->name, other->name) && !changed))
                return fail(why,
                    "people have ids of their own, and names unless they are hidden and in one "
                    "place");
        }
    }
    unsigned clearings = 0;
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        if (!text(t->id) || !text(t->place))
            return fail(why, "things need an id and a place of 1 to 23 characters");
        if (!spot(&t->spot) || !t->boxes.count || !boxes(cast, t->boxes))
            return fail(why, "a thing is outside the world, or made of nothing");
        const BoatVec3 base = t->clears.base, size = t->clears.size;
        if (size.x || size.y || size.z) {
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
    return true;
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

uint64_t boat_cast_digest(const BoatCast *cast)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    add(&hash, cast->person_count);
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        add_text(&hash, p->id);
        add_text(&hash, p->place);
        add_text(&hash, p->name);
        add_spot(&hash, &p->spot);
        add(&hash, (uint64_t)p->manner);
        add(&hash, p->hidden);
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
        add_spot(&hash, &t->spot);
        add(&hash, t->hidden);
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
    add(&hash, cast->box_count);
    for (unsigned i = 0; i < cast->box_count; ++i) {
        const BoatCastBox *b = &cast->boxes[i];
        add_floats(&hash,
            (const float[]) {
                b->base.x, b->base.y, b->base.z, b->size.x, b->size.y, b->size.z, b->lean },
            7);
        add_color(&hash, b->color);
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
