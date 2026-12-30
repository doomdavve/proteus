#include "session/boat_calls_save.h"

#include "platform/boat_file.h"

#include <stdio.h>
#include <string.h>

static unsigned char bytes[BOAT_CALLS_BYTES];

static bool load(BoatCalls *calls, const char *path)
{
    size_t size = 0;
    return boat_file_read(path, bytes, sizeof(bytes), &size)
        && boat_calls_decode(calls, bytes, size);
}

bool boat_calls_open(BoatCallsSave *save, BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, const char *path, bool story, BoatPluginDiagnostic *diagnostic)
{
    *save = (BoatCallsSave) { 0 };
    if (!boat_calls_start(calls, revision, world, diagnostic))
        return false;
    snprintf(save->path, sizeof(save->path), "%s", path ? path : "");
    if (save->path[0] && !load(calls, save->path)) {
        char backup[1200];
        snprintf(backup, sizeof(backup), "%s.bak", save->path);
        if (boat_file_exists(save->path) && boat_file_set_aside(save->path, ".rejected"))
            fprintf(stderr, "Favours %s could not be read; set aside.\n", save->path);
        if (load(calls, backup))
            ++calls->changes; // Not in the file yet.
    }
    calls->rescue = story;
    boat_calls_begin(calls);
    return true;
}

void boat_calls_keep(BoatCallsSave *save, const BoatCalls *calls)
{
    if (!save->path[0] || calls->changes == save->kept)
        return;
    save->kept = calls->changes; // A failed write waits for the next change.
    const size_t size = boat_calls_encode(calls, bytes, sizeof(bytes));
    const bool ok = size && boat_file_write_save(save->path, bytes, size);
    if (!ok && !save->failed)
        fprintf(stderr, "Could not write favours %s\n", save->path);
    save->failed = !ok;
}
