#include "scenery/boat_inflate.h"

#include <stdint.h>
#include <string.h>

enum { MAX_BITS = 15, FAST_BITS = 10, LITERALS = 288, DISTANCES = 32, INVALID = -1 };
enum { BLOCK_UNITS = 1500 }; // The two or three tables of one fixed or dynamic block.

typedef struct {
    const unsigned char *in, *end;
    uint64_t hold; // BITS unread bits, the next one lowest; zero above them.
    unsigned bits;
} Input;

typedef struct {
    uint16_t fast[1 << FAST_BITS]; // Symbol << 4 | length by the next bits; 0: longer or invalid.
    uint16_t count[MAX_BITS + 1]; // Codes of each length.
    uint16_t symbol[LITERALS]; // By length, then value.
} Huffman;

static void refill(Input *s)
{
    while (s->bits <= 56 && s->in < s->end) {
        s->hold |= (uint64_t)*s->in++ << s->bits;
        s->bits += 8;
    }
}

// The next N (at most 16) bits, or INVALID when the input ends first.
static int take(Input *s, unsigned n)
{
    if (s->bits < n)
        refill(s);
    if (s->bits < n)
        return INVALID;
    int value = (int)(s->hold & ((1u << n) - 1));
    s->hold >>= n;
    s->bits -= n;
    return value;
}

// Build the code of N lengths. False when it is over-subscribed or incomplete; a single code of
// one bit is allowed with SINGLE, and no code at all decodes nothing.
static bool build(Huffman *h, const unsigned char *length, int n, bool single)
{
    memset(h, 0, sizeof(*h));
    for (int i = 0; i < n; ++i)
        ++h->count[length[i]];
    bool empty = h->count[0] == n;
    h->count[0] = 0;
    int left = 1, most = 0;
    for (int bits = 1; bits <= MAX_BITS; ++bits) {
        left = left * 2 - h->count[bits];
        if (left < 0)
            return false;
        if (h->count[bits])
            most = bits;
    }
    if (left > 0 && !empty && !(single && most == 1))
        return false;
    uint16_t first[MAX_BITS + 2] = { 0 }; // Index in SYMBOL of each length's first code.
    uint16_t code[MAX_BITS + 2] = { 0 };
    for (int bits = 1; bits <= MAX_BITS; ++bits) {
        first[bits + 1] = (uint16_t)(first[bits] + h->count[bits]);
        code[bits + 1] = (uint16_t)((code[bits] + h->count[bits]) << 1);
    }
    for (int i = 0; i < n; ++i) {
        int bits = length[i];
        if (!bits)
            continue;
        h->symbol[first[bits]++] = (uint16_t)i;
        unsigned value = code[bits]++, reversed = 0;
        if (bits > FAST_BITS)
            continue;
        for (int k = 0; k < bits; ++k)
            reversed |= (value >> k & 1) << (bits - 1 - k);
        for (; reversed < 1 << FAST_BITS; reversed += 1u << bits)
            h->fast[reversed] = (uint16_t)(i << 4 | bits);
    }
    return true;
}

