#ifndef PROTEUS_BOAT_CAST_VIEW_H
#define PROTEUS_BOAT_CAST_VIEW_H

#include "core/boat_cast.h"
#include "render/waterfront_scene.h"

// Append the people and things that are there to the caller's scene snapshot. Stateless in TIME, as
// boat_archipelago_evaluate. PLAYER and VELOCITY are the boat's, in renderer coordinates.
void boat_cast_evaluate(const BoatCastView *view, double time, BoatVec3 player, BoatVec3 velocity,
    WaterfrontSceneFrame *frame);

// The spaces that the things there clear of the world's own scenery. Returns how many.
int boat_cast_clearings(const BoatCastView *view, WaterfrontClearing out[WATERFRONT_CLEARINGS]);

#endif
