#ifndef PROTEUS_BOAT_MUSIC_PACKAGE_H
#define PROTEUS_BOAT_MUSIC_PACKAGE_H

// AM1 standalone audition data. Not a grant in the production plugin host yet.
#include "plugins/boat_plugin_objective.h"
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
    BOAT_MUSIC_BOATING_BASS
} BoatMusicWave;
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

// Read-only native acquisition + bounded decode; transactional: OUT changes on success only.
BoatPluginStatus boat_music_package_read(
    const char *directory, BoatMusicPackage *out, BoatPluginDiagnostic *diagnostic);
// Caller-owned immutable bytes. No backend/audio/files involved in this entry point.
BoatPluginStatus boat_music_package_decode(const BoatPluginBundle *bundle, const char *bank,
    size_t bank_size, BoatMusicPackage *out, BoatPluginDiagnostic *diagnostic);
// Compact canonical score JSON (not the binary digest envelope). Returns required bytes,
// excluding terminator. Accepts successfully decoded packages; basic structural guards return
// zero for unusable input but are not a substitute for decode validation. NULL,0 sizes allocation.
size_t boat_music_package_canonical(const BoatMusicPackage *package, char *out, size_t capacity);
// Validate a decoded or candidate BoatMusicPackage (bounds, ordering, transition grid, and
// grid-aware cross-mood release polyphony). Returns BOAT_PLUGIN_OK on success.
BoatPluginStatus boat_music_package_validate(
    const BoatMusicPackage *package, BoatPluginDiagnostic *diagnostic);
// Validate any music.request commands in OBJECTIVE against PACKAGE's cue and moods.
BoatPluginStatus boat_music_package_check_objective(const BoatMusicPackage *package,
    const BoatPluginObjective *objective, BoatPluginDiagnostic *diagnostic);

#endif
