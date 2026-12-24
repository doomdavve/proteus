// Opt-in native SunVox sound-bank verification: virtual 48 kHz frames only, no devices or sleeps.
#include "music/boat_music_engine.h"
#include "music/boat_music_sunvox_graph.h"
#include "plugins/boat_music_data.h"
#include "plugins/boat_music_package.h"
#include "tools/music_am1_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

typedef struct {
    const char *name;
    BoatMusicWave wave;
    unsigned attack_ms;
    unsigned release_ms;
    unsigned polyphony;
    unsigned base_vol;
    bool use_chorus;
    unsigned note;
    bool percussive;
} BankVoiceCase;

static const BankVoiceCase BANK_CASES[14] = {
    { "juno-pad", BOAT_MUSIC_JUNO_PAD, 120, 2000, 4, 84, true, 60, false },
    { "juno-strings", BOAT_MUSIC_JUNO_STRINGS, 180, 2000, 4, 54, true, 60, false },
    { "sh101-bass", BOAT_MUSIC_SH101_BASS, 8, 2000, 2, 76, false, 48, false },
    { "synth-pluck", BOAT_MUSIC_SYNTH_PLUCK, 6, 2000, 4, 96, true, 60, false },
    { "analog-lead", BOAT_MUSIC_ANALOG_LEAD, 16, 2000, 2, 96, false, 64, false },
    { "analog-brass", BOAT_MUSIC_ANALOG_BRASS, 80, 2000, 4, 74, true, 60, false },
    { "sub-bass", BOAT_MUSIC_SUB_BASS, 10, 2000, 2, 108, false, 43, false },
    { "fm-epiano", BOAT_MUSIC_FM_EPIANO, 6, 2000, 4, 144, true, 60, false },
    { "fm-bell", BOAT_MUSIC_FM_BELL, 4, 2000, 4, 140, true, 67, false },
    { "fm-bass", BOAT_MUSIC_FM_BASS, 6, 2000, 2, 148, false, 45, false },
    { "warm-organ", BOAT_MUSIC_WARM_ORGAN, 18, 2000, 4, 96, true, 60, false },
    { "drum-kit", BOAT_MUSIC_DRUM_KIT, 4, 2000, 4, 240, false, 60, true },
    { "punch-kick", BOAT_MUSIC_PUNCH_KICK, 4, 2000, 4, 192, false, 48, true },
    { "acid-bass", BOAT_MUSIC_ACID_BASS, 4, 2000, 2, 96, false, 38, false },
};

static double window_rms(const float *pcm, size_t start_frame, size_t end_frame)
{
    if (end_frame <= start_frame)
        return 0.0;
    double sq = 0.0;
    for (size_t f = start_frame; f < end_frame; ++f) {
        double l = pcm[f * 2];
        double r = pcm[f * 2 + 1];
        sq += l * l + r * r;
    }
    return sqrt(sq / ((double)(end_frame - start_frame) * 2.0));
}

static float window_peak(const float *pcm, size_t start_frame, size_t end_frame)
{
    float peak = 0.0f;
    for (size_t i = start_frame * 2; i < end_frame * 2; ++i)
        peak = fmaxf(peak, fabsf(pcm[i]));
    return peak;
}

static void measure_stereo(const float *pcm, size_t start_frame, size_t end_frame, double *out_rms,
    double *out_peak, double *out_dc, double *out_mono_rms, double *out_diff_rms)
{
    double sq = 0.0, mono_sq = 0.0, diff_sq = 0.0, sum_l = 0.0, sum_r = 0.0, peak = 0.0;
    size_t n = end_frame - start_frame;
    for (size_t f = start_frame; f < end_frame; ++f) {
        double l = pcm[f * 2];
        double r = pcm[f * 2 + 1];
        double m = 0.5 * (l + r);
        double d = 0.5 * (l - r);
        sq += l * l + r * r;
        mono_sq += m * m;
        diff_sq += d * d;
        sum_l += l;
        sum_r += r;
        peak = fmax(peak, fmax(fabs(l), fabs(r)));
    }
    *out_rms = n ? sqrt(sq / ((double)n * 2.0)) : 0.0;
    *out_peak = peak;
    *out_dc = n ? fmax(fabs(sum_l), fabs(sum_r)) / (double)n : 0.0;
    *out_mono_rms = n ? sqrt(mono_sq / (double)n) : 0.0;
    *out_diff_rms = n ? sqrt(diff_sq / (double)n) : 0.0;
}

