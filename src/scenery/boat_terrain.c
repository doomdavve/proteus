#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "scenery/boat_terrain.h"

#include "scenery/boat_sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

// tools/native_terrain.py, little endian. The dimensions and grid are fixed per version.
enum {
    IDENTITY = 28,
    HEADER = IDENTITY + 64,
    FILE_SIZE = HEADER + TERRAIN_PATCH_COUNT + 32,
    RANGE_FILE_SIZE = HEADER + TERRAIN_RANGE_COUNT + 32
};

static uint32_t u32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool read_sidecar(
    const char *path, const BoatGeneratedIdentity *identity, unsigned char *bytes, size_t size)
{
    // A re-sealed v1 sidecar must not be able to target the already baked range.
    static const char original[]
        = "5e62d47f5aca236af7de3c9e2699a1260597d48d508dbc1353aa2d41c2d89a59";
    if (!path || !identity || !identity->seed_set || identity->seed != 22
        || memcmp(identity->content_sha256, original, 64))
        return false;
#ifdef _WIN32
    struct _stat64 info;
    if (_stat64(path, &info) != 0 || (info.st_mode & _S_IFMT) != _S_IFREG)
        return false;
#else
    struct stat info;
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode))
        return false;
#endif
    if (info.st_size != (int64_t)size)
        return false;
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    bool ok = fread(bytes, 1, size, file) == size && fgetc(file) == EOF && !ferror(file);
    if (fclose(file) != 0 || !ok)
        return false;

    BoatSha256 sha;
    unsigned char digest[32];
    size_t payload = size - sizeof(digest);
    boat_sha256_init(&sha);
    boat_sha256_add(&sha, bytes, payload);
    boat_sha256_finish(&sha, digest);
    return !memcmp(bytes + payload, digest, sizeof(digest)) && u32(bytes + 8) == identity->seed
        && !memcmp(bytes + IDENTITY, identity->content_sha256, 64);
}

static bool aligned(int32_t coordinate)
{
    return coordinate >= -20000 && coordinate <= 20000 && coordinate % 16 == 0;
}

bool boat_terrain_load(TerrainPatch *out, const char *path, const BoatGeneratedIdentity *identity)
{
    unsigned char bytes[FILE_SIZE];
    if (!out || !read_sidecar(path, identity, bytes, sizeof(bytes)) || memcmp(bytes, "TRP1", 4)
        || u32(bytes + 4) != TERRAIN_VERSION)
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

    out->seed = (TerrainSeed) { TERRAIN_VERSION, identity->seed };
    out->mountain = peak;
    memcpy(out->writable, mask, TERRAIN_PATCH_COUNT);
    return true;
}

bool boat_terrain_range_load(
    TerrainRange *out, const char *path, const BoatGeneratedIdentity *identity)
{
    // TRP2 describes one fixed crop. Pin its complete payload so even a re-sealed
    // sidecar cannot turn a protected shoreline or shelf into writable terrain.
    static const unsigned char expected[32] = { 0x67, 0xf4, 0x83, 0x77, 0xa1, 0x37, 0x66, 0x2f,
        0x72, 0xfe, 0x60, 0xfd, 0x45, 0x35, 0x3a, 0xfb, 0x08, 0x80, 0x68, 0x3d, 0x2d, 0xaa, 0x7a,
        0xa3, 0xa1, 0xc4, 0xf8, 0x3b, 0x0c, 0x83, 0xe4, 0xb7 };
    if (!out)
        return false;
    unsigned char *bytes = malloc(RANGE_FILE_SIZE);
    bool ok = bytes && read_sidecar(path, identity, bytes, RANGE_FILE_SIZE)
        && !memcmp(bytes, "TRP2", 4) && u32(bytes + 4) == TERRAIN_RANGE_VERSION
        && (int32_t)u32(bytes + 12) == TERRAIN_RANGE_X0
        && (int32_t)u32(bytes + 16) == TERRAIN_RANGE_Z0 && u32(bytes + 20) == TERRAIN_RANGE_STEP
        && u32(bytes + 24) == TERRAIN_RANGE_SIDE
        && !memcmp(bytes + HEADER + TERRAIN_RANGE_COUNT, expected, sizeof(expected));
    if (ok) {
        out->seed = (TerrainSeed) { TERRAIN_RANGE_VERSION, identity->seed };
        out->shape = &terrain_range_lofoten;
        memcpy(out->writable, bytes + HEADER, TERRAIN_RANGE_COUNT);
    }
    free(bytes);
    return ok;
}
