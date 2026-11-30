// Opt-in AM0 engineering benchmark, not a hard memory/CPU bound or a playback test.
// Default: ten seconds of up to 96 held notes. --cycles stresses staged graph lifetimes.
#define _POSIX_C_SOURCE 200809L
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif

#define SUNVOX_MAIN
#include <sunvox.h>

enum { RATE = 48000, BLOCK = 512, SLOTS = 3, PARTS = 8, VOICES = 4, TOTAL_FRAMES = RATE * 10 };
static int generators[SLOTS][PARTS];
static uint64_t frame;
static uint32_t ticks_rate;

typedef struct {
    uint64_t count;
    double square;
    float peak;
    unsigned invalid;
} Statistics;

static double seconds(struct timespec start, struct timespec end)
{
    return (double)(end.tv_sec - start.tv_sec) + (double)(end.tv_nsec - start.tv_nsec) / 1e9;
}

static uint64_t resident_bytes(void)
{
#ifdef __APPLE__
    mach_task_basic_info_data_t info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count)
        == KERN_SUCCESS)
        return (uint64_t)info.resident_size;
#endif
    return 0; // Current RSS unavailable; external platform tools can supply it.
}

static double rms(const Statistics *stats)
{
    return stats->count ? sqrt(stats->square / (double)stats->count) : 0;
}

static bool render(unsigned frames, Statistics *stats)
{
    float buffer[BLOCK * 2];
    while (frames) {
        unsigned count = frames < BLOCK ? frames : BLOCK;
        uint32_t ticks = (uint32_t)(frame * ticks_rate / RATE);
        if (sv_audio_callback(buffer, (int)count, 0, ticks) < 0)
            return false;
        for (unsigned i = 0; i < count * 2; ++i) {
            if (!isfinite(buffer[i]))
                ++stats->invalid;
            stats->peak = fmaxf(stats->peak, fabsf(buffer[i]));
            stats->square += (double)buffer[i] * buffer[i];
            ++stats->count;
        }
        frame += count;
        frames -= count;
    }
    return stats->invalid == 0 && isfinite(stats->square) && stats->peak < 1;
}

static bool configure_slot(int slot, int variant)
{
    if (sv_lock_slot(slot) != 0)
        return false;
    bool ok = sv_set_event_t(slot, 1, 0) == 0;
    const int waves[] = { 5, 0, 1, 2 }; // sine, triangle, saw, square.
    for (int part = 0; ok && part < PARTS; ++part) {
        char name[40];
        snprintf(name, sizeof(name), "part%d", part);
        int generator = sv_new_module(slot, "Generator", name, 0, 0, 0);
        int filter = sv_new_module(slot, "Filter", name, 0, 0, 0);
        generators[slot][part] = generator;
        ok = generator >= 0 && filter >= 0;
        if (ok)
            ok = sv_connect_module(slot, generator, filter) == 0
                && sv_connect_module(slot, filter, 0) == 0;
        // Across four cycles, cover all waveform/envelope/cutoff corners.
        int corner = (variant + part) % 32;
        int wave = variant < 0 ? 1 : waves[corner % 4];
        int attack = variant < 0 ? 4 : ((corner / 4) % 2 ? 128 : 1);
        int release = variant < 0 ? 64 : ((corner / 8) % 2 ? 512 : 3);
        int cutoff = variant < 0 ? 4000 + part * 300 : (corner / 16 ? 8000 : 400);
        if (ok)
            ok = sv_set_module_ctl_value(slot, generator, 0, 8, 0) == 0
                && sv_set_module_ctl_value(slot, generator, 1, wave, 0) == 0
                && sv_set_module_ctl_value(slot, generator, 3, attack, 0) == 0
                && sv_set_module_ctl_value(slot, generator, 4, release, 0) == 0
                && sv_set_module_ctl_value(slot, generator, 5, VOICES, 0) == 0
                && sv_set_module_ctl_value(slot, filter, 1, cutoff, 0) == 0;
        for (int voice = 0; ok && voice < VOICES; ++voice)
            ok = sv_send_event(
                     slot, part * VOICES + voice, 37 + part + voice * 3, 100, generator + 1, 0, 0)
                == 0;
    }
    return sv_unlock_slot(slot) == 0 && ok;
}

