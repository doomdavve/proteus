#include "platform/boat_image.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "image check failed at %d: %s\n", __LINE__, #condition);               \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static void write_be32(uint8_t *dst, uint32_t v)
{
    dst[0] = (uint8_t)((v >> 24) & 0xFFu);
    dst[1] = (uint8_t)((v >> 16) & 0xFFu);
    dst[2] = (uint8_t)((v >> 8) & 0xFFu);
    dst[3] = (uint8_t)(v & 0xFFu);
}

static uint8_t *read_all_bytes(const char *path, size_t *out_size)
{
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    CHECK(fseek(file, 0, SEEK_END) == 0);
    long len = ftell(file);
    CHECK(len > 0);
    CHECK(fseek(file, 0, SEEK_SET) == 0);
    uint8_t *buf = malloc((size_t)len);
    CHECK(buf != NULL);
    CHECK(fread(buf, 1u, (size_t)len, file) == (size_t)len);
    CHECK(fclose(file) == 0);
    *out_size = (size_t)len;
    return buf;
}

static void set_px(BoatImage *img, int x, int y, BoatColorRgba c)
{
    uint8_t *p = img->pixels + ((size_t)y * (size_t)img->width + (size_t)x) * 4u;
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = c.a;
}

static BoatColorRgba get_px(const BoatImage *img, int x, int y)
{
    const uint8_t *p = img->pixels + ((size_t)y * (size_t)img->width + (size_t)x) * 4u;
    return (BoatColorRgba) { p[0], p[1], p[2], p[3] };
}

