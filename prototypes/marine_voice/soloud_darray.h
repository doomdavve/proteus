#ifndef PROTEUS_PROTOTYPE_SOLOUD_DARRAY_H
#define PROTEUS_PROTOTYPE_SOLOUD_DARRAY_H

// Public-domain dynamic byte buffer ported from SoLoud's speech synth (Jari Komppa / rsynth).

#include <stdlib.h>
#include <string.h>

typedef struct SoloudDarray {
    char *data;
    int used;
    int allocated;
    int alloc_chunk;
} SoloudDarray;

static inline void soloud_darray_init(SoloudDarray *a)
{
    a->data = NULL;
    a->used = 0;
    a->allocated = 0;
    a->alloc_chunk = 128;
}

static inline void soloud_darray_clear(SoloudDarray *a)
{
    free(a->data);
    soloud_darray_init(a);
}

static inline char *soloud_darray_at(SoloudDarray *a, int pos)
{
    if (pos < a->allocated && pos < a->used)
        return a->data + pos;
    if (pos >= a->allocated) {
        int newsize = a->allocated;
        while (newsize <= pos) {
            newsize += a->alloc_chunk;
            a->alloc_chunk *= 2;
        }
        char *newdata = (char *)realloc(a->data, (size_t)newsize);
        if (!newdata) {
            free(a->data);
            soloud_darray_init(a);
            return NULL;
        }
        memset(newdata + a->allocated, 0, (size_t)(newsize - a->allocated));
        a->data = newdata;
        a->allocated = newsize;
    }
    if (pos >= a->used)
        a->used = pos + 1;
    return a->data + pos;
}

static inline void soloud_darray_put(SoloudDarray *a, int value)
{
    char *slot = soloud_darray_at(a, a->used);
    if (slot)
        *slot = (char)value;
}

int soloud_tts_xlate_string(const char *string, SoloudDarray *phone);

#endif
