/* G5h2: the world pack loader. Every pack of tests/tools/world_pack_fixtures.py (the bundle in the
 * directory given first) gets tools/world_pack.py's verdict, damage of any byte or field is refused
 * or gives a wholly checked world, and load and leave hold nothing afterwards. By hand:
 *   validate_boat_world_pack --load PACK      load, time its parts and describe it
 *   validate_boat_world_pack --load-once PACK   load once and nothing else, to measure memory
 *   validate_boat_world_pack --work PACK UNITS   load once with that budget: time and units
 *   validate_boat_world_pack --compiled-work SCENERY   the units of the compiled world, by part
 *   validate_boat_world_pack --compare PACK   field by field with the compiled world
 *   validate_boat_world_pack --image PACK OUT.png   the CPU frame of a run in it */
#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_location.h"
#include "core/boat_math.h"
#include "core/boat_scene_definition.h"
#include "core/saltvik.h"
#include "core/waterfront_route.h"
#include "core/waterfront_service.h"
#include "core/waterfront_traffic.h"
#include "platform/boat_image.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_minimap.h"
#include "render/boat_view.h"
#include "scenery/boat_deflate.h"
#include "scenery/boat_inflate.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_sha256.h"
#include "scenery/boat_world_check.h"
#include "scenery/boat_world_pack.h"
#include "support/boat_test_cases.h"
#include "support/boat_test_session.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

enum { HEADER = 96, ENTRY = 32, HASH_AT = 64, SECTIONS = 19, RULES = 45 };

static const char *fixtures; // Directory.
static BoatWorldPack pack;

typedef struct {
    unsigned char *bytes;
    size_t size;
} Blob;

static Blob read_file(const char *name)
{
    char path[4096];
    snprintf(path, sizeof(path), fixtures ? "%s/%s" : "%s%s", fixtures ? fixtures : "", name);
    Blob blob = { 0 };
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "%s: cannot be opened\n", path);
        exit(1);
    }
    fseek(file, 0, SEEK_END);
    blob.size = (size_t)ftell(file);
    fseek(file, 0, SEEK_SET);
    blob.bytes = malloc(blob.size + 1);
    if (!blob.bytes || fread(blob.bytes, 1, blob.size, file) != blob.size)
        exit(1);
    fclose(file);
    return blob;
}

// A heap copy of exactly SIZE bytes, so a sanitizer sees any read beyond them.
static Blob copy(const unsigned char *bytes, size_t size)
{
    Blob blob = { malloc(size ? size : 1), size };
    if (!blob.bytes)
        exit(1);
    memcpy(blob.bytes, bytes, size);
    return blob;
}

static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put(unsigned char *p, uint64_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i)
        p[i] = (unsigned char)(value >> (8 * i));
}

static void seal(Blob b)
{
    if (b.size < HEADER)
        return;
    memset(b.bytes + HASH_AT, 0, 32);
    unsigned char digest[32];
    BoatSha256 sha;
    boat_sha256_init(&sha);
    boat_sha256_add(&sha, b.bytes, b.size);
    boat_sha256_finish(&sha, digest);
    memcpy(b.bytes + HASH_AT, digest, 32);
}

// Nothing is open, loaded or allocated.
static bool clean(void)
{
    static const BoatWorldPack zero;
    return memcmp(&pack, &zero, sizeof(pack)) == 0;
}

// Every world slot is free: as many worlds open as there may be, and close again.
static bool none_open(void)
{
    static struct {
        BoatGeneratedWorld world;
        BoatMapDescription map, surface;
    } all[BOAT_GENERATED_WORLDS];
    bool ok = true;
    memset(all, 0, sizeof(all));
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i) {
        all[i].world.map = &all[i].map;
        all[i].world.water_surface = &all[i].surface;
        all[i].map.generated = &all[i].world;
        ok = ok && boat_generated_world_open(&all[i].world, &all[i].map, &all[i].surface);
    }
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        ok = boat_generated_world_close(&all[i].world) && ok;
    return ok;
}

static const char *const stage_names[]
    = { "accepted", "file", "format", "life", "open", "check", "memory", "budget" };

// Load B: 1 for a checked world, which is left again, 0 for a clean refusal and -1 for neither.
static int attempt(Blob b, BoatWorldPackFailure *f)
{
    if (!boat_world_pack_load_bytes(&pack, b.bytes, b.size, f)) {
        if (f->stage > BOAT_WORLD_PACK_OK && f->stage < BOAT_WORLD_PACK_OPEN && f->rule[0]
            && clean())
            return 0;
        if (f->stage == BOAT_WORLD_PACK_BUDGET)
            return f->rule[0] && f->work <= BOAT_WORLD_PACK_WORK && clean() && none_open() ? 0 : -1;
        return f->stage == BOAT_WORLD_PACK_CHECK && f->violations && clean() ? 0 : -1;
    }
    bool ready = f->stage == BOAT_WORLD_PACK_OK && boat_world_resources_ready(&pack.resources)
        && boat_generated_world(&pack.map) == &pack.world && boat_scenery_of(&pack.map);
    uint64_t generation = pack.map.generation;
    ready = ready && boat_world_pack_leave(&pack) && clean() && !boat_generated_borrow(generation);
    return ready ? 1 : -1;
}

// Entries of a bundle: "verdict" and pack, AT advances.
static bool next_entry(Blob list, size_t *at, char verdict[64], Blob *out)
{
    if (*at == list.size)
        return false;
    size_t n = get32(list.bytes + *at);
    if (n >= 64)
        exit(1);
    memcpy(verdict, list.bytes + *at + 4, n);
    verdict[n] = 0;
    *at += 4 + n;
    n = get32(list.bytes + *at);
    *out = copy(list.bytes + *at + 4, n);
    *at += 4 + n;
    return true;
}

// The C reader's verdict on every entry of NAME is the stated one.
static int same_verdicts(const char *name, size_t least, size_t rules)
{
    char seen[RULES + 1][64];
    Blob list = read_file(name), b;
    char verdict[64], line[512];
    size_t at = 0, n = 0, known = 0, wrong = 0, accepted = 0;
    for (; next_entry(list, &at, verdict, &b); ++n, free(b.bytes)) {
        BoatWorldPackFailure f;
        bool ok = boat_world_pack_verify(b.bytes, b.size, &f);
        const char *got = ok ? "ok" : f.rule;
        accepted += ok;
        if (strcmp(got, verdict) || (!ok && f.stage != BOAT_WORLD_PACK_FORMAT)) {
            boat_world_pack_failure_text(&f, line, sizeof(line));
            fprintf(stderr, "%s entry %zu: Python says %s, C %s\n", name, n, verdict, line);
            ++wrong;
        }
        size_t k = 0;
        while (k < known && strcmp(seen[k], verdict))
            ++k;
        if (k == known) {
            CHECK(known <= RULES);
            memcpy(seen[known++], verdict, sizeof(verdict));
        }
    }
    free(list.bytes);
    printf(
        "%s: %zu packs, %zu accepted, %zu verdicts, %zu differ\n", name, n, accepted, known, wrong);
    CHECK(!wrong && n >= least && known >= rules && accepted);
    return 0;
}

static int verdicts(void) { return same_verdicts("cases.bin", 540, RULES + 1); }

static int mutations(void) { return same_verdicts("mutations.bin", 4000, 20); }

static int loads(void)
{
    Blob list = read_file("loads.bin"), b;
    char verdict[64], line[512], got[64];
    size_t at = 0, wrong = 0;
    while (next_entry(list, &at, verdict, &b)) {
        BoatWorldPackFailure f;
        int result = attempt(b, &f);
        snprintf(got, sizeof(got), "%s:%s", stage_names[f.stage], f.rule);
        if (result < 0 || strcmp(got, verdict)) {
            boat_world_pack_failure_text(&f, line, sizeof(line));
            fprintf(stderr, "expected %s, got %s (%d): %s\n", verdict, got, result, line);
            ++wrong;
        }
        free(b.bytes);
    }
    free(list.bytes);
    CHECK(!wrong);
    return 0;
}

// Cut short anywhere, as it is and with the size and hash made right again.
static int truncation(void)
{
    const char *const names[] = { "tiny.pack", "a.pack" };
    for (int i = 0; i < 2; ++i) {
        Blob whole = read_file(names[i]);
        BoatWorldPackFailure f;
        for (size_t n = 0; n < whole.size; ++n) {
            Blob b = copy(whole.bytes, n);
            CHECK(!boat_world_pack_verify(b.bytes, b.size, &f) && !strcmp(f.rule, "size"));
            CHECK(n % 16 || attempt(b, &f) == 0);
            if (n >= HEADER) {
                put(b.bytes + 16, n, 8);
                seal(b);
                CHECK(!boat_world_pack_verify(b.bytes, b.size, &f));
                CHECK(n % 16 || attempt(b, &f) == 0);
            }
            free(b.bytes);
        }
        CHECK(!boat_world_pack_load_bytes(&pack, NULL, 0, &f) && clean());
        CHECK(!boat_world_pack_load_bytes(&pack, whole.bytes, 10, NULL) && clean());
        free(whole.bytes);
    }
    return 0;
}

// Every byte changed under the original hash: always refused.
static int flips(void)
{
    Blob b = read_file("a.pack");
    BoatWorldPackFailure f;
    for (size_t i = 0; i < b.size; ++i) {
        b.bytes[i] ^= (unsigned char)(1u << (i % 8));
        CHECK(!boat_world_pack_verify(b.bytes, b.size, &f) && f.stage == BOAT_WORLD_PACK_FORMAT);
        CHECK(i % 16 || attempt(b, &f) == 0);
        b.bytes[i] ^= (unsigned char)(1u << (i % 8));
    }
    CHECK(attempt(b, &f) == 1);
    free(b.bytes);
    return 0;
}

