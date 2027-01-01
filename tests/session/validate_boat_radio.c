#include "session/boat_radio_log.h"
#include "session/boat_radio_quips.h"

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

static bool starts(const char *text, const char *with)
{
    return !strncmp(text, with, strlen(with));
}

static void quip(const char *line)
{
    assert(line[0] && strlen(line) <= BOAT_RADIO_QUIP && strchr(".?!", line[strlen(line) - 1]));
    for (const char *c = line; *c; ++c)
        assert(*c >= ' ' && *c < 127);
}

// Every line fits a call with the longest name and reading, in the caption and in the voice.
static void quips(void)
{
    const BoatArchipelagoPlace place = { "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDE", { 0, 0 }, 65 };
    BoatGeneratedWorld world = { .places = &place, .place_count = 1 };
    BoatMapDescription map = { .generated = &world };
    world.map = &map;
    for (unsigned pick = 0; pick < 40; ++pick) {
        quip(boat_radio_capsize_quip(pick));
        quip(boat_radio_landing_quip(pick));
        for (unsigned hour = 0; hour < 24; ++hour)
            for (unsigned knots = 0; knots < 60; knots += 6) {
                quip(boat_radio_arrival_quip(knots, hour, pick));
                quip(boat_radio_report_quip(knots, hour, pick));
                const float speed = (float)knots / 1.94384449f, clock = (float)hour + .963f;
                BoatRadio r = { .arrivals = pick, .reports = pick };
                boat_radio_arrivals(
                    &r, &map, place.position, speed, clock, (BoatStandings) { 0 }, 0);
                const BoatRadioMessage *m = boat_radio_update(&r, 0);
                const char *line = boat_radio_arrival_quip(knots, hour, pick);
                assert(m && strstr(m->text, line) && strstr(m->spoken_text, line));
            }
    }
}

static void antics(void)
{
    BoatRadio r = { 0 };
    boat_radio_antics(&r, BOAT_WATERBORNE, 0);
    boat_radio_antics(&r, BOAT_AIRBORNE, 1);
    boat_radio_antics(&r, BOAT_LANDING, 1.5); // A hop.
    assert(!boat_radio_update(&r, 1.5));
    boat_radio_antics(&r, BOAT_AIRBORNE, 2);
    boat_radio_antics(&r, BOAT_AIRBORNE, 3);
    assert(!boat_radio_update(&r, 3));
    boat_radio_antics(&r, BOAT_LANDING, 3.5);
    assert(!strcmp(boat_radio_update(&r, 3.5)->text, boat_radio_landing_quip(0)));
    boat_radio_antics(&r, BOAT_CAPSIZED, 20);
    boat_radio_antics(&r, BOAT_CAPSIZED, 21);
    assert(!strcmp(boat_radio_update(&r, 21)->text, boat_radio_capsize_quip(1)));
    assert(!r.count);
    boat_radio_antics(&r, BOAT_WATERBORNE, 30);
    boat_radio_antics(&r, BOAT_CAPSIZED, 31); // Too soon to be funny.
    assert(!boat_radio_update(&r, 31));
}

