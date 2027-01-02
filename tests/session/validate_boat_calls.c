// Calling at a place: when the boat counts as lying there, and the bundled villagers' talk.
#include "platform/boat_file.h"
#include "plugins/boat_plugin_catalog.h"
#include "session/boat_calls_save.h"
#include "session/boat_made_worlds.h"
#include "support/boat_test_cases.h"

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

#include "support/village_fleet.h"
#include "support/village_twin.h"

// East is -X. NORDVÅG lies 3 km north-east of HAVNHOLMEN; HOLMEN is a made-up name; BADEHUS is
// empty.
static const BoatArchipelagoPlace places[]
    = { { "HAVNHOLMEN", { 0, 0 }, 70 }, { "NORDVÅG", { -2100, 2100 }, 70 },
          { "HOLMEN", { 6000, 0 }, 70 }, { "BADEHUS", { 0, -500 }, 60 } };
static const BoatArchipelagoResident residents[] = { { { 10, 2, 10 }, { 10, 2, 10 }, .period = 1 },
    { { -2000, 2, 2100 }, { -2000, 2, 2100 }, .period = 1 },
    // Somebody in HOLMEN has a long pier with a bend.
    { { 6050, 2, 0 }, { 6050, 2, 0 }, .period = 1, .point_count = 3,
        .points = { { 6050, 2, 0 }, { 6050, 2, 150 }, { 6120, 2, 150 } } },
    { { 0, 2, 5000 }, { 0, 2, 5000 }, .period = 1 } };
static BoatGeneratedWorld world;
static BoatPluginRevision revision;
static BoatExplored explored;
static const BoatExplored *chart = &explored; // NULL: every place has been seen.
static BoatCalls calls;

static void lie(BoatVec2 at, float speed, double seconds)
{
    for (double t = 0; t < seconds; t += .05)
        boat_calls_update(&calls, at, speed, BOAT_WATERBORNE, chart, .05);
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
    CHECK(boat_calls_place(&calls) && !strcmp(boat_calls_place(&calls), "HAVNHOLMEN"));
    CHECK(boat_calls_quay(&calls) && !calls.open);
    // Drifting about the edge keeps the call; going away ends it, menu and all.
    lie((BoatVec2) { 80, 0 }, 3, 1);
    press((BoatCallsInput) { .toggle = true });
    CHECK(calls.open);
    lie((BoatVec2) { 95, 0 }, 3, .1);
    CHECK(!boat_calls_place(&calls) && !boat_calls_quay(&calls) && !calls.open);
    // Anywhere along the village's quays is a call, well outside the circle; beyond them it is not.
    lie((BoatVec2) { 6125, 185 }, 0, 2);
    CHECK(!boat_calls_place(&calls));
    lie((BoatVec2) { 6125, 165 }, 0, 2);
    CHECK(boat_calls_place(&calls) && !strcmp(boat_calls_place(&calls), "HOLMEN"));
    lie((BoatVec2) { 6125, 190 }, 0, 2);
    CHECK(boat_calls_place(&calls));
    lie((BoatVec2) { 6125, 200 }, 0, .1);
    CHECK(!boat_calls_place(&calls));
    boat_calls_update(&calls, (BoatVec2) { NAN, 0 }, 0, BOAT_WATERBORNE, &explored, 1);
    boat_calls_update(&calls, (BoatVec2) { 0, 0 }, 0, BOAT_WATERBORNE, &explored, -1);
}

// Choose the row ID of the open menu with the keys.
static void choose(const char *id)
{
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    CHECK(quay && calls.open);
    unsigned row = 0;
    while (row < quay->row_count && strcmp(quay->rows[row].id, id))
        ++row;
    if (row == quay->row_count)
        fprintf(stderr, "no row %s: %s\n", id, quay->text);
    CHECK(row < quay->row_count);
    while (calls.selected != row)
        press((BoatCallsInput) { .down = true });
    press((BoatCallsInput) { .confirm = true });
    CHECK(calls.revision); // Still running.
    fleet_check(&calls);
}

static bool offered(const char *id)
{
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    for (unsigned i = 0; quay && i < quay->row_count; ++i)
        if (!strcmp(quay->rows[i].id, id))
            return true;
    return false;
}

static void check_talk(void)
{
    CHECK(boat_calls_start(&calls, &revision, &world, NULL));
    CHECK(boat_explored_init(&explored, (BoatRect) { -8000, -8000, 16000, 16000 }));
    boat_explored_look(&explored, (BoatVec2) { 0 });
    lie((BoatVec2) { 0 }, 0, 1.2);
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    CHECK(quay && !strcmp(quay->who, "AGDA, LIGHTHOUSE KEEPER") && quay->row_count == 4);
    char said[BOAT_PLUGIN_QUAY_TEXT];
    memcpy(said, quay->text, sizeof(said));

    press((BoatCallsInput) { .toggle = true });
    press((BoatCallsInput) { .up = true });
    CHECK(calls.selected == 3);
    press((BoatCallsInput) { .down = true });
    CHECK(calls.selected == 0);
    choose("news"); // And other news the next time, without moving the choice.
    CHECK(calls.open && strcmp(said, quay->text));
    memcpy(said, quay->text, sizeof(said));
    press((BoatCallsInput) { .confirm = true });
    CHECK(strcmp(said, quay->text));
    choose("where"); // The nearest that is not seen.
    CHECK(strstr(quay->text, "Nordvåg") && strstr(quay->text, "north-east"));
    choose("bye");
    CHECK(!calls.open && boat_calls_quay(&calls)); // One may still go back.
    press((BoatCallsInput) { .toggle = true });
    press((BoatCallsInput) { .back = true });
    CHECK(!calls.open);

    // A name nobody wrote lines for, with everywhere seen, gone ashore at once.
    calls.eager = true;
    lie((BoatVec2) { 3000, 0 }, 9, .1);
    boat_explored_look(&explored, places[1].position);
    boat_explored_look(&explored, places[2].position);
    lie(places[2].position, 0, 1.2);
    CHECK(calls.open && !strcmp(boat_calls_place(&calls), "HOLMEN"));
    choose("where");
    CHECK(strstr(quay->text, "every place"));
    // Nobody lives here.
    lie((BoatVec2) { 3000, 0 }, 9, .1);
    lie(places[3].position, 0, 1.2);
    CHECK(!strcmp(quay->who, "A NOTE ON THE DOOR") && quay->row_count == 1);
}

// The nine villages of Halvfem in a row, and three strangers.
static const char *const names[] = { "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG", "GRYTHOLMEN",
    "SKJÆRVIK", "GJESTEHAVN", "FISKEVÆR", "SILDVIK", "X", "Y", "Z" };
enum {
    SALTVIKA,
    HAVNHOLMEN,
    KIRKEVIK,
    NORDVAAG,
    GRYTHOLMEN,
    SKJAERVIK,
    GJESTEHAVN,
    FISKEVAER,
    SILDVIK,
    X,
    Y,
    NAMES
};
static BoatArchipelagoPlace every[NAMES + 1];
static BoatArchipelagoResident inhabitants[NAMES + 1];
static BoatGeneratedWorld all;

static void go(int place)
{
    lie((BoatVec2) { 0, 5000 }, 20, .1);
    CHECK(calls.revision && !calls.open);
    lie(every[place].position, 0, 1.2);
    CHECK(calls.open && !strcmp(boat_calls_place(&calls), names[place]));
}

static void take(int place)
{
    go(place);
    choose("help");
    choose("yes");
    choose("bye");
}

static const char *aboard(void)
{
    const BoatPluginHud *row = boat_calls_aboard(&calls);
    return row ? row->label : "";
}

static const char *note(const char *id)
{
    for (unsigned i = 0; i < calls.objective.hud_count; ++i)
        if (!strcmp(calls.objective.hud[i].id, id))
            return calls.objective.hud[i].label;
    return "";
}

static BoatPlaceStanding standing(int place)
{
    const BoatStandings s = boat_calls_standings(&calls);
    CHECK(s.count == calls.place_count && !strcmp(s.places[place].name, names[place]));
    CHECK(s.places[place].position.x == every[place].position.x);
    return s.places[place];
}

static void sail_for(double seconds)
{
    for (double t = 0; t < seconds - .01; t += .1)
        boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 9, BOAT_WATERBORNE, chart, .1);
}

// METRES clear of the water at 20 m/s, and down again.
static void fly(double metres)
{
    for (double on = 0; on < metres - .01; on += 2)
        boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 20, BOAT_AIRBORNE, chart, .1);
    boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 20, BOAT_LANDING, chart, .1);
}

// Quit and come back.
static void sleep_on_it(void)
{
    static unsigned char bytes[BOAT_CALLS_BYTES];
    const size_t size = boat_calls_encode(&calls, bytes, sizeof(bytes));
    CHECK(size && !boat_calls_encode(&calls, bytes, size - 1));
    CHECK(boat_calls_encode(&calls, bytes, sizeof(bytes)) == size);
    CHECK(boat_calls_start(&calls, &revision, &all, NULL) && !calls.objective.hud_count);
    CHECK(!boat_calls_decode(&calls, bytes, size - 1) && !boat_calls_decode(&calls, bytes, 3));
    CHECK(boat_calls_decode(&calls, bytes, size));
    CHECK(!calls.objective.standing_count);
    const unsigned changes = calls.changes;
    boat_calls_begin(&calls);
    CHECK(calls.revision && calls.changes == changes);
    calls.eager = true;
}

static void open_old(const char *state, unsigned version);