static bool verify_envelopes(int slots, int variant)
{
    for (int slot = 0; slot < slots; ++slot)
        for (int part = 0; part < PARTS; ++part) {
            int corner = (variant + part) % 32;
            int attack = (corner / 4) % 2 ? 128 : 1;
            int release = (corner / 8) % 2 ? 512 : 3;
            if (sv_get_module_ctl_value(slot, generators[slot][part], 3, 0) != attack
                || sv_get_module_ctl_value(slot, generators[slot][part], 4, 0) != release)
                return false;
        }
    return true;
}

static bool open_slots(int slots, int variant, int *opened)
{
    *opened = 0;
    for (int slot = 0; slot < slots; ++slot) {
        if (sv_open_slot(slot) != 0)
            return false;
        ++*opened;
        if (!configure_slot(slot, variant))
            return false;
    }
    return true;
}

static bool close_slots(int *opened)
{
    bool ok = true;
    for (int slot = 0; slot < *opened; ++slot)
        if (sv_close_slot(slot) != 0)
            ok = false;
    *opened = 0;
    return ok;
}

static bool release_notes(int slots)
{
    for (int slot = 0; slot < slots; ++slot) {
        if (sv_set_event_t(slot, 1, (int)(frame * ticks_rate / RATE)) != 0)
            return false;
        for (int part = 0; part < PARTS; ++part)
            for (int voice = 0; voice < VOICES; ++voice)
                if (sv_send_event(slot, part * VOICES + voice, NOTECMD_NOTE_OFF, 0,
                        generators[slot][part] + 1, 0, 0)
                    != 0)
                    return false;
    }
    return true;
}

static bool silent(void)
{
    Statistics stats = { 0 };
    return render(BLOCK * 4, &stats) && stats.peak < .00001f;
}

static bool benchmark(int slots)
{
    int opened;
    bool ok = open_slots(slots, -1, &opened);
    Statistics stats = { 0 };
    struct timespec cpu_start, cpu_end, wall_start, wall_end;
    if (ok)
        ok = clock_gettime(CLOCK_MONOTONIC, &wall_start) == 0
            && clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_start) == 0;
    if (ok)
        ok = render(TOTAL_FRAMES, &stats);
    if (ok)
        ok = clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_end) == 0
            && clock_gettime(CLOCK_MONOTONIC, &wall_end) == 0;
    if (ok) {
        double cpu = seconds(cpu_start, cpu_end);
        printf("frames=%d samples=%llu render_cpu_s=%.6f render_wall_s=%.6f "
               "realtime_cpu_pct=%.3f peak=%.6f rms=%.6f nonfinite=%u\n",
            TOTAL_FRAMES, (unsigned long long)stats.count, cpu, seconds(wall_start, wall_end),
            cpu / 10 * 100, stats.peak, rms(&stats), stats.invalid);
        ok = slots == 0 || stats.peak > .0001f;
    }
    bool closed = close_slots(&opened);
    return ok && closed;
}

