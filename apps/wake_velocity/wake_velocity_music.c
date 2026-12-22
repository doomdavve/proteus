#include "wake_velocity/wake_velocity_music.h"

#include "audio/xm_audio.h"
#include "platform/boat_assets.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_velocity_music_platform.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { WAKE_MUSIC_STREAM_BUFFER_FRAMES = 2048 };

static WakeMusic *g_active_wake_music;

static void wake_music_audio_callback(void *buffer, unsigned frames)
{
    WakeMusic *wm = g_active_wake_music;
    float *out = buffer;
    if (!out || !frames)
        return;
    if (!wm || atomic_load_explicit(&wm->audio_quit, memory_order_acquire)
        || !atomic_load_explicit(&wm->adaptive_playing, memory_order_acquire)
        || atomic_load_explicit(&wm->audio_error, memory_order_acquire)) {
        memset(out, 0, (size_t)frames * 2u * sizeof(*out));
        return;
    }
    if (!wake_music_controller_render_pcm(&wm->controller, out, frames)) {
        memset(out, 0, (size_t)frames * 2u * sizeof(*out));
        atomic_store_explicit(&wm->audio_error, true, memory_order_release);
    }
}

static void stop_xm_stream(WakeMusic *wm)
{
    if (!wm->xm_ready)
        return;
    StopMusicStream(wm->xm_stream);
    UnloadMusicStream(wm->xm_stream);
    wm->xm_stream = (Music) { 0 };
    wm->xm_ready = false;
    wm->xm_paused = false;
    wm->xm_track = BOAT_MUSIC_OFF;
}

static void pause_xm_stream(WakeMusic *wm)
{
    if (!wm->xm_ready || wm->xm_paused)
        return;
    PauseMusicStream(wm->xm_stream);
    wm->xm_paused = true;
}

static void ensure_xm_stream(WakeMusic *wm, unsigned track_id)
{
    if (wm->xm_ready && wm->xm_track == track_id)
        return;
    stop_xm_stream(wm);
    const BoatMusic *track = boat_music(track_id);
    if (!track || !track->asset)
        return;
    char music_path[4096];
    if (!boat_asset_path(music_path, sizeof(music_path), track->asset)) {
        if (!wm->xm_warned_missing) {
            TraceLog(LOG_WARNING, "Boating background music asset could not be located");
            wm->xm_warned_missing = true;
        }
        return;
    }
    wm->xm_stream = LoadMusicStream(music_path);
    wm->xm_ready = IsMusicValid(wm->xm_stream);
    if (wm->xm_ready && !xm_music_start_at(&wm->xm_stream, music_path, 0)) {
        UnloadMusicStream(wm->xm_stream);
        wm->xm_stream = (Music) { 0 };
        wm->xm_ready = false;
    }
    if (!wm->xm_ready) {
        if (!wm->xm_warned_missing) {
            TraceLog(LOG_WARNING, "Boating background music could not be loaded");
            wm->xm_warned_missing = true;
        }
        return;
    }
    wm->xm_stream.looping = true;
    wm->xm_track = track_id;
    wm->xm_volume = track->volume;
    SetMusicVolume(wm->xm_stream, wm->xm_volume);
    PlayMusicStream(wm->xm_stream);
    wm->xm_paused = false;
}

static void pause_adaptive_stream(WakeMusic *wm)
{
    atomic_store_explicit(&wm->adaptive_playing, false, memory_order_release);
    if (!wm->adaptive_stream_ready || wm->adaptive_stream_paused)
        return;
    PauseAudioStream(wm->adaptive_stream);
    wm->adaptive_stream_paused = true;
}

static void ensure_adaptive_stream(WakeMusic *wm)
{
    if (wm->adaptive_stream_ready)
        return;
    if (!IsAudioDeviceReady())
        return;
    SetAudioStreamBufferSizeDefault(WAKE_MUSIC_STREAM_BUFFER_FRAMES);
    wm->adaptive_stream = LoadAudioStream(BOAT_MUSIC_SAMPLE_RATE, 32, 2);
    SetAudioStreamBufferSizeDefault(0);
    if (!IsAudioStreamValid(wm->adaptive_stream)) {
        TraceLog(LOG_WARNING, "Adaptive music stream could not be created");
        return;
    }
    wm->adaptive_stream_ready = true;
    wm->adaptive_stream_volume = 1.0f;
    atomic_store_explicit(&wm->audio_quit, false, memory_order_release);
    atomic_store_explicit(&wm->adaptive_playing, false, memory_order_release);
    atomic_store_explicit(&wm->audio_error, false, memory_order_release);
    g_active_wake_music = wm;
    SetAudioStreamCallback(wm->adaptive_stream, wake_music_audio_callback);
    wm->adaptive_callback_attached = true;
    PlayAudioStream(wm->adaptive_stream);
    PauseAudioStream(wm->adaptive_stream);
    wm->adaptive_stream_paused = true;
}

