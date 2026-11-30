#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#endif
#include "plugins/boat_music_package.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <sys/stat.h>
#include <unistd.h>
#endif

static const char BANK[]
    = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\",\"wave\":"
      "\"triangle\",\"attack_ms\":16,\"release_ms\":250,\"polyphony\":2}]}";
static const char SOURCE[]
    = "return { free={version=1}, music={version=1,cue='theme',bank='instruments',"
      "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
      "parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
      "{id='harbour',controls={{part='lead',gain=.5,brightness=.25}},"
      "notes={{tick=0,duration=96,part='lead',note=60,velocity=80}}},"
      "{id='open-water',controls={{part='lead',gain=.5,brightness=.75}},"
      "notes={{tick=0,duration=48,part='lead',note=60,velocity=80},"
      "{tick=192,duration=48,part='lead',note=64,velocity=80}}}}}}";
static char manifest[4096];
static unsigned checks;
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

static void make_manifest(const char *bank, const char *digest)
{
    snprintf(manifest, sizeof(manifest),
        "{\"id\":\"example.test\",\"name\":\"Test\",\"api\":1,\"kind\":\"free\",\"entry\":\"main."
        "lua\","
        "\"location\":\"outer\",\"capabilities\":[\"free.define\",\"music.define\"],\"state_"
        "version\":1,"
        "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\",\"format\":\"proteus.synth-"
        "bank.v1\","
        "\"bytes\":%zu,\"sha256\":\"%s\"}]}",
        strlen(bank), digest);
}
static BoatPluginStatus decode(
    const char *source, const char *bank, BoatMusicPackage *out, BoatPluginDiagnostic *d)
{
    BoatPluginBundle bundle = { .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = source,
        .source_size = strlen(source) };
    return boat_music_package_decode(&bundle, bank, strlen(bank), out, d);
}
static bool replace(
    char *out, size_t capacity, const char *source, const char *needle, const char *replacement)
{
    const char *at = strstr(source, needle);
    if (!at)
        return false;
    size_t before = (size_t)(at - source), after = strlen(at + strlen(needle)),
           insert = strlen(replacement);
    if (before + insert + after >= capacity)
        return false;
    memcpy(out, source, before);
    memcpy(out + before, replacement, insert);
    memcpy(out + before + insert, at + strlen(needle), after + 1);
    return true;
}
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
static bool write_file(const char *directory, const char *name, const char *text)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", directory, name);
    FILE *file = fopen(path, "wb");
    if (!file)
        return false;
    bool ok = fwrite(text, 1, strlen(text), file) == strlen(text);
    return fclose(file) == 0 && ok;
}
static bool acquisition(void)
{
    char directory[] = "/tmp/proteus-music-package-XXXXXX";
    CHECK(mkdtemp(directory) != NULL);
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    CHECK(write_file(directory, "plugin.json", manifest));
    CHECK(write_file(directory, "main.lua", SOURCE));
    CHECK(write_file(directory, "bank.json", BANK));
    BoatMusicPackage *p = malloc(sizeof(*p)), *before = malloc(sizeof(*p));
    CHECK(p && before);
    BoatPluginDiagnostic d;
    CHECK(boat_music_package_read(directory, p, &d) == BOAT_PLUGIN_OK);
    *before = *p;
    char bank[512], real[512], source[512], definition[512];
    snprintf(bank, sizeof(bank), "%s/bank.json", directory);
    snprintf(real, sizeof(real), "%s/real.json", directory);
    snprintf(source, sizeof(source), "%s/main.lua", directory);
    snprintf(definition, sizeof(definition), "%s/plugin.json", directory);
    CHECK(rename(bank, real) == 0);
    CHECK(symlink("real.json", bank) == 0);
    CHECK(boat_music_package_read(directory, p, &d) == BOAT_PLUGIN_IO);
    CHECK(!memcmp(p, before, sizeof(*p)));
    CHECK(unlink(bank) == 0);
    CHECK(mkfifo(bank, 0600) == 0);
    CHECK(boat_music_package_read(directory, p, &d) == BOAT_PLUGIN_IO);
    CHECK(!memcmp(p, before, sizeof(*p)));
    CHECK(unlink(bank) == 0 && unlink(real) == 0);
    CHECK(unlink(source) == 0 && unlink(definition) == 0 && rmdir(directory) == 0);
    free(before);
    free(p);
    return true;
}
#endif
static bool run(void)
{
    BoatMusicPackage *p = malloc(sizeof(*p)), *before = malloc(sizeof(*p));
    CHECK(p && before);
    BoatPluginDiagnostic d;
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    CHECK(decode(SOURCE, BANK, p, &d) == BOAT_PLUGIN_OK);
    CHECK(d.cost.leaked_bytes == 0);
    CHECK(p->note_count == 3 && p->mood_count == 2 && p->parts[0].voice == 0);
    // Independently generated with Python hashlib over sorted compact JSON and digest envelope.
    CHECK(!strcmp(p->digest, "2681b539f62dcf70006e0640abf5a907096384b3921017fb534361f80fa9b66f"));
    char canonical[2048];
    size_t size = boat_music_package_canonical(p, canonical, sizeof(canonical));
    CHECK(size > 0 && size == strlen(canonical));
    CHECK(size == boat_music_package_canonical(p, NULL, 0));
    char tiny[3] = { 'x', 'x', 'x' };
    CHECK(boat_music_package_canonical(p, tiny, sizeof(tiny)) == size && tiny[2] == 0);
    // SHA-256 padding boundaries: exact bank lengths 183..192, i.e. 55..64 mod64.
    static const char *const vectors[][2] = {
        { "5edcbab86adc4c228393e9e93503562fe16e20756d82e38a4eb71fa17ed2bbd8",
            "dbf83bd50ce3d79d9719dfab4b1e0c568465ca11e707f96d02e68fb3f12b3b16" },
        { "ee20a22305c5154d21f34cdb072922a5ea8e1443a10ba29391f2ca90eefa35c2",
            "18fb8d7a4c015953ed776ac61423ccad9a53c4bacd8d0f99b78cc178565cdbe8" },
        { "7a88327e0b4078dbc027cc05b1cc99830bd3ae51d83935336567854a5bf753ef",
            "b97a5fdffdb65870bd2e0c974bb05c4669425a09436e39559342eaff2a75f5f4" },
        { "06ef701a76ab80db4a511939e8b34de2b092b1d24cd4c21447993cb5e6a91089",
            "6d0a65b2dd34e5602a37729d2a536a5d3683064e1fd48b29f0a152f8b07da3be" },
        { "50ffc584a6dc59f1924d407fffaeb72efc5aef07a7486d8e9781899f289321c8",
            "1cc2b07ad93c44b8589c94ef52c6c04318725c47644d89ef4a80855c9f925df5" },
        { "be6875a76f92a90edab862878dc0e899036e78e032d7125528d2558ff360fa1c",
            "084505da58be4bb89e92d6a9cdb98a727e374a56199bc32ee664436b39fed941" },
        { "055fefd65652dc944fecf2939fcd95253a607b094eb54f59d68d123c861b4ba2",
            "b4cb61561a46f72eddfc0e9015f4bf9f425ac61afc3ce94f5f72518fcd70d080" },
        { "ce6c7354d0309d3547a54aa647728b62ccfd1b4fc019aa3b8b3d5ff3d97dff3f",
            "981be73ae5b6b6fdac42d87a0d31b8f32048fa0bb79b40bfd1113dc837efe0ad" },
        { "33a156f55c3072b5ab619a3eb87a9a4484c6634456da8707e35b2b70fd02278b",
            "633ba32c7c8ca14bcc1f6ecd7ee9ecd6761e0dbb3e73a5aaab04c3ce1d3e5bfa" },
        { "86e377d6d8a623fc41d43d598d4ac6c0817a1a4f3ee50552b737e2f85c1f7d93",
            "2c100b2653f6b8efec2ae28695ff4279170d95a3d9a2ed173137a9e4d36e63c8" },
    };
    for (unsigned i = 0; i < 10; i++) {
        char padded[256];
        size_t n = strlen(BANK);
        memcpy(padded, BANK, n);
        memset(padded + n, ' ', 51 + i);
        padded[n + 51 + i] = 0;
        make_manifest(padded, vectors[i][0]);
        CHECK(decode(SOURCE, padded, p, &d) == BOAT_PLUGIN_OK);
        CHECK(!strcmp(p->digest, vectors[i][1]));
    }
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    CHECK(decode(SOURCE, BANK, p, &d) == BOAT_PLUGIN_OK);
    *before = *p;
    char source[8192];
    const char *old[] = { "tick=192", "note=64", "gain=.5", "voice='keys'", "duration=96",
        "cue='theme'", "phrase_ticks=1536" };
    const char *bad[] = { "tick=-1", "note=128", "gain=0/0", "voice='missing'", "duration=0",
        "cue='theme',unknown=true", "phrase_ticks=12672" };
    for (unsigned i = 0; i < sizeof(old) / sizeof(old[0]); i++) {
        CHECK(replace(source, sizeof(source), SOURCE, old[i], bad[i]));
        CHECK(decode(source, BANK, p, &d) == BOAT_PLUGIN_SCHEMA);
        CHECK(!memcmp(p, before, sizeof(*p)));
        CHECK(d.file[0] && d.field[0]);
    }
    CHECK(decode("while true do end", BANK, p, &d) == BOAT_PLUGIN_BUDGET);
    CHECK(d.cost.leaked_bytes == 0);
    CHECK(decode("return io.open('forbidden')", BANK, p, &d) == BOAT_PLUGIN_RUNTIME);
    CHECK(d.cost.leaked_bytes == 0);
    CHECK(decode("local x={} for i=1,100000 do x[i]=string.rep('x',1024) end return x", BANK, p, &d)
        == BOAT_PLUGIN_MEMORY);
    CHECK(d.cost.leaked_bytes == 0);
    char bank[1024];
    CHECK(replace(bank, sizeof(bank), BANK, "\"version\":1", "\"version\":1,\"version\":1"));
    make_manifest(bank, "7c3824f5905e0ee58e06f54abb703dbdfe45652670a862397a13eb923dfc4c62");
    CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(replace(bank, sizeof(bank), BANK, "\"version\":1", "\"version\":1,\"extra\":1"));
    make_manifest(bank, "ab076b89f4a44ba667e1a36542a2cff1e47169ee132887a197367d4b1901fda5");
    CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(replace(bank, sizeof(bank), BANK, "\"version\":1", "\"version\":1,\"\\u0076ersion\":1"));
    make_manifest(bank, "9ee309f03eb761471b620c0c0a1786b65e3cbccd4c82397c13e1b32c3b701384");
    CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
    // Each mood alone fits one voice; a late harbour release collides with the next mood.
    CHECK(replace(bank, sizeof(bank), BANK, "\"polyphony\":2", "\"polyphony\":1"));
    char longer[1024];
    CHECK(replace(longer, sizeof(longer), bank, "\"release_ms\":250", "\"release_ms\":2000"));
    make_manifest(longer, "d16db14d9f37aba19a9ec2245467efc9265b5f3b6b9e6be89d2f08e9d4ab9857");
    CHECK(replace(source, sizeof(source), SOURCE, "tick=0,duration=96", "tick=1530,duration=6"));
    CHECK(decode(source, longer, p, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "polyphony") != NULL);
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    manifest[strlen(manifest) - 5] = '0';
    CHECK(decode(SOURCE, BANK, p, &d) != BOAT_PLUGIN_OK);
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    char saved[4096];
    snprintf(saved, sizeof(saved), "%s", manifest);
    CHECK(replace(manifest, sizeof(manifest), saved, "bank.json", "con.json"));
    CHECK(decode(SOURCE, BANK, p, &d) == BOAT_PLUGIN_MANIFEST);
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    snprintf(saved, sizeof(saved), "%s", manifest);
    CHECK(replace(manifest, sizeof(manifest), saved, "\"id\":\"example.test\"",
        "\"id\":\"example.test\",\"\\u0069d\":\"other\""));
    CHECK(decode(SOURCE, BANK, p, &d) == BOAT_PLUGIN_MANIFEST);
    CHECK(!memcmp(p, before, sizeof(*p)));
    // Music request command validation against the decoded package's cue and moods.
    BoatPluginObjective objective = { .generation = 3, .rng = 1, .music_control_enabled = true };
    objective.command_count = 1;
    snprintf(objective.commands[0].kind, sizeof(objective.commands[0].kind), "music.request");
    snprintf(objective.commands[0].cue, sizeof(objective.commands[0].cue), "%s", p->cue);
    snprintf(objective.commands[0].mood, sizeof(objective.commands[0].mood), "open-water");
    objective.commands[0].generation = 3;
    CHECK(boat_music_package_check_objective(p, &objective, &d) == BOAT_PLUGIN_OK);
    snprintf(objective.commands[0].mood, sizeof(objective.commands[0].mood), "unknown-mood");
    CHECK(boat_music_package_check_objective(p, &objective, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.file, "main.lua") && !strcmp(d.field, "commands[1].mood"));
    snprintf(objective.commands[0].cue, sizeof(objective.commands[0].cue), "wrong-cue");
    snprintf(objective.commands[0].mood, sizeof(objective.commands[0].mood), "harbour");
    CHECK(boat_music_package_check_objective(p, &objective, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.file, "main.lua") && !strcmp(d.field, "commands[1].cue"));
    objective.music_control_enabled = false;
    CHECK(boat_music_package_check_objective(p, &objective, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(!strcmp(d.file, "main.lua") && !strcmp(d.field, "commands[1]"));
    free(before);
    free(p);
    return true;
}
int main(int argc, char **argv)
{
    if (!run())
        return 1;
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (!acquisition())
        return 1;
#endif
    if (argc > 1) {
        BoatMusicPackage *p = malloc(sizeof(*p));
        BoatPluginDiagnostic d;
        if (!p)
            return 1;
        BoatPluginStatus status = boat_music_package_read(argv[1], p, &d);
        if (status != BOAT_PLUGIN_OK) {
            fprintf(stderr, "%s:%s: %s (%s)\n", d.file, d.field, d.message,
                boat_plugin_status_name(status));
            free(p);
            return 1;
        }
        printf("fixture=%s notes=%u moods=%u digest=%s\n", argv[1], p->note_count, p->mood_count,
            p->digest);
        free(p);
    }
    printf("music package: %u checks passed\n", checks);
    return 0;
}
