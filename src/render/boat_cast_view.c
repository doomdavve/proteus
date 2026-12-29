#include "render/boat_cast_view.h"

#include "core/boat_math.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_figure.h"

#include <math.h>

static float ease(float t, float begin, float end)
{
    const float u = boat_clamp((t - begin) / (end - begin), 0, 1);
    return u * u * (3 - 2 * u);
}

// Renderer X is reflected, and faces and fronts are local +Z.
static BoatVec3 at(const BoatCastSpot *spot) { return (BoatVec3) { -spot->x, spot->y, spot->z }; }
static float turned(const BoatCastSpot *spot) { return spot->heading + BOAT_PI; }

static bool far_off(BoatVec3 p, BoatVec3 player, float range)
{
    return !(hypotf(p.x - player.x, p.z - player.z) < range);
}

static void person(const BoatCast *cast, const BoatCastPerson *p, double time, BoatVec3 player,
    BoatVec3 velocity, WaterfrontSceneFrame *frame)
{
    BoatVec3 position = at(&p->spot);
    const float dx = player.x - position.x, dz = player.z - position.z, away = hypotf(dx, dz);
    const float clock = isfinite(time) ? (float)remainder(time, 40 * BOAT_PI) : 0;
    const float speed = hypotf(velocity.x, velocity.z);
    // Metres a second that the boat comes closer by.
    const float coming = away > 1 ? -(velocity.x * dx + velocity.z * dz) / away : 0;
    float heading = turned(&p->spot), look = 1 - ease(away, 70, 110);
    BoatFigurePose pose = { 0 };
    switch (p->manner) {
    case BOAT_CAST_STIRS:
        look = 1 - ease(away, 200, 260);
        pose.reach = .95f + .3f * sinf(clock * 2.2f);
        pose.wave = look * ease(coming, .5f, 3) * (2.5f + .35f * sinf(clock * 7));
        break;
    case BOAT_CAST_POLISHES:
        look = 1 - ease(away, 45, 70);
        pose.reach = boat_lerp(1.7f + .35f * sinf(clock * 6), 0, look);
        pose.wave = look * ease(speed, .8f, 3) * (2.6f + .4f * sinf(clock * 8));
        position.x += (1 - look) * .12f * sinf(clock * 1.5f) * cosf(heading);
        position.z -= (1 - look) * .12f * sinf(clock * 1.5f) * sinf(heading);
        break;
    case BOAT_CAST_FISHES: {
        const float bite = ease(sinf(clock * .45f), .9f, 1); // Once in a while there is something.
        look = 0;
        pose.reach = .8f + .03f * sinf(clock * 1.3f) + bite * (.35f + .1f * sinf(clock * 11));
        break;
    }
    case BOAT_CAST_CONDUCTS: {
        const float wide = look * ease(coming, .5f, 3);
        look *= .6f; // The choir is still over there.
        pose.reach = .9f + (.25f + .2f * wide) * sinf(clock * 2.4f);
        pose.wave = 1.7f + .3f * wide + (.45f + .3f * wide) * sinf(clock * 2.4f + .4f);
        break;
    }
    case BOAT_CAST_CHATS:
        look = 1 - ease(away, 45, 70);
        pose.nod = (1 - look) * .05f * (1 + sinf(clock * 2.1f));
        pose.reach = (1 - look) * (.7f + .35f * sinf(clock * 1.7f) * sinf(clock * .6f));
        pose.wave = look * ease(speed, .8f, 3) * (2.6f + .4f * sinf(clock * 8));
        break;
    case BOAT_CAST_STANDS:
        look = 1 - ease(away, 60, 100);
        pose.nod = .03f * ease(sinf(clock * .4f), .9f, 1);
        break;
    case BOAT_CAST_SITS:
        look = .6f * (1 - ease(away, 60, 100));
        position.y -= .3f * p->size * p->tall; // The feet are on the ground.
        pose.seated = true;
        pose.reach = .55f + .03f * sinf(clock * 1.1f);
        pose.wave = 1.6f * look * ease(coming, .5f, 3) * (2.5f + .4f * sinf(clock * 7));
        break;
    case BOAT_CAST_SLEEPS:
        look = 0;
        position.y -= .3f * p->size * p->tall;
        pose.seated = true;
        pose.reach = .5f;
        pose.nod = .11f + .03f * sinf(clock * .9f); // Breathing.
        break;
    case BOAT_CAST_PRACTISES:
        if (away > 60) { // Nobody is looking.
            const float jump = fabsf(sinf(clock * 4));
            look = 0;
            position.x += .8f * sinf(heading);
            position.z += .8f * cosf(heading);
            position.y += .5f * jump;
            pose.reach = 1 + 2.6f * jump;
            pose.stride = .45f * jump;
        } else {
            look *= .35f; // As far as an old neck turns.
            position.y -= .3f * p->size;
            pose.seated = true;
            pose.reach = .75f;
            pose.nod = .07f * ease(sinf(clock * .5f), .8f, 1);
        }
        break;
    default:
        pose.wave = look * ease(speed, .8f, 3) * (2.65f + .4f * sinf(clock * 9));
        break;
    }
    heading += look * remainderf(atan2f(dx, dz) - heading, 2 * BOAT_PI);
    const BoatFigure figure = boat_figure_of(cast, p);
    boat_figure_draw(frame, &figure, position, heading, pose);
}