static void check_favours(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;

    // Carry: refused, taken, given up, taken again, and delivered after a night's sleep.
    go(SALTVIKA);
    choose("help");
    CHECK(strstr(quay->text, "Grytholmen"));
    choose("no");
    CHECK(!aboard()[0]);
    choose("help");
    choose("yes");
    CHECK(!strcmp(aboard(), "LUNCH FOR GRYTHOLMEN") && strstr(quay->text, "Go west"));
    CHECK(strstr(quay->text, "sweet shop") && !strstr(quay->text, "you are close"));
    CHECK(!strcmp(note("way"), "WEST OF SALTVIKA") && strstr(standing(GRYTHOLMEN).radio, "Lunch"));
    CHECK(standing(GRYTHOLMEN).goal && !standing(SALTVIKA).goal && !standing(X).goal);
    CHECK(!boat_calls_pilot_held(&calls)); // Anybody can carry a lunch.
    choose("bye");
    press((BoatCallsInput) { .toggle = true });
    choose("give_up");
    CHECK(!aboard()[0] && offered("help") && !note("way")[0] && !standing(GRYTHOLMEN).radio);
    CHECK(!standing(GRYTHOLMEN).goal);
    take(SALTVIKA);
    sleep_on_it();
    CHECK(!strcmp(aboard(), "LUNCH FOR GRYTHOLMEN") && standing(GRYTHOLMEN).radio);
    CHECK(standing(GRYTHOLMEN).goal);
    go(X); // The wrong place.
    CHECK(!offered("business") && !offered("help"));
    choose("remind");
    CHECK(strstr(quay->text, "Grytholmen? Go east") && !strcmp(note("way"), "EAST OF X"));
    go(GRYTHOLMEN);
    CHECK(quay->regard == 0 && offered("business"));
    choose("business");
    CHECK(strstr(quay->text, "To a cook") && quay->regard == 1 && !aboard()[0]);
    CHECK(!calls.objective.hud_count && standing(GRYTHOLMEN).regard == 1);
    sleep_on_it();
    CHECK(standing(SALTVIKA).regard == 2 && !standing(X).regard && !standing(X).radio);
    go(SALTVIKA); // They have heard how it went, and say so once.
    CHECK(quay->regard == 2 && strstr(quay->text, "since 1988"));
    go(SALTVIKA);
    CHECK(strstr(quay->text, "Home again"));

    // While it is hot, and not.
    for (int late = 0; late < 2; ++late) {
        CHECK(boat_calls_start(&calls, &revision, &all, NULL));
        calls.eager = true;
        take(GRYTHOLMEN);
        for (int i = 0; i < (late ? 2710 : 2600); ++i)
            boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 9, BOAT_WATERBORNE, &explored, .1);
        go(SKJAERVIK);
        choose("business");
        CHECK(!strstr(quay->text, late ? "acceptable" : "Cold"));
        go(GRYTHOLMEN);
        CHECK(quay->regard == (late ? 1u : 2u));
    }

    // Gently: a hop does nothing, the first leap is a warning, and another one later is enough.
    take(KIRKEVIK);
    for (int i = 0; i < 9; ++i)
        fly(6);
    sail_for(3);
    char radio[BOAT_PLUGIN_RADIO_TEXT];
    boat_calls_radio(&calls, radio); // What was said at Kirkevik.
    CHECK(!strcmp(aboard(), "WEDDING CAKE"));
    CHECK(strstr(boat_calls_pilot_held(&calls), "that cake")); // Pip will not, until it is broken.
    sail_for(12);
    // However long she hangs there, a slow boat throws nothing about.
    for (int i = 0; i < 20; ++i)
        boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 3, BOAT_AIRBORNE, &explored, .1);
    sail_for(3);
    CHECK(!boat_calls_radio(&calls, radio));
    const int64_t told = calls.sequence;
    fly(24);
    CHECK(calls.sequence == told);
    sail_for(2);
    CHECK(!strcmp(aboard(), "WEDDING CAKE") && calls.sequence == told + 1);
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "Ease off"));
    fly(24); // Nobody can slow down that soon.
    sail_for(2);
    CHECK(!strcmp(aboard(), "WEDDING CAKE") && calls.sequence == told + 2);
    sail_for(12);
    sleep_on_it(); // It is remembered that they have been warned.
    sail_for(12); // The clock of a save stands where something last happened.
    fly(14); // Somebody who has eased off.
    sail_for(2);
    CHECK(!strcmp(aboard(), "WEDDING CAKE") && !boat_calls_radio(&calls, radio));
    fly(16);
    sail_for(2);
    CHECK(!strcmp(aboard(), "WEDDING CAKE, LOWER"));
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "land after us"));
    CHECK(!boat_calls_pilot_held(&calls));
    const int64_t broken = calls.sequence;
    for (int i = 0; i < 9; ++i)
        boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 0, BOAT_CAPSIZED, &explored, .1);
    CHECK(calls.sequence == broken + 1);
    go(HAVNHOLMEN);
    choose("business");
    CHECK(strstr(quay->text, "bungalow"));

    // Where there is no rescue, going over breaks it at once. Nothing else minds a leap.
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    take(KIRKEVIK);
    boat_calls_update(&calls, (BoatVec2) { 0, 5000 }, 0, BOAT_CAPSIZED, &explored, .1);
    CHECK(!strcmp(aboard(), "WEDDING CAKE, LOWER"));
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    take(SALTVIKA);
    sail_for(20);
    boat_calls_radio(&calls, radio);
    for (int i = 0; i < 4; ++i) {
        fly(40);
        sail_for(12);
    }
    CHECK(!strcmp(aboard(), "LUNCH FOR GRYTHOLMEN") && !boat_calls_radio(&calls, radio));

    // An old save with the cake aboard, taken when nobody counted leaps: a warning comes first.
    open_old("{ heard = {}, count = 6, regard = {}, done = {}, boat = 'fishing', "
             "job = { id = 'cake', from = 'KIRKEVIK', to = 'HAVNHOLMEN', since = 0, visited = {}, "
             "calls = 0 }, language = 'none' }", // So that the notebook is written anew.
        2);
    CHECK(!strcmp(aboard(), "WEDDING CAKE"));
    sail_for(12);
    fly(24);
    sail_for(12);
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "Ease off"));
    fly(24);
    sail_for(2);
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "land after us"));

    // With quay rescue a leap that ends in a wreck costs nothing, over a reload too: one intact
    // cake. But a leap that she comes down from does.
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.rescue = calls.eager = true;
    take(KIRKEVIK);
    sail_for(12);
    fly(24);
    sail_for(12);
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "Ease off"));
    calls.anchored = true;
    calls.anchor = every[KIRKEVIK].position;
    calls.heading = 1.25f;
    const BoatVec2 away = { 0, 5000 };
    const int64_t left = calls.sequence;
    fly(24);
    sail_for(.3);
    boat_calls_update(&calls, away, 0, BOAT_CAPSIZED, NULL, 2);
    boat_calls_update(&calls, away, 0, BOAT_CAPSIZED, NULL, 1);
    CHECK(calls.wreck == BOAT_CALLS_RESCUE_SECONDS && calls.sequence == left && calls.at < 0);
    CHECK(!strcmp(aboard(), "WEDDING CAKE"));
    sleep_on_it();
    CHECK(calls.anchored && calls.anchor.x == every[KIRKEVIK].position.x && calls.heading == 1.25f);
    CHECK(!strcmp(aboard(), "WEDDING CAKE") && calls.wreck == 0);
    static unsigned char record[BOAT_CALLS_BYTES];
    const size_t size = boat_calls_encode(&calls, record, sizeof(record));
    CHECK(size > 16 && !memcmp(record, "FAV2", 4));
    calls.heading = 2e6f; // Finite, but the initial local snapshot would be rejected.
    CHECK(boat_calls_encode(&calls, record, sizeof(record)) == size);
    CHECK(boat_calls_decode(&calls, record, size) && !calls.anchored);
    CHECK(!strcmp(aboard(), "WEDDING CAKE"));
    calls.anchored = true;
    calls.heading = 1.25f;
    CHECK(boat_calls_encode(&calls, record, sizeof(record)) == size);
    memset(record + 4, 255, 4); // Non-finite position. Only the landing is lost.
    CHECK(boat_calls_decode(&calls, record, size) && !calls.anchored);
    CHECK(!strcmp(aboard(), "WEDDING CAKE"));
    boat_calls_begin(&calls);
    go(HAVNHOLMEN);
    choose("business");
    CHECK(!aboard()[0] && !strstr(quay->text, "bungalow"));

    // Ask, and come home with an answer. A lie pays better.
    for (int lie_to_her = 0; lie_to_her < 2; ++lie_to_her) {
        CHECK(boat_calls_start(&calls, &revision, &all, NULL));
        calls.eager = true;
        take(NORDVAAG);
        CHECK(!aboard()[0] && !strcmp(note("note"), "ASK SKJÆRVIK ABOUT COD"));
        go(NORDVAAG);
        CHECK(!offered("business"));
        go(SKJAERVIK);
        choose("business");
        CHECK(strstr(quay->text, "Plaster"));
        choose("remind");
        CHECK(strstr(quay->text, "Nordvåg?"));
        sleep_on_it();
        go(NORDVAAG);
        choose("business");
        choose(lie_to_her ? "lie" : "truth");
        CHECK(quay->regard == (lie_to_her ? 3u : 1u) && !calls.objective.hud_count);
    }
    CHECK(standing(NORDVAAG).regard == 3 && standing(NORDVAAG).radio);
    go(NORDVAAG);
    CHECK(strstr(standing(NORDVAAG).radio, "polishing"));
    CHECK(strstr(quay->text, "photographs"));
    go(NORDVAAG); // A friend, who knows what is next to what.
    CHECK(strstr(quay->text, "touch the cod"));
    choose("help");
    choose("yes");
    CHECK(strstr(quay->text, "you are close") && strlen(quay->text) <= 160);
    choose("bye");
    press((BoatCallsInput) { .toggle = true });
    choose("give_up");

    // Rounds: three others, each once, and home.
    static const int homes[] = { HAVNHOLMEN, GJESTEHAVN };
    for (int n = 0; n < 2; ++n) {
        go(homes[n]);
        choose("help");
        choose("yes");
        // Any village will do, and none is pointed out until somebody asks the way.
        CHECK(strstr(quay->text, "Any ") && !note("seek")[0] && note("note")[0]);
        choose("bye");
        press((BoatCallsInput) { .toggle = true });
        choose("remind");
        CHECK(strstr(note("seek"), "LOOK FOR ") && strlen(quay->text) <= 160);
        static const int asked[] = { SALTVIKA, SALTVIKA, X, Y };
        for (int i = 0; i < 4; ++i) {
            go(asked[i]);
            CHECK(offered("business") == (i != 1));
            if (i != 1)
                choose("business");
        }
        go(FISKEVAER);
        CHECK(!offered("business"));
        CHECK(n ? boat_calls_aboard(&calls)->value == 3 : !strcmp(aboard(), "CAT, DISPLEASED"));
        CHECK(!strcmp(note("note"), n ? "BACK TO GJESTEHAVN" : "BACK TO HAVNHOLMEN"));
        go(homes[n]);
        choose("business");
        CHECK(!aboard()[0] && !calls.objective.hud_count);
    }

    // The rest of the stories, so that every one has been told to its end.
    static const int carried[][2]
        = { { SKJAERVIK, KIRKEVIK }, { FISKEVAER, SALTVIKA }, { KIRKEVIK, HAVNHOLMEN } };
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    for (int n = 0; n < 3; ++n) {
        take(carried[n][0]);
        go(carried[n][1]);
        choose("business");
        CHECK(!aboard()[0] && !strstr(quay->text, "bungalow"));
    }

    // Small favours never end, and regard does.
    for (int n = 0; n < 40; ++n) {
        take(X);
        CHECK(aboard()[0]);
        int to = 0;
        while (to < NAMES + 1 && !offered("business"))
            go(to++);
        choose("business");
        CHECK(!aboard()[0]);
    }
    go(X);
    CHECK(quay->regard == BOAT_PLUGIN_REGARD);

    // The world was baked again without the village that waits.
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    take(FISKEVAER);
    CHECK(aboard()[0]);
    snprintf(calls.places[SALTVIKA].name, sizeof(calls.places[SALTVIKA].name), "Q");
    go(X);
    CHECK(!aboard()[0] && offered("help"));
}

// Every line of every villager is short enough for the contract: a longer one stops the package.
static void check_everyone(void)
{
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    for (int i = 0; i <= NAMES; ++i) {
        if (i == NAMES)
            continue;
        go(i);
        for (int n = 0; n < 6; ++n)
            choose("news");
        choose("where");
        choose("help");
    }
}

static int summoned(const char *text) { return strstr(text, "message for you") != NULL; }

// Every topic, four times. COUNT gets how many different things were said about it.
static void ask_all(int place, int count[3])
{
    static const char *const topics[] = { "soup", "cod", "halvard" };
    const BoatPluginQuay *quay = &calls.objective.quay;
    go(place);
    choose("ask");
    for (int i = 0; i < 3; ++i) {
        char said[4][BOAT_PLUGIN_QUAY_TEXT];
        count[i] = 0;
        for (int n = 0; n < 4; ++n) {
            choose(topics[i]);
            CHECK(offered(topics[i]) && quay->row_count == 4);
            memcpy(said[n], quay->text, sizeof(said[n]));
            bool heard = false;
            for (int k = 0; k < n; ++k)
                heard = heard || !strcmp(said[k], said[n]);
            count[i] += !heard;
        }
    }
    choose("enough");
    CHECK(offered("news"));
}

static bool shown(const char *id)
{
    for (unsigned i = 0; i < calls.objective.thing_count; ++i)
        if (!strcmp(calls.objective.things[i], id))
            return true;
    return false;
}

static void check_questions(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    int count[3];
    for (int lie_to_her = 0; lie_to_her < 2; ++lie_to_her) {
        CHECK(boat_calls_start(&calls, &revision, &all, NULL));
        calls.eager = true;
        // One can only ask about what somebody has mentioned.
        go(KIRKEVIK);
        CHECK(!offered("ask"));
        go(GRYTHOLMEN);
        choose("ask");
        CHECK(offered("soup") && !offered("cod") && !offered("halvard"));
        choose("soup");
        CHECK(strstr(quay->text, "Warm"));
        go(NORDVAAG);
        choose("ask");
        CHECK(offered("soup") && offered("cod") && !offered("halvard"));
        go(SKJAERVIK); // Everybody else calls him old; asked, he does not.
        choose("ask");
        choose("halvard");
        CHECK(strstr(quay->text, "I am not old"));
        choose("soup");
        CHECK(!strcmp(quay->text, "No soup."));
        for (int i = 0; i < NAMES; ++i) {
            ask_all(i, count);
            CHECK(count[0] && count[1] && count[2]);
        }
        ask_all(SKJAERVIK, count);
        CHECK(count[0] == 3 && count[1] == 3 && count[2] == 3);
        // Nothing has happened: the cod is at home, with what belongs to it.
        CHECK(shown("patch") && shown("ladder") && shown("man with a rod"));
        CHECK(shown("ingrid") && shown("halvard") && shown("agda") && shown("cloth"));
        CHECK(calls.objective.thing_count == 12);

        // What the player does can be seen, and asked about.
        take(GRYTHOLMEN);
        go(SKJAERVIK);
        choose("business");
        CHECK(shown("his bowl") && !shown("photographs"));
        ask_all(SKJAERVIK, count);
        CHECK(count[0] == 2);
        ask_all(GRYTHOLMEN, count);
        CHECK(count[0] == 4);
        take(NORDVAAG);
        go(SKJAERVIK);
        choose("business");
        go(NORDVAAG);
        choose("business");
        choose(lie_to_her ? "lie" : "truth");
        CHECK(shown("photographs") == lie_to_her && shown("partly") == !lie_to_her);
        ask_all(NORDVAAG, count);
        CHECK(count[1] == 3 + !lie_to_her);
        ask_all(SKJAERVIK, count);
        CHECK(count[1] == 3 + lie_to_her);
        // It is all still there tomorrow, and so is what one has heard.
        sleep_on_it();
        CHECK(shown("his bowl") && shown(lie_to_her ? "photographs" : "partly"));
        go(HAVNHOLMEN);
        choose("ask");
        CHECK(offered("soup") && offered("cod") && offered("halvard"));
    }
}

