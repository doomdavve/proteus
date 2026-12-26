// Standalone C17 port of SoLoud's public-domain / CC0 Klatt formant speech synthesizer
// (originally rsynth by Nick Ing-Simmons, refactored and placed in the public domain / CC0
// by Jari Komppa).

#include "soloud_darray.h"
#include "soloud_speech.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define KLATT_PI 3.1415926535897932384626433832795f

typedef struct KlattResonator {
    float a, b, c;
    float p1, p2;
} KlattResonator;

static void resonator_init(KlattResonator *r, int frequency, int bandwidth, int samplerate)
{
    float arg = (-KLATT_PI / (float)samplerate) * (float)bandwidth;
    float radius = expf(arg);
    r->c = -(radius * radius);
    arg = (-2.0f * KLATT_PI / (float)samplerate) * (float)frequency;
    r->b = radius * cosf(arg) * 2.0f;
    r->a = 1.0f - r->b - r->c;
}

static void antiresonator_init(KlattResonator *r, int frequency, int bandwidth, int samplerate)
{
    resonator_init(r, frequency, bandwidth, samplerate);
    r->a = 1.0f / r->a;
    r->b *= -r->a;
    r->c *= -r->a;
}

static inline void resonator_set_gain(KlattResonator *r, float gain) { r->a *= gain; }

static inline float resonator_step(KlattResonator *r, float input)
{
    float x = r->a * input + r->b * r->p1 + r->c * r->p2;
    r->p2 = r->p1;
    r->p1 = x;
    return x;
}

static inline float antiresonator_step(KlattResonator *r, float input)
{
    float x = r->a * input + r->b * r->p1 + r->c * r->p2;
    r->p2 = r->p1;
    r->p1 = input;
    return x;
}

typedef struct KlattInterp {
    float steady;
    float fixed;
    signed char proportion;
    signed char ext_delay;
    signed char int_delay;
} KlattInterp;

enum {
    ELM_FN,
    ELM_F1,
    ELM_F2,
    ELM_F3,
    ELM_B1,
    ELM_B2,
    ELM_B3,
    ELM_AN,
    ELM_A1,
    ELM_A2,
    ELM_A3,
    ELM_A4,
    ELM_A5,
    ELM_A6,
    ELM_AB,
    ELM_AV,
    ELM_AVC,
    ELM_ASP,
    ELM_AF,
    ELM_COUNT
};

typedef struct KlattElement {
    const char *name;
    signed char rk;
    signed char du;
    signed char ud;
    unsigned char font;
    const char *dict;
    const char *ipa;
    int feat;
    KlattInterp interp[ELM_COUNT];
} KlattElement;

enum {
    ELM_FEATURE_ALV = 0x00000001,
    ELM_FEATURE_APR = 0x00000002,
    ELM_FEATURE_BCK = 0x00000004,
    ELM_FEATURE_BLB = 0x00000008,
    ELM_FEATURE_CNT = 0x00000010,
    ELM_FEATURE_DNT = 0x00000020,
    ELM_FEATURE_FNT = 0x00000040,
    ELM_FEATURE_FRC = 0x00000080,
    ELM_FEATURE_GLT = 0x00000100,
    ELM_FEATURE_HGH = 0x00000200,
    ELM_FEATURE_LAT = 0x00000400,
    ELM_FEATURE_LBD = 0x00000800,
    ELM_FEATURE_LBV = 0x00001000,
    ELM_FEATURE_LMD = 0x00002000,
    ELM_FEATURE_LOW = 0x00004000,
    ELM_FEATURE_MDL = 0x00008000,
    ELM_FEATURE_NAS = 0x00010000,
    ELM_FEATURE_PAL = 0x00020000,
    ELM_FEATURE_PLA = 0x00040000,
    ELM_FEATURE_RND = 0x00080000,
    ELM_FEATURE_RZD = 0x00100000,
    ELM_FEATURE_SMH = 0x00200000,
    ELM_FEATURE_STP = 0x00400000,
    ELM_FEATURE_UMD = 0x00800000,
    ELM_FEATURE_UNR = 0x01000000,
    ELM_FEATURE_VCD = 0x02000000,
    ELM_FEATURE_VEL = 0x04000000,
    ELM_FEATURE_VLS = 0x08000000,
    ELM_FEATURE_VWL = 0x10000000,
};