_Static_assert(BOAT_CAST_CLEARINGS <= WATERFRONT_CLEARINGS, "every clearing has room");

int boat_cast_clearings(const BoatCastView *view, WaterfrontClearing out[WATERFRONT_CLEARINGS])
{
    int count = 0;
    for (unsigned i = 0; view->cast && i < view->cast->thing_count; ++i) {
        const BoatCastThing *t = &view->cast->things[i];
        const BoatVec3 base = t->clears.base, size = t->clears.size;
        if (!(view->things >> i & 1) || !(size.x > 0))
            continue;
        out[count++] = (WaterfrontClearing) { .origin = at(&t->spot),
            .heading = turned(&t->spot),
            .low = { base.x - size.x / 2, base.y, base.z - size.z / 2 },
            .high = { base.x + size.x / 2, base.y + size.y, base.z + size.z / 2 } };
    }
    return count;
}

void boat_cast_evaluate(const BoatCastView *view, double time, BoatVec3 player, BoatVec3 velocity,
    WaterfrontSceneFrame *frame)
{
    const BoatCast *cast = view->cast;
    frame->clearing_count = boat_cast_clearings(view, frame->clearings);
    if (!cast)
        return;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if (view->people >> i & 1 && !far_off(at(&p->spot), player, 600))
            person(cast, p, time, player, velocity, frame);
    }
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        const BoatVec3 origin = at(&t->spot);
        if (!(view->things >> i & 1) || far_off(origin, player, 600))
            continue;
        for (unsigned k = 0; k < t->boxes.count; ++k) {
            const BoatCastBox *b = &cast->boxes[t->boxes.first + k];
            BoatVec3 middle = b->base;
            middle.y += b->size.y / 2;
            boat_figure_part(frame, origin, turned(&t->spot), middle, b->size, b->color, b->lean);
        }
    }
    for (unsigned i = 0; i < cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->flags[i];
        BoatVec3 top = at(&f->spot);
        if (!(view->flags >> i & 1) || !f->tall || far_off(top, player, 600))
            continue;
        static const BoatVec3 none = { 0 };
        const BoatVec3 middle = { top.x, top.y + f->tall / 2, top.z };
        boat_figure_part(frame, middle, 0, none, (BoatVec3) { .2f, f->tall, .2f },
            (BoatColor) { 255, 249, 218, 255 }, 0);
        top.y += f->tall;
        boat_figure_part(frame, top, 0, (BoatVec3) { 0, .15f, 0 }, (BoatVec3) { .36f, .3f, .36f },
            (BoatColor) { 244, 190, 62, 255 }, 0);
        top.y -= .1f;
        boat_archipelago_flag(frame, top, f->size, f->colors, i * 7, time);
    }
}
