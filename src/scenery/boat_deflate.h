#ifndef PROTEUS_BOAT_DEFLATE_H
#define PROTEUS_BOAT_DEFLATE_H

#include <stddef.h>

// Raw DEFLATE (RFC 1951) over vendored sdefl at level 8 (matching raylib 6.0 CompressData).
// Allocates *OUT_SIZE bytes with malloc; caller frees the returned buffer. Returns NULL on invalid
// input or allocation failure.
unsigned char *boat_deflate(const void *data, size_t data_size, size_t *out_size);

// The same at another LEVEL, 0 to 8. A world's mesh takes 0.14 s at level 2 and 2.8 s at level 8,
// which also packs it worse.
unsigned char *boat_deflate_level(const void *data, size_t data_size, int level, size_t *out_size);

#endif