enum {
    ELM_END = 0,
    ELM_Q,
    ELM_P,
    ELM_PY,
    ELM_PZ,
    ELM_T,
    ELM_TY,
    ELM_TZ,
    ELM_K,
    ELM_KY,
    ELM_KZ,
    ELM_B,
    ELM_BY,
    ELM_BZ,
    ELM_D,
    ELM_DY,
    ELM_DZ,
    ELM_G,
    ELM_GY,
    ELM_GZ,
    ELM_M,
    ELM_N,
    ELM_NG,
    ELM_F,
    ELM_TH,
    ELM_S,
    ELM_SH,
    ELM_X,
    ELM_H,
    ELM_V,
    ELM_QQ,
    ELM_DH,
    ELM_DI,
    ELM_Z,
    ELM_ZZ,
    ELM_ZH,
    ELM_CH,
    ELM_CI,
    ELM_J,
    ELM_JY,
    ELM_L,
    ELM_LL,
    ELM_RX,
    ELM_R,
    ELM_W,
    ELM_Y,
    ELM_I,
    ELM_E,
    ELM_AA,
    ELM_U,
    ELM_O,
    ELM_OO,
    ELM_A,
    ELM_EE,
    ELM_ER,
    ELM_AR,
    ELM_AW,
    ELM_UU,
    ELM_AI,
    ELM_IE,
    ELM_OI,
    ELM_OU,
    ELM_OV,
    ELM_OA,
    ELM_IA,
    ELM_IB,
    ELM_AIR,
    ELM_OOR,
    ELM_OR
};

#define PHONEME_COUNT 53
#define AMP_ADJ 14

typedef struct PhonemeToElements {
    int key;
    unsigned char data[8];
} PhonemeToElements;

static const PhonemeToElements phoneme_to_elements[PHONEME_COUNT] = {
    { 0x5374, { 2, ELM_CH, ELM_CI, 0, 0, 0, 0, 0 } },
    { 0x5a64, { 4, ELM_J, ELM_JY, ELM_QQ, ELM_JY, 0, 0, 0 } },
    { 0x7272, { 3, ELM_R, ELM_QQ, ELM_R, 0, 0, 0, 0 } },
    { 0x4965, { 2, ELM_AI, ELM_I, 0, 0, 0, 0, 0 } },
    { 0x4961, { 2, ELM_IE, ELM_I, 0, 0, 0, 0, 0 } },
    { 0x496f, { 2, ELM_OI, ELM_I, 0, 0, 0, 0, 0 } },
    { 0x5561, { 2, ELM_OU, ELM_OV, 0, 0, 0, 0, 0 } },
    { 0x5540, { 2, ELM_OA, ELM_OV, 0, 0, 0, 0, 0 } },
    { 0x4049, { 2, ELM_IA, ELM_IB, 0, 0, 0, 0, 0 } },
    { 0x4065, { 2, ELM_AIR, ELM_IB, 0, 0, 0, 0, 0 } },
    { 0x4055, { 2, ELM_OOR, ELM_IB, 0, 0, 0, 0, 0 } },
    { 0x404f, { 2, ELM_OR, ELM_IB, 0, 0, 0, 0, 0 } },
    { 0x556f, { 2, ELM_OI, ELM_OV, 0, 0, 0, 0, 0 } },
    { 0x0020, { 1, ELM_Q, 0, 0, 0, 0, 0, 0 } },
    { 0x0070, { 3, ELM_P, ELM_PY, ELM_PZ, 0, 0, 0, 0 } },
    { 0x0074, { 3, ELM_T, ELM_TY, ELM_TZ, 0, 0, 0, 0 } },
    { 0x006b, { 3, ELM_K, ELM_KY, ELM_KZ, 0, 0, 0, 0 } },
    { 0x0062, { 3, ELM_B, ELM_BY, ELM_BZ, 0, 0, 0, 0 } },
    { 0x0064, { 3, ELM_D, ELM_DY, ELM_DZ, 0, 0, 0, 0 } },
    { 0x0067, { 3, ELM_G, ELM_GY, ELM_GZ, 0, 0, 0, 0 } },
    { 0x006d, { 1, ELM_M, 0, 0, 0, 0, 0, 0 } },
    { 0x006e, { 1, ELM_N, 0, 0, 0, 0, 0, 0 } },
    { 0x004e, { 1, ELM_NG, 0, 0, 0, 0, 0, 0 } },
    { 0x0066, { 1, ELM_F, 0, 0, 0, 0, 0, 0 } },
    { 0x0054, { 1, ELM_TH, 0, 0, 0, 0, 0, 0 } },
    { 0x0073, { 1, ELM_S, 0, 0, 0, 0, 0, 0 } },
    { 0x0053, { 1, ELM_SH, 0, 0, 0, 0, 0, 0 } },
    { 0x0068, { 1, ELM_H, 0, 0, 0, 0, 0, 0 } },
    { 0x0076, { 3, ELM_V, ELM_QQ, ELM_V, 0, 0, 0, 0 } },
    { 0x0044, { 3, ELM_DH, ELM_QQ, ELM_DI, 0, 0, 0, 0 } },
    { 0x007a, { 3, ELM_Z, ELM_QQ, ELM_ZZ, 0, 0, 0, 0 } },
    { 0x005a, { 3, ELM_ZH, ELM_QQ, ELM_ZH, 0, 0, 0, 0 } },
    { 0x006c, { 1, ELM_L, 0, 0, 0, 0, 0, 0 } },
    { 0x0072, { 1, ELM_R, 0, 0, 0, 0, 0, 0 } },
    { 0x0052, { 1, ELM_RX, 0, 0, 0, 0, 0, 0 } },
    { 0x0077, { 1, ELM_W, 0, 0, 0, 0, 0, 0 } },
    { 0x0078, { 1, ELM_X, 0, 0, 0, 0, 0, 0 } },
    { 0x0025, { 1, ELM_QQ, 0, 0, 0, 0, 0, 0 } },
    { 0x006a, { 1, ELM_Y, 0, 0, 0, 0, 0, 0 } },
    { 0x0049, { 1, ELM_I, 0, 0, 0, 0, 0, 0 } },
    { 0x0065, { 1, ELM_E, 0, 0, 0, 0, 0, 0 } },
    { 0x0026, { 1, ELM_AA, 0, 0, 0, 0, 0, 0 } },
    { 0x0056, { 1, ELM_U, 0, 0, 0, 0, 0, 0 } },
    { 0x0030, { 1, ELM_O, 0, 0, 0, 0, 0, 0 } },
    { 0x0055, { 1, ELM_OO, 0, 0, 0, 0, 0, 0 } },
    { 0x0040, { 1, ELM_A, 0, 0, 0, 0, 0, 0 } },
    { 0x0069, { 1, ELM_EE, 0, 0, 0, 0, 0, 0 } },
    { 0x0033, { 1, ELM_ER, 0, 0, 0, 0, 0, 0 } },
    { 0x0041, { 1, ELM_AR, 0, 0, 0, 0, 0, 0 } },
    { 0x004f, { 1, ELM_AW, 0, 0, 0, 0, 0, 0 } },
    { 0x0075, { 1, ELM_UU, 0, 0, 0, 0, 0, 0 } },
    { 0x006f, { 1, ELM_OI, 0, 0, 0, 0, 0, 0 } },
    { 0x002e, { 1, ELM_END, 0, 0, 0, 0, 0, 0 } },
};

