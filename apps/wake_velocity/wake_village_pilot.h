#ifndef WAKE_VILLAGE_PILOT_H
#define WAKE_VILLAGE_PILOT_H

// Pip at the wheel in HALVFEM (docs/PIP_TAKES_THE_WHEEL_PLAN.md): the water that the player has
// sailed, which villages he can therefore steer to, and which of them comes next. The steering is
// boat_pilot's. The package has his words, as lines of its texts that begin with "wheel.", and may
// keep him from steering (pilot.hold) or have him stop for a boat (boat.show near). No drawing or
// input.
#include "core/boat_pilot.h"
#include "core/boat_radio.h"
#include "net/boat_local.h"
#include "session/boat_calls.h"
#include "session/boat_chart_save.h"

typedef struct {
    bool open;
    BoatPilot pilot;
    BoatChartSave water; // What the player has sailed; keeps itself.
    const BoatCalls *calls; // Borrowed.
    bool knows[BOAT_QUAYS_MAX]; // By quay: there is a way, from where he last thought about it.
    int goal; // The package's, a quay or -1.
    int to; // Where he would go, or goes: a quay or -1. Its way is laid.
    bool picked; // By the player, and not the package's goal.
    bool thought, moored, asked;
    bool waiting; // He handed over, and offers again when it is calm...
    bool met; // ...after a meeting, and not a heavy sea.
    const BoatCastAfloat *afloat; // Where the cast's boats are now, or NULL. Borrowed.
    bool told[2]; // That 2 picks a village, and how to take over.
    float calm; // Seconds of calm water.
    BoatVec2 looked; // Where he last thought about the way, or handed over.
    char words[BOAT_RADIO_TEXT]; // For the radio, until it takes them.
    BoatLocalScript script; // His helm, for a local authority.
} WakeVillagePilot;

// How fast he goes in BOAT ("": the dinghy), in metres a second.
float wake_village_pilot_cruise(const char *boat);

// EXTENT is the chart's. PATH keeps the water (boat_chart_open_sailed); "" keeps nothing. With
// EVERYWHERE he knows all of it, for a trial. False when memory runs out.
bool wake_village_pilot_open(WakeVillagePilot *pilot, const BoatCalls *calls,
    const BoatWorld *world, BoatRect extent, const char *path, bool everywhere, double now);
void wake_village_pilot_close(WakeVillagePilot *pilot);
// Each frame: he watches where the boat goes, and thinks about the way when it is tied up or when
// the player has the chart OPEN. SECONDS is real time, NOW the clock of the file.
void wake_village_pilot_watch(WakeVillagePilot *pilot, const Boat *boat,
    const BoatHandling *handling, const BoatCastAfloat *afloat, bool chart_open, float seconds,
    double time, double now);
// Another village that he knows the way to, which he names. False when there is none.
bool wake_village_pilot_next(WakeVillagePilot *pilot, const BoatHandling *handling, double time);
// By its name, for a trial.
bool wake_village_pilot_pick(
    WakeVillagePilot *pilot, const char *place, const BoatHandling *handling, double time);
// Set out from where the boat is, with a hull LENGTH metres long. False when there is no way.
bool wake_village_pilot_go(WakeVillagePilot *pilot, const Boat *boat, const BoatHandling *handling,
    float length, double time);
typedef enum {
    WAKE_PILOT_TAKEN, // The player took the wheel, or something happened to the boat.
    WAKE_PILOT_STUCK,
    WAKE_PILOT_MET, // Somebody that the package wants them to see: boat_calls_meet.
    WAKE_PILOT_HELD, // The package has something against it now.
    WAKE_PILOT_THERE, // Off the quay, or before a heavy sea.
} WakePilotEnd;
void wake_village_pilot_stop(WakeVillagePilot *pilot, WakePilotEnd end);
// Before a skip: where it ends now. False, and he says so, while somebody whom they are to meet is
// under way, since nobody knows where that will be.
bool wake_village_pilot_may_skip(WakeVillagePilot *pilot);
// Where he is going, or would, or NULL.
const BoatVisitorQuay *wake_village_pilot_to(const WakeVillagePilot *pilot);
// What he says on the radio now: true once, until the next use. In the villagers' language.
bool wake_village_pilot_says(WakeVillagePilot *pilot, char out[BOAT_RADIO_TEXT]);

#endif
