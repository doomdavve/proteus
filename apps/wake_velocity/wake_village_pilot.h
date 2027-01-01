#ifndef WAKE_VILLAGE_PILOT_H
#define WAKE_VILLAGE_PILOT_H

// Pip at the wheel in HALVFEM (docs/PIP_TAKES_THE_WHEEL_PLAN.md): the water that the player has
// sailed, which villages he can therefore steer to, and which of them comes next. The steering is
// boat_pilot's. No drawing or input.
#include "core/boat_pilot.h"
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
    float offer; // Seconds that the offer still stands.
    BoatLocalScript script; // His helm, for a local authority.
} WakeVillagePilot;

// EXTENT is the chart's. PATH keeps the water (boat_chart_open_sailed); "" keeps nothing. With
// EVERYWHERE he knows all of it, for a trial. False when memory runs out.
bool wake_village_pilot_open(WakeVillagePilot *pilot, const BoatCalls *calls,
    const BoatWorld *world, BoatRect extent, const char *path, bool everywhere, double now);
void wake_village_pilot_close(WakeVillagePilot *pilot);
// Each frame: he watches where the boat goes, and thinks about the way when it is tied up or when
// the player has the chart OPEN. SECONDS is real time, NOW the clock of the file.
void wake_village_pilot_watch(WakeVillagePilot *pilot, const Boat *boat,
    const BoatHandling *handling, bool chart_open, float seconds, double time, double now);
// Another village that he knows the way to. False when there is none.
bool wake_village_pilot_next(WakeVillagePilot *pilot, const BoatHandling *handling, double time);
// By its name, for a trial.
bool wake_village_pilot_pick(
    WakeVillagePilot *pilot, const char *place, const BoatHandling *handling, double time);
// Set out from where the boat is, with a hull LENGTH metres long. False when there is no way.
bool wake_village_pilot_go(WakeVillagePilot *pilot, const Boat *boat, const BoatHandling *handling,
    float length, double time);
// HERE: at the quay, and not because the player took the wheel. Then there is nothing to offer.
void wake_village_pilot_stop(WakeVillagePilot *pilot, bool here);
// Where he is going, or would, or NULL.
const BoatVisitorQuay *wake_village_pilot_to(const WakeVillagePilot *pilot);
// The line for the HUD; false when there is nothing to say.
bool wake_village_pilot_label(const WakeVillagePilot *pilot, char *out, size_t size);

#endif
