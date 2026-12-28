#ifndef PROTEUS_SITE_SAMPLES_H
#define PROTEUS_SITE_SAMPLES_H

// Points all over a rectangle. Private to the world generation.
#include "worldgen/site_ground.h"

#include <math.h>

// The samples of a rectangle, first along its own z axis.
typedef struct {
    SiteRect rect;
    int columns, rows, i, j;
} SiteSamples;

static inline SiteSamples site_samples(SiteRect r, double step, double pad)
{
    r.half_x += pad;
    r.half_z += pad;
    return (SiteSamples) { r, (int)fmax(1, ceil(2 * r.half_x / step)),
        (int)fmax(1, ceil(2 * r.half_z / step)), 0, 0 };
}

static inline bool site_next_sample(SiteSamples *s, AtlasPoint *p)
{
    if (s->i > s->columns)
        return false;
    SiteRect r = s->rect;
    double u = -r.half_x + 2 * r.half_x * s->i / s->columns;
    double v = -r.half_z + 2 * r.half_z * s->j / s->rows;
    *p = (AtlasPoint) { r.x + r.c * u - r.s * v, r.z + r.s * u + r.c * v };
    if (++s->j > s->rows) {
        s->j = 0;
        ++s->i;
    }
    return true;
}

#endif
