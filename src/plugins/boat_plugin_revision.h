#ifndef PROTEUS_BOAT_PLUGIN_REVISION_H
#define PROTEUS_BOAT_PLUGIN_REVISION_H

// Plugin data: one immutable definition revision.
#include "plugins/boat_music_data.h"
#include "plugins/boat_plugin.h"
#include "plugins/boat_plugin_texts.h"

typedef struct BoatPluginText BoatPluginText; // Reference-counted bytes.

typedef struct {
    BoatPluginManifest manifest; // Canonical copy; the kind-specific record repeats it.
    // Exactly one record is live, selected by MANIFEST.kind. A union keeps ten retained
    // revisions (each with a possible scene) inside the fixed native owner budget.
    union {
        BoatPluginVoyage voyage;
        BoatPluginRace race; // Used instead of VOYAGE by a race host.
        BoatPluginFree free; // Used by a free-boating host.
        BoatPluginCourse course; // Used by a time-trial host.
        BoatPluginMatch match; // Used by a room authority.
    };
    // The source is immutable and shared by every copy of a revision, and takes the memory that it
    // needs. NULL or "" with SIZE 0 when the revision keeps none.
    BoatPluginText *text;
    const char *source; // In TEXT.
    size_t source_size;
    BoatPluginTexts *texts; // In the player's language; shared as the source is. NULL: none.
    // AM3.1: retained revisions hold an immutable ref-counted music/asset reference rather than
    // duplicating 8 KiB banks and 4096-note scores across all ten revision slots.
    bool has_music;
    BoatPluginMusic *music;
    unsigned number; // 1 for the launch revision, then one more for each staged definition.
} BoatPluginRevision;

// Zero-initialize a revision before its first use, and release it before decoding into it again: a
// decode starts from nothing. An ordinary assignment copies the references without counting them.

// Keep a copy of SIZE bytes, and only of those. False without memory, changing nothing.
bool boat_plugin_revision_set_source(BoatPluginRevision *revision, const char *source, size_t size);
// Count one more owner of what REVISION refers to, for a struct that is about to be assigned.
void boat_plugin_revision_retain(const BoatPluginRevision *revision);
// Drop the source, the texts, the music and a free package's cast. The rest of the revision holds
// no references. NULL is allowed.
void boat_plugin_revision_release(BoatPluginRevision *revision);
// DESTINATION lets go of its own source, texts, music and cast and shares SOURCE's. For a free
// package the rest of its record is the caller's to copy, over the cast too.
void boat_plugin_revision_share(BoatPluginRevision *destination, const BoatPluginRevision *source);

#endif