static const KlattElement g_elements[] = {
#include "soloud_speech_elements.def"
};

enum { ELEMENT_TABLE_COUNT = (int)(sizeof(g_elements) / sizeof(g_elements[0])) };

typedef struct KlattFrame {
    int f0_fundamental_freq;
    int voicing_amp_db;
    int formant1_freq;
    int formant1_bw;
    int formant2_freq;
    int formant2_bw;
    int formant3_freq;
    int formant3_bw;
    int formant4_freq;
    int formant4_bw;
    int formant5_freq;
    int formant5_bw;
    int formant6_freq;
    int formant6_bw;
    int nasal_zero_freq;
    int nasal_zero_bw;
    int nasal_pole_freq;
    int nasal_pole_bw;
    int aspiration_amp_db;
    int no_samples_in_open_period;
    int voicing_breathiness;
    int voicing_spectral_tilt_db;
    int frication_amp_db;
    int skewness_of_alternate_periods;
    int formant1_amp_db;
    int formant1_par_bw;
    int formant2_amp_db;
    int formant2_par_bw;
    int formant3_amp_db;
    int formant3_par_bw;
    int formant4_amp_db;
    int formant4_par_bw;
    int formant5_amp_db;
    int formant5_par_bw;
    int formant6_amp_db;
    int formant6_par_bw;
    int par_nasal_pole_amp_db;
    int bypass_frication_amp_db;
    int par_voicing_amp_db;
    int overall_gain_db;
} KlattFrame;

typedef struct KlattSlope {
    float value;
    int time;
} KlattSlope;

typedef struct KlattSynth {
    KlattResonator par_f1, par_f2, par_f3, par_f4, par_f5, par_f6;
    KlattResonator par_nasal_pole, nasal_pole, nasal_zero;
    KlattResonator glot_lp, downsamp_lp, output_lp;

    int base_f0;
    float base_speed;
    float base_declination;
    int base_waveform;

    int f0_flutter;
    int sample_rate;
    int nsp_fr;
    int f0_fundamental_freq;
    int voicing_amp_db;
    int skewness;
    int time_count;
    int n_per;
    int t0;
    int n_open;
    int n_mod;

    float amp_voice;
    float amp_bypas;
    float amp_aspir;
    float amp_frica;
    float amp_breth;

    int skew;
    float v_last;
    float n_last;
    float glot_last;
    float decay;
    float one_md;
    uint32_t seed;

    int element_count;
    const unsigned char *element;
    int element_index;
    KlattFrame frame;
    const KlattElement *last_element;
    int t_stress;
    int nt_stress;
    KlattSlope stress_s;
    KlattSlope stress_e;
    float top;
} KlattSynth;

static short clip16(float input)
{
    int temp = (int)input;
    if (temp < -32767)
        temp = -32767;
    else if (temp > 32767)
        temp = 32767;
    return (short)temp;
}

