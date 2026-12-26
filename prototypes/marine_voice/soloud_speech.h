#ifndef PROTEUS_PROTOTYPE_SOLOUD_SPEECH_H
#define PROTEUS_PROTOTYPE_SOLOUD_SPEECH_H

// Standalone C17 port of SoLoud's public-domain / CC0 Klatt formant speech synthesizer
// (originally rsynth by Nick Ing-Simmons, refactored and placed in the public domain / CC0
// by Jari Komppa).

#include <stdbool.h>
#include <stddef.h>

enum {
    SOLOUD_SPEECH_SAMPLE_RATE = 11025,
};

typedef enum SoloudSpeechWaveform {
    SOLOUD_WAVE_SAW = 0,
    SOLOUD_WAVE_TRIANGLE,
    SOLOUD_WAVE_SIN,
    SOLOUD_WAVE_SQUARE,
    SOLOUD_WAVE_PULSE,
    SOLOUD_WAVE_NOISE,
    SOLOUD_WAVE_WARBLE,
    SOLOUD_WAVE_COUNT,
} SoloudSpeechWaveform;

typedef struct SoloudSpeechParams {
    int base_frequency; // Default: 1330 (tenths of Hz, ~133 Hz fundamental)
    float base_speed; // Default: 10.0 (frame length in ms; lower = faster)
    float base_declination; // Default: 0.5 (pitch drop over phrase)
    SoloudSpeechWaveform waveform; // Default: SOLOUD_WAVE_SQUARE (or SAW)
} SoloudSpeechParams;

SoloudSpeechParams soloud_speech_default_params(void);
const char *soloud_speech_waveform_name(SoloudSpeechWaveform waveform);

// Synthesizes TEXT to mono float PCM in [-1, 1] at SOLOUD_SPEECH_SAMPLE_RATE (11025 Hz).
// Caller owns *out_samples and must free() it.
bool soloud_speech_render(
    const char *text, SoloudSpeechParams params, float **out_samples, size_t *out_count);

#endif
