// AM1 standalone package audition. Game integration and live adaptation belong to later steps.
#include "plugins/boat_music_package.h"
#include "raylib.h"
#include "tools/music_am1_render.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREVIEW_BYTES_MAX (128u * 1024u * 1024u)
typedef struct {
    float *samples;
    size_t frames;
    BoatMusicRenderStats stats;
    float scale;
    double matched_rms;
    float matched_peak;
} Audition;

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

static bool export_audio(
    const char *directory, const BoatMusicPackage *package, Audition *auditions)
{
    if (!DirectoryExists(directory) && MakeDirectory(directory) != 0)
        return false;
    char path[2048];
    for (unsigned mood = 0; mood < package->mood_count; ++mood) {
        if (snprintf(path, sizeof(path), "%s/%s.wav", directory, package->moods[mood].id)
            >= (int)sizeof(path))
            return false;
        Wave wave = { .frameCount = (unsigned)auditions[mood].frames,
            .sampleRate = 48000,
            .sampleSize = 32,
            .channels = 2,
            .data = auditions[mood].samples };
        if (!ExportWave(wave, path))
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

static bool play(
    const BoatMusicPackage *package, Audition *auditions, unsigned demo_frames, const char *output)
{
    InitWindow(720, 320, "Music package audition");
    if (!IsWindowReady())
        return false;
    InitAudioDevice();
    bool ok = IsAudioDeviceReady();
    Sound sounds[BOAT_MUSIC_MOODS_MAX] = { 0 };
    for (unsigned i = 0; ok && i < package->mood_count; ++i) {
        Wave wave = { .frameCount = (unsigned)auditions[i].frames,
            .sampleRate = 48000,
            .sampleSize = 32,
            .channels = 2,
            .data = auditions[i].samples };
        sounds[i] = LoadSoundFromWave(wave);
        ok = IsSoundValid(sounds[i]);
    }
    if (ok) {
        unsigned current = package->default_mood;
        PlaySound(sounds[current]);
        SetTargetFPS(60);
        for (unsigned frame = 0; !WindowShouldClose() && (!demo_frames || frame < demo_frames);
            ++frame) {
            if (demo_frames && frame == demo_frames / 2 && package->mood_count > 1) {
                StopSound(sounds[current]);
                current = (current + 1) % package->mood_count;
                PlaySound(sounds[current]);
            }
            for (unsigned i = 0; i < package->mood_count; ++i) {
                if (IsKeyPressed(KEY_ONE + (int)i)) {
                    StopSound(sounds[current]);
                    current = i;
                    PlaySound(sounds[current]);
                }
            }
            if (IsKeyPressed(KEY_SPACE)) {
                StopSound(sounds[current]);
                PlaySound(sounds[current]);
            }
            BeginDrawing();
            ClearBackground((Color) { 18, 37, 47, 255 });
            DrawText(package->name, 24, 22, 26, RAYWHITE);
            DrawText("Select a mood to audition it from the start:", 24, 65, 18, LIGHTGRAY);
            for (unsigned i = 0; i < package->mood_count; ++i)
                DrawText(TextFormat("%u  %s%s", i + 1, package->moods[i].id,
                             i == current
                                 ? (IsSoundPlaying(sounds[current]) ? "   playing" : "   selected")
                                 : ""),
                    24, 98 + (int)i * 22, 18, i == current ? SKYBLUE : LIGHTGRAY);
            DrawText("SPACE: restart    ESC: exit", 24, 270, 18, LIGHTGRAY);
            EndDrawing();
            if (demo_frames && frame + 1 == demo_frames) {
                char path[2048];
                if (snprintf(path, sizeof(path), "%s/audition.png", output) < (int)sizeof(path))
                    TakeScreenshot(path);
            }
        }
    }
    for (unsigned i = 0; i < package->mood_count; ++i)
        if (IsSoundValid(sounds[i]))
            UnloadSound(sounds[i]);
    if (IsAudioDeviceReady())
        CloseAudioDevice();
    CloseWindow();
    return ok;
}

int main(int argc, char **argv)
{
    if (argc < 4)
        goto usage;
    const char *directory = argv[1], *sdk = NULL, *output = "build/music-am1";
    unsigned repeats = 1, demo_frames = 0;
    bool playback = false;
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--play"))
            playback = true;
        else if (!strcmp(argv[i], "--sunvox") && i + 1 < argc)
            sdk = argv[++i];
        else if (!strcmp(argv[i], "--output") && i + 1 < argc)
            output = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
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
    if (!sdk || (demo_frames && !playback))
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
    Audition auditions[BOAT_MUSIC_MOODS_MAX] = { 0 };
    size_t total_bytes = 0;
    uint64_t estimated_frames
        = ((uint64_t)package->phrase_ticks * repeats * 48000 * 60000
              + (uint64_t)package->ticks_per_quarter * package->tempo_milli_bpm / 2)
            / ((uint64_t)package->ticks_per_quarter * package->tempo_milli_bpm)
        + 120000;
    if (estimated_frames * 8 * package->mood_count > PREVIEW_BYTES_MAX) {
        fprintf(stderr, "Package exceeds the 128 MiB audition PCM budget; reduce repeats\n");
        free(package);
        return 1;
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
    free(package);
    return ok ? 0 : 1;
usage:
    fprintf(stderr,
        "usage: music_audition PACKAGE --sunvox /absolute/library "
        "[--output build/music-am1] [--repeats 1..4] [--play [--frames N]]\n");
    return 2;
}
