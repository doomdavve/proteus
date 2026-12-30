#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L // stat under strict C17.
#endif
#include "scenery/boat_world_pack.h"

#include "core/boat_clock.h"
#include "core/boat_text.h"
#include "core/saltvik.h"
#include "core/waterfront_flock.h"
#include "core/waterfront_route.h"
#include "scenery/boat_ambient.h"
#include "scenery/boat_inflate.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_sha256.h"
#include "scenery/boat_terrain.h"
#include "scenery/boat_water_atlas.h"
#include "scenery/boat_world_check.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

// The format, as tools/world_pack.py states it. Both apply their rules in the same order, so a
// damaged pack gets the same name from either.
enum {
    HEADER = 96,
    ENTRY = 32,
    HASH_AT = 64,
    SCENERY_HEADER = 32,
    SCENERY_MAGIC = 0x4E435350,
    MOST_VERTICES = 800000,
    MOST_TRIANGLES = 800000,
    GROUND_SIDE = 1250,
    LIFE_FLAGS = 31,
    RESIDENT_POINTS = 24
};
enum { BERTHS = 1, TRAFFIC = 2, FISHING = 4, SERVICES = 8, GULLS = 16 };
static const double EXTENT = 20000, SPAN = 64, TURN = 6.28318531, HALF_TURN = 3.141592653589793,
                    DAY = 86400, TICKS = 4294967295.0;

typedef enum {
    WRLD,
    SCEN,
    DECK,
    GRND,
    PLAC,
    STRT,
    BRTH,
    MOOR,
    ROUT,
    RPNT,
    RSTP,
    RPCE,
    VESL,
    SERV,
    FLOK,
    FCUE,
    WIND,
    LANT,
    RESD,
    PROP,
    SECTIONS
} SectionId;

// A record's fields in order: A, N and P are text of 24, 32 and 20 bytes; f and d floats; b four
// bytes (u8 x 4 or a colour), I a u32, Q a u64 and H a u16. SCEN is bytes.
#define LOOK "fffbbbP"
#define F6 "ffffff"
#define F72 F6 F6 F6 F6 F6 F6 F6 F6 F6 F6 F6 F6
static const struct {
    char tag[5];
    const char *fields;
    uint32_t stride, least, most;
} sections[SECTIONS] = {
    [WRLD] = { "WRLD", "AIIfffIIIfffI", 72, 1, 1 },
    [SCEN] = { "SCEN", "", 1, 1, BOAT_WORLD_PACK_BYTES },
    [DECK] = { "DECK", "fffffffffb", 40, 0, BOAT_WORLD_DECK_TRIANGLES },
    [GRND] = { "GRND", "H", 2, 4, GROUND_SIDE * GROUND_SIDE },
    [PLAC] = { "PLAC", "Nfff", 44, 1, BOAT_WORLD_PLACES },
    [STRT] = { "STRT", "Nfff", 44, 0, 32 },
    [BRTH] = { "BRTH", "Abfff" LOOK, 84, 0, BOAT_SCENE_BERTHS },
    [MOOR] = { "MOOR", F6, 24, 0, BOAT_SCENE_BERTHS },
    [ROUT] = { "ROUT", "AbfffdIIII", 64, 0, WATERFRONT_ROUTE_ACTORS },
    [RPNT] = { "RPNT", "fff", 12, 0, WATERFRONT_ROUTE_ACTORS * WATERFRONT_ROUTE_POINT_CAPACITY },
    [RSTP] = { "RSTP", "AIf", 32, 0, WATERFRONT_ROUTE_ACTORS * WATERFRONT_ROUTE_STOPS },
    [RPCE] = { "RPCE", "IIdddddQdddQ", 88, 0, WATERFRONT_ROUTE_ACTORS * BOAT_ROUTE_PATH_PIECES },
    [VESL] = { "VESL", "Ab" LOOK, 72, 0, BOAT_SCENE_VESSELS },
    [SERV] = { "SERV", "AAAAIIIIIIAAAIII", 204, 0, BOAT_SCENE_SERVICES },
    [FLOK] = { "FLOK", "AbffIIffffIII", 72, 0, WATERFRONT_FLOCKS },
    [FCUE] = { "FCUE", "IIIIf", 20, 0, WATERFRONT_FLOCKS * WATERFRONT_FLOCK_CUES },
    [WIND] = { "WIND", F6 "ffI", 36, 0, 8192 },
    [LANT] = { "LANT", "ffff", 16, 0, 64 },
    [RESD] = { "RESD", F6 "ffbfII" F72, 336, 0, 256 },
    [PROP] = { "PROP", "IfffffbbI", 36, 0, 512 },
};

// The record layouts above are read into these C types; a changed limit must change the format.
_Static_assert(BOAT_SCENE_TEXT == 24 && WATERFRONT_ROUTE_TEXT == 24 && WATERFRONT_FLOCK_TEXT == 24
        && BOAT_MODEL_NAME_BYTES >= 17 && BOAT_WORLD_PLACES == 32 && BOAT_SCENE_BERTHS == 128
        && WATERFRONT_ROUTE_ACTORS == 8 && WATERFRONT_ROUTE_POINT_CAPACITY == 32
        && WATERFRONT_ROUTE_STOPS == 8 && BOAT_ROUTE_PATH_PIECES == 96 && BOAT_SCENE_VESSELS == 6
        && BOAT_SCENE_SERVICES == 8 && BOAT_SERVICE_MAX_STOPS == 4 && WATERFRONT_FLOCKS == 4
        && WATERFRONT_FLOCK_CUES == 16 && WATERFRONT_FLOCK_BIRDS == 8
        && BOAT_WORLD_DECK_TRIANGLES == 1024 && BOAT_SCENE_VERSION == 3,
    "World pack version 1 limits");
_Static_assert(sizeof(float) == 4 && sizeof(double) == 8 && sizeof(BoatVec3) == 12
        && sizeof(Triangle3D) == 16 && sizeof(BoatColor) == 4,
    "World pack field sizes");

typedef struct {
    const unsigned char *bytes;
    size_t size;
    struct {
        size_t offset;
        uint32_t count;
    } at[SECTIONS];
    uint32_t life_flags;
    // Where the next refusal is: the section and byte of the record being read.
    const char *tag;
    uint64_t offset;
    BoatWorldPackFailure *failure;
    BoatWork work;
} Reader;

static bool refuse(Reader *r, BoatWorldPackStage stage, const char *rule, const char *format, ...)
{
    BoatWorldPackFailure *f = r->failure;
    if (!f)
        return false;
    *f = (BoatWorldPackFailure) { .stage = stage, .offset = r->offset, .work = r->work.used };
    snprintf(f->rule, sizeof(f->rule), "%s", rule);
    snprintf(f->tag, sizeof(f->tag), "%s", r->tag ? r->tag : "");
    va_list args;
    va_start(args, format);
    vsnprintf(f->text, sizeof(f->text), format, args);
    va_end(args);
    return false;
}

// The budget is over: name the step and item that asked for more, where the reader is.
static bool over_budget(Reader *r)
{
    return refuse(r, BOAT_WORLD_PACK_BUDGET, r->work.stage,
        "[%s] needs more than %llu units of work", r->work.item, (unsigned long long)r->work.limit);
}

// Return false from the caller, naming RULE, unless TEST holds.
#define REQUIRE(test, rule, ...)                                                                   \
    do {                                                                                           \
        if (!(test))                                                                               \
            return refuse(r, BOAT_WORLD_PACK_FORMAT, rule, __VA_ARGS__);                           \
    } while (0)

// ---------------------------------------------------------------------------------------------
// Fields, read from bytes whose extent was checked.

static uint32_t u32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t u64(const unsigned char *p) { return u32(p) | (uint64_t)u32(p + 4) << 32; }

