#include "music/boat_music_voice.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void u16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static void u32(unsigned char *p, unsigned v)
{
    u16(p, v);
    u16(p + 2, v >> 16);
}

bool boat_music_reference_wave(BoatMusicWave kind, unsigned char **wav, size_t *size)
{
    if (!wav || !size || kind < BOAT_MUSIC_BOATING_KEYS || kind > BOAT_MUSIC_BOATING_BASS)
        return false;
    enum { RATE = 22050, COUNT = RATE * 3, BYTES = 44 + COUNT * 2 };
    double *values = malloc(COUNT * sizeof(*values));
    unsigned char *out = calloc(BYTES, 1);
    if (!values || !out) {
        free(values);
        free(out);
        return false;
    }
    double previous = 0, state = 0, peak = 0;
    const double tau = 6.283185307179586, pole = exp(-tau * 12 / RATE);
    // Same procedural instrument recipes and finish_sample as generate_boating_music.py.
    for (unsigned i = 0; i < COUNT; ++i) {
        double t = (double)i / RATE, phase = tau * 261.625565 * t, value;
        if (kind == BOAT_MUSIC_BOATING_KEYS)
            value = (sin(phase) + .22 * sin(2 * phase) * exp(-t / .22)
                        + .07 * sin(3 * phase) * exp(-t / .12))
                * exp(-t / .55);
        else if (kind == BOAT_MUSIC_BOATING_HUM)
            value = (sin(phase) + .10 * sin(2 * phase)) * (1 - exp(-t / .075)) * exp(-t / .65);
        else
            value = (sin(phase) + .16 * sin(2 * phase)) * exp(-t / .5);
        state = value - previous + pole * state;
        previous = value;
        values[i] = state * fmin(1, i / (.012 * RATE)) * fmin(1, (COUNT - 1 - i) / (.15 * RATE));
        peak = fmax(peak, fabs(values[i]));
    }
    memcpy(out, "RIFF", 4);
    u32(out + 4, BYTES - 8);
    memcpy(out + 8, "WAVEfmt ", 8);
    u32(out + 16, 16);
    u16(out + 20, 1);
    u16(out + 22, 1);
    u32(out + 24, RATE);
    u32(out + 28, RATE * 2);
    u16(out + 32, 2);
    u16(out + 34, 16);
    memcpy(out + 36, "data", 4);
    u32(out + 40, COUNT * 2);
    double gain = .6 * 32767 / peak;
    for (unsigned i = 0; i < COUNT; ++i)
        u16(out + 44 + i * 2, (uint16_t)(int16_t)lrint(values[i] * gain));
    free(values);
    *wav = out;
    *size = BYTES;
    return true;
}
