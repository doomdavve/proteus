// The people that the village favours put into the shipped Lofoten: they are all there, a boat can
// lie by them, what they do depends on the boat, and nobody else's world has them.
#include "core/boat_math.h"
#include "plugins/boat_plugin_catalog.h"
#include "render/boat_cast_view.h"
#include "render/boat_quay_view.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_calls.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "village cast check failed at %d: %s\n", __LINE__, #condition);        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static BoatWorldPack pack;
static BoatPluginRevision revision;
static BoatCalls calls;
static WaterfrontSceneFrame frame;

static const BoatCastPerson *person(const char *id)
{
    const BoatCast *cast = &revision.free.cast;
    for (unsigned i = 0; i < cast->person_count; ++i)
        if (!strcmp(cast->people[i].id, id))
            return &cast->people[i];
    CHECK(!"nobody of that name");
    return NULL;
}

// Only P, with the boat AWAY metres ahead of them at SPEED towards them. The box that is highest.
static float top(const BoatCastPerson *p, double time, float away, float speed)
{
    const BoatCast *cast = &revision.free.cast;
    const BoatCastView view = { .cast = cast, .people = 1u << (p - cast->people) };
    const BoatVec3 ahead = { -sinf(p->spot.heading), 0, -cosf(p->spot.heading) };
    const BoatVec3 at = { -p->spot.x, p->spot.y, p->spot.z };
    frame = (WaterfrontSceneFrame) { 0 };
    boat_cast_evaluate(&view, time, boat_vec3_add(at, boat_vec3_scale(ahead, away)),
        boat_vec3_scale(ahead, -speed), &frame);
    float highest = -INFINITY;
    for (int i = 0; i < frame.scenery_count; ++i) {
        const Transform3D *t = &frame.scenery[i].transform;
        CHECK(isfinite(t->position.x) && t->position.y > p->spot.y - .5f);
        CHECK(hypotf(t->position.x - at.x, t->position.z - at.z) < 3);
        highest = fmaxf(highest, t->position.y);
    }
    return highest;
}

// How far TOP goes up and down in ten seconds.
static float restless(const BoatCastPerson *p, float away, float speed)
{
    float low = INFINITY, high = -INFINITY;
    for (int i = 0; i < 100; ++i) {
        const float y = top(p, i * .1, away, speed);
        low = fminf(low, y);
        high = fmaxf(high, y);
    }
    return high - low;
}

static void check_manners(void)
{
    const BoatCastPerson *halvard = person("halvard"), *cook = person("cook");
    // Nobody is looking; and then somebody is.
    CHECK(restless(halvard, 100, 3) > .4f && restless(halvard, 30, 3) < .12f);
    CHECK(top(halvard, 1, 30, 0) < top(halvard, 0, 100, 0));
    // The ladle is up for boats that come, and not for boats that go.
    CHECK(top(cook, 1, 60, 5) > top(cook, 1, 60, -5) + .1f);
    CHECK(top(person("ingrid"), 1, 30, 5) > cook->spot.y);
    // The ones further off than anybody sees cost nothing.
    top(cook, 1, 700, 0);
    CHECK(!frame.scenery_count);
}

static void check_things(void)
{
    const BoatCast *cast = &revision.free.cast;
    unsigned hidden = 0;
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        CHECK((calls.cast.things >> i & 1) == !t->hidden); // Nothing has happened yet.
        hidden += t->hidden;
        frame = (WaterfrontSceneFrame) { 0 };
        const BoatCastView view = { .cast = cast, .things = 1u << i };
        boat_cast_evaluate(
            &view, 0, (BoatVec3) { -t->spot.x, 0, t->spot.z }, (BoatVec3) { 0 }, &frame);
        CHECK(frame.scenery_count == t->boxes.count);
        for (int k = 0; k < frame.scenery_count; ++k)
            CHECK(frame.scenery[k].transform.position.y > t->spot.y - .1f);
    }
    CHECK(hidden && hidden < cast->thing_count);
}

