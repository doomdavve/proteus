#ifndef PROTEUS_BOAT_MUSIC_SUNVOX_GRAPH_H
#define PROTEUS_BOAT_MUSIC_SUNVOX_GRAPH_H

// Shared bounded SunVox SDK graph builder and note/control helpers for adaptive playback/audition.
// No audio devices, Lua evaluation, or package file acquisition here.
#include "plugins/boat_music_package.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    BOAT_MUSIC_SUNVOX_VERSION = 0x020104,
    BOAT_MUSIC_SUNVOX_SAMPLE_RATE = 48000,
    BOAT_MUSIC_SUNVOX_TRACKS_PER_PART = 4,
    BOAT_MUSIC_SUNVOX_VOICE_CTLS_MAX = 24,
    BOAT_MUSIC_SUNVOX_CHORUS_MODULES = 3,
    BOAT_MUSIC_SUNVOX_CHORUS_CTLS_MAX = 12
};

typedef enum {
    BOAT_MUSIC_SUNVOX_MODE_OFFLINE = 0,
    BOAT_MUSIC_SUNVOX_MODE_REALTIME
} BoatMusicSunvoxMode;

typedef struct {
    unsigned char *wav[3];
    size_t size[3];
} BoatMusicSunvoxRefCache;

typedef struct {
    int ctl;
    int val;
} BoatMusicSunvoxCtl;

// Declarative host-owned voice recipe (module type, transposition, routing, and non-volume ctls).
// Live part gain sets ctl[0] via boat_music_sunvox_voice_gain_ctl /
// boat_music_sunvox_gain_ctl_base.
typedef struct {
    const char *module_type;
    int relnote;
    int ref_index; // 0..2 for Sampler boating refs; -1 otherwise.
    unsigned base_vol;
    bool use_chorus;
    bool wide_cutoff;
    BoatMusicSunvoxCtl ctls[BOAT_MUSIC_SUNVOX_VOICE_CTLS_MAX];
    unsigned ctl_count;
} BoatMusicSunvoxVoiceSpec;

// Shared 3-module Juno-60 stereo BBD chorus bus: chorus_in -> {sink, chorus_fl -> chorus_dl ->
// sink}.
typedef struct {
    const char *module_type;
    const char *name;
    BoatMusicSunvoxCtl ctls[BOAT_MUSIC_SUNVOX_CHORUS_CTLS_MAX];
    unsigned ctl_count;
    bool connect_sink;
    int next_module; // Index within BoatMusicSunvoxChorusSpec.modules[], or -1.
} BoatMusicSunvoxChorusModule;

typedef struct {
    BoatMusicSunvoxChorusModule modules[BOAT_MUSIC_SUNVOX_CHORUS_MODULES];
} BoatMusicSunvoxChorusSpec;

typedef struct {
    unsigned part_count;
    int master_amp; // >= 0 when with_master_amp is true; -1 otherwise.
    int chorus_in; // >= 0 when any part enables chorus; -1 otherwise.
    int generators[BOAT_MUSIC_PARTS_MAX];
    int filters[BOAT_MUSIC_PARTS_MAX];
    unsigned polyphony[BOAT_MUSIC_PARTS_MAX];
    uint64_t release_frames[BOAT_MUSIC_PARTS_MAX];
    unsigned base_vol[BOAT_MUSIC_PARTS_MAX];
    bool wide_cutoff[BOAT_MUSIC_PARTS_MAX];
    int last_gain_ctl[BOAT_MUSIC_PARTS_MAX];
    int last_cutoff_ctl[BOAT_MUSIC_PARTS_MAX];
} BoatMusicSunvoxSlotGraph;

bool boat_music_sunvox_available(void);
bool boat_music_sunvox_load(const char *sdk_library, uint32_t init_flags,
    uint32_t *out_ticks_per_second, char *error, size_t error_capacity);
bool boat_music_sunvox_load_mode(const char *sdk_library, BoatMusicSunvoxMode mode,
    uint32_t *out_ticks_per_second, char *error, size_t error_capacity);
void boat_music_sunvox_unload(void);

bool boat_music_sunvox_open_slot(int slot);
bool boat_music_sunvox_close_slot(int slot);
bool boat_music_sunvox_render(float *stereo_out, unsigned frames, uint32_t sv_ticks);

bool boat_music_sunvox_ref_cache_init(BoatMusicSunvoxRefCache *cache);
void boat_music_sunvox_ref_cache_free(BoatMusicSunvoxRefCache *cache);

unsigned boat_music_sunvox_envelope_ticks(unsigned milliseconds);
int boat_music_sunvox_gain_ctl(uint16_t gain_q16);
int boat_music_sunvox_gain_ctl_base(unsigned base_vol, uint16_t gain_q16);
int boat_music_sunvox_voice_gain_ctl(BoatMusicWave wave, uint16_t gain_q16);
int boat_music_sunvox_cutoff_ctl(bool wide_cutoff, uint16_t brightness_q16);

bool boat_music_sunvox_build_voice_spec(const BoatMusicVoice *voice, BoatMusicSunvoxVoiceSpec *out);
void boat_music_sunvox_chorus_spec(BoatMusicSunvoxChorusSpec *out);

// Populate an already-opened SunVox SLOT with synth/Sampler -> Filter chains for PACKAGE using
// MOOD's initial controls (and lazy stereo chorus bus when any part uses chorus). When
// WITH_MASTER_AMP is true, routes dry filters and chorus bus through a slot master Amplifier
// (volume=8, fine_volume=32768) and sets sv_volume(SLOT, 256); otherwise routes directly to Output
// 0 with sv_volume(SLOT, 8).
bool boat_music_sunvox_prepare_slot(int slot, const BoatMusicPackage *package, unsigned mood,
    bool with_master_amp, const BoatMusicSunvoxRefCache *cache,
    BoatMusicSunvoxSlotGraph *out_graph);

bool boat_music_sunvox_send_note(int slot, const BoatMusicSunvoxSlotGraph *graph, unsigned part,
    unsigned track, unsigned note, unsigned velocity, bool on);
bool boat_music_sunvox_set_part_control(int slot, BoatMusicSunvoxSlotGraph *graph, unsigned part,
    uint16_t gain_q16, uint16_t brightness_q16);
bool boat_music_sunvox_set_slot_gain(
    int slot, const BoatMusicSunvoxSlotGraph *graph, uint16_t gain_q16);

#endif