// He speaks of fishing. What he is, others say.
static void check_postman(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    for (int i = 0; i < 3; ++i) { // Until there is something to ask about.
        go(GRYTHOLMEN);
        go(NORDVAAG);
        go(SKJAERVIK);
    }
    go(SILDVIK);
    static const char *const rows[] = { "news", "ask", "soup", "cod", "halvard", "enough" };
    for (int i = 0; i < 30; ++i) {
        CHECK(!strcmp(quay->who, "A MAN WITH A ROD"));
        CHECK(!strstr(quay->text, "etter") && !strstr(quay->text, "ost"));
        choose(rows[i / 5]);
        if (i / 5 == 1 || i / 5 == 5)
            i += 4;
    }
    for (int i = 0; i < 40; ++i) { // Nor does he have anything to do with a letter.
        take(SILDVIK);
        CHECK(aboard()[0] && strcmp(aboard(), "A LETTER"));
        press((BoatCallsInput) { .toggle = true });
        choose("give_up");
    }
    int said = 0;
    for (int i = 0; i < NAMES; ++i) {
        go(i);
        bool here = false;
        for (int n = 0; n < 8; ++n) {
            choose("news");
            here = here
                || (strstr(quay->text, "postman") && strstr(quay->text, "Sildvik")
                    && strstr(quay->text, "etters"));
        }
        said += here;
    }
    CHECK(said >= 2);
}

// Do the STATE that a package once left behind, as a table of Lua, and open it with this one.
static void open_old(const char *state, unsigned version)
{
    static unsigned char bytes[BOAT_CALLS_BYTES];
    char source[1600];
    const int length = snprintf(source, sizeof(source),
        "return { init = function(c) return %s, {} end, update = function(c, s) return s, {} end }",
        state);
    CHECK(length > 0 && (size_t)length < sizeof(source));
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.objective = (BoatPluginObjective) {
        .generation = 1, .rng = 5, .places_enabled = true, .state_version = version
    };
    CHECK(boat_plugin_objective_step(&calls.objective, source, (size_t)length,
              BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &d)
        == BOAT_PLUGIN_OK);
    const size_t size = boat_calls_encode(&calls, bytes, sizeof(bytes));
    CHECK(size && boat_calls_start(&calls, &revision, &all, NULL));
    CHECK(boat_calls_decode(&calls, bytes, size));
    boat_calls_begin(&calls);
    calls.eager = true;
    CHECK(calls.revision);
}

static bool cod_is(const char *where)
{
    static const char *const all_things[]
        = { "patch", "ladder", "hooks", "the cod", "the front of the cod", "the back of the cod" };
    static const char *const at[] = { "home", "home", "away", "there", "broken", "broken" };
    for (int i = 0; i < 6; ++i) {
        const bool away = !strcmp(at[i], "away") && strcmp(where, "home");
        if (shown(all_things[i]) != (away || !strcmp(at[i], where)))
            return false;
    }
    return true;
}

// What has been carried stays where it was put, and the cod is in one village at a time.
static void check_carried(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    for (int broken = 0; broken < 2; ++broken) {
        open_old("{ heard = {}, count = 9, regard = {}, fleet = true, boat = 'plan_b',"
                 "done = { seine = true, tar = true, piano = true, cow = true, bell = true } }",
            2);
        CHECK(shown("tarred") && shown("piano") && shown("rosa") && cod_is("home"));
        go(NORDVAAG);
        CHECK(!strstr(quay->text, "hooks"));
        take(NORDVAAG);
        CHECK(!strcmp(aboard(), "THE COD FOR GJESTEHAVN") && cod_is("away"));
        CHECK(strstr(boat_calls_pilot_held(&calls), "famous cod"));
        press((BoatCallsInput) { .toggle = true });
        choose("give_up");
        CHECK(cod_is("home") && !boat_calls_pilot_held(&calls));
        take(NORDVAAG);
        sail_for(12);
        for (int i = 0; broken && i < 2; ++i) {
            fly(20);
            sail_for(12);
        }
        sleep_on_it();
        CHECK(cod_is("away"));
        go(NORDVAAG); // Nobody is asked to admire what is not there.
        CHECK(strstr(quay->text, "It is out") || strstr(quay->text, "hooks"));
        choose("ask");
        choose("cod");
        CHECK(strstr(quay->text, "in your boat"));
        choose("cod");
        CHECK(strstr(quay->text, "in your boat"));
        go(GJESTEHAVN);
        choose("business");
        CHECK(cod_is(broken ? "broken" : "there"));
        for (int i = 0; i < 3; ++i) { // For good, and Ingrid knows.
            sleep_on_it();
            CHECK(cod_is(broken ? "broken" : "there"));
            go(NORDVAAG);
            CHECK(!strstr(quay->text, "come to see the cod? You may"));
        }
        CHECK(strstr(quay->text, "hooks") || strstr(quay->text, "It is out"));
        go(GJESTEHAVN);
        go(GRYTHOLMEN);
        go(GJESTEHAVN);
        choose("ask");
        choose("cod");
        CHECK(!strstr(quay->text, "from here"));
        CHECK(!strstr(quay->text, "back is over there") == !broken);
    }
}

// Saves from the version before the villagers all had a face: they lack what is newer, at any point
// of the story.
static bool kept(const char *text)
{
    static unsigned char bytes[BOAT_CALLS_BYTES];
    const size_t size = boat_calls_encode(&calls, bytes, sizeof(bytes)), n = strlen(text);
    for (size_t i = 0; i + n <= size; ++i)
        if (!memcmp(bytes + i, text, n))
            return true;
    return false;
}

static void check_unmarked(void)
{
    // Version 2 kept sentences. One that no line has any more is said as it is.
    open_old("{ heard = {}, count = 30, regard = {}, fleet = true, done = {},"
             "after = { GRASS = true, SOUP = true },"
             "recall = { SALTVIKA = { 'HIS WIFE', 'This was said long ago.' } } }",
        2);
    CHECK(kept("favour.bulky.grass.label") && kept("favour.small.soup.label") && !kept("GRASS"));
    CHECK(kept("who.wife") && !kept("HIS WIFE"));
    go(SALTVIKA);
    CHECK(!strcmp(calls.objective.quay.text, "This was said long ago."));
    CHECK(!strcmp(calls.objective.quay.who, "HIS WIFE") && !strcmp(twin_quay.who, "HANS FRU"));

    // Told whole; told broken, with the word still waiting; and carrying it.
    open_old("{ heard = {}, count = 9, regard = { ['NORDVÅG'] = 5 }, fleet = true,"
             "done = { exhibition = true }, out = { bell = true }, shown = {} }",
        2);
    CHECK(cod_is("there") && !shown("piano"));
    open_old("{ heard = {}, count = 9, regard = {}, fleet = true, done = { exhibition = true },"
             "recall = { ['NORDVÅG'] = 'They say it fell apart from pride. I believe that. I "
             "have glue.' } }",
        2);
    CHECK(cod_is("broken"));
    go(NORDVAAG);
    CHECK(strstr(calls.objective.quay.text, "glue"));
    CHECK(strstr(twin_quay.text, "Jag har lim.")); // The sentence has become the name of a line.
    sleep_on_it();
    CHECK(cod_is("broken"));
    open_old("{ heard = {}, count = 4, regard = {}, fleet = true, boat = 'plan_b', done = {},"
             "job = { id = 'exhibition', from = 'NORDVÅG', to = 'GJESTEHAVN', since = 0,"
             "spoiled = true } }",
        2);
    CHECK(cod_is("away"));
    go(GJESTEHAVN);
    choose("business");
    CHECK(cod_is("broken"));
    open_old("{ heard = {}, count = 0, regard = {}, done = {} }", 2);
    CHECK(cod_is("home"));
    go(SALTVIKA);
    CHECK(offered("help"));
}

// The long story, from the photograph in the cod to the man with the rod.
static bool has(const char *text) { return strstr(calls.objective.quay.text, text) != NULL; }

static const char *who(void) { return calls.objective.quay.who; }

static int64_t seen_by(void)
{
    for (unsigned i = 0; i < calls.objective.hud_count; ++i)
        if (!strcmp(calls.objective.hud[i].id, "paper"))
            return calls.objective.hud[i].value;
    return -1;
}

// Call everywhere and press everything that is about the way or the letter, and then undo it all.
// Any text that is too long, or a seventh row, stops the package. ROW is offered in WANTED places.
static void look_round(const char *row, unsigned wanted, bool ask)
{
    static BoatCalls before;
    before = calls;
    unsigned found = 0;
    for (int i = 0; i < NAMES; ++i) {
        calls = before;
        go(i);
        CHECK(offered("bye") && offered("ask"));
        CHECK(offered("where") || offered("remind") || offered("business"));
        found += row && offered(row);
        static const char *const pressed[] = { "where", "where", "remind", "remind" };
        for (int n = 0; (ask || aboard()[0]) && n < 4; ++n) {
            if (offered(pressed[n]))
                choose(pressed[n]);
            CHECK(offered("bye"));
        }
        if (!ask)
            continue;
        choose("ask");
        CHECK(offered("enough"));
        for (int n = 0; n < 2 && offered("letter"); ++n)
            choose("letter");
    }
    calls = before;
    if (found != wanted)
        fprintf(stderr, "%s is offered in %u places, not %u\n", row, found, wanted);
    CHECK(found == wanted);
}

// Now, and with a favour in hand if ALL; and then quit and come back.
static void look_about(const char *row, unsigned wanted, bool all_of_it)
{
    static BoatCalls before;
    look_round(row, wanted, all_of_it);
    before = calls;
    if (all_of_it && !aboard()[0]) {
        char kept[BOAT_PLUGIN_TEXT];
        snprintf(kept, sizeof(kept), "%s", note("paper"));
        take(X);
        CHECK(aboard()[0] && !strcmp(note("paper"), kept));
        look_round(row, wanted, false);
        press((BoatCallsInput) { .toggle = true });
        choose("give_up");
        CHECK(!strcmp(note("paper"), kept) && !aboard()[0]);
    }
    calls = before;
    sleep_on_it();
}

static void show_picture(int place)
{
    go(place);
    choose("tale_show");
    CHECK(offered("tale_evening") && offered("bye"));
    choose("tale_evening");
    CHECK(!offered("tale_show") && offered("news"));
}

#define OLD_FRIEND                                                                                 \
    "{ heard = {}, count = 40, regard = { ['NORDVÅG'] = 5, SALTVIKA = 4 }, fleet = true,"          \
    "boat = 'plan_b', summoned = true, knows = { soup = true, cod = true, halvard = true },"       \
    "done = { lunch = true, soup = true, cod = true, tar = true, cake = true, cat = true,"         \
    "book = true, piano = true, cow = true, bell = true, exhibition = true%s } %s }"

