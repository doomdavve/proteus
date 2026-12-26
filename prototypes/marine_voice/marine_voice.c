// marine_voice: prototype auditioning SoLoud's public-domain Klatt speech synth through a
// marine VHF / bridge PA radio filter, with optional Wake Velocity engine ambience.

#include "audio/boat_audio.h"
#include "marine_radio.h"
#include "platform/host_clock.h"
#include "platform/sdl_audio.h"
#include "soloud_speech.h"
#include "tools/review_sdl_host.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LOW_W = 320, LOW_H = 180, SCALE = 4, SCOPE_POINTS = 256 };

static const char *const k_phrases[] = {
    "Gothenburg harbour. Speed twelve knots. Course zero four five.",
    "Warning. Shallow water ahead. Reduce throttle.",
    "Approaching Saltvik berth. Prepare to dock.",
    "Coast guard channel sixteen. Visibility clear, light swell.",
    "Engine nominal. Fuel seventy eight percent.",
    "Zero, one, two, three, four, five, six, seven, eight, nine.",
};

enum { PHRASE_COUNT = (int)(sizeof(k_phrases) / sizeof(k_phrases[0])) };

typedef struct PlaybackState {
    float *clip;
    size_t clip_len;
    size_t clip_pos;
    bool playing_clip;
    bool engine_on;
    BoatAudio boat_audio;
    float scope[SCOPE_POINTS];
    unsigned scope_pos;
} PlaybackState;

static void write_u16_le(FILE *f, uint16_t v)
{
    unsigned char b[2] = { (unsigned char)(v & 0xffu), (unsigned char)((v >> 8) & 0xffu) };
    fwrite(b, 1, 2, f);
}

static void write_u32_le(FILE *f, uint32_t v)
{
    unsigned char b[4] = {
        (unsigned char)(v & 0xffu),
        (unsigned char)((v >> 8) & 0xffu),
        (unsigned char)((v >> 16) & 0xffu),
        (unsigned char)((v >> 24) & 0xffu),
    };
    fwrite(b, 1, 4, f);
}

static bool write_wav_mono_48k(const char *path, const float *samples, size_t count)
{
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "marine_voice: cannot open %s for writing\n", path);
        return false;
    }
    uint32_t data_bytes = (uint32_t)(count * sizeof(int16_t));
    fwrite("RIFF", 1, 4, f);
    write_u32_le(f, 36u + data_bytes);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    write_u32_le(f, 16u);
    write_u16_le(f, 1u); // PCM
    write_u16_le(f, 1u); // mono
    write_u32_le(f, MARINE_RADIO_SAMPLE_RATE);
    write_u32_le(f, MARINE_RADIO_SAMPLE_RATE * sizeof(int16_t));
    write_u16_le(f, sizeof(int16_t));
    write_u16_le(f, 16u);
    fwrite("data", 1, 4, f);
    write_u32_le(f, data_bytes);

    for (size_t i = 0; i < count; i++) {
        float clamped = fmaxf(-1.0f, fminf(1.0f, samples[i]));
        int16_t s = (int16_t)lrintf(clamped * 32767.0f);
        write_u16_le(f, (uint16_t)s);
    }
    bool ok = ferror(f) == 0;
    fclose(f);
    return ok;
}

static void audio_render_cb(void *context, float *samples, unsigned frames)
{
    PlaybackState *st = (PlaybackState *)context;
    float engine_buf[PROTEUS_SDL_AUDIO_BLOCK];

    if (st->engine_on) {
        BoatAudioInput in = {
            .thrust = 0.42f,
            .speed = 6.5f,
            .planing = 0.25f,
            .wave_entry = 0.15f,
        };
        boat_audio_render(&st->boat_audio, in, engine_buf, frames);
    }

    for (unsigned i = 0; i < frames; i++) {
        float voice = 0.0f;
        if (st->playing_clip && st->clip && st->clip_pos < st->clip_len) {
            voice = st->clip[st->clip_pos++];
            if (st->clip_pos >= st->clip_len)
                st->playing_clip = false;
        }
        float mix = voice;
        if (st->engine_on) {
            // Subtle ducking while the radio talks so callouts remain legible.
            float engine_gain = st->playing_clip ? 0.45f : 0.75f;
            mix += engine_buf[i] * engine_gain;
        }
        if (mix > 1.0f)
            mix = 1.0f;
        else if (mix < -1.0f)
            mix = -1.0f;
        samples[i] = mix;
        if ((i & 3u) == 0u) {
            st->scope[st->scope_pos] = mix;
            st->scope_pos = (st->scope_pos + 1u) % SCOPE_POINTS;
        }
    }
}

