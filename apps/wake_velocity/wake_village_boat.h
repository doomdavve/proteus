#ifndef WAKE_VILLAGE_BOAT_H
#define WAKE_VILLAGE_BOAT_H

// The boat a village lets the player have (boat.take, docs/PLUGIN_API.md): its handling in the
// session and its look in place of the player's own.
#include "core/boat_cargo.h"
#include "session/boat_calls.h"
#include "session/boat_session.h"

typedef struct {
    BoatHandling own; // The boat the player came in.
    BoatHandling handling; // What the session and its endpoints borrow.
    BoatCargoWorkboat dinghy; // Stable storage for OWN across loans.
    BoatCargoWorkboat boat; // While LENT.
    bool lent, open;
} WakeVillageBoat;

// Take SESSION's handling over before its local authority starts, which borrows it by address:
// a later change reaches both endpoints between two frames.
void wake_village_boat_open(WakeVillageBoat *v, BoatSession *session);
// Open with the crewed dinghy as the player's own boat, including after a handback.
void wake_village_boat_open_dinghy(WakeVillageBoat *v, BoatSession *session);
// Restore the loan before checking clearance. A reload is not a request to change boats.
void wake_village_boat_resume(WakeVillageBoat *v, BoatSession *session, const BoatCalls *calls);
// Try the current position, then the default spawn and nearby clear water for this hull.
bool wake_village_boat_launch(BoatSession *session, double time);
bool wake_village_boat_is_fishing(const WakeVillageBoat *v);
bool wake_village_boat_is_dinghy(const WakeVillageBoat *v);
// Follow what CALLS wants. A boat that is under way, or whose new hull would touch something,
// stays as it is and the package hears of it. True when the boat changed.
bool wake_village_boat_update(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session);
// The boat to draw and allow space for, or NULL for the standard speedboat.
const BoatCargoWorkboat *wake_village_boat_shown(const WakeVillageBoat *v);
// Camera distance and height offsets from the location defaults.
BoatVec2 wake_village_boat_camera(const WakeVillageBoat *v);

#endif
