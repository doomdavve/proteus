#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "scenery/boat_terrain.h"

#include "scenery/boat_sha256.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

// tools/native_terrain.py, little endian. The dimensions and grid are fixed by v1.
enum {
    IDENTITY = 28,
    HEADER = IDENTITY + 64,
    PAYLOAD = HEADER + TERRAIN_PATCH_COUNT,
    FILE_SIZE = PAYLOAD + 32
};

static uint32_t u32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool read_sidecar(const char *path, unsigned char bytes[FILE_SIZE])
{
#ifdef _WIN32
    struct _stat64 info;
    if (_stat64(path, &info) != 0 || (info.st_mode & _S_IFMT) != _S_IFREG)
        return false;
#else
    struct stat info;
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode))
        return false;
#endif
    if (info.st_size != FILE_SIZE)
        return false;
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    bool ok = fread(bytes, 1, FILE_SIZE, file) == FILE_SIZE && fgetc(file) == EOF && !ferror(file);
    return fclose(file) == 0 && ok;
}

static bool aligned(int32_t coordinate)
{
    return coordinate >= -20000 && coordinate <= 20000 && coordinate % 16 == 0;
}

bool boat_terrain_load(TerrainPatch *out, const char *path, const BoatGeneratedIdentity *identity)
{
    unsigned char bytes[FILE_SIZE];
    if (!out || !path || !identity || !identity->seed_set || identity->seed != 22
        || !identity->content_sha256[0] || !read_sidecar(path, bytes))
        return false;

    BoatSha256 sha;
    unsigned char digest[32];
    boat_sha256_init(&sha);
    boat_sha256_add(&sha, bytes, PAYLOAD);
    boat_sha256_finish(&sha, digest);
    TerrainSeed seed = { u32(bytes + 4), u32(bytes + 8) };
    if (memcmp(bytes + PAYLOAD, digest, sizeof(digest)) || memcmp(bytes, "TRP1", 4)
        || seed.version != TERRAIN_VERSION || seed.seed != identity->seed
        || memcmp(bytes + IDENTITY, identity->content_sha256, 64))
        return false;

    TerrainMountain peak = { .x = (int32_t)u32(bytes + 12),
        .z = (int32_t)u32(bytes + 16),
        .radius = (int32_t)u32(bytes + 20) };
    uint32_t height = u32(bytes + 24);
    memcpy(&peak.height, &height, sizeof(height));
    const unsigned char *mask = bytes + HEADER;
    if (!aligned(peak.x) || !aligned(peak.z) || peak.radius != 400
        || !(peak.height >= 1 && peak.height <= 655.35f) || !mask[TERRAIN_PATCH_COUNT / 2])
        return false;
    for (int i = 0; i < TERRAIN_PATCH_COUNT; ++i)
        if (mask[i] > 1)
            return false;

    out->seed = seed;
    out->mountain = peak;
    memcpy(out->writable, mask, TERRAIN_PATCH_COUNT);
    return true;
}
