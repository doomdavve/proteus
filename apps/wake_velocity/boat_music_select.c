#include "wake_velocity/boat_music_select.h"

BoatMusicSelectDecision boat_music_select_resolve(const BoatMusicSelectInput *input)
{
    BoatMusicSelectDecision out = {
        .mode = BOAT_MUSIC_MODE_NONE,
        .pause_music = true,
        .mute_music = true,
    };
    if (!input || input->no_audio)
        return out;

    out.allow_sfx = true;
    if (input->user_choice == BOAT_MUSIC_OFF || !input->backend_available)
        return out;
    if (input->adaptive_state == BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED && input->has_active_cue)
        out.retain_active_cue = true;
    else if (input->adaptive_state != BOAT_MUSIC_ADAPTIVE_READY)
        return out;

    out.mode = BOAT_MUSIC_MODE_ADAPTIVE;
    out.mute_music = !input->focused;
    out.pause_music = !input->audio_device_ready || input->paused || !input->focused;
    out.play_music = input->audio_device_ready && !input->paused && input->focused;
    return out;
}
