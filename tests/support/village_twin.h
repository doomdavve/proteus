#ifndef VILLAGE_TWIN_H
#define VILLAGE_TWIN_H

// Every step that a test of the villages takes, taken in Swedish too, from a copy: a language may
// change what is read and nothing else. Include it after CHECK. With VILLAGE_TWIN_SHOWN in the
// environment, every sentence is added to that file beside its original.

#include "plugins/boat_plugin_catalog.h"
#include "session/boat_calls.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static BoatPluginRevision twin_revision; // The same package, in Swedish.
static BoatCalls twin;
static BoatPluginQuay twin_original, twin_quay; // What was said last, in both.
static char twin_radio[BOAT_PLUGIN_RADIO_TEXT]; // Swedish radio line from the last step.
// The notebook as it stood after the last step. The twin goes on from it: a row that has to be
// written anew takes room that other things need.
static BoatPluginHud twin_rows[BOAT_PLUGIN_HUD][2]; // The original, and the twin's.

static void twin_open(void)
{
    BoatPluginDiagnostic d = { 0 };
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find("proteus.village-favours");
    CHECK(entry && boat_plugin_catalog_decode(entry, &twin_revision, &d));
    CHECK(boat_plugin_catalog_language(entry, &twin_revision, "sv"));
    CHECK(!boat_plugin_catalog_language(entry, &twin_revision, "xx"));
}

static void twin_close(void) { boat_plugin_revision_release(&twin_revision); }

static bool twin_before(const BoatCalls *calls)
{
    if (!calls->revision)
        return false;
    twin = *calls;
    twin.revision = &twin_revision;
    if (!memcmp(&twin.objective.quay, &twin_original, sizeof(twin_original)))
        twin.objective.quay = twin_quay;
    for (unsigned i = 0; i < twin.objective.hud_count; ++i)
        for (unsigned k = 0; k < BOAT_PLUGIN_HUD; ++k)
            if (!memcmp(&twin.objective.hud[i], &twin_rows[k][0], sizeof(BoatPluginHud))) {
                twin.objective.hud[i] = twin_rows[k][1];
                break;
            }
    return true;
}

// OPENED: the notebook was written again, so that there was less room to tell other things, and the
// package keeps in which language.
static void twin_after(const BoatCalls *calls, bool opened)
{
    CHECK(calls->revision && twin.revision);
    BoatPluginObjective *a = &twin.objective;
    const BoatPluginObjective *b = &calls->objective;
    CHECK(a->quay.row_count == b->quay.row_count && a->quay.regard == b->quay.regard);
    for (unsigned i = 0; i < b->quay.row_count; ++i)
        CHECK(!strcmp(a->quay.rows[i].id, b->quay.rows[i].id));
    CHECK(twin.at == calls->at && twin.near == calls->near && twin.open == calls->open);
    // Who speaks is known by the original name, whatever is shown.
    CHECK(!strcmp(a->quay.face[0] ? a->quay.face : a->quay.who,
        b->quay.face[0] ? b->quay.face : b->quay.who));
    twin_original = b->quay;
    twin_quay = a->quay;
    const char *shown = getenv("VILLAGE_TWIN_SHOWN");
    FILE *file = shown && b->quay.text[0] ? fopen(shown, "a") : NULL;
    if (file) {
        fprintf(file, "%s: %s\t%s: %s\n", b->quay.who, b->quay.text, a->quay.who, a->quay.text);
        for (unsigned i = 0; i < b->hud_count && i < a->hud_count; ++i)
            fprintf(file, "%s\t%s\n", b->hud[i].label, a->hud[i].label);
        fclose(file);
    }
    memset(twin_rows, 0, sizeof(twin_rows));
    for (unsigned i = 0; i < b->hud_count; ++i)
        for (unsigned k = 0; k < a->hud_count; ++k)
            if (!strcmp(a->hud[k].id, b->hud[i].id)) {
                twin_rows[i][0] = b->hud[i];
                twin_rows[i][1] = a->hud[k];
            }
    if (opened)
        return;
    CHECK(a->standing_count == b->standing_count && !a->radio[0] == !b->radio[0]);
    CHECK(!a->pilot_held[0] == !b->pilot_held[0]);
    CHECK(a->hud_count == b->hud_count);
    for (unsigned i = 0; i < b->hud_count; ++i)
        CHECK(!strcmp(a->hud[i].id, b->hud[i].id) && a->hud[i].value == b->hud[i].value);
    // But for the words, all the rest is the same to the last bit: the state has none of them.
    for (unsigned i = 0; i < b->standing_count; ++i)
        CHECK(!strcmp(a->standings[i].place, b->standings[i].place)
            && a->standings[i].regard == b->standings[i].regard
            && !a->standings[i].radio[0] == !b->standings[i].radio[0]);
    memcpy(a->commands, b->commands, sizeof(a->commands));
    memcpy(a->standings, b->standings, sizeof(a->standings));
    memcpy(a->hud, b->hud, sizeof(a->hud));
    memcpy(twin_radio, a->radio, sizeof(twin_radio));
    memcpy(a->radio, b->radio, sizeof(a->radio));
    memcpy(a->pilot_held, b->pilot_held, sizeof(a->pilot_held));
    a->quay = b->quay;
    CHECK(a->command_count == b->command_count);
    CHECK(boat_plugin_objective_digest(a) == boat_plugin_objective_digest(b));
}

static void twin_begin(BoatCalls *calls)
{
    const bool both = twin_before(calls);
    boat_calls_begin(calls);
    if (both && calls->revision) {
        boat_calls_begin(&twin);
        twin_after(calls, true);
    }
}

static void twin_update(BoatCalls *calls, BoatVec2 position, float speed, BoatMotionState motion,
    const BoatExplored *seen, double seconds)
{
    const bool both = twin_before(calls);
    boat_calls_update(calls, position, speed, motion, seen, seconds);
    if (both) {
        boat_calls_update(&twin, position, speed, motion, seen, seconds);
        twin_after(calls, false);
    }
}

static bool twin_input(BoatCalls *calls, BoatCallsInput input)
{
    const bool both = twin_before(calls);
    const bool taken = boat_calls_input(calls, input);
    if (both) {
        CHECK(boat_calls_input(&twin, input) == taken);
        twin_after(calls, false);
    }
    return taken;
}

#define boat_calls_begin twin_begin
#define boat_calls_update twin_update
#define boat_calls_input twin_input

#endif
