#include "wake_velocity/wake_velocity_music.h"

#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_velocity_music_platform.h"
#include "wake_velocity/wake_velocity_sound.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// SDL's audio thread. The controller writes silence itself while disabled or after an error.
static void render_adaptive(void *context, float *samples, unsigned frames)
{
    (void)wake_music_controller_render_pcm(context, samples, frames);
}

// Once this returns the audio thread is out of the controller, and stays out until play_adaptive.
static void pause_adaptive(WakeMusic *music)
{
    proteus_sdl_audio_set_playing(&music->adaptive, false);
}

static void play_adaptive(WakeMusic *music)
{
    if (!music->adaptive.stream && !music->adaptive_failed) {
        music->adaptive_failed = !proteus_sdl_audio_add(
            music->device, &music->adaptive, 2, true, render_adaptive, &music->controller);
        proteus_sdl_audio_set_gain(&music->adaptive, WAKE_SOUND_MIX_GAIN);
    }
    proteus_sdl_audio_set_playing(&music->adaptive, true);
}

// Losing its last cue frees the engine, so the audio thread must be out of it first.
static void before_owner_change(
    WakeMusic *music, const BoatPluginMusic *session_music, const BoatPluginMusic *room_music)
{
    if (!session_music && !room_music && !music->controller.default_music)
        pause_adaptive(music);
}

void wake_music_init(
    WakeMusic *music, const ProteusSdlAudio *device, unsigned user_choice, bool no_audio)
{
    if (!music)
        return;
    memset(music, 0, sizeof(*music));
    music->initialized = true;
    music->no_audio = no_audio;
    music->device = device;

    char sdk_path[4096] = { 0 };
    if (!no_audio)
        wake_music_platform_sdk_path(sdk_path, sizeof(sdk_path));

    WakeMusicControllerConfig cfg = {
        .user_choice = user_choice,
        .no_audio = no_audio,
        .audio_device_ready = !no_audio && device->device,
        .sdk_library = sdk_path[0] ? sdk_path : NULL,
        .seed = 1u,
    };
    wake_music_controller_init(&music->controller, &cfg);
}

void wake_music_close(WakeMusic *music)
{
    if (!music || !music->initialized)
        return;
    proteus_sdl_audio_remove(&music->adaptive); // Before the controller its thread renders from.
    wake_music_controller_destroy(&music->controller);
    if (!music->no_audio)
        wake_music_platform_reset();
    music->initialized = false;
}

void wake_music_set_default_music(WakeMusic *music, const BoatPluginMusic *default_music)
{
    if (music && music->initialized)
        wake_music_controller_set_default_music(&music->controller, default_music);
}

void wake_music_set_session_music(
    WakeMusic *music, const BoatPluginMusic *session_music, uint64_t owner_epoch, bool is_undo)
{
    if (!music || !music->initialized)
        return;
    before_owner_change(music, session_music, music->controller.room_music);
    wake_music_controller_set_session_music(
        &music->controller, session_music, owner_epoch, is_undo);
}

void wake_music_set_room_music(WakeMusic *music, const BoatPluginMusic *room_music)
{
    if (!music || !music->initialized)
        return;
    before_owner_change(music, music->controller.session_music, room_music);
    wake_music_controller_set_room_music(&music->controller, room_music);
}

void wake_music_note_reload_failure(WakeMusic *music)
{
    if (!music || !music->initialized)
        return;
    wake_music_controller_note_reload_failure(&music->controller);
}

bool wake_music_consume_objective(
    WakeMusic *music, const BoatPluginObjective *objective, unsigned owner_revision)
{
    if (!music || !music->initialized)
        return false;
    return wake_music_controller_consume_objective(&music->controller, objective, owner_revision);
}

BoatMusicSelectDecision wake_music_update(
    WakeMusic *music, const BoatMusicContext *context, double dt_seconds)
{
    BoatMusicSelectDecision decision = {
        .mode = BOAT_MUSIC_MODE_NONE,
        .pause_music = true,
        .mute_music = true,
    };
    if (!music || !music->initialized)
        return decision;

    decision = wake_music_controller_update(&music->controller, context, dt_seconds);

    if (music->controller.load_failures != music->reported_failures) {
        music->reported_failures = music->controller.load_failures;
        fprintf(stderr, "Music unavailable: %s\n", music->controller.last_error);
    }

    // Paused music keeps its place; losing focus pauses it too (boat_music_select).
    bool play = !music->no_audio && music->device->device && decision.play_music;
    if (play && decision.mode == BOAT_MUSIC_MODE_ADAPTIVE)
        play_adaptive(music);
    else
        pause_adaptive(music);
    return decision;
}

BoatMusicContext wake_music_build_context(BoatLocationId location_id, BoatVec2 boat_pos,
    float water_speed, float planing, float wave_spray, float engine_response, bool voyage_exposed,
    bool work_mode, bool course_mode, bool course_racing, bool room_race, bool room_racing,
    bool room_deathmatch, bool paused, bool focused)
{
    float speed = isfinite(water_speed) && water_speed > 0.0f ? water_speed : 0.0f;
    float speed_norm = fminf(speed / 12.0f, 1.0f);

    BoatMusicArea area = BOAT_MUSIC_AREA_HARBOUR;
    if (work_mode) {
        area = BOAT_MUSIC_AREA_WORK;
    } else if (course_mode || room_race) {
        area = BOAT_MUSIC_AREA_RACE;
    } else if (location_id == BOAT_LOCATION_OUTER) {
        float dist_from_dock = hypotf(boat_pos.x + 12.0f, boat_pos.y - 60.0f);
        if (voyage_exposed || dist_from_dock > 650.0f)
            area = BOAT_MUSIC_AREA_OPEN_WATER;
    } else if (location_id == BOAT_LOCATION_ARCHIPELAGO) {
        float dist_from_home = hypotf(boat_pos.x, boat_pos.y);
        if (voyage_exposed || dist_from_home > 250.0f)
            area = BOAT_MUSIC_AREA_OPEN_WATER;
    }

    BoatMusicActivity activity = BOAT_MUSIC_ACTIVITY_IDLE;
    if (work_mode) {
        activity = BOAT_MUSIC_ACTIVITY_WORKING;
    } else if ((course_mode && course_racing) || (room_race && room_racing)) {
        activity = BOAT_MUSIC_ACTIVITY_RACING;
    } else if (speed >= 0.5f || (isfinite(engine_response) && fabsf(engine_response) >= 0.1f)) {
        activity = BOAT_MUSIC_ACTIVITY_CRUISING;
    }

    float p = isfinite(planing) && planing > 0.0f ? fminf(planing, 1.0f) : 0.0f;
    float w = isfinite(wave_spray) && wave_spray > 0.0f ? fminf(wave_spray, 1.0f) : 0.0f;
    float intensity = fmaxf(p * 0.7f, w * 0.6f);
    if (voyage_exposed)
        intensity = fmaxf(intensity, 0.75f);
    if (activity == BOAT_MUSIC_ACTIVITY_RACING)
        intensity = fmaxf(intensity, 0.85f);
    if (room_deathmatch)
        intensity = fmaxf(intensity, 0.65f);
    intensity = fminf(fmaxf(intensity, 0.0f), 1.0f);

    return (BoatMusicContext) {
        .speed_mps = speed,
        .speed_norm = speed_norm,
        .area = area,
        .activity = activity,
        .intensity = intensity,
        .paused = paused,
        .focused = focused,
    };
}