static bool rgba_eq(BoatColorRgba a, BoatColorRgba b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static void test_alloc_and_bounds(void)
{
    BoatImage img = { 0 };
    CHECK(!boat_image_is_valid(&img));
    CHECK(!boat_image_alloc(NULL, 4, 4));
    CHECK(!boat_image_alloc(&img, 0, 4));
    CHECK(!boat_image_alloc(&img, 4, 0));
    CHECK(!boat_image_alloc(&img, -2, 4));
    CHECK(!boat_image_alloc(&img, BOAT_IMAGE_MAX_DIM + 1, 1));
    CHECK(!boat_image_alloc(&img, 5000, 5000)); // 100 MB > BOAT_IMAGE_MAX_BYTES

    CHECK(boat_image_alloc(&img, 3, 2));
    CHECK(boat_image_is_valid(&img));
    boat_image_fill(&img, (BoatColorRgba) { 10, 20, 30, 40 });
    CHECK(rgba_eq(get_px(&img, 2, 1), (BoatColorRgba) { 10, 20, 30, 40 }));
    boat_image_free(&img);
    CHECK(!boat_image_is_valid(&img));
    boat_image_free(&img);
}

static void test_flips_and_replace(void)
{
    BoatImage img = { 0 };
    CHECK(boat_image_alloc(&img, 3, 2));
    const BoatColorRgba c00 = { 1, 2, 3, 255 };
    const BoatColorRgba c10 = { 4, 5, 6, 200 };
    const BoatColorRgba c20 = { 7, 8, 9, 128 };
    const BoatColorRgba c01 = { 10, 11, 12, 64 };
    const BoatColorRgba c11 = { 1, 2, 3, 254 }; // Differs only in alpha from c00.
    const BoatColorRgba c21 = { 1, 2, 3, 255 }; // Exact match with c00.

    set_px(&img, 0, 0, c00);
    set_px(&img, 1, 0, c10);
    set_px(&img, 2, 0, c20);
    set_px(&img, 0, 1, c01);
    set_px(&img, 1, 1, c11);
    set_px(&img, 2, 1, c21);

    CHECK(boat_image_flip_horizontal(&img));
    CHECK(rgba_eq(get_px(&img, 0, 0), c20));
    CHECK(rgba_eq(get_px(&img, 1, 0), c10));
    CHECK(rgba_eq(get_px(&img, 2, 0), c00));
    CHECK(rgba_eq(get_px(&img, 0, 1), c21));
    CHECK(rgba_eq(get_px(&img, 1, 1), c11));
    CHECK(rgba_eq(get_px(&img, 2, 1), c01));

    CHECK(boat_image_flip_vertical(&img));
    CHECK(rgba_eq(get_px(&img, 0, 0), c21));
    CHECK(rgba_eq(get_px(&img, 2, 1), c00));

    CHECK(boat_image_flip_vertical(&img));
    CHECK(boat_image_flip_horizontal(&img));
    CHECK(rgba_eq(get_px(&img, 0, 0), c00));
    CHECK(rgba_eq(get_px(&img, 2, 1), c21));

    const BoatColorRgba rep = { 99, 88, 77, 111 };
    CHECK(boat_image_replace_color(&img, c00, rep));
    CHECK(rgba_eq(get_px(&img, 0, 0), rep));
    CHECK(rgba_eq(get_px(&img, 2, 1), rep));
    CHECK(rgba_eq(get_px(&img, 1, 1), c11)); // Alpha-different pixel untouched.
    CHECK(rgba_eq(get_px(&img, 1, 0), c10));

    boat_image_free(&img);
}

static void test_png_roundtrip_and_rejections(const char *work_dir, const char *fonts_dir)
{
    char png_path[1024];
    snprintf(png_path, sizeof(png_path), "%s/roundtrip.png", work_dir);

    BoatImage src = { 0 };
    CHECK(boat_image_alloc(&src, 4, 3));
    for (int y = 0; y < src.height; ++y) {
        for (int x = 0; x < src.width; ++x) {
            set_px(&src, x, y,
                (BoatColorRgba) {
                    (uint8_t)(x * 60 + 10),
                    (uint8_t)(y * 80 + 15),
                    (uint8_t)((x + y) * 35),
                    (uint8_t)(x == 0 && y == 0 ? 0 : (y == 1 ? 128 : 255)),
                });
        }
    }
    CHECK(boat_image_save_png_file(&src, png_path));

    BoatImage loaded = { 0 };
    CHECK(boat_image_load_png_file(png_path, &loaded));
    CHECK(loaded.width == src.width && loaded.height == src.height);
    CHECK(memcmp(loaded.pixels, src.pixels, (size_t)src.width * (size_t)src.height * 4u) == 0);
    boat_image_free(&loaded);

    size_t png_size = 0;
    uint8_t *png_bytes = read_all_bytes(png_path, &png_size);
    CHECK(png_size > 32u);
    CHECK(boat_image_decode_png_memory(png_bytes, png_size, &loaded));
    CHECK(loaded.width == src.width && loaded.height == src.height);
    CHECK(memcmp(loaded.pixels, src.pixels, (size_t)src.width * (size_t)src.height * 4u) == 0);
    boat_image_free(&loaded);

    // Truncated PNGs must fail cleanly.
    CHECK(!boat_image_decode_png_memory(NULL, png_size, &loaded));
    CHECK(!boat_image_decode_png_memory(png_bytes, 0, &loaded));
    CHECK(!boat_image_decode_png_memory(png_bytes, 8, &loaded));
    CHECK(!boat_image_decode_png_memory(png_bytes, png_size / 2u, &loaded));
    CHECK(!boat_image_decode_png_memory(png_bytes, png_size - 4u, &loaded));
    CHECK(!boat_image_decode_png_memory(png_bytes, png_size - 1u, &loaded));

    // Corrupted IDAT payload must fail.
    uint8_t *corrupt = malloc(png_size);
    CHECK(corrupt != NULL);
    memcpy(corrupt, png_bytes, png_size);
    CHECK(png_size > 44u);
    corrupt[41] ^= 0xFFu;
    CHECK(!boat_image_decode_png_memory(corrupt, png_size, &loaded));
    free(corrupt);

    // Non-PNG headers (e.g. JPEG/BMP/text) must fail.
    const uint8_t jpeg_magic[12] = { 0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F', 0, 1 };
    CHECK(!boat_image_decode_png_memory(jpeg_magic, sizeof(jpeg_magic), &loaded));
    CHECK(!boat_image_load_png_file("/nonexistent/path/missing.png", &loaded));

    // Crafted PNG with oversized IHDR (10000x10000) + empty IDAT + IEND must be rejected before
    // decode allocation.
    uint8_t oversized[57] = { 0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au };
    write_be32(oversized + 8, 13u);
    memcpy(oversized + 12, "IHDR", 4u);
    write_be32(oversized + 16, 10000u);
    write_be32(oversized + 20, 10000u);
    oversized[24] = 8u; // bit depth
    oversized[25] = 6u; // RGBA
    // Skip CRC at 29..32; IDAT len 0 at 33..44, IEND len 0 at 45..56.
    write_be32(oversized + 33, 0u);
    memcpy(oversized + 37, "IDAT", 4u);
    write_be32(oversized + 45, 0u);
    memcpy(oversized + 49, "IEND", 4u);
    CHECK(!boat_image_decode_png_memory(oversized, sizeof(oversized), &loaded));

    // Crafted PNG with zero width must be rejected.
    write_be32(oversized + 16, 0u);
    write_be32(oversized + 20, 8u);
    CHECK(!boat_image_decode_png_memory(oversized, sizeof(oversized), &loaded));

    free(png_bytes);
    boat_image_free(&src);

    // Shipped menu font atlases must decode as 192x112 RGBA8.
    char m5x7_png[1024];
    char m3x6_png[1024];
    snprintf(m5x7_png, sizeof(m5x7_png), "%s/m5x7.png", fonts_dir);
    snprintf(m3x6_png, sizeof(m3x6_png), "%s/m3x6.png", fonts_dir);
    CHECK(boat_image_load_png_file(m5x7_png, &loaded));
    CHECK(loaded.width == 192 && loaded.height == 112);
    boat_image_free(&loaded);
    CHECK(boat_image_load_png_file(m3x6_png, &loaded));
    CHECK(loaded.width == 192 && loaded.height == 112);
    boat_image_free(&loaded);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: validate_boat_image WORK_DIR FONTS_DIR\n");
        return 2;
    }
    test_alloc_and_bounds();
    test_flips_and_replace();
    test_png_roundtrip_and_rejections(argv[1], argv[2]);
    printf("boat_image=ok\n");
    return 0;
}
