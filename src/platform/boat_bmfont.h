#ifndef PROTEUS_BOAT_BMFONT_H
#define PROTEUS_BOAT_BMFONT_H

// Raylib-free AngelCode text BMFont (.fnt) parser, text measurer and embedded 5x7 ASCII fallback.

#include "platform/boat_image.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOAT_BMFONT_MAX_FACE_NAME 64
#define BOAT_BMFONT_MAX_PAGE_NAME 128
#define BOAT_BMFONT_MAX_GLYPHS 4096
#define BOAT_BMFONT_MAX_KERNINGS 16384
#define BOAT_BMFONT_MAX_FILE_BYTES ((size_t)1024 * 1024)

typedef struct BoatBmGlyph {
    uint32_t id;
    int x;
    int y;
    int width;
    int height;
    int xoffset;
    int yoffset;
    int xadvance;
    int page;
    int chnl;
} BoatBmGlyph;

typedef struct BoatBmKerning {
    uint32_t first;
    uint32_t second;
    int amount;
} BoatBmKerning;

typedef struct BoatBmFont {
    char face[BOAT_BMFONT_MAX_FACE_NAME];
    int size;
    int line_height;
    int base;
    int scale_w;
    int scale_h;
    int pages;
    char page_file[BOAT_BMFONT_MAX_PAGE_NAME];
    BoatBmGlyph *glyphs;
    size_t glyph_count;
    BoatBmKerning *kernings;
    size_t kerning_count;
    bool owns_data;
} BoatBmFont;

typedef struct BoatBmMeasure {
    int width;
    int height;
    int lines;
} BoatBmMeasure;

// Parse a text-format BMFont (.fnt) descriptor from memory.
bool boat_bmfont_parse(const char *bytes, size_t size, BoatBmFont *out);

// Load and parse a bounded text-format BMFont (.fnt) file.
bool boat_bmfont_load_file(const char *path, BoatBmFont *out);

// Release heap allocations owned by FONT and reset it to empty.
void boat_bmfont_free(BoatBmFont *font);

// Look up CODEPOINT in FONT (returns NULL if not present).
const BoatBmGlyph *boat_bmfont_find_glyph(const BoatBmFont *font, uint32_t codepoint);

// Return the kerning adjustment for (FIRST, SECOND), or 0 if none.
int boat_bmfont_kerning(const BoatBmFont *font, uint32_t first, uint32_t second);

// Measure UTF-8 TEXT at integer SCALE with SPACING pixels between glyphs on a line.
BoatBmMeasure boat_bmfont_measure_text(
    const BoatBmFont *font, const char *text, int scale, int spacing);

// Convenience single/multi-line pixel width at integer SCALE with zero extra spacing.
int boat_bmfont_text_width(const BoatBmFont *font, const char *text, int scale);

// Return the 'A' yoffset used to align capital tops, or 0 if absent.
int boat_bmfont_cap_top(const BoatBmFont *font);

// Return the tiny built-in 5x7 ASCII (32..126) fallback font metrics.
const BoatBmFont *boat_bmfont_fallback(void);

// True when pixel (X, Y) in [0, 5) x [0, 7) is lit in the fallback glyph for CODEPOINT.
bool boat_bmfont_fallback_glyph_pixel(uint32_t codepoint, int x, int y);

// Materialize the 96x48 RGBA8 white-on-transparent atlas matching boat_bmfont_fallback().
bool boat_bmfont_fallback_atlas(BoatImage *out);

#endif