static bool trigger_phrase(
    PlaybackState *st, const char *text, SoloudSpeechParams speech, MarineRadioConfig radio)
{
    float *next_clip = NULL;
    size_t next_len = 0;
    if (!marine_radio_render_phrase(text, speech, radio, &next_clip, &next_len))
        return false;
    free(st->clip);
    st->clip = next_clip;
    st->clip_len = next_len;
    st->clip_pos = 0;
    st->playing_clip = true;
    return true;
}

static bool parse_waveform(const char *s, SoloudSpeechWaveform *out)
{
    for (int i = 0; i < SOLOUD_WAVE_COUNT; i++) {
        if (strcmp(s, soloud_speech_waveform_name((SoloudSpeechWaveform)i)) == 0) {
            *out = (SoloudSpeechWaveform)i;
            return true;
        }
    }
    return false;
}

static void print_usage(void)
{
    printf("Usage: marine_voice [OPTIONS]\n"
           "  (default)             Open interactive marine-radio audition window\n"
           "  --speak               Speak once to speakers without opening a window\n"
           "  --wav PATH            Render 48 kHz mono WAV and exit (no window/audio)\n"
           "  --text STRING         Custom text to speak (default: built-in phrase 1)\n"
           "  --vhf | --pa | --raw  Select filter mode (default: --vhf)\n"
           "  --no-squelch          Disable VHF key-click, carrier hiss and squelch tail\n"
           "  --engine              Mix Wake Velocity boat engine ambience behind speech\n"
           "  --wave NAME           saw|triangle|sin|square|pulse|noise|warble\n"
           "  --freq N              Base frequency in tenths of Hz (default: 1330)\n"
           "  --speed F             Frame length in ms, lower=faster (default: 10.0)\n"
           "  --frames N            Run window for N frames and exit (smoke test)\n");
}

