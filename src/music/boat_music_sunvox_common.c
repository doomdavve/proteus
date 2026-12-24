#include "music/boat_music_sunvox_graph.h"
#include "music/boat_music_voice.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    RECIPE_LEGACY_GEN = 0,
    RECIPE_LEGACY_SAMPLER,
    RECIPE_ANALOG_GEN,
    RECIPE_FM,
    RECIPE_DRUM_SYNTH,
    RECIPE_KICKER
} VoiceRecipeKind;

typedef struct {
    VoiceRecipeKind kind;
    const char *module_type;
    int relnote;
    int ref_index;
    unsigned base_vol;
    bool use_chorus;
    bool wide_cutoff;
    bool filter_asr;
    bool mod_tracks_carrier;
    int param; // Legacy Generator waveform or FM C.Release cap.
    const BoatMusicSunvoxCtl *ctls;
    unsigned ctl_count;
} VoiceRecipe;

#define CTL_ARRAY(arr) (arr), (unsigned)(sizeof(arr) / sizeof((arr)[0]))

static const BoatMusicSunvoxCtl LEGACY_GEN_FIXED[] = { { 7, 1 }, { 8, 0 } };
static const BoatMusicSunvoxCtl LEGACY_SAMPLER_FIXED[] = { { 10, 0 } };
static const BoatMusicSunvoxCtl ANALOG_GEN_FIXED[] = { { 5, 1 }, { 6, 1 }, { 17, 0 }, { 20, 0 } };
static const BoatMusicSunvoxCtl FM_FIXED[] = { { 16, 0 } };

static const BoatMusicSunvoxCtl CTL_JUNO_PAD[] = {
    { 1, 1 },
    { 8, 1007 },
    { 9, 5 },
    { 10, 2600 },
    { 11, 220 },
    { 12, 0 },
    { 13, 188 },
    { 15, 2 },
    { 19, 26000 },
};
static const BoatMusicSunvoxCtl CTL_JUNO_STRINGS[] = {
    { 1, 2 },
    { 7, 358 },
    { 8, 1006 },
    { 9, 1 },
    { 10, 3800 },
    { 11, 120 },
    { 12, 0 },
    { 13, 180 },
    { 15, 2 },
    { 19, 26000 },
};
static const BoatMusicSunvoxCtl CTL_SH101_BASS[] = {
    { 1, 2 },
    { 7, 410 },
    { 8, 232 },
    { 9, 5 },
    { 10, 5500 },
    { 11, 760 },
    { 12, 1 },
    { 13, 1 },
    { 14, 226 },
    { 15, 1 },
    { 19, 24000 },
};
static const BoatMusicSunvoxCtl CTL_SYNTH_PLUCK[] = {
    { 1, 1 },
    { 8, 1005 },
    { 9, 5 },
    { 10, 9000 },
    { 11, 480 },
    { 12, 1 },
    { 13, 1 },
    { 14, 216 },
    { 15, 1 },
    { 19, 24000 },
};
static const BoatMusicSunvoxCtl CTL_ANALOG_LEAD[] = {
    { 1, 1 },
    { 8, 1005 },
    { 9, 5 },
    { 10, 4200 },
    { 11, 380 },
    { 12, 0 },
    { 13, 96 },
    { 15, 2 },
    { 19, 24000 },
};
static const BoatMusicSunvoxCtl CTL_ANALOG_BRASS[] = {
    { 1, 1 },
    { 8, 1009 },
    { 9, 5 },
    { 10, 5400 },
    { 11, 320 },
    { 12, 0 },
    { 13, 166 },
    { 15, 2 },
    { 19, 30000 },
};
static const BoatMusicSunvoxCtl CTL_SUB_BASS[] = {
    { 1, 0 },
    { 8, 232 },
    { 9, 5 },
    { 10, 950 },
    { 11, 100 },
    { 12, 0 },
    { 15, 0 },
    { 19, 10000 },
};

