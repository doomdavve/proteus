// Pure soundtrack selection precedence, pause/focus rules, and backend/stub checks.
#include "music/boat_music_engine.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/boat_music_select.h"

#include <stdio.h>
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

static bool test_soundtrack_parsing(void)
{
    unsigned choice = 99;
    CHECK(boat_music_parse("a-little-boat", &choice) && choice == BOAT_MUSIC_LITTLE_BOAT);
    CHECK(boat_music_parse("acid-wake", &choice) && choice == BOAT_MUSIC_ACID_WAKE);
    CHECK(boat_music_parse("auto", &choice) && choice == BOAT_MUSIC_AUTO);
    CHECK(boat_music_parse("off", &choice) && choice == BOAT_MUSIC_OFF);
    CHECK(!boat_music_parse("unknown", &choice));
    CHECK(!boat_music_parse(NULL, &choice));
    CHECK(!strcmp(boat_music(BOAT_MUSIC_AUTO)->id, "auto"));
    CHECK(!strcmp(boat_music(BOAT_MUSIC_AUTO)->label, "AUTO"));
    CHECK(boat_music(BOAT_MUSIC_AUTO)->asset == NULL);
    CHECK(!strcmp(boat_music(999)->id, "a-little-boat"));
    return true;
}

static bool test_selection_precedence(void)
{
    // 1. Off always wins over active adaptive cue, but leaves engine/water SFX active.
    BoatMusicSelectInput in = {
        .user_choice = BOAT_MUSIC_OFF,
        .no_audio = false,
        .audio_device_ready = true,
        .backend_available = true,
        .adaptive_state = BOAT_MUSIC_ADAPTIVE_READY,
        .has_active_cue = true,
        .paused = false,
        .focused = true,
    };
    BoatMusicSelectDecision d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE);
    CHECK(d.fixed_track == BOAT_MUSIC_OFF);
    CHECK(!d.play_music && d.pause_music && d.mute_music);
    CHECK(!d.retain_active_cue && !d.fallback_to_fixed);
    CHECK(d.allow_sfx);

    // 2. --no-audio disables both music and SFX.
    in.user_choice = BOAT_MUSIC_LITTLE_BOAT;
    in.no_audio = true;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_NONE && !d.play_music && !d.allow_sfx);

    // 3. Explicit fixed track overrides active adaptive package.
    in.no_audio = false;
    in.user_choice = BOAT_MUSIC_ACID_WAKE;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_FIXED_XM);
    CHECK(d.fixed_track == BOAT_MUSIC_ACID_WAKE);
    CHECK(!d.retain_active_cue && !d.fallback_to_fixed);
    CHECK(d.play_music && !d.pause_music && !d.mute_music && d.allow_sfx);

    in.user_choice = BOAT_MUSIC_LITTLE_BOAT;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_FIXED_XM);
    CHECK(d.fixed_track == BOAT_MUSIC_LITTLE_BOAT);
    CHECK(!d.retain_active_cue && !d.fallback_to_fixed);

    // 4. Auto selects adaptive cue when backend is present and cue is READY.
    in.user_choice = BOAT_MUSIC_AUTO;
    in.adaptive_state = BOAT_MUSIC_ADAPTIVE_READY;
    in.has_active_cue = true;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE);
    CHECK(d.fixed_track == BOAT_MUSIC_OFF);
    CHECK(!d.retain_active_cue && !d.fallback_to_fixed);
    CHECK(d.play_music && !d.pause_music && !d.mute_music);

    // 5. Auto retains active cue across failed reload (retain_active_cue == true).
    in.adaptive_state = BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED;
    in.has_active_cue = true;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE);
    CHECK(d.retain_active_cue && !d.fallback_to_fixed);

    // 6. Failed initial prep (no active cue) falls back cleanly to BOAT_MUSIC_LITTLE_BOAT.
    in.adaptive_state = BOAT_MUSIC_ADAPTIVE_INITIAL_FAILED;
    in.has_active_cue = false;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_FIXED_XM);
    CHECK(d.fixed_track == BOAT_MUSIC_LITTLE_BOAT);
    CHECK(!d.retain_active_cue && d.fallback_to_fixed);

    // 7. Missing adaptive cue or missing backend falls back cleanly to BOAT_MUSIC_LITTLE_BOAT.
    in.adaptive_state = BOAT_MUSIC_ADAPTIVE_NONE;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_FIXED_XM && d.fixed_track == BOAT_MUSIC_LITTLE_BOAT);
    CHECK(d.fallback_to_fixed);

    in.adaptive_state = BOAT_MUSIC_ADAPTIVE_READY;
    in.has_active_cue = true;
    in.backend_available = false;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_FIXED_XM && d.fixed_track == BOAT_MUSIC_LITTLE_BOAT);
    CHECK(!d.retain_active_cue && d.fallback_to_fixed);

    // 8. Pause and focus mute/pause rules.
    in.backend_available = true;
    in.paused = true;
    in.focused = true;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE);
    CHECK(!d.play_music && d.pause_music && !d.mute_music);

    in.paused = false;
    in.focused = false;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE);
    CHECK(!d.play_music && d.pause_music && d.mute_music);

    in.focused = true;
    in.audio_device_ready = false;
    d = boat_music_select_resolve(&in);
    CHECK(d.mode == BOAT_MUSIC_MODE_ADAPTIVE);
    CHECK(!d.play_music && d.pause_music && !d.mute_music);
    return true;
}

static bool test_runtime_backend_probe(void)
{
#ifdef PROTEUS_EXPECT_SUNVOX_BACKEND
    CHECK(boat_music_engine_has_backend() == (PROTEUS_EXPECT_SUNVOX_BACKEND != 0));
#endif
    BoatMusicEngine engine;
    char error[256] = { 0 };
    CHECK(!boat_music_engine_init(&engine, "/nonexistent/sunvox.lib", error, sizeof(error)));
    CHECK(error[0] != '\0');

    float pcm[8] = { 1.0f, -1.0f, 0.5f, -0.5f, 0.25f, -0.25f, 0.125f, -0.125f };
    error[0] = '\0';
    CHECK(!boat_music_engine_render(&engine, pcm, 4, error, sizeof(error)));
    CHECK(error[0] != '\0');
    for (unsigned i = 0; i < 8; ++i)
        CHECK(pcm[i] == 0.0f);

    BoatMusicEngineSnapshot snap;
    memset(&snap, 0xa5, sizeof(snap));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(!snap.initialized && !snap.active);
    boat_music_engine_shutdown(&engine);
    return true;
}

int main(void)
{
    if (!test_soundtrack_parsing() || !test_selection_precedence() || !test_runtime_backend_probe())
        return 1;
    printf("music select: %u checks passed\n", checks);
    return 0;
}
