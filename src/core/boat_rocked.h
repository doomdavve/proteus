#ifndef PROTEUS_BOAT_ROCKED_H
#define PROTEUS_BOAT_ROCKED_H

// Whom the player's own wake reaches: the people and boats of a cast that it rocks, and those that
// the player went by without rocking them. What they think of it is for the package to say.
#include "core/boat_cast.h"
#include "core/boat_wake_objects.h"

#define BOAT_ROCKED_CREST .3f // Metres of wave that somebody minds.
#define BOAT_ROCKED_REACH                                                                          \
    35.0f // Metres off that the player goes by them; a wave gets about as far.
#define BOAT_ROCKED_SPEED 1.5f // Metres a second that count as going by.
#define BOAT_ROCKED_WAIT 18.0f // Seconds after which no wave can come any more.
#define BOAT_ROCKED_CROSS 6.0f // Seconds that they are cross.
#define BOAT_ROCKED_NEWS 32 // At once; the others are told the next time.

typedef struct {
    bool met, rocked;
    float since; // Seconds since the player was near, or the wave there.
    float cross; // Seconds left.
} BoatRockedOne;

typedef struct {
    const char *id; // Borrowed from the cast.
    bool rocked; // Or spared.
} BoatRockedNews;

// Zero-initialize.
typedef struct {
    const BoatCast *cast;
    double time;
    BoatRockedOne people[BOAT_CAST_PEOPLE], boats[BOAT_CAST_BOATS];
    short aboard[BOAT_CAST_PEOPLE]; // Which of the boats each of the people is in, or -1.
} BoatRocked;

// Up to TIME, with the player at POSITION making SPEED, whose waves are the first emitter's of
// WAKES. Tells VIEW who is cross. Each is in NEWS once each time the player comes by. Those aboard
// a boat go with the boat, and those aboard the player's own never mind. Time that goes back, or
// leaps, begins anew. Returns how many are in NEWS.
unsigned boat_rocked_update(BoatRocked *rocked, BoatCastView *view, const BoatWakeObjects *wakes,
    BoatVec2 position, float speed, double time, BoatRockedNews news[BOAT_ROCKED_NEWS]);

#endif
