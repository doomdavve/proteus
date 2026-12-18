// One local terrain request on stdin. See tools/native_terrain.py.
#include "worldgen/terrain_surface.h"

#include <math.h>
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

static bool doubles(double *values, size_t count)
{
    if (fread(values, sizeof(double), count, stdin) != count)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i]))
            return false;
    return true;
}

static bool read_atlas(TerrainAtlas *a)
{
    int32_t h[8]; // seed, origin, counts, optional v1 peak X/Z and radius
    double controls[13]; // grain, wave, exposure, village shelf, summit and relief
    if (fread(h, sizeof(*h), 8, stdin) != 8 || h[3] < 0 || h[3] > ATLAS_SITES || h[4] < 0
        || h[4] > ATLAS_STAMPS || !doubles(controls, 13) || controls[4] < 0 || controls[4] > 655.35)
        return false;
    a->seed = h[0];
    a->ox = h[1];
    a->oy = h[2];
    a->site_count = h[3];
    a->stamp_count = h[4];
    a->mountain = (TerrainMountain) { h[5], h[6], h[7], (float)controls[4] };
    a->grain_deg = controls[0];
    a->wave_m = controls[1];
    a->exposure_deg = controls[2];
    a->village_shelf = controls[3];
    a->relief = (AtlasRelief) { controls[5], controls[6], controls[7], controls[8], controls[9],
        controls[10], controls[11], controls[12] };
    for (int n = 0; n < a->site_count; ++n) {
        int32_t site[3];
        if (fread(site, sizeof(*site), 3, stdin) != 3)
            return false;
        a->sites[n] = (AtlasSite) { site[0], site[1], site[2] };
    }
    for (int n = 0; n < a->stamp_count; ++n) {
        int32_t info[2];
        double params[5];
        if (fread(info, sizeof(*info), 2, stdin) != 2 || info[1] < 1 || info[1] > ATLAS_POINTS
            || !doubles(params, 5))
            return false;
        AtlasStamp *s = &a->stamps[n];
        *s = (AtlasStamp) { info[0], info[1], params[0], params[1], params[2], params[3], params[4],
            { { 0, 0 } } };
        for (int i = 0; i < s->count; ++i) {
            double p[2];
            if (!doubles(p, 2))
                return false;
            s->points[i] = (AtlasPoint) { p[0], p[1] };
        }
    }
    return fread(a->elev, sizeof(a->elev), 1, stdin) == 1;
}

// MSH1 has the same atlas input as ATL1, followed by surface controls.
// Keep the field-only request small for preview exports.
static bool read_surface(const TerrainAtlas *a, SurfaceRecipe *r, SurfaceBand **palette)
{
    int32_t counts[2];
    double rough[2];
    if (fread(counts, sizeof(*counts), 2, stdin) != 2 || counts[0] < 0 || counts[0] > SURFACE_SHORE
        || counts[1] < 0 || counts[1] > SURFACE_LIMIT || !doubles(rough, 2) || rough[0] < 0
        || rough[0] > 12 || rough[1] < 0 || rough[1] > 3
        || fread(r->clearance, sizeof(r->clearance), 1, stdin) != 1
        || fread(r->cliff, 4, a->stamp_count, stdin) != (size_t)a->stamp_count)
        return false;
    r->lift = rough[0];
    r->jitter = rough[1];
    r->shore_count = counts[0];
    r->palette_count = counts[1];
    *palette = calloc(r->palette_count, sizeof(**palette));
    if (r->palette_count && !*palette)
        return false;
    r->palette = *palette;
    for (int i = 0; i < r->shore_count + r->palette_count; ++i) {
        SurfaceBand *b = i < r->shore_count ? &r->shore[i] : *palette + (i - r->shore_count);
        double values[3];
        if (!doubles(values, 3) || values[1] < 0 || values[1] > 48 || values[2] < 0
            || values[2] > 64 || fread(b->rgb, 1, 3, stdin) != 3)
            return false;
        b->below = values[0];
        b->within = values[1];
        b->tone = values[2];
    }
    return true;
}

static bool write_surface(const TerrainSurface *mesh)
{
    _Static_assert(sizeof(SurfaceFace) == 9 * sizeof(double), "surface bake layout");
    uint32_t counts[] = { mesh->water_count, mesh->land_count, mesh->filled };
    return fwrite(counts, sizeof(counts), 1, stdout) == 1
        && fwrite(mesh->water, sizeof(SurfaceFace), mesh->water_count, stdout) == mesh->water_count
        && fwrite(mesh->land, sizeof(SurfaceFace), mesh->land_count, stdout) == mesh->land_count
        && fwrite(mesh->rgb, 3, mesh->land_count, stdout) == mesh->land_count;
}

// Local, native-endian, unpadded ATL1 fields and optional MSH1 geometry.
static bool bake_atlas(bool mesh)
{
    _Static_assert(sizeof(double) == 8, "atlas bake needs 64-bit doubles");
    static TerrainAtlas atlas;
    static AtlasFields fields;
    static AtlasScratch scratch;
    static TerrainSurface surface;
    static SurfaceRecipe recipe;
    SurfaceBand *palette = NULL;
    bool ok = read_atlas(&atlas) && (!mesh || read_surface(&atlas, &recipe, &palette))
        && fgetc(stdin) == EOF && !ferror(stdin) && terrain_atlas_fields(&atlas, &fields, &scratch)
        && (!mesh || terrain_surface(&atlas, &fields, &recipe, &surface));
    free(palette);
    return ok && fwrite(fields.heights, sizeof(fields.heights), 1, stdout) == 1
        && fwrite(fields.rough_keep, sizeof(fields.rough_keep), 1, stdout) == 1
        && fwrite(fields.eligible, sizeof(fields.eligible), 1, stdout) == 1
        && fwrite(fields.ground, sizeof(fields.ground), 1, stdout) == 1
        && (!atlas.mountain.radius
            || (fwrite(fields.patch, sizeof(fields.patch), 1, stdout) == 1
                && fwrite(fields.raised, sizeof(fields.raised), 1, stdout) == 1))
        && (!mesh || write_surface(&surface)) && fflush(stdout) == 0;
}

static bool bake(void)
{
    char magic[4];
    if (fread(magic, 1, 4, stdin) != 4)
        return false;
    if (!memcmp(magic, "ATL1", 4))
        return bake_atlas(false);
    if (!memcmp(magic, "MSH1", 4))
        return bake_atlas(true);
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
