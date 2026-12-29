#ifndef PROTEUS_BOAT_HOUR_H
#define PROTEUS_BOAT_HOUR_H

// The hour that the light shows, when it is not that of the world's own clock: it goes over to a
// wished one and stays there, and later goes back to the clock. The clock itself runs on.
#include <stdbool.h>

// Going back in time by this much looks better than going round the clock. Hours.
#define BOAT_HOUR_BACK 6

typedef struct {
    bool held;
    float hour; // 0 to 24, while HELD.
    float over; // Seconds that the change takes.
} BoatHourWish;

// Zero is the clock's own hour. The first wish that is followed is there at once: nobody saw what
// was before.
typedef struct {
    BoatHourWish wish;
    bool followed;
    double since; // Seconds of the clock when the wish came.
    double from, way; // The hour shown then, and the hours to go; unwrapped.
} BoatHourHold;

// The hours to add to CLOCK, the world's unwrapped hour at TIME seconds, for what is to be shown.
double boat_hour_follow(BoatHourHold *hold, BoatHourWish wish, double clock, double time);

#endif
