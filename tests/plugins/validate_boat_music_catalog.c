#include "core/boat_room_definition.h"
#include "plugins/boat_music_catalog.h"
#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin_catalog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MKDIR(path) mkdir(path, 0755)
#endif

static unsigned checks;

#define CHECK(test)                                                                                \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static bool write_text_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    if (!file)
        return false;
    size_t n = strlen(text);
    bool ok = fwrite(text, 1, n, file) == n && fclose(file) == 0;
    return ok;
}

static BoatPluginMusic *make_cached_music(const char *id, const char *cue, unsigned tag)
{
    BoatMusicPackage pkg = {
        .tempo_milli_bpm = 100000,
        .beats_per_bar = 4,
        .ticks_per_quarter = 96,
        .phrase_ticks = 768,
        .transition_ticks = 384,
        .default_mood = 0,
        .voice_count = 1,
        .part_count = 1,
        .mood_count = 2,
        .note_count = 4,
    };
    snprintf(pkg.id, sizeof(pkg.id), "%s", id);
    snprintf(pkg.name, sizeof(pkg.name), "Cached %u", tag);
    snprintf(pkg.cue, sizeof(pkg.cue), "%s", cue);
    snprintf(pkg.bank_id, sizeof(pkg.bank_id), "bank");
    pkg.voices[0] = (BoatMusicVoice) {
        .wave = BOAT_MUSIC_SINE, .attack_ms = 5, .release_ms = 40, .polyphony = 2
    };
    snprintf(pkg.voices[0].id, sizeof(pkg.voices[0].id), "lead");
    pkg.parts[0] = (BoatMusicPart) { .voice = 0 };
    snprintf(pkg.parts[0].id, sizeof(pkg.parts[0].id), "melody");
    const char *mood_names[2] = { "harbour", "open-water" };
    for (unsigned m = 0; m < 2; ++m) {
        snprintf(pkg.moods[m].id, sizeof(pkg.moods[m].id), "%s", mood_names[m]);
        pkg.moods[m].controls[0] = (BoatMusicControl) { .gain = 65535, .brightness = 65535 };
        pkg.moods[m].first_note = m * 2;
        pkg.moods[m].note_count = 2;
        pkg.notes[m * 2] = (BoatMusicNote) {
            .tick = 0, .duration = 192, .part = 0, .note = 60 + m * 2, .velocity = 80
        };
        pkg.notes[m * 2 + 1] = (BoatMusicNote) {
            .tick = 384, .duration = 192, .part = 0, .note = 64 + m * 2, .velocity = 80
        };
    }
    char bank[64];
    snprintf(bank, sizeof(bank), "{\"tag\":%u}", tag);
    boat_music_sha256_hex(bank, strlen(bank), pkg.bank_digest);
    BoatPluginDiagnostic diag = { 0 };
    if (!boat_music_package_compute_digest(&pkg, bank, strlen(bank), pkg.digest, &diag))
        return NULL;
    return boat_plugin_music_create(&pkg, bank, strlen(bank));
}

