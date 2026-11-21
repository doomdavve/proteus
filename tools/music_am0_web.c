// AM0 browser spike: public raylib audio output with separately compiled SunVox Wasm.
#include "raylib.h"
#include <emscripten.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { RATE = 48000 };
static unsigned output_rate;
static float music_peak, mixed_peak;
static unsigned mixed_frames, music_frames;
static double music_sin, music_cos, mixed_sin, mixed_cos;
static double music_energy, mixed_energy;
static Sound effect;
static AudioStream music;

EM_JS(int, sunvox_ready, (void), { return window.musicAM0Ready ? 1 : 0; });
EM_JS(void, sunvox_render, (float *output, unsigned frames), {
    // Separate modules own separate Wasm memories. Copy PCM through the public render API.
    var samples = window.musicAM0Render(frames);
    HEAPF32.set(samples, output >> 2);
});
EM_JS(void, report,
    (double source_peak, double source_energy, double peak, double energy, unsigned frames,
        double source_tone, double effect_tone, unsigned device_rate),
    {
        window.musicAM0Result = {
            musicPeak : source_peak,
            music997Amplitude : source_tone,
            mixed997Amplitude : effect_tone,
            musicEnergy : source_energy,
            mixedPeak : peak,
            mixedEnergy : energy,
            frames : frames,
            deviceSampleRate : device_rate,
            sourceSampleRate : 48000,
            contexts : window.musicAM0Contexts.length,
            contextStates : window.musicAM0Contexts.map(function(c) { return c.state; })
        };
    });
EM_JS(void, cleanup, (void), { window.musicAM0Cleanup(); });
EM_JS(void, fail, (const char *message), {
    window.musicAM0Error = UTF8ToString(message);
    throw Error(window.musicAM0Error);
});
static void render(void *buffer, unsigned frames)
{
    sunvox_render(buffer, frames);
    float *samples = buffer;
    for (unsigned i = 0; i < frames * 2; ++i) {
        if (fabsf(samples[i]) > music_peak)
            music_peak = fabsf(samples[i]);
        music_energy += samples[i] * samples[i];
    }
    for (unsigned i = 0; i < frames; ++i) {
        double phase = 2.0 * PI * 997 * (music_frames + i) / RATE;
        music_sin += samples[i * 2] * sin(phase);
        music_cos += samples[i * 2] * cos(phase);
    }
    music_frames += frames;
}
static void inspect(void *buffer, unsigned frames)
{
    float *samples = buffer;
    for (unsigned i = 0; i < frames * 2; ++i) {
        if (!isfinite(samples[i]))
            mixed_peak = INFINITY;
        else if (fabsf(samples[i]) > mixed_peak)
            mixed_peak = fabsf(samples[i]);
        mixed_energy += samples[i] * samples[i];
    }
    for (unsigned i = 0; i < frames; ++i) {
        double phase = 2.0 * PI * 997 * (mixed_frames + i) / output_rate;
        mixed_sin += samples[i * 2] * sin(phase);
        mixed_cos += samples[i * 2] * cos(phase);
    }
    mixed_frames += frames;
}
static void tick(void)
{
    static bool started;
    if (!started && sunvox_ready()) {
        InitAudioDevice();
        if (!IsAudioDeviceReady()) {
            fail("raylib audio device initialization failed");
            return;
        }
        SetAudioStreamBufferSizeDefault(1024);
        music = LoadAudioStream(RATE, 32, 2);
        if (!IsAudioStreamValid(music)) {
            fail("raylib audio stream allocation failed");
            return;
        }
        SetAudioStreamCallback(music, render);
        SetAudioStreamVolume(music, .3f);
        float *samples = malloc(RATE * 2 * sizeof(float));
        if (!samples) {
            fail("raylib SFX sample allocation failed");
            return;
        }
        for (unsigned i = 0; i < RATE * 2; ++i)
            samples[i] = .08f * sinf(2.f * PI * 997.f * (float)i / RATE);
        Wave wave = { RATE * 2, RATE, 32, 1, samples };
        effect = LoadSoundFromWave(wave);
        free(samples);
        if (!IsSoundValid(effect) || effect.stream.sampleRate == 0) {
            fail("raylib SFX conversion failed or reported no device sample rate");
            return;
        }
        output_rate = effect.stream.sampleRate;
        AttachAudioMixedProcessor(inspect);
        PlayAudioStream(music);
        PlaySound(effect);
        started = true;
    }
    if (started && mixed_frames >= output_rate * 2) {
        report(music_peak, music_energy, mixed_peak, mixed_energy, mixed_frames,
            2 * hypot(music_sin, music_cos) / music_frames,
            2 * hypot(mixed_sin, mixed_cos) / mixed_frames, output_rate);
        DetachAudioMixedProcessor(inspect);
        StopAudioStream(music);
        UnloadAudioStream(music);
        UnloadSound(effect);
        CloseAudioDevice();
        cleanup();
        emscripten_cancel_main_loop();
    }
}
int main(void)
{
    emscripten_set_main_loop(tick, 0, 1);
    return 0;
}
