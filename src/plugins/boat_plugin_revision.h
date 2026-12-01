#ifndef PROTEUS_BOAT_PLUGIN_REVISION_H
#define PROTEUS_BOAT_PLUGIN_REVISION_H

// Plugin data: one immutable definition revision.
#include "plugins/boat_music_data.h"
#include "plugins/boat_plugin.h"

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
    char source[BOAT_PLUGIN_SOURCE_MAX];
    size_t source_size;
    // AM3.1: retained revisions hold an immutable ref-counted music/asset reference rather than
    // duplicating 8 KiB banks and 4096-note scores across all ten revision slots.
    bool has_music;
    BoatPluginMusic *music;
    unsigned number; // 1 for the launch revision, then one more for each staged definition.
} BoatPluginRevision;

static inline void boat_plugin_revision_release(BoatPluginRevision *revision)
{
    if (!revision)
        return;
    boat_plugin_music_release(revision->music);
    revision->music = NULL;
    revision->has_music = false;
}

static inline void boat_plugin_revision_copy_music(
    BoatPluginRevision *destination, const BoatPluginRevision *source)
{
    BoatPluginMusic *next = boat_plugin_music_retain(source->music);
    boat_plugin_music_release(destination->music);
    destination->music = next;
    destination->has_music = source->has_music;
}

#endif