static int decode(Input *s, const Huffman *h)
{
    if (s->bits < MAX_BITS)
        refill(s);
    unsigned entry = h->fast[s->hold & ((1u << FAST_BITS) - 1)];
    if (entry && (entry & 15) <= s->bits) {
        s->hold >>= entry & 15;
        s->bits -= entry & 15;
        return (int)(entry >> 4);
    }
    int code = 0, first = 0, index = 0;
    for (unsigned bits = 1; bits <= MAX_BITS && bits <= s->bits; ++bits) {
        code |= (int)(s->hold >> (bits - 1) & 1);
        int count = h->count[bits];
        if (code - count < first) {
            s->hold >>= bits;
            s->bits -= bits;
            return h->symbol[index + (code - first)];
        }
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return INVALID;
}

static bool dynamic(Input *s, Huffman *literal, Huffman *distance)
{
    static const unsigned char order[19]
        = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    int literals = take(s, 5), distances = take(s, 5), codes = take(s, 4);
    if (literals < 0 || distances < 0 || codes < 0)
        return false;
    literals += 257;
    distances += 1;
    if (literals > 286 || distances > 30)
        return false;
    unsigned char length[286 + 30] = { 0 }, meta[19] = { 0 };
    for (int i = 0; i < codes + 4; ++i) {
        int bits = take(s, 3);
        if (bits < 0)
            return false;
        meta[order[i]] = (unsigned char)bits;
    }
    if (!build(literal, meta, 19, false))
        return false;
    for (int n = 0; n < literals + distances;) {
        int symbol = decode(s, literal);
        if (symbol < 0)
            return false;
        if (symbol < 16) {
            length[n++] = (unsigned char)symbol;
            continue;
        }
        if (symbol == 16 && !n)
            return false;
        unsigned char value = symbol == 16 ? length[n - 1] : 0;
        int more = take(s, symbol == 16 ? 2 : symbol == 17 ? 3 : 7);
        int repeat = more + (symbol == 18 ? 11 : 3);
        if (more < 0 || repeat > literals + distances - n)
            return false;
        memset(length + n, value, (size_t)repeat);
        n += repeat;
    }
    return length[256] && build(literal, length, literals, true)
        && build(distance, length + literals, distances, true);
}

static bool compressed(Input *s, const Huffman *literal, const Huffman *distance,
    unsigned char *out, size_t size, size_t *written)
{
    static const uint16_t length_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27,
        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const unsigned char length_bits[29]
        = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const uint16_t distance_base[30]
        = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025,
              1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const unsigned char distance_bits[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    size_t n = *written;
    for (;;) {
        int symbol = decode(s, literal);
        if (symbol == 256)
            break;
        if (symbol < 256) {
            if (symbol < 0 || n == size)
                return false;
            out[n++] = (unsigned char)symbol;
            continue;
        }
        if ((symbol -= 257) >= 29)
            return false;
        int extra = take(s, length_bits[symbol]);
        int way = decode(s, distance);
        if (extra < 0 || way < 0 || way >= 30)
            return false;
        size_t length = (size_t)length_base[symbol] + (size_t)extra;
        extra = take(s, distance_bits[way]);
        if (extra < 0)
            return false;
        size_t back = (size_t)distance_base[way] + (size_t)extra;
        if (back > n || length > size - n)
            return false;
        for (const unsigned char *from = out + n - back; length; --length)
            out[n++] = *from++;
    }
    *written = n;
    return true;
}

bool boat_inflate(const void *in, size_t in_size, void *out, size_t out_size)
{
    return boat_inflate_work(in, in_size, out, out_size, NULL);
}

bool boat_inflate_work(const void *in, size_t in_size, void *out, size_t out_size, BoatWork *work)
{
    Input s = { in, (const unsigned char *)in + in_size, 0, 0 };
    Huffman literal, distance;
    size_t n = 0;
    for (int last = 0; !last;) {
        last = take(&s, 1);
        int type = take(&s, 2);
        if (last < 0 || type < 0)
            return false;
        if (type == 0) {
            s.hold >>= s.bits % 8; // To the byte boundary.
            s.bits -= s.bits % 8;
            int length = take(&s, 16), check = take(&s, 16);
            if (length < 0 || check < 0 || length != (check ^ 0xFFFF))
                return false;
            s.in -= s.bits / 8; // Whole bytes read ahead.
            s.hold = s.bits = 0;
            if ((size_t)length > (size_t)(s.end - s.in) || (size_t)length > out_size - n)
                return false;
            if (length)
                memcpy((unsigned char *)out + n, s.in, (size_t)length);
            s.in += length;
            n += (size_t)length;
            continue;
        }
        if (!boat_work_spend(work, BLOCK_UNITS, "inflate", "blocks"))
            return false;
        if (type == 1) {
            unsigned char length[LITERALS];
            for (int i = 0; i < LITERALS; ++i)
                length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            build(&literal, length, LITERALS, false);
            memset(length, 5, DISTANCES);
            build(&distance, length, DISTANCES, false);
        } else if (type != 2 || !dynamic(&s, &literal, &distance)) {
            return false;
        }
        if (!compressed(&s, &literal, &distance, out, out_size, &n))
            return false;
    }
    return n == out_size && (size_t)(s.end - s.in) + s.bits / 8 == 0;
}
