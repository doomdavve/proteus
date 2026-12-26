#include "session/boat_radio_log.h"

#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "scenery/boat_world_pack.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void queue(void)
{
    BoatRadio r = { 0 };
    BoatRadioMessage ambient = { .text = "Hello", .coalesce_key = 44, .min_cooldown = 20 };
    BoatRadioMessage urgent = { .text = "Bridge", .priority = BOAT_RADIO_URGENT };
    BoatRadioMessage story = { .text = "First", .priority = BOAT_RADIO_STORY };
    assert(!boat_radio_replay(&r, 0));
    assert(boat_radio_enqueue(&r, &ambient, 1));
    assert(!boat_radio_enqueue(&r, &ambient, 1));
    assert(boat_radio_update(&r, 1) && r.serial == 1 && r.until == 5);
    boat_radio_bind(&r, 1.5, 6);
    assert(r.until == 8);
    assert(!boat_radio_enqueue(&r, &ambient, 2));
    assert(boat_radio_enqueue(&r, &story, 2));
    story.text[0] = 'B';
    assert(boat_radio_enqueue(&r, &story, 2));
    assert(boat_radio_update(&r, 2)->text[0] == 'H');
    assert(boat_radio_enqueue(&r, &urgent, 3));
    assert(boat_radio_update(&r, 3)->priority == BOAT_RADIO_URGENT);
    assert(boat_radio_update(&r, 7)->text[0] == 'F');
    assert(boat_radio_enqueue(&r, &urgent, 8));
    assert(boat_radio_update(&r, 8)->text[0] == 'F');
    assert(boat_radio_update(&r, 11)->text[0] == 'B' && r.current.priority == BOAT_RADIO_URGENT);
    assert(boat_radio_update(&r, 15)->priority == BOAT_RADIO_STORY);
    assert(!boat_radio_update(&r, 19));
    assert(!boat_radio_enqueue(&r, &ambient, 20));
    assert(boat_radio_enqueue(&r, &ambient, 21));
    assert(boat_radio_replay(&r, 21) && r.serial == 6);
    assert(boat_radio_update(&r, 21)->priority == BOAT_RADIO_STORY);
    assert(boat_radio_update(&r, 25)->priority == BOAT_RADIO_AMBIENT);
    assert(!boat_radio_update(&r, 0) && !boat_radio_replay(&r, 0));

    assert(boat_radio_enqueue(&r, &ambient, 1));
    for (unsigned i = 1; i < BOAT_RADIO_QUEUE; ++i)
        assert(boat_radio_enqueue(&r, &story, 1));
    assert(boat_radio_enqueue(&r, &urgent, 1));
    assert(!boat_radio_enqueue(&r, &urgent, 1));
    assert(boat_radio_update(&r, 1)->priority == BOAT_RADIO_URGENT);
    for (unsigned i = 1; i < BOAT_RADIO_QUEUE; ++i)
        assert(boat_radio_update(&r, r.until)->priority == BOAT_RADIO_STORY);
}

static void approaches(void)
{
    const BoatArchipelagoPlace places[]
        = { { "SALTVIK", { 0, 0 }, 65 }, { "LÅNGÖ", { 500, 0 }, 75 } };
    BoatGeneratedWorld world = { .places = places, .place_count = 2, .spawn = { -150, 0 } };
    BoatMapDescription map = { .generated = &world };
    world.map = &map;
    BoatRadio r = { 0 };
    boat_radio_arrivals(&r, &map, world.spawn, 0, 24, 0);
    const BoatRadioMessage *m = boat_radio_update(&r, 0);
    assert(m && !strcmp(m->text, "Welcome to SALTVIK, skipper. 00:00, 0 knots."));
    assert(strstr(m->spoken_text, "Saltvik") && strstr(m->spoken_text, "twelve a.m."));
    boat_radio_arrivals(&r, &map, places[0].position, 0, 18, 70);
    assert(!boat_radio_update(&r, 70));
    boat_radio_arrivals(&r, &map, (BoatVec2) { 425, 0 }, 0.5f, 13.09f, 71);
    m = boat_radio_update(&r, 71);
    assert(m && !strcmp(m->text, "Welcome to LÅNGÖ, skipper. 13:05, 1 knot."));
    assert(strstr(m->spoken_text, "Lango") && strstr(m->spoken_text, "one oh five p.m."));
    boat_radio_arrivals(&r, &map, (BoatVec2) { 390, 0 }, 0, 0, 80);
    boat_radio_arrivals(&r, &map, places[1].position, 0, 0, 81);
    assert(!boat_radio_update(&r, 81)); // Still cooling down.
    boat_radio_arrivals(&r, &map, (BoatVec2) { 400, 0 }, 0, 0, 150);
    boat_radio_arrivals(&r, &map, places[1].position, 0, 0, 151);
    assert(!boat_radio_update(&r, 151)); // Still in the buffer.
    boat_radio_arrivals(&r, &map, (BoatVec2) { 390, 0 }, 0, 0, 152);
    boat_radio_arrivals(&r, &map, places[1].position, 6, 12, 153);
    assert(strstr(boat_radio_update(&r, 153)->spoken_text, "twelve knots"));
    boat_radio_arrivals(&r, &map, world.spawn, 0, 0, 0);
    assert(boat_radio_update(&r, 0)->coalesce_key == 1);
}

static void clock_boundaries(void)
{
    const unsigned step = BOAT_HOUR_TICKS / 60;
    for (unsigned boundary = step; boundary <= 24 * BOAT_HOUR_TICKS; boundary += step) {
        for (unsigned tick = boundary - 1; tick <= boundary + 1; ++tick) {
            unsigned local = boat_local_tick(tick);
            unsigned minutes = local * 60 / BOAT_HOUR_TICKS;
            char expected[16];
            snprintf(expected, sizeof(expected), "%02u:%02u", minutes / 60, minutes % 60);
            BoatRadio r = { 0 };
            assert(boat_radio_report(&r, 0, (float)local / BOAT_HOUR_TICKS, 0));
            const BoatRadioMessage *m = boat_radio_update(&r, 0);
            assert(m && strstr(m->text, expected));
            if (tick == step)
                assert(strstr(m->spoken_text, "twelve oh one p.m."));
        }
    }
}

static void arrivals(const BoatGeneratedWorld *world)
{
    assert(world->place_count > 0);
    for (size_t i = 0; i < world->place_count; ++i) {
        const BoatArchipelagoPlace *p = &world->places[i];
        BoatRadio r = { 0 };
        boat_radio_arrivals(&r, world->map, p->position, 0, 0, 0);
        const BoatRadioMessage *m = boat_radio_update(&r, 0);
        assert(m && strstr(m->text, p->name));
    }
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        static BoatWorldPack pack;
        assert(boat_world_pack_load(&pack, argv[1], NULL));
        arrivals(&pack.world);
        assert(boat_world_pack_leave(&pack));
        return 0;
    }
    clock_boundaries();
    queue();
    approaches();
    BoatRadio r = { 0 };
    boat_radio_arrivals(&r, NULL, (BoatVec2) { 0 }, 0, 0, 0);
    assert(!boat_radio_update(&r, 0));
    assert(boat_radio_report(&r, 10, NAN, 0));
    assert(strstr(boat_radio_update(&r, 0)->text, "12:00, 19 knots."));
    arrivals(&boat_archipelago_world);
    return 0;
}
