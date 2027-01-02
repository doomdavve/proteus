#ifndef PROTEUS_BOAT_PILOT_H
#define PROTEUS_BOAT_PILOT_H

// Somebody else at the wheel: the way over water that the player has sailed, and the helm for each
// tick of it. Depends only on its input, so the boat behaves the same however fast the ticks come.
#include "core/boat.h"
#include "core/boat_explored.h"
#include "core/boat_quay.h"

#define BOAT_PILOT_POINTS 512
#define BOAT_PILOT_WIDE 12.0f // Metres of room that it prefers...
#define BOAT_PILOT_TIGHT 4.0f // ...and does with, where the player has been through.
#define BOAT_PILOT_HAUL 40.0f // Most seconds of being hauled out of a berth.
#define BOAT_PILOT_WILD .4f // Of the open sea's swell: from here on it is not for him...
#define BOAT_PILOT_CALM .2f // ...until it is less than this again.
#define BOAT_PILOT_LEAD 2.5f // Seconds at normal speed before time speeds up.

typedef struct {
    float cost;
    int cell;
} BoatPilotReach;

typedef struct {
    bool active;
    const BoatWorld *world; // Borrowed, as is KNOWN.
    const BoatExplored *known;
    // By cell of KNOWN, owned: the room there is, the swell that comes in, and after a survey the
    // cheapest way from it.
    unsigned char *room, *sea;
    float *cost;
    int *from;
    BoatPilotReach *heap;
    int heap_size, heap_room;
    BoatVec2 surveyed; // Where from.

    BoatVec2 track[BOAT_PILOT_POINTS];
    float along[BOAT_PILOT_POINTS]; // Metres to each point.
    unsigned count;
    float length, done; // Metres; DONE only grows.
    float until; // Metres to where he hands over, before a heavy sea or a meeting, or LENGTH.
    bool meets; // A meeting.
    float cruise, hull; // Metres a second, and half the boat's length.
    float usual; // Of its cruise, what the water here allows.
    // Keeping clear of others: metres to starboard of the track, wished for and now, and how much
    // of its speed it keeps.
    float aside, side, pace;
    float off; // Radians off its course, for a steep sea.
    float look; // Metres that it looks ahead along the track.
    float heavy; // Seconds until the last of those counts as past.
    double looked; // When it last looked out.
    const BoatHandling *handling; // Borrowed.
    float haul; // Seconds left of being hauled out of a berth, from and to where.
    BoatVec2 haul_from, haul_to;
    float haul_heading;
    float backing; // Simulated seconds that it goes astern yet, off something it ran into.
    float patience; // How long it will do so next time.
    BoatVec2 held; // Where it was when it last got on, by any direction...
    float pushing; // ...and for how long it has not.
    double waited; // Simulated seconds since it got anywhere.
    float mark;

    // How fast time goes.
    float wanted; // Seconds that the crossing should take.
    float rate; // Simulated seconds for each real one.
    float swell; // Of late, as a part of BOAT_PILOT_WILD.
    double tick_ms; // What one tick costs, smoothed.
    double real, simulated;
    float fastest;
} BoatPilot;

// Zeroed memory first. False when memory runs out or there is no grid.
bool boat_pilot_open(BoatPilot *pilot, const BoatWorld *world, const BoatExplored *known);
void boat_pilot_close(BoatPilot *pilot);
// Find the ways over known water from POSITION to everywhere.
bool boat_pilot_survey(BoatPilot *pilot, BoatVec2 position);
// Off QUAY, where a boat can turn in to it.
BoatVec2 boat_pilot_gate(
    const BoatVisitorQuay *quay, const BoatWorld *world, const BoatHandling *handling, double time);
// Whether the last survey came to GATE, a point off a quay, or close by.
bool boat_pilot_reaches(const BoatPilot *pilot, BoatVec2 gate);
// Lay the track from there to GATE, or as near as there is room, without setting out. False when
// there is no way.
bool boat_pilot_lay(BoatPilot *pilot, BoatVec2 gate);
// Set out along it with a boat HULL metres long that HANDLING sails, at up to CRUISE m/s.
void boat_pilot_start(BoatPilot *pilot, const Boat *boat, const BoatHandling *handling,
    float cruise, float hull, double time);
// Between frames, after SECONDS: while there is no room to turn, the boat is hauled out by the pin
// in HANDLING that also ties it up, and turned the right way. True as long as that lasts.
bool boat_pilot_haul(BoatPilot *pilot, const Boat *boat, BoatHandling *handling, double seconds);
void boat_pilot_stop(BoatPilot *pilot);
// Hand over where the track comes within RADIUS of POSITION, if that is still ahead and before
// anything else. It may be told under way.
void boat_pilot_meet(BoatPilot *pilot, BoatVec2 position, float radius);
float boat_pilot_left(const BoatPilot *pilot); // Metres, until the quay or a handover.
// Whether the track that is laid, or sailed, is the player's before its end.
bool boat_pilot_hands_over(const BoatPilot *pilot);
// Where he does, or lies off the quay, and the way the boat then points.
BoatVec2 boat_pilot_end(const BoatPilot *pilot, float *heading);
// How much of the open sea's swell comes in at POSITION, 0..1.
float boat_pilot_swell(const BoatPilot *pilot, BoatVec2 position);
// It lies there: tying up, or the heavy sea, is the player's.
bool boat_pilot_there(const BoatPilot *pilot, const Boat *boat);
// It has got nowhere for a minute of simulated time.
bool boat_pilot_stuck(const BoatPilot *pilot);
// The helm for the tick that ends at TIME.
BoatInput boat_pilot_helm(BoatPilot *pilot, const Boat *boat, double time);
// Before a frame of SECONDS: the rate to run it at. BUDGET_MS bounds the time spent on ticks, and
// MOST is how many a frame can take.
float boat_pilot_rate(BoatPilot *pilot, double seconds, double budget_ms, unsigned most);
// After it: TICKS took PHYSICS_MS.
void boat_pilot_note(BoatPilot *pilot, double seconds, unsigned ticks, double physics_ms);

#endif