static void init_single_voice_package(BoatMusicPackage *pkg, const BankVoiceCase *vc)
{
    memset(pkg, 0, sizeof(*pkg));
    snprintf(pkg->id, sizeof(pkg->id), "test.bank-voice");
    snprintf(pkg->name, sizeof(pkg->name), "Bank Voice Test");
    snprintf(pkg->cue, sizeof(pkg->cue), "bank-test");
    snprintf(pkg->bank_id, sizeof(pkg->bank_id), "instruments");
    pkg->tempo_milli_bpm = 120000;
    pkg->beats_per_bar = 4;
    pkg->ticks_per_quarter = 96;
    pkg->phrase_ticks = 384;
    pkg->transition_ticks = 384;
    pkg->default_mood = 0;
    pkg->voice_count = 1;
    pkg->part_count = 1;
    pkg->mood_count = 2;

    snprintf(pkg->voices[0].id, sizeof(pkg->voices[0].id), "%s", vc->name);
    pkg->voices[0].wave = vc->wave;
    pkg->voices[0].attack_ms = vc->attack_ms;
    pkg->voices[0].release_ms = vc->release_ms;
    pkg->voices[0].polyphony = vc->polyphony;

    snprintf(pkg->parts[0].id, sizeof(pkg->parts[0].id), "voice");
    pkg->parts[0].voice = 0;

    snprintf(pkg->moods[0].id, sizeof(pkg->moods[0].id), "active");
    pkg->moods[0].controls[0] = (BoatMusicControl) { .gain = 65535, .brightness = 65535 };
    if (vc->percussive) {
        pkg->moods[0].first_note = 0;
        pkg->moods[0].note_count = 4;
        for (unsigned b = 0; b < 4; ++b) {
            pkg->notes[b] = (BoatMusicNote) {
                .tick = b * 96u, .duration = 48u, .part = 0, .note = vc->note, .velocity = 110
            };
        }
    } else {
        pkg->moods[0].first_note = 0;
        pkg->moods[0].note_count = 1;
        pkg->notes[0] = (BoatMusicNote) {
            .tick = 0, .duration = 288, .part = 0, .note = vc->note, .velocity = 110
        };
    }

    snprintf(pkg->moods[1].id, sizeof(pkg->moods[1].id), "quiet");
    pkg->moods[1].controls[0] = (BoatMusicControl) { .gain = 32768, .brightness = 32768 };
    pkg->moods[1].first_note = pkg->moods[0].note_count;
    pkg->moods[1].note_count = 1;
    pkg->notes[pkg->moods[1].first_note] = (BoatMusicNote) {
        .tick = 0, .duration = 96, .part = 0, .note = vc->note, .velocity = 90
    };
    pkg->note_count = pkg->moods[0].note_count + 1;
}

