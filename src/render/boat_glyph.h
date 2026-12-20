#ifndef PROTEUS_BOAT_GLYPH_H
#define PROTEUS_BOAT_GLYPH_H

// Three-by-five scene-pixel lettering: five rows of three-bit masks as the digits '0'..'7', the
// highest bit leftmost. NULL for a character without a glyph, which callers leave blank.
const char *boat_hud_glyph(char character);

#endif
