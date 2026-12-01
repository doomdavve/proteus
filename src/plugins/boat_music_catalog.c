#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#endif
#include "plugins/boat_music_catalog.h"

#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin_io.h"
#include "plugins/boat_plugin_revision.h"
#include "plugins/boat_plugin_wire.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(__EMSCRIPTEN__)
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#endif

static bool sha256_nonzero(const uint8_t sha256[32])
{
    for (size_t i = 0; i < 32; ++i)
        if (sha256[i] != 0)
            return true;
    return false;
}

static void set_detail(BoatMusicCatalogResolution *out, const char *text)
{
    if (!text)
        out->detail[0] = 0;
    else
        snprintf(out->detail, sizeof(out->detail), "%s", text);
}

static BoatMusicCatalogStatus match_entry(const BoatPluginMusic *entry, const BoatRoomMusicRef *ref)
{
    if (strcmp(entry->package.id, ref->package_id) != 0)
        return BOAT_MUSIC_CATALOG_MISSING_PACKAGE;
    if (strcmp(entry->package.cue, ref->cue_id) != 0)
        return BOAT_MUSIC_CATALOG_CUE_MISMATCH;
    unsigned char raw[32];
    if (!boat_music_hex_to_raw(entry->package.digest, raw)
        || memcmp(raw, ref->sha256, sizeof(raw)) != 0)
        return BOAT_MUSIC_CATALOG_HASH_MISMATCH;
    return BOAT_MUSIC_CATALOG_RESOLVED;
}

void boat_music_catalog_init(BoatMusicCatalog *catalog, const BoatMusicCatalogConfig *config)
{
    if (!catalog)
        return;
    memset(catalog, 0, sizeof(*catalog));
    if (!config)
        return;
    if (config->plugins_dir && config->plugins_dir[0])
        snprintf(catalog->plugins_dir, sizeof(catalog->plugins_dir), "%s", config->plugins_dir);
    catalog->bundled = config->bundled;
    catalog->bundled_count = config->bundled_count;
}

void boat_music_catalog_destroy(BoatMusicCatalog *catalog)
{
    if (!catalog)
        return;
    for (unsigned i = 0; i < catalog->entry_count; ++i) {
        boat_plugin_music_release(catalog->entries[i]);
        catalog->entries[i] = NULL;
    }
    catalog->entry_count = 0;
    catalog->bundled = NULL;
    catalog->bundled_count = 0;
    catalog->plugins_dir[0] = 0;
}

bool boat_music_catalog_register(BoatMusicCatalog *catalog, const BoatPluginMusic *music)
{
    if (!catalog || !music || !music->package.id[0] || !music->package.cue[0])
        return false;
    for (unsigned i = 0; i < catalog->entry_count; ++i) {
        const BoatPluginMusic *existing = catalog->entries[i];
        if (!strcmp(existing->package.id, music->package.id)
            && !strcmp(existing->package.cue, music->package.cue)
            && !strcmp(existing->package.digest, music->package.digest))
            return true;
    }
    BoatPluginMusic *retained = boat_plugin_music_retain((BoatPluginMusic *)music);
    if (!retained)
        return false;
    if (catalog->entry_count >= BOAT_MUSIC_CATALOG_CACHE_MAX) {
        boat_plugin_music_release(catalog->entries[0]);
        memmove(&catalog->entries[0], &catalog->entries[1],
            (BOAT_MUSIC_CATALOG_CACHE_MAX - 1) * sizeof(catalog->entries[0]));
        catalog->entry_count = BOAT_MUSIC_CATALOG_CACHE_MAX - 1;
    }
    catalog->entries[catalog->entry_count++] = retained;
    return true;
}

typedef struct {
    bool saw_hash_mismatch;
    bool saw_cue_mismatch;
    bool saw_load_failed;
    char detail[192];
} ScanState;

static void record_mismatch(ScanState *state, BoatMusicCatalogStatus status, const char *detail)
{
    if (status == BOAT_MUSIC_CATALOG_HASH_MISMATCH && !state->saw_hash_mismatch) {
        state->saw_hash_mismatch = true;
        snprintf(state->detail, sizeof(state->detail), "%s", detail);
    } else if (status == BOAT_MUSIC_CATALOG_CUE_MISMATCH && !state->saw_hash_mismatch
        && !state->saw_cue_mismatch) {
        state->saw_cue_mismatch = true;
        snprintf(state->detail, sizeof(state->detail), "%s", detail);
    } else if (status == BOAT_MUSIC_CATALOG_LOAD_FAILED && !state->saw_hash_mismatch
        && !state->saw_cue_mismatch && !state->saw_load_failed) {
        state->saw_load_failed = true;
        snprintf(state->detail, sizeof(state->detail), "%s", detail);
    }
}