static bool test_specs_and_legacy_metadata(const char *sdk_library)
{
    BoatMusicSunvoxChorusSpec chorus;
    boat_music_sunvox_chorus_spec(&chorus);
    CHECK(!strcmp(chorus.modules[0].module_type, "Amplifier") && chorus.modules[0].connect_sink
        && chorus.modules[0].next_module == 1 && chorus.modules[0].ctl_count == 1);
    CHECK(!strcmp(chorus.modules[1].module_type, "Flanger") && !chorus.modules[1].connect_sink
        && chorus.modules[1].next_module == 2 && chorus.modules[1].ctl_count == 10);
    CHECK(!strcmp(chorus.modules[2].module_type, "Delay") && chorus.modules[2].connect_sink
        && chorus.modules[2].next_module == -1 && chorus.modules[2].ctl_count == 8);

    // Legacy voices retain exact base_vol=128, dry routing, and original cutoff range flags.
    for (unsigned w = 0; w <= (unsigned)BOAT_MUSIC_BOATING_BASS; ++w) {
        BoatMusicWave wave = (BoatMusicWave)w;
        BoatMusicVoice v = { .id = "legacy",
            .wave = wave,
            .attack_ms = wave == BOAT_MUSIC_BOATING_HUM ? 75u : 12u,
            .release_ms = boat_music_wave_is_boating_ref(wave) ? 10u : 250u,
            .polyphony = 2 };
        BoatMusicSunvoxVoiceSpec spec;
        CHECK(boat_music_sunvox_build_voice_spec(&v, &spec));
        CHECK(spec.base_vol == 128u && !spec.use_chorus && spec.relnote == 0);
        CHECK(spec.wide_cutoff == boat_music_wave_is_boating_ref(wave));
        CHECK(boat_music_sunvox_voice_gain_ctl(wave, 32768u) == boat_music_sunvox_gain_ctl(32768u));
        CHECK(boat_music_sunvox_voice_gain_ctl(wave, 65535u) == 128);
    }

    // All 14 sound-bank voices have strictly increasing unique non-zero ctls, expected base_vol &
    // chorus.
    for (size_t i = 0; i < sizeof(BANK_CASES) / sizeof(BANK_CASES[0]); ++i) {
        const BankVoiceCase *vc = &BANK_CASES[i];
        BoatMusicVoice v = { .id = "bank",
            .wave = vc->wave,
            .attack_ms = vc->attack_ms,
            .release_ms = vc->release_ms,
            .polyphony = vc->polyphony };
        BoatMusicSunvoxVoiceSpec spec;
        CHECK(boat_music_sunvox_build_voice_spec(&v, &spec));
        CHECK(spec.base_vol == vc->base_vol && spec.use_chorus == vc->use_chorus);
        CHECK(spec.wide_cutoff && spec.ref_index == -1 && spec.ctl_count > 0);
        CHECK(boat_music_sunvox_voice_gain_ctl(vc->wave, 65535u) == (int)vc->base_vol);
        for (unsigned c = 0; c < spec.ctl_count; ++c) {
            CHECK(spec.ctls[c].ctl > 0);
            if (c > 0)
                CHECK(spec.ctls[c].ctl > spec.ctls[c - 1].ctl);
        }
    }

    // Boundary and invalid-argument checks for recipe builder & gain helpers.
    BoatMusicSunvoxVoiceSpec invalid_spec;
    BoatMusicVoice bad_voice = {
        .id = "bad", .wave = BOAT_MUSIC_JUNO_PAD, .attack_ms = 20, .release_ms = 200, .polyphony = 0
    };
    CHECK(!boat_music_sunvox_build_voice_spec(NULL, &invalid_spec));
    CHECK(!boat_music_sunvox_build_voice_spec(&bad_voice, NULL));
    CHECK(!boat_music_sunvox_build_voice_spec(&bad_voice, &invalid_spec));
    bad_voice.polyphony = 5;
    CHECK(!boat_music_sunvox_build_voice_spec(&bad_voice, &invalid_spec));
    bad_voice.polyphony = 2;
    bad_voice.wave = BOAT_MUSIC_WAVE_COUNT;
    CHECK(!boat_music_sunvox_build_voice_spec(&bad_voice, &invalid_spec));
    CHECK(boat_music_sunvox_voice_gain_ctl(BOAT_MUSIC_WAVE_COUNT, 65535u) == 0);
    CHECK(boat_music_sunvox_voice_gain_ctl(BOAT_MUSIC_DRUM_KIT, 0u) == 0);
    CHECK(boat_music_sunvox_voice_gain_ctl(BOAT_MUSIC_DRUM_KIT, 65535u) == 240);

    // Verify lazy chorus bus creation on real SunVox slots: absent for dry, present for chorus.
    uint32_t tick_rate = 0;
    char error[256] = { 0 };
    CHECK(boat_music_sunvox_load_mode(
        sdk_library, BOAT_MUSIC_SUNVOX_MODE_OFFLINE, &tick_rate, error, sizeof(error)));
    BoatMusicPackage dry_pkg;
    init_single_voice_package(&dry_pkg, &BANK_CASES[2]); // sh101-bass (dry)
    BoatMusicSunvoxSlotGraph dry_graph = { 0 };
    CHECK(boat_music_sunvox_open_slot(0));
    CHECK(boat_music_sunvox_prepare_slot(0, &dry_pkg, 0, true, NULL, &dry_graph));
    CHECK(dry_graph.master_amp >= 0 && dry_graph.chorus_in == -1);
    CHECK(dry_graph.base_vol[0] == 76u && dry_graph.wide_cutoff[0]);
    CHECK(boat_music_sunvox_close_slot(0));

    BoatMusicPackage wet_pkg;
    init_single_voice_package(&wet_pkg, &BANK_CASES[0]); // juno-pad (chorus)
    BoatMusicSunvoxSlotGraph wet_graph = { 0 };
    CHECK(boat_music_sunvox_open_slot(0));
    CHECK(boat_music_sunvox_prepare_slot(0, &wet_pkg, 0, true, NULL, &wet_graph));
    CHECK(wet_graph.master_amp >= 0 && wet_graph.chorus_in >= 0);
    CHECK(wet_graph.base_vol[0] == 84u && wet_graph.wide_cutoff[0]);
    CHECK(boat_music_sunvox_set_part_control(0, &wet_graph, 0, 32768u, 16384u));
    CHECK(wet_graph.last_gain_ctl[0]
        == boat_music_sunvox_voice_gain_ctl(BOAT_MUSIC_JUNO_PAD, 32768u));
    CHECK(wet_graph.last_cutoff_ctl[0] == boat_music_sunvox_cutoff_ctl(true, 16384u));
    CHECK(boat_music_sunvox_close_slot(0));
    boat_music_sunvox_unload();
    return true;
}

