#ifndef PROTEUS_WAKE_VELOCITY_SOUND_H
#define PROTEUS_WAKE_VELOCITY_SOUND_H

// A session's playback device, with the engine, water and effects sound on it. Music adds its own
// source to the device (wake_velocity_music.h) and is closed first.
#include "audio/boat_audio.h"
#include "platform/sdl_audio.h"

typedef struct {
    ProteusSdlAudio device;
    ProteusSdlAudioSource effects;
    BoatAudio boat; // Rendered on the game's thread only.
    BoatAudioInput input;
    float duck;
} WakeSound;

// What raylib's mixer gave each side of a centred source; keeps the game's level.
#define WAKE_SOUND_MIX_GAIN .6875f

// SOUND must stay at one address until closed. Without a device it stays silent.
void wake_sound_open(WakeSound *sound, BoatEngineVoice voice);
// Actual propulsion and hull motion; inactive gently fades the whole mix.
void wake_sound_update(WakeSound *sound, BoatAudioInput input, bool active);
// Lower engine and music under speech, then ease back to the normal mix.
void wake_sound_duck(WakeSound *sound, ProteusSdlAudioSource *music, bool speaking, float dt);
void wake_sound_close(WakeSound *sound);

#endif