static float db_to_lin(int db)
{
    static const float amptable[88] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 13.0f, 14.0f, 16.0f, 18.0f, 20.0f,
        22.0f, 25.0f, 28.0f, 32.0f, 35.0f, 40.0f, 45.0f, 51.0f, 57.0f, 64.0f, 71.0f, 80.0f, 90.0f,
        101.0f, 114.0f, 128.0f, 142.0f, 159.0f, 179.0f, 202.0f, 227.0f, 256.0f, 284.0f, 318.0f,
        359.0f, 405.0f, 455.0f, 512.0f, 568.0f, 638.0f, 719.0f, 811.0f, 911.0f, 1024.0f, 1137.0f,
        1276.0f, 1438.0f, 1622.0f, 1823.0f, 2048.0f, 2273.0f, 2552.0f, 2875.0f, 3244.0f, 3645.0f,
        4096.0f, 4547.0f, 5104.0f, 5751.0f, 6488.0f, 7291.0f, 8192.0f, 9093.0f, 10207.0f, 11502.0f,
        12976.0f, 14582.0f, 16384.0f, 18350.0f, 20644.0f, 23429.0f, 26214.0f, 29491.0f, 32767.0f };
    if (db < 0)
        db = 0;
    else if (db >= 88)
        db = 87;
    return amptable[db] * 0.001f;
}

static KlattFrame klatt_frame_default(void)
{
    return (KlattFrame) {
        .f0_fundamental_freq = 1330,
        .voicing_amp_db = 60,
        .formant1_freq = 500,
        .formant1_bw = 60,
        .formant2_freq = 1500,
        .formant2_bw = 90,
        .formant3_freq = 2800,
        .formant3_bw = 150,
        .formant4_freq = 3250,
        .formant4_bw = 200,
        .formant5_freq = 3700,
        .formant5_bw = 200,
        .formant6_freq = 4990,
        .formant6_bw = 500,
        .nasal_zero_freq = 270,
        .nasal_zero_bw = 100,
        .nasal_pole_freq = 270,
        .nasal_pole_bw = 100,
        .aspiration_amp_db = 0,
        .no_samples_in_open_period = 30,
        .voicing_breathiness = 0,
        .voicing_spectral_tilt_db = 10,
        .frication_amp_db = 0,
        .skewness_of_alternate_periods = 0,
        .formant1_amp_db = 0,
        .formant1_par_bw = 80,
        .formant2_amp_db = 0,
        .formant2_par_bw = 200,
        .formant3_amp_db = 0,
        .formant3_par_bw = 350,
        .formant4_amp_db = 0,
        .formant4_par_bw = 500,
        .formant5_amp_db = 0,
        .formant5_par_bw = 600,
        .formant6_amp_db = 0,
        .formant6_par_bw = 800,
        .par_nasal_pole_amp_db = 0,
        .bypass_frication_amp_db = 0,
        .par_voicing_amp_db = 0,
        .overall_gain_db = 62,
    };
}

static void klatt_flutter(KlattSynth *k)
{
    int original_f0 = k->frame.f0_fundamental_freq / 10;
    float fla = (float)k->f0_flutter / 50.0f;
    float flb = (float)original_f0 / 100.0f;
    float flc = sinf(2.0f * KLATT_PI * 12.7f * (float)k->time_count);
    float fld = sinf(2.0f * KLATT_PI * 7.1f * (float)k->time_count);
    float fle = sinf(2.0f * KLATT_PI * 4.7f * (float)k->time_count);
    float delta_f0 = fla * flb * (flc + fld + fle) * 10.0f;
    k->f0_fundamental_freq += (int)delta_f0;
}

static float klatt_natural_source(const KlattSynth *k, int n_per)
{
    if (n_per < k->n_open) {
        switch (k->base_waveform) {
        case SOLOUD_WAVE_TRIANGLE:
            return (float)((n_per % 200) - 100) * 81.92f;
        case SOLOUD_WAVE_SIN:
            return sinf((float)n_per * 0.0314f) * 8192.0f;
        case SOLOUD_WAVE_SQUARE:
            return ((n_per % 200) - 100) > 0 ? 8192.0f : -8192.0f;
        case SOLOUD_WAVE_PULSE:
            return ((n_per % 200) - 100) > 50 ? 8192.0f : -8192.0f;
        case SOLOUD_WAVE_NOISE:
            return ((int)k->n_last & 1) ? -8192.0f : 8192.0f;
        case SOLOUD_WAVE_WARBLE:
            return ((int)k->n_last & 7) ? -8192.0f : 8192.0f;
        case SOLOUD_WAVE_SAW:
        default:
            return (float)(abs((n_per % 200) - 100) - 50) * 163.84f;
        }
    }
    return 0.0f;
}

