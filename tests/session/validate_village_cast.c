// The people that the village favours put into the shipped Lofoten: they are all there, a boat can
// lie by them, what they do depends on the boat, and nobody else's world has them.
#include "core/boat_convoy.h"
#include "core/boat_math.h"
#include "plugins/boat_plugin_catalog.h"
#include "render/boat_cast_view.h"
#include "render/boat_figure.h"
#include "render/boat_quay_view.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_calls.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

// The scene of VIEW from a boat at PLAYER, in renderer coordinates.
static void look(const BoatCastView *view, double time, BoatVec3 player, BoatVec3 velocity)
{
    const Boat boat = { .position = { -player.x, player.z },
        .height = player.y,
        .velocity = { -velocity.x, velocity.z } };
    frame = (WaterfrontSceneFrame) { 0 };
    boat_cast_evaluate(view, (BoatWater) { 0 }, time, &boat, &frame);
}

// Only P, with the boat AWAY metres ahead of them at SPEED towards them. The box that is highest.
static float top(const BoatCastPerson *p, double time, float away, float speed)
{
    const BoatCast *cast = &revision.free.cast;
    BoatCastView view = { .cast = cast };
    const size_t who = (size_t)(p - cast->people);
    view.people[who / 64] = UINT64_C(1) << who % 64;
    const BoatVec3 ahead = { -sinf(p->spot.heading), 0, -cosf(p->spot.heading) };
    const BoatVec3 at = { -p->spot.x, p->spot.y, p->spot.z };
    look(&view, time, boat_vec3_add(at, boat_vec3_scale(ahead, away)),
        boat_vec3_scale(ahead, -speed));
    float highest = -INFINITY;
    for (int i = 0; i < frame.scenery_count; ++i) {
        const Transform3D *t = &frame.scenery[i].transform;
        CHECK(isfinite(t->position.x));
        CHECK(t->position.y > p->spot.y - (p->manner == BOAT_CAST_FISHES ? 2.3f : .5f));
        CHECK(hypotf(t->position.x - at.x, t->position.z - at.z)
            < (p->manner == BOAT_CAST_FISHES ? 6 : 3)); // His rod is long.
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

// What leans, leans ahead of whoever has it, whichever way they face.
static void check_leaning(void)
{
    for (float heading = 0; heading < 6; heading += .5f) {
        frame = (WaterfrontSceneFrame) { 0 };
        boat_figure_part(&frame, (BoatVec3) { 0 }, heading, (BoatVec3) { 0, 0, 1 },
            (BoatVec3) { 1, 1, 1 }, (BoatColor) { 0 }, .9f);
        const Transform3D *t = &frame.scenery[0].transform;
        const BoatVec3 top
            = boat_vec3_transform((BoatVec3) { 0, 1, 0 }, boat_mat4_rotate_xyz(t->rotation));
        CHECK(fabsf(top.x - sinf(.9f) * t->position.x) < 1e-4f);
        CHECK(fabsf(top.z - sinf(.9f) * t->position.z) < 1e-4f);
    }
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
    // Who sits is lower than who stands, and still moves a little.
    CHECK(top(person("ingrid seated"), 1, 30, 0) < top(person("ingrid"), 1, 30, 0) - .2f);
    CHECK(top(person("agda asleep"), 1, 30, 0) < top(person("agda"), 1, 30, 0));
    CHECK(top(person("halvard upright"), 1, 30, 0) > top(halvard, 1, 30, 0));
    // Who dances leaves the ground, whoever looks; who rows sits, and pulls.
    BoatCastPerson *busy = &revision.free.cast.people[halvard - revision.free.cast.people];
    const BoatCastPerson before = *busy;
    const float seated = top(busy, 1, 30, 0);
    busy->manner = BOAT_CAST_DANCES;
    CHECK(restless(busy, 100, 0) > .15f && restless(busy, 10, 0) > .15f);
    busy->manner = BOAT_CAST_ROWS;
    CHECK(restless(busy, 100, 0) > .02f && top(busy, 1, 30, 0) < seated + .5f);
    *busy = before;
    // Everybody is drawn, whether a boat is there or not.
    for (unsigned i = 0; i < revision.free.cast.person_count; ++i) {
        if (revision.free.cast.people[i].aboard[0])
            continue;
        top(&revision.free.cast.people[i], 1, 100, 0);
        CHECK(frame.scenery_count > 8 && frame.scenery_count < 60);
        top(&revision.free.cast.people[i], 1, 12, 3);
        CHECK(frame.scenery_count > 8 && frame.scenery_count < 60);
    }
    // The ones further off than anybody sees cost nothing.
    top(cook, 1, 700, 0);
    CHECK(!frame.scenery_count);
}

static void check_things(void)
{
    const BoatCast *cast = &revision.free.cast;
    unsigned hidden = 0, early = 0;
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        const bool out = boat_cast_has(&calls.cast, i); // Nothing has happened yet.
        CHECK(out || t->hidden);
        early += out && t->hidden;
        hidden += t->hidden;
        BoatCastView view = { .cast = cast };
        view.things[i / 64] = UINT64_C(1) << i % 64;
        look(&view, 0, (BoatVec3) { -t->spot.x, 0, t->spot.z }, (BoatVec3) { 0 });
        // What is aboard goes with its boat, and there is none here.
        CHECK(frame.scenery_count == (t->aboard[0] ? 0 : t->boxes.count));
        for (int k = 0; k < frame.scenery_count; ++k)
            CHECK(frame.scenery[k].transform.position.y > t->spot.y - .5f);
    }
    // What is on and by the cod, and a cloth over a chair.
    CHECK(hidden && hidden < cast->thing_count && early == 3);
}

// Whether the triangle that number I of the shipped scenery is inside CLEARING.
static bool held(const WaterfrontClearing *clearing, size_t i)
{
    const BoatVec3 *v = pack.scenery.vertices;
    const unsigned int *n = pack.scenery.triangles[i].vertices;
    return waterfront_clearing_holds(clearing, v[n[0]], v[n[1]], v[n[2]]);
}

// The cod is part of the world: while it is away nobody draws it, and its posts still stand.
static void check_clearing(void)
{
    const BoatCast *cast = &revision.free.cast;
    WaterfrontClearing clearings[WATERFRONT_CLEARINGS];
    CHECK(!boat_cast_clearings(&calls.cast, clearings));
    unsigned hooks = 0;
    while (hooks < cast->thing_count && strcmp(cast->things[hooks].id, "hooks"))
        ++hooks;
    CHECK(hooks < cast->thing_count);
    BoatCastView view = { .cast = cast };
    view.things[hooks / 64] = UINT64_C(1) << hooks % 64;
    CHECK(boat_cast_clearings(&view, clearings) == 1);
    const BoatCastSpot *at = &cast->things[hooks].spot;
    unsigned inside = 0, near = 0;
    for (size_t i = 0; i < (size_t)pack.scenery.triangle_count; ++i) {
        const bool in = held(clearings, i);
        inside += in;
        bool high = false;
        for (int k = 0; k < 3; ++k) {
            const BoatVec3 p = pack.scenery.vertices[pack.scenery.triangles[i].vertices[k]];
            CHECK(!in || p.y > at->y + 3.9f);
            high = high || (hypotf(-p.x - at->x, p.z - at->z) < 2.5f && p.y > at->y + 5);
        }
        near += high && !in;
    }
    CHECK(inside > 100 && inside < 600
        && near == 16); // Some twenty boxes, and the sides of two posts.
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
    look(&view, 3, (BoatVec3) { -3767, 0, -2165 }, (BoatVec3) { 0 });
    CHECK(frame.scenery_count > 20 && frame.scenery_count < 100); // The two poles alone.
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

// The long story is told only where all its villages have people, and this is that world.
static void check_story(void)
{
    static const char state[]
        = "return { init = function(c) return { heard = {}, regard = {}, count = 9, fleet = true,"
          "done = { exhibition = true, picture = true, wrote = true, herring = true, letter = true "
          "},"
          "tale = { seen = {}, asked = {} } }, {} end, update = function(c, s) return s, {} end }";
    static BoatPluginObjective kept;
    BoatPluginDiagnostic d = { 0 };
    kept = (BoatPluginObjective) { .generation = 1,
        .rng = 5,
        .places_enabled = true,
        .state_version = revision.manifest.state_version };
    CHECK(boat_plugin_objective_step(
              &kept, state, sizeof(state) - 1, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_calls_start(&calls, &revision, &pack.world, &d));
    calls.objective = kept;
    boat_calls_begin(&calls);
    const BoatCast *cast = &revision.free.cast;
    const unsigned rod = (unsigned)(person("man with a rod") - cast->people);
    const unsigned rested = (unsigned)(person("postman") - cast->people);
    const BoatCastSpot *spot = &cast->people[rod].spot;
    for (int n = 0; n < 40; ++n)
        boat_calls_update(&calls, (BoatVec2) { spot->x, spot->z }, 0, BOAT_WATERBORNE, NULL, .05);
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    CHECK(quay && !strcmp(quay->rows[0].id, "tale_postman"));
    CHECK(calls.cast.people[0] >> rod & 1 && !(calls.cast.people[0] >> rested & 1));
    calls.open = true;
    calls.selected = 0;
    boat_calls_input(&calls, (BoatCallsInput) { .confirm = true });
    quay = boat_calls_quay(&calls);
    CHECK(quay && boat_cast_named(cast, quay->who) == &cast->people[rested]);
    CHECK(!(calls.cast.people[0] >> rod & 1) && calls.cast.people[0] >> rested & 1);
}

// What is aboard goes with its boat, a lamp shines after dark, and a load presses a boat down.
static void check_afloat(void)
{
    BoatCast cast;
    CHECK(boat_cast_create(&cast, 0, 2, 0, 1, 1));
    cast.box_count = 1;
    cast.boxes[0] = (BoatCastBox) { .size = { 1, 1, 1 }, .glows = true };
    cast.thing_count = 2;
    strcpy(cast.things[0].aboard, "lent");
    strcpy(cast.things[1].aboard, "skiff");
    for (unsigned i = 0; i < 2; ++i) {
        cast.things[i].boxes = (BoatCastBoxes) { 0, 1 };
        cast.things[i].sinks = .2f;
        cast.things[i].spot.z = 2; // Ahead.
    }
    cast.boat_count = 1;
    strcpy(cast.boats[0].id, "skiff");
    cast.boats[0].look = boat_model_preset(BOAT_MODEL_SKIFF);
    BoatCastAfloat afloat[BOAT_CAST_BOATS]
        = { { .shown = true, .hull = 1, .position = { 30, 0 } } };
    afloat[0].heading = BOAT_PI / 2; // East, which is towards -X here.
    BoatCastView view = { .cast = &cast, .things = { 3 }, .here = { 1 }, .afloat = afloat };
    look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(frame.scenery_count == 1 && frame.harbor.berth_count == 1 && frame.harbor.visible[0]);
    CHECK(fabsf(frame.scenery[0].transform.position.x + 32) < .1f);
    const float laden = frame.harbor.boats[0].position.y;
    view.sails = "own";
    look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(frame.scenery_count == 1);
    view.sails = "lent";
    look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(frame.scenery_count == 2 && fabsf(frame.scenery[0].transform.position.z + 2) < .1f);
    boat_cast_glow(&frame);
    CHECK(!frame.scenery[0].emissive && !frame.scenery[1].emissive);
    frame.lighting.window_light = 1;
    boat_cast_glow(&frame);
    CHECK(frame.scenery[0].emissive && frame.scenery[1].emissive);
    // It lights what is near it, warmly, and nothing further off, nor anything by day.
    for (int day = 0; day < 2; ++day) {
        look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
        const BoatVec3 lamp = frame.scenery[0].transform.position;
        frame.scenery_count = 3;
        for (int i = 1; i < 3; ++i) {
            frame.scenery[i] = frame.scenery[0];
            frame.scenery[i].glows = false;
            frame.scenery[i].color = (BoatColor) { 200, 200, 200, 255 };
            frame.scenery[i].transform.position.x = lamp.x + (i == 1 ? 2 : 40);
        }
        frame.lighting.window_light = day ? 0 : 1;
        boat_cast_glow(&frame);
        const BoatColor lit = frame.scenery[1].color;
        CHECK(frame.scenery[1].emissive == !day && !frame.scenery[2].emissive);
        CHECK(day ? lit.b == 200 : lit.r > 120 && lit.r > lit.g && lit.g > lit.b);
        CHECK(frame.scenery[2].color.b == 200);
    }
    view.things[0] = 0;
    look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(fabsf(frame.harbor.boats[0].position.y - laden - .2f) < 1e-4f);
    // Away it keeps its hull slot; in a world without its places it has none.
    afloat[0].shown = false;
    look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(frame.harbor.berth_count == 1 && !frame.harbor.visible[0]);
    view.here[0] = 0;
    look(&view, 0, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(!frame.harbor.berth_count);
    boat_cast_release(&cast);
}

// Five hundred boats with somebody in each, 64 of them awake and twenty of those near enough for
// one to see who it is: what it costs to draw them, and that nobody else is drawn.
static void check_inhabited(void)
{
    enum { MANY = 500, NEAR = 20, FRAMES = 200 };
    const BoatCast *own = &revision.free.cast;
    BoatCast cast;
    static BoatCastAfloat afloat[BOAT_CAST_BOATS];
    CHECK(boat_cast_create(&cast, MANY, 0, 0, MANY, (unsigned)own->box_count));
    memcpy(cast.boxes, own->boxes, own->box_count * sizeof(*cast.boxes));
    cast.box_count = own->box_count;
    cast.person_count = cast.boat_count = MANY;
    BoatCastView view = { .cast = &cast, .afloat = afloat };
    memset(view.here, 255, sizeof(view.here));
    memset(view.people, 255, sizeof(view.people));
    unsigned hull = 0;
    for (unsigned i = 0; i < MANY; ++i) {
        BoatCastBoat *b = &cast.boats[i];
        BoatCastPerson *p = &cast.people[i];
        snprintf(b->id, sizeof(b->id), "boat %u", i);
        b->look = boat_model_preset(BOAT_MODEL_SKIFF);
        *p = own->people[i % own->person_count];
        snprintf(p->aboard, sizeof(p->aboard), "boat %u", i);
        p->place[0] = 0;
        p->spot = (BoatCastSpot) { 0 };
        const bool awake = i % 7 == 0 && hull < BOAT_CONVOY_AWAKE;
        hull += awake;
        afloat[i] = (BoatCastAfloat) { .shown = true,
            .hull = (unsigned char)(awake ? hull : 0),
            .position = { !awake  ? 3000
                    : hull > NEAR ? 700
                                  : 20.f * (float)hull,
                20 } };
    }
    CHECK(hull == BOAT_CONVOY_AWAKE);
    const clock_t started = clock();
    for (int n = 0; n < FRAMES; ++n)
        look(&view, n * .016, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    const double spent = 1000. * (double)(clock() - started) / CLOCKS_PER_SEC / FRAMES;
    unsigned visible = 0;
    for (int i = 0; i < frame.harbor.berth_count; ++i)
        visible += frame.harbor.visible[i];
    CHECK(frame.harbor.berth_count == BOAT_CONVOY_AWAKE && visible == BOAT_CONVOY_AWAKE);
    const int parts = frame.scenery_count;
    CHECK(parts > NEAR);
    for (unsigned i = 0; i < MANY; ++i) // Asleep, all those far away: as many people as before.
        if (!afloat[i].hull)
            afloat[i].position = (BoatVec2) { 50, 50 };
    look(&view, FRAMES * .016, (BoatVec3) { 0 }, (BoatVec3) { 0 });
    CHECK(frame.scenery_count == parts);
    printf("%d boats, %u awake, %d near: %.3f ms a picture, %d parts\n", MANY, hull, NEAR, spent,
        parts);
    boat_cast_release(&cast);
}

// Everyday life keeps its hours: whoever is indoors comes out while the player is elsewhere.
static void check_hours(void)
{
    const unsigned polisher = (unsigned)(person("the polisher") - revision.free.cast.people);
    const unsigned fisher = (unsigned)(person("early fisher") - revision.free.cast.people);
    const BoatVec2 pier = { 4080, 2950 }, away = { 3000, 2000 };
    const struct {
        int hour;
        BoatVec2 player;
        bool polishes, fishes;
    } day[] = {
        { 9, pier, true, true }, // As the world has it when one comes there.
        { 20, pier, true, true }, // Nobody vanishes before one's eyes.
        { 20, away, false, false },
        { 5, pier, false, false },
        { 5, away, false, true },
        { 8, away, true, true },
        { 14, away, true, false },
    };
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_calls_start(&calls, &revision, &pack.world, &d));
    for (unsigned i = 0; i < sizeof(day) / sizeof(*day); ++i) {
        const int since = (day[i].hour - BOAT_START_HOUR + 24) % 24;
        boat_calls_set_world_tick(&calls, (uint64_t)since * BOAT_HOUR_TICKS, false);
        if (!i)
            boat_calls_begin(&calls);
        boat_calls_update(&calls, day[i].player, 9, BOAT_WATERBORNE, NULL, .1);
        const BoatCastView view = boat_calls_cast(&calls);
        CHECK(boat_cast_here(&view, polisher) == day[i].polishes);
        CHECK(boat_cast_here(&view, fisher) == day[i].fishes);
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
    // Ten people are there from the start; the others are how they are later on.
    static const char *const first[] = { "ingrid", "cook", "halvard", "tore", "agda", "vicar",
        "harbour master", "his wife", "ragna", "man with a rod" };
    uint64_t there = 0;
    for (int i = 0; i < 10; ++i)
        there |= UINT64_C(1) << (person(first[i]) - cast->people);
    // Besides those who steer the boats that work.
    CHECK(cast->person_count > 14);
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastView view = boat_calls_cast(&calls);
        const BoatCastPerson *p = &cast->people[i];
        const bool steers = strstr(p->id, " crew") && !p->hidden;
        const bool everyday = !p->hidden && !boat_cast_always(p->hours);
        CHECK(boat_cast_here(&view, i) == (steers || everyday || (i < 64 && there >> i & 1)));
    }
    check_things();
    check_clearing();
    check_flags();
    check_leaning();
    check_manners();
    check_portraits();
    check_afloat();
    check_inhabited();
    // Whoever lies off the quay in front of somebody gets to talk to that very person.
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if (i >= 64 || !(there >> i & 1))
            continue;
        for (int n = 0; n < 40; ++n)
            boat_calls_update(&calls,
                (BoatVec2) { p->spot.x + 14 * sinf(p->spot.heading),
                    p->spot.z - 14 * cosf(p->spot.heading) },
                0, BOAT_WATERBORNE, NULL, .05);
        const BoatPluginQuay *quay = boat_calls_quay(&calls);
        CHECK(quay && !strcmp(boat_calls_place(&calls), p->place));
        const BoatCastPerson *speaker = boat_cast_named(cast, quay->who);
        CHECK(speaker == p || (!strcmp(p->id, "his wife") && speaker == person("harbour master")));
        boat_calls_update(&calls, (BoatVec2) { 1e6f, 0 }, 9, BOAT_WATERBORNE, NULL, .1);
        CHECK(!boat_calls_quay(&calls));
    }
    check_story();
    check_hours();
    // In a world where NORDVÅG is somewhere else, there is no Ingrid on the open sea.
    const BoatArchipelagoPlace elsewhere = { "NORDVÅG", { 0, 0 }, 70 };
    const BoatGeneratedWorld other = { .places = &elsewhere, .place_count = 1 };
    CHECK(boat_calls_start(&calls, &revision, &other, &d));
    boat_calls_begin(&calls);
    CHECK(!boat_calls_cast(&calls).people[0] && !boat_calls_cast(&calls).things[0]);
    printf("of the cast's limits it uses: people %u of %d, things %u of %d, boats %u of %d, "
           "flags %u of %d, boxes %u of %d\n",
        cast->person_count, BOAT_CAST_PEOPLE, cast->thing_count, BOAT_CAST_THINGS, cast->boat_count,
        BOAT_CAST_BOATS, cast->flag_count, BOAT_CAST_FLAGS, cast->box_count, BOAT_CAST_BOXES);
    boat_plugin_revision_release(&revision);
    CHECK(boat_world_pack_leave(&pack));
    puts("village cast: who is there, their manners, their portraits and their things passed");
    return 0;
}
