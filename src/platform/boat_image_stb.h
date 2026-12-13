#ifndef PROTEUS_BOAT_IMAGE_STB_H
#define PROTEUS_BOAT_IMAGE_STB_H

#include <stdbool.h>
#include <stdint.h>

// Internal bridge isolating static stb_image / stb_image_write implementations.
bool boat_image_stb_png_info(const uint8_t *bytes, int len, int *width, int *height);
uint8_t *boat_image_stb_png_decode_rgba(const uint8_t *bytes, int len, int *width, int *height);
uint8_t *boat_image_stb_png_encode_rgba(const uint8_t *pixels, int width, int height, int *out_len);

#endif
