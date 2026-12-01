#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "support/boat_test_flat_package.h"
#include "wake_velocity/wake_velocity_plugin.h"

#include <math.h>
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

static void fault(const char *value)
{
#ifdef _WIN32
    _putenv_s("PROTEUS_STAGE_TEST_FAULT", value);
#else
    setenv("PROTEUS_STAGE_TEST_FAULT", value, 1);
#endif
}

static int worker(int (*real)(void))
{
    const char *mode = getenv("PROTEUS_STAGE_TEST_FAULT");
    if (mode && !strcmp(mode, "invalid")) {
        puts("invalid output");
        return 0;
    }
    if (mode && !strcmp(mode, "oversized")) {
        for (unsigned i = 0; i < 4097; ++i)
            putchar('x');
        return 0;
    }
    if (mode && !strcmp(mode, "stuck")) {
        for (;;) { }
    }
    return real();
}

static bool replace_once(
    char *text, size_t *size, size_t capacity, const char *from, const char *to)
{
    char *at = strstr(text, from);
    size_t from_size = strlen(from), to_size = strlen(to);
    if (!at || strstr(at + 1, from) || *size - from_size + to_size > capacity)
        return false;
    memmove(at + to_size, at + from_size, *size - (size_t)(at - text) - from_size);
    memcpy(at, to, to_size);
    *size = *size - from_size + to_size;
    return true;
}

static void rename_manifest(BoatPluginFiles *files)
{
    // Same-length harmless display edit, preserving immutable source and gameplay.
    char *name = strstr(files->manifest, "Shelter");
    if (name)
        name[0] = 's';
}

static int completed(BoatPluginStageJob *job, BoatPluginHost *host)
{
    // No wall-clock sleeps or simulated timeout. Process completion is an external event;
    // CTest supplies the failure deadline. Deadline behavior itself uses a virtual clock below.
    int result;
    while (!(result = boat_plugin_stage_poll(job, host, .25))) { }
    return result;
}

