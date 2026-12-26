#include "flite_speech.h"

#include <stdlib.h>

#ifdef PROTEUS_HAS_FLITE
#include <flite.h>

cst_voice *register_cmu_us_kal16(const char *voxdir);
cst_voice *register_cmu_us_kal(const char *voxdir);
cst_voice *register_cmu_us_rms(const char *voxdir);
cst_voice *register_cmu_us_slt(const char *voxdir);
cst_voice *register_cmu_us_awb(const char *voxdir);

static bool g_flite_ready = false;
static cst_voice *g_voices[FLITE_VOICE_COUNT];
static float g_default_f0_mean[FLITE_VOICE_COUNT];
static float g_default_f0_stddev[FLITE_VOICE_COUNT];

static void flite_ensure_init(void)
{
    if (g_flite_ready)
        return;
    flite_init();
    g_voices[FLITE_VOICE_KAL16] = register_cmu_us_kal16(NULL);
    g_voices[FLITE_VOICE_KAL] = register_cmu_us_kal(NULL);
    g_voices[FLITE_VOICE_RMS] = register_cmu_us_rms(NULL);
    g_voices[FLITE_VOICE_SLT] = register_cmu_us_slt(NULL);
    g_voices[FLITE_VOICE_AWB] = register_cmu_us_awb(NULL);
    for (int i = 0; i < FLITE_VOICE_COUNT; i++) {
        if (g_voices[i]) {
            g_default_f0_mean[i] = get_param_float(g_voices[i]->features, "int_f0_target_mean",
                (i == FLITE_VOICE_SLT) ? 185.0f : 105.0f);
            g_default_f0_stddev[i]
                = get_param_float(g_voices[i]->features, "int_f0_target_stddev", 15.0f);
        }
    }
    g_flite_ready = true;
}
#endif

bool flite_speech_available(void)
{
#ifdef PROTEUS_HAS_FLITE
    return true;
#else
    return false;
#endif
}

FliteSpeechParams flite_speech_default_params(void)
{
    return (FliteSpeechParams) {
        .voice = FLITE_VOICE_KAL16,
        .pitch_scale = 1.0f,
        .duration_stretch = 1.0f,
        .monotone = false,
    };
}

const char *flite_speech_voice_name(FliteVoiceId voice)
{
    static const char *const names[FLITE_VOICE_COUNT] = {
        "kal16",
        "kal8",
        "rms",
        "slt",
        "awb",
    };
    if ((unsigned)voice >= FLITE_VOICE_COUNT)
        return "kal16";
    return names[voice];
}

bool flite_speech_render(const char *text, FliteSpeechParams params, float **out_samples,
    size_t *out_count, int *out_sample_rate)
{
    *out_samples = NULL;
    *out_count = 0;
    *out_sample_rate = 16000;

#ifndef PROTEUS_HAS_FLITE
    (void)text;
    (void)params;
    return false;
#else
    if (!text || !text[0])
        return false;

    flite_ensure_init();
    int id = (unsigned)params.voice < FLITE_VOICE_COUNT ? (int)params.voice : FLITE_VOICE_KAL16;
    cst_voice *v = g_voices[id];
    if (!v)
        return false;

    float pitch_scale = params.pitch_scale;
    if (pitch_scale < 0.5f)
        pitch_scale = 0.5f;
    else if (pitch_scale > 1.8f)
        pitch_scale = 1.8f;

    float stretch = params.duration_stretch;
    if (stretch < 0.55f)
        stretch = 0.55f;
    else if (stretch > 1.8f)
        stretch = 1.8f;

    feat_set_float(v->features, "duration_stretch", stretch);
    feat_set_float(v->features, "int_f0_target_mean", g_default_f0_mean[id] * pitch_scale);
    feat_set_float(
        v->features, "int_f0_target_stddev", params.monotone ? 3.5f : g_default_f0_stddev[id]);

    cst_wave *wave = flite_text_to_wave(text, v);
    if (!wave || wave->num_samples <= 0) {
        if (wave)
            delete_wave(wave);
        return false;
    }

    size_t count = (size_t)wave->num_samples;
    float *samples = (float *)malloc(count * sizeof(float));
    if (!samples) {
        delete_wave(wave);
        return false;
    }
    for (size_t i = 0; i < count; i++)
        samples[i] = (float)wave->samples[i] * (1.0f / 32768.0f);

    *out_samples = samples;
    *out_count = count;
    *out_sample_rate = wave->sample_rate > 0 ? wave->sample_rate : 16000;
    delete_wave(wave);
    return true;
#endif
}
