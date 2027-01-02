#ifndef PROTEUS_BOAT_DINGHY_H
#define PROTEUS_BOAT_DINGHY_H

#include "core/boat.h"
#include "core/boat_model.h"
#include "render/boat_flag.h"

// Trial skiff, occupants and gear, posed in world space for both renderers.
void boat_dinghy(BoatModel *model, const Boat *boat, double time);

// Wooden fishing boat with the same crew at the wheel.
void boat_fishing(BoatModel *model, const Boat *boat, double time);

// Append the same crew, wheel and all, to the open cockpit behind the low cabin of a boat of SPEC.
// Nobody is added to one with a wheelhouse, which hides them.
void boat_crew_cockpit(BoatModel *model, const Boat *boat, double time, const BoatModelSpec *spec);

typedef enum {
    BOAT_CREW_HULL_NONE,
    BOAT_CREW_HULL_DINGHY,
    BOAT_CREW_HULL_FISHING,
} BoatCrewHull;

// Moored handover visual: uncrewed old and new hulls alongside a visitor quay while the skipper
// visibly carries physical red-radio Pip from the old cockpit along the quay to the new helm, or
// straight across when one boat lies outside the other. A NONE hull is the caller's to draw.
typedef struct {
    BoatCrewHull from_hull, to_hull;
    Boat old_boat, new_boat;
    BoatVec2 quay_wall, quay_outward;
    float quay_deck_y, quay_half_length;
    float progress; // 0..1 across the transfer.
    bool parcel;
} BoatTransferVisual;

// Build (when RESET is true) or append the moored handover hulls and walking skipper carrying Pip.
void boat_transfer_mesh(
    BoatModel *model, const BoatTransferVisual *transfer, double time, bool reset);

// Append one of these hulls with nobody in it, moored at BOAT's pose, to what MODEL already holds.
void boat_crew_hull_moored(BoatModel *model, BoatCrewHull hull, const Boat *boat);

// Append the live Swedish cloth to the posed stern staff.
void boat_crew_flag(BoatModel *model, const Boat *boat, const BoatFlagSurface *cloth, bool fishing);

#endif
