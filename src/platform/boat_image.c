#include "platform/boat_image.h"
#include "platform/boat_image_stb.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool valid_dimensions(int width, int height)
{
    if (width <= 0 || height <= 0 || width > BOAT_IMAGE_MAX_DIM || height > BOAT_IMAGE_MAX_DIM)
        return false;
    uint64_t pixels = (uint64_t)width * (uint64_t)height;
    return pixels <= BOAT_IMAGE_MAX_BYTES / 4u;
}

static bool has_valid_png_chunks(const uint8_t *bytes, size_t size)
{
    static const uint8_t sig[8] = { 0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au };
    if (bytes == NULL || size < sizeof(sig) || memcmp(bytes, sig, sizeof(sig)) != 0)
        return false;
    size_t offset = sizeof(sig);
    bool saw_ihdr = false;
    while (offset + 12u <= size) {
        uint32_t len = ((uint32_t)bytes[offset] << 24) | ((uint32_t)bytes[offset + 1u] << 16)
            | ((uint32_t)bytes[offset + 2u] << 8) | (uint32_t)bytes[offset + 3u];
        const uint8_t *type = bytes + offset + 4u;
        if ((size_t)len > size - (offset + 12u))
            return false;
        if (!saw_ihdr) {
            if (memcmp(type, "IHDR", 4u) != 0 || len != 13u)
                return false;
            saw_ihdr = true;
        } else if (memcmp(type, "IEND", 4u) == 0) {
            return len == 0u;
        }
        offset += 12u + (size_t)len;
    }
    return false;
}

bool boat_image_is_valid(const BoatImage *image)
{
    return image != NULL && image->pixels != NULL && valid_dimensions(image->width, image->height);
}

bool boat_image_alloc(BoatImage *image, int width, int height)
{
    if (!image)
        return false;
    *image = (BoatImage) { 0 };
    if (!valid_dimensions(width, height))
        return false;
    size_t count = (size_t)width * (size_t)height;
    uint8_t *pixels = calloc(count, 4u);
    if (!pixels)
        return false;
    image->width = width;
    image->height = height;
    image->pixels = pixels;
    return true;
}

void boat_image_fill(BoatImage *image, BoatColorRgba color)
{
    if (!boat_image_is_valid(image))
        return;
    size_t count = (size_t)image->width * (size_t)image->height;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *dst = image->pixels + i * 4u;
        dst[0] = color.r;
        dst[1] = color.g;
        dst[2] = color.b;
        dst[3] = color.a;
    }
}

void boat_image_free(BoatImage *image)
{
    if (!image)
        return;
    free(image->pixels);
    *image = (BoatImage) { 0 };
}

bool boat_image_decode_png_memory(const void *bytes, size_t size, BoatImage *out)
{
    if (!out)
        return false;
    *out = (BoatImage) { 0 };
    if (!bytes || size < 8u || size > BOAT_IMAGE_MAX_FILE_BYTES || size > (size_t)INT_MAX)
        return false;
    const uint8_t *raw = (const uint8_t *)bytes;
    if (!has_valid_png_chunks(raw, size))
        return false;

    int width = 0;
    int height = 0;
    if (!boat_image_stb_png_info(raw, (int)size, &width, &height))
        return false;
    if (!valid_dimensions(width, height))
        return false;

    uint8_t *decoded = boat_image_stb_png_decode_rgba(raw, (int)size, &width, &height);
    if (!decoded)
        return false;
    if (!valid_dimensions(width, height)) {
        free(decoded);
        return false;
    }

    out->width = width;
    out->height = height;
    out->pixels = decoded;
    return true;
}

