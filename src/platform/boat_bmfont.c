#include "platform/boat_bmfont.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool has_common;
    bool has_page;
    bool has_chars;
    bool has_kernings;
    size_t declared_chars;
    size_t seen_chars;
    size_t declared_kernings;
    size_t seen_kernings;
} ParseState;

static bool is_space_char(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static bool parse_int_exact(const char *s, size_t len, int *out)
{
    if (!s || len == 0 || len >= 32u)
        return false;
    char buf[32];
    memcpy(buf, s, len);
    buf[len] = '\0';
    errno = 0;
    char *end = NULL;
    long value = strtol(buf, &end, 10);
    if (errno == ERANGE || end != buf + len || value < INT_MIN || value > INT_MAX)
        return false;
    *out = (int)value;
    return true;
}

static bool next_token(const char **cursor, const char *end, const char **tok, size_t *tok_len)
{
    const char *p = *cursor;
    while (p < end && is_space_char(*p))
        ++p;
    if (p >= end) {
        *cursor = p;
        return false;
    }
    const char *start = p;
    bool in_quotes = false;
    while (p < end) {
        if (*p == '"') {
            in_quotes = !in_quotes;
        } else if (!in_quotes && is_space_char(*p)) {
            break;
        }
        ++p;
    }
    if (in_quotes)
        return false;
    *tok = start;
    *tok_len = (size_t)(p - start);
    *cursor = p;
    return true;
}

static bool split_kv(
    const char *tok, size_t len, const char **key, size_t *klen, const char **val, size_t *vlen)
{
    const char *eq = memchr(tok, '=', len);
    if (!eq || eq == tok)
        return false;
    *key = tok;
    *klen = (size_t)(eq - tok);
    const char *v = eq + 1;
    size_t vl = len - *klen - 1u;
    if (vl >= 2u && v[0] == '"' && v[vl - 1u] == '"') {
        ++v;
        vl -= 2u;
    } else if (memchr(v, '"', vl) != NULL) {
        return false;
    }
    *val = v;
    *vlen = vl;
    return true;
}

static bool key_eq(const char *key, size_t klen, const char *lit)
{
    return klen == strlen(lit) && memcmp(key, lit, klen) == 0;
}

static bool copy_string_field(char *dst, size_t cap, const char *src, size_t len)
{
    if (len >= cap)
        return false;
    if (len > 0)
        memcpy(dst, src, len);
    dst[len] = '\0';
    return true;
}

static bool parse_info_line(const char *cursor, const char *end, BoatBmFont *font)
{
    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len))
            return cursor == end || !memchr(prev, '"', (size_t)(end - prev));
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        if (key_eq(key, klen, "face")) {
            if (!copy_string_field(font->face, sizeof(font->face), val, vlen))
                return false;
        } else if (key_eq(key, klen, "size")) {
            if (!parse_int_exact(val, vlen, &font->size))
                return false;
        }
    }
    return true;
}

static bool parse_common_line(
    const char *cursor, const char *end, BoatBmFont *font, ParseState *state)
{
    if (state->has_common)
        return false;
    bool got_lh = false;
    bool got_base = false;
    bool got_sw = false;
    bool got_sh = false;
    font->pages = 1;

    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len)) {
            if (cursor != end || memchr(prev, '"', (size_t)(end - prev)) != NULL)
                return false;
            break;
        }
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        int parsed = 0;
        if (!parse_int_exact(val, vlen, &parsed))
            return false;
        if (key_eq(key, klen, "lineHeight")) {
            font->line_height = parsed;
            got_lh = true;
        } else if (key_eq(key, klen, "base")) {
            font->base = parsed;
            got_base = true;
        } else if (key_eq(key, klen, "scaleW")) {
            font->scale_w = parsed;
            got_sw = true;
        } else if (key_eq(key, klen, "scaleH")) {
            font->scale_h = parsed;
            got_sh = true;
        } else if (key_eq(key, klen, "pages")) {
            font->pages = parsed;
        }
    }

    if (!got_lh || !got_base || !got_sw || !got_sh)
        return false;
    if (font->line_height <= 0 || font->base < 0 || font->scale_w <= 0 || font->scale_h <= 0
        || font->pages != 1)
        return false;
    state->has_common = true;
    return true;
}