static float f32(const unsigned char *p)
{
    uint32_t bits = u32(p);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static double f64(const unsigned char *p)
{
    uint64_t bits = u64(p);
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static BoatVec2 vec2(const unsigned char *p) { return (BoatVec2) { f32(p), f32(p + 4) }; }
static BoatVec3 vec3(const unsigned char *p)
{
    return (BoatVec3) { f32(p), f32(p + 4), f32(p + 8) };
}
static BoatColor color(const unsigned char *p) { return (BoatColor) { p[0], p[1], p[2], p[3] }; }
static const char *text(const unsigned char *p) { return (const char *)p; }

static uint32_t count(const Reader *r, SectionId id) { return r->at[id].count; }

// Record N of section ID, which later refusals name.
static const unsigned char *record(Reader *r, SectionId id, size_t n)
{
    r->tag = sections[id].tag;
    r->offset = r->at[id].offset + n * sections[id].stride;
    return r->bytes + r->offset;
}

// ---------------------------------------------------------------------------------------------
// Header, table, text and finite numbers.

static bool text_valid(const unsigned char *p, size_t size, bool letters)
{
    size_t n = 0;
    while (n < size && p[n])
        ++n;
    if (n == size)
        return false;
    for (size_t i = n; i < size; ++i)
        if (p[i])
            return false;
    return boat_text_printable((const char *)p, n, letters);
}

static bool read_fields(Reader *r, SectionId id, size_t n)
{
    const unsigned char *p = record(r, id, n);
    for (const char *field = sections[id].fields; *field; ++field) {
        size_t size = 4;
        switch (*field) {
        case 'A':
        case 'N':
        case 'P':
            size = *field == 'A' ? 24 : *field == 'N' ? 32 : 20;
            REQUIRE(text_valid(p, size, *field == 'N'), "text",
                "%s[%zu] has text that is not padded and printable", sections[id].tag, n);
            break;
        case 'f':
            REQUIRE(
                isfinite(f32(p)), "finite", "%s[%zu] has a value like that", sections[id].tag, n);
            break;
        case 'd':
            size = 8;
            REQUIRE(
                isfinite(f64(p)), "finite", "%s[%zu] has a value like that", sections[id].tag, n);
            break;
        case 'Q':
            size = 8;
            break;
        default: // I and b; SCEN and GRND hold neither text nor floats and are not read here.
            break;
        }
        p += size;
    }
    return true;
}

static bool zeros(const unsigned char *p, size_t size)
{
    for (size_t i = 0; i < size; ++i)
        if (p[i])
            return false;
    return true;
}

static bool hash_matches(const Reader *r)
{
    static const unsigned char blank[32];
    unsigned char digest[32];
    BoatSha256 sha;
    boat_sha256_init(&sha);
    boat_sha256_add(&sha, r->bytes, HASH_AT);
    boat_sha256_add(&sha, blank, sizeof(blank));
    boat_sha256_add(&sha, r->bytes + HEADER, r->size - HEADER);
    boat_sha256_finish(&sha, digest);
    return memcmp(digest, r->bytes + HASH_AT, sizeof(digest)) == 0;
}

static bool read_section(Reader *r, size_t entry, size_t *at, int *last)
{
    const unsigned char *e = r->bytes + entry;
    r->tag = "";
    r->offset = entry;
    int id = 0;
    while (id < SECTIONS && memcmp(sections[id].tag, e, 4))
        ++id;
    REQUIRE(id < SECTIONS, "section_unknown", "tag %02x %02x %02x %02x", e[0], e[1], e[2], e[3]);
    const char *tag = r->tag = sections[id].tag;
    REQUIRE(id > *last, "section_order", "%s is repeated or out of order", tag);
    *last = id;
    uint32_t stride = u32(e + 8), records = u32(e + 28);
    uint64_t offset = u64(e + 12), length = u64(e + 20);
    REQUIRE(u32(e + 4) == 0, "reserved", "%s has flags", tag);
    REQUIRE(stride == sections[id].stride, "stride", "%s has records of %lu bytes", tag,
        (unsigned long)stride);
    REQUIRE(records >= 1 && records >= sections[id].least && records <= sections[id].most, "count",
        "%s has %lu records", tag, (unsigned long)records);
    // At most 336 x 8192 or the file's limit: no overflow.
    REQUIRE(length == (uint64_t)stride * records, "section_size", "%s is %llu bytes", tag,
        (unsigned long long)length);
    REQUIRE(offset == *at && length <= r->size - *at, "offset", "%s at %llu, not %zu", tag,
        (unsigned long long)offset, *at);
    size_t end = *at + (size_t)length, pad = (8 - end % 8) % 8;
    REQUIRE(pad <= r->size - end, "offset", "%s leaves the file", tag);
    r->offset = end;
    REQUIRE(zeros(r->bytes + end, pad), "padding", "after %s", tag);
    r->at[id].offset = *at;
    r->at[id].count = records;
    *at = end + pad;
    for (size_t n = 0; id != SCEN && id != GRND && n < records; ++n)
        if (!read_fields(r, (SectionId)id, n))
            return false;
    return true;
}

static bool read_container(Reader *r)
{
    static const unsigned char magic[8] = { 'P', 'W', 'L', 'D', '\r', '\n', 0x1A, '\n' };
    const unsigned char *h = r->bytes;
    REQUIRE(
        h && r->size >= HEADER && r->size <= BOAT_WORLD_PACK_BYTES, "size", "%zu bytes", r->size);
    REQUIRE(memcmp(h, magic, sizeof(magic)) == 0, "magic", "not a world pack");
    r->offset = 8;
    REQUIRE(
        u32(h + 8) == 1, "version", "version %lu, this build reads 1", (unsigned long)u32(h + 8));
    r->offset = 12;
    REQUIRE(u32(h + 12) == HEADER && u32(h + 28) == ENTRY, "layout", "header %lu, entries %lu",
        (unsigned long)u32(h + 12), (unsigned long)u32(h + 28));
    r->offset = 16;
    REQUIRE(u64(h + 16) == r->size, "size", "the header says %llu bytes, there are %zu",
        (unsigned long long)u64(h + 16), r->size);
    r->offset = 24;
    uint32_t listed = u32(h + 24);
    REQUIRE(listed >= 1 && listed <= SECTIONS, "section_count", "%lu", (unsigned long)listed);
    r->offset = 32;
    REQUIRE(!(u32(h + 32) & ~1u) && zeros(h + 44, 20) && (u32(h + 36) == 0 || u32(h + 32) & 1),
        "reserved", "header flags or reserved bytes");
    size_t at = HEADER + (size_t)listed * ENTRY;
    REQUIRE(at <= r->size, "size", "the section table leaves the file");
    r->offset = HASH_AT;
    REQUIRE(hash_matches(r), "hash", "the contents do not match the content hash");
    int last = -1;
    for (uint32_t i = 0; i < listed; ++i)
        if (!read_section(r, HEADER + (size_t)i * ENTRY, &at, &last))
            return false;
    r->tag = "";
    r->offset = at;
    REQUIRE(at == r->size, "size", "%zu bytes after the last section", r->size - at);
    r->offset = HEADER;
    for (int id = 0; id < SECTIONS; ++id)
        REQUIRE(!sections[id].least || r->at[id].count, "section_missing", "%s", sections[id].tag);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Scenery.

typedef struct {
    uint32_t vertices, triangles, water, bridge, payload;
} SceneryCounts;

static bool scenery_counts(Reader *r, SceneryCounts *c)
{
    const unsigned char *h = record(r, SCEN, 0);
    uint32_t size = count(r, SCEN);
    REQUIRE(size >= SCENERY_HEADER, "scenery", "no header");
    REQUIRE(u32(h) == SCENERY_MAGIC && u32(h + 4) == 1, "scenery", "not a version 1 scenery pack");
    *c = (SceneryCounts) { u32(h + 8), u32(h + 12), u32(h + 16), u32(h + 20), u32(h + 24) };
    REQUIRE(c->vertices >= 3 && c->vertices <= MOST_VERTICES && c->triangles >= 1
            && c->triangles <= MOST_TRIANGLES && c->water >= 1 && c->water <= c->bridge
            && c->bridge <= c->triangles,
        "scenery_counts", "%lu vertices, %lu triangles, %lu water, %lu before structures",
        (unsigned long)c->vertices, (unsigned long)c->triangles, (unsigned long)c->water,
        (unsigned long)c->bridge);
    REQUIRE(
        c->payload == c->vertices * 12 + c->triangles * 16 && u32(h + 28) == size - SCENERY_HEADER,
        "scenery_size", "payload %lu, stream %lu", (unsigned long)c->payload,
        (unsigned long)u32(h + 28));
    return true;
}

// The span is compared exactly: both ends are floats within 20,000.
static bool wide(const BoatVec3 t[3])
{
    double x = (double)fmaxf(t[0].x, fmaxf(t[1].x, t[2].x)) - fminf(t[0].x, fminf(t[1].x, t[2].x));
    double z = (double)fmaxf(t[0].z, fmaxf(t[1].z, t[2].z)) - fminf(t[0].z, fminf(t[1].z, t[2].z));
    return x > SPAN || z > SPAN;
}

// Inflate C->payload bytes to VERTICES, which TRIANGLES must follow, then store every value again
// from its little-endian bytes.
static bool read_scenery(
    Reader *r, const SceneryCounts *c, BoatVec3 *vertices, Triangle3D *triangles)
{
    const unsigned char *stream = record(r, SCEN, 0) + SCENERY_HEADER;
    unsigned char *payload = (unsigned char *)vertices;
    bool inflated
        = boat_inflate_work(stream, count(r, SCEN) - SCENERY_HEADER, payload, c->payload, &r->work);
    if (boat_work_over(&r->work))
        return over_budget(r);
    REQUIRE(inflated, "scenery_stream", "the stream does not hold exactly the payload");
    bool finite = true, near = true, exists = true;
    for (uint32_t i = 0; i < c->vertices; ++i) {
        BoatVec3 v = vec3(payload + (size_t)i * 12);
        finite = finite && isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
        near = near && fabsf(v.x) <= EXTENT && fabsf(v.y) <= EXTENT && fabsf(v.z) <= EXTENT;
        vertices[i] = v;
    }
    REQUIRE(finite, "finite", "a scenery vertex is not");
    REQUIRE(near, "range", "a scenery vertex is beyond %g m", EXTENT);
    for (uint32_t i = 0; i < c->triangles; ++i) {
        const unsigned char *p = payload + (size_t)c->vertices * 12 + (size_t)i * 16;
        Triangle3D t = { { u32(p), u32(p + 4), u32(p + 8) }, color(p + 12) };
        for (int k = 0; k < 3; ++k)
            exists = exists && t.vertices[k] < c->vertices;
        triangles[i] = t;
    }
    REQUIRE(exists, "scenery_index", "a triangle names a missing vertex");
    uint32_t leading = 0;
    for (; leading < c->triangles; ++leading) {
        const unsigned int *id = triangles[leading].vertices;
        const BoatVec3 t[3] = { vertices[id[0]], vertices[id[1]], vertices[id[2]] };
        if (t[0].y != 0 || t[1].y != 0 || t[2].y != 0)
            break;
        REQUIRE(!wide(t), "water_span", "water triangle %lu", (unsigned long)leading);
    }
    REQUIRE(leading == c->water, "scenery_water", "%lu leading water triangles, not %lu",
        (unsigned long)leading, (unsigned long)c->water);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Rules of more than one field.

static bool near_floats(Reader *r, const unsigned char *p, int n)
{
    for (int i = 0; i < n; ++i)
        REQUIRE(fabsf(f32(p + 4 * i)) <= EXTENT, "range", "coordinate %g is beyond %g m",
            f32(p + 4 * i), EXTENT);
    return true;
}

static bool within(Reader *r, double value, double low, double high, const char *what)
{
    REQUIRE(value >= low && value <= high, "range", "%s %g is not %g..%g", what, value, low, high);
    return true;
}

static bool below(Reader *r, unsigned value, unsigned limit, const char *what)
{
    REQUIRE(value < limit, "enum", "%s %u", what, value);
    return true;
}

static bool identifier(const char *s)
{
    if (*s < 'a' || *s > 'z')
        return false;
    for (; *s; ++s)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-'))
            return false;
    return true;
}

// Whether record N of ID starts with the text of an earlier record.
static bool repeats(const Reader *r, SectionId id, size_t n, bool ignore_case)
{
    const unsigned char *first = r->bytes + r->at[id].offset;
    const char *name = text(first + n * sections[id].stride);
    for (size_t i = 0; i < n; ++i) {
        const char *other = text(first + i * sections[id].stride);
        if (ignore_case ? boat_text_same(name, other) : strcmp(name, other) == 0)
            return true;
    }
    return false;
}

static bool unique(Reader *r, SectionId id, bool ignore_case, const char *what)
{
    for (size_t n = 0; n < count(r, id); ++n) {
        const char *name = text(record(r, id, n));
        REQUIRE(!repeats(r, id, n, ignore_case), "unique", "%s '%s' repeats", what, name);
    }
    return true;
}

// Index of the record of ID whose leading text is NAME, or -1.
static int named(const Reader *r, SectionId id, const char *name)
{
    for (uint32_t n = 0; n < r->at[id].count; ++n)
        if (!strcmp(text(r->bytes + r->at[id].offset + (size_t)n * sections[id].stride), name))
            return (int)n;
    return -1;
}

static bool check_world(Reader *r, const SceneryCounts *c)
{
    const unsigned char *p = record(r, WRLD, 0);
    r->life_flags = u32(p + 28);
    REQUIRE(u32(p + 24) == BOAT_SCENE_VERSION, "life_version", "%lu", (unsigned long)u32(p + 24));
    REQUIRE(
        !(r->life_flags & ~(uint32_t)LIFE_FLAGS) && u32(p + 68) == 0, "reserved", "world record");
    REQUIRE(u32(p + 44) == c->water, "navigation", "%lu navigation triangles, %lu leading water",
        (unsigned long)u32(p + 44), (unsigned long)c->water);
    if (!near_floats(r, p + 32, 2) || !within(r, f32(p + 40), -TURN, TURN, "spawn heading"))
        return false;
    uint32_t columns = u32(p + 48), rows = u32(p + 52);
    REQUIRE(columns >= 2 && columns <= GROUND_SIDE && rows >= 2 && rows <= GROUND_SIDE
            && columns * rows == count(r, GRND),
        "ground", "%lu x %lu for %lu samples", (unsigned long)columns, (unsigned long)rows,
        (unsigned long)count(r, GRND));
    if (!near_floats(r, p + 56, 2) || !within(r, f32(p + 64), 1, 1000, "ground step"))
        return false;
    for (size_t n = 0; n < count(r, DECK); ++n) {
        p = record(r, DECK, n);
        const BoatVec3 t[3] = { vec3(p), vec3(p + 12), vec3(p + 24) };
        for (int k = 0; k < 3; ++k) {
            if (!near_floats(r, p + 12 * k, 3))
                return false;
            REQUIRE(t[k].y == 0, "deck_sea", "%zu is not at sea level", n);
        }
        REQUIRE(!wide(t), "water_span", "deck sea %zu", n);
    }
    for (int list = 0; list < 2; ++list) {
        SectionId id = list ? STRT : PLAC;
        for (size_t n = 0; n < count(r, id); ++n) {
            p = record(r, id, n);
            const char *name = text(p);
            REQUIRE(name[strspn(name, " ")] && !strchr(name, ','), "name", "'%s'", name);
            if (!near_floats(r, p + 32, 2)
                || !(list ? within(r, f32(p + 40), -TURN, TURN, "start heading")
                          : within(r, f32(p + 40), 1, 1000, "place radius")))
                return false;
        }
        if (!unique(r, id, true, list ? "start" : "place"))
            return false;
    }
    return true;
}

static bool check_look(Reader *r, const unsigned char *p)
{
    if (!within(r, f32(p), 0, 60, "hull length") || !within(r, f32(p + 4), 0, 20, "hull beam")
        || !within(r, f32(p + 8), 0, 30, "hull mast"))
        return false;
    for (int k = 12; k < 24; k += 4)
        REQUIRE(p[k + 3] == 255 || zeros(p + k, 4), "color", "a hull colour is translucent");
    const char *name = text(p + 24);
    bool valid = strlen(name) <= 16, letter = !*name;
    for (const char *c = name; *c; ++c) {
        bool plain = (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9');
        valid = valid && (plain || strchr(" .-'", *c));
        letter = letter || plain;
    }
    REQUIRE(valid && letter, "name", "painted name '%s'", name);
    return true;
}

static bool check_routes(Reader *r)
{
    uint32_t next_point = 0, next_piece = 0, next_stop = 0;
    for (size_t n = 0; n < count(r, ROUT); ++n) {
        const unsigned char *p = record(r, ROUT, n);
        unsigned shape = p[24], loop = p[27];
        bool points = shape == WATERFRONT_ROUTE_POINTS, path = shape == WATERFRONT_ROUTE_OPEN_PATH;
        float phase = f32(p + 36);
        double period = f64(p + 40);
        uint32_t first = u32(p + 48), items = u32(p + 52), first_stop = u32(p + 56),
                 stops = u32(p + 60);
        REQUIRE(points || path || shape == WATERFRONT_ROUTE_OPEN_LEG, "enum", "route %zu shape %u",
            n, shape);
        if (!below(r, p[25], WATERFRONT_CRAFT_RECIPES, "route recipe"))
            return false;
        REQUIRE(p[26] == 0xFF, "enum", "route %zu is not independent", n);
        if (!below(r, loop, 2, "route loop") || !within(r, f32(p + 28), 0, 40, "route speed")
            || !within(r, f32(p + 32), 0, 120, "route acceleration")
            || !within(r, phase, -DAY, DAY, "route phase")
            || !within(r, period, 5, DAY, "route period"))
            return false;
        uint32_t low = points ? 3 : 1, high = points ? 32 : path ? 96 : 1;
        uint32_t *next = points ? &next_point : &next_piece;
        REQUIRE(items >= low && items <= high && first == *next, "span", "route %zu items", n);
        REQUIRE(items <= count(r, points ? RPNT : RPCE) - first, "span", "route %zu items", n);
        *next += items;
        REQUIRE(first_stop == next_stop && stops <= 8, "span", "route %zu stops", n);
        REQUIRE(stops <= count(r, RSTP) - first_stop, "span", "route %zu stops", n);
        next_stop += stops;
        if (points) {
            REQUIRE(!loop, "enum", "route %zu loop", n);
            for (uint32_t k = 0; k < items; ++k) {
                p = record(r, RPNT, first + k);
                if (!near_floats(r, p, 2) || !within(r, f32(p + 8), 0, 5000, "corner radius"))
                    return false;
            }
            for (uint32_t k = 0; k < stops; ++k) {
                const char *id = text(record(r, RSTP, first_stop + k));
                for (uint32_t j = 0; j < k; ++j)
                    REQUIRE(strcmp(id,
                                text(r->bytes + r->at[RSTP].offset
                                    + (size_t)(first_stop + j) * sections[RSTP].stride)),
                        "unique", "stop '%s' of route %zu repeats", id, n);
            }
            uint32_t previous = 0;
            for (uint32_t k = 0; k < stops; ++k) {
                p = record(r, RSTP, first_stop + k);
                uint32_t segment = u32(p + 24);
                REQUIRE(segment < items && (!k || segment > previous), "reference",
                    "route %zu stop %lu", n, (unsigned long)k);
                previous = segment;
                if (!within(r, f32(p + 28), -1, DAY, "stop dwell"))
                    return false;
            }
            continue;
        }
        REQUIRE(
            !stops && phase == 0 && (path || !loop), "enum", "route %zu stops, phase or loop", n);
        double total = 0; // At most 96 x 2^33: exact.
        for (uint32_t k = 0; k < items; ++k) {
            p = record(r, RPCE, first + k);
            const unsigned char *s = p + 8;
            uint32_t kind = u32(p);
            uint64_t ticks = u64(p + 48), dwell = u64(p + 80);
            if (!below(r, kind, 2, "piece kind"))
                return false;
            REQUIRE(u32(p + 4) == 0, "reserved", "piece %lu of route %zu", (unsigned long)k, n);
            REQUIRE(f64(p + 56) == BOAT_TICK_SECONDS, "tick", "%.17g s per tick", f64(p + 56));
            for (int j = 0; j < (kind == BOAT_ROUTE_PATH_LINE ? 4 : 2); ++j)
                REQUIRE(fabs(f64(s + 8 * j)) <= EXTENT, "range", "coordinate %g is beyond %g m",
                    f64(s + 8 * j), EXTENT);
            if (kind == BOAT_ROUTE_PATH_LINE) {
                REQUIRE(f64(s + 32) == 0, "reserved", "line piece %lu of route %zu",
                    (unsigned long)k, n);
            } else {
                if (!within(r, f64(s + 16), 1e-6, EXTENT, "arc radius")
                    || !within(r, f64(s + 24), -TURN, TURN, "arc start angle"))
                    return false;
                double sweep = fabs(f64(s + 32));
                REQUIRE(sweep > 0 && sweep <= HALF_TURN, "range", "arc sweep %g", f64(s + 32));
            }
            REQUIRE(ticks >= 1 && ticks <= (uint64_t)TICKS && dwell <= (uint64_t)TICKS, "range",
                "ticks of piece %lu of route %zu", (unsigned long)k, n);
            REQUIRE(f64(p + 64) > 0 && f64(p + 72) > 0, "range", "limits of piece %lu of route %zu",
                (unsigned long)k, n);
            total += (double)ticks + (double)dwell;
        }
        p = record(r, RPCE, first);
        REQUIRE(path || (u32(p) == BOAT_ROUTE_PATH_LINE && u64(p + 80) == 0), "enum",
            "leg of route %zu", n);
        record(r, ROUT, n);
        REQUIRE(fabs(period - total * BOAT_TICK_SECONDS) <= 1e-6 * period, "period",
            "route %zu has %g s for %.0f ticks", n, period, total);
    }
    record(r, ROUT, 0);
    REQUIRE(next_point == count(r, RPNT) && next_piece == count(r, RPCE), "span",
        "points or pieces without a route");
    REQUIRE(next_stop == count(r, RSTP), "span", "stops without a route");
    return true;
}

static bool check_services(Reader *r)
{
    uint32_t used = 0;
    for (size_t n = 0; n < count(r, SERV); ++n) {
        const unsigned char *p = record(r, SERV, n);
        const char *vessel = text(p + 24), *route = text(p + 72);
        uint32_t kind = u32(p + 96), later = u32(p + 116);
        if (!below(r, kind, BOAT_SERVICE_KINDS, "service kind"))
            return false;
        int index = named(r, ROUT, route);
        const unsigned char *path = index < 0
            ? NULL
            : r->bytes + r->at[ROUT].offset + (size_t)index * sections[ROUT].stride;
        REQUIRE(path && path[24] == WATERFRONT_ROUTE_OPEN_PATH && !path[27] && !(used >> index & 1),
            "reference", "service %zu route '%s'", n, route);
        used |= 1u << index;
        REQUIRE(named(r, VESL, vessel) >= 0, "reference", "service %zu vessel '%s'", n, vessel);
        REQUIRE(later <= (kind == BOAT_SERVICE_VISITOR ? 3u : 0u), "stops", "service %zu has %lu",
            n, (unsigned long)later);
        for (uint32_t k = later; k < 3; ++k)
            REQUIRE(!p[120 + 24 * k] && u32(p + 192 + 4 * k) == 0, "stops",
                "service %zu has an unused stop", n);
        uint32_t previous = 0;
        for (uint32_t k = 0; k <= later; ++k) {
            const char *berth = text(k ? p + 120 + 24 * (k - 1) : p + 48);
            uint32_t piece = u32(k ? p + 192 + 4 * (k - 1) : p + 100);
            int at = named(r, BRTH, berth);
            REQUIRE(
                at >= 0 && r->bytes[r->at[BRTH].offset + (size_t)at * sections[BRTH].stride + 26],
                "reference", "service %zu berth '%s' is missing or holds a hull", n, berth);
            REQUIRE(piece < u32(path + 52) && (!k || piece > previous), "reference",
                "service %zu dock piece %lu", n, (unsigned long)piece);
            previous = piece;
        }
        REQUIRE(u32(p + 112) < 2 || u32(p + 108) > 0, "range", "service %zu repeat", n);
    }
    return true;
}

static bool check_flocks(Reader *r)
{
    uint64_t birds = 0;
    for (size_t n = 0; n < count(r, FLOK); ++n)
        birds += u32(record(r, FLOK, n) + 36);
    REQUIRE(birds <= WATERFRONT_FLOCK_MAX_BIRDS, "birds", "%llu", (unsigned long long)birds);
    uint32_t next = 0;
    for (size_t n = 0; n < count(r, FLOK); ++n) {
        const unsigned char *p = record(r, FLOK, n);
        uint32_t follow = u32(p + 60), cues = u32(p + 68);
        if (!below(r, p[24], WATERFRONT_FLOCK_RECIPES, "flock recipe")
            || !below(r, p[25], 2, "flock cues"))
            return false;
        REQUIRE(!p[26] && !p[27], "reserved", "flock %zu", n);
        if (!near_floats(r, p + 28, 2)
            || !within(r, u32(p + 36), 1, WATERFRONT_FLOCK_BIRDS, "flock count")
            || !within(r, f32(p + 44), -DAY, DAY, "flock phase")
            || !within(r, f32(p + 48), .5, 200, "flock radius")
            || !within(r, f32(p + 52), .5, 200, "flock height")
            || !within(r, f32(p + 56), -5, 5, "flock rate"))
            return false;
        REQUIRE(f32(p + 56) != 0, "range", "flock %zu rate is 0", n);
        REQUIRE(
            follow == UINT32_MAX || follow < count(r, ROUT), "reference", "flock %zu follows", n);
        REQUIRE(
            u32(p + 64) == next && cues <= WATERFRONT_FLOCK_CUES && cues <= count(r, FCUE) - next,
            "span", "flock %zu cues", n);
        next += cues;
    }
    record(r, FLOK, 0);
    REQUIRE(next == count(r, FCUE), "span", "cues without a flock");
    for (size_t n = 0; n < count(r, FCUE); ++n) {
        const unsigned char *p = record(r, FCUE, n);
        uint32_t start = u32(p), end = u32(p + 4);
        if (!below(r, u32(p + 12), WATERFRONT_FLOCK_CUE_KINDS, "cue kind"))
            return false;
        REQUIRE(start < end && u32(p + 8) <= end - start, "range", "cue %zu", n);
        if (!within(r, f32(p + 16), 0, 1, "cue amplitude"))
            return false;
    }
    return true;
}

static bool check_life(Reader *r)
{
    static const struct {
        uint32_t flag;
        SectionId list, other;
    } present[] = { { BERTHS, BRTH, BRTH }, { TRAFFIC, ROUT, ROUT }, { SERVICES, VESL, SERV },
        { GULLS, FLOK, FLOK } };
    record(r, WRLD, 0);
    for (int i = 0; i < 4; ++i)
        REQUIRE(r->life_flags & present[i].flag
                || (!count(r, present[i].list) && !count(r, present[i].other)),
            "present", "%s is listed but its life flag is clear", sections[present[i].list].tag);
    REQUIRE(r->life_flags & TRAFFIC || !(r->life_flags & FISHING), "present", "fishing workboats");
    static const SectionId ids[] = { BRTH, ROUT, RSTP, VESL, SERV, FLOK };
    for (int i = 0; i < 6; ++i)
        for (size_t n = 0; n < count(r, ids[i]); ++n) {
            const char *id = text(record(r, ids[i], n));
            REQUIRE(identifier(id), "id", "'%s'", id);
        }
    if (!unique(r, BRTH, false, "berth"))
        return false;
    for (size_t n = 0; n < count(r, VESL); ++n) {
        const char *id = text(record(r, VESL, n));
        REQUIRE(!repeats(r, VESL, n, false) && named(r, BRTH, id) < 0, "unique", "vessel '%s'", id);
    }
    if (!unique(r, ROUT, false, "route") || !unique(r, SERV, false, "service")
        || !unique(r, FLOK, false, "flock"))
        return false;
    unsigned hulls = count(r, VESL);
    for (size_t n = 0; n < count(r, BRTH); ++n) {
        const unsigned char *p = record(r, BRTH, n);
        if (!below(r, p[24], BOAT_SCENE_BERTH_RECIPES, "berth recipe")
            || !below(r, p[25], 3, "berth mooring") || !below(r, p[26], 2, "berth empty"))
            return false;
        REQUIRE(!p[27], "reserved", "berth %zu", n);
        if (!near_floats(r, p + 28, 2) || !within(r, f32(p + 36), -TURN, TURN, "berth heading")
            || !check_look(r, p + 40))
            return false;
        hulls += !p[26];
    }
    for (size_t n = 0; n < count(r, VESL); ++n) {
        const unsigned char *p = record(r, VESL, n);
        if (!below(r, p[24], BOAT_SCENE_BERTH_RECIPES, "vessel recipe"))
            return false;
        REQUIRE(zeros(p + 25, 3), "reserved", "vessel %zu", n);
        if (!check_look(r, p + 28))
            return false;
    }
    REQUIRE(hulls <= BOAT_SCENE_BERTHS, "hulls", "%u moored and travelling hulls", hulls);
    record(r, MOOR, 0);
    REQUIRE(count(r, MOOR) <= count(r, BRTH), "moorings", "%lu for %lu berths",
        (unsigned long)count(r, MOOR), (unsigned long)count(r, BRTH));
    for (size_t n = 0; n < count(r, MOOR); ++n)
        if (!near_floats(r, record(r, MOOR, n), 6))
            return false;
    return check_routes(r) && check_services(r) && check_flocks(r);
}

static bool check_drawn(Reader *r)
{
    for (size_t n = 0; n < count(r, WIND); ++n) {
        const unsigned char *p = record(r, WIND, n);
        double length = hypot(hypot(f32(p + 12), f32(p + 16)), f32(p + 20));
        if (!near_floats(r, p, 3))
            return false;
        REQUIRE(fabs(length - 1) <= .01, "normal", "window %zu", n);
        for (int k = 24; k < 32; k += 4)
            REQUIRE(f32(p + k) > 0 && f32(p + k) <= 100, "range", "window %zu size", n);
    }
    for (size_t n = 0; n < count(r, LANT); ++n) {
        const unsigned char *p = record(r, LANT, n);
        if (!near_floats(r, p, 3))
            return false;
        REQUIRE(f32(p + 12) > 0 && f32(p + 12) <= 100, "range", "lantern %zu width", n);
    }
    for (size_t n = 0; n < count(r, RESD); ++n) {
        const unsigned char *p = record(r, RESD, n);
        uint32_t points = u32(p + 44);
        if (!near_floats(r, p, 6) || !near_floats(r, p + 48, 3 * RESIDENT_POINTS)
            || !below(r, u32(p + 40), 2, "resident carry"))
            return false;
        REQUIRE(
            points <= RESIDENT_POINTS, "points", "resident %zu has %lu", n, (unsigned long)points);
        for (uint32_t k = 3 * points; k < 3 * RESIDENT_POINTS; ++k)
            REQUIRE(f32(p + 48 + 4 * k) == 0, "points", "resident %zu has unused points", n);
        if (!within(r, f32(p + 24), .001, DAY, "resident period")
            || !within(r, f32(p + 28), -DAY, DAY, "resident phase")
            || !within(r, f32(p + 36), 0, DAY, "resident pause"))
            return false;
    }
    for (size_t n = 0; n < count(r, PROP); ++n) {
        const unsigned char *p = record(r, PROP, n);
        if (!below(r, u32(p), BOAT_PROP_KINDS, "prop kind") || !near_floats(r, p + 4, 3)
            || !within(r, f32(p + 16), -TURN, TURN, "prop heading"))
            return false;
        REQUIRE(f32(p + 20) > 0 && f32(p + 20) <= 100, "range", "prop %zu size", n);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// From a checked pack to the C types.

typedef struct {
    BoatVec3
        *vertices; // The scenery's, with its TRIANGLES right behind them: the inflated payload.
    Triangle3D *triangles;
    BoatVec3 *surface_vertices; // With deck sea only: the scenery's, then three per triangle of it.
    Triangle3D *surface; // With deck sea only: the navigation water, then the deck sea.
    unsigned short *ground;
    BoatArchipelagoPlace *places;
    BoatGeneratedStart *starts;
    char (*names)[32]; // Places, then starts.
    BoatVec3 (*moorings)[2];
    BoatArchipelagoWindow *windows;
    BoatArchipelagoLantern *lanterns;
    BoatArchipelagoResident *residents;
    BoatVillageProp *props;
} Lists;

// The next COUNT items of SIZE bytes of BASE, or NULL while only *USED is wanted. Counts are within
// the format's limits, so *USED stays far below SIZE_MAX, also with 32 bits.
static void *reserve(unsigned char *base, size_t *used, size_t items, size_t size)
{
    size_t at = *used;
    *used = (at + items * size + 15) / 16 * 16;
    return base ? base + at : NULL;
}

// Lay LISTS out in BASE; with BASE NULL only find the size.
static size_t lay_out(const Reader *r, const SceneryCounts *c, unsigned char *base, Lists *lists)
{
    size_t used = 0, deck = count(r, DECK), vertices = (size_t)c->vertices;
    unsigned char *payload = reserve(base, &used, c->payload, 1);
    lists->vertices = (BoatVec3 *)payload;
    lists->triangles = (Triangle3D *)(payload ? payload + vertices * sizeof(BoatVec3) : NULL);
    lists->surface_vertices
        = reserve(base, &used, deck ? vertices + 3 * deck : 0, sizeof(BoatVec3));
    lists->surface = reserve(base, &used, deck ? c->water + deck : 0, sizeof(Triangle3D));
    lists->ground = reserve(base, &used, count(r, GRND), sizeof(*lists->ground));
    lists->places = reserve(base, &used, count(r, PLAC), sizeof(*lists->places));
    lists->starts = reserve(base, &used, count(r, STRT), sizeof(*lists->starts));
    lists->names = reserve(base, &used, count(r, PLAC) + count(r, STRT), sizeof(*lists->names));
    lists->moorings = reserve(base, &used, count(r, MOOR), sizeof(*lists->moorings));
    lists->windows = reserve(base, &used, count(r, WIND), sizeof(*lists->windows));
    lists->lanterns = reserve(base, &used, count(r, LANT), sizeof(*lists->lanterns));
    lists->residents = reserve(base, &used, count(r, RESD), sizeof(*lists->residents));
    lists->props = reserve(base, &used, count(r, PROP), sizeof(*lists->props));
    return used;
}

static void copy_id(char out[24], const unsigned char *p) { memcpy(out, p, 24); }

static BoatSceneAppearance look(const unsigned char *p)
{
    BoatSceneAppearance a = { .length = f32(p),
        .beam = f32(p + 4),
        .mast_height = f32(p + 8),
        .hull = color(p + 12),
        .deck = color(p + 16),
        .trim = color(p + 20) };
    snprintf(a.name, sizeof(a.name), "%.16s", text(p + 24));
    return a;
}

static BoatRoutePathPiece piece(const unsigned char *p)
{
    const unsigned char *s = p + 8;
    uint64_t ticks = u64(p + 48);
    double tick = f64(p + 56), speed = f64(p + 64), acceleration = f64(p + 72);
    BoatRoutePathPiece out = { .kind = (BoatRoutePathKind)u32(p), .dwell_ticks = u64(p + 80) };
    if (out.kind == BOAT_ROUTE_PATH_LINE)
        out.shape.line = (BoatRouteLeg) { f64(s), f64(s + 8), f64(s + 16), f64(s + 24), ticks, tick,
            speed, acceleration };
    else
        out.shape.arc = (BoatRouteArc) { f64(s), f64(s + 8), f64(s + 16), f64(s + 24), f64(s + 32),
            ticks, tick, speed, acceleration };
    return out;
}

static void fill_route(Reader *r, const unsigned char *p, WaterfrontRouteActor *a)
{
    copy_id(a->id, p);
    a->shape = p[24];
    a->recipe = p[25];
    a->retain = p[26];
    a->speed = f32(p + 28);
    a->accel = f32(p + 32);
    a->phase = f32(p + 36);
    a->period = f64(p + 40);
    uint32_t first = u32(p + 48), items = u32(p + 52), first_stop = u32(p + 56);
    bool loop = p[27];
    a->stop_count = u32(p + 60);
    for (uint32_t k = 0; k < a->stop_count; ++k) {
        p = record(r, RSTP, first_stop + k);
        copy_id(a->stops[k].id, p);
        a->stops[k].segment = (unsigned char)u32(p + 24);
        a->stops[k].dwell = f32(p + 28);
    }
    if (a->shape == WATERFRONT_ROUTE_POINTS) {
        a->point_count = items;
        for (uint32_t k = 0; k < items; ++k) {
            p = record(r, RPNT, first + k);
            a->points[k] = (WaterfrontRoutePoint) { f32(p), f32(p + 4), f32(p + 8) };
        }
    } else if (a->shape == WATERFRONT_ROUTE_OPEN_LEG) {
        a->open_leg = piece(record(r, RPCE, first)).shape.line;
    } else {
        a->open_path.count = items;
        a->open_path.loop = loop;
        for (uint32_t k = 0; k < items; ++k)
            a->open_path.pieces[k] = piece(record(r, RPCE, first + k));
    }
}

static void fill_life(Reader *r, BoatSceneDefinition *life)
{
    life->version = BOAT_SCENE_VERSION;
    life->berths_present = r->life_flags & BERTHS;
    life->traffic_present = r->life_flags & TRAFFIC;
    life->traffic.fishing_workboats = r->life_flags & FISHING;
    life->services_present = r->life_flags & SERVICES;
    life->gulls_present = r->life_flags & GULLS;
    life->berth_count = count(r, BRTH);
    for (unsigned n = 0; n < life->berth_count; ++n) {
        const unsigned char *p = record(r, BRTH, n);
        BoatSceneBerth *b = &life->berths[n];
        copy_id(b->id, p);
        b->recipe = p[24];
        b->mooring = p[25];
        b->empty = p[26];
        b->x = f32(p + 28);
        b->z = f32(p + 32);
        b->heading = f32(p + 36);
        b->appearance = look(p + 40);
    }
    life->traffic.actor_count = count(r, ROUT);
    for (unsigned n = 0; n < life->traffic.actor_count; ++n)
        fill_route(r, record(r, ROUT, n), &life->traffic.actors[n]);
    life->vessel_count = count(r, VESL);
    for (unsigned n = 0; n < life->vessel_count; ++n) {
        const unsigned char *p = record(r, VESL, n);
        copy_id(life->vessels[n].id, p);
        life->vessels[n].recipe = p[24];
        life->vessels[n].appearance = look(p + 28);
    }
    life->service_count = count(r, SERV);
    for (unsigned n = 0; n < life->service_count; ++n) {
        const unsigned char *p = record(r, SERV, n);
        BoatSceneService *s = &life->services[n];
        copy_id(s->id, p);
        copy_id(s->vessel, p + 24);
        copy_id(s->berth, p + 48);
        copy_id(s->route, p + 72);
        s->kind = (unsigned char)u32(p + 96);
        s->dock_piece = u32(p + 100);
        s->start_tick = u32(p + 104);
        s->repeat_ticks = u32(p + 108);
        s->runs = u32(p + 112);
        s->later_count = u32(p + 116);
        for (unsigned k = 0; k < s->later_count; ++k) {
            copy_id(s->later[k].berth, p + 120 + 24 * k);
            s->later[k].dock_piece = u32(p + 192 + 4 * k);
        }
    }
    life->gulls.flock_count = count(r, FLOK);
    for (unsigned n = 0; n < life->gulls.flock_count; ++n) {
        const unsigned char *p = record(r, FLOK, n);
        WaterfrontFlock *f = &life->gulls.flocks[n];
        copy_id(f->id, p);
        f->recipe = p[24];
        f->implicit_cues = p[25];
        f->x = f32(p + 28);
        f->z = f32(p + 32);
        f->count = u32(p + 36);
        f->seed = u32(p + 40);
        f->phase = f32(p + 44);
        f->radius = f32(p + 48);
        f->height = f32(p + 52);
        f->rate = f32(p + 56);
        f->follow_actor = u32(p + 60) == UINT32_MAX ? -1 : (int)u32(p + 60);
        f->cue_count = u32(p + 68);
        uint32_t first = u32(p + 64);
        for (unsigned k = 0; k < f->cue_count; ++k) {
            p = record(r, FCUE, first + k);
            f->cues[k] = (WaterfrontFlockCue) { u32(p), u32(p + 4), u32(p + 8),
                (unsigned char)u32(p + 12), f32(p + 16) };
        }
    }
}

// Until 2026-12-29 the villages of generated worlds had Swedish spellings. Packs from then get the
// names that new ones have, so that the people and favours of a village are found there.
static void take_name(char out[32], const unsigned char *record)
{
    static const char *const names[][2] = { { "SALTVIK", "SALTVIKA" }, { "HAMNHOLM", "HAVNHOLMEN" },
        { "KYRKVIK", "KIRKEVIK" }, { "NORDVAG", "NORDVÅG" }, { "GRYTHOLM", "GRYTHOLMEN" },
        { "SKARVIK", "SKJÆRVIK" }, { "GASTHAMN", "GJESTEHAVN" }, { "FISKELAGE", "FISKEVÆR" },
        { "BATVIK", "BÅTVIK" }, { "SEGELHAMN", "SEILHAVN" }, { "LUGNVIK", "LUNVIK" },
        { "ROSHAMN", "ROSHAVN" }, { "KALVHAMN", "KALVHAVN" }, { "SILLVIK", "SILDVIK" },
        { "LANGHAMN", "LANGHAVN" }, { "BADHUS", "BADEHUS" }, { "SJOBOD", "SJØBOD" },
        { "VIKEN", "VIKA" }, { "BRYGGAN", "BRYGGA" }, { "SNACKVIK", "SNEKKEVIK" },
        { "HAMNVIK", "HAVNVIK" }, { "BERGSHAMN", "BERGSHAVN" }, { "BATHUS", "BÅTHUS" } };
    memcpy(out, record, 32);
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (!strcmp(out, names[i][0]))
            snprintf(out, 32, "%s", names[i][1]);
}

static void fill_lists(Reader *r, BoatWorldPack *pack, const Lists *l)
{
    BoatGeneratedWorld *w = &pack->world;
    const unsigned char *p = record(r, GRND, 0);
    for (size_t n = 0; n < count(r, GRND); ++n)
        l->ground[n] = (unsigned short)(p[2 * n] | p[2 * n + 1] << 8);
    p = record(r, WRLD, 0);
    memcpy(pack->coast_recipe, p, sizeof(pack->coast_recipe));
    w->spawn = vec2(p + 32);
    w->spawn_heading = f32(p + 40);
    w->ground = (BoatGeneratedGround) { l->ground, (int)u32(p + 48), (int)u32(p + 52), f32(p + 56),
        f32(p + 60), f32(p + 64) };
    w->place_count = count(r, PLAC);
    for (size_t n = 0; n < w->place_count; ++n) {
        p = record(r, PLAC, n);
        take_name(l->names[n], p);
        l->places[n] = (BoatArchipelagoPlace) { l->names[n], vec2(p + 32), f32(p + 40) };
    }
    w->start_count = count(r, STRT);
    for (size_t n = 0; n < w->start_count; ++n) {
        p = record(r, STRT, n);
        char *name = l->names[w->place_count + n];
        take_name(name, p);
        l->starts[n] = (BoatGeneratedStart) { name, vec2(p + 32), f32(p + 40) };
    }
    w->mooring_count = count(r, MOOR);
    for (size_t n = 0; n < w->mooring_count; ++n) {
        p = record(r, MOOR, n);
        l->moorings[n][0] = vec3(p);
        l->moorings[n][1] = vec3(p + 12);
    }
    w->window_count = count(r, WIND);
    for (size_t n = 0; n < w->window_count; ++n) {
        p = record(r, WIND, n);
        l->windows[n] = (BoatArchipelagoWindow) { vec3(p), vec3(p + 12), f32(p + 24), f32(p + 28),
            u32(p + 32) };
    }
    w->lantern_count = count(r, LANT);
    for (size_t n = 0; n < w->lantern_count; ++n) {
        p = record(r, LANT, n);
        l->lanterns[n] = (BoatArchipelagoLantern) { vec3(p), f32(p + 12) };
    }
    w->resident_count = count(r, RESD);
    for (size_t n = 0; n < w->resident_count; ++n) {
        p = record(r, RESD, n);
        BoatArchipelagoResident *out = &l->residents[n];
        *out = (BoatArchipelagoResident) { .start = vec3(p),
            .end = vec3(p + 12),
            .period = f32(p + 24),
            .phase = f32(p + 28),
            .coat = color(p + 32),
            .pause = f32(p + 36),
            .carry = u32(p + 40),
            .point_count = u32(p + 44) };
        for (unsigned k = 0; k < out->point_count; ++k)
            out->points[k] = vec3(p + 48 + 12 * k);
    }
    w->prop_count = count(r, PROP);
    for (size_t n = 0; n < w->prop_count; ++n) {
        p = record(r, PROP, n);
        l->props[n] = (BoatVillageProp) { .kind = u32(p),
            .position = vec3(p + 4),
            .heading = f32(p + 16),
            .size = f32(p + 20),
            .color = color(p + 24),
            .second = color(p + 28),
            .seed = u32(p + 32) };
    }
    w->places = l->places;
    w->starts = w->start_count ? l->starts : NULL;
    w->moorings = w->mooring_count ? l->moorings : NULL;
    w->windows = w->window_count ? l->windows : NULL;
    w->lanterns = w->lantern_count ? l->lanterns : NULL;
    w->residents = w->resident_count ? l->residents : NULL;
    w->props = w->prop_count ? l->props : NULL;
}

// Water, its drawn surface and the scenery, all reading one copy of the vertices and triangles
// unless deck sea follows the water.
static void fill_map(Reader *r, BoatWorldPack *pack, const SceneryCounts *c, const Lists *l)
{
    size_t deck = count(r, DECK), drawn = c->water + deck;
    pack->scenery = (Mesh3D) { l->vertices, l->triangles, c->triangles };
    pack->water = (Mesh3D) { l->vertices, l->triangles, c->water };
    pack->surface_mesh = pack->water;
    if (deck) {
        memcpy(l->surface_vertices, l->vertices, c->vertices * sizeof(BoatVec3));
        memcpy(l->surface, l->triangles, c->water * sizeof(Triangle3D));
        for (size_t n = 0; n < deck; ++n) {
            const unsigned char *p = record(r, DECK, n);
            unsigned int v = c->vertices + 3 * (unsigned int)n;
            for (int k = 0; k < 3; ++k)
                l->surface_vertices[v + (unsigned int)k] = vec3(p + 12 * k);
            l->surface[c->water + n] = (Triangle3D) { { v, v + 1, v + 2 }, color(p + 36) };
        }
        pack->surface_mesh = (Mesh3D) { l->surface_vertices, l->surface, drawn };
    }
    pack->map = (BoatMapDescription) {
        .mesh = &pack->water, .bridge_first_triangle = c->water, .generated = &pack->world
    };
    // tools/world_ocean.py adds 384 m of tapering land and a 320 m band of open water to each side
    // of the 188 x 188 crop. No other bake has this grid. The limit runs 96 m inside its edge.
    const BoatGeneratedGround *g = &pack->world.ground;
    const BoatGeneratedIdentity *id = &pack->world.identity;
    if (id->seed_set && id->recipe == 7 && g->columns == 232 && g->rows == 232 && g->step == 32) {
        const float half = 16.0f * 231;
        pack->ocean = (BoatOceanLimit) { { g->x0 + half, g->z0 + half }, half - 96, 192, 96 };
        pack->map.ocean = &pack->ocean;
    }
    pack->surface
        = (BoatMapDescription) { .mesh = &pack->surface_mesh, .bridge_first_triangle = drawn };
    pack->world.map = &pack->map;
    pack->world.water_surface = &pack->surface;
    pack->world.life = &pack->life;
    pack->definition = *boat_location(BOAT_LOCATION_ARCHIPELAGO);
    pack->definition.map = &pack->map;
    pack->definition.spawn = pack->definition.fleet_spawn = pack->world.spawn;
    // Its peaks stand over the horizon from anywhere on the map. The far plane is flat, so one near
    // it would come and go as the boat turns: keep it past the farthest corner.
    if (pack->map.ocean)
        pack->definition.far_plane = g->step * hypotf(g->columns, g->rows);
}

static void fill_identity(const Reader *r, BoatGeneratedIdentity *id)
{
    id->seed_set = u32(r->bytes + 32) & 1;
    id->seed = u32(r->bytes + 36);
    id->recipe = u32(r->bytes + 40);
    for (int i = 0; i < 32; ++i)
        snprintf(id->content_sha256 + 2 * i, 3, "%02x", r->bytes[HASH_AT + i]);
}

// The container, the scenery and every rule of the world, in tools/world_pack.py's order. *ARENA is
// the caller's to free, whatever is returned.
static bool read_pack(
    Reader *r, SceneryCounts *c, unsigned char **arena, size_t *size, Lists *lists)
{
    if (!read_container(r) || !scenery_counts(r, c))
        return false;
    *size = lay_out(r, c, NULL, lists);
    *arena = calloc(*size, 1);
    if (!*arena)
        return refuse(r, BOAT_WORLD_PACK_MEMORY, "memory", "%zu bytes", *size);
    lay_out(r, c, *arena, lists);
    return read_scenery(r, c, lists->vertices, lists->triangles) && check_world(r, c)
        && check_life(r) && check_drawn(r);
}

// ---------------------------------------------------------------------------------------------
// The core's own rules.

static const char *service_fault(BoatServiceFault fault)
{
    switch (fault) {
    case BOAT_SERVICE_FAULT_DWELL:
        return "its dock piece has no dwell";
    case BOAT_SERVICE_FAULT_START:
    case BOAT_SERVICE_FAULT_END:
    case BOAT_SERVICE_FAULT_DOCK:
        return "its path does not meet the berth's pose";
    case BOAT_SERVICE_FAULT_STOPS:
        return "its stops are not in path order";
    default:
        return "its path or repeat is not valid";
    }
}

// The service rules of boat_scene_validate, which as a whole is for authored scenes.
static bool services_agree(Reader *r, const BoatSceneDefinition *life)
{
    BoatServiceDefinition defs[BOAT_SCENE_SERVICES];
    const BoatRoutePath *paths[BOAT_SCENE_SERVICES];
    for (unsigned i = 0; i < life->service_count; ++i) {
        record(r, SERV, i);
        const BoatSceneService *s = &life->services[i];
        BoatModelSpec hull = boat_scene_vessel_resolve(boat_scene_find_vessel(life, s->vessel));
        paths[i] = &life->traffic.actors[boat_scene_find_route(life, s->route)].open_path;
        defs[i] = boat_scene_service_definition(s);
        for (unsigned k = 0; k <= s->later_count; ++k) {
            const BoatSceneBerth *b
                = boat_scene_find_berth(life, boat_scene_service_stop_berth(s, k));
            BoatModelSpec slot = boat_scene_berth_resolve(b);
            if (hull.length > slot.length + .001f || hull.beam > slot.beam + .001f)
                return refuse(r, BOAT_WORLD_PACK_LIFE, "services",
                    "service '%s': berth '%s' is too small for its vessel", s->id, b->id);
            BoatServiceBerthPose pose = { b->x, b->z, b->heading };
            BoatServiceFault fault = k
                ? boat_service_validate_stop(&defs[i], paths[i], k, pose, NULL)
                : boat_service_validate(&defs[i], paths[i], pose, NULL);
            if (fault)
                return refuse(r, BOAT_WORLD_PACK_LIFE, "services", "service '%s', stop %u: %s",
                    s->id, k, service_fault(fault));
        }
        for (unsigned j = 0; j < i; ++j) {
            const BoatSceneService *o = &life->services[j];
            bool overlap
                = boat_service_reservations_overlap(&defs[j], paths[j], &defs[i], paths[i]);
            bool resident = s->kind == BOAT_SERVICE_RESIDENT || o->kind == BOAT_SERVICE_RESIDENT;
            bool shared = false;
            for (unsigned a = 0; a <= s->later_count; ++a)
                for (unsigned b = 0; b <= o->later_count; ++b)
                    shared = shared
                        || !strcmp(boat_scene_service_stop_berth(s, a),
                            boat_scene_service_stop_berth(o, b));
            if (shared && overlap)
                return refuse(r, BOAT_WORLD_PACK_LIFE, "services",
                    "services '%s' and '%s' book one berth at the same time", o->id, s->id);
            if (!strcmp(s->vessel, o->vessel) && (resident || overlap))
                return refuse(r, BOAT_WORLD_PACK_LIFE, "services",
                    "services '%s' and '%s' use one vessel at the same time", o->id, s->id);
        }
    }
    return true;
}

static bool life_agrees(Reader *r, const BoatSceneDefinition *life)
{
    WaterfrontRouteDiagnostic route;
    record(r, ROUT, 0);
    if (life->traffic.actor_count && !waterfront_route_validate(&life->traffic, &route))
        return refuse(
            r, BOAT_WORLD_PACK_LIFE, "routes", "%.63s %.120s", route.field, route.message);
    WaterfrontFlockDiagnostic flock;
    record(r, FLOK, 0);
    if (life->gulls.flock_count && !waterfront_flock_validate(&life->gulls, &flock))
        return refuse(
            r, BOAT_WORLD_PACK_LIFE, "flocks", "%.63s %.120s", flock.field, flock.message);
    return services_agree(r, life);
}

static bool world_agrees(Reader *r, const BoatWorldPack *pack)
{
    BoatWorldViolation first = { 0 };
    const BoatWorldCheckInput input = { .resources = &pack->resources,
        .scenery = boat_scenery_of(&pack->map),
        .cpu_water = &pack->surface_mesh,
        .work = &r->work };
    size_t found = boat_world_check(&input, &first, 1);
    if (boat_work_over(&r->work))
        return over_budget(r);
    if (!found)
        return true;
    refuse(r, BOAT_WORLD_PACK_CHECK, first.check, "[%s] %s", first.item, first.text);
    if (r->failure)
        r->failure->violations = found;
    return false;
}

// ---------------------------------------------------------------------------------------------
// Loading and leaving.

static void reset(BoatWorldPack *pack)
{
    free(pack->arena);
    memset(pack, 0, sizeof(*pack));
}

// Open PACK and everything that borrows it, in order.
static bool open_world(Reader *r, BoatWorldPack *pack)
{
    r->tag = "";
    r->offset = 0;
    if (!boat_generated_world_open(&pack->world, &pack->map, &pack->surface))
        return refuse(
            r, BOAT_WORLD_PACK_OPEN, "worlds", "%d worlds are open already", BOAT_GENERATED_WORLDS);
    size_t bridge = u32(r->bytes + r->at[SCEN].offset + 20);
    if (!boat_scenery_adopt(&pack->map, &pack->scenery, bridge))
        refuse(r, BOAT_WORLD_PACK_OPEN, "scenery", "%s",
            boat_scenery_cause_text(boat_scenery_last_cause()));
    else if (!boat_world_resources_init_work(&pack->resources, &pack->definition, &r->work))
        boat_work_over(&r->work)
            ? over_budget(r)
            : refuse(r, BOAT_WORLD_PACK_OPEN, "collision", "the collision map could not be built");
    else if (world_agrees(r, pack))
        return true;
    boat_world_resources_destroy(&pack->resources);
    boat_scenery_release(&pack->map);
    boat_generated_world_close(&pack->world);
    return false;
}

static Reader reader(const void *bytes, size_t size, uint64_t limit, BoatWorldPackFailure *failure)
{
    if (failure)
        *failure = (BoatWorldPackFailure) { 0 };
    return (Reader) { .bytes = bytes, .size = size, .failure = failure, .work.limit = limit };
}

bool boat_world_pack_verify(const void *bytes, size_t size, BoatWorldPackFailure *failure)
{
    Reader r = reader(bytes, size, BOAT_WORLD_PACK_WORK, failure);
    SceneryCounts c;
    Lists lists;
    unsigned char *arena = NULL;
    size_t arena_bytes = 0;
    bool ok = read_pack(&r, &c, &arena, &arena_bytes, &lists);
    free(arena);
    return ok;
}

static bool loaded(const BoatWorldPack *pack, Reader *r)
{
    if (!pack->arena)
        return false;
    refuse(r, BOAT_WORLD_PACK_OPEN, "loaded", "this pack holds a world");
    return true;
}

// The mesh and ground are still mutable here. Once open, all consumers see the same snapshot.
static bool apply_terrain(
    Reader *r, BoatWorldPack *pack, const SceneryCounts *c, const Lists *l, const char *path)
{
    r->tag = "";
    r->offset = 0;
    const BoatGeneratedGround *g = &pack->world.ground;
    TerrainMesh mesh = { l->vertices, c->vertices, l->triangles, c->triangles, c->water, c->bridge,
        l->ground, g->columns, g->rows, g->x0, g->z0, g->step };

    // The two readers require distinct file sizes, magic and versions.
    bool applied;
    TerrainPatch patch;
    if (boat_terrain_load(&patch, path, &pack->world.identity)) {
        TerrainMeshScratch scratch;
        applied = terrain_mesh_apply(&mesh, &patch, &scratch);
        pack->terrain_version = patch.seed.version;
    } else {
        TerrainRange *range = malloc(sizeof(*range));
        if (!range)
            return refuse(r, BOAT_WORLD_PACK_MEMORY, "memory", "terrain range");
        if (!boat_terrain_range_load(range, path, &pack->world.identity)) {
            free(range);
            return refuse(r, BOAT_WORLD_PACK_OPEN, "terrain_patch",
                "%s is missing, invalid or for another pack", path);
        }
        TerrainRangeScratch *scratch = malloc(sizeof(*scratch));
        if (!scratch) {
            free(range);
            return refuse(r, BOAT_WORLD_PACK_MEMORY, "memory", "terrain range scratch");
        }
        applied = terrain_mesh_apply_range(&mesh, range, scratch);
        pack->terrain_version = range->seed.version;
        free(scratch);
        free(range);
    }
    if (!applied)
        return refuse(r, BOAT_WORLD_PACK_OPEN, "terrain_mesh",
            "%s does not fit the terrain mesh or ground grid", path);
    return true;
}

static bool load_data(BoatWorldPack *pack, const void *bytes, size_t size, uint64_t limit,
    const char *terrain, BoatWorldPackFailure *failure)
{
    Reader r = reader(bytes, size, limit, failure);
    if (loaded(pack, &r))
        return false;
    memset(pack, 0, sizeof(*pack));
    SceneryCounts c;
    Lists lists;
    unsigned char *arena = NULL;
    bool ok = read_pack(&r, &c, &arena, &pack->arena_bytes, &lists);
    pack->arena = arena;
    if (ok) {
        fill_identity(&r, &pack->world.identity);
        fill_lists(&r, pack, &lists);
        fill_life(&r, &pack->life);
        fill_map(&r, pack, &c, &lists);
        ok = life_agrees(&r, &pack->life)
            && (!terrain || apply_terrain(&r, pack, &c, &lists, terrain)) && open_world(&r, pack);
        if (ok)
            saltvik_bind(&pack->life, saltvik_defaults()); // Optional native service.
    }
    pack->work = r.work.used;
    if (!ok)
        reset(pack);
    return ok;
}

bool boat_world_pack_load_bytes(
    BoatWorldPack *pack, const void *bytes, size_t size, BoatWorldPackFailure *failure)
{
    return boat_world_pack_load_work(pack, bytes, size, BOAT_WORLD_PACK_WORK, failure);
}

bool boat_world_pack_load_work(BoatWorldPack *pack, const void *bytes, size_t size, uint64_t limit,
    BoatWorldPackFailure *failure)
{
    return load_data(pack, bytes, size, limit, NULL, failure);
}

// A regular file only: opening a pipe or a device could wait for ever.
static bool regular(const char *path, bool *exists)
{
#ifdef _WIN32
    (void)path;
    *exists = true; // fopen refuses a directory.
    return true;
#else
    struct stat info;
    *exists = stat(path, &info) == 0;
    return *exists && S_ISREG(info.st_mode);
#endif
}

// The bytes of the file at PATH, which the caller frees, or NULL.
static unsigned char *read_file(Reader *r, const char *path, size_t *length)
{
    bool exists = false;
    bool plain = path && regular(path, &exists);
    FILE *file = plain ? fopen(path, "rb") : NULL;
    if (!file) {
        refuse(r, BOAT_WORLD_PACK_FILE,
            !path || !exists ? "missing"
                : !plain     ? "not_a_file"
                             : "unreadable",
            "the file cannot be opened");
        return NULL;
    }
    unsigned char *bytes = NULL;
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool ok = false;
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0)
        refuse(r, BOAT_WORLD_PACK_FILE, "unreadable", "the file has no size");
    else if (size < HEADER || size > (long)BOAT_WORLD_PACK_BYTES)
        refuse(r, BOAT_WORLD_PACK_FILE, "size", "%ld bytes, a pack has %d to %lu", size, HEADER,
            (unsigned long)BOAT_WORLD_PACK_BYTES);
    else if (!(bytes = malloc((size_t)size)))
        refuse(r, BOAT_WORLD_PACK_MEMORY, "memory", "%ld bytes", size);
    else if (fread(bytes, 1, (size_t)size, file) != (size_t)size || fgetc(file) != EOF
        || ferror(file))
        refuse(r, BOAT_WORLD_PACK_FILE, "unreadable", "the file changed or could not be read");
    else
        ok = true;
    fclose(file);
    if (!ok) {
        free(bytes);
        return NULL;
    }
    *length = (size_t)size;
    return bytes;
}

bool boat_world_pack_verify_file(const char *path, BoatWorldPackFailure *failure)
{
    Reader r = reader(NULL, 0, 0, failure);
    size_t size = 0;
    unsigned char *bytes = read_file(&r, path, &size);
    bool ok = bytes && boat_world_pack_verify(bytes, size, failure);
    free(bytes);
    return ok;
}

// The optional presentation sidecar water_atlas.bin beside the pack file (themed worlds TW4a-4):
// a missing one keeps the shaders' fallback; one baked from other water is refused by its key.
static void load_atlas(BoatWorldPack *pack, const char *path)
{
    char sidecar[4096];
    const char *slash = strrchr(path, '/');
#if defined(_WIN32)
    const char *backslash = strrchr(path, '\\');
    if (backslash && (!slash || backslash > slash))
        slash = backslash;
#endif
    int directory = slash ? (int)(slash - path + 1) : 0;
    int n = snprintf(sidecar, sizeof(sidecar), "%.*swater_atlas.bin", directory, path);
    if (n <= 0 || (size_t)n >= sizeof(sidecar))
        return;
    FILE *file = fopen(sidecar, "rb");
    if (!file)
        return;
    fclose(file);
    if (!boat_water_atlas_load(&pack->map, sidecar))
        fprintf(stderr, "World pack: %s is refused (stale or damaged); no water atlas.\n", sidecar);
}

bool boat_world_pack_load(BoatWorldPack *pack, const char *path, BoatWorldPackFailure *failure)
{
    return boat_world_pack_load_terrain(pack, path, NULL, failure);
}

bool boat_world_pack_load_terrain(
    BoatWorldPack *pack, const char *path, const char *terrain, BoatWorldPackFailure *failure)
{
    Reader r = reader(NULL, 0, 0, failure);
    if (loaded(pack, &r))
        return false;
    size_t size = 0;
    unsigned char *bytes = read_file(&r, path, &size);
    bool ok = bytes && load_data(pack, bytes, size, BOAT_WORLD_PACK_WORK, terrain, failure);
    free(bytes);
    if (ok)
        load_atlas(pack, path);
    return ok;
}

void boat_world_pack_name(BoatWorldPack *pack, const char *name, const char *title)
{
    pack->definition.name = name;
    pack->definition.title = title;
}

bool boat_world_pack_leave(BoatWorldPack *pack)
{
    if (!pack->arena)
        return true;
    const BoatMapDescription *map = &pack->map;
    unsigned own = boat_world_resources_ready(&pack->resources) + (boat_scenery_of(map) != NULL)
        + (boat_water_atlas_of(map) != NULL) + (boat_ambient_of(map) != NULL);
    if (boat_scenery_views(map) || boat_generated_borrows(map->generation) != own)
        return false;
    // Nothing else holds the world, so each of these succeeds.
    boat_world_resources_destroy(&pack->resources);
    if (!boat_scenery_release(map) || !boat_generated_world_close(&pack->world))
        return false;
    reset(pack);
    return true;
}

void boat_world_pack_failure_text(const BoatWorldPackFailure *f, char *out, size_t size)
{
    static const char *const stages[] = { "accepted", "file", "format", "life", "not opened",
        "agreement", "out of memory", "over budget" };
    const char *stage
        = (unsigned)f->stage < sizeof(stages) / sizeof(stages[0]) ? stages[f->stage] : "unknown";
    if (f->stage == BOAT_WORLD_PACK_OK)
        snprintf(out, size, "%s", stage);
    else
        snprintf(out, size, "%s: %s%s%s at byte %llu: %s", stage, f->rule, *f->tag ? " in " : "",
            f->tag, (unsigned long long)f->offset, f->text);
}