// Every bit, and every byte replaced, sealed again: refused, or a checked world.
static int sealed_flips(void)
{
    const char *const names[] = { "a.pack", "tiny.pack" };
    for (int k = 0; k < 2; ++k) {
        Blob b = read_file(names[k]);
        size_t accepted = 0, stages[7] = { 0 };
        for (size_t i = 0; i < b.size * 10; ++i) {
            BoatWorldPackFailure f;
            size_t at = i / 10;
            unsigned char old = b.bytes[at];
            b.bytes[at] = i % 10 < 8 ? old ^ (unsigned char)(1u << (i % 10))
                : i % 10 == 8        ? 0
                                     : 255;
            if (b.bytes[at] != old && (at < HASH_AT || at >= HEADER)) {
                seal(b);
                int result = attempt(b, &f);
                CHECK(result >= 0);
                accepted += (size_t)result;
                ++stages[f.stage];
            }
            b.bytes[at] = old;
        }
        free(b.bytes);
        printf("%s: accepted %zu, format %zu, life %zu, check %zu\n", names[k], accepted,
            stages[BOAT_WORLD_PACK_FORMAT], stages[BOAT_WORLD_PACK_LIFE],
            stages[BOAT_WORLD_PACK_CHECK]);
    }
    return 0;
}

// Counts, sizes and offsets of the container, the sections and the scenery at their extremes.
static int extremes(void)
{
    static const struct {
        const char *tag;
        unsigned at, limit;
    } fields[] = { { "WRLD", 24, 3 }, { "WRLD", 44, 700000 }, { "WRLD", 48, 1250 },
        { "WRLD", 52, 1250 }, { "SCEN", 0, 1 }, { "SCEN", 4, 4 }, { "SCEN", 8, 700000 },
        { "SCEN", 12, 700000 }, { "SCEN", 16, 700000 }, { "SCEN", 20, 700000 },
        { "SCEN", 24, 19600000 }, { "SCEN", 28, 33554400 }, { "ROUT", 48, 768 }, { "ROUT", 52, 96 },
        { "ROUT", 56, 64 }, { "ROUT", 60, 8 }, { "ROUT", 64 + 48, 256 }, { "ROUT", 64 + 52, 32 },
        { "ROUT", 64 + 56, 64 }, { "ROUT", 64 + 60, 8 }, { "RSTP", 24, 32 }, { "SERV", 96, 1 },
        { "SERV", 100, 96 }, { "SERV", 112, 256 }, { "SERV", 116, 3 }, { "SERV", 192, 96 },
        { "FLOK", 36, 8 }, { "FLOK", 60, 8 }, { "FLOK", 64, 64 }, { "FLOK", 68, 16 },
        { "RESD", 44, 24 } };
    Blob b = read_file("a.pack");
    BoatWorldPackFailure f;
    unsigned char old[8];
    size_t tried = 0;
    for (size_t k = 0; k < sizeof(fields) / sizeof(fields[0]); ++k) {
        size_t at = 0;
        for (size_t s = 0; s < SECTIONS; ++s)
            if (!memcmp(b.bytes + HEADER + ENTRY * s, fields[k].tag, 4))
                at = get32(b.bytes + HEADER + ENTRY * s + 12) + fields[k].at;
        const uint32_t values[] = { 0, 1, 2, fields[k].limit - 1, fields[k].limit,
            fields[k].limit + 1, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF };
        CHECK(at);
        memcpy(old, b.bytes + at, 4);
        for (int v = 0; v < 10; ++v, ++tried) {
            put(b.bytes + at, values[v], 4);
            seal(b);
            CHECK(attempt(b, &f) >= 0);
        }
        memcpy(b.bytes + at, old, 4);
    }
    // The table: record size and count are u32, offset and size u64; and the header's numbers.
    for (size_t entry = 0; entry < SECTIONS; ++entry) {
        unsigned char *e = b.bytes + HEADER + ENTRY * entry;
        static const struct {
            int at, size;
        } parts[] = { { 4, 4 }, { 8, 4 }, { 12, 8 }, { 20, 8 }, { 28, 4 } };
        for (int p = 0; p < 5; ++p) {
            const uint64_t values[] = { 0, 1, b.size - 1, b.size, b.size + 1, 0x7FFFFFFF,
                0x80000000, 0xFFFFFFFE, 0xFFFFFFFF, 0x100000000, 0x8000000000000000, UINT64_MAX - 7,
                UINT64_MAX - 1, UINT64_MAX };
            memcpy(old, e + parts[p].at, 8);
            for (int v = 0; v < 14; ++v, ++tried) {
                put(e + parts[p].at, values[v], parts[p].size);
                if (!memcmp(old, e + parts[p].at, (size_t)parts[p].size))
                    continue;
                seal(b);
                CHECK(attempt(b, &f) == 0);
            }
            memcpy(e + parts[p].at, old, 8);
        }
        // Count and size that agree with each other but not with the file.
        uint32_t stride = get32(e + 8);
        const uint32_t counts[] = { 8192, 1562500, 33554432, 0x80000000, 0xFFFFFFFF };
        memcpy(old, e + 28, 4);
        unsigned char length[8];
        memcpy(length, e + 20, 8);
        for (int v = 0; v < 5; ++v, ++tried) {
            put(e + 28, counts[v], 4);
            put(e + 20, (uint64_t)counts[v] * stride, 8);
            seal(b);
            CHECK(attempt(b, &f) == 0);
        }
        memcpy(e + 28, old, 4);
        memcpy(e + 20, length, 8);
    }
    for (int at = 8; at < 44; at += 4) {
        const uint32_t values[]
            = { 0, 1, 18, 19, 20, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF };
        memcpy(old, b.bytes + at, 4);
        for (int v = 0; v < 9; ++v, ++tried) {
            put(b.bytes + at, values[v], 4);
            seal(b);
            CHECK(attempt(b, &f) >= 0);
        }
        memcpy(b.bytes + at, old, 4);
    }
    seal(b);
    CHECK(attempt(b, &f) == 1);
    free(b.bytes);
    printf("%zu field values\n", tried);
    return 0;
}

// Seeded random damage, sealed again. The same cases every run.
static int random_damage(void)
{
    Blob sources[2] = { read_file("a.pack"), read_file("b.pack") };
    uint64_t state = 20261130;
    size_t results[2] = { 0 };
    for (int n = 0; n < 6000; ++n) {
#define NEXT(limit)                                                                                \
    ((size_t)((state = state * 6364136223846793005u + 1442695040888963407u) >> 33) % (limit))
        Blob from = sources[n % 2], b = copy(from.bytes, from.size);
        for (size_t k = 1 + NEXT(4); k; --k) {
            size_t at = NEXT(4) ? NEXT(b.size) : NEXT(HEADER + ENTRY * SECTIONS);
            switch (NEXT(4)) {
            case 0:
                b.bytes[at] ^= (unsigned char)(1u << NEXT(8));
                break;
            case 1:
                b.bytes[at] = (unsigned char)NEXT(256);
                break;
            case 2: {
                static const uint32_t odd[]
                    = { 0, 1, 2, 0x7F800000, 0x7FC00000, 0x80000000, 0x7FFFFFFF, 0xFFFFFFFF };
                if (at + 4 <= b.size)
                    put(b.bytes + at / 4 * 4, odd[NEXT(8)], 4);
                break;
            }
            default: {
                size_t other = NEXT(b.size), most = b.size - (at > other ? at : other);
                memmove(b.bytes + at, b.bytes + other, 1 + NEXT(most < 64 ? most : 64));
            }
            }
        }
        if (NEXT(20) == 0 && get32(b.bytes + 16) == b.size) {
            b.size = HEADER + NEXT(b.size - HEADER);
            put(b.bytes + 16, b.size, 8);
        }
        seal(b);
        BoatWorldPackFailure f;
        int result = attempt(b, &f);
        CHECK(result >= 0);
        ++results[result];
        free(b.bytes);
#undef NEXT
    }
    free(sources[0].bytes);
    free(sources[1].bytes);
    printf("refused %zu, accepted %zu\n", results[0], results[1]);
    CHECK(results[0] && results[1]);
    return 0;
}

// The crafted packs are refused at the stated step, or accepted within the stated units.
static int budget(void)
{
    Blob list = read_file("budget.bin"), b;
    char verdict[64], line[512], got[64];
    size_t at = 0, wrong = 0, refused = 0, n = 0;
    for (; next_entry(list, &at, verdict, &b); ++n, free(b.bytes)) {
        BoatWorldPackFailure f;
        bool ok = boat_world_pack_load_bytes(&pack, b.bytes, b.size, &f);
        uint64_t work = ok ? pack.work : f.work;
        unsigned from = 0, to = 0;
        bool expected;
        if (sscanf(verdict, "accepted:%u-%u", &from, &to) == 2) {
            expected = ok && work >= from * UINT64_C(1000000) && work <= to * UINT64_C(1000000);
        } else {
            snprintf(got, sizeof(got), "%s:%s", stage_names[f.stage], f.rule);
            expected = !ok && !strcmp(got, verdict) && f.text[0] == '[' && f.text[1] != ']'
                && !strcmp(f.tag, strcmp(f.rule, "inflate") ? "" : "SCEN");
            ++refused;
        }
        expected = expected && work <= BOAT_WORLD_PACK_WORK;
        expected = boat_world_pack_leave(&pack) && clean() && none_open() && expected;
        boat_world_pack_failure_text(&f, line, sizeof(line));
        printf("%s: %llu units, %s\n", verdict, (unsigned long long)work, line);
        if (!expected) {
            fprintf(stderr, "expected %s, got that\n", verdict);
            ++wrong;
        }
        // Decoding is bounded without loading, too.
        if (!strcmp(verdict, "budget:inflate"))
            CHECK(
                !boat_world_pack_verify(b.bytes, b.size, &f) && f.stage == BOAT_WORLD_PACK_BUDGET);
    }
    free(list.bytes);
    CHECK(!wrong && n == 18 && refused == 9);
    return 0;
}

