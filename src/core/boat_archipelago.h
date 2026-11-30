#ifndef PROTEUS_BOAT_ARCHIPELAGO_H
#define PROTEUS_BOAT_ARCHIPELAGO_H

#include "core/boat_generated_world.h"
#include "core/boat_map.h"
#include "core/boat_model.h"

// The compiled bake as one process-lifetime snapshot. Consumers reach it through
// the map (boat_generated_world); only the fishing recipe below is a compiled accessor.
extern const BoatGeneratedWorld boat_archipelago_world;

// Baked seed: immutable water geometry shared by collision and scenery validation.
extern const BoatMapDescription boat_archipelago_map;
// Presentation water includes the sea below solid pier decks. Never use for navigation.
extern const BoatMapDescription boat_archipelago_water_surface;

BoatModelSpec boat_archipelago_fishing_spec(void);

#endif
