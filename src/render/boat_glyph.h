#ifndef PROTEUS_BOAT_GLYPH_H
#define PROTEUS_BOAT_GLYPH_H

#include <stdbool.h>

// Three-by-five scene-pixel lettering: five rows of three-bit masks as the digits '0'..'7', the
// highest bit leftmost. NULL for a character without a glyph, which callers leave blank.
const char *boat_hud_glyph(char character);

// The next letter of a UTF-8 text in that lettering, Å, Ä, Æ, Ö and Ø among them.
typedef struct {
    unsigned char rows[5]; // Bit WIDTH - 1 is leftmost. All 0 for one without a glyph.
    int width;
    unsigned char above; // A row like ROWS, two pixels over the top one: the ring of Å, or dots.
} BoatHudLetter;
bool boat_hud_letter(const char **text, BoatHudLetter *out); // False at the end.
int boat_hud_text_width(const char *text); // With a pixel between the letters.

#endif
