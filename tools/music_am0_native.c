// Opt-in AM0 integration probe, not the game's music engine. See docs/MUSIC_AM0.md.
#define _POSIX_C_SOURCE 200809L
#include "audio/boat_audio.h"
#include "raylib.h"

#include <dlfcn.h>
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SUNVOX_MAIN
#include <sunvox.h>

enum { RATE = 48000, FRAMES = RATE * 2, BLOCK = 512 };
typedef struct {
    uint64_t count;
    double square;
    float peak;
    bool nonfinite;
} SourceStats;
static BoatAudio boat;
static float capture[FRAMES * 2];
static atomic_uint captured;
static atomic_bool invalid;
static uint64_t music_frame;
static uint32_t ticks_per_second;
static int instrument, filter;
static SourceStats music_stats, effects_stats, dark_stats, bright_stats, tail_stats, silent_stats;

static void accumulate(SourceStats *stats, const float *samples, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        stats->nonfinite |= !isfinite(samples[i]);
        stats->peak = fmaxf(stats->peak, fabsf(samples[i]));
        stats->square += (double)samples[i] * samples[i];
    }
    stats->count += count;
}

static double rms(const SourceStats *stats)
{
    return stats->count ? sqrt(stats->square / stats->count) : 0;
}

static bool source_statistics(const char *name, const SourceStats *stats)
{
    printf("%s: samples=%llu peak=%.6f rms=%.6f finite=%d\n", name,
        (unsigned long long)stats->count, stats->peak, rms(stats), !stats->nonfinite);
    return stats->count && !stats->nonfinite && stats->peak > .0001f && stats->peak < 1;
}

static void music_samples(void *buffer, unsigned frames)
{
    float *samples = buffer;
    while (frames) {
        // Only the render owner touches the SDK while audio is running (ONE_THREAD).
        uint32_t ticks = (uint32_t)(music_frame * ticks_per_second / RATE);
        if (sv_set_event_t(0, 1, (int)ticks) != 0)
            atomic_store(&invalid, true);
        if (music_frame == RATE / 2 && sv_set_module_ctl_value(0, filter, 1, 8000, 0) != 0)
            atomic_store(&invalid, true);
        if (music_frame == RATE
            && sv_send_event(0, 0, NOTECMD_NOTE_OFF, 0, instrument + 1, 0, 0) != 0)
            atomic_store(&invalid, true);
        unsigned count = frames;
        const uint64_t boundaries[] = { RATE / 2, RATE, RATE * 3 / 2 };
        for (unsigned i = 0; i < sizeof(boundaries) / sizeof(boundaries[0]); ++i)
            if (music_frame < boundaries[i] && count > boundaries[i] - music_frame)
                count = (unsigned)(boundaries[i] - music_frame);
        if (sv_audio_callback(samples, (int)count, 0, ticks) < 0)
            atomic_store(&invalid, true);
        accumulate(&music_stats, samples, count * 2);
        SourceStats *phase = music_frame < RATE / 2 ? &dark_stats
            : music_frame < RATE                    ? &bright_stats
            : music_frame < RATE * 3 / 2            ? &tail_stats
                                                    : &silent_stats;
        accumulate(phase, samples, count * 2);
        music_frame += count;
        samples += count * 2;
        frames -= count;
    }
}

static void boat_samples(void *buffer, unsigned frames)
{
    boat_audio_render(
        &boat, (BoatAudioInput) { .thrust = .6f, .speed = 8, .planing = .5f }, buffer, frames);
    accumulate(&effects_stats, buffer, frames);
}

static void mixed_samples(void *buffer, unsigned frames)
{
    unsigned offset = atomic_load_explicit(&captured, memory_order_relaxed);
    if (offset >= FRAMES)
        return;
    unsigned count = frames < FRAMES - offset ? frames : FRAMES - offset;
    memcpy(capture + offset * 2, buffer, (size_t)count * 2 * sizeof(float));
    atomic_store_explicit(&captured, offset + count, memory_order_release);
}

static bool statistics(const char *name, const float *samples, size_t count)
{
    double square = 0;
    float peak = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!isfinite(samples[i]))
            return false;
        peak = fmaxf(peak, fabsf(samples[i]));
        square += (double)samples[i] * samples[i];
    }
    printf("%s: samples=%zu peak=%.6f rms=%.6f\n", name, count, peak, sqrt(square / count));
    return peak > .0001f && peak < 1;
}