// One saw through a resonant low-pass that falls during the note. F.freq is exponential, so 6000
// opens to a few hundred hertz: the ringing band of the retired Acid Wake phrase samples.
static const BoatMusicSunvoxCtl CTL_ACID_BASS[] = {
    { 1, 1 },
    { 8, 1000 },
    { 9, 1 },
    { 10, 6000 },
    { 11, 1000 },
    { 12, 1 },
    { 13, 0 },
    { 14, 205 },
    { 15, 1 },
    { 19, 0 },
};

static const BoatMusicSunvoxCtl CTL_FM_EPIANO[] = {
    { 1, 110 },
    { 3, 1 },
    { 4, 2 },
    { 5, 24 },
    { 7, 128 },
    { 8, 48 },
    { 10, 1 },
    { 11, 32 },
    { 12, 12 },
    { 13, 32 },
    { 14, 1 },
};
static const BoatMusicSunvoxCtl CTL_FM_BELL[] = {
    { 1, 118 },
    { 3, 2 },
    { 4, 7 },
    { 5, 8 },
    { 7, 160 },
    { 8, 16 },
    { 10, 1 },
    { 11, 120 },
    { 12, 16 },
    { 13, 120 },
    { 14, 1 },
};
static const BoatMusicSunvoxCtl CTL_FM_BASS[] = {
    { 1, 150 },
    { 3, 1 },
    { 4, 1 },
    { 5, 48 },
    { 7, 128 },
    { 8, 96 },
    { 10, 1 },
    { 11, 34 },
    { 12, 16 },
    { 13, 24 },
    { 14, 0 },
};
static const BoatMusicSunvoxCtl CTL_WARM_ORGAN[] = {
    { 1, 68 },
    { 3, 1 },
    { 4, 2 },
    { 5, 20 },
    { 7, 0 },
    { 8, 256 },
    { 11, 0 },
    { 12, 256 },
    { 14, 0 },
};

static const BoatMusicSunvoxCtl CTL_DRUM_KIT[] = {
    { 3, 170 },
    { 4, 224 },
    { 5, 56 },
    { 6, 72 },
    { 7, 235 },
    { 8, 48 },
    { 9, 165 },
    { 10, 128 },
    { 11, 72 },
};
static const BoatMusicSunvoxCtl CTL_PUNCH_KICK[] = {
    { 1, 2 },
    { 3, 2 },
    { 4, 52 },
    { 5, 280 },
    { 6, 360 },
    { 8, 1 },
};

