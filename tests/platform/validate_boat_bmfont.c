#include "platform/boat_bmfont.h"
#include "platform/boat_image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "bmfont check failed at %d: %s\n", __LINE__, #condition);              \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static bool region_has_lit_pixel(const BoatImage *img, const BoatBmGlyph *g)
{
    for (int y = 0; y < g->height; ++y) {
        for (int x = 0; x < g->width; ++x) {
            size_t idx = ((size_t)(g->y + y) * (size_t)img->width + (size_t)(g->x + x)) * 4u;
            if (img->pixels[idx + 0u] > 0 && img->pixels[idx + 3u] > 0)
                return true;
        }
    }
    return false;
}

static void test_shipped_fonts(const char *fonts_dir)
{
    char path[1024];
    BoatBmFont m5x7 = { 0 };
    BoatImage atlas = { 0 };

    snprintf(path, sizeof(path), "%s/m5x7.fnt", fonts_dir);
    CHECK(boat_bmfont_load_file(path, &m5x7));
    CHECK(strcmp(m5x7.face, "m5x7") == 0);
    CHECK(m5x7.size == 16 && m5x7.line_height == 16 && m5x7.base == 11);
    CHECK(m5x7.scale_w == 192 && m5x7.scale_h == 112 && m5x7.pages == 1);
    CHECK(strcmp(m5x7.page_file, "m5x7.png") == 0);
    CHECK(m5x7.glyph_count == 107u);

    const BoatBmGlyph *sp = boat_bmfont_find_glyph(&m5x7, ' ');
    const BoatBmGlyph *a = boat_bmfont_find_glyph(&m5x7, 'A');
    const BoatBmGlyph *m = boat_bmfont_find_glyph(&m5x7, 'M');
    const BoatBmGlyph *j = boat_bmfont_find_glyph(&m5x7, 'j');
    const BoatBmGlyph *tilde = boat_bmfont_find_glyph(&m5x7, '~');
    CHECK(sp && sp->x == 1 && sp->y == 1 && sp->width == 1 && sp->height == 1 && sp->xadvance == 5);
    CHECK(a && a->x == 13 && a->y == 33 && a->width == 5 && a->height == 7 && a->xoffset == 0
        && a->yoffset == 4 && a->xadvance == 6);
    CHECK(m && m->width == 7 && m->height == 7 && m->xadvance == 8);
    CHECK(j && j->width == 3 && j->height == 9 && j->yoffset == 4 && j->xadvance == 4);
    CHECK(tilde && tilde->x == 169 && tilde->y == 81 && tilde->width == 5 && tilde->height == 3
        && tilde->yoffset == 6 && tilde->xadvance == 6);
    CHECK(boat_bmfont_find_glyph(&m5x7, 127) == NULL);

    CHECK(boat_bmfont_find_glyph(&m5x7, 0xc6) && boat_bmfont_find_glyph(&m5x7, 0xe5));
    CHECK(boat_bmfont_cap_top(&m5x7) == 4);
    CHECK(boat_bmfont_text_width(&m5x7, "Wake", 1) == 25);
    CHECK(boat_bmfont_text_width(&m5x7, "Wake", 2) == 50);
    BoatBmMeasure ms = boat_bmfont_measure_text(&m5x7, "A\nMM", 1, 0);
    CHECK(ms.width == 16 && ms.height == 32 && ms.lines == 2);

    snprintf(path, sizeof(path), "%s/%s", fonts_dir, m5x7.page_file);
    CHECK(boat_image_load_png_file(path, &atlas));
    CHECK(atlas.width == m5x7.scale_w && atlas.height == m5x7.scale_h);
    CHECK(!region_has_lit_pixel(&atlas, sp));
    CHECK(region_has_lit_pixel(&atlas, a));
    boat_image_free(&atlas);
    boat_bmfont_free(&m5x7);

    BoatBmFont m3x6 = { 0 };
    snprintf(path, sizeof(path), "%s/m3x6.fnt", fonts_dir);
    CHECK(boat_bmfont_load_file(path, &m3x6));
    CHECK(strcmp(m3x6.face, "m3x6") == 0);
    CHECK(m3x6.size == 16 && m3x6.line_height == 16 && m3x6.base == 11);
    CHECK(m3x6.scale_w == 192 && m3x6.scale_h == 112 && m3x6.pages == 1);
    CHECK(strcmp(m3x6.page_file, "m3x6.png") == 0);
    CHECK(m3x6.glyph_count == 107u);

    const BoatBmGlyph *a3 = boat_bmfont_find_glyph(&m3x6, 'A');
    const BoatBmGlyph *m3 = boat_bmfont_find_glyph(&m3x6, 'M');
    CHECK(a3 && a3->width == 3 && a3->height == 6 && a3->yoffset == 5 && a3->xadvance == 4);
    CHECK(m3 && m3->width == 5 && m3->height == 6 && m3->xadvance == 6);
    static const uint32_t nordic[] = { 0xc5, 0xc6, 0xd8, 0xe5, 0xe6, 0xf8 };
    for (size_t i = 0; i < sizeof(nordic) / sizeof(nordic[0]); ++i)
        CHECK(boat_bmfont_find_glyph(&m3x6, nordic[i]));
    CHECK(boat_bmfont_cap_top(&m3x6) == 5);
    CHECK(boat_bmfont_text_width(&m3x6, "Wake", 1) == 18);

    snprintf(path, sizeof(path), "%s/%s", fonts_dir, m3x6.page_file);
    CHECK(boat_image_load_png_file(path, &atlas));
    CHECK(atlas.width == m3x6.scale_w && atlas.height == m3x6.scale_h);
    CHECK(region_has_lit_pixel(&atlas, a3));
    boat_image_free(&atlas);
    boat_bmfont_free(&m3x6);
}