int main(void)
{
    BoatMusicPackage *pkg = calloc(1, sizeof(*pkg));
    CHECK(pkg != NULL);
    BoatPluginDiagnostic diag = { 0 };
    CHECK(boat_music_package_read("plugins/music-audition", pkg, &diag) == BOAT_PLUGIN_OK);

    BoatRoomMusicRef audition_ref = {
        .present = true,
        .version = BOAT_ROOM_MUSIC_VERSION,
        .package_id = "proteus.music-audition",
        .cue_id = "a-little-boat",
    };
    CHECK(boat_music_hex_to_raw(pkg->digest, audition_ref.sha256));
    free(pkg);

    BoatMusicCatalog catalog;
    boat_music_catalog_init(&catalog,
        &(BoatMusicCatalogConfig) {
            .plugins_dir = "plugins",
            .bundled = boat_plugin_catalog_table,
            .bundled_count = boat_plugin_catalog_count,
        });

    // 1. Absent reference -> NONE.
    BoatRoomMusicRef absent = { .present = false };
    BoatMusicCatalogResolution res = boat_music_catalog_resolve(&catalog, &absent);
    CHECK(res.status == BOAT_MUSIC_CATALOG_NONE && res.music == NULL);

    // 2. Unsupported version -> UNSUPPORTED_VERSION.
    BoatRoomMusicRef bad_ver = audition_ref;
    bad_ver.version = 2;
    res = boat_music_catalog_resolve(&catalog, &bad_ver);
    CHECK(res.status == BOAT_MUSIC_CATALOG_UNSUPPORTED_VERSION && res.music == NULL);

    // 3. Exact package_id + cue_id + sha256 resolves from installed plugins/music-audition.
    res = boat_music_catalog_resolve(&catalog, &audition_ref);
    CHECK(res.status == BOAT_MUSIC_CATALOG_RESOLVED && res.music != NULL);
    CHECK(!strcmp(res.music->package.id, "proteus.music-audition"));
    CHECK(!strcmp(res.music->package.cue, "a-little-boat"));
    uint8_t resolved_sha[32];
    CHECK(boat_music_hex_to_raw(res.music->package.digest, resolved_sha));
    CHECK(memcmp(resolved_sha, audition_ref.sha256, 32) == 0);
    boat_plugin_music_release(res.music);

    // 4. Cache hit resolves again cleanly.
    res = boat_music_catalog_resolve(&catalog, &audition_ref);
    CHECK(res.status == BOAT_MUSIC_CATALOG_RESOLVED && res.music != NULL);
    boat_plugin_music_release(res.music);

    // 5. Wrong SHA-256 -> HASH_MISMATCH.
    BoatRoomMusicRef wrong_hash = audition_ref;
    wrong_hash.sha256[0] ^= 0xffu;
    res = boat_music_catalog_resolve(&catalog, &wrong_hash);
    CHECK(res.status == BOAT_MUSIC_CATALOG_HASH_MISMATCH && res.music == NULL);

    // 6. Wrong cue_id -> CUE_MISMATCH.
    BoatRoomMusicRef wrong_cue = audition_ref;
    snprintf(wrong_cue.cue_id, sizeof(wrong_cue.cue_id), "other-cue");
    res = boat_music_catalog_resolve(&catalog, &wrong_cue);
    CHECK(res.status == BOAT_MUSIC_CATALOG_CUE_MISMATCH && res.music == NULL);

    // 7. Missing package (and non-music bundled package) -> MISSING_PACKAGE.
    BoatRoomMusicRef missing = audition_ref;
    snprintf(missing.package_id, sizeof(missing.package_id), "proteus.not-installed");
    res = boat_music_catalog_resolve(&catalog, &missing);
    CHECK(res.status == BOAT_MUSIC_CATALOG_MISSING_PACKAGE && res.music == NULL);
    snprintf(missing.package_id, sizeof(missing.package_id), "proteus.basin-free");
    res = boat_music_catalog_resolve(&catalog, &missing);
    CHECK(res.status == BOAT_MUSIC_CATALOG_MISSING_PACKAGE && res.music == NULL);

    // 8. Locally cached entry resolves and verifies cue/hash.
    BoatPluginMusic *cached = make_cached_music("test.cached-room", "harbour-theme", 99);
    CHECK(cached != NULL);
    CHECK(boat_music_catalog_register(&catalog, cached));
    BoatRoomMusicRef cached_ref = {
        .present = true,
        .version = BOAT_ROOM_MUSIC_VERSION,
        .package_id = "test.cached-room",
        .cue_id = "harbour-theme",
    };
    CHECK(boat_music_hex_to_raw(cached->package.digest, cached_ref.sha256));
    res = boat_music_catalog_resolve(&catalog, &cached_ref);
    CHECK(res.status == BOAT_MUSIC_CATALOG_RESOLVED && res.music == cached);
    boat_plugin_music_release(res.music);
    cached_ref.sha256[31] ^= 0x01u;
    res = boat_music_catalog_resolve(&catalog, &cached_ref);
    CHECK(res.status == BOAT_MUSIC_CATALOG_HASH_MISMATCH && res.music == NULL);
    boat_plugin_music_release(cached);

    boat_music_catalog_destroy(&catalog);

    // 9. Broken local directory package with music.define returns LOAD_FAILED cleanly.
    char root_dir[512], pkg_dir[600], manifest_path[640], lua_path[640];
    snprintf(root_dir, sizeof(root_dir), "%s/catalog-broken", BOAT_MUSIC_CATALOG_TEST_DIR);
    MKDIR(root_dir);
    snprintf(pkg_dir, sizeof(pkg_dir), "%s/bad-music", root_dir);
    MKDIR(pkg_dir);
    snprintf(manifest_path, sizeof(manifest_path), "%s/plugin.json", pkg_dir);
    snprintf(lua_path, sizeof(lua_path), "%s/main.lua", pkg_dir);
    CHECK(write_text_file(manifest_path,
        "{\"id\":\"test.broken-music\",\"name\":\"Broken\",\"api\":1,\"kind\":\"free\","
        "\"entry\":\"main.lua\",\"location\":\"outer\","
        "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1,"
        "\"assets\":[{\"id\":\"bank\",\"path\":\"missing.json\","
        "\"format\":\"proteus.synth-bank.v1\",\"bytes\":10,"
        "\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}]}"));
    CHECK(write_text_file(lua_path, "return { free = { version = 1 } }\n"));

    BoatMusicCatalog broken_catalog;
    boat_music_catalog_init(&broken_catalog, &(BoatMusicCatalogConfig) { .plugins_dir = root_dir });
    BoatRoomMusicRef broken_ref = {
        .present = true,
        .version = BOAT_ROOM_MUSIC_VERSION,
        .package_id = "test.broken-music",
        .cue_id = "broken",
        .sha256 = { 1 },
    };
    res = boat_music_catalog_resolve(&broken_catalog, &broken_ref);
    CHECK(res.status == BOAT_MUSIC_CATALOG_LOAD_FAILED && res.music == NULL);
    boat_music_catalog_destroy(&broken_catalog);

    printf("boat_music_catalog: %u checks passed\n", checks);
    return 0;
}