// What a package has to say waits for its turn, and a package cannot fill the channel.
static void said(void)
{
    BoatRadio r = { 0 };
    assert(boat_radio_report(&r, 0, 12, 0) && boat_radio_update(&r, 0));
    assert(boat_radio_say(&r, "In Skj\xc3\xa6rvik?", 1) && !boat_radio_say(&r, "Two.", 1));
    assert(!strstr(boat_radio_update(&r, 1)->text, "rvik"));
    const BoatRadioMessage *m = boat_radio_update(&r, 30);
    assert(m && !strcmp(m->text, "In Skj\xc3\xa6rvik?") && !strcmp(m->spoken_text, "In Shairvik?"));
    assert(!boat_radio_say(&r, "Three.", 39) && boat_radio_say(&r, "Four.", 41));
    assert(!boat_radio_say(&r, "", 60));
    // An answer takes the place of the one before, said or still waiting, and lets others finish.
    BoatRadio a = { 0 };
    assert(boat_radio_say(&a, "News.", 1) && !strcmp(boat_radio_update(&a, 1)->text, "News."));
    assert(boat_radio_answer(&a, "One?", false, 2) && boat_radio_answer(&a, "Two?", true, 2.1));
    assert(a.count == 1 && !strcmp(boat_radio_update(&a, 2.2)->text, "News."));
    assert(!strcmp(boat_radio_update(&a, 5.1)->text, "Two?") && a.current.silent);
    assert(boat_radio_answer(&a, "Three?", false, 5.2));
    assert(!strcmp(boat_radio_update(&a, 5.2)->text, "Three?") && !a.count);

    // In a language that the voice cannot read it is only shown, now and when heard again.
    r = (BoatRadio) { .foreign = true };
    assert(boat_radio_say(&r, "Vad ska en fisk med ett frim\xc3\xa4rke till?", 0));
    m = boat_radio_update(&r, 0);
    assert(m && m->silent && strstr(m->text, "fisk") && !m->spoken_text[0]);
    assert(boat_radio_replay(&r, 1) && r.current.silent);
}

static void norwegian(void)
{
    static const char *const words[][2] = { { "GJESTEHAVN", "Yestehown" },
        { "HAVNHOLMEN", "Hownholmen" }, { "In Skj\xc3\xa6rvik that is", "In Shairvik that is" },
        { "NORDV\xc3\x85G", "Nordvoag" }, { "\xc3\x85S", "Oas" },
        { "I'm misjudged. Two", "I'm misjudged. Two" }, { "", "" } };
    char out[64];
    for (unsigned i = 0; i < sizeof(words) / sizeof(*words); ++i) {
        boat_radio_speak(out, sizeof(out), words[i][0]);
        assert(!strcmp(out, words[i][1]));
    }
    boat_radio_speak(out, 6, "GJESTEHAVN");
    assert(!strcmp(out, "Yeste"));
    // What a village has to say is spoken the same way.
    const BoatArchipelagoPlace place = { "GJESTEHAVN", { 0, 0 }, 65 };
    BoatGeneratedWorld world = { .places = &place, .place_count = 1 };
    BoatMapDescription map = { .generated = &world };
    world.map = &map;
    const BoatPlaceStanding known
        = { .name = "GJESTEHAVN", .radio = "In Skj\xc3\xa6rvik they wave." };
    BoatRadio r = { 0 };
    boat_radio_arrivals(&r, &map, place.position, 0, 12, (BoatStandings) { &known, 1 }, 0);
    const BoatRadioMessage *m = boat_radio_update(&r, 0);
    assert(m && strstr(m->text, "GJESTEHAVN") && strstr(m->text, "Skj\xc3\xa6rvik"));
    assert(starts(m->spoken_text, "Welcome to Yestehown, skipper."));
    assert(strstr(m->spoken_text, " In Shairvik they wave."));
}

