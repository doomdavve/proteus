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
    CHECK(p->transition_ticks == BOAT_MUSIC_DEFAULT_TRANSITION_TICKS);
    CHECK(boat_music_package_validate(p, &d) == BOAT_PLUGIN_OK);
    // Independently generated with Python hashlib over sorted compact JSON and digest envelope.
    CHECK(!strcmp(p->digest, "440412e3f5353477a683c2180223d1a452c3dc3ed75084f433fbc97e92130c91"));
    char canonical[2048];
    size_t size = boat_music_package_canonical(p, canonical, sizeof(canonical));
    CHECK(size > 0 && size == strlen(canonical));
    CHECK(strstr(canonical, "\"transition_ticks\":384") != NULL);
    CHECK(size == boat_music_package_canonical(p, NULL, 0));
    char tiny[3] = { 'x', 'x', 'x' };
    CHECK(boat_music_package_canonical(p, tiny, sizeof(tiny)) == size && tiny[2] == 0);
    // SHA-256 padding boundaries: exact bank lengths 183..192, i.e. 55..64 mod64.
    static const char *const vectors[][2] = {
        { "5edcbab86adc4c228393e9e93503562fe16e20756d82e38a4eb71fa17ed2bbd8",
            "d16f78a4ae1e6386c777ff983c70e913e71a2bf67543c38089354f2a9fca09f4" },
        { "ee20a22305c5154d21f34cdb072922a5ea8e1443a10ba29391f2ca90eefa35c2",
            "3a926f268f09fd08ec1f7e969008fd84c562cbbeb61a6bb38c62a70cc10f256d" },
        { "7a88327e0b4078dbc027cc05b1cc99830bd3ae51d83935336567854a5bf753ef",
            "814a6040c8cdb42e3a96337da94ac94070d3b950e885e653d3e4da9c7b844829" },
        { "06ef701a76ab80db4a511939e8b34de2b092b1d24cd4c21447993cb5e6a91089",
            "00acbed31d512bcb4a4d72243a29e56113ea87569e064fa55d5a2ee2c4631e6c" },
        { "50ffc584a6dc59f1924d407fffaeb72efc5aef07a7486d8e9781899f289321c8",
            "f1bebccf250f23f7e16e50f67df648b5be88dc6c5e52916a0f6428aeddae2b89" },
        { "be6875a76f92a90edab862878dc0e899036e78e032d7125528d2558ff360fa1c",
            "8ff7658607beac67a791e7389207ce3b93d1c0d07d9a0f158e97519bec12b117" },
        { "055fefd65652dc944fecf2939fcd95253a607b094eb54f59d68d123c861b4ba2",
            "d51d5f964775e5bad76a340200583f5738bb486ca313636b4e60590e5ec2561a" },
        { "ce6c7354d0309d3547a54aa647728b62ccfd1b4fc019aa3b8b3d5ff3d97dff3f",
            "4e531dddc99636e78217a2a19db6272881f7a9a3ab543bc4df4f156a5637ceab" },
        { "33a156f55c3072b5ab619a3eb87a9a4484c6634456da8707e35b2b70fd02278b",
            "f5be01b593d6f07d813cfe20450f1a2bbe52364ce4163cd6aa05f4e92a430097" },
        { "86e377d6d8a623fc41d43d598d4ac6c0817a1a4f3ee50552b737e2f85c1f7d93",
            "e0ad6a3644580e0d14b85eccc22093d3d4855eb699a09a849ab5307883d6bc95" },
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
    // Explicit transition_ticks: valid divisors alter identity; invalid values fail schema.
    make_manifest(BANK, "4d6dd56e8658345f985e3fd950122d491a19b944a88522f3536895d610fc454f");
    CHECK(replace(source, sizeof(source), SOURCE, "phrase_ticks=1536,",
        "phrase_ticks=1536,transition_ticks=768,"));
    CHECK(decode(source, BANK, p, &d) == BOAT_PLUGIN_OK);
    CHECK(p->transition_ticks == 768 && strcmp(p->digest, before->digest) != 0);
    CHECK(replace(source, sizeof(source), SOURCE, "phrase_ticks=1536,",
        "phrase_ticks=1536,transition_ticks=1536,"));
    CHECK(decode(source, BANK, p, &d) == BOAT_PLUGIN_OK && p->transition_ticks == 1536);
    *p = *before;
    const char *bad_grid[]
        = { "transition_ticks=0,", "transition_ticks=383,", "transition_ticks=500,",
              "transition_ticks=1152,", "transition_ticks=1920,", "transition_ticks=false," };
    for (unsigned i = 0; i < sizeof(bad_grid) / sizeof(bad_grid[0]); i++) {
        char replacement[128];
        snprintf(replacement, sizeof(replacement), "phrase_ticks=1536,%s", bad_grid[i]);
        CHECK(replace(source, sizeof(source), SOURCE, "phrase_ticks=1536,", replacement));
        CHECK(decode(source, BANK, p, &d) == BOAT_PLUGIN_SCHEMA);
        CHECK(!strcmp(d.file, "main.lua") && !strcmp(d.field, "music.transition_ticks"));
        CHECK(!memcmp(p, before, sizeof(*p)));
    }
    // Grid-aware cross-mood polyphony: each mood fits 1 voice, and whole-phrase grid passes,
    // but a sustained note crossing the 384-tick grid collides with the second mood at tick 384.
    CHECK(replace(bank, sizeof(bank), BANK, "\"polyphony\":2", "\"polyphony\":1"));
    make_manifest(bank, "2ca3fd6235e8b1add4e815b74ac7f675e4fac9eed389c47366ddc55eb55359fc");
    const char *cross_grid_base
        = "return { free={version=1}, music={version=1,cue='theme',bank='instruments',"
          "tempo_milli_bpm=100000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=1536,"
          "transition_ticks=1536,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
          "{id='harbour',controls={{part='lead',gain=.5,brightness=.25}},"
          "notes={{tick=0,duration=768,part='lead',note=60,velocity=80}}},"
          "{id='open-water',controls={{part='lead',gain=.5,brightness=.75}},"
          "notes={{tick=384,duration=96,part='lead',note=64,velocity=80}}}}}}";
    CHECK(decode(cross_grid_base, bank, p, &d) == BOAT_PLUGIN_OK);
    CHECK(replace(
        source, sizeof(source), cross_grid_base, "transition_ticks=1536", "transition_ticks=384"));
    CHECK(decode(source, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "polyphony") != NULL);
    // Late release crossing a 384-tick transition boundary also collides on polyphony=1.
    char longer[1024];
    CHECK(replace(longer, sizeof(longer), bank, "\"release_ms\":250", "\"release_ms\":2000"));
    make_manifest(longer, "d16db14d9f37aba19a9ec2245467efc9265b5f3b6b9e6be89d2f08e9d4ab9857");
    CHECK(replace(source, sizeof(source), cross_grid_base,
        "transition_ticks=1536,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
        "{id='harbour',controls={{part='lead',gain=.5,brightness=.25}},"
        "notes={{tick=0,duration=768,part='lead',note=60,velocity=80}}}",
        "transition_ticks=384,parts={{id='lead',voice='keys'}},default_mood='harbour',moods={"
        "{id='harbour',controls={{part='lead',gain=.5,brightness=.25}},"
        "notes={{tick=378,duration=6,part='lead',note=60,velocity=80}}}"));
    CHECK(decode(source, longer, p, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "polyphony") != NULL);
    // Also check wraparound collision across phrase_ticks boundary.
    CHECK(replace(source, sizeof(source), SOURCE, "tick=0,duration=96", "tick=1530,duration=6"));
    CHECK(decode(source, longer, p, &d) == BOAT_PLUGIN_SCHEMA);
    CHECK(strstr(d.message, "polyphony") != NULL);
    // Validate direct structural check catches bad transition_ticks.
    *p = *before;
    p->transition_ticks = 500;
    CHECK(boat_music_package_validate(p, &d) == BOAT_PLUGIN_SCHEMA);
    *p = *before;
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

    // All 13 new host-owned voice names decode with standard envelope bounds and distinct digests.
    static const struct {
        const char *name;
        BoatMusicWave wave;
        unsigned attack_ms;
        unsigned release_ms;
        unsigned polyphony;
    } new_voices[] = {
        { "juno-pad", BOAT_MUSIC_JUNO_PAD, 4, 10, 4 },
        { "juno-strings", BOAT_MUSIC_JUNO_STRINGS, 80, 450, 4 },
        { "sh101-bass", BOAT_MUSIC_SH101_BASS, 6, 80, 1 },
        { "synth-pluck", BOAT_MUSIC_SYNTH_PLUCK, 5, 160, 3 },
        { "analog-lead", BOAT_MUSIC_ANALOG_LEAD, 10, 120, 2 },
        { "analog-brass", BOAT_MUSIC_ANALOG_BRASS, 45, 220, 3 },
        { "sub-bass", BOAT_MUSIC_SUB_BASS, 8, 90, 1 },
        { "fm-epiano", BOAT_MUSIC_FM_EPIANO, 6, 300, 4 },
        { "fm-bell", BOAT_MUSIC_FM_BELL, 4, 800, 3 },
        { "fm-bass", BOAT_MUSIC_FM_BASS, 5, 70, 1 },
        { "warm-organ", BOAT_MUSIC_WARM_ORGAN, 12, 110, 4 },
        { "drum-kit", BOAT_MUSIC_DRUM_KIT, 4, 180, 4 },
        { "punch-kick", BOAT_MUSIC_PUNCH_KICK, 500, 2000, 2 },
    };
    CHECK(!boat_music_wave_is_valid((BoatMusicWave)-1));
    CHECK(!boat_music_wave_is_valid(BOAT_MUSIC_WAVE_COUNT));
    for (int w = BOAT_MUSIC_SINE; w <= BOAT_MUSIC_SQUARE; w++) {
        CHECK(boat_music_wave_is_valid((BoatMusicWave)w));
        CHECK(!boat_music_wave_is_boating_ref((BoatMusicWave)w));
    }
    char prev_digest[65] = { 0 };
    for (unsigned i = 0; i < sizeof(new_voices) / sizeof(new_voices[0]); i++) {
        char sha[65], recomputed[65];
        snprintf(bank, sizeof(bank),
            "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\","
            "\"wave\":\"%s\",\"attack_ms\":%u,\"release_ms\":%u,\"polyphony\":%u}]}",
            new_voices[i].name, new_voices[i].attack_ms, new_voices[i].release_ms,
            new_voices[i].polyphony);
        boat_music_sha256_hex(bank, strlen(bank), sha);
        make_manifest(bank, sha);
        CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_OK);
        CHECK(p->voices[0].wave == new_voices[i].wave);
        CHECK(boat_music_wave_is_valid(p->voices[0].wave));
        CHECK(!boat_music_wave_is_boating_ref(p->voices[0].wave));
        CHECK(boat_music_package_validate(p, &d) == BOAT_PLUGIN_OK);
        CHECK(boat_music_package_compute_digest(p, bank, strlen(bank), recomputed, &d));
        CHECK(!strcmp(recomputed, p->digest));
        if (prev_digest[0])
            CHECK(strcmp(prev_digest, p->digest) != 0);
        snprintf(prev_digest, sizeof(prev_digest), "%s", p->digest);
    }
    // Standard attack/release bounds (4..500, 10..2000) apply to the new voices; out-of-range
    // fails.
    static const unsigned bad_env[][2] = { { 3, 10 }, { 501, 10 }, { 4, 9 }, { 4, 2001 } };
    *before = *p;
    for (unsigned i = 0; i < sizeof(bad_env) / sizeof(bad_env[0]); i++) {
        char sha[65];
        snprintf(bank, sizeof(bank),
            "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\","
            "\"wave\":\"juno-pad\",\"attack_ms\":%u,\"release_ms\":%u,\"polyphony\":2}]}",
            bad_env[i][0], bad_env[i][1]);
        boat_music_sha256_hex(bank, strlen(bank), sha);
        make_manifest(bank, sha);
        CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
        CHECK(!memcmp(p, before, sizeof(*p)));
    }
    // Unknown wave name and invalid enum values are rejected.
    {
        char sha[65];
        snprintf(bank, sizeof(bank),
            "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\","
            "\"wave\":\"unknown-synth\",\"attack_ms\":16,\"release_ms\":250,\"polyphony\":2}]}");
        boat_music_sha256_hex(bank, strlen(bank), sha);
        make_manifest(bank, sha);
        CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
        CHECK(!memcmp(p, before, sizeof(*p)));
        p->voices[0].wave = BOAT_MUSIC_WAVE_COUNT;
        CHECK(boat_music_package_validate(p, &d) == BOAT_PLUGIN_SCHEMA);
        p->voices[0].wave = (BoatMusicWave)-1;
        CHECK(boat_music_package_validate(p, &d) == BOAT_PLUGIN_SCHEMA);
        *p = *before;
    }
    // Legacy boating-* reference voices retain their strict attack (12/75 ms) and 10 ms release.
    static const struct {
        const char *name;
        BoatMusicWave wave;
        unsigned good_attack;
        unsigned bad_attack;
        unsigned bad_release;
    } boating_voices[] = {
        { "boating-keys", BOAT_MUSIC_BOATING_KEYS, 12, 16, 250 },
        { "boating-hum", BOAT_MUSIC_BOATING_HUM, 75, 12, 10 },
        { "boating-bass", BOAT_MUSIC_BOATING_BASS, 12, 16, 20 },
    };
    for (unsigned i = 0; i < sizeof(boating_voices) / sizeof(boating_voices[0]); i++) {
        char sha[65];
        snprintf(bank, sizeof(bank),
            "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\","
            "\"wave\":\"%s\",\"attack_ms\":%u,\"release_ms\":10,\"polyphony\":2}]}",
            boating_voices[i].name, boating_voices[i].good_attack);
        boat_music_sha256_hex(bank, strlen(bank), sha);
        make_manifest(bank, sha);
        CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_OK);
        CHECK(p->voices[0].wave == boating_voices[i].wave);
        CHECK(boat_music_wave_is_valid(p->voices[0].wave));
        CHECK(boat_music_wave_is_boating_ref(p->voices[0].wave));
        *before = *p;

        snprintf(bank, sizeof(bank),
            "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":[{\"id\":\"keys\","
            "\"wave\":\"%s\",\"attack_ms\":%u,\"release_ms\":%u,\"polyphony\":2}]}",
            boating_voices[i].name, boating_voices[i].bad_attack, boating_voices[i].bad_release);
        boat_music_sha256_hex(bank, strlen(bank), sha);
        make_manifest(bank, sha);
        CHECK(decode(SOURCE, bank, p, &d) == BOAT_PLUGIN_SCHEMA);
        CHECK(!memcmp(p, before, sizeof(*p)));
    }
    p->voices[0].release_ms = 20;
    CHECK(boat_music_package_validate(p, &d) == BOAT_PLUGIN_SCHEMA);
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
    for (int i = 1; i < argc; i++) {
        BoatMusicPackage *p = malloc(sizeof(*p));
        BoatPluginDiagnostic d;
        if (!p)
            return 1;
        BoatPluginStatus status = boat_music_package_read(argv[i], p, &d);
        if (status != BOAT_PLUGIN_OK) {
            fprintf(stderr, "%s:%s: %s (%s)\n", d.file, d.field, d.message,
                boat_plugin_status_name(status));
            free(p);
            return 1;
        }
        printf("fixture=%s notes=%u moods=%u grid=%u digest=%s\n", argv[i], p->note_count,
            p->mood_count, p->transition_ticks, p->digest);
        free(p);
    }
    printf("music package: %u checks passed\n", checks);
    return 0;
}
