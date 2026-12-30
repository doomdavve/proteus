// A package's lines in several languages: the format, the limits, what is missing, and what Lua is
// given of them.
#include "plugins/boat_plugin_state.h"
#include "plugins/boat_plugin_texts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "plugin texts check failed at %d: %s\n", __LINE__, #condition);        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static BoatPluginTexts *made(const char *first, const char *other, BoatPluginDiagnostic *d)
{
    const BoatPluginTextFile en = { "en", first, strlen(first) },
                             sv = { "sv", other ? other : "", other ? strlen(other) : 0 };
    *d = (BoatPluginDiagnostic) { 0 };
    return boat_plugin_texts_create(&en, other ? &sv : NULL, d);
}

static void refused(const char *first, const char *other, const char *file, int line)
{
    BoatPluginDiagnostic d;
    CHECK(!made(first, other, &d));
    if (d.line != line || !strstr(d.file, file)) {
        fprintf(stderr, "%s:%d %s %s\n", d.file, d.line, d.field, d.message);
        CHECK(0);
    }
}

static void lines(void)
{
    static const char en[]
        = "# Greetings\n[12]\nhello = Hello {1}!\r\n\n bye.now  =  Goodbye \n"
          "long [20] = Longer than twelve\n[255]\nsum = 1 + 1 = 2 # not a remark";
    BoatPluginDiagnostic d;
    unsigned missing = 9;
    BoatPluginTexts *t = made(en, NULL, &d);
    CHECK(t && boat_plugin_texts_count(t, &missing) == 4 && missing == 0);
    CHECK(!strcmp(boat_plugin_texts_language(t), "en"));
    CHECK(!strcmp(boat_plugin_texts_line(t, "hello", false), "Hello {1}!"));
    CHECK(!strcmp(boat_plugin_texts_line(t, "bye.now", true), "Goodbye"));
    CHECK(!strcmp(boat_plugin_texts_line(t, "sum", false), "1 + 1 = 2 # not a remark"));
    CHECK(!boat_plugin_texts_line(t, "Hello", false) && !boat_plugin_texts_line(t, "", false));
    boat_plugin_texts_release(t);

    // What the other language lacks is shown in the first.
    t = made(en, "bye.now = Hej d\xc3\xa5\nhello = {1}, hej!\n", &d);
    CHECK(t && boat_plugin_texts_count(t, &missing) == 4 && missing == 2);
    CHECK(!strcmp(boat_plugin_texts_language(t), "sv"));
    CHECK(!strcmp(boat_plugin_texts_line(t, "bye.now", false), "Hej d\xc3\xa5"));
    CHECK(!strcmp(boat_plugin_texts_line(t, "bye.now", true), "Goodbye"));
    CHECK(!strcmp(boat_plugin_texts_line(t, "sum", false), "1 + 1 = 2 # not a remark"));
    boat_plugin_texts_retain(t);
    boat_plugin_texts_release(t);
    CHECK(boat_plugin_texts_line(t, "hello", false));
    boat_plugin_texts_release(t);
}

static void mistakes(void)
{
    refused("a = One\nb Two\n", NULL, "texts/en.txt", 2);
    refused("a = One\na = Two\n", NULL, "texts/en.txt", 2);
    refused("A = One\n", NULL, "texts/en.txt", 1);
    refused("a =\n", NULL, "texts/en.txt", 1);
    refused("[0]\na = One\n", NULL, "texts/en.txt", 1);
    refused("[256]\na = One\n", NULL, "texts/en.txt", 1);
    refused("[12\na = One\n", NULL, "texts/en.txt", 1);
    refused("a [5x] = One\n", NULL, "texts/en.txt", 1);
    refused("[3]\n\na = Four\n", NULL, "texts/en.txt", 3);
    refused("a = {0}\n", NULL, "texts/en.txt", 1);
    refused("a = {1\n", NULL, "texts/en.txt", 1);
    refused("a = 1}\n", NULL, "texts/en.txt", 1);
    refused("a = \xe5\n", NULL, "texts/en.txt", 1); // Not UTF-8.
    refused("a = \xe2\x82\xac\n", NULL, "texts/en.txt", 1); // No such letter in the font.
    refused("a = One\ttab\n", NULL, "texts/en.txt", 1);
    // The other language: nothing that the first has not, and no longer than it may be.
    refused("a = One\n", "a = Ett\nb = Tv\xc3\xa5\n", "texts/sv.txt", 2);
    refused("a = One\n", "\na = Ett {1}\n", "texts/sv.txt", 2);
    refused("a [4] = One\n", "a = Tv\xc3\xa5!\n", "texts/sv.txt", 1); // An \xc3\xa5 is two bytes.
}

static void in_lua(void)
{
    static const char source[]
        = "return { init = function(c)"
          " assert(c.text('no.such') == nil and c.original('no.such') == nil)"
          " return { shown = c.text('hello', 'Tore'), first = c.original('hello', 'Tore'),"
          "  only = c.text('only'), n = c.text('hello', 3) }, {} end,"
          " update = function(c, s) assert(s.shown == 'Tore, hej!' and s.first == 'Hello Tore!')"
          " assert(s.only == 'Only here' and s.n == '3, hej!') return s, {} end }";
    BoatPluginDiagnostic d;
    BoatPluginTexts *t = made("hello = Hello {1}!\nonly = Only here\n", "hello = {1}, hej!\n", &d);
    CHECK(t);
    BoatPluginObjective o
        = { .generation = 1, .rng = 1, .places_enabled = true, .state_version = 1 };
    for (int64_t tick = 0; tick < 2; ++tick)
        CHECK(boat_plugin_objective_step_places(&o, source, sizeof(source) - 1,
                  tick ? BOAT_PLUGIN_OBJECTIVE_UPDATE : BOAT_PLUGIN_OBJECTIVE_INIT, tick * 12, NULL,
                  0, NULL, 0, t, &d)
            == BOAT_PLUGIN_OK);
    // Something has to go into every blank.
    static const char blank[] = "return { init = function(c) return { c.text('hello') }, {} end,"
                                " update = function(c, s) return s, {} end }";
    o = (BoatPluginObjective) {
        .generation = 1, .rng = 1, .places_enabled = true, .state_version = 1
    };
    CHECK(boat_plugin_objective_step_places(
              &o, blank, sizeof(blank) - 1, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, 0, t, &d)
        != BOAT_PLUGIN_OK);
    boat_plugin_texts_release(t);
    // A package without texts has neither of the two.
    static const char none[] = "return { init = function(c) assert(not c.text and not c.original)"
                               " return {}, {} end, update = function(c, s) return s, {} end }";
    o = (BoatPluginObjective) {
        .generation = 1, .rng = 1, .places_enabled = true, .state_version = 1
    };
    CHECK(boat_plugin_objective_step_places(
              &o, none, sizeof(none) - 1, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, 0, NULL, &d)
        == BOAT_PLUGIN_OK);
}

int main(void)
{
    lines();
    mistakes();
    in_lua();
    puts("plugin texts: lines, languages, limits, mistakes and Lua passed");
    return 0;
}
