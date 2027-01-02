// The second party of plugins/village-favours in the shipped Lofoten: fetched in several orders,
// left and opened again at every link, and with the boats really under way. And ever after: the
// favours, next year's invitations and the boats that sail between the villages. On a virtual
// clock.
#include "core/boat_clock.h"
#include "core/boat_convoy.h"
#include "core/boat_math.h"
#include "core/boat_route_search.h"
#include "core/boat_scene_definition.h"
#include "plugins/boat_plugin_catalog.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_calls.h"
#include "session/boat_calls_save.h"
#include "support/boat_test_cases.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "village party check failed at %d: %s\n", __LINE__, #condition);       \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

#include "support/village_fleet.h"
#include "support/village_twin.h"

enum { SEVEN = 7, HOST = SEVEN, ROD, BOTH };
static const char *const names[] = { "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG", "GRYTHOLMEN",
    "SKJÆRVIK", "FISKEVÆR", "GJESTEHAVN", "SILDVIK" };
static BoatWorldPack pack;
static BoatPluginRevision revision;
static BoatCalls calls;

// What everybody has when they are ready, and MORE of the story's DONE and of the state.
#define READY                                                                                      \
    "{ heard = {}, count = 14, fleet = true, summoned = true, regard = {}, "                       \
    "knows = { cod = true, letter = true }, tale = { seen = {}, asked = {} }, "                    \
    "done = { lunch = true, soup = true, cod = true, exhibition = true, picture = true, "          \
    "wrote = true, herring = true, letter = true, postman = true, letters = true, "                \
    "['read SALTVIKA'] = true, ['read HAVNHOLMEN'] = true, ['read KIRKEVIK'] = true, "             \
    "['read NORDVÅG'] = true, ['read GRYTHOLMEN'] = true, ['read SKJÆRVIK'] = true, "              \
    "['read FISKEVÆR'] = true, delivered = true, bowls = true, ate = true, cook = true, "          \
    "laugh = true, margin = true, allowed = true, lamp = true, wheel = true, goodnight = true, "   \
    "blessing = true, ready = true%s }%s }"
#define HEAVY ", piano = true, cow = true, bell = true, cake = true"

static BoatVec2 quay_of(const char *place)
{
    const BoatCast *cast = &revision.free.cast;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if (!strcmp(p->place, place))
            return (BoatVec2) { p->spot.x + 14 * sinf(p->spot.heading),
                p->spot.z - 14 * cosf(p->spot.heading) };
    }
    unsigned i = 0;
    while (i < calls.place_count && strcmp(calls.places[i].name, place))
        ++i;
    CHECK(i < calls.place_count);
    return calls.circles[i].position;
}

static void open_again(void)
{
    static unsigned char bytes[BOAT_CALLS_BYTES];
    const size_t size = boat_calls_encode(&calls, bytes, sizeof(bytes));
    const bool story = calls.rescue;
    CHECK(size && boat_calls_start(&calls, &revision, &pack.world, NULL));
    calls.rescue = story;
    CHECK(boat_calls_decode(&calls, bytes, size));
    boat_calls_begin(&calls);
    CHECK(calls.revision);
    fleet_check(&calls);
}

static void load_state(const char *state)
{
    char source[3000];
    const int size = snprintf(source, sizeof(source),
        "return { init = function(c) return %s, {} end, update = function(c, s) return s, {} end }",
        state);
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_calls_start(&calls, &revision, &pack.world, &d));
    calls.objective = (BoatPluginObjective) {
        .generation = 1, .rng = 5, .places_enabled = true, .state_version = 2
    };
    CHECK(boat_plugin_objective_step(&calls.objective, source, (size_t)size,
              BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &d)
        == BOAT_PLUGIN_OK);
    open_again();
}

static void begin(const char *done, const char *more)
{
    char state[2000];
    snprintf(state, sizeof(state), READY, done, more);
    load_state(state);
}