static double wall_time(void)
{
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4 || (argc == 4 && strcmp(argv[3], "--device"))) {
        fprintf(stderr, "usage: %s /absolute/path/sunvox.dylib output.wav [--device]\n", argv[0]);
        return 2;
    }
    if (argv[1][0] != '/' || sv_load_dll2(argv[1]) != 0)
        return 1;
    int version = sv_init(NULL, RATE, 2,
        SV_INIT_FLAG_OFFLINE | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD
            | SV_INIT_FLAG_NO_DEBUG_OUTPUT);
    if (version < 0) {
        sv_unload_dll();
        return 1;
    }
    printf("SunVox version=%06x rate=%d\n", version, sv_get_sample_rate());
    bool ok = sv_get_sample_rate() == RATE;
    bool opened = sv_open_slot(0) == 0;
    ok = ok && opened;
    if (opened) {
        sv_lock_slot(0);
        instrument = sv_new_module(0, "Generator", "AM0 voice", 0, 0, 0);
        filter = sv_new_module(0, "Filter", "AM0 brightness", 0, 0, 0);
        ok = ok && instrument >= 0 && filter >= 0;
        if (ok)
            ok = sv_connect_module(0, instrument, filter) == 0
                && sv_connect_module(0, filter, 0) == 0;
        sv_unlock_slot(0);
        ticks_per_second = sv_get_ticks_per_second();
        ok = ok && ticks_per_second > 0;
        ok = ok && sv_set_event_t(0, 1, 0) == 0;
        ok = ok && sv_set_module_ctl_value(0, instrument, 1, 1, 0) == 0; // Saw.
        ok = ok && sv_set_module_ctl_value(0, instrument, 3, 4, 0) == 0; // 15.625 ms.
        ok = ok && sv_set_module_ctl_value(0, instrument, 4, 64, 0) == 0; // 250 ms.
        ok = ok && sv_set_module_ctl_value(0, instrument, 5, 4, 0) == 0; // Four voices.
        ok = ok && sv_set_module_ctl_value(0, filter, 1, 400, 0) == 0;
        // Schema MIDI 60 (middle C) maps to SunVox NN 49: NN 1 is C0.
        ok = ok && sv_send_event(0, 0, 60 - 11, 80, instrument + 1, 0, 0) == 0;
    }
    boat_audio_reset(&boat, BOAT_ENGINE_DEFAULT);
    if (ok && argc == 4) {
        InitAudioDevice();
        ok = IsAudioDeviceReady();
        if (ok) {
            float silence[2] = { 0 };
            Sound rate_probe = LoadSoundFromWave((Wave) { .frameCount = 2,
                .sampleRate = RATE,
                .sampleSize = 32,
                .channels = 1,
                .data = silence });
            ok = IsSoundValid(rate_probe) && rate_probe.stream.sampleRate == RATE;
            if (!ok)
                fprintf(stderr, "AM0 capture requires 48000 Hz device output (got %u)\n",
                    rate_probe.stream.sampleRate);
            if (IsSoundValid(rate_probe))
                UnloadSound(rate_probe);
        }
        AudioStream music = { 0 }, effects = { 0 };
        if (ok) {
            music = LoadAudioStream(RATE, 32, 2);
            effects = LoadAudioStream(RATE, 32, 1);
            ok = IsAudioStreamValid(music) && IsAudioStreamValid(effects);
        }
        if (ok) {
            SetAudioStreamCallback(music, music_samples);
            SetAudioStreamCallback(effects, boat_samples);
            SetAudioStreamVolume(music, .35f);
            AttachAudioMixedProcessor(mixed_samples);
            PlayAudioStream(music);
            PlayAudioStream(effects);
            double deadline = wall_time() + 10;
            while (atomic_load_explicit(&captured, memory_order_acquire) < FRAMES
                && wall_time() < deadline)
                nanosleep(&(struct timespec) { .tv_nsec = 1000000 }, NULL);
            // Manual device probe only; never registered as a CTest.
            DetachAudioMixedProcessor(mixed_samples);
            ok = atomic_load(&captured) == FRAMES && !atomic_load(&invalid);
        }
        if (IsAudioStreamValid(music))
            UnloadAudioStream(music);
        if (IsAudioStreamValid(effects))
            UnloadAudioStream(effects);
        if (IsAudioDeviceReady())
            CloseAudioDevice();
        if (ok)
            ok = statistics("raylib device mix", capture, FRAMES * 2);
    } else if (ok) {
        float music[BLOCK * 2], effects[BLOCK];
        for (unsigned offset = 0; offset < FRAMES; offset += BLOCK) {
            unsigned count = FRAMES - offset < BLOCK ? FRAMES - offset : BLOCK;
            music_samples(music, count);
            boat_samples(effects, count);
            for (unsigned i = 0; i < count; ++i) {
                for (unsigned channel = 0; channel < 2; ++channel)
                    capture[(offset + i) * 2 + channel]
                        = .35f * music[i * 2 + channel] + effects[i];
            }
        }
        ok = !atomic_load(&invalid)
            && statistics("offline sum (not device proof)", capture, FRAMES * 2);
    }
    if (ok) {
        bool sources_ok = source_statistics("SunVox source", &music_stats);
        sources_ok = source_statistics("engine/water source", &effects_stats) && sources_ok;
        printf("musical phases: dark_rms=%.6f bright_rms=%.6f release_rms=%.6f "
               "late_peak=%.9f\n",
            rms(&dark_stats), rms(&bright_stats), rms(&tail_stats), silent_stats.peak);
        ok = sources_ok && !atomic_load(&invalid) && rms(&bright_stats) > rms(&dark_stats)
            && tail_stats.peak > .0001f && !silent_stats.nonfinite && silent_stats.count
            && silent_stats.peak < .00001f;
    }
    if (ok) {
        Wave wave = { .frameCount = FRAMES,
            .sampleRate = RATE,
            .sampleSize = 32,
            .channels = 2,
            .data = capture };
        ok = ExportWave(wave, argv[2]);
    }
    if (opened)
        sv_close_slot(0);
    sv_deinit();
    sv_unload_dll();
    return ok ? 0 : 1;
}
