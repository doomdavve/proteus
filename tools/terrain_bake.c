// One local, native-endian mountain request on stdin. See tools/native_terrain.py.
#include "worldgen/terrain_field.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { SIDE = 53, COUNT = SIDE * SIDE };
_Static_assert(sizeof(float) == 4, "terrain bake needs 32-bit floats");

static bool bake(void)
{
    char magic[4];
    uint32_t header[4]; // version, seed, width, height
    int32_t metres[7]; // grid origin, steps, mountain centre and radius
    float summit, baseline[COUNT], output[COUNT];
    uint8_t mask[COUNT];
    if (fread(magic, 1, 4, stdin) != 4 || memcmp(magic, "TRN1", 4)
        || fread(header, sizeof(*header), 4, stdin) != 4 || header[2] != SIDE || header[3] != SIDE
        || fread(metres, sizeof(*metres), 7, stdin) != 7
        || fread(&summit, sizeof(summit), 1, stdin) != 1
        || fread(baseline, sizeof(float), COUNT, stdin) != COUNT
        || fread(mask, 1, COUNT, stdin) != COUNT || fgetc(stdin) != EOF || ferror(stdin))
        return false;
    for (size_t i = 0; i < COUNT; ++i)
        if (mask[i] > 1)
            return false;

    TerrainField field = { SIDE, SIDE, metres[0], metres[1], metres[2], metres[3], baseline, COUNT,
        mask, COUNT, output, COUNT };
    TerrainSeed seed = { header[0], header[1] };
    TerrainMountain peak = { metres[4], metres[5], metres[6], summit };
    return terrain_mountain(&field, seed, peak)
        && fwrite(output, sizeof(float), COUNT, stdout) == COUNT && fflush(stdout) == 0;
}

int main(void)
{
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0)
        return EXIT_FAILURE;
#endif
    if (!bake()) {
        fputs("terrain_bake: invalid mountain input or stream error\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