static const char *const work_steps[] = { "inflate", "index", "deck_sea", "starts", "berths",
    "contacts", "voyages", "traffic", "places" };
enum { WORK_STEPS = sizeof(work_steps) / sizeof(work_steps[0]) };

// The step that stops a load of B with LIMIT, or WORK_STEPS when it is accepted; -1 is an error.
static int stops_at(Blob b, uint64_t limit)
{
    BoatWorldPackFailure f;
    if (boat_world_pack_load_work(&pack, b.bytes, b.size, limit, &f))
        return pack.work <= limit && boat_world_pack_leave(&pack) && clean() ? WORK_STEPS : -1;
    int at = 0;
    while (at < WORK_STEPS && strcmp(f.rule, work_steps[at]))
        ++at;
    bool told = f.stage == BOAT_WORLD_PACK_BUDGET && f.text[0] == '[' && f.text[1] != ']';
    return told && at < WORK_STEPS && f.work <= limit && clean() ? at : -1;
}

// Stopped at any point a load leaves nothing, says where, and spends no more than it was given.
static int budget_stops(void)
{
    const char *const names[] = { "a.pack", "b.pack" };
    for (int k = 0; k < 2; ++k) {
        Blob b = read_file(names[k]);
        BoatWorldPackFailure f;
        CHECK(boat_world_pack_load_bytes(&pack, b.bytes, b.size, &f));
        uint64_t work = pack.work;
        CHECK(work && work < BOAT_WORLD_PACK_WORK / 100 && boat_world_pack_leave(&pack));
        CHECK(stops_at(b, work) == WORK_STEPS && stops_at(b, work - 1) == WORK_STEPS - 1);
        int step = 0;
        for (uint64_t limit = 0; limit < work; limit += work / 300 + 1) {
            int at = stops_at(b, limit);
            CHECK(at >= step && at < WORK_STEPS); // The steps come in order.
            step = at;
        }
        // Every step spends something: the limits on both sides of where it begins.
        uint64_t begins = 0;
        for (step = 1; step < WORK_STEPS; ++step) {
            uint64_t low = begins, high = work;
            while (high - low > 1) {
                uint64_t middle = low + (high - low) / 2;
                int at = stops_at(b, middle);
                CHECK(at >= 0);
                *(at < step ? &low : &high) = middle;
            }
            CHECK(stops_at(b, low) == step - 1 && stops_at(b, high) == step);
            begins = high;
        }
        CHECK(none_open() && attempt(b, &f) == 1); // The world is whole afterwards.
        printf("%s: %llu units\n", names[k], (unsigned long long)work);
        free(b.bytes);
    }
    return 0;
}

static int files(void)
{
    BoatWorldPackFailure f;
    char path[4096];
    const struct {
        const char *name, *rule;
    } bad[] = { { "missing.pack", "missing" }, { "", "not_a_file" } };
    for (int i = 0; i < 2; ++i) {
        snprintf(path, sizeof(path), "%s/%s", fixtures, bad[i].name);
        CHECK(!boat_world_pack_load(&pack, path, &f) && clean());
        CHECK(f.stage == BOAT_WORLD_PACK_FILE);
#ifndef _WIN32
        CHECK(!strcmp(f.rule, bad[i].rule));
#endif
    }
    CHECK(!boat_world_pack_load(&pack, NULL, &f) && !strcmp(f.rule, "missing"));
    // Short, and one byte more than a pack may have (a sparse file).
    const struct {
        const char *name;
        long size;
    } sizes[] = { { "empty.pack", 0 }, { "short.pack", HEADER - 1 },
        { "large.pack", (long)BOAT_WORLD_PACK_BYTES + 1 } };
    for (int i = 0; i < 3; ++i) {
        snprintf(path, sizeof(path), "%s/%s", fixtures, sizes[i].name);
        FILE *file = fopen(path, "wb");
        CHECK(file);
        CHECK(!sizes[i].size
            || (fseek(file, sizes[i].size - 1, SEEK_SET) == 0 && fputc(0, file) == 0));
        CHECK(fclose(file) == 0);
        CHECK(!boat_world_pack_load(&pack, path, &f) && clean());
        CHECK(f.stage == BOAT_WORLD_PACK_FILE && !strcmp(f.rule, "size"));
        remove(path);
    }
    // A good one, and the same with something after it.
    Blob b = read_file("a.pack");
    snprintf(path, sizeof(path), "%s/a.pack", fixtures);
    CHECK(boat_world_pack_load(&pack, path, NULL) && pack.world.identity.seed == 24);
    CHECK(boat_world_pack_leave(&pack) && clean());
    snprintf(path, sizeof(path), "%s/trailing.pack", fixtures);
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(b.bytes, 1, b.size, file) == b.size && fputc(0, file) == 0);
    CHECK(fclose(file) == 0);
    CHECK(!boat_world_pack_load(&pack, path, &f) && f.stage == BOAT_WORLD_PACK_FORMAT
        && !strcmp(f.rule, "size"));
    remove(path);
    free(b.bytes);
    char line[64];
    boat_world_pack_failure_text(&f, line, sizeof(line)); // Cut, never overrun.
    CHECK(strncmp(line, "format: size", 12) == 0 && strlen(line) < sizeof(line));
    return 0;
}

// Packs from before the villages had Norwegian names get those.
static int renamed(void)
{
    Blob b = read_file("a.pack");
    unsigned found = 0;
    for (size_t i = 0; i + 32 <= b.size; ++i)
        if (!memcmp(b.bytes + i, "FAR\0", 5)) {
            memcpy(b.bytes + i, "NORDVAG", 8);
            ++found;
        }
    seal(b);
    CHECK(found == 2 && boat_world_pack_load_bytes(&pack, b.bytes, b.size, NULL));
    free(b.bytes);
    CHECK(!strcmp(pack.world.places[1].name, "NORDV\xc3\x85G"));
    CHECK(!strcmp(pack.world.starts[0].name, "NORDV\xc3\x85G"));
    return 0;
}

// What a.pack states, through the snapshot.
static int contents(void)
{
    Blob b = read_file("a.pack");
    CHECK(boat_world_pack_load_bytes(&pack, b.bytes, b.size, NULL));
    const BoatGeneratedWorld *w = &pack.world;
    char hex[65];
    for (int i = 0; i < 32; ++i)
        snprintf(hex + 2 * i, 3, "%02x", b.bytes[HASH_AT + i]);
    free(b.bytes); // Nothing refers to the input.
    CHECK(w->identity.seed_set && w->identity.seed == 24 && w->identity.recipe == 7);
    CHECK(!strcmp(w->identity.content_sha256, hex) && !strcmp(pack.coast_recipe, "coast-0"));
    CHECK(pack.map.bridge_first_triangle == 198 && pack.water.triangle_count == 198);
    CHECK(pack.surface_mesh.triangle_count == 200 && pack.surface.generated == NULL);
    const BoatMapDescription *full = boat_scenery_of(&pack.map);
    CHECK(full && full->mesh->triangle_count == 202 && full->bridge_first_triangle == 200);
    CHECK(w->place_count == 2 && !strcmp(w->places[0].name, "HOME") && w->places[1].radius == 70);
    CHECK(
        w->start_count == 1 && !strcmp(w->starts[0].name, "FAR") && w->starts[0].heading == -1.5f);
    CHECK(w->ground.columns == 3 && w->ground.rows == 2 && w->ground.cm[3] == 65535
        && w->ground.x0 == -32);
    CHECK(w->mooring_count == 1 && w->moorings[0][1].x == 118);
    CHECK(w->window_count == 1 && w->windows[0].normal.z == 1 && w->windows[0].height == 1.5f);
    CHECK(w->lantern_count == 1 && w->lanterns[0].width == 2);
    const BoatArchipelagoResident *walker = w->residents;
    CHECK(w->resident_count == 1 && walker->carry && walker->point_count == 1 && walker->coat.g == 8
        && walker->points[0].y == 1);
    CHECK(w->prop_count == 1 && w->props[0].kind == BOAT_PROP_FLAG && w->props[0].position.y == 9
        && w->props[0].heading == .5f && w->props[0].size == 2.5f && w->props[0].color.b == 3
        && w->props[0].second.r == 4 && w->props[0].seed == 7);
    const BoatSceneDefinition *life = w->life;
    CHECK(life->version == 3 && life->berths_present && life->traffic_present
        && life->services_present && life->gulls_present && life->traffic.fishing_workboats);
    CHECK(!life->entrance_present && !life->modules_present && !life->work_present);
    CHECK(life->berth_count == 3 && !life->berths[0].empty && life->berths[1].empty
        && life->berths[0].x == -120 && life->berths[0].appearance.hull.b == 3);
    CHECK(life->vessel_count == 1 && !strcmp(life->vessels[0].id, "ferry"));
    const BoatSceneService *s = life->services;
    CHECK(life->service_count == 1 && s->later_count == 1 && !strcmp(s->later[0].berth, "quay_02")
        && s->later[0].dock_piece == 1 && s->runs == 9);
    const WaterfrontRouteActor *a = life->traffic.actors;
    CHECK(life->traffic.actor_count == 3 && a[0].open_path.count == 4 && a[0].retain == 0xFF
        && a[0].open_path.pieces[2].kind == BOAT_ROUTE_PATH_ARC
        && a[0].open_path.pieces[2].shape.arc.radius == 40
        && a[0].open_path.pieces[1].dwell_ticks == 600);
    CHECK(a[1].point_count == 4 && a[1].points[2].z == -30 && a[1].stop_count == 1
        && !strcmp(a[1].stops[0].id, "landing") && a[1].stops[0].dwell == -1);
    CHECK(a[2].open_leg.end_x == 20 && a[2].open_leg.duration_ticks == 3600);
    const WaterfrontFlock *g = life->gulls.flocks;
    CHECK(life->gulls.flock_count == 1 && g->follow_actor == 2 && g->cue_count == 1
        && g->cues[0].kind == WATERFRONT_FLOCK_CUE_ALARM && g->cues[0].amplitude == .5f);
    CHECK(pack.definition.map == &pack.map && pack.definition.spawn.y == -60);
    BoatLaunch launch;
    CHECK(boat_world_launch(&pack.resources, "far", &launch, NULL) && launch.position.x == 90);
    CHECK(boat_world_pack_leave(&pack) && clean());
    return 0;
}