static bool parse_page_line(
    const char *cursor, const char *end, BoatBmFont *font, ParseState *state)
{
    if (!state->has_common || state->has_page)
        return false;
    bool got_id = false;
    bool got_file = false;
    int id = -1;

    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len)) {
            if (cursor != end || memchr(prev, '"', (size_t)(end - prev)) != NULL)
                return false;
            break;
        }
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        if (key_eq(key, klen, "id")) {
            if (!parse_int_exact(val, vlen, &id))
                return false;
            got_id = true;
        } else if (key_eq(key, klen, "file")) {
            if (vlen == 0
                || !copy_string_field(font->page_file, sizeof(font->page_file), val, vlen))
                return false;
            got_file = true;
        }
    }
    if (!got_id || !got_file || id != 0)
        return false;
    state->has_page = true;
    return true;
}

static bool parse_chars_line(
    const char *cursor, const char *end, BoatBmFont *font, ParseState *state)
{
    if (!state->has_common || !state->has_page || state->has_chars)
        return false;
    bool got_count = false;
    int count = 0;

    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len)) {
            if (cursor != end || memchr(prev, '"', (size_t)(end - prev)) != NULL)
                return false;
            break;
        }
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        if (key_eq(key, klen, "count")) {
            if (!parse_int_exact(val, vlen, &count))
                return false;
            got_count = true;
        }
    }
    if (!got_count || count <= 0 || count > BOAT_BMFONT_MAX_GLYPHS)
        return false;

    font->glyphs = calloc((size_t)count, sizeof(BoatBmGlyph));
    if (!font->glyphs)
        return false;
    font->glyph_count = (size_t)count;
    state->declared_chars = (size_t)count;
    state->has_chars = true;
    return true;
}

static bool parse_char_line(
    const char *cursor, const char *end, BoatBmFont *font, ParseState *state)
{
    if (!state->has_chars || state->seen_chars >= state->declared_chars)
        return false;
    BoatBmGlyph g = { .chnl = 15 };
    unsigned mask = 0;
    int id = -1;

    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len)) {
            if (cursor != end || memchr(prev, '"', (size_t)(end - prev)) != NULL)
                return false;
            break;
        }
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        int parsed = 0;
        if (!parse_int_exact(val, vlen, &parsed))
            return false;
        if (key_eq(key, klen, "id")) {
            id = parsed;
            mask |= 1u << 0;
        } else if (key_eq(key, klen, "x")) {
            g.x = parsed;
            mask |= 1u << 1;
        } else if (key_eq(key, klen, "y")) {
            g.y = parsed;
            mask |= 1u << 2;
        } else if (key_eq(key, klen, "width")) {
            g.width = parsed;
            mask |= 1u << 3;
        } else if (key_eq(key, klen, "height")) {
            g.height = parsed;
            mask |= 1u << 4;
        } else if (key_eq(key, klen, "xoffset")) {
            g.xoffset = parsed;
            mask |= 1u << 5;
        } else if (key_eq(key, klen, "yoffset")) {
            g.yoffset = parsed;
            mask |= 1u << 6;
        } else if (key_eq(key, klen, "xadvance")) {
            g.xadvance = parsed;
            mask |= 1u << 7;
        } else if (key_eq(key, klen, "page")) {
            g.page = parsed;
        } else if (key_eq(key, klen, "chnl")) {
            g.chnl = parsed;
        }
    }

    if (mask != 0xFFu || id < 0)
        return false;
    if (g.x < 0 || g.y < 0 || g.width < 0 || g.height < 0 || g.xadvance < 0 || g.page != 0)
        return false;
    if (g.x + g.width > font->scale_w || g.y + g.height > font->scale_h)
        return false;

    g.id = (uint32_t)id;
    font->glyphs[state->seen_chars++] = g;
    return true;
}

