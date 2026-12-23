// AM1/AM2 standalone package audition. Game integration belongs to AM3.
#define _POSIX_C_SOURCE 200809L
#include "music/boat_music_engine.h"
#include "platform/boat_file.h"
#include "platform/sdl_audio.h"
#include "plugins/boat_music_package.h"
#include "tools/music_am1_render.h"
#include "tools/review_sdl_host.h"

#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <conio.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

#define PREVIEW_BYTES_MAX (128u * 1024u * 1024u)
enum { AM2_SWITCHES_MAX = 64 };

typedef struct {
    float *samples;
    size_t frames;
    BoatMusicRenderStats stats;
    float scale;
    double matched_rms;
    float matched_peak;
} Audition;

typedef struct {
    uint64_t frame;
    double seconds;
    unsigned order;
    char mood[BOAT_PLUGIN_MUSIC_TEXT];
} SwitchRequest;

typedef struct {
    char cue[BOAT_PLUGIN_MUSIC_TEXT];
    unsigned mood_count;
    char moods[BOAT_MUSIC_MOODS_MAX][BOAT_PLUGIN_MUSIC_TEXT];
} LiveMeta;

typedef struct {
    BoatMusicEngine *engine;
    float scale;
    atomic_bool quit;
    atomic_bool render_error;
    char error_msg[256];
} LiveAudioContext;

static LiveAudioContext g_live_audio;
static volatile sig_atomic_t g_signal_quit;

static void on_signal_quit(int sig)
{
    (void)sig;
    g_signal_quit = 1;
}

static void quote(FILE *file, const char *text)
{
    fputc('"', file);
    for (; *text; ++text) {
        if (*text == '"' || *text == '\\')
            fputc('\\', file);
        fputc(*text, file);
    }
    fputc('"', file);
}

static uint64_t tick_to_frame(const BoatMusicPackage *package, uint64_t tick)
{
    uint64_t den = (uint64_t)package->tempo_milli_bpm * package->ticks_per_quarter;
    return (tick * (uint64_t)BOAT_MUSIC_SAMPLE_RATE * 60000ULL + den / 2) / den;
}

static int compare_switches(const void *left, const void *right)
{
    const SwitchRequest *a = left, *b = right;
    if (a->frame != b->frame)
        return a->frame < b->frame ? -1 : 1;
    return a->order < b->order ? -1 : (a->order > b->order ? 1 : 0);
}

static bool parse_switch_arg(const char *arg, SwitchRequest *out, unsigned order)
{
    if (!arg || !arg[0])
        return false;
    const char *colon = strchr(arg, ':');
    if (!colon || colon == arg || !colon[1])
        return false;
    char *end = NULL;
    errno = 0;
    double seconds = strtod(arg, &end);
    if (errno || end != colon || !isfinite(seconds) || seconds < 0.0 || seconds > 3600.0)
        return false;
    size_t mood_len = strlen(colon + 1);
    if (mood_len == 0 || mood_len >= sizeof(out->mood))
        return false;
    memset(out, 0, sizeof(*out));
    out->seconds = seconds;
    out->frame = (uint64_t)llround(seconds * (double)BOAT_MUSIC_SAMPLE_RATE);
    out->order = order;
    memcpy(out->mood, colon + 1, mood_len + 1);
    return true;
}

static bool parse_duration_arg(const char *arg, double *out)
{
    if (!arg || !arg[0])
        return false;
    char *end = NULL;
    errno = 0;
    double seconds = strtod(arg, &end);
    if (errno || *end != '\0' || !isfinite(seconds) || seconds <= 0.0 || seconds > 600.0)
        return false;
    *out = seconds;
    return true;
}

static bool parse_u32_arg(const char *arg, uint32_t *out)
{
    if (!arg || !arg[0] || arg[0] == '-')
        return false;
    char *end = NULL;
    errno = 0;
    unsigned long value = strtoul(arg, &end, 10);
    if (errno || *end != '\0' || value > UINT32_MAX)
        return false;
    *out = (uint32_t)value;
    return true;
}