static int answered(BoatPluginStageJob *job, char *text, size_t capacity, BoatPluginDiagnostic *d)
{
    // No wall-clock sleeps or simulated timeout. Process completion is an external event;
    // CTest supplies the failure deadline. Deadline behavior itself uses a virtual clock below.
    int result;
    while (!(result = boat_plugin_query_poll(job, text, capacity, d, .25))) { }
    return result;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--plugin-stage-worker"))
        return worker(boat_plugin_stage_worker);
    if (argc == 2 && !strcmp(argv[1], "--plugin-query-worker"))
        return worker(boat_plugin_query_worker);
    BoatPluginFiles *files = calloc(1, sizeof(*files));
    WakePlugin *plugin = calloc(1, sizeof(*plugin));
    WakePluginPreview *checkpoint = calloc(1, sizeof(*checkpoint));
    CHECK(files && plugin && checkpoint);
    BoatPluginDiagnostic d;
    CHECK(boat_plugin_read("plugins/shelter-tour", NULL, files, &d) == BOAT_PLUGIN_OK);
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location_find("outer")));
    BoatSession session;
    boat_session_init(&session, &resources, (BoatWater) { 0 });
    CHECK(wake_plugin_open(plugin, "plugins/shelter-tour", &session, 0));
    plugin->watching = false;
    BoatPluginHost *host = &plugin->host;
    rename_manifest(files);
    BoatPluginStageJob *job = boat_plugin_stage_start(argv[0], host, files, 0);
    CHECK(job);
    plugin->staging = job;
    CHECK(!wake_plugin_preview_save(checkpoint, plugin, &session));
    CHECK(boat_session_step(&session, (BoatInput) { .throttle_rate = 1 }));
    CHECK(completed(job, host) == 1);
    CHECK(host->change == BOAT_PLUGIN_RENAMED && host->held);
    CHECK(boat_plugin_host_active(host)->number == 1 && session.tick == 1);
    wake_plugin_close(plugin, &session);
    unsigned before = host->numbered;
    job = boat_plugin_stage_start(argv[0], host, files, 0);
    CHECK(job && completed(job, host) == 1);
    CHECK(host->numbered == before); // Repeated held candidate keeps its number.
    boat_plugin_stage_close(job);
    CHECK(!wake_plugin_frame(plugin, &session, false, false, true, .5));
    CHECK(host->epoch == 1 && boat_plugin_host_active(host)->number == 2 && session.tick == 1);
    CHECK(session.voyage.route == &boat_plugin_host_active(host)->voyage.route);
    CHECK(wake_plugin_preview_save(checkpoint, plugin, &session));

    // A job pinned to R2 is stale even after R2 -> R3 -> R2 (same number, new epoch).
    job = boat_plugin_stage_start(argv[0], host, files, 0);
    CHECK(job);
    char *name = strstr(files->manifest, "shelter tour");
    CHECK(name);
    name[0] = 'S';
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    CHECK(boat_plugin_host_stage(host, &bundle) && boat_plugin_host_commit(host));
    CHECK(boat_plugin_host_undo(host) && boat_plugin_host_commit(host));
    CHECK(boat_plugin_host_active(host)->number == 2); // Same base number, newer epoch.
    name[0] = 's';
    CHECK(boat_plugin_stage_poll(job, host, .25) == -1);
    CHECK(strstr(host->diagnostic.message, "stale"));
    boat_plugin_stage_close(job);

    // Virtual deadline kills/reaps a genuinely stuck process; close also cancels in flight.
    fault("stuck");
    job = boat_plugin_stage_start(argv[0], host, files, 0);
    CHECK(job && boat_plugin_stage_poll(job, host, 5) == -1);
    CHECK(strstr(host->diagnostic.message, "deadline"));
    boat_plugin_stage_close(job);
    plugin->staging = boat_plugin_stage_start(argv[0], host, files, 0);
    CHECK(plugin->staging);
    unsigned active = boat_plugin_host_active(host)->number;
    CHECK(!wake_plugin_frame(plugin, &session, false, true, false, .25));
    CHECK(!plugin->staging && boat_plugin_host_active(host)->number == active);
    fault("");

    for (unsigned i = 0; i < 2; ++i) {
        fault(i ? "oversized" : "invalid");
        job = boat_plugin_stage_start(argv[0], host, files, 0);
        CHECK(job && completed(job, host) == -1);
        CHECK(boat_plugin_host_active(host)->number == active);
        boat_plugin_stage_close(job);
    }
    fault("");
    // Console queries share the worker lifecycle: answer, syntax error, exact deadline, cancel,
    // faults.
    char text[BOAT_PLUGIN_QUERY_REPLY_MAX];
    BoatPluginDiagnostic qd;
    unsigned numbered = host->numbered;
    static char long_expression[BOAT_PLUGIN_QUERY_MAX + 1];
    job = boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, files->source,
        files->source_size, "def.voyage.shelters[1].name", 0);
    CHECK(job);
    qd = (BoatPluginDiagnostic) { 0 };
    CHECK(answered(job, text, sizeof(text), &qd) == 1 && text[0]);
    boat_plugin_stage_close(job);
    CHECK(host->numbered == numbered && boat_plugin_host_active(host)->number == active);
    job = boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, "return !!!", 10,
        "def.voyage.shelters[1].name", 0);
    CHECK(job && answered(job, text, sizeof(text), &qd) == -1 && qd.status == BOAT_PLUGIN_SYNTAX);
    boat_plugin_stage_close(job);
    fault("stuck");
    job = boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, files->source,
        files->source_size, "def.voyage.shelters[1].name", 0);
    CHECK(job);
    CHECK(boat_plugin_query_poll(job, text, sizeof(text), &qd, 4.75) == 0);
    qd = (BoatPluginDiagnostic) { 0 };
    CHECK(boat_plugin_query_poll(job, text, sizeof(text), &qd, 5) == -1);
    CHECK(!qd.message[0]); // Native reports no deadline message.
    boat_plugin_stage_close(job);
    job = boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, files->source,
        files->source_size, "def.voyage.shelters[1].name", 0);
    CHECK(job);
    boat_plugin_stage_close(job);
    fault("");
    for (unsigned i = 0; i < 2; ++i) {
        fault(i ? "oversized" : "invalid");
        job = boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, files->source,
            files->source_size, "def.voyage.shelters[1].name", 0);
        CHECK(job && answered(job, text, sizeof(text), &qd) == -1);
        boat_plugin_stage_close(job);
    }
    fault("");
    memset(long_expression, 'x', BOAT_PLUGIN_QUERY_MAX);
    long_expression[BOAT_PLUGIN_QUERY_MAX] = 0;
    CHECK(!boat_plugin_query_start(NULL, files->manifest, files->manifest_size, files->source,
        files->source_size, "def.voyage.shelters[1].name", 0));
    CHECK(!boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, files->source,
        files->source_size, "def.voyage.shelters[1].name", NAN));
    CHECK(!boat_plugin_query_start(argv[0], files->manifest, files->manifest_size, files->source,
        files->source_size, long_expression, 0));
    CHECK(host->numbered == numbered);
    // Worker syntax errors retain committed state, source and native route.
    memcpy(files->source, "return !!!", 10);
    files->source_size = 10;
    uint64_t objective = boat_plugin_objective_digest(&plugin->run.objective);
    job = boat_plugin_stage_start(argv[0], host, files, 0);
    CHECK(job && completed(job, host) == -1 && host->diagnostic.status == BOAT_PLUGIN_SYNTAX);
    CHECK(boat_plugin_host_active(host)->number == active);
    CHECK(boat_plugin_objective_digest(&plugin->run.objective) == objective);
    boat_plugin_stage_close(job);
    CHECK(!boat_plugin_stage_start("/missing/worker", host, files, 0));
    CHECK(!boat_plugin_stage_start(argv[0], host, files, NAN));

    // The PST5 worker carries the scene envelope, including traffic routes and gull cues,
    // back with the voyage data. This uses a separate host so the shelter-tour objective package
    // remains an independent control.
    BoatPluginFiles *scene_files = calloc(1, sizeof(*scene_files));
    CHECK(scene_files
        && boat_plugin_read("plugins/harbor-life", NULL, scene_files, &d) == BOAT_PLUGIN_OK
        && boat_test_flatten_package(scene_files));
    BoatPluginBundle scene_bundle = boat_plugin_bundle(scene_files);
    static BoatPluginHost scene_host;
    CHECK(boat_plugin_host_start(&scene_host, resources.definition, &resources.map, &scene_bundle));
    CHECK(boat_plugin_host_active(&scene_host)->voyage.has_scene);
    uint64_t scene_digest = boat_plugin_host_active(&scene_host)->voyage.scene_digest;
    CHECK(scene_digest
        && scene_digest == boat_scene_digest(&boat_plugin_host_active(&scene_host)->voyage.scene));
    CHECK(replace_once(scene_files->manifest, &scene_files->manifest_size,
        sizeof(scene_files->manifest), "Harbor life", "Harbor scenes"));
    job = boat_plugin_stage_start(argv[0], &scene_host, scene_files, 0);
    CHECK(job && completed(job, &scene_host) == 1);
    CHECK(scene_host.change == BOAT_PLUGIN_RENAMED && boat_plugin_host_held(&scene_host));
    const BoatPluginVoyage *held_scene = &boat_plugin_host_held(&scene_host)->voyage;
    CHECK(held_scene->has_scene && held_scene->scene.version == BOAT_SCENE_VERSION);
    CHECK(held_scene->scene.berth_count == 12 && held_scene->scene.module_count == 13);
    CHECK(held_scene->scene.traffic_present && held_scene->scene.traffic.actor_count == 4);
    CHECK(!strcmp(held_scene->scene.traffic.actors[0].id, "passing"));
    CHECK(held_scene->scene.gulls_present && held_scene->scene.gulls.flock_count == 1
        && held_scene->scene.gulls.flocks[0].cue_count == 2);
    CHECK(held_scene->scene_digest == scene_digest
        && boat_scene_digest(&held_scene->scene) == scene_digest);
    boat_plugin_stage_close(job);
    CHECK(!strcmp(held_scene->scene.berths[7].appearance.name, "MIRA")
        && held_scene->scene.berths[7].appearance.length == 5.2f
        && held_scene->scene.berths[8].appearance.length == 6.6f);
    CHECK(replace_once(scene_files->source, &scene_files->source_size, sizeof(scene_files->source),
        "name = \"MIRA\"", "name = \"TIDE\""));
    job = boat_plugin_stage_start(argv[0], &scene_host, scene_files, 0);
    CHECK(job && completed(job, &scene_host) == 1);
    CHECK(scene_host.change == BOAT_PLUGIN_RENAMED);
    CHECK(!strcmp(
        boat_plugin_host_held(&scene_host)->voyage.scene.berths[7].appearance.name, "TIDE"));
    CHECK(boat_plugin_host_active(&scene_host)->voyage.scene_digest == scene_digest);
    boat_plugin_stage_close(job);
    free(scene_files);

    // AM3.1: music.define package with bank.json stages through the isolated worker and retains its
    // validated BoatMusicPackage + asset across edit and Undo.
    BoatPluginFiles *music_files = calloc(1, sizeof(*music_files));
    static BoatPluginHost music_host;
    CHECK(music_files
        && boat_plugin_read("plugins/music-audition", NULL, music_files, &d) == BOAT_PLUGIN_OK
        && music_files->asset_size == 485);
    CHECK(boat_plugin_host_start_files(
        &music_host, resources.definition, &resources.map, music_files));
    const BoatPluginRevision *m1 = boat_plugin_host_active(&music_host);
    CHECK(m1->has_music && m1->music && m1->music->asset_size == 485);
    char expected_digest[65];
    snprintf(expected_digest, sizeof(expected_digest), "%s", m1->music->package.digest);
    CHECK(replace_once(music_files->source, &music_files->source_size, sizeof(music_files->source),
        "tempo_milli_bpm = 84000", "tempo_milli_bpm = 86000"));
    job = boat_plugin_stage_start(argv[0], &music_host, music_files, 0);
    CHECK(job && completed(job, &music_host) == 1);
    CHECK(music_host.change == BOAT_PLUGIN_LIVE && boat_plugin_host_held(&music_host));
    const BoatPluginRevision *m2 = boat_plugin_host_commit(&music_host);
    CHECK(m2 && m2->has_music && m2->music && m2->music->package.tempo_milli_bpm == 86000);
    CHECK(strcmp(m2->music->package.digest, expected_digest) != 0);
    boat_plugin_stage_close(job);
    CHECK(boat_plugin_host_undo(&music_host));
    const BoatPluginRevision *m_undo = boat_plugin_host_commit(&music_host);
    CHECK(m_undo && m_undo->has_music && m_undo->music
        && !strcmp(m_undo->music->package.digest, expected_digest));
    boat_plugin_host_destroy(&music_host);
    free(music_files);

    // Drive the actual live F5/async completion path through a relocated executable/package.
    CHECK(boat_plugin_read("plugins/shelter-tour", NULL, files, &d) == BOAT_PLUGIN_OK);
    FILE *output = fopen(BOAT_PLUGIN_STAGE_DIR "/plugin.json", "wb");
    CHECK(
        output && fwrite(files->manifest, 1, files->manifest_size, output) == files->manifest_size);
    CHECK(!fclose(output));
    output = fopen(BOAT_PLUGIN_STAGE_DIR "/main.lua", "wb");
    CHECK(output && fwrite(files->source, 1, files->source_size, output) == files->source_size);
    CHECK(!fclose(output));
    plugin->directory = BOAT_PLUGIN_STAGE_DIR;
    plugin->stage_executable = argv[0];
    CHECK(!wake_plugin_frame(plugin, &session, true, false, false, 0));
    CHECK(plugin->staging && boat_plugin_host_active(host)->number == active);
    CHECK(boat_session_step(&session, (BoatInput) { 0 }));
    while (plugin->staging)
        CHECK(!wake_plugin_frame(plugin, &session, false, false, false, .25));
    CHECK(!plugin->alert && boat_plugin_host_active(host)->number != active);
    CHECK(session.voyage.route == &boat_plugin_host_active(host)->voyage.route);
    CHECK(boat_plugin_objective_digest(&plugin->run.objective) == objective && session.tick == 2);
    boat_session_destroy(&session);
    boat_world_resources_destroy(&resources);
    free(checkpoint);
    free(plugin);
    free(files);
    puts("isolated staging: checked data, live ticks, held apply, Undo, stale epochs, deadlines, "
         "cancellation, worker faults, queries OK");
    return 0;
}
