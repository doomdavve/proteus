#include "platform/sdl_audio.h"

#include <SDL3/SDL.h>
#include <stdio.h>

enum { MAX_CHANNELS = 2 };

// Frames per device period. Core Audio gets six short buffers (32 ms) instead of SDL's default
// three of 21 ms.
#if defined(__APPLE__)
#define DEVICE_FRAMES "256"
#else
#define DEVICE_FRAMES "512"
#endif

bool proteus_sdl_audio_open(ProteusSdlAudio *audio)
{
    *audio = (ProteusSdlAudio) { 0 };
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, DEVICE_FRAMES);
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "No sound: %s\n", SDL_GetError());
        return false;
    }
    SDL_AudioSpec spec = { SDL_AUDIO_F32, MAX_CHANNELS, PROTEUS_SDL_AUDIO_RATE };
    audio->device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!audio->device) {
        fprintf(stderr, "No sound: %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    audio->driver = SDL_GetCurrentAudioDriver();
    audio->queue = PROTEUS_SDL_AUDIO_QUEUE;
    int take = 0;
    if (SDL_GetAudioDeviceFormat(audio->device, &spec, &take) && spec.freq > 0) {
        take = (int)((int64_t)take * PROTEUS_SDL_AUDIO_RATE / spec.freq);
        if (take + PROTEUS_SDL_AUDIO_SPARE > audio->queue)
            audio->queue = take + PROTEUS_SDL_AUDIO_SPARE;
    }
    return true;
}

void proteus_sdl_audio_close(ProteusSdlAudio *audio)
{
    if (audio->device) {
        SDL_CloseAudioDevice(audio->device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO); // Counted per subsystem: video stays up.
    }
    *audio = (ProteusSdlAudio) { 0 };
}

static bool render_block(ProteusSdlAudioSource *source, unsigned frames)
{
    float samples[PROTEUS_SDL_AUDIO_BLOCK * MAX_CHANNELS];
    source->render(source->context, samples, frames);
    return SDL_PutAudioStreamData(
        source->stream, samples, (int)(frames * source->channels * sizeof(float)));
}

// SDL holds the device's and the stream's lock during this call. Unbinding or destroying the
// stream takes both, so it waits for a running call and no other follows.
static void SDLCALL pull(void *context, SDL_AudioStream *stream, int additional, int total)
{
    (void)stream;
    (void)total;
    ProteusSdlAudioSource *source = context;
    int frame_size = (int)(source->channels * sizeof(float));
    for (int left = (additional + frame_size - 1) / frame_size; left > 0;
        left -= PROTEUS_SDL_AUDIO_BLOCK)
        if (!render_block(source,
                (unsigned)(left < PROTEUS_SDL_AUDIO_BLOCK ? left : PROTEUS_SDL_AUDIO_BLOCK)))
            return;
}

bool proteus_sdl_audio_add(const ProteusSdlAudio *audio, ProteusSdlAudioSource *source,
    unsigned channels, bool pulled, ProteusSdlAudioRender render, void *context)
{
    *source = (ProteusSdlAudioSource) { 0 };
    if (!audio->device || !render || !channels || channels > MAX_CHANNELS)
        return false;
    SDL_AudioSpec spec = { SDL_AUDIO_F32, (int)channels, PROTEUS_SDL_AUDIO_RATE };
    SDL_AudioStream *stream = SDL_CreateAudioStream(&spec, &spec); // Binding sets the output.
    if (!stream) {
        fprintf(stderr, "Audio stream could not be created: %s\n", SDL_GetError());
        return false;
    }
    *source = (ProteusSdlAudioSource) { .stream = stream,
        .device = audio->device,
        .render = render,
        .context = context,
        .channels = channels,
        .queue = audio->queue,
        .pulled = pulled };
    if (pulled)
        SDL_SetAudioStreamGetCallback(stream, pull, source);
    return true;
}

void proteus_sdl_audio_remove(ProteusSdlAudioSource *source)
{
    SDL_DestroyAudioStream(source->stream); // Unbinds it first; NULL is fine.
    *source = (ProteusSdlAudioSource) { 0 };
}

void proteus_sdl_audio_set_playing(ProteusSdlAudioSource *source, bool playing)
{
    if (!source->stream || source->playing == playing)
        return;
    if (!playing)
        SDL_UnbindAudioStream(source->stream);
    else if (!SDL_BindAudioStream(source->device, source->stream))
        return;
    source->playing = playing;
}

void proteus_sdl_audio_set_gain(ProteusSdlAudioSource *source, float gain)
{
    if (source->stream)
        SDL_SetAudioStreamGain(source->stream, gain);
}

void proteus_sdl_audio_feed(ProteusSdlAudioSource *source)
{
    if (!source->stream || source->pulled)
        return;
    int frame_size = (int)(source->channels * sizeof(float));
    int target = source->queue;
    if (!source->fed && target < PROTEUS_SDL_AUDIO_FIRST_QUEUE)
        target = PROTEUS_SDL_AUDIO_FIRST_QUEUE;
    source->fed = true;
    // The device only takes away meanwhile, so counting up from one reading ends the loop.
    int queued = SDL_GetAudioStreamQueued(source->stream);
    if (queued < 0)
        return;
    for (int frames = queued / frame_size; frames + PROTEUS_SDL_AUDIO_BLOCK <= target;
        frames += PROTEUS_SDL_AUDIO_BLOCK)
        if (!render_block(source, PROTEUS_SDL_AUDIO_BLOCK))
            return;
}
