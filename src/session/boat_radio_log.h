#ifndef PROTEUS_BOAT_RADIO_LOG_H
#define PROTEUS_BOAT_RADIO_LOG_H

#include "core/boat_map.h"
#include "core/boat_radio.h"

// Feed the viewed boat's ground speed and local lighting hour. Cooldowns use
// unpaused listening seconds (now), independent of simulation speed.
// Each generated map uses its own trip. Named approaches include home and landmarks.
void boat_radio_arrivals(BoatRadio *radio, const BoatMapDescription *map, BoatVec2 position,
    float speed_mps, float hour, double now);
bool boat_radio_report(BoatRadio *radio, float speed_mps, float hour, double now);

#endif