static bool check_bundled(BoatMusicCatalog *catalog, const BoatRoomMusicRef *ref, ScanState *state,
    BoatPluginMusic **resolved)
{
    *resolved = NULL;
    if (!catalog->bundled || !catalog->bundled_count)
        return false;
    for (unsigned i = 0; i < catalog->bundled_count; ++i) {
        const BoatPluginCatalogEntry *entry = &catalog->bundled[i];
        if (!entry->id || strcmp(entry->id, ref->package_id) != 0 || !entry->wire
            || !entry->wire_size)
            continue;
        BoatPluginDecoded *decoded = malloc(sizeof(*decoded));
        if (!decoded) {
            record_mismatch(
                state, BOAT_MUSIC_CATALOG_LOAD_FAILED, "out of memory decoding bundled package");
            continue;
        }
        BoatPluginDiagnostic diagnostic = { 0 };
        BoatPluginRevision revision = { 0 };
        bool ok = boat_plugin_wire_decode(entry->wire, entry->wire_size, decoded, &diagnostic);
        if (ok && decoded->has_music)
            ok = boat_plugin_decoded_revision(decoded, &revision, &diagnostic);
        bool has_music = ok && decoded->has_music && revision.has_music && revision.music;
        free(decoded);
        if (!ok) {
            boat_plugin_revision_release(&revision);
            record_mismatch(state, BOAT_MUSIC_CATALOG_LOAD_FAILED,
                diagnostic.message[0] ? diagnostic.message : "bundled catalog decode failed");
            continue;
        }
        if (!has_music) {
            boat_plugin_revision_release(&revision);
            continue;
        }
        (void)boat_music_catalog_register(catalog, revision.music);
        BoatMusicCatalogStatus status = match_entry(revision.music, ref);
        if (status == BOAT_MUSIC_CATALOG_RESOLVED) {
            *resolved = boat_plugin_music_retain(revision.music);
            boat_plugin_revision_release(&revision);
            return *resolved != NULL;
        }
        record_mismatch(state, status,
            status == BOAT_MUSIC_CATALOG_CUE_MISMATCH
                ? "installed bundled package cue does not match room"
                : "installed bundled package SHA-256 does not match room");
        boat_plugin_revision_release(&revision);
    }
    return false;
}

