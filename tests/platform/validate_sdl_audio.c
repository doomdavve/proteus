/* The playback device module on SDL's dummy driver. Unplayed sources are read directly, so nothing
 * here depends on how fast a device thread runs. */
#include "platform/sdl_audio.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

// Each source plays a ramp, so a lost, repeated or reordered frame shows.
typedef struct {
    unsigned channels, next, largest;
    SDL_Semaphore *rendered;
} Ramp;

static void render_ramp(void *context, float *samples, unsigned frames)
{
    Ramp *ramp = context;
    if (frames > ramp->largest)
        ramp->largest = frames;
    for (unsigned i = 0; i < frames; ++i, ++ramp->next)
        for (unsigned c = 0; c < ramp->channels; ++c)
            *samples++ = (c ? -1.0f : 1.0f) * (float)ramp->next / 65536.0f;
    if (ramp->rendered)
        SDL_SignalSemaphore(ramp->rendered);
}

static bool read_ramp(SDL_AudioStream *stream, unsigned channels, unsigned first, unsigned frames)
{
    static float samples[8192];
    int bytes = (int)(frames * channels * sizeof(float));
    if (SDL_GetAudioStreamData(stream, samples, bytes) != bytes)
        return false;
    for (unsigned i = 0; i < frames; ++i)
        for (unsigned c = 0; c < channels; ++c)
            if (samples[i * channels + c] != (c ? -1.0f : 1.0f) * (float)(first + i) / 65536.0f)
                return false;
    return true;
}

static int queued_frames(const ProteusSdlAudioSource *source)
{
    return SDL_GetAudioStreamQueued(source->stream) / (int)(source->channels * sizeof(float));
}

static int test_queued(const ProteusSdlAudio *audio)
{
    Ramp ramp = { .channels = 1 };
    ProteusSdlAudioSource source;
    CHECK(proteus_sdl_audio_add(audio, &source, 1, false, render_ramp, &ramp));
    proteus_sdl_audio_feed(&source);
    CHECK(queued_frames(&source) == PROTEUS_SDL_AUDIO_FIRST_QUEUE);
    CHECK(ramp.largest == PROTEUS_SDL_AUDIO_BLOCK);
    proteus_sdl_audio_feed(&source); // Full: renders nothing.
    CHECK(ramp.next == PROTEUS_SDL_AUDIO_FIRST_QUEUE);

    // Frame by frame at 60 Hz the queue settles at its smaller steady size, without a gap.
    unsigned heard = 0;
    for (int frame = 0; frame < 100; ++frame, heard += 800) {
        CHECK(read_ramp(source.stream, 1, heard, 800));
        proteus_sdl_audio_feed(&source);
        CHECK(queued_frames(&source) > PROTEUS_SDL_AUDIO_QUEUE - PROTEUS_SDL_AUDIO_BLOCK);
    }
    CHECK(queued_frames(&source) <= PROTEUS_SDL_AUDIO_QUEUE);

    // A stall drains it; the next feed fills it again.
    unsigned rest = (unsigned)queued_frames(&source);
    CHECK(read_ramp(source.stream, 1, heard, rest) && queued_frames(&source) == 0);
    proteus_sdl_audio_feed(&source);
    CHECK(queued_frames(&source) == PROTEUS_SDL_AUDIO_QUEUE);
    proteus_sdl_audio_remove(&source);
    CHECK(!source.stream);
    return 0;
}

static int test_pulled(const ProteusSdlAudio *audio)
{
    Ramp ramp = { .channels = 2 };
    ProteusSdlAudioSource source;
    CHECK(proteus_sdl_audio_add(audio, &source, 2, true, render_ramp, &ramp));
    proteus_sdl_audio_feed(&source); // Only the reader makes a pulled source render.
    CHECK(ramp.next == 0);
    CHECK(read_ramp(source.stream, 2, 0, 256) && read_ramp(source.stream, 2, 256, 1300));
    CHECK(ramp.next == 1556 && ramp.largest <= PROTEUS_SDL_AUDIO_BLOCK);
    proteus_sdl_audio_set_gain(&source, .5f);
    float samples[2];
    CHECK(SDL_GetAudioStreamData(source.stream, samples, sizeof(samples)) == sizeof(samples));
    CHECK(samples[0] == .5f * 1556 / 65536.0f && samples[1] == -samples[0]);
    proteus_sdl_audio_remove(&source);
    return 0;
}

// The device thread renders into memory that goes away right after a pause or a removal: the
// sanitizers see a call that comes too late.
static int test_playing(const ProteusSdlAudio *audio)
{
    for (int round = 0; round < 4; ++round) {
        Ramp *ramp = calloc(1, sizeof(*ramp));
        CHECK(ramp);
        ramp->channels = 2;
        ramp->rendered = SDL_CreateSemaphore(0);
        ProteusSdlAudioSource source;
        CHECK(proteus_sdl_audio_add(audio, &source, 2, true, render_ramp, ramp));
        CHECK(SDL_GetSemaphoreValue(ramp->rendered) == 0);
        proteus_sdl_audio_set_playing(&source, true);
        proteus_sdl_audio_set_playing(&source, true);
        CHECK(SDL_WaitSemaphoreTimeout(ramp->rendered, 10000)); // Failure deadline.
        proteus_sdl_audio_set_playing(&source, false);
        ramp->next = 7; // Not shared with the device thread while paused.
        while (SDL_TryWaitSemaphore(ramp->rendered)) { }
        proteus_sdl_audio_set_playing(&source, true);
        CHECK(SDL_WaitSemaphoreTimeout(ramp->rendered, 10000)); // Failure deadline.
        if (round % 2)
            proteus_sdl_audio_set_playing(&source, false);
        proteus_sdl_audio_remove(&source); // While playing, on even rounds.
        SDL_DestroySemaphore(ramp->rendered);
        free(ramp);
    }
    return 0;
}

static int test_no_device(void)
{
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "none-such");
    ProteusSdlAudio audio;
    CHECK(!proteus_sdl_audio_open(&audio) && !audio.device);
    CHECK(!SDL_WasInit(SDL_INIT_AUDIO));
    // Everything on a missing device is a silent no-op.
    Ramp ramp = { .channels = 1 };
    ProteusSdlAudioSource source;
    CHECK(!proteus_sdl_audio_add(&audio, &source, 1, false, render_ramp, &ramp));
    proteus_sdl_audio_set_gain(&source, 1);
    proteus_sdl_audio_set_playing(&source, true);
    proteus_sdl_audio_feed(&source);
    proteus_sdl_audio_remove(&source);
    proteus_sdl_audio_close(&audio);
    CHECK(ramp.next == 0);
    return 0;
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    if (test_no_device())
        return 1;
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    for (int session = 0; session < 2; ++session) {
        ProteusSdlAudio audio;
        CHECK(proteus_sdl_audio_open(&audio));
        CHECK(audio.device && !SDL_strcmp(audio.driver, "dummy"));
        if (test_queued(&audio) || test_pulled(&audio) || test_playing(&audio))
            return 1;
        proteus_sdl_audio_close(&audio);
        CHECK(!audio.device && !SDL_WasInit(SDL_INIT_AUDIO) && SDL_WasInit(SDL_INIT_VIDEO));
    }
    SDL_Quit();
    puts("sdl_audio=ok");
    return 0;
}
