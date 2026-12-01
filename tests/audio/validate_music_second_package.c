// AM3.5: validate a second adaptive music package loaded with zero C engine edits,
// exercising plugin manifest/decode, BoatMusicCatalog resolution, BoatMusicContext +
// BoatMusicScheduler switching, and offline SunVox PCM comparison against music-audition.
#include "core/boat_room_definition.h"
#include "music/boat_music_engine.h"
#include "plugins/boat_music_catalog.h"
#include "plugins/boat_music_context.h"
#include "plugins/boat_music_package.h"
#include "plugins/boat_music_scheduler.h"
#include "plugins/boat_plugin.h"
#include "plugins/boat_plugin_catalog.h"
#include "plugins/boat_plugin_io.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

static bool load_via_game_pipeline(const char *directory, BoatMusicPackage *out_pkg)
{
    BoatPluginFiles *files = calloc(1, sizeof(*files));
    CHECK(files != NULL);
    BoatPluginDiagnostic diag = { 0 };
    BoatPluginStatus status = boat_plugin_read(directory, NULL, files, &diag);
    if (status != BOAT_PLUGIN_OK) {
        fprintf(stderr, "boat_plugin_read(%s) failed: %s:%s %s\n", directory, diag.file, diag.field,
            diag.message);
        free(files);
        return false;
    }
    BoatPluginManifest manifest = { 0 };
    status
        = boat_plugin_parse_manifest(files->manifest, files->manifest_size, NULL, &manifest, &diag);
    CHECK(status == BOAT_PLUGIN_OK && manifest.music_define && manifest.asset_count == 1);

    BoatPluginBundle bundle = boat_plugin_bundle(files);
    status = boat_music_package_decode_manifest(
        &manifest, &bundle, files->asset, files->asset_size, out_pkg, &diag);
    free(files);
    if (status != BOAT_PLUGIN_OK) {
        fprintf(stderr, "boat_music_package_decode_manifest(%s) failed: %s:%s %s\n", directory,
            diag.file, diag.field, diag.message);
        return false;
    }
    CHECK(boat_music_package_validate(out_pkg, &diag) == BOAT_PLUGIN_OK);
    return true;
}

