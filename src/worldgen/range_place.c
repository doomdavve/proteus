#include "worldgen/range_place.h"

#include "worldgen/terrain_atlas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    SIDE = TERRAIN_RANGE_SIDE,
    COUNT = TERRAIN_RANGE_COUNT,
    CELL = TERRAIN_RANGE_STEP,
    INNER = TERRAIN_KNOTS - 2, // Knots above the sea.
    UNIT = 3, // Of the distances below, in one cell.
    TAGS = 1 << 16 // Keeps the draws apart from atlas_hash's use on the lattice.
};

typedef struct {
    int i, j;
} Spot;

typedef struct {
    int32_t room[COUNT]; // Distance to the nearest protected sample or map edge, 1/UNIT cells.
    uint8_t taken[COUNT]; // Near an earlier ridge.
    uint32_t seed;
    int least_room;
    int draws;
} Work;

// 0..1, a new one each time.
static double draw(Work *w)
{
    return (atlas_hash(w->seed, TAGS + w->draws++, 77) & 0xffff) / 65535.0;
}

static int32_t lower(int32_t a, int32_t b) { return a < b ? a : b; }

// Two passes with weights 3 and 4: whole numbers, within about 8 % of the true distance.
static void measure(const uint8_t *writable, int32_t *room)
{
    for (int pass = 0; pass < 2; ++pass) {
        int step = pass ? -1 : 1;
        for (int n = 0; n < COUNT; ++n) {
            int k = pass ? COUNT - 1 - n : n;
            int i = k % SIDE, j = k / SIDE;
            if (!writable[k] || !i || !j || i == SIDE - 1 || j == SIDE - 1) {
                room[k] = 0;
                continue;
            }
            int32_t d = lower(room[k - step] + 3, room[k - step * SIDE] + 3);
            d = lower(d, lower(room[k - step * (SIDE + 1)], room[k - step * (SIDE - 1)]) + 4);
            room[k] = pass ? lower(room[k], d) : d;
        }
    }
}

static int at(Spot s) { return s.j * SIDE + s.i; }

static bool on_map(Spot s) { return s.i >= 0 && s.j >= 0 && s.i < SIDE && s.j < SIDE; }

static Spot offset(Spot s, bool along_z, int along, int across)
{
    return along_z ? (Spot) { s.i + across, s.j + along } : (Spot) { s.i + along, s.j + across };
}

// The crest keeps to land that is not taken all the way between its knots.
static bool clear(const Work *w, Spot a, Spot b)
{
    int n = abs(b.i - a.i) > abs(b.j - a.j) ? abs(b.i - a.i) : abs(b.j - a.j);
    for (int s = 1; s <= n; ++s) {
        Spot p = { a.i + (b.i - a.i) * s / n, a.j + (b.j - a.j) * s / n };
        if (w->room[at(p)] < 2 * UNIT || w->taken[at(p)])
            return false;
    }
    return true;
}

// Walk from FROM along one axis, turning towards the broadest land ahead.
static int walk(Work *w, Spot from, bool along_z, int way, int most, Spot *out)
{
    int count = 0;
    while (count < most) {
        int step = 7 + (int)(draw(w) * 6), reach = step * 3 / 4;
        double best = 0;
        Spot next = { 0, 0 };
        for (int across = -reach; across <= reach; ++across) {
            Spot p = offset(from, along_z, way * step, across);
            if (!on_map(p) || w->room[at(p)] < w->least_room || !clear(w, from, p))
                continue;
            // A small swing breaks up straight spines on even land.
            double score = w->room[at(p)] * (0.85 + 0.3 * draw(w)) - 0.3 * abs(across);
            if (score > best) {
                best = score;
                next = p;
            }
        }
        if (best <= 0)
            break;
        out[count++] = from = next;
    }
    return count;
}

// Cells across the ridge until protected land or the edge.
static int flank(const Work *w, Spot s, bool along_z, int way)
{
    int n = 0;
    for (Spot p = s; on_map(p) && w->room[at(p)] > 0; p = offset(s, along_z, 0, way * n))
        ++n;
    return n;
}

static void take(Work *w, Spot a, Spot b, int radius)
{
    int n = abs(b.i - a.i) > abs(b.j - a.j) ? abs(b.i - a.i) : abs(b.j - a.j);
    for (int s = 0; s <= n; ++s) {
        int i = n ? a.i + (b.i - a.i) * s / n : a.i, j = n ? a.j + (b.j - a.j) * s / n : a.j;
        for (int dj = -radius; dj <= radius; ++dj)
            for (int di = -radius; di <= radius; ++di)
                if (di * di + dj * dj <= radius * radius && on_map((Spot) { i + di, j + dj }))
                    w->taken[(j + dj) * SIDE + i + di] = 1;
    }
}

static double clamp(double v, double low, double high) { return fmin(high, fmax(low, v)); }

static int32_t metres(double v) { return (int32_t)floor(v + 0.5); }

static double crest_room(const Work *w, Spot s) { return w->room[at(s)] * (double)CELL / UNIT; }