static void go(const char *place)
{
    boat_calls_update(&calls, (BoatVec2) { 1e6f, 0 }, 9, BOAT_WATERBORNE, NULL, .1);
    const BoatVec2 at = quay_of(place);
    for (int n = 0; n < 40; ++n)
        boat_calls_update(&calls, at, 0, BOAT_WATERBORNE, NULL, .05);
    CHECK(calls.revision && boat_calls_place(&calls) && !strcmp(boat_calls_place(&calls), place));
    CHECK(boat_calls_quay(&calls));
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

static void choose(const char *id)
{
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    if (!offered(id))
        fprintf(stderr, "%s is not offered at %s\n", id, quay ? quay->who : "nobody's");
    CHECK(quay && offered(id));
    calls.selected = 0;
    while (strcmp(quay->rows[calls.selected].id, id))
        ++calls.selected;
    calls.open = true;
    boat_calls_input(&calls, (BoatCallsInput) { .confirm = true });
    CHECK(calls.revision);
    fleet_check(&calls);
    quay = &calls.objective.quay;
    CHECK(quay->row_count && quay->row_count <= BOAT_PLUGIN_QUAY_ROWS && strlen(quay->text) <= 160);
    // One can always go.
    CHECK(offered("bye") || offered("enough") || offered("no") || offered("truth"));
}

static bool sails(const char *id, const char *how, unsigned berth);
static const char *note(const char *id);
static bool lies(const char *id, const char *place) { return fleet_lies(&calls, id, place); }
static bool has(const char *text) { return strstr(calls.objective.quay.text, text) != NULL; }
static bool said_by(const char *who) { return !strcmp(calls.objective.quay.who, who); }

static int opening(void)
{
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    boat_calls_begin(&calls);
    // HALV FEM is there to be seen in Saltvika before she is earned, and on no chart.
    CHECK(lies("fishing", "SALTVIKA") && !fleet_charted(&calls, "fishing"));
    go("BÅTVIK");
    choose("help");
    CHECK(!has("key back"));
    choose("no");
    go("SALTVIKA");
    // Tore takes pity on the dinghy and answers the bucket joke (both EN and SV).
    CHECK(has("sailed here in that") && strstr(twin_quay.text, "den d\xc3\xa4r"));
    CHECK(offered("dinghy_joke"));
    choose("dinghy_joke");
    CHECK(has("I was hoping it was the bucket.")
        && strstr(twin_quay.text, "Jag hoppades att det var hinken."));
    CHECK(!offered("dinghy_joke"));
    choose("help");
    CHECK(has("clock") && has("Båtvik"));
    choose("yes");
    choose("bye");
    open_again();
    CHECK(lies("fishing", "SALTVIKA") && !fleet_charted(&calls, "fishing"));
    go("BÅTVIK");
    choose("business");
    CHECK(has("trip back") && !offered("fishing"));
    choose("help");
    CHECK(has("key back"));
    choose("yes");
    choose("bye");
    go("SALTVIKA");
    choose("business");
    CHECK(said_by("TORE, FISHERMAN") && !strcmp(twin_quay.who, "TORE, FISKARE"));
    CHECK(has("People here know me. They've seen me talking to you.")
        && strstr(twin_quay.text, "Folk h\xc3\xa4r k\xc3\xa4nner mig.") && has("HALV FEM")
        && !offered("boat"));
    // Direct TAKE HALV FEM alongside fond refusal; refusing lets the player change their mind.
    CHECK(offered("fishing") && offered("keep_dinghy"));
    choose("keep_dinghy");
    CHECK(has("HALV FEM") && !boat_calls_boat(&calls) && lies("fishing", "SALTVIKA"));
    CHECK(offered("fishing") && !offered("boat") && fleet_charted(&calls, "fishing"));
    char radio[BOAT_PLUGIN_RADIO_TEXT];
    choose("fishing");
    CHECK(!strcmp(calls.objective.boat, "fishing") && lies("own", "SALTVIKA"));
    CHECK(boat_calls_radio(&calls, radio) && strstr(radio, "wheel") && strstr(twin_radio, "ratt"));
    open_again();
    CHECK(boat_calls_boat(&calls) == &revision.free.boats[1] && fleet_charted(&calls, "own"));
    go("SALTVIKA");
    choose("help");
    CHECK(has("Grytholmen"));
    choose("yes");
    choose("bye");
    open_again();
    go("GRYTHOLMEN");
    choose("business");
    CHECK(!offered("own") && !offered("fishing")); // The dinghy is not here.
    go("SALTVIKA");
    choose("own");
    CHECK(!boat_calls_boat(&calls) && lies("fishing", "SALTVIKA"));
    CHECK(
        boat_calls_radio(&calls, radio) && strstr(radio, "bucket") && strstr(twin_radio, "hinken"));
    choose("fishing");
    CHECK(has("where you left her") && strstr(twin_quay.text, "d\xc3\xa4r du l\xc3\xa4mnade"));

    // Another second favour, at Båtvik: nobody has her there. The word comes at the next call.
    load_state("{ heard = {}, count = 1, regard = {}, done = {}, job = { id = 'clock', "
               "from = 'SALTVIKA', to = 'BÅTVIK', since = 0, visited = {}, calls = 0 } }");
    go("BÅTVIK");
    choose("business");
    CHECK(said_by("TWO CHILDREN") && !strcmp(twin_quay.who, "TVÅ BARN") && has("trip back"));
    CHECK(offered("help") && !offered("call_tore") && !offered("fishing"));
    go("HAVNHOLMEN");
    CHECK(has("HALV FEM") && has("Saltvika") && strstr(twin_quay.text, "HALV FEM"));
    CHECK(!strcmp(note("seek"), "LOOK FOR SALTVIKA") && !offered("fishing"));
    go("KIRKEVIK"); // Once is enough; then she is only on the chart.
    CHECK(!has("HALV FEM") && fleet_charted(&calls, "fishing"));
    go("SALTVIKA");
    choose("fishing");
    CHECK(has("Forty-seven knots") && boat_calls_boat(&calls) == &revision.free.boats[1]);

    // Where the children answer it is Tore who lends her, and keeps the other one.
    load_state("{ heard = {}, count = 2, regard = {}, done = {}, lies = { fishing = 'BÅTVIK' } }");
    go("BÅTVIK");
    CHECK(said_by("TWO CHILDREN") && offered("call_tore") && !offered("fishing"));
    choose("call_tore");
    CHECK(said_by("TORE, FISHERMAN") && offered("fishing") && offered("keep_dinghy"));
    choose("keep_dinghy");
    CHECK(has("HALV FEM") && strstr(twin_quay.text, "HALV FEM") && !boat_calls_boat(&calls));
    open_again();
    go("BÅTVIK");
    choose("call_tore");
    choose("fishing");
    CHECK(said_by("TORE, FISHERMAN") && boat_calls_boat(&calls) == &revision.free.boats[1]);
    CHECK(lies("own", "BÅTVIK"));
    go("SALTVIKA");
    CHECK(!offered("own"));
    go("BÅTVIK");
    choose("call_tore");
    choose("own");
    CHECK(said_by("TORE, FISHERMAN") && !boat_calls_boat(&calls));

    // PLAN B is lent by the harbour master, there too. Of several boats one is chosen.
    load_state("{ heard = {}, count = 5, regard = {}, done = {}, fleet = true, "
               "lies = { plan_b = 'BÅTVIK', fishing = 'KIRKEVIK' } }");
    go("BÅTVIK");
    CHECK(said_by("TWO CHILDREN") && offered("call_host") && !offered("call_tore"));
    choose("call_host");
    CHECK(said_by("THE HARBOUR MASTER") && !strcmp(twin_quay.who, "HAMNKAPTENEN"));
    CHECK(has("PLAN B") && offered("plan_b") && !boat_calls_boat(&calls));
    choose("plan_b");
    CHECK(said_by("THE HARBOUR MASTER") && boat_calls_boat(&calls) == &revision.free.boats[0]);
    go("KIRKEVIK");
    choose("fishing");
    go("BÅTVIK");
    choose("call_tore");
    choose("own");
    go("KIRKEVIK");
    choose("plan_b");
    go("BÅTVIK");
    choose("call_tore");
    choose("fishing");
    go("KIRKEVIK");
    CHECK(offered("own") && lies("plan_b", "BÅTVIK")); // As they have left them.
    load_state("{ heard = {}, count = 5, regard = {}, done = {}, fleet = true, boat = 'plan_b', "
               "lies = { own = 'KIRKEVIK', fishing = 'KIRKEVIK' } }");
    go("KIRKEVIK");
    CHECK(offered("boats") && !offered("own") && !offered("fishing"));
    choose("boats");
    CHECK(offered("own") && offered("fishing") && !offered("plan_b"));
    choose("own");
    CHECK(offered("boats") && lies("plan_b", "KIRKEVIK"));

    // Bucket joke is also available inside the clock offer if skipped on the greeting.
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    boat_calls_begin(&calls);
    go("SALTVIKA");
    choose("help");
    CHECK(offered("dinghy_joke"));
    choose("dinghy_joke");
    CHECK(has("I was hoping it was the bucket.") && offered("yes") && offered("no"));
    choose("yes");
    choose("bye");

    // An earlier save already heading for Grytholmen skips both opening legs.
    load_state("{ heard = {}, count = 1, regard = {}, done = {}, job = { id = 'lunch', "
               "from = 'SALTVIKA', to = 'GRYTHOLMEN', since = 0, visited = {}, calls = 0 } }");
    go("GRYTHOLMEN");
    choose("business");
    CHECK(has("cook") && !offered("fishing"));
    go("SALTVIKA"); // No message: she is right here.
    CHECK(!has("message") && offered("fishing"));
    choose("help");
    CHECK(!has("half past four"));
    return 0;
}

static bool shown(const char *id)
{
    for (unsigned i = 0; i < calls.objective.thing_count; ++i)
        if (!strcmp(calls.objective.things[i], id))
            return true;
    return false;
}

static const char *note(const char *id)
{
    for (unsigned i = 0; i < calls.objective.hud_count; ++i)
        if (!strcmp(calls.objective.hud[i].id, id))
            return calls.objective.hud[i].label;
    return "";
}

// What the cast boat ID does, and in which berth; "away" when it is not there.
static bool sails(const char *id, const char *how, unsigned berth)
{
    const BoatCastView view = boat_calls_cast(&calls);
    for (unsigned i = 0; i < view.cast->boat_count; ++i)
        if (!strcmp(view.cast->boats[i].id, id))
            return !strcmp(boat_cast_errand_name((BoatCastErrand)view.orders[i].errand), how)
                && (!strcmp(how, "lies") || view.orders[i].into ? view.orders[i].berth + 1u : 0)
                == berth;
    CHECK(!"no such boat");
    return false;
}

static float hour(void) { return calls.objective.hour.held ? calls.objective.hour.hour : -1; }

static void ring(void)
{
    go("GRYTHOLMEN");
    choose("tale_ring");
    choose("tale_ring2");
    choose("tale_ring3");
    CHECK(hour() < 0 && !shown("other 1"));
    choose("tale_ring4");
    CHECK(hour() > 17 && shown("other 1"));
    choose("tale_ring5");
    choose("bye");
}

static void cast_off(void)
{
    go("GJESTEHAVN");
    choose("tale_go");
    CHECK(has("since 1974"));
    choose("tale_go2");
    choose("tale_go3");
    choose("tale_go4");
    CHECK(said_by("HIS WIFE") && has("...") && !shown("wife aboard"));
    choose("tale_go5");
    CHECK(shown("wife aboard") && !shown("his wife") && !offered("fishing"));
    CHECK(!strcmp(calls.objective.boat, "plan_b") && !boat_calls_aboard(&calls));
    CHECK(strstr(boat_calls_pilot_held(&calls), "following you"));
    choose("bye");
}

static void fetch(const char *place)
{
    go(place);
    choose("tale_well");
    CHECK(said_by("HIS WIFE") && has("Well?"));
    choose("tale_come");
    if (offered("tale_islands"))
        choose("tale_islands");
    choose("bye");
}

static bool in_party(void) { return !strcmp(note("paper"), "THE PARTY"); }

// From the first panel to the last, opening everything again between each two if AGAIN.
static void dine(bool again)
{
    go("GJESTEHAVN");
    CHECK(said_by("THE HARBOUR MASTER") && has("EVERYBODY"));
    int panels = 0;
    for (; offered("tale_next"); ++panels) {
        CHECK(panels < 60);
        choose("tale_next");
        if (again && in_party() && !boat_calls_aboard(&calls)) {
            char text[BOAT_PLUGIN_QUAY_TEXT];
            snprintf(text, sizeof(text), "%s", calls.objective.quay.text);
            open_again();
            go("GJESTEHAVN");
            CHECK(!offered("tale_next") || has(text)); // Where they were.
        }
    }
    CHECK(panels > 36);
}

static void afterwards(void)
{
    CHECK(hour() > 6 && hour() < 7); // Until one leaves.
    go("SALTVIKA");
    CHECK(hour() < 0 && !note("paper")[0] && offered("help") == !boat_calls_aboard(&calls));
    static const char *const home[] = { "tore", "cook", "agda in daylight", "vicar", "ragna",
        "ingrid seated", "his wife at home", "halvard", "postman with post", "wrong SALTVIKA",
        "wrong NORDVÅG", "names", "second book", "your chair", "the cod" };
    for (unsigned i = 0; i < sizeof(home) / sizeof(*home); ++i)
        if (strcmp(home[i], "the cod") || !shown("the front of the cod"))
            CHECK(shown(home[i]));
    CHECK(!shown("chair SALTVIKA") && !shown("agda") && !shown("postman") && !shown("his wife"));
    CHECK(!shown("doors") && !shown("seats") && !shown("other 1") && !shown("wife aboard"));
    CHECK(sails("ragna's boat", "sails", 0) && sails("postman's boat", "lies", 3));
}

static int rung(void)
{
    begin(HEAVY, "");
    CHECK(sails("the black boat", "lies", 1) && sails("halvard's boat", "lies", 3));
    CHECK(sails("postman's boat", "away", 0));
    // Everybody says it, and then where.
    go("SALTVIKA");
    choose("where");
    CHECK(has("ring a bell"));
    choose("where");
    CHECK(has("cook in Grytholmen") && !strcmp(note("seek"), "LOOK FOR GRYTHOLMEN"));
    ring();
    CHECK(!strcmp(note("paper"), "IT RANG. GJESTEHAVN."));
    open_again();
    CHECK(hour() > 17 && shown("other 1") && calls.objective.hour.held);
    go("GRYTHOLMEN");
    CHECK(!offered("tale_ring"));
    choose("where");
    choose("where");
    CHECK(has("bought for it") && !strcmp(note("seek"), "LOOK FOR GJESTEHAVN"));
    // Whoever leaves before she has come aboard has not begun, and has the boat already.
    go("GJESTEHAVN");
    choose("tale_go");
    choose("tale_go2");
    choose("tale_go3");
    CHECK(!strcmp(calls.objective.boat, "plan_b"));
    go("FISKEVÆR");
    CHECK(offered("help") && !shown("wife aboard"));
    cast_off();
    return 0;
}

static int orders(void)
{
    static const int routes[][SEVEN] = { { 0, 1, 2, 3, 4, 5, 6 }, { 6, 5, 4, 3, 2, 1, 0 },
        { 3, 5, 1, 6, 2, 4, 0 }, { 2, 4, 0, 6, 3, 1, 5 } };
    static const char *const things[] = { "tore aboard", "agda aboard", "vicar aboard",
        "ingrid afloat", "cook aboard", "crew 8", "ragna afloat" };
    static const char *const alone[]
        = { "tore", "agda", "vicar", "ingrid seated", "cook", "chair SKJÆRVIK", "ragna" };
    static const char *const leads[] = { "tore's boat", "agda's boat", "the church boat",
        "ingrid's boat", "the soup boat", "the black boat", "ragna's boat" };
    for (unsigned r = 0; r < 4; ++r) {
        begin(r & 1 ? HEAVY : "", r & 1 ? "" : ", boat = 'plan_b', broke = { exhibition = true }");
        ring();
        cast_off();
        float before = hour();
        for (int i = 0; i < SEVEN; ++i) {
            const int v = routes[r][i];
            const unsigned berth = i == SEVEN - 1 ? 2 : 0; // The last time they are told where.
            CHECK(!strcmp(note("paper"), "VILLAGES TO FETCH"));
            go(names[v]);
            CHECK(!said_by("HIS WIFE") && shown(alone[v]) && !shown(things[v]));
            fetch(names[v]);
            CHECK(!shown(alone[v]) && shown(things[v]) && sails(leads[v], "follows", berth));
            CHECK(hour() > before);
            before = hour();
            if (r > 1)
                open_again();
            CHECK(!shown(alone[v]) && shown(things[v]) && sails(leads[v], "follows", berth));
            CHECK(shown("wife aboard") && hour() == before);
            CHECK(sails("halvard's boat", "lies", 3) && shown("halvard"));
            // Once is enough; and he comes by himself.
            go(names[v]);
            CHECK(!offered("tale_well") && said_by(v == 5 ? "OLD HALVARD" : "HIS WIFE"));
        }
        CHECK(shown("piano aboard") == (r & 1) && shown("bell aboard") == (r & 1));
        CHECK(shown("pot aboard") == !(r & 1) && shown("rosa aboard"));
        CHECK(!strcmp(note("paper"), "ALL ABOARD. GJESTEHAVN."));
        // The boat never lies deeper than it may.
        const BoatCastView view = boat_calls_cast(&calls);
        const float sink = boat_cast_sink(&view, "plan_b");
        CHECK(sink > .05f && sink <= BOAT_CAST_SINK);
        dine(false);
        choose("bye");
        afterwards();
    }
    return 0;
}

static int little_boat(void)
{
    begin(HEAVY, "");
    ring();
    cast_off();
    fetch("NORDVÅG");
    fetch("KIRKEVIK");
    go("BÅTVIK");
    CHECK(said_by("TWO CHILDREN") && !offered("call_tore")); // No other boat is here.
    go("GJESTEHAVN");
    CHECK(offered("own"));
    go("SALTVIKA");
    choose("fishing");
    CHECK(said_by("HIS WIFE") && boat_calls_boat(&calls) && lies("plan_b", "SALTVIKA"));
    CHECK(!strcmp(note("paper"), "PLAN B IS WAITING"));
    choose("bye");
    // They have gone home again, and it is an ordinary day.
    for (int pass = 0; pass < 2; ++pass) {
        CHECK(hour() < 0 && shown("ingrid seated") && shown("vicar") && shown("his wife"));
        CHECK(!shown("wife aboard") && !shown("ingrid afloat") && !shown("other 1"));
        CHECK(sails("ingrid's boat", "lies", 1) && sails("the church boat", "lies", 1));
        open_again();
    }
    go("KIRKEVIK");
    choose("help");
    choose("yes");
    choose("bye");
    CHECK(boat_calls_aboard(&calls));
    go("SALTVIKA");
    CHECK(!offered("plan_b")); // Not with something aboard, as ever.
    go("KIRKEVIK");
    choose("give_up");
    choose("where");
    CHECK(has("PLAN B?") && !strcmp(note("seek"), "LOOK FOR SALTVIKA") && !offered("plan_b"));
    go("SALTVIKA");
    choose("plan_b");
    CHECK(shown("ingrid afloat") && shown("vicar aboard") && sails("ingrid's boat", "follows", 0));
    // There is no room to change here.
    boat_calls_refuse_boat(&calls, "fishing");
    CHECK(!shown("wife aboard") && !strcmp(note("paper"), "PLAN B IS WAITING"));
    CHECK(lies("plan_b", "SALTVIKA"));
    go("SALTVIKA");
    choose("plan_b");
    choose("bye");
    go("NORDVÅG");
    CHECK(!offered("tale_well")); // Nobody is asked twice.
    for (int i = 0; i < SEVEN; ++i)
        if (strcmp(names[i], "NORDVÅG") && strcmp(names[i], "KIRKEVIK"))
            fetch(names[i]);
    dine(true);
    choose("bye");
    afterwards();
    return 0;
}

// A favour that was in hand when it rang waits in Gjestehavn, and no older.
static int in_hand(void)
{
    static const char *const jobs[] = {
        ", boat = 'fishing', job = { id = 'soup', from = 'GRYTHOLMEN', to = 'SKJÆRVIK', since = 0, "
        "visited = {}, calls = 0 }",
        ", boat = 'plan_b', job = { id = 'small', small = 1, bulky = true, from = 'KIRKEVIK', "
        "to = 'HAVNHOLMEN', since = 0, visited = {}, calls = 0 }"
    };
    for (int n = 0; n < 2; ++n) {
        begin("", jobs[n]);
        ring();
        // Refused, or left too early: still in hand.
        go("GJESTEHAVN");
        choose("tale_go");
        choose("tale_go2");
        choose("tale_go3");
        CHECK(!boat_calls_aboard(&calls));
        if (!n) {
            CHECK(!strcmp(calls.objective.boat, "plan_b"));
            boat_calls_refuse_boat(&calls, "fishing");
            CHECK(!strcmp(calls.objective.boat, "fishing"));
            CHECK(has("no room") && offered("remind"));
        }
        go("BÅTVIK");
        CHECK(offered("remind"));
        cast_off();
        CHECK(!strcmp(note("paper"), "VILLAGES TO FETCH") && !note("way")[0]);
        for (int i = 0; i < SEVEN; ++i) {
            fetch(names[i]);
            CHECK(!offered("business") && !offered("remind"));
            for (int k = 0; k < 200; ++k) // Ages.
                boat_calls_update(&calls, (BoatVec2) { 1e6f, 0 }, 9, BOAT_WATERBORNE, NULL, 1);
        }
        open_again();
        dine(false);
        CHECK(has("parcel"));
        choose("bye");
        go(n ? "HAVNHOLMEN" : "SKJÆRVIK");
        CHECK(offered("business"));
        choose("business");
        CHECK(!boat_calls_aboard(&calls) && !has("cold"));
    }
    return 0;
}

// Who told what, and what was broken, is mentioned where it was; and nothing of it otherwise.
static int remembers(void)
{
    static const struct {
        const char *done, *more;
        bool truth, lie, broken, cold, cake;
    } tries[] = {
        { HEAVY, "", 0, 0, 0, 0, 1 },
        { HEAVY, ", told = { cod = 'truth' }", 1, 0, 0, 0, 1 },
        { "", ", told = { cod = 'lie' }, broke = { exhibition = true, soup = true }", 0, 1, 1, 1,
            0 },
    };
    for (unsigned n = 0; n < sizeof(tries) / sizeof(*tries); ++n) {
        begin(tries[n].done, tries[n].more);
        ring();
        cast_off();
        for (int i = 0; i < SEVEN; ++i)
            fetch(names[i]);
        go("GJESTEHAVN");
        int truth = 0, lie = 0, broken = 0, cold = 0, cake = 0, good = 0, quiet = 0, late = 0;
        for (int k = 0; offered("tale_next") && k < 60; ++k) {
            truth += has("told me that it was plaster");
            lie += has("photographs");
            broken += has("the bread goes in between");
            cold += has("not always hot");
            cake += has("cake");
            good += said_by("OLD HALVARD") && !strcmp(calls.objective.quay.text, "Good.");
            quiet += said_by("PIP") && !strcmp(calls.objective.quay.text, "...");
            late += has("I got all of them");
            if (good && !quiet && !late)
                CHECK(sails("halvard's boat", "lies", 2));
            choose("tale_next");
            CHECK(!calls.objective.radio[0] || strcmp(calls.objective.quay.who, "PIP"));
        }
        CHECK(truth == tries[n].truth && lie == tries[n].lie && broken == tries[n].broken);
        CHECK(cold == tries[n].cold && cake == tries[n].cake);
        CHECK(good == 1 && quiet == 1 && late == 1);
    }
    return 0;
}

static const char *anywhere(uint32_t *seed);
static uint32_t dice(uint32_t *seed, uint32_t sides)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed % sides;
}

