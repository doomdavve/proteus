#ifndef PROTEUS_BOAT_AUDIO_H
#define PROTEUS_BOAT_AUDIO_H

// Engine, water and weapon synthesis: 48 kHz mono float, no device, threads or files.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Sound tuning is independent of physics: future craft can use a different rev range/voice.
typedef struct {
    float idle_rpm, maximum_rpm;
    float firing_per_revolution, exhaust, propeller, bass;
} BoatEngineVoice;

#define BOAT_ENGINE_DEFAULT ((BoatEngineVoice) { 750, 4800, 1, .10f, .025f, .18f })

typedef struct {
    float thrust; // Actual signed propulsion, -1..1.
    bool engine_off; // True silences engine synthesis (moored) while water audio continues.
    float speed; // Hull speed through still water, world units/second.
    float planing, wave_entry; // Live hull state, 0..1; optional for old replays.
    // Last landing strength, 0..1; each new serial starts one hull slap and splash.
    float landing;
    unsigned landing_serial;
    uint64_t gun_tick, grenade_tick; // Event high-water marks, deduplicated across corrections.
} BoatAudioInput;

typedef struct {
    BoatEngineVoice voice;
    double phase;
    float load, noise_low;
    float pulse_fast, pulse_slow;
    float exhaust_low, exhaust_body, dc_input, dc_output;
    float firing_jitter, noise_body, wash;
    unsigned int cylinder;
    uint32_t random;
    float water_speed, water_planing, wave_entry;
    float water_low, water_body, water_modulation, water_splash;
    uint32_t water_random;
    unsigned landing_serial;
    float slap, slap_low, slap_body, splash, splash_low, splash_body;
    uint32_t splash_random;
    float active_gain, active_target;
    float engine_gain;
    uint64_t gun_tick, grenade_tick;
    float gun_pulse, grenade_pulse, weapon_low;
} BoatAudio;

void boat_audio_reset(BoatAudio *audio, BoatEngineVoice voice);
void boat_audio_render(BoatAudio *audio, BoatAudioInput input, float *samples, size_t count);

// Inactive gently fades the whole mix out over the following samples.
void boat_audio_set_active(BoatAudio *audio, bool active);

#endif
