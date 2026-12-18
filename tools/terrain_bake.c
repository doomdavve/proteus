// One local terrain request on stdin. See tools/native_terrain.py.
#include "worldgen/terrain_mesh.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { SIDE = 53, COUNT = SIDE * SIDE };
_Static_assert(sizeof(float) == 4, "terrain bake needs 32-bit floats");

static bool heights(void)
{
    uint32_t header[4]; // version, seed, width, height
    int32_t metres[7]; // grid origin, steps, mountain centre and radius
    float summit, baseline[COUNT], output[COUNT];
    uint8_t mask[COUNT];
    if (fread(header, sizeof(*header), 4, stdin) != 4 || header[2] != SIDE || header[3] != SIDE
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

static bool colors(void)
{
    uint32_t count;
    // Two inland triangles per lattice cell, including the border.
    uint8_t rgb[2 * (SIDE - 1) * (SIDE - 1)][3];
    if (fread(&count, sizeof(count), 1, stdin) != 1 || !count || count > sizeof(rgb) / sizeof(*rgb))
        return false;
    for (uint32_t i = 0; i < count; ++i) {
        float xyz[9];
        if (fread(xyz, sizeof(float), 9, stdin) != 9 || !terrain_mountain_color(1, xyz, rgb[i]))
            return false;
    }
    return fgetc(stdin) == EOF && !ferror(stdin)
        && fwrite(rgb, sizeof(*rgb), count, stdout) == count && fflush(stdout) == 0;
}

// RNG2 carries the uncompressed scenery.bin payload followed by the centimetre grid.
// Use the same rounded geometry and replay code as a preview on a loaded control pack.
static bool bake_range(void)
{
    enum { LIMIT = 700000, GROUND = (TERRAIN_RANGE_SIDE + 1) / 2 };
    _Static_assert(sizeof(BoatVec3) == 12 && sizeof(unsigned short) == 2, "range bake layout");
    uint32_t header[5]; // seed, vertices, triangles, leading water, first structure
    const uint16_t one = 1;
    if (*(const unsigned char *)&one != 1 || fread(header, sizeof(*header), 5, stdin) != 5
        || !header[1] || !header[2] || header[1] > LIMIT || header[2] > LIMIT)
        return false;

    char digest[64];
    if (fread(digest, 1, sizeof(digest), stdin) != sizeof(digest)
        || memcmp(digest, terrain_range_digest, sizeof(digest))) {
        fputs("terrain_bake: range mismatch, rebuild with lofoten.json\n", stderr);
        return false;
    }

    size_t nv = header[1], nt = header[2];
    BoatVec3 *vertices = malloc(nv * sizeof(*vertices));
    Triangle3D *triangles = malloc(nt * sizeof(*triangles));
    static unsigned short ground[GROUND * GROUND];
    static TerrainRange range;
    static TerrainRangeScratch scratch;
    range.seed = (TerrainSeed) { TERRAIN_RANGE_VERSION, header[0] };
    TerrainMesh mesh = { vertices, nv, triangles, nt, header[3], header[4], ground, GROUND, GROUND,
        TERRAIN_RANGE_X0, TERRAIN_RANGE_Z0, 32 };
    bool ok = vertices && triangles
        && fread(range.writable, 1, TERRAIN_RANGE_COUNT, stdin) == TERRAIN_RANGE_COUNT
        && fread(vertices, sizeof(*vertices), nv, stdin) == nv
        && fread(triangles, sizeof(*triangles), nt, stdin) == nt
        && fread(ground, sizeof(ground), 1, stdin) == 1 && fgetc(stdin) == EOF && !ferror(stdin)
        && terrain_mesh_apply_range(&mesh, &range, &scratch) && scratch.face_count
        && fwrite(vertices, sizeof(*vertices), nv, stdout) == nv
        && fwrite(triangles, sizeof(*triangles), nt, stdout) == nt
        && fwrite(ground, sizeof(ground), 1, stdout) == 1 && fflush(stdout) == 0;
    free(triangles);
    free(vertices);
    return ok;
}

static bool bake(void)
{
    char magic[4];
    if (fread(magic, 1, 4, stdin) != 4)
        return false;
    if (!memcmp(magic, "RNG2", 4))
        return bake_range();
    if (!memcmp(magic, "RGB1", 4))
        return colors();
    return !memcmp(magic, "TRN1", 4) && heights();
}

int main(void)
{
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0)
        return EXIT_FAILURE;
#endif
    if (!bake()) {
        fputs("terrain_bake: invalid terrain input or stream error\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