bool boat_image_load_png_file(const char *path, BoatImage *out)
{
    if (!out)
        return false;
    *out = (BoatImage) { 0 };
    if (!path || !path[0])
        return false;

    FILE *file = fopen(path, "rb");
    if (!file)
        return false;

    size_t capacity = 4096u;
    size_t size = 0;
    uint8_t *buffer = malloc(capacity);
    if (!buffer) {
        fclose(file);
        return false;
    }

    bool read_ok = true;
    for (;;) {
        if (size == capacity) {
            if (capacity >= BOAT_IMAGE_MAX_FILE_BYTES) {
                read_ok = false;
                break;
            }
            size_t next = capacity <= BOAT_IMAGE_MAX_FILE_BYTES / 2u ? capacity * 2u
                                                                     : BOAT_IMAGE_MAX_FILE_BYTES;
            uint8_t *grown = realloc(buffer, next);
            if (!grown) {
                read_ok = false;
                break;
            }
            buffer = grown;
            capacity = next;
        }
        size_t want = capacity - size;
        size_t got = fread(buffer + size, 1u, want, file);
        size += got;
        if (got < want) {
            if (ferror(file))
                read_ok = false;
            break;
        }
        if (size == BOAT_IMAGE_MAX_FILE_BYTES) {
            uint8_t extra = 0;
            if (fread(&extra, 1u, 1u, file) != 0 || ferror(file))
                read_ok = false;
            break;
        }
    }
    fclose(file);

    bool ok = read_ok && boat_image_decode_png_memory(buffer, size, out);
    free(buffer);
    return ok;
}

bool boat_image_write_png_rgba(const char *path, int width, int height, const uint8_t *pixels)
{
    if (!path || !path[0] || !pixels || !valid_dimensions(width, height))
        return false;
    if ((size_t)width > (size_t)INT_MAX / 4u)
        return false;

    int encoded_len = 0;
    uint8_t *encoded = boat_image_stb_png_encode_rgba(pixels, width, height, &encoded_len);
    if (!encoded || encoded_len <= 0) {
        free(encoded);
        return false;
    }

    FILE *file = fopen(path, "wb");
    if (!file) {
        free(encoded);
        return false;
    }
    size_t written = fwrite(encoded, 1u, (size_t)encoded_len, file);
    int closed = fclose(file);
    free(encoded);
    return written == (size_t)encoded_len && closed == 0;
}

bool boat_image_save_png_file(const BoatImage *image, const char *path)
{
    if (!boat_image_is_valid(image))
        return false;
    return boat_image_write_png_rgba(path, image->width, image->height, image->pixels);
}

bool boat_image_flip_vertical(BoatImage *image)
{
    if (!boat_image_is_valid(image))
        return false;
    size_t row_bytes = (size_t)image->width * 4u;
    uint8_t scratch[1024];
    for (int y = 0; y < image->height / 2; ++y) {
        uint8_t *top = image->pixels + (size_t)y * row_bytes;
        uint8_t *bottom = image->pixels + (size_t)(image->height - 1 - y) * row_bytes;
        size_t offset = 0;
        while (offset < row_bytes) {
            size_t chunk = row_bytes - offset;
            if (chunk > sizeof(scratch))
                chunk = sizeof(scratch);
            memcpy(scratch, top + offset, chunk);
            memcpy(top + offset, bottom + offset, chunk);
            memcpy(bottom + offset, scratch, chunk);
            offset += chunk;
        }
    }
    return true;
}

bool boat_image_flip_horizontal(BoatImage *image)
{
    if (!boat_image_is_valid(image))
        return false;
    size_t row_bytes = (size_t)image->width * 4u;
    for (int y = 0; y < image->height; ++y) {
        uint8_t *row = image->pixels + (size_t)y * row_bytes;
        for (int x = 0; x < image->width / 2; ++x) {
            uint8_t *left = row + (size_t)x * 4u;
            uint8_t *right = row + (size_t)(image->width - 1 - x) * 4u;
            uint8_t tmp[4];
            memcpy(tmp, left, 4u);
            memcpy(left, right, 4u);
            memcpy(right, tmp, 4u);
        }
    }
    return true;
}

bool boat_image_replace_color(BoatImage *image, BoatColorRgba target, BoatColorRgba replacement)
{
    if (!boat_image_is_valid(image))
        return false;
    size_t count = (size_t)image->width * (size_t)image->height;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *p = image->pixels + i * 4u;
        if (p[0] == target.r && p[1] == target.g && p[2] == target.b && p[3] == target.a) {
            p[0] = replacement.r;
            p[1] = replacement.g;
            p[2] = replacement.b;
            p[3] = replacement.a;
        }
    }
    return true;
}