#if !defined(__EMSCRIPTEN__)
static bool read_manifest_bytes(const char *directory, char *out, size_t capacity, size_t *out_size)
{
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/plugin.json", directory);
    if (n < 0 || (size_t)n >= sizeof(path))
        return false;
#ifdef _WIN32
    DWORD dir_attrs = GetFileAttributesA(directory);
    if (dir_attrs == INVALID_FILE_ATTRIBUTES || !(dir_attrs & FILE_ATTRIBUTE_DIRECTORY)
        || (dir_attrs & FILE_ATTRIBUTE_REPARSE_POINT))
        return false;
    DWORD attrs = GetFileAttributesA(path);
    if (attrs == INVALID_FILE_ATTRIBUTES
        || (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return false;
    FILE *file = fopen(path, "rb");
#else
    int folder = open(directory, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (folder < 0)
        return false;
    int fd = openat(folder, "plugin.json", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    close(folder);
    if (fd < 0)
        return false;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return false;
    }
    FILE *file = fdopen(fd, "rb");
    if (!file)
        close(fd);
#endif
    if (!file)
        return false;
    size_t total = fread(out, 1, capacity, file);
    char extra;
    bool over = total == capacity && fread(&extra, 1, 1, file) == 1;
    bool err = ferror(file) != 0;
    fclose(file);
    if (over || err || !total)
        return false;
    *out_size = total;
    return true;
}

static bool try_directory(BoatMusicCatalog *catalog, const char *subdir,
    const BoatRoomMusicRef *ref, ScanState *state, BoatPluginMusic **resolved)
{
    char manifest_buf[BOAT_PLUGIN_MANIFEST_MAX];
    size_t manifest_size = 0;
    if (!read_manifest_bytes(subdir, manifest_buf, sizeof(manifest_buf), &manifest_size))
        return false;
    BoatPluginManifest manifest;
    BoatPluginDiagnostic diag = { 0 };
    if (boat_plugin_parse_manifest(manifest_buf, manifest_size, NULL, &manifest, &diag)
        != BOAT_PLUGIN_OK)
        return false;
    if (!manifest.music_define || strcmp(manifest.id, ref->package_id) != 0)
        return false;

    BoatPluginFiles *files = malloc(sizeof(*files));
    BoatMusicPackage *pkg = calloc(1, sizeof(*pkg));
    if (!files || !pkg) {
        free(files);
        free(pkg);
        record_mismatch(state, BOAT_MUSIC_CATALOG_LOAD_FAILED,
            "not enough memory to load installed music package");
        return false;
    }
    BoatPluginStatus status = boat_plugin_read(subdir, NULL, files, &diag);
    if (status == BOAT_PLUGIN_OK) {
        status = boat_plugin_parse_manifest(
            files->manifest, files->manifest_size, NULL, &manifest, &diag);
    }
    if (status == BOAT_PLUGIN_OK) {
        BoatPluginBundle bundle = boat_plugin_bundle(files);
        status = boat_music_package_decode_manifest(
            &manifest, &bundle, files->asset, files->asset_size, pkg, &diag);
    }
    BoatPluginMusic *loaded = NULL;
    if (status == BOAT_PLUGIN_OK) {
        loaded = boat_plugin_music_create(pkg, files->asset, files->asset_size);
        if (!loaded)
            status = BOAT_PLUGIN_MEMORY;
    }
    free(pkg);
    free(files);
    if (status != BOAT_PLUGIN_OK || !loaded) {
        record_mismatch(state, BOAT_MUSIC_CATALOG_LOAD_FAILED,
            diag.message[0] ? diag.message : "installed music package failed validation");
        return false;
    }
    (void)boat_music_catalog_register(catalog, loaded);
    BoatMusicCatalogStatus match = match_entry(loaded, ref);
    if (match == BOAT_MUSIC_CATALOG_RESOLVED) {
        *resolved = loaded; // Caller inherits the creation reference.
        return true;
    }
    record_mismatch(state, match,
        match == BOAT_MUSIC_CATALOG_CUE_MISMATCH ? "installed package cue does not match room"
                                                 : "installed package SHA-256 does not match room");
    boat_plugin_music_release(loaded);
    return false;
}

static bool scan_plugins_dir(BoatMusicCatalog *catalog, const BoatRoomMusicRef *ref,
    ScanState *state, BoatPluginMusic **resolved)
{
    *resolved = NULL;
    if (!catalog->plugins_dir[0])
        return false;
#ifdef _WIN32
    char pattern[600];
    int pn = snprintf(pattern, sizeof(pattern), "%s\\*", catalog->plugins_dir);
    if (pn < 0 || (size_t)pn >= sizeof(pattern))
        return false;
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA(pattern, &fd);
    if (find == INVALID_HANDLE_VALUE)
        return false;
    bool found = false;
    do {
        if (fd.cFileName[0] == '.' || fd.cFileName[0] == '_')
            continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            continue;
        char subdir[1024];
        int sn = snprintf(subdir, sizeof(subdir), "%s/%s", catalog->plugins_dir, fd.cFileName);
        if (sn > 0 && (size_t)sn < sizeof(subdir)
            && try_directory(catalog, subdir, ref, state, resolved)) {
            found = true;
            break;
        }
    } while (FindNextFileA(find, &fd));
    FindClose(find);
    return found;
#else
    DIR *dir = opendir(catalog->plugins_dir);
    if (!dir)
        return false;
    bool found = false;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (ent->d_name[0] == '.' || ent->d_name[0] == '_')
            continue;
        char subdir[1024];
        int sn = snprintf(subdir, sizeof(subdir), "%s/%s", catalog->plugins_dir, ent->d_name);
        if (sn <= 0 || (size_t)sn >= sizeof(subdir))
            continue;
        struct stat st;
        if (lstat(subdir, &st) != 0 || !S_ISDIR(st.st_mode))
            continue;
        if (try_directory(catalog, subdir, ref, state, resolved)) {
            found = true;
            break;
        }
    }
    closedir(dir);
    return found;
#endif
}
#endif

BoatMusicCatalogResolution boat_music_catalog_resolve(
    BoatMusicCatalog *catalog, const BoatRoomMusicRef *ref)
{
    BoatMusicCatalogResolution out = { .status = BOAT_MUSIC_CATALOG_NONE };
    if (!ref || !ref->present) {
        set_detail(&out, "room has no music reference");
        return out;
    }
    if (ref->version != BOAT_ROOM_MUSIC_VERSION) {
        out.status = BOAT_MUSIC_CATALOG_UNSUPPORTED_VERSION;
        snprintf(out.detail, sizeof(out.detail), "unsupported room music ref version %u",
            (unsigned)ref->version);
        return out;
    }
    if (!boat_music_id_valid(ref->package_id, sizeof(ref->package_id))
        || !boat_music_id_valid(ref->cue_id, sizeof(ref->cue_id)) || !sha256_nonzero(ref->sha256)) {
        out.status = BOAT_MUSIC_CATALOG_LOAD_FAILED;
        set_detail(&out, "malformed room music reference");
        return out;
    }
    if (!catalog) {
        out.status = BOAT_MUSIC_CATALOG_MISSING_PACKAGE;
        set_detail(&out, "no local music catalog configured");
        return out;
    }

    ScanState state = { 0 };
    for (unsigned i = 0; i < catalog->entry_count; ++i) {
        BoatPluginMusic *entry = catalog->entries[i];
        if (!entry)
            continue;
        BoatMusicCatalogStatus status = match_entry(entry, ref);
        if (status == BOAT_MUSIC_CATALOG_RESOLVED) {
            out.status = BOAT_MUSIC_CATALOG_RESOLVED;
            out.music = boat_plugin_music_retain(entry);
            snprintf(out.detail, sizeof(out.detail), "resolved %s (%s) from local cache",
                ref->package_id, ref->cue_id);
            return out;
        }
        if (status != BOAT_MUSIC_CATALOG_MISSING_PACKAGE) {
            record_mismatch(&state, status,
                status == BOAT_MUSIC_CATALOG_CUE_MISMATCH
                    ? "cached package cue does not match room"
                    : "cached package SHA-256 does not match room");
        }
    }

    BoatPluginMusic *resolved = NULL;
    if (check_bundled(catalog, ref, &state, &resolved)) {
        out.status = BOAT_MUSIC_CATALOG_RESOLVED;
        out.music = resolved;
        snprintf(out.detail, sizeof(out.detail), "resolved %s (%s) from bundled catalog",
            ref->package_id, ref->cue_id);
        return out;
    }

#if !defined(__EMSCRIPTEN__)
    if (scan_plugins_dir(catalog, ref, &state, &resolved)) {
        out.status = BOAT_MUSIC_CATALOG_RESOLVED;
        out.music = resolved;
        snprintf(out.detail, sizeof(out.detail), "resolved %s (%s) from installed plugins",
            ref->package_id, ref->cue_id);
        return out;
    }
#endif

    if (state.saw_hash_mismatch) {
        out.status = BOAT_MUSIC_CATALOG_HASH_MISMATCH;
        set_detail(&out, state.detail);
    } else if (state.saw_cue_mismatch) {
        out.status = BOAT_MUSIC_CATALOG_CUE_MISMATCH;
        set_detail(&out, state.detail);
    } else if (state.saw_load_failed) {
        out.status = BOAT_MUSIC_CATALOG_LOAD_FAILED;
        set_detail(&out, state.detail);
    } else {
        out.status = BOAT_MUSIC_CATALOG_MISSING_PACKAGE;
        snprintf(out.detail, sizeof(out.detail), "music package %s is not installed locally",
            ref->package_id);
    }
    return out;
}

const char *boat_music_catalog_status_name(BoatMusicCatalogStatus status)
{
    switch (status) {
    case BOAT_MUSIC_CATALOG_NONE:
        return "none";
    case BOAT_MUSIC_CATALOG_RESOLVED:
        return "resolved";
    case BOAT_MUSIC_CATALOG_UNSUPPORTED_VERSION:
        return "unsupported_version";
    case BOAT_MUSIC_CATALOG_MISSING_PACKAGE:
        return "missing_package";
    case BOAT_MUSIC_CATALOG_CUE_MISMATCH:
        return "cue_mismatch";
    case BOAT_MUSIC_CATALOG_HASH_MISMATCH:
        return "hash_mismatch";
    case BOAT_MUSIC_CATALOG_LOAD_FAILED:
        return "load_failed";
    default:
        return "unknown";
    }
}
