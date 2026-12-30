#include "plugins/boat_plugin_texts.h"

#include "core/boat_text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name, *line;
    const char *other; // The same in the chosen language, or NULL.
    unsigned most; // Bytes that a line may have here.
    unsigned blanks; // Bit N: it has {N}.
    int number; // Of its line in the file.
} Line;

struct BoatPluginTexts {
    char language[3]; // Of the lines that are shown.
    unsigned refs, count, missing;
    Line *lines; // By name.
    char *first, *other; // The files, cut up.
};

static bool wrong(
    BoatPluginDiagnostic *d, const char *language, int line, const char *name, const char *message)
{
    if (d) {
        *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_SCHEMA, .line = line };
        snprintf(d->file, sizeof(d->file), "texts/%s.txt", language);
        snprintf(d->field, sizeof(d->field), "%s", name);
        snprintf(d->message, sizeof(d->message), "%s", message);
    }
    return false;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(((const Line *)a)->name, ((const Line *)b)->name);
}

static bool name_valid(const char *s)
{
    if (!(*s >= 'a' && *s <= 'z') || strlen(s) >= BOAT_PLUGIN_TEXT_NAME)
        return false;
    for (; *s; ++s)
        if (!(*s >= 'a' && *s <= 'z') && !(*s >= '0' && *s <= '9') && *s != '_' && *s != '.')
            return false;
    return true;
}

// The blanks {1} to {9} of LINE as bits, or 0 with *BAD for any other brace.
static unsigned blanks(const char *line, bool *bad)
{
    unsigned found = 0;
    *bad = false;
    for (const char *p = line; *p; ++p) {
        if (*p == '}') {
            *bad = true;
        } else if (*p == '{') {
            if (p[1] < '1' || p[1] > '9' || p[2] != '}') {
                *bad = true;
                return 0;
            }
            found |= 1u << (p[1] - '0');
            p += 2;
        }
    }
    return *bad ? 0 : found;
}

static char *trim(char *s)
{
    while (*s == ' ')
        ++s;
    size_t n = strlen(s);
    while (n && s[n - 1] == ' ')
        s[--n] = 0;
    return s;
}

// Take the "[N]" that ends S off it into *MOST, if there is one. False when it is no such thing.
static bool limit(char *s, unsigned *most)
{
    char *open = strchr(s, '[');
    if (!open)
        return true;
    char *end = NULL;
    const unsigned long value = open[1] >= '1' && open[1] <= '9' ? strtoul(open + 1, &end, 10) : 0;
    if (!value || value >= BOAT_PLUGIN_TEXT_LINE || strcmp(end, "]"))
        return false;
    *most = (unsigned)value;
    *open = 0;
    return true;
}

// Cut BYTES, a copy of FILE with a terminator, into LINES by name.
static bool cut(const BoatPluginTextFile *file, char *bytes, Line **lines, unsigned *count,
    BoatPluginDiagnostic *d)
{
    static const char what[] = "a limit is [1] to [255], in bytes";
    const char *language = file->language;
    unsigned rows = 1, most = BOAT_PLUGIN_TEXT_LINE - 1;
    for (size_t i = 0; i < file->size; ++i) {
        if (!bytes[i])
            return wrong(d, language, (int)rows, "", "has a zero byte");
        rows += bytes[i] == '\n';
    }
    *lines = calloc(rows, sizeof(**lines));
    if (!*lines)
        return wrong(d, language, 0, "", "not enough memory for the texts");
    int number = 0;
    for (char *at = bytes, *next; at; at = next) {
        ++number;
        next = strchr(at, '\n');
        if (next)
            *next++ = 0;
        size_t size = strlen(at);
        if (size && at[size - 1] == '\r')
            at[size - 1] = 0;
        at = trim(at);
        if (!*at || *at == '#')
            continue;
        if (*at == '[') {
            if (!limit(at, &most))
                return wrong(d, language, number, "", what);
            continue;
        }
        char *equals = strchr(at, '=');
        if (!equals)
            return wrong(d, language, number, "",
                "is not NAME = TEXT, NAME [LIMIT] = TEXT, [LIMIT] or # a remark");
        *equals = 0;
        Line line = { .name = trim(at), .line = trim(equals + 1), .number = number, .most = most };
        if (!limit(at, &line.most))
            return wrong(d, language, number, "", what);
        line.name = trim(at);
        if (!name_valid(line.name))
            return wrong(d, language, number, "",
                "a name has a-z, 0-9, '_' and '.', starts with a letter and is at most 63 long");
        if (!*line.line)
            return wrong(d, language, number, line.name, "has no text");
        if (!boat_text_printable(line.line, strlen(line.line), true))
            return wrong(d, language, number, line.name,
                "is not printable ASCII and the letters of Latin-1 in UTF-8");
        bool bad;
        line.blanks = blanks(line.line, &bad);
        if (bad)
            return wrong(d, language, number, line.name, "has a brace that is not {1} to {9}");
        (*lines)[(*count)++] = line;
    }
    qsort(*lines, *count, sizeof(**lines), by_name);
    for (unsigned i = 1; i < *count; ++i)
        if (!strcmp((*lines)[i].name, (*lines)[i - 1].name))
            return wrong(d, language, (*lines)[i].number, (*lines)[i].name, "is there twice");
    return true;
}

