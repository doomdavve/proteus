/* PD1: every bundled catalog entry equals evaluating its embedded source; the free, outer and
 * time-trial defaults equal the compiled definitions; and catalog decoding starts no Lua VM. */
#include "plugins/boat_plugin_catalog.h"
#include "plugins/boat_plugin_load.h"
#include "plugins/boat_plugin_lua.h"
#include "plugins/boat_plugin_wire.h"
#include "support/boat_fixtures.h"
#include "support/boat_test_cases.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static BoatPluginStatus load_source(
    const BoatPluginDecoded *decoded, BoatPluginRevision *revision, BoatPluginDiagnostic *d)
{
    BoatPluginBundle bundle
        = { decoded->manifest, decoded->manifest_size, decoded->source, decoded->source_size };
    BoatPluginStatus status;
    switch (decoded->kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        status = boat_plugin_load_voyage(&bundle, NULL, &revision->voyage, d);
        if (status == BOAT_PLUGIN_OK)
            revision->manifest = revision->voyage.manifest;
        return status;
    case BOAT_PLUGIN_KIND_RACE:
        status = boat_plugin_load_race(&bundle, NULL, &revision->race, d);
        if (status == BOAT_PLUGIN_OK)
            revision->manifest = revision->race.manifest;
        return status;
    case BOAT_PLUGIN_KIND_FREE:
        status = boat_plugin_load_free(&bundle, NULL, &revision->free, d);
        if (status == BOAT_PLUGIN_OK)
            revision->manifest = revision->free.manifest;
        return status;
    case BOAT_PLUGIN_KIND_COURSE:
        status = boat_plugin_load_course(&bundle, NULL, &revision->course, d);
        if (status == BOAT_PLUGIN_OK)
            revision->manifest = revision->course.manifest;
        return status;
    case BOAT_PLUGIN_KIND_MATCH:
        status = boat_plugin_load_match(&bundle, NULL, &revision->match, d);
        if (status == BOAT_PLUGIN_OK)
            revision->manifest = revision->match.manifest;
        return status;
    default:
        return BOAT_PLUGIN_MANIFEST;
    }
}

static uint64_t revision_digest(const BoatPluginRevision *r, BoatPluginKind kind)
{
    switch (kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        return r->voyage.digest;
    case BOAT_PLUGIN_KIND_RACE:
        return r->race.digest;
    case BOAT_PLUGIN_KIND_COURSE:
        return r->course.digest;
    case BOAT_PLUGIN_KIND_FREE:
        return r->free.digest;
    case BOAT_PLUGIN_KIND_MATCH:
        return r->match.digest;
    default:
        return 0;
    }
}

static int entries_equal_source(void)
{
    // Keep the three large comparison buffers off Windows' 1 MiB main-thread stack.
    static BoatPluginRevision decoded_revision, catalog_revision, evaluated_revision;
    CHECK(boat_plugin_catalog_count >= 6);
    for (unsigned i = 0; i < boat_plugin_catalog_count; ++i) {
        const BoatPluginCatalogEntry *entry = boat_plugin_catalog_at(i);
        CHECK(entry);
        BoatPluginDecoded *decoded = malloc(sizeof(*decoded));
        BoatPluginDiagnostic d = { 0 };
        CHECK(decoded);
        CHECK(boat_plugin_wire_decode(entry->wire, entry->wire_size, decoded, &d));
        CHECK(boat_plugin_decoded_revision(decoded, &decoded_revision, &d));
        unsigned before = boat_plugin_lua_states();
        CHECK(boat_plugin_catalog_decode(entry, &catalog_revision, &d));
        CHECK(boat_plugin_lua_states() == before); // The runtime never starts a Lua VM.
        CHECK(load_source(decoded, &evaluated_revision, &d) == BOAT_PLUGIN_OK);
        CHECK(evaluated_revision.manifest.api == catalog_revision.manifest.api);
        CHECK(!strcmp(evaluated_revision.manifest.id, entry->id));
        CHECK(!strcmp(evaluated_revision.manifest.kind, entry->kind));
        CHECK(!strcmp(evaluated_revision.manifest.location, entry->location));
        CHECK(evaluated_revision.manifest.scene == catalog_revision.manifest.scene);
        CHECK(evaluated_revision.manifest.objective == catalog_revision.manifest.objective);
        CHECK(evaluated_revision.manifest.timers == catalog_revision.manifest.timers);
        CHECK(evaluated_revision.manifest.state_version == catalog_revision.manifest.state_version);
        CHECK(decoded->kind == boat_plugin_kind_parse(entry->kind));
        CHECK(revision_digest(&catalog_revision, decoded->kind) == entry->digest);
        CHECK(revision_digest(&evaluated_revision, decoded->kind) == entry->digest);
        if (decoded->kind == BOAT_PLUGIN_KIND_VOYAGE)
            CHECK(boat_plugin_route_digest(&evaluated_revision.voyage.route)
                == boat_plugin_route_digest(&catalog_revision.voyage.route));
        if (decoded->kind == BOAT_PLUGIN_KIND_COURSE)
            CHECK(!memcmp(&evaluated_revision.course.course, &catalog_revision.course.course,
                sizeof(BoatCourseDefinition)));
        boat_plugin_revision_release(&decoded_revision);
        boat_plugin_revision_release(&catalog_revision);
        free(decoded);
    }
    return 0;
}

