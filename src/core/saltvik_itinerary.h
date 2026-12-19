#ifndef PROTEUS_SALTVIK_ITINERARY_H
#define PROTEUS_SALTVIK_ITINERARY_H

#include "core/boat_clock.h"

// The registered service reserves these departure slots. Both stops are on its 22 m circle.
// Far uses two semicircles. Near uses three equal arcs with no dwell at the second join.
enum {
    SALTVIK_TRIPS = 120,
    SALTVIK_DEPART = 48 * BOAT_TICK_HZ,
    SALTVIK_PERIOD = 120 * BOAT_TICK_HZ,
    SALTVIK_FAR_ARC = 2765,
    SALTVIK_NEAR_ARC = 1950,
    SALTVIK_FAR_SHORT = 1320,
    SALTVIK_FAR_LONG = 1680,
    SALTVIK_NEAR_SHORT = 600,
    SALTVIK_NEAR_LONG = 1140
};

typedef enum { SALTVIK_NONE, SALTVIK_FAR, SALTVIK_NEAR } SaltvikGround;

typedef struct {
    SaltvikGround ground; // NONE stays tied up for the whole slot.
    unsigned dwell_ticks; // Stop after the first arc.
} SaltvikTrip;

typedef struct {
    SaltvikTrip slots[SALTVIK_TRIPS];
} SaltvikItinerary;

#endif
