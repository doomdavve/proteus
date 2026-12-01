#ifndef PROTEUS_BOAT_MUSIC_VOICE_H
#define PROTEUS_BOAT_MUSIC_VOICE_H

#include "plugins/boat_music_data.h"

#include <stdbool.h>
#include <stddef.h>

// Host-generated, fixed-size PCM recipe; no file or opaque engine project is imported.
bool boat_music_reference_wave(BoatMusicWave kind, unsigned char **wav, size_t *size);

#endif
