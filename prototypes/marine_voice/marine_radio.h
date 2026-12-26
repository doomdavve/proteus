#ifndef PROTEUS_PROTOTYPE_MARINE_RADIO_H
#define PROTEUS_PROTOTYPE_MARINE_RADIO_H

#include <stdbool.h>
#include <stddef.h>

enum {
    MARINE_RADIO_SAMPLE_RATE = 48000,
};

typedef enum MarineRadioMode {
    MARINE_RADIO_VHF = 0,
    MARINE_RADIO_BRIDGE_PA,
    MARINE_RADIO_RAW,
    MARINE_RADIO_MODE_COUNT,
} MarineRadioMode;

typedef struct MarineRadioConfig {
    MarineRadioMode mode;
    bool squelch; // Opening key-click, faint carrier hiss, closing squelch tail (VHF/PA)
    float drive; // Soft saturation drive (default 1.8f for VHF)
} MarineRadioConfig;

MarineRadioConfig marine_radio_default_config(void);
const char *marine_radio_mode_name(MarineRadioMode mode);

// Processes mono float PCM at SRC_SAMPLE_RATE through the selected marine-radio DSP chain,
// producing mono float PCM at MARINE_RADIO_SAMPLE_RATE (48 kHz).
// Caller owns *out_samples and must free() it.
bool marine_radio_process(const float *src, size_t src_count, int src_sample_rate,
    MarineRadioConfig radio, float **out_samples, size_t *out_count);

#endif
