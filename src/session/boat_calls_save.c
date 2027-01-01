#include "session/boat_calls_save.h"

#include "platform/boat_file.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned char bytes[BOAT_CALLS_BYTES];

static float get_float(const unsigned char *in)
{
    uint32_t bits = 0;
    for (unsigned i = 0; i < 4; ++i)
        bits |= (uint32_t)in[i] << (8 * i);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint64_t get_u64(const unsigned char *in)
{
    uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i)
        value |= (uint64_t)in[i] << (8 * i);
    return value;
}

static bool load(BoatCalls *calls, const char *path)
{
    size_t size = 0;
    return boat_file_read(path, bytes, sizeof(bytes), &size)
        && boat_calls_decode(calls, bytes, size);
}

bool boat_calls_open(BoatCallsSave *save, BoatCalls *calls, const BoatPluginRevision *revision,
    const BoatGeneratedWorld *world, const char *path, bool story, BoatPluginDiagnostic *diagnostic)
{
    *save = (BoatCallsSave) { 0 };
    if (!boat_calls_start(calls, revision, world, diagnostic))
        return false;
    snprintf(save->path, sizeof(save->path), "%s", path ? path : "");
    if (save->path[0] && !load(calls, save->path)) {
        char backup[1200];
        snprintf(backup, sizeof(backup), "%s.bak", save->path);
        if (boat_file_exists(save->path) && boat_file_set_aside(save->path, ".rejected"))
            fprintf(stderr, "Favours %s could not be read; set aside.\n", save->path);
        if (load(calls, backup))
            ++calls->changes; // Not in the file yet.
    }
    calls->rescue = story;
    boat_calls_begin(calls);
    return true;
}

void boat_calls_keep(BoatCallsSave *save, const BoatCalls *calls)
{
    if (!save->path[0] || calls->changes == save->kept)
        return;
    save->kept = calls->changes; // A failed write waits for the next change.
    const size_t size = boat_calls_encode(calls, bytes, sizeof(bytes));
    const bool ok = size && boat_file_write_save(save->path, bytes, size);
    if (!ok && !save->failed)
        fprintf(stderr, "Could not write favours %s\n", save->path);
    save->failed = !ok;
}

static bool parse_saved_anchor(const char *path, bool *has_anchor, BoatVec2 *anchor, float *heading,
    bool *world_tick_set, uint64_t *world_tick)
{
    size_t size = 0;
    if (!boat_file_read(path, bytes, sizeof(bytes), &size) || size < 4)
        return false;
    const bool fav3 = !memcmp(bytes, "FAV3", 4);
    const bool fav2 = !memcmp(bytes, "FAV2", 4);
    const bool fav1 = !memcmp(bytes, "FAV1", 4);
    const size_t header = fav3 ? 25 : fav2 ? 16 : 4;
    if ((!fav1 && !fav2 && !fav3) || size <= header || (fav3 && (bytes[4] & ~3u)))
        return false;
    *has_anchor = false;
    if (world_tick_set)
        *world_tick_set = false;
    if (fav2 || (fav3 && (bytes[4] & 1u))) {
        const size_t off = fav3 ? 5 : 4;
        const BoatVec2 p = { get_float(bytes + off), get_float(bytes + off + 4) };
        const float h = get_float(bytes + off + 8);
        if (isfinite(p.x) && isfinite(p.y) && fabsf(h) <= 1e6f) {
            *has_anchor = true;
            if (anchor)
                *anchor = p;
            if (heading)
                *heading = h;
        }
    }
    if (fav3 && (bytes[4] & 2u)) {
        const uint64_t wt = get_u64(bytes + 17);
        const uint64_t most = UINT64_C(1) << 50;
        if (wt <= most) {
            if (world_tick_set)
                *world_tick_set = true;
            if (world_tick)
                *world_tick = wt;
        }
    }
    return true;
}

bool boat_calls_saved_anchor(
    const char *path, BoatVec2 *anchor, float *heading, bool *world_tick_set, uint64_t *world_tick)
{
    if (world_tick_set)
        *world_tick_set = false;
    if (!path || !path[0])
        return false;
    bool has_anchor = false;
    if (parse_saved_anchor(path, &has_anchor, anchor, heading, world_tick_set, world_tick))
        return has_anchor;
    char backup[1200];
    snprintf(backup, sizeof(backup), "%s.bak", path);
    return parse_saved_anchor(backup, &has_anchor, anchor, heading, world_tick_set, world_tick)
        && has_anchor;
}