static void tell_story(int late)
{
    static const int orders[2][7]
        = { { SALTVIKA, HAVNHOLMEN, KIRKEVIK, NORDVAAG, GRYTHOLMEN, SKJAERVIK, FISKEVAER },
              { FISKEVAER, SKJAERVIK, NORDVAAG, SALTVIKA, KIRKEVIK, GRYTHOLMEN, HAVNHOLMEN } };
    char state[1000], radio[BOAT_PLUGIN_RADIO_TEXT];
    // The cod arrived long ago, whole or in pieces, in a save that knows nothing of all this.
    snprintf(state, sizeof(state), OLD_FRIEND, late ? ", bill = true" : "",
        late ? ", broke = { exhibition = true }" : "");
    open_old(state, 2);
    CHECK(shown("newspaper") && shown("man with a rod") && !shown("postman"));
    look_about("tale_paper", 1, !late);
    go(X);
    choose("where"); // Somebody has heard.
    CHECK(has("Gjestehavn") && has("in the cod") && !strcmp(note("seek"), "LOOK FOR GJESTEHAVN"));
    go(GJESTEHAVN);
    CHECK(has("it is not cod"));
    CHECK(!offered("fishing") && !offered("own")); // They lie in Saltvika.
    choose("tale_paper");
    CHECK(has("photograph") && has(late ? "full of" : "corner") && offered("bye"));
    choose("tale_no");
    CHECK(!offered("tale_paper") && offered("news") && offered("where"));
    CHECK(shown("newspaper"));
    sleep_on_it();
    go(GJESTEHAVN);
    choose("tale_paper");
    choose("tale_yes");
    choose("bye");
    CHECK(!shown("newspaper") && !strcmp(note("paper"), "SHOW THE PICTURE") && !seen_by());

    // Any order, each once, with a favour under way that is none the worse for it.
    go(SILDVIK);
    choose("tale_show");
    CHECK(has("good chair") && !has("etter") && !has("ost") && !offered("tale_show"));
    CHECK(!seen_by());
    look_about("tale_show", 7, !late);
    go(orders[late][0]);
    choose("tale_show");
    choose("bye"); // Off before they have said what it was like: they may be asked again.
    CHECK(!seen_by());
    take(X);
    char cargo[BOAT_PLUGIN_TEXT];
    snprintf(cargo, sizeof(cargo), "%s", aboard());
    for (int i = 0; i < 7; ++i) {
        CHECK(strcmp(note("paper"), "TELL THEM IN GJESTEHAVN"));
        show_picture(orders[late][i]);
        CHECK(!strcmp(aboard(), cargo));
        if (i < 6)
            CHECK(!strcmp(note("paper"), "HAVE SEEN THE PICTURE") && seen_by() == i + 1);
        sleep_on_it();
        if (i == 2)
            look_about("tale_show", 4, !late);
    }
    CHECK(!strcmp(note("paper"), "TELL THEM IN GJESTEHAVN") && !strcmp(aboard(), cargo));
    look_about("tale_tell", 1, !late);
    for (int i = 0; aboard()[0]; ++i) {
        CHECK(i < NAMES);
        go(i);
        if (offered("business"))
            choose("business");
    }
    CHECK(!strcmp(note("paper"), "TELL THEM IN GJESTEHAVN"));
    look_about("tale_tell", 1, !late);

    go(GJESTEHAVN);
    go(GJESTEHAVN); // Whatever they had to say of the favour.
    choose("tale_tell");
    CHECK(has("Seven stamps") || has("seven stamps"));
    if (late) {
        choose("bye"); // She tells it the next time.
        go(GJESTEHAVN);
    } else
        choose("tale_wife");
    CHECK(!strcmp(who(), "HIS WIFE") && has("early yet"));
    go(GJESTEHAVN);
    CHECK(strcmp(who(), "HIS WIFE") && !strcmp(note("paper"), "ASK ABOUT A LETTER"));
    look_about("tale_letter", 7, !late);

    // Ragna has nothing to say until Tore has, and nor has the man with the rod.
    go(FISKEVAER);
    choose("tale_letter");
    CHECK(has("I do not get letters") && !offered("tale_jar") && !shown("jar"));
    go(SILDVIK);
    CHECK(!offered("tale_postman") && !offered("tale_letter"));
    choose("ask");
    choose("letter");
    CHECK(!strcmp(who(), "A MAN WITH A ROD") && !has("etter") && !has("ost"));
    for (int i = 0; late && i < 7; ++i) {
        if (orders[1][i] == SALTVIKA || orders[1][i] == FISKEVAER)
            continue;
        go(orders[1][i]);
        choose("tale_letter");
        CHECK(!offered("tale_letter"));
    }
    look_about("tale_letter", late ? 1 : 6, !late);
    go(SALTVIKA);
    if (late) { // Among the other questions.
        choose("ask");
        choose("letter");
        CHECK(has("herring, not a newspaper"));
        choose("letter");
    } else {
        choose("tale_letter");
        CHECK(has("herring, not a newspaper"));
        choose("tale_tore");
    }
    CHECK(has("To and fro") && !strcmp(note("paper"), "THE HERRING FROM 1996"));
    CHECK(shown("jar") && !shown("opened"));
    look_about("tale_jar", 1, !late);
    go(X);
    choose("where");
    CHECK(has("Ragna") && !strcmp(note("seek"), "LOOK FOR FISKEVÆR"));

    go(FISKEVAER);
    choose("tale_jar");
    CHECK(has("weigh it"));
    choose("bye");
    CHECK(shown("jar"));
    sleep_on_it();
    go(FISKEVAER);
    choose("tale_jar");
    choose("tale_open");
    CHECK(has("Bring your chairs") && shown("opened") && !shown("jar"));
    CHECK(!boat_calls_radio(&calls, radio) && !strcmp(note("paper"), "A LETTER"));
    if (late) {
        sleep_on_it();
        go(FISKEVAER);
    }
    choose("tale_back");
    CHECK(has("round hole") && !has("ostman"));
    CHECK(boat_calls_radio(&calls, radio) && !strcmp(radio, "Why would a fish need a stamp?"));
    CHECK(!boat_calls_radio(&calls, radio) && !offered("tale_back") && offered("bye"));
    CHECK(!strcmp(note("paper"), "A LETTER, WITH A HOLE"));
    look_about("tale_postman", 1, !late);

    // Nobody says who; somebody says who lives there, and the notebook does not repeat it.
    go(HAVNHOLMEN);
    choose("where");
    CHECK(has("postman") && has("Sildvik") && has(" of here") && !note("seek")[0]);
    choose("where");
    CHECK(!has("postman"));
    go(SALTVIKA);
    CHECK(has("it was to me"));
    if (!late) { // The one from 1996 has been opened, so he cannot pay with it.
        take(FISKEVAER);
        go(SALTVIKA);
        choose("business");
        go(FISKEVAER);
        go(FISKEVAER);
    }

    go(SILDVIK);
    CHECK(!strcmp(who(), "A MAN WITH A ROD") && shown("man with a rod") && !shown("the rod"));
    choose("tale_postman");
    CHECK(!strcmp(who(), "THE POSTMAN")
        && !strcmp(calls.objective.quay.text, "Ah. Has there been any answer?"));
    CHECK(shown("postman") && shown("the rod") && !shown("man with a rod"));
    CHECK(!strcmp(note("paper"), "SIX MORE LETTERS"));
    choose("tale_answer");
    CHECK(has("how to say this") && offered("tale_letters"));
    go(SILDVIK);
    CHECK(!strcmp(who(), "THE POSTMAN") && has("still thinking"));
    CHECK(shown("postman") && shown("the rod") && shown("opened"));
}

static void check_missing(void)
{
    // Where one of the villages is missing there is no such story, and what it left is put away.
    open_old(
        "{ heard = {}, count = 40, regard = {}, fleet = true, tale = { seen = {}, asked = {} },"
        "done = { exhibition = true } }",
        2);
    CHECK(note("paper")[0]);
    snprintf(calls.places[KIRKEVIK].name, sizeof(calls.places[KIRKEVIK].name), "Q");
    boat_calls_begin(&calls);
    CHECK(!note("paper")[0]);
    go(SALTVIKA);
    CHECK(!offered("tale_show") && offered("news"));
}

// Chapter 7: seven letters, and what everybody already knew.
#define WITH_LETTER                                                                                \
    ", bill = true, picture = true, wrote = true, herring = true, letter = true, postman = true"
#define TALE ", tale = { seen = {}, asked = {}, hole = true }"

// Choose each of the rows IDS, a word each, and then what is shown as said.
static void say_all(const char *ids)
{
    char words[200];
    snprintf(words, sizeof(words), "%s", ids);
    for (char *id = words; id;) {
        char *next = strchr(id, ' ');
        if (next)
            *next++ = 0;
        choose(id);
        CHECK(offered("bye"));
        id = next;
    }
}

static int letters_left(void)
{
    return !strcmp(note("paper"), "LETTERS TO DELIVER") ? (int)seen_by() : 0;
}

static void fetch_letters(void)
{
    char state[1100];
    snprintf(state, sizeof(state), OLD_FRIEND, WITH_LETTER, ", turn = true" TALE);
    open_old(state, 2);
    look_about("tale_letters", 1, true);
    go(SILDVIK);
    say_all("tale_letters tale_nobody");
    choose("bye"); // Nothing has been handed over yet.
    sleep_on_it();
    go(SILDVIK);
    CHECK(!letters_left());
    say_all("tale_letters tale_nobody tale_meant");
    CHECK(!strcmp(calls.objective.quay.text, "I had meant to write."));
    choose("tale_take");
    CHECK(shown("box") && letters_left() == 7);
    look_about("tale_read", 7, true);
}

// Off after the first look, a night's sleep, and then the rest of it.
static void deliver(int place)
{
    char chair[BOAT_PLUGIN_TEXT];
    snprintf(chair, sizeof(chair), "chair %s", names[place]);
    const int left = letters_left();
    go(place);
    const unsigned regard = calls.objective.quay.regard;
    choose("tale_read");
    choose("bye");
    CHECK(letters_left() == left && !shown(chair));
    go(place);
    say_all("tale_read tale_again");
    CHECK(letters_left() == left - 1 && shown(chair) && !offered("tale_read"));
    CHECK(calls.objective.quay.regard == (regard < 5 ? regard + 1 : 5));
    sleep_on_it();
    CHECK(shown(chair));
}

static bool ready(void)
{
    go(X);
    if (offered("business")) { // What is aboard was for here.
        choose("business");
        choose("bye");
        go(X);
    }
    choose(offered("where") ? "where" : "remind");
    const bool first = has("ring a bell");
    choose(offered("where") ? "where" : "remind");
    return first || has("ring a bell");
}

// The cod at the first opportunity and the lamp last.
static int letters_cod(void)
{
    static const int order[]
        = { SKJAERVIK, NORDVAAG, GRYTHOLMEN, FISKEVAER, HAVNHOLMEN, KIRKEVIK, SALTVIKA };
    char radio[BOAT_PLUGIN_RADIO_TEXT];
    fetch_letters();
    for (int i = 0; i < 4; ++i) {
        if (!i)
            look_round(
                "tale_ate", 0, false); // He has his letter, and nobody has told of the bowls.
        go(SKJAERVIK);
        CHECK(!offered("tale_ate"));
        deliver(order[i]);
    }
    CHECK(shown("cloth") == false && shown("ingrid") && shown("halvard"));
    go(FISKEVAER); // Among the other questions.
    CHECK(offered("tale_bowls"));
    choose("ask");
    choose("halvard");
    CHECK(has("seven bowls") && !strcmp(note("paper 2"), "SEVEN BOWLS. HALVARD?"));
    look_about("tale_ate", 1, true);
    go(SKJAERVIK);
    say_all("tale_ate tale_became");
    CHECK(!strcmp(calls.objective.quay.text, "I ate it. Seven bowls."));
    CHECK(shown("halvard upright") && !shown("halvard"));
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "straight"));
    choose("tale_seven");
    CHECK(has("Eight, with yours") && has("My back"));
    CHECK(!shown("halvard upright") && shown("halvard"));
    look_about("tale_cook", 1, true);
    go(GRYTHOLMEN);
    say_all("tale_cook tale_good tale_care tale_ends tale_dare");
    CHECK(!strcmp(note("paper 2"), "TELL INGRID. GENTLY."));
    look_about("tale_laugh", 1, true);
    go(NORDVAAG);
    say_all("tale_laugh tale_sorry tale_ha");
    CHECK(shown("ingrid seated") && !shown("ingrid"));
    choose("tale_three");
    CHECK(has("three bowls"));
    CHECK(!strcmp(note("paper 2"), "TELL RAGNA AND HALVARD"));
    go(FISKEVAER);
    CHECK(shown("opened"));
    say_all("tale_margin tale_scales tale_blot");
    CHECK(has("Plaster, 40 kg") && shown("margin") && !shown("opened"));
    CHECK(!strcmp(note("paper 2"), "TELL HALVARD"));
    go(SKJAERVIK);
    say_all("tale_allowed tale_may");
    CHECK(has("may have soup?") && !note("paper 2")[0] && letters_left() == 3);
    look_about("tale_read", 3, true);
    for (int i = 4; i < 7; ++i)
        deliver(order[i]);
    CHECK(!strcmp(note("paper 3"), "AGDA AND THE LAMP") && !ready());
    go(HAVNHOLMEN);
    say_all("tale_lamp tale_coat tale_port tale_never");
    CHECK(!strcmp(note("paper 3"), "ASK HIM ABOUT A LAMP"));
    go(GJESTEHAVN);
    go(GJESTEHAVN);
    say_all("tale_wheel tale_evening tale_organ tale_hums");
    CHECK(!strcmp(who(), "HIS WIFE") && has("in his sleep"));
    CHECK(!strcmp(note("paper 3"), "TELL AGDA AND THE VICAR"));
    go(KIRKEVIK);
    say_all("tale_blessing tale_held tale_bless");
    CHECK(shown("blessed") && !ready());
    go(HAVNHOLMEN);
    say_all("tale_goodnight tale_notyou tale_twice tale_sleep");
    CHECK(shown("agda asleep") && shown("dark lamp") && !shown("agda"));
    CHECK(ready() && shown("agda asleep"));
    sleep_on_it();
    go(HAVNHOLMEN);
    CHECK(shown("agda") && !shown("agda asleep") && has("resting the lamp"));
    look_about(NULL, 0, true);
    CHECK(ready());
    return 0;
}

// The lamp first, everything with a sofa aboard, Ingrid lied to and the soup cold, and none who
// told of the bowls was heard out.
static int letters_lamp(void)
{
    static const int order[]
        = { HAVNHOLMEN, SALTVIKA, KIRKEVIK, FISKEVAER, GRYTHOLMEN, SKJAERVIK, NORDVAAG };
    fetch_letters();
    char state[1300];
    snprintf(state, sizeof(state), OLD_FRIEND, WITH_LETTER ", letters = true",
        TALE ", told = { cod = 'lie' }, broke = { exhibition = true, soup = true }");
    open_old(state, 2);
    CHECK(letters_left() == 7);
    take(X);
    char cargo[BOAT_PLUGIN_TEXT];
    snprintf(cargo, sizeof(cargo), "%s", aboard());
    deliver(HAVNHOLMEN);
    go(HAVNHOLMEN);
    say_all("tale_lamp tale_coat tale_port tale_never");
    CHECK(offered("bye") && !strcmp(aboard(), cargo));
    go(GJESTEHAVN);
    say_all("tale_wheel tale_evening tale_organ");
    choose("bye"); // She says it the next time.
    go(GJESTEHAVN);
    CHECK(!strcmp(who(), "HIS WIFE") && has("in his sleep"));
    go(HAVNHOLMEN);
    say_all("tale_goodnight tale_notyou tale_twice tale_sleep");
    for (int i = 1; i < 7; ++i) {
        CHECK(strcmp(note("paper 2"), "ASK ABOUT THE PARTY"));
        deliver(order[i]);
        CHECK(!strcmp(aboard(), cargo));
        go(SKJAERVIK);
        CHECK(!offered("tale_ate"));
    }
    CHECK(!letters_left() && !strcmp(note("paper 2"), "ASK ABOUT THE PARTY"));
    CHECK(!strcmp(note("paper 3"), "TELL THE VICAR"));
    look_about("tale_bowls", 3, false); // And the vicar, who is told something else first.
    go(KIRKEVIK);
    say_all("tale_blessing tale_held tale_bless");
    go(KIRKEVIK);
    choose("tale_bowls");
    CHECK(has("seven bowls") && !strcmp(aboard(), cargo));
    go(SKJAERVIK);
    say_all("tale_ate tale_became");
    sleep_on_it(); // He is not left standing.
    go(SKJAERVIK);
    CHECK(shown("halvard") && !shown("halvard upright"));
    go(GRYTHOLMEN);
    say_all("tale_cook tale_good tale_care tale_ends tale_dare");
    go(NORDVAAG);
    say_all("tale_laugh tale_sorry tale_ha tale_three");
    CHECK(has("two photographs"));
    go(GRYTHOLMEN);
    CHECK(has("She laughed?"));
    go(SKJAERVIK);
    say_all("tale_allowed tale_may");
    CHECK(has("Hot, this time"));
    go(FISKEVAER);
    say_all("tale_margin tale_scales tale_blot");
    CHECK(!strcmp(aboard(), cargo) && ready());
    return 0;
}

