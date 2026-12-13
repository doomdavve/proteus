#include "platform/boat_image_stb.h"

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "../../third_party/stb/stb_image.h"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "../../third_party/stb/stb_image_write.h"

bool boat_image_stb_png_info(const uint8_t *bytes, int len, int *width, int *height)
{
    int comp = 0;
    return stbi_info_from_memory(bytes, len, width, height, &comp) != 0;
}

uint8_t *boat_image_stb_png_decode_rgba(const uint8_t *bytes, int len, int *width, int *height)
{
    int comp = 0;
    return stbi_load_from_memory(bytes, len, width, height, &comp, 4);
}

uint8_t *boat_image_stb_png_encode_rgba(const uint8_t *pixels, int width, int height, int *out_len)
{
    return stbi_write_png_to_mem(pixels, width * 4, width, height, 4, out_len);
}