// Whatever is chosen, wherever one goes: it can always be told to its end.
static int wander(void)
{
    static const char cake[] = ", job = { id = 'cake', from = 'KIRKEVIK', to = 'HAVNHOLMEN', "
                               "since = 0, visited = {}, calls = 0 }";
    static const char *const more[] = { "", ", boat = 'plan_b'", cake };
    for (uint32_t n = 0; n < 4; ++n) {
        uint32_t seed = 88172645u + n * 7919;
        begin(n & 1 ? HEAVY : "", more[n % 3]);
        for (int i = 0; i < 24; ++i) {
            go(names[dice(&seed, BOTH)]);
            for (int k = 0; k < 7; ++k) {
                const BoatPluginQuay *quay = boat_calls_quay(&calls);
                const uint32_t row = dice(&seed, quay->row_count);
                char id[BOAT_PLUGIN_TEXT];
                memcpy(id, quay->rows[row].id, sizeof(id));
                if (!strcmp(id, "bye"))
                    break;
                const BoatSceneWorkBoat *prior = boat_calls_boat(&calls);
                choose(id);
                if ((!strcmp(id, "own") || !strcmp(id, "fishing") || !strcmp(id, "plan_b"))
                    && dice(&seed, 5) == 0)
                    boat_calls_refuse_boat(&calls, prior ? prior->id : "");
            }
            if (dice(&seed, 7) == 0)
                open_again();
        }
        // And now in earnest: what the story offers, and what is in hand.
        static const char *const wanted[] = { "tale_", "business", "take", "truth" };
        bool over = false;
        for (int i = 0; !over; ++i) {
            CHECK(i < 60);
            go(names[i % BOTH]);
            for (int k = 0; k < 60; ++k) {
                const BoatPluginQuay *quay = boat_calls_quay(&calls);
                const char *id = NULL;
                for (unsigned w = 0; w < 4 && !id; ++w)
                    for (unsigned r = 0; r < quay->row_count && !id; ++r)
                        if (!strncmp(quay->rows[r].id, wanted[w], strlen(wanted[w]))
                            && strcmp(quay->rows[r].id, "tale_stay"))
                            id = quay->rows[r].id;
                if (!id && offered("give_up"))
                    id = "give_up";
                if (!id && lies("plan_b", names[i % BOTH]))
                    id = offered("plan_b") ? "plan_b" : offered("boats") ? "boats" : NULL;
                if (!id)
                    break;
                char chosen[BOAT_PLUGIN_TEXT];
                snprintf(chosen, sizeof(chosen), "%s", id);
                choose(chosen);
            }
            over = shown("your chair");
        }
        go("BÅTVIK");
        CHECK(!strcmp(note("paper"), "") && hour() < 0);
    }
    return 0;
}

