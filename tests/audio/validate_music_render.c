// Opt-in native SDK qualification: offline frames only, no devices or wall-clock waits.
#include "plugins/boat_music_package.h"
#include "tools/music_am1_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

static bool validate_repeat(const BoatMusicPackage *package, const char *library)
{
    float *first = NULL, *second = NULL;
    size_t first_frames = 0, second_frames = 0;
    BoatMusicRenderStats a, b;
    char error[256];
    CHECK(
        boat_music_render(package, 0, 2, library, &first, &first_frames, &a, error, sizeof(error)));
    CHECK(boat_music_render(
        package, 0, 2, library, &second, &second_frames, &b, error, sizeof(error)));
    CHECK(first_frames == second_frames);
    CHECK(first_frames == a.program_frames + a.tail_frames && a.tail_frames == 120000);
    CHECK(a.sample_rate == 48000 && a.note_on_count == a.note_off_count);
    CHECK(a.note_on_count == package->moods[0].note_count * 2);
    CHECK(a.peak > 0 && a.peak < 1 && a.program_rms > 0 && a.tail_end_peak < .00001);
    CHECK(memcmp(first, second, first_frames * 2 * sizeof(float)) == 0);
    for (size_t i = 0; i < first_frames * 2; ++i)
        CHECK(isfinite(first[i]) && fabsf(first[i]) < 1);
    printf("repeat: frames=%zu notes=%u peak=%.8f rms=%.8f tail=%.8f\n", first_frames,
        a.note_on_count, a.peak, a.rms, a.tail_peak);
    free(first);
    free(second);
    return true;
}

static bool validate_terminal_release(const BoatMusicPackage *source, const char *library)
{
    BoatMusicPackage *package = malloc(sizeof(*package));
    CHECK(package);
    *package = *source;
    // A terminal held note makes an abrupt gate cut observably different from a release.
    package->moods[0].first_note = 0;
    package->moods[0].note_count = package->note_count = 1;
    package->moods[0].controls[0] = (BoatMusicControl) { .gain = 40000, .brightness = 16000 };
    package->notes[0] = (BoatMusicNote) {
        .tick = 0, .duration = package->phrase_ticks, .part = 0, .note = 60, .velocity = 90
    };
    package->voices[package->parts[0].voice].wave = BOAT_MUSIC_TRIANGLE;
    package->voices[package->parts[0].voice].release_ms = 2000;
    package->voices[package->parts[0].voice].polyphony = 4;
    package->tempo_milli_bpm = 123457;
    package->phrase_ticks = 1536;
    package->notes[0].duration = 1536;
    float *samples = NULL;
    size_t frames = 0;
    BoatMusicRenderStats stats;
    char error[256];
    CHECK(
        boat_music_render(package, 0, 3, library, &samples, &frames, &stats, error, sizeof(error)));
    // Independent rational timing vector: 3 x four bars at 123.457 BPM, rounded once.
    CHECK(stats.program_frames == 1119742 && frames == 1239742);
    CHECK(stats.note_on_count == 3 && stats.note_off_count == 3);
    CHECK(stats.tail_peak > .00001 && stats.tail_end_peak < .00001);
    double release_energy = 0;
    for (size_t i = stats.program_frames * 2; i < frames * 2; ++i)
        release_energy += (double)samples[i] * samples[i];
    CHECK(release_energy > .00001);
    printf("terminal release: frames=%zu release_energy=%.8f late_peak=%.9f\n", frames,
        release_energy, stats.tail_end_peak);
    free(samples);
    free(package);
    return true;
}

static bool validate_failure(const BoatMusicPackage *source, const char *library)
{
    BoatMusicPackage *package = malloc(sizeof(*package));
    CHECK(package);
    *package = *source;
    package->moods[0].first_note = 0;
    package->moods[0].note_count = package->note_count = 2;
    package->voices[package->parts[0].voice].polyphony = 1;
    package->notes[0] = (BoatMusicNote) { 0, 384, 0, 60, 90 };
    package->notes[1] = (BoatMusicNote) { 0, 384, 0, 64, 90 };
    float sentinel = .125f, *samples = &sentinel;
    size_t frames = 123;
    BoatMusicRenderStats stats, preserved;
    memset(&stats, 0xa5, sizeof(stats));
    memcpy(&preserved, &stats, sizeof(stats));
    char error[256];
    CHECK(!boat_music_render(
        package, 0, 2, library, &samples, &frames, &stats, error, sizeof(error)));
    CHECK(strstr(error, "polyphony") != NULL);
    CHECK(samples == &sentinel && frames == 123 && sentinel == .125f);
    CHECK(memcmp(&stats, &preserved, sizeof(stats)) == 0);
    CHECK(
        !boat_music_render(source, 0, 0, library, &samples, &frames, &stats, error, sizeof(error)));
    CHECK(samples == &sentinel && frames == 123);
    CHECK(memcmp(&stats, &preserved, sizeof(stats)) == 0);
    free(package);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s package-directory /absolute/path/to/sunvox.dylib\n", argv[0]);
        return 2;
    }
    BoatMusicPackage *package = malloc(sizeof(*package));
    if (!package)
        return 1;
    BoatPluginDiagnostic diagnostic = { 0 };
    if (boat_music_package_read(argv[1], package, &diagnostic) != BOAT_PLUGIN_OK) {
        fprintf(stderr, "%s:%s: %s\n", diagnostic.file, diagnostic.field, diagnostic.message);
        free(package);
        return 1;
    }
    bool ok = validate_repeat(package, argv[2]) && validate_terminal_release(package, argv[2])
        && validate_failure(package, argv[2]);
    free(package);
    return ok ? 0 : 1;
}
