#include "audio/boat_radio_dsp.h"

#include <flite.h>

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RADIO_PI 3.14159265358979323846f

typedef struct Biquad {
    float b0, b1, b2;
    float a1, a2;
    float z1, z2;
} Biquad;

static void biquad_reset(Biquad *q)
{
    q->z1 = 0.0f;
    q->z2 = 0.0f;
}

static void biquad_highpass(Biquad *q, float sample_rate, float cutoff_hz, float q_factor)
{
    float w0 = 2.0f * RADIO_PI * cutoff_hz / sample_rate;
    float cw = cosf(w0);
    float sw = sinf(w0);
    float alpha = sw / (2.0f * q_factor);
    float a0 = 1.0f + alpha;
    q->b0 = ((1.0f + cw) * 0.5f) / a0;
    q->b1 = -(1.0f + cw) / a0;
    q->b2 = ((1.0f + cw) * 0.5f) / a0;
    q->a1 = (-2.0f * cw) / a0;
    q->a2 = (1.0f - alpha) / a0;
    biquad_reset(q);
}

static void biquad_lowpass(Biquad *q, float sample_rate, float cutoff_hz, float q_factor)
{
    float w0 = 2.0f * RADIO_PI * cutoff_hz / sample_rate;
    float cw = cosf(w0);
    float sw = sinf(w0);
    float alpha = sw / (2.0f * q_factor);
    float a0 = 1.0f + alpha;
    q->b0 = ((1.0f - cw) * 0.5f) / a0;
    q->b1 = (1.0f - cw) / a0;
    q->b2 = ((1.0f - cw) * 0.5f) / a0;
    q->a1 = (-2.0f * cw) / a0;
    q->a2 = (1.0f - alpha) / a0;
    biquad_reset(q);
}

static void biquad_peaking(
    Biquad *q, float sample_rate, float center_hz, float q_factor, float gain_db)
{
    float a = powf(10.0f, gain_db / 40.0f);
    float w0 = 2.0f * RADIO_PI * center_hz / sample_rate;
    float cw = cosf(w0);
    float sw = sinf(w0);
    float alpha = sw / (2.0f * q_factor);
    float a0 = 1.0f + alpha / a;
    q->b0 = (1.0f + alpha * a) / a0;
    q->b1 = (-2.0f * cw) / a0;
    q->b2 = (1.0f - alpha * a) / a0;
    q->a1 = (-2.0f * cw) / a0;
    q->a2 = (1.0f - alpha / a) / a0;
    biquad_reset(q);
}