static void klatt_pitch_synch_par_reset(KlattSynth *k, int ns)
{
    if (k->f0_fundamental_freq > 0) {
        k->t0 = (40 * k->sample_rate) / k->f0_fundamental_freq;
        k->amp_voice = db_to_lin(k->voicing_amp_db);
        k->n_mod = k->t0;
        if (k->voicing_amp_db > 0)
            k->n_mod >>= 1;
        k->amp_breth = db_to_lin(k->frame.voicing_breathiness) * 0.1f;

        k->n_open = 4 * k->frame.no_samples_in_open_period;
        if (k->n_open >= (k->t0 - 1))
            k->n_open = k->t0 - 2;
        if (k->n_open < 40)
            k->n_open = 40;

        int temp = k->sample_rate / k->n_open;
        resonator_init(&k->glot_lp, 0, temp, k->sample_rate);
        float temp1 = (float)k->n_open * 0.00833f;
        resonator_set_gain(&k->glot_lp, temp1 * temp1);

        temp = k->t0 - k->n_open;
        if (k->skewness > temp)
            k->skewness = temp;
        if (k->skew >= 0)
            k->skew = k->skewness;
        else
            k->skew = -k->skewness;
        k->t0 += k->skew;
        k->skew = -k->skew;
    } else {
        k->t0 = 4;
        k->amp_voice = 0.0f;
        k->n_mod = k->t0;
        k->amp_breth = 0.0f;
    }

    if (k->t0 != 4 || ns == 0) {
        k->decay = 0.033f * (float)k->frame.voicing_spectral_tilt_db;
        k->one_md = k->decay > 0.0f ? (1.0f - k->decay) : 1.0f;
    }
}

static void klatt_frame_init(KlattSynth *k)
{
    k->f0_fundamental_freq = k->frame.f0_fundamental_freq;
    k->voicing_amp_db = k->frame.voicing_amp_db - 7;
    if (k->voicing_amp_db < 0)
        k->voicing_amp_db = 0;

    k->amp_aspir = db_to_lin(k->frame.aspiration_amp_db) * 0.05f;
    k->amp_frica = db_to_lin(k->frame.frication_amp_db) * 0.25f;
    k->skewness = k->frame.skewness_of_alternate_periods;

    float amp_par_f1 = db_to_lin(k->frame.formant1_amp_db) * 0.4f;
    float amp_par_f2 = db_to_lin(k->frame.formant2_amp_db) * 0.15f;
    float amp_par_f3 = db_to_lin(k->frame.formant3_amp_db) * 0.06f;
    float amp_par_f4 = db_to_lin(k->frame.formant4_amp_db) * 0.04f;
    float amp_par_f5 = db_to_lin(k->frame.formant5_amp_db) * 0.022f;
    float amp_par_f6 = db_to_lin(k->frame.formant6_amp_db) * 0.03f;
    float amp_par_fn = db_to_lin(k->frame.par_nasal_pole_amp_db) * 0.6f;
    k->amp_bypas = db_to_lin(k->frame.bypass_frication_amp_db) * 0.05f;

    resonator_init(
        &k->nasal_pole, k->frame.nasal_pole_freq, k->frame.nasal_pole_bw, k->sample_rate);
    antiresonator_init(
        &k->nasal_zero, k->frame.nasal_zero_freq, k->frame.nasal_zero_bw, k->sample_rate);

    resonator_init(&k->par_f1, k->frame.formant1_freq, k->frame.formant1_par_bw, k->sample_rate);
    resonator_set_gain(&k->par_f1, amp_par_f1);

    resonator_init(
        &k->par_nasal_pole, k->frame.nasal_pole_freq, k->frame.nasal_pole_bw, k->sample_rate);
    resonator_set_gain(&k->par_nasal_pole, amp_par_fn);

    resonator_init(&k->par_f2, k->frame.formant2_freq, k->frame.formant2_par_bw, k->sample_rate);
    resonator_set_gain(&k->par_f2, amp_par_f2);

    resonator_init(&k->par_f3, k->frame.formant3_freq, k->frame.formant3_par_bw, k->sample_rate);
    resonator_set_gain(&k->par_f3, amp_par_f3);

    resonator_init(&k->par_f4, k->frame.formant4_freq, k->frame.formant4_par_bw, k->sample_rate);
    resonator_set_gain(&k->par_f4, amp_par_f4);

    resonator_init(&k->par_f5, k->frame.formant5_freq, k->frame.formant5_par_bw, k->sample_rate);
    resonator_set_gain(&k->par_f5, amp_par_f5);

    resonator_init(&k->par_f6, k->frame.formant6_freq, k->frame.formant6_par_bw, k->sample_rate);
    resonator_set_gain(&k->par_f6, amp_par_f6);

    int overall_gain_db = k->frame.overall_gain_db - 3;
    if (overall_gain_db <= 0)
        overall_gain_db = 57;

    resonator_init(&k->output_lp, 0, k->sample_rate, k->sample_rate);
    resonator_set_gain(&k->output_lp, db_to_lin(overall_gain_db));
}

