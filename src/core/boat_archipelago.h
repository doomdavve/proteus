#ifndef PROTEUS_BOAT_ARCHIPELAGO_H
#define PROTEUS_BOAT_ARCHIPELAGO_H

#include "core/boat_generated_world.h"
#include "core/boat_map.h"
#include "core/boat_model.h"

// The compiled bake as one process-lifetime snapshot. The accessors below read it.
extern const BoatGeneratedWorld boat_archipelago_world;

// Baked seed: immutable water geometry shared by collision and scenery validation.
extern const BoatMapDescription boat_archipelago_map;
// Presentation water includes the sea below solid pier decks. Never use for navigation.
extern const BoatMapDescription boat_archipelago_water_surface;

// Stable bake order, home harbour first. The caller borrows process-lifetime data.
const BoatArchipelagoPlace *boat_archipelago_places(size_t *count);

const BoatArchipelagoWindow *boat_archipelago_windows(size_t *count);

const BoatArchipelagoLantern *boat_archipelago_lanterns(size_t *count);

BoatModelSpec boat_archipelago_fishing_spec(void);
// Two fixed jetty tie points in renderer coordinates for each local berth.
const Vector3 *boat_archipelago_moorings(unsigned berth);

struct BoatSceneDefinition;
// Native local life only: independent of plugin-authored scenes and the public-room digest.
const struct BoatSceneDefinition *boat_archipelago_life(void);

const BoatArchipelagoResident *boat_archipelago_residents(size_t *count);
// Smooth conservative terrain envelope for flying scenery; not water depth or collision.
float boat_archipelago_ground(Vector2 position);
// The free-boating start pose of the baked seed: simulation X/Z and heading (path convention,
// forward is (sin, -cos)). The shipped bake starts at the origin facing -z.
Vector2 boat_archipelago_spawn(float *heading);

#endif
