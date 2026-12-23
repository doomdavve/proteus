#ifndef PROTEUS_BOAT_TEST_IMAGE_H
#define PROTEUS_BOAT_TEST_IMAGE_H

#include "core/boat_types.h"
#include "platform/boat_image.h"

#include <stdbool.h>
#include <string.h>

static inline bool test_color_equal(BoatColor a, BoatColor b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// The pixel at X, Y, or a zero color outside IMAGE.
static inline BoatColor test_image_pixel(const BoatImage *image, int x, int y)
{
    BoatColor color = { 0 };
    if (x >= 0 && y >= 0 && x < image->width && y < image->height)
        memcpy(&color, image->pixels + 4 * ((size_t)y * (size_t)image->width + (size_t)x), 4);
    return color;
}

#endif
