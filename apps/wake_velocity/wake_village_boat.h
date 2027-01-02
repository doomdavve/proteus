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
#define WAKE_LEFT_NEAR 600.0f // Metres from the player where a boat that they left gets a berth,
#define WAKE_LEFT_REFUSED 4
#define WAKE_LEFT_FAR 700.0f // and where nobody sees any more which one it had.

// A boat of the player's with nobody in it, at the place where the package says that it lies. It
// stays in the berth where they left it, or after a restart in one clear of the middle of the quay.
// It is to look at; nothing hits it.
typedef struct {
    BoatCargoWorkboat boat; // Its ID is empty for the player's own.
    int place; // Index into BoatCalls.places.
    int quay; // Index into BoatCalls.quays, or -1.
    bool tried; // A berth was looked for, now that the player is near.
    bool found; // There is one in POSITION. It lies there once the timetable is CHECKED.
    int checked; // Seconds.
    BoatLyingHull refused[WAKE_LEFT_REFUSED]; // Berths that something on the timetable comes by.
    unsigned refused_count;
    bool lying, tied; // It has one, and close enough to the quay for ropes.
    BoatVec2 position;
    float heading;
} WakeLeftBoat;

// The skipper carries Pip from the boat they leave, which stays where it is, to the one that lay
// beside it. Deterministic under virtual dt.
typedef struct {
    bool active;
    WakeTransferHull from_hull, to_hull;
    float elapsed, duration;
    BoatVec2 from, to; // Where the two boats lie.
    char left[BOAT_SCENE_TEXT]; // The ID of the old one.
    BoatVec2 quay_wall, quay_outward;
    float quay_deck_y, quay_half_length;
} WakeBoatTransfer;

// What the boats that the player is lent feel like: a trial (--boat-feel) of what game time at 2x
// does to them, without touching the sea, the people or the clock. The dinghy stays as she is.
typedef enum {
    WAKE_FEEL_NORMAL,
    WAKE_FEEL_SHARP, // Answers the helm and the throttle twice as fast, at the same top speed.
    WAKE_FEEL_FAST, // That, and half as fast again.
} WakeBoatFeel;

typedef struct {
    WakeBoatFeel feel; // Set before opening, which keeps it.
    BoatHandling own; // The boat the player came in.
    BoatHandling handling; // What the session and its endpoints borrow.
    BoatCargoWorkboat dinghy; // Stable storage for OWN across loans.
    BoatCargoWorkboat boat; // While LENT.
    WakeLeftBoat left[BOAT_QUAY_LEFT];
    unsigned left_count;
    WakeBoatTransfer transfer;
    bool lent, open;
} WakeVillageBoat;

// BOAT, as a village lends her, with FEEL.
BoatCargoWorkboat wake_village_boat_feel(BoatCargoWorkboat boat, WakeBoatFeel feel);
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
// Follow what CALLS wants. At a quay the player moves over to the boat that lies there, and their
// old one stays. Where it has no berth, and away from quays, the hull changes where it is. A boat
// that is under way, or whose new hull would touch something, stays as it is and the package hears
// of it. True when the boat changed.
bool wake_village_boat_update(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session);
// Let the player's other boats lie where CALLS has them, and make a player who comes to a taken
// berth tie up next to them. Once a frame, after the update.
void wake_village_boat_lie(WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session);
// The same while the night hides it: whatever somebody has sailed over lies there at once.
void wake_village_boat_lie_by_morning(
    WakeVillageBoat *v, BoatCalls *calls, const BoatSession *session);
// The boat ID that is not in use ("": the player's own) if it lies anywhere near, or NULL.
const WakeLeftBoat *wake_village_boat_left(const WakeVillageBoat *v, const char *id);
WakeTransferHull wake_village_boat_hull(const WakeVillageBoat *v, const BoatCargoWorkboat *boat);
// Advance (or finish on cast-off) the visual moored handover by DT seconds.
void wake_village_boat_step_transfer(WakeVillageBoat *v, double dt, bool moored);
bool wake_village_boat_transfer_active(const WakeVillageBoat *v);
float wake_village_boat_transfer_progress(const WakeVillageBoat *v);
// Where the view is on its way from the old boat to the new one, and how much of the way is left.
BoatVec2 wake_village_boat_transfer_view(const WakeVillageBoat *v, float *left);
// The boat to draw and allow space for, or NULL for the standard speedboat.
const BoatCargoWorkboat *wake_village_boat_shown(const WakeVillageBoat *v);
// The camera for the boat that the player has: low and close, with a lens for that boat's own
// speed. OWN is the one for their first boat when that is not the dinghy.
BoatCamera wake_village_boat_camera(const WakeVillageBoat *v, BoatCamera own);
// The height of CAMERA, behind a boat at POSITION, that sees it over the player's other boats lying
// in between. It rises gradually as they come in line.
float wake_village_boat_camera_over(
    const WakeVillageBoat *v, BoatVec2 position, float heading, BoatCamera camera);

#endif
