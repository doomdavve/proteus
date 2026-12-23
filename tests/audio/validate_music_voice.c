// The boating-* sample recipes still make the instruments of the original A little boat module.
#include "music/boat_music_voice.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { HEADER = 44, SAMPLES = 66150, STRIDE = 1323 };

// Every STRIDE-th 16-bit sample of the module's keys, hum and bass, read from
// assets/music/a-little-boat.xm before RE4.3a removed it.
static const int16_t original[3][SAMPLES / STRIDE] = {
    { 0, -14443, 7375, 9608, -12268, 284, 9647, -6020, -4042, 6980, -732, -5195, 3569, 2145, -4140,
        689, 2930, -2261, -1037, 2416, -568, -1612, 1392, 489, -1403, 421, 884, -852, -216, 810,
        -297, -479, 517, 85, -465, 201, 257, -311, -26, 265, -133, -136, 186, 1, -150, 86, 71, -110,
        6, 34 },
    { 0, -12563, 8841, 13028, -18545, 318, 15947, -10690, -5794, 11367, -1515, -8296, 5462, 4455,
        -7720, 993, 6086, -4900, -1683, 4771, -1392, -2935, 2566, 1218, -3004, 737, 2223, -2138,
        -415, 1951, -847, -1005, 1162, 248, -1141, 427, 778, -899, -62, 777, -441, -330, 510, 1,
        -423, 222, 257, -367, 13, 120 },
    { 0, -14745, 6371, 9860, -12321, 111, 9812, -6603, -2835, 5986, -892, -3979, 2435, 2335, -3667,
        372, 2851, -2263, -619, 1941, -612, -1046, 887, 484, -1062, 216, 798, -739, -116, 613, -280,
        -267, 311, 74, -300, 97, 214, -232, -14, 188, -110, -65, 106, 0, -83, 39, 54, -71, 2, 22 },
};

int main(void)
{
    for (unsigned voice = 0; voice < 3; ++voice) {
        unsigned char *wav = NULL;
        size_t size = 0;
        if (!boat_music_reference_wave(
                (BoatMusicWave)(BOAT_MUSIC_BOATING_KEYS + voice), &wav, &size)
            || size != HEADER + SAMPLES * 2) {
            fprintf(stderr, "Voice %u: no wave of the expected length\n", voice);
            free(wav);
            return 1;
        }
        for (unsigned i = 0; i < SAMPLES / STRIDE; ++i) {
            const unsigned char *at = wav + HEADER + (size_t)i * STRIDE * 2;
            int sample = (int16_t)(uint16_t)(at[0] | at[1] << 8);
            if (abs(sample - original[voice][i]) > 1) {
                fprintf(stderr, "Voice %u, sample %u: %d instead of %d\n", voice, i * STRIDE,
                    sample, original[voice][i]);
                free(wav);
                return 1;
            }
        }
        free(wav);
    }
    printf("music voices: 3 recipes match the original samples\n");
    return 0;
}
