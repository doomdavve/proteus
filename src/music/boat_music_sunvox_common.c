#include "music/boat_music_sunvox_graph.h"
#include "music/boat_music_voice.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

bool boat_music_sunvox_ref_cache_init(BoatMusicSunvoxRefCache *cache)
{
    if (!cache)
        return false;
    memset(cache, 0, sizeof(*cache));
    static const BoatMusicWave kinds[3]
        = { BOAT_MUSIC_BOATING_KEYS, BOAT_MUSIC_BOATING_HUM, BOAT_MUSIC_BOATING_BASS };
    for (unsigned i = 0; i < 3; ++i) {
        if (!boat_music_reference_wave(kinds[i], &cache->wav[i], &cache->size[i])) {
            boat_music_sunvox_ref_cache_free(cache);
            return false;
        }
    }
    return true;
}

void boat_music_sunvox_ref_cache_free(BoatMusicSunvoxRefCache *cache)
{
    if (!cache)
        return;
    for (unsigned i = 0; i < 3; ++i) {
        free(cache->wav[i]);
        cache->wav[i] = NULL;
        cache->size[i] = 0;
    }
}

unsigned boat_music_sunvox_envelope_ticks(unsigned milliseconds)
{
    unsigned raw = (milliseconds * 256u + 500u) / 1000u;
    return raw ? raw : 1u;
}

int boat_music_sunvox_gain_ctl(uint16_t gain_q16)
{
    return (int)(((uint32_t)gain_q16 * 128u + 32767u) / 65535u);
}

int boat_music_sunvox_cutoff_ctl(bool reference, uint16_t brightness_q16)
{
    return (int)lround(400.0 * pow(reference ? 35.0 : 20.0, (double)brightness_q16 / 65535.0));
}
