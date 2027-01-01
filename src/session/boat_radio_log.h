#ifndef PROTEUS_BOAT_RADIO_LOG_H
#define PROTEUS_BOAT_RADIO_LOG_H

#include "core/boat.h"
#include "core/boat_generated_world.h"
#include "core/boat_map.h"
#include "core/boat_radio.h"

// A trip that opens at POSITION: whoever is already there is not welcomed until they come back.
void boat_radio_begin(BoatRadio *radio, const BoatMapDescription *map, BoatVec2 position);
// Feed the viewed boat's ground speed and local lighting hour. Cooldowns use
// unpaused listening seconds (now), independent of simulation speed.
// Each generated map uses its own trip. Named approaches include home and landmarks.
// A place in STANDINGS with radio words of its own gets those in place of Pip's.
void boat_radio_arrivals(BoatRadio *radio, const BoatMapDescription *map, BoatVec2 position,
    float speed_mps, float hour, BoatStandings standings, double now);
bool boat_radio_report(BoatRadio *radio, float speed_mps, float hour, double now);
// A few words after a capsize, or a jump of BOAT_RADIO_LONG_JUMP seconds. Call every frame.
#define BOAT_RADIO_LONG_JUMP 1.0
void boat_radio_antics(BoatRadio *radio, BoatMotionState motion, double now);
// WORDS from somebody else, such as a package: at most every ten seconds, and not twice in the
// queue.
bool boat_radio_say(BoatRadio *radio, const char *words, double now);
// Pip answers the player: at once, and in place of what he said the last time. SILENT: the voice
// cannot read it.
bool boat_radio_answer(BoatRadio *radio, const char *words, bool silent, double now);
// TEXT as the voice is to read it: ASCII, words in small letters, Norwegian as it sounds.
void boat_radio_speak(char *out, size_t size, const char *text);

#endif