static bool test_catalog_and_context_scheduler(
    const BoatMusicPackage *audition, const BoatMusicPackage *night)
{
    CHECK(strcmp(audition->id, "proteus.music-audition") == 0);
    CHECK(strcmp(audition->cue, "a-little-boat") == 0);
    CHECK(strcmp(night->id, "proteus.music-night-harbour") == 0);
    CHECK(strcmp(night->cue, "night-harbour") == 0);
    CHECK(night->tempo_milli_bpm == 72000u && night->phrase_ticks == 3072u);
    CHECK(night->transition_ticks == 384u && night->mood_count == 2u);
    CHECK(night->part_count == 4u && night->voice_count == 4u);
    CHECK(strcmp(night->moods[0].id, "harbour") == 0);
    CHECK(strcmp(night->moods[1].id, "open-water") == 0);
    CHECK(strlen(night->digest) == 64u && strlen(audition->digest) == 64u);
    CHECK(strcmp(night->digest, audition->digest) != 0);
    CHECK(strcmp(night->bank_digest, audition->bank_digest) != 0);

    BoatRoomMusicRef room_ref = {
        .present = true,
        .version = BOAT_ROOM_MUSIC_VERSION,
        .package_id = "proteus.music-night-harbour",
        .cue_id = "night-harbour",
    };
    CHECK(boat_music_hex_to_raw(night->digest, room_ref.sha256));

    BoatMusicCatalog catalog;
    boat_music_catalog_init(&catalog,
        &(BoatMusicCatalogConfig) {
            .plugins_dir = "plugins",
            .bundled = boat_plugin_catalog_table,
            .bundled_count = boat_plugin_catalog_count,
        });
    BoatMusicCatalogResolution res = boat_music_catalog_resolve(&catalog, &room_ref);
    CHECK(res.status == BOAT_MUSIC_CATALOG_RESOLVED && res.music != NULL);
    CHECK(strcmp(res.music->package.id, night->id) == 0);
    CHECK(strcmp(res.music->package.cue, night->cue) == 0);
    CHECK(strcmp(res.music->package.digest, night->digest) == 0);
    boat_plugin_music_release(res.music);
    boat_music_catalog_destroy(&catalog);

    // Virtual-clock BoatMusicContext + BoatMusicScheduler round-trip across 1-bar grid.
    BoatMusicContextState ctx_state;
    boat_music_context_init(&ctx_state, night, 0.75);
    CHECK(ctx_state.stable_mood == 0 && strcmp(ctx_state.stable_mood_id, "harbour") == 0);

    BoatMusicScheduler scheduler;
    BoatPluginDiagnostic diag = { 0 };
    CHECK(boat_music_scheduler_init(&scheduler));
    CHECK(boat_music_scheduler_start(&scheduler, night, 1u, 11u, &diag));

    BoatMusicContext harbour_ctx = {
        .speed_mps = 1.0f,
        .speed_norm = 0.08f,
        .area = BOAT_MUSIC_AREA_HARBOUR,
        .activity = BOAT_MUSIC_ACTIVITY_IDLE,
        .intensity = 0.05f,
        .focused = true,
    };
    unsigned mood_idx = 0;
    char mood_id[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
    for (int i = 0; i < 4; ++i) {
        CHECK(!boat_music_context_update(
            &ctx_state, night, &harbour_ctx, 0.25, &mood_idx, mood_id, sizeof(mood_id)));
    }

    BoatMusicContext open_ctx = {
        .speed_mps = 8.5f,
        .speed_norm = 0.72f,
        .area = BOAT_MUSIC_AREA_OPEN_WATER,
        .activity = BOAT_MUSIC_ACTIVITY_CRUISING,
        .intensity = 0.65f,
        .focused = true,
    };
    bool switched = false;
    for (int i = 0; i < 4; ++i) {
        if (boat_music_context_update(
                &ctx_state, night, &open_ctx, 0.25, &mood_idx, mood_id, sizeof(mood_id))) {
            switched = true;
            break;
        }
    }
    CHECK(switched && mood_idx == 1u && strcmp(mood_id, "open-water") == 0);
    CHECK(boat_music_scheduler_request_mood(&scheduler, night->cue, mood_id, 1u, 1u, &diag));

    BoatMusicEvent events[512];
    size_t event_count = 0;
    // 384 ticks at 72 BPM = 160,000 frames (3.333... s). Step in 4,000-frame virtual blocks.
    for (int b = 0; b < 50; ++b) {
        CHECK(boat_music_scheduler_step(&scheduler, 4000u, events, 512u, &event_count, &diag));
    }
    CHECK(boat_music_scheduler_active_mood(&scheduler) == 1u);
    CHECK(strcmp(boat_music_scheduler_active_mood_id(&scheduler), "open-water") == 0);

    switched = false;
    for (int i = 0; i < 4; ++i) {
        if (boat_music_context_update(
                &ctx_state, night, &harbour_ctx, 0.25, &mood_idx, mood_id, sizeof(mood_id))) {
            switched = true;
            break;
        }
    }
    CHECK(switched && mood_idx == 0u && strcmp(mood_id, "harbour") == 0);
    CHECK(boat_music_scheduler_request_mood(&scheduler, night->cue, mood_id, 1u, 1u, &diag));
    for (int b = 0; b < 50; ++b) {
        CHECK(boat_music_scheduler_step(&scheduler, 4000u, events, 512u, &event_count, &diag));
    }
    CHECK(boat_music_scheduler_active_mood(&scheduler) == 0u);
    CHECK(strcmp(boat_music_scheduler_active_mood_id(&scheduler), "harbour") == 0);

    boat_music_scheduler_shutdown(&scheduler);
    return true;
}

#ifdef PROTEUS_TEST_SUNVOX_LIBRARY
static bool render_package_pcm(const BoatMusicPackage *pkg, const char *mood_switch_target,
    uint64_t switch_at_frame, float *pcm_out, size_t total_frames, BoatMusicEngineStats *out_stats,
    char pcm_digest[65])
{
    char error[256] = { 0 };
    BoatMusicEngine engine;
    BoatPluginDiagnostic diag = { 0 };
    CHECK(boat_music_engine_init(&engine, PROTEUS_TEST_SUNVOX_LIBRARY, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, pkg, 1u, 7u, &diag, error, sizeof(error)));

    uint64_t rendered = 0;
    bool requested = false;
    while (rendered < (uint64_t)total_frames) {
        uint64_t step = (uint64_t)total_frames - rendered;
        if (!requested && rendered < switch_at_frame && rendered + step > switch_at_frame)
            step = switch_at_frame - rendered;
        if (step > 4096u)
            step = 4096u;
        CHECK(boat_music_engine_render(
            &engine, pcm_out + rendered * 2u, (unsigned)step, error, sizeof(error)));
        rendered += step;
        if (!requested && rendered == switch_at_frame && mood_switch_target) {
            CHECK(boat_music_engine_request_mood(
                &engine, pkg->cue, mood_switch_target, 1u, 1u, &diag));
            requested = true;
        }
    }

    CHECK(boat_music_engine_stats(&engine, out_stats));
    boat_music_engine_shutdown(&engine);

    CHECK(out_stats->non_finite == 0u);
    CHECK(out_stats->peak > 0.001 && out_stats->peak < 1.0);
    CHECK(out_stats->rms > 0.0002);
    for (size_t i = 0; i < total_frames * 2u; ++i)
        CHECK(isfinite(pcm_out[i]) && fabsf(pcm_out[i]) < 1.0f);

    boat_music_sha256_hex(pcm_out, total_frames * 2u * sizeof(float), pcm_digest);
    return true;
}

static bool test_offline_pcm_difference(
    const BoatMusicPackage *audition, const BoatMusicPackage *night)
{
    CHECK(boat_music_engine_has_backend());
    const size_t frames = (size_t)BOAT_MUSIC_SAMPLE_RATE * 4u; // 4.0 s = 192,000 stereo frames.
    float *pcm_audition = calloc(frames * 2u, sizeof(float));
    float *pcm_night = calloc(frames * 2u, sizeof(float));
    CHECK(pcm_audition && pcm_night);

    BoatMusicEngineStats stats_audition = { 0 };
    BoatMusicEngineStats stats_night = { 0 };
    char sha_audition[65] = { 0 };
    char sha_night[65] = { 0 };

    // Night Harbour switches across its 1-bar grid (3.333 s = 160,000 frames) inside the 4 s span.
    CHECK(render_package_pcm(
        audition, "open-water", 48000u, pcm_audition, frames, &stats_audition, sha_audition));
    CHECK(render_package_pcm(
        night, "open-water", 48000u, pcm_night, frames, &stats_night, sha_night));

    CHECK(stats_night.mood_switches == 1u);
    CHECK(strcmp(sha_audition, sha_night) != 0);

    double diff_sq = 0.0;
    float max_diff = 0.0f;
    for (size_t i = 0; i < frames * 2u; ++i) {
        float d = fabsf(pcm_audition[i] - pcm_night[i]);
        if (d > max_diff)
            max_diff = d;
        diff_sq += (double)d * (double)d;
    }
    double diff_rms = sqrt(diff_sq / (double)(frames * 2u));
    CHECK(max_diff > 0.005f && diff_rms > 0.0005);

    printf("second_package_pcm: audition_peak=%.5f audition_rms=%.5f night_peak=%.5f "
           "night_rms=%.5f diff_rms=%.5f max_diff=%.5f night_switches=%u\n",
        stats_audition.peak, stats_audition.rms, stats_night.peak, stats_night.rms, diff_rms,
        max_diff, stats_night.mood_switches);

    free(pcm_audition);
    free(pcm_night);
    return true;
}
#endif

int main(void)
{
    BoatMusicPackage *audition = calloc(1, sizeof(*audition));
    BoatMusicPackage *night = calloc(1, sizeof(*night));
    CHECK(audition && night);

    bool ok = load_via_game_pipeline("plugins/music-audition", audition)
        && load_via_game_pipeline("plugins/music-night-harbour", night)
        && test_catalog_and_context_scheduler(audition, night);

#ifdef PROTEUS_TEST_SUNVOX_LIBRARY
    if (ok)
        ok = test_offline_pcm_difference(audition, night);
#endif

    free(audition);
    free(night);
    if (!ok)
        return 1;
    printf("music_second_package: %u checks passed\n", checks);
    return 0;
}