// The whole of it, from the first call to the morning after the party, by somebody who changes
// boats whenever they can: each boat is in one place after every step (see choose, go and
// open_again), and wherever they have left them it can be told to its end.
static int whole_story(void)
{
    uint32_t seed = 2463542161u;
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    boat_calls_begin(&calls);
    unsigned swaps = 0, elsewhere = 0, last = 0; // And into PLAN A.
    for (int i = 0; !shown("your chair"); ++i) {
        CHECK(i < 1500);
        const char *to = NULL;
        for (unsigned k = 0; k < calls.objective.standing_count; ++k)
            if (calls.objective.standings[k].goal)
                to = calls.objective.standings[k].place;
        go(to && dice(&seed, 4) ? to : anywhere(&seed));
        for (int k = 0; k < 40; ++k) {
            static const char *const first[] = { "business", "take", "boat", "call_host", "boats",
                "call_tore", "tale_", "truth", "yes", "help", "where" };
            const BoatPluginQuay *quay = boat_calls_quay(&calls);
            char id[BOAT_PLUGIN_TEXT] = "";
            for (unsigned r = 0; r < quay->row_count && !id[0]; ++r) {
                const char *row = quay->rows[r].id;
                const bool boat = !strcmp(row, "own") || !strcmp(row, "fishing")
                    || !strcmp(row, "plan_b") || !strcmp(row, "plan_a");
                if (boat && dice(&seed, strcmp(row, "plan_b") ? 3 : 2) == 0)
                    snprintf(id, sizeof(id), "%s", row);
            }
            const bool swap = id[0];
            last += !strcmp(id, "plan_a");
            for (unsigned f = 0; f < 11 && !id[0]; ++f)
                for (unsigned r = 0; r < quay->row_count && !id[0]; ++r)
                    if (!strncmp(quay->rows[r].id, first[f], strlen(first[f]))
                        && strcmp(quay->rows[r].id, "tale_stay") && (f > 0 || dice(&seed, 9)))
                        snprintf(id, sizeof(id), "%s", quay->rows[r].id);
            if (!id[0] || (k > 4 && !dice(&seed, 8)))
                break;
            const BoatSceneWorkBoat *prior = boat_calls_boat(&calls);
            char before[BOAT_PLUGIN_TEXT];
            snprintf(before, sizeof(before), "%s", prior ? prior->id : "");
            choose(id);
            if (swap && dice(&seed, 6) == 0) {
                boat_calls_refuse_boat(&calls, before);
                fleet_check(&calls);
                CHECK(!strcmp(calls.objective.boat, before));
            } else
                swaps += swap;
        }
        elsewhere += fleet_place(&calls, "plan_b") && !lies("plan_b", "GJESTEHAVN");
        if (dice(&seed, 7) == 0)
            open_again();
    }
    if (getenv("PARTY_REPORT"))
        fprintf(stderr, "%u swaps, %u into PLAN A, PLAN B away after %u calls\n", swaps, last,
            elsewhere);
    CHECK(swaps > 10 && elsewhere > 10 && last > 2);
    return 0;
}

// --- ever after ---

#define OVER ", party = true"

// What nobody can say any more, in anybody's mouth.
static void check_true(void)
{
    static const char *const untrue[] = { "letters as bait", "letters for bait", "since 1974. Sit",
        "since a party in 1974", "put down his rod", "the good one stays", "good chair is",
        "buys no fish", "No soup.", "My wife says I talk", "Still no guests", "no guests",
        "Do not ask me for an opinion", "Not what is in it", "will not say what is in it",
        "We are not going anywhere", "never takes soup", "has one name in it",
        "still thinks I have a friend", "I came for a weekend", "We could not agree", "From 1996",
        "Have you seen the cod?", "uses the letters", "All five of us" };
    const BoatPluginQuay *quay = boat_calls_quay(&calls);
    CHECK(quay && quay->row_count && quay->row_count <= BOAT_PLUGIN_QUAY_ROWS);
    CHECK(strlen(quay->text) <= 160);
    for (unsigned i = 0; i < sizeof(untrue) / sizeof(*untrue); ++i)
        if (strstr(quay->text, untrue[i])) {
            fprintf(stderr, "still said: %s\n", quay->text);
            CHECK(!"untrue");
        }
}

static bool lettered(void) { return !strcmp(note("paper"), "NEXT YEAR'S LETTERS"); }

// Any place where people live.
static const char *anywhere(uint32_t *seed)
{
    for (;;) {
        const BoatPluginPlace *p = &calls.places[dice(seed, calls.place_count)];
        if (p->people > 0)
            return p->name;
    }
}

// The place that they have just told the way to, as in "Nordvåg? Go north.", or NULL.
static const char *sent_to(void)
{
    const char *text = calls.objective.quay.text;
    if (!has("? Go "))
        return NULL;
    for (unsigned i = 0; i < calls.place_count; ++i) {
        const char *name = calls.places[i].name;
        unsigned same = 0;
        while (same < 3 && (name[same] & 0xdf) == (text[same] & 0xdf))
            ++same;
        if (same == 3 || (same == 1 && (name[1] & 0x80) && (text[1] & 0x80)))
            return name;
    }
    return NULL;
}

// Take the next favour here and carry it out, wherever it leads.
static void carry_one(uint32_t *seed)
{
    choose("help");
    if (offered("help")) { // They have something to say first, once.
        CHECK(has("rather that you came"));
        choose("help");
    }
    check_true();
    choose("yes");
    for (int i = 0; boat_calls_aboard(&calls) || i < 1 || offered("remind"); ++i) {
        CHECK(i < 200);
        go(anywhere(seed));
        check_true();
        if (offered("business"))
            choose("business");
        if (offered("truth"))
            choose("truth");
        check_true();
        if (offered("help"))
            return;
    }
}

// Once in a while he asks whether the player would mind, and it ends with thanks.
static int invitations(void)
{
    begin(HEAVY OVER, "");
    uint32_t seed = 5;
    char first[SEVEN][BOAT_PLUGIN_QUAY_TEXT];
    for (int round = 0; round < 2; ++round) {
        for (int n = 0; n < (round ? 6 : 2); ++n) {
            go("GJESTEHAVN");
            CHECK(!offered("tale_mind"));
            go("SALTVIKA");
            carry_one(&seed);
        }
        go("SILDVIK");
        CHECK(!has("seven"));
        go("GJESTEHAVN");
        choose("tale_mind");
        choose("bye"); // There is no hurry.
        choose("tale_mind");
        choose("tale_take");
        CHECK(lettered() && calls.objective.hud_count);
        open_again();
        go("SILDVIK");
        CHECK(said_by("THE POSTMAN") && !offered("tale_post"));
        CHECK(round ? has("fishing on the way") : has("hold the bag"));
        for (int i = 0; i < SEVEN; ++i) {
            const char *at = names[(i * 3 + round) % SEVEN];
            go("GJESTEHAVN");
            CHECK(!offered("tale_thanks") && !offered("tale_mind"));
            go(at);
            if (i == 3) { // With something else to do as well.
                choose("help");
                choose("yes");
                choose("bye");
            }
            choose("tale_post");
            if (round)
                CHECK(strcmp(first[(i * 3 + round) % SEVEN], calls.objective.quay.text));
            else
                snprintf(first[i * 3 % SEVEN], sizeof(first[0]), "%s", calls.objective.quay.text);
            CHECK(!offered("tale_post"));
            go(at);
            CHECK(!offered("tale_post"));
            if (offered("give_up"))
                choose("give_up");
            CHECK(lettered() == (i < SEVEN - 1));
            open_again();
        }
        CHECK(!strcmp(note("paper"), "BACK TO GJESTEHAVN"));
        go("BÅTVIK");
        choose("where");
        CHECK(has("have had theirs"));
        go("GJESTEHAVN");
        choose("tale_thanks");
        CHECK(has("hank you") && !note("paper")[0] && !offered("tale_thanks"));
        go("GRYTHOLMEN"); // Nobody rings for it.
        CHECK(!offered("tale_ring") && hour() < 0 && shown("your chair") && !shown("other 1"));
    }
    return 0;
}

