// Windows C17 ABI smoke only; this does not qualify the game's Windows mixer.
// cl /std:c17 /I <sdk>\headers tools\music_am0_msvc.c /Fe:build\music_am0_msvc.exe user32.lib
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#define SUNVOX_MAIN
#include <sunvox.h>

int main(int argc, char **argv)
{
    if (argc != 2 || strlen(argv[1]) < 3 || argv[1][1] != ':'
        || (argv[1][2] != '\\' && argv[1][2] != '/')) {
        fprintf(stderr, "usage: music_am0_msvc.exe C:\\absolute\\path\\sunvox.dll\n");
        return 2;
    }
    if (sv_load_dll2(argv[1]) != 0)
        return 1;
    int version = sv_init(NULL, 48000, 2,
        SV_INIT_FLAG_OFFLINE | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD
            | SV_INIT_FLAG_NO_DEBUG_OUTPUT);
    if (version < 0) {
        sv_unload_dll();
        return 1;
    }
    int opened = sv_open_slot(0) == 0;
    int ok = opened && version == 0x020104 && sv_get_sample_rate() == 48000;
    if (ok) {
        sv_lock_slot(0);
        int voice = sv_new_module(0, "Generator", "AM0", 0, 0, 0);
        ok = voice >= 0 && sv_connect_module(0, voice, 0) == 0;
        sv_unlock_slot(0);
        ok = ok && sv_set_event_t(0, 1, 0) == 0;
        ok = ok && sv_send_event(0, 0, 49, 80, voice + 1, 0, 0) == 0;
    }
    float buffer[1024 * 2], peak = 0;
    for (unsigned frame = 0; ok && frame < 48 * 1024; frame += 1024) {
        uint32_t tick = (uint32_t)((uint64_t)frame * sv_get_ticks_per_second() / 48000);
        ok = sv_audio_callback(buffer, 1024, 0, tick) >= 0;
        for (unsigned i = 0; i < 1024 * 2; ++i) {
            ok = ok && isfinite(buffer[i]);
            peak = fmaxf(peak, fabsf(buffer[i]));
        }
    }
    ok = ok && peak > .0001f && peak < 1;
    printf("SunVox version=%06x peak=%.6f success=%d\n", version, peak, ok);
    if (opened)
        sv_close_slot(0);
    sv_deinit();
    sv_unload_dll();
    return ok ? 0 : 1;
}
