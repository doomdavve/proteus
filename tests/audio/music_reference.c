// Device-free original audio reference for the AM1 articulation regression.
#include "music/boat_music_voice.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define JAR_XM_IMPLEMENTATION
#include "jar_xm.h"

static void u16(FILE *f, unsigned x)
{
    unsigned char b[] = { (unsigned char)x, (unsigned char)(x >> 8) };
    fwrite(b, 1, 2, f);
}
static void u32(FILE *f, unsigned x)
{
    u16(f, x);
    u16(f, x >> 16);
}
static bool render(const char *source, const char *path, bool melody)
{
    jar_xm_context_t *context = NULL;
    if (jar_xm_create_context_from_file(&context, 48000, source))
        return false;
    if (melody)
        for (unsigned channel = 1; channel <= 8; ++channel)
            jar_xm_mute_channel(context, channel, channel != 5);
    FILE *file = fopen(path, "wb");
    if (!file) {
        jar_xm_free_context(context);
        return false;
    }
    enum { FRAMES = 48000 * 12, BYTES = FRAMES * 8 };
    fwrite("RIFF", 1, 4, file);
    u32(file, BYTES + 36);
    fwrite("WAVEfmt ", 1, 8, file);
    u32(file, 16);
    u16(file, 3);
    u16(file, 2);
    u32(file, 48000);
    u32(file, 48000 * 8);
    u16(file, 8);
    u16(file, 32);
    fwrite("data", 1, 4, file);
    u32(file, BYTES);
    float buffer[512 * 2];
    for (unsigned pos = 0; pos < FRAMES;) {
        unsigned count = FRAMES - pos < 512 ? FRAMES - pos : 512;
        jar_xm_generate_samples(context, buffer, count);
        for (unsigned i = 0; i < count * 2; i++) {
            uint32_t bits;
            memcpy(&bits, &buffer[i], 4);
            u32(file, bits);
        }
        pos += count;
    }
    bool ok = !ferror(file);
    ok = fclose(file) == 0 && ok;
    jar_xm_free_context(context);
    return ok;
}
int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    char path[2048];
    for (unsigned i = 0; i < 3; i++) {
        static const char *names[] = { "keys", "hum", "bass" };
        unsigned char *bytes = NULL;
        size_t size = 0;
        if (!boat_music_reference_wave((BoatMusicWave)(BOAT_MUSIC_BOATING_KEYS + i), &bytes, &size))
            return 1;
        snprintf(path, sizeof(path), "%s/%s.wav", argv[2], names[i]);
        FILE *f = fopen(path, "wb");
        if (!f) {
            free(bytes);
            return 1;
        }
        bool ok = fwrite(bytes, 1, size, f) == size;
        ok = fclose(f) == 0 && ok;
        free(bytes);
        if (!ok)
            return 1;
    }
    snprintf(path, sizeof(path), "%s/original-melody.wav", argv[2]);
    if (!render(argv[1], path, true))
        return 1;
    snprintf(path, sizeof(path), "%s/original-mix.wav", argv[2]);
    return render(argv[1], path, false) ? 0 : 1;
}
