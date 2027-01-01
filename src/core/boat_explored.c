#include "core/boat_explored.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

enum { HEADER = 28, MAGIC = 0x31504843 }; // "CHP1", little-endian.

static bool init(BoatExplored *explored, BoatRect extent, int most, float cell, float sight)
{
    *explored = (BoatExplored) { 0 };
    const float side = fmaxf(extent.width, extent.height);
    if (!(extent.width > 0) || !(extent.height > 0) || !isfinite(side) || !isfinite(extent.x)
        || !isfinite(extent.y))
        return false;
    explored->x = extent.x;
    explored->z = extent.y;
    explored->cell = fmaxf(cell, side / (float)most);
    explored->sight = sight;
    explored->columns = (int)fminf(ceilf(extent.width / explored->cell), (float)most);
    explored->rows = (int)fminf(ceilf(extent.height / explored->cell), (float)most);
    return true;
}

bool boat_explored_init(BoatExplored *explored, BoatRect extent)
{
    return init(explored, extent, BOAT_EXPLORED_COARSE, 0, BOAT_EXPLORED_SIGHT);
}

bool boat_explored_init_sailed(BoatExplored *explored, BoatRect extent)
{
    return init(explored, extent, BOAT_EXPLORED_SIDE, BOAT_SAILED_CELL, BOAT_SAILED_REACH);
}

static bool bit(const unsigned char *bits, int n) { return bits[n / 8] >> (n % 8) & 1; }

static bool see(BoatExplored *explored, int column, int row)
{
    const int n = row * explored->columns + column;
    if (bit(explored->seen, n))
        return false;
    explored->seen[n / 8] |= (unsigned char)(1u << (n % 8));
    ++explored->count;
    return true;
}

static BoatVec2 centre(const BoatExplored *e, int column, int row)
{
    return (
        BoatVec2) { e->x + ((float)column + .5f) * e->cell, e->z + ((float)row + .5f) * e->cell };
}

bool boat_explored_look(BoatExplored *e, BoatVec2 position)
{
    if (!e->columns || !isfinite(position.x) || !isfinite(position.y))
        return false;
    if (e->looked && hypotf(position.x - e->last.x, position.y - e->last.y) < e->cell / 2)
        return false;
    e->looked = true;
    e->last = position;
    bool found = false;
    // Clamped before the conversion, which a boat far off the chart would overflow.
    const float reach = e->sight / e->cell;
    const float at_x = (position.x - e->x) / e->cell, at_z = (position.y - e->z) / e->cell;
    const int left = (int)fminf(fmaxf(at_x - reach, 0), (float)e->columns);
    const int right = (int)fminf(fmaxf(at_x + reach + 1, 0), (float)e->columns);
    const int top = (int)fminf(fmaxf(at_z - reach, 0), (float)e->rows);
    const int bottom = (int)fminf(fmaxf(at_z + reach + 1, 0), (float)e->rows);
    for (int row = top; row < bottom; ++row)
        for (int column = left; column < right; ++column) {
            const BoatVec2 p = centre(e, column, row);
            if (hypotf(p.x - position.x, p.y - position.y) <= e->sight)
                found |= see(e, column, row);
        }
    return found;
}

bool boat_explored_seen(const BoatExplored *e, BoatVec2 position)
{
    if (!e->columns)
        return false;
    const float column = floorf((position.x - e->x) / e->cell);
    const float row = floorf((position.y - e->z) / e->cell);
    return column >= 0 && row >= 0 && column < (float)e->columns && row < (float)e->rows
        && bit(e->seen, (int)row * e->columns + (int)column);
}

static void put(unsigned char *bytes, uint32_t value)
{
    for (int i = 0; i < 4; ++i)
        bytes[i] = (unsigned char)(value >> (8 * i));
}

static uint32_t get(const unsigned char *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16
        | (uint32_t)bytes[3] << 24;
}

static void put_float(unsigned char *bytes, float value)
{
    uint32_t raw;
    memcpy(&raw, &value, sizeof(raw));
    put(bytes, raw);
}

static float get_float(const unsigned char *bytes)
{
    const uint32_t raw = get(bytes);
    float value;
    memcpy(&value, &raw, sizeof(value));
    return value;
}

static uint32_t sum(const unsigned char *bytes, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

// Magic, sum of the rest, columns, rows, x, z, cell, then a bit per cell.
size_t boat_explored_encode(const BoatExplored *e, unsigned char *bytes, size_t capacity)
{
    const size_t bits = ((size_t)e->columns * (size_t)e->rows + 7) / 8, size = HEADER + bits;
    if (!e->columns || capacity < size)
        return 0;
    put(bytes, MAGIC);
    put(bytes + 8, (uint32_t)e->columns);
    put(bytes + 12, (uint32_t)e->rows);
    put_float(bytes + 16, e->x);
    put_float(bytes + 20, e->z);
    put_float(bytes + 24, e->cell);
    memcpy(bytes + HEADER, e->seen, bits);
    put(bytes + 4, sum(bytes + 8, size - 8));
    return size;
}

bool boat_explored_decode(BoatExplored *e, const unsigned char *bytes, size_t size)
{
    if (size < HEADER || size > BOAT_EXPLORED_BYTES || get(bytes) != MAGIC
        || get(bytes + 4) != sum(bytes + 8, size - 8))
        return false;
    const uint32_t columns = get(bytes + 8), rows = get(bytes + 12);
    const float x = get_float(bytes + 16), z = get_float(bytes + 20), cell = get_float(bytes + 24);
    if (!columns || !rows || columns > BOAT_EXPLORED_SIDE || rows > BOAT_EXPLORED_SIDE
        || size != HEADER + ((size_t)columns * rows + 7) / 8 || !isfinite(x) || !isfinite(z)
        || !isfinite(cell) || !(cell > 0))
        return false;
    for (int row = 0; row < e->rows; ++row)
        for (int column = 0; column < e->columns; ++column) {
            const BoatVec2 p = centre(e, column, row);
            const float c = floorf((p.x - x) / cell), r = floorf((p.y - z) / cell);
            if (c >= 0 && r >= 0 && c < (float)columns && r < (float)rows
                && bit(bytes + HEADER, (int)r * (int)columns + (int)c))
                (void)see(e, column, row);
        }
    return true;
}
