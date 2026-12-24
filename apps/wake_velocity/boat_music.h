#ifndef BOAT_MUSIC_H
#define BOAT_MUSIC_H

#include <stdbool.h>
#include <string.h>

// Soundtrack choice. AUTO plays the room's, plugin's or world's cue, else A little boat. A fixed
// track plays instead of all of them.
enum { BOAT_MUSIC_AUTO, BOAT_MUSIC_ACID_WAKE, BOAT_MUSIC_OFF, BOAT_MUSIC_COUNT };

typedef struct {
    const char *id, *label;
    const char *package; // Bundled package: AUTO's fallback or the fixed track; NULL for OFF.
} BoatMusic;

static inline const BoatMusic *boat_music(unsigned choice)
{
    static const BoatMusic choices[BOAT_MUSIC_COUNT] = {
        { "auto", "AUTO", "plugins/music-audition" },
        { "acid-wake", "ACID WAKE", "plugins/music-acid-wake" },
        { "off", "OFF", NULL },
    };
    return &choices[choice < BOAT_MUSIC_COUNT ? choice : BOAT_MUSIC_AUTO];
}

static inline bool boat_music_is_fixed(unsigned choice) { return choice == BOAT_MUSIC_ACID_WAKE; }

static inline bool boat_music_parse(const char *name, unsigned *choice)
{
    if (!name || !choice)
        return false;
    // A retired choice in saved settings and old command lines; AUTO falls back to that track.
    if (!strcmp(name, "a-little-boat"))
        name = "auto";
    for (unsigned i = 0; i < BOAT_MUSIC_COUNT; ++i)
        if (!strcmp(name, boat_music(i)->id)) {
            *choice = i;
            return true;
        }
    return false;
}

#endif
