#ifndef PROTEUS_SDL_AUDIO_H
#define PROTEUS_SDL_AUDIO_H

// One SDL3 playback device and the sources it mixes: 48 kHz float, mono or stereo. SDL converts to
// the device's format and follows the system's default device. Keeps <SDL3/SDL.h> out of callers.
//
// A queued source is rendered on the caller's thread by proteus_sdl_audio_feed, so its state needs
// no locking. A pulled source is rendered on SDL's audio thread while it plays; once
// proteus_sdl_audio_set_playing(source, false) or proteus_sdl_audio_remove has returned, its render
// function is not running and will not run.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SDL_AudioStream SDL_AudioStream;

enum {
    PROTEUS_SDL_AUDIO_RATE = 48000,
    PROTEUS_SDL_AUDIO_BLOCK = 512, // The most frames one render call is asked for.
    // A feed fills the queue to between 43 and 53 ms: enough for a slow frame, short enough for the
    // engine to follow the throttle. The first fill is larger, as the first frame is the slowest.
    PROTEUS_SDL_AUDIO_QUEUE = 2560,
    PROTEUS_SDL_AUDIO_FIRST_QUEUE = 4096,
    // A device that takes much at a time (a browser's) gets a queue of one take and this.
    PROTEUS_SDL_AUDIO_SPARE = 2048,
};

// Writes FRAMES interleaved frames.
typedef void (*ProteusSdlAudioRender)(void *context, float *samples, unsigned frames);

typedef struct {
    uint32_t device; // 0: closed, or no device; sources can't be added then.
    int queue; // What a feed fills a queued source to, in frames.
    const char *driver; // SDL's name for the audio system in use.
} ProteusSdlAudio;

// Must stay at one address from add to remove.
typedef struct {
    SDL_AudioStream *stream;
    uint32_t device;
    ProteusSdlAudioRender render;
    void *context;
    unsigned channels;
    int queue;
    bool pulled, playing, fed;
} ProteusSdlAudioSource;

// False, with one warning on stderr, when there is no usable device. Close and remove accept
// zeroed state.
bool proteus_sdl_audio_open(ProteusSdlAudio *audio);
void proteus_sdl_audio_close(ProteusSdlAudio *audio); // Remove the sources first.

// A new source is silent until set_playing.
bool proteus_sdl_audio_add(const ProteusSdlAudio *audio, ProteusSdlAudioSource *source,
    unsigned channels, bool pulled, ProteusSdlAudioRender render, void *context);
void proteus_sdl_audio_remove(ProteusSdlAudioSource *source);
void proteus_sdl_audio_set_playing(ProteusSdlAudioSource *source, bool playing);
void proteus_sdl_audio_set_gain(ProteusSdlAudioSource *source, float gain);
// Render and queue what a queued source is short of.
void proteus_sdl_audio_feed(ProteusSdlAudioSource *source);

#endif
