// The second party of plugins/village-favours in the shipped Lofoten: fetched in several orders,
// left and opened again at every link, and with the boats really under way. On a virtual clock.
#include "core/boat_convoy.h"
#include "core/boat_math.h"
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
    CHECK(size && boat_calls_start(&calls, &revision, &pack.world, NULL));
    CHECK(boat_calls_decode(&calls, bytes, size));
    boat_calls_begin(&calls);
    CHECK(calls.revision);
}

static void begin(const char *done, const char *more)
{
    char state[2000], source[3000];
    snprintf(state, sizeof(state), READY, done, more);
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

static void go(const char *place)
{
    boat_calls_update(&calls, (BoatVec2) { 1e6f, 0 }, 9, BOAT_WATERBORNE, NULL, .1);
    const BoatVec2 at = quay_of(place);
    for (int n = 0; n < 40; ++n)
        boat_calls_update(&calls, at, 0, BOAT_WATERBORNE, NULL, .05);
    CHECK(calls.revision && boat_calls_place(&calls) && !strcmp(boat_calls_place(&calls), place));
    CHECK(boat_calls_quay(&calls));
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
    CHECK(quay && offered(id));
    calls.selected = 0;
    while (strcmp(quay->rows[calls.selected].id, id))
        ++calls.selected;
    calls.open = true;
    boat_calls_input(&calls, (BoatCallsInput) { .confirm = true });
    CHECK(calls.revision);
    quay = &calls.objective.quay;
    CHECK(quay->row_count && quay->row_count <= BOAT_PLUGIN_QUAY_ROWS && strlen(quay->text) <= 160);
    // One can always go.
    CHECK(offered("bye") || offered("enough") || offered("no") || offered("truth"));
}

static bool has(const char *text) { return strstr(calls.objective.quay.text, text) != NULL; }
static bool said_by(const char *who) { return !strcmp(calls.objective.quay.who, who); }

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
                && (strcmp(how, "lies") || view.orders[i].berth + 1u == berth);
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
    CHECK(shown("wife aboard") && !shown("his wife"));
    CHECK(!strcmp(calls.objective.boat, "plan_b") && !boat_calls_aboard(&calls));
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
    static const char *const home[] = { "tore", "cook", "agda", "vicar", "ragna", "ingrid seated",
        "his wife", "halvard", "postman", "chair SALTVIKA", "chair NORDVÅG", "the cod" };
    for (unsigned i = 0; i < sizeof(home) / sizeof(*home); ++i)
        if (strcmp(home[i], "the cod") || !shown("the front of the cod"))
            CHECK(shown(home[i]));
    CHECK(!shown("doors") && !shown("seats") && !shown("other 1") && !shown("wife aboard"));
    CHECK(sails("ragna's boat", "lies", 3) && sails("postman's boat", "lies", 3));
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
            // With everybody there, each finds a way in as soon as there is one.
            const char *how = i == SEVEN - 1 ? "lies" : "follows";
            const unsigned berth = i == SEVEN - 1 ? 2 : 0;
            CHECK(!strcmp(note("paper"), "VILLAGES TO FETCH"));
            go(names[v]);
            CHECK(!said_by("HIS WIFE") && shown(alone[v]) && !shown(things[v]));
            fetch(names[v]);
            CHECK(!shown(alone[v]) && shown(things[v]) && sails(leads[v], how, berth));
            CHECK(hour() > before);
            before = hour();
            if (r > 1)
                open_again();
            CHECK(!shown(alone[v]) && shown(things[v]) && sails(leads[v], how, berth));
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
    choose("boat");
    CHECK(said_by("HIS WIFE") && !boat_calls_boat(&calls));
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
    go("NORDVÅG");
    CHECK(!offered("boat")); // Not with something aboard, as ever.
    go("KIRKEVIK");
    choose("give_up");
    choose("where");
    CHECK(has("PLAN B?"));
    choose("boat");
    CHECK(shown("ingrid afloat") && shown("vicar aboard") && sails("ingrid's boat", "follows", 0));
    // There is no room to change here.
    boat_calls_refuse_boat(&calls, "");
    CHECK(!shown("wife aboard") && !strcmp(note("paper"), "PLAN B IS WAITING"));
    go("NORDVÅG");
    choose("boat");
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
        ", job = { id = 'soup', from = 'GRYTHOLMEN', to = 'SKJÆRVIK', since = 0, "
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
            boat_calls_refuse_boat(&calls, "");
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
                const bool big = boat_calls_boat(&calls) != NULL;
                choose(id);
                if (!strcmp(id, "boat") && dice(&seed, 5) == 0)
                    boat_calls_refuse_boat(&calls, big ? "plan_b" : "");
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
                if (!id && !strcmp(note("paper"), "PLAN B IS WAITING") && offered("boat"))
                    id = "boat";
                if (!id)
                    break;
                char chosen[BOAT_PLUGIN_TEXT];
                snprintf(chosen, sizeof(chosen), "%s", id);
                choose(chosen);
            }
            over = shown("vicar") && sails("ragna's boat", "lies", 3);
        }
        go("BÅTVIK");
        CHECK(!strcmp(note("paper"), "") && hour() < 0);
    }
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

static int berths(void)
{
    const BoatCast *cast = &revision.free.cast;
    const BoatSceneDefinition *life = pack.world.life;
    CHECK(life && cast->boat_count == 12);
    // Where the player lies to be at the table, and the way in to there.
    const BoatVec2 table = quay_of("GJESTEHAVN");
    for (unsigned i = 0; i < cast->boat_count; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        CHECK(b->berth_count == 3 && (!b->route.count || boat_convoy_route_clear(b, water())));
        for (unsigned k = 0; k < 3; ++k) {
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
                CHECK(boat_convoy_gap(p, h, length, beam, o->berths[k].position,
                          o->berths[k].heading, o->look.length, o->look.beam)
                    > .3f);
            }
            if (k == 1)
                CHECK(boat_vec2_dist(p, table) > 12);
        }
    }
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

// The whole tour under way, and the last of it from TO: they follow, and find their places.
static void tour(const int route[SEVEN])
{
    begin(HEAVY, ", boat = 'plan_b'");
    convoy = (BoatConvoy) { 0 };
    now = 100;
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
    CHECK(close >= 6 && early >= 6 && late >= 7);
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

static const TestCase cases[] = { TEST_CASE(rung), SLOW_CASE(orders), SLOW_CASE(little_boat),
    SLOW_CASE(in_hand), SLOW_CASE(remembers), SLOW_CASE(wander), TEST_CASE(berths),
    SLOW_CASE(tour_nordvaag), SLOW_CASE(tour_skjaervik), SLOW_CASE(tour_havnholmen) };

int main(int argc, char **argv)
{
    BoatPluginDiagnostic d = { 0 };
    const bool list = argc > 1 && !strcmp(argv[1], "--list");
    if (!list) {
        CHECK(boat_world_pack_load(&pack, "assets/worlds/lofoten/world.pack", NULL));
        CHECK(boat_plugin_catalog_decode(
            boat_plugin_catalog_find("proteus.village-favours"), &revision, &d));
    }
    const int result = test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
    if (!list) {
        boat_plugin_revision_release(&revision);
        CHECK(boat_world_pack_leave(&pack));
    }
    return result;
}