// The knots of LINE, in order along the axis, as one ridge.
static void raise_line(Work *w, const RangePlacement *place, const Spot *line, int count, int peak,
    bool along_z, int32_t x0, int32_t z0, bool highest, TerrainRidge *ridge)
{
    *ridge = (TerrainRidge) { .along_z = along_z };
    // Most are broken crests. Broad land sometimes carries a massif or a whaleback.
    double room = crest_room(w, line[peak]), kind = draw(w);
    bool massif = room > 200 && kind < 0.15, whaleback = room > 160 && kind > 0.85;
    double heights = 0, sides[2] = { 0, 0 };
    for (int n = 0; n < count; ++n) {
        double size = 0.85 + 0.25 * draw(w);
        if (massif || whaleback)
            size = 0.9 + 0.1 * draw(w);
        else if ((n - peak) % 2)
            size *= 0.6 + 0.2 * draw(w); // A pass between two peaks.
        double height = place->steep * crest_room(w, line[n]) * size * (whaleback ? 0.7 : 1);
        height = clamp(height, 1, place->top * (highest && n == peak ? 1 : 0.75 + 0.25 * draw(w)));
        ridge->line[n + 1] = (TerrainKnot) { along_z ? z0 + line[n].j * CELL
                                                     : x0 + line[n].i * CELL,
            along_z ? x0 + line[n].i * CELL : z0 + line[n].j * CELL, metres(fmax(1, height)) };
        heights += height;
        for (int side = 0; side < 2; ++side)
            sides[side] += flank(w, line[n], along_z, side ? 1 : -1) * (double)CELL;
    }
    // Each flank comes down about where its shore is, so the two sides differ as the land does.
    ridge->negative = metres(clamp(heights / sides[0] * (1 + 0.3 * draw(w)), 1.1, 3.2) * 20) / 20.0;
    ridge->positive = metres(clamp(heights / sides[1] * (1 + 0.3 * draw(w)), 1.1, 3.2) * 20) / 20.0;
    if (massif)
        ridge->top = clamp(16 * metres(room / 3 / 16), 16, 200);
    if (whaleback)
        ridge->round = clamp(16 * metres(room * 0.8 / 16), 64, 480);
    for (int end = 0; end < 2; ++end) {
        TerrainKnot k = ridge->line[end ? count : 1];
        int run = CELL * (int)ceil(clamp(k.height / 1.6, 48, 400) / CELL);
        k.along += end ? run : -run;
        k.height = 0;
        ridge->line[end ? count + 1 : 0] = k;
    }
}

static bool valid(const uint8_t *writable, int32_t x0, int32_t z0, const RangePlacement *p)
{
    if (!writable || !p || x0 % CELL || z0 % CELL || abs(x0) > 14000 || abs(z0) > 14000
        || p->top < 64 || p->top > 655 || p->least < 16 || p->least > p->top || p->ridges < 1
        || p->ridges > TERRAIN_RIDGES || !(p->steep >= 0.5 && p->steep <= 4))
        return false;
    for (int k = 0; k < COUNT; ++k)
        if (writable[k] > 1)
            return false;
    return true;
}

bool terrain_range_place(const uint8_t *writable, int32_t x0, int32_t z0, uint32_t seed,
    const RangePlacement *place, TerrainRangeShape *shape)
{
    if (!shape || !valid(writable, x0, z0, place))
        return false;
    Work *w = calloc(1, sizeof(*w));
    TerrainRangeShape *out = calloc(1, sizeof(*out));
    if (!w || !out) {
        free(w);
        free(out);
        return false;
    }
    w->seed = seed;
    w->least_room = (int)ceil(fmax(3, place->least / place->steep / CELL) * UNIT);
    measure(writable, w->room);

    while (out->ridge_count < place->ridges) {
        // The broadest land left, with a preference that differs from place to place.
        double best = 0;
        int top = -1;
        for (int k = 0; k < COUNT; ++k) {
            if (w->taken[k] || w->room[k] < w->least_room)
                continue;
            double score = w->room[k]
                * (0.9 + 0.2 * atlas_noise(seed, 61, k % SIDE / 24.0, k / SIDE / 24.0));
            if (score > best) {
                best = score;
                top = k;
            }
        }
        if (top < 0)
            break;
        Spot peak = { top % SIDE, top / SIDE };
        // Try both axes and keep the longer line.
        Spot line[INNER], other[INNER];
        int count = 0, before = 0;
        bool along_z = false;
        for (int axis = 0; axis < 2; ++axis) {
            Spot back[INNER / 2];
            int n = walk(w, peak, axis, -1, INNER / 2, back);
            for (int i = 0; i < n; ++i)
                other[i] = back[n - 1 - i];
            other[n] = peak;
            int total = n + 1 + walk(w, peak, axis, 1, INNER - 1 - n, other + n + 1);
            if (total > count) {
                memcpy(line, other, sizeof(line));
                count = total;
                before = n;
                along_z = axis;
            }
        }
        TerrainRidge *ridge = &out->ridges[out->ridge_count++];
        raise_line(w, place, line, count, before, along_z, x0, z0, out->ridge_count == 1, ridge);
        if (out->ridge_count == 1) {
            int32_t height = metres(clamp(place->steep * crest_room(w, peak), 1, place->top));
            out->summit = (TerrainMountain) { x0 + peak.i * CELL, z0 + peak.j * CELL,
                metres(clamp(height / 1.45, 32, 3000)), (float)height };
        }
        // Leave room between ridges, less on broad land, so that spurs and valleys form.
        for (int n = 0; n < count; ++n) {
            int radius = (int)clamp(w->room[at(line[n])] * 0.7 / UNIT, 5, 22);
            take(w, line[n], line[n + 1 < count ? n + 1 : n], radius);
        }
    }
    bool ok = out->ridge_count > 0;
    if (ok)
        *shape = *out;
    free(out);
    free(w);
    return ok;
}