static void draw_ui(BoatUiCanvas *canvas, const PlaybackState *st, const char *phrase,
    int phrase_index, SoloudSpeechParams speech, MarineRadioConfig radio, bool has_audio)
{
    BoatColor bg = { 10, 18, 28, 255 };
    BoatColor panel = { 16, 29, 44, 255 };
    BoatColor border = { 58, 108, 140, 255 };
    BoatColor accent = { 112, 224, 176, 255 };
    BoatColor amber = { 244, 196, 88, 255 };
    BoatColor text = { 226, 238, 246, 255 };
    BoatColor dim = { 132, 160, 180, 255 };

    boat_ui_canvas_fill_rect_i(canvas, 0, 0, LOW_W, LOW_H, bg);
    boat_ui_canvas_fill_rect_i(canvas, 6, 6, LOW_W - 12, LOW_H - 12, panel);
    boat_ui_canvas_stroke_rect_i(canvas, 6, 6, LOW_W - 12, LOW_H - 12, border);

    // Header bar
    boat_ui_canvas_fallback_text(canvas, "MARINE VOICE // SOLOUD KLATT", 12, 11, 8, accent);
    const char *tx_label = !has_audio ? "NO AUDIO" : (st->playing_clip ? "TX LIVE" : "STANDBY");
    BoatColor tx_color = !has_audio ? amber : (st->playing_clip ? amber : dim);
    boat_ui_canvas_fallback_text(canvas, tx_label, LOW_W - 62, 11, 8, tx_color);
    boat_ui_canvas_draw_line_i(canvas, 10, 22, LOW_W - 10, 22, border);

    // Oscilloscope trace
    int sx = 12, sy = 27, sw = LOW_W - 24, sh = 42;
    boat_ui_canvas_fill_rect_i(canvas, sx, sy, sw, sh, (BoatColor) { 7, 14, 22, 255 });
    boat_ui_canvas_stroke_rect_i(canvas, sx, sy, sw, sh, (BoatColor) { 38, 72, 96, 255 });
    int mid_y = sy + sh / 2;
    boat_ui_canvas_draw_line_i(
        canvas, sx + 1, mid_y, sx + sw - 2, mid_y, (BoatColor) { 24, 46, 62, 255 });
    for (int i = 1; i < SCOPE_POINTS; i++) {
        unsigned idx0 = (st->scope_pos + (unsigned)i - 1u) % SCOPE_POINTS;
        unsigned idx1 = (st->scope_pos + (unsigned)i) % SCOPE_POINTS;
        int x0 = sx + 2 + ((i - 1) * (sw - 4)) / (SCOPE_POINTS - 1);
        int x1 = sx + 2 + (i * (sw - 4)) / (SCOPE_POINTS - 1);
        int y0 = mid_y - (int)(st->scope[idx0] * (float)(sh / 2 - 3));
        int y1 = mid_y - (int)(st->scope[idx1] * (float)(sh / 2 - 3));
        boat_ui_canvas_draw_line_i(canvas, x0, y0, x1, y1, st->playing_clip ? accent : dim);
    }

    // Current phrase (wrapped loosely across 2 lines)
    char line_hdr[64];
    snprintf(line_hdr, sizeof(line_hdr), "PHRASE %d/%d:", phrase_index + 1, PHRASE_COUNT);
    boat_ui_canvas_fallback_text(canvas, line_hdr, 12, 74, 8, amber);

    char line1[46] = { 0 };
    char line2[46] = { 0 };
    size_t len = strlen(phrase);
    if (len <= 44) {
        memcpy(line1, phrase, len);
    } else {
        size_t split = 44;
        while (split > 20 && phrase[split] != ' ')
            split--;
        memcpy(line1, phrase, split);
        const char *rest = phrase + split;
        while (*rest == ' ')
            rest++;
        snprintf(line2, sizeof(line2), "%.44s", rest);
    }
    boat_ui_canvas_fallback_text(canvas, line1, 12, 85, 8, text);
    if (line2[0])
        boat_ui_canvas_fallback_text(canvas, line2, 12, 95, 8, text);

    // Parameters
    char row1[96];
    snprintf(row1, sizeof(row1), "FILTER:%-10s  WAVE:%-8s", marine_radio_mode_name(radio.mode),
        soloud_speech_waveform_name(speech.waveform));
    boat_ui_canvas_fallback_text(canvas, row1, 12, 111, 8, accent);

    char row2[96];
    snprintf(row2, sizeof(row2), "FREQ:%4d  SPD:%4.1f  SQL:%-3s ENG:%-3s", speech.base_frequency,
        (double)speech.base_speed, radio.squelch ? "ON" : "OFF", st->engine_on ? "ON" : "OFF");
    boat_ui_canvas_fallback_text(canvas, row2, 12, 122, 8, text);

    boat_ui_canvas_draw_line_i(canvas, 10, 134, LOW_W - 10, 134, border);
    boat_ui_canvas_fallback_text(
        canvas, "SPACE:SPEAK  UP/DN:PHRASE  1/2/3/F:FILTER", 12, 139, 8, dim);
    boat_ui_canvas_fallback_text(
        canvas, "W:WAVE  L/R:PITCH  -/+:SPEED  S:SQL E:ENG", 12, 150, 8, dim);
    boat_ui_canvas_fallback_text(canvas, "ESC/Q:QUIT", 12, 161, 8, dim);
}