static void klatt_parwave(KlattSynth *k, short *jwave)
{
    klatt_frame_init(k);
    if (k->f0_flutter != 0) {
        k->time_count++;
        klatt_flutter(k);
    }

    for (int ns = 0; ns < k->nsp_fr; ns++) {
        k->seed = k->seed * 1664525u + 1u;
        int nrand = (int32_t)k->seed >> 18;

        float noise = (float)nrand + (0.75f * k->n_last);
        k->n_last = noise;

        if (k->n_per > k->n_mod)
            noise *= 0.5f;

        float sourc = k->amp_frica * noise;
        float voice = 0.0f;

        for (int n4 = 0; n4 < 4; n4++) {
            voice = klatt_natural_source(k, k->n_per);
            if (k->n_per >= k->t0) {
                k->n_per = 0;
                klatt_pitch_synch_par_reset(k, ns);
            }
            voice = resonator_step(&k->downsamp_lp, voice);
            k->n_per++;
        }

        voice = (voice * k->one_md) + (k->v_last * k->decay);
        k->v_last = voice;

        if (k->n_per < k->n_open)
            voice += k->amp_breth * (float)nrand;

        float glotout = k->amp_voice * voice + k->amp_aspir * noise;
        float par_glotout = antiresonator_step(&k->nasal_zero, glotout);
        par_glotout = resonator_step(&k->nasal_pole, par_glotout);

        float out = resonator_step(&k->par_f1, par_glotout);
        sourc += (par_glotout - k->glot_last);
        k->glot_last = par_glotout;

        out = resonator_step(&k->par_f6, sourc) - out;
        out = resonator_step(&k->par_f5, sourc) - out;
        out = resonator_step(&k->par_f4, sourc) - out;
        out = resonator_step(&k->par_f3, sourc) - out;
        out = resonator_step(&k->par_f2, sourc) - out;

        out = k->amp_bypas * sourc - out;
        out = resonator_step(&k->output_lp, out);
        *jwave++ = clip16(out);
    }
}

static const char *phoneme_to_element_lookup(
    const char *s, const char *limit, const unsigned char **data)
{
    int key8 = (unsigned char)s[0];
    int key16 = (s + 1 < limit && s[1] != '\0') ? (key8 + ((unsigned char)s[1] << 8)) : -1;
    for (int i = 0; i < PHONEME_COUNT; i++) {
        if (phoneme_to_elements[i].key == key16) {
            *data = phoneme_to_elements[i].data;
            return s + 2;
        }
        if (phoneme_to_elements[i].key == key8) {
            *data = phoneme_to_elements[i].data;
            return s + 1;
        }
    }
    *data = NULL;
    return s + 1;
}

static int klatt_phone_to_elm(const char *phoneme, int count, SoloudDarray *element)
{
    int stress = 0;
    int total_frames = 0;
    const char *s = phoneme;
    const char *limit = phoneme + count;

    while (s < limit && *s != '\0') {
        const unsigned char *e = NULL;
        const char *next = phoneme_to_element_lookup(s, limit, &e);
        if (e) {
            s = next;
            int n = *e++;
            while (n-- > 0) {
                int x = *e++;
                const KlattElement *p = &g_elements[x];
                soloud_darray_put(element, x);
                if (!(p->feat & ELM_FEATURE_VWL))
                    stress = 0;
                int stressdur = (p->du + p->ud) / 2;
                total_frames += stressdur;
                soloud_darray_put(element, stressdur);
                soloud_darray_put(element, stress);
            }
        } else {
            char ch = *s++;
            switch (ch) {
            case '\'':
                stress = 3;
                break;
            case ',':
                stress = 2;
                break;
            case '+':
                stress = 1;
                break;
            default:
                break;
            }
        }
    }
    return total_frames;
}

static void set_trans(KlattSlope *t, const KlattElement *a, const KlattElement *b, int ext)
{
    for (int i = 0; i < ELM_COUNT; i++) {
        t[i].time = ext ? a->interp[i].ext_delay : a->interp[i].int_delay;
        if (t[i].time) {
            t[i].value = a->interp[i].fixed
                + ((float)a->interp[i].proportion * b->interp[i].steady) * 0.01f;
        } else {
            t[i].value = b->interp[i].steady;
        }
    }
}

static float klatt_lerp(float a, float b, int t, int d)
{
    if (t <= 0)
        return a;
    if (t >= d)
        return b;
    return a + (b - a) * ((float)t / (float)d);
}

static float klatt_interpolate(
    const KlattSlope *start, const KlattSlope *end, float mid, int t, int dur)
{
    int steady_time = dur - (start->time + end->time);
    if (steady_time >= 0) {
        if (t < start->time)
            return klatt_lerp(start->value, mid, t, start->time);
        t -= start->time;
        if (t <= steady_time)
            return mid;
        return klatt_lerp(mid, end->value, t - steady_time, end->time);
    }
    float f = 1.0f - ((float)t / (float)dur);
    float sp = klatt_lerp(start->value, mid, t, start->time);
    float ep = klatt_lerp(end->value, mid, dur - t, end->time);
    return f * sp + (1.0f - f) * ep;
}

