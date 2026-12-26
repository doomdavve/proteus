#ifndef PROTEUS_PROTOTYPE_FLITE_SPEECH_H
#define PROTEUS_PROTOTYPE_FLITE_SPEECH_H

// Thin C17 wrapper around CMU Flite (BSD/X11 permissive license).

#include <stdbool.h>
#include <stddef.h>

typedef enum FliteVoiceId {
    FLITE_VOICE_KAL16 = 0, // 16 kHz classic robotic diphone
    FLITE_VOICE_KAL, // 8 kHz retro robotic diphone
    FLITE_VOICE_RMS, // 16 kHz male clustergen
    FLITE_VOICE_SLT, // 16 kHz female clustergen
    FLITE_VOICE_AWB, // 16 kHz Scottish male clustergen
    FLITE_VOICE_COUNT,
} FliteVoiceId;

typedef struct FliteSpeechParams {
    FliteVoiceId voice;
    float pitch_scale; // Multiplier on voice default pitch (0.6..1.6, default 1.0)
    float duration_stretch; // Speaking pace (0.7=faster, 1.0=normal, 1.4=slower)
    bool monotone; // Flatten pitch contour for a ship-computer delivery
} FliteSpeechParams;

bool flite_speech_available(void);
FliteSpeechParams flite_speech_default_params(void);
const char *flite_speech_voice_name(FliteVoiceId voice);

// Renders TEXT to mono float PCM in [-1, 1] at *out_sample_rate (8000 or 16000 Hz).
// Caller owns *out_samples and must free() it.
bool flite_speech_render(const char *text, FliteSpeechParams params, float **out_samples,
    size_t *out_count, int *out_sample_rate);

#endif