int main(int argc, char **argv)
{
    SoloudSpeechParams speech = soloud_speech_default_params();
    MarineRadioConfig radio = marine_radio_default_config();
    const char *custom_text = NULL;
    const char *wav_path = NULL;
    bool speak_only = false;
    bool engine_on = false;
    int max_frames = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage();
            return 0;
        } else if (strcmp(argv[i], "--speak") == 0) {
            speak_only = true;
        } else if (strcmp(argv[i], "--wav") == 0 && i + 1 < argc) {
            wav_path = argv[++i];
        } else if (strcmp(argv[i], "--text") == 0 && i + 1 < argc) {
            custom_text = argv[++i];
        } else if (strcmp(argv[i], "--vhf") == 0) {
            radio.mode = MARINE_RADIO_VHF;
        } else if (strcmp(argv[i], "--pa") == 0) {
            radio.mode = MARINE_RADIO_BRIDGE_PA;
        } else if (strcmp(argv[i], "--raw") == 0) {
            radio.mode = MARINE_RADIO_RAW;
        } else if (strcmp(argv[i], "--no-squelch") == 0) {
            radio.squelch = false;
        } else if (strcmp(argv[i], "--engine") == 0) {
            engine_on = true;
        } else if (strcmp(argv[i], "--wave") == 0 && i + 1 < argc) {
            if (!parse_waveform(argv[++i], &speech.waveform)) {
                fprintf(stderr, "marine_voice: unknown waveform '%s'\n", argv[i]);
                return 2;
            }
        } else if (strcmp(argv[i], "--freq") == 0 && i + 1 < argc) {
            speech.base_frequency = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--speed") == 0 && i + 1 < argc) {
            speech.base_speed = (float)atof(argv[++i]);
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            max_frames = atoi(argv[++i]);
        } else if (argv[i][0] != '-' && !custom_text) {
            custom_text = argv[i];
        } else {
            fprintf(stderr, "marine_voice: unknown option '%s'\n", argv[i]);
            return 2;
        }
    }

    const char *initial_phrase = custom_text ? custom_text : k_phrases[0];

    // Mode 1: headless WAV export.
    if (wav_path) {
        float *samples = NULL;
        size_t count = 0;
        if (!marine_radio_render_phrase(initial_phrase, speech, radio, &samples, &count)) {
            fprintf(stderr, "marine_voice: synthesis failed\n");
            return 1;
        }
        bool ok = write_wav_mono_48k(wav_path, samples, count);
        if (ok) {
            printf("Wrote %s (%.2fs, %s, wave=%s, freq=%d, speed=%.1f)\n", wav_path,
                (double)count / (double)MARINE_RADIO_SAMPLE_RATE,
                marine_radio_mode_name(radio.mode), soloud_speech_waveform_name(speech.waveform),
                speech.base_frequency, (double)speech.base_speed);
        }
        free(samples);
        return ok ? 0 : 1;
    }

    PlaybackState st = { 0 };
    st.engine_on = engine_on;
    boat_audio_reset(&st.boat_audio, BOAT_ENGINE_DEFAULT);

    // Mode 2: speak once directly to default audio device without opening a window.
    if (speak_only) {
        ProteusSdlAudio audio = { 0 };
        ProteusSdlAudioSource src = { 0 };
        if (!proteus_sdl_audio_open(&audio)
            || !proteus_sdl_audio_add(&audio, &src, 1, false, audio_render_cb, &st)) {
            fprintf(stderr, "marine_voice: could not open audio device\n");
            proteus_sdl_audio_close(&audio);
            return 1;
        }
        if (!trigger_phrase(&st, initial_phrase, speech, radio)) {
            proteus_sdl_audio_remove(&src);
            proteus_sdl_audio_close(&audio);
            return 1;
        }
        proteus_sdl_audio_set_playing(&src, true);
        double duration = (double)st.clip_len / (double)MARINE_RADIO_SAMPLE_RATE + 0.12;
        double start = host_clock_now();
        while (host_clock_now() - start < duration) {
            proteus_sdl_audio_feed(&src);
            host_clock_sleep(0.01);
        }
        proteus_sdl_audio_set_playing(&src, false);
        proteus_sdl_audio_remove(&src);
        proteus_sdl_audio_close(&audio);
        free(st.clip);
        return 0;
    }

    // Mode 3: interactive audition window.
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig config = {
        .title = "Marine Voice Prototype (SoLoud Klatt)",
        .width = LOW_W,
        .height = LOW_H,
        .window_width = LOW_W * SCALE,
        .window_height = LOW_H * SCALE,
        .with_ui = true,
    };
    if (!review_sdl_host_init(&host, &config)) {
        fprintf(stderr, "marine_voice: %s\n", host.error);
        return 1;
    }

    ProteusSdlAudio audio = { 0 };
    ProteusSdlAudioSource src = { 0 };
    bool has_audio = false;
    if (max_frames < 0) {
        has_audio = proteus_sdl_audio_open(&audio)
            && proteus_sdl_audio_add(&audio, &src, 1, false, audio_render_cb, &st);
        if (has_audio)
            proteus_sdl_audio_set_playing(&src, true);
    }

    int phrase_index = 0;
    const char *active_phrase = initial_phrase;
    trigger_phrase(&st, active_phrase, speech, radio);

    HostInput input = { 0 };
    ProteusSdlFrameEvents events;
    int result = 0;

    for (int frame = 0;
        frame != max_frames && proteus_sdl_shell_poll_events(&host.shell, &input, &events)
        && !host_input_key_pressed(&input, HOST_KEY_ESCAPE)
        && !host_input_key_pressed(&input, HOST_KEY_Q);
        frame++) {
        bool retrigger = false;

        if (host_input_key_pressed(&input, HOST_KEY_SPACE)
            || host_input_key_pressed(&input, HOST_KEY_ENTER)) {
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_UP)) {
            phrase_index = (phrase_index + PHRASE_COUNT - 1) % PHRASE_COUNT;
            active_phrase = k_phrases[phrase_index];
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_DOWN)) {
            phrase_index = (phrase_index + 1) % PHRASE_COUNT;
            active_phrase = k_phrases[phrase_index];
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_F)) {
            radio.mode = (MarineRadioMode)((radio.mode + 1) % MARINE_RADIO_MODE_COUNT);
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_ONE)) {
            radio.mode = MARINE_RADIO_VHF;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_TWO)) {
            radio.mode = MARINE_RADIO_BRIDGE_PA;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_THREE)) {
            radio.mode = MARINE_RADIO_RAW;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_W)) {
            speech.waveform = (SoloudSpeechWaveform)((speech.waveform + 1) % SOLOUD_WAVE_COUNT);
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_LEFT)) {
            speech.base_frequency -= 80;
            if (speech.base_frequency < 600)
                speech.base_frequency = 600;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_RIGHT)) {
            speech.base_frequency += 80;
            if (speech.base_frequency > 2600)
                speech.base_frequency = 2600;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_MINUS)) {
            speech.base_speed -= 1.0f;
            if (speech.base_speed < 5.0f)
                speech.base_speed = 5.0f;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_EQUAL)) {
            speech.base_speed += 1.0f;
            if (speech.base_speed > 18.0f)
                speech.base_speed = 18.0f;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_S)) {
            radio.squelch = !radio.squelch;
            retrigger = true;
        }
        if (host_input_key_pressed(&input, HOST_KEY_E)) {
            st.engine_on = !st.engine_on;
        }

        if (retrigger)
            trigger_phrase(&st, active_phrase, speech, radio);

        if (has_audio)
            proteus_sdl_audio_feed(&src);

        BoatUiCanvas *canvas = review_sdl_host_begin_canvas(&host, (BoatColor) { 10, 18, 28, 255 });
        if (canvas)
            draw_ui(canvas, &st, active_phrase, phrase_index, speech, radio, has_audio);
        if (!canvas || !review_sdl_host_end_canvas(&host)) {
            fprintf(stderr, "marine_voice: %s\n", host.error);
            result = 1;
            break;
        }
    }

    if (has_audio) {
        proteus_sdl_audio_set_playing(&src, false);
        proteus_sdl_audio_remove(&src);
        proteus_sdl_audio_close(&audio);
    }
    free(st.clip);
    review_sdl_host_destroy(&host);
    return result;
}