// Two packs load, play and leave at one address; whatever holds the world keeps it.
static int lifetime(void)
{
    enum { WIDTH = 64, HEIGHT = 40, CYCLES = 24 };
    static BoatColor pixels[WIDTH * HEIGHT], first[2][WIDTH * HEIGHT];
    static BoatCpuView view; // Lives through every cycle, as the application's does.
    static Renderer3D renderer;
    static BoatSession session;
    Blob blobs[2] = { read_file("a.pack"), read_file("b.pack") };
    uint64_t last = 0;
    for (int i = 0; i < CYCLES; ++i) {
        int kind = i % 2;
        BoatWorldPackFailure f;
        CHECK(boat_world_pack_load_bytes(&pack, blobs[kind].bytes, blobs[kind].size, &f));
        CHECK(pack.map.generation > last && pack.surface.generation == pack.map.generation);
        last = pack.map.generation;
        CHECK(pack.world.identity.seed == 24u + (unsigned)kind);
        CHECK(!strcmp(pack.world.places[0].name, kind ? "PORT" : "HOME"));
        CHECK(boat_scenery_of(&pack.map)->mesh->vertices[121].y == (kind ? 9 : 5));
        // A loaded pack refuses another load and keeps its world.
        CHECK(!boat_world_pack_load_bytes(&pack, blobs[!kind].bytes, blobs[!kind].size, &f));
        CHECK(f.stage == BOAT_WORLD_PACK_OPEN && !strcmp(f.rule, "loaded"));
        CHECK(pack.map.generation == last);

        boat_session_init(&session, &pack.resources, boat_water_gentle());
        CHECK(boat_vec2_equals(session.boat.position, pack.world.spawn));
        for (int t = 0; t < 60; ++t)
            boat_session_step(&session, (BoatInput) { .throttle_rate = 1 });
        CHECK(boat_draw(&renderer, &view, pixels, WIDTH, HEIGHT, SESSION_VIEW(&session),
            &session.presentation, &session.world, BOAT_CAMERA_DEFAULT));
        if (i < 2)
            memcpy(first[kind], pixels, sizeof(pixels));
        CHECK(memcmp(first[kind], pixels, sizeof(pixels)) == 0);
        BoatMinimap chart;
        BoatWorldResources second;
        CHECK(boat_minimap_init(&chart, &pack.definition));
        CHECK(boat_world_resources_init(&second, &pack.definition));
        const BoatMapDescription *full = boat_scenery_of(&pack.map);
        boat_session_destroy(&session);
        CHECK(!boat_world_pack_leave(&pack));
        boat_minimap_destroy(&chart);
        CHECK(!boat_world_pack_leave(&pack));
        boat_cpu_view_release_map(&view);
        CHECK(!boat_world_pack_leave(&pack)); // The second resources alone.
        boat_world_resources_destroy(&second);
        boat_scenery_borrow(full);
        CHECK(!boat_world_pack_leave(&pack)); // A refusal changes nothing.
        CHECK(boat_world_resources_ready(&pack.resources) && boat_scenery_of(&pack.map) == full);
        boat_scenery_return(full);
        CHECK(boat_world_pack_leave(&pack) && clean() && boat_world_pack_leave(&pack));
        CHECK(!boat_generated_borrow(last));
    }
    CHECK(memcmp(first[0], first[1], sizeof(pixels)) != 0);
    boat_cpu_view_destroy(&view);
    renderer3d_destroy(&renderer);

    // Every open world in use, then every scenery slot.
    BoatWorldPack *packs = calloc(BOAT_GENERATED_WORLDS, sizeof(*packs));
    BoatWorldPackFailure f;
    CHECK(packs);
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        CHECK(boat_world_pack_load_bytes(&packs[i], blobs[i % 2].bytes, blobs[i % 2].size, &f));
    bool worlds = !boat_world_pack_load_bytes(&pack, blobs[0].bytes, blobs[0].size, &f);
    CHECK(worlds && f.stage == BOAT_WORLD_PACK_OPEN && !strcmp(f.rule, "worlds") && clean());
    for (int i = 1; i < BOAT_GENERATED_WORLDS; ++i) // The others stay as they are.
        CHECK(boat_world_pack_leave(&packs[i]) && packs[0].arena && boat_scenery_of(&packs[0].map));
    CHECK(boat_world_pack_leave(&packs[0]));
    free(packs);
    CHECK(boat_scenery_load_all(PROTEUS_SOURCE_DIR "/assets/"));
    // Beside every compiled map there is room for one world; the second is closed again.
    CHECK(boat_world_pack_load_bytes(&pack, blobs[0].bytes, blobs[0].size, &f));
    BoatWorldPack *other = calloc(1, sizeof(*other));
    CHECK(other && !boat_world_pack_load_bytes(other, blobs[1].bytes, blobs[1].size, &f));
    CHECK(f.stage == BOAT_WORLD_PACK_OPEN && !strcmp(f.rule, "scenery") && !other->arena);
    CHECK(boat_world_pack_leave(&pack) && clean());
    CHECK(boat_world_pack_load_bytes(other, blobs[1].bytes, blobs[1].size, &f));
    CHECK(boat_world_pack_leave(other));
    free(other);
    CHECK(boat_scenery_unload());
    free(blobs[0].bytes);
    free(blobs[1].bytes);
    return 0;
}

// Look for the actors and load in the frame that CPU and GPU consume. Use the
// silhouettes of the two hats, float, box rim and tails so paint can change.
typedef struct {
    int crew, workers, floats, crates, panes;
    unsigned fish, drying, dry, landed, on_line;
    bool carrying;
    BoatVec3 fisher, worker, crate, tail;
} LandingView;

static LandingView landing_view(
    const BoatGeneratedWorld *world, const BoatSceneBerth *berth, uint64_t tick, const Saltvik *sim)
{
    static WaterfrontSceneFrame frame;
    memset(&frame, 0, sizeof(frame));
    BoatVec3 origin = { -berth->x, 0, berth->z };
    boat_archipelago_evaluate(world, (BoatWater) { 0 }, boat_tick_seconds(tick), origin,
        (BoatVec3) { 0 }, sim, (BoatStandings) { 0 }, NULL, &frame);
    LandingView view = { 0 };
    for (int i = 0; i < frame.scenery_count; ++i) {
        Transform3D part = frame.scenery[i].transform;
        BoatVec3 size = part.scale;
        BoatVec3 p = boat_vec3_transform(
            boat_vec3_sub(part.position, origin), boat_mat4_rotate_y(-berth->heading));
        p.x = -p.x; // Distance along finger, then height and distance along wharf.
        if (size.x == .02f && size.y == 1.22f && size.z == .46f && frame.scenery[i].emissive)
            ++view.panes;
        if (size.x == .41f && size.y == .16f)
            ++view.crew, view.fisher = p;
        if (size.x == .38f && size.y == .19f)
            ++view.workers, view.worker = p;
        if (size.x == .22f && size.y == .32f)
            ++view.floats;
        if (size.x == .92f && size.z == .66f) {
            ++view.crates;
            view.crate = p;
            if (boat_vec3_dist(view.worker, p) < 1)
                view.carrying = true;
        }
        if (size.x == .25f && size.y == .14f) {
            ++view.fish;
            view.tail = p;
            if (p.z > 17 && p.x > 10 && p.x < 13) {
                if (frame.scenery[i].color.r == 118)
                    ++view.dry;
                else
                    ++view.drying;
            } else if (p.x > 3 && p.x < 5 && p.z < -.7f && p.z > -1.5f)
                ++view.landed;
            else if (hypotf(p.x, p.z) > 34 && p.y > 1.8f)
                ++view.on_line;
        }
    }
    return view;
}

static LandingView seek_landing(const BoatSceneBerth *berth, uint64_t tick, SaltvikConfig config)
{
    Saltvik sim;
    saltvik_init(&sim, config);
    saltvik_advance(&sim, tick, NULL, NULL);
    return landing_view(&pack.world, berth, tick, &sim);
}

static int delivery(const BoatSceneBerth *berth, SaltvikConfig config, unsigned home)
{
    CHECK(saltvik_bind(&pack.life, config));
    unsigned delay = (13306 - home) / (BOAT_TICK_HZ / 10);
    // Check both walks, handoff and the 120 s seam every tenth of a second.
    LandingView prev = seek_landing(berth, home, config);
    CHECK(prev.crates == 1 && prev.fish == 3 && fabsf(prev.crate.x) < .01f);
    for (unsigned step = 1; step <= delay + 432; ++step) {
        LandingView at = seek_landing(berth, home + step * (BOAT_TICK_HZ / 10), config);
        CHECK(at.workers == 1 && at.crew == 1 && !at.floats);
        CHECK(boat_vec3_dist(prev.worker, at.worker) < .16f);
        CHECK(at.worker.x >= 3 && at.worker.x <= 12 && at.worker.z <= 16.1f);
        CHECK(fabsf(at.worker.z) < .01f || at.worker.x > 11);
        CHECK(fabsf(at.worker.y - 3.34f) < .01f);
        CHECK(at.crates == (step < delay + 252));
        if (at.crates)
            CHECK(boat_vec3_dist(prev.crate, at.crate) < .42f);
        if (step >= delay + 12 && step <= delay + 182)
            CHECK(at.fish == 3 && boat_vec3_dist(at.crate, at.worker) < 1);
        if (step >= delay + 232 && step <= delay + 342)
            CHECK(at.fish == 3 && at.tail.z > 17 && at.tail.y > 3);
        prev = at;
    }
    return 0;
}

