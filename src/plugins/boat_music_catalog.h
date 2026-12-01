#ifndef PROTEUS_BOAT_MUSIC_CATALOG_H
#define PROTEUS_BOAT_MUSIC_CATALOG_H

// AM3.4: local-only room music resolver. Matches BoatRoomMusicRef against locally cached/loaded
// BoatPluginMusic entries, optional bundled catalog entries, and (on native) installed package
// directories under plugins/. Never performs remote network downloads.
#include "core/boat_room_definition.h"
#include "plugins/boat_music_data.h"
#include "plugins/boat_plugin_catalog.h"

#include <stdbool.h>
#include <stddef.h>

enum {
    BOAT_MUSIC_CATALOG_CACHE_MAX = 16,
};

typedef enum {
    BOAT_MUSIC_CATALOG_NONE = 0, // Room reference has present == false.
    BOAT_MUSIC_CATALOG_RESOLVED, // Exact package_id + cue_id + sha256 match resolved.
    BOAT_MUSIC_CATALOG_UNSUPPORTED_VERSION, // Room reference version != 1.
    BOAT_MUSIC_CATALOG_MISSING_PACKAGE, // No local/installed music package with package_id.
    BOAT_MUSIC_CATALOG_CUE_MISMATCH, // Package exists locally, but its cue_id differs.
    BOAT_MUSIC_CATALOG_HASH_MISMATCH, // Package + cue match, but sha256 differs.
    BOAT_MUSIC_CATALOG_LOAD_FAILED, // Matching package directory failed local load/validation.
} BoatMusicCatalogStatus;

typedef struct {
    const char *plugins_dir; // Native scan root (e.g. "plugins"); NULL or "" skips directory scan.
    const BoatPluginCatalogEntry *bundled; // Optional bundled catalog table; NULL for none.
    unsigned bundled_count;
} BoatMusicCatalogConfig;

typedef struct {
    char plugins_dir[512];
    const BoatPluginCatalogEntry *bundled;
    unsigned bundled_count;
    BoatPluginMusic *entries[BOAT_MUSIC_CATALOG_CACHE_MAX];
    unsigned entry_count;
} BoatMusicCatalog;

typedef struct {
    BoatMusicCatalogStatus status;
    // Retained for caller on RESOLVED (release with boat_plugin_music_release), else NULL.
    BoatPluginMusic *music;
    char detail[192];
} BoatMusicCatalogResolution;

void boat_music_catalog_init(BoatMusicCatalog *catalog, const BoatMusicCatalogConfig *config);
void boat_music_catalog_destroy(BoatMusicCatalog *catalog);

// Register a locally loaded/cached music asset (retained by the catalog).
bool boat_music_catalog_register(BoatMusicCatalog *catalog, const BoatPluginMusic *music);

// Resolve REF against local cache, optional bundled catalog, and (native) plugins_dir.
// Never downloads remote assets. Caller must release result.music if non-NULL.
BoatMusicCatalogResolution boat_music_catalog_resolve(
    BoatMusicCatalog *catalog, const BoatRoomMusicRef *ref);

const char *boat_music_catalog_status_name(BoatMusicCatalogStatus status);

#endif
