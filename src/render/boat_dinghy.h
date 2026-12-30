#ifndef PROTEUS_BOAT_DINGHY_H
#define PROTEUS_BOAT_DINGHY_H

#include "core/boat.h"
#include "core/boat_model.h"
#include "render/boat_flag.h"

// Trial skiff, occupants and gear, posed in world space for both renderers.
void boat_dinghy(BoatModel *model, const Boat *boat, double time);

// Wooden fishing boat with the same crew at the wheel.
void boat_fishing(BoatModel *model, const Boat *boat, double time);

// Append the live Swedish cloth to the posed stern staff.
void boat_crew_flag(BoatModel *model, const Boat *boat, const BoatFlagSurface *cloth, bool fishing);

#endif