// The way is told as often as it is asked, also when there is nothing else left to find.
static int letters_way(void)
{
    char state[1100];
    chart = NULL;
    snprintf(state, sizeof(state), OLD_FRIEND, ", bill = true", "");
    open_old(state, 2);
    go(X);
    for (int i = 0; i < 4; ++i) {
        choose("where");
        CHECK(has("in the cod") && !strcmp(note("seek"), "LOOK FOR GJESTEHAVN") && note("way")[0]);
    }
    go(GJESTEHAVN); // And there one is told so.
    choose("where");
    CHECK(has("right place"));
    snprintf(state, sizeof(state), OLD_FRIEND,
        WITH_LETTER ", letters = true, bowls = true,"
                    "['read SKJÆRVIK'] = true, ['read HAVNHOLMEN'] = true, lamp = true",
        TALE);
    open_old(state, 2);
    CHECK(letters_left() == 5 && note("paper 2")[0] && note("paper 3")[0]);
    go(X); // Three things are going on, and one hears of all of them.
    unsigned heard = 0;
    for (int i = 0; i < 6; ++i) {
        choose("where");
        CHECK(note("seek")[0] && note("way")[0]);
        heard |= has("Ask Halvard") ? 1u : has("Only one man") ? 2u : has("Look for") ? 4u : 8u;
    }
    CHECK(heard == 7);
    // One more place to see is worth a word, too.
    chart = &explored;
    go(X);
    choose("where");
    choose("where");
    CHECK(note("seek")[0]);
    return 0;
}

// What was asked before, and is no longer so.
static int letters_since(void)
{
    char state[1300];
    snprintf(state, sizeof(state), OLD_FRIEND, WITH_LETTER ", letters = true", TALE);
    open_old(state, 2);
    go(Y);
    CHECK(!offered("call_host") && !offered("call_tore") && boat_calls_boat(&calls));
    go(SALTVIKA);
    choose("boats");
    choose("own"); // Small ones are asked of whoever comes in their own boat.
    CHECK(!boat_calls_boat(&calls));
    for (int n = 0, seen = 0; seen < 3; ++n) {
        CHECK(n < 60);
        take(Y);
        press((BoatCallsInput) { .toggle = true });
        CHECK(offered("give_up"));
        go(Y);
        choose("give_up");
        choose("bye");
        go(Y);
        choose("help");
        CHECK(!has("as bait") && !has("since a party in 1974"));
        seen += has("put down his rod") || has("not the good one");
        choose("no");
    }
    static const struct {
        int small;
        const char *thanks;
    } brought[] = { { 2, "beside the good one" }, { 4, "ANOTHER letter?" } };
    for (int i = 0; i < 2; ++i) {
        char job[300];
        snprintf(job, sizeof(job),
            TALE ", job = { id = 'small', from = 'X', to = 'Y', small = %d, since = 0 }",
            brought[i].small);
        snprintf(state, sizeof(state), OLD_FRIEND, WITH_LETTER ", letters = true", job);
        open_old(state, 2);
        go(Y);
        choose("business");
        CHECK(has(brought[i].thanks) && !aboard()[0]);
    }
    // Ingrid asks about the cod until she has laughed, and hears the answer after that, too.
    static const char *const answers[] = { "truth", "lie" };
    for (int i = 0; i < 2; ++i) {
        snprintf(state, sizeof(state),
            "{ heard = {}, count = 9, regard = {}, fleet = true, done = { exhibition = "
            "true" WITH_LETTER ", letters = true, bowls = true, ate = true, cook = true,"
            "['read NORDVÅG'] = true }, knows = { soup = true } %s" TALE " }",
            i ? ", job = { id = 'cod', from = 'NORDVÅG', to = 'SKJÆRVIK', since = 0, back = true }"
              : "");
        open_old(state, 2);
        go(NORDVAAG);
        if (!i) {
            choose("help");
            CHECK(has("talk about my cod"));
            choose("no");
            say_all("tale_laugh tale_sorry tale_ha tale_three");
            choose("help");
            CHECK(!has("talk about my cod"));
        } else {
            say_all("tale_laugh tale_sorry tale_ha tale_three");
            choose("business");
            CHECK(has("Say it anyway"));
            choose(answers[i]);
            CHECK(has("terrible liar") && !note("note")[0]);
        }
    }
    // Whatever the story keeps besides what is done may be missing.
    snprintf(state, sizeof(state), OLD_FRIEND, WITH_LETTER ", letters = true", "");
    open_old(state, 2);
    CHECK(letters_left() == 7);
    deliver(HAVNHOLMEN);
    CHECK(letters_left() == 6 && !ready());
    return 0;
}

static uint32_t dice(uint32_t *seed, uint32_t sides)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed % sides;
}

// Whatever is chosen, in whatever order: there is always a way out of the menu, Halvard is asked
// only when it is time, nobody says too early what the soup was, and all of it can still be told.
static int letters_wander(void)
{
    static const char *const starts[]
        = { "", ", postman = true", ", postman = true, letters = true",
              ", soup = nil, cod = nil, postman = true, letters = true" };
    for (unsigned n = 0; n < 4; ++n) {
        uint32_t seed = 2463534242u + n * 7919;
        char state[1300];
        snprintf(state, sizeof(state), OLD_FRIEND,
            ", picture = true, wrote = true, herring = true, letter = true", TALE);
        if (n) {
            char more[300];
            snprintf(more, sizeof(more),
                ", picture = true, wrote = true, herring = true, letter = true%s", starts[n]);
            snprintf(state, sizeof(state), OLD_FRIEND, more, TALE);
        }
        open_old(state, 2);
        chart = n & 1 ? NULL : &explored;
        bool bowls = false, letter = false, asked = false;
        for (int i = 0;; ++i) {
            const bool idle = i < 24;
            CHECK(i < 120); // Nothing is lost by wandering about.
            const int place = (int)(idle ? dice(&seed, X + 1) : (uint32_t)i % X);
            go(place);
            for (int k = 0; k < (idle ? 7 : 40); ++k) {
                const BoatPluginQuay *quay = boat_calls_quay(&calls);
                CHECK(quay && quay->row_count && quay->row_count <= BOAT_PLUGIN_QUAY_ROWS);
                CHECK(strlen(quay->text) <= 160);
                CHECK(offered("bye") || offered("enough") || offered("no") || offered("truth"));
                bowls = bowls || has("even bowls");
                letter = letter || shown("chair SKJÆRVIK");
                CHECK(!offered("tale_ate") || (place == SKJAERVIK && bowls && letter));
                asked = asked || has("I ate it");
                CHECK(asked || (!has("care of the cod") && !has("my own cod") && !has("...Fish")));
                unsigned row = 0;
                if (idle)
                    row = dice(&seed, quay->row_count);
                else // Whatever belongs to the story, and else away.
                    while (row < quay->row_count && strncmp(quay->rows[row].id, "tale_", 5))
                        ++row;
                if (row == quay->row_count || !strcmp(quay->rows[row].id, "bye"))
                    break;
                char id[BOAT_PLUGIN_TEXT];
                memcpy(id, quay->rows[row].id, sizeof(id));
                choose(id);
            }
            if (i % 9 == 4)
                sleep_on_it();
            if (!idle && i % X == X - 1 && ready())
                break;
        }
        for (int i = 0; i < 7; ++i) {
            char chair[BOAT_PLUGIN_TEXT];
            snprintf(chair, sizeof(chair), "chair %s", names[i < GJESTEHAVN ? i : FISKEVAER]);
            CHECK(shown(chair));
        }
        CHECK(shown("ingrid seated") && shown("margin") && shown("blessed") && !note("paper")[0]);
        CHECK(!note("paper 2")[0] && !note("paper 3")[0]);
        look_round(NULL, 0, false);
    }
    chart = &explored;
    return 0;
}

static void check_bigger_boat(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    CHECK(revision.free.boat_count == 3 && !strcmp(revision.free.boats[0].id, "plan_b"));
    CHECK(!strcmp(revision.free.boats[1].id, "fishing"));
    CHECK(!strcmp(revision.free.boats[2].id, "plan_a"));
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.eager = true;
    // Four favours are not enough, and the fifth is: the word is waiting at the next place.
    static const int carried[][2] = { { SKJAERVIK, KIRKEVIK }, { FISKEVAER, SALTVIKA },
        { KIRKEVIK, HAVNHOLMEN }, { SALTVIKA, GRYTHOLMEN }, { GRYTHOLMEN, SKJAERVIK } };
    for (int n = 0; n < 5; ++n) {
        go(X);
        CHECK(!summoned(quay->text) && !offered("boat") && !offered("fishing"));
        go(GJESTEHAVN);
        CHECK(!offered("boat") && !fleet_place(&calls, "plan_b"));
        take(carried[n][0]);
        go(carried[n][1]);
        choose("business");
        if (n == 1) {
            // The second one ends where HALV FEM lies: she is offered beside a fond refusal. A
            // refused swap clears Pip's radio remark and puts both boats back, and heavy cargo
            // remains exclusive to PLAN B even while sailing HALV FEM.
            char pip_line[BOAT_PLUGIN_RADIO_TEXT];
            CHECK(offered("fishing") && offered("keep_dinghy"));
            choose("keep_dinghy");
            CHECK(offered("fishing") && !boat_calls_boat(&calls));
            choose("fishing");
            CHECK(fleet_lies(&calls, "own", names[SALTVIKA]));
            boat_calls_refuse_boat(&calls, "");
            fleet_check(&calls);
            CHECK(!boat_calls_boat(&calls) && !boat_calls_radio(&calls, pip_line));
            CHECK(fleet_lies(&calls, "fishing", names[SALTVIKA]));
            choose("fishing");
            CHECK(boat_calls_boat(&calls) == &revision.free.boats[1]);
            CHECK(boat_calls_radio(&calls, pip_line) && strstr(pip_line, "wheel"));
            go(GJESTEHAVN);
            choose("help");
            CHECK(!strstr(quay->text, "piano"));
            choose("no");
            CHECK(!offered("own")); // It lies where it was left.
            go(SALTVIKA);
            choose("own");
            CHECK(!boat_calls_boat(&calls));
            CHECK(boat_calls_radio(&calls, pip_line) && strstr(pip_line, "bucket"));
        }
    }
    CHECK(fleet_lies(&calls, "plan_b", names[GJESTEHAVN]) && !fleet_charted(&calls, "plan_b"));
    go(Y);
    CHECK(summoned(quay->text) && !strcmp(note("seek"), "LOOK FOR GJESTEHAVN") && note("way")[0]);
    CHECK(fleet_charted(&calls, "plan_b"));
    choose("where");
    CHECK(strstr(quay->text, "Gjestehavn?"));
    sleep_on_it();
    go(X);
    CHECK(!summoned(quay->text) && !offered("boat")); // Once is enough, but they still know.
    choose("where");
    CHECK(strstr(quay->text, "Gjestehavn?"));
    go(GJESTEHAVN);
    choose("boat");
    CHECK(strstr(quay->text, "PLAN B") && !boat_calls_boat(&calls));
    choose("no");
    choose("boat");
    choose("take");
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[0] && offered("own"));
    CHECK(!strcmp(quay->who, "THE HARBOUR MASTER") && !offered("boat"));

    // No room for her there: they stay in the old one, and may ask again.
    boat_calls_refuse_boat(&calls, "");
    fleet_check(&calls);
    CHECK(!boat_calls_boat(&calls) && strstr(quay->text, "farther out") && calls.open);
    choose("plan_b");
    CHECK(boat_calls_boat(&calls));
    boat_calls_refuse_boat(&calls, NULL);
    choose("plan_b");

    // She is remembered, and carries what the small one cannot. Not while something is aboard.
    sleep_on_it();
    CHECK(boat_calls_boat(&calls) && fleet_lies(&calls, "own", names[GJESTEHAVN]));
    go(GJESTEHAVN); // His wife has a word about it.
    CHECK(!strcmp(quay->who, "HIS WIFE") && strstr(quay->text, "never for a cow"));
    go(GJESTEHAVN);
    CHECK(!strcmp(quay->who, "THE HARBOUR MASTER"));
    // A declined piano stays ashore when we switch. Who comes without her hears where she is.
    choose("help");
    CHECK(strstr(quay->text, "piano"));
    choose("no");
    choose("own");
    choose("help");
    CHECK(strstr(quay->text, "over there") && offered("help") && offered("plan_b"));
    choose("help"); // Something smaller, then.
    CHECK(strstr(quay->text, "guest book"));
    choose("no");
    go(KIRKEVIK);
    choose("help");
    CHECK(strstr(quay->text, "PLAN B is in Gjestehavn"));
    CHECK(!strcmp(note("seek"), "LOOK FOR GJESTEHAVN"));
    go(GJESTEHAVN);
    choose("plan_b");
    boat_calls_refuse_boat(&calls, "");
    CHECK(!boat_calls_boat(&calls) && fleet_lies(&calls, "plan_b", names[GJESTEHAVN]));
    choose("plan_b");
    sleep_on_it();
    // A new launch has no previous loan: they begin in their own, and she lies at home.
    boat_calls_refuse_boat(&calls, "");
    fleet_check(&calls);
    CHECK(!boat_calls_boat(&calls) && fleet_lies(&calls, "plan_b", names[GJESTEHAVN]));
    // From one lent boat to the other, and both ways again.
    go(SALTVIKA);
    choose("fishing");
    go(GJESTEHAVN);
    choose("plan_b");
    CHECK(fleet_lies(&calls, "fishing", names[GJESTEHAVN]) && offered("fishing"));
    choose("fishing");
    boat_calls_refuse_boat(&calls, "plan_b");
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[0]);
    static const int heavy[][2] = { { GJESTEHAVN, KIRKEVIK }, { SALTVIKA, HAVNHOLMEN },
        { KIRKEVIK, GRYTHOLMEN }, { NORDVAAG, GJESTEHAVN } };
    static const char *const loads[] = { "PIANO FOR KIRKEVIK", "COW FOR HAVNHOLMEN",
        "BELL FOR GRYTHOLMEN", "THE COD FOR GJESTEHAVN" };
    for (int n = 0; n < 4; ++n) {
        take(heavy[n][0]);
        CHECK(!strcmp(aboard(), loads[n]));
        press((BoatCallsInput) { .toggle = true });
        CHECK(!offered("own") && !offered("fishing")); // Not with something aboard.
        go(heavy[n][1]);
        choose("business");
        CHECK(!aboard()[0]);
    }
    take(X); // And then sofas for ever.
    CHECK(aboard()[0] && !strstr(aboard(), "MITTENS"));
    press((BoatCallsInput) { .toggle = true });
    choose("give_up");
    go(SALTVIKA);
    choose("own"); // Back to the own one, also when that is refused.
    CHECK(!boat_calls_boat(&calls));
    boat_calls_refuse_boat(&calls, "plan_b");
    CHECK(boat_calls_boat(&calls));
    choose("own");
    CHECK(!boat_calls_boat(&calls) && fleet_lies(&calls, "plan_b", names[SALTVIKA]));
    go(X);
    CHECK(!offered("plan_b"));

    // An own boat and PLAN B in waiting at the same quay, with the long story going on: all can be
    // had, some of it under I WANTED TO ASK.
    open_old("{ heard = {}, count = 9, regard = {}, boat = 'fishing', knows = { soup = true },"
             "done = { exhibition = true }, lies = { own = 'GJESTEHAVN' } }",
        2);
    go(GJESTEHAVN);
    CHECK(offered("tale_paper") && offered("boat") && !offered("own"));
    choose("ask");
    CHECK(offered("own"));
    choose("own");
    CHECK(!boat_calls_boat(&calls) && fleet_lies(&calls, "fishing", names[GJESTEHAVN]));
}

