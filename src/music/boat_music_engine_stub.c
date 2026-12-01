#include "music/boat_music_engine.h"

#include <stdio.h>
#include <string.h>

static bool stub_fail(
    BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity, const char *field)
{
    static const char msg[] = "adaptive music SunVox backend is not built in";
    if (diagnostic) {
        *diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_IO };
        snprintf(diagnostic->file, sizeof(diagnostic->file), "music");
        snprintf(diagnostic->field, sizeof(diagnostic->field), "%s", field ? field : "music");
        snprintf(diagnostic->message, sizeof(diagnostic->message), "%s", msg);
    }
    if (error && error_capacity)
        snprintf(error, error_capacity, "%s", msg);
    return false;
}

bool boat_music_engine_has_backend(void) { return false; }

bool boat_music_engine_init(
    BoatMusicEngine *engine, const char *sdk_library, char *error, size_t error_capacity)
{
    (void)sdk_library;
    if (engine)
        memset(engine, 0, sizeof(*engine));
    return stub_fail(NULL, error, error_capacity, "music.backend");
}

void boat_music_engine_shutdown(BoatMusicEngine *engine)
{
    if (engine)
        memset(engine, 0, sizeof(*engine));
}

void boat_music_engine_set_asset_check(
    BoatMusicEngine *engine, BoatMusicAssetCheckFn check, void *user)
{
    (void)engine;
    (void)check;
    (void)user;
}

void boat_music_engine_evict_undo_resource(BoatMusicEngine *engine, const char *bank_digest)
{
    (void)engine;
    (void)bank_digest;
}

void boat_music_engine_set_owner_generation(BoatMusicEngine *engine, unsigned owner_generation)
{
    (void)engine;
    (void)owner_generation;
}

bool boat_music_engine_start(BoatMusicEngine *engine, const BoatMusicPackage *package,
    unsigned owner_generation, uint32_t seed, BoatPluginDiagnostic *diagnostic, char *error,
    size_t error_capacity)
{
    (void)engine;
    (void)package;
    (void)owner_generation;
    (void)seed;
    return stub_fail(diagnostic, error, error_capacity, "music");
}

bool boat_music_engine_stage_package(BoatMusicEngine *engine, const BoatMusicPackage *package,
    BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    (void)engine;
    (void)package;
    return stub_fail(diagnostic, error, error_capacity, "music.stage");
}

bool boat_music_engine_stage_bundle(BoatMusicEngine *engine, const BoatPluginBundle *bundle,
    const char *bank, size_t bank_size, BoatPluginDiagnostic *diagnostic, char *error,
    size_t error_capacity)
{
    (void)engine;
    (void)bundle;
    (void)bank;
    (void)bank_size;
    return stub_fail(diagnostic, error, error_capacity, "music.stage");
}

bool boat_music_engine_commit(BoatMusicEngine *engine, BoatPluginDiagnostic *diagnostic)
{
    (void)engine;
    return stub_fail(diagnostic, NULL, 0, "music.commit");
}

bool boat_music_engine_undo(
    BoatMusicEngine *engine, BoatPluginDiagnostic *diagnostic, char *error, size_t error_capacity)
{
    (void)engine;
    return stub_fail(diagnostic, error, error_capacity, "music.undo");
}

void boat_music_engine_discard(BoatMusicEngine *engine) { (void)engine; }

bool boat_music_engine_sync_slots(BoatMusicEngine *engine, char *error, size_t error_capacity)
{
    (void)engine;
    return stub_fail(NULL, error, error_capacity, "music.slots");
}

bool boat_music_engine_request_mood(BoatMusicEngine *engine, const char *cue, const char *mood,
    unsigned owner_revision, unsigned owner_generation, BoatPluginDiagnostic *diagnostic)
{
    (void)engine;
    (void)cue;
    (void)mood;
    (void)owner_revision;
    (void)owner_generation;
    return stub_fail(diagnostic, NULL, 0, "music.request");
}

bool boat_music_engine_consume_objective(BoatMusicEngine *engine,
    const BoatPluginObjective *objective, unsigned owner_revision, BoatPluginDiagnostic *diagnostic)
{
    (void)engine;
    (void)objective;
    (void)owner_revision;
    return stub_fail(diagnostic, NULL, 0, "music.request");
}

bool boat_music_engine_set_part_control(BoatMusicEngine *engine, unsigned part, uint16_t gain_q16,
    uint16_t brightness_q16, BoatPluginDiagnostic *diagnostic)
{
    (void)engine;
    (void)part;
    (void)gain_q16;
    (void)brightness_q16;
    return stub_fail(diagnostic, NULL, 0, "music.control");
}

bool boat_music_engine_render(
    BoatMusicEngine *engine, float *stereo_out, unsigned frames, char *error, size_t error_capacity)
{
    (void)engine;
    if (stereo_out && frames)
        memset(stereo_out, 0, (size_t)frames * 2 * sizeof(*stereo_out));
    return stub_fail(NULL, error, error_capacity, "music.render");
}

void boat_music_engine_snapshot(BoatMusicEngine *engine, BoatMusicEngineSnapshot *out)
{
    (void)engine;
    if (out)
        memset(out, 0, sizeof(*out));
}

bool boat_music_engine_stats(BoatMusicEngine *engine, BoatMusicEngineStats *out)
{
    (void)engine;
    if (out)
        memset(out, 0, sizeof(*out));
    return false;
}

bool boat_music_engine_slot_info(BoatMusicEngine *engine, unsigned slot, BoatMusicSlotInfo *out)
{
    (void)engine;
    (void)slot;
    if (out)
        memset(out, 0, sizeof(*out));
    return false;
}

bool boat_music_engine_part_control(
    BoatMusicEngine *engine, unsigned part, uint16_t *gain_q16, uint16_t *brightness_q16)
{
    (void)engine;
    (void)part;
    (void)gain_q16;
    (void)brightness_q16;
    return false;
}

size_t boat_music_engine_format_diagnostic(
    BoatMusicEngine *engine, const BoatPluginDiagnostic *diagnostic, char *out, size_t capacity)
{
    (void)engine;
    (void)diagnostic;
    if (out && capacity)
        out[0] = '\0';
    return 0;
}