static const KlattElement *element_at(const KlattSynth *k, int index)
{
    if (index < 0 || index >= k->element_count)
        return &g_elements[0];
    int id = k->element[index];
    if (id < 0 || id >= ELEMENT_TABLE_COUNT)
        return &g_elements[0];
    return &g_elements[id];
}

static void klatt_init(KlattSynth *k, SoloudSpeechParams params)
{
    memset(k, 0, sizeof(*k));
    k->frame = klatt_frame_default();
    k->base_f0 = params.base_frequency > 200 ? params.base_frequency : 1330;
    k->base_speed = params.base_speed > 1.0f ? params.base_speed : 10.0f;
    k->base_declination = params.base_declination;
    k->base_waveform = (int)params.waveform;
    k->sample_rate = SOLOUD_SPEECH_SAMPLE_RATE;
    k->f0_fundamental_freq = k->base_f0;
    k->frame.f0_fundamental_freq = k->base_f0;
    k->seed = 5;

    int flp_hz = (950 * k->sample_rate) / 10000;
    int blp_hz = (630 * k->sample_rate) / 10000;
    k->nsp_fr = (int)((float)k->sample_rate * k->base_speed) / 1000;
    if (k->nsp_fr < 1)
        k->nsp_fr = 1;
    resonator_init(&k->downsamp_lp, flp_hz, blp_hz, k->sample_rate);
}

static void klatt_initsynth(KlattSynth *k, int element_count, const unsigned char *element)
{
    k->element = element;
    k->element_count = element_count;
    k->element_index = 0;
    k->last_element = &g_elements[0];
    k->seed = 5;
    k->t_stress = 0;
    k->nt_stress = 0;
    k->frame.f0_fundamental_freq = k->base_f0;
    k->top = 1.1f * (float)k->frame.f0_fundamental_freq;
    k->frame.nasal_pole_freq = (int)k->last_element->interp[ELM_FN].steady;
    k->frame.formant1_par_bw = k->frame.formant1_bw = 60;
    k->frame.formant2_par_bw = k->frame.formant2_bw = 90;
    k->frame.formant3_par_bw = k->frame.formant3_bw = 150;
    k->stress_s = (KlattSlope) { .value = 0.0f, .time = 40 };
    k->stress_e = (KlattSlope) { .value = 0.0f, .time = 40 };
}

static int klatt_synth_step(KlattSynth *k, short *sample_ptr)
{
    short *samp = sample_ptr;
    if (k->element_index + 2 >= k->element_count)
        return -1;

    const KlattElement *cur = element_at(k, k->element_index++);
    int dur = k->element[k->element_index++];
    k->element_index++; // stress

    if (cur->rk == 31) {
        k->frame.f0_fundamental_freq = k->base_f0;
        k->top = 1.1f * (float)k->frame.f0_fundamental_freq;
    }

    if (dur > 0) {
        const KlattElement *ne = element_at(k, k->element_index);
        KlattSlope start[ELM_COUNT];
        KlattSlope end[ELM_COUNT];

        if (cur->rk > k->last_element->rk)
            set_trans(start, cur, k->last_element, 0);
        else
            set_trans(start, k->last_element, cur, 1);

        if (ne->rk > cur->rk)
            set_trans(end, ne, cur, 1);
        else
            set_trans(end, cur, ne, 0);

        for (int t = 0; t < dur; t++, k->t_stress++) {
            float base = k->top * 0.8f;
            float tp[ELM_COUNT];

            if (k->t_stress == k->nt_stress) {
                int j = k->element_index;
                k->stress_s = k->stress_e;
                k->t_stress = 0;
                k->nt_stress = dur;

                while (j <= k->element_count) {
                    const KlattElement *e = element_at(k, j);
                    if (j < k->element_count)
                        j++;
                    else
                        j = k->element_count + 1;
                    int du = (j < k->element_count) ? k->element[j++] : 0;
                    int s = (j < k->element_count) ? k->element[j++] : 3;

                    if (s || (e->feat & ELM_FEATURE_VWL)) {
                        int d = 0;
                        k->stress_e.value = s ? ((float)s / 3.0f) : 0.1f;
                        do {
                            d += du;
                            e = element_at(k, j);
                            if (j < k->element_count)
                                j++;
                            du = (j < k->element_count) ? k->element[j++] : 0;
                        } while ((e->feat & ELM_FEATURE_VWL) && j < k->element_count
                            && k->element[j++] == s);
                        k->nt_stress += d / 2;
                        break;
                    }
                    k->nt_stress += du;
                }
            }

            for (int j = 0; j < ELM_COUNT; j++)
                tp[j] = klatt_interpolate(&start[j], &end[j], cur->interp[j].steady, t, dur);

            k->frame.f0_fundamental_freq = (int)(base
                + (k->top - base)
                    * klatt_interpolate(
                        &k->stress_s, &k->stress_e, 0.0f, k->t_stress, k->nt_stress));
            k->frame.voicing_amp_db = k->frame.par_voicing_amp_db = (int)tp[ELM_AV];
            k->frame.frication_amp_db = (int)tp[ELM_AF];
            k->frame.nasal_zero_freq = (int)tp[ELM_FN];
            k->frame.aspiration_amp_db = (int)tp[ELM_ASP];
            k->frame.voicing_breathiness = (int)tp[ELM_AVC];
            k->frame.formant1_par_bw = k->frame.formant1_bw = (int)tp[ELM_B1];
            k->frame.formant2_par_bw = k->frame.formant2_bw = (int)tp[ELM_B2];
            k->frame.formant3_par_bw = k->frame.formant3_bw = (int)tp[ELM_B3];
            k->frame.formant1_freq = (int)tp[ELM_F1];
            k->frame.formant2_freq = (int)tp[ELM_F2];
            k->frame.formant3_freq = (int)tp[ELM_F3];

            k->frame.bypass_frication_amp_db = AMP_ADJ + (int)tp[ELM_AB];
            k->frame.formant5_amp_db = AMP_ADJ + (int)tp[ELM_A5];
            k->frame.formant6_amp_db = AMP_ADJ + (int)tp[ELM_A6];
            k->frame.formant1_amp_db = AMP_ADJ + (int)tp[ELM_A1];
            k->frame.formant2_amp_db = AMP_ADJ + (int)tp[ELM_A2];
            k->frame.formant3_amp_db = AMP_ADJ + (int)tp[ELM_A3];
            k->frame.formant4_amp_db = AMP_ADJ + (int)tp[ELM_A4];

            klatt_parwave(k, samp);
            samp += k->nsp_fr;
            k->top -= k->base_declination;
        }
    }

    k->last_element = cur;
    return (int)(samp - sample_ptr);
}

