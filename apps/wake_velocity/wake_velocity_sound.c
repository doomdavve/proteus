#include "wake_velocity/wake_velocity_sound.h"

static void render_boat(void *context, float *samples, unsigned frames)
{
    WakeSound *sound = context;
    boat_audio_render(&sound->boat, sound->input, samples, frames);
}

void wake_sound_open(WakeSound *sound, BoatEngineVoice voice)
{
    *sound = (WakeSound) { 0 };
    boat_audio_reset(&sound->boat, voice);
    // Queued, not pulled: the synthesis then shares no state with SDL's audio thread.
    if (proteus_sdl_audio_open(&sound->device)
        && proteus_sdl_audio_add(&sound->device, &sound->effects, 1, false, render_boat, sound)) {
        proteus_sdl_audio_set_gain(&sound->effects, WAKE_SOUND_MIX_GAIN);
        proteus_sdl_audio_set_playing(&sound->effects, true);
    }
}

void wake_sound_update(WakeSound *sound, BoatAudioInput input, bool active)
{
    sound->input = input;
    boat_audio_set_active(&sound->boat, active);
    proteus_sdl_audio_feed(&sound->effects);
}

void wake_sound_duck(WakeSound *sound, ProteusSdlAudioSource *music, bool speaking, float dt)
{
    if (!speaking && sound->duck == 0)
        return;
    float duck = sound->duck + (speaking ? dt / .05f : -dt / .25f);
    sound->duck = duck < 0 ? 0 : duck > 1 ? 1 : duck;
    proteus_sdl_audio_set_gain(&sound->effects, WAKE_SOUND_MIX_GAIN * (1 - .37f * sound->duck));
    proteus_sdl_audio_set_gain(music, WAKE_SOUND_MIX_GAIN * (1 - .5f * sound->duck));
}

void wake_sound_close(WakeSound *sound)
{
    proteus_sdl_audio_remove(&sound->effects);
    proteus_sdl_audio_close(&sound->device);
}