static const VoiceRecipe VOICE_RECIPES[BOAT_MUSIC_WAVE_COUNT] = {
    [BOAT_MUSIC_SINE]
    = { RECIPE_LEGACY_GEN, "Generator", 0, -1, 128, false, false, false, false, 5, NULL, 0 },
    [BOAT_MUSIC_TRIANGLE]
    = { RECIPE_LEGACY_GEN, "Generator", 0, -1, 128, false, false, false, false, 0, NULL, 0 },
    [BOAT_MUSIC_SAW]
    = { RECIPE_LEGACY_GEN, "Generator", 0, -1, 128, false, false, false, false, 1, NULL, 0 },
    [BOAT_MUSIC_SQUARE]
    = { RECIPE_LEGACY_GEN, "Generator", 0, -1, 128, false, false, false, false, 2, NULL, 0 },
    [BOAT_MUSIC_BOATING_KEYS]
    = { RECIPE_LEGACY_SAMPLER, "Sampler", 0, 0, 128, false, true, false, false, 0, NULL, 0 },
    [BOAT_MUSIC_BOATING_HUM]
    = { RECIPE_LEGACY_SAMPLER, "Sampler", 0, 1, 128, false, true, false, false, 0, NULL, 0 },
    [BOAT_MUSIC_BOATING_BASS]
    = { RECIPE_LEGACY_SAMPLER, "Sampler", 0, 2, 128, false, true, false, false, 0, NULL, 0 },
    [BOAT_MUSIC_JUNO_PAD] = { RECIPE_ANALOG_GEN, "Analog generator", -12, -1, 84, true, true, true,
        false, 0, CTL_ARRAY(CTL_JUNO_PAD) },
    [BOAT_MUSIC_JUNO_STRINGS] = { RECIPE_ANALOG_GEN, "Analog generator", 0, -1, 54, true, true,
        true, false, 0, CTL_ARRAY(CTL_JUNO_STRINGS) },
    [BOAT_MUSIC_SH101_BASS] = { RECIPE_ANALOG_GEN, "Analog generator", 0, -1, 76, false, true,
        false, false, 0, CTL_ARRAY(CTL_SH101_BASS) },
    [BOAT_MUSIC_SYNTH_PLUCK] = { RECIPE_ANALOG_GEN, "Analog generator", -12, -1, 96, true, true,
        false, false, 0, CTL_ARRAY(CTL_SYNTH_PLUCK) },
    [BOAT_MUSIC_ANALOG_LEAD] = { RECIPE_ANALOG_GEN, "Analog generator", -12, -1, 96, false, true,
        true, false, 0, CTL_ARRAY(CTL_ANALOG_LEAD) },
    [BOAT_MUSIC_ANALOG_BRASS] = { RECIPE_ANALOG_GEN, "Analog generator", -12, -1, 74, true, true,
        true, false, 0, CTL_ARRAY(CTL_ANALOG_BRASS) },
    [BOAT_MUSIC_SUB_BASS] = { RECIPE_ANALOG_GEN, "Analog generator", -12, -1, 108, false, true,
        false, false, 0, CTL_ARRAY(CTL_SUB_BASS) },
    [BOAT_MUSIC_FM_EPIANO]
    = { RECIPE_FM, "FM", 12, -1, 144, true, true, false, false, 240, CTL_ARRAY(CTL_FM_EPIANO) },
    [BOAT_MUSIC_FM_BELL]
    = { RECIPE_FM, "FM", 0, -1, 140, true, true, false, false, 210, CTL_ARRAY(CTL_FM_BELL) },
    [BOAT_MUSIC_FM_BASS]
    = { RECIPE_FM, "FM", 12, -1, 148, false, true, false, false, 240, CTL_ARRAY(CTL_FM_BASS) },
    [BOAT_MUSIC_WARM_ORGAN]
    = { RECIPE_FM, "FM", 12, -1, 96, true, true, false, true, 344, CTL_ARRAY(CTL_WARM_ORGAN) },
    [BOAT_MUSIC_DRUM_KIT] = { RECIPE_DRUM_SYNTH, "DrumSynth", 0, -1, 240, false, true, false, false,
        0, CTL_ARRAY(CTL_DRUM_KIT) },
    [BOAT_MUSIC_PUNCH_KICK] = { RECIPE_KICKER, "Kicker", 0, -1, 192, false, true, false, false, 0,
        CTL_ARRAY(CTL_PUNCH_KICK) },
    [BOAT_MUSIC_ACID_BASS] = { RECIPE_ANALOG_GEN, "Analog generator", -12, -1, 96, false, true,
        false, false, 0, CTL_ARRAY(CTL_ACID_BASS) },
};

_Static_assert(sizeof(VOICE_RECIPES) / sizeof(VOICE_RECIPES[0]) == BOAT_MUSIC_WAVE_COUNT,
    "voice recipe table must match BoatMusicWave");

static int ag_env_ctl(unsigned milliseconds)
{
    static const struct {
        double ms;
        double ctl;
    } lut[] = {
        { 0.0, 0.0 },
        { 1.6, 1.0 },
        { 20.5, 64.0 },
        { 46.0, 128.0 },
        { 81.6, 160.0 },
        { 183.0, 192.0 },
        { 323.0, 208.0 },
        { 714.0, 224.0 },
        { 1463.0, 234.0 },
        { 2121.0, 238.0 },
    };
    if (milliseconds == 0)
        return 0;
    double ms = (double)milliseconds;
    for (size_t i = 1; i < sizeof(lut) / sizeof(lut[0]); ++i) {
        if (ms <= lut[i].ms) {
            double t = (ms - lut[i - 1].ms) / (lut[i].ms - lut[i - 1].ms);
            long v = lround(lut[i - 1].ctl + t * (lut[i].ctl - lut[i - 1].ctl));
            if (v < 0)
                return 0;
            return v > 238 ? 238 : (int)v;
        }
    }
    return 238;
}