SoloudSpeechParams soloud_speech_default_params(void)
{
    return (SoloudSpeechParams) {
        .base_frequency = 1330,
        .base_speed = 10.0f,
        .base_declination = 0.5f,
        .waveform = SOLOUD_WAVE_SQUARE,
    };
}

const char *soloud_speech_waveform_name(SoloudSpeechWaveform waveform)
{
    static const char *const names[SOLOUD_WAVE_COUNT] = {
        "saw",
        "triangle",
        "sin",
        "square",
        "pulse",
        "noise",
        "warble",
    };
    if ((unsigned)waveform >= SOLOUD_WAVE_COUNT)
        return "saw";
    return names[waveform];
}

bool soloud_speech_render(
    const char *text, SoloudSpeechParams params, float **out_samples, size_t *out_count)
{
    *out_samples = NULL;
    *out_count = 0;
    if (!text || !text[0])
        return false;

    SoloudDarray phone;
    SoloudDarray elements;
    soloud_darray_init(&phone);
    soloud_darray_init(&elements);

    soloud_tts_xlate_string(text, &phone);
    soloud_darray_put(&phone, '\0');
    klatt_phone_to_elm(phone.data, phone.used, &elements);
    soloud_darray_clear(&phone);

    if (elements.used < 3) {
        soloud_darray_clear(&elements);
        return false;
    }

    KlattSynth synth;
    klatt_init(&synth, params);
    klatt_initsynth(&synth, elements.used, (const unsigned char *)elements.data);

    size_t chunk_cap = (size_t)synth.nsp_fr * 128u;
    short *chunk = (short *)malloc(chunk_cap * sizeof(short));
    if (!chunk) {
        soloud_darray_clear(&elements);
        return false;
    }

    size_t cap = 16384;
    size_t count = 0;
    float *samples = (float *)malloc(cap * sizeof(float));
    if (!samples) {
        free(chunk);
        soloud_darray_clear(&elements);
        return false;
    }

    for (;;) {
        int produced = klatt_synth_step(&synth, chunk);
        if (produced < 0)
            break;
        if (produced == 0)
            continue;
        size_t need = count + (size_t)produced;
        if (need > cap) {
            while (need > cap)
                cap *= 2;
            float *grown = (float *)realloc(samples, cap * sizeof(float));
            if (!grown) {
                free(samples);
                free(chunk);
                soloud_darray_clear(&elements);
                return false;
            }
            samples = grown;
        }
        for (int i = 0; i < produced; i++)
            samples[count + (size_t)i] = (float)chunk[i] * (1.0f / 32768.0f);
        count = need;
    }

    free(chunk);
    soloud_darray_clear(&elements);
    *out_samples = samples;
    *out_count = count;
    return count > 0;
}