static bool parse_kernings_line(
    const char *cursor, const char *end, BoatBmFont *font, ParseState *state)
{
    if (!state->has_chars || state->seen_chars != state->declared_chars || state->has_kernings)
        return false;
    bool got_count = false;
    int count = 0;

    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len)) {
            if (cursor != end || memchr(prev, '"', (size_t)(end - prev)) != NULL)
                return false;
            break;
        }
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        if (key_eq(key, klen, "count")) {
            if (!parse_int_exact(val, vlen, &count))
                return false;
            got_count = true;
        }
    }
    if (!got_count || count < 0 || count > BOAT_BMFONT_MAX_KERNINGS)
        return false;

    if (count > 0) {
        font->kernings = calloc((size_t)count, sizeof(BoatBmKerning));
        if (!font->kernings)
            return false;
    }
    font->kerning_count = (size_t)count;
    state->declared_kernings = (size_t)count;
    state->has_kernings = true;
    return true;
}

static bool parse_kerning_line(
    const char *cursor, const char *end, BoatBmFont *font, ParseState *state)
{
    if (!state->has_kernings || state->seen_kernings >= state->declared_kernings)
        return false;
    int first = -1;
    int second = -1;
    int amount = 0;
    unsigned mask = 0;

    const char *tok = NULL;
    size_t tok_len = 0;
    while (cursor < end) {
        const char *prev = cursor;
        if (!next_token(&cursor, end, &tok, &tok_len)) {
            if (cursor != end || memchr(prev, '"', (size_t)(end - prev)) != NULL)
                return false;
            break;
        }
        const char *key = NULL;
        const char *val = NULL;
        size_t klen = 0;
        size_t vlen = 0;
        if (!split_kv(tok, tok_len, &key, &klen, &val, &vlen))
            return false;
        int parsed = 0;
        if (!parse_int_exact(val, vlen, &parsed))
            return false;
        if (key_eq(key, klen, "first")) {
            first = parsed;
            mask |= 1u << 0;
        } else if (key_eq(key, klen, "second")) {
            second = parsed;
            mask |= 1u << 1;
        } else if (key_eq(key, klen, "amount")) {
            amount = parsed;
            mask |= 1u << 2;
        }
    }

    if (mask != 0x07u || first < 0 || second < 0)
        return false;
    font->kernings[state->seen_kernings++] = (BoatBmKerning) {
        .first = (uint32_t)first, .second = (uint32_t)second, .amount = amount
    };
    return true;
}

static int compare_glyph(const void *a, const void *b)
{
    const BoatBmGlyph *ga = (const BoatBmGlyph *)a;
    const BoatBmGlyph *gb = (const BoatBmGlyph *)b;
    return (ga->id > gb->id) - (ga->id < gb->id);
}

static int compare_kerning(const void *a, const void *b)
{
    const BoatBmKerning *ka = (const BoatBmKerning *)a;
    const BoatBmKerning *kb = (const BoatBmKerning *)b;
    if (ka->first != kb->first)
        return (ka->first > kb->first) - (ka->first < kb->first);
    return (ka->second > kb->second) - (ka->second < kb->second);
}

bool boat_bmfont_parse(const char *bytes, size_t size, BoatBmFont *out)
{
    if (!out)
        return false;
    *out = (BoatBmFont) { 0 };
    if (!bytes || size == 0 || size > BOAT_BMFONT_MAX_FILE_BYTES)
        return false;
    if (memchr(bytes, '\0', size) != NULL)
        return false;

    out->owns_data = true;
    ParseState state = { 0 };
    const char *p = bytes;
    const char *end = bytes + size;

    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *line_end = nl ? nl : end;
        if (line_end > p && line_end[-1] == '\r')
            --line_end;

        const char *cursor = p;
        const char *tag = NULL;
        size_t tag_len = 0;
        if (next_token(&cursor, line_end, &tag, &tag_len)) {
            bool line_ok = false;
            if (key_eq(tag, tag_len, "info"))
                line_ok = parse_info_line(cursor, line_end, out);
            else if (key_eq(tag, tag_len, "common"))
                line_ok = parse_common_line(cursor, line_end, out, &state);
            else if (key_eq(tag, tag_len, "page"))
                line_ok = parse_page_line(cursor, line_end, out, &state);
            else if (key_eq(tag, tag_len, "chars"))
                line_ok = parse_chars_line(cursor, line_end, out, &state);
            else if (key_eq(tag, tag_len, "char"))
                line_ok = parse_char_line(cursor, line_end, out, &state);
            else if (key_eq(tag, tag_len, "kernings"))
                line_ok = parse_kernings_line(cursor, line_end, out, &state);
            else if (key_eq(tag, tag_len, "kerning"))
                line_ok = parse_kerning_line(cursor, line_end, out, &state);
            if (!line_ok) {
                boat_bmfont_free(out);
                return false;
            }
        }
        p = nl ? nl + 1 : end;
    }

    if (!state.has_common || !state.has_page || !state.has_chars
        || state.seen_chars != state.declared_chars) {
        boat_bmfont_free(out);
        return false;
    }
    if (state.has_kernings && state.seen_kernings != state.declared_kernings) {
        boat_bmfont_free(out);
        return false;
    }

    qsort(out->glyphs, out->glyph_count, sizeof(BoatBmGlyph), compare_glyph);
    for (size_t i = 1; i < out->glyph_count; ++i) {
        if (out->glyphs[i].id == out->glyphs[i - 1u].id) {
            boat_bmfont_free(out);
            return false;
        }
    }
    if (out->kerning_count > 1u)
        qsort(out->kernings, out->kerning_count, sizeof(BoatBmKerning), compare_kerning);
    return true;
}