// Norway's own cross over every wharf, and in Gjestehavn a lower Swedish one beside it.
static void check_flags(void)
{
    const BoatCast *cast = &revision.free.cast;
    unsigned dyed = 0, homes = 0;
    float tall[2] = { 0 };
    CHECK(calls.cast.flags == (1u << cast->flag_count) - 1);
    for (unsigned i = 0; i < cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->flags[i];
        const bool swedish = f->colors[2].r == 255;
        if (f->tall > 0)
            tall[swedish] = f->tall;
        else
            CHECK(!swedish);
    }
    CHECK(tall[1] > 0 && tall[1] < tall[0]);
    for (size_t n = 0; n < pack.world.prop_count; ++n) {
        const BoatVillageProp *p = &pack.world.props[n];
        if (p->kind != BOAT_PROP_FLAG)
            continue;
        ++homes;
        unsigned times = 0;
        for (unsigned i = 0; i < cast->flag_count; ++i)
            times += hypotf(-p->position.x - cast->flags[i].spot.x,
                         p->position.z - cast->flags[i].spot.z)
                < cast->flags[i].reach;
        CHECK(times == 1);
        dyed += times;
    }
    CHECK(homes > 20 && dyed == homes);
    const BoatCastView view = { .cast = cast, .flags = calls.cast.flags };
    frame = (WaterfrontSceneFrame) { 0 };
    boat_cast_evaluate(&view, 3, (BoatVec3) { -3767, 0, -2165 }, (BoatVec3) { 0 }, &frame);
    CHECK(frame.scenery_count > 20 && frame.scenery_count < 60); // The two poles alone.
}

static unsigned painted;
static void fill(void *ctx, BoatRect r, BoatColor color)
{
    (void)color;
    const BoatRect *inside = ctx;
    CHECK(r.x >= inside->x && r.y >= inside->y && r.x + r.width <= inside->x + inside->width
        && r.y + r.height <= inside->y + inside->height);
    ++painted;
}

static void check_portraits(void)
{
    static const BoatUiCanvasOps ops = { .fill_rect = fill };
    BoatRect bounds = { 5, 19, 42, 50 };
    BoatUiCanvas canvas = { .ops = &ops, .ctx = &bounds, .width = 320, .height = 200 };
    for (unsigned i = 0; i < revision.free.cast.person_count; ++i) {
        const BoatFigure figure
            = boat_figure_of(&revision.free.cast, &revision.free.cast.people[i]);
        painted = 0;
        boat_figure_portrait(&canvas, &figure, bounds);
        CHECK(painted > 15);
    }
}

int main(void)
{
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_world_pack_load(&pack, "assets/worlds/lofoten/world.pack", NULL));
    CHECK(boat_plugin_catalog_decode(
        boat_plugin_catalog_find("proteus.village-favours"), &revision, &d));
    const BoatCast *cast = &revision.free.cast;
    CHECK(boat_calls_start(&calls, &revision, &pack.world, &d));
    boat_calls_begin(&calls);
    CHECK(cast->person_count == 3 && boat_calls_cast(&calls).people == 7);
    check_things();
    check_flags();
    check_manners();
    check_portraits();
    // Whoever lies off the quay in front of somebody gets to talk to that very person.
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        for (int n = 0; n < 40; ++n)
            boat_calls_update(&calls, (BoatVec2) { p->spot.x + 14, p->spot.z + 14 }, 0,
                BOAT_WATERBORNE, NULL, .05);
        const BoatPluginQuay *quay = boat_calls_quay(&calls);
        CHECK(quay && !strcmp(boat_calls_place(&calls), p->place));
        CHECK(boat_cast_named(cast, quay->who) == p);
        boat_calls_update(&calls, (BoatVec2) { 1e6f, 0 }, 9, BOAT_WATERBORNE, NULL, .1);
        CHECK(!boat_calls_quay(&calls));
    }
    // In a world where NORDVÅG is somewhere else, there is no Ingrid on the open sea.
    const BoatArchipelagoPlace elsewhere = { "NORDVÅG", { 0, 0 }, 70 };
    const BoatGeneratedWorld other = { .places = &elsewhere, .place_count = 1 };
    CHECK(boat_calls_start(&calls, &revision, &other, &d));
    boat_calls_begin(&calls);
    CHECK(!boat_calls_cast(&calls).people && !boat_calls_cast(&calls).things);
    boat_plugin_revision_release(&revision);
    CHECK(boat_world_pack_leave(&pack));
    puts("village cast: who is there, their manners, their portraits and their things passed");
    return 0;
}
