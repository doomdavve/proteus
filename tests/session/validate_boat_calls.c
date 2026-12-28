// Calling at a place: when the boat counts as lying there, and the bundled villagers' talk.
#include "plugins/boat_plugin_catalog.h"
#include "session/boat_calls.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "calls check failed at %d: %s\n", __LINE__, #condition);               \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

// East is -X. NORDVAG lies 3 km north-east of HAMNHOLM; HOLMEN is a made-up name; BADHUS is empty.
static const BoatArchipelagoPlace places[]
    = { { "HAMNHOLM", { 0, 0 }, 70 }, { "NORDVAG", { -2100, 2100 }, 70 },
          { "HOLMEN", { 6000, 0 }, 70 }, { "BADHUS", { 0, -500 }, 60 } };
static const BoatArchipelagoResident residents[] = { { .start = { 90, 2, 10 } },
    { .start = { -2000, 2, 2100 } }, { .start = { 6050, 2, 0 } }, { .start = { 0, 2, 5000 } } };
static BoatGeneratedWorld world;
static BoatPluginRevision revision;
static BoatExplored explored;
static BoatCalls calls;

static void lie(BoatVec2 at, float speed, double seconds)
{
    for (double t = 0; t < seconds; t += .05)
        boat_calls_update(&calls, at, speed, &explored, .05);
}

static void press(BoatCallsInput input) { CHECK(boat_calls_input(&calls, input)); }

static void check_calling(void)
{
    BoatPluginDiagnostic d = { 0 };
    CHECK(!boat_calls_start(&calls, NULL, &world, NULL) && !boat_calls_place(&calls));
    CHECK(boat_calls_start(&calls, &revision, &world, &d));
    CHECK(calls.place_count == 4 && calls.places[1].east == 2100 && calls.places[1].north == 2100);
    CHECK(calls.places[0].people == 1 && calls.places[2].people == 1 && !calls.places[3].people);

    CHECK(!boat_calls_input(&calls, (BoatCallsInput) { .toggle = true }));
    lie((BoatVec2) { 10, 10 }, 4, 5); // Passing through is not a call.
    lie((BoatVec2) { 200, 200 }, 0, 5); // Nor is lying still out at sea.
    lie((BoatVec2) { 10, 10 }, .3f, .5);
    CHECK(!boat_calls_place(&calls));
    lie((BoatVec2) { 10, 10 }, .3f, 1);
    CHECK(boat_calls_place(&calls) && !strcmp(boat_calls_place(&calls), "HAMNHOLM"));
    CHECK(boat_calls_quay(&calls) && !calls.open);
    // Drifting about the edge keeps the call; going away ends it, menu and all.
    lie((BoatVec2) { 80, 0 }, 3, 1);
    press((BoatCallsInput) { .toggle = true });
    CHECK(calls.open);
    lie((BoatVec2) { 95, 0 }, 3, .1);
    CHECK(!boat_calls_place(&calls) && !boat_calls_quay(&calls) && !calls.open);
    boat_calls_update(&calls, (BoatVec2) { NAN, 0 }, 0, &explored, 1);
    boat_calls_update(&calls, (BoatVec2) { 0, 0 }, 0, &explored, -1);
}

static void check_talk(void)
{
    CHECK(boat_calls_start(&calls, &revision, &world, NULL));
    CHECK(boat_explored_init(&explored, (BoatRect) { -8000, -8000, 16000, 16000 }));
    boat_explored_look(&explored, (BoatVec2) { 0 });
    lie((BoatVec2) { 0 }, 0, 1.2);
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    CHECK(quay && !strcmp(quay->who, "AGDA, LIGHTHOUSE KEEPER") && quay->row_count == 3);
    char said[BOAT_PLUGIN_QUAY_TEXT];
    memcpy(said, quay->text, sizeof(said));

    press((BoatCallsInput) { .toggle = true });
    press((BoatCallsInput) { .up = true });
    CHECK(calls.selected == 2);
    press((BoatCallsInput) { .down = true });
    CHECK(calls.selected == 0);
    press((BoatCallsInput) { .confirm = true }); // News, and other news the next time.
    CHECK(calls.open && strcmp(said, quay->text));
    memcpy(said, quay->text, sizeof(said));
    press((BoatCallsInput) { .confirm = true });
    CHECK(strcmp(said, quay->text));
    press((BoatCallsInput) { .down = true });
    press((BoatCallsInput) { .confirm = true }); // Where to go: the nearest that is not seen.
    CHECK(strstr(quay->text, "Nordvag") && strstr(quay->text, "north-east"));
    press((BoatCallsInput) { .down = true });
    press((BoatCallsInput) { .confirm = true });
    CHECK(!calls.open && boat_calls_quay(&calls)); // Goodbye. One may still go back.
    press((BoatCallsInput) { .toggle = true });
    press((BoatCallsInput) { .back = true });
    CHECK(!calls.open);

    // A name nobody wrote lines for, with everywhere seen, gone ashore at once.
    calls.eager = true;
    lie((BoatVec2) { 3000, 0 }, 9, .1);
    boat_explored_look(&explored, places[1].position);
    boat_explored_look(&explored, places[2].position);
    lie(places[2].position, 0, 1.2);
    CHECK(calls.open && quay->row_count == 3 && !strcmp(boat_calls_place(&calls), "HOLMEN"));
    press((BoatCallsInput) { .down = true });
    press((BoatCallsInput) { .confirm = true });
    CHECK(strstr(quay->text, "every place"));
    // Nobody lives here.
    lie((BoatVec2) { 3000, 0 }, 9, .1);
    lie(places[3].position, 0, 1.2);
    CHECK(!strcmp(quay->who, "A NOTE ON THE DOOR") && quay->row_count == 1);
}

// Every line of every villager is short enough for the contract: a longer one stops the package.
static void check_everyone(void)
{
    static const char *const names[] = { "SALTVIK", "HAMNHOLM", "KYRKVIK", "NORDVAG", "GRYTHOLM",
        "SKARVIK", "GASTHAMN", "FISKELAGE", "X", "Y", "Z" };
    enum { NAMES = sizeof(names) / sizeof(*names) };
    static BoatArchipelagoPlace every[NAMES];
    static BoatArchipelagoResident people[NAMES];
    for (int i = 0; i < NAMES; ++i) {
        every[i] = (BoatArchipelagoPlace) { names[i], { (float)i * 1000, 0 }, 70 };
        people[i].start = (BoatVec3) { (float)i * 1000, 0, 0 };
    }
    const BoatGeneratedWorld all
        = { .places = every, .place_count = NAMES, .residents = people, .resident_count = NAMES };
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    for (int i = 0; i < NAMES; ++i) {
        lie(every[i].position, 0, 1.2);
        lie(every[i].position, 0, .1);
        for (int n = 0; n < 8; ++n) {
            CHECK(calls.open);
            press((BoatCallsInput) { .confirm = true, .down = n == 6 });
        }
        lie((BoatVec2) { 0, 5000 }, 0, .1);
        CHECK(calls.revision && !calls.open);
    }
}

int main(void)
{
    world = (BoatGeneratedWorld) { .places = places,
        .place_count = sizeof(places) / sizeof(*places),
        .residents = residents,
        .resident_count = sizeof(residents) / sizeof(*residents) };
    BoatPluginDiagnostic d = { 0 };
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    CHECK(boat_explored_init(&explored, (BoatRect) { -8000, -8000, 16000, 16000 }));
    check_calling();
    check_talk();
    check_everyone();
    boat_plugin_revision_release(&revision);
    puts("calls: lying still, leaving, the talk, directions, strangers and every line passed");
    return 0;
}
