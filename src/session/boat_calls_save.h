#ifndef PROTEUS_BOAT_CALLS_SAVE_H
#define PROTEUS_BOAT_CALLS_SAVE_H

// What the people of a world remember, in a file that keeps itself up to date.
#include "session/boat_calls.h"

typedef struct {
    char path[1100]; // "" keeps nothing.
    unsigned kept; // CALLS->changes in the file.
    bool failed; // The last write; reported once.
} BoatCallsSave;

// Start CALLS like boat_calls_start, with what PATH (boat_world_file), or else its backup, holds.
// PATH may be NULL or "". A file that is damaged, or that the package cannot take over, is set
// aside.
bool boat_calls_open(BoatCallsSave *save, BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, const char *path, BoatPluginDiagnostic *diagnostic);
// Write what is new, if anything. Something is new only when a call begins, a row is chosen or the
// boat jumps with a parcel, so this may follow every update.
void boat_calls_keep(BoatCallsSave *save, const BoatCalls *calls);

#endif