static int landing_work(const BoatSceneBerth *berth)
{
    SaltvikConfig config = saltvik_defaults();
    CHECK(!delivery(berth, config, 12610));
    LandingView fishing = seek_landing(berth, 77 * BOAT_TICK_HZ, config);
    CHECK(fishing.crew == 1 && fishing.floats == 1 && fishing.fish == 0);
    LandingView first = seek_landing(berth, 9665, config);
    CHECK(first.fish == 3 && first.on_line && first.floats);
    LandingView full = seek_landing(berth, 9845, config);
    CHECK(!full.floats && full.fish == 3 && full.crates == 1);
    CHECK(hypotf(full.crate.x, full.crate.z) > 42 && fabsf(full.crate.y - 1.203f) < .01f);
    CHECK(seek_landing(berth, 12946, config).landed == 3);
    CHECK(seek_landing(berth, 13305, config).landed == 3);
    CHECK(!seek_landing(berth, 13306, config).carrying);
    CHECK(seek_landing(berth, 13426, config).carrying);

    // Near has already left when the packed far route would start fishing.
    LandingView near = seek_landing(berth, 22410, config);
    CHECK(near.floats && near.on_line && near.drying == 3 && near.fish == 4);
    CHECK(!seek_landing(berth, 22710, config).floats);
    CHECK(!seek_landing(berth, 14400 + 9665, config).floats);
    LandingView again = seek_landing(berth, 22950, config);
    CHECK(again.floats && again.on_line == 2 && again.drying == 3 && again.fish == 6);
    CHECK(!seek_landing(berth, 23250, config).floats);

    // Rest begins at dusk (18:00 = tick 64800). The worker continues independently.
    const unsigned dusk = (18 - BOAT_START_HOUR) * BOAT_HOUR_TICKS;
    const unsigned dawn = dusk + 12 * BOAT_HOUR_TICKS;
    LandingView rest = seek_landing(berth, dusk, config);
    CHECK(!rest.floats && rest.crew == 1 && fabsf(rest.fisher.x) < .1f);
    LandingView walking = seek_landing(berth, dusk + 1440, config);
    CHECK(walking.crew == 1 && walking.fisher.x > 11 && walking.fisher.z < 0);
    LandingView home = seek_landing(berth, dusk + 2880, config);
    CHECK(!home.crew && home.panes == 2 && home.workers == 1);
    LandingView skipped = seek_landing(berth, 5 * SALTVIK_PERIOD + 9665, config);
    CHECK(!skipped.floats && !skipped.crew && !skipped.panes);
    CHECK(boat_vec3_dist(walking.fisher, seek_landing(berth, dawn - 1440, config).fisher) < .1f);
    // Seek both ways across the threshold, light switch and boarding plank,
    // including a day after the last sailing slot.
    for (unsigned day = 0; day <= 17; day += 17) {
        unsigned base = day * (unsigned)BOAT_DAY_TICKS;
        const unsigned ticks[] = { dawn, dawn - 1, dawn - 2880, dawn - 2881, dusk + 6480,
            dusk + 6479, dusk + 2880, dusk + 2879, dusk + 360, dusk, dusk - 1 };
        for (size_t i = 0; i < sizeof(ticks) / sizeof(*ticks); ++i) {
            unsigned t = ticks[i];
            LandingView at = seek_landing(berth, base + t, config);
            CHECK(at.crew == (t < dusk + 2880 || t >= dawn - 2880));
            CHECK(at.panes == (t >= dusk + 2880 && t < dusk + 6480 ? 2 : 0));
            if (t == dusk + 2879 || t == dawn - 2880)
                CHECK(fabsf(at.fisher.x - 13.95f) < .1f && fabsf(at.fisher.z + 16.2177f) < .1f);
            if (t == dusk + 360)
                CHECK(fabsf(at.fisher.x - 2.6f) < .1f);
        }
    }

    // The last delivery leaves work ashore after the 120th opportunity.
    LandingView final = seek_landing(berth, SALTVIK_TRIPS * SALTVIK_PERIOD, config);
    CHECK(final.worker.z > 2 && final.carrying);
    const unsigned idle[] = { 0, 5759, 15000 * BOAT_TICK_HZ };
    LandingView idle0 = seek_landing(berth, idle[0], config);
    for (size_t i = 0; i < sizeof(idle) / sizeof(*idle); ++i) {
        LandingView at = seek_landing(berth, idle[i], config);
        CHECK(!at.crates && !at.fish && !at.floats);
        CHECK(at.workers == 1 && boat_vec3_dist(idle0.worker, at.worker) < .01f);
    }

    config.seed = 1;
    CHECK(!delivery(berth, config, 12970));
    LandingView second = seek_landing(berth, 9665, config);
    CHECK(second.fish == 2 && second.on_line);
    LandingView recast = seek_landing(berth, 9950, config);
    CHECK(recast.floats && !recast.on_line && recast.fish == 2);
    LandingView extra = seek_landing(berth, 10025, config);
    CHECK(extra.floats && extra.on_line == 1 && extra.fish == 3);
    CHECK(!seek_landing(berth, 10205, config).floats);
    CHECK(seek_landing(berth, 13306, config).carrying);

    config.rack = 1;
    CHECK(saltvik_bind(&pack.life, config));
    CHECK(!seek_landing(berth, 13306, config).carrying);
    LandingView split = seek_landing(berth, 13426, config);
    CHECK(split.landed == 2 && split.carrying && split.fish == 3);

    // Check direct seeks against an independent forward run through blocked
    // actions, drying, collection and recovery. No preview may change live stocks.
    config = saltvik_defaults();
    config.rack = 1;
    CHECK(saltvik_bind(&pack.life, config));
    Saltvik sim;
    CHECK(saltvik_init(&sim, config));
    const unsigned ticks[] = { 9664, 9665, 13426, 15850, 20506, 27706, 37449, 37450, 41986, 42106,
        49426, 50880, 51850, 70906, 78106, 81665, 81840, 85426, 99706 };
    for (unsigned i = 0; i < sizeof(ticks) / sizeof(*ticks); ++i) {
        unsigned tick = ticks[i];
        CHECK(saltvik_advance(&sim, tick, NULL, NULL));
        SaltvikStock stock = saltvik_snapshot(&sim)->stock;
        LandingView at = seek_landing(berth, tick, config);
        CHECK(at.fish == stock.hold + stock.landing + stock.carried + stock.drying + stock.dry);
        CHECK(at.dry == stock.dry && at.drying == stock.drying && at.landed == stock.landing);
        if (tick == 20506)
            CHECK(fabsf(at.worker.x - 3.2f) < .01f && at.crates == 1);
        if (tick == 42106)
            CHECK(at.worker.z > 15 && !at.dry);
        if (tick == 50880)
            CHECK(at.worker.z > 3 && at.carrying);
    }

    // One landing place blocks slot two and the final slot. A retry
    // transfers the remaining catch from the moored skiff.
    config.landing = 1;
    CHECK(saltvik_bind(&pack.life, config));
    LandingView blocked = seek_landing(berth, SALTVIK_PERIOD + 9665, config);
    CHECK(!blocked.floats && blocked.fish == 3 && blocked.drying == 1 && blocked.crates == 1);
    CHECK(seek_landing(berth, 27346, config).landed == 1);
    LandingView last = seek_landing(berth, 119 * SALTVIK_PERIOD + 5760, config);
    CHECK(!last.floats && !last.landed);
    CHECK(seek_landing(berth, 1721136, config).landed == 1);
    CHECK(saltvik_bind(&pack.life, saltvik_defaults()));
    // LV3: Lofoten rorbu windows glow warmly at night and emit nothing in daytime.
    {
        WaterfrontSceneFrame fday = { 0 }, fnight = { 0 };
        fday.camera.position = fnight.camera.position = (BoatVec3) { -berth->x, 5.0f, berth->z };
        CHECK(waterfront_lighting_hour(12.0f, &fday.lighting));
        CHECK(waterfront_lighting_hour(22.0f, &fnight.lighting));
        boat_archipelago_rorbu_windows_evaluate(&pack.world, &fday);
        boat_archipelago_rorbu_windows_evaluate(&pack.world, &fnight);
        CHECK(fday.scenery_count == 0 && fnight.scenery_count >= 10);
        for (int i = 0; i < fnight.scenery_count; ++i)
            CHECK(fnight.scenery[i].emissive && fnight.scenery[i].color.r > 200);
    }
    return 0;
}

