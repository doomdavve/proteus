#ifndef PROTEUS_BOAT_INFLATE_H
#define PROTEUS_BOAT_INFLATE_H

#include <stdbool.h>
#include <stddef.h>

// Raw DEFLATE (RFC 1951) of untrusted input: never reads outside IN[0 .. IN_SIZE) and never writes
// outside OUT[0 .. OUT_SIZE), whatever the stream says, and allocates nothing. True only when the
// stream is valid by zlib's rules, gives exactly OUT_SIZE bytes and ends in its last input byte.
// On false OUT holds any prefix of the output. raylib's sinflate has no such bounds.
bool boat_inflate(const void *in, size_t in_size, void *out, size_t out_size);

#endif