static int defaults_match_compiled(void)
{
    const BoatPluginCatalogEntry *basin
        = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_FREE, "basin");
    const BoatPluginCatalogEntry *outer
        = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_VOYAGE, "outer");
    const BoatPluginCatalogEntry *course
        = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_COURSE, "basin");
    CHECK(basin && outer && course);
    // The retired river location has no packages.
    CHECK(!boat_plugin_catalog_default(BOAT_PLUGIN_KIND_FREE, "river"));
    CHECK(!boat_plugin_catalog_default(BOAT_PLUGIN_KIND_RACE, "river"));
    BoatPluginRevision r;
    BoatPluginDiagnostic d = { 0 };
    CHECK(boat_plugin_catalog_decode(outer, &r, &d));
    CHECK(r.voyage.digest == boat_plugin_route_digest(&boat_fixture_voyage_outer));
    CHECK(r.voyage.route.shelter_count == boat_fixture_voyage_outer.shelter_count);
    CHECK(boat_course_digest(&boat_fixture_course_default) == BOAT_COURSE_STANDARD_DIGEST);
    boat_plugin_revision_release(&r);
    CHECK(boat_plugin_catalog_decode(course, &r, &d));
    CHECK(r.course.digest == BOAT_COURSE_STANDARD_DIGEST);
    CHECK(!memcmp(&r.course.course, &boat_fixture_course_default, sizeof(BoatCourseDefinition)));
    // Unknown kinds and locations have no default.
    const BoatPluginCatalogEntry *outer_free
        = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_FREE, "outer");
    CHECK(outer_free);
    boat_plugin_revision_release(&r);
    CHECK(boat_plugin_catalog_decode(outer_free, &r, &d) && r.free.digest == 0);
    const BoatPluginCatalogEntry *islands
        = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_FREE, "archipelago");
    CHECK(islands && !strcmp(islands->id, BOAT_PLUGIN_DEFAULT_ARCHIPELAGO_FREE));
    boat_plugin_revision_release(&r);
    CHECK(boat_plugin_catalog_decode(islands, &r, &d));
    CHECK(r.free.digest == 0 && !r.free.has_scene && !r.free.marks.count);
    CHECK(!boat_plugin_catalog_default(BOAT_PLUGIN_KIND_MATCH, "archipelago"));
    CHECK(!boat_plugin_catalog_work_default("archipelago"));
    // The deathmatch package equals the native defaults at each public-room location.
    for (int id = 0; id <= BOAT_LOCATION_OUTER; ++id) {
        const char *name = boat_location((BoatLocationId)id)->name;
        const BoatPluginCatalogEntry *match
            = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_MATCH, name);
        CHECK(match && !strcmp(match->id, "proteus.deathmatch"));
        boat_plugin_revision_release(&r);
        CHECK(boat_plugin_catalog_decode(match, &r, &d));
        BoatMatchRules rules = boat_fixture_match_default_rules;
        BoatCombatRules combat = boat_fixture_combat_default_rules;
        CHECK(boat_plugin_match_digest(&r.match.rules, &r.match.combat)
            == boat_plugin_match_digest(&rules, &combat));
    }
    boat_plugin_revision_release(&r);
    CHECK(!boat_plugin_catalog_default(BOAT_PLUGIN_KIND_COURSE, "river"));
    return 0;
}