static bool test_all_14_voices_render(const char *sdk_library)
{
    BoatMusicPackage pkg;
    for (size_t i = 0; i < sizeof(BANK_CASES) / sizeof(BANK_CASES[0]); ++i) {
        const BankVoiceCase *vc = &BANK_CASES[i];
        init_single_voice_package(&pkg, vc);
        float *samples = NULL;
        size_t frames = 0;
        BoatMusicRenderStats stats = { 0 };
        char error[256] = { 0 };
        CHECK(boat_music_render(
            &pkg, 0, 1, sdk_library, &samples, &frames, &stats, error, sizeof(error)));
        CHECK(frames == stats.program_frames + stats.tail_frames);
        CHECK(stats.tail_frames == (size_t)BOAT_MUSIC_SUNVOX_SAMPLE_RATE * 5u / 2u);
        for (size_t s = 0; s < frames * 2; ++s)
            CHECK(isfinite(samples[s]));

        double rms = 0.0, peak = 0.0, dc = 0.0, mono_rms = 0.0, diff_rms = 0.0;
        measure_stereo(samples, 0, stats.program_frames, &rms, &peak, &dc, &mono_rms, &diff_rms);
        float tail_end_peak
            = window_peak(samples, frames - BOAT_MUSIC_SUNVOX_SAMPLE_RATE / 10u, frames);

        CHECK(rms > 0.001);
        CHECK(peak > 0.001 && peak < 0.8);
        CHECK(dc < 0.005);
        CHECK(tail_end_peak < 1e-4f);
        if (vc->use_chorus) {
            double sep = mono_rms > 0.0 ? diff_rms / mono_rms : 0.0;
            CHECK(sep > 0.15);
            CHECK(mono_rms > rms * 0.75);
            printf("voice %-13s rms=%.5f peak=%.5f dc=%.6f sep=%.3f mono/rms=%.3f tail=%.7f\n",
                vc->name, rms, peak, dc, sep, mono_rms / rms, tail_end_peak);
        } else {
            CHECK(diff_rms < 1e-6);
            printf("voice %-13s rms=%.5f peak=%.5f dc=%.6f dry         tail=%.7f\n", vc->name, rms,
                peak, dc, tail_end_peak);
        }
        free(samples);
    }
    return true;
}

