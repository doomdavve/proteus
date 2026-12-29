#ifndef PROTEUS_BOAT_TEXT_H
#define PROTEUS_BOAT_TEXT_H

// Names of places are printable ASCII and the letters of Latin-1 (Å, Æ, Ø, Ö, é) in UTF-8. Header
// only and without a locale.
#include <stdbool.h>
#include <stddef.h>

// Bytes of the printable character that S starts with: 1, 2 for a letter of Latin-1, or 0. Reads no
// further than a terminator.
static inline size_t boat_text_letter(const char *s)
{
    const unsigned char a = (unsigned char)s[0];
    if (a >= 32 && a <= 126)
        return 1;
    return a == 0xc3 && ((unsigned char)s[1] & 0xc0) == 0x80 ? 2 : 0;
}

// Whether SIZE bytes of TEXT, which a terminator or other readable byte follows, are printable
// ASCII, or, with LETTERS, those of Latin-1 too.
static inline bool boat_text_printable(const char *text, size_t size, bool letters)
{
    for (size_t i = 0; i < size;) {
        const size_t n = boat_text_letter(text + i);
        if (!n || (n > 1 && (!letters || i + n > size)))
            return false;
        i += n;
    }
    return true;
}

// The next character of *TEXT in small letters, as a code point, and 0 at its end.
static inline unsigned boat_text_small(const char **text)
{
    const size_t n = boat_text_letter(*text);
    unsigned c = (unsigned char)**text;
    if (!c)
        return 0;
    if (n == 2) {
        c = (unsigned char)(*text)[1]; // U+00C0 to U+00DE are 32 before their small letters.
        c = 0xc0 + (c & 0x3f) + (c < 0x9f && c != 0x97 ? 32 : 0);
    } else if (c >= 'A' && c <= 'Z') {
        c += 'a' - 'A';
    }
    *text += n ? n : 1;
    return c;
}

// The same in plain a to z, for ids and for keyboards without the letter: a for å, ä and æ, o for
// ö and ø.
static inline unsigned boat_text_plain(const char **text)
{
    const unsigned c = boat_text_small(text);
    return c >= 0xe0 && c <= 0xe6 ? 'a'
        : c >= 0xe8 && c <= 0xeb  ? 'e'
        : c >= 0xf2 && c <= 0xf8  ? 'o'
        : c >= 0xf9 && c <= 0xfc  ? 'u'
                                  : c;
}

// Whether A and B are the same but for capitals.
static inline bool boat_text_same(const char *a, const char *b)
{
    unsigned c;
    do {
        c = boat_text_small(&a);
        if (c != boat_text_small(&b))
            return false;
    } while (c);
    return true;
}

// NAME as the start of an id, in at most CAPACITY bytes with the terminator. The length.
static inline size_t boat_text_id(char *out, size_t capacity, const char *name)
{
    size_t n = 0;
    for (unsigned c; n + 1 < capacity && (c = boat_text_plain(&name)) != 0;)
        out[n++] = (char)c;
    out[n] = 0;
    return n;
}

#endif
