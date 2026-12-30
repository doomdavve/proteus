#ifndef PROTEUS_BOAT_PLUGIN_CATALOG_H
#define PROTEUS_BOAT_PLUGIN_CATALOG_H

// PD1: the bundled package catalog. src/plugins/boat_plugin_catalog_gen.c evaluates each package at
// build time, runs the same validation as staging and embeds the decoded definition. Runtime
// sessions open an entry without a Lua VM. The generated table lives in this library.
#include "plugins/boat_plugin_revision.h"

typedef struct {
    const char *id;
    const char *name;
    const char *kind; // Manifest spelling: voyage, free, course or race.
    const char *location;
    const unsigned char *wire; // BoatPluginDecoded after evaluation and full validation.
    size_t wire_size;
    uint64_t digest; // Gameplay digest of the decoded definition.
    const BoatPluginTextFile *texts; // By language, in the manifest's order; checked.
    unsigned text_count;
} BoatPluginCatalogEntry;

extern const BoatPluginCatalogEntry boat_plugin_catalog_table[];
extern const unsigned boat_plugin_catalog_count;

// Bundled defaults. A missing default is a build failure, never a launch-time fallback.
#define BOAT_PLUGIN_DEFAULT_BASIN_FREE "proteus.basin-free"
#define BOAT_PLUGIN_DEFAULT_ARCHIPELAGO_FREE "proteus.archipelago-free"
#define BOAT_PLUGIN_DEFAULT_OUTER_VOYAGE "proteus.langedrag"
#define BOAT_PLUGIN_DEFAULT_RACE "proteus.river-sprint"
#define BOAT_PLUGIN_DEFAULT_BASIN_COURSE "proteus.time-trial"
#define BOAT_PLUGIN_DEFAULT_MATCH "proteus.deathmatch"
#define BOAT_PLUGIN_DEFAULT_OUTER_WORK "proteus.outer-work"
#define BOAT_PLUGIN_DEFAULT_BASIN_WORK "proteus.basin-work"

const BoatPluginCatalogEntry *boat_plugin_catalog_at(unsigned index);
const BoatPluginCatalogEntry *boat_plugin_catalog_find(const char *id);
// KIND's default for LOCATION, or NULL. FREE uses the basin, outer or archipelago package; VOYAGE
// the outer voyage; COURSE the basin time trial; RACE the river sprint on the outer map.
const BoatPluginCatalogEntry *boat_plugin_catalog_default(
    BoatPluginKind kind, const char *location);
// LOCATION's bundled work package: the basin reference fixture or the outer job, or NULL. This
// is the cargo sandbox's default only; boat_plugin_catalog_default never returns these.
const BoatPluginCatalogEntry *boat_plugin_catalog_work_default(const char *location);
// Decode ENTRY into a typed revision with no Lua and no map sweep. The catalog generator already
// validated it against the compiled maps; this is the same receipt, decoded in this build.
bool boat_plugin_catalog_decode(const BoatPluginCatalogEntry *entry, BoatPluginRevision *revision,
    BoatPluginDiagnostic *diagnostic);
// Give REVISION, decoded from ENTRY, its texts in LANGUAGE. A decode gives those of the first one.
// False, changing nothing, when ENTRY has no such language.
bool boat_plugin_catalog_language(
    const BoatPluginCatalogEntry *entry, BoatPluginRevision *revision, const char *language);

#endif
