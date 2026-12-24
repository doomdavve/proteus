#ifndef PROTEUS_BOAT_MUSIC_DATA_H
#define PROTEUS_BOAT_MUSIC_DATA_H

// Lua-free, file-free music package data, bank JSON validation, SHA-256 identity and ref-counted
// immutable asset storage (proteus_plugin_data).
#include "plugins/boat_plugin.h"
#include "plugins/boat_plugin_objective.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    BOAT_MUSIC_PARTS_MAX = 8,
    BOAT_MUSIC_MOODS_MAX = 8,
    BOAT_MUSIC_NOTES_MAX = 4096,
    BOAT_MUSIC_PHRASE_TICKS_MAX = 12288,
    BOAT_MUSIC_DEFAULT_TRANSITION_TICKS = 384,
    BOAT_MUSIC_BANK_MAX = 8192
};

typedef enum {
    BOAT_MUSIC_SINE,
    BOAT_MUSIC_TRIANGLE,
    BOAT_MUSIC_SAW,
    BOAT_MUSIC_SQUARE,
    BOAT_MUSIC_BOATING_KEYS,
    BOAT_MUSIC_BOATING_HUM,
    BOAT_MUSIC_BOATING_BASS,
    BOAT_MUSIC_JUNO_PAD,
    BOAT_MUSIC_JUNO_STRINGS,
    BOAT_MUSIC_SH101_BASS,
    BOAT_MUSIC_SYNTH_PLUCK,
    BOAT_MUSIC_ANALOG_LEAD,
    BOAT_MUSIC_ANALOG_BRASS,
    BOAT_MUSIC_SUB_BASS,
    BOAT_MUSIC_FM_EPIANO,
    BOAT_MUSIC_FM_BELL,
    BOAT_MUSIC_FM_BASS,
    BOAT_MUSIC_WARM_ORGAN,
    BOAT_MUSIC_DRUM_KIT,
    BOAT_MUSIC_PUNCH_KICK,
    BOAT_MUSIC_ACID_BASS, // Appended: the plugin wire carries these values.
    BOAT_MUSIC_WAVE_COUNT
} BoatMusicWave;

static inline bool boat_music_wave_is_valid(BoatMusicWave w)
{
    return (unsigned)w < (unsigned)BOAT_MUSIC_WAVE_COUNT;
}

static inline bool boat_music_wave_is_boating_ref(BoatMusicWave w)
{
    return w >= BOAT_MUSIC_BOATING_KEYS && w <= BOAT_MUSIC_BOATING_BASS;
}

typedef struct {
    char id[BOAT_PLUGIN_MUSIC_TEXT];
    BoatMusicWave wave;
    unsigned attack_ms, release_ms, polyphony;
} BoatMusicVoice;

typedef struct {
    char id[BOAT_PLUGIN_MUSIC_TEXT];
    unsigned voice;
} BoatMusicPart;

typedef struct {
    uint16_t gain, brightness;
} BoatMusicControl; // Q16, 0..65535.

typedef struct {
    unsigned tick, duration, part, note, velocity;
} BoatMusicNote;

typedef struct {
    char id[BOAT_PLUGIN_MUSIC_TEXT];
    BoatMusicControl controls[BOAT_MUSIC_PARTS_MAX];
    unsigned first_note, note_count;
} BoatMusicMood;

typedef struct {
    char id[64], name[64], cue[BOAT_PLUGIN_MUSIC_TEXT], bank_id[BOAT_PLUGIN_MUSIC_TEXT], digest[65],
        bank_digest[65];
    unsigned tempo_milli_bpm, beats_per_bar, ticks_per_quarter, phrase_ticks, transition_ticks,
        default_mood;
    unsigned voice_count, part_count, mood_count, note_count;
    BoatMusicVoice voices[BOAT_MUSIC_PARTS_MAX];
    BoatMusicPart parts[BOAT_MUSIC_PARTS_MAX];
    BoatMusicMood moods[BOAT_MUSIC_MOODS_MAX];
    BoatMusicNote notes[BOAT_MUSIC_NOTES_MAX];
} BoatMusicPackage;

// Immutable ref-counted music package and bank asset retained by BoatPluginRevision slots.
typedef struct {
    uint32_t refs;
    BoatMusicPackage package;
    char asset[BOAT_PLUGIN_ASSET_BYTES_MAX];
    size_t asset_size;
} BoatPluginMusic;

BoatPluginMusic *boat_plugin_music_create(
    const BoatMusicPackage *package, const char *asset, size_t asset_size);
BoatPluginMusic *boat_plugin_music_retain(BoatPluginMusic *music);
void boat_plugin_music_release(BoatPluginMusic *music);

void boat_music_sha256_raw(const void *bytes, size_t size, unsigned char out[32]);
void boat_music_sha256_hex(const void *bytes, size_t size, char out[65]);
bool boat_music_hex_to_raw(const char *hex, unsigned char out[32]);

// Validate bank size, SHA-256 against EXPECTED_DIGEST, and bounded synth-bank JSON schema; fill
// voice_count, voices and bank_digest in OUT.
bool boat_music_bank_decode(const char *bytes, size_t size, const char *file,
    unsigned expected_bytes, const char *expected_digest, BoatMusicPackage *out,
    BoatPluginDiagnostic *diagnostic);

// Compact canonical score JSON (not the binary digest envelope). Returns required bytes,
// excluding terminator. Accepts validated packages; NULL,0 sizes allocation.
size_t boat_music_package_canonical(const BoatMusicPackage *package, char *out, size_t capacity);
// Compute canonical SHA-256 content identity over canonical score and raw bank bytes.
bool boat_music_package_compute_digest(const BoatMusicPackage *package, const char *bank,
    size_t bank_size, char out_digest[65], BoatPluginDiagnostic *diagnostic);
// Validate a decoded or candidate BoatMusicPackage (bounds, ordering, transition grid, and
// grid-aware cross-mood release polyphony). Returns BOAT_PLUGIN_OK on success.
BoatPluginStatus boat_music_package_validate(
    const BoatMusicPackage *package, BoatPluginDiagnostic *diagnostic);
// Validate any music.request commands in OBJECTIVE against PACKAGE's cue and moods.
BoatPluginStatus boat_music_package_check_objective(const BoatMusicPackage *package,
    const BoatPluginObjective *objective, BoatPluginDiagnostic *diagnostic);

// Data-only helpers shared by boat_music_package.c and boat_plugin_wire.c.
bool boat_music_id_valid(const char *id, size_t capacity);
int boat_music_note_order(const void *a, const void *b);

#endif