static bool lifecycle(int slots, int cycles)
{
    uint64_t baseline = resident_bytes(), cleanup_min = UINT64_MAX, cleanup_max = 0;
    uint64_t postwarm_min = UINT64_MAX, postwarm_max = 0;
    printf("lifecycle cycles=%d corners=32 baseline_rss=%llu rss_available=%d "
           "attack_ms=3.90625,500 release_ms=11.71875,2000\n",
        cycles, (unsigned long long)baseline, baseline != 0);
    for (int cycle = 0; cycle < cycles; ++cycle) {
        int opened;
        int variant = (cycle % 4) * PARTS;
        bool ok = open_slots(slots, variant, &opened);
        Statistics held = { 0 }, tail = { 0 }, late = { 0 };
        if (ok)
            ok = render(RATE, &held) && verify_envelopes(slots, variant)
                && (slots == 0 || held.peak > .0001f);
        uint64_t active = resident_bytes();
        if (ok)
            ok = release_notes(slots) && render(RATE * 9 / 4, &tail)
                && (slots == 0 || tail.peak > .00001f) && render(RATE / 4, &late)
                && late.peak < .00001f;
        bool closed = close_slots(&opened);
        if (!ok || !closed || !silent()) {
            fprintf(stderr, "cycle=%d failed render/release/close/silence validation\n", cycle);
            return false;
        }
        // Reopen empty slots to prove previous graph/audio state did not survive retirement.
        for (int slot = 0; slot < slots; ++slot) {
            if (sv_open_slot(slot) != 0) {
                close_slots(&opened);
                return false;
            }
            ++opened;
        }
        ok = silent();
        closed = close_slots(&opened);
        if (!ok || !closed || !silent()) {
            fprintf(stderr, "cycle=%d failed empty-slot reopen validation\n", cycle);
            return false;
        }
        uint64_t cleanup = resident_bytes();
        if (cleanup) {
            if (cleanup < cleanup_min)
                cleanup_min = cleanup;
            if (cleanup > cleanup_max)
                cleanup_max = cleanup;
            if (cycle >= cycles / 2) {
                if (cleanup < postwarm_min)
                    postwarm_min = cleanup;
                if (cleanup > postwarm_max)
                    postwarm_max = cleanup;
            }
        }
        printf("cycle=%d variant=%d held_peak=%.6f tail_peak=%.6f late_peak=%.9f "
               "active_rss=%llu cleanup_rss=%llu\n",
            cycle, variant, held.peak, tail.peak, late.peak, (unsigned long long)active,
            (unsigned long long)cleanup);
    }
    printf("lifecycle_pass cycles=%d virtual_frames=%llu cleanup_rss_min=%llu "
           "cleanup_rss_max=%llu latter_half_rss_min=%llu latter_half_rss_max=%llu\n",
        cycles, (unsigned long long)frame, (unsigned long long)(cleanup_max ? cleanup_min : 0),
        (unsigned long long)cleanup_max, (unsigned long long)(postwarm_max ? postwarm_min : 0),
        (unsigned long long)postwarm_max);
    return true;
}

static bool integer(const char *text, int minimum, int maximum, int *result)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (errno || !text[0] || *end || parsed < minimum || parsed > maximum)
        return false;
    *result = (int)parsed;
    return true;
}

int main(int argc, char **argv)
{
    int slots = SLOTS, cycles = 0;
    if (argc < 2 || argv[1][0] != '/')
        goto usage;
    int arg = 2;
    if (arg < argc && argv[arg][0] != '-') {
        if (!integer(argv[arg++], 0, SLOTS, &slots))
            goto usage;
    }
    if (arg < argc) {
        if (arg + 2 != argc || strcmp(argv[arg], "--cycles") != 0
            || !integer(argv[arg + 1], 1, 10000, &cycles))
            goto usage;
        arg += 2;
    }
    if (arg != argc)
        goto usage;
    if (sv_load_dll2(argv[1]) != 0)
        return 1;
    int version = sv_init(NULL, RATE, 2,
        SV_INIT_FLAG_OFFLINE | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD
            | SV_INIT_FLAG_NO_DEBUG_OUTPUT);
    if (version < 0) {
        sv_unload_dll();
        return 1;
    }
    ticks_rate = sv_get_ticks_per_second();
    printf("version=%06x slots=%d parts_per_slot=%d voices_per_part=%d active_notes=%d rate=%d\n",
        version, slots, PARTS, VOICES, slots * PARTS * VOICES, RATE);
    bool ok = sv_get_sample_rate() == RATE && ticks_rate > 0;
    if (ok)
        ok = cycles ? lifecycle(slots, cycles) : benchmark(slots);
    sv_deinit();
    sv_unload_dll();
    return ok ? 0 : 1;
usage:
    fprintf(stderr, "usage: %s /absolute/path/sunvox.dylib [slots:0..3] [--cycles 1..10000]\n",
        argv[0]);
    return 2;
}
