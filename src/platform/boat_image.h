#ifndef PROTEUS_BOAT_IMAGE_H
#define PROTEUS_BOAT_IMAGE_H

// Raylib-free RGBA8 top-left image buffer and bounded PNG reader/writer.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOAT_IMAGE_MAX_DIM 8192
#define BOAT_IMAGE_MAX_BYTES ((size_t)64 * 1024 * 1024)
#define BOAT_IMAGE_MAX_FILE_BYTES ((size_t)64 * 1024 * 1024)

typedef struct BoatColorRgba {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} BoatColorRgba;

typedef struct BoatImage {
    int width;
    int height;
    uint8_t *pixels;
} BoatImage;

// True when IMAGE holds a non-empty, within-bounds RGBA8 buffer.
bool boat_image_is_valid(const BoatImage *image);

// Allocate a zero-initialized RGBA8 buffer of WIDTH x HEIGHT pixels.
bool boat_image_alloc(BoatImage *image, int width, int height);

// Fill every pixel of IMAGE with COLOR.
void boat_image_fill(BoatImage *image, BoatColorRgba color);

// Free pixel storage and reset IMAGE to empty.
void boat_image_free(BoatImage *image);

// Decode a bounded PNG from memory into a top-left 4-channel RGBA8 buffer.
bool boat_image_decode_png_memory(const void *bytes, size_t size, BoatImage *out);

// Read and decode a bounded PNG file into a top-left 4-channel RGBA8 buffer.
bool boat_image_load_png_file(const char *path, BoatImage *out);

// Encode a caller-owned top-left RGBA8 pixel buffer to a PNG file.
bool boat_image_write_png_rgba(const char *path, int width, int height, const uint8_t *pixels);

// Save IMAGE as a top-left RGBA8 PNG file.
bool boat_image_save_png_file(const BoatImage *image, const char *path);

// Flip IMAGE vertically in-place.
bool boat_image_flip_vertical(BoatImage *image);

// Flip IMAGE horizontally in-place.
bool boat_image_flip_horizontal(BoatImage *image);

// Replace every exact match of TARGET with REPLACEMENT in-place.
bool boat_image_replace_color(BoatImage *image, BoatColorRgba target, BoatColorRgba replacement);

#endif