// Hundreds of favours, whatever was done before the party: there is always another one, and none of
// it is from before. It begins as DONE and MORE say, and must hear all the new favours of FRESH.
static void walk(const char *done, const char *more, const char *const fresh[], unsigned count)
{
    unsigned heard = 0, favours = 0, rounds = 0;
    uint32_t seed = 88172645u + (uint32_t)strlen(more) * 7919;
    const char *wanted = NULL;
    begin(done, more);
    for (int i = 0; i < 250; ++i) {
        // Mostly to where it is wanted, and else anywhere.
        go(note("paper")[0] && dice(&seed, 2) ? names[dice(&seed, HOST + 1)]
                : wanted && dice(&seed, 5)    ? wanted
                                              : anywhere(&seed));
        check_true();
        CHECK(hour() < 0 && shown("your chair") && shown("wrong KIRKEVIK"));
        for (int k = 0; k < 4; ++k) {
            // What there is to be done, or anything.
            static const char *const first[]
                = { "business", "yes", "tale_mind", "tale_take", "tale_post", "tale_thanks" };
            const BoatPluginQuay *quay = boat_calls_quay(&calls);
            const char *row = quay->rows[dice(&seed, quay->row_count)].id;
            if (offered("help") && dice(&seed, 3))
                row = "help";
            for (unsigned f = 0; f < 6; ++f)
                row = offered(first[f]) ? first[f] : row;
            char id[BOAT_PLUGIN_TEXT];
            snprintf(id, sizeof(id), "%s", row);
            if (!strcmp(id, "give_up"))
                continue;
            choose(id);
            check_true();
            wanted = !strcmp(id, "yes") ? sent_to() : offered("help") ? NULL : wanted;
            rounds += !strcmp(id, "tale_thanks");
            favours += !strcmp(id, "business") && offered("help");
            for (unsigned f = 0; f < count; ++f)
                heard |= has(fresh[f]) ? 1u << f : 0;
            if (!strcmp(id, "bye"))
                break;
        }
        if (dice(&seed, 9) == 0)
            open_again();
    }
    if (getenv("PARTY_REPORT"))
        fprintf(stderr, "%u favours, %u rounds of letters, new ones %x\n", favours, rounds, heard);
    CHECK(favours >= 90 && rounds && heard == (1u << count) - 1);
}

static int ever_after(void)
{
    static const char *const fresh[] = { "ORDERED soup", "this loaf", "forgot this hat",
        "nothing in it. It is only", "danced home in my shoes" };
    walk(OVER,
        ", told = { cod = 'lie' }, broke = { exhibition = true, soup = true }, "
        "recall = { SALTVIKA = 'No soup.', GRYTHOLMEN = 'No soup.' }",
        fresh, 5);
    return 0;
}

static int ever_after_heavy(void)
{
    static const char *const fresh[]
        = { "back in it every time", "in the table", "for the church roof" };
    walk(HEAVY OVER, ", boat = 'plan_b', told = { cod = 'truth' }", fresh, 3);
    return 0;
}

// The boats, in the shipped world.
static const BoatConvoyWater *water(void)
{
    static BoatConvoyWater w;
    w = (BoatConvoyWater) { &pack.resources.map, pack.world.life };
    return &w;
}

static bool open_water(BoatVec2 p, float room) { return boat_map_water(water()->map, p, room); }

// The boats of the story come first, then those that have work to do, then everyday life.
enum { STORY = 14, TRADE = 13, EVERYDAY = 8 };

static int berths(void)
{
    const BoatCast *cast = &revision.free.cast;
    const BoatSceneDefinition *life = pack.world.life;
    CHECK(life && cast->boat_count == STORY + TRADE + EVERYDAY);
    // Where the player lies to be at the table, and the way in to there.
    const BoatVec2 table = quay_of("GJESTEHAVN");
    unsigned party_boats = 0;
    for (unsigned i = 0; i < STORY; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        const bool trip = !strcmp(b->id, "lark") || !strcmp(b->id, "sprat");
        CHECK(b->berth_count == (trip ? 2u : 3u)
            && (!b->route.count || boat_convoy_route_clear(b, water())));
        party_boats += !trip;
        for (unsigned k = 0; k < b->berth_count; ++k) {
            const BoatVec2 p = b->berths[k].position;
            const float h = b->berths[k].heading, length = b->look.length, beam = b->look.beam;
            for (float a = -length / 2 + beam / 2; a <= length / 2 - beam / 2; a += .5f)
                CHECK(open_water(
                    (BoatVec2) { p.x + a * sinf(h), p.y - a * cosf(h) }, beam / 2 + .05f));
            for (unsigned m = 0; m < life->berth_count; ++m) {
                const BoatModelSpec spec = boat_scene_berth_resolve(&life->berths[m]);
                CHECK(boat_convoy_gap(p, h, length, beam,
                          (BoatVec2) { life->berths[m].x, life->berths[m].z },
                          life->berths[m].heading, spec.length, spec.beam)
                    > .3f);
            }
            for (unsigned other = 0; other < i; ++other) {
                const BoatCastBoat *o = &cast->boats[other];
                if (o->berth_count <= k)
                    continue;
                CHECK(boat_convoy_gap(p, h, length, beam, o->berths[k].position,
                          o->berths[k].heading, o->look.length, o->look.beam)
                    > .3f);
            }
            if (k == 1)
                CHECK(boat_vec2_dist(p, table) > 12);
        }
    }
    CHECK(party_boats == 12);
    return 0;
}

static BoatVec2 half_way(BoatVec2 a, BoatVec2 b, float t)
{
    return boat_vec2_add(a, boat_vec2_scale(boat_vec2_sub(b, a), t));
}

// Where they sail afterwards: from their wrong homes to somebody else's quay.
static int routes(void)
{
    const BoatCast *cast = &revision.free.cast;
    const BoatSceneDefinition *life = pack.world.life;
    BoatRouteChart *chart = boat_route_chart_create_map(
        &pack.resources.map, (BoatRoutePoint) { pack.definition.spawn.x, pack.definition.spawn.y });
    CHECK(chart);
    unsigned routed = 0;
    for (unsigned i = STORY; i < STORY + TRADE; ++i) { // They lie to in open water.
        const BoatCastBoat *b = &cast->boats[i];
        const BoatVec2 *p = b->route.points;
        const unsigned last = b->route.count - 1;
        CHECK(b->berth_count == 1 && boat_convoy_route_clear(b, water()));
        CHECK(boat_vec2_dist(p[0], b->berths[0].position) < .1f);
        for (unsigned k = 1; k <= last; ++k)
            for (float t = 0; t < 1; t += .02f) {
                const BoatVec2 q = half_way(p[k - 1], p[k], t);
                CHECK(boat_route_chart_clear(chart, q.x, q.y) >= 6);
            }
        for (int v = 0; v < BOTH; ++v)
            CHECK(boat_vec2_dist(p[0], quay_of(names[v])) > 40
                && boat_vec2_dist(p[last], quay_of(names[v])) > 40);
        for (unsigned o = STORY; o < i; ++o)
            for (int end = 0; end < 4; ++end) {
                const BoatCastBoat *other = &cast->boats[o];
                CHECK(boat_vec2_dist(p[end & 1 ? last : 0],
                          other->route.points[end & 2 ? other->route.count - 1 : 0])
                    > 12);
            }
    }
    for (unsigned i = 0; i < STORY; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        const unsigned count = b->route.count;
        if (b->berth_count < 3 || strstr(b->id, "halvard") || strstr(b->id, "postman"))
            continue; // They stay at home.
        ++routed;
        CHECK(count && boat_convoy_route_clear(b, water()));
        if (b->route.hour == 0) // It begins where the boat lies when the party is over.
            CHECK(boat_vec2_dist(b->route.points[0], b->berths[2].position) < .1f);
        // Room for its beam and more, by the planner's chart, but for the harbours at the ends.
        const BoatVec2 ends[] = { b->route.points[0], b->route.points[count - 1] };
        for (unsigned k = 1; k < count; ++k)
            for (float t = 0; t < 1; t += .02f) {
                const BoatVec2 p = half_way(b->route.points[k - 1], b->route.points[k], t);
                const float off = fminf(boat_vec2_dist(p, ends[0]), boat_vec2_dist(p, ends[1]));
                CHECK(off < 110 || boat_route_chart_clear(chart, p.x, p.y) >= 6);
            }
        // At its far end it lies clear of all that lie there, and of where the player does.
        const BoatVec2 way_in = boat_vec2_sub(ends[1], b->route.points[count - 2]);
        const float heading = atan2f(way_in.x, -way_in.y);
        const float length = b->look.length, beam = b->look.beam;
        for (unsigned m = 0; m < life->berth_count; ++m) {
            const BoatModelSpec spec = boat_scene_berth_resolve(&life->berths[m]);
            CHECK(boat_convoy_gap(ends[1], heading, length, beam,
                      (BoatVec2) { life->berths[m].x, life->berths[m].z }, life->berths[m].heading,
                      spec.length, spec.beam)
                > .5f);
        }
        for (unsigned other = 0; other < STORY; ++other) {
            const BoatCastBoat *o = &cast->boats[other];
            if (o == b || o->berth_count < 3)
                continue;
            CHECK(boat_convoy_gap(ends[1], heading, length, beam, o->berths[2].position,
                      o->berths[2].heading, o->look.length, o->look.beam)
                > .5f);
            const unsigned last = o->route.count - 1;
            const BoatVec2 in = boat_vec2_sub(o->route.points[last], o->route.points[last - 1]);
            if (!strstr(o->id, "halvard") && !strstr(o->id, "postman"))
                CHECK(boat_convoy_gap(ends[1], heading, length, beam, o->route.points[last],
                          atan2f(in.x, -in.y), o->look.length, o->look.beam)
                    > .5f);
        }
        for (int v = 0; v < BOTH; ++v)
            for (int end = 0; end < 2; ++end)
                CHECK(boat_vec2_dist(ends[end], quay_of(names[v])) > 7);
    }
    CHECK(routed == 10);
    boat_route_chart_destroy(chart);
    return 0;
}