static unsigned count_zero_crossings(const float *pcm, size_t frames)
{
    unsigned zc = 0;
    for (size_t f = 1; f < frames; ++f) {
        float prev = pcm[(f - 1) * 2];
        float cur = pcm[f * 2];
        if ((prev <= 0.0f && cur > 0.0f) || (prev >= 0.0f && cur < 0.0f))
            zc++;
    }
    return zc;
}

static double pair_diff_rms(const float *a, const float *b, size_t frames)
{
    double sq = 0.0;
    for (size_t f = 0; f < frames; ++f) {
        double dl = (double)a[f * 2] - (double)b[f * 2];
        double dr = (double)a[f * 2 + 1] - (double)b[f * 2 + 1];
        sq += dl * dl + dr * dr;
    }
    return sqrt(sq / ((double)frames * 2.0));
}

static bool test_drum_kit_hits(const char *sdk_library)
{
    static const unsigned drum_notes[3] = { 60u, 64u, 67u }; // C4 kick, E4 hat, G4 snare.
    float *buffers[3] = { NULL, NULL, NULL };
    size_t frame_counts[3] = { 0, 0, 0 };
    unsigned zc[3] = { 0, 0, 0 };

    for (unsigned d = 0; d < 3; ++d) {
        BoatMusicPackage pkg;
        init_single_voice_package(&pkg, &BANK_CASES[11]); // drum-kit
        pkg.moods[0].note_count = 1;
        pkg.moods[1].first_note = 1;
        pkg.note_count = 2;
        pkg.notes[0] = (BoatMusicNote) {
            .tick = 0, .duration = 96, .part = 0, .note = drum_notes[d], .velocity = 110
        };
        pkg.notes[1] = (BoatMusicNote) {
            .tick = 0, .duration = 96, .part = 0, .note = drum_notes[d], .velocity = 90
        };
        BoatMusicRenderStats stats = { 0 };
        char error[256] = { 0 };
        CHECK(boat_music_render(
            &pkg, 0, 1, sdk_library, &buffers[d], &frame_counts[d], &stats, error, sizeof(error)));
        CHECK(frame_counts[d] > 24000);
        double hit_rms = window_rms(buffers[d], 0, 24000);
        float hit_peak = window_peak(buffers[d], 0, 24000);
        CHECK(hit_rms > 0.001 && hit_peak < 0.8f);
        zc[d] = count_zero_crossings(buffers[d], 24000);
    }

    CHECK(frame_counts[0] == frame_counts[1] && frame_counts[1] == frame_counts[2]);
    CHECK(pair_diff_rms(buffers[0], buffers[1], 24000) > 0.001);
    CHECK(pair_diff_rms(buffers[0], buffers[2], 24000) > 0.001);
    CHECK(pair_diff_rms(buffers[1], buffers[2], 24000) > 0.001);
    // Kick is low-frequency, snare is mid-band, closed hi-hat is high-frequency noise.
    CHECK(zc[0] < zc[2] && zc[2] < zc[1]);
    printf("drum-kit hits: zc_kick=%u zc_snare=%u zc_hat=%u\n", zc[0], zc[2], zc[1]);

    for (unsigned d = 0; d < 3; ++d)
        free(buffers[d]);
    return true;
}

