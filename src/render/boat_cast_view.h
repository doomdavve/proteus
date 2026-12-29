#ifndef PROTEUS_BOAT_CAST_VIEW_H
#define PROTEUS_BOAT_CAST_VIEW_H

#include "core/boat.h"
#include "core/boat_cast.h"
#include "render/waterfront_scene.h"

// Append the people, things and boats that are there to the caller's scene snapshot, after
// boat_archipelago_evaluate, whose hulls come first. Stateless in TIME, as that one. PLAYER is the
// boat the player is in.
void boat_cast_evaluate(const BoatCastView *view, BoatWater water, double time, const Boat *player,
    WaterfrontSceneFrame *frame);
// Light the lamps among it, once the frame has its lighting.
void boat_cast_glow(WaterfrontSceneFrame *frame);

// The spaces that the things there clear of the world's own scenery. Returns how many.
int boat_cast_clearings(const BoatCastView *view, WaterfrontClearing out[WATERFRONT_CLEARINGS]);

#endif