// A way over the water from A to B, well clear of land: points 5 m apart.
enum { CELLS = 1200, CELL = 5, WAY = 3000 };
static BoatVec2 way[WAY];
static int find_way(BoatVec2 a, BoatVec2 b) // Or as near to B as one gets.
{
    static int from[CELLS * CELLS], queue[CELLS * CELLS];
    const BoatVec2 corner = { fminf(a.x, b.x) - 1000, fminf(a.y, b.y) - 1000 };
    const int start = (int)((a.x - corner.x) / CELL) + (int)((a.y - corner.y) / CELL) * CELLS;
    memset(from, -1, sizeof(from));
    int head = 0, tail = 0, goal = start;
    float best = INFINITY;
    queue[tail++] = start;
    from[start] = start;
    while (head < tail && best > CELL) {
        const int at = queue[head++], x = at % CELLS, z = at / CELLS;
        static const int sides[][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 },
            { -1, 1 }, { 1, -1 }, { -1, -1 } };
        for (int k = 0; k < 8; ++k) {
            const int nx = x + sides[k][0], nz = z + sides[k][1], next = nx + nz * CELLS;
            if (nx < 0 || nz < 0 || nx >= CELLS || nz >= CELLS || from[next] >= 0)
                continue;
            const BoatVec2 p
                = { corner.x + ((float)nx + .5f) * CELL, corner.y + ((float)nz + .5f) * CELL };
            const BoatVec2 half
                = { p.x - .5f * CELL * (float)sides[k][0], p.y - .5f * CELL * (float)sides[k][1] };
            const float off = boat_vec2_dist(p, b), near = fminf(boat_vec2_dist(p, a), off);
            const float room = near < 90 ? 3 : 9;
            if (!open_water(p, room) || !open_water(half, room))
                continue;
            from[next] = at;
            queue[tail++] = next;
            if (off < best) {
                best = off;
                goal = next;
            }
        }
    }
    CHECK(best < 25);
    int count = 1;
    for (int at = goal; at != start; at = from[at])
        ++count;
    CHECK(count < WAY);
    for (int at = goal, i = count; i-- > 0; at = from[at])
        way[i] = (BoatVec2) { corner.x + ((float)(at % CELLS) + .5f) * CELL,
            corner.y + ((float)(at / CELLS) + .5f) * CELL };
    return count;
}

static BoatConvoy convoy;
static BoatConvoyPlayer player;
static double now;
static float speed;

static void frame(void)
{
    now += 1.0 / 30;
    BoatCastView view = boat_calls_cast(&calls);
    boat_convoy_update(&convoy, &view, water(), player, now);
    for (unsigned i = 0; i < view.cast->boat_count; ++i)
        if (convoy.shown[i].shown)
            CHECK(open_water(convoy.shown[i].position, .2f));
}

// One quiet, roughly nine-knot line through the sound, from the end of one guest pier
// to the other. The real convoy can be held up, or pass on either side.
static int passage(void)
{
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    calls.rescue = true;
    boat_calls_set_world_tick(&calls, 0, false);
    boat_calls_begin(&calls);
    go("SALTVIKA");
    choose("help");
    choose("yes");
    CHECK(sails("lark", "lies", 1) && sails("sprat", "lies", 1));
    const BoatVec2 track[] = { { 42, 48 }, { 25, 148 }, { -21, 221 }, { -115, 294 }, { -181, 309 },
        { -250, 299 }, { -349, 248 }, { -443, 232 }, { -475, 262 } };
    player = (BoatConvoyPlayer) { track[0], BOAT_PI, 4.4f, 1.7f };
    frame();
    const BoatCast *cast = calls.cast.cast;
    unsigned liv = cast->boat_count, odd = cast->boat_count;
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        if (!strcmp(cast->boats[i].id, "lark"))
            liv = i;
        if (!strcmp(cast->boats[i].id, "sprat"))
            odd = i;
    }
    CHECK(liv < cast->boat_count && odd < cast->boat_count);
    const BoatCastAfloat *red = &convoy.shown[liv], *green = &convoy.shown[odd];
    CHECK(red->shown && green->shown);
    double heard = 0;
    unsigned lines = 0;
    for (int leg = 0; leg < 2; ++leg) {
        if (leg) {
            go("BÅTVIK");
            choose("business");
            choose("help");
            choose("yes");
            CHECK(sails("lark", "lies", 2) && sails("sprat", "lies", 2));
        }
        boat_calls_update(&calls, (BoatVec2) { 1e6f, 0 }, 5, BOAT_WATERBORNE, NULL, .1);
        CHECK(!calls.open && sails("lark", "lies", 2));
        CHECK(twin_before(&calls));
        const int end = (int)(sizeof(track) / sizeof(*track)) - 1;
        const int dir = leg ? -1 : 1;
        for (int i = leg ? end : 0; i != (leg ? 0 : end); i += dir) {
            const BoatVec2 way = boat_vec2_sub(track[i + dir], track[i]);
            const float length = boat_vec2_len(way);
            player.heading = atan2f(way.x, -way.y);
            for (float a = 0; a < length; a += 4.63f / 30) {
                player.position = half_way(track[i], track[i + dir], a / length);
                CHECK(open_water(player.position, 1));
                frame();
                boat_calls_set_world_tick(&calls, (uint64_t)(now * BOAT_TICK_HZ), false);
                const Boat boat = { .position = player.position };
                const unsigned before = calls.changes;
                boat_calls_set_world_tick(&twin, calls.world_tick, false);
                boat_calls_meet(&calls, &boat, convoy.shown);
                boat_calls_meet(&twin, &boat, convoy.shown);
                CHECK(calls.changes == twin.changes && !calls.open && !calls.anchored);
                CHECK(boat_convoy_gap(player.position, player.heading, player.length, player.beam,
                          red->position, red->heading, cast->boats[liv].look.length,
                          cast->boats[liv].look.beam)
                    > 0);
                if (calls.changes != before) {
                    twin_after(&calls, false);
                    const char *en[] = { "Liv", "Odd is", "Odd moved" };
                    const char *sv[] = { "Liv", "Odd drar", "Odd har" };
                    char line[BOAT_PLUGIN_RADIO_TEXT];
                    CHECK(boat_calls_radio(&calls, line));
                    CHECK(lines < 3 && strstr(line, en[lines]) && strstr(twin_radio, sv[lines]));
                    CHECK(now - heard > 20);
                    heard = now;
                    lines++;
                }
            }
        }
        CHECK(lines == (leg ? 3 : 2));
        CHECK(boat_vec2_dist(red->position, cast->boats[liv].berths[1].position) < 2);
        // FAV3 records the world clock and what Pip has noticed. A reload puts Liv
        // at the far pier and neither pass can speak again, even right alongside.
        const uint64_t tick = calls.world_tick;
        open_again();
        CHECK(calls.world_tick == tick && sails("lark", "lies", 2));
        CHECK(sails("sprat", "lies", leg ? 2 : 1));
        const unsigned saved = calls.changes;
        boat_calls_meet(&calls, &(Boat) { .position = green->position }, convoy.shown);
        boat_calls_meet(&calls, &(Boat) { .position = red->position }, convoy.shown);
        CHECK(calls.changes == saved && !calls.radio[0] && boat_calls_aboard(&calls));
    }
    go("SALTVIKA");
    choose("business");
    CHECK(offered("fishing") && sails("lark", "away", 0) && sails("sprat", "away", 0));

    // No encounters on a night departure, or in a non-story session.
    for (int night = 0; night <= 1; night++) {
        CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
        calls.rescue = night;
        boat_calls_set_world_tick(&calls, night ? 13 * BOAT_HOUR_TICKS : 0, false);
        boat_calls_begin(&calls);
        go("SALTVIKA");
        choose("help");
        choose("yes");
        CHECK(sails("lark", "away", 0) && sails("sprat", "away", 0));
    }
    return 0;
}

static void sail_to(const char *place)
{
    const int count = find_way(player.position, quay_of(place));
    const double deadline = now + 900;
    for (int i = 1; i < count;) {
        const BoatVec2 off = boat_vec2_sub(way[i], player.position);
        const float left = boat_vec2_dist(way[count - 1], player.position);
        if (boat_vec2_len(off) < (i == count - 1 ? 1 : 3.5f)) {
            ++i;
            continue;
        }
        const float turn = remainderf(atan2f(off.x, -off.y) - player.heading, 2 * BOAT_PI);
        const float wanted = fabsf(turn) > .3f ? 1 : fminf(10, .5f + .25f * left);
        speed += boat_clamp(wanted - speed, -.1f, .06f);
        player.heading += boat_clamp(turn, -.05f, .05f);
        const BoatVec2 next = { player.position.x + speed / 30 * sinf(player.heading),
            player.position.y - speed / 30 * cosf(player.heading) };
        if (open_water(next, .5f)) // Else turn on the spot.
            player.position = next;
        CHECK(now < deadline);
        frame();
    }
    speed = 0;
}

static unsigned arrived(void)
{
    const BoatCastView view = boat_calls_cast(&calls);
    unsigned count = 0;
    for (unsigned i = 0; i < view.cast->boat_count; ++i)
        count += view.orders[i].errand == BOAT_CAST_LIES && view.orders[i].berth == 1
            && convoy.shown[i].shown
            && boat_vec2_dist(convoy.shown[i].position, view.cast->boats[i].berths[1].position) < 2;
    return count;
}

static void linger(float seconds)
{
    for (double end = now + seconds; now < end;)
        frame();
}

static void turn_page(void)
{
    choose("tale_next");
    linger(.5f);
}

// The whole tour under way from START, and the last of it: they follow to Gjestehavn.
static void fetch_all(const int route[SEVEN], double start)
{
    begin(HEAVY, ", boat = 'plan_b'");
    convoy = (BoatConvoy) { 0 };
    now = start;
    player = (BoatConvoyPlayer) { quay_of("GRYTHOLMEN"), 0, 9.4f, 3.2f };
    ring();
    player.position = quay_of("GJESTEHAVN");
    cast_off();
    // The last three are enough to see: the ones before are there already, somewhere behind.
    for (int i = 0; i < SEVEN - 2; ++i)
        fetch(names[route[i]]);
    player.position = way[find_way(player.position, quay_of(names[route[SEVEN - 3]])) - 1];
    convoy = (BoatConvoy) { 0 };
    linger(2);
    for (int i = SEVEN - 2; i < SEVEN; ++i) {
        sail_to(names[route[i]]);
        fetch(names[route[i]]);
        linger(4);
    }
    sail_to("GJESTEHAVN");
}