bool boat_bmfont_load_file(const char *path, BoatBmFont *out)
{
    if (!out)
        return false;
    *out = (BoatBmFont) { 0 };
    if (!path || !path[0])
        return false;

    FILE *file = fopen(path, "rb");
    if (!file)
        return false;

    char *buffer = malloc(BOAT_BMFONT_MAX_FILE_BYTES + 1u);
    if (!buffer) {
        fclose(file);
        return false;
    }
    size_t read = fread(buffer, 1u, BOAT_BMFONT_MAX_FILE_BYTES + 1u, file);
    bool err = ferror(file) != 0;
    fclose(file);

    bool ok = !err && read > 0 && read <= BOAT_BMFONT_MAX_FILE_BYTES
        && boat_bmfont_parse(buffer, read, out);
    free(buffer);
    return ok;
}

void boat_bmfont_free(BoatBmFont *font)
{
    if (!font)
        return;
    if (font->owns_data) {
        free(font->glyphs);
        free(font->kernings);
    }
    *font = (BoatBmFont) { 0 };
}

const BoatBmGlyph *boat_bmfont_find_glyph(const BoatBmFont *font, uint32_t codepoint)
{
    if (!font || !font->glyphs || font->glyph_count == 0)
        return NULL;
    size_t lo = 0;
    size_t hi = font->glyph_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        uint32_t id = font->glyphs[mid].id;
        if (id == codepoint)
            return &font->glyphs[mid];
        if (id < codepoint)
            lo = mid + 1u;
        else
            hi = mid;
    }
    return NULL;
}

int boat_bmfont_kerning(const BoatBmFont *font, uint32_t first, uint32_t second)
{
    if (!font || !font->kernings || font->kerning_count == 0)
        return 0;
    size_t lo = 0;
    size_t hi = font->kerning_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        const BoatBmKerning *k = &font->kernings[mid];
        if (k->first == first && k->second == second)
            return k->amount;
        if (k->first < first || (k->first == first && k->second < second))
            lo = mid + 1u;
        else
            hi = mid;
    }
    return 0;
}

static uint32_t next_utf8(const char **cursor)
{
    const unsigned char *s = (const unsigned char *)*cursor;
    unsigned char b0 = s[0];
    if (b0 < 0x80u) {
        *cursor += 1;
        return b0;
    }
    if ((b0 & 0xE0u) == 0xC0u && (s[1] & 0xC0u) == 0x80u) {
        *cursor += 2;
        uint32_t cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
        return cp >= 0x80u ? cp : (uint32_t)'?';
    }
    if ((b0 & 0xF0u) == 0xE0u && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u) {
        *cursor += 3;
        uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6)
            | (uint32_t)(s[2] & 0x3Fu);
        return cp >= 0x800u ? cp : (uint32_t)'?';
    }
    if ((b0 & 0xF8u) == 0xF0u && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u
        && (s[3] & 0xC0u) == 0x80u) {
        *cursor += 4;
        uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(s[1] & 0x3Fu) << 12)
            | ((uint32_t)(s[2] & 0x3Fu) << 6) | (uint32_t)(s[3] & 0x3Fu);
        return cp >= 0x10000u && cp <= 0x10FFFFu ? cp : (uint32_t)'?';
    }
    *cursor += 1;
    return (uint32_t)'?';
}

