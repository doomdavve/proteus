#ifndef PROTEUS_WORLD_RANDOM_H
#define PROTEUS_WORLD_RANDOM_H

#include <stdint.h>

// Random numbers for what stands in a world (SplitMix64). Each settlement and scatter draws from a
// stream of its own, so leaving one out changes no other. The same everywhere, also between
// compilers. A copy repeats the draws that follow.
typedef struct {
    uint64_t state;
} WorldRandom;

static inline uint64_t world_draw(WorldRandom *r)
{
    uint64_t v = r->state += UINT64_C(0x9e3779b97f4a7c15);
    v = (v ^ (v >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    v = (v ^ (v >> 27)) * UINT64_C(0x94d049bb133111eb);
    return v ^ (v >> 31);
}

static inline WorldRandom world_random(uint32_t seed, uint32_t stream)
{
    WorldRandom r = { (uint64_t)seed << 32 | stream };
    r.state = world_draw(&r); // Neighbouring streams start far apart.
    return r;
}

// At least 0 and less than 1.
static inline double world_unit(WorldRandom *r) { return (double)(world_draw(r) >> 11) * 0x1p-53; }

static inline double world_between(WorldRandom *r, double low, double high)
{
    return low + (high - low) * world_unit(r);
}

// 0 to COUNT - 1.
static inline int world_below(WorldRandom *r, int count) { return (int)(world_unit(r) * count); }

#endif
