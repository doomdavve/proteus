/* Lua plugins P0 (docs/PLUGIN_PLAN.md): the reference package decodes to exactly the compiled
 * fixture voyage; bad manifests, syntax, runtime errors, forbidden facilities, invalid fields,
 * memory and instruction exhaustion and unsafe files are rejected with a structured diagnostic;
 * a failure never changes the caller's last good definition and never leaks the Lua state. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L // mkdir and symlink for the file cases under strict C17.
#endif
#include "core/boat_location.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/boat_room_definition.h"
#include "core/boat_world.h"
#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin.h"
#include "plugins/boat_plugin_eval.h"
#include "plugins/boat_plugin_host.h"
#include "plugins/boat_plugin_image.h"
#include "plugins/boat_plugin_io.h"
#include "plugins/boat_plugin_load.h"
#include "plugins/boat_plugin_lua.h"
#include "plugins/boat_plugin_state.h"
#include "plugins/boat_plugin_wire.h"
#include "support/boat_fixtures.h"
#include "support/boat_test_cases.h"
#include "support/boat_test_flat_package.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

#define REFERENCE "plugins/langedrag"

static const char MANIFEST[] = "{\"id\": \"test.voyage\", \"name\": \"Test\", \"api\": 1, "
                               "\"kind\": \"voyage\", \"entry\": \"main.lua\", \"location\": "
                               "\"outer\", \"capabilities\": [\"voyage.define\"], "
                               "\"state_version\": 1}";

static BoatPluginFiles reference_files;
static bool reference_read;

static const BoatPluginFiles *reference(void)
{
    if (!reference_read) {
        BoatPluginDiagnostic d;
        if (boat_plugin_read(REFERENCE, NULL, &reference_files, &d) != BOAT_PLUGIN_OK) {
            fprintf(stderr, "cannot read " REFERENCE ": %s: %s\n", d.file, d.message);
            exit(1);
        }
        reference_read = true;
    }
    return &reference_files;
}

static void show(const char *label, const BoatPluginDiagnostic *d)
{
    printf("%s: %s %s:%d [%s] %s\n", label, boat_plugin_status_name(d->status), d->file, d->line,
        d->field, d->message);
}

static BoatPluginStatus load(const char *manifest, const char *source, size_t size,
    const BoatPluginLimits *limits, BoatPluginVoyage *out, BoatPluginDiagnostic *d)
{
    BoatPluginBundle bundle = { manifest, strlen(manifest), source, size };
    return boat_plugin_load_voyage(&bundle, limits, out, d);
}

static BoatPluginStatus load_source(
    const char *source, BoatPluginVoyage *out, BoatPluginDiagnostic *d)
{
    return load(MANIFEST, source, strlen(source), NULL, out, d);
}

// The reference source with one fragment replaced, in a static buffer.
static const char *variant(const char *from, const char *to)
{
    static char text[BOAT_PLUGIN_SOURCE_MAX];
    const BoatPluginFiles *files = reference();
    char source[BOAT_PLUGIN_SOURCE_MAX + 1];
    memcpy(source, files->source, files->source_size);
    source[files->source_size] = 0;
    const char *at = strstr(source, from);
    if (!at) {
        fprintf(stderr, "fragment not in the reference: %s\n", from);
        exit(1);
    }
    snprintf(text, sizeof(text), "%.*s%s%s", (int)(at - source), source, to, at + strlen(from));
    return text;
}

// Expect STATUS, and FIELD and LINE when given (NULL / -1 skip them); never a leak.
static int expect(const char *label, const char *manifest, const char *source,
    BoatPluginStatus status, const char *field, int line)
{
    BoatPluginVoyage out;
    memset(&out, 0x5a, sizeof(out));
    BoatPluginVoyage before = out;
    BoatPluginDiagnostic d;
    BoatPluginStatus got
        = load(manifest ? manifest : MANIFEST, source, strlen(source), NULL, &out, &d);
    show(label, &d);
    CHECK(got == status && d.status == status);
    CHECK(!field || !strcmp(d.field, field));
    CHECK(line < 0 || d.line == line);
    CHECK(d.message[0]);
    CHECK(d.cost.leaked_bytes == 0);
    CHECK(!memcmp(&out, &before, sizeof(out)));
    return 0;
}

static int same_route(const BoatVoyageRoute *a, const BoatVoyageRoute *b)
{
    CHECK(a->shelter_count == b->shelter_count);
    for (unsigned i = 0; i < a->shelter_count; ++i) {
        const BoatVoyageShelter *s = &a->shelters[i], *t = &b->shelters[i];
        CHECK(!strcmp(s->name, t->name));
        CHECK(!memcmp(&s->position, &t->position, sizeof(s->position)));
        CHECK(!memcmp(&s->heading, &t->heading, sizeof(s->heading)));
        CHECK(!memcmp(&s->radius, &t->radius, sizeof(s->radius)));
    }
    CHECK(!memcmp(&a->arrival_centre, &b->arrival_centre, sizeof(a->arrival_centre)));
    CHECK(!memcmp(&a->arrival_radius, &b->arrival_radius, sizeof(float)));
    CHECK(!memcmp(&a->arrival_speed, &b->arrival_speed, sizeof(float)));
    // BoatStorm has trailing padding on MSVC. Compare every authored field's bits,
    // never indeterminate struct padding against a static compiled definition.
    CHECK(!memcmp(&a->exposure.centre.x, &b->exposure.centre.x, sizeof(float)));
    CHECK(!memcmp(&a->exposure.centre.y, &b->exposure.centre.y, sizeof(float)));
    CHECK(!memcmp(&a->exposure.velocity.x, &b->exposure.velocity.x, sizeof(float)));
    CHECK(!memcmp(&a->exposure.velocity.y, &b->exposure.velocity.y, sizeof(float)));
    CHECK(!memcmp(&a->exposure.radius, &b->exposure.radius, sizeof(float)));
    CHECK(!memcmp(&a->exposure.height, &b->exposure.height, sizeof(float)));
    CHECK(!memcmp(&a->exposure.started, &b->exposure.started, sizeof(double)));
    CHECK(!memcmp(&a->exposure.build, &b->exposure.build, sizeof(float)));
    CHECK(!memcmp(&a->exposed_fraction, &b->exposed_fraction, sizeof(float)));
    CHECK(!memcmp(&a->weather_range, &b->weather_range, sizeof(float)));
    return 0;
}

// L1.2: the optional scene envelope decodes and validates without installing runtime content.
// The typed definition also exercises the planned berth/module limits before L2 exposes them.
static int scene_contract(void)
{
    static const char scene_manifest[]
        = "{\"id\": \"test.voyage\", \"name\": \"Test\", "
          "\"api\": 1, \"kind\": \"voyage\", \"entry\": \"main.lua\", \"location\": "
          "\"outer\", \"capabilities\": [\"voyage.define\", \"scene.define\"], "
          "\"state_version\": 1}";
    const char *with_scene = variant("return {", "return { scene = { version = 3 },");
    BoatPluginVoyage voyage;
    BoatPluginDiagnostic d;
    CHECK(
        load(scene_manifest, with_scene, strlen(with_scene), NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(voyage.has_scene && voyage.scene.version == BOAT_SCENE_VERSION);
    CHECK(voyage.scene_digest == boat_scene_digest(&voyage.scene));
    CHECK(!boat_scene_has_content(&voyage.scene));
    CHECK(voyage.digest == boat_plugin_route_digest(&boat_fixture_voyage_outer));

    // Omitted and granted-but-absent envelopes keep the compiled scene.
    CHECK(load_source(variant("return {", "return { scene = { version = 3 },"), &voyage, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene"));
    CHECK(load_source(variant("return {", "return {"), &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(!voyage.has_scene && voyage.scene_digest == 0);
    CHECK(load(scene_manifest, variant("return {", "return {"),
              strlen(variant("return {", "return {")), NULL, &voyage, &d)
        == BOAT_PLUGIN_OK);
    CHECK(!voyage.has_scene);

    // Reject every unsupported or malformed envelope, leaving OUT untouched.
    CHECK(load(scene_manifest, variant("return {", "return { scene = {},"),
              strlen(variant("return {", "return { scene = {},")), NULL, &voyage, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.version"));
    const char *bad_version = variant("return {", "return { scene = { version = 1 },");
    CHECK(load(scene_manifest, bad_version, strlen(bad_version), NULL, &voyage, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.version"));
    const char *unknown = variant("return {", "return { scene = { version = 3, galley = {} },");
    CHECK(load(scene_manifest, unknown, strlen(unknown), NULL, &voyage, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.galley"));
    const char *not_table = variant("return {", "return { scene = 1,");
    CHECK(load(scene_manifest, not_table, strlen(not_table), NULL, &voyage, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene"));

    // Manifest grants are a canonical prefix. These are parse-only checks.
    BoatPluginManifest manifest;
    static const struct {
        const char *capabilities, *field;
    } grants[] = {
        { "[\"voyage.define\", \"objective.hud\", \"scene.define\"]", "capabilities[3]" },
        { "[\"voyage.define\", \"scene.define\", \"objective.timers\"]", "capabilities[3]" },
        { "[\"voyage.define\", \"scene.define\", \"scene.define\"]", "capabilities[3]" },
        { "[\"voyage.define\", \"scene.define\", \"objective.hud\", \"objective.timers\", "
          "\"objective.timers\"]",
            "capabilities[5]" },
        { "[\"voyage.define\", \"scene.define\", \"objective.hud\", \"objective.timers\", "
          "\"music.define\", \"music.control\", \"music.control\"]",
            "capabilities" },
        { "[\"race.define\", \"scene.define\"]", "capabilities[1]" },
        { "[\"voyage.define\", \"music.control\"]", "capabilities[2]" },
        { "[\"voyage.define\", \"music.control\", \"music.define\"]", "capabilities[2]" },
        { "[\"voyage.define\", \"music.define\", \"objective.hud\"]", "capabilities[3]" },
        { "[\"voyage.define\", \"music.define\", \"scene.define\"]", "capabilities[3]" },
        { "[\"voyage.define\", \"music.define\", \"music.define\"]", "capabilities[3]" },
        { "[\"voyage.define\", \"music.define\", \"music.control\", \"music.control\"]",
            "capabilities[4]" },
    };
    for (size_t i = 0; i < sizeof(grants) / sizeof(grants[0]); ++i) {
        char json[512];
        snprintf(json, sizeof(json),
            "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"voyage\","
            "\"entry\":\"main.lua\",\"location\":\"outer\",\"capabilities\":%s,"
            "\"state_version\":1}",
            grants[i].capabilities);
        BoatPluginStatus status
            = boat_plugin_parse_manifest(json, strlen(json), NULL, &manifest, &d);
        CHECK(status == BOAT_PLUGIN_MANIFEST);
        CHECK(!strcmp(d.field, grants[i].field));
    }
#define TEST_ASSET                                                                                 \
    "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","                                  \
    "\"format\":\"proteus.synth-bank.v1\",\"bytes\":10,"                                           \
    "\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}]"
    static const char canonical[]
        = "{\"id\":\"t\",\"name\":\"T\",\"api\":1,"
          "\"kind\":\"voyage\",\"entry\":\"main.lua\",\"location\":\"outer\","
          "\"capabilities\":[\"voyage.define\",\"scene.define\",\"objective.hud\","
          "\"objective.timers\",\"music.define\",\"music.control\"],\"state_version\":9," TEST_ASSET
          "}";
    CHECK(boat_plugin_parse_manifest(canonical, strlen(canonical), NULL, &manifest, &d)
        == BOAT_PLUGIN_OK);
    CHECK(manifest.scene && manifest.objective && manifest.timers && manifest.music_define
        && manifest.music_control && manifest.music_version == BOAT_PLUGIN_MUSIC_VERSION
        && manifest.state_version == 9 && manifest.asset_count == 1);
    // music.version = 1 is independent of state_version; music grants alone do not unlock
    // state_version > 1, and non-voyage kinds append music.define / music.control canonically.
    static const char free_music[]
        = "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
          "\"entry\":\"main.lua\",\"location\":\"outer\","
          "\"capabilities\":[\"free.define\",\"music.define\",\"music.control\"],"
          "\"state_version\":1," TEST_ASSET "}";
    CHECK(boat_plugin_parse_manifest(free_music, strlen(free_music), NULL, &manifest, &d)
        == BOAT_PLUGIN_OK);
    CHECK(!manifest.scene && !manifest.objective && manifest.music_define && manifest.music_control
        && manifest.music_version == 1 && manifest.state_version == 1 && manifest.asset_count == 1);
    static const char free_bad_state[]
        = "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
          "\"entry\":\"main.lua\",\"location\":\"outer\","
          "\"capabilities\":[\"free.define\",\"music.define\",\"music.control\"],"
          "\"state_version\":2," TEST_ASSET "}";
    CHECK(boat_plugin_parse_manifest(free_bad_state, strlen(free_bad_state), NULL, &manifest, &d)
        == BOAT_PLUGIN_MANIFEST);
    CHECK(!strcmp(d.field, "state_version"));
    static const char free_obj_music[]
        = "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
          "\"entry\":\"main.lua\",\"location\":\"outer\","
          "\"capabilities\":[\"free.define\",\"objective.hud\",\"music.define\",\"music.control\"],"
          "\"state_version\":4," TEST_ASSET "}";
    CHECK(boat_plugin_parse_manifest(free_obj_music, strlen(free_obj_music), NULL, &manifest, &d)
        == BOAT_PLUGIN_OK);
    CHECK(manifest.objective && manifest.music_define && manifest.music_control
        && manifest.music_version == 1 && manifest.state_version == 4);
    static const char archipelago_music[]
        = "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
          "\"entry\":\"main.lua\",\"location\":\"archipelago\","
          "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1}";
    CHECK(boat_plugin_parse_manifest(
              archipelago_music, strlen(archipelago_music), NULL, &manifest, &d)
        == BOAT_PLUGIN_MANIFEST);
    CHECK(!strcmp(d.field, "capabilities"));
#undef TEST_ASSET

    // Typed definition validation: planned fields are strict before L2 exposes them in Lua.
    BoatSceneDefinition scene = { .version = BOAT_SCENE_VERSION };
    BoatSceneDiagnostic sd;
    CHECK(boat_scene_validate(&scene, &sd));
    CHECK(!boat_scene_has_content(&scene));
    uint64_t empty = boat_scene_digest(&scene);
    scene.berths_present = true;
    scene.berth_count = 1;
    scene.entrance_present = true;
    scene.entrance_x = 6;
    scene.entrance_z = 168;
    scene.entrance_width = 8;
    strcpy(scene.berths[0].id, "a");
    scene.berths[0].recipe = BOAT_SCENE_BERTH_SKIFF;
    scene.berths[0].mooring = BOAT_SCENE_MOORING_PONTOON;
    scene.berths[0].x = 13;
    scene.berths[0].z = 167;
    scene.berths[0].heading = -1.5707964f;
    CHECK(boat_scene_validate(&scene, &sd));
    CHECK(boat_scene_has_content(&scene));
    CHECK(boat_scene_digest(&scene) != empty);
    CHECK(!strcmp(boat_scene_berth_recipe_name(BOAT_SCENE_BERTH_SAILBOAT_7M), "sailboat_7m"));
    BoatSceneBerthRecipe recipe;
    CHECK(boat_scene_berth_recipe_from_name("workboat", &recipe)
        && recipe == BOAT_SCENE_BERTH_WORKBOAT);
    CHECK(!boat_scene_berth_recipe_from_name("yacht", &recipe));
    CHECK(boat_scene_berth_spec(BOAT_SCENE_BERTH_SAILBOAT_7M).length == 7);

    scene.berth_count = 2;
    scene.berths[1] = scene.berths[0];
    CHECK(!boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.berths[2].id"));
    strcpy(scene.berths[1].id, "b");
    scene.berths[1].x = 30000;
    CHECK(!boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.berths[2].x"));
    scene.berths[1].x = 13;
    scene.berths[1].recipe = BOAT_SCENE_BERTH_RECIPES;
    CHECK(!boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.berths[2].recipe"));
    scene.berths[1].recipe = BOAT_SCENE_BERTH_RUNABOUT;
    scene.berth_count = BOAT_SCENE_BERTHS + 1;
    CHECK(!boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.berths"));
    scene.berth_count = 1;

    scene.modules_present = true;
    scene.module_count = 1;
    strcpy(scene.modules[0].id, "ramp");
    scene.modules[0].kind = BOAT_SCENE_MODULE_GANGWAY;
    scene.modules[0].length = 12.925f;
    scene.modules[0].width = 1.5f;
    scene.modules[0].deck_height = .74f;
    scene.modules[0].x = scene.modules[0].anchor_x = 34.1f;
    scene.modules[0].z = scene.modules[0].anchor_z = 170;
    strcpy(scene.modules[0].attaches, "missing");
    CHECK(
        !boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.modules[1].attaches"));
    CHECK(boat_scene_find_berth(&scene, "a") == &scene.berths[0]);
    strcpy(scene.modules[0].id, "a"); // IDs are unique across berths and modules.
    CHECK(!boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.modules[1].id"));
    strcpy(scene.modules[0].id, "ramp");
    scene.module_count = BOAT_SCENE_MODULES + 1;
    CHECK(!boat_scene_validate(&scene, &sd) && !strcmp(sd.field, "scene.marina.modules"));
    return 0;
}

// L2.2: the seven-berth Eriksberg package decodes, validates and carries stable IDs. Invalid
// geometry is rejected with a field path; an invalid candidate never writes the caller's
// definition.
// L3.2: the harbor-life package's authored passing craft and retained default, with semantic
// failures for route selection, craft recipe, speed/period, capacity and conflicts.
static const char *harbor_variant(const char *from, const char *to)
{
    static char text[BOAT_PLUGIN_SOURCE_MAX + 1];
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    if (boat_plugin_read("plugins/harbor-life", NULL, &files, &d) != BOAT_PLUGIN_OK
        || !boat_test_flatten_package(&files))
        return NULL;
    memcpy(text, files.source, files.source_size);
    text[files.source_size] = 0;
    char *at = strstr(text, from);
    if (!at)
        return NULL;
    size_t old = strlen(from), replacement = strlen(to);
    if (strlen(text) - old + replacement >= sizeof(text))
        return NULL;
    memmove(at + replacement, at + old, strlen(at + old) + 1);
    memcpy(at, to, replacement);
    return text;
}

static int scene_traffic(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, &files, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_test_flatten_package(&files));
    BoatPluginBundle bundle = boat_plugin_bundle(&files);
    BoatPluginVoyage voyage;
    CHECK(boat_plugin_load_voyage(&bundle, NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(voyage.scene.traffic_present && voyage.scene.traffic.actor_count == 4);
    const WaterfrontRouteActor *passing = &voyage.scene.traffic.actors[0];
    CHECK(!strcmp(passing->id, "passing") && passing->recipe == WATERFRONT_CRAFT_RUNABOUT);
    CHECK(passing->shape == WATERFRONT_ROUTE_POINTS && passing->point_count == 4);
    CHECK(passing->speed == 4 && passing->period > 24 && passing->period < 26);
    CHECK(passing->retain == 0xff);
    const WaterfrontRouteActor *ferry = &voyage.scene.traffic.actors[1];
    CHECK(!strcmp(ferry->id, "ferry") && ferry->recipe == WATERFRONT_CRAFT_ALVSNABBEN);
    CHECK(ferry->stop_count == 3 && ferry->stops[0].dwell == 35);
    CHECK(!strcmp(ferry->stops[0].id, "stenpiren") && !strcmp(ferry->stops[1].id, "lindholmspiren")
        && !strcmp(ferry->stops[2].id, "eriksberg"));
    CHECK(ferry->stops[1].dwell < 0 && ferry->stops[2].dwell < 0);
    CHECK(!strcmp(voyage.scene.traffic.actors[2].id, "river_runabout")
        && voyage.scene.traffic.actors[2].retain == 0);
    CHECK(!strcmp(voyage.scene.traffic.actors[3].id, "schooner")
        && voyage.scene.traffic.actors[3].retain == WATERFRONT_TRAFFIC_VESSELS + 3);
    CHECK(waterfront_route_has_bridge(&voyage.scene.traffic));
    CHECK(voyage.scene.gulls_present && voyage.scene.gulls.flock_count == 1);
    const WaterfrontFlock *flock = &voyage.scene.gulls.flocks[0];
    CHECK(!strcmp(flock->id, "harbor") && flock->recipe == WATERFRONT_FLOCK_GULL);
    CHECK(flock->count == 8 && flock->seed == 3 && flock->phase == 0);
    CHECK(flock->cue_count == 2 && flock->cues[0].start_tick == 240
        && flock->cues[0].kind == WATERFRONT_FLOCK_CUE_FEEDING
        && flock->cues[1].kind == WATERFRONT_FLOCK_CUE_ALARM);
    CHECK(flock->cues[1].end_tick == 1200 && flock->cues[1].amplitude == 1);
    CHECK(voyage.scene_digest == boat_scene_digest(&voyage.scene));
    WaterfrontVesselMotion start
        = waterfront_traffic_motion_routes(&voyage.scene.traffic, 0, passing->phase);
    WaterfrontVesselMotion lap = waterfront_traffic_motion_routes(
        &voyage.scene.traffic, 0, passing->phase + passing->period);
    CHECK(boat_vec3_dist(start.position, lap.position) < .01f);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location_find("outer")));
    CHECK(boat_plugin_check_location(&voyage, resources.definition, &resources.map, &d)
        == BOAT_PLUGIN_OK);

    struct {
        const char *from, *to, *field;
    } cases[] = {
        { "id = \"passing\", recipe = \"runabout\"", "id = \"passing\", recipe = \"yacht\"",
            "scene.traffic.vessels[1].recipe" },
        { "route = \"marina_pass\"", "route = \"missing_route\"",
            "scene.traffic.vessels[1].route" },
        { "speed = 4, phase = 0", "speed = 0, phase = 0", "scene.traffic.vessels[1].speed" },
        { "period = 24.8540", "period = 1", "scene.traffic.vessels[1].period" },
        { "{ id = \"stenpiren\", dwell = 35 }", "{ id = \"wrong_pier\", dwell = 35 }",
            "scene.traffic.vessels[2].stops[1]" },
        { "dwell = 35", "dwell = -1", "scene.traffic.vessels[2].stops[1].dwell" },
        { "recipe = \"gull\"", "recipe = \"seal\"", "scene.gulls.flocks[1].recipe" },
        { "count = 8", "count = 9", "scene.gulls.flocks[1].count" },
        { "kind = \"alarm\"", "kind = \"storm\"", "scene.gulls.flocks[1].cues[2].kind" },
        { "start = 900", "start = 1200", "scene.gulls.flocks[1].cues" },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const char *source = harbor_variant(cases[i].from, cases[i].to);
        CHECK(source);
        BoatPluginStatus status = load(files.manifest, source, strlen(source), NULL, &voyage, &d);
        CHECK(status == BOAT_PLUGIN_SCHEMA);
        CHECK(!strcmp(d.field, cases[i].field));
    }
    // A non-retained authored copy of the compiled river actor is a real schedule conflict.
    const char *conflict
        = harbor_variant("route = \"marina_pass\",\n        speed = 4, phase = 0, period = 24.8540",
            "route = \"river_runabout\",\n        speed = 2.2, phase = 70, period = 158.165");
    CHECK(conflict);
    CHECK(load(files.manifest, conflict, strlen(conflict), NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_check_location(&voyage, resources.definition, &resources.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]"));
    boat_world_resources_destroy(&resources);

    // Native definition rejection: capacity, zero speed for an authored craft, bad geometry,
    // an uncrossable bridge actor and a discontinuous loop.
    BoatSceneDefinition scene = { .version = BOAT_SCENE_VERSION, .traffic_present = true };
    WaterfrontRouteDiagnostic route;
    CHECK(waterfront_route_preset("marina_pass", &scene.traffic.actors[0]));
    scene.traffic.actor_count = 1;
    BoatSceneDiagnostic sd;
    CHECK(boat_scene_validate(&scene, &sd));
    scene.traffic.actors[0].speed = 0;
    CHECK(!boat_scene_validate(&scene, &sd));
    scene.traffic.actors[0].speed = 4;
    scene.traffic.actors[0].points[0].radius = -1;
    CHECK(!waterfront_route_validate(&scene.traffic, &route));
    scene.traffic.actors[0].points[0].radius = 6;
    scene.traffic.actors[0].period = 1;
    CHECK(!waterfront_route_validate(&scene.traffic, &route));
    scene.traffic.actors[0].period = 24.8540;
    scene.traffic.actor_count = WATERFRONT_ROUTE_ACTORS + 1;
    CHECK(!waterfront_route_validate(&scene.traffic, &route));
    return 0;
}

static int open_path_decode(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, &files, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_test_flatten_package(&files));
    const char *old = "route = \"marina_pass\",\n        speed = 4, phase = 0, period = 24.8540";
    const char *good = "route = \"open\", pieces = {"
                       "{kind=\"line\",x0=0,z0=-100,x1=0,z1=-110,ticks=240,dwell=120,"
                       "max_speed=20,max_acceleration=100},"
                       "{kind=\"line\",x0=0,z0=-110,x1=0,z1=-120,ticks=240,dwell=0,"
                       "max_speed=20,max_acceleration=100}}";
    const char *source = harbor_variant(old, good);
    CHECK(source);
    BoatPluginVoyage voyage;
    BoatPluginStatus status = load(files.manifest, source, strlen(source), NULL, &voyage, &d);
    if (status != BOAT_PLUGIN_OK)
        show("open path decode", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    CHECK(voyage.scene.traffic.actors[0].shape == WATERFRONT_ROUTE_OPEN_PATH);
    CHECK(voyage.scene.traffic.actors[0].open_path.count == 2);
    CHECK(voyage.scene.traffic.actors[0].period == 5);
    BoatWorldResources world;
    CHECK(boat_world_resources_init(&world, boat_location_find("outer")));
    CHECK(boat_plugin_check_location(&voyage, world.definition, &world.map, &d) == BOAT_PLUGIN_OK);
    WaterfrontVesselMotion motion = waterfront_route_motion(&voyage.scene.traffic, 0, 5);
    CHECK(fabsf(motion.position.z + 120) < .001f);
    boat_world_resources_destroy(&world);
    const char *bad = "route = \"open\", pieces = {"
                      "{kind=\"line\",x0=0,z0=0,x1=0,z1=-10,ticks=240,dwell=0,"
                      "max_speed=20,max_acceleration=100,extra=1}}";
    source = harbor_variant(old, bad);
    CHECK(source
        && load(files.manifest, source, strlen(source), NULL, &voyage, &d) == BOAT_PLUGIN_SCHEMA);
    bad = "route = \"open\", pieces = {"
          "{kind=\"line\",x0=0,z0=0,x1=0,z1=-10,ticks=240.5,dwell=0,"
          "max_speed=20,max_acceleration=100}}";
    source = harbor_variant(old, bad);
    CHECK(source
        && load(files.manifest, source, strlen(source), NULL, &voyage, &d) == BOAT_PLUGIN_SCHEMA);
    bad = "route = \"open\", pieces = {"
          "{kind=\"line\",x0=0,z0=0,x1=0,z1=-10,ticks=240,dwell=0,"
          "max_speed=20,max_acceleration=100},"
          "{kind=\"line\",x0=2,z0=-10,x1=2,z1=-20,ticks=240,dwell=0,"
          "max_speed=20,max_acceleration=100}}";
    source = harbor_variant(old, bad);
    CHECK(source
        && load(files.manifest, source, strlen(source), NULL, &voyage, &d) == BOAT_PLUGIN_SCHEMA);
    const char *loop
        = "route = \"open\", loop = true, pieces = {"
          "{kind=\"arc\",x=0,z=-110,radius=4,start_angle=0,sweep=3.141592653589793,"
          "ticks=600,dwell=0,max_speed=10,max_acceleration=20},"
          "{kind=\"arc\",x=0,z=-110,radius=4,start_angle=3.141592653589793,"
          "sweep=3.141592653589793,ticks=600,dwell=0,max_speed=10,max_acceleration=20}}";
    source = harbor_variant(old, loop);
    CHECK(source
        && load(files.manifest, source, strlen(source), NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(voyage.scene.traffic.actors[0].open_path.loop);
    CHECK(boat_world_resources_init(&world, boat_location_find("outer")));
    CHECK(boat_plugin_check_location(&voyage, world.definition, &world.map, &d) == BOAT_PLUGIN_OK);
    boat_world_resources_destroy(&world);
    return 0;
}

// M4: marina vessels and services decode from Lua, survive the staging wire and the room
// definition, and reject malformed fields with their paths.
static const char SERVICE_SOURCE[]
    = "return {\n"
      "  voyage = { shelters = {\n"
      "    { id = \"dock\", name = \"DOCK\", x = -12, z = 60, heading = 0, radius = 60 },\n"
      "    { id = \"bridge\", name = \"BRIDGE\", x = 650, z = -850, heading = 1.33, radius = 150 "
      "},\n"
      "    { id = \"east_shore\", name = \"EAST SHORE\", x = 3250, z = -2000, heading = 0.86,"
      " radius = 200 },\n"
      "    { id = \"langedrag\", name = \"LANGEDRAG\", x = 3600, z = -3370, heading = 1.57,"
      " radius = 0 } },\n"
      "    arrival = { x = 3595, z = -3370, radius = 75, max_speed = 6 },\n"
      "    exposure = { x = 4300, z = -2650, radius = 700, height = 1.6, build = 60 },\n"
      "    exposed_fraction = 0.8, weather_range = 2500 },\n"
      "  scene = { version = 3, marina = {\n"
      "    entrance = { x = 0, z = 170, width = 10 },\n"
      "    berths = { { id = \"slip\", recipe = \"runabout\", mooring = \"none\", x = 12, z = "
      "195,\n"
      "        heading = 1.5707963267948966, empty = true } },\n"
      "    modules = { { id = \"dock\", kind = \"platform\", x = 12, z = 203, heading = 0,\n"
      "        length = 6, width = 6, deck_height = .74 } },\n"
      "    vessels = { { id = \"guest\", recipe = \"runabout\",\n"
      "        appearance = { name = \"GUEST\", hull = {10, 20, 30} } } },\n"
      "    services = { { id = \"stay\", vessel = \"guest\", berth = \"slip\", route = \"visit\",\n"
      "        kind = \"visitor\", dock_piece = 3, start_tick = 120 } } },\n"
      "    traffic = { vessels = { { id = \"visit\", recipe = \"runabout\", route = \"open\", "
      "pieces = {\n"
      "      "
      "{kind=\"line\",x0=0,z0=170,x1=0,z1=185,ticks=600,dwell=0,max_speed=5,max_acceleration=5},\n"
      "      {kind=\"arc\",x=10,z=185,radius=10,start_angle=3.141592653589793,"
      "sweep=-1.5707963267948966,ticks=600,dwell=0,max_speed=5,max_acceleration=7},\n"
      "      "
      "{kind=\"line\",x0=10,z0=195,x1=12,z1=195,ticks=240,dwell=240,max_speed=5,max_acceleration=7}"
      "\n"
      "    } } } } } }\n";

static const char *service_variant(const char *from, const char *to)
{
    static char text[sizeof(SERVICE_SOURCE) + 256];
    const char *at = strstr(SERVICE_SOURCE, from);
    if (!at || sizeof(text) < sizeof(SERVICE_SOURCE) + strlen(to))
        return NULL;
    size_t head = (size_t)(at - SERVICE_SOURCE);
    memcpy(text, SERVICE_SOURCE, head);
    strcpy(text + head, to);
    strcat(text, at + strlen(from));
    return text;
}

static int marina_service_decode(void)
{
    static BoatPluginDecoded decoded, back;
    static unsigned char wire[32768];
    BoatPluginDiagnostic d;
    BoatPluginStatus status = boat_plugin_lua_voyage(SERVICE_SOURCE, strlen(SERVICE_SOURCE),
        "@main.lua", &boat_plugin_default_limits, &decoded.voyage, &d);
    if (status != BOAT_PLUGIN_OK)
        show("service decode", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    const BoatSceneDefinition *scene = &decoded.voyage.scene;
    CHECK(scene->services_present && scene->vessel_count == 1 && scene->service_count == 1);
    CHECK(scene->berths[0].empty && !strcmp(scene->vessels[0].id, "guest"));
    CHECK(scene->vessels[0].appearance.hull.b == 30 && scene->vessels[0].appearance.hull.a == 255);
    CHECK(!strcmp(scene->vessels[0].appearance.name, "GUEST"));
    CHECK(!strcmp(scene->services[0].route, "visit") && scene->services[0].kind == 1);
    CHECK(scene->services[0].dock_piece == 2 && scene->services[0].start_tick == 120);
    BoatSceneDiagnostic sd;
    if (!boat_scene_validate(scene, &sd))
        printf("scene: %s %s\n", sd.field, sd.message);
    CHECK(boat_scene_validate(scene, &sd));

    // Staging wire (PSTC) round trip keeps the scene digest.
    CHECK(boat_plugin_parse_manifest(MANIFEST, strlen(MANIFEST), NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    decoded.kind = BOAT_PLUGIN_KIND_VOYAGE;
    memcpy(decoded.manifest, MANIFEST, sizeof(MANIFEST));
    decoded.manifest_size = strlen(MANIFEST);
    memcpy(decoded.source, SERVICE_SOURCE, sizeof(SERVICE_SOURCE));
    decoded.source_size = strlen(SERVICE_SOURCE);
    size_t encoded;
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));
    CHECK(boat_scene_digest(&back.voyage.scene) == boat_scene_digest(scene));
    CHECK(back.voyage.scene.services[0].start_tick == 120 && back.voyage.scene.berths[0].empty);
    wire[0] = 'P'; // Old PSTB content is refused by version.
    wire[3] = 'B';
    CHECK(!boat_plugin_wire_decode(wire, encoded, &back, &d));

    // Room definition v6 round trip.
    static BoatRoomDefinition room, room_back;
    room = (BoatRoomDefinition) { .version = BOAT_ROOM_VERSION,
        .mode = BOAT_ROOM_MODE_FREE,
        .location = (unsigned char)boat_location_find("outer")->id,
        .has_scene = true,
        .scene = *scene };
    strcpy(room.id, "t");
    strcpy(room.name, "T");
    BoatRoomDiagnostic rd;
    if (!boat_room_definition_validate(&room, &rd))
        printf("room: %s %s\n", rd.field, rd.message);
    CHECK(boat_room_definition_validate(&room, &rd));
    static uint8_t room_bytes[BOAT_ROOM_BYTES_MAX];
    size_t room_size = boat_room_definition_encode(&room, room_bytes, sizeof(room_bytes));
    CHECK(room_size > 0);
    CHECK(boat_room_definition_decode(room_bytes, room_size, &room_back, &rd));
    CHECK(boat_scene_digest(&room_back.scene) == boat_scene_digest(scene));
    CHECK(room_back.scene.services[0].dock_piece == 2);
    CHECK(!boat_room_definition_decode(room_bytes, room_size - 1, &room_back, &rd));

    // G4a: repeats and later calls decode, and survive the staging wire and the room definition.
    const char *multi = service_variant("start_tick = 120",
        "start_tick = 120, repeat_ticks = 9000, runs = 3,\n"
        "        stops = { { berth = \"slip\", dock_piece = 4 }, { berth = \"slip\", dock_piece = "
        "2 } }");
    CHECK(multi);
    static BoatPluginDecoded repeated, repeated_back;
    CHECK(boat_plugin_lua_voyage(
              multi, strlen(multi), "@main.lua", &boat_plugin_default_limits, &repeated.voyage, &d)
        == BOAT_PLUGIN_OK);
    const BoatSceneService *sv = &repeated.voyage.scene.services[0];
    CHECK(sv->repeat_ticks == 9000 && sv->runs == 3 && sv->later_count == 2);
    CHECK(sv->later[0].dock_piece == 3 && sv->later[1].dock_piece == 1
        && !strcmp(sv->later[1].berth, "slip"));
    CHECK(boat_scene_digest(&repeated.voyage.scene) != boat_scene_digest(scene));
    repeated.kind = BOAT_PLUGIN_KIND_VOYAGE;
    repeated.parsed = decoded.parsed;
    memcpy(repeated.manifest, MANIFEST, sizeof(MANIFEST));
    repeated.manifest_size = strlen(MANIFEST);
    memcpy(repeated.source, multi, strlen(multi) + 1);
    repeated.source_size = strlen(multi);
    CHECK(boat_plugin_wire_encode(&repeated, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &repeated_back, &d));
    CHECK(boat_scene_digest(&repeated_back.voyage.scene)
        == boat_scene_digest(&repeated.voyage.scene));
    static const struct {
        const char *to, *field;
    } later[] = { { "start_tick = 120, stops = { { berth = \"slip\" } }", "stops[1]" },
        { "start_tick = 120, stops = { { berth = \"slip\", dock_piece = 5 } }", "dock_piece" },
        { "start_tick = 120, stops = { { berth = \"slip\", dock_piece = 4, x = 1 } }", "stops[1]" },
        { "start_tick = 120, stops = { {}, {}, {}, {} }", "stops" },
        { "start_tick = 120, runs = 3", "repeat_ticks" },
        { "start_tick = 120, repeat_ticks = 9, runs = 1", "runs" } };
    for (unsigned i = 0; i < sizeof(later) / sizeof(later[0]); ++i) {
        const char *source = service_variant("start_tick = 120", later[i].to);
        CHECK(source);
        static BoatPluginVoyageData voyage;
        status = boat_plugin_lua_voyage(
            source, strlen(source), "@main.lua", &boat_plugin_default_limits, &voyage, &d);
        if (status != BOAT_PLUGIN_SCHEMA || !strstr(d.field, later[i].field))
            printf(
                "later %u: %s [%s] %s\n", i, boat_plugin_status_name(status), d.field, d.message);
        CHECK(status == BOAT_PLUGIN_SCHEMA && strstr(d.field, later[i].field));
    }

    // Malformed fields name their path.
    static const struct {
        const char *from, *to, *field;
    } bad[] = { { "kind = \"visitor\"", "kind = \"guest\"", "kind" },
        { "dock_piece = 3", "dock_piece = 9", "dock_piece" },
        { "dock_piece = 3", "dock_piece = 2.5", "dock_piece" },
        { "start_tick = 120", "start_tick = -1", "start_tick" },
        { "start_tick = 120", "start_tick = 120, extra = 1", "services[1]" },
        { "heading = 1.5707963267948966, empty = true", "heading = 1.5707963267948966, empty = 1",
            "empty" },
        { "recipe = \"runabout\",\n        appearance", "recipe = \"barge\",\n        appearance",
            "vessels[1].recipe" },
        { "vessel = \"guest\"", "vessel = 4", "vessel" } };
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        const char *source = service_variant(bad[i].from, bad[i].to);
        CHECK(source);
        static BoatPluginVoyageData voyage;
        status = boat_plugin_lua_voyage(
            source, strlen(source), "@main.lua", &boat_plugin_default_limits, &voyage, &d);
        if (status != BOAT_PLUGIN_SCHEMA || !strstr(d.field, bad[i].field))
            printf("case %u: %s [%s] %s\n", i, boat_plugin_status_name(status), d.field, d.message);
        CHECK(status == BOAT_PLUGIN_SCHEMA && strstr(d.field, bad[i].field));
    }
    // A resident takes no dock_piece.
    const char *resident = service_variant("kind = \"visitor\"", "kind = \"resident\"");
    static BoatPluginVoyageData voyage;
    CHECK(resident
        && boat_plugin_lua_voyage(
               resident, strlen(resident), "@main.lua", &boat_plugin_default_limits, &voyage, &d)
            == BOAT_PLUGIN_SCHEMA);
    return 0;
}

// M4: the location survey accepts a docking service and refuses overlapping services, with the
// vessel's own hull and berth the only exemptions.
static int marina_service_survey(void)
{
    static BoatPluginVoyageData voyage;
    BoatPluginDiagnostic d;
    BoatWorldResources world;
    CHECK(boat_world_resources_init(&world, boat_location_find("outer")));
    static BoatPluginVoyage staged;
    BoatPluginStatus status = boat_plugin_lua_voyage(SERVICE_SOURCE, strlen(SERVICE_SOURCE),
        "@main.lua", &boat_plugin_default_limits, &voyage, &d);
    CHECK(status == BOAT_PLUGIN_OK);
    static BoatPluginFiles files;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, &files, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_test_flatten_package(&files));
    status = load(files.manifest, SERVICE_SOURCE, strlen(SERVICE_SOURCE), NULL, &staged, &d);
    if (status != BOAT_PLUGIN_OK)
        show("service load", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    status = boat_plugin_check_location(&staged, world.definition, &world.map, &d);
    if (status != BOAT_PLUGIN_OK)
        show("service survey", &d);
    CHECK(status == BOAT_PLUGIN_OK);

    // A second visitor docks at a second slot along the same path shifted +10 m in x.
    BoatSceneDefinition scene = staged.scene;
    scene.berths[1] = scene.berths[0];
    strcpy(scene.berths[1].id, "slip2");
    scene.berths[1].x = 22;
    scene.berth_count = 2;
    scene.vessels[1] = scene.vessels[0];
    strcpy(scene.vessels[1].id, "guest2");
    scene.vessel_count = 2;
    scene.traffic.actors[1] = scene.traffic.actors[0];
    strcpy(scene.traffic.actors[1].id, "visit2");
    scene.traffic.actor_count = 2;
    BoatRoutePath *shifted = &scene.traffic.actors[1].open_path;
    for (unsigned i = 0; i < shifted->count; ++i) {
        if (shifted->pieces[i].kind == BOAT_ROUTE_PATH_LINE) {
            shifted->pieces[i].shape.line.start_x += 10;
            shifted->pieces[i].shape.line.end_x += 10;
        } else
            shifted->pieces[i].shape.arc.centre_x += 10;
    }
    scene.services[1] = scene.services[0];
    strcpy(scene.services[1].id, "stay2");
    strcpy(scene.services[1].vessel, "guest2");
    strcpy(scene.services[1].berth, "slip2");
    strcpy(scene.services[1].route, "visit2");
    scene.service_count = 2;
    BoatSceneDiagnostic sd;
    CHECK(boat_scene_validate(&scene, &sd));
    staged.scene = scene;
    // Staggered by the full path (2,280 ticks) plus margin: legal. Overlapping windows: refused.
    scene.services[1].start_tick = 120 + 2280 + 240;
    staged.scene = scene;
    status = boat_plugin_check_location(&staged, world.definition, &world.map, &d);
    if (status != BOAT_PLUGIN_OK)
        show("staggered services", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    scene.services[1].start_tick = 120 + 100;
    staged.scene = scene;
    status = boat_plugin_check_location(&staged, world.definition, &world.map, &d);
    CHECK(status == BOAT_PLUGIN_SCHEMA && strstr(d.field, "traffic.vessels[2]"));
    scene.services[1].start_tick = 120 + 2280 + 240;
    // An unrelated path through the first vessel's berth is not exempt: a static hull berth there
    // is an obstacle, an empty one is open water.
    // The docked-at pier is exempt only while docking: a second pier on the approach is not.
    BoatSceneDefinition docked = scene;
    docked.modules[0].z = 202.4f;
    staged.scene = docked;
    status = boat_plugin_check_location(&staged, world.definition, &world.map, &d);
    if (status != BOAT_PLUGIN_OK)
        show("close pier", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    docked.modules[1] = docked.modules[0];
    strcpy(docked.modules[1].id, "blocker");
    docked.modules[1].x = 0;
    docked.modules[1].z = 178;
    docked.module_count = 2;
    staged.scene = docked;
    status = boat_plugin_check_location(&staged, world.definition, &world.map, &d);
    CHECK(status == BOAT_PLUGIN_SCHEMA && strstr(d.message, "modules[2]"));
    scene.berths[1].empty = false;
    strcpy(scene.berths[1].appearance.name, "FIXED");
    scene.vessel_count = 1;
    scene.service_count = 1;
    scene.berths[1].x = 0;
    scene.berths[1].z = 178; // On the first path's approach line.
    staged.scene = scene;
    status = boat_plugin_check_location(&staged, world.definition, &world.map, &d);
    CHECK(status == BOAT_PLUGIN_SCHEMA);
    boat_world_resources_destroy(&world);
    return 0;
}

// M3: the internal open leg owns no staging-wire bytes, so the wire rejects it when encoding an
// actor and when decoding a corrupted shape byte.
static int open_leg_wire(void)
{
    static BoatPluginFiles files;
    static BoatPluginDecoded decoded, back;
    static unsigned char wire[32768];
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, &files, &d) == BOAT_PLUGIN_OK);
    decoded.kind = BOAT_PLUGIN_KIND_VOYAGE;
    memcpy(decoded.manifest, files.manifest, files.manifest_size);
    decoded.manifest_size = files.manifest_size;
    memcpy(decoded.source, files.source, files.source_size);
    decoded.source_size = files.source_size;
    CHECK(boat_plugin_lua_voyage(files.source, files.source_size, "@main.lua",
              &boat_plugin_default_limits, &decoded.voyage, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_parse_manifest(files.manifest, files.manifest_size, NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    CHECK(decoded.voyage.has_scene && decoded.voyage.scene.traffic_present
        && decoded.voyage.scene.traffic.actor_count > 0);
    size_t encoded;
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));

    WaterfrontRouteActor *actor = &decoded.voyage.scene.traffic.actors[0];
    WaterfrontRouteActor saved = *actor;
    actor->shape = WATERFRONT_ROUTE_OPEN_LEG;
    CHECK(!boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    actor->shape = WATERFRONT_ROUTE_OPEN_PATH;
    actor->open_path = (BoatRoutePath) { .count = 2, .loop = true };
    actor->open_path.pieces[0].shape.line = (BoatRouteLeg) { .start_x = 2,
        .start_z = 3,
        .end_x = 4,
        .end_z = 5,
        .duration_ticks = 240,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 20,
        .max_acceleration = 30 };
    actor->open_path.pieces[0].dwell_ticks = 17;
    actor->open_path.pieces[1].kind = BOAT_ROUTE_PATH_ARC;
    actor->open_path.pieces[1].shape.arc = (BoatRouteArc) { .centre_x = 7,
        .centre_z = 8,
        .radius = 9,
        .start_angle = 1,
        .sweep = -1,
        .duration_ticks = 360,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 11,
        .max_acceleration = 12 };
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));
    const BoatRoutePath *roundtrip = &back.voyage.scene.traffic.actors[0].open_path;
    CHECK(roundtrip->count == 2 && roundtrip->loop
        && roundtrip->pieces[0].kind == BOAT_ROUTE_PATH_LINE);
    CHECK(roundtrip->pieces[0].dwell_ticks == 17
        && roundtrip->pieces[0].shape.line.duration_ticks == 240
        && roundtrip->pieces[0].shape.line.start_x == 2
        && roundtrip->pieces[0].shape.line.end_z == 5);
    CHECK(roundtrip->pieces[1].kind == BOAT_ROUTE_PATH_ARC
        && roundtrip->pieces[1].shape.arc.duration_ticks == 360
        && roundtrip->pieces[1].shape.arc.centre_x == 7
        && roundtrip->pieces[1].shape.arc.sweep == -1);
    actor->open_path.count = 0;
    CHECK(!boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    *actor = saved;

    // A unique ID keeps the probe out of the embedded Lua source, so the shape byte is the next
    // byte after the actor's ID on the wire.
    snprintf(actor->id, sizeof(actor->id), "open_leg_probe");
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    *actor = saved;
    size_t at = 0;
    const size_t id_size = strlen("open_leg_probe");
    while (at + id_size < encoded && memcmp(wire + at, "open_leg_probe", id_size))
        ++at;
    CHECK(at + id_size < encoded);
    CHECK(wire[at + id_size] == saved.shape);
    wire[at + id_size] = WATERFRONT_ROUTE_OPEN_LEG;
    CHECK(!boat_plugin_wire_decode(wire, encoded, &back, &d));
    return 0;
}

// M3 prerequisite: free packages with a marina or traffic scene run the same structural map,
// berth, module and traffic checks as voyages, but keep the voyage-only shelter rules.
// The free_scene_location cases share one fixture: the harbor-life package, its voyage, a free
// copy of that package and the outer map. Each case runs in its own process, so each builds it.
static int free_location_open(BoatPluginFiles *files, BoatPluginVoyage *voyage,
    BoatPluginFree *free_package, BoatWorldResources *world, const BoatWorldDefinition **outer)
{
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, files, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_test_flatten_package(files));
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    CHECK(boat_plugin_load_voyage(&bundle, NULL, voyage, &d) == BOAT_PLUGIN_OK);
    *outer = boat_location_find("outer");
    CHECK(boat_world_resources_init(world, *outer));
    *free_package = (BoatPluginFree) {
        .manifest = voyage->manifest, .has_scene = true, .scene = voyage->scene
    };
    strcpy(free_package->manifest.kind, "free");
    return 0;
}

// An open two-piece path on open water that crosses no compiled traffic.
static WaterfrontRouteDefinition internal_open_path(void)
{
    WaterfrontRouteDefinition internal_path = { .actor_count = 1 };
    WaterfrontRouteActor *path = &internal_path.actors[0];
    strcpy(path->id, "internal_open_path");
    path->shape = WATERFRONT_ROUTE_OPEN_PATH;
    path->recipe = WATERFRONT_CRAFT_RUNABOUT;
    path->retain = 0xff;
    path->period = 5;
    path->open_path.count = 2;
    BoatRouteLeg line = { .start_x = 0,
        .start_z = -100,
        .end_x = 0,
        .end_z = -110,
        .duration_ticks = 240,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 20,
        .max_acceleration = 100 };
    path->open_path.pieces[0].shape.line = line;
    path->open_path.pieces[0].dwell_ticks = 120;
    line.start_z = -110;
    line.end_z = -120;
    path->open_path.pieces[1].shape.line = line;
    return internal_path;
}

// BASE's path turned into a two-arc loop.
static WaterfrontRouteDefinition loop_open_path(const WaterfrontRouteDefinition *base)
{
    WaterfrontRouteDefinition loop_path = *base;
    WaterfrontRouteActor *loop_actor = &loop_path.actors[0];
    loop_actor->period = 10;
    loop_actor->open_path = (BoatRoutePath) { .count = 2, .loop = true };
    BoatRouteArc loop_arc = { .centre_x = 0,
        .centre_z = -110,
        .radius = 4,
        .start_angle = 0,
        .sweep = BOAT_TWO_PI * .5,
        .duration_ticks = 600,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 5,
        .max_acceleration = 10 };
    loop_actor->open_path.pieces[0].kind = BOAT_ROUTE_PATH_ARC;
    loop_actor->open_path.pieces[0].shape.arc = loop_arc;
    loop_arc.start_angle = BOAT_TWO_PI * .5;
    loop_actor->open_path.pieces[1].kind = BOAT_ROUTE_PATH_ARC;
    loop_actor->open_path.pieces[1].shape.arc = loop_arc;
    return loop_path;
}

// Valid scenes, and the internal-only open shapes against the static survey.
static int free_scene_location(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    BoatPluginVoyage voyage;
    BoatPluginFree free;
    BoatWorldResources world;
    const BoatWorldDefinition *outer;
    CHECK(free_location_open(&files, &voyage, &free, &world, &outer) == 0);

    // The valid authored scene passes unchanged for both a voyage and a free package.
    CHECK(boat_plugin_check_location(&voyage, outer, &world.map, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_free_check_location(&free, outer, &world.map, &d) == BOAT_PLUGIN_OK);

    // The internal-only open shapes are valid core schedules, but a package location has no
    // complete moving-traffic proof or package authoring for them. An open path first passes the
    // bounded static water/structure survey and then takes the unsupported-shape diagnostic; an
    // open leg goes straight to that diagnostic. Both voyage and free checks share the messages.
    WaterfrontRouteDefinition internal = { .actor_count = 1 };
    WaterfrontRouteActor *leg = &internal.actors[0];
    strcpy(leg->id, "internal_open_leg");
    leg->shape = WATERFRONT_ROUTE_OPEN_LEG;
    leg->recipe = WATERFRONT_CRAFT_RUNABOUT;
    leg->retain = 0xff;
    leg->period = 10;
    leg->phase = 0;
    leg->open_leg = (BoatRouteLeg) { .start_x = 0,
        .start_z = 0,
        .end_x = 30,
        .end_z = 40,
        .duration_ticks = 1200,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 10,
        .max_acceleration = 10 };
    WaterfrontRouteDiagnostic route;
    CHECK(waterfront_route_validate(&internal, &route));
    BoatPluginFree internal_free = free;
    internal_free.scene.traffic = internal;
    BoatPluginVoyage internal_voyage = voyage;
    internal_voyage.scene.traffic = internal;
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    show("free internal open leg", &d);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "internal"));
    CHECK(
        boat_plugin_check_location(&internal_voyage, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "internal"));

    WaterfrontRouteDefinition internal_path = internal_open_path();
    CHECK(waterfront_route_validate(&internal_path, &route));
    internal_free.scene.traffic = internal_path;
    internal_voyage.scene.traffic = internal_path;
    // A surveyed path that avoids traffic can be installed in free and voyage packages.
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_check_location(&internal_voyage, outer, &world.map, &d) == BOAT_PLUGIN_OK);

    WaterfrontRouteDefinition loop_path = loop_open_path(&internal_path);
    internal_free.scene.traffic = loop_path;
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d) == BOAT_PLUGIN_OK);
    boat_world_resources_destroy(&world);
    return 0;
}

// FREE with two crossing timetables over one corridor: a looping visitor and a four-point
// service. The caller's timetable and phase variations start from this state.
static int crossing_package(const BoatPluginFree *free_package, BoatPluginFree *out)
{
    WaterfrontRouteDiagnostic route;
    WaterfrontRouteDefinition internal_path = internal_open_path();
    CHECK(waterfront_route_validate(&internal_path, &route));
    BoatPluginFree internal_free = *free_package;
    internal_free.scene.traffic = loop_open_path(&internal_path);

    // Same intersecting corridors, different timetables: the native POINTS repeat
    // is exact at 120 Hz, unlike the legacy angular/distance-wrap evaluators.
    BoatPluginFree *crossing = out;
    *crossing = internal_free;
    crossing->scene.traffic.actor_count = 2;
    WaterfrontRouteActor *visitor = &crossing->scene.traffic.actors[0];
    visitor->period = 20;
    for (unsigned i = 0; i < 2; ++i) {
        visitor->open_path.pieces[i].shape.arc.centre_x = -50;
        visitor->open_path.pieces[i].shape.arc.centre_z = -150;
        visitor->open_path.pieces[i].shape.arc.radius = 12;
        visitor->open_path.pieces[i].shape.arc.max_speed = 10;
        visitor->open_path.pieces[i].shape.arc.duration_ticks = 1200;
    }
    WaterfrontRouteActor *service = &crossing->scene.traffic.actors[1];
    *service = (WaterfrontRouteActor) { .shape = WATERFRONT_ROUTE_POINTS,
        .recipe = WATERFRONT_CRAFT_RUNABOUT,
        .retain = 0xff,
        .period = 20,
        .point_count = 4,
        .points = { { 40, -160, 3 }, { 40, -140, 3 }, { 60, -140, 3 }, { 60, -160, 3 } } };
    strcpy(service->id, "crossing_service");
    CHECK(waterfront_route_validate(&crossing->scene.traffic, &route));
    service->phase = 10;
    return 0;
}

// Loop timetables that must repeat exactly: equivalent phases pass, others are named.
static int free_location_crossings(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    BoatPluginVoyage voyage;
    BoatPluginFree free;
    BoatWorldResources world;
    const BoatWorldDefinition *outer;
    CHECK(free_location_open(&files, &voyage, &free, &world, &outer) == 0);
    BoatPluginFree crossing;
    CHECK(crossing_package(&free, &crossing) == 0);
    WaterfrontRouteActor *visitor = &crossing.scene.traffic.actors[0];
    WaterfrontRouteActor *service = &crossing.scene.traffic.actors[1];
    CHECK(boat_plugin_free_check_location(&crossing, outer, &world.map, &d) == BOAT_PLUGIN_OK);
    // Equivalent phases put the legacy period wrap on the opposite side of
    // the origin while the authored loop also closes at the final sample.
    service->phase = 30;
    CHECK(boat_plugin_free_check_location(&crossing, outer, &world.map, &d) == BOAT_PLUGIN_OK);
    service->phase = 3;
    CHECK(boat_plugin_free_check_location(&crossing, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "loop timetable"));
    service->phase = 10;
    visitor->period = nextafter(20, INFINITY);
    CHECK(boat_plugin_free_check_location(&crossing, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "unsupported exact-tick"));
    visitor->period = 20;
    service->period = 20.001;
    CHECK(boat_plugin_free_check_location(&crossing, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "unsupported exact-tick"));
    boat_world_resources_destroy(&world);
    return 0;
}

// The traffic work budget, speed bounds and the legacy angular wrap.
static int free_location_speed_bounds(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    BoatPluginVoyage voyage;
    BoatPluginFree free;
    BoatWorldResources world;
    const BoatWorldDefinition *outer;
    CHECK(free_location_open(&files, &voyage, &free, &world, &outer) == 0);
    BoatPluginFree crossing;
    CHECK(crossing_package(&free, &crossing) == 0);
    WaterfrontRouteDiagnostic route;
    WaterfrontRouteActor *service = &crossing.scene.traffic.actors[1];
    service->period = 20 + BOAT_TICK_SECONDS;
    CHECK(boat_plugin_free_check_location(&crossing, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "work budget"));
    service->period = 20;
    // Structural timetable validity alone does not imply bounded motion: the
    // legacy stopped evaluator jumps when acceleration/deceleration ramps overlap.
    BoatPluginFree jumping = crossing;
    WaterfrontRouteActor *jump = &jumping.scene.traffic.actors[1];
    jump->stop_count = 1;
    strcpy(jump->stops[0].id, "short_leg");
    jump->stops[0].segment = 0;
    jump->stops[0].dwell = -1;
    jump->speed = 40;
    jump->accel = 120;
    jump->period = 240;
    CHECK(waterfront_route_validate(&jumping.scene.traffic, &route));
    CHECK(!waterfront_route_stop_ramps_separate(jump));
    CHECK(boat_plugin_free_check_location(&jumping, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "cannot bound traffic vessel crossing_service speed"));
    // The retained upstream ferries' existing schedules remain proof-eligible.
    const WaterfrontRouteDefinition *retained = waterfront_route_defaults();
    for (unsigned i = 4; i <= 6; ++i)
        CHECK(waterfront_route_stop_ramps_separate(&retained->actors[i]));

    BoatPluginFree angular_wrap = crossing;
    WaterfrontRouteActor *ellipse = &angular_wrap.scene.traffic.actors[1];
    ellipse->shape = WATERFRONT_ROUTE_ELLIPSE;
    ellipse->origin_x = 50;
    ellipse->origin_z = -150;
    ellipse->long_radius = ellipse->short_radius = 10;
    CHECK(waterfront_route_validate(&angular_wrap.scene.traffic, &route));
    CHECK(boat_plugin_free_check_location(&angular_wrap, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "unsupported exact-tick"));

    boat_world_resources_destroy(&world);
    return 0;
}

// A finite crossing: the moving segment and the terminal pose against the service corridor.
static int free_location_finite_crossing(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    BoatPluginVoyage voyage;
    BoatPluginFree free;
    BoatWorldResources world;
    const BoatWorldDefinition *outer;
    CHECK(free_location_open(&files, &voyage, &free, &world, &outer) == 0);
    BoatPluginFree crossing;
    CHECK(crossing_package(&free, &crossing) == 0);
    WaterfrontRouteDiagnostic route;
    BoatPluginFree finite_crossing = crossing;
    WaterfrontRouteActor *finite_service = &finite_crossing.scene.traffic.actors[1];
    for (unsigned i = 0; i < 4; ++i) {
        finite_service->points[i].x = 50 + (finite_service->points[i].x - 50) * 1.2f;
        finite_service->points[i].z = -150 + (finite_service->points[i].z + 150) * 1.2f;
    }
    WaterfrontRouteActor *finite = &finite_crossing.scene.traffic.actors[0];
    finite->period = 10;
    finite->open_path = (BoatRoutePath) { .count = 2 };
    for (unsigned i = 0; i < 2; ++i)
        finite->open_path.pieces[i].shape.line = (BoatRouteLeg) { .start_x = -75 + 25 * (double)i,
            .start_z = -150,
            .end_x = -50 + 25 * (double)i,
            .end_z = -150,
            .duration_ticks = 600,
            .tick_seconds = BOAT_TICK_SECONDS,
            .max_speed = 10,
            .max_acceleration = 10 };
    CHECK(waterfront_route_validate(&finite_crossing.scene.traffic, &route));
    finite_crossing.scene.traffic.actors[1].phase = 0;
    CHECK(
        boat_plugin_free_check_location(&finite_crossing, outer, &world.map, &d) == BOAT_PLUGIN_OK);
    finite_crossing.scene.traffic.actors[1].phase = 10;
    CHECK(boat_plugin_free_check_location(&finite_crossing, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "open path crosses"));
    // The moving segment is safe, but an arrival on the service corridor must
    // still reject when that service reaches the stationary terminal pose.
    finite_crossing.scene.traffic.actors[1].phase = 0;
    finite->open_path.pieces[1].shape.line.end_x = -38;
    CHECK(boat_plugin_free_check_location(&finite_crossing, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "terminal pose"));
    boat_world_resources_destroy(&world);
    return 0;
}

// Berth and contact envelopes, traffic conflicts, land and the sample budget.
static int free_location_contacts(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    BoatPluginVoyage voyage;
    BoatPluginFree free;
    BoatWorldResources world;
    const BoatWorldDefinition *outer;
    CHECK(free_location_open(&files, &voyage, &free, &world, &outer) == 0);
    WaterfrontRouteDiagnostic route;
    BoatPluginFree internal_free = free;
    BoatPluginVoyage internal_voyage = voyage;
    WaterfrontRouteDefinition internal_path = internal_open_path();
    CHECK(waterfront_route_validate(&internal_path, &route));

    WaterfrontRouteDefinition berth_path = internal_path;
    berth_path.actors[0].open_path.pieces[0].shape.line = (BoatRouteLeg) { .start_x = 13,
        .start_z = 130,
        .end_x = 13,
        .end_z = 140,
        .duration_ticks = 240,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 20,
        .max_acceleration = 100 };
    berth_path.actors[0].open_path.pieces[1].shape.line = (BoatRouteLeg) { .start_x = 13,
        .start_z = 140,
        .end_x = 13,
        .end_z = 150,
        .duration_ticks = 240,
        .tick_seconds = BOAT_TICK_SECONDS,
        .max_speed = 20,
        .max_acceleration = 100 };
    internal_free.scene.traffic = berth_path;
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "berths[") || strstr(d.message, "modules["));

    // Omitted berth/module lists retain compiled contacts; they must not vanish from the survey.
    BoatPluginFree defaults = internal_free;
    defaults.scene.berths_present = false;
    defaults.scene.berth_count = 0;
    defaults.scene.modules_present = false;
    defaults.scene.module_count = 0;
    defaults.scene.entrance_present = false;
    defaults.scene.traffic = internal_path;
    defaults.scene.traffic.actors[0].open_path.pieces[0].shape.line
        = (BoatRouteLeg) { .start_x = 13,
              .start_z = 150,
              .end_x = 13,
              .end_z = 160,
              .duration_ticks = 240,
              .tick_seconds = BOAT_TICK_SECONDS,
              .max_speed = 20,
              .max_acceleration = 100 };
    defaults.scene.traffic.actors[0].open_path.pieces[1].shape.line
        = (BoatRouteLeg) { .start_x = 13,
              .start_z = 160,
              .end_x = 13,
              .end_z = 170,
              .duration_ticks = 240,
              .tick_seconds = BOAT_TICK_SECONDS,
              .max_speed = 20,
              .max_acceleration = 100 };
    CHECK(boat_plugin_free_check_location(&defaults, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "contact envelope"));

    // Open water alone is insufficient: this path ends inside the compiled runabout's circuit.
    WaterfrontRouteDefinition conflict_path = internal_path;
    conflict_path.actors[0].open_path.pieces[0].shape.line.start_z = 0;
    conflict_path.actors[0].open_path.pieces[0].shape.line.end_z = -10;
    conflict_path.actors[0].open_path.pieces[1].shape.line.start_z = -10;
    conflict_path.actors[0].open_path.pieces[1].shape.line.end_z = -20;
    internal_free.scene.traffic = conflict_path;
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "traffic vessel"));

    // A path clearly ashore fails the static survey itself, before the unsupported-shape
    // diagnostic. The same indexed actor path names the fault for both package kinds.
    WaterfrontRouteDefinition ashore = internal_path;
    WaterfrontRouteActor *ashore_path = &ashore.actors[0];
    ashore_path->open_path.pieces[0].shape.line.start_x = 500;
    ashore_path->open_path.pieces[0].shape.line.start_z = 500;
    ashore_path->open_path.pieces[0].shape.line.end_x = 500;
    ashore_path->open_path.pieces[0].shape.line.end_z = 510;
    ashore_path->open_path.pieces[1].shape.line.start_x = 500;
    ashore_path->open_path.pieces[1].shape.line.start_z = 510;
    ashore_path->open_path.pieces[1].shape.line.end_x = 500;
    ashore_path->open_path.pieces[1].shape.line.end_z = 520;
    CHECK(waterfront_route_validate(&ashore, &route));
    internal_free.scene.traffic = ashore;
    internal_voyage.scene.traffic = ashore;
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    show("free internal open path ashore", &d);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "open water")
        && !strstr(d.message, "internal"));
    CHECK(
        boat_plugin_check_location(&internal_voyage, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "open water")
        && !strstr(d.message, "internal"));

    // Exceeding the 1800-sample budget fails before any map query (the geography stays safe).
    WaterfrontRouteDefinition budget = internal_path;
    WaterfrontRouteActor *budget_path = &budget.actors[0];
    budget_path->open_path.pieces[0].shape.line.duration_ticks = 10801;
    budget_path->open_path.pieces[0].dwell_ticks = 0;
    budget_path->open_path.pieces[1].shape.line.duration_ticks = 10801;
    budget_path->period = 21602 * BOAT_TICK_SECONDS;
    CHECK(waterfront_route_validate(&budget, &route));
    internal_free.scene.traffic = budget;
    internal_voyage.scene.traffic = budget;
    CHECK(boat_plugin_free_check_location(&internal_free, outer, &world.map, &d)
        == BOAT_PLUGIN_SCHEMA);
    show("free internal open path budget", &d);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "three-minute")
        && !strstr(d.message, "internal"));
    CHECK(
        boat_plugin_check_location(&internal_voyage, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]") && strstr(d.message, "three-minute")
        && !strstr(d.message, "internal"));
    boat_world_resources_destroy(&world);
    return 0;
}

// Free scenes on the basin or without a map, bad berths and traffic conflicts.
static int free_location_diagnostics(void)
{
    // Scene structs are ~100 KB each; keep them off the 1 MB Windows stack.
    static BoatPluginFiles files;
    static BoatPluginVoyage voyage, traffic;
    static BoatPluginFree free, plain, basin_free, bad, bad_traffic;
    BoatPluginDiagnostic d;
    BoatWorldResources world;
    const BoatWorldDefinition *outer;
    CHECK(free_location_open(&files, &voyage, &free, &world, &outer) == 0);

    // A free scene without marina or traffic keeps the old path, even on the unmapped basin.
    const BoatWorldDefinition *basin = boat_location_find("basin");
    plain = free;
    plain.scene = (BoatSceneDefinition) { .version = BOAT_SCENE_VERSION };
    strcpy(plain.manifest.location, "basin");
    CHECK(boat_plugin_free_check_location(&plain, basin, NULL, &d) == BOAT_PLUGIN_OK);

    // Marina content on the unmapped basin is rejected just like a voyage scene.
    basin_free = free;
    strcpy(basin_free.manifest.location, "basin");
    CHECK(boat_plugin_free_check_location(&basin_free, basin, NULL, &d) == BOAT_PLUGIN_MANIFEST);
    show("free scene on basin", &d);
    CHECK(!strcmp(d.field, "location") && strstr(d.message, "mapped"));

    // A mapped scene needs its compiled map and names the owning entry.
    CHECK(boat_plugin_free_check_location(&free, outer, NULL, &d) == BOAT_PLUGIN_MANIFEST);
    show("free scene without map", &d);
    CHECK(!strcmp(d.file, free.manifest.entry) && !strcmp(d.field, "location")
        && strstr(d.message, "map"));

    // Invalid free berth placement on land uses the voyage structural diagnostic.
    bad = free;
    bad.scene.berths[0].x = 500;
    bad.scene.berths[0].z = 500;
    CHECK(boat_plugin_free_check_location(&bad, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    show("free berth ashore", &d);
    CHECK(!strcmp(d.field, "scene.marina.berths[1]") && strstr(d.message, "open water"));
    BoatSceneBerth saved = voyage.scene.berths[0];
    voyage.scene.berths[0] = bad.scene.berths[0];
    CHECK(boat_plugin_check_location(&voyage, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.marina.berths[1]") && strstr(d.message, "open water"));
    voyage.scene.berths[0] = saved;

    // Invalid free traffic is caught by the same retained-timetable conflict check.
    const char *conflict
        = harbor_variant("route = \"marina_pass\",\n        speed = 4, phase = 0, period = 24.8540",
            "route = \"river_runabout\",\n        speed = 2.2, phase = 70, period = 158.165");
    CHECK(conflict);
    CHECK(load(files.manifest, conflict, strlen(conflict), NULL, &traffic, &d) == BOAT_PLUGIN_OK);
    bad_traffic = free;
    bad_traffic.scene = traffic.scene;
    CHECK(
        boat_plugin_free_check_location(&bad_traffic, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    show("free traffic conflict", &d);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]"));
    CHECK(boat_plugin_check_location(&traffic, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.traffic.vessels[1]"));
    boat_world_resources_destroy(&world);
    return 0;
}

static int scene_appearance(void)
{
    static BoatPluginFiles files;
    static char source[BOAT_PLUGIN_SOURCE_MAX + 1];
    static BoatPluginDecoded decoded, back;
    static BoatPluginRevision revision;
    static unsigned char wire[32768];
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, &files, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_test_flatten_package(&files));
    const char *valid = "{ length = 5.2, beam = 2, hull = { 0, 128, 255 }, deck = { 1, 2, 3 }, "
                        "trim = { 9, 8, 7 }, name = \"SEA-1\" }";
    int size = snprintf(source, sizeof(source),
        "local d = (function()\n%.*s\nend)()\nd.scene.marina.berths[2].appearance = %s\nreturn d\n",
        (int)files.source_size, files.source, valid);
    CHECK(size > 0 && (size_t)size < sizeof(source));
    BoatPluginBundle bundle = boat_plugin_bundle(&files);
    bundle.source = source;
    bundle.source_size = (size_t)size;
    BoatPluginVoyage voyage;
    CHECK(boat_plugin_load_voyage(&bundle, NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    BoatModelSpec spec = boat_scene_berth_resolve(&voyage.scene.berths[1]);
    CHECK(spec.length == 5.2f && spec.beam == 2 && spec.hull.a == 255 && spec.hull.b == 255);
    CHECK(!strcmp(spec.name, "SEA-1"));
    CHECK(voyage.scene_digest != 0);
    decoded.kind = BOAT_PLUGIN_KIND_VOYAGE;
    memcpy(decoded.manifest, files.manifest, files.manifest_size);
    decoded.manifest_size = files.manifest_size;
    memcpy(decoded.source, source, (size_t)size);
    decoded.source_size = (size_t)size;
    CHECK(boat_plugin_lua_voyage(
              source, (size_t)size, "@main.lua", &boat_plugin_default_limits, &decoded.voyage, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_parse_manifest(files.manifest, files.manifest_size, NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    size_t encoded;
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));
    CHECK(boat_plugin_decoded_revision(&back, &revision, &d));
    CHECK(revision.voyage.scene_digest == voyage.scene_digest);
    BoatModelSpec resolved = boat_scene_berth_resolve(&revision.voyage.scene.berths[1]);
    CHECK(boat_model_spec_equal(&resolved, &spec));
    CHECK(!boat_plugin_wire_decode(wire, encoded - 1, &back, &d));
    wire[3] ^= 1; // PST8 from the previous build.
    CHECK(!boat_plugin_wire_decode(wire, encoded, &back, &d));
    wire[3] ^= 1;
    struct {
        const char *value, *field;
    } invalid[] = { { "{ length = 0 }", "length" }, { "{ length = 1e-300 }", "length" },
        { "{ length = math.huge }", "length" }, { "{ length = 9 }", "length" },
        { "{ beam = 0 }", "beam" }, { "{ beam = '2' }", "beam" },
        { "{ mast_height = 4 }", "mast_height" }, { "{ unknown = 1 }", "unknown" },
        { "{ ['length' .. string.char(0) .. 'x'] = 5 }", "appearance" },
        { "{ hull = { 1, 2 } }", "hull" }, { "{ hull = { 1, 2, 3, 4 } }", "hull" },
        { "{ hull = { 1, 2, 256 } }", "hull" }, { "{ hull = { 1, 2, -1 } }", "hull" },
        { "{ hull = { 1, 2, 2.5 } }", "hull" }, { "{ hull = { 1, 2, '3' } }", "hull" },
        { "{ hull = { 1, 2, 3, extra = 1 } }", "hull" }, { "{ name = '' }", "name" },
        { "{ name = 'lowercase' }", "name" }, { "{ name = 'AAAAAAAAAAAAAAAAA' }", "name" },
        { "{ name = 'A' .. string.char(0) .. 'B' }", "name" },
        { "{ name = string.char(195, 133) }", "name" }, { "{ name = '---' }", "name" } };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        size = snprintf(source, sizeof(source),
            "local d = (function()\n%.*s\nend)()\nd.scene.marina.berths[2].appearance = %s\nreturn "
            "d\n",
            (int)files.source_size, files.source, invalid[i].value);
        CHECK(size > 0 && (size_t)size < sizeof(source));
        bundle.source_size = (size_t)size;
        uint64_t previous = voyage.scene_digest;
        BoatPluginStatus status = boat_plugin_load_voyage(&bundle, NULL, &voyage, &d);
        if (status != BOAT_PLUGIN_SCHEMA || !strstr(d.field, invalid[i].field))
            show(invalid[i].value, &d);
        CHECK(status == BOAT_PLUGIN_SCHEMA && strstr(d.field, invalid[i].field));
        CHECK(voyage.scene_digest == previous);
    }
    return 0;
}

static int scene_berths(void)
{
    static BoatPluginFiles files;
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/harbor-life", NULL, &files, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_test_flatten_package(&files));
    BoatPluginBundle bundle = boat_plugin_bundle(&files);
    BoatPluginVoyage voyage;
    CHECK(boat_plugin_load_voyage(&bundle, NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(voyage.has_scene && voyage.scene.version == BOAT_SCENE_VERSION);
    CHECK(voyage.scene.berths_present && voyage.scene.berth_count == 12);
    CHECK(!strcmp(voyage.scene.berths[0].id, "sailboat_aft")
        && voyage.scene.berths[0].recipe == BOAT_SCENE_BERTH_SAILBOAT_7M
        && voyage.scene.berths[0].mooring == BOAT_SCENE_MOORING_PONTOON);
    CHECK(!strcmp(voyage.scene.berths[1].id, "runabout")
        && voyage.scene.berths[1].recipe == BOAT_SCENE_BERTH_RUNABOUT);
    CHECK(!strcmp(voyage.scene.berths[6].id, "sailboat_fore")
        && voyage.scene.berths[6].recipe == BOAT_SCENE_BERTH_SAILBOAT_7M);
    CHECK(voyage.scene.berths[0].x == 13 && voyage.scene.berths[0].z == 146
        && voyage.scene.berths[6].z == 176);
    CHECK(voyage.scene.entrance_present && voyage.scene.entrance_x == 4
        && voyage.scene.entrance_z == 140 && voyage.scene.entrance_width == 8);
    CHECK(voyage.scene.modules_present && voyage.scene.module_count == 13);
    CHECK(!strcmp(voyage.scene.modules[0].id, "pier")
        && voyage.scene.modules[0].kind == BOAT_SCENE_MODULE_WALKWAY);
    CHECK(!strcmp(voyage.scene.modules[1].id, "ramp")
        && voyage.scene.modules[1].kind == BOAT_SCENE_MODULE_GANGWAY
        && !strcmp(voyage.scene.modules[1].attaches, "pier"));
    CHECK(!strcmp(voyage.scene.modules[2].id, "works")
        && voyage.scene.modules[2].kind == BOAT_SCENE_MODULE_QUAY);
    CHECK(voyage.scene_digest != 0 && voyage.scene_digest == boat_scene_digest(&voyage.scene));
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location_find("outer")));
    CHECK(boat_plugin_check_location(&voyage, resources.definition, &resources.map, &d)
        == BOAT_PLUGIN_OK);

    static char source[BOAT_PLUGIN_SOURCE_MAX + 1];
    // A single fragment replacement in the harbor-life source.
    struct {
        const char *from, *to, *field;
        bool location;
    } cases[] = {
        { "marina = {", "marina = { pontoons = {},", "scene.marina.pontoons", false },
        { "    entrance = { x = 4, z = 140, width = 8 },\n", "", "scene.marina.entrance", false },
        { "id = \"runabout\"", "id = \"sailboat_aft\"", "scene.marina.berths[2].id", false },
        { "recipe = \"runabout\"", "recipe = \"yacht\"", "scene.marina.berths[2].recipe", false },
        { "mooring = \"pontoon\"", "mooring = \"quay\"", "scene.marina.berths[1].mooring", false },
        { "x = 13, z = 176", "x = 32, z = 176", "scene.marina.berths[7]", true },
        { "x = 13, z = 176", "x = 13, z = 171", "scene.marina.berths[7]", true },
        { "entrance = { x = 4, z = 140, width = 8 }", "entrance = { x = 13, z = 146, width = 8 }",
            "scene.marina.berths[1]", true },
        { "x = 13, z = 146", "x = -12, z = 60", "scene.marina.berths[1]", true },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        memcpy(source, files.source, files.source_size);
        source[files.source_size] = 0;
        char *at = strstr(source, cases[i].from);
        CHECK(at);
        size_t from_size = strlen(cases[i].from), to_size = strlen(cases[i].to);
        CHECK(files.source_size - from_size + to_size <= BOAT_PLUGIN_SOURCE_MAX);
        memmove(
            at + to_size, at + from_size, files.source_size - (size_t)(at - source) - from_size);
        memcpy(at, cases[i].to, to_size);
        size_t size = files.source_size - from_size + to_size;
        source[size] = 0;
        BoatPluginVoyage candidate;
        memset(&candidate, 0x5a, sizeof(candidate));
        BoatPluginVoyage before = candidate;
        BoatPluginStatus status = load(files.manifest, source, size, NULL, &candidate, &d);
        show(cases[i].field, &d);
        if (!cases[i].location) {
            CHECK(status == BOAT_PLUGIN_SCHEMA && !strcmp(d.field, cases[i].field));
            CHECK(!memcmp(&candidate, &before, sizeof(candidate)));
        } else {
            CHECK(status == BOAT_PLUGIN_OK);
            CHECK(boat_plugin_check_location(&candidate, resources.definition, &resources.map, &d)
                == BOAT_PLUGIN_SCHEMA);
            show(cases[i].field, &d);
            CHECK(!strcmp(d.field, cases[i].field));
        }
    }
    // Capacity + 1 is rejected by the Lua list decoder before native validation.
    BoatPluginVoyage too_many;
    const char *capacity = variant("return {",
        "return { scene = { version = 3, marina = { berths = (function() local t={} for i=1,129 do "
        "t[i]={} end return t end)() } },");
    CHECK(load(files.manifest, capacity, strlen(capacity), NULL, &too_many, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.marina.berths"));
    capacity = variant("return {",
        "return { scene = { version = 3, marina = { modules = (function() local t={} for i=1,65 do "
        "t[i]={} end return t end)() } },");
    CHECK(load(files.manifest, capacity, strlen(capacity), NULL, &too_many, &d)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.field, "scene.marina.modules"));

    // L2.3 modules: the small pontoon and gangway decode; malformed, detached, overlapping and
    // over-budget modules reject with their field paths.
    struct {
        const char *from, *to, *field;
    } module_cases[] = {
        { "kind = \"walkway\"", "kind = \"barge\"", "scene.marina.modules[1].kind" },
        { "attaches = \"pier\"", "attaches = \"missing\"", "scene.marina.modules[2].attaches" },
        { "anchor = { x = 34.1, z = 161.5 }", "anchor = { x = 20, z = 161.5 }",
            "scene.marina.modules[2]" },
        { "anchor = { x = 34.1, z = 161.5 }", "anchor = { x = 45, z = 161.5 }",
            "scene.marina.modules[2]" },
        { "x = 20, z = 161.5", "x = 34, z = 161.5", "scene.marina.modules[6].attaches" },
        { "id = \"works\"", "id = \"pier\"", "scene.marina.modules[3].id" },

    };
    for (size_t i = 0; i < sizeof(module_cases) / sizeof(module_cases[0]); ++i) {
        memcpy(source, files.source, files.source_size);
        source[files.source_size] = 0;
        char *at = strstr(source, module_cases[i].from);
        CHECK(at);
        size_t from_size = strlen(module_cases[i].from), to_size = strlen(module_cases[i].to);
        CHECK(files.source_size - from_size + to_size <= BOAT_PLUGIN_SOURCE_MAX);
        memmove(
            at + to_size, at + from_size, files.source_size - (size_t)(at - source) - from_size);
        memcpy(at, module_cases[i].to, to_size);
        size_t size = files.source_size - from_size + to_size;
        source[size] = 0;
        BoatPluginVoyage candidate;
        BoatPluginStatus status = load(files.manifest, source, size, NULL, &candidate, &d);
        show(module_cases[i].field, &d);
        if (!strcmp(module_cases[i].field, "scene.marina.modules[1].kind")
            || !strcmp(module_cases[i].field, "scene.marina.modules[2].attaches")
            || !strcmp(module_cases[i].field, "scene.marina.modules[6].attaches")
            || !strcmp(module_cases[i].field, "scene.marina.modules[3].id")
            || !strcmp(module_cases[i].field, "scene.marina.modules"))
            CHECK(status == BOAT_PLUGIN_SCHEMA && !strcmp(d.field, module_cases[i].field));
        else {
            CHECK(status == BOAT_PLUGIN_OK);
            CHECK(boat_plugin_check_location(&candidate, resources.definition, &resources.map, &d)
                == BOAT_PLUGIN_SCHEMA);
            CHECK(!strcmp(d.field, module_cases[i].field));
        }
    }
    boat_world_resources_destroy(&resources);
    return 0;
}

// The package on disk decodes field for field, bit for bit, to the compiled route, and its names
// outlive the Lua state and the source bytes.
static int reference_matches_compiled(void)
{
    BoatPluginFiles *files = malloc(sizeof(*files));
    CHECK(files);
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read(REFERENCE, NULL, files, &d) == BOAT_PLUGIN_OK);
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    BoatPluginVoyage voyage;
    BoatPluginStatus status = boat_plugin_load_voyage(&bundle, NULL, &voyage, &d);
    show("reference", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    memset(files, 0, sizeof(*files));
    free(files);

    CHECK(!strcmp(voyage.manifest.id, "proteus.langedrag"));
    CHECK(!strcmp(voyage.manifest.location, "outer") && voyage.manifest.api == 1);
    static const char *const ids[] = { "dock", "bridge", "east_shore", "langedrag" };
    for (unsigned i = 0; i < 4; ++i) {
        CHECK(!strcmp(voyage.shelter_ids[i], ids[i]));
        CHECK(voyage.route.shelters[i].name == voyage.shelter_names[i]);
    }
    if (same_route(&voyage.route, &boat_fixture_voyage_outer))
        return 1;
    CHECK(!strcmp(boat_voyage_destination(&voyage.route), "LANGEDRAG"));
    uint64_t compiled = boat_plugin_route_digest(&boat_fixture_voyage_outer);
    CHECK(voyage.digest == compiled);

    // A copy owns its names: scribbling over the original leaves it intact.
    BoatPluginVoyage copy;
    boat_plugin_voyage_copy(&copy, &voyage);
    memset(&voyage, 0xa5, sizeof(voyage));
    CHECK(copy.route.shelters[2].name == copy.shelter_names[2]);
    if (same_route(&copy.route, &boat_fixture_voyage_outer))
        return 1;
    CHECK(boat_plugin_route_digest(&copy.route) == compiled);
    printf("boat_plugin digest=%016llx compiled=%016llx instructions<%llu peak_bytes=%zu "
           "fields=%u\n",
        (unsigned long long)copy.digest, (unsigned long long)compiled,
        (unsigned long long)(d.cost.instructions + BOAT_PLUGIN_HOOK_STEP), d.cost.peak_bytes,
        d.cost.fields);
    return 0;
}

// The allowed libraries can compute the same definition.
static int computed_definition(void)
{
    static const char computed[]
        = "local names = { 'DOCK', 'BRIDGE', 'EAST SHORE', 'LANGEDRAG' }\n"
          "local ids = { 'dock', 'bridge', 'east_shore', 'langedrag' }\n"
          "local places = { { -12, 60, 0, 60 }, { 650, -850, 1.33, 150 },\n"
          "  { 3250, -2000, .86, 200 }, { 3600, -3370, 1.57, 0 } }\n"
          "local shelters = {}\n"
          "for i, p in ipairs(places) do\n"
          "  assert(string.upper(ids[i]):sub(1, 4) == names[i]:sub(1, 4))\n"
          "  table.insert(shelters, { id = ids[i], name = names[i], x = p[1], z = p[2],\n"
          "    heading = p[3], radius = p[4] })\n"
          "end\n"
          "local centre = { x = math.floor(3595.5), z = -3370 }\n"
          "return { voyage = { shelters = shelters,\n"
          "  arrival = { x = centre.x, z = centre.z, radius = 75, max_speed = 6 },\n"
          "  exposure = { x = 4300, z = -2650, radius = 700, height = 1.6, build = 60 },\n"
          "  exposed_fraction = 0.8, weather_range = 2500 } }\n";
    BoatPluginVoyage voyage;
    BoatPluginDiagnostic d;
    BoatPluginStatus status = load_source(computed, &voyage, &d);
    show("computed", &d);
    CHECK(status == BOAT_PLUGIN_OK);
    CHECK(voyage.digest == boat_plugin_route_digest(&boat_fixture_voyage_outer));
    return 0;
}

static int syntax_errors(void)
{
    if (expect("unclosed", NULL, "return {", BOAT_PLUGIN_SYNTAX, "", 1)
        || expect("line three", NULL, "return {\n  voyage = {\n    shelters = = 1\n",
            BOAT_PLUGIN_SYNTAX, "", 3)
        || expect("bytecode", NULL, "\x1bLuaT\x00\x19\x93\r\n\x1a\n", BOAT_PLUGIN_SYNTAX, "", -1))
        return 1;
    // Nesting deeper than the compiler's C-level limit fails cleanly.
    static char deep[1300];
    strcpy(deep, "return ");
    for (int i = 0; i < 600; ++i)
        strcat(deep, "{");
    for (int i = 0; i < 600; ++i)
        strcat(deep, "}");
    return expect("deep", NULL, deep, BOAT_PLUGIN_SYNTAX, "", -1);
}

static int runtime_errors(void)
{
    return expect("index nil", NULL, "local t = nil\nreturn t.voyage", BOAT_PLUGIN_RUNTIME, "", 2)
        || expect("error", NULL, "\n\nerror('authored failure')", BOAT_PLUGIN_RUNTIME, "", 3)
        || expect("error table", NULL, "error({})", BOAT_PLUGIN_RUNTIME, "", 0);
}

// Every facility outside the allowlist is absent: calling it is a runtime error on its line.
static int forbidden_facilities(void)
{
    static const char *const calls[] = { "io.write('x')", "os.exit(1)", "require('os')",
        "load('return 1')()", "loadfile('main.lua')", "dofile('main.lua')", "print('x')",
        "string.dump(type)", "debug.traceback()", "package.loadlib('x', 'y')",
        "coroutine.create(type)", "utf8.char(65)", "pcall(error)", "xpcall(error, type)",
        "setmetatable({}, {})", "getmetatable('x').__index.rep('x', 1)", "collectgarbage()",
        "rawset({}, 1, 1)", "math.random()", "math.randomseed(1)", "string.find('a', 'a')",
        "('a'):gsub('a', 'b')", "string.gmatch('a', 'a')", "string.match('a', 'a')",
        "table.move({}, 1, 1, 1)", "warn('x')" };
    for (size_t i = 0; i < sizeof(calls) / sizeof(calls[0]); ++i) {
        char source[128];
        snprintf(source, sizeof(source), "local _ = 1\n%s\nreturn {}", calls[i]);
        if (expect(calls[i], NULL, source, BOAT_PLUGIN_RUNTIME, "", 2))
            return 1;
    }
    return 0;
}

static int invalid_fields(void)
{
    static const struct {
        const char *from, *to, *field;
    } cases[] = {
        { "heading = 1.33", "heading = 0/0", "voyage.shelters[2].heading" },
        { "heading = 1.33", "heading = 1/0", "voyage.shelters[2].heading" },
        { "heading = 1.33", "heading = 7", "voyage.shelters[2].heading" },
        { "x = 3250", "x = 30000", "voyage.shelters[3].x" },
        { "radius = 150", "radius = '150'", "voyage.shelters[2].radius" },
        { "radius = 150", "radius = 0", "voyage.shelters[2].radius" },
        { "id = \"bridge\"", "id = \"dock\"", "voyage.shelters[2].id" },
        { "id = \"bridge\"", "id = \"Bridge\"", "voyage.shelters[2].id" },
        { "id = \"bridge\"", "id = 7", "voyage.shelters[2].id" },
        { "name = \"BRIDGE\"", "name = \"Bridge\"", "voyage.shelters[2].name" },
        { "name = \"BRIDGE\"", "name = \"BRIDGE\\0\"", "voyage.shelters[2].name" },
        { "name = \"BRIDGE\"", "name = \"\"", "voyage.shelters[2].name" },
        { "name = \"BRIDGE\"", "name = \"ALVSBORGSBRON AND BEYOND\"", "voyage.shelters[2].name" },
        { "name = \"BRIDGE\"", "name = \"BRIDGE\", colour = 1", "voyage.shelters[2].colour" },
        { "heading = 1.57, radius = 0", "heading = 1.57, radius = 5", "voyage.shelters[4].radius" },
        { "arrival = {", "arrivals = {", "voyage.arrivals" },
        { "arrival = { x = 3595, z = -3370, radius = 75, max_speed = 6 },", "", "voyage.arrival" },
        { "max_speed = 6", "max_speed = 0", "voyage.arrival.max_speed" },
        { "max_speed = 6", "", "voyage.arrival.max_speed" },
        { "x = 3595", "x = 3000", "voyage.shelters[4]" },
        { "radius = 700", "radius = 3000", "voyage.shelters[3]" },
        { "height = 1.6", "height = -1", "voyage.exposure.height" },
        { "exposed_fraction = 0.8", "exposed_fraction = 2", "voyage.exposed_fraction" },
        { "weather_range = 2500", "weather_range = true", "voyage.weather_range" },
        { "shelters = {", "shelters = { [7] = 1,", "voyage.shelters" },
        { "return {", "return { extra = 1,", "extra" },
        { "return {", "return 5 or {", "" },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        if (expect(cases[i].to, NULL, variant(cases[i].from, cases[i].to), BOAT_PLUGIN_SCHEMA,
                cases[i].field, 0))
            return 1;
    // Shelter counts outside 2..4 and lists with gaps.
    static const char *const lists[] = {
        "{ { id = 'a', name = 'A', x = 3600, z = -3370, heading = 0, radius = 0 } }",
        ("{ { id = 'a', name = 'A', x = 0, z = 0, heading = 0, radius = 9 },"
         "  { id = 'b', name = 'B', x = 0, z = 0, heading = 0, radius = 9 },"
         "  { id = 'c', name = 'C', x = 0, z = 0, heading = 0, radius = 9 },"
         "  { id = 'd', name = 'D', x = 0, z = 0, heading = 0, radius = 9 },"
         "  { id = 'e', name = 'E', x = 3600, z = -3370, heading = 0, radius = 0 } }"),
        ("{ [1] = { id = 'a', name = 'A', x = 0, z = 0, heading = 0, radius = 9 },"
         "  [3] = { id = 'c', name = 'C', x = 3600, z = -3370, heading = 0, radius = 0 } }"),
    };
    for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); ++i) {
        char source[1024];
        snprintf(source, sizeof(source),
            "return { voyage = { shelters = %s,\n"
            "  arrival = { x = 3595, z = -3370, radius = 75, max_speed = 6 },\n"
            "  exposure = { x = 4300, z = -2650, radius = 700, height = 1.6, build = 60 },\n"
            "  exposed_fraction = 0.8, weather_range = 2500 } }",
            lists[i]);
        if (expect("shelter list", NULL, source, BOAT_PLUGIN_SCHEMA, "voyage.shelters", 0))
            return 1;
    }
    // Arbitrarily deep data is never walked: only the schema's own levels are read.
    return expect("deep data", NULL,
        "local t = {}\nfor i = 1, 1000 do t = { t } end\nreturn { voyage = t }", BOAT_PLUGIN_SCHEMA,
        "voyage", 0);
}

static int manifests(void)
{
    static const struct {
        const char *manifest, *field;
    } cases[] = {
        { "{\"id\": \"x\"", "" },
        { "[1, 2]", "" },
        { "{\"id\": \"a\", \"id\": \"b\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", "
          "\"entry\": \"main.lua\", \"location\": \"outer\", \"capabilities\": "
          "[\"voyage.define\"], \"state_version\": 1}",
            "id" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 1, \"limits\": {\"memory\": 99999999}}",
            "limits" },
        { "{\"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": \"main.lua\", "
          "\"location\": \"outer\", \"capabilities\": [\"voyage.define\"], \"state_version\": 1}",
            "id" },
        { "{\"id\": \"A B\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 1}",
            "id" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 2, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 1}",
            "api" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"unsupported\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 1}",
            "kind" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"../main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 1}",
            "entry" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"river\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 1}",
            "location" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"net.socket\"], "
          "\"state_version\": 1}",
            "capabilities[1]" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\", "
          "\"voyage.define\"], \"state_version\": 1}",
            "capabilities[2]" },
        { "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", \"entry\": "
          "\"main.lua\", \"location\": \"outer\", \"capabilities\": [\"voyage.define\"], "
          "\"state_version\": 0}",
            "state_version" },
    };
    const BoatPluginFiles *files = reference();
    char source[BOAT_PLUGIN_SOURCE_MAX + 1];
    memcpy(source, files->source, files->source_size);
    source[files->source_size] = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        if (expect(
                cases[i].field, cases[i].manifest, source, BOAT_PLUGIN_MANIFEST, cases[i].field, 0))
            return 1;
    // Sizes beyond the host's limits, which a package cannot raise.
    static char big[BOAT_PLUGIN_MANIFEST_MAX + 64];
    size_t prefix = strlen(MANIFEST);
    memcpy(big, MANIFEST, prefix);
    memset(big + prefix, ' ', sizeof(big) - 1 - prefix);
    if (expect("large manifest", big, source, BOAT_PLUGIN_LIMIT, "", 0))
        return 1;
    BoatPluginLimits small = boat_plugin_default_limits;
    small.source_bytes = 100;
    BoatPluginVoyage out;
    BoatPluginDiagnostic d;
    CHECK(load(MANIFEST, source, strlen(source), &small, &out, &d) == BOAT_PLUGIN_LIMIT);
    show("large source", &d);
    CHECK(!strcmp(d.file, "main.lua"));
    return 0;
}

static int memory_exhaustion(void)
{
    BoatPluginLimits limits = boat_plugin_default_limits;
    limits.instructions = UINT64_MAX; // Isolate the memory limit.
    static const char *const sources[] = { "local s = string.rep('x', 1 << 24)\nreturn {}",
        "local t = {}\nfor i = 1, 1e8 do t[i] = i end\nreturn t",
        "local s = 'x'\nwhile true do s = s .. s end" };
    for (size_t i = 0; i < sizeof(sources) / sizeof(sources[0]); ++i) {
        BoatPluginVoyage out;
        BoatPluginDiagnostic d;
        BoatPluginStatus status = load(MANIFEST, sources[i], strlen(sources[i]), &limits, &out, &d);
        show("memory", &d);
        CHECK(status == BOAT_PLUGIN_MEMORY);
        CHECK(d.cost.peak_bytes <= limits.memory_bytes && d.cost.leaked_bytes == 0);
    }
    // Too little memory even to compile.
    limits.memory_bytes = 4096;
    BoatPluginVoyage out;
    BoatPluginDiagnostic d;
    const BoatPluginFiles *files = reference();
    BoatPluginStatus status = load(MANIFEST, files->source, files->source_size, &limits, &out, &d);
    show("tiny heap", &d);
    CHECK(status == BOAT_PLUGIN_MEMORY && d.cost.leaked_bytes == 0);
    return 0;
}

// Nonterminating scripts stop on the instruction budget, deterministically and without a clock.
static int instruction_budget(void)
{
    static const char *const sources[]
        = { "\nwhile true do end", "\nlocal function f() return f() end return f()",
              "local n = 0\nrepeat n = n + 1 until n < 0" };
    for (size_t i = 0; i < sizeof(sources) / sizeof(sources[0]); ++i) {
        BoatPluginVoyage out;
        BoatPluginDiagnostic d;
        CHECK(load_source(sources[i], &out, &d) == BOAT_PLUGIN_BUDGET);
        show("budget", &d);
        CHECK(d.line == 2 && d.cost.leaked_bytes == 0);
        CHECK(d.cost.instructions > boat_plugin_default_limits.instructions
            && d.cost.instructions
                <= boat_plugin_default_limits.instructions + BOAT_PLUGIN_HOOK_STEP);
    }
    // Deep recursion exhausts the stack or the heap, never the process.
    BoatPluginVoyage out;
    BoatPluginDiagnostic d;
    BoatPluginStatus status
        = load_source("local function f() return 1 + f() end\nreturn f()", &out, &d);
    show("recursion", &d);
    CHECK(status == BOAT_PLUGIN_RUNTIME || status == BOAT_PLUGIN_MEMORY);
    CHECK(d.cost.leaked_bytes == 0);
    return 0;
}

// Failures leave a valid definition untouched, repeated loads leak nothing, and diagnostics are
// identical from load to load.
static int last_good_survives(void)
{
    const BoatPluginFiles *files = reference();
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    BoatPluginVoyage good;
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_load_voyage(&bundle, NULL, &good, &d) == BOAT_PLUGIN_OK);
    BoatPluginVoyage before;
    memcpy(&before, &good, sizeof(good));
    static const char *const failures[] = { "return {", "while true do end", "error('x')",
        "return { voyage = 1 }", "local s = string.rep('x', 1 << 24)",
        "return { voyage = {}, b = 1, c = 2, d = 3, e = 4 }" };
    BoatPluginDiagnostic first[sizeof(failures) / sizeof(failures[0])];
    for (int round = 0; round < 8; ++round)
        for (size_t i = 0; i < sizeof(failures) / sizeof(failures[0]); ++i) {
            BoatPluginDiagnostic f;
            CHECK(load_source(failures[i], &good, &f) != BOAT_PLUGIN_OK);
            CHECK(f.cost.leaked_bytes == 0);
            if (round == 0)
                first[i] = f;
            CHECK(f.status == first[i].status && f.line == first[i].line
                && !strcmp(f.field, first[i].field) && !strcmp(f.message, first[i].message));
            CHECK(!memcmp(&good, &before, sizeof(good)));
            BoatPluginVoyage again;
            CHECK(boat_plugin_load_voyage(&bundle, NULL, &again, &d) == BOAT_PLUGIN_OK);
            CHECK(again.digest == good.digest && d.cost.leaked_bytes == 0);
        }
    return 0;
}

#ifndef _WIN32
static int write_file(const char *path, const char *text, size_t size)
{
    FILE *file = fopen(path, "wb");
    CHECK(file);
    CHECK(fwrite(text, 1, size, file) == size);
    CHECK(fclose(file) == 0);
    return 0;
}

// A fresh package directory under the build tree's scratch directory.
static const char *package(const char *name, const char *manifest, const char *source)
{
    static char directory[512];
    char path[600];
    snprintf(directory, sizeof(directory), "%s/%s", BOAT_PLUGIN_TEST_DIR, name);
    mkdir(directory, 0755);
    snprintf(path, sizeof(path), "%s/plugin.json", directory);
    unlink(path);
    if (manifest && write_file(path, manifest, strlen(manifest)))
        exit(1);
    snprintf(path, sizeof(path), "%s/main.lua", directory);
    unlink(path);
    rmdir(path);
    if (source && write_file(path, source, strlen(source)))
        exit(1);
    return directory;
}

static int read_status(const char *directory, BoatPluginStatus status, const char *file)
{
    BoatPluginFiles *files = malloc(sizeof(*files));
    CHECK(files);
    memset(files, 0x5a, sizeof(*files));
    BoatPluginDiagnostic d;
    BoatPluginStatus got = boat_plugin_read(directory, NULL, files, &d);
    show(directory, &d);
    bool untouched = got != BOAT_PLUGIN_OK && files->manifest_size == (size_t)0x5a5a5a5a5a5a5a5aull;
    free(files);
    CHECK(got == status);
    CHECK(got == BOAT_PLUGIN_OK || (untouched && !strcmp(d.file, file)));
    return 0;
}

static int package_files(void)
{
    char source[BOAT_PLUGIN_SOURCE_MAX + 1];
    const BoatPluginFiles *files = reference();
    memcpy(source, files->source, files->source_size);
    source[files->source_size] = 0;
    if (read_status(package("good", MANIFEST, source), BOAT_PLUGIN_OK, "")
        || read_status(package("missing_entry", MANIFEST, NULL), BOAT_PLUGIN_IO, "main.lua")
        || read_status(package("missing_manifest", NULL, source), BOAT_PLUGIN_IO, "plugin.json"))
        return 1;
    // An entry that escapes the directory is refused by the manifest before any read.
    char escape[sizeof(MANIFEST) + 16];
    snprintf(escape, sizeof(escape), "%s", MANIFEST);
    char *entry = strstr(escape, "\"main.lua\"");
    memmove(entry + 4, entry + 1, strlen(entry + 1) + 1);
    memcpy(entry, "\"../", 4); // "../main.lua"
    if (read_status(package("escape", escape, NULL), BOAT_PLUGIN_MANIFEST, "plugin.json"))
        return 1;
    // A symbolic link, even to a valid entry, and a directory are not regular files.
    char path[600], target[600];
    const char *linked = package("symlink", MANIFEST, NULL);
    snprintf(path, sizeof(path), "%s/main.lua", linked);
    snprintf(target, sizeof(target), "%s/good/main.lua", BOAT_PLUGIN_TEST_DIR);
    CHECK(symlink(target, path) == 0);
    if (read_status(linked, BOAT_PLUGIN_IO, "main.lua"))
        return 1;
    unlink(path);
    const char *folder = package("directory", MANIFEST, NULL);
    snprintf(path, sizeof(path), "%s/main.lua", folder);
    CHECK(mkdir(path, 0755) == 0);
    if (read_status(folder, BOAT_PLUGIN_IO, "main.lua"))
        return 1;
    rmdir(path);
    // One byte over the limit; exactly the limit is read.
    static char large[BOAT_PLUGIN_SOURCE_MAX + 2];
    memset(large, '-', BOAT_PLUGIN_SOURCE_MAX + 1);
    large[BOAT_PLUGIN_SOURCE_MAX + 1] = 0;
    if (read_status(package("oversized", MANIFEST, large), BOAT_PLUGIN_LIMIT, "main.lua"))
        return 1;
    large[BOAT_PLUGIN_SOURCE_MAX] = 0;
    return read_status(package("exact", MANIFEST, large), BOAT_PLUGIN_OK, "");
}

static void make_directory(const char *path)
{
    if (mkdir(path, 0755) != 0)
        exit(1);
}

// A module package: plugin.json declaring MODULES plus main.lua; module files are added by hand.
static const char *module_package(char *copy, const char *name, const char *modules)
{
    char manifest[1024];
    snprintf(manifest, sizeof(manifest),
        "{\"id\": \"test.voyage\", \"name\": \"Test\", \"api\": 1, \"kind\": \"voyage\", "
        "\"entry\": \"main.lua\", \"location\": \"outer\", \"capabilities\": "
        "[\"voyage.define\"], \"state_version\": 1, \"modules\": %s}",
        modules);
    snprintf(copy, 512, "%s", package(name, manifest, "return {}\n"));
    return copy;
}

static int add_file(const char *directory, const char *relative, const char *text, size_t size)
{
    char path[700];
    snprintf(path, sizeof(path), "%s/%s", directory, relative);
    return write_file(path, text, size);
}

// Remove a scratch package tree this test built (two levels, files and links only).
static void clear_modules(const char *directory)
{
    char path[700];
    static const char *const files[] = { "modules/marina.lua", "modules/marina/berths.lua",
        "modules/marina/dir", "modules/a.lua", "modules/b.lua", "modules/marina", "modules" };
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        snprintf(path, sizeof(path), "%s/%s", directory, files[i]);
        if (unlink(path) != 0)
            rmdir(path);
    }
}

static int read_modules(
    const char *directory, BoatPluginStatus status, const char *file, const char *message)
{
    BoatPluginFiles *files = malloc(sizeof(*files));
    CHECK(files);
    BoatPluginDiagnostic d;
    BoatPluginStatus got = boat_plugin_read(directory, NULL, files, &d);
    show(directory, &d);
    free(files);
    CHECK(got == status);
    CHECK(got == BOAT_PLUGIN_OK || !strcmp(d.file, file));
    CHECK(got == BOAT_PLUGIN_OK || !message || strstr(d.message, message));
    return 0;
}

static int package_modules(void)
{
    char path[700], other[700];
    // A valid package with a flat and a nested module reads as a source image.
    char good_[512];
    const char *good = module_package(good_, "modules_good", "[\"marina\", \"marina.berths\"]");
    clear_modules(good);
    make_directory((snprintf(path, sizeof(path), "%s/modules", good), path));
    make_directory((snprintf(path, sizeof(path), "%s/modules/marina", good), path));
    CHECK(!add_file(good, "modules/marina.lua", "return 1", 8));
    CHECK(!add_file(good, "modules/marina/berths.lua", "return 2\n", 9));
    BoatPluginFiles *files = malloc(sizeof(*files));
    CHECK(files);
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read(good, NULL, files, &d) == BOAT_PLUGIN_OK);
    BoatPluginImageFile views[BOAT_PLUGIN_MODULES_MAX + 1];
    unsigned count = 0;
    CHECK(boat_plugin_image_is(files->source, files->source_size));
    CHECK(boat_plugin_image_unpack(files->source, files->source_size, views, &count) && count == 3);
    CHECK(views[0].size == 10 && !memcmp(views[0].data, "return {}\n", 10));
    const BoatPluginImageFile *berths = boat_plugin_image_find(views, count, "marina.berths");
    CHECK(berths && berths->size == 9 && !memcmp(berths->data, "return 2\n", 9));
    const BoatPluginImageFile *marina = boat_plugin_image_find(views, count, "marina");
    CHECK(marina && marina->size == 8 && !memcmp(marina->data, "return 1", 8));
    free(files);
    // An empty module file is a valid module.
    CHECK(!add_file(good, "modules/marina.lua", "", 0));
    if (read_modules(good, BOAT_PLUGIN_OK, "", NULL))
        return 1;
    // Missing: named by file.
    unlink((snprintf(path, sizeof(path), "%s/modules/marina/berths.lua", good), path));
    if (read_modules(good, BOAT_PLUGIN_IO, "modules/marina/berths.lua", "cannot be opened"))
        return 1;
    // A directory where the file belongs.
    make_directory(path);
    if (read_modules(good, BOAT_PLUGIN_IO, "modules/marina/berths.lua", "regular file"))
        return 1;
    rmdir(path);
    // A symbolic link to a valid module file.
    CHECK(!add_file(good, "modules/a.lua", "return 3", 8));
    snprintf(other, sizeof(other), "%s/modules/a.lua", good);
    CHECK(symlink(other, path) == 0);
    if (read_modules(good, BOAT_PLUGIN_IO, "modules/marina/berths.lua", "symbolic link"))
        return 1;
    unlink(path);
    clear_modules(good);
    // A symbolic `modules` directory, and a symbolic intermediate directory, are refused.
    char linked_[512];
    const char *linked = module_package(linked_, "modules_linked", "[\"marina\"]");
    clear_modules(linked);
    snprintf(other, sizeof(other), "%s/modules", good);
    make_directory(other);
    CHECK(!add_file(good, "modules/marina.lua", "return 1", 8));
    snprintf(path, sizeof(path), "%s/modules", linked);
    CHECK(symlink(other, path) == 0);
    if (read_modules(linked, BOAT_PLUGIN_IO, "modules/marina.lua", "symbolic link"))
        return 1;
    unlink(path);
    char nested_[512];
    const char *nested = module_package(nested_, "modules_nested", "[\"marina.berths\"]");
    clear_modules(nested);
    snprintf(path, sizeof(path), "%s/modules", nested);
    make_directory(path);
    snprintf(other, sizeof(other), "%s/modules/marina", good);
    make_directory(other);
    CHECK(!add_file(good, "modules/marina/berths.lua", "return 2", 8));
    snprintf(path, sizeof(path), "%s/modules/marina", nested);
    CHECK(symlink(other, path) == 0);
    if (read_modules(nested, BOAT_PLUGIN_IO, "modules/marina/berths.lua", "symbolic link"))
        return 1;
    clear_modules(nested);
    // `modules` that is a plain file, not a directory.
    CHECK(!add_file(nested, "modules", "x", 1));
    if (read_modules(nested, BOAT_PLUGIN_IO, "modules/marina/berths.lua", "cannot be opened"))
        return 1;
    clear_modules(nested);
    clear_modules(good);
    // Sizes: the entry and the modules share one source budget, framing included.
    char sized_[512];
    const char *sized = module_package(sized_, "modules_sized", "[\"a\", \"b\"]");
    clear_modules(sized);
    snprintf(path, sizeof(path), "%s/modules", sized);
    make_directory(path);
    static char block[BOAT_PLUGIN_SOURCE_MAX + 2];
    memset(block, '-', sizeof(block));
    CHECK(!add_file(sized, "modules/a.lua", block, BOAT_PLUGIN_SOURCE_MAX + 1)); // Alone too big.
    CHECK(!add_file(sized, "modules/b.lua", "x", 1));
    if (read_modules(sized, BOAT_PLUGIN_LIMIT, "modules/a.lua", "source budget"))
        return 1;
    // Total oversize: each file fits alone, the sum does not.
    CHECK(!add_file(sized, "modules/a.lua", block, 160000));
    CHECK(!add_file(sized, "modules/b.lua", block, 160000));
    if (read_modules(sized, BOAT_PLUGIN_LIMIT, "modules/b.lua", "source budget"))
        return 1;
    // Exactly the budget: header 6, entry (1+8+4+10), a (1+1+4), b (1+1+4) leave room for the rest.
    size_t rest = BOAT_PLUGIN_SOURCE_MAX - (6 + 23 + 6 + 6);
    CHECK(!add_file(sized, "modules/a.lua", block, rest - 1));
    CHECK(!add_file(sized, "modules/b.lua", block, 1));
    if (read_modules(sized, BOAT_PLUGIN_OK, "", NULL))
        return 1;
    CHECK(!add_file(sized, "modules/a.lua", block, rest));
    if (read_modules(sized, BOAT_PLUGIN_LIMIT, "modules/b.lua", "source budget"))
        return 1;
    clear_modules(sized);
    // No modules declared: the source stays the raw entry bytes, and undeclared files are ignored.
    char plain_[512];
    const char *plain = module_package(plain_, "modules_none", "[]");
    clear_modules(plain);
    snprintf(path, sizeof(path), "%s/modules", plain);
    make_directory(path);
    CHECK(!add_file(plain, "modules/a.lua", "return 3", 8));
    files = malloc(sizeof(*files));
    CHECK(files && boat_plugin_read(plain, NULL, files, &d) == BOAT_PLUGIN_OK);
    CHECK(files->source_size == 10 && !memcmp(files->source, "return {}\n", 10)
        && !boat_plugin_image_is(files->source, files->source_size));
    free(files);
    clear_modules(plain);
    // An entry that mimics the image magic is not Lua text.
    const char *spoof = package("modules_spoof", MANIFEST, NULL);
    CHECK(!add_file(spoof, "main.lua", "\0PMI\1\1x", 7));
    return read_modules(spoof, BOAT_PLUGIN_SYNTAX, "main.lua", "not Lua text");
}
#endif

// M5 W1: the optional "modules" member.
static int manifest_modules(void)
{
    static const char HEAD[]
        = "{\"id\": \"a\", \"name\": \"N\", \"api\": 1, \"kind\": \"voyage\", "
          "\"entry\": \"main.lua\", \"location\": \"outer\", \"capabilities\": "
          "[\"voyage.define\"], \"state_version\": 1";
    BoatPluginManifest m;
    BoatPluginDiagnostic d;
    char json[1024];
    // Absent: none. An empty array is valid too.
    snprintf(json, sizeof(json), "%s}", HEAD);
    CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d) == BOAT_PLUGIN_OK
        && m.module_count == 0);
    snprintf(json, sizeof(json), "%s, \"modules\": []}", HEAD);
    CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d) == BOAT_PLUGIN_OK
        && m.module_count == 0);
    snprintf(json, sizeof(json), "%s, \"modules\": [\"marina\", \"marina.berths\", \"a.b_2.c3\"]}",
        HEAD);
    CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d) == BOAT_PLUGIN_OK
        && m.module_count == 3 && !strcmp(m.modules[0], "marina")
        && !strcmp(m.modules[1], "marina.berths") && !strcmp(m.modules[2], "a.b_2.c3"));
    // Twenty-four is the most.
    snprintf(json, sizeof(json),
        "%s, \"modules\": "
        "[\"a\",\"b\",\"c\",\"d\",\"e\",\"f\",\"g\",\"h\",\"i\",\"j\",\"k\",\"l\",\"m\",\"n\","
        "\"o\",\"p\",\"q\",\"r\",\"s\",\"t\",\"u\",\"v\",\"w\",\"x\"]}",
        HEAD);
    CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d) == BOAT_PLUGIN_OK
        && m.module_count == 24);
    static const struct {
        const char *modules, *field;
    } bad[] = {
        { "[\"a\",\"b\",\"c\",\"d\",\"e\",\"f\",\"g\",\"h\",\"i\",\"j\",\"k\",\"l\",\"m\",\"n\","
          "\"o\",\"p\",\"q\",\"r\",\"s\",\"t\",\"u\",\"v\",\"w\",\"x\",\"y\"]",
            "modules" },
        { "\"marina\"", "modules" },
        { "{\"a\": 1}", "modules" },
        { "[1]", "modules[1]" },
        { "[[\"a\"]]", "modules[1]" },
        { "[\"a\", \"\"]", "modules[2]" },
        { "[\"A\"]", "modules[1]" },
        { "[\"1a\"]", "modules[1]" },
        { "[\"a-b\"]", "modules[1]" },
        { "[\"a..b\"]", "modules[1]" },
        { "[\".a\"]", "modules[1]" },
        { "[\"a.\"]", "modules[1]" },
        { "[\"a.b.c.d\"]", "modules[1]" },
        { "[\"../evil\"]", "modules[1]" },
        { "[\"a/b\"]", "modules[1]" },
        { "[\"a\\\\b\"]", "modules[1]" },
        { "[\"/etc/passwd\"]", "modules[1]" },
        { "[\"a:b\"]", "modules[1]" },
        { "[\"abcdefghijklmnopqrstuvwxyz0123456\"]", "modules[1]" }, // 33 bytes
        { "[\"a\", \"b\", \"a\"]", "modules[3]" },
        { "[\"main\"]", "modules[1]" },
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        snprintf(json, sizeof(json), "%s, \"modules\": %s}", HEAD, bad[i].modules);
        BoatPluginStatus got = boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d);
        if (got != BOAT_PLUGIN_MANIFEST || strcmp(d.field, bad[i].field)
            || strcmp(d.file, "plugin.json")) {
            fprintf(stderr, "modules case %zu: %s %s\n", i, d.field, d.message);
            return 1;
        }
    }
    // 32 bytes is allowed (three segments), and a duplicate key is refused like any other.
    snprintf(json, sizeof(json), "%s, \"modules\": [\"abcdefghij.klmnopqrstu.vwxyz012\"]}", HEAD);
    CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d) == BOAT_PLUGIN_OK);
    snprintf(json, sizeof(json), "%s, \"modules\": [], \"modules\": []}", HEAD);
    CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &m, &d) == BOAT_PLUGIN_MANIFEST);
    // Names map to files without walking directories.
    char path[64];
    CHECK(boat_plugin_module_path("marina", path, sizeof(path))
        && !strcmp(path, "modules/marina.lua"));
    CHECK(boat_plugin_module_path("marina.berths", path, sizeof(path))
        && !strcmp(path, "modules/marina/berths.lua"));
    CHECK(!boat_plugin_module_path("../x", path, sizeof(path)));
    CHECK(!boat_plugin_module_path("marina.berths", path, 10));
    return 0;
}

// M5 W1: the source image round trip and its refusals.
static int plugin_image(void)
{
    static const char ENTRY[] = "return {}\n", A[] = "return 1", B[] = "";
    BoatPluginImageFile files[3] = {
        { "main.lua", 8, ENTRY, sizeof(ENTRY) - 1 },
        { "marina", 6, A, sizeof(A) - 1 },
        { "marina.berths", 13, B, 0 },
    };
    char image[256];
    size_t size = 0;
    CHECK(
        boat_plugin_image_size(files, 3) == 6 + (1 + 8 + 4 + 10) + (1 + 6 + 4 + 8) + (1 + 13 + 4));
    CHECK(boat_plugin_image_pack(files, 3, image, sizeof(image), &size));
    CHECK(size == boat_plugin_image_size(files, 3) && boat_plugin_image_is(image, size));
    // The documented byte layout, little-endian.
    CHECK(!memcmp(image, "\0PMI\1\3\10main.lua\12\0\0\0return {}\n", 6 + 1 + 8 + 4 + 10));
    BoatPluginImageFile out[BOAT_PLUGIN_MODULES_MAX + 1];
    unsigned count = 0;
    CHECK(boat_plugin_image_unpack(image, size, out, &count) && count == 3);
    for (unsigned i = 0; i < 3; ++i)
        CHECK(out[i].name_size == files[i].name_size
            && !memcmp(out[i].name, files[i].name, out[i].name_size) && out[i].size == files[i].size
            && (!out[i].size || !memcmp(out[i].data, files[i].data, out[i].size)));
    const BoatPluginImageFile *found = boat_plugin_image_find(out, count, "marina");
    CHECK(found && found->size == sizeof(A) - 1 && !boat_plugin_image_find(out, count, "nope"));
    // Raw entry text is not an image; a short capacity refuses to pack.
    CHECK(!boat_plugin_image_is(ENTRY, sizeof(ENTRY) - 1) && !boat_plugin_image_is("", 0));
    CHECK(!boat_plugin_image_pack(files, 3, image, size - 1, &size));
    // Every truncation and every corruption of one header byte is rejected or still canonical.
    CHECK(boat_plugin_image_pack(files, 3, image, sizeof(image), &size));
    for (size_t cut = 0; cut < size; ++cut)
        CHECK(!boat_plugin_image_unpack(image, cut, out, &count));
    char bad[256];
    memcpy(bad, image, size);
    bad[size] = 0; // Trailing byte.
    CHECK(!boat_plugin_image_unpack(bad, size + 1, out, &count));
    memcpy(bad, image, size);
    bad[4] = 2; // Unknown version.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    memcpy(bad, image, size);
    bad[5] = 0; // No files.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    bad[5] = 10; // Too many.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    memcpy(bad, image, size);
    bad[5] = 2; // Count disagrees with the bytes: trailing data.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    memcpy(bad, image, size);
    bad[6] = 0; // Empty entry name.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    memcpy(bad, image, size);
    bad[6 + 1 + 8] = (char)0xff; // Entry length beyond the image.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    memcpy(bad, image, size);
    bad[6 + 1 + 8 + 4 + 10 + 1] = 'M'; // Module name "Marina" breaks the grammar.
    CHECK(!boat_plugin_image_unpack(bad, size, out, &count));
    // Duplicates and bad names do not pack either.
    BoatPluginImageFile dup[2] = { files[0], files[0] };
    CHECK(boat_plugin_image_size(dup, 2) == 0);
    BoatPluginImageFile none = { "", 0, "", 0 };
    CHECK(boat_plugin_image_size(&none, 1) == 0 && boat_plugin_image_size(files, 0) == 0);
    // The whole image, framing included, fits the shared budget exactly or not at all.
    static char big[BOAT_PLUGIN_SOURCE_MAX + 1], packed[BOAT_PLUGIN_SOURCE_MAX + 64];
    memset(big, '-', sizeof(big));
    BoatPluginImageFile one = { "main.lua", 8, big, BOAT_PLUGIN_SOURCE_MAX - (6 + 1 + 8 + 4) };
    CHECK(boat_plugin_image_pack(&one, 1, packed, sizeof(packed), &size)
        && size == BOAT_PLUGIN_SOURCE_MAX);
    CHECK(boat_plugin_image_unpack(packed, size, out, &count) && count == 1);
    ++one.size;
    CHECK(boat_plugin_image_size(&one, 1) == 0);
    return 0;
}

// A malformed image is a syntax failure naming the entry; it never reaches the Lua compiler.
static int image_refused(void)
{
    static const char ENTRY[] = "return {}";
    BoatPluginImageFile file = { "main.lua", 8, ENTRY, sizeof(ENTRY) - 1 };
    char image[128];
    size_t size;
    CHECK(boat_plugin_image_pack(&file, 1, image, sizeof(image), &size));
    BoatPluginVoyage voyage;
    BoatPluginDiagnostic d;
    for (size_t cut = 1; cut < size; cut += 3) {
        BoatPluginBundle bundle = { MANIFEST, strlen(MANIFEST), image, cut };
        if (cut < 5)
            continue; // Shorter than the magic: raw text, which Lua rejects as a syntax error too.
        CHECK(boat_plugin_load_voyage(&bundle, NULL, &voyage, &d) == BOAT_PLUGIN_SYNTAX);
        CHECK(!strcmp(d.file, "main.lua") && strstr(d.message, "malformed"));
        CHECK(d.cost.leaked_bytes == 0);
    }
    return 0;
}

// Marina M5 W2: require serves the image's declared modules, and nothing else.
typedef struct {
    const char *name, *text;
} TestModule;

// Load the reference voyage with PREFIX (Lua statements on the entry's first line) in front of
// its return, packed with MODULES as a source image.
static BoatPluginStatus load_modules(const char *prefix, const TestModule *modules, unsigned count,
    const BoatPluginLimits *limits, BoatPluginVoyage *out, BoatPluginDiagnostic *d)
{
    static char image[BOAT_PLUGIN_SOURCE_MAX];
    char head[256];
    snprintf(head, sizeof(head), "%sreturn {", prefix);
    const char *entry = variant("return {", head);
    BoatPluginImageFile files[BOAT_PLUGIN_MODULES_MAX + 1]
        = { { "main.lua", 8, entry, strlen(entry) } };
    for (unsigned i = 0; i < count; ++i)
        files[1 + i] = (BoatPluginImageFile) { modules[i].name, strlen(modules[i].name),
            modules[i].text, strlen(modules[i].text) };
    size_t size;
    if (!boat_plugin_image_pack(files, count + 1, image, sizeof(image), &size))
        return BOAT_PLUGIN_MANIFEST;
    // The manifest declares exactly the packed modules (W3 checks the pair).
    static char manifest[1024];
    char list[512] = "";
    size_t at = 0;
    for (unsigned i = 0; i < count; ++i)
        at += (size_t)snprintf(
            list + at, sizeof(list) - at, "%s\"%s\"", i ? ", " : "", modules[i].name);
    snprintf(manifest, sizeof(manifest), "%.*s, \"modules\": [%s]}", (int)strlen(MANIFEST) - 1,
        MANIFEST, list);
    return load(count ? manifest : MANIFEST, count ? image : files[0].data,
        count ? size : files[0].size, limits, out, d);
}

static int modules_expect(const char *label, const char *prefix, const TestModule *modules,
    unsigned count, BoatPluginStatus status, const char *file, int line, const char *message)
{
    BoatPluginVoyage out;
    BoatPluginDiagnostic d;
    BoatPluginStatus got = load_modules(prefix, modules, count, NULL, &out, &d);
    show(label, &d);
    CHECK(got == status && d.status == status);
    CHECK(!file || !strcmp(d.file, file));
    CHECK(line < 0 || d.line == line);
    CHECK(!message || strstr(d.message, message));
    CHECK(d.cost.leaked_bytes == 0);
    return 0;
}

static int require_modules(void)
{
    // Nested, cached and shared: one table per module within an evaluation.
    const TestModule chain[] = {
        { "c", "return { n = 0 }" },
        { "b", "local c = require('c'); c.n = c.n + 1; return { c = c }" },
        { "a",
            "local b, c = require('b'), require('c'); assert(b.c == c and c.n == 1)\n"
            "return { b = b }" },
        { "m.x", "return function() return 7 end" },
    };
    CHECK(!modules_expect("chain",
        "local a, b, c = require('a'), require('b'), require('c'); "
        "assert(a.b == b and b.c == c and require('c') == c and c.n == 1 and "
        "require('m.x')() == 7); ",
        chain, 4, BOAT_PLUGIN_OK, NULL, -1, NULL));
    // A module that returns nothing or nil is cached as true; any other value is returned as is.
    const TestModule kinds[] = { { "none", "local x = 1" }, { "nope", "return nil" },
        { "str", "return 'text'" }, { "num", "return 4.5" }, { "flag", "return false" } };
    CHECK(!modules_expect("kinds",
        "assert(require('none') == true and require('nope') == true and require('str') == 'text' "
        "and require('num') == 4.5 and require('flag') == false); ",
        kinds, 5, BOAT_PLUGIN_OK, NULL, -1, NULL));
    // Declared but never required, and an image that carries no modules at all.
    CHECK(!modules_expect("unused", "", chain, 4, BOAT_PLUGIN_OK, NULL, -1, NULL));
    // An image that carries only the entry is the evaluator's business (here: no require); a
    // manifest that declares no modules refuses such a package before evaluation.
    BoatPluginVoyageData bare;
    BoatPluginDiagnostic bare_d;
    BoatPluginImageFile solo = { "main.lua", 8, "assert(require == nil) return {}", 32 };
    char solo_image[128];
    size_t solo_size;
    CHECK(boat_plugin_image_pack(&solo, 1, solo_image, sizeof(solo_image), &solo_size));
    BoatPluginStatus solo_status = boat_plugin_lua_voyage(
        solo_image, solo_size, "main.lua", &boat_plugin_default_limits, &bare, &bare_d);
    CHECK(solo_status != BOAT_PLUGIN_SYNTAX || !strstr(bare_d.message, "malformed"));
    BoatPluginVoyage refused;
    CHECK(load(MANIFEST, solo_image, solo_size, NULL, &refused, &bare_d) == BOAT_PLUGIN_MANIFEST
        && strstr(bare_d.message, "declares no modules"));
    CHECK(
        !modules_expect("no package", "assert(package == nil and load == nil and dofile == nil); ",
            chain, 4, BOAT_PLUGIN_OK, NULL, -1, NULL));
    // Raw entry text still has no require.
    BoatPluginVoyage voyage;
    BoatPluginDiagnostic d;
    CHECK(load_source(variant("return {", "assert(require == nil) return {"), &voyage, &d)
        == BOAT_PLUGIN_OK);

    // Two evaluations of the same image share nothing.
    const TestModule state[] = { { "t", "return { x = nil }" } };
    for (int run = 0; run < 2; ++run)
        CHECK(!modules_expect("isolated",
            "local t = require('t'); assert(t.x == nil and require('t') == t); t.x = 1; ", state, 1,
            BOAT_PLUGIN_OK, NULL, -1, NULL));

    // Cycles, including a module that requires itself.
    const TestModule cycle[] = { { "a", "require('b')" }, { "b", "require('a')" } };
    CHECK(!modules_expect("cycle", "require('a'); ", cycle, 2, BOAT_PLUGIN_RUNTIME, "modules/b.lua",
        1, "module cycle: a -> b -> a"));
    const TestModule self[] = { { "a", "\nrequire('a')" } };
    CHECK(!modules_expect("self", "require('a'); ", self, 1, BOAT_PLUGIN_RUNTIME, "modules/a.lua",
        2, "module cycle: a -> a"));

    // Undeclared names, including the entry's own file name, and invalid names.
    CHECK(!modules_expect("missing", "require('zzz'); ", chain, 4, BOAT_PLUGIN_RUNTIME, "main.lua",
        -1, "module 'zzz' is not declared in the manifest"));
    CHECK(!modules_expect("entry name", "require('main.lua'); ", chain, 4, BOAT_PLUGIN_RUNTIME,
        "main.lua", -1, "not declared"));
    static const char *const invalid[] = { "'../a'", "'A'", "'/etc/passwd'", "''", "'a..b'",
        "'a.b.c.d'", "'a/b'", "'a\\0b'", "'modules/a.lua'", "5", "nil", "{}", "'a.b.c.d.e'" };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        char prefix[64];
        snprintf(prefix, sizeof(prefix), "require(%s); ", invalid[i]);
        CHECK(!modules_expect(
            invalid[i], prefix, chain, 4, BOAT_PLUGIN_RUNTIME, "main.lua", -1, "is invalid"));
    }

    // Errors name the module and its line.
    const TestModule syntax[] = { { "a", "local a = 1\nreturn )" } };
    CHECK(!modules_expect(
        "syntax", "require('a'); ", syntax, 1, BOAT_PLUGIN_SYNTAX, "modules/a.lua", 2, NULL));
    const TestModule nested_syntax[] = { { "m.b", "x = = 1" }, { "m", "return require('m.b')" } };
    CHECK(!modules_expect("nested syntax", "require('m'); ", nested_syntax, 2, BOAT_PLUGIN_SYNTAX,
        "modules/m/b.lua", 1, NULL));
    const TestModule fails[] = { { "a", "local x = nil\n\nreturn x.y" } };
    CHECK(!modules_expect(
        "runtime", "require('a'); ", fails, 1, BOAT_PLUGIN_RUNTIME, "modules/a.lua", 3, NULL));
    const TestModule later[] = { { "a", "return function()\n  error('late')\nend" } };
    CHECK(!modules_expect("late error", "require('a')(); ", later, 1, BOAT_PLUGIN_RUNTIME,
        "modules/a.lua", 2, "late"));
    return 0;
}

// Instructions and heap are per evaluation, so they add up across modules and apply to module
// functions the entry calls later.
static int require_budgets(void)
{
    const TestModule spin[] = { { "a", "while true do end" } };
    CHECK(!modules_expect("top-level spin", "require('a'); ", spin, 1, BOAT_PLUGIN_BUDGET,
        "modules/a.lua", 1, "budget"));
    const TestModule later[] = { { "a", "return function()\n  while true do end\nend" } };
    CHECK(!modules_expect("function spin", "require('a')(); ", later, 1, BOAT_PLUGIN_BUDGET,
        "modules/a.lua", 2, "budget"));
    // Each module alone is within budget; together they are not.
    const TestModule half[] = {
        { "a", "local n = 0; for i = 1, 300000 do n = n + i end" },
        { "b", "local n = 0; for i = 1, 300000 do n = n + i end" },
    };
    CHECK(!modules_expect("one half", "require('a'); ", half, 2, BOAT_PLUGIN_OK, NULL, -1, NULL));
    CHECK(!modules_expect("both halves", "require('a'); require('b'); ", half, 2,
        BOAT_PLUGIN_BUDGET, "modules/b.lua", 1, "budget"));
    // Heap: allocating in a module counts against the same limit as the entry.
    const TestModule heap[] = { { "a", "local t = {}; for i = 1, 400000 do t[i] = i end" } };
    BoatPluginVoyage out;
    BoatPluginDiagnostic d;
    CHECK(load_modules("require('a'); ", heap, 1, NULL, &out, &d) == BOAT_PLUGIN_MEMORY);
    CHECK(d.cost.leaked_bytes == 0 && d.cost.peak_bytes <= boat_plugin_default_limits.memory_bytes);
    BoatPluginLimits tight = boat_plugin_default_limits;
    tight.memory_bytes = 64 * 1024;
    const TestModule small[] = { { "a", "return string.rep('x', 70000)" } };
    CHECK(load_modules("require('a'); ", small, 1, &tight, &out, &d) == BOAT_PLUGIN_MEMORY);
    CHECK(d.cost.leaked_bytes == 0);
    return 0;
}

// A scene defined in a module decodes to the same data as the same scene written inline.
static int require_scene(void)
{
    static const char scene_manifest[]
        = "{\"id\": \"test.voyage\", \"name\": \"Test\", "
          "\"api\": 1, \"kind\": \"voyage\", \"entry\": \"main.lua\", \"location\": "
          "\"outer\", \"capabilities\": [\"voyage.define\", \"scene.define\"], "
          "\"state_version\": 1}";
    static const char SCENE[]
        = "{ version = 3, marina = { entrance = { x = 0, z = 170, width = 10 },\n"
          "  berths = { { id = 'slip', recipe = 'runabout', mooring = 'none', x = 12, z = 195,\n"
          "    heading = 1.5707963267948966, empty = true } } } }";
    char inline_entry[2048], module_text[2048];
    snprintf(inline_entry, sizeof(inline_entry), "return { scene = %s,", SCENE);
    snprintf(module_text, sizeof(module_text), "return %s", SCENE);
    const char *inline_source = variant("return {", inline_entry);
    BoatPluginVoyage inline_voyage, module_voyage;
    BoatPluginDiagnostic d;
    CHECK(load(scene_manifest, inline_source, strlen(inline_source), NULL, &inline_voyage, &d)
        == BOAT_PLUGIN_OK);
    CHECK(inline_voyage.has_scene && boat_scene_has_content(&inline_voyage.scene));
    const char *entry = variant("return {",
        "local scene = require('scene.eriksberg'); return { "
        "scene = scene,");
    BoatPluginImageFile files[2] = { { "main.lua", 8, entry, strlen(entry) },
        { "scene.eriksberg", 15, module_text, strlen(module_text) } };
    static char image[BOAT_PLUGIN_SOURCE_MAX];
    size_t size;
    CHECK(boat_plugin_image_pack(files, 2, image, sizeof(image), &size));
    static char module_manifest[1024];
    snprintf(module_manifest, sizeof(module_manifest), "%.*s, \"modules\": [\"scene.eriksberg\"]}",
        (int)strlen(scene_manifest) - 1, scene_manifest);
    CHECK(load(module_manifest, image, size, NULL, &module_voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(module_voyage.has_scene && module_voyage.scene_digest == inline_voyage.scene_digest);
    CHECK(!same_route(&module_voyage.route, &inline_voyage.route));
    return 0;
}

// The decoded shelters and arrival are open water of the outer map with room for the hull, and
// the start shelter is the location's spawn (as validate_boat_voyage requires of the route).
static int navigable_water(void)
{
    BoatPluginBundle bundle = boat_plugin_bundle(reference());
    BoatPluginVoyage voyage;
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_load_voyage(&bundle, NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    const BoatWorldDefinition *outer = boat_location(BOAT_LOCATION_OUTER);
    CHECK(!strcmp(voyage.manifest.location, "outer"));
    BoatWorldResources world;
    CHECK(boat_world_resources_init(&world, outer));
    const BoatVoyageRoute *route = &voyage.route;
    int failed = 0;
    if (route->shelters[0].position.x != outer->spawn.x
        || route->shelters[0].position.y != outer->spawn.y)
        failed = 1;
    for (unsigned i = 0; i < route->shelter_count; ++i)
        failed |= !boat_map_water(&world.map, route->shelters[i].position, 8);
    failed |= !boat_map_water(&world.map, route->arrival_centre, 20);
    boat_world_resources_destroy(&world);
    CHECK(!failed);
    return 0;
}

// GH4: a voyage package may return a tour: ordered stops with captions, a start anywhere and
// arrival only after every stop. Positions are open river water on the outer map.
#define TOUR_STOPS                                                                                 \
    "{ id = 'bridge', name = 'BRIDGE', caption = 'ALVSBORGSBRON, 1966', x = 650, z = -850,"        \
    "  heading = 1.33, radius = 150 },"                                                            \
    "{ id = 'shore', name = 'EAST SHORE', caption = 'THE OUTER FJORD', x = 3250, z = -2000,"       \
    "  heading = 0.86, radius = 200 },"                                                            \
    "{ id = 'end', name = 'LANGEDRAG', caption = 'JOURNEY\\'S END', x = 3600, z = -3370,"          \
    "  heading = 1.57, radius = 0 }"
#define TOUR_ARRIVAL "arrival = { x = 3595, z = -3370, radius = 75, max_speed = 6 }"

static const char TOUR[] = "return { tour = { stops = {" TOUR_STOPS "}, " TOUR_ARRIVAL " } }";

static int tours(void)
{
    BoatPluginVoyage tour;
    BoatPluginDiagnostic d;
    CHECK(load_source(TOUR, &tour, &d) == BOAT_PLUGIN_OK);
    const BoatVoyageRoute *route = &tour.route;
    CHECK(route->ordered && route->shelter_count == 3);
    CHECK(route->exposure.radius == 0 && route->weather_range == 0);
    CHECK(!strcmp(route->shelters[0].caption, "ALVSBORGSBRON, 1966"));
    CHECK(!strcmp(route->shelters[2].caption, "JOURNEY'S END"));
    BoatPluginVoyage copy;
    boat_plugin_voyage_copy(&copy, &tour);
    CHECK(copy.route.shelters[1].caption == copy.shelter_captions[1]);
    CHECK(copy.route.shelters[1].name == copy.shelter_names[1]);
    // Captions are display text: a caption edit is a rename, and it changes the digest.
    char edited[sizeof(TOUR)];
    snprintf(edited, sizeof(edited), "%s", TOUR);
    memcpy(strstr(edited, "THE OUTER FJORD"), "THE INNER FJORD", 15);
    BoatPluginVoyage renamed;
    CHECK(load_source(edited, &renamed, &d) == BOAT_PLUGIN_OK);
    CHECK(renamed.digest != tour.digest);
    CHECK(boat_plugin_classify(&tour, &renamed) == BOAT_PLUGIN_RENAMED);
    // A destination voyage's reference still decodes without captions.
    BoatPluginBundle bundle = boat_plugin_bundle(reference());
    BoatPluginVoyage voyage;
    CHECK(boat_plugin_load_voyage(&bundle, NULL, &voyage, &d) == BOAT_PLUGIN_OK);
    CHECK(!voyage.route.ordered && voyage.route.shelters[0].caption == NULL);

    // Staging: open water, and the start need not be the location's spawn.
    const BoatWorldDefinition *outer = boat_location(BOAT_LOCATION_OUTER);
    BoatWorldResources world;
    CHECK(boat_world_resources_init(&world, outer));
    BoatPluginStatus staged = boat_plugin_check_location(&tour, outer, &world.map, &d);
    show("tour staging", &d);
    char aground[sizeof(TOUR) + 16];
    snprintf(aground, sizeof(aground), "%s", TOUR);
    char *x = strstr(aground, "x = 3250");
    memcpy(x, "x = 9250", 8);
    BoatPluginVoyage land;
    BoatPluginStatus loaded = load_source(aground, &land, &d);
    BoatPluginStatus land_staged = loaded == BOAT_PLUGIN_OK
        ? boat_plugin_check_location(&land, outer, &world.map, &d)
        : loaded;
    bool land_field = !strcmp(d.field, "tour.stops[2]");
    boat_world_resources_destroy(&world);
    CHECK(staged == BOAT_PLUGIN_OK);
    CHECK(land_staged == BOAT_PLUGIN_SCHEMA && land_field);

    // Ordered progress: a later stop does not count before the earlier one, and arrival needs
    // every stop before the last.
    BoatVoyage v;
    BoatVoyageEvents events;
    boat_voyage_start(&v, route, 0);
    CHECK(boat_voyage_next(&v) == 1);
    CHECK(boat_voyage_target(&v).x == 3250);
    boat_voyage_step_events(&v, (BoatVec2) { 3595, -3370 }, (BoatVec2) { 0 }, 1, &events);
    CHECK(!v.arrived && v.shelter == 0 && events.count == 0);
    boat_voyage_step_events(&v, (BoatVec2) { 3250, -2000 }, (BoatVec2) { 0 }, 2, &events);
    CHECK(v.shelter == 1 && events.count == 1 && events.items[0].kind == BOAT_VOYAGE_SHELTER);
    CHECK(boat_voyage_next(&v) == 2);
    CHECK(boat_voyage_target(&v).x == 3595);
    boat_voyage_step_events(&v, (BoatVec2) { 3595, -3370 }, (BoatVec2) { 10, 0 }, 3, &events);
    CHECK(!v.arrived && v.too_fast);
    boat_voyage_step_events(&v, (BoatVec2) { 3595, -3370 }, (BoatVec2) { 1, 0 }, 4, &events);
    CHECK(
        v.arrived && v.shelter == 2 && events.items[events.count - 1].kind == BOAT_VOYAGE_ARRIVED);
    // A recovery returns to the last stop passed.
    boat_voyage_start(&v, route, 0);
    boat_voyage_step(&v, (BoatVec2) { 650, -850 }, (BoatVec2) { 0 }, 1);
    Boat boat = { 0 };
    boat_voyage_recover(&v, &boat, 2);
    CHECK(v.shelter == 0 && boat.position.x == 650 && boat.heading == 1.33f);

    // The worker's wire carries the tour and its captions.
    static BoatPluginDecoded decoded, back;
    static unsigned char wire[sizeof(BoatPluginDecoded)];
    memset(&decoded, 0, sizeof(decoded));
    decoded.kind = BOAT_PLUGIN_KIND_VOYAGE;
    memcpy(decoded.manifest, MANIFEST, sizeof(MANIFEST) - 1);
    decoded.manifest_size = sizeof(MANIFEST) - 1;
    memcpy(decoded.source, TOUR, sizeof(TOUR) - 1);
    decoded.source_size = sizeof(TOUR) - 1;
    CHECK(boat_plugin_lua_voyage(
              TOUR, sizeof(TOUR) - 1, "@main.lua", &boat_plugin_default_limits, &decoded.voyage, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_parse_manifest(MANIFEST, sizeof(MANIFEST) - 1, NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    size_t encoded;
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));
    static BoatPluginRevision revision;
    CHECK(boat_plugin_decoded_revision(&back, &revision, &d));
    CHECK(revision.voyage.digest == tour.digest && revision.voyage.route.ordered);
    CHECK(!strcmp(revision.voyage.route.shelters[1].caption, "THE OUTER FJORD"));

    static const struct {
        const char *source, *field;
    } invalid[] = {
        { "return { voyage = {}, tour = { stops = {" TOUR_STOPS "}, " TOUR_ARRIVAL " } }", "tour" },
        { "return { tour = { stops = {" TOUR_STOPS "}, " TOUR_ARRIVAL ", weather_range = 0 } }",
            "tour.weather_range" },
        { "return { tour = { stops = { { id = 'a', name = 'A', caption = 'A', x = 650, z = -850,"
          " heading = 0, radius = 9 }, { id = 'b', name = 'B', caption = 'B', x = 3600,"
          " z = -3370, heading = 0, radius = 0 } }, " TOUR_ARRIVAL " } }",
            "tour.stops" },
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        if (expect(
                invalid[i].field, NULL, invalid[i].source, BOAT_PLUGIN_SCHEMA, invalid[i].field, 0))
            return 1;
    static const struct {
        const char *from, *to, *field;
    } edits[] = {
        { "caption = 'THE OUTER FJORD', ", "", "tour.stops[2].caption" },
        { "'THE OUTER FJORD'", "'SAY \"HI\"'", "tour.stops[2].caption" },
        { "'THE OUTER FJORD'", "' PADDED'", "tour.stops[2].caption" },
        { "'THE OUTER FJORD'", "'0123456789012345678901234567890123456789012345678'",
            "tour.stops[2].caption" },
        { "heading = 1.57, radius = 0", "heading = 1.57, radius = 5", "tour.stops[3].radius" },
        { "x = 3595", "x = 3000", "tour.stops[3]" },
    };
    for (size_t i = 0; i < sizeof(edits) / sizeof(edits[0]); ++i) {
        char source[sizeof(TOUR) + 64];
        const char *at = strstr(TOUR, edits[i].from);
        CHECK(at);
        snprintf(source, sizeof(source), "%.*s%s%s", (int)(at - TOUR), TOUR, edits[i].to,
            at + strlen(edits[i].from));
        if (expect(edits[i].field, NULL, source, BOAT_PLUGIN_SCHEMA, edits[i].field, 0))
            return 1;
    }
    // Up to 32 stops; 33 is too many.
    static char many[BOAT_PLUGIN_SOURCE_MAX];
    for (unsigned count = 32; count <= 33; ++count) {
        int n = snprintf(many, sizeof(many), "return { tour = { stops = {");
        for (unsigned i = 0; i < count; ++i)
            n += snprintf(many + n, sizeof(many) - (size_t)n,
                "{ id = 's%u', name = 'S%u', caption = 'STOP %u', x = %s, heading = 0,"
                " radius = %s },",
                i, i, i, i + 1 < count ? "650, z = -850" : "3600, z = -3370",
                i + 1 < count ? "9" : "0");
        snprintf(many + n, sizeof(many) - (size_t)n, "}, " TOUR_ARRIVAL " } }");
        BoatPluginVoyage out;
        BoatPluginStatus status = load_source(many, &out, &d);
        show("many stops", &d);
        CHECK(count == 32 ? status == BOAT_PLUGIN_OK && out.route.shelter_count == 32
                          : status == BOAT_PLUGIN_SCHEMA && !strcmp(d.field, "tour.stops"));
    }
    return 0;
}

// S1a: scene.work sites decode only in free packages, survive the staging wire and run the
// cargo site survey against the compiled map at staging.
#define WORK_MANIFEST(location)                                                                    \
    "{\"id\": \"test.work\", \"name\": \"Work\", \"api\": 1, \"kind\": \"free\", \"entry\": "      \
    "\"main.lua\", \"location\": \"" location "\", \"capabilities\": [\"free.define\", "           \
    "\"scene.define\"], \"state_version\": 1}"
#define WORK_SITE(id, x, z)                                                                        \
    "{ id = '" id "', preset = 'service_platform', cargo = 'crate', x = " #x ", z = " #z           \
    ", heading = 0 }"
#define RECEIVING_SITE(id, x, z, heading)                                                          \
    "{ id = '" id "', preset = 'receiving_platform', cargo = 'crate', x = " #x ", z = " #z         \
    ", heading = " #heading " }"

static BoatPluginStatus load_work(
    const char *manifest, const char *sites, BoatPluginFree *out, BoatPluginDiagnostic *d)
{
    static char source[2048];
    snprintf(source, sizeof(source),
        "return { free = { version = 1, scene = { version = 3, work = %s } } }", sites);
    BoatPluginBundle bundle = { manifest, strlen(manifest), source, strlen(source) };
    return boat_plugin_load_free(&bundle, NULL, out, d);
}

static int work_sites(void)
{
    static BoatPluginFree free;
    static BoatPluginDecoded decoded, back;
    static BoatPluginRevision revision;
    static unsigned char wire[32768];
    BoatPluginDiagnostic d;
    BoatPluginFiles files;
    CHECK(boat_plugin_read("plugins/outer-work", NULL, &files, &d) == BOAT_PLUGIN_OK);
    BoatPluginBundle bundle = boat_plugin_bundle(&files);
    CHECK(boat_plugin_load_free(&bundle, NULL, &free, &d) == BOAT_PLUGIN_OK);
    CHECK(free.has_scene && free.scene.work_present && free.scene.work_count == 4);
    CHECK(free.scene.work_boat == BOAT_SCENE_WORKBOAT_FLAT_DECK);
    // F3: the bundled package states the same feedback texts the sandbox shows natively.
    CHECK(!strcmp(free.scene.work_notice[BOAT_SCENE_NOTICE_DELIVERED],
        "Crate delivered. It stays counted, even if moved again."));
    CHECK(!strcmp(free.scene.work_notice[BOAT_SCENE_NOTICE_BUILT], "{site} built."));
    CHECK(!strcmp(free.scene.work_notice[BOAT_SCENE_NOTICE_SUPPLIED],
        "Supplies used. Next crate waits on the {site} pad."));
    CHECK(!strcmp(
        free.scene.work_notice[BOAT_SCENE_NOTICE_RETURNED], "Crate returned to the {site} pad."));
    CHECK(free.manifest.objective && !free.manifest.timers);
    const BoatSceneWorkSite *site = &free.scene.work[0];
    CHECK(!strcmp(site->id, "eriksberg") && site->x == 10 && site->z == 245 && site->heading == 0);
    CHECK(
        site->preset == BOAT_SCENE_WORK_SERVICE_PLATFORM && site->cargo == BOAT_SCENE_CARGO_CRATE);
    const BoatSceneWorkSite *landing = &free.scene.work[1];
    CHECK(!strcmp(landing->id, "landing") && landing->x == -105 && landing->z == 0);
    CHECK(landing->heading == -.45f && landing->preset == BOAT_SCENE_WORK_RECEIVING_PLATFORM);
    CHECK(!site->hidden && !landing->hidden && free.scene.work[2].hidden);
    CHECK(!strcmp(free.scene.work[2].id, "landing_quay"));
    // S1d: the jetty, a hidden receiver 120 m east of the quay, built with it.
    const BoatSceneWorkSite *jetty = &free.scene.work[3];
    CHECK(!strcmp(jetty->id, "jetty") && jetty->x == -245 && jetty->z == 10 && jetty->hidden);
    CHECK(jetty->heading == -1.57f && jetty->preset == BOAT_SCENE_WORK_RECEIVING_PLATFORM);
    // Absent subsystems keep their compiled defaults; only work is authored.
    CHECK(!free.scene.berths_present && !free.scene.modules_present && !free.scene.traffic_present);

    decoded.kind = BOAT_PLUGIN_KIND_FREE;
    memcpy(decoded.manifest, files.manifest, files.manifest_size);
    decoded.manifest_size = files.manifest_size;
    memcpy(decoded.source, files.source, files.source_size);
    decoded.source_size = files.source_size;
    CHECK(boat_plugin_lua_free(files.source, files.source_size, "@main.lua",
              &boat_plugin_default_limits, &decoded.free, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_parse_manifest(files.manifest, files.manifest_size, NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    size_t encoded;
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));
    CHECK(boat_plugin_decoded_revision(&back, &revision, &d));
    CHECK(revision.free.scene_digest == free.scene_digest);
    CHECK(!memcmp(revision.free.scene.work, free.scene.work, 4 * sizeof(*site)));
    CHECK(!memcmp(
        revision.free.scene.work_notice, free.scene.work_notice, sizeof(free.scene.work_notice)));
    CHECK(back.free.callbacks && revision.free.manifest.objective);
    // An explicit hidden = false keeps the S1b digest; hiding a site changes it.
    BoatSceneDefinition shown = free.scene;
    shown.work[2].hidden = false;
    CHECK(boat_scene_digest(&shown) != free.scene_digest);
    BoatSceneDefinition without = free.scene;
    without.work_present = false;
    without.work_count = 0;
    CHECK(boat_scene_digest(&without) != free.scene_digest);

    struct {
        const char *sites, *field;
    } invalid[] = { { "{ sites = {} }", "scene.work.sites" }, { "{}", "scene.work.sites" },
        { "{ sites = {" WORK_SITE("a", 10, 245) "}, extra = 1 }", "scene.work" },
        { "{ sites = { { id = 'a', preset = 'gantry', cargo = 'crate', x = 10, z = 245, "
          "heading = 0 } } }",
            "scene.work.sites[1].preset" },
        { "{ sites = { { id = 'a', preset = 'service_platform', cargo = 'barrel', x = 10, "
          "z = 245, heading = 0 } } }",
            "scene.work.sites[1].cargo" },
        { "{ sites = { { id = 'a', preset = 'service_platform', cargo = 'crate', x = 10, "
          "z = 245, heading = 0, turn = 1 } } }",
            "scene.work.sites[1]" },
        { "{ sites = { { id = 'a', preset = 'service_platform', cargo = 'crate', x = 10, "
          "z = 245 } } }",
            "scene.work.sites[1].heading" },
        { "{ sites = { { id = 'a', preset = 'service_platform', cargo = 'crate', x = 10, "
          "z = 245, heading = 7 } } }",
            "scene.work.sites[1].heading" },
        { "{ sites = {" RECEIVING_SITE("a", 10, 245, 0) "} }", "scene.work.sites" },
        { "{ sites = { { id = 'a', preset = 'service_platform', cargo = 'crate', x = 10, "
          "z = 245, heading = 0, hidden = 1 } } }",
            "scene.work.sites[1].hidden" },
        { "{ sites = { { id = 'a', preset = 'service_platform', cargo = 'crate', x = 10, "
          "z = 245, heading = 0, hidden = true } } }",
            "scene.work.sites" },
        { "{ sites = {" WORK_SITE("Bad", 10, 245) "} }", "scene.work.sites[1].id" },
        { "{ sites = {" WORK_SITE("a", 10, 245) "," WORK_SITE("a", -105, 0) "} }",
            "scene.work.sites[2].id" },
        { "{ sites = {" WORK_SITE("a", 1, 1) "," WORK_SITE("b", 2, 2) "," WORK_SITE(
              "c", 3, 3) "," WORK_SITE("d", 4, 4) "," WORK_SITE("e", 5, 5) "," WORK_SITE("f", 6,
              6) "," WORK_SITE("g", 7, 7) "," WORK_SITE("h", 8, 8) "," WORK_SITE("i", 9,
              9) "," WORK_SITE("j", 10, 10) "," WORK_SITE("k", 11, 11) "," WORK_SITE("l", 12,
              12) "," WORK_SITE("m", 13, 13) "} }",
            "scene.work.sites" },
        { "{ notices = { delivered = '100% done' }, sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.notices" },
        { "{ notices = { supplied = '{x}' }, sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.notices" },
        { "{ notices = { built = '' }, sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.notices" },
        { "{ notices = { nope = 'a' }, sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.notices" } };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        CHECK(load_work(WORK_MANIFEST("outer"), invalid[i].sites, &free, &d) == BOAT_PLUGIN_SCHEMA);
        show("work", &d);
        CHECK(!strncmp(d.field, invalid[i].field, strlen(invalid[i].field)));
    }
    // A valid token template loads and changes the digest; absent notices do not.
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ notices = { built = '{site} is up.' }, sites = {" WORK_SITE("a", 10, 245) "} }",
              &free, &d)
        == BOAT_PLUGIN_OK);
    show("work notice", &d);
    CHECK(!strcmp(free.scene.work_notice[BOAT_SCENE_NOTICE_BUILT], "{site} is up."));
    BoatSceneDefinition plain = free.scene;
    memset(plain.work_notice, 0, sizeof(plain.work_notice));
    CHECK(boat_scene_digest(&free.scene) != boat_scene_digest(&plain));
    // The optional workboat preset must name a registered native boat.
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ boat = 'nope', sites = {" WORK_SITE("a", 10, 245) "} }", &free, &d)
        == BOAT_PLUGIN_SCHEMA);
    show("workboat", &d);
    CHECK(!strcmp(d.field, "scene.work.boat") && strstr(d.message, "registered workboat preset"));
    // CL1a: plugin-declared boat catalogue with validated handling ranges and wire round-trip.
    const char *boats_work
        = "{ boat = 'skiff', boats = {"
          "{ id = 'skiff', model = 'skiff', engines = 1,"
          "  hull = { 70, 120, 118 }, name = 'LILLA',"
          "  handling = { thrust = 2.05, yaw_inertia = 1.5,"
          "    support_fore = 1.55, support_across = 0.72,"
          "    pitch_inertia = 1.25, roll_inertia = 0.28,"
          "    engine_arm = 2.05, drag_linear = 0.26, drag_quadratic = 0.032,"
          "    planing = false, lateral_grip = 0.85, max_engine_angle = 0.68,"
          "    wake_scale = 0.35, precision_speed = 1.8 } },"
          "{ id = 'flat_deck', model = 'flat_deck',"
          "  cargo_deck = { x = 1.3, y = 0.75, z = 1.9 },"
          "  berth = { left = -0.6, right = 2.4, front = -3.5, back = 5.0 },"
          "  handling = { thrust = 3.1, planing = { enter = 7.0, exit = 5.5 } } }"
          "}, sites = {" WORK_SITE("a", 10, 245) "} }";
    CHECK(load_work(WORK_MANIFEST("outer"), boats_work, &free, &d) == BOAT_PLUGIN_OK);
    CHECK(free.scene.work_boats[0].response == 0);
    BoatSceneDefinition quick = free.scene;
    quick.work_boats[0].response = 2;
    CHECK(boat_scene_work_digest(&quick) != boat_scene_work_digest(&free.scene));
    BoatPluginFree answers;
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ boats = { { id = 'a', model = 'skiff', handling = { response = 2,"
              " max_engine_angle = .2 } } }, sites = {" WORK_SITE("a", 10, 245) "} }",
              &answers, &d)
        == BOAT_PLUGIN_OK);
    CHECK(answers.scene.work_boats[0].response == 2);
    CHECK(free.scene.work_boat_count == 2 && free.scene.work_boat_start == 0);
    CHECK(!strcmp(free.scene.work_boats[0].id, "skiff")
        && free.scene.work_boats[0].model == BOAT_SCENE_WORK_MODEL_SKIFF
        && free.scene.work_boats[0].engines == 1
        && free.scene.work_boats[0].planing_mode == BOAT_SCENE_PLANING_DISPLACEMENT
        && !free.scene.work_boats[0].has_deck);
    CHECK(!strcmp(free.scene.work_boats[1].id, "flat_deck") && free.scene.work_boats[1].has_deck
        && free.scene.work_boats[1].has_berth
        && free.scene.work_boats[1].planing_mode == BOAT_SCENE_PLANING_ENABLED
        && fabsf(free.scene.work_boats[1].planing_enter - 7.0f) < .001f);
    // Cosmetic boat color/name edits change scene_digest but keep work_digest stable.
    BoatSceneDefinition repainted = free.scene;
    repainted.work_boats[0].hull_color = (BoatColor) { 180, 70, 55, 255 };
    CHECK(boat_scene_digest(&repainted) != boat_scene_digest(&free.scene));
    CHECK(boat_scene_work_digest(&repainted) == boat_scene_work_digest(&free.scene));
    // Round-trip scene.work.boats through the staging wire.
    {
        char lua_src[2048];
        snprintf(lua_src, sizeof(lua_src),
            "return { free = { version = 1, scene = { version = 3, work = %s } } }", boats_work);
        BoatPluginDecoded bdec = { .kind = BOAT_PLUGIN_KIND_FREE };
        BoatPluginDecoded bback = { 0 };
        BoatPluginRevision brev = { 0 };
        const char *wm = WORK_MANIFEST("outer");
        bdec.manifest_size = strlen(wm);
        memcpy(bdec.manifest, wm, bdec.manifest_size);
        bdec.source_size = strlen(lua_src);
        memcpy(bdec.source, lua_src, bdec.source_size);
        CHECK(boat_plugin_parse_manifest(wm, bdec.manifest_size, NULL, &bdec.parsed, &d)
            == BOAT_PLUGIN_OK);
        CHECK(boat_plugin_lua_free(lua_src, bdec.source_size, "main.lua",
                  &boat_plugin_default_limits, &bdec.free, &d)
            == BOAT_PLUGIN_OK);
        size_t bencoded;
        CHECK(boat_plugin_wire_encode(&bdec, wire, sizeof(wire), &bencoded));
        CHECK(boat_plugin_wire_decode(wire, bencoded, &bback, &d));
        CHECK(boat_plugin_decoded_revision(&bback, &brev, &d));
        CHECK(brev.free.scene_digest == free.scene_digest);
        CHECK(brev.free.scene.work_boat_count == 2 && brev.free.scene.work_boat_start == 0);
        CHECK(!strcmp(brev.free.scene.work_boats[0].name, "LILLA")
            && brev.free.scene.work_boats[0].engines == 1);
    }
    struct {
        const char *work, *field;
    } bad_boats[] = {
        { "{ boats = {}, sites = {" WORK_SITE("a", 10, 245) "} }", "scene.work.boats" },
        { "{ boat = 'missing', boats = { { id = 'skiff', model = 'skiff' } }, sites = {" WORK_SITE(
              "a", 10, 245) "} }",
            "scene.work.boat" },
        { "{ boats = { { id = 'a', model = 'hovercraft' } }, sites = {" WORK_SITE(
              "a", 10, 245) "} }",
            "scene.work.boats[1].model" },
        { "{ boats = { { id = 'a', model = 'skiff' }, { id = 'a', model = 'flat_deck' } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[2].id" },
        { "{ boats = { { id = 'a', model = 'skiff', engines = 3 } }, sites = {" WORK_SITE(
              "a", 10, 245) "} }",
            "scene.work.boats[1].engines" },
        { "{ boats = { { id = 'a', model = 'skiff', handling = { thrust = 50 } } }, sites = "
          "{" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].handling.thrust" },
        { "{ boats = { { id = 'a', model = 'skiff', handling = { support_fore = 3.0 } } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].handling.support_fore" },
        { "{ boats = { { id = 'a', model = 'skiff', handling = { support_across = 1.5 } } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].handling.support_across" },
        { "{ boats = { { id = 'a', model = 'skiff',"
          " handling = { planing = { enter = 5, exit = 6 } } } }, sites = {" WORK_SITE(
              "a", 10, 245) "} }",
            "scene.work.boats[1].handling.planing" },
        { "{ boats = { { id = 'a', model = 'skiff', handling = { precision_speed = 9 } } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].handling.precision_speed" },
        { "{ boats = { { id = 'a', model = 'skiff', handling = { response = 3 } } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].handling.response" },
        { "{ boats = { { id = 'a', model = 'skiff', handling = { max_engine_angle = .19 } } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].handling.max_engine_angle" },
        { "{ boats = { { id = 'a', model = 'skiff', cargo_deck = { x = 1.5, y = 0.7, z = 1.0 } } },"
          " sites = {" WORK_SITE("a", 10, 245) "} }",
            "scene.work.boats[1].cargo_deck.x" },
    };
    for (unsigned i = 0; i < sizeof(bad_boats) / sizeof(bad_boats[0]); ++i) {
        CHECK(
            load_work(WORK_MANIFEST("outer"), bad_boats[i].work, &free, &d) == BOAT_PLUGIN_SCHEMA);
        show("bad boat", &d);
        CHECK(!strcmp(d.field, bad_boats[i].field));
    }
    // CL1b: non-crane "quay" preset (cargo optional, defaults to parcel) starts without a crane.
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ sites = { { id = 'home', preset = 'quay', x = 10, z = 245, heading = 0 },"
              "  { id = 'pier', preset = 'quay', cargo = 'parcel', x = -105, z = 0,"
              "    heading = -0.45 } } }",
              &free, &d)
        == BOAT_PLUGIN_OK);
    CHECK(free.scene.work_count == 2 && free.scene.work[0].preset == BOAT_SCENE_WORK_QUAY
        && free.scene.work[0].cargo == BOAT_SCENE_CARGO_PARCEL
        && free.scene.work[1].preset == BOAT_SCENE_WORK_QUAY
        && free.scene.work[1].cargo == BOAT_SCENE_CARGO_PARCEL);
    // Voyages, races and matches cannot author work sites in S1a.
    const char *voyage = variant("return {",
        "return { scene = { version = 3, work = { sites = {" WORK_SITE("a", 10, 245) "} } },");
    CHECK(expect("voyage work",
              "{\"id\": \"test.voyage\", \"name\": \"Test\", \"api\": 1, "
              "\"kind\": \"voyage\", \"entry\": \"main.lua\", \"location\": "
              "\"outer\", \"capabilities\": [\"voyage.define\", "
              "\"scene.define\"], \"state_version\": 1}",
              voyage, BOAT_PLUGIN_SCHEMA, "scene.work", -1)
        == 0);

    // Staging runs the site survey on the compiled map.
    const BoatWorldDefinition *outer = boat_location(BOAT_LOCATION_OUTER);
    BoatWorldResources world;
    CHECK(boat_world_resources_init(&world, outer));
    int failed = 0;
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ sites = {" WORK_SITE("eriksberg", 10, 245) "," RECEIVING_SITE(
                  "west", -105, 0, 2.5) "} }",
              &free, &d)
        == BOAT_PLUGIN_OK);
    failed |= boat_plugin_free_check_location(&free, outer, &world.map, &d) != BOAT_PLUGIN_OK;
    show("two sites", &d);
    // Beside the first site, separate facing the same way but overlapping once turned.
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ sites = {" WORK_SITE("eriksberg", 10, 245) "," RECEIVING_SITE(
                  "turned", 24.5, 245, 1.5707964) "} }",
              &free, &d)
        == BOAT_PLUGIN_OK);
    failed |= boat_plugin_free_check_location(&free, outer, &world.map, &d) != BOAT_PLUGIN_SCHEMA
        || strcmp(d.field, "scene.work.sites[2]") || !strstr(d.message, "overlaps");
    show("turned overlap", &d);
    CHECK(load_work(WORK_MANIFEST("outer"),
              "{ sites = {" WORK_SITE("eriksberg", 10, 245) "," WORK_SITE("near", 20, 250) "} }",
              &free, &d)
        == BOAT_PLUGIN_OK);
    failed |= boat_plugin_free_check_location(&free, outer, &world.map, &d) != BOAT_PLUGIN_SCHEMA
        || strcmp(d.field, "scene.work.sites[2]") || !strstr(d.message, "overlaps");
    show("overlapping sites", &d);
    // The first map point north of the site that is not open water: the envelope reaches land.
    float shore = 245;
    while (shore < 2000 && boat_map_water(&world.map, (BoatVec2) { 10, shore }, 0))
        shore += 1;
    char land[256];
    snprintf(land, sizeof(land),
        "{ sites = { { id = 'shore', preset = 'service_platform', "
        "cargo = 'crate', x = 10, z = %.0f, heading = 0 } } }",
        shore - 2);
    CHECK(shore < 2000);
    CHECK(load_work(WORK_MANIFEST("outer"), land, &free, &d) == BOAT_PLUGIN_OK);
    failed |= boat_plugin_free_check_location(&free, outer, &world.map, &d) != BOAT_PLUGIN_SCHEMA
        || strcmp(d.field, "scene.work.sites[1]") || !strstr(d.message, "not clear");
    show("shore site", &d);
    snprintf(land, sizeof(land),
        "{ sites = { { id = 'spawn', preset = 'service_platform', "
        "cargo = 'crate', x = %.3f, z = %.3f, heading = 0 } } }",
        outer->spawn.x, outer->spawn.y);
    CHECK(load_work(WORK_MANIFEST("outer"), land, &free, &d) == BOAT_PLUGIN_OK);
    failed |= boat_plugin_free_check_location(&free, outer, &world.map, &d) != BOAT_PLUGIN_SCHEMA
        || !strstr(d.message, "spawn");
    show("spawn site", &d);
    boat_world_resources_destroy(&world);
    CHECK(!failed);

    const BoatWorldDefinition *basin = boat_location(BOAT_LOCATION_BASIN);
    CHECK(boat_world_resources_init(&world, basin));
    // S1a: the basin has no map, so staging only checks the walls, not the map survey.
    BoatPluginFiles basin_files;
    CHECK(boat_plugin_read("plugins/basin-work", NULL, &basin_files, &d) == BOAT_PLUGIN_OK);
    BoatPluginBundle basin_bundle = boat_plugin_bundle(&basin_files);
    CHECK(boat_plugin_load_free(&basin_bundle, NULL, &free, &d) == BOAT_PLUGIN_OK);
    failed = boat_plugin_free_check_location(&free, basin, NULL, &d) != BOAT_PLUGIN_OK;
    show("basin work", &d);
    // A site outside the walls fails the bounds check with its own diagnostic.
    free.scene.work[0].x = 5000;
    failed |= boat_plugin_free_check_location(&free, basin, NULL, &d) != BOAT_PLUGIN_SCHEMA
        || strncmp(d.field, "scene.work.sites[1]", strlen("scene.work.sites[1]"));
    show("basin edge", &d);
    boat_world_resources_destroy(&world);
    CHECK(!failed);
    return 0;
}

// S1c: a free package's job. objective.hud follows scene.define, needs both callbacks and work
// sites; the init probe runs at staging. Other free grants stay rejected.
#define JOB_MANIFEST(capabilities)                                                                 \
    "{\"id\": \"test.job\", \"name\": \"Job\", \"api\": 1, \"kind\": \"free\", \"entry\": "        \
    "\"main.lua\", \"location\": \"outer\", \"capabilities\": [" capabilities                      \
    "], \"state_version\": 1}"
#define JOB_GRANT "\"free.define\", \"scene.define\", \"objective.hud\""
#define JOB_CALLBACKS                                                                              \
    "init = function(c) return {}, {} end, update = function(c, s) return s, {} end,"
#define JOB_WORK "work = { sites = {" WORK_SITE("a", 10, 245) "} }"

static int free_objective(void)
{
    static BoatPluginFree free;
    BoatPluginDiagnostic d;
    static const struct {
        const char *manifest, *source;
        BoatPluginStatus status;
        const char *field;
    } cases[] = {
        { JOB_MANIFEST(JOB_GRANT),
            "return { " JOB_CALLBACKS " free = { version = 1, scene = { version = 3, " JOB_WORK
            " } } }",
            BOAT_PLUGIN_OK, "" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { free = { version = 1, scene = { version = 3, " JOB_WORK " } } }",
            BOAT_PLUGIN_SCHEMA, "init/update" },
        { JOB_MANIFEST("\"free.define\", \"scene.define\""),
            "return { " JOB_CALLBACKS " free = { version = 1, scene = { version = 3, " JOB_WORK
            " } } }",
            BOAT_PLUGIN_SCHEMA, "init/update" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { init = function() end, update = 1, free = { version = 1, scene = { "
            "version = 3, " JOB_WORK " } } }",
            BOAT_PLUGIN_SCHEMA, "init/update" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { " JOB_CALLBACKS " free = { version = 1, scene = { version = 3 } } }",
            BOAT_PLUGIN_SCHEMA, "init/update" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { " JOB_CALLBACKS " migrate = function(c, s) return s, {} end, free = { "
            "version = 1, scene = { version = 3, " JOB_WORK " } } }",
            BOAT_PLUGIN_OK, "" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { " JOB_CALLBACKS " migrate = 1, free = { version = 1, scene = { "
            "version = 3, " JOB_WORK " } } }",
            BOAT_PLUGIN_SCHEMA, "migrate" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { migrate = function(c, s) return s, {} end, free = { version = 1, scene = { "
            "version = 3, " JOB_WORK " } } }",
            BOAT_PLUGIN_SCHEMA, "migrate" },
        // P5a: objective.hud may follow free.define directly, but then needs marks.
        { JOB_MANIFEST("\"free.define\", \"objective.hud\""),
            "return { " JOB_CALLBACKS " free = { version = 1 } }", BOAT_PLUGIN_SCHEMA,
            "init/update" },
        { JOB_MANIFEST("\"free.define\", \"objective.hud\", \"scene.define\""), "return {}",
            BOAT_PLUGIN_MANIFEST, "capabilities[3]" },
        { JOB_MANIFEST(JOB_GRANT ", \"objective.timers\""), "return {}", BOAT_PLUGIN_MANIFEST,
            "capabilities[4]" },
        { JOB_MANIFEST(JOB_GRANT ", \"music.define\", \"music.control\", \"extra\""), "return {}",
            BOAT_PLUGIN_MANIFEST, "capabilities" },
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        BoatPluginBundle bundle = { cases[i].manifest, strlen(cases[i].manifest), cases[i].source,
            strlen(cases[i].source) };
        BoatPluginStatus status = boat_plugin_load_free(&bundle, NULL, &free, &d);
        show("free objective", &d);
        CHECK(status == cases[i].status);
        CHECK(status == BOAT_PLUGIN_OK || !strcmp(d.field, cases[i].field));
        CHECK(status != BOAT_PLUGIN_OK || free.manifest.objective);
    }
    // SV1i: the optional migrate callback is recorded, and absent otherwise.
    for (unsigned migrates = 0; migrates < 2; ++migrates) {
        char source[512];
        snprintf(source, sizeof(source),
            "return { " JOB_CALLBACKS " %s free = { version = 1, scene = { version = 3, " JOB_WORK
            " } } }",
            migrates ? "migrate = function(c, s) return s, {} end," : "");
        const char *manifest = JOB_MANIFEST(JOB_GRANT);
        BoatPluginBundle bundle = { manifest, strlen(manifest), source, strlen(source) };
        CHECK(boat_plugin_load_free(&bundle, NULL, &free, &d) == BOAT_PLUGIN_OK);
        CHECK(free.migrates == (migrates != 0));
    }
    // Races and matches keep their single optional scene grant.
    BoatPluginManifest manifest;
    const char *race = "{\"id\": \"test.race\", \"name\": \"R\", \"api\": 1, \"kind\": \"race\", "
                       "\"entry\": \"main.lua\", \"location\": \"outer\", \"capabilities\": "
                       "[\"race.define\", \"scene.define\", \"objective.hud\"], "
                       "\"state_version\": 1}";
    CHECK(boat_plugin_parse_manifest(race, strlen(race), NULL, &manifest, &d)
        == BOAT_PLUGIN_MANIFEST);
    return 0;
}

#define VILLAGE_MANIFEST                                                                           \
    "{ \"id\": \"test.village\", \"name\": \"Village\", \"api\": 1, \"kind\": \"free\", "          \
    "\"entry\": \"main.lua\", \"location\": \"archipelago\", \"capabilities\": "                   \
    "[\"free.define\", \"objective.places\"], \"state_version\": 1 }"

#define CAST_SPOT "place = 'A', x = 1, y = 2, z = 3, heading = 270"
#define CAST_BOX "{ 0, 1, 0, .5, .25, .5, { 1, 2, 3 }, 90 }"

#define CAST_CROSS "field = { 1, 2, 3 }, edge = { 1, 2, 3 }, cross = { 4, 5, 6 }"

#define CAST_BERTHS "berths = { { place = 'A', x = 1, z = 3, heading = 90 } }"

// free.cast.boats, what is aboard them, and lamps: through the parser and the staging wire.
static int free_afloat(void)
{
    static const struct {
        const char *cast, *field;
    } cases[] = {
        { "boats = { { id = 'smack', model = 'workboat', length = 7, hull = { 9, 8, 7 }, "
          "name = 'ELSA', hidden = true, boxes = { { 0, 1, 2, 1, 1, 1, { 1, 2, 3 }, 0, 'glows' } "
          "}, berths = { { place = 'A', x = 1, z = 3, heading = 90 }, "
          "{ place = 'B', x = 5, z = 6, heading = 0, by = { 40, -7 } } }, "
          "route = { points = { { 0, 0 }, { 90, 0 }, { 90, 80 } }, speed = 3, rest = 20, hour = "
          "18.5 } } }, "
          "people = { { id = 'a', name = 'A', manner = 'sits', aboard = 'smack', x = .5, y = .6, "
          "z = -2, heading = 180, sinks = .1 } }, "
          "things = { { id = 'cow', aboard = 'barge', x = 0, y = 1, z = 2, heading = 0, "
          "sinks = .25, boxes = { " CAST_BOX " } } }",
            NULL },
        { "boats = { { id = 'b', model = 'canoe', " CAST_BERTHS " } }",
            "free.cast.boats[1].model" },
        { "boats = { { id = 'b', model = 'skiff' } }", "free.cast.boats[1].berths" },
        { "boats = { { id = 'b', model = 'skiff', berths = { { x = 1, z = 1, heading = 1 } } } }",
            "free.cast.boats[1].berths[1].place" },
        { "boats = { { id = 'b', model = 'skiff', berths = { { place = 'A', x = 1, z = 1, "
          "heading = 1, by = { 1 } } } } }",
            "free.cast.boats[1].berths[1].by" },
        { "boats = { { id = 'b', model = 'skiff', berths = { { place = 'A', x = 1, z = 1, "
          "heading = 1, by = { 1, 300 } } } } }",
            "free.cast" }, // Too far round.
        { "boats = { { id = 'b', model = 'skiff', length = 11, " CAST_BERTHS " } }", "free.cast" },
        { "boats = { { id = 'b', model = 'skiff', " CAST_BERTHS
          " }, { id = 'b', model = 'skiff', " CAST_BERTHS " } }",
            "free.cast" },
        { "boats = { { id = 'b', model = 'skiff', " CAST_BERTHS
          ", route = { points = { { 0, 0 } } } } }",
            "free.cast.boats[1].route.points" },
        { "boats = { { id = 'b', model = 'skiff', " CAST_BERTHS
          ", route = { points = { { 0, 0 }, { 1, 2, 3 } } } } }",
            "free.cast.boats[1].route.points[2]" },
        { "boats = { { id = 'b', model = 'skiff', " CAST_BERTHS
          ", route = { points = { { 0, 0 }, { 1, 0 } } } } }",
            "free.cast" }, // Too near each other.
        { "boats = { { id = 'b', model = 'skiff', " CAST_BERTHS
          ", route = { points = { { 0, 0 }, { 9, 0 } }, speed = 30 } } }",
            "free.cast" },
        { "boats = { { id = 'b', model = 'skiff', " CAST_BERTHS
          ", route = { points = { { 0, 0 }, { 9, 0 } }, hour = 24 } } }",
            "free.cast" },
        { "things = { { id = 't', aboard = 'nothing', x = 0, y = 0, z = 0, heading = 0, "
          "boxes = { " CAST_BOX " } } }",
            "free.cast" },
        { "things = { { id = 't', aboard = 'barge', place = 'A', x = 0, y = 0, z = 0, "
          "heading = 0, boxes = { " CAST_BOX " } } }",
            "free.cast.things[1].place" },
        { "things = { { id = 't', aboard = 'barge', x = 0, y = 0, z = 30, heading = 0, "
          "boxes = { " CAST_BOX " } } }",
            "free.cast" },
        { "things = { { id = 't', aboard = 'barge', x = 0, y = 0, z = 0, heading = 0, sinks = 2, "
          "boxes = { " CAST_BOX " } } }",
            "free.cast" },
        { "things = { { id = 't', " CAST_SPOT
          ", boxes = { { 0, 0, 0, 1, 1, 1, { 1, 2, 3 }, 0, 'shines' } } } }",
            "free.cast.things[1].boxes[1]" },
    };
    static BoatPluginFree free;
    static BoatPluginDecoded decoded, back;
    static BoatPluginRevision revision;
    static unsigned char bytes[BOAT_PLUGIN_EVAL_REPLY_MAX * 2];
    BoatPluginDiagnostic d;
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char source[2048];
        snprintf(source, sizeof(source),
            "return { " JOB_CALLBACKS " free = { version = 1, boats = { { id = 'barge', model = "
            "'workboat' } }, cast = { %s } } }",
            cases[i].cast);
        const BoatPluginBundle b
            = { VILLAGE_MANIFEST, strlen(VILLAGE_MANIFEST), source, strlen(source) };
        const BoatPluginStatus status = boat_plugin_load_free(&b, NULL, &free, &d);
        if (cases[i].field) {
            show("invalid boats", &d);
            CHECK(status == BOAT_PLUGIN_SCHEMA && !strcmp(d.field, cases[i].field));
            continue;
        }
        if (status != BOAT_PLUGIN_OK)
            show("boats", &d);
        CHECK(status == BOAT_PLUGIN_OK && free.cast.boat_count == 1);
        const BoatCastBoat *boat = &free.cast.boats[0];
        CHECK(boat->hidden && boat->berth_count == 2 && !strcmp(boat->berths[1].place, "B"));
        CHECK(!boat->berths[0].round && boat->berths[1].round);
        CHECK(boat->berths[1].by.x == 40 && boat->berths[1].by.y == -7);
        CHECK(fabsf(boat->berths[0].heading - 1.5708f) < .001f && boat->look.length == 7);
        CHECK(boat->look.hull.r == 9 && !strcmp(boat->look.name, "ELSA"));
        CHECK(boat->route.count == 3 && boat->route.points[2].y == 80 && boat->route.rest == 20);
        CHECK(boat->route.hour == 18.5f);
        CHECK(!strcmp(free.cast.people[0].aboard, "smack") && !free.cast.people[0].place[0]);
        CHECK(free.cast.boxes[boat->boxes.first].glows);
        BoatCastView view = { .cast = &free.cast, .people = { 1 }, .things = { 1 } };
        CHECK(boat_cast_sink(&view, "smack") == .1f && boat_cast_sink(&view, "barge") == .25f);
        CHECK(!boat_cast_sink(&view, "own"));
        decoded = (BoatPluginDecoded) { .kind = BOAT_PLUGIN_KIND_FREE };
        decoded.manifest_size = b.manifest_size;
        memcpy(decoded.manifest, b.manifest, b.manifest_size);
        decoded.source_size = b.source_size;
        memcpy(decoded.source, source, b.source_size);
        CHECK(boat_plugin_parse_manifest(b.manifest, b.manifest_size, NULL, &decoded.parsed, &d)
            == BOAT_PLUGIN_OK);
        CHECK(boat_plugin_lua_free(
                  source, b.source_size, "main.lua", &boat_plugin_default_limits, &decoded.free, &d)
            == BOAT_PLUGIN_OK);
        size_t size;
        CHECK(boat_plugin_wire_encode(&decoded, bytes, sizeof(bytes), &size));
        CHECK(boat_plugin_wire_decode(bytes, size, &back, &d));
        CHECK(boat_plugin_decoded_revision(&back, &revision, &d));
        CHECK(revision.free.digest == free.digest);
        boat_plugin_revision_release(&revision);
        boat_plugin_decoded_release(&decoded);
        boat_plugin_decoded_release(&back);
        const uint64_t digest = boat_cast_digest(&free.cast);
        free.cast.boats[0].route.points[1].x += 1;
        CHECK(boat_cast_digest(&free.cast) != digest);
        free.cast.boats[0].route.points[1].x -= 1;
        free.cast.boats[0].route.hour = 6;
        CHECK(boat_cast_digest(&free.cast) != digest);
        free.cast.boats[0].route.hour = 18.5f;
        free.cast.boxes[boat->boxes.first].glows = false;
        CHECK(boat_cast_digest(&free.cast) != digest);
        boat_cast_release(&free.cast);
    }
    // Every recipe keeps its proportions at every length that is allowed.
    for (int model = BOAT_SCENE_WORK_MODEL_SKIFF; model < BOAT_SCENE_WORK_MODELS; ++model)
        for (float length = 4; length <= 10; length += .5f) {
            const BoatSceneWorkBoat changes
                = { .model = (unsigned char)model, .length = length, .engines = -1 };
            const BoatModelSpec look = boat_cast_look(&changes);
            CHECK(boat_model_spec_valid(look) && look.length == length);
        }
    return 0;
}

// free.cast: people, things and flags, through the parser and the staging wire.
static int free_cast(void)
{
    static const struct {
        const char *cast, *field;
    } cases[] = {
        { "people = { { id = 'a', name = 'OLD A', manner = 'practises', " CAST_SPOT
          ", hidden = true, hours = { 22, 6 }, coat = { 9, 8, 7 }, size = 1.5, head = { " CAST_BOX
          " }, hand = { " CAST_BOX ", " CAST_BOX
          " } } }, things = { { id = 't', hidden = true, " CAST_SPOT
          ", hours = { 0, 23 }, clears = { 1, 2, 3, 4, 5, 6 }, boxes = { " CAST_BOX
          " } } }, flags = { { place = 'NORDV\xc3\x85G', x = 1, y = 2, z = 3, "
          "tall = 8, " CAST_CROSS " } }",
            NULL },
        { "flags = { { place = 'A', x = 1, y = 2, z = 3, " CAST_CROSS " } }", "free.cast" },
        { "flags = { { place = 'A', x = 1, y = 2, z = 3, tall = 8, reach = 9, " CAST_CROSS " } }",
            "free.cast" },
        { "flags = { { place = 'A', x = 1, y = 2, z = 3, tall = 8 } }",
            "free.cast.flags[1].field" },
        { "people = { { id = 'a', name = 'A', manner = 'sings', " CAST_SPOT " } }",
            "free.cast.people[1].manner" },
        { "people = { { id = 'a', name = 'A', manner = 'waits', " CAST_SPOT ", hidden = 1 } }",
            "free.cast.people[1].hidden" },
        { "people = { { id = 'a', manner = 'waits', " CAST_SPOT " } }",
            "free.cast.people[1].name" },
        { "people = { { id = 'a', name = 'A', manner = 'waits', " CAST_SPOT ", hat = 1 } }",
            "free.cast.people[1].hat" },
        { "people = { { id = 'a', name = 'A', manner = 'waits', " CAST_SPOT ", tall = 3 } }",
            "free.cast" },
        { "people = { { id = 'a', name = 'A', manner = 'waits', " CAST_SPOT
          " }, { id = 'b', name = 'A', manner = 'waits', " CAST_SPOT " } }",
            "free.cast" },
        { "people = { { id = 'a', name = 'A', manner = 'waits', " CAST_SPOT
          ", hidden = true }, { id = 'b', name = 'A', manner = 'sits', " CAST_SPOT " } }",
            "free.cast" },
        { "things = { { id = 't', " CAST_SPOT ", boxes = { { 0, 0, 0, 1, 1, 1 } } } }",
            "free.cast.things[1].boxes[1]" },
        { "things = { { id = 't', " CAST_SPOT
          ", boxes = { { 0, 0, 0, 1, 1, 1, { 1, 2, 256 } } } } }",
            "free.cast.things[1].boxes[1]" },
        { "things = { { id = 't', " CAST_SPOT ", boxes = { { 0, 0, 0, 1, 0, 1, { 1, 2, 3 } } } } }",
            "free.cast" },
        { "things = { { id = 't', " CAST_SPOT " } }", "free.cast" },
        { "things = { { id = 't', place = 'A', x = 1, z = 3, heading = 0 } }",
            "free.cast.things[1].y" },
        { "things = { { id = 't', " CAST_SPOT ", clears = { 1, 2, 3, 4, 5 }, boxes = { " CAST_BOX
          " } } }",
            "free.cast.things[1].clears" },
        { "things = { { id = 't', " CAST_SPOT
          ", clears = { 0, 0, 0, 4, 5, -1 }, boxes = { " CAST_BOX " } } }",
            "free.cast" },
        { "things = { { id = 't', " CAST_SPOT ", hours = { 1, 24 }, boxes = { " CAST_BOX " } } }",
            "free.cast.things[1].hours" },
        { "things = { { id = 't', " CAST_SPOT ", hours = { 7, 7 }, boxes = { " CAST_BOX " } } }",
            "free.cast.things[1].hours" },
        { "things = { { id = 't', " CAST_SPOT ", hours = { 7.5, 9 }, boxes = { " CAST_BOX " } } }",
            "free.cast.things[1].hours" },
        { "things = { { id = 't', aboard = 'nowhere', x = 0, y = 0, z = 0, heading = 0, "
          "hours = { 7, 9 }, boxes = { " CAST_BOX " } } }",
            "free.cast" },
        { "extras = {}", "free.cast.extras" },
    };
    // One and the same, awake and asleep: neither is there before somebody says so.
    static const char twice[]
        = "return { " JOB_CALLBACKS " free = { version = 1, cast = { people = { { id = 'a', name = "
          "'A', manner = 'sits', " CAST_SPOT
          ", hidden = true }, { id = 'b', name = 'A', manner = 'sleeps', " CAST_SPOT
          ", hidden = true } } } } }";
    const BoatPluginBundle same
        = { VILLAGE_MANIFEST, strlen(VILLAGE_MANIFEST), twice, strlen(twice) };
    static BoatPluginFree pair;
    BoatPluginDiagnostic said;
    CHECK(boat_plugin_load_free(&same, NULL, &pair, &said) == BOAT_PLUGIN_OK);
    CHECK(pair.cast.people[0].manner == BOAT_CAST_SITS
        && pair.cast.people[1].manner == BOAT_CAST_SLEEPS);
    boat_cast_release(&pair.cast);
    // A look that is written twice is kept once.
    static const char alike[]
        = "local look = { " CAST_BOX ", { 0, 1, 0, 1, 1, 1, { 4, 5, 6 } } } return { " JOB_CALLBACKS
          " free = { version = 1, cast = { things = { { id = 'a', " CAST_SPOT
          ", boxes = look }, { id = 'b', " CAST_SPOT ", boxes = { " CAST_BOX
          " } }, { id = 'c', " CAST_SPOT ", boxes = look }, { id = 'd', " CAST_SPOT
          ", boxes = { { 0, 1, 0, 1, 1, 1, { 4, 5, 7 } } } } } } } }";
    const BoatPluginBundle shared
        = { VILLAGE_MANIFEST, strlen(VILLAGE_MANIFEST), alike, strlen(alike) };
    CHECK(boat_plugin_load_free(&shared, NULL, &pair, &said) == BOAT_PLUGIN_OK);
    CHECK(pair.cast.box_count == 3 && !pair.cast.things[1].boxes.first
        && pair.cast.things[1].boxes.count == 1);
    CHECK(!pair.cast.things[2].boxes.first && pair.cast.things[2].boxes.count == 2);
    CHECK(pair.cast.things[3].boxes.first == 2 && pair.cast.boxes[2].color.b == 7);
    boat_cast_release(&pair.cast);
    static BoatPluginDecoded decoded, back;
    static BoatPluginRevision revision;
    static unsigned char bytes[BOAT_PLUGIN_EVAL_REPLY_MAX * 2];
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char source[1024];
        snprintf(source, sizeof(source),
            "return { " JOB_CALLBACKS " free = { version = 1, cast = { %s } } }", cases[i].cast);
        const BoatPluginBundle b
            = { VILLAGE_MANIFEST, strlen(VILLAGE_MANIFEST), source, strlen(source) };
        BoatPluginDiagnostic d;
        static BoatPluginFree free;
        const BoatPluginStatus status = boat_plugin_load_free(&b, NULL, &free, &d);
        if (cases[i].field) {
            show("invalid cast", &d);
            CHECK(status == BOAT_PLUGIN_SCHEMA && !strcmp(d.field, cases[i].field));
            continue;
        }
        CHECK(status == BOAT_PLUGIN_OK && free.cast.person_count == 1 && free.cast.box_count == 3);
        const BoatCastPerson *p = &free.cast.people[0];
        CHECK(
            p->manner == BOAT_CAST_PRACTISES && p->coat.r == 9 && p->size == 1.5f && p->tall == 1);
        CHECK(fabsf(p->spot.heading + 1.5708f) < .001f && p->hand.first == 1 && p->hand.count == 2);
        CHECK(p->hidden && free.cast.things[0].hidden && !free.cast.things[0].boxes.first);
        CHECK(free.cast.things[0].clears.base.z == 3 && free.cast.things[0].clears.size.y == 5);
        CHECK(free.cast.flag_count == 1 && free.cast.flags[0].tall == 8);
        CHECK(free.cast.flags[0].size == 2.4f && free.cast.flags[0].colors[2].b == 6);
        CHECK(fabsf(free.cast.boxes[0].lean - 1.5708f) < .001f && free.cast.boxes[0].color.b == 3);
        decoded = (BoatPluginDecoded) { .kind = BOAT_PLUGIN_KIND_FREE };
        decoded.manifest_size = b.manifest_size;
        memcpy(decoded.manifest, b.manifest, b.manifest_size);
        decoded.source_size = b.source_size;
        memcpy(decoded.source, source, b.source_size);
        CHECK(boat_plugin_parse_manifest(b.manifest, b.manifest_size, NULL, &decoded.parsed, &d)
            == BOAT_PLUGIN_OK);
        CHECK(boat_plugin_lua_free(
                  source, b.source_size, "main.lua", &boat_plugin_default_limits, &decoded.free, &d)
            == BOAT_PLUGIN_OK);
        size_t size;
        CHECK(boat_plugin_wire_encode(&decoded, bytes, sizeof(bytes), &size));
        CHECK(boat_plugin_wire_decode(bytes, size, &back, &d));
        CHECK(boat_plugin_decoded_revision(&back, &revision, &d));
        CHECK(boat_cast_digest(&revision.free.cast) == boat_cast_digest(&free.cast));
        CHECK(revision.free.digest == free.digest);
        boat_plugin_revision_release(&revision);
        free.cast.boxes[2].color.g ^= 1; // Every box counts.
        CHECK(boat_cast_digest(&back.free.cast) != boat_cast_digest(&free.cast));
        free.cast.boxes[2].color.g ^= 1;
        CHECK(back.free.cast.people[0].hours.from == 22 && back.free.cast.things[0].hours.to == 23);
        free.cast.people[0].hours.to = 7;
        CHECK(boat_cast_digest(&back.free.cast) != boat_cast_digest(&free.cast));
        free.cast.people[0].hours.to = 6;
        free.cast.things[0].clears.size.x += 1;
        CHECK(boat_cast_digest(&back.free.cast) != boat_cast_digest(&free.cast));
        boat_plugin_decoded_release(&decoded);
        boat_plugin_decoded_release(&back);
        boat_cast_release(&free.cast);
    }
    return 0;
}

// Hundreds who live somewhere: the cast takes what it holds, every owner lets go, and it is the
// same after the staging wire. PEOPLE and THINGS each have some boxes of their own and share the
// rest.
static BoatPluginStatus crowd(int people, int things, BoatPluginFree *out, BoatPluginDiagnostic *d)
{
    char source[2048];
    snprintf(source, sizeof(source),
        "local people, things, looks = {}, {}, {} "
        "for n = 1, 20 do local look = {} for k = 1, 12 do "
        "look[k] = { 0, k, 0, .5, .25, .5, { n, k, 3 } } end looks[n] = look end "
        "for i = 1, %d do people[i] = { id = 'p' .. i, name = 'P' .. i, manner = "
        "'waits', " CAST_SPOT
        ", body = looks[i %% 20 + 1], head = { { 0, 1, 0, 1, 1, 1, { i %% 200, 9, 9 } } } } end "
        "for i = 1, %d do things[i] = { id = 't' .. i, " CAST_SPOT
        ", boxes = looks[i %% 20 + 1] } end "
        "return { " JOB_CALLBACKS
        " free = { version = 1, cast = { people = people, things = things } } }",
        people, things);
    const BoatPluginBundle b
        = { VILLAGE_MANIFEST, strlen(VILLAGE_MANIFEST), source, strlen(source) };
    const BoatPluginStatus status = boat_plugin_load_free(&b, NULL, out, d);
    if (status != BOAT_PLUGIN_OK)
        return status;
    BoatPluginDecoded *decoded = calloc(2, sizeof(*decoded)), *back = decoded + 1;
    BoatPluginRevision *revision = calloc(1, sizeof(*revision));
    CHECK(decoded && revision);
    decoded->kind = BOAT_PLUGIN_KIND_FREE;
    decoded->manifest_size = b.manifest_size;
    memcpy(decoded->manifest, b.manifest, b.manifest_size);
    decoded->source_size = b.source_size;
    memcpy(decoded->source, source, b.source_size);
    BoatPluginDiagnostic wired;
    CHECK(boat_plugin_lua_free(source, b.source_size, "main.lua", &boat_plugin_default_limits,
              &decoded->free, &wired)
        == BOAT_PLUGIN_OK);
    size_t size = boat_plugin_wire_size(decoded);
    unsigned char *bytes = malloc(size);
    CHECK(bytes && boat_plugin_wire_encode(decoded, bytes, size, &size));
    CHECK(!boat_plugin_wire_decode(bytes, size - 1, back, &wired) && !back->free.cast.owners);
    CHECK(boat_plugin_wire_decode(bytes, size, back, &wired));
    CHECK(boat_plugin_decoded_revision(back, revision, &wired));
    CHECK(revision->free.digest == out->digest);
    // The revision keeps the cast when what it was decoded from is gone, and a copy keeps it again.
    boat_plugin_decoded_release(back);
    boat_plugin_revision_retain(revision);
    BoatPluginRevision *copy = malloc(sizeof(*copy));
    CHECK(copy);
    *copy = *revision;
    boat_plugin_revision_release(revision);
    CHECK(!revision->free.cast.people && copy->free.cast.person_count == (unsigned)people);
    CHECK(boat_cast_digest(&copy->free.cast) == boat_cast_digest(&out->cast));
    boat_plugin_revision_release(copy);
    boat_plugin_decoded_release(decoded);
    free(copy);
    free(bytes);
    free(revision);
    free(decoded);
    return status;
}

static int free_crowd(void)
{
    static BoatPluginFree free_package;
    BoatPluginDiagnostic d;
    CHECK(crowd(1, 1, &free_package, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_cast_bytes(&free_package.cast)
        == sizeof(BoatCastPerson) + sizeof(BoatCastThing) + 13 * sizeof(BoatCastBox));
    boat_cast_release(&free_package.cast);
    CHECK(crowd(500, 500, &free_package, &d) == BOAT_PLUGIN_OK);
    CHECK(free_package.cast.person_count == 500 && free_package.cast.thing_count == 500);
    CHECK(free_package.cast.box_count == 20 * 12 + 200); // Twenty looks, and 200 kinds of hat.
    printf("a cast of 500 people and 500 things: %zu bytes, Lua %zu bytes, %llu instructions\n",
        boat_cast_bytes(&free_package.cast), d.cost.peak_bytes,
        (unsigned long long)d.cost.instructions);
    boat_cast_release(&free_package.cast);
    CHECK(!free_package.cast.people && !free_package.cast.person_count);
    CHECK(crowd(BOAT_CAST_PEOPLE + 1, 1, &free_package, &d) == BOAT_PLUGIN_SCHEMA
        && !strcmp(d.field, "free.cast.people"));
    // Nobody is made of half the cast's boxes.
    BoatCast cast;
    const char *why = NULL;
    CHECK(!boat_cast_create(&cast, 0, 0, 0, BOAT_CAST_BOATS + 1, 0) && !cast.owners);
    CHECK(
        boat_cast_create(&cast, 1, 0, 0, 0, 4) && !boat_cast_box_room(&cast, BOAT_CAST_BOXES + 1));
    CHECK(boat_cast_box_room(&cast, BOAT_CAST_WORN + 1));
    cast.person_count = 1;
    cast.box_count = BOAT_CAST_WORN + 1;
    CHECK(!boat_cast_box_room(&cast, 1)); // They are in use.
    for (unsigned i = 0; i < cast.box_count; ++i)
        cast.boxes[i] = (BoatCastBox) { .size = { 1, 1, 1 } };
    cast.people[0] = (BoatCastPerson) { .id = "a",
        .name = "A",
        .place = "A",
        .wide = 1,
        .tall = 1,
        .size = 1,
        .body = { 0, BOAT_CAST_WORN } };
    CHECK(boat_cast_validate(&cast, &why));
    ++cast.people[0].body.count;
    CHECK(!boat_cast_validate(&cast, &why) && strstr(why, "512"));
    boat_cast_release(&cast);
    boat_cast_release(&cast); // Nothing more to let go of.
    return 0;
}

// A cast of COUNT boats, every one with its own skipper and timetable.
static const char *fleet_source(int count)
{
    static char source[2048];
    snprintf(source, sizeof(source),
        "local boats, people = {}, {} "
        "for i = 1, %d do "
        "boats[i] = { id = 'b' .. i, model = 'skiff', sails = true, " CAST_BERTHS
        ", route = { points = { { 0, 0 }, { 90 + i, 0 }, { 90, 80 } } } } "
        "people[i] = { id = 'p' .. i, name = 'P' .. i, manner = 'sits', aboard = 'b' .. i, "
        "x = 0, y = .5, z = 0, heading = 0 } end "
        "return { " JOB_CALLBACKS " free = { version = 1, cast = { boats = boats, people = people "
        "} } }",
        count);
    return source;
}

static BoatPluginStatus fleet(int count, BoatPluginFree *free, BoatPluginDiagnostic *d)
{
    const char *source = fleet_source(count);
    const BoatPluginBundle b
        = { VILLAGE_MANIFEST, strlen(VILLAGE_MANIFEST), source, strlen(source) };
    return boat_plugin_load_free(&b, NULL, free, d);
}

static int free_fleet(void)
{
    static BoatPluginFree free_package;
    BoatPluginDiagnostic d;
    const BoatPluginStatus status = fleet(500, &free_package, &d);
    if (status != BOAT_PLUGIN_OK)
        show("fleet", &d);
    CHECK(status == BOAT_PLUGIN_OK && free_package.cast.boat_count == 500);
    CHECK(free_package.cast.boats[499].sails && !free_package.cast.boats[499].hidden);
    printf("a cast of 500 boats with a skipper each: %zu bytes, Lua %zu bytes\n",
        boat_cast_bytes(&free_package.cast), d.cost.peak_bytes);
    // The staging process sends all of them.
    static BoatPluginDecoded decoded, back;
    static unsigned char bytes[1 << 20];
    const char *source = fleet_source(500);
    decoded = (BoatPluginDecoded) { .kind = BOAT_PLUGIN_KIND_FREE };
    decoded.manifest_size = strlen(VILLAGE_MANIFEST);
    decoded.source_size = strlen(source);
    memcpy(decoded.source, source, decoded.source_size);
    memcpy(decoded.manifest, VILLAGE_MANIFEST, decoded.manifest_size);
    CHECK(boat_plugin_parse_manifest(
              decoded.manifest, decoded.manifest_size, NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_lua_free(source, decoded.source_size, "main.lua", &boat_plugin_default_limits,
              &decoded.free, &d)
        == BOAT_PLUGIN_OK);
    size_t size;
    CHECK(boat_plugin_wire_encode(&decoded, bytes, sizeof(bytes), &size));
    CHECK(boat_plugin_wire_decode(bytes, size, &back, &d));
    CHECK(back.free.cast.boat_count == 500 && back.free.cast.boats[499].sails);
    CHECK(boat_cast_digest(&back.free.cast) == boat_cast_digest(&free_package.cast));
    boat_plugin_decoded_release(&decoded);
    boat_plugin_decoded_release(&back);
    // Whether it sails is part of what it is, and it needs somewhere to go.
    const char *why = NULL;
    BoatCastBoat *boat = &free_package.cast.boats[0];
    const uint64_t digest = boat_cast_digest(&free_package.cast);
    boat->sails = false;
    CHECK(boat_cast_digest(&free_package.cast) != digest);
    boat->sails = boat->hidden = true;
    CHECK(!boat_cast_validate(&free_package.cast, &why) && strstr(why, "sails"));
    boat->hidden = false;
    boat->route.count = 0;
    CHECK(!boat_cast_validate(&free_package.cast, &why) && strstr(why, "sails"));
    boat_cast_release(&free_package.cast);
    CHECK(fleet(BOAT_CAST_BOATS + 1, &free_package, &d) == BOAT_PLUGIN_SCHEMA
        && !strcmp(d.field, "free.cast.boats"));
    return 0;
}

// LE5: free.boats, in the form of scene.work.boats, for a package that speaks for places.
static int free_boats(void)
{
    static BoatPluginFree free;
    static const struct {
        const char *manifest, *boats, *field;
    } cases[] = {
        { VILLAGE_MANIFEST, "{ id = 'big', model = 'workboat', length = 9 }", NULL },
        { VILLAGE_MANIFEST, "{ id = 'big', model = 'workboat', length = 99 }",
            "free.boats[1].length" },
        { VILLAGE_MANIFEST, "{ id = 'big', model = 'raft' }", "free.boats[1].model" },
        { VILLAGE_MANIFEST, "{ id = 'own', model = 'skiff' }", "free.boats" },
        { VILLAGE_MANIFEST, "", "free.boats" },
        { JOB_MANIFEST(JOB_GRANT), "{ id = 'big', model = 'workboat' }", "free.boats" },
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char source[1024];
        snprintf(source, sizeof(source),
            "return { " JOB_CALLBACKS " free = { version = 1, %s boats = { %s } } }",
            i == 5 ? "scene = { version = 3, " JOB_WORK " }," : "", cases[i].boats);
        const BoatPluginBundle b
            = { cases[i].manifest, strlen(cases[i].manifest), source, strlen(source) };
        BoatPluginDiagnostic d;
        const BoatPluginStatus status = boat_plugin_load_free(&b, NULL, &free, &d);
        if (cases[i].field) {
            show("invalid boats", &d);
            CHECK(status == BOAT_PLUGIN_SCHEMA && !strcmp(d.field, cases[i].field));
        } else {
            CHECK(status == BOAT_PLUGIN_OK && free.boat_count == 1 && free.digest);
            CHECK(!strcmp(free.boats[0].id, "big") && free.boats[0].length == 9);
        }
    }
    return 0;
}

// P5a: free.marks for a room objective. The bundled hunt loads, validates on the outer map and
// survives the worker's wire; invalid marks report their field; rooms and solo refuse it.
#define HUNT_MANIFEST JOB_MANIFEST("\"free.define\", \"objective.hud\"")
#define HUNT_MARK(id, x, z, r)                                                                     \
    "{ id = '" id "', name = 'MARK', x = " #x ", z = " #z ", radius = " #r " },"

static int marks(void)
{
    static BoatPluginFree free;
    static BoatPluginDecoded decoded, back;
    static BoatPluginRevision revision;
    static unsigned char wire[32768];
    BoatPluginDiagnostic d;
    BoatPluginFiles files;
    CHECK(boat_plugin_read("plugins/outer-hunt", NULL, &files, &d) == BOAT_PLUGIN_OK);
    BoatPluginBundle bundle = boat_plugin_bundle(&files);
    CHECK(boat_plugin_load_free(&bundle, NULL, &free, &d) == BOAT_PLUGIN_OK);
    CHECK(free.manifest.objective && !free.has_scene && free.marks.count == 5);
    CHECK(!strcmp(free.marks.items[0].id, "north_reach")
        && !strcmp(free.marks.items[0].name, "NORTH REACH") && free.marks.items[0].x == -500
        && free.marks.items[0].z == 300 && free.marks.items[0].radius == 25);
    CHECK(free.digest == boat_marks_digest(&free.marks));
    BoatWorldResources world;
    const BoatWorldDefinition *outer = boat_location_find("outer");
    CHECK(boat_world_resources_init(&world, outer));
    CHECK(boat_plugin_free_check_location(&free, outer, &world.map, &d) == BOAT_PLUGIN_OK);

    // The worker's wire keeps every mark.
    decoded.kind = BOAT_PLUGIN_KIND_FREE;
    memcpy(decoded.manifest, files.manifest, files.manifest_size);
    decoded.manifest_size = files.manifest_size;
    memcpy(decoded.source, files.source, files.source_size);
    decoded.source_size = files.source_size;
    CHECK(boat_plugin_lua_free(files.source, files.source_size, "@main.lua",
              &boat_plugin_default_limits, &decoded.free, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_parse_manifest(files.manifest, files.manifest_size, NULL, &decoded.parsed, &d)
        == BOAT_PLUGIN_OK);
    size_t encoded;
    CHECK(boat_plugin_wire_encode(&decoded, wire, sizeof(wire), &encoded));
    CHECK(boat_plugin_wire_decode(wire, encoded, &back, &d));
    CHECK(boat_plugin_decoded_revision(&back, &revision, &d));
    CHECK(!memcmp(&revision.free.marks, &free.marks, sizeof(free.marks)));
    CHECK(revision.free.digest == free.digest);

    static const struct {
        const char *manifest, *source, *field;
    } invalid[] = {
        { JOB_MANIFEST("\"free.define\""),
            "return { free = { version = 1, marks = {" HUNT_MARK("a", 0, 0, 20) "} } }",
            "free.marks" },
        { JOB_MANIFEST(JOB_GRANT),
            "return { " JOB_CALLBACKS " free = { version = 1, marks = {" HUNT_MARK(
                "a", 0, 0, 20) "}, scene = { version = 3, " JOB_WORK " } } }",
            "free.marks" },
        { HUNT_MANIFEST, "return { " JOB_CALLBACKS " free = { version = 1, marks = {} } }",
            "free.marks" },
        { HUNT_MANIFEST,
            "return { " JOB_CALLBACKS " free = { version = 1, marks = { { id = 'a' } } } }",
            "free.marks[1].name" },
        { HUNT_MANIFEST,
            "return { " JOB_CALLBACKS
            " free = { version = 1, marks = {" HUNT_MARK("a", 0, 0, 5) "} } }",
            "free.marks[1]" },
        { HUNT_MANIFEST,
            "return { " JOB_CALLBACKS
            " free = { version = 1, marks = {" HUNT_MARK("A", 0, 0, 20) "} } }",
            "free.marks[1]" },
        { HUNT_MANIFEST,
            "return { " JOB_CALLBACKS " free = { version = 1, marks = {" HUNT_MARK("a", 0, 0, 20)
                HUNT_MARK("b", 30, 0, 20) "} } }",
            "free.marks[2]" },
        { HUNT_MANIFEST,
            "return { " JOB_CALLBACKS " free = { version = 1, marks = {" HUNT_MARK("a", 0, 0, 20)
                HUNT_MARK("a", 100, 0, 20) "} } }",
            "free.marks[2]" },
        { HUNT_MANIFEST,
            "return { " JOB_CALLBACKS " free = { version = 1, marks = {" HUNT_MARK("a", 0, 0,
                20) "{ id = 'b', name = 'B', x = 0, z = 0, radius = 20, extra = 1 } } } }",
            "free.marks[2]" },
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        BoatPluginBundle b = { invalid[i].manifest, strlen(invalid[i].manifest), invalid[i].source,
            strlen(invalid[i].source) };
        CHECK(boat_plugin_load_free(&b, NULL, &free, &d) == BOAT_PLUGIN_SCHEMA);
        show("invalid marks", &d);
        CHECK(!strncmp(d.field, invalid[i].field, strlen(invalid[i].field)));
    }

    // A centre ashore fails the map check; an unmapped basin keeps circles inside its walls.
    const char *land = "return { " JOB_CALLBACKS
                       " free = { version = 1, marks = {" HUNT_MARK("a", 500, 500, 20) "} } }";
    BoatPluginBundle b = { HUNT_MANIFEST, strlen(HUNT_MANIFEST), land, strlen(land) };
    CHECK(boat_plugin_load_free(&b, NULL, &free, &d) == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_free_check_location(&free, outer, &world.map, &d) == BOAT_PLUGIN_SCHEMA);
    show("mark ashore", &d);
    CHECK(!strcmp(d.field, "free.marks[1]") && strstr(d.message, "open water"));
    boat_world_resources_destroy(&world);
    const BoatWorldDefinition *basin = boat_location_find("basin");
    strcpy(free.manifest.location, "basin");
    CHECK(boat_plugin_free_check_location(&free, basin, NULL, &d) == BOAT_PLUGIN_SCHEMA);
    show("mark outside basin", &d);
    free.marks.items[0].x = free.marks.items[0].z = 0;
    CHECK(boat_plugin_free_check_location(&free, basin, NULL, &d) == BOAT_PLUGIN_OK);
    return 0;
}

// P5a: the bundled hunt's script over scripted room events.
static const BoatPluginHud *hunt_row(const BoatPluginObjective *o, const char *id)
{
    for (unsigned i = 0; i < o->hud_count; ++i)
        if (!strcmp(o->hud[i].id, id))
            return &o->hud[i];
    return NULL;
}

static int hunt_objective(void)
{
    BoatPluginDiagnostic d;
    BoatPluginFiles files;
    CHECK(boat_plugin_read("plugins/outer-hunt", NULL, &files, &d) == BOAT_PLUGIN_OK);
    BoatPluginObjective o = { .generation = 1, .rng = 1 };
    CHECK(boat_plugin_objective_step(
              &o, files.source, files.source_size, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &d)
        == BOAT_PLUGIN_OK);
    CHECK(hunt_row(&o, "hunt")->value == 1 && !hunt_row(&o, "c1") && !hunt_row(&o, "first"));
    static const char *const ids[]
        = { "north_reach", "upper_bend", "midstream", "wide_water", "south_channel" };
    BoatPluginEvent events[16];
    int64_t sequence = 0, tick = 0;
    unsigned n = 0;
#define HUNT_EVENT(k, i, c)                                                                        \
    events[n++]                                                                                    \
        = (BoatPluginEvent) { .tick = tick, .sequence = ++sequence, .kind = k, .crew = c };        \
    snprintf(events[n - 1].id, sizeof(events[n - 1].id), "%s", i)
#define HUNT_STEP()                                                                                \
    do {                                                                                           \
        tick += 12;                                                                                \
        CHECK(boat_plugin_objective_step(&o, files.source, files.source_size,                      \
                  BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, events, n, NULL, &d)                         \
            == BOAT_PLUGIN_OK);                                                                    \
        n = 0;                                                                                     \
    } while (0)
    // Two crews join; crew 1 finds two marks, the second one twice.
    HUNT_EVENT("crew.joined", "", 1);
    HUNT_EVENT("crew.joined", "", 2);
    HUNT_EVENT("mark.reached", ids[0], 1);
    HUNT_EVENT("mark.reached", ids[1], 1);
    HUNT_EVENT("mark.reached", ids[1], 1);
    HUNT_STEP();
    CHECK(hunt_row(&o, "c1")->value == 2 && hunt_row(&o, "c2")->value == 0);
    CHECK(!strcmp(hunt_row(&o, "c1")->label, "CREW 1") && !hunt_row(&o, "first"));
    // Crew 2 finds all five first; the hunt goes on until crew 1 has them too.
    for (unsigned i = 0; i < 5; ++i) {
        HUNT_EVENT("mark.reached", ids[i], 2);
    }
    HUNT_STEP();
    CHECK(hunt_row(&o, "c2")->value == 5 && hunt_row(&o, "first")->value == 2);
    CHECK(hunt_row(&o, "hunt")->value == 1);
    for (unsigned i = 2; i < 5; ++i) {
        HUNT_EVENT("mark.reached", ids[i], 1);
    }
    HUNT_STEP();
    // Everyone present has every mark: a new hunt starts, and the last first crew stays shown.
    CHECK(hunt_row(&o, "hunt")->value == 2 && hunt_row(&o, "c1")->value == 0
        && hunt_row(&o, "c2")->value == 0 && hunt_row(&o, "first")->value == 2);
    // A crew that leaves loses its row; a joiner in that slot starts at zero.
    HUNT_EVENT("mark.reached", ids[0], 2);
    HUNT_EVENT("crew.left", "", 2);
    HUNT_STEP();
    CHECK(!hunt_row(&o, "c2"));
    HUNT_EVENT("crew.joined", "", 2);
    HUNT_STEP();
    CHECK(hunt_row(&o, "c2")->value == 0);
    // A lone crew that finishes restarts the hunt and becomes the first crew.
    HUNT_EVENT("crew.left", "", 2);
    for (unsigned i = 0; i < 5; ++i) {
        HUNT_EVENT("mark.reached", ids[i], 1);
    }
    HUNT_STEP();
    CHECK(hunt_row(&o, "hunt")->value == 3 && hunt_row(&o, "first")->value == 1);
    CHECK(o.acknowledged == sequence && !o.quarantined);
#undef HUNT_EVENT
#undef HUNT_STEP
    return 0;
}

static int music_assets_and_wire(void)
{
    BoatPluginDiagnostic d = { 0 };
    BoatPluginManifest manifest = { 0 };
    static const char valid_sha[]
        = "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f";
    // Manifest assets[] validation: required for music.define, absent otherwise, strict bounds.
    static const char missing_assets[]
        = "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
          "\"entry\":\"main.lua\",\"location\":\"outer\","
          "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1}";
    CHECK(boat_plugin_parse_manifest(missing_assets, strlen(missing_assets), NULL, &manifest, &d)
            == BOAT_PLUGIN_MANIFEST
        && !strcmp(d.field, "assets"));
    char json[2048];
    snprintf(json, sizeof(json),
        "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
        "\"entry\":\"main.lua\",\"location\":\"outer\","
        "\"capabilities\":[\"free.define\"],\"state_version\":1,"
        "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","
        "\"format\":\"proteus.synth-bank.v1\",\"bytes\":10,\"sha256\":\"%s\"}]}",
        valid_sha);
    CHECK(
        boat_plugin_parse_manifest(json, strlen(json), NULL, &manifest, &d) == BOAT_PLUGIN_MANIFEST
        && !strcmp(d.field, "assets"));
    static const struct {
        const char *assets_json;
    } bad_assets[] = {
        { "[]" },
        { "[{\"id\":\"a\",\"path\":\"a.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"},"
          "{\"id\":\"b\",\"path\":\"b.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"Bad\",\"path\":\"bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"a2345678901234567890123456789012\",\"path\":\"bank.json\","
          "\"format\":\"proteus.synth-bank.v1\",\"bytes\":10,"
          "\"sha256\":\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"../bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"sub/"
          "bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"plugin.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"con.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"prn.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"aux.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"nul.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"com1.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"lpt9.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"bank.json\",\"format\":\"proteus.synth-bank.v2\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":0,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":8193,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4D6DD56E8658345F985E3FD950122D491A19B944A88522F3536895D610FC454F\"}]" },
        { "[{\"id\":\"instruments\",\"\\u0070ath\":\"bank.json\",\"format\":\"proteus.synth-bank."
          "v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\"}]" },
        { "[{\"id\":\"instruments\",\"path\":\"bank.json\",\"format\":\"proteus.synth-bank.v1\","
          "\"bytes\":10,\"sha256\":"
          "\"4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f\","
          "\"extra\":1}]" },
    };
    for (size_t i = 0; i < sizeof(bad_assets) / sizeof(bad_assets[0]); ++i) {
        snprintf(json, sizeof(json),
            "{\"id\":\"t\",\"name\":\"T\",\"api\":1,\"kind\":\"free\","
            "\"entry\":\"main.lua\",\"location\":\"outer\","
            "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1,"
            "\"assets\":%s}",
            bad_assets[i].assets_json);
        CHECK(boat_plugin_parse_manifest(json, strlen(json), NULL, &manifest, &d)
            == BOAT_PLUGIN_MANIFEST);
    }

    // Native I/O bank loading on real music packages + security/size/hash rejections.
    static BoatPluginFiles files, example_files;
    CHECK(boat_plugin_read("plugins/music-audition", NULL, &files, &d) == BOAT_PLUGIN_OK);
    CHECK(files.asset_size == 485);
    CHECK(boat_plugin_read("docs/examples/music-v1", NULL, &example_files, &d) == BOAT_PLUGIN_OK);
    CHECK(example_files.asset_size == 253);

#ifndef _WIN32
    char dir[] = BOAT_PLUGIN_TEST_DIR "/music-io";
    mkdir(dir, 0755);
    char p_manifest[512], p_main[512], p_bank[512], p_real[512];
    snprintf(p_manifest, sizeof(p_manifest), "%s/plugin.json", dir);
    snprintf(p_main, sizeof(p_main), "%s/main.lua", dir);
    snprintf(p_bank, sizeof(p_bank), "%s/bank.json", dir);
    snprintf(p_real, sizeof(p_real), "%s/real.json", dir);
    unlink(p_bank);
    unlink(p_real);
    unlink(p_main);
    unlink(p_manifest);
    FILE *fp = fopen(p_manifest, "wb");
    CHECK(fp && fwrite(files.manifest, 1, files.manifest_size, fp) == files.manifest_size
        && !fclose(fp));
    fp = fopen(p_main, "wb");
    CHECK(fp && fwrite(files.source, 1, files.source_size, fp) == files.source_size && !fclose(fp));
    fp = fopen(p_real, "wb");
    CHECK(fp && fwrite(files.asset, 1, files.asset_size, fp) == files.asset_size && !fclose(fp));
    // Symlink rejected before reading.
    CHECK(symlink("real.json", p_bank) == 0);
    BoatPluginFiles scratch = { 0 };
    CHECK(boat_plugin_read(dir, NULL, &scratch, &d) == BOAT_PLUGIN_IO);
    CHECK(unlink(p_bank) == 0);
    // FIFO rejected as non-regular file.
    CHECK(mkfifo(p_bank, 0600) == 0);
    CHECK(boat_plugin_read(dir, NULL, &scratch, &d) == BOAT_PLUGIN_IO);
    CHECK(unlink(p_bank) == 0);
    // Hash mismatch (same length, 1 byte altered).
    char altered[BOAT_PLUGIN_ASSET_BYTES_MAX];
    memcpy(altered, files.asset, files.asset_size);
    altered[files.asset_size - 2] = altered[files.asset_size - 2] == ' ' ? '\n' : ' ';
    fp = fopen(p_bank, "wb");
    CHECK(fp && fwrite(altered, 1, files.asset_size, fp) == files.asset_size && !fclose(fp));
    CHECK(boat_plugin_read(dir, NULL, &scratch, &d) == BOAT_PLUGIN_SCHEMA
        && !strcmp(d.file, "bank.json") && !strcmp(d.field, "sha256"));
    // Size mismatch (truncated by 1 byte).
    fp = fopen(p_bank, "wb");
    CHECK(fp && fwrite(files.asset, 1, files.asset_size - 1, fp) == files.asset_size - 1
        && !fclose(fp));
    CHECK(boat_plugin_read(dir, NULL, &scratch, &d) == BOAT_PLUGIN_SCHEMA);
    // Oversize > 8192 bytes rejected with BOAT_PLUGIN_LIMIT.
    char huge[BOAT_PLUGIN_ASSET_BYTES_MAX + 1];
    memset(huge, ' ', sizeof(huge));
    fp = fopen(p_bank, "wb");
    CHECK(fp && fwrite(huge, 1, sizeof(huge), fp) == sizeof(huge) && !fclose(fp));
    CHECK(boat_plugin_read(dir, NULL, &scratch, &d) == BOAT_PLUGIN_LIMIT);
    CHECK(unlink(p_bank) == 0 && unlink(p_real) == 0 && unlink(p_main) == 0
        && unlink(p_manifest) == 0 && rmdir(dir) == 0);
#endif

    // read_key changes when asset bytes change.
    BoatPluginFiles key_copy = files;
    uint64_t k1 = boat_plugin_read_key(BOAT_PLUGIN_OK, &files, NULL);
    key_copy.asset[0] = ' ';
    CHECK(boat_plugin_read_key(BOAT_PLUGIN_OK, &key_copy, NULL) != k1);

    // PSTE wire round-trip of music package + asset payload, and parity with standalone decoder.
    BoatMusicPackage *direct = calloc(1, sizeof(*direct));
    BoatPluginDecoded *decoded = calloc(1, sizeof(*decoded));
    BoatPluginDecoded *back = calloc(1, sizeof(*back));
    BoatPluginRevision *rev = calloc(1, sizeof(*rev));
    CHECK(direct && decoded && back && rev);
    CHECK(boat_music_package_read("plugins/music-audition", direct, &d) == BOAT_PLUGIN_OK);
    BoatPluginBundle b = boat_plugin_bundle(&files);
    CHECK(boat_plugin_parse_manifest(files.manifest, files.manifest_size, NULL, &manifest, &d)
        == BOAT_PLUGIN_OK);
    decoded->kind = BOAT_PLUGIN_KIND_FREE;
    decoded->manifest_size = files.manifest_size;
    memcpy(decoded->manifest, files.manifest, files.manifest_size);
    decoded->source_size = files.source_size;
    memcpy(decoded->source, files.source, files.source_size);
    CHECK(boat_plugin_lua_free(files.source, files.source_size, manifest.entry,
              &boat_plugin_default_limits, &decoded->free, &d)
        == BOAT_PLUGIN_OK);
    CHECK(boat_music_package_decode_manifest(
              &manifest, &b, files.asset, files.asset_size, &decoded->music, &d)
        == BOAT_PLUGIN_OK);
    decoded->has_music = true;
    decoded->asset_size = files.asset_size;
    memcpy(decoded->asset, files.asset, files.asset_size);
    CHECK(!strcmp(decoded->music.digest, direct->digest));
    size_t wire_size = boat_plugin_wire_size(decoded);
    CHECK(wire_size > 0);
    unsigned char *wire = malloc(wire_size);
    size_t written = 0;
    CHECK(wire && boat_plugin_wire_encode(decoded, wire, wire_size, &written)
        && written == wire_size);
    CHECK(wire[0] == 'P' && wire[1] == 'S' && wire[2] == 'T' && wire[3] == 'E');
    CHECK(boat_plugin_wire_decode(wire, wire_size, back, &d));
    CHECK(back->has_music && back->asset_size == files.asset_size
        && !memcmp(back->asset, files.asset, files.asset_size));
    CHECK(!strcmp(back->music.digest, direct->digest)
        && !strcmp(back->music.bank_digest, direct->bank_digest)
        && back->music.note_count == direct->note_count);
    CHECK(boat_plugin_decoded_revision(back, rev, &d) && rev->has_music && rev->music);
    CHECK(rev->music->asset_size == files.asset_size
        && !strcmp(rev->music->package.digest, direct->digest));
    boat_plugin_revision_release(rev);
    // Reject old PSTC magic, tampered digest, and tampered asset bytes on the wire.
    wire[3] = 'C';
    CHECK(!boat_plugin_wire_decode(wire, wire_size, back, &d));
    wire[3] = 'D';
    decoded->music.digest[0] = decoded->music.digest[0] == '0' ? '1' : '0';
    CHECK(boat_plugin_wire_encode(decoded, wire, wire_size, &written));
    CHECK(!boat_plugin_wire_decode(wire, wire_size, back, &d));
    // Reject music table returned without music.define in manifest.
    BoatPluginFreeData no_grant = decoded->free;
    no_grant.has_music = true;
    BoatPluginManifest plain_manifest = manifest;
    plain_manifest.music_define = false;
    BoatPluginFree free_out = { 0 };
    CHECK(
        boat_plugin_decode_free(&plain_manifest, &no_grant, &free_out, &d) == BOAT_PLUGIN_MANIFEST);
    free(wire);
    // Wire round-trip and invalid-wave rejection for the 13 new host-owned sound-bank voices.
    {
        static const char bank_json[]
            = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":["
              "{\"id\":\"pad\",\"wave\":\"juno-pad\",\"attack_ms\":80,\"release_ms\":600,"
              "\"polyphony\":3},"
              "{\"id\":\"ep\",\"wave\":\"fm-epiano\",\"attack_ms\":6,\"release_ms\":300,"
              "\"polyphony\":2},"
              "{\"id\":\"kick\",\"wave\":\"punch-kick\",\"attack_ms\":4,\"release_ms\":120,"
              "\"polyphony\":1}]}";
        static const char lua_src[]
            = "return { free={version=1}, music={version=1,cue='bank-wire',bank='instruments',"
              "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
              "parts={{id='p1',voice='pad'},{id='p2',voice='ep'},{id='p3',voice='kick'}},"
              "default_mood='calm',moods={"
              "{id='calm',controls={{part='p1',gain=.5,brightness=.4},"
              "{part='p2',gain=.6,brightness=.5},{part='p3',gain=.8,brightness=.7}},"
              "notes={{tick=0,duration=96,part='p1',note=60,velocity=80}}},"
              "{id='live',controls={{part='p1',gain=.6,brightness=.6},"
              "{part='p2',gain=.7,brightness=.7},{part='p3',gain=.9,brightness=.8}},"
              "notes={{tick=0,duration=96,part='p2',note=64,velocity=90}}}}}}";
        char bank_sha[65], mf_buf[1024];
        boat_music_sha256_hex(bank_json, strlen(bank_json), bank_sha);
        snprintf(mf_buf, sizeof(mf_buf),
            "{\"id\":\"example.bankwire\",\"name\":\"Bank Wire\",\"api\":1,\"kind\":\"free\","
            "\"entry\":\"main.lua\",\"location\":\"outer\","
            "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1,"
            "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","
            "\"format\":\"proteus.synth-bank.v1\",\"bytes\":%zu,\"sha256\":\"%s\"}]}",
            strlen(bank_json), bank_sha);
        BoatPluginManifest mf = { 0 };
        CHECK(boat_plugin_parse_manifest(mf_buf, strlen(mf_buf), NULL, &mf, &d) == BOAT_PLUGIN_OK);
        memset(decoded, 0, sizeof(*decoded));
        decoded->kind = BOAT_PLUGIN_KIND_FREE;
        decoded->manifest_size = strlen(mf_buf);
        memcpy(decoded->manifest, mf_buf, decoded->manifest_size);
        decoded->source_size = strlen(lua_src);
        memcpy(decoded->source, lua_src, decoded->source_size);
        CHECK(boat_plugin_lua_free(lua_src, strlen(lua_src), mf.entry, &boat_plugin_default_limits,
                  &decoded->free, &d)
            == BOAT_PLUGIN_OK);
        BoatPluginBundle bundle = { .manifest = mf_buf,
            .manifest_size = strlen(mf_buf),
            .source = lua_src,
            .source_size = strlen(lua_src) };
        CHECK(boat_music_package_decode_manifest(
                  &mf, &bundle, bank_json, strlen(bank_json), &decoded->music, &d)
            == BOAT_PLUGIN_OK);
        decoded->has_music = true;
        decoded->asset_size = strlen(bank_json);
        memcpy(decoded->asset, bank_json, decoded->asset_size);
        size_t sz = boat_plugin_wire_size(decoded);
        CHECK(sz > 0);
        unsigned char *wbytes = malloc(sz);
        size_t wlen = 0;
        CHECK(wbytes && boat_plugin_wire_encode(decoded, wbytes, sz, &wlen) && wlen == sz);
        CHECK(boat_plugin_wire_decode(wbytes, sz, back, &d));
        CHECK(back->has_music && back->music.voice_count == 3);
        CHECK(back->music.voices[0].wave == BOAT_MUSIC_JUNO_PAD
            && back->music.voices[1].wave == BOAT_MUSIC_FM_EPIANO
            && back->music.voices[2].wave == BOAT_MUSIC_PUNCH_KICK);
        // Reject out-of-range wave enum encoded onto the wire.
        decoded->music.voices[0].wave = BOAT_MUSIC_WAVE_COUNT;
        CHECK(boat_plugin_wire_encode(decoded, wbytes, sz, &wlen));
        CHECK(!boat_plugin_wire_decode(wbytes, sz, back, &d));
        free(wbytes);
    }
    free(rev);
    free(back);
    free(decoded);
    free(direct);
    return 0;
}

static const TestCase cases[] = {
    TEST_CASE(reference_matches_compiled),
    TEST_CASE(computed_definition),
    TEST_CASE(syntax_errors),
    TEST_CASE(runtime_errors),
    TEST_CASE(forbidden_facilities),
    TEST_CASE(invalid_fields),
    TEST_CASE(manifests),
    TEST_CASE(scene_contract),
    TEST_CASE(scene_berths),
    TEST_CASE(scene_appearance),
    TEST_CASE(scene_traffic),
    TEST_CASE(open_path_decode),
    TEST_CASE(open_leg_wire),
    TEST_CASE(marina_service_decode),
    TEST_CASE(marina_service_survey),
    TEST_CASE(free_scene_location),
    TEST_CASE(free_location_crossings),
    TEST_CASE(free_location_speed_bounds),
    TEST_CASE(free_location_finite_crossing),
    TEST_CASE(free_location_contacts),
    TEST_CASE(free_location_diagnostics),
    TEST_CASE(memory_exhaustion),
    TEST_CASE(instruction_budget),
    TEST_CASE(last_good_survives),
#ifndef _WIN32
    TEST_CASE(package_files),
    TEST_CASE(package_modules),
#endif
    TEST_CASE(manifest_modules),
    TEST_CASE(plugin_image),
    TEST_CASE(image_refused),
    TEST_CASE(require_modules),
    TEST_CASE(require_budgets),
    TEST_CASE(require_scene),
    TEST_CASE(navigable_water),
    TEST_CASE(tours),
    TEST_CASE(work_sites),
    TEST_CASE(free_objective),
    TEST_CASE(free_boats),
    TEST_CASE(free_cast),
    TEST_CASE(free_afloat),
    TEST_CASE(free_crowd),
    TEST_CASE(free_fleet),
    TEST_CASE(marks),
    TEST_CASE(hunt_objective),
    TEST_CASE(music_assets_and_wire),
};

int main(int argc, char **argv)
{
    return test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
}
