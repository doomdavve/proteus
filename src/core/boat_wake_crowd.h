#ifndef PROTEUS_BOAT_WAKE_CROWD_H
#define PROTEUS_BOAT_WAKE_CROWD_H

// The wakes of the many boats that nobody steers: the same waves as a player's (one recipe, in
// boat_wake_objects.c), for more boats than a room has slots. They lift hulls as any wave does.
// Only the solo world has them; the wire format of a room knows nothing of this.
//
// The boats move between frames, and the water is asked in between: a query takes the time it is
// for, so an authority and a client that borrow one crowd feel the same wave at the same tick.
#include "core/boat_wake_objects.h"

#define BOAT_CROWD_BOATS 70 // Those of a cast that are awake, then a world's own vessels.
#define BOAT_CROWD_PIECES 32 // Of one boat's wake; as BOAT_OBJECT_PER_BOAT.
#define BOAT_CROWD_SHORTEST 2.0f // Metres that a piece covers at least, however slow the boat.

typedef struct {
    BoatWakeObject pieces[BOAT_CROWD_PIECES];
    BoatVec2 low, high; // No piece is felt outside this. Meaningless without LIVE.
    BoatVec2 start; // Of the piece being laid.
    uint64_t started;
    float sum; // Of the crests since then.
    unsigned next, live, moves;
    bool under_way;
} BoatWakeCrowdBoat;

// Zero-initialize: a calm sea. Caller-owned, and borrowed by BoatWater.
typedef struct {
    BoatWakeCrowdBoat boats[BOAT_CROWD_BOATS];
    uint64_t tick; // Of 1/120 s, of the last advance.
} BoatWakeCrowd;

// On to TICK, which never goes back. What is older than BOAT_OBJECT_LIFE_TICKS is gone.
void boat_wake_crowd_advance(BoatWakeCrowd *crowd, uint64_t tick);
// BOAT's stern is at STERN now, and raises a crest of CREST metres; 0 lays nothing and ends the
// piece. At most once a tick. A stern that has leapt begins anew.
void boat_wake_crowd_move(BoatWakeCrowd *crowd, unsigned boat, BoatVec2 stern, float crest);
// Metres of crest behind a hull of LENGTH metres at SPEED metres a second.
float boat_wake_crowd_crest(float length, float speed);
BoatWakeObjectSample boat_wake_crowd_query(
    const BoatWakeCrowd *crowd, BoatVec2 position, double time);
// As boat_wake_objects_pack at TIME, for what reaches the square of HALF metres about CENTRE
// (simulation X/Z). At most MOST; returns how many.
int boat_wake_crowd_pack(const BoatWakeCrowd *crowd, BoatVec2 centre, float half, double time,
    float *origins, float *parameters, int most);

#endif