static bool decode_bundle_with_bank(
    const char *source, const char *bank, BoatMusicPackage *out, BoatPluginDiagnostic *diag)
{
    char digest[65];
    boat_music_sha256_hex(bank, strlen(bank), digest);
    char manifest[4096];
    snprintf(manifest, sizeof(manifest),
        "{\"id\":\"test.bank-groove\",\"name\":\"Bank Groove\",\"api\":1,\"kind\":\"free\","
        "\"entry\":\"main.lua\",\"location\":\"outer\","
        "\"capabilities\":[\"free.define\",\"music.define\"],\"state_version\":1,"
        "\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","
        "\"format\":\"proteus.synth-bank.v1\",\"bytes\":%zu,\"sha256\":\"%s\"}]}",
        strlen(bank), digest);
    BoatPluginBundle bundle = {
        .manifest = manifest,
        .manifest_size = strlen(manifest),
        .source = source,
        .source_size = strlen(source),
    };
    return boat_music_package_decode(&bundle, bank, strlen(bank), out, diag) == BOAT_PLUGIN_OK;
}

static bool render_range(BoatMusicEngine *engine, float *pcm, uint64_t start, uint64_t end)
{
    char error[256] = { 0 };
    CHECK(end >= start);
    CHECK(boat_music_engine_render(
        engine, pcm + start * 2, (unsigned)(end - start), error, sizeof(error)));
    return true;
}