// PLAN A, at Gjestehavn when the cod has come there. What is LIGHT goes in her and nothing heavy.
static void check_last_boat(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    char pip_line[BOAT_PLUGIN_RADIO_TEXT];
    // Not before the cod, and the cod is what brings her out.
    open_old("{ heard = {}, count = 12, regard = {}, fleet = true, boat = 'plan_b', done = {},"
             "lies = { own = 'SALTVIKA', fishing = 'SALTVIKA' } }",
        2);
    go(GJESTEHAVN);
    CHECK(!offered("boat") && !fleet_place(&calls, "plan_a"));
    take(NORDVAAG);
    CHECK(!strcmp(aboard(), "THE COD FOR GJESTEHAVN"));
    go(GJESTEHAVN);
    choose("business");
    CHECK(fleet_lies(&calls, "plan_a", names[GJESTEHAVN]) && fleet_charted(&calls, "plan_a"));
    CHECK(!boat_calls_boat(&calls) || strcmp(calls.objective.boat, "plan_a"));
    if (!offered("boat"))
        choose("ask");
    choose("boat");
    CHECK(!strcmp(quay->who, "THE HARBOUR MASTER") && strstr(quay->text, "I said not to ask"));
    choose("no");
    go(GJESTEHAVN);
    if (!offered("boat"))
        choose("ask");
    choose("boat");
    choose("take");
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[2] && strstr(quay->text, "Do not ask"));
    CHECK(boat_calls_radio(&calls, pip_line) && strstr(pip_line, "arms"));
    CHECK(fleet_lies(&calls, "plan_b", names[GJESTEHAVN]) && !fleet_place(&calls, "plan_a"));
    fleet_check(&calls);
    // No room: back in PLAN B, and PLAN A is theirs all the same.
    boat_calls_refuse_boat(&calls, "plan_b");
    fleet_check(&calls);
    CHECK(fleet_lies(&calls, "plan_a", names[GJESTEHAVN]) && calls.open);
    if (!offered("plan_a"))
        choose("boats");
    choose("plan_a");
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[2] && strstr(quay->text, "rocks"));
    sleep_on_it();
    fleet_check(&calls);
    CHECK(!strcmp(calls.objective.boat, "plan_a"));
    go(GJESTEHAVN);
    CHECK(!strcmp(quay->who, "HIS WIFE") && strstr(quay->text, "for leaving"));
    go(GJESTEHAVN);
    CHECK(strcmp(quay->who, "HIS WIFE"));
    // She lies where she is left, and nowhere else.
    go(SALTVIKA);
    if (!offered("fishing"))
        choose("boats");
    choose("fishing");
    CHECK(fleet_lies(&calls, "plan_a", names[SALTVIKA]));
    go(KIRKEVIK);
    CHECK(!offered("plan_a") && !offered("boats"));

    // No cow, no bell, no sofa. Mittens, yes.
    open_old("{ heard = {}, count = 30, regard = {}, fleet = true, plan_a = true, boat = 'plan_a',"
             "done = { wheel = true, soup = true }, lies = {} }",
        2);
    for (int n = 0; n < 24; ++n) {
        const int at = n % X;
        go(at);
        if (!offered("help") && offered("bye"))
            choose("bye");
        if (!offered("help"))
            continue;
        choose("help");
        for (int k = 0; k < 2 && !aboard()[0]; ++k) {
            if (offered("yes"))
                choose("yes");
            else if (offered("help")) // PLAN B is over there; something smaller, then.
                choose("help");
        }
        static const char *const big[] = { "PIANO", "COW", "BELL", "COD FOR", "SOFA" };
        for (unsigned i = 0; i < sizeof(big) / sizeof(*big); ++i)
            CHECK(!strstr(aboard(), big[i]));
        if (aboard()[0]) {
            if (!offered("give_up"))
                choose("bye");
            press((BoatCallsInput) { .toggle = true });
            choose("give_up");
        }
    }
}

// Every boat at one quay, with the long story, a favour and a boat to ask about: six rows at most,
// and each of them can be had.
static void check_crowded_quay(void)
{
    static const char *const ids[] = { "own", "fishing", "plan_b", "plan_a" };
    static const char *const more[] = { "", "plan_a = true, done = { exhibition = true }",
        "plan_a = true, done = { exhibition = true, ready = true, rung = true, party = true }" };
    for (int place = 0; place < X; ++place)
        for (int m = 1; m < 3; ++m)
            for (int mine = 0; mine < 4; ++mine)
                for (int to = 0; to < 4; ++to) {
                    if (to == mine)
                        continue;
                    char state[700], lies[300] = "";
                    for (int i = 0; i < 4; ++i)
                        if (i != mine)
                            snprintf(lies + strlen(lies), sizeof(lies) - strlen(lies),
                                "%s = '%s', ", ids[i], names[place]);
                    snprintf(state, sizeof(state),
                        "{ heard = {}, regard = {}, count = 20, fleet = true, %s%s%s%s, %s, "
                        "lies = { %s } }",
                        mine ? "boat = '" : "", mine ? ids[mine] : "", mine ? "'" : "",
                        mine ? "" : "summoned = true", more[m], lies);
                    open_old(state, 2);
                    go(place);
                    for (int k = 0; k < 2 && !offered(ids[to]); ++k) {
                        CHECK(calls.objective.quay.row_count <= 6);
                        choose(offered("boats") ? "boats" : offered("ask") ? "ask" : "bye");
                    }
                    CHECK(offered(ids[to]));
                    choose(ids[to]);
                    fleet_check(&calls);
                    CHECK(!strcmp(calls.objective.boat[0] ? calls.objective.boat : "own", ids[to]));
                }
}

// What saves from before each boat had its place say of the boats, and where they are then.
static void check_old_fleets(void)
{
    static const struct {
        const char *state, *boat, *own, *fishing, *plan_b, *plan_a;
    } saves[] = {
        { "count = 0, done = {}", "", NULL, "SALTVIKA", NULL, NULL },
        { "count = 3, done = {}", "", NULL, "SALTVIKA", NULL, NULL },
        { "count = 3, done = {}, boat = 'fishing'", "fishing", "SALTVIKA", NULL, NULL, NULL },
        { "count = 6, done = {}, boat = 'fishing', summoned = true", "fishing", "SALTVIKA", NULL,
            "GJESTEHAVN", NULL },
        { "count = 9, done = {}, fleet = true", "", NULL, "SALTVIKA", "GJESTEHAVN", NULL },
        { "count = 9, done = {}, fleet = true, boat = 'plan_b'", "plan_b", "SALTVIKA", "SALTVIKA",
            NULL, NULL },
        // In the middle of the party, in her and out of her, and when it is over.
        { "count = 20, done = { ready = true, rung = true }, fleet = true, boat = 'plan_b', "
          "party = { got = { SALTVIKA = true } }",
            "plan_b", "SALTVIKA", "SALTVIKA", NULL, NULL },
        { "count = 20, done = { ready = true, rung = true }, fleet = true, "
          "party = { got = { SALTVIKA = true } }",
            "", NULL, "SALTVIKA", "GJESTEHAVN", NULL },
        { "count = 20, done = { ready = true, rung = true, party = true }, fleet = true, "
          "boat = 'fishing'",
            "fishing", "SALTVIKA", NULL, "GJESTEHAVN", NULL },
        // The place was there once, or nobody lives there.
        { "count = 9, done = {}, fleet = true, lies = { plan_b = 'NOWHERE', fishing = 'X' }", "",
            NULL, "X", "GJESTEHAVN", NULL },
        // The cod has arrived: PLAN A is out, also in the middle of the party and after it. Not for
        // somebody who has never asked for PLAN B.
        { "count = 9, done = { exhibition = true }, fleet = true", "", NULL, "SALTVIKA",
            "GJESTEHAVN", "GJESTEHAVN" },
        { "count = 9, done = { exhibition = true }, fleet = true, boat = 'plan_b'", "plan_b",
            "SALTVIKA", "SALTVIKA", NULL, "GJESTEHAVN" },
        { "count = 20, done = { exhibition = true, ready = true, rung = true }, fleet = true, "
          "boat = 'plan_b', party = { got = { SALTVIKA = true } }",
            "plan_b", "SALTVIKA", "SALTVIKA", NULL, "GJESTEHAVN" },
        { "count = 20, done = { exhibition = true, ready = true, rung = true, party = true }, "
          "fleet = true",
            "", NULL, "SALTVIKA", "GJESTEHAVN", "GJESTEHAVN" },
        { "count = 9, done = { exhibition = true }", "", NULL, "SALTVIKA", "GJESTEHAVN", NULL },
        { "count = 9, done = { exhibition = true }, fleet = true, plan_a = true, boat = 'plan_a', "
          "lies = { own = 'X', plan_b = 'KIRKEVIK' }",
            "plan_a", "X", "SALTVIKA", "KIRKEVIK", NULL },
    };
    for (unsigned n = 0; n < sizeof(saves) / sizeof(*saves); ++n) {
        char state[600];
        snprintf(state, sizeof(state), "{ heard = {}, regard = {}, %s }", saves[n].state);
        open_old(state, 2);
        for (int pass = 0; pass < 2; ++pass) { // And once more: now it is kept.
            fleet_check(&calls);
            CHECK(!strcmp(calls.objective.boat, saves[n].boat));
            const char *const ids[] = { "own", "fishing", "plan_b", "plan_a" };
            const char *const want[]
                = { saves[n].own, saves[n].fishing, saves[n].plan_b, saves[n].plan_a };
            for (int i = 0; i < 4; ++i) {
                const char *at = fleet_place(&calls, ids[i]);
                CHECK(!at == !want[i] && (!at || !strcmp(at, want[i])));
            }
            sleep_on_it();
        }
    }
}