void wake_music_init(WakeMusic *music, unsigned user_choice, bool no_audio)
{
    if (!music)
        return;
    memset(music, 0, sizeof(*music));
    music->initialized = true;
    music->no_audio = no_audio;
    music->xm_track = BOAT_MUSIC_OFF;
    music->adaptive_stream_volume = 1.0f;
    atomic_init(&music->adaptive_playing, false);
    atomic_init(&music->audio_quit, false);
    atomic_init(&music->audio_error, false);

    char sdk_path[4096] = { 0 };
    if (!no_audio)
        wake_music_platform_sdk_path(sdk_path, sizeof(sdk_path));

    WakeMusicControllerConfig cfg = {
        .user_choice = user_choice,
        .no_audio = no_audio,
        .audio_device_ready = !no_audio && IsAudioDeviceReady(),
        .sdk_library = sdk_path[0] ? sdk_path : NULL,
        .seed = 1u,
    };
    wake_music_controller_init(&music->controller, &cfg);
}

void wake_music_close(WakeMusic *music)
{
    if (!music || !music->initialized)
        return;
    atomic_store_explicit(&music->adaptive_playing, false, memory_order_release);
    atomic_store_explicit(&music->audio_quit, true, memory_order_release);
    if (music->adaptive_stream_ready) {
        StopAudioStream(music->adaptive_stream);
        if (music->adaptive_callback_attached) {
            SetAudioStreamCallback(music->adaptive_stream, NULL);
            music->adaptive_callback_attached = false;
        }
        UnloadAudioStream(music->adaptive_stream);
        music->adaptive_stream = (AudioStream) { 0 };
        music->adaptive_stream_ready = false;
    }
    if (g_active_wake_music == music)
        g_active_wake_music = NULL;
    stop_xm_stream(music);
    wake_music_controller_destroy(&music->controller);
    if (!music->no_audio)
        wake_music_platform_reset();
    music->initialized = false;
}

void wake_music_set_session_music(
    WakeMusic *music, const BoatPluginMusic *session_music, uint64_t owner_epoch, bool is_undo)
{
    if (!music || !music->initialized)
        return;
    wake_music_controller_set_session_music(
        &music->controller, session_music, owner_epoch, is_undo);
}

void wake_music_set_room_music(WakeMusic *music, const BoatPluginMusic *room_music)
{
    if (!music || !music->initialized)
        return;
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
        .fixed_track = BOAT_MUSIC_OFF,
        .pause_music = true,
        .mute_music = true,
    };
    if (!music || !music->initialized)
        return decision;

    wake_music_controller_set_audio_device_ready(
        &music->controller, !music->no_audio && IsAudioDeviceReady());
    decision = wake_music_controller_update(&music->controller, context, dt_seconds);

    if (music->no_audio || !IsAudioDeviceReady()) {
        pause_adaptive_stream(music);
        pause_xm_stream(music);
        return decision;
    }

    if (decision.mode == BOAT_MUSIC_MODE_ADAPTIVE) {
        pause_xm_stream(music);
        ensure_adaptive_stream(music);
        if (music->adaptive_stream_ready) {
            float vol = decision.mute_music ? 0.0f : 1.0f;
            if (vol != music->adaptive_stream_volume) {
                SetAudioStreamVolume(music->adaptive_stream, vol);
                music->adaptive_stream_volume = vol;
            }
            if (decision.play_music) {
                atomic_store_explicit(&music->adaptive_playing, true, memory_order_release);
                if (music->adaptive_stream_paused) {
                    ResumeAudioStream(music->adaptive_stream);
                    music->adaptive_stream_paused = false;
                }
            } else {
                pause_adaptive_stream(music);
            }
        }
    } else if (decision.mode == BOAT_MUSIC_MODE_FIXED_XM) {
        pause_adaptive_stream(music);
        ensure_xm_stream(music, decision.fixed_track);
        if (music->xm_ready) {
            float vol = decision.mute_music ? 0.0f : music->xm_volume;
            SetMusicVolume(music->xm_stream, vol);
            if (decision.play_music) {
                if (music->xm_paused) {
                    ResumeMusicStream(music->xm_stream);
                    music->xm_paused = false;
                }
            } else {
                pause_xm_stream(music);
            }
            UpdateMusicStream(music->xm_stream);
        }
    } else {
        pause_adaptive_stream(music);
        pause_xm_stream(music);
    }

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