// They find their places.
static void tour(const int route[SEVEN])
{
    fetch_all(route, 100);
    unsigned close = 0;
    for (unsigned i = 0; i < 12; ++i)
        close += convoy.shown[i].shown
            && boat_vec2_dist(convoy.shown[i].position, player.position) < 170;
    go("GJESTEHAVN");
    for (int k = 0; k < 6; ++k) { // Up to where the cod is brought, as fast as one can read.
        linger(5);
        choose("tale_next");
    }
    const unsigned early = arrived();
    linger(40);
    const unsigned late = arrived();
    if (getenv("PARTY_REPORT"))
        fprintf(stderr, "from %s: %u close behind, %u at a berth in 30 s, %u in 70 s\n",
            names[route[SEVEN - 1]], close, early, late);
    CHECK(close >= 8 && early >= 4 && late >= 7);
    // Then somebody comes, rowing, and is there when he is spoken of.
    while (!said_by("TORE, FISHERMAN"))
        turn_page();
    unsigned halvard = 0;
    while (strcmp(revision.free.cast.boats[halvard].id, "halvard's boat"))
        ++halvard;
    const float far = boat_vec2_dist(convoy.shown[halvard].position, player.position);
    CHECK(convoy.shown[halvard].shown && far > 60);
    linger(20);
    CHECK(boat_vec2_dist(convoy.shown[halvard].position, player.position) < far - 15);
    while (!has("never looks up"))
        turn_page();
    linger(30);
    CHECK(arrived() == 11);
    while (!has("What back?"))
        turn_page();
    linger(50);
    CHECK(arrived() == 12);
}

// Ten boats round the same jetty at once, when they once held each other there for ever: all get
// in.
static int no_knot(void)
{
    static const struct {
        int route[SEVEN];
        double start;
    } tours[] = { { { 3, 2, 1, 4, 0, 6, 5 }, 151 }, { { 3, 2, 1, 4, 0, 6, 5 }, 169 },
        { { 3, 5, 2, 4, 0, 6, 1 }, 307 }, { { 3, 5, 2, 4, 0, 6, 1 }, 399 } };
    for (unsigned i = 0; i < sizeof(tours) / sizeof(*tours); ++i) {
        fetch_all(tours[i].route, tours[i].start);
        go("GJESTEHAVN");
        linger(150);
        if (getenv("PARTY_REPORT"))
            fprintf(stderr, "from %.0f s: %u in\n", tours[i].start, arrived());
        CHECK(arrived() == 10);
    }
    return 0;
}

static int tour_nordvaag(void)
{
    tour((const int[]) { 4, 2, 6, 0, 1, 5, 3 });
    return 0;
}
static int tour_skjaervik(void)
{
    tour((const int[]) { 3, 2, 1, 4, 0, 6, 5 });
    return 0;
}
static int tour_havnholmen(void)
{
    tour((const int[]) { 3, 5, 2, 4, 0, 6, 1 });
    return 0;
}

// Everybody under way for a whole round of the longest, while the player goes from village to
// village: afloat, clear of each other and of what is moored, always on their way, and seen.
static void traffic(const char *const tour_of[], int legs, double start)
{
    begin(HEAVY OVER, "");
    go("SALTVIKA");
    convoy = (BoatConvoy) { 0 };
    now = start;
    speed = 0;
    player = (BoatConvoyPlayer) { quay_of(tour_of[0]), 0, 9.4f, 3.2f };
    const BoatCast *cast = &revision.free.cast;
    const BoatSceneDefinition *life = pack.world.life;
    unsigned ends[BOAT_CAST_BOATS] = { 0 }, met = 0, crossings = 0;
    float closest = INFINITY, moored = INFINITY;
    double dinner = INFINITY;
    for (int leg = 1; leg <= legs; ++leg) {
        const int count = find_way(player.position, quay_of(tour_of[leg]));
        uint64_t near = 0;
        for (int i = 1; i < count;) {
            const BoatVec2 off = boat_vec2_sub(way[i], player.position);
            const float left = boat_vec2_dist(way[count - 1], player.position);
            const float step = fminf(boat_vec2_len(off), fminf(9, .5f + .25f * left) / 30);
            if (boat_vec2_len(off) < .05f) {
                ++i;
                continue;
            }
            const BoatVec2 next
                = boat_vec2_add(player.position, boat_vec2_scale(off, step / boat_vec2_len(off)));
            player.heading += boat_clamp(
                remainderf(atan2f(off.x, -off.y) - player.heading, 2 * BOAT_PI), -.05f, .05f);
            player.position = next;
            frame();
            const bool look = fmod(now, .5) < 1.0 / 30;
            for (unsigned b = 0; look && b < cast->boat_count; ++b) {
                if (b < STORY && cast->boats[b].berth_count < 3) {
                    CHECK(!convoy.shown[b].shown); // Hidden during/after party.
                    continue;
                }
                const BoatCastAfloat *a = &convoy.shown[b];
                const BoatModelSpec *hull = &cast->boats[b].look;
                CHECK(a->shown);
                if (boat_vec2_dist(a->position, player.position) < 350)
                    near |= UINT64_C(1) << b;
                for (unsigned o = 0; o < b; ++o) {
                    if (!convoy.shown[o].hull || !a->hull)
                        continue; // Those asleep pass through each other.
                    closest = fminf(closest,
                        boat_convoy_gap(a->position, a->heading, hull->length, hull->beam,
                            convoy.shown[o].position, convoy.shown[o].heading,
                            cast->boats[o].look.length, cast->boats[o].look.beam));
                }
                for (unsigned m = 0; m < life->berth_count; ++m) {
                    const BoatVec2 at = { life->berths[m].x, life->berths[m].z };
                    if (boat_vec2_dist(at, a->position) > 15)
                        continue;
                    const BoatModelSpec spec = boat_scene_berth_resolve(&life->berths[m]);
                    moored = fminf(moored,
                        boat_convoy_gap(a->position, a->heading, hull->length, hull->beam, at,
                            life->berths[m].heading, spec.length, spec.beam));
                }
                const BoatCastBoat *c = &cast->boats[b];
                for (int end = 0; c->route.count && end < 2; ++end)
                    if (boat_vec2_dist(a->position, c->route.points[end ? c->route.count - 1 : 0])
                        < 1.5f) {
                        if (c->route.hour > 0 && end && !(ends[b] & 2))
                            dinner = boat_hour_later(BOAT_START_HOUR, now * 24 / BOAT_DAY_SECONDS);
                        ends[b] |= 1u << end;
                    }
            }
        }
        for (unsigned b = 0; b < cast->boat_count; ++b)
            met += near >> b & 1;
        crossings += near != 0;
    }
    unsigned whole = 0;
    for (unsigned b = 0; b < cast->boat_count; ++b)
        whole += ends[b] == 3;
    if (getenv("PARTY_REPORT"))
        fprintf(stderr,
            "%.0f s: %.2f m between, %.2f m to the moored, %u whole trips, %u of %d legs met %u, "
            "dinner at %.1f\n",
            now - start, closest, moored, whole, crossings, legs, met, dinner);
    CHECK(closest > .2f && moored > .2f);
}

static int traffic_all(void)
{
    static const char *const places[] = { "SALTVIKA", "GRYTHOLMEN", "SKJÆRVIK", "GJESTEHAVN",
        "NORDVÅG", "FISKEVÆR", "HAVNHOLMEN", "SILDVIK", "KIRKEVIK", "SALTVIKA" };
    traffic(places, 9, 100);
    return 0;
}

// There are boats under way before anybody has said a word, and their wakes rock the player.
static int trade(void)
{
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL)); // A new game.
    boat_calls_begin(&calls);
    convoy = (BoatConvoy) { 0 };
    now = 0;
    speed = 0;
    player = (BoatConvoyPlayer) { pack.definition.spawn, 0, 4.2f, 1.6f };
    const BoatWater sea = { .crowd = &convoy.wakes };
    float felt = 0;
    unsigned raising = 0, woke = 0;
    for (int i = 0; i < 30 * 240; ++i) {
        if (i < 5)
            go("SALTVIKA");
        frame();
        const BoatCastView view = boat_calls_cast(&calls);
        for (unsigned b = STORY; i > 60 && b < STORY + TRADE; ++b)
            CHECK(view.orders[b].errand == BOAT_CAST_SAILS && convoy.shown[b].shown);
        for (unsigned b = 0; b < STORY + TRADE; ++b)
            if (convoy.shown[b].hull) { // Those far away are asleep, and raise none.
                woke |= (i > 30 * 60 && convoy.shown[b].speed > 2 ? 1u : 0) << b;
                raising |= (convoy.wakes.boats[convoy.shown[b].hull - 1].live > 8 ? 1u : 0) << b;
            }
        if (i % 15)
            continue;
        // Beside the one that passes nearest to the player's own village.
        for (unsigned b = STORY; b < STORY + TRADE; ++b)
            if (convoy.shown[b].speed > 3) {
                const float h = convoy.shown[b].heading;
                const BoatVec2 at = convoy.shown[b].position;
                const BoatVec2 beside
                    = { at.x + 8 * cosf(h) - 14 * sinf(h), at.y + 8 * sinf(h) + 14 * cosf(h) };
                felt = fmaxf(felt, boat_water_query(sea, beside, now).height);
            }
    }
    unsigned count = 0;
    for (unsigned b = 0; b < 32; ++b)
        count += raising >> b & 1;
    if (getenv("PARTY_REPORT"))
        fprintf(stderr, "%u raise waves, %x of %x, felt %.2f\n", count, raising, woke, felt);
    // Where two of them meet, their waves add up.
    CHECK(count >= 5 && !(woke & ~raising) && felt > .2f && felt < 1.8f);
    return 0;
}

