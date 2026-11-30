#ifndef PROTEUS_BOAT_SHA256_H
#define PROTEUS_BOAT_SHA256_H

#include <stddef.h>
#include <stdint.h>

// SHA-256 (FIPS 180-4), to identify a file and detect damage.
typedef struct {
    uint32_t state[8];
    uint64_t bytes;
    unsigned char block[64];
} BoatSha256;

void boat_sha256_init(BoatSha256 *sha);
void boat_sha256_add(BoatSha256 *sha, const void *bytes, size_t size);
void boat_sha256_finish(BoatSha256 *sha, unsigned char digest[32]);

#endif