static int saltvik(void)
{
    CHECK(
        boat_world_pack_load(&pack, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    const BoatSceneDefinition *life = pack.world.life;
    const BoatSceneBerth *b = boat_scene_find_berth(life, "saltvika_landing");
    const BoatSceneService *service = saltvik_service(life);
    CHECK(service && b);
    static BoatSceneDefinition changed;
    changed = *life;
    changed.services[service - life->services].start_tick++;
    CHECK(!saltvik_service(&changed));
    CHECK(!landing_work(b));
    Saltvik sim;
    CHECK(saltvik_init(&sim, saltvik_defaults()) && saltvik_advance(&sim, 10205, NULL, NULL));
    BoatGeneratedWorld other = pack.world;
    other.life = &changed;
    CHECK(!landing_view(&other, b, 10205, &sim).crew);
    CHECK(!landing_view(&pack.world, b, 10205, NULL).crew);
    CHECK(!landing_view(&pack.world, b, 10206, &sim).crew);
    CHECK(landing_view(&pack.world, b, 10205, &sim).fish == 3);
    CHECK(saltvik_snapshot(&sim)->tick == 10205);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

// Cover the rectangle from bow to stern with five overlapping discs.
static bool afloat(const WaterfrontServiceHull *hull)
{
    float radius = hypotf(.5f * hull->spec.beam, .125f * hull->spec.length);
    for (int i = -2; i <= 2; ++i) {
        float along = .25f * i * hull->spec.length;
        BoatVec2 p = { -hull->position.x + along * sinf(hull->heading),
            hull->position.z - along * cosf(hull->heading) };
        if (!boat_map_water(&pack.resources.map, p, radius))
            return false;
    }
    return true;
}

// Try every possible decision at every fleet phase, even those the default seed
// skips. The five other services repeat exactly twenty skiff slots apart.
static int saltvik_separation(unsigned index)
{
    BoatSceneDefinition *life = &pack.life;
    const SaltvikTrip variants[] = { { SALTVIK_NONE, 0 }, { SALTVIK_FAR, SALTVIK_FAR_SHORT },
        { SALTVIK_FAR, SALTVIK_FAR_LONG }, { SALTVIK_NEAR, SALTVIK_NEAR_SHORT },
        { SALTVIK_NEAR, SALTVIK_NEAR_LONG } };
    enum { count = sizeof(variants) / sizeof(*variants), period = 288000 };
    static BoatVec2 positions[count][SALTVIK_PERIOD];
    static bool away[count][SALTVIK_PERIOD];
    SaltvikTrip first = life->saltvik.slots[0];
    for (int k = 0; k < count; ++k) {
        life->saltvik.slots[0] = variants[k];
        unsigned arc = variants[k].ground == SALTVIK_NEAR ? SALTVIK_NEAR_ARC : SALTVIK_FAR_ARC;
        unsigned back
            = (variants[k].ground == SALTVIK_NEAR ? 3 : 2) * arc + variants[k].dwell_ticks;
        for (unsigned t = 0; t < SALTVIK_PERIOD; ++t) {
            WaterfrontServiceHull h;
            CHECK(waterfront_service_hull(life, index, boat_tick_seconds(SALTVIK_DEPART + t), &h));
            unsigned phase = (SALTVIK_DEPART + t) % SALTVIK_PERIOD;
            positions[k][phase] = (BoatVec2) { -h.position.x, h.position.z };
            away[k][phase] = k && t < back;
            CHECK(h.owner == (away[k][phase] ? BOAT_OWNER_TRAVELLING : BOAT_OWNER_MOORED));
            if (!away[k][phase] || (t >= arc && t < arc + variants[k].dwell_ticks))
                CHECK(h.velocity.x == 0 && h.velocity.z == 0 && h.yaw_rate == 0);
            if (away[k][phase] || !t)
                CHECK(afloat(&h));
        }
    }
    life->saltvik.slots[0] = first;
    CHECK(life->service_count == 6 && life->vessel_count == 6);
    for (unsigned i = 0; i < life->service_count; ++i)
        if (&life->services[i] != saltvik_service(life))
            CHECK(life->services[i].repeat_ticks == period && life->services[i].runs == 6);
    for (unsigned t = 0; t < period; ++t) {
        for (unsigned v = 0; v < life->vessel_count; ++v) {
            WaterfrontServiceHull other;
            if (v == index || !waterfront_service_hull(life, v, boat_tick_seconds(t), &other))
                continue;
            for (int k = 0; k < count; ++k) {
                BoatVec2 p = positions[k][t % SALTVIK_PERIOD];
                double d = hypot(p.x + other.position.x, p.y - other.position.z);
                CHECK(d > 20 && (!away[k][t % SALTVIK_PERIOD] || d >= 100));
            }
        }
    }
    return 0;
}

static int saltvik_routes(void)
{
    CHECK(
        boat_world_pack_load(&pack, PROTEUS_SOURCE_DIR "/assets/worlds/lofoten/world.pack", NULL));
    BoatSceneDefinition *life = &pack.life;
    const BoatSceneVessel *v = boat_scene_find_vessel(life, "saltvik_skiff");
    const BoatSceneBerth *b = boat_scene_find_berth(life, "saltvika_landing");
    int route = boat_scene_find_route(life, "saltvik_fishing");
    CHECK(v && v->recipe == BOAT_SCENE_BERTH_SKIFF && b && b->empty && route >= 0);
    unsigned index = (unsigned)(v - life->vessels);
    const BoatSceneService *service = saltvik_service(life);
    CHECK(service && !saltvik_service(NULL));
    unsigned id = (unsigned)(service - life->services);
    CHECK(life->saltvik.slots[0].dwell_ticks == SALTVIK_FAR_SHORT
        && life->saltvik.slots[1].ground == SALTVIK_NEAR);
    // Seek between fishing, the short return legs, rest and the end of the schedule.
    const struct {
        unsigned tick;
        bool tied, moving, trail;
    } cases[] = { { 5759, true, false, false }, { 5760, false, false, false },
        { 6960, false, true, true }, { 9665, false, false, false }, { 12610, true, false, true },
        { 13400, true, false, false }, { 22690, false, false, false }, { 24150, false, true, true },
        { 27150, true, false, true }, { 78000, true, false, false }, { 150000, true, false, false },
        { 164200, false, true, false }, { 4 * 3600 * BOAT_TICK_HZ, true, false, false },
        { 22110, false, false, true } };
    static WaterfrontSceneFrame frame;
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        unsigned tick = cases[i].tick;
        double time = boat_tick_seconds(tick);
        WaterfrontServiceHull hull;
        CHECK(waterfront_service_hull(life, index, time, &hull));
        CHECK(hull.owner == (cases[i].tied ? BOAT_OWNER_MOORED : BOAT_OWNER_TRAVELLING));
        BoatVec2 pos = { -hull.position.x, hull.position.z };
        if (cases[i].tied)
            CHECK(hypot(pos.x - b->x, pos.y - b->z) < .001);
        CHECK((hypot(hull.velocity.x, hull.velocity.z) > 0) == cases[i].moving);
        if (tick == 9665)
            CHECK(hypot(pos.x + 18.916, pos.y + 138.680) < .001);
        if (tick == 22110 || tick == 9665) {
            CHECK(!waterfront_traffic_contact_height_scene(life, (BoatVec2) { b->x, b->z }, 0, .1f,
                .1f, .1f, -.2f, 1, (BoatWater) { 0 }, time, NULL));
            CHECK(waterfront_traffic_camera_clear_scene(
                life, (BoatVec3) { -b->x, 0, b->z }, time, .1f));
            CHECK(fabs(hypot(pos.x - b->x, pos.y - b->z) - (tick == 9665 ? 44 : sqrt(3) * 22))
                < .001);
        }
        WaterfrontTrafficContact contact;
        CHECK(waterfront_traffic_contact_height_scene(
            life, pos, 0, .1f, .1f, .1f, -.2f, 1, (BoatWater) { 0 }, time, &contact));
        CHECK(contact.vessel == route);
        CHECK(!waterfront_traffic_camera_clear_scene(life, hull.position, time, .1f));
        memset(&frame, 0, sizeof(frame));
        boat_archipelago_evaluate(&pack.world, (BoatWater) { 0 }, time, (BoatVec3) { 0 },
            (BoatVec3) { 0 }, NULL, (BoatStandings) { 0 }, NULL, &frame);
        CHECK(frame.traffic.hidden[route]);
        CHECK((frame.traffic.service_wake_count[index] > 0) == cases[i].trail);
        int lines = 0;
        const BoatVec3 *ties = pack.world.moorings[b - life->berths];
        for (int j = 0; j < frame.harbor.line_count; ++j) {
            Transform3D line = frame.harbor.lines[j];
            float along = .5f * line.scale.z * cosf(line.rotation.x);
            float x = line.position.x + along * sinf(line.rotation.y);
            float z = line.position.z + along * cosf(line.rotation.y);
            for (int end = 0; end < 2; ++end)
                lines += hypot(x - ties[end].x, z - ties[end].z) < .001;
        }
        CHECK(lines == (cases[i].tied ? 2 : 0));
    }
    CHECK(
        !waterfront_service_interval(life, id, boat_tick_seconds(22109), boat_tick_seconds(22711)));
    CHECK(
        waterfront_service_interval(life, id, boat_tick_seconds(25199), boat_tick_seconds(25201)));
    CHECK(!waterfront_service_interval(life, id, 660, 661));
    SaltvikConfig config = saltvik_defaults();
    config.seed = 1;
    CHECK(saltvik_bind(life, config));
    WaterfrontServiceHull h;
    CHECK(waterfront_service_hull(life, index, boat_tick_seconds(12610), &h));
    CHECK(h.owner == BOAT_OWNER_TRAVELLING);
    CHECK(waterfront_service_hull(life, index, boat_tick_seconds(12970), &h));
    CHECK(h.owner == BOAT_OWNER_MOORED);
    // A lower acceleration ceiling allows the packed halves but forbids the
    // thirds. Leave this otherwise valid service on the authored timetable.
    BoatRoutePath *base = &life->traffic.actors[route].open_path;
    double limit = base->pieces[0].shape.arc.max_acceleration;
    base->pieces[0].shape.arc.max_acceleration = 1.8;
    uint64_t duration;
    CHECK(boat_route_path_validate(base, &duration));
    CHECK(!saltvik_bind(life, saltvik_defaults()) && !saltvik_service(life));
    CHECK(waterfront_service_hull(life, index, 660, &h) && h.owner == BOAT_OWNER_TRAVELLING);
    base->pieces[0].shape.arc.max_acceleration = limit;
    CHECK(saltvik_bind(life, saltvik_defaults()));
    CHECK(waterfront_service_hull(life, index, 660, &h) && h.owner == BOAT_OWNER_MOORED);
    CHECK(!saltvik_separation(index));
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

static int primitives(void)
{
    static const struct {
        const char *text, *digest;
    } known[] = {
        { "", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" },
        { "abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" },
        { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" },
    };
    for (int i = 0; i < 3; ++i)
        for (size_t step = 1; step < 80; step += 13) {
            unsigned char digest[32];
            char hex[65];
            BoatSha256 sha;
            boat_sha256_init(&sha);
            size_t n = strlen(known[i].text);
            for (size_t at = 0; at < n; at += step)
                boat_sha256_add(&sha, known[i].text + at, n - at < step ? n - at : step);
            boat_sha256_finish(&sha, digest);
            for (int k = 0; k < 32; ++k)
                snprintf(hex + 2 * k, 3, "%02x", digest[k]);
            CHECK(!strcmp(hex, known[i].digest));
        }
    // A run of 'a': literal, then a match of 258 at distance 1, and so on. Any other size fails,
    // without a byte outside the output (an exact heap block for a sanitizer, and a guard here).
    unsigned char plain[5000];
    for (size_t i = 0; i < sizeof(plain); ++i)
        plain[i] = (unsigned char)(i % 7 ? i / 100 : 'a');
    size_t packed = 0;
    unsigned char *stream = boat_deflate(plain, sizeof(plain), &packed);
    CHECK(stream);
    for (size_t size = 0; size < sizeof(plain) + 300; size += size > 4900 ? 1 : 97) {
        unsigned char *out = malloc(size + 16);
        CHECK(out);
        memset(out, 0xA5, size + 16);
        CHECK(boat_inflate(stream, packed, out, size) == (size == sizeof(plain)));
        for (int k = 0; k < 16; ++k)
            CHECK(out[size + (size_t)k] == 0xA5);
        free(out);
    }
    for (size_t cut = 0; cut < packed; ++cut) {
        Blob in = copy(stream, cut);
        unsigned char *out = malloc(sizeof(plain));
        CHECK(out && !boat_inflate(in.bytes, in.size, out, sizeof(plain)));
        free(out);
        free(in.bytes);
    }
    uint32_t state = 1;
    for (int n = 0; n < 4000; ++n) { // Any damage: no more than the output is written.
        Blob in = copy(stream, packed);
        for (int k = 0; k < 2; ++k) {
            state = state * 1664525 + 1013904223;
            in.bytes[(state >> 8) % in.size] ^= (unsigned char)(1u << (state >> 29));
        }
        size_t size = n % 2 ? sizeof(plain) : 600;
        unsigned char *out = malloc(size);
        CHECK(out);
        boat_inflate(in.bytes, in.size, out, size);
        free(out);
        free(in.bytes);
    }
    free(stream);
    return 0;
}

// --- By hand, with a real pack -------------------------------------------------------------------

static double seconds(void)
{
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    return (double)now.tv_sec + now.tv_nsec * 1e-9;
}

// PARTS also times the index and the format rules alone, which need memory of their own.
static int load_by_hand(const char *path, bool parts)
{
    char line[512];
    BoatWorldPackFailure f;
    for (int i = 0; i < 5; ++i) {
        double start = seconds();
        if (!boat_world_pack_load(&pack, path, &f)) {
            boat_world_pack_failure_text(&f, line, sizeof(line));
            fprintf(stderr, "%s: refused: %s\n", path, line);
            return 1;
        }
        double loaded = seconds();
        if (!parts) {
            printf("load %.1f ms\n", 1e3 * (loaded - start));
            return !boat_world_pack_leave(&pack);
        }
        BoatMap map;
        CHECK(boat_map_init(&map, &pack.map));
        double built = seconds();
        Blob b = read_file(path);
        double read = seconds();
        CHECK(boat_world_pack_verify(b.bytes, b.size, NULL));
        double verified = seconds();
        printf("load %.1f ms, of which collision index %.1f ms (%zu bytes) and format %.1f ms; "
               "arena %zu bytes, struct %zu\n",
            1e3 * (loaded - start), 1e3 * (built - loaded), boat_map_bytes(&map),
            1e3 * (verified - read), pack.arena_bytes, sizeof(pack));
        boat_map_destroy(&map);
        free(b.bytes);
        if (i < 4)
            CHECK(boat_world_pack_leave(&pack) && clean());
    }
    const BoatGeneratedWorld *w = &pack.world;
    printf("work %llu units, %.2f %% of %llu\n", (unsigned long long)pack.work,
        100.0 * (double)pack.work / (double)BOAT_WORLD_PACK_WORK,
        (unsigned long long)BOAT_WORLD_PACK_WORK);
    printf("seed %u recipe %u (%s) hash %s water %zu scenery %zu berths %u services %u\n",
        (unsigned)w->identity.seed, w->identity.recipe, pack.coast_recipe,
        w->identity.content_sha256, pack.water.triangle_count, pack.scenery.triangle_count,
        pack.life.berth_count, pack.life.service_count);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

// Time one load with any budget, to relate units to time. Refusals are printed, not failures.
static int work_by_hand(const char *path, const char *limit)
{
    Blob b = read_file(path);
    BoatWorldPackFailure f;
    char line[512];
    double start = seconds();
    bool ok = boat_world_pack_load_work(&pack, b.bytes, b.size, strtoull(limit, NULL, 10), &f);
    double taken = seconds() - start;
    uint64_t work = ok ? pack.work : f.work;
    boat_world_pack_failure_text(&f, line, sizeof(line));
    printf("%.0f ms, %llu units, %.2f ns each: %s\n", 1e3 * taken, (unsigned long long)work,
        1e9 * taken / (double)(work ? work : 1), line);
    free(b.bytes);
    return !boat_world_pack_leave(&pack);
}

// The units a pack of the compiled bake (PROTEUS_ARCHIPELAGO_BAKE_DIR) would spend, bar its starts;
// SCENERY is the bake's scenery.bin.
static int compiled_work(const char *scenery)
{
    const BoatWorldDefinition *location = boat_location(BOAT_LOCATION_ARCHIPELAGO);
    BoatWork work = { .limit = UINT64_MAX };
    Blob b = read_file(scenery);
    uint32_t size = get32(b.bytes + 24);
    unsigned char *payload = malloc(size);
    CHECK(payload && boat_inflate_work(b.bytes + 32, get32(b.bytes + 28), payload, size, &work));
    free(payload);
    free(b.bytes);
    uint64_t inflate = work.used;
    BoatWorldResources resources;
    CHECK(boat_world_resources_init_work(&resources, location, &work));
    uint64_t index = work.used - inflate;
    CHECK(boat_scenery_load(location->map, scenery));
    const BoatWorldCheckInput input = { .resources = &resources,
        .scenery = boat_scenery_of(location->map),
        .cpu_water = boat_water_render_map(location->map)->mesh,
        .work = &work };
    size_t found = boat_world_check(&input, NULL, 0);
    printf("%s: %llu units: inflate %llu, index %llu, check %llu; %zu violations\n", scenery,
        (unsigned long long)work.used, (unsigned long long)inflate, (unsigned long long)index,
        (unsigned long long)(work.used - inflate - index), found);
    boat_world_resources_destroy(&resources);
    return !boat_scenery_release(location->map);
}

static size_t compared, differ;

static void same(bool equal, const char *what, size_t n)
{
    ++compared;
    if (!equal && ++differ <= 20)
        fprintf(stderr, "differs: %s [%zu]\n", what, n);
}

#define SAME(a, b, field, n) same(memcmp(&(a).field, &(b).field, sizeof((a).field)) == 0, #field, n)

static void same_text(const char *a, const char *b, const char *what, size_t n)
{
    same(!strcmp(a, b), what, n);
}

static void same_look(const BoatSceneAppearance *a, const BoatSceneAppearance *b, size_t n)
{
    SAME(*a, *b, length, n);
    SAME(*a, *b, beam, n);
    SAME(*a, *b, mast_height, n);
    SAME(*a, *b, hull, n);
    SAME(*a, *b, deck, n);
    SAME(*a, *b, trim, n);
    same_text(a->name, b->name, "painted name", n);
}

static void same_water(const Mesh3D *a, const Mesh3D *b, const char *what)
{
    same(a->triangle_count == b->triangle_count, what, SIZE_MAX);
    for (size_t t = 0; t < a->triangle_count && t < b->triangle_count; ++t) {
        for (int k = 0; k < 3; ++k) {
            const BoatVec3 *u = &a->vertices[a->triangles[t].vertices[k]];
            const BoatVec3 *v = &b->vertices[b->triangles[t].vertices[k]];
            same(memcmp(u, v, sizeof(*u)) == 0, what, t);
        }
        SAME(a->triangles[t], b->triangles[t], color, t);
    }
}

static void same_life(const BoatSceneDefinition *a, const BoatSceneDefinition *b)
{
#define SAME_LIFE(field) SAME(*a, *b, field, 0)
    SAME_LIFE(version);
    SAME_LIFE(entrance_present);
    SAME_LIFE(berths_present);
    SAME_LIFE(modules_present);
    SAME_LIFE(entrance_x);
    SAME_LIFE(entrance_z);
    SAME_LIFE(entrance_width);
    SAME_LIFE(berth_count);
    SAME_LIFE(module_count);
    SAME_LIFE(modules);
    SAME_LIFE(traffic_present);
    SAME_LIFE(traffic.actor_count);
    SAME_LIFE(traffic.fishing_workboats);
    SAME_LIFE(gulls_present);
    SAME_LIFE(gulls.flock_count);
    SAME_LIFE(services_present);
    SAME_LIFE(vessel_count);
    SAME_LIFE(service_count);
    SAME_LIFE(work_present);
    SAME_LIFE(work_count);
    SAME_LIFE(work_boat);
    SAME_LIFE(work_boat_count);
    SAME_LIFE(work_boat_start);
    SAME_LIFE(work_notice);
    for (size_t n = 0; n < BOAT_SCENE_BERTHS; ++n) {
        const BoatSceneBerth *p = &a->berths[n], *q = &b->berths[n];
        same_text(p->id, q->id, "berth", n);
        SAME(*p, *q, recipe, n);
        SAME(*p, *q, mooring, n);
        SAME(*p, *q, x, n);
        SAME(*p, *q, z, n);
        SAME(*p, *q, heading, n);
        SAME(*p, *q, empty, n);
        same_look(&p->appearance, &q->appearance, n);
    }
    for (size_t n = 0; n < WATERFRONT_ROUTE_ACTORS; ++n) {
        const WaterfrontRouteActor *p = &a->traffic.actors[n], *q = &b->traffic.actors[n];
        same_text(p->id, q->id, "route", n);
        SAME(*p, *q, shape, n);
        SAME(*p, *q, recipe, n);
        SAME(*p, *q, retain, n);
        SAME(*p, *q, bridge, n);
        SAME(*p, *q, speed, n);
        SAME(*p, *q, accel, n);
        SAME(*p, *q, phase, n);
        SAME(*p, *q, period, n);
        SAME(*p, *q, point_count, n);
        SAME(*p, *q, stop_count, n);
        SAME(*p, *q, points, n);
        SAME(*p, *q, stops, n);
        SAME(*p, *q, origin_x, n);
        SAME(*p, *q, origin_z, n);
        SAME(*p, *q, long_radius, n);
        SAME(*p, *q, short_radius, n);
        SAME(*p, *q, start_distance, n);
        SAME(*p, *q, turn_radius, n);
        if (p->shape != WATERFRONT_ROUTE_OPEN_PATH || q->shape != WATERFRONT_ROUTE_OPEN_PATH)
            continue;
        SAME(*p, *q, open_path.count, n);
        SAME(*p, *q, open_path.loop, n);
        for (unsigned k = 0; k < p->open_path.count; ++k) {
            const BoatRoutePathPiece *u = &p->open_path.pieces[k], *v = &q->open_path.pieces[k];
            SAME(*u, *v, kind, k);
            SAME(*u, *v, dwell_ticks, k);
            if (u->kind == BOAT_ROUTE_PATH_LINE)
                SAME(*u, *v, shape.line, k); // Eight 8-byte fields: no padding.
            else
                SAME(*u, *v, shape.arc, k);
        }
    }
    for (size_t n = 0; n < BOAT_SCENE_VESSELS; ++n) {
        same_text(a->vessels[n].id, b->vessels[n].id, "vessel", n);
        SAME(a->vessels[n], b->vessels[n], recipe, n);
        same_look(&a->vessels[n].appearance, &b->vessels[n].appearance, n);
    }
    for (size_t n = 0; n < BOAT_SCENE_SERVICES; ++n) {
        const BoatSceneService *p = &a->services[n], *q = &b->services[n];
        same_text(p->id, q->id, "service", n);
        same_text(p->vessel, q->vessel, "service vessel", n);
        same_text(p->berth, q->berth, "service berth", n);
        same_text(p->route, q->route, "service route", n);
        SAME(*p, *q, kind, n);
        SAME(*p, *q, dock_piece, n);
        SAME(*p, *q, start_tick, n);
        SAME(*p, *q, repeat_ticks, n);
        SAME(*p, *q, runs, n);
        SAME(*p, *q, later_count, n);
        for (int k = 0; k < BOAT_SERVICE_MAX_STOPS - 1; ++k) {
            same_text(p->later[k].berth, q->later[k].berth, "later berth", n);
            SAME(*p, *q, later[k].dock_piece, n);
        }
    }
    for (size_t n = 0; n < WATERFRONT_FLOCKS; ++n) {
        const WaterfrontFlock *p = &a->gulls.flocks[n], *q = &b->gulls.flocks[n];
        same_text(p->id, q->id, "flock", n);
        SAME(*p, *q, recipe, n);
        SAME(*p, *q, x, n);
        SAME(*p, *q, z, n);
        SAME(*p, *q, count, n);
        SAME(*p, *q, seed, n);
        SAME(*p, *q, phase, n);
        SAME(*p, *q, radius, n);
        SAME(*p, *q, height, n);
        SAME(*p, *q, rate, n);
        SAME(*p, *q, follow_actor, n);
        SAME(*p, *q, implicit_cues, n);
        SAME(*p, *q, cue_count, n);
        SAME(*p, *q, cues, n);
    }
}

// The compiled bake (PROTEUS_ARCHIPELAGO_BAKE_DIR) and SCENERY, its scenery.bin, against the pack.
static int compare(const char *path, const char *scenery)
{
    char line[512];
    BoatWorldPackFailure f;
    if (!boat_world_pack_load(&pack, path, &f)) {
        boat_world_pack_failure_text(&f, line, sizeof(line));
        fprintf(stderr, "%s: refused: %s\n", path, line);
        return 1;
    }
    const BoatGeneratedWorld *a = &pack.world, *b = &boat_archipelago_world;
    same_water(a->map->mesh, b->map->mesh, "navigation water");
    same_water(a->water_surface->mesh, b->water_surface->mesh, "drawn water");
    SAME(*a->map, *b->map, bridge_first_triangle, 0);
    SAME(*a->water_surface, *b->water_surface, bridge_first_triangle, 0);
    same_life(a->life, b->life);
    SAME(*a, *b, spawn, 0);
    SAME(*a, *b, spawn_heading, 0);
    SAME(*a, *b, ground.columns, 0);
    SAME(*a, *b, ground.rows, 0);
    SAME(*a, *b, ground.x0, 0);
    SAME(*a, *b, ground.z0, 0);
    SAME(*a, *b, ground.step, 0);
    if (a->ground.columns == b->ground.columns && a->ground.rows == b->ground.rows)
        for (int n = 0; n < a->ground.columns * a->ground.rows; ++n)
            same(a->ground.cm[n] == b->ground.cm[n], "ground", (size_t)n);
    SAME(*a, *b, place_count, 0);
    for (size_t n = 0; n < a->place_count && n < b->place_count; ++n) {
        same_text(a->places[n].name, b->places[n].name, "place", n);
        SAME(a->places[n], b->places[n], position, n);
        SAME(a->places[n], b->places[n], radius, n);
    }
    SAME(*a, *b, mooring_count, 0);
    for (size_t n = 0; n < a->mooring_count && n < b->mooring_count; ++n)
        same(!memcmp(a->moorings[n], b->moorings[n], sizeof(a->moorings[n])), "mooring", n);
    SAME(*a, *b, window_count, 0);
    for (size_t n = 0; n < a->window_count && n < b->window_count; ++n)
        same(!memcmp(&a->windows[n], &b->windows[n], sizeof(a->windows[n])), "window", n);
    SAME(*a, *b, lantern_count, 0);
    for (size_t n = 0; n < a->lantern_count && n < b->lantern_count; ++n)
        same(!memcmp(&a->lanterns[n], &b->lanterns[n], sizeof(a->lanterns[n])), "lantern", n);
    SAME(*a, *b, resident_count, 0);
    SAME(*a, *b, prop_count, 0);
    if (scenery) {
        CHECK(boat_scenery_load(b->map, scenery));
        const BoatMapDescription *p = boat_scenery_of(a->map), *q = boat_scenery_of(b->map);
        SAME(*p, *q, bridge_first_triangle, 0);
        same_water(p->mesh, q->mesh, "scenery");
        CHECK(boat_scenery_release(b->map));
    }
    printf("compared %zu values, %zu differ; only in the pack: %zu starts, identity %d\n", compared,
        differ, a->start_count, a->identity.seed_set);
    CHECK(boat_world_pack_leave(&pack));
    return differ != 0;
}

static int image(const char *path, const char *out)
{
    static BoatSession session;
    static BoatCpuView view;
    static Renderer3D renderer;
    enum { WIDTH = 640, HEIGHT = 360 };
    static BoatColor pixels[WIDTH * HEIGHT];
    CHECK(boat_world_pack_load(&pack, path, NULL));
    boat_session_init(&session, &pack.resources, boat_water_gentle());
    session.boat.heading = pack.world.spawn_heading;
    for (int t = 0; t < 360; ++t)
        boat_session_step(&session, (BoatInput) { 0 });
    CHECK(boat_draw(&renderer, &view, pixels, WIDTH, HEIGHT, SESSION_VIEW(&session),
        &session.presentation, &session.world, BOAT_CAMERA_DEFAULT));
    CHECK(boat_image_write_png_rgba(out, WIDTH, HEIGHT, (const uint8_t *)pixels));
    boat_session_destroy(&session);
    boat_cpu_view_destroy(&view);
    renderer3d_destroy(&renderer);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = { TEST_CASE(primitives), TEST_CASE(contents),
        TEST_CASE(renamed), TEST_CASE(verdicts), SLOW_CASE(saltvik), SLOW_CASE(saltvik_routes),
        TEST_CASE(loads), TEST_CASE(files), SLOW_CASE(truncation), SLOW_CASE(flips),
        SLOW_CASE(extremes), SLOW_CASE(sealed_flips), SLOW_CASE(random_damage),
        SLOW_CASE(mutations), SLOW_CASE(lifetime), SLOW_CASE(budget_stops), SLOW_CASE(budget) };
    if (argc == 3 && !strcmp(argv[1], "--load"))
        return load_by_hand(argv[2], true);
    if (argc == 3 && !strcmp(argv[1], "--load-once"))
        return load_by_hand(argv[2], false);
    if (argc == 3 && !strcmp(argv[1], "--compiled-work"))
        return compiled_work(argv[2]);
    if (argc == 4 && !strcmp(argv[1], "--work"))
        return work_by_hand(argv[2], argv[3]);
    if ((argc == 3 || argc == 4) && !strcmp(argv[1], "--compare"))
        return compare(argv[2], argc == 4 ? argv[3] : NULL);
    if (argc == 4 && !strcmp(argv[1], "--image"))
        return image(argv[2], argv[3]);
    if (argc < 2) {
        fprintf(stderr,
            "Usage: %s FIXTURES [--list | --case NAME] | --load PACK | --load-once PACK | "
            "--work PACK UNITS | --compiled-work SCENERY | "
            "--compare PACK [SCENERY] | --image PACK OUT.png\n",
            argv[0]);
        return 2;
    }
    fixtures = argv[1];
    argv[1] = argv[0];
    int result = test_cases_main(cases, TEST_CASE_COUNT(cases), argc - 1, argv + 1);
    if (!result)
        puts("boat_world_pack=ok");
    return result;
}
