#include "plugins/boat_music_scheduler.h"

#include <stdio.h>
#include <stdlib.h>

bool boat_music_scheduler_stage_bundle(BoatMusicScheduler *scheduler,
    const BoatPluginBundle *bundle, const char *bank, size_t bank_size,
    BoatPluginDiagnostic *diagnostic)
{
    if (!scheduler || !scheduler->initialized || !scheduler->started) {
        BoatPluginDiagnostic d = { .status = BOAT_PLUGIN_SCHEMA };
        snprintf(d.file, sizeof(d.file), "main.lua");
        snprintf(d.field, sizeof(d.field), "music");
        snprintf(d.message, sizeof(d.message), "package 'none': scheduler is not active");
        if (scheduler)
            scheduler->last_diagnostic = d;
        if (diagnostic)
            *diagnostic = d;
        return false;
    }
    BoatMusicPackage *candidate = calloc(1, sizeof(*candidate));
    if (!candidate) {
        BoatPluginDiagnostic d = { .status = BOAT_PLUGIN_MEMORY };
        snprintf(d.file, sizeof(d.file), "main.lua");
        snprintf(d.field, sizeof(d.field), "music");
        snprintf(d.message, sizeof(d.message), "out of memory staging music candidate");
        scheduler->last_diagnostic = d;
        if (diagnostic)
            *diagnostic = d;
        return false;
    }
    BoatPluginDiagnostic local = { 0 };
    BoatPluginStatus status = boat_music_package_decode(bundle, bank, bank_size, candidate, &local);
    if (status != BOAT_PLUGIN_OK) {
        free(candidate);
        scheduler->last_diagnostic = local;
        if (diagnostic)
            *diagnostic = local;
        if (!scheduler->commit_pending)
            boat_music_scheduler_discard(scheduler);
        return false;
    }
    bool ok = boat_music_scheduler_stage_package(scheduler, candidate, diagnostic);
    free(candidate);
    return ok;
}