BoatBmMeasure boat_bmfont_measure_text(
    const BoatBmFont *font, const char *text, int scale, int spacing)
{
    BoatBmMeasure m = { 0 };
    if (!font || !text || !text[0] || scale <= 0)
        return m;

    const BoatBmGlyph *qmark = boat_bmfont_find_glyph(font, (uint32_t)'?');
    const BoatBmGlyph *space = boat_bmfont_find_glyph(font, (uint32_t)' ');

    int line_w = 0;
    int max_w = 0;
    int line_chars = 0;
    int max_chars = 0;
    int lines = 1;
    uint32_t prev = 0;

    const char *p = text;
    while (*p != '\0') {
        uint32_t cp = next_utf8(&p);
        if (cp == (uint32_t)'\n') {
            if (line_w > max_w)
                max_w = line_w;
            if (line_chars > max_chars)
                max_chars = line_chars;
            line_w = 0;
            line_chars = 0;
            prev = 0;
            ++lines;
            continue;
        }
        const BoatBmGlyph *g = boat_bmfont_find_glyph(font, cp);
        if (!g)
            g = qmark ? qmark : space;
        if (g) {
            if (prev != 0 && font->kerning_count > 0)
                line_w += boat_bmfont_kerning(font, prev, g->id);
            line_w += g->xadvance > 0 ? g->xadvance : (g->width + g->xoffset);
            prev = g->id;
        }
        ++line_chars;
    }

    if (line_w > max_w)
        max_w = line_w;
    if (line_chars > max_chars)
        max_chars = line_chars;

    m.width = max_w * scale + (max_chars > 1 ? (max_chars - 1) * spacing : 0);
    m.height = font->line_height * scale * lines;
    m.lines = lines;
    return m;
}

int boat_bmfont_text_width(const BoatBmFont *font, const char *text, int scale)
{
    return boat_bmfont_measure_text(font, text, scale, 0).width;
}

int boat_bmfont_cap_top(const BoatBmFont *font)
{
    const BoatBmGlyph *cap = boat_bmfont_find_glyph(font, (uint32_t)'A');
    return cap ? cap->yoffset : 0;
}

