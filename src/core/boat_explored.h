#ifndef PROTEUS_BOAT_EXPLORED_H
#define PROTEUS_BOAT_EXPLORED_H

// What the player has seen of a world: a grid over its chart, simulation X/Z. Data only.
#include "core/boat_types.h"

#include <stdbool.h>
#include <stddef.h>

#define BOAT_EXPLORED_SIDE 256 // Most cells along either side.
#define BOAT_EXPLORED_SIGHT 800.0f // Metres seen all round from a boat.
#define BOAT_EXPLORED_BYTES (28 + BOAT_EXPLORED_SIDE * BOAT_EXPLORED_SIDE / 8) // Largest record.

typedef struct {
    float x, z, cell; // The lowest corner, and metres along a cell.
    int columns, rows;
    unsigned count; // Cells seen.
    bool looked;
    BoatVec2 last; // Where the boat last looked from.
    unsigned char seen[BOAT_EXPLORED_SIDE * BOAT_EXPLORED_SIDE / 8];
} BoatExplored;

// Nothing seen of EXTENT. False, leaving a grid in which nothing can be seen, when it is empty.
bool boat_explored_init(BoatExplored *explored, BoatRect extent);
// Look round from POSITION. True when that showed something new.
bool boat_explored_look(BoatExplored *explored, BoatVec2 position);
bool boat_explored_seen(const BoatExplored *explored, BoatVec2 position);
// A record of at most BOAT_EXPLORED_BYTES; 0 when CAPACITY is too small.
size_t boat_explored_encode(const BoatExplored *explored, unsigned char *bytes, size_t capacity);
// Add what a record has seen. The record's grid may differ: a world drawn anew keeps what still
// lies in it. False, changing nothing, when the record is damaged.
bool boat_explored_decode(BoatExplored *explored, const unsigned char *bytes, size_t size);

#endif