static int fm_env_ctl(unsigned milliseconds)
{
    long v = lround((double)milliseconds / 5.8035);
    if (v < 1)
        return 1;
    return v > 512 ? 512 : (int)v;
}

static bool spec_add_ctl(BoatMusicSunvoxVoiceSpec *out, int ctl, int val)
{
    if (out->ctl_count >= BOAT_MUSIC_SUNVOX_VOICE_CTLS_MAX)
        return false;
    out->ctls[out->ctl_count++] = (BoatMusicSunvoxCtl) { .ctl = ctl, .val = val };
    return true;
}

static bool spec_add_ctls(
    BoatMusicSunvoxVoiceSpec *out, const BoatMusicSunvoxCtl *ctls, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        if (!spec_add_ctl(out, ctls[i].ctl, ctls[i].val))
            return false;
    }
    return true;
}

static void sort_ctls(BoatMusicSunvoxCtl *ctls, unsigned count)
{
    for (unsigned i = 1; i < count; ++i) {
        BoatMusicSunvoxCtl key = ctls[i];
        unsigned j = i;
        while (j > 0 && ctls[j - 1].ctl > key.ctl) {
            ctls[j] = ctls[j - 1];
            --j;
        }
        ctls[j] = key;
    }
}

bool boat_music_sunvox_ref_cache_init(BoatMusicSunvoxRefCache *cache)
{
    if (!cache)
        return false;
    memset(cache, 0, sizeof(*cache));
    static const BoatMusicWave kinds[3]
        = { BOAT_MUSIC_BOATING_KEYS, BOAT_MUSIC_BOATING_HUM, BOAT_MUSIC_BOATING_BASS };
    for (unsigned i = 0; i < 3; ++i) {
        if (!boat_music_reference_wave(kinds[i], &cache->wav[i], &cache->size[i])) {
            boat_music_sunvox_ref_cache_free(cache);
            return false;
        }
    }
    return true;
}

void boat_music_sunvox_ref_cache_free(BoatMusicSunvoxRefCache *cache)
{
    if (!cache)
        return;
    for (unsigned i = 0; i < 3; ++i) {
        free(cache->wav[i]);
        cache->wav[i] = NULL;
        cache->size[i] = 0;
    }
}

unsigned boat_music_sunvox_envelope_ticks(unsigned milliseconds)
{
    unsigned raw = (milliseconds * 256u + 500u) / 1000u;
    return raw ? raw : 1u;
}

int boat_music_sunvox_gain_ctl_base(unsigned base_vol, uint16_t gain_q16)
{
    return (int)(((uint32_t)gain_q16 * (uint32_t)base_vol + 32767u) / 65535u);
}

int boat_music_sunvox_gain_ctl(uint16_t gain_q16)
{
    return boat_music_sunvox_gain_ctl_base(128u, gain_q16);
}

int boat_music_sunvox_voice_gain_ctl(BoatMusicWave wave, uint16_t gain_q16)
{
    if (!boat_music_wave_is_valid(wave))
        return 0;
    return boat_music_sunvox_gain_ctl_base(VOICE_RECIPES[wave].base_vol, gain_q16);
}

int boat_music_sunvox_cutoff_ctl(bool wide_cutoff, uint16_t brightness_q16)
{
    return (int)lround(400.0 * pow(wide_cutoff ? 35.0 : 20.0, (double)brightness_q16 / 65535.0));
}