static void approaches(void)
{
    const BoatArchipelagoPlace places[]
        = { { "SALTVIK", { 0, 0 }, 65 }, { "LÅNGÖ", { 500, 0 }, 75 } };
    BoatGeneratedWorld world = { .places = places, .place_count = 2, .spawn = { -150, 0 } };
    BoatMapDescription map = { .generated = &world };
    world.map = &map;
    BoatRadio quiet = { 0 }; // Opened there: nothing until the boat has been away.
    boat_radio_begin(&quiet, &map, world.spawn);
    boat_radio_arrivals(&quiet, &map, world.spawn, 0, 12, (BoatStandings) { 0 }, 0);
    assert(!boat_radio_update(&quiet, 0));
    boat_radio_arrivals(&quiet, &map, (BoatVec2) { -400, 0 }, 9, 12, (BoatStandings) { 0 }, 60);
    assert(!boat_radio_update(&quiet, 60));
    boat_radio_arrivals(&quiet, &map, world.spawn, 9, 12, (BoatStandings) { 0 }, 90);
    assert(boat_radio_update(&quiet, 90));
    boat_radio_begin(&quiet, NULL, world.spawn);
    BoatRadio r = { 0 };
    boat_radio_arrivals(&r, &map, world.spawn, 0, 24, (BoatStandings) { 0 }, 0);
    const BoatRadioMessage *m = boat_radio_update(&r, 0);
    assert(m && starts(m->text, "Welcome to SALTVIK, skipper. 00:00, 0 knots. "));
    assert(strstr(m->spoken_text, "Saltvik") && strstr(m->spoken_text, "twelve a.m."));
    boat_radio_arrivals(&r, &map, places[0].position, 0, 18, (BoatStandings) { 0 }, 70);
    assert(!boat_radio_update(&r, 70));
    boat_radio_arrivals(&r, &map, (BoatVec2) { 425, 0 }, 0.5f, 13.09f, (BoatStandings) { 0 }, 71);
    m = boat_radio_update(&r, 71);
    assert(m && starts(m->text, "Welcome to LÅNGÖ, skipper. 13:05, 1 knot. "));
    assert(strstr(m->spoken_text, "Loango") && strstr(m->spoken_text, "one oh five p.m."));
    boat_radio_arrivals(&r, &map, (BoatVec2) { 390, 0 }, 0, 0, (BoatStandings) { 0 }, 80);
    boat_radio_arrivals(&r, &map, places[1].position, 0, 0, (BoatStandings) { 0 }, 81);
    assert(!boat_radio_update(&r, 81)); // Still cooling down.
    boat_radio_arrivals(&r, &map, (BoatVec2) { 400, 0 }, 0, 0, (BoatStandings) { 0 }, 150);
    boat_radio_arrivals(&r, &map, places[1].position, 0, 0, (BoatStandings) { 0 }, 151);
    assert(!boat_radio_update(&r, 151)); // Still in the buffer.
    boat_radio_arrivals(&r, &map, (BoatVec2) { 390, 0 }, 0, 0, (BoatStandings) { 0 }, 152);
    boat_radio_arrivals(&r, &map, places[1].position, 6, 12, (BoatStandings) { 0 }, 153);
    assert(strstr(boat_radio_update(&r, 153)->spoken_text, "twelve knots"));
    // Where the people have something to say about us, Pip says that.
    const BoatPlaceStanding known[] = { { .name = "SALTVIK" },
        { .name = "LÅNGÖ", .regard = 3, .radio = "They are waving already." } };
    for (int friend = 0; friend < 2; ++friend) {
        BoatRadio met = { 0 };
        boat_radio_arrivals(
            &met, &map, places[friend].position, 0, 12, (BoatStandings) { known, 2 }, 0);
        m = boat_radio_update(&met, 0);
        assert(m && (strstr(m->text, "0 knots. They are waving already.") != NULL) == friend);
        assert((strstr(m->spoken_text, "waving") != NULL) == friend);
    }
    boat_radio_arrivals(&r, &map, world.spawn, 0, 0, (BoatStandings) { 0 }, 0);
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
                assert(strstr(m->spoken_text, "nine oh one a.m."));
        }
    }
}

static void arrivals(const BoatGeneratedWorld *world)
{
    assert(world->place_count > 0);
    for (size_t i = 0; i < world->place_count; ++i) {
        const BoatArchipelagoPlace *p = &world->places[i];
        BoatRadio r = { 0 };
        boat_radio_arrivals(&r, world->map, p->position, 0, 0, (BoatStandings) { 0 }, 0);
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
    quips();
    antics();
    said();
    norwegian();
    approaches();
    BoatRadio r = { 0 };
    boat_radio_arrivals(&r, NULL, (BoatVec2) { 0 }, 0, 0, (BoatStandings) { 0 }, 0);
    assert(!boat_radio_update(&r, 0));
    assert(boat_radio_report(&r, 10, NAN, 0));
    assert(strstr(boat_radio_update(&r, 0)->text, "12:00, 19 knots."));
    arrivals(&boat_archipelago_world);
    return 0;
}