static inline float biquad_process(Biquad *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static float noise_next(uint32_t *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return (float)(*state >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

cst_voice *register_cmu_us_kal(const char *voxdir);

BoatRadioClip boat_radio_synthesize(const char *text, bool helm)
{
    BoatRadioClip clip = { 0 };
    if (!text || !text[0])
        return clip;
    static cst_voice *voice;
    if (!voice) {
        flite_init();
        voice = register_cmu_us_kal(NULL);
        if (!voice)
            return clip;
    }
    feat_set_float(voice->features, "duration_stretch", helm ? 1.f : 1.08f);
    feat_set_float(voice->features, "int_f0_target_mean", helm ? 95.f : 79.8f);
    feat_set_float(voice->features, "int_f0_target_stddev", helm ? 3.5f : 11.f);
    cst_wave *wave = flite_text_to_wave(text, voice);
    if (!wave)
        return clip;

    // kal8 to 48 kHz, allowing 55 ms for keying and 160 ms for the squelch tail.
    enum { lead_in = 2640, tail_out = 7680, ratio = 6 };
    int count = wave->num_samples;
    if (wave->sample_rate != 8000 || count <= 0
        || count > (RADIO_RATE * RADIO_MAX_SECONDS - lead_in - tail_out) / ratio) {
        delete_wave(wave);
        return clip;
    }
    int speech_48k = count * ratio;
    int total = lead_in + speech_48k + tail_out;
    float *out = calloc((int)total, sizeof(float));
    if (!out) {
        delete_wave(wave);
        return clip;
    }

    float peak = 32.f;
    for (int i = 0; i < count; ++i)
        peak = fmaxf(peak, fabsf((float)wave->samples[i]));
    for (int i = 0; i < speech_48k; ++i) {
        int idx = i / ratio;
        float frac = (float)(i % ratio) / ratio;
        float s0 = wave->samples[idx];
        float s1 = idx + 1 < count ? wave->samples[idx + 1] : 0.f;
        out[lead_in + i] = (s0 + (s1 - s0) * frac) * (.72f / peak);
    }
    delete_wave(wave);

    const float sr = RADIO_RATE;
    Biquad hp1, hp2, mid_boost, lp1, lp2;
    if (!helm) {
        biquad_highpass(&hp1, sr, 340.0f, 0.7071f);
        biquad_highpass(&hp2, sr, 340.0f, 0.7071f);
        biquad_peaking(&mid_boost, sr, 1550.0f, 1.15f, 5.5f);
        biquad_lowpass(&lp1, sr, 2650.0f, 0.7071f);
        biquad_lowpass(&lp2, sr, 2650.0f, 0.7071f);
    } else {
        biquad_highpass(&hp1, sr, 250.0f, 0.7071f);
        biquad_highpass(&hp2, sr, 250.0f, 0.7071f);
        biquad_peaking(&mid_boost, sr, 1250.0f, 0.95f, 3.0f);
        biquad_lowpass(&lp1, sr, 3300.0f, 0.7071f);
        biquad_lowpass(&lp2, sr, 3300.0f, 0.7071f);
    }

    Biquad noise_hp, noise_lp;
    biquad_highpass(&noise_hp, sr, 480.0f, 0.7071f);
    biquad_lowpass(&noise_lp, sr, 2900.0f, 0.7071f);

    enum { PA_DELAY_SAMPLES = 912 };
    float pa_delay[PA_DELAY_SAMPLES];
    memset(pa_delay, 0, sizeof(pa_delay));
    int pa_pos = 0;

    float drive = 1.85f;
    if (helm)
        drive *= 0.75f;
    float norm = 1.0f / tanhf(drive);

    uint32_t rng = 0x51a7c391u;
    float env = 0.0f;
    int open_burst_end = (int)(0.028f * sr);
    int close_start = lead_in + speech_48k;
    int close_burst_end = close_start + (int)(0.105f * sr);

    float sum = 0.f;
    for (int i = 0; i < total; i++) {
        float x = out[i];

        float ax = fabsf(x);
        env += (ax > env ? 0.008f : 0.0005f) * (ax - env);

        x = biquad_process(&hp1, x);
        x = biquad_process(&mid_boost, x);
        x = biquad_process(&lp1, x);

        {
            float raw_noise = noise_next(&rng);
            float radio_noise = biquad_process(&noise_lp, biquad_process(&noise_hp, raw_noise));
            float hiss = 0.0f;

            if (i < open_burst_end) {
                float t = (float)i / (float)open_burst_end;
                float burst = sinf(t * RADIO_PI);
                float click = (i < 120) ? (1.0f - (float)i / 120.0f) * 0.25f : 0.0f;
                hiss = radio_noise * (0.26f * burst) + click;
            } else if (i < close_start) {
                float carrier = (!helm) ? 0.036f : 0.014f;
                float duck = 1.0f / (1.0f + env * 5.0f);
                hiss = radio_noise * carrier * (0.35f + 0.65f * duck);
            } else if (i < close_burst_end) {
                float t = (float)(i - close_start) / (float)(close_burst_end - close_start);
                float env_tail = (t < 0.08f) ? (t / 0.08f) : expf(-(t - 0.08f) * 4.2f);
                float click = (t > 0.88f && t < 0.94f) ? -0.14f : 0.0f;
                hiss = radio_noise * (0.30f * env_tail) + click;
            }
            x += hiss;
        }

        x = tanhf(x * drive) * norm;
        x = biquad_process(&hp2, x);
        x = biquad_process(&lp2, x);

        if (helm) {
            float delayed = pa_delay[pa_pos];
            pa_delay[pa_pos] = x + delayed * 0.16f;
            pa_pos = (pa_pos + 1) % PA_DELAY_SAMPLES;
            x = x * 0.88f + delayed * 0.22f;
        }

        out[i] = x * 0.82f;
        sum += out[i] * out[i];
        if ((i + 1) % RADIO_LEVEL_FRAMES == 0) {
            float rms = sqrtf(sum / RADIO_LEVEL_FRAMES);
            clip.levels[i / RADIO_LEVEL_FRAMES] = fminf(1.f, fmaxf(0.f, (rms - .012f) * 9.f));
            sum = 0.f;
        }
    }

    clip.samples = out;
    clip.frames = total;
    return clip;
}