static void test_kerning_and_rejections(void)
{
    static const char *with_kerning
        = "info face=\"test\" size=12\r\n"
          "common lineHeight=12 base=10 scaleW=32 scaleH=16 pages=1\r\n"
          "page id=0 file=\"test.png\"\r\n"
          "chars count=3\r\n"
          "char id=65 x=0 y=0 width=5 height=7 xoffset=0 yoffset=1 xadvance=6 page=0 chnl=15\r\n"
          "char id=86 x=6 y=0 width=5 height=7 xoffset=0 yoffset=1 xadvance=6 page=0 chnl=15\r\n"
          "char id=63 x=12 y=0 width=5 height=7 xoffset=0 yoffset=1 xadvance=6 page=0 chnl=15\r\n"
          "kernings count=1\r\n"
          "kerning first=65 second=86 amount=-1\r\n";

    BoatBmFont font = { 0 };
    CHECK(boat_bmfont_parse(with_kerning, strlen(with_kerning), &font));
    CHECK(font.kerning_count == 1u);
    CHECK(boat_bmfont_kerning(&font, 'A', 'V') == -1);
    CHECK(boat_bmfont_kerning(&font, 'V', 'A') == 0);
    CHECK(boat_bmfont_text_width(&font, "AV", 1) == 11);
    CHECK(boat_bmfont_text_width(&font, "A?", 1) == 12);
    boat_bmfont_free(&font);

    static const char *const invalid_cases[] = {
        // Missing common
        "info face=\"x\" size=8\npage id=0 file=\"x.png\"\nchars count=1\n"
        "char id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Missing page
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\nchars count=1\n"
        "char id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Truncated chars (count=2, 1 present)
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "chars count=2\nchar id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Extra char line beyond count=1
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "chars count=1\nchar id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n"
        "char id=66 x=2 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Out-of-bounds glyph rect
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "chars count=1\nchar id=65 x=14 y=0 width=4 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Duplicate glyph id
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "chars count=2\nchar id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n"
        "char id=65 x=2 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Truncated kernings
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "chars count=1\nchar id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n"
        "kernings count=1\n",
        // Bad integer
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "chars count=1\nchar id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2x\n",
        // Unclosed quote
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\n"
        "chars count=1\nchar id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
        // Unknown tag
        "common lineHeight=8 base=7 scaleW=16 scaleH=16 pages=1\npage id=0 file=\"x.png\"\n"
        "bogus foo=1\nchars count=1\n"
        "char id=65 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=2\n",
    };

    CHECK(!boat_bmfont_parse(NULL, 10, &font));
    CHECK(!boat_bmfont_parse("", 0, &font));
    CHECK(!boat_bmfont_parse("a\0b", 3, &font));
    CHECK(!boat_bmfont_load_file("/nonexistent/missing.fnt", &font));
    for (size_t i = 0; i < sizeof(invalid_cases) / sizeof(invalid_cases[0]); ++i)
        CHECK(!boat_bmfont_parse(invalid_cases[i], strlen(invalid_cases[i]), &font));
}

static void test_fallback_font(void)
{
    const BoatBmFont *fb = boat_bmfont_fallback();
    CHECK(fb != NULL);
    CHECK(fb->line_height == 8 && fb->base == 7 && fb->scale_w == 96 && fb->scale_h == 48);
    CHECK(fb->glyph_count == 95u);
    for (uint32_t cp = 32u; cp <= 126u; ++cp) {
        const BoatBmGlyph *g = boat_bmfont_find_glyph(fb, cp);
        CHECK(g != NULL && g->id == cp && g->width == 5 && g->height == 7 && g->xadvance == 6);
    }
    BoatBmMeasure m = boat_bmfont_measure_text(fb, "ABC", 1, 0);
    CHECK(m.width == 18 && m.height == 8 && m.lines == 1);
    CHECK(boat_bmfont_cap_top(fb) == 0);

    BoatImage atlas = { 0 };
    CHECK(boat_bmfont_fallback_atlas(&atlas));
    CHECK(atlas.width == 96 && atlas.height == 48);
    const BoatBmGlyph *sp = boat_bmfont_find_glyph(fb, ' ');
    const BoatBmGlyph *a = boat_bmfont_find_glyph(fb, 'A');
    CHECK(!region_has_lit_pixel(&atlas, sp));
    CHECK(region_has_lit_pixel(&atlas, a));
    CHECK(boat_bmfont_fallback_glyph_pixel('A', 2, 0));
    CHECK(!boat_bmfont_fallback_glyph_pixel(' ', 2, 0));
    boat_image_free(&atlas);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: validate_boat_bmfont FONTS_DIR\n");
        return 2;
    }
    test_shipped_fonts(argv[1]);
    test_kerning_and_rejections();
    test_fallback_font();
    printf("boat_bmfont=ok\n");
    return 0;
}
