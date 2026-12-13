// sdefl's implementation lives here; callers include only boat_deflate.h.
#include "scenery/boat_deflate.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

// Prefix sdefl's three external symbols so targets that still link raylib (which bundles sdefl
// in rcore.c) do not collide at link time while third_party/sdefl/sdefl.h stays unmodified.
#define sdefl_bound boat_sdefl_bound
#define sdeflate boat_sdeflate
#define zsdeflate boat_zsdeflate
#define SDEFL_IMPLEMENTATION
#include "../../third_party/sdefl/sdefl.h"

unsigned char *boat_deflate(const void *data, size_t data_size, size_t *out_size)
{
    if (!out_size || (data_size && !data) || data_size > (size_t)INT_MAX / 2)
        return NULL;
    if (!data_size) {
        // sdeflate emits zero bytes for empty input; return a valid final empty fixed block.
        unsigned char *empty = malloc(2);
        if (!empty)
            return NULL;
        empty[0] = 0x03;
        empty[1] = 0x00;
        *out_size = 2;
        return empty;
    }
    struct sdefl *state = calloc(1, sizeof(*state));
    if (!state)
        return NULL;
    int bound = sdefl_bound((int)data_size);
    unsigned char *out = bound > 0 ? malloc((size_t)bound) : NULL;
    if (!out) {
        free(state);
        return NULL;
    }
    int len = sdeflate(state, out, data, (int)data_size, SDEFL_LVL_MAX);
    free(state);
    if (len <= 0) {
        free(out);
        return NULL;
    }
    unsigned char *trimmed = realloc(out, (size_t)len);
    *out_size = (size_t)len;
    return trimmed ? trimmed : out;
}