// Crisp 5x7 ASCII bitmap glyphs for codepoints 32..126 (7 rows, bits 4..0 left-to-right).
static const uint8_t fallback_bits[95][7] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // ' '
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 }, // '!'
    { 0x0A, 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00 }, // '"'
    { 0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A }, // '#'
    { 0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04 }, // '$'
    { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 }, // '%'
    { 0x08, 0x14, 0x14, 0x08, 0x15, 0x12, 0x0D }, // '&'
    { 0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 }, // '''
    { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 }, // '('
    { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 }, // ')'
    { 0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00 }, // '*'
    { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 }, // '+'
    { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 }, // ','
    { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 }, // '-'
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C }, // '.'
    { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 }, // '/'
    { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E }, // '0'
    { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E }, // '1'
    { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F }, // '2'
    { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E }, // '3'
    { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 }, // '4'
    { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E }, // '5'
    { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E }, // '6'
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 }, // '7'
    { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E }, // '8'
    { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C }, // '9'
    { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 }, // ':'
    { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08 }, // ';'
    { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02 }, // '<'
    { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00 }, // '='
    { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08 }, // '>'
    { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 }, // '?'
    { 0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E }, // '@'
    { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 }, // 'A'
    { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E }, // 'B'
    { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E }, // 'C'
    { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C }, // 'D'
    { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F }, // 'E'
    { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 }, // 'F'
    { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F }, // 'G'
    { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 }, // 'H'
    { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E }, // 'I'
    { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C }, // 'J'
    { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 }, // 'K'
    { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F }, // 'L'
    { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 }, // 'M'
    { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 }, // 'N'
    { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E }, // 'O'
    { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 }, // 'P'
    { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D }, // 'Q'
    { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 }, // 'R'
    { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E }, // 'S'
    { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }, // 'T'
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E }, // 'U'
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 }, // 'V'
    { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 }, // 'W'
    { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 }, // 'X'
    { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 }, // 'Y'
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F }, // 'Z'
    { 0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E }, // '['
    { 0x10, 0x10, 0x08, 0x04, 0x02, 0x01, 0x01 }, // '\'
    { 0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E }, // ']'
    { 0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00 }, // '^'
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F }, // '_'
    { 0x08, 0x04, 0x02, 0x00, 0x00, 0x00, 0x00 }, // '`'
    { 0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F }, // 'a'
    { 0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E }, // 'b'
    { 0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E }, // 'c'
    { 0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F }, // 'd'
    { 0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E }, // 'e'
    { 0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08 }, // 'f'
    { 0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x0E }, // 'g'
    { 0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11 }, // 'h'
    { 0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E }, // 'i'
    { 0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C }, // 'j'
    { 0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12 }, // 'k'
    { 0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E }, // 'l'
    { 0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11 }, // 'm'
    { 0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11 }, // 'n'
    { 0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E }, // 'o'
    { 0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10 }, // 'p'
    { 0x00, 0x00, 0x0D, 0x13, 0x0F, 0x01, 0x01 }, // 'q'
    { 0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10 }, // 'r'
    { 0x00, 0x00, 0x0E, 0x10, 0x0E, 0x01, 0x1E }, // 's'
    { 0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06 }, // 't'
    { 0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D }, // 'u'
    { 0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04 }, // 'v'
    { 0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A }, // 'w'
    { 0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11 }, // 'x'
    { 0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E }, // 'y'
    { 0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F }, // 'z'
    { 0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02 }, // '{'
    { 0x04, 0x04, 0x04, 0x00, 0x04, 0x04, 0x04 }, // '|'
    { 0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08 }, // '}'
    { 0x08, 0x15, 0x02, 0x00, 0x00, 0x00, 0x00 }, // '~'
};

static BoatBmGlyph fallback_glyphs[95];
static BoatBmFont fallback_font;
static bool fallback_ready;

const BoatBmFont *boat_bmfont_fallback(void)
{
    if (!fallback_ready) {
        for (int i = 0; i < 95; ++i) {
            fallback_glyphs[i] = (BoatBmGlyph) {
                .id = (uint32_t)(32 + i),
                .x = (i % 16) * 6,
                .y = (i / 16) * 8,
                .width = 5,
                .height = 7,
                .xoffset = 0,
                .yoffset = 0,
                .xadvance = 6,
                .page = 0,
                .chnl = 15,
            };
        }
        fallback_font = (BoatBmFont) {
            .face = "fallback-5x7",
            .size = 8,
            .line_height = 8,
            .base = 7,
            .scale_w = 96,
            .scale_h = 48,
            .pages = 1,
            .page_file = "",
            .glyphs = fallback_glyphs,
            .glyph_count = 95,
            .kernings = NULL,
            .kerning_count = 0,
            .owns_data = false,
        };
        fallback_ready = true;
    }
    return &fallback_font;
}

bool boat_bmfont_fallback_glyph_pixel(uint32_t codepoint, int x, int y)
{
    if (codepoint < 32u || codepoint > 126u || x < 0 || x >= 5 || y < 0 || y >= 7)
        return false;
    return (fallback_bits[codepoint - 32u][y] & (uint8_t)(0x10u >> x)) != 0;
}

bool boat_bmfont_fallback_atlas(BoatImage *out)
{
    if (!out)
        return false;
    const BoatBmFont *font = boat_bmfont_fallback();
    if (!boat_image_alloc(out, font->scale_w, font->scale_h))
        return false;
    for (int i = 0; i < 95; ++i) {
        const BoatBmGlyph *g = &font->glyphs[i];
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 5; ++x) {
                if (!boat_bmfont_fallback_glyph_pixel(g->id, x, y))
                    continue;
                size_t idx = ((size_t)(g->y + y) * (size_t)out->width + (size_t)(g->x + x)) * 4u;
                out->pixels[idx + 0u] = 255u;
                out->pixels[idx + 1u] = 255u;
                out->pixels[idx + 2u] = 255u;
                out->pixels[idx + 3u] = 255u;
            }
        }
    }
    return true;
}
