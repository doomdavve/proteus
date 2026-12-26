#include "audio/boat_radio_audio.h"

#ifdef PROTEUS_HAS_FLITE

#include "audio/boat_radio_dsp.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

_Static_assert((int)RADIO_RATE == (int)PROTEUS_SDL_AUDIO_RATE, "Radio assumes 48 kHz");

struct BoatRadioAudio {
    ProteusSdlAudioSource source;
    BoatRadioClip clip;
    SDL_AtomicInt cursor;
    bool paused;

    // One replaceable request. The worker never holds the mutex during synthesis.
    SDL_Thread *worker;
    SDL_Mutex *lock;
    SDL_Condition *wake;
    bool quit, pending, helm;
    unsigned generation;
    char text[256];
    BoatRadioClip result;
};

static int SDLCALL synthesize(void *context)
{
    BoatRadioAudio *a = context;
    SDL_LockMutex(a->lock);
    while (!a->quit) {
        if (!a->text[0]) {
            SDL_WaitCondition(a->wake, a->lock);
            continue;
        }
        char text[sizeof a->text];
        SDL_strlcpy(text, a->text, sizeof text);
        a->text[0] = 0;
        unsigned request = a->generation;
        bool helm = a->helm;
        SDL_UnlockMutex(a->lock);
        BoatRadioClip result = boat_radio_synthesize(text, helm);
        SDL_LockMutex(a->lock);
        if (request == a->generation) {
            a->result = result;
            a->pending = false;
        } else {
            free(result.samples);
        }
    }
    SDL_UnlockMutex(a->lock);
    return 0;
}

// The clip is immutable while bound. SDL unbind waits for this callback to finish.
static void render(void *context, float *samples, unsigned frames)
{
    BoatRadioAudio *a = context;
    int pos = SDL_GetAtomicInt(&a->cursor);
    unsigned count = SDL_min(frames, (unsigned)(a->clip.frames - pos));
    memcpy(samples, a->clip.samples + pos, count * sizeof(float));
    memset(samples + count, 0, (frames - count) * sizeof(float));
    SDL_SetAtomicInt(&a->cursor, pos + (int)count);
}

BoatRadioAudio *boat_radio_audio_open(ProteusSdlAudio *device)
{
    if (!device || !device->device)
        return NULL;
    BoatRadioAudio *a = calloc(1, sizeof *a);
    if (!a)
        return NULL;
    a->lock = SDL_CreateMutex();
    a->wake = SDL_CreateCondition();
    if (a->lock && a->wake && proteus_sdl_audio_add(device, &a->source, 1, true, render, a)) {
        proteus_sdl_audio_set_gain(&a->source, .72f);
        a->worker = SDL_CreateThread(synthesize, "Radio", a);
    }
    if (!a->worker) {
        boat_radio_audio_close(a);
        return NULL;
    }
    return a;
}

void boat_radio_audio_stop(BoatRadioAudio *a)
{
    if (!a)
        return;
    proteus_sdl_audio_set_playing(&a->source, false);
    SDL_ClearAudioStream(a->source.stream);
    free(a->clip.samples);
    a->clip = (BoatRadioClip) { 0 };
    SDL_SetAtomicInt(&a->cursor, 0);
    SDL_LockMutex(a->lock);
    a->generation++;
    a->text[0] = 0;
    a->pending = false;
    free(a->result.samples);
    a->result = (BoatRadioClip) { 0 };
    SDL_UnlockMutex(a->lock);
}

void boat_radio_audio_close(BoatRadioAudio *a)
{
    if (!a)
        return;
    if (a->worker) {
        boat_radio_audio_stop(a);
        SDL_LockMutex(a->lock);
        a->quit = true;
        SDL_SignalCondition(a->wake);
        SDL_UnlockMutex(a->lock);
        SDL_WaitThread(a->worker, NULL);
    }
    proteus_sdl_audio_remove(&a->source);
    SDL_DestroyCondition(a->wake);
    SDL_DestroyMutex(a->lock);
    free(a);
}

void boat_radio_audio_play(BoatRadioAudio *a, const char *text, bool helm)
{
    boat_radio_audio_stop(a);
    if (!a || !text || !text[0] || strlen(text) >= sizeof a->text)
        return;
    SDL_LockMutex(a->lock);
    SDL_strlcpy(a->text, text, sizeof a->text);
    a->helm = helm;
    a->pending = true;
    SDL_SignalCondition(a->wake);
    SDL_UnlockMutex(a->lock);
}

void boat_radio_audio_pause(BoatRadioAudio *a, bool paused)
{
    if (!a)
        return;
    a->paused = paused;
    if (a->clip.samples)
        proteus_sdl_audio_set_playing(&a->source, !paused);
}

float boat_radio_audio_update(BoatRadioAudio *a, float *level)
{
    *level = 0;
    if (!a)
        return 0;
    if (!a->clip.samples) {
        SDL_LockMutex(a->lock);
        bool pending = a->pending;
        if (a->result.samples) {
            a->clip = a->result;
            a->result = (BoatRadioClip) { 0 };
        }
        SDL_UnlockMutex(a->lock);
        if (!a->clip.samples)
            return pending ? -1.f : 0.f;
        boat_radio_audio_pause(a, a->paused);
    }
    int pos = SDL_GetAtomicInt(&a->cursor);
    if (pos >= a->clip.frames || (!a->paused && !a->source.playing)) {
        boat_radio_audio_stop(a);
        return 0;
    }
    *level = a->clip.levels[pos / RADIO_LEVEL_FRAMES];
    return (float)(a->clip.frames - pos) / RADIO_RATE;
}

#else

BoatRadioAudio *boat_radio_audio_open(ProteusSdlAudio *device)
{
    (void)device;
    return NULL;
}
void boat_radio_audio_close(BoatRadioAudio *a) { (void)a; }
void boat_radio_audio_play(BoatRadioAudio *a, const char *text, bool helm)
{
    (void)a;
    (void)text;
    (void)helm;
}
void boat_radio_audio_pause(BoatRadioAudio *a, bool paused)
{
    (void)a;
    (void)paused;
}
void boat_radio_audio_stop(BoatRadioAudio *a) { (void)a; }
float boat_radio_audio_update(BoatRadioAudio *a, float *level)
{
    (void)a;
    *level = 0;
    return 0;
}

#endif
