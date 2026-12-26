#include "marine_radio.h"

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

MarineRadioConfig marine_radio_default_config(void)
{
    return (MarineRadioConfig) {
        .mode = MARINE_RADIO_VHF,
        .squelch = true,
        .drive = 1.9f,
    };
}

const char *marine_radio_mode_name(MarineRadioMode mode)
{
    static const char *const names[MARINE_RADIO_MODE_COUNT] = {
        "VHF MARINE",
        "BRIDGE PA",
        "RAW KLATT",
    };
    if ((unsigned)mode >= MARINE_RADIO_MODE_COUNT)
        return "VHF MARINE";
    return names[mode];
}

bool marine_radio_render_phrase(const char *text, SoloudSpeechParams speech,
    MarineRadioConfig radio, float **out_samples, size_t *out_count)
{
    *out_samples = NULL;
    *out_count = 0;

    float *src = NULL;
    size_t src_count = 0;
    if (!soloud_speech_render(text, speech, &src, &src_count) || src_count == 0) {
        free(src);
        return false;
    }

    // Normalize speech peak gently before DSP so waveforms have comparable loudness.
    float src_peak = 0.001f;
    for (size_t i = 0; i < src_count; i++) {
        float a = fabsf(src[i]);
        if (a > src_peak)
            src_peak = a;
    }
    float src_gain = 0.72f / src_peak;
    for (size_t i = 0; i < src_count; i++)
        src[i] *= src_gain;

    const float sr = (float)MARINE_RADIO_SAMPLE_RATE;
    const double ratio = (double)SOLOUD_SPEECH_SAMPLE_RATE / (double)MARINE_RADIO_SAMPLE_RATE;
    size_t speech_48k = (size_t)((double)src_count / ratio) + 1;

    bool use_squelch = radio.squelch && radio.mode != MARINE_RADIO_RAW;
    size_t lead_in = use_squelch ? (size_t)(0.055f * sr) : (size_t)(0.010f * sr);
    size_t tail_out = use_squelch ? (size_t)(0.160f * sr) : (size_t)(0.040f * sr);
    size_t total = lead_in + speech_48k + tail_out;

    float *out = (float *)calloc(total, sizeof(float));
    if (!out) {
        free(src);
        return false;
    }

    // Linearly resample 11025 Hz Klatt output to 48000 Hz into the speech window.
    for (size_t i = 0; i < speech_48k; i++) {
        double pos = (double)i * ratio;
        size_t idx = (size_t)pos;
        float frac = (float)(pos - (double)idx);
        float s0 = idx < src_count ? src[idx] : 0.0f;
        float s1 = (idx + 1) < src_count ? src[idx + 1] : 0.0f;
        out[lead_in + i] = s0 + (s1 - s0) * frac;
    }
    free(src);

    if (radio.mode == MARINE_RADIO_RAW) {
        // Gentle anti-imaging low-pass at 5 kHz so 11 kHz steps don't buzz harshly at 48 kHz.
        Biquad lp;
        biquad_lowpass(&lp, sr, 4900.0f, 0.7071f);
        for (size_t i = 0; i < total; i++)
            out[i] = biquad_process(&lp, out[i]) * 0.80f;
        *out_samples = out;
        *out_count = total;
        return true;
    }

    // Marine VHF or Bridge PA filter chain.
    Biquad hp1, hp2, mid_boost, lp1, lp2;
    if (radio.mode == MARINE_RADIO_VHF) {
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

    // Separate bandpass for squelch noise so static sits naturally inside the radio channel.
    Biquad noise_hp, noise_lp;
    biquad_highpass(&noise_hp, sr, 480.0f, 0.7071f);
    biquad_lowpass(&noise_lp, sr, 2900.0f, 0.7071f);

    // Optional short cabin slapback delay buffer for BRIDGE PA (~19 ms at 48 kHz).
    enum { PA_DELAY_SAMPLES = 912 };
    float pa_delay[PA_DELAY_SAMPLES];
    memset(pa_delay, 0, sizeof(pa_delay));
    size_t pa_pos = 0;

    float drive = radio.drive > 0.5f ? radio.drive : 1.9f;
    if (radio.mode == MARINE_RADIO_BRIDGE_PA)
        drive *= 0.75f;
    float norm = 1.0f / tanhf(drive);

    uint32_t rng = 0x51a7c391u;
    float env = 0.0f;
    size_t open_burst_end = (size_t)(0.028f * sr);
    size_t close_start = lead_in + speech_48k;
    size_t close_burst_end = close_start + (size_t)(0.105f * sr);

    for (size_t i = 0; i < total; i++) {
        float x = out[i];

        // Track speech envelope to duck carrier hiss slightly during active syllables (FM capture).
        float ax = fabsf(x);
        env += (ax > env ? 0.008f : 0.0005f) * (ax - env);

        // Pre-filter voice through the mic/channel bandpass before RF clipping.
        x = biquad_process(&hp1, x);
        x = biquad_process(&mid_boost, x);
        x = biquad_process(&lp1, x);

        if (use_squelch) {
            float raw_noise = noise_next(&rng);
            float radio_noise = biquad_process(&noise_lp, biquad_process(&noise_hp, raw_noise));
            float hiss = 0.0f;

            if (i < open_burst_end) {
                // PTT key-down burst + tiny mechanical click.
                float t = (float)i / (float)open_burst_end;
                float burst = sinf(t * RADIO_PI);
                float click = (i < 120) ? (1.0f - (float)i / 120.0f) * 0.25f : 0.0f;
                hiss = radio_noise * (0.28f * burst) + click;
            } else if (i < close_start) {
                // Quiet carrier floor while transmitting.
                float carrier = (radio.mode == MARINE_RADIO_VHF) ? 0.042f : 0.015f;
                float duck = 1.0f / (1.0f + env * 5.0f);
                hiss = radio_noise * carrier * (0.35f + 0.65f * duck);
            } else if (i < close_burst_end) {
                // Classic VHF squelch tail ("ksshh-chk") when carrier drops.
                float t = (float)(i - close_start) / (float)(close_burst_end - close_start);
                float env_tail = (t < 0.08f) ? (t / 0.08f) : expf(-(t - 0.08f) * 4.2f);
                float click = (t > 0.88f && t < 0.94f) ? -0.14f : 0.0f;
                hiss = radio_noise * (0.34f * env_tail) + click;
            }
            x += hiss;
        }

        // RF soft-limiting / saturation, then final steep channel bandpass.
        x = tanhf(x * drive) * norm;
        x = biquad_process(&hp2, x);
        x = biquad_process(&lp2, x);

        if (radio.mode == MARINE_RADIO_BRIDGE_PA) {
            float delayed = pa_delay[pa_pos];
            pa_delay[pa_pos] = x + delayed * 0.16f;
            pa_pos = (pa_pos + 1) % PA_DELAY_SAMPLES;
            x = x * 0.88f + delayed * 0.22f;
        }

        out[i] = x * 0.82f;
    }

    *out_samples = out;
    *out_count = total;
    return true;
}