// Forty minutes with the player asleep in Saltvika: whoever has work to do gets there and back, and
// nobody stands still for long out on the way.
static int no_jams(void)
{
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    boat_calls_begin(&calls);
    convoy = (BoatConvoy) { 0 };
    now = 0;
    speed = 0;
    player = (BoatConvoyPlayer) { pack.definition.spawn, 0, 4.2f, 1.6f };
    BoatVec2 stood[BOAT_CAST_BOATS] = { 0 };
    double since[BOAT_CAST_BOATS] = { 0 }, longest = 0;
    unsigned ends[BOAT_CAST_BOATS] = { 0 }, there = 0;
    for (int i = 0; i < 5; ++i)
        go("SALTVIKA");
    for (int i = 0; i < 30 * 60 * 40; ++i) {
        frame();
        for (unsigned b = STORY; b < STORY + TRADE; ++b) {
            const BoatCastBoat *boat = &revision.free.cast.boats[b];
            const BoatVec2 at = convoy.shown[b].position;
            const BoatVec2 *p = boat->route.points;
            const bool first = boat_vec2_dist(at, p[0]) < 12;
            const bool last = boat_vec2_dist(at, p[boat->route.count - 1]) < 12;
            ends[b] |= (first ? 1u : 0) | (last ? 2u : 0);
            if (first || last || boat_vec2_dist(at, stood[b]) > 3) {
                stood[b] = at;
                since[b] = now;
            }
            longest = fmax(longest, now - since[b]);
        }
    }
    for (unsigned b = STORY; b < STORY + TRADE; ++b)
        there += ends[b] == 3;
    if (getenv("PARTY_REPORT"))
        fprintf(stderr, "%u of %d got there, longest standstill %.0f s\n", there, TRADE, longest);
    CHECK(there == TRADE && longest < 45);
    return 0;
}

static unsigned boat_of(const char *id)
{
    const BoatCast *cast = &revision.free.cast;
    for (unsigned i = 0; i < cast->boat_count; ++i)
        if (!strcmp(cast->boats[i].id, id))
            return i;
    CHECK(!"no such boat");
    return 0;
}

// How far the boat ID is from its berth.
static float from_home(const char *id)
{
    const unsigned i = boat_of(id);
    return boat_vec2_dist(convoy.shown[i].position, revision.free.cast.boats[i].berths[0].position);
}

// A day in Seilhavn with the player lying off the pier: everybody is where they should be at that
// hour, and nobody runs into anything.
static int everyday(void)
{
    static const char *const school[]
        = { "the red pupil", "the yellow pupil", "the blue pupil", "the teacher's boat" };
    const BoatCast *cast = &revision.free.cast;
    const BoatSceneDefinition *life = pack.world.life;
    CHECK(boat_calls_start(&calls, &revision, &pack.world, NULL));
    boat_calls_begin(&calls);
    for (unsigned i = STORY + TRADE; i < cast->boat_count; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        const BoatVec2 at = b->berths[0].position;
        CHECK(!b->hidden && b->sails == (b->route.count > 0));
        CHECK(open_water(at, b->look.beam / 2));
        if (b->sails && !boat_convoy_route_clear(b, water())) {
            fprintf(stderr, "%s: its route is not clear\n", b->id);
            return 1;
        }
        for (unsigned m = 0; m < life->berth_count; ++m) {
            const BoatModelSpec spec = boat_scene_berth_resolve(&life->berths[m]);
            CHECK(boat_convoy_gap(at, b->berths[0].heading, b->look.length, b->look.beam,
                      (BoatVec2) { life->berths[m].x, life->berths[m].z }, life->berths[m].heading,
                      spec.length, spec.beam)
                > .3f);
        }
    }
    convoy = (BoatConvoy) { 0 };
    now = 0; // Nine o'clock.
    speed = 0;
    player = (BoatConvoyPlayer) { { 4190, 2850 }, 0, 4.2f, 1.6f };
    const unsigned guest = boat_of("the evening boat");
    const BoatVec2 table = cast->boats[guest].route.points[cast->boats[guest].route.count - 1];
    float closest = INFINITY, moored = INFINITY;
    for (int hour = 9; hour < 9 + 24; ++hour) {
        for (int n = 0; n < 60 * 30; ++n) {
            frame();
            if (n % 15)
                continue;
            for (unsigned i = STORY + TRADE; i < cast->boat_count; ++i) {
                const BoatCastAfloat *a = &convoy.shown[i];
                const BoatModelSpec *look = &cast->boats[i].look;
                CHECK(a->shown && a->hull);
                for (unsigned k = STORY + TRADE; k < i; ++k)
                    closest = fminf(closest,
                        boat_convoy_gap(a->position, a->heading, look->length, look->beam,
                            convoy.shown[k].position, convoy.shown[k].heading,
                            cast->boats[k].look.length, cast->boats[k].look.beam));
                for (unsigned m = 0; m < life->berth_count; ++m) {
                    const BoatModelSpec spec = boat_scene_berth_resolve(&life->berths[m]);
                    moored = fminf(moored,
                        boat_convoy_gap(a->position, a->heading, look->length, look->beam,
                            (BoatVec2) { life->berths[m].x, life->berths[m].z },
                            life->berths[m].heading, spec.length, spec.beam));
                }
            }
        }
        const int clock = (hour + 1) % 24;
        unsigned out = 0;
        for (int i = 0; i < 4; ++i)
            out += from_home(school[i]) > 12;
        const float dinner = boat_vec2_dist(convoy.shown[guest].position, table);
        if (getenv("PARTY_REPORT"))
            fprintf(stderr, "%02d:00 school %u out, fisher %.0f m, milk %.0f m, guest %.0f m off\n",
                clock, out, from_home("the early fisher"), from_home("the rowing boat"), dinner);
        CHECK(clock < 10 || clock > 14 || out == 4);
        CHECK((clock > 6 && clock < 20) || !out);
        CHECK((from_home("the early fisher") > 100) == (clock >= 6 && clock <= 11));
        CHECK(clock != 11 || from_home("the rowing boat") > 60);
        CHECK(clock < 19 || clock > 21 || dinner < 2);
        CHECK(clock < 23 || dinner > 200);
    }
    if (getenv("PARTY_REPORT"))
        fprintf(stderr, "%.2f m between, %.2f m to the moored\n", closest, moored);
    CHECK(closest > .2f && moored > .2f);
    return 0;
}

static const char *hears(const char *id, bool wet)
{
    static char words[BOAT_PLUGIN_RADIO_TEXT];
    const BoatRockedNews news = { id, wet };
    words[0] = 0;
    calls.radio[0] = 0;
    boat_calls_rocked(&calls, &news, 1);
    CHECK(calls.revision);
    boat_calls_radio(&calls, words);
    return words;
}

static int regard_of(const char *place)
{
    const BoatStandings all = boat_calls_standings(&calls);
    for (unsigned i = 0; i < calls.place_count; ++i)
        if (!strcmp(calls.places[i].name, place))
            return (int)all.places[i].regard;
    return -1;
}

static bool sore(void) { return has("Slow down") || has("my other ones") || has("biscuits"); }

// What the villages make of the player's wake: Pip says it at once, and they at the next call.
static int manners(void)
{
    begin("", ", boat = 'plan_b'");
    go("SALTVIKA"); // What the story has to say there comes first.
    CHECK(strstr(hears("the milk boat", true), "butter boat"));
    open_again(); // It is remembered.
    go("KIRKEVIK");
    CHECK(!sore()); // Not theirs.
    go("SALTVIKA");
    CHECK(sore());
    go("SALTVIKA");
    CHECK(!sore()); // Once is enough.
    const int before = regard_of("SALTVIKA");
    for (int i = 0; i < 3; ++i)
        CHECK(hears("the milk boat", false)[0]);
    CHECK(!hears("the milk boat", false)[0]);
    go("SALTVIKA");
    CHECK((has("We noticed") || has("spilled any coffee") || has("small wave"))
        && regard_of("SALTVIKA") == before + 1);
    for (int i = 0; i < 3; ++i)
        CHECK(!hears("the milk boat", false)[0]);
    go("SALTVIKA");
    CHECK(regard_of("SALTVIKA") == before + 1); // Not for sale.
    // Everybody has something to say about it, and it fits.
    const BoatCast *cast = &revision.free.cast;
    for (unsigned i = STORY; i < cast->boat_count; ++i)
        CHECK(strlen(hears(cast->boats[i].id, true)) > 10);
    CHECK(!hears("tore's boat", true)[0]); // Nobody is aboard.
    CHECK(hears("tore", true)[0] && !hears("nobody", true)[0] && !hears("tore aboard", true)[0]);
    // The dinghy raises no waves, so nobody thanks it.
    begin("", "");
    for (int i = 0; i < 4; ++i)
        CHECK(!hears("the milk boat", false)[0]);
    // In the party all of them follow the player, and do not mind.
    begin("", ", boat = 'plan_b', broke = { exhibition = true }");
    ring();
    cast_off();
    CHECK(!hears("the milk boat", true)[0]);
    return 0;
}

static const TestCase cases[] = { SLOW_CASE(opening), TEST_CASE(rung), SLOW_CASE(orders),
    SLOW_CASE(little_boat), SLOW_CASE(in_hand), SLOW_CASE(remembers), SLOW_CASE(wander),
    SLOW_CASE(whole_story), SLOW_CASE(invitations), SLOW_CASE(ever_after),
    SLOW_CASE(ever_after_heavy), TEST_CASE(berths), TEST_CASE(routes), SLOW_CASE(passage),
    TEST_CASE(trade), SLOW_CASE(no_jams), SLOW_CASE(everyday), TEST_CASE(manners),
    SLOW_CASE(traffic_all), SLOW_CASE(no_knot), SLOW_CASE(tour_nordvaag), SLOW_CASE(tour_skjaervik),
    SLOW_CASE(tour_havnholmen) };

int main(int argc, char **argv)
{
    BoatPluginDiagnostic d = { 0 };
    const bool list = argc > 1 && !strcmp(argv[1], "--list");
    if (!list) {
        CHECK(boat_world_pack_load(&pack, "assets/worlds/lofoten/world.pack", NULL));
        CHECK(boat_plugin_catalog_decode(
            boat_plugin_catalog_find("proteus.village-favours"), &revision, &d));
        twin_open();
    }
    const int result = test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
    if (!list) {
        twin_close();
        boat_plugin_revision_release(&revision);
        CHECK(boat_world_pack_leave(&pack));
    }
    return result;
}