bool boat_music_sunvox_build_voice_spec(const BoatMusicVoice *voice, BoatMusicSunvoxVoiceSpec *out)
{
    if (out)
        memset(out, 0, sizeof(*out));
    if (!voice || !out || !boat_music_wave_is_valid(voice->wave) || !voice->polyphony
        || voice->polyphony > BOAT_MUSIC_SUNVOX_TRACKS_PER_PART)
        return false;

    const VoiceRecipe *recipe = &VOICE_RECIPES[voice->wave];
    out->module_type = recipe->module_type;
    out->relnote = recipe->relnote;
    out->ref_index = recipe->ref_index;
    out->base_vol = recipe->base_vol;
    out->use_chorus = recipe->use_chorus;
    out->wide_cutoff = recipe->wide_cutoff;

    bool ok = spec_add_ctls(out, recipe->ctls, recipe->ctl_count);
    int poly = (int)voice->polyphony;
    switch (recipe->kind) {
    case RECIPE_LEGACY_GEN:
        ok = ok && spec_add_ctls(out, CTL_ARRAY(LEGACY_GEN_FIXED))
            && spec_add_ctl(out, 1, recipe->param)
            && spec_add_ctl(out, 3, (int)boat_music_sunvox_envelope_ticks(voice->attack_ms))
            && spec_add_ctl(out, 4, (int)boat_music_sunvox_envelope_ticks(voice->release_ms))
            && spec_add_ctl(out, 5, poly);
        break;
    case RECIPE_LEGACY_SAMPLER:
        ok = ok && spec_add_ctls(out, CTL_ARRAY(LEGACY_SAMPLER_FIXED))
            && spec_add_ctl(out, 4, poly);
        break;
    case RECIPE_ANALOG_GEN: {
        int att_ag = ag_env_ctl(voice->attack_ms);
        int rel_ag = ag_env_ctl(voice->release_ms);
        ok = ok && spec_add_ctls(out, CTL_ARRAY(ANALOG_GEN_FIXED)) && spec_add_ctl(out, 3, att_ag)
            && spec_add_ctl(out, 4, rel_ag) && spec_add_ctl(out, 16, poly);
        if (ok && recipe->filter_asr)
            ok = spec_add_ctl(out, 14, rel_ag > 232 ? rel_ag : 232);
        break;
    }
    case RECIPE_FM: {
        int fm_att = fm_env_ctl(voice->attack_ms);
        int fm_rel = fm_env_ctl(voice->release_ms);
        int c_rel = fm_rel < recipe->param ? fm_rel : recipe->param;
        ok = ok && spec_add_ctls(out, CTL_ARRAY(FM_FIXED)) && spec_add_ctl(out, 6, fm_att)
            && spec_add_ctl(out, 9, c_rel) && spec_add_ctl(out, 15, poly);
        if (ok && recipe->mod_tracks_carrier)
            ok = spec_add_ctl(out, 10, fm_att) && spec_add_ctl(out, 13, c_rel);
        break;
    }
    case RECIPE_DRUM_SYNTH:
        ok = ok && spec_add_ctl(out, 2, poly);
        break;
    case RECIPE_KICKER:
        ok = ok && spec_add_ctl(out, 7, poly);
        break;
    }
    if (!ok) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    sort_ctls(out->ctls, out->ctl_count);
    return true;
}

void boat_music_sunvox_chorus_spec(BoatMusicSunvoxChorusSpec *out)
{
    if (!out)
        return;
    *out = (BoatMusicSunvoxChorusSpec) {
        .modules = {
            {
                .module_type = "Amplifier",
                .name = "chorus_in",
                .ctls = { { 0, 256 } },
                .ctl_count = 1,
                .connect_sink = true,
                .next_module = 1,
            },
            {
                .module_type = "Flanger",
                .name = "chorus_fl",
                .ctls = { { 0, 0 }, { 1, 90 }, { 2, 0 }, { 3, 180 }, { 4, 4 }, { 5, 10 },
                    { 6, 64 }, { 7, 0 }, { 8, 0 }, { 9, 0 } },
                .ctl_count = 10,
                .connect_sink = false,
                .next_module = 2,
            },
            {
                .module_type = "Delay",
                .name = "chorus_dl",
                .ctls = { { 0, 256 }, { 1, 512 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 256 },
                    { 7, 1 }, { 8, 1 } },
                .ctl_count = 8,
                .connect_sink = true,
                .next_module = -1,
            },
        },
    };
}