// A world with other villages: the boats wait where most people live, always at the same place.
static void check_other_world(void)
{
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_calls_start(&calls, &revision, &world, &d));
    boat_calls_begin(&calls);
    calls.eager = true;
    fleet_check(&calls);
    const char *first = fleet_place(&calls, "fishing");
    CHECK(first);
    char kept[BOAT_PLUGIN_TEXT];
    snprintf(kept, sizeof(kept), "%s", first);
    unsigned home = 0;
    while (strcmp(calls.places[home].name, kept))
        ++home;
    for (unsigned i = 0; i < calls.place_count; ++i)
        CHECK(calls.places[i].people <= calls.places[home].people);
    // All of it, once: seven small favours, and each boat where it is first said to be.
    for (int n = 0; n < 7; ++n) {
        unsigned from = 0;
        while (!calls.places[from].people)
            ++from;
        lie((BoatVec2) { 0, 5000 }, 20, .1);
        lie(calls.circles[from].position, 0, 1.2);
        if (!offered("help")) // A message, or something to hear out first.
            choose("bye");
        choose("help");
        choose("yes");
        for (unsigned to = 0; to < calls.place_count && !offered("business"); ++to) {
            lie((BoatVec2) { 0, 5000 }, 20, .1);
            lie(calls.circles[to].position, 0, 1.2);
        }
        choose("business");
        fleet_check(&calls);
    }
    const char *big = fleet_place(&calls, "plan_b");
    CHECK(big && fleet_lies(&calls, "fishing", kept));
    unsigned at = 0;
    while (strcmp(calls.places[at].name, big))
        ++at;
    lie((BoatVec2) { 0, 5000 }, 20, .1);
    lie(calls.circles[at].position, 0, 1.2);
    choose(offered("boat") ? "boat" : "call_host");
    choose("take");
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[0]);
    CHECK(fleet_lies(&calls, "own", calls.places[at].name));
    // No cod comes to this world: PLAN A after eight favours, where PLAN B was. They are told.
    CHECK(!fleet_place(&calls, "plan_a"));
    for (int n = 0; n < 6 && !fleet_place(&calls, "plan_a"); ++n) {
        unsigned from = 0;
        while (!calls.places[from].people)
            ++from;
        lie((BoatVec2) { 0, 5000 }, 20, .1);
        lie(calls.circles[from].position, 0, 1.2);
        if (!offered("help"))
            choose("bye");
        choose("help");
        if (!offered("yes"))
            choose("help");
        choose("yes");
        for (unsigned to = 0; to < calls.place_count && !offered("business"); ++to) {
            lie((BoatVec2) { 0, 5000 }, 20, .1);
            lie(calls.circles[to].position, 0, 1.2);
        }
        choose("business");
        fleet_check(&calls);
    }
    CHECK(fleet_lies(&calls, "plan_a", calls.places[at].name));
    lie((BoatVec2) { 0, 5000 }, 20, .1);
    lie(calls.circles[at].position, 0, 1.2);
    for (int n = 0; n < 2 && !offered("boat"); ++n)
        choose(offered("ask") ? "ask" : "bye");
    choose("boat");
    CHECK(strstr(calls.objective.quay.text, "I said not to ask"));
    choose("take");
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[2]);
    CHECK(fleet_lies(&calls, "plan_b", calls.places[at].name));
}

// As many places as there may be, with everybody a friend: what is told at once must fit a batch.
static void check_crowd(void)
{
    static char called[BOAT_CALLS_PLACES][BOAT_PLUGIN_TEXT];
    static BoatArchipelagoPlace places32[BOAT_CALLS_PLACES];
    static BoatArchipelagoResident people32[BOAT_CALLS_PLACES];
    for (int i = 0; i < BOAT_CALLS_PLACES; ++i) {
        snprintf(called[i], sizeof(called[i]), "A VERY LONG NAME, NO %02d", i);
        places32[i] = (BoatArchipelagoPlace) { called[i], { (float)i * 1000, 0 }, 70 };
        people32[i].start = people32[i].end = (BoatVec3) { (float)i * 1000, 0, 0 };
    }
    const BoatGeneratedWorld crowd = { .places = places32,
        .place_count = BOAT_CALLS_PLACES,
        .residents = people32,
        .resident_count = BOAT_CALLS_PLACES };
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_calls_start(&calls, &revision, &crowd, &d));
    boat_calls_begin(&calls);
    calls.eager = true;
    for (int n = 0; n < 60; ++n) {
        lie((BoatVec2) { 0, 5000 }, 20, .1);
        lie(places32[n % BOAT_CALLS_PLACES].position, 0, 1.2);
        CHECK(calls.revision && calls.open);
        choose(offered("where") ? "where" : "news");
        if (offered("business"))
            choose("business");
        else if (offered("help")) {
            choose("help");
            choose("yes");
        }
        if (n % 7 == 0) {
            static unsigned char bytes[BOAT_CALLS_BYTES];
            const size_t size = boat_calls_encode(&calls, bytes, sizeof(bytes));
            CHECK(size && boat_calls_decode(&calls, bytes, size));
            boat_calls_begin(&calls);
            CHECK(calls.revision);
        }
    }
}

static void check_file(const char *folder)
{
    static BoatCallsSave save;
    char path[1100], backup[1200], rejected[1200];
    CHECK(boat_world_file(folder, "lofoten", false, BOAT_MADE_FAVOURS, path, sizeof(path)));
    snprintf(backup, sizeof(backup), "%s.bak", path);
    snprintf(rejected, sizeof(rejected), "%s.rejected", path);
    boat_file_remove_save(path);
    CHECK(boat_calls_open(&save, &calls, &revision, &all, path, false, NULL));
    calls.eager = true;
    boat_calls_keep(&save, &calls);
    CHECK(!boat_file_exists(path)); // Nothing has happened yet.
    take(SALTVIKA);
    boat_calls_keep(&save, &calls);
    CHECK(boat_file_exists(path));
    go(X);
    boat_calls_keep(&save, &calls);
    CHECK(boat_calls_open(&save, &calls, &revision, &all, path, false, NULL) && aboard()[0]);
    // Damaged: the backup still has the lunch.
    CHECK(boat_file_write_atomic(path, "FAV1 what", 9));
    CHECK(boat_calls_open(&save, &calls, &revision, &all, path, false, NULL));
    CHECK(boat_file_exists(rejected) && aboard()[0]);
    boat_calls_keep(&save, &calls);
    CHECK(boat_file_exists(path));
    // Without a file they still talk.
    CHECK(boat_calls_open(&save, &calls, &revision, &all, NULL, false, NULL) && !aboard()[0]);
    boat_calls_keep(&save, &calls);
    // Pure-C anchor & world_tick header reader (FAV1, FAV2, FAV3, backup fallback).
    BoatVec2 anchor = { 0 };
    float heading = 0.0f;
    bool tick_set = false;
    uint64_t world_tick = 0;
    CHECK(!boat_calls_saved_anchor(NULL, &anchor, &heading, &tick_set, &world_tick) && !tick_set);
    CHECK(!boat_calls_saved_anchor("", &anchor, &heading, &tick_set, &world_tick) && !tick_set);
    CHECK(!boat_calls_saved_anchor(path, &anchor, &heading, &tick_set, &world_tick)
        && !tick_set); // Still FAV1 (unanchored, no world_tick).
    CHECK(boat_calls_open(&save, &calls, &revision, &all, path, true, NULL));
    calls.anchored = true;
    calls.anchor = (BoatVec2) { 1234.5f, -678.25f };
    calls.heading = 1.75f;
    ++calls.changes;
    boat_calls_keep(&save, &calls); // FAV2 anchored.
    CHECK(boat_calls_saved_anchor(path, &anchor, &heading, &tick_set, &world_tick) && !tick_set);
    CHECK(fabsf(anchor.x - 1234.5f) < 1e-3f && fabsf(anchor.y - (-678.25f)) < 1e-3f
        && fabsf(heading - 1.75f) < 1e-3f);
    boat_calls_set_world_tick(&calls, 4200, true);
    calls.anchor = (BoatVec2) { -512.0f, 999.5f };
    calls.heading = -0.85f;
    ++calls.changes;
    boat_calls_keep(&save, &calls); // FAV3 anchored + world_tick.
    CHECK(boat_calls_saved_anchor(path, &anchor, &heading, &tick_set, &world_tick));
    CHECK(tick_set && world_tick == 4200);
    CHECK(fabsf(anchor.x - (-512.0f)) < 1e-3f && fabsf(anchor.y - 999.5f) < 1e-3f
        && fabsf(heading - (-0.85f)) < 1e-3f);
    // Corrupt primary falls back to backup (which boat_file_write_atomic rotated from FAV3).
    CHECK(boat_file_write_atomic(path, "NOPE", 4));
    anchor = (BoatVec2) { 0 };
    heading = 0.0f;
    tick_set = false;
    world_tick = 0;
    CHECK(boat_calls_saved_anchor(path, &anchor, &heading, &tick_set, &world_tick));
    CHECK(tick_set && world_tick == 4200);
    CHECK(fabsf(anchor.x - (-512.0f)) < 1e-3f && fabsf(anchor.y - 999.5f) < 1e-3f
        && fabsf(heading - (-0.85f)) < 1e-3f);
    // FAV3 unanchored still reports saved world_tick.
    calls.anchored = false;
    boat_calls_set_world_tick(&calls, 98765, true);
    boat_calls_keep(&save, &calls);
    tick_set = false;
    world_tick = 0;
    CHECK(!boat_calls_saved_anchor(path, &anchor, &heading, &tick_set, &world_tick));
    CHECK(tick_set && world_tick == 98765);
    // Clean up test save so subsequent runs start fresh.
    boat_file_remove_save(path);
}

// A save from before the villages had Norwegian names: friends, the cat, and what they were told.
static void check_renamed(void)
{
    static const char old[]
        = "return { init = function(c) return { heard = {}, done = {}, count = 3,"
          "regard = { NORDVAG = 3, SALTVIK = 5 }, asked = { ['halvard SKARVIK'] = 1 },"
          "recall = { KYRKVIK = 'From Nordvag, by way of Gasthamn.' }, seek = 'SKARVIK',"
          "job = { id = 'cat', from = 'HAMNHOLM', since = 0, calls = 1,"
          "visited = { GRYTHOLM = true } } }, {"
          "{ kind = 'hud.set', generation = c.generation, id = 'way', label = 'EAST OF SALTVIK',"
          "value = 0 }, { kind = 'hud.set', generation = c.generation, id = 'seek',"
          "label = 'LOOK FOR SKARVIK', value = 0 } } end, update = function(c, s) return s, {} end "
          "}";
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    calls.objective = (BoatPluginObjective) {
        .generation = 1, .rng = 5, .places_enabled = true, .state_version = 1
    };
    CHECK(boat_plugin_objective_step(&calls.objective, old, sizeof(old) - 1,
              BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &d)
        == BOAT_PLUGIN_OK);
    static unsigned char bytes[BOAT_CALLS_BYTES];
    const size_t size = boat_calls_encode(&calls, bytes, sizeof(bytes));
    CHECK(size && boat_calls_start(&calls, &revision, &all, NULL));
    CHECK(boat_calls_decode(&calls, bytes, size));
    boat_calls_begin(&calls);
    calls.eager = true;
    CHECK(calls.revision && calls.objective.state_version == 3);
    CHECK(standing(NORDVAAG).regard == 3 && standing(SALTVIKA).regard == 5);
    CHECK(!strcmp(note("seek"), "LOOK FOR SKJ\xc3\x86RVIK") && !note("way")[0]);
    go(KIRKEVIK);
    CHECK(!strcmp(calls.objective.quay.text, "From Nordv\xc3\xa5g, by way of Gjestehavn."));
    go(GRYTHOLMEN); // They have been asked about the cat.
    CHECK(!offered("business"));
    go(SALTVIKA);
    CHECK(offered("business"));
}

