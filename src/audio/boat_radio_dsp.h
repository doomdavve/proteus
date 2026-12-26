#ifndef PROTEUS_BOAT_RADIO_DSP_H
#define PROTEUS_BOAT_RADIO_DSP_H

#include <stdbool.h>

enum { RADIO_RATE = 48000, RADIO_LEVEL_FRAMES = RADIO_RATE / 20, RADIO_MAX_SECONDS = 30 };

typedef struct {
    float *samples;
    int frames;
    float levels[RADIO_MAX_SECONDS * 20];
} BoatRadioClip;

// Single synthesis worker owns Flite's global voice. Caller frees clip.samples.
BoatRadioClip boat_radio_synthesize(const char *text, bool helm);

#endif