static bool test_multipart_groove_and_lifecycle(const char *sdk_library)
{
    static const char BANK_GROOVE[]
        = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":["
          "{\"id\":\"pad\",\"wave\":\"juno-pad\",\"attack_ms\":80,\"release_ms\":800,"
          "\"polyphony\":4},"
          "{\"id\":\"bass\",\"wave\":\"sh101-bass\",\"attack_ms\":8,\"release_ms\":180,"
          "\"polyphony\":2},"
          "{\"id\":\"keys\",\"wave\":\"fm-epiano\",\"attack_ms\":6,\"release_ms\":200,"
          "\"polyphony\":3},"
          "{\"id\":\"drums\",\"wave\":\"drum-kit\",\"attack_ms\":4,\"release_ms\":40,"
          "\"polyphony\":3}]}";

    static const char SRC_GROOVE[]
        = "return { free={version=1}, music={version=1,cue='harbour',bank='instruments',"
          "tempo_milli_bpm=120000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,"
          "parts={{id='pad',voice='pad'},{id='bass',voice='bass'},{id='keys',voice='keys'},"
          "{id='drums',voice='drums'}},"
          "default_mood='calm',moods={"
          "{id='calm',controls={"
          "{part='pad',gain=0.35,brightness=0.25},"
          "{part='bass',gain=0.40,brightness=0.30},"
          "{part='keys',gain=0.30,brightness=0.35},"
          "{part='drums',gain=0.25,brightness=0.40}},"
          "notes={"
          "{tick=0,duration=192,part='pad',note=60,velocity=90},"
          "{tick=0,duration=192,part='pad',note=67,velocity=85},"
          "{tick=0,duration=144,part='bass',note=48,velocity=100},"
          "{tick=192,duration=144,part='bass',note=43,velocity=100},"
          "{tick=48,duration=96,part='keys',note=64,velocity=95},"
          "{tick=240,duration=96,part='keys',note=71,velocity=95},"
          "{tick=0,duration=48,part='drums',note=60,velocity=110},"
          "{tick=96,duration=48,part='drums',note=64,velocity=90},"
          "{tick=192,duration=48,part='drums',note=67,velocity=105},"
          "{tick=288,duration=48,part='drums',note=64,velocity=90}}},"
          "{id='drive',controls={"
          "{part='pad',gain=0.90,brightness=0.95},"
          "{part='bass',gain=0.95,brightness=0.95},"
          "{part='keys',gain=0.90,brightness=0.95},"
          "{part='drums',gain=0.85,brightness=0.95}},"
          "notes={"
          "{tick=0,duration=192,part='pad',note=60,velocity=105},"
          "{tick=0,duration=192,part='pad',note=64,velocity=100},"
          "{tick=0,duration=192,part='pad',note=67,velocity=100},"
          "{tick=0,duration=96,part='bass',note=48,velocity=115},"
          "{tick=96,duration=96,part='bass',note=48,velocity=110},"
          "{tick=192,duration=96,part='bass',note=55,velocity=115},"
          "{tick=288,duration=48,part='bass',note=53,velocity=110},"
          "{tick=0,duration=96,part='keys',note=72,velocity=105},"
          "{tick=192,duration=96,part='keys',note=74,velocity=105},"
          "{tick=0,duration=48,part='drums',note=60,velocity=120},"
          "{tick=96,duration=48,part='drums',note=67,velocity=115},"
          "{tick=192,duration=48,part='drums',note=60,velocity=120},"
          "{tick=288,duration=48,part='drums',note=64,velocity=105}}}}}}";

    static const char BANK_ALT[]
        = "{\"version\":1,\"format\":\"proteus.synth-bank\",\"voices\":["
          "{\"id\":\"strings\",\"wave\":\"juno-strings\",\"attack_ms\":120,\"release_ms\":2000,"
          "\"polyphony\":2},"
          "{\"id\":\"kick\",\"wave\":\"punch-kick\",\"attack_ms\":4,\"release_ms\":120,"
          "\"polyphony\":2}]}";

    static const char SRC_ALT[]
        = "return { free={version=1}, music={version=1,cue='harbour',bank='instruments',"
          "tempo_milli_bpm=120000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,"
          "parts={{id='strings',voice='strings'},{id='kick',voice='kick'}},"
          "default_mood='calm',moods={"
          "{id='calm',controls={{part='strings',gain=0.75,brightness=0.80},"
          "{part='kick',gain=0.80,brightness=0.90}},"
          "notes={{tick=0,duration=192,part='strings',note=60,velocity=100},"
          "{tick=0,duration=48,part='kick',note=48,velocity=110},"
          "{tick=192,duration=48,part='kick',note=48,velocity=110}}},"
          "{id='drive',controls={{part='strings',gain=0.85,brightness=0.95},"
          "{part='kick',gain=0.90,brightness=0.95}},"
          "notes={{tick=0,duration=192,part='strings',note=67,velocity=105},"
          "{tick=0,duration=48,part='kick',note=48,velocity=120}}}}}}";

    static const char SRC_SILENT[]
        = "return { free={version=1}, music={version=1,cue='harbour',bank='instruments',"
          "tempo_milli_bpm=120000,beats_per_bar=4,ticks_per_quarter=96,phrase_ticks=384,"
          "transition_ticks=384,"
          "parts={{id='strings',voice='strings'},{id='kick',voice='kick'}},"
          "default_mood='calm',moods={"
          "{id='calm',controls={{part='strings',gain=0.0,brightness=0.5},"
          "{part='kick',gain=0.0,brightness=0.5}},"
          "notes={{tick=0,duration=96,part='strings',note=60,velocity=90}}},"
          "{id='drive',controls={{part='strings',gain=0.8,brightness=0.8},"
          "{part='kick',gain=0.8,brightness=0.8}},"
          "notes={{tick=0,duration=96,part='strings',note=64,velocity=90}}}}}}";

    BoatMusicPackage pkg_groove, pkg_alt, pkg_silent;
    BoatPluginDiagnostic diag = { 0 };
    CHECK(decode_bundle_with_bank(SRC_GROOVE, BANK_GROOVE, &pkg_groove, &diag));
    CHECK(decode_bundle_with_bank(SRC_ALT, BANK_ALT, &pkg_alt, &diag));
    CHECK(decode_bundle_with_bank(SRC_SILENT, BANK_ALT, &pkg_silent, &diag));

    // At 120 BPM, 1 phrase (384 ticks = 4 beats) = 96,000 frames (2.0s).
    const uint64_t bar = 96000ULL;
    const uint64_t retire_plus = BOAT_MUSIC_RETIRE_FRAMES + 4800ULL;
    const uint64_t total_frames = bar * 3ULL + retire_plus;
    float *pcm = calloc((size_t)total_frames * 2, sizeof(float));
    CHECK(pcm != NULL);

    char error[256] = { 0 };
    BoatMusicEngine engine;
    CHECK(boat_music_engine_init(&engine, sdk_library, error, sizeof(error)));
    CHECK(boat_music_engine_start(&engine, &pkg_groove, 1u, 123u, &diag, error, sizeof(error)));

    // Bar 0: 'calm' mood, then request 'drive' at bar/2 so switch lands at bar 1 (frame 96k).
    CHECK(render_range(&engine, pcm, 0, bar / 2));
    CHECK(boat_music_engine_request_mood(&engine, "harbour", "drive", 1u, 1u, &diag));
    CHECK(render_range(&engine, pcm, bar / 2, bar * 2 - 24000ULL));

    BoatMusicEngineSnapshot snap = { 0 };
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.stats.mood_switches == 1 && !strcmp(snap.active_mood_id, "drive"));
    double calm_rms = window_rms(pcm, 2400, (size_t)bar - 2400);
    double drive_rms = window_rms(pcm, (size_t)bar + 2400, (size_t)(bar * 2 - 24000ULL));
    CHECK(calm_rms > 0.001 && drive_rms > calm_rms * 1.4);

    // Stage & commit pkg_alt before bar 2 (192k), render past bar 2 so pkg_groove begins retiring
    // (192k..312k), then stage & commit pkg_silent before bar 3 (288k) so 3 slots overlap at 300k.
    CHECK(boat_music_engine_stage_package(&engine, &pkg_alt, &diag, error, sizeof(error)));
    CHECK(boat_music_engine_commit(&engine, &diag));
    CHECK(render_range(&engine, pcm, bar * 2 - 24000ULL, bar * 2 + 24000ULL));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 2 && snap.retiring_count == 1 && snap.occupied_slots == 2);

    CHECK(boat_music_engine_stage_package(&engine, &pkg_silent, &diag, error, sizeof(error)));
    CHECK(boat_music_engine_commit(&engine, &diag));
    CHECK(render_range(&engine, pcm, bar * 2 + 24000ULL, bar * 3 + 12000ULL));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.active_revision == 3 && snap.retiring_count == 2 && snap.occupied_slots == 3);
    CHECK(snap.stats.max_concurrent_slots == 3);

    // Drain remaining retiring tail (until bar*3 + 120,000) and post-free silence.
    CHECK(render_range(&engine, pcm, bar * 3 + 12000ULL, total_frames));
    boat_music_engine_snapshot(&engine, &snap);
    CHECK(snap.retiring_count == 0 && snap.occupied_slots == 1);
    CHECK(snap.stats.retire_completions == 2 && snap.stats.non_finite == 0);
    CHECK(snap.stats.peak > 0.001 && snap.stats.peak < 0.8);

    for (size_t s = 0; s < (size_t)total_frames * 2; ++s)
        CHECK(isfinite(pcm[s]) && fabsf(pcm[s]) < 0.8f);
    float tail_end_peak = window_peak(pcm, (size_t)(total_frames - 4800), (size_t)total_frames);
    CHECK(tail_end_peak < 1e-4f);

    printf("multipart groove: calm_rms=%.5f drive_rms=%.5f max_slots=%u completions=%u "
           "tail_end=%.7f\n",
        calm_rms, drive_rms, snap.stats.max_concurrent_slots, snap.stats.retire_completions,
        tail_end_peak);

    boat_music_engine_shutdown(&engine);
    free(pcm);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s /absolute/path/to/sunvox.dylib\n", argv[0]);
        return 2;
    }
    if (!boat_music_engine_has_backend()) {
        fprintf(stderr, "boat_music_engine_has_backend() returned false in SunVox build\n");
        return 1;
    }
    const char *sdk_library = argv[1];
    if (!test_specs_and_legacy_metadata(sdk_library) || !test_all_14_voices_render(sdk_library)
        || !test_drum_kit_hits(sdk_library) || !test_multipart_groove_and_lifecycle(sdk_library))
        return 1;
    printf("music bank render: %u checks passed\n", checks);
    return 0;
}