// LV3: STAY THE NIGHT (rorbu, morning greeting, hot soup explicit policy, night quiet menu,
// authored party light-hold protection, and FAV3 world-clock persistence).
static void check_night_rhythm(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    boat_calls_begin(&calls);
    calls.eager = true;
    // Evening / night at Saltvika: quiet night greeting, no "news", STAY THE NIGHT offered.
    const uint64_t night_tick = 13 * BOAT_HOUR_TICKS; // 09:00 + 13h = 22:00
    boat_calls_set_world_tick(&calls, night_tick, false);
    go(HAVNHOLMEN);
    CHECK(offered("stay_night") && offered("help") && !offered("news"));
    CHECK(strstr(quay->text, "rorbu") || strstr(quay->text, "rorbun"));
    // Choosing STAY THE NIGHT shows rorbu offer; declining lets player sail on at night.
    choose("stay_night");
    CHECK(offered("stay_night_confirm") && offered("no"));
    choose("no");
    BoatPluginSleep req = { 0 };
    CHECK(!boat_calls_take_sleep(&calls, &req));
    // Confirming STAY THE NIGHT emits day.sleep (07:30 + rorbu caption) and morning greeting.
    choose("stay_night");
    choose("stay_night_confirm");
    CHECK(boat_calls_take_sleep(&calls, &req) && req.requested && req.hour == BOAT_MORNING_HOUR
        && req.caption[0]);
    CHECK(!boat_calls_take_sleep(&calls, &req)); // One-shot.
    CHECK(!calls.open); // Menu closed during transition, ready to reopen with morning greeting.
    CHECK(strstr(quay->text, "morning") || strstr(quay->text, "morgon"));
    CHECK(offered("news")); // Daytime menu restored for morning!
    uint64_t woke = 0;
    CHECK(boat_calls_advance_morning(&calls, night_tick, req.hour, &woke));
    CHECK(woke > night_tick && fabsf(boat_local_hour(woke) - BOAT_MORNING_HOUR) < 1e-4f);

    // FAV3 save preserves world_tick across reload; FAV1/FAV2 remain readable.
    static unsigned char bytes[BOAT_CALLS_BYTES];
    const size_t sz = boat_calls_encode(&calls, bytes, sizeof(bytes));
    CHECK(sz > 25 && !memcmp(bytes, "FAV3", 4));
    CHECK(boat_calls_start(&calls, &revision, &all, NULL));
    CHECK(boat_calls_decode(&calls, bytes, sz));
    CHECK(calls.world_tick_set && calls.world_tick == woke);
    boat_calls_begin(&calls);
    calls.eager = true;

    // Hot soup policy: explicit warning when sleeping with warm soup; declining keeps it hot,
    // confirming explicitly cools/spoils it and emits day.sleep + cold-soup morning greeting.
    go(GRYTHOLMEN);
    choose("help");
    choose("yes");
    CHECK(strstr(aboard(), "SOUP") || strstr(aboard(), "SOPPA"));
    choose("bye");
    boat_calls_set_world_tick(&calls, night_tick, false);
    go(HAVNHOLMEN);
    choose("stay_night");
    CHECK(strstr(quay->text, "soup") || strstr(quay->text, "soppan"));
    choose("no"); // Keep sailing at night; soup stays hot!
    CHECK(!boat_calls_take_sleep(&calls, &req));
    choose("stay_night");
    choose("stay_night_confirm"); // Explicitly let soup go cold overnight.
    CHECK(boat_calls_take_sleep(&calls, &req) && req.requested);
    CHECK(strstr(quay->text, "cold") || strstr(quay->text, "kallnade"));
    go(SKJAERVIK);
    choose("business");
    CHECK(strstr(quay->text, "Cold") || strstr(quay->text, "Kall"));

    // Authored light hold (hour.held): advance_morning and take_sleep both refuse time skips!
    calls.objective.hour = (BoatHourWish) { .held = true, .hour = 21.0f, .over = 6.0f };
    calls.sleep = (BoatPluginSleep) { .requested = true, .hour = 7.5f };
    CHECK(!boat_calls_take_sleep(&calls, &req));
    uint64_t stayed = 0;
    CHECK(!boat_calls_advance_morning(&calls, night_tick, BOAT_MORNING_HOUR, &stayed)
        && stayed == night_tick);
}

// The night fisher sails one of the player's other boats over while they sleep.
static void evening(int place)
{
    boat_calls_set_world_tick(&calls, 13 * BOAT_HOUR_TICKS, false); // 22:00
    go(place);
}

static void bring(const char *id, const char *said, const char *in_swedish)
{
    char row[BOAT_PLUGIN_TEXT];
    snprintf(row, sizeof(row), "fetch_%s", id);
    choose("stay_night");
    CHECK(offered("stay_night_confirm") && offered("no") && offered(row));
    CHECK(strstr(calls.objective.quay.text, "night fisher")
        && strstr(twin_quay.text, "nattfiskaren"));
    calls.sleep = (BoatPluginSleep) { 0 };
    choose(row);
    BoatPluginSleep sleep = { 0 };
    CHECK(boat_calls_take_sleep(&calls, &sleep) && sleep.hour == BOAT_MORNING_HOUR);
    CHECK(!calls.open && strstr(calls.objective.quay.text, "Good morning")
        && strstr(calls.objective.quay.text, said) && strstr(twin_quay.text, in_swedish));
    CHECK(fleet_lies(&calls, id, boat_calls_place(&calls)) && fleet_charted(&calls, id));
}

static void check_overnight(void)
{
    const BoatPluginQuay *quay = &calls.objective.quay;
    static const char *const ids[] = { "own", "fishing", "plan_b", "plan_a" };
    static const char *const said[]
        = { "time to think", "eleven minutes", "he was parking", "both hands" };
    static const char *const sagt[]
        = { "hunnit t\xc3\xa4nka", "elva minuter", "han parkerade", "nderna p\xc3\xa5 ratten" };
    // Each of them, to somebody who is in each of the others, with a reload at every turn.
    for (int in = 0; in < 4; ++in) {
        char state[600];
        static const char *const homes[] = { "SALTVIKA", "KIRKEVIK", "GJESTEHAVN", "NORDVÅG" };
        size_t n = (size_t)snprintf(state, sizeof(state),
            "{ heard = {}, count = 12, regard = {}, done = {}, fleet = true, plan_a = true, "
            "halvfem = true, %s%s%s lies = {",
            in ? "boat = '" : "", in ? ids[in] : "", in ? "'," : "");
        for (int id = 0; id < 4; ++id)
            if (id != in)
                n += (size_t)snprintf(
                    state + n, sizeof(state) - n, " %s = '%s',", ids[id], homes[id]);
        snprintf(state + n, sizeof(state) - n, " } }");
        open_old(state, 2);
        for (int id = 0; id < 4; ++id) {
            if (id == in)
                continue;
            evening(SKJAERVIK);
            bring(ids[id], said[id], sagt[id]);
            sleep_on_it(); // Left in the middle of the night.
            CHECK(fleet_lies(&calls, ids[id], "SKJÆRVIK"));
            fleet_check(&calls);
        }
        // All are here now: no more rows than before, and the old words.
        evening(SKJAERVIK);
        choose("stay_night");
        CHECK(quay->row_count == 2 && !strstr(quay->text, "night fisher"));
        choose("stay_night_confirm");
        CHECK(strstr(quay->text, "Fresh coffee"));
        calls.open = true; // As the game does in the morning.
        choose("boats");
        CHECK(quay->row_count == 4 && !strstr(quay->text, "left them"));
        choose(ids[in == 1 ? 2 : 1]);
        CHECK(!strstr(quay->text, "where you left"));
    }
    // The second time in other words, and when people call on each other again he comes in.
    open_old("{ heard = {}, count = 12, regard = {}, done = {}, fleet = true, halvfem = true }", 2);
    evening(KIRKEVIK);
    bring("plan_b", "he was parking", "han parkerade");
    evening(NORDVAAG);
    bring("plan_b", "left at once", "gick genast");
    CHECK(strstr(quay->text, "PLAN B") && strstr(twin_quay.text, "PLAN B"));
    evening(KIRKEVIK);
    bring("plan_b", "did not like to ask", "ville inte fr\xc3\xa5ga");
    evening(NORDVAAG);
    bring("plan_b", "left at once", "gick genast");
    open_old("{ heard = {}, count = 20, regard = {}, fleet = true, halvfem = true, "
             "done = { ready = true, rung = true, party = true }, ferried = { own = 1 } }",
        2);
    lie((BoatVec2) { 0, 5000 }, 20, 1);
    evening(KIRKEVIK);
    bring("fishing", "eleven minutes", "elva minuter");

    // With something aboard the favour goes on, and boats are not changed until it is done.
    open_old("{ heard = {}, count = 6, regard = {}, done = { bell = true }, boat = 'fishing', "
             "fleet = true }",
        2);
    take(KIRKEVIK);
    CHECK(!strcmp(aboard(), "WEDDING CAKE"));
    evening(NORDVAAG);
    bring("plan_b", "he was parking", "han parkerade");
    CHECK(!strcmp(aboard(), "WEDDING CAKE") && standing(HAVNHOLMEN).goal);
    CHECK(!offered("plan_b") && !offered("swap") && !offered("boats"));
    sleep_on_it();
    CHECK(!strcmp(aboard(), "WEDDING CAKE") && fleet_lies(&calls, "plan_b", "NORDVÅG"));
    go(HAVNHOLMEN);
    choose("business");
    CHECK(!strstr(quay->text, "bungalow") && !aboard()[0]);
    go(NORDVAAG);
    choose("plan_b");
    CHECK(!strcmp(calls.objective.boat, "plan_b") && fleet_lies(&calls, "fishing", "NORDVÅG"));

    // Nobody asks the night fisher while there is hot soup: it is that or the night. Cold, he
    // sails.
    open_old(
        "{ heard = {}, count = 6, regard = {}, done = {}, boat = 'fishing', fleet = true }", 2);
    take(GRYTHOLMEN);
    evening(KIRKEVIK);
    choose("stay_night");
    CHECK(quay->row_count == 2 && strstr(quay->text, "soup") && !offered("fetch_plan_b"));
    choose("stay_night_confirm");
    evening(KIRKEVIK);
    bring("plan_b", "he was parking", "han parkerade");

    // Nor for a boat that is not theirs yet, or that nobody else dares to start.
    open_old("{ heard = {}, count = 6, regard = {}, done = {} }", 2);
    evening(KIRKEVIK);
    choose("stay_night");
    CHECK(quay->row_count == 2);
    // A row that is out of date moves nothing.
    open_old("{ heard = {}, count = 9, regard = {}, done = {}, fleet = true }", 2);
    evening(KIRKEVIK);
    choose("stay_night");
    CHECK(offered("fetch_plan_b") && !offered("fetch_fishing") && !offered("fetch_plan_a"));
    choose("no");
    CHECK(fleet_lies(&calls, "plan_b", "GJESTEHAVN"));
    // On the evening of the party nobody sleeps.
    open_old("{ heard = {}, count = 20, regard = {}, fleet = true, halvfem = true, "
             "tale = { seen = {}, asked = {} }, done = { ready = true, rung = true } }",
        2);
    evening(KIRKEVIK);
    CHECK(calls.objective.hour.held && !offered("stay_night"));
}

static const char *folder;
#define CASE(name, ...)                                                                            \
    static int name(void)                                                                          \
    {                                                                                              \
        __VA_ARGS__;                                                                               \
        return 0;                                                                                  \
    }
CASE(calling, check_calling())
CASE(talk, check_talk())
CASE(everyone, check_everyone())
CASE(questions, check_questions())
CASE(postman, check_postman())
CASE(carried, check_carried())
CASE(older_saves, check_unmarked(); check_renamed())
CASE(story, tell_story(0))
CASE(story_late, tell_story(1); check_missing())
CASE(favours, check_favours())
CASE(bigger_boat, check_bigger_boat())
CASE(crowd, check_crowd())
CASE(file, check_file(folder))
CASE(old_fleets, check_old_fleets())
CASE(last_boat, check_last_boat())
CASE(crowded_quay, check_crowded_quay())
CASE(other_world, check_other_world())
CASE(night_rhythm, check_night_rhythm())
CASE(overnight, check_overnight())

// The first argument is a folder to write in; the rest is that of support/boat_test_cases.h.
int main(int argc, char **argv)
{
    static const TestCase cases[] = { TEST_CASE(calling), TEST_CASE(talk), TEST_CASE(older_saves),
        TEST_CASE(file), TEST_CASE(old_fleets), TEST_CASE(last_boat), TEST_CASE(crowded_quay),
        TEST_CASE(other_world), TEST_CASE(night_rhythm), SLOW_CASE(overnight), SLOW_CASE(everyone),
        SLOW_CASE(questions), SLOW_CASE(postman), SLOW_CASE(carried), SLOW_CASE(story),
        SLOW_CASE(story_late), SLOW_CASE(letters_cod), SLOW_CASE(letters_lamp),
        SLOW_CASE(letters_way), SLOW_CASE(letters_since), SLOW_CASE(letters_wander),
        SLOW_CASE(favours), SLOW_CASE(bigger_boat), SLOW_CASE(crowd) };
    CHECK(argc >= 2);
    folder = argv[1];
    world = (BoatGeneratedWorld) { .places = places,
        .place_count = sizeof(places) / sizeof(*places),
        .residents = residents,
        .resident_count = sizeof(residents) / sizeof(*residents) };
    for (int i = 0; i <= NAMES; ++i) { // SALTVIKA is the easternmost.
        every[i] = (BoatArchipelagoPlace) { names[i], { (float)i * 1000, 0 }, 70 };
        inhabitants[i].start = inhabitants[i].end = (BoatVec3) { (float)i * 1000, 0, 0 };
    }
    all = (BoatGeneratedWorld) { .places = every,
        .place_count = NAMES + 1,
        .residents = inhabitants,
        .resident_count = NAMES + 1 };
    BoatPluginDiagnostic d = { 0 };
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    CHECK(entry && boat_plugin_catalog_decode(entry, &revision, &d));
    CHECK(boat_explored_init(&explored, (BoatRect) { -8000, -8000, 16000, 16000 }));
    twin_open();
    const int result = test_cases_main(cases, TEST_CASE_COUNT(cases), argc - 1, argv + 1);
    twin_close();
    boat_plugin_revision_release(&revision);
    if (argc == 2 && !result)
        puts("calls: lying still, leaving, the talk, the story, favours and their file passed");
    return result;
}
