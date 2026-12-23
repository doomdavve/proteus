#ifndef BOAT_MUSIC_H
#define BOAT_MUSIC_H

#include <stdbool.h>
#include <string.h>

// Soundtrack choice. AUTO plays the room's, plugin's or world's cue, else A little boat.
enum { BOAT_MUSIC_AUTO, BOAT_MUSIC_OFF, BOAT_MUSIC_COUNT };

typedef struct {
    const char *id, *label;
} BoatMusic;

static inline const BoatMusic *boat_music(unsigned choice)
{
    static const BoatMusic choices[BOAT_MUSIC_COUNT] = { { "auto", "AUTO" }, { "off", "OFF" } };
    return &choices[choice < BOAT_MUSIC_COUNT ? choice : BOAT_MUSIC_AUTO];
}

static inline bool boat_music_parse(const char *name, unsigned *choice)
{
    if (!name || !choice)
        return false;
    // The retired fixed tracks, in saved settings and old command lines, mean AUTO.
    if (!strcmp(name, "a-little-boat") || !strcmp(name, "acid-wake"))
        name = "auto";
    for (unsigned i = 0; i < BOAT_MUSIC_COUNT; ++i)
        if (!strcmp(name, boat_music(i)->id)) {
            *choice = i;
            return true;
        }
    return false;
}

#endif
