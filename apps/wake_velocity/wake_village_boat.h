#ifndef WAKE_VILLAGE_BOAT_H
#define WAKE_VILLAGE_BOAT_H

// The boat a village lets the player have (boat.take, docs/PLUGIN_API.md): its handling in the
// session and its look in place of the player's own.
#include "core/boat_cargo.h"
#include "render/boat_view.h"
#include "session/boat_calls.h"
#include "session/boat_session.h"

typedef enum {
    WAKE_TRANSFER_HULL_NONE,
    WAKE_TRANSFER_HULL_DINGHY,
    WAKE_TRANSFER_HULL_FISHING,
} WakeTransferHull;

#define WAKE_TRANSFER_SECONDS 3.6f
#define WAKE_MOORED_UNSEEN 250.0f // Metres from the player where a boat left at a quay may go.

// A boat with nobody in it beside the player's at a visitors' quay: the one on offer, or the one
// the player has just left. It is to look at; nothing hits it.
typedef struct {
    bool active;
    BoatCargoWorkboat boat; // Its ID is empty for the player's own.
    int quay; // Index into BoatCalls.quays.
    BoatVec2 position;
    float heading;
} WakeMooredBoat;

// The skipper carries Pip from the boat they leave, which stays where it is, to the one that lay
// beside it. Deterministic under virtual dt.
typedef struct {
    bool active;
    WakeTransferHull from_hull, to_hull;
    float elapsed, duration;
    BoatVec2 from, to; // Where the two boats lie.
    BoatVec2 quay_wall, quay_outward;
    float quay_deck_y, quay_half_length;
} WakeBoatTransfer;

typedef struct {
    BoatHandling own; // The boat the player came in.
    BoatHandling handling; // What the session and its endpoints borrow.
    BoatCargoWorkboat dinghy; // Stable storage for OWN across loans.
    BoatCargoWorkboat boat; // While LENT.
    WakeMooredBoat alongside;
    WakeBoatTransfer transfer;
    bool lent, open;
    int no_room_quay; // One more than the quay without room for a NO_ROOM beside the player, or 0.
    char no_room[BOAT_SCENE_TEXT];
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
// Follow what CALLS wants. At a quay the player moves over to the boat beside theirs, and their old
// one stays. Without room for two, and away from quays, the hull changes where it is. A boat that
// is under way, or whose new hull would touch something, stays as it is and the package hears of
// it. True when the boat changed.
bool wake_village_boat_update(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session);
// Moor the boat that the selected answer offers beside the player's (or the first on offer), keep
// it there until the player is out of sight, and make a player who comes back tie up next to it.
// Once a frame, after the update.
void wake_village_boat_offer(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session);
const WakeMooredBoat *wake_village_boat_alongside(const WakeVillageBoat *v); // NULL: none.
bool wake_village_boat_alongside_is_fishing(const WakeVillageBoat *v);
WakeTransferHull wake_village_boat_hull(const WakeVillageBoat *v, const BoatCargoWorkboat *boat);
// Advance (or finish on cast-off) the visual moored handover by DT seconds.
void wake_village_boat_step_transfer(WakeVillageBoat *v, double dt, bool moored);
bool wake_village_boat_transfer_active(const WakeVillageBoat *v);
bool wake_village_boat_transfer_shows_fishing(const WakeVillageBoat *v);
float wake_village_boat_transfer_progress(const WakeVillageBoat *v);
// Where the view is on its way from the old boat to the new one, and how much of the way is left.
BoatVec2 wake_village_boat_transfer_view(const WakeVillageBoat *v, float *left);
// The boat to draw and allow space for, or NULL for the standard speedboat.
const BoatCargoWorkboat *wake_village_boat_shown(const WakeVillageBoat *v);
// The camera for the boat that the player has: low and close, with a lens for that boat's own
// speed. OWN is the one for their first boat when that is not the dinghy.
BoatCamera wake_village_boat_camera(const WakeVillageBoat *v, BoatCamera own);

#endif