static bool write_wav_file(const char *path, const float *samples, size_t frames)
{
    enum { CHANNELS = 2, FRAME = CHANNELS * sizeof(float), RATE = BOAT_MUSIC_SAMPLE_RATE };
    if (frames > (UINT32_MAX - 44) / FRAME)
        return false;
    uint32_t bytes = (uint32_t)(frames * FRAME);
    struct {
        char riff[4];
        uint32_t riff_bytes;
        char wave_fmt[8];
        uint32_t fmt_bytes;
        uint16_t format, channels; // Format 3: IEEE float.
        uint32_t rate, byte_rate;
        uint16_t frame_bytes, sample_bits;
        char data[4];
        uint32_t data_bytes;
    } header = { { 'R', 'I', 'F', 'F' }, 36 + bytes, { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' }, 16,
        3, CHANNELS, RATE, RATE * FRAME, FRAME, 32, { 'd', 'a', 't', 'a' }, bytes };
    _Static_assert(sizeof(header) == 44, "WAV header has no padding");
    FILE *file = fopen(path, "wb");
    if (!file)
        return false;
    bool ok = fwrite(&header, sizeof(header), 1, file) == 1
        && fwrite(samples, FRAME, frames, file) == frames;
    return fclose(file) == 0 && ok;
}

static bool export_audio(
    const char *directory, const BoatMusicPackage *package, Audition *auditions)
{
    if (!boat_file_make_directories(directory))
        return false;
    char path[2048];
    for (unsigned mood = 0; mood < package->mood_count; ++mood) {
        if (snprintf(path, sizeof(path), "%s/%s.wav", directory, package->moods[mood].id)
            >= (int)sizeof(path))
            return false;
        if (!write_wav_file(path, auditions[mood].samples, auditions[mood].frames))
            return false;
    }
    size_t canonical_size = boat_music_package_canonical(package, NULL, 0);
    char *canonical = canonical_size ? malloc(canonical_size + 1) : NULL;
    if (!canonical
        || snprintf(path, sizeof(path), "%s/score.json", directory) >= (int)sizeof(path)) {
        free(canonical);
        return false;
    }
    boat_music_package_canonical(package, canonical, canonical_size + 1);
    FILE *score = fopen(path, "wb");
    bool score_ok = score && fwrite(canonical, 1, canonical_size, score) == canonical_size;
    if (score)
        score_ok = fclose(score) == 0 && score_ok;
    free(canonical);
    if (!score_ok)
        return false;
    if (snprintf(path, sizeof(path), "%s/report.json", directory) >= (int)sizeof(path))
        return false;
    FILE *file = fopen(path, "wb");
    if (!file)
        return false;
    fprintf(file, "{\n  \"cue\": ");
    quote(file, package->cue);
    fprintf(file, ",\n  \"digest\": ");
    quote(file, package->digest);
    fprintf(file, ",\n  \"bank_digest\": ");
    quote(file, package->bank_digest);
    fprintf(file,
        ",\n  \"matching\": \"program RMS, common target with peak headroom\",\n  \"moods\": [\n");
    for (unsigned mood = 0; mood < package->mood_count; ++mood) {
        Audition *a = &auditions[mood];
        fprintf(file, "    {\"id\": ");
        quote(file, package->moods[mood].id);
        fprintf(file,
            ", \"frames\": %zu, \"program_frames\": %zu, \"raw_program_rms\": %.9g, "
            "\"gain\": %.9g, \"program_rms\": %.9g, \"peak\": %.9g, \"tail_peak\": %.9g}",
            a->frames, a->stats.program_frames, a->stats.program_rms, a->scale, a->matched_rms,
            a->matched_peak, a->stats.tail_peak * a->scale);
        fprintf(file, "%s\n", mood + 1 < package->mood_count ? "," : "");
    }
    fprintf(file, "  ]\n}\n");
    bool ok = !ferror(file);
    return fclose(file) == 0 && ok;
}

// One rendered mood on the audio thread. The loop changes it only while the source is stopped.
typedef struct {
    const Audition *audition;
    atomic_size_t position;
} Playback;

static void play_callback(void *context, float *samples, unsigned frames)
{
    Playback *playback = context;
    size_t position = atomic_load_explicit(&playback->position, memory_order_relaxed);
    size_t left = playback->audition->frames - position;
    size_t count = left < frames ? left : frames;
    memcpy(samples, playback->audition->samples + position * 2, count * 2 * sizeof(*samples));
    memset(samples + count * 2, 0, (frames - count) * 2 * sizeof(*samples));
    atomic_store_explicit(&playback->position, position + count, memory_order_relaxed);
}

static void play_from_start(
    ProteusSdlAudioSource *source, Playback *playback, const Audition *audition)
{
    proteus_sdl_audio_set_playing(source, false);
    playback->audition = audition;
    atomic_store_explicit(&playback->position, 0, memory_order_relaxed);
    proteus_sdl_audio_set_playing(source, true);
}

static bool draw_moods(
    ReviewSdlHost *host, const BoatMusicPackage *package, unsigned current, bool playing)
{
    const BoatColor bright = { 245, 245, 245, 255 }, plain = { 200, 200, 200, 255 },
                    chosen = { 102, 191, 255, 255 };
    BoatUiCanvas *canvas = review_sdl_host_begin_canvas(host, (BoatColor) { 18, 37, 47, 255 });
    if (!canvas)
        return false;
    boat_ui_canvas_text(canvas, package->name, 12, 11, 10, bright);
    boat_ui_canvas_text(canvas, "Select a mood to audition it from the start:", 12, 32, 10, plain);
    for (unsigned i = 0; i < package->mood_count; ++i) {
        char line[BOAT_PLUGIN_MUSIC_TEXT + 32];
        snprintf(line, sizeof(line), "%u  %s%s", i + 1, package->moods[i].id,
            i != current  ? ""
                : playing ? "   playing"
                          : "   selected");
        boat_ui_canvas_text(canvas, line, 12, 49 + (int)i * 11, 10, i == current ? chosen : plain);
    }
    boat_ui_canvas_text(canvas, "SPACE: restart    ESC: exit", 12, 142, 10, plain);
    return review_sdl_host_end_canvas(host);
}

static bool play(
    const BoatMusicPackage *package, Audition *auditions, unsigned demo_frames, const char *output)
{
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig config = { .title = "Music package audition",
        .width = 360,
        .height = 160,
        .window_width = 720,
        .window_height = 320,
        .with_ui = true };
    if (!review_sdl_host_init(&host, &config)) {
        fprintf(stderr, "Cannot open the audition window: %s\n", host.error);
        return false;
    }
    unsigned current = package->default_mood;
    Playback playback = { .audition = &auditions[current] };
    ProteusSdlAudio audio = { 0 };
    ProteusSdlAudioSource source = { 0 };
    bool ok = proteus_sdl_audio_open(&audio)
        && proteus_sdl_audio_add(&audio, &source, 2, true, play_callback, &playback);
    if (ok)
        play_from_start(&source, &playback, &auditions[current]);
    HostInput input = { 0 };
    ProteusSdlFrameEvents events;
    for (unsigned frame = 0; ok && (!demo_frames || frame < demo_frames)
        && proteus_sdl_shell_poll_events(&host.shell, &input, &events)
        && !host_input_key_pressed(&input, HOST_KEY_ESCAPE);
        ++frame) {
        unsigned next = current;
        if (demo_frames && frame == demo_frames / 2)
            next = (current + 1) % package->mood_count;
        for (uint32_t text; (text = host_input_next_text(&input));)
            if (text >= '1' && text < '1' + package->mood_count)
                next = text - '1';
        if (next != current || host_input_key_pressed(&input, HOST_KEY_SPACE)) {
            current = next;
            play_from_start(&source, &playback, &auditions[current]);
        }
        bool playing = atomic_load_explicit(&playback.position, memory_order_relaxed)
            < auditions[current].frames;
        ok = draw_moods(&host, package, current, playing);
        if (!ok)
            fprintf(stderr, "Cannot draw the audition window: %s\n", host.error);
        if (ok && demo_frames && frame + 1 == demo_frames) {
            char path[2048];
            ok = snprintf(path, sizeof(path), "%s/audition.png", output) < (int)sizeof(path)
                && review_sdl_host_save_canvas(&host, path);
        }
    }
    proteus_sdl_audio_remove(&source);
    proteus_sdl_audio_close(&audio);
    review_sdl_host_destroy(&host);
    return ok;
}

static bool run_am1(const BoatMusicPackage *package, const char *sdk, const char *output,
    unsigned repeats, bool playback, unsigned demo_frames)
{
    Audition auditions[BOAT_MUSIC_MOODS_MAX] = { 0 };
    size_t total_bytes = 0;
    uint64_t estimated_frames
        = ((uint64_t)package->phrase_ticks * repeats * 48000 * 60000
              + (uint64_t)package->ticks_per_quarter * package->tempo_milli_bpm / 2)
            / ((uint64_t)package->ticks_per_quarter * package->tempo_milli_bpm)
        + 120000;
    if (estimated_frames * 8 * package->mood_count > PREVIEW_BYTES_MAX) {
        fprintf(stderr, "Package exceeds the 128 MiB audition PCM budget; reduce repeats\n");
        return false;
    }
    double target = .06;
    bool ok = true;
    for (unsigned mood = 0; ok && mood < package->mood_count; ++mood) {
        char error[256] = { 0 };
        Audition *a = &auditions[mood];
        ok = boat_music_render(
            package, mood, repeats, sdk, &a->samples, &a->frames, &a->stats, error, sizeof(error));
        if (!ok) {
            fprintf(stderr, "Render %s: %s\n", package->moods[mood].id, error);
            break;
        }
        total_bytes += a->frames * 2 * sizeof(float);
        if (total_bytes > PREVIEW_BYTES_MAX || a->stats.program_rms <= 0 || a->stats.peak <= 0) {
            fprintf(stderr, "Audition is silent or exceeds the 128 MiB preview budget\n");
            ok = false;
            break;
        }
        target = fmin(target, .7 * a->stats.program_rms / a->stats.peak);
    }
    for (unsigned mood = 0; ok && mood < package->mood_count; ++mood) {
        Audition *a = &auditions[mood];
        a->scale = (float)(target / a->stats.program_rms);
        double square = 0;
        for (size_t i = 0; i < a->frames * 2; ++i) {
            a->samples[i] *= a->scale;
            a->matched_peak = fmaxf(a->matched_peak, fabsf(a->samples[i]));
            if (i < a->stats.program_frames * 2)
                square += (double)a->samples[i] * a->samples[i];
        }
        a->matched_rms = sqrt(square / (a->stats.program_frames * 2));
        printf("%s: frames=%zu program_rms=%.6f peak=%.6f tail_peak=%.6f\n",
            package->moods[mood].id, a->frames, a->matched_rms, a->matched_peak,
            a->stats.tail_peak * a->scale);
    }
    if (ok)
        ok = export_audio(output, package, auditions);
    if (ok && playback)
        ok = play(package, auditions, demo_frames, output);
    for (unsigned i = 0; i < package->mood_count; ++i)
        free(auditions[i].samples);
    return ok;
}

// Calibrate matched-loudness audition gain before initializing BoatMusicEngine
// (SunVox allows a single global instance per process).
static bool calibrate_am2_scale(const BoatMusicPackage *package, const char *sdk, float *out_scale)
{
    double target = 0.06;
    double default_rms = 0.0;
    double min_peak_cap = INFINITY;
    for (unsigned mood = 0; mood < package->mood_count; ++mood) {
        float *samples = NULL;
        size_t frames = 0;
        BoatMusicRenderStats stats = { 0 };
        char error[256] = { 0 };
        bool ok = boat_music_render(
            package, mood, 1, sdk, &samples, &frames, &stats, error, sizeof(error));
        free(samples);
        if (!ok) {
            if (mood == package->default_mood) {
                fprintf(stderr, "Calibrate %s: %s\n", package->moods[mood].id, error);
                return false;
            }
            continue;
        }
        if (stats.program_rms > 0.0 && stats.peak > 0.0) {
            target = fmin(target, 0.7 * stats.program_rms / stats.peak);
            min_peak_cap = fmin(min_peak_cap, 0.7 / stats.peak);
            if (mood == package->default_mood)
                default_rms = stats.program_rms;
        }
    }
    if (default_rms <= 0.0 || !isfinite(min_peak_cap)) {
        fprintf(stderr, "Calibrate %s: default mood produced silent PCM\n",
            package->moods[package->default_mood].id);
        return false;
    }
    *out_scale = (float)fmin(target / default_rms, min_peak_cap);
    return isfinite(*out_scale) && *out_scale > 0.0f;
}

static void print_am2_summary(const BoatMusicPackage *package, const BoatMusicEngineSnapshot *snap,
    uint64_t frames, double peak, double rms)
{
    printf("am2: cue=%s active=%s pending=%s rev=%u frames=%llu song_tick=%u "
           "mood_switches=%u last_queued_frames=%llu max_queued_frames=%llu "
           "last_transition_frames=%llu max_transition_frames=%llu "
           "max_concurrent_slots=%u peak=%.6f rms=%.6f non_finite=%llu\n",
        package->cue, snap->active_mood_id[0] ? snap->active_mood_id : "-",
        snap->has_pending_mood ? snap->pending_mood_id : "-", snap->active_revision,
        (unsigned long long)frames, snap->song_tick, snap->stats.mood_switches,
        (unsigned long long)snap->stats.last_queued_frames,
        (unsigned long long)snap->stats.max_queued_frames,
        (unsigned long long)snap->stats.last_transition_frames,
        (unsigned long long)snap->stats.max_transition_frames, snap->stats.max_concurrent_slots,
        peak, rms, (unsigned long long)snap->stats.non_finite);
}

static void print_am2_diag(BoatMusicEngine *engine, const BoatPluginDiagnostic *diag,
    const char *error, const char *prefix)
{
    char formatted[320] = { 0 };
    if (diag && diag->message[0])
        boat_music_engine_format_diagnostic(engine, diag, formatted, sizeof(formatted));
    else if (error && error[0])
        snprintf(formatted, sizeof(formatted), "%s", error);
    else
        snprintf(formatted, sizeof(formatted), "unknown music engine error");
    fprintf(stderr, "%s: %s\n", prefix, formatted);
}

static bool run_am2_headless(const BoatMusicPackage *package, const char *sdk, float scale,
    uint32_t seed, unsigned repeats, bool has_duration, double duration_sec,
    SwitchRequest *switches, unsigned switch_count, const char *write_wav)
{
    qsort(switches, switch_count, sizeof(*switches), compare_switches);
    uint64_t total_frames = has_duration
        ? (uint64_t)llround(duration_sec * (double)BOAT_MUSIC_SAMPLE_RATE)
        : tick_to_frame(package, (uint64_t)package->phrase_ticks * repeats);
    if (!has_duration && switch_count > 0) {
        uint64_t last_sw = switches[switch_count - 1].frame;
        if (total_frames <= last_sw) {
            total_frames = last_sw + tick_to_frame(package, package->transition_ticks)
                + BOAT_MUSIC_SAMPLE_RATE;
        }
    }
    if (!total_frames) {
        fprintf(stderr, "AM2 render duration must be at least 1 frame\n");
        return false;
    }

    float *wav_buf = NULL;
    if (write_wav) {
        if (total_frames > SIZE_MAX / 8 || total_frames * 8 > PREVIEW_BYTES_MAX) {
            fprintf(stderr, "AM2 WAV exceeds the 128 MiB audition PCM budget\n");
            return false;
        }
        wav_buf = calloc((size_t)total_frames * 2, sizeof(float));
        if (!wav_buf) {
            fprintf(stderr, "Out of memory allocating AM2 WAV buffer\n");
            return false;
        }
    }

    BoatMusicEngine *engine = calloc(1, sizeof(*engine));
    if (!engine) {
        free(wav_buf);
        return false;
    }
    char error[256] = { 0 };
    BoatPluginDiagnostic diag = { 0 };
    bool ok = boat_music_engine_init(engine, sdk, error, sizeof(error));
    if (!ok) {
        fprintf(stderr, "Init engine: %s\n", error);
        free(engine);
        free(wav_buf);
        return false;
    }
    ok = boat_music_engine_start(engine, package, 1u, seed, &diag, error, sizeof(error));
    if (!ok) {
        print_am2_diag(engine, &diag, error, "Start engine");
        boat_music_engine_shutdown(engine);
        free(engine);
        free(wav_buf);
        return false;
    }

    BoatMusicEngineSnapshot snap = { 0 };
    boat_music_engine_snapshot(engine, &snap);
    char prev_active[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
    char prev_pending[BOAT_PLUGIN_MUSIC_TEXT] = { 0 };
    bool prev_has_pending = false;
    snprintf(prev_active, sizeof(prev_active), "%s", snap.active_mood_id);
    printf("am2 start: cue=%s active=%s transition_ticks=%u phrase_ticks=%u seed=%u "
           "gain=%.6f frames=%llu\n",
        package->cue, snap.active_mood_id, package->transition_ticks, package->phrase_ticks, seed,
        scale, (unsigned long long)total_frames);

    float chunk_buf[BOAT_MUSIC_ENGINE_CHUNK_FRAMES * 2];
    double scaled_peak = 0.0;
    double scaled_sum_sq = 0.0;
    uint64_t frame = 0;
    unsigned sw_idx = 0;

    while (ok && frame < total_frames) {
        while (sw_idx < switch_count && switches[sw_idx].frame == frame) {
            boat_music_engine_snapshot(engine, &snap);
            if (!boat_music_engine_request_mood(engine, package->cue, switches[sw_idx].mood,
                    snap.active_revision, snap.owner_generation, &diag)) {
                print_am2_diag(engine, &diag, NULL, "Switch request");
                ok = false;
                break;
            }
            printf("t=%.3fs frame=%llu request mood=%s active=%s tick=%u\n",
                (double)frame / (double)BOAT_MUSIC_SAMPLE_RATE, (unsigned long long)frame,
                switches[sw_idx].mood, snap.active_mood_id, snap.song_tick);
            sw_idx++;
        }
        if (!ok)
            break;

        uint64_t next_stop = total_frames;
        if (frame + BOAT_MUSIC_ENGINE_CHUNK_FRAMES < next_stop)
            next_stop = frame + BOAT_MUSIC_ENGINE_CHUNK_FRAMES;
        if (sw_idx < switch_count && switches[sw_idx].frame < next_stop)
            next_stop = switches[sw_idx].frame;
        unsigned chunk = (unsigned)(next_stop - frame);

        if (!boat_music_engine_render(engine, chunk_buf, chunk, error, sizeof(error))) {
            fprintf(stderr, "Render frame %llu: %s\n", (unsigned long long)frame, error);
            ok = false;
            break;
        }
        for (unsigned i = 0; i < chunk * 2; ++i) {
            float sample = chunk_buf[i] * scale;
            if (!isfinite(sample)) {
                fprintf(
                    stderr, "Non-finite scaled sample at frame %llu\n", (unsigned long long)frame);
                ok = false;
                break;
            }
            double abs_sample = fabs((double)sample);
            if (abs_sample > scaled_peak)
                scaled_peak = abs_sample;
            scaled_sum_sq += (double)sample * (double)sample;
            if (wav_buf)
                wav_buf[(size_t)frame * 2 + i] = sample;
        }
        if (!ok)
            break;

        frame += chunk;
        boat_music_engine_snapshot(engine, &snap);
        bool active_changed = strcmp(snap.active_mood_id, prev_active) != 0;
        if (active_changed) {
            printf("t=%.3fs frame=%llu switched active=%s tick=%u switches=%u "
                   "transition_frames=%llu slots=%u\n",
                (double)frame / (double)BOAT_MUSIC_SAMPLE_RATE, (unsigned long long)frame,
                snap.active_mood_id, snap.song_tick, snap.stats.mood_switches,
                (unsigned long long)snap.stats.last_transition_frames, snap.occupied_slots);
            snprintf(prev_active, sizeof(prev_active), "%s", snap.active_mood_id);
        }
        if (snap.has_pending_mood != prev_has_pending
            || (snap.has_pending_mood && strcmp(snap.pending_mood_id, prev_pending) != 0)) {
            if (snap.has_pending_mood) {
                printf("t=%.3fs frame=%llu pending=%s active=%s tick=%u queued_frames=%llu\n",
                    (double)frame / (double)BOAT_MUSIC_SAMPLE_RATE, (unsigned long long)frame,
                    snap.pending_mood_id, snap.active_mood_id, snap.song_tick,
                    (unsigned long long)snap.stats.last_queued_frames);
                snprintf(prev_pending, sizeof(prev_pending), "%s", snap.pending_mood_id);
            } else if (prev_has_pending && !active_changed) {
                printf("t=%.3fs frame=%llu cancelled_pending active=%s tick=%u\n",
                    (double)frame / (double)BOAT_MUSIC_SAMPLE_RATE, (unsigned long long)frame,
                    snap.active_mood_id, snap.song_tick);
                prev_pending[0] = '\0';
            } else {
                prev_pending[0] = '\0';
            }
            prev_has_pending = snap.has_pending_mood;
        }
    }

    boat_music_engine_snapshot(engine, &snap);
    double scaled_rms = frame ? sqrt(scaled_sum_sq / ((double)frame * 2.0)) : 0.0;
    if (ok && (scaled_peak >= 1.0 || snap.stats.non_finite > 0)) {
        fprintf(stderr, "AM2 output clipped or non-finite (peak=%.6f non_finite=%llu)\n",
            scaled_peak, (unsigned long long)snap.stats.non_finite);
        ok = false;
    }
    if (ok && write_wav) {
        if (!write_wav_file(write_wav, wav_buf, (size_t)total_frames)) {
            fprintf(stderr, "Failed to export AM2 WAV to %s\n", write_wav);
            ok = false;
        }
    }
    if (ok)
        print_am2_summary(package, &snap, frame, scaled_peak, scaled_rms);

    boat_music_engine_shutdown(engine);
    free(engine);
    free(wav_buf);
    return ok;
}

static void live_audio_callback(void *context, float *out, unsigned frames)
{
    (void)context;
    if (atomic_load_explicit(&g_live_audio.quit, memory_order_acquire)
        || atomic_load_explicit(&g_live_audio.render_error, memory_order_acquire)
        || !g_live_audio.engine) {
        memset(out, 0, (size_t)frames * 2 * sizeof(*out));
        return;
    }
    unsigned done = 0;
    char error[256] = { 0 };
    while (done < frames) {
        unsigned chunk = frames - done;
        if (chunk > BOAT_MUSIC_ENGINE_CHUNK_FRAMES)
            chunk = BOAT_MUSIC_ENGINE_CHUNK_FRAMES;
        if (!boat_music_engine_render(
                g_live_audio.engine, out + (size_t)done * 2, chunk, error, sizeof(error))) {
            memset(out, 0, (size_t)frames * 2 * sizeof(*out));
            snprintf(g_live_audio.error_msg, sizeof(g_live_audio.error_msg), "%s", error);
            atomic_store_explicit(&g_live_audio.render_error, true, memory_order_release);
            return;
        }
        float scale = g_live_audio.scale;
        for (unsigned i = 0; i < chunk * 2; ++i)
            out[(size_t)done * 2 + i] *= scale;
        done += chunk;
    }
}

static LiveMeta meta_from_package(const BoatMusicPackage *package)
{
    LiveMeta meta = { 0 };
    snprintf(meta.cue, sizeof(meta.cue), "%s", package->cue);
    meta.mood_count = package->mood_count;
    for (unsigned i = 0; i < package->mood_count && i < BOAT_MUSIC_MOODS_MAX; ++i)
        snprintf(meta.moods[i], sizeof(meta.moods[i]), "%s", package->moods[i].id);
    return meta;
}

typedef struct {
    LiveMeta history[BOAT_MUSIC_UNDO_MAX + 1];
    unsigned history_depth;
    LiveMeta pending_meta;
    bool has_pending_meta;
    bool pending_is_undo;
    unsigned last_revision;
} LiveMetaTracker;

static void tracker_sync(LiveMetaTracker *tracker, const BoatMusicEngineSnapshot *snap)
{
    if (snap->active_revision == tracker->last_revision)
        return;
    if (tracker->has_pending_meta) {
        if (tracker->pending_is_undo && tracker->history_depth >= 2) {
            tracker->history_depth--;
        } else if (!tracker->pending_is_undo) {
            if (tracker->history_depth == BOAT_MUSIC_UNDO_MAX + 1) {
                memmove(tracker->history, tracker->history + 1,
                    (tracker->history_depth - 1) * sizeof(tracker->history[0]));
                tracker->history[tracker->history_depth - 1] = tracker->pending_meta;
            } else {
                tracker->history[tracker->history_depth++] = tracker->pending_meta;
            }
        }
        tracker->has_pending_meta = false;
    }
    tracker->last_revision = snap->active_revision;
}

static const LiveMeta *tracker_active(const LiveMetaTracker *tracker)
{
    return &tracker->history[tracker->history_depth - 1];
}

static void print_live_status_line(
    const BoatMusicEngineSnapshot *snap, const BoatMusicPackage *pkg, bool tty, bool newline)
{
    if (tty && !newline)
        printf("\r\033[K");
    printf("rev=%u active=%s pending=%s%s tick=%u/%u slots=%u(ret=%u) queued=%llu max_q=%llu "
           "switches=%u",
        snap->active_revision, snap->active_mood_id[0] ? snap->active_mood_id : "-",
        snap->has_pending_mood ? snap->pending_mood_id : "-",
        snap->has_pending_commit ? " [commit]" : "", snap->song_tick, pkg->phrase_ticks,
        snap->occupied_slots, snap->retiring_count,
        (unsigned long long)snap->stats.last_queued_frames,
        (unsigned long long)snap->stats.max_queued_frames, snap->stats.mood_switches);
    if (newline)
        putchar('\n');
    fflush(stdout);
}

static void handle_live_command(char ch, const char *directory, BoatMusicEngine *engine,
    LiveMetaTracker *tracker, bool tty, bool *want_quit)
{
    BoatMusicEngineSnapshot snap = { 0 };
    boat_music_engine_snapshot(engine, &snap);
    tracker_sync(tracker, &snap);
    const LiveMeta *meta = tracker_active(tracker);
    BoatPluginDiagnostic diag = { 0 };
    char error[256] = { 0 };

    if (ch >= '1' && ch <= '8') {
        unsigned idx = (unsigned)(ch - '1');
        if (idx >= meta->mood_count) {
            if (tty)
                putchar('\n');
            printf("Mood %u out of range (1..%u)\n", idx + 1, meta->mood_count);
            return;
        }
        if (!boat_music_engine_request_mood(engine, meta->cue, meta->moods[idx],
                snap.active_revision, snap.owner_generation, &diag)) {
            if (tty)
                putchar('\n');
            print_am2_diag(engine, &diag, NULL, "Mood request");
        } else {
            if (tty)
                putchar('\n');
            printf("Queued mood '%s' for next transition grid\n", meta->moods[idx]);
        }
    } else if (ch == 'm' || ch == 'M') {
        if (meta->mood_count < 2)
            return;
        unsigned base = snap.active_mood;
        if (snap.has_pending_mood) {
            for (unsigned i = 0; i < meta->mood_count; ++i) {
                if (!strcmp(meta->moods[i], snap.pending_mood_id)) {
                    base = i;
                    break;
                }
            }
        }
        unsigned next = (base + 1) % meta->mood_count;
        if (!boat_music_engine_request_mood(engine, meta->cue, meta->moods[next],
                snap.active_revision, snap.owner_generation, &diag)) {
            if (tty)
                putchar('\n');
            print_am2_diag(engine, &diag, NULL, "Mood request");
        } else {
            if (tty)
                putchar('\n');
            printf("Queued mood '%s' for next transition grid\n", meta->moods[next]);
        }
    } else if (ch == 'r' || ch == 'R') {
        if (tty)
            putchar('\n');
        BoatMusicPackage *cand = calloc(1, sizeof(*cand));
        if (!cand) {
            fprintf(stderr, "Reload: out of memory\n");
            return;
        }
        if (boat_music_package_read(directory, cand, &diag) != BOAT_PLUGIN_OK) {
            fprintf(stderr, "Reload failed (keeping active rev=%u): %s:%s: %s\n",
                snap.active_revision, diag.file, diag.field, diag.message);
            free(cand);
            return;
        }
        if (!boat_music_engine_stage_package(engine, cand, &diag, error, sizeof(error))) {
            print_am2_diag(engine, &diag, error, "Reload stage failed (keeping active)");
            free(cand);
            return;
        }
        if (!boat_music_engine_commit(engine, &diag)) {
            boat_music_engine_discard(engine);
            print_am2_diag(engine, &diag, NULL, "Reload commit failed (keeping active)");
            free(cand);
            return;
        }
        tracker->pending_meta = meta_from_package(cand);
        tracker->has_pending_meta = true;
        tracker->pending_is_undo = false;
        printf("Staged reload (%s) -> commit pending at next transition grid\n", cand->digest);
        free(cand);
    } else if (ch == 'u' || ch == 'U') {
        if (tty)
            putchar('\n');
        if (!boat_music_engine_undo(engine, &diag, error, sizeof(error))) {
            print_am2_diag(engine, &diag, error, "Undo failed (keeping active)");
            return;
        }
        if (!boat_music_engine_commit(engine, &diag)) {
            boat_music_engine_discard(engine);
            print_am2_diag(engine, &diag, NULL, "Undo commit failed (keeping active)");
            return;
        }
        if (tracker->history_depth >= 2) {
            tracker->pending_meta = tracker->history[tracker->history_depth - 2];
            tracker->has_pending_meta = true;
            tracker->pending_is_undo = true;
        }
        printf("Staged Undo -> commit pending at next transition grid\n");
    } else if (ch == 'q' || ch == 'Q' || ch == '\x1b') {
        *want_quit = true;
    } else if (ch == 'h' || ch == '?') {
        if (tty)
            putchar('\n');
        printf("Controls: 1..%u mood, m next mood, r reload from disk, u undo, q quit\n",
            meta->mood_count);
    }
}

static bool run_am2_live(const char *directory, const BoatMusicPackage *package, const char *sdk,
    float scale, uint32_t seed, bool no_audio, bool has_duration, double duration_sec,
    unsigned demo_frames, SwitchRequest *switches, unsigned switch_count)
{
    qsort(switches, switch_count, sizeof(*switches), compare_switches);
    uint64_t target_frames = 0;
    if (has_duration)
        target_frames = (uint64_t)llround(duration_sec * (double)BOAT_MUSIC_SAMPLE_RATE);
    else if (demo_frames)
        target_frames = (uint64_t)demo_frames * (BOAT_MUSIC_SAMPLE_RATE / 60u);

    BoatMusicEngine *engine = calloc(1, sizeof(*engine));
    if (!engine)
        return false;
    char error[256] = { 0 };
    BoatPluginDiagnostic diag = { 0 };
    if (!boat_music_engine_init(engine, sdk, error, sizeof(error))) {
        fprintf(stderr, "Init engine: %s\n", error);
        free(engine);
        return false;
    }
    if (!boat_music_engine_start(engine, package, 1u, seed, &diag, error, sizeof(error))) {
        print_am2_diag(engine, &diag, error, "Start engine");
        boat_music_engine_shutdown(engine);
        free(engine);
        return false;
    }

    LiveMetaTracker tracker = { 0 };
    tracker.history[0] = meta_from_package(package);
    tracker.history_depth = 1;
    tracker.last_revision = 1;

    printf("AM2 live audition: %s (cue=%s, transition_ticks=%u, phrase_ticks=%u, gain=%.6f)\n",
        package->name, package->cue, package->transition_ticks, package->phrase_ticks, scale);
    printf("Moods:");
    for (unsigned i = 0; i < package->mood_count; ++i)
        printf("  %u:%s", i + 1, package->moods[i].id);
    printf(
        "\nControls: 1..%u mood | m next mood | r reload | u undo | q quit\n", package->mood_count);
    fflush(stdout);

    ProteusSdlAudio audio = { 0 };
    ProteusSdlAudioSource source = { 0 };
    if (!no_audio) {
        g_live_audio = (LiveAudioContext) { .engine = engine, .scale = scale };
        atomic_init(&g_live_audio.quit, false);
        atomic_init(&g_live_audio.render_error, false);
        if (!proteus_sdl_audio_open(&audio)
            || !proteus_sdl_audio_add(&audio, &source, 2, true, live_audio_callback, NULL)) {
            proteus_sdl_audio_close(&audio);
            boat_music_engine_shutdown(engine);
            free(engine);
            return false;
        }
        proteus_sdl_audio_set_playing(&source, true);
    }

#ifdef _WIN32
    bool stdout_tty = _isatty(_fileno(stdout)) != 0;
#else
    bool stdin_tty = isatty(STDIN_FILENO) != 0;
    bool stdout_tty = isatty(STDOUT_FILENO) != 0;
    struct termios orig_termios = { 0 };
    if (stdin_tty && tcgetattr(STDIN_FILENO, &orig_termios) == 0) {
        struct termios raw = orig_termios;
        raw.c_lflag &= (tcflag_t) ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    } else {
        stdin_tty = false;
    }

#endif
    signal(SIGINT, on_signal_quit);
    signal(SIGTERM, on_signal_quit);

    bool ok = true;
    bool want_quit = false;
#ifndef _WIN32
    bool stdin_eof = false;
#endif
    unsigned sw_idx = 0;
    uint64_t last_printed_frame = 0;
    BoatMusicEngineSnapshot prev_snap = { 0 };
    boat_music_engine_snapshot(engine, &prev_snap);
    print_live_status_line(&prev_snap, package, stdout_tty, !stdout_tty);

    float headless_buf[BOAT_MUSIC_ENGINE_CHUNK_FRAMES * 2];
    double headless_peak = 0.0;
    double headless_sum_sq = 0.0;
    uint64_t headless_frames = 0;

    while (!want_quit && !g_signal_quit
        && !atomic_load_explicit(&g_live_audio.render_error, memory_order_acquire)) {
#ifdef _WIN32
        while (_kbhit()) {
            handle_live_command(
                (char)_getch(), directory, engine, &tracker, stdout_tty, &want_quit);
            if (want_quit)
                break;
        }
#else
        if (!stdin_eof) {
            struct pollfd pfd = { .fd = STDIN_FILENO, .events = POLLIN };
            while (poll(&pfd, 1, 0) > 0 && (pfd.revents & (POLLIN | POLLHUP))) {
                char ch = 0;
                ssize_t n = read(STDIN_FILENO, &ch, 1);
                if (n == 1) {
                    handle_live_command(ch, directory, engine, &tracker, stdout_tty, &want_quit);
                    if (want_quit)
                        break;
                } else {
                    stdin_eof = true;
                    break;
                }
            }
        }
#endif
        if (want_quit || g_signal_quit)
            break;

        BoatMusicEngineSnapshot snap = { 0 };
        boat_music_engine_snapshot(engine, &snap);
        tracker_sync(&tracker, &snap);

        while (sw_idx < switch_count && snap.current_frame >= switches[sw_idx].frame) {
            const LiveMeta *meta = tracker_active(&tracker);
            if (!boat_music_engine_request_mood(engine, meta->cue, switches[sw_idx].mood,
                    snap.active_revision, snap.owner_generation, &diag)) {
                if (stdout_tty)
                    putchar('\n');
                print_am2_diag(engine, &diag, NULL, "Switch request");
                ok = false;
                want_quit = true;
                break;
            }
            sw_idx++;
        }
        if (want_quit)
            break;

        if (target_frames && snap.current_frame >= target_frames)
            break;

        if (no_audio) {
            if (stdin_eof && !target_frames)
                break;
            unsigned chunk = BOAT_MUSIC_ENGINE_CHUNK_FRAMES;
            if (target_frames && target_frames - snap.current_frame < chunk)
                chunk = (unsigned)(target_frames - snap.current_frame);
            if (!chunk)
                break;
            if (!boat_music_engine_render(engine, headless_buf, chunk, error, sizeof(error))) {
                fprintf(stderr, "Render: %s\n", error);
                ok = false;
                break;
            }
            for (unsigned i = 0; i < chunk * 2; ++i) {
                float s = headless_buf[i] * scale;
                double a = fabs((double)s);
                if (a > headless_peak)
                    headless_peak = a;
                headless_sum_sq += (double)s * (double)s;
            }
            headless_frames += chunk;
        } else {
#ifdef _WIN32
            Sleep(15);
#else
            nanosleep(&(struct timespec) { .tv_nsec = 15000000L }, NULL);
#endif
        }

        boat_music_engine_snapshot(engine, &snap);
        tracker_sync(&tracker, &snap);
        bool changed = snap.active_revision != prev_snap.active_revision
            || snap.active_mood != prev_snap.active_mood
            || snap.has_pending_mood != prev_snap.has_pending_mood
            || snap.has_pending_commit != prev_snap.has_pending_commit
            || snap.occupied_slots != prev_snap.occupied_slots
            || snap.retiring_count != prev_snap.retiring_count
            || strcmp(snap.pending_mood_id, prev_snap.pending_mood_id) != 0;
        if (changed) {
            print_live_status_line(&snap, package, stdout_tty, true);
            last_printed_frame = snap.current_frame;
            prev_snap = snap;
        } else if (stdout_tty && snap.current_frame - last_printed_frame >= 12000u) {
            print_live_status_line(&snap, package, true, false);
            last_printed_frame = snap.current_frame;
        }
    }

    if (stdout_tty)
        putchar('\n');
#ifndef _WIN32
    if (stdin_tty)
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
#endif
    if (atomic_load_explicit(&g_live_audio.render_error, memory_order_acquire)) {
        fprintf(stderr, "Live audio render error: %s\n", g_live_audio.error_msg);
        ok = false;
    }
    atomic_store_explicit(&g_live_audio.quit, true, memory_order_release);
    proteus_sdl_audio_remove(&source);
    proteus_sdl_audio_close(&audio);
    g_live_audio.engine = NULL;

    BoatMusicEngineSnapshot final_snap = { 0 };
    boat_music_engine_snapshot(engine, &final_snap);
    double final_peak = no_audio ? headless_peak : final_snap.stats.peak * (double)scale;
    double final_rms = no_audio
        ? (headless_frames ? sqrt(headless_sum_sq / ((double)headless_frames * 2.0)) : 0.0)
        : final_snap.stats.rms * (double)scale;
    if (ok)
        print_am2_summary(package, &final_snap, final_snap.current_frame, final_peak, final_rms);

    boat_music_engine_shutdown(engine);
    free(engine);
    return ok;
}

static const char *default_sdk_path(char *path, size_t capacity)
{
#if defined(_WIN32)
    const char *name = "sunvox.dll";
#elif defined(__APPLE__)
    const char *name = "sunvox.dylib";
#else
    const char *name = "sunvox.so";
#endif
    char directory[3072];
    if (boat_file_executable_directory(directory, sizeof(directory))) {
        int n = snprintf(path, capacity, "%s%s", directory, name);
        if (n > 0 && (size_t)n < capacity && boat_file_exists(path))
            return path;
    }
    if (boat_file_exists(PROTEUS_SUNVOX_LIBRARY))
        return PROTEUS_SUNVOX_LIBRARY;
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        goto usage;
    char sdk_path[4096];
    const char *directory = argv[1], *sdk = default_sdk_path(sdk_path, sizeof(sdk_path));
    const char *output = "build/music-am1";
    const char *write_wav = NULL;
    unsigned repeats = 1, demo_frames = 0;
    bool playback = false, live = false, no_audio = false;
    bool has_duration = false, has_seed = false;
    double duration_sec = 0.0;
    uint32_t seed = 1u;
    SwitchRequest switches[AM2_SWITCHES_MAX];
    unsigned switch_count = 0;

    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--play"))
            playback = true;
        else if (!strcmp(argv[i], "--live"))
            live = true;
        else if (!strcmp(argv[i], "--no-audio"))
            no_audio = true;
        else if (!strcmp(argv[i], "--sunvox") && i + 1 < argc)
            sdk = argv[++i];
        else if (!strcmp(argv[i], "--output") && i + 1 < argc)
            output = argv[++i];
        else if (!strcmp(argv[i], "--write-wav") && i + 1 < argc)
            write_wav = argv[++i];
        else if (!strcmp(argv[i], "--switch") && i + 1 < argc) {
            if (switch_count >= AM2_SWITCHES_MAX
                || !parse_switch_arg(argv[++i], &switches[switch_count], switch_count))
                goto usage;
            switch_count++;
        } else if (!strcmp(argv[i], "--duration") && i + 1 < argc) {
            if (!parse_duration_arg(argv[++i], &duration_sec))
                goto usage;
            has_duration = true;
        } else if (!strcmp(argv[i], "--seed") && i + 1 < argc) {
            if (!parse_u32_arg(argv[++i], &seed))
                goto usage;
            has_seed = true;
        } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            char *end;
            unsigned long value = strtoul(argv[++i], &end, 10);
            if (!argv[i][0] || *end || value < 1 || value > 36000)
                goto usage;
            demo_frames = (unsigned)value;
        } else if (!strcmp(argv[i], "--repeats") && i + 1 < argc) {
            char *end;
            errno = 0;
            unsigned long value = strtoul(argv[++i], &end, 10);
            if (errno || !argv[i][0] || *end || value < 1 || value > 4)
                goto usage;
            repeats = (unsigned)value;
        } else
            goto usage;
    }

    bool am2_mode
        = live || switch_count > 0 || write_wav != NULL || no_audio || has_duration || has_seed;
    if (!sdk) {
        fprintf(stderr,
            "SunVox runtime not found beside music_audition or in the configured SDK; "
            "rebuild the target or pass --sunvox /absolute/library.\n");
        return 1;
    }
    if (!am2_mode && demo_frames && !playback)
        goto usage;
    if (am2_mode && demo_frames && !live && !playback)
        goto usage;
    if (live && write_wav != NULL)
        goto usage;

    BoatMusicPackage *package = calloc(1, sizeof(*package));
    if (!package)
        return 1;
    BoatPluginDiagnostic diagnostic = { 0 };
    if (boat_music_package_read(directory, package, &diagnostic) != BOAT_PLUGIN_OK) {
        fprintf(stderr, "%s:%s: %s\n", diagnostic.file, diagnostic.field, diagnostic.message);
        free(package);
        return 1;
    }

    bool ok = false;
    if (!am2_mode) {
        ok = run_am1(package, sdk, output, repeats, playback, demo_frames);
    } else {
        float scale = 1.0f;
        ok = calibrate_am2_scale(package, sdk, &scale);
        if (ok) {
            bool interactive_live = (live || (playback && !write_wav && !no_audio));
            if (interactive_live) {
                ok = run_am2_live(directory, package, sdk, scale, seed, no_audio, has_duration,
                    duration_sec, demo_frames, switches, switch_count);
            } else {
                ok = run_am2_headless(package, sdk, scale, seed, repeats, has_duration,
                    duration_sec, switches, switch_count, write_wav);
            }
        }
    }
    free(package);
    return ok ? 0 : 1;

usage:
    fprintf(stderr,
        "usage: music_audition PACKAGE [--sunvox /absolute/library] "
        "[--output build/music-am1] [--repeats 1..4] [--play [--frames N]]\n"
        "       music_audition PACKAGE [--sunvox /absolute/library] "
        "[--live | --no-audio] [--write-wav out.wav] [--duration SEC] "
        "[--seed U32] [--switch SEC:MOOD ...]\n");
    return 2;
}
