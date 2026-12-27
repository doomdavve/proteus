#ifndef PROTEUS_COAST_PLACE_H
#define PROTEUS_COAST_PLACE_H

#include "worldgen/coast.h"

// An accepted coast as a world uses it: turned so that the boat starts with open water ahead.
typedef struct {
    CoastGrid grid;
    int32_t side, cells;
    int32_t turns; // Clockwise quarter turns from the coast.
    int32_t spawn; // The water cell before the spawn's village or marina.
    int32_t role, site; // Whose it is: a CoastRole, and its place in roles[role].
    int32_t run; // Clear cells ahead of the spawn, towards higher rows.
    int32_t *height, *clear_m; // As in the coast, turned.
    uint8_t
        *reachable; // Water of the crop joined to the spawn, as the terrain's triangles join it.
    int32_t reachable_count;
    CoastSites roles[COAST_ROLES]; // Turned.
} CoastPlace;

// Free with coast_place_free, which accepts a zeroed place. COAST_DONE with SPAWN -1 when no
// village or marina on the largest water has a clear run; the arrays are NULL then. Failure leaves
// PLACE zeroed.
CoastStatus coast_place(const Coast *coast, CoastPlace *place);
void coast_place_free(CoastPlace *place);

#endif
