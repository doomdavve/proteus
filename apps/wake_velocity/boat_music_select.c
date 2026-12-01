#include "wake_velocity/boat_music_select.h"

BoatMusicSelectDecision boat_music_select_resolve(const BoatMusicSelectInput *input)
{
    BoatMusicSelectDecision out = {
        .mode = BOAT_MUSIC_MODE_NONE,
        .fixed_track = BOAT_MUSIC_OFF,
        .pause_music = true,
        .mute_music = true,
    };
    if (!input || input->no_audio)
        return out;

    out.allow_sfx = true;
    unsigned choice
        = input->user_choice < BOAT_MUSIC_COUNT ? input->user_choice : BOAT_MUSIC_LITTLE_BOAT;

    if (choice == BOAT_MUSIC_OFF)
        return out;

    if (choice == BOAT_MUSIC_LITTLE_BOAT || choice == BOAT_MUSIC_ACID_WAKE) {
        out.mode = BOAT_MUSIC_MODE_FIXED_XM;
        out.fixed_track = choice;
    } else {
        // BOAT_MUSIC_AUTO: adaptive cue when ready or retaining active cue across failed reload;
        // otherwise fall back to the default fixed XM track (A little boat).
        if (input->backend_available && input->adaptive_state == BOAT_MUSIC_ADAPTIVE_READY) {
            out.mode = BOAT_MUSIC_MODE_ADAPTIVE;
        } else if (input->backend_available
            && input->adaptive_state == BOAT_MUSIC_ADAPTIVE_RELOAD_FAILED
            && input->has_active_cue) {
            out.mode = BOAT_MUSIC_MODE_ADAPTIVE;
            out.retain_active_cue = true;
        } else {
            out.mode = BOAT_MUSIC_MODE_FIXED_XM;
            out.fixed_track = BOAT_MUSIC_LITTLE_BOAT;
            out.fallback_to_fixed = true;
        }
    }

    out.mute_music = !input->focused;
    out.pause_music = !input->audio_device_ready || input->paused || !input->focused;
    out.play_music = input->audio_device_ready && !input->paused && input->focused;
    return out;
}
