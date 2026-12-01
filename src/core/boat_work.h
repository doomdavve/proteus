#ifndef PROTEUS_BOAT_WORK_H
#define PROTEUS_BOAT_WORK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// A deterministic work budget, independent of the clock. One unit is about one cheap
// step of an inner loop; whoever spends states what its operations cost in units. Work is spent
// before it is done: once a spend is refused nothing more is granted, and the caller stops and
// unwinds.
typedef struct {
    uint64_t limit, used;
    bool over;
    char stage[24], item[40]; // What the refused spend was for.
} BoatWork;

// Grant UNITS for ITEM of STAGE. A NULL WORK grants everything.
static inline bool boat_work_spend(
    BoatWork *work, uint64_t units, const char *stage, const char *item)
{
    if (!work)
        return true;
    if (work->over)
        return false;
    if (units <= work->limit - work->used) {
        work->used += units;
        return true;
    }
    work->over = true;
    size_t n = 0;
    for (; stage[n] && n + 1 < sizeof(work->stage); ++n)
        work->stage[n] = stage[n];
    work->stage[n] = 0;
    for (n = 0; item[n] && n + 1 < sizeof(work->item); ++n)
        work->item[n] = item[n];
    work->item[n] = 0;
    return false;
}

static inline bool boat_work_over(const BoatWork *work) { return work && work->over; }

#endif
