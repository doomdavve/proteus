#include "render/boat_glyph.h"

#include "core/boat_text.h"

#include <stddef.h>

const char *boat_hud_glyph(char character)
{
    static const struct {
        char character;
        const char *rows;
    } glyphs[] = { { '0', "75557" }, { '1', "26227" }, { '2', "71247" }, { '3', "71217" },
        { '4', "55711" }, { '5', "74717" }, { '6', "74757" }, { '7', "71111" }, { '8', "75757" },
        { '9', "75717" }, { '.', "00002" }, { ':', "02020" }, { 'L', "44447" }, { '%', "51451" },
        { '+', "02720" }, { '-', "00700" }, { 'C', "74447" }, { 'D', "65556" }, { 'E', "74647" },
        { 'F', "74644" }, { 'H', "55755" }, { 'I', "72227" }, { 'K', "55655" }, { 'O', "75557" },
        { 'N', "57775" }, { 'P', "75544" }, { 'R', "75655" }, { 'S', "74717" }, { 'T', "72222" },
        { 'U', "55557" }, { 'A', "25755" }, { 'B', "65656" }, { 'M', "57755" }, { 'V', "55552" },
        { 'W', "55577" }, { 'Y', "55222" }, { 'Q', "75573" }, { 'G', "74557" }, { 'X', "55255" },
        { 'J', "11157" }, { 'Z', "71247" } };
    for (size_t i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); ++i)
        if (glyphs[i].character == character)
            return glyphs[i].rows;
    return NULL;
}

bool boat_hud_letter(const char **text, BoatHudLetter *out)
{
    static const BoatHudLetter ae = { { 15, 20, 30, 20, 23 }, 5, 0 },
                               oe = { { 13, 18, 21, 9, 22 }, 5, 0 };
    const char *at = *text;
    *out = (BoatHudLetter) { .width = 3 };
    if (!*at)
        return false;
    const size_t bytes = boat_text_letter(at);
    const unsigned small = boat_text_small(text);
    if (bytes == 2 && (small == 0xe6 || small == 0xf8)) {
        *out = small == 0xe6 ? ae : oe;
        return true;
    }
    char letter = *at;
    if (bytes == 2) {
        letter = small == 0xe4 || small == 0xe5 ? 'A'
            : small == 0xe9                     ? 'E'
            : small == 0xf6                     ? 'O'
                                                : 0;
        out->above = small == 0xe5 ? 2 : small == 0xe4 || small == 0xf6 ? 5 : 0;
    }
    const char *rows = boat_hud_glyph(letter);
    for (int row = 0; rows && row < 5; ++row)
        out->rows[row] = (unsigned char)(rows[row] - '0');
    return true;
}

int boat_hud_text_width(const char *text)
{
    int width = 0;
    for (BoatHudLetter letter; boat_hud_letter(&text, &letter);)
        width += letter.width + 1;
    return width ? width - 1 : 0;
}
