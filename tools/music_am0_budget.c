// Opt-in AM0 engineering benchmark, not a hard memory/CPU bound or a playback test.
// Render ten seconds of up to 96 held notes; compare process RSS with zero slots.
#define _POSIX_C_SOURCE 200809L
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define SUNVOX_MAIN
#include <sunvox.h>

enum { RATE = 48000, BLOCK = 512, SLOTS = 3, PARTS = 8, VOICES = 4, TOTAL_FRAMES = RATE * 10 };

static double seconds(struct timespec start, struct timespec end)
{
    return (double)(end.tv_sec - start.tv_sec) + (double)(end.tv_nsec - start.tv_nsec) / 1e9;
}

static bool configure_slot(int slot)
{
    if (sv_lock_slot(slot) != 0)
        return false;
    bool ok = sv_set_event_t(slot, 1, 0) == 0;
    for (int part = 0; ok && part < PARTS; ++part) {
        char name[40];
        snprintf(name, sizeof(name), "part%d", part);
        int generator = sv_new_module(slot, "Generator", name, 0, 0, 0);
        int filter = sv_new_module(slot, "Filter", name, 0, 0, 0);
        ok = generator >= 0 && filter >= 0;
        if (ok)
            ok = sv_connect_module(slot, generator, filter) == 0
                && sv_connect_module(slot, filter, 0) == 0;
        if (ok)
            ok = sv_set_module_ctl_value(slot, generator, 0, 8, 0) == 0
                && sv_set_module_ctl_value(slot, generator, 1, 1, 0) == 0 // Saw.
                && sv_set_module_ctl_value(slot, generator, 3, 4, 0) == 0 // 15.625 ms.
                && sv_set_module_ctl_value(slot, generator, 4, 64, 0) == 0 // 250 ms.
                && sv_set_module_ctl_value(slot, generator, 5, VOICES, 0) == 0
                && sv_set_module_ctl_value(slot, filter, 1, 4000 + part * 300, 0) == 0;
        for (int voice = 0; ok && voice < VOICES; ++voice)
            ok = sv_send_event(
                     slot, part * VOICES + voice, 37 + part + voice * 3, 100, generator + 1, 0, 0)
                == 0;
    }
    return sv_unlock_slot(slot) == 0 && ok;
}

static bool render(int slots)
{
    float buffer[BLOCK * 2];
    unsigned long long samples = 0;
    double sum = 0;
    float peak = 0;
    unsigned invalid = 0;
    uint32_t ticks_rate = sv_get_ticks_per_second();
    if (!ticks_rate)
        return false;
    struct timespec cpu_start, cpu_end, wall_start, wall_end;
    if (clock_gettime(CLOCK_MONOTONIC, &wall_start) != 0
        || clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_start) != 0)
        return false;
    for (unsigned pos = 0; pos < TOTAL_FRAMES; pos += BLOCK) {
        unsigned count = TOTAL_FRAMES - pos < BLOCK ? TOTAL_FRAMES - pos : BLOCK;
        if (sv_audio_callback(buffer, (int)count, 0, (uint32_t)((uint64_t)pos * ticks_rate / RATE))
            < 0)
            return false;
        for (unsigned i = 0; i < count * 2; ++i) {
            if (!isfinite(buffer[i]))
                ++invalid;
            peak = fmaxf(peak, fabsf(buffer[i]));
            sum += (double)buffer[i] * buffer[i];
            ++samples;
        }
    }
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_end) != 0
        || clock_gettime(CLOCK_MONOTONIC, &wall_end) != 0)
        return false;
    double cpu = seconds(cpu_start, cpu_end);
    printf("frames=%d samples=%llu render_cpu_s=%.6f render_wall_s=%.6f "
           "realtime_cpu_pct=%.3f peak=%.6f rms=%.6f nonfinite=%u\n",
        TOTAL_FRAMES, samples, cpu, seconds(wall_start, wall_end), cpu / 10 * 100, peak,
        sqrt(sum / (double)samples), invalid);
    return invalid == 0 && isfinite(sum) && peak < 1 && (slots == 0 || peak > .0001f);
}

int main(int argc, char **argv)
{
    int slots = SLOTS;
    if (argc < 2 || argc > 3 || argv[1][0] != '/') {
        fprintf(stderr, "usage: %s /absolute/path/sunvox.dylib [slots:0..3]\n", argv[0]);
        return 2;
    }
    if (argc == 3) {
        char *end;
        errno = 0;
        long parsed = strtol(argv[2], &end, 10);
        if (errno || !argv[2][0] || *end || parsed < 0 || parsed > SLOTS) {
            fprintf(stderr, "slots must be an integer in 0..3\n");
            return 2;
        }
        slots = (int)parsed;
    }
    if (sv_load_dll2(argv[1]) != 0)
        return 1;
    int version = sv_init(NULL, RATE, 2,
        SV_INIT_FLAG_OFFLINE | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD
            | SV_INIT_FLAG_NO_DEBUG_OUTPUT);
    if (version < 0) {
        sv_unload_dll();
        return 1;
    }
    printf("version=%06x slots=%d parts_per_slot=%d voices_per_part=%d active_notes=%d "
           "rate=%d duration_s=10\n",
        version, slots, PARTS, VOICES, slots * PARTS * VOICES, RATE);
    bool ok = sv_get_sample_rate() == RATE;
    int opened = 0;
    for (int slot = 0; ok && slot < slots; ++slot) {
        ok = sv_open_slot(slot) == 0;
        if (ok) {
            ++opened;
            ok = configure_slot(slot);
        }
    }
    if (ok)
        ok = render(slots);
    for (int slot = 0; slot < opened; ++slot)
        sv_close_slot(slot);
    sv_deinit();
    sv_unload_dll();
    return ok ? 0 : 1;
}