static bool fits(const char *language, const Line *line, unsigned most, BoatPluginDiagnostic *d)
{
    char message[96];
    const size_t size = strlen(line->line);
    if (size <= most)
        return true;
    snprintf(message, sizeof(message), "is %u bytes and may be %u; a letter such as \xc3\xa5 is 2",
        (unsigned)size, most);
    return wrong(d, language, line->number, line->name, message);
}

static char *copy(const BoatPluginTextFile *file)
{
    char *bytes = file->size <= BOAT_PLUGIN_TEXTS_BYTES ? malloc(file->size + 1) : NULL;
    if (bytes) {
        memcpy(bytes, file->bytes, file->size);
        bytes[file->size] = 0;
    }
    return bytes;
}

static bool parse(BoatPluginTexts *t, const BoatPluginTextFile *first,
    const BoatPluginTextFile *other, BoatPluginDiagnostic *d)
{
    if (!(t->first = copy(first)))
        return wrong(d, first->language, 0, "", "is too large");
    if (!cut(first, t->first, &t->lines, &t->count, d))
        return false;
    for (unsigned i = 0; i < t->count; ++i)
        if (!fits(first->language, &t->lines[i], t->lines[i].most, d))
            return false;
    if (!other)
        return true;
    if (!(t->other = copy(other)))
        return wrong(d, other->language, 0, "", "is too large");
    Line *lines = NULL;
    unsigned count = 0;
    bool ok = cut(other, t->other, &lines, &count, d);
    for (unsigned i = 0; ok && i < count; ++i) {
        Line *same = bsearch(&lines[i], t->lines, t->count, sizeof(*t->lines), by_name);
        if (!same)
            ok = wrong(d, other->language, lines[i].number, lines[i].name,
                "is not a line of the first language");
        else if (lines[i].blanks & ~same->blanks)
            ok = wrong(d, other->language, lines[i].number, lines[i].name,
                "has a {N} that the first language's line has not");
        else if ((ok = fits(other->language, &lines[i], same->most, d)))
            same->other = lines[i].line;
    }
    t->missing = t->count - count;
    free(lines);
    return ok;
}

BoatPluginTexts *boat_plugin_texts_create(const BoatPluginTextFile *first,
    const BoatPluginTextFile *other, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginTexts *t = calloc(1, sizeof(*t));
    if (!t) {
        wrong(diagnostic, first->language, 0, "", "not enough memory for the texts");
        return NULL;
    }
    t->refs = 1;
    snprintf(t->language, sizeof(t->language), "%s", (other ? other : first)->language);
    if (!parse(t, first, other, diagnostic)) {
        boat_plugin_texts_release(t);
        return NULL;
    }
    return t;
}

const char *boat_plugin_texts_language(const BoatPluginTexts *texts) { return texts->language; }

void boat_plugin_texts_retain(BoatPluginTexts *texts)
{
    if (texts)
        ++texts->refs;
}

void boat_plugin_texts_release(BoatPluginTexts *texts)
{
    if (!texts || --texts->refs)
        return;
    free(texts->lines);
    free(texts->first);
    free(texts->other);
    free(texts);
}

const char *boat_plugin_texts_line(const BoatPluginTexts *texts, const char *name, bool original)
{
    const Line wanted = { .name = name };
    const Line *line = texts && texts->count
        ? bsearch(&wanted, texts->lines, texts->count, sizeof(*texts->lines), by_name)
        : NULL;
    return !line ? NULL : line->other && !original ? line->other : line->line;
}

unsigned boat_plugin_texts_count(const BoatPluginTexts *texts, unsigned *missing)
{
    if (missing)
        *missing = texts ? texts->missing : 0;
    return texts ? texts->count : 0;
}