// The cargo sandbox's per-location work defaults, separate from the voyage/course/mode defaults.
static int work_defaults(void)
{
    BoatPluginRevision r;
    BoatPluginDiagnostic d = { 0 };
    const BoatPluginCatalogEntry *basin = boat_plugin_catalog_work_default("basin");
    CHECK(basin && !strcmp(basin->id, "proteus.basin-work"));
    CHECK(boat_plugin_catalog_decode(basin, &r, &d));
    CHECK(r.free.has_scene && r.free.scene.work_present && r.free.scene.work_count == 1);
    const BoatSceneWorkSite *site = &r.free.scene.work[0];
    CHECK(!strcmp(site->id, "basin") && site->x == 0 && site->z == 0 && site->heading == 0);
    CHECK(site->preset == BOAT_SCENE_WORK_SERVICE_PLATFORM && !site->hidden);
    CHECK(r.free.scene.work_boat == BOAT_SCENE_WORKBOAT_FLAT_DECK);
    CHECK(!r.free.manifest.objective);
    boat_plugin_revision_release(&r);
    const BoatPluginCatalogEntry *outer = boat_plugin_catalog_work_default("outer");
    CHECK(outer && !strcmp(outer->id, "proteus.outer-work"));
    CHECK(!boat_plugin_catalog_work_default("nope"));
    // The work packages never become the ordinary defaults.
    const BoatPluginCatalogEntry *basin_free
        = boat_plugin_catalog_default(BOAT_PLUGIN_KIND_FREE, "basin");
    CHECK(basin_free && !strcmp(basin_free->id, "proteus.basin-free"));
    return 0;
}

static int reachable_by_id(void)
{
    for (unsigned i = 0; i < boat_plugin_catalog_count; ++i) {
        const BoatPluginCatalogEntry *entry = boat_plugin_catalog_at(i);
        CHECK(boat_plugin_catalog_find(entry->id) == entry);
    }
    CHECK(!boat_plugin_catalog_find("proteus.missing"));
    return 0;
}

static int archipelago_manifest(void)
{
    static const char *grants[] = { "[\"free.define\"]", "[\"free.define\",\"scene.define\"]",
        "[\"free.define\",\"objective.hud\"]", "[\"free.define\",\"objective.places\"]" };
    for (unsigned i = 0; i < sizeof(grants) / sizeof(*grants); ++i) {
        char json[512];
        snprintf(json, sizeof(json),
            "{\"id\":\"test\",\"name\":\"Test\",\"api\":1,\"kind\":\"free\","
            "\"entry\":\"main.lua\",\"location\":\"archipelago\",\"capabilities\":%s,"
            "\"state_version\":1}",
            grants[i]);
        BoatPluginManifest manifest;
        BoatPluginDiagnostic d = { 0 };
        BoatPluginStatus status
            = boat_plugin_parse_manifest(json, strlen(json), NULL, &manifest, &d);
        const bool refused = i == 1 || i == 2; // A generated world has its own scene and no marks.
        CHECK(status == (refused ? BOAT_PLUGIN_MANIFEST : BOAT_PLUGIN_OK));
        CHECK(refused || (manifest.places == (i == 3) && manifest.objective == (i == 3)));
        if (refused)
            CHECK(!strcmp(d.field, "capabilities"));
    }
    return 0;
}

static const TestCase cases[] = {
    TEST_CASE(entries_equal_source),
    TEST_CASE(defaults_match_compiled),
    TEST_CASE(work_defaults),
    TEST_CASE(reachable_by_id),
    TEST_CASE(archipelago_manifest),
};

int main(int argc, char **argv)
{
    return test_cases_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
}
