#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#endif
#include "plugins/boat_music_package.h"
#include "lua.h"
#include "plugins/boat_plugin_image.h"
#include "plugins/boat_plugin_lua.h"
#include "json/boat_json.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

typedef struct {
    uint32_t state[8];
    uint64_t bytes;
    unsigned used;
    unsigned char block[64];
} Sha;
static uint32_t rotate(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }
static void sha_block(Sha *s)
{
    static const uint32_t k[64] = { 0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b,
        0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
        0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6,
        0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d,
        0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
        0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585,
        0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
        0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa,
        0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    uint32_t w[64];
    for (unsigned i = 0; i < 16; i++)
        w[i] = (uint32_t)s->block[i * 4] << 24 | (uint32_t)s->block[i * 4 + 1] << 16
            | (uint32_t)s->block[i * 4 + 2] << 8 | s->block[i * 4 + 3];
    for (unsigned i = 16; i < 64; i++) {
        uint32_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (rotate(a, 7) ^ rotate(a, 18) ^ (a >> 3)) + w[i - 7]
            + (rotate(b, 17) ^ rotate(b, 19) ^ (b >> 10));
    }
    uint32_t a = s->state[0], b = s->state[1], c = s->state[2], d = s->state[3], e = s->state[4],
             f = s->state[5], g = s->state[6], h = s->state[7];
    for (unsigned i = 0; i < 64; i++) {
        uint32_t t = h + (rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25)) + ((e & f) ^ (~e & g))
            + k[i] + w[i];
        uint32_t u = (rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t;
        d = c;
        c = b;
        b = a;
        a = t + u;
    }
    s->state[0] += a;
    s->state[1] += b;
    s->state[2] += c;
    s->state[3] += d;
    s->state[4] += e;
    s->state[5] += f;
    s->state[6] += g;
    s->state[7] += h;
}
static Sha sha_new(void)
{
    return (Sha) { .state = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f,
                       0x9b05688c, 0x1f83d9ab, 0x5be0cd19 } };
}
static void sha_add(Sha *s, const void *bytes, size_t n)
{
    const unsigned char *p = bytes;
    s->bytes += n;
    while (n) {
        unsigned take = 64 - s->used;
        if (take > n)
            take = (unsigned)n;
        memcpy(s->block + s->used, p, take);
        s->used += take;
        p += take;
        n -= take;
        if (s->used == 64) {
            sha_block(s);
            s->used = 0;
        }
    }
}
static void sha_end(Sha *s, unsigned char out[32])
{
    uint64_t bits = s->bytes * 8;
    unsigned char one = 0x80, zero = 0;
    sha_add(s, &one, 1);
    while (s->used != 56)
        sha_add(s, &zero, 1);
    unsigned char tail[8];
    for (unsigned i = 0; i < 8; i++)
        tail[i] = (unsigned char)(bits >> (56 - i * 8));
    sha_add(s, tail, 8);
    for (unsigned i = 0; i < 32; i++)
        out[i] = (unsigned char)(s->state[i / 4] >> (24 - (i % 4) * 8));
}
static void hex(const unsigned char raw[32], char out[65])
{
    static const char digits[] = "0123456789abcdef";
    for (unsigned i = 0; i < 32; i++) {
        out[i * 2] = digits[raw[i] >> 4];
        out[i * 2 + 1] = digits[raw[i] & 15];
    }
    out[64] = 0;
}

static BoatPluginStatus fail(BoatPluginDiagnostic *d, BoatPluginStatus status, const char *file,
    const char *field, const char *format, ...)
{
    if (!d)
        return status;
    d->status = status;
    snprintf(d->file, sizeof(d->file), "%s", file);
    snprintf(d->field, sizeof(d->field), "%s", field);
    va_list args;
    va_start(args, format);
    vsnprintf(d->message, sizeof(d->message), format, args);
    va_end(args);
    return status;
}
static bool id_valid(const char *id, size_t capacity)
{
    const char *end = memchr(id, 0, capacity);
    if (!end || end == id || id[0] < 'a' || id[0] > 'z')
        return false;
    for (const char *p = id; p < end; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || strchr("._-", *p)))
            return false;
    return true;
}
static bool path_valid(const char *path)
{
    size_t n = strlen(path);
    if (n < 6 || n > 36 || strcmp(path + n - 5, ".json"))
        return false;
    size_t stem = n - 5;
    if (stem > 31 || path[0] < 'a' || path[0] > 'z')
        return false;
    for (size_t i = 0; i < stem; i++)
        if (!((path[i] >= 'a' && path[i] <= 'z') || (path[i] >= '0' && path[i] <= '9')
                || path[i] == '_' || path[i] == '-'))
            return false;
    char name[32];
    memcpy(name, path, stem);
    name[stem] = 0;
    if (!strcmp(name, "con") || !strcmp(name, "prn") || !strcmp(name, "aux")
        || !strcmp(name, "nul"))
        return false;
    return !(stem == 4 && (!memcmp(name, "com", 3) || !memcmp(name, "lpt", 3)) && name[3] >= '1'
        && name[3] <= '9');
}
typedef struct {
    const char *text;
    jsmntok_t tokens[512];
    int count;
    const char *file;
    BoatPluginDiagnostic *d;
} Json;
static bool json_open(
    Json *j, const char *text, size_t size, const char *file, BoatPluginDiagnostic *d)
{
    *j = (Json) { .text = text, .file = file, .d = d };
    j->count = boat_json_parse(text, size, j->tokens, 512);
    if (j->count < 0) {
        fail(d, BOAT_PLUGIN_SCHEMA, file, "", "must be one bounded JSON object");
        return false;
    }
    return true;
}
static bool json_fields(Json *j, int object, const char *const *keys, unsigned n, const char *path)
{
    if (j->tokens[object].type != JSMN_OBJECT) {
        fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, path, "must be an object");
        return false;
    }
    for (unsigned k = 0; k < n; k++)
        if (boat_json_member(j->text, j->tokens, j->count, object, keys[k]) < 0) {
            fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, path,
                "required field '%s' is missing or repeated", keys[k]);
            return false;
        }
    for (int i = object + 1; i < boat_json_next(j->tokens, j->count, object);
        i = boat_json_next(j->tokens, j->count, i + 1)) {
        char key[64];
        // Schema keys are literal ASCII. Do not let an escaped spelling alias a raw lookup.
        if (memchr(j->text + j->tokens[i].start, '\\',
                (size_t)(j->tokens[i].end - j->tokens[i].start))) {
            fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, path, "escaped member names are not allowed");
            return false;
        }
        if (!boat_json_text(j->text, &j->tokens[i], key, sizeof(key))) {
            fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, path, "unreadable key");
            return false;
        }
        bool found = false;
        for (unsigned k = 0; k < n; k++)
            found |= !strcmp(key, keys[k]);
        if (!found) {
            fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, path, "unknown field '%s'", key);
            return false;
        }
    }
    return true;
}
static int member(Json *j, int object, const char *key)
{
    return boat_json_member(j->text, j->tokens, j->count, object, key);
}
static bool json_text(Json *j, int object, const char *key, char *out, size_t cap)
{
    int i = member(j, object, key);
    if (i < 0 || !boat_json_text(j->text, &j->tokens[i], out, cap)) {
        fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, key, "must be a bounded printable ASCII string");
        return false;
    }
    return true;
}
static bool json_integer(
    Json *j, int object, const char *key, unsigned low, unsigned high, unsigned *out)
{
    int i = member(j, object, key), value;
    if (i < 0 || !boat_json_int(j->text, &j->tokens[i], &value) || value < (int)low
        || value > (int)high) {
        fail(j->d, BOAT_PLUGIN_SCHEMA, j->file, key, "must be an integer in %u..%u", low, high);
        return false;
    }
    *out = (unsigned)value;
    return true;
}
typedef struct {
    char path[40], digest[65];
    unsigned bytes;
} Asset;
static bool manifest(
    const BoatPluginBundle *b, BoatMusicPackage *p, Asset *a, BoatPluginDiagnostic *d)
{
    static const char *const keys[] = { "id", "name", "api", "kind", "entry", "location",
        "capabilities", "state_version", "assets" };
    static const char *const asset_keys[] = { "id", "path", "format", "bytes", "sha256" };
    Json j;
    if (!json_open(&j, b->manifest, b->manifest_size, "plugin.json", d)
        || !json_fields(&j, 0, keys, 9, "")) {
        d->status = BOAT_PLUGIN_MANIFEST;
        return false;
    }
    char text[64];
    unsigned number;
    if (!json_text(&j, 0, "id", p->id, sizeof(p->id)) || !id_valid(p->id, sizeof(p->id))
        || !json_text(&j, 0, "name", p->name, sizeof(p->name))
        || !json_integer(&j, 0, "api", 1, 1, &number)
        || !json_integer(&j, 0, "state_version", 1, 1, &number))
        goto bad;
    if (!json_text(&j, 0, "kind", text, sizeof(text)) || strcmp(text, "free")) {
        fail(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "kind",
            "AM1 audition supports free packages only");
        return false;
    }
    if (!json_text(&j, 0, "entry", text, sizeof(text)) || strcmp(text, "main.lua"))
        goto bad;
    if (!json_text(&j, 0, "location", text, sizeof(text))
        || (strcmp(text, "outer") && strcmp(text, "basin")))
        goto bad;
    int caps = member(&j, 0, "capabilities");
    if (j.tokens[caps].type != JSMN_ARRAY || j.tokens[caps].size != 2
        || !boat_json_text(j.text, &j.tokens[caps + 1], text, sizeof(text))
        || strcmp(text, "free.define")
        || !boat_json_text(j.text, &j.tokens[caps + 2], text, sizeof(text))
        || strcmp(text, "music.define")) {
        fail(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "capabilities",
            "must be [free.define, music.define] for the standalone AM1 audition");
        return false;
    }
    int assets = member(&j, 0, "assets");
    if (j.tokens[assets].type != JSMN_ARRAY || j.tokens[assets].size != 1
        || !json_fields(&j, assets + 1, asset_keys, 5, "assets[1]"))
        goto bad;
    int at = assets + 1;
    if (!json_text(&j, at, "id", p->bank_id, sizeof(p->bank_id))
        || !id_valid(p->bank_id, sizeof(p->bank_id))
        || !json_text(&j, at, "path", a->path, sizeof(a->path)) || !path_valid(a->path)
        || !json_text(&j, at, "format", text, sizeof(text)) || strcmp(text, "proteus.synth-bank.v1")
        || !json_integer(&j, at, "bytes", 1, BOAT_MUSIC_BANK_MAX, &a->bytes)
        || !json_text(&j, at, "sha256", a->digest, sizeof(a->digest)) || strlen(a->digest) != 64)
        goto bad;
    for (unsigned i = 0; i < 64; i++)
        if (!((a->digest[i] >= '0' && a->digest[i] <= '9')
                || (a->digest[i] >= 'a' && a->digest[i] <= 'f')))
            goto bad;
    return true;
bad:
    if (d->status == BOAT_PLUGIN_OK)
        fail(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "", "invalid AM1 manifest value");
    else
        d->status = BOAT_PLUGIN_MANIFEST;
    return false;
}
static bool bank_decode(const char *bytes, size_t size, const Asset *asset, BoatMusicPackage *p,
    BoatPluginDiagnostic *d)
{
    unsigned char raw[32];
    Sha sha = sha_new();
    sha_add(&sha, bytes, size);
    sha_end(&sha, raw);
    hex(raw, p->bank_digest);
    if (size != asset->bytes || strcmp(p->bank_digest, asset->digest)) {
        fail(d, BOAT_PLUGIN_SCHEMA, asset->path, "sha256",
            "bank byte count or SHA-256 does not match manifest");
        return false;
    }
    static const char *const keys[] = { "version", "format", "voices" };
    static const char *const voice_keys[]
        = { "id", "wave", "attack_ms", "release_ms", "polyphony" };
    Json j;
    if (!json_open(&j, bytes, size, asset->path, d) || !json_fields(&j, 0, keys, 3, ""))
        return false;
    unsigned version;
    char text[64];
    if (!json_integer(&j, 0, "version", 1, 1, &version)
        || !json_text(&j, 0, "format", text, sizeof(text)) || strcmp(text, "proteus.synth-bank"))
        goto bad;
    int voices = member(&j, 0, "voices");
    if (j.tokens[voices].type != JSMN_ARRAY || j.tokens[voices].size < 1
        || j.tokens[voices].size > BOAT_MUSIC_PARTS_MAX)
        goto bad;
    p->voice_count = (unsigned)j.tokens[voices].size;
    int at = voices + 1;
    unsigned polyphony = 0;
    for (unsigned i = 0; i < p->voice_count; i++, at = boat_json_next(j.tokens, j.count, at)) {
        BoatMusicVoice *v = &p->voices[i];
        if (!json_fields(&j, at, voice_keys, 5, "voices")
            || !json_text(&j, at, "id", v->id, sizeof(v->id)) || !id_valid(v->id, sizeof(v->id))
            || !json_text(&j, at, "wave", text, sizeof(text))
            || !json_integer(&j, at, "attack_ms", 4, 500, &v->attack_ms)
            || !json_integer(&j, at, "release_ms", 10, 2000, &v->release_ms)
            || !json_integer(&j, at, "polyphony", 1, 4, &v->polyphony))
            goto bad;
        static const char *const waves[] = { "sine", "triangle", "saw", "square", "boating-keys",
            "boating-hum", "boating-bass" };
        unsigned wave = 0;
        while (wave < sizeof(waves) / sizeof(waves[0]) && strcmp(text, waves[wave]))
            wave++;
        if (wave == sizeof(waves) / sizeof(waves[0]))
            goto bad;
        v->wave = (BoatMusicWave)wave;
        if (wave >= BOAT_MUSIC_BOATING_KEYS
            && (v->attack_ms != (wave == BOAT_MUSIC_BOATING_HUM ? 75u : 12u)
                || v->release_ms != 10)) {
            fail(d, BOAT_PLUGIN_SCHEMA, asset->path, "voices",
                "boating voice recipes require their reference attack and 10 ms retirement bound");
            return false;
        }
        polyphony += v->polyphony;
        for (unsigned k = 0; k < i; k++)
            if (!strcmp(v->id, p->voices[k].id))
                goto bad;
    }
    if (polyphony > 32)
        goto bad;
    return true;
bad:
    if (d->status == BOAT_PLUGIN_OK)
        fail(d, BOAT_PLUGIN_SCHEMA, asset->path, "voices", "invalid or duplicate voice definition");
    return false;
}

typedef struct {
    BoatMusicPackage *p;
    BoatPluginDiagnostic *d;
    bool failed;
} Decode;
static bool lua_fail(Decode *c, const char *field, const char *message)
{
    if (!c->failed)
        fail(c->d, BOAT_PLUGIN_SCHEMA, "main.lua", field, "%s", message);
    c->failed = true;
    return false;
}
static bool fields_with_optional(lua_State *L, int index, const char *const *keys, unsigned count,
    const char *const *optional, unsigned opt_count, Decode *c, const char *path)
{
    index = lua_absindex(L, index);
    if (lua_type(L, index) != LUA_TTABLE)
        return lua_fail(c, path, "must be a table");
    for (unsigned i = 0; i < count; i++) {
        lua_pushstring(L, keys[i]);
        lua_rawget(L, index);
        bool absent = lua_isnil(L, -1);
        lua_pop(L, 1);
        if (absent)
            return lua_fail(c, path, "required field is missing");
    }
    lua_pushnil(L);
    while (lua_next(L, index)) {
        bool known = false;
        if (lua_type(L, -2) == LUA_TSTRING) {
            size_t n;
            const char *key = lua_tolstring(L, -2, &n);
            for (unsigned k = 0; k < count; k++)
                known |= strlen(keys[k]) == n && !memcmp(key, keys[k], n);
            for (unsigned k = 0; k < opt_count; k++)
                known |= strlen(optional[k]) == n && !memcmp(key, optional[k], n);
        }
        lua_pop(L, 1);
        if (!known) {
            lua_pop(L, 1);
            return lua_fail(c, path, "unknown field");
        }
    }
    return true;
}
static bool fields(
    lua_State *L, int index, const char *const *keys, unsigned count, Decode *c, const char *path)
{
    return fields_with_optional(L, index, keys, count, NULL, 0, c, path);
}
static bool array(lua_State *L, int index, unsigned low, unsigned high, unsigned *count, Decode *c,
    const char *path)
{
    index = lua_absindex(L, index);
    if (lua_type(L, index) != LUA_TTABLE)
        return lua_fail(c, path, "must be a dense array");
    size_t n = lua_rawlen(L, index);
    if (n < low || n > high)
        return lua_fail(c, path, "array count is outside the host limit");
    unsigned seen = 0;
    lua_pushnil(L);
    while (lua_next(L, index)) {
        int exact;
        lua_Integer key = lua_tointegerx(L, -2, &exact);
        bool valid = lua_type(L, -2) == LUA_TNUMBER && exact && key >= 1 && (uint64_t)key <= n;
        lua_pop(L, 1);
        if (!valid) {
            lua_pop(L, 1);
            return lua_fail(c, path, "must be a dense array without extra keys");
        }
        seen++;
    }
    if (seen != n)
        return lua_fail(c, path, "array has holes");
    *count = (unsigned)n;
    return true;
}
static void field(lua_State *L, int index, const char *key)
{
    index = lua_absindex(L, index);
    lua_pushstring(L, key);
    lua_rawget(L, index);
}
static bool string_value(
    lua_State *L, int index, char *out, size_t cap, Decode *c, const char *path)
{
    size_t n;
    const char *value = lua_type(L, index) == LUA_TSTRING ? lua_tolstring(L, index, &n) : NULL;
    if (!value || n == 0 || n >= cap || memchr(value, 0, n))
        return lua_fail(c, path, "must be a bounded identifier string");
    memcpy(out, value, n);
    out[n] = 0;
    if (!id_valid(out, cap))
        return lua_fail(c, path, "invalid identifier");
    return true;
}
static bool string_field(
    lua_State *L, int index, const char *key, char *out, size_t cap, Decode *c, const char *path)
{
    field(L, index, key);
    bool ok = string_value(L, -1, out, cap, c, path);
    lua_pop(L, 1);
    return ok;
}
static bool integer_field(lua_State *L, int index, const char *key, unsigned low, unsigned high,
    unsigned *out, Decode *c, const char *path)
{
    field(L, index, key);
    int exact = 0;
    lua_Integer value = lua_tointegerx(L, -1, &exact);
    bool ok = lua_type(L, -1) == LUA_TNUMBER && exact && value >= (lua_Integer)low
        && value <= (lua_Integer)high;
    lua_pop(L, 1);
    if (!ok)
        return lua_fail(c, path, "must be an integer within the field's host limit");
    *out = (unsigned)value;
    return true;
}
static bool control(
    lua_State *L, int index, const char *key, uint16_t *out, Decode *c, const char *path)
{
    field(L, index, key);
    bool number = lua_type(L, -1) == LUA_TNUMBER;
    double value = lua_tonumber(L, -1);
    lua_pop(L, 1);
    if (!number || !isfinite(value) || value < 0 || value > 1)
        return lua_fail(c, path, "control must be finite in 0..1");
    *out = (uint16_t)floor(value * 65535 + .5);
    return true;
}
static int part_index(const BoatMusicPackage *p, const char *id)
{
    for (unsigned i = 0; i < p->part_count; i++)
        if (!strcmp(id, p->parts[i].id))
            return (int)i;
    return -1;
}
static int note_order(const void *aa, const void *bb)
{
    const BoatMusicNote *a = aa, *b = bb;
    if (a->tick != b->tick)
        return a->tick < b->tick ? -1 : 1;
    if (a->part != b->part)
        return a->part < b->part ? -1 : 1;
    if (a->note != b->note)
        return a->note < b->note ? -1 : 1;
    return 0;
}
static int lua_decode(lua_State *L)
{
    Decode *c = lua_touserdata(L, 1);
    BoatMusicPackage *p = c->p;
    static const char *const root_keys[] = { "free", "music" };
    static const char *const free_keys[] = { "version" };
    static const char *const music_keys[] = { "version", "cue", "bank", "tempo_milli_bpm",
        "beats_per_bar", "ticks_per_quarter", "phrase_ticks", "parts", "moods", "default_mood" };
    static const char *const music_optional[] = { "transition_ticks" };
    if (!fields(L, 2, root_keys, 2, c, "definition"))
        return 0;
    field(L, 2, "free");
    unsigned n;
    if (!fields(L, -1, free_keys, 1, c, "free")
        || !integer_field(L, -1, "version", 1, 1, &n, c, "free.version"))
        return 0;
    lua_pop(L, 1);
    field(L, 2, "music");
    int music = lua_absindex(L, -1);
    if (!fields_with_optional(L, music, music_keys, 10, music_optional, 1, c, "music")
        || !integer_field(L, music, "version", 1, 1, &n, c, "music.version")
        || !string_field(L, music, "cue", p->cue, sizeof(p->cue), c, "music.cue"))
        return 0;
    char bank[32], default_mood[32];
    if (!string_field(L, music, "bank", bank, sizeof(bank), c, "music.bank")
        || strcmp(bank, p->bank_id)) {
        lua_fail(c, "music.bank", "must reference the declared bank");
        return 0;
    }
    if (!integer_field(L, music, "tempo_milli_bpm", 40000, 200000, &p->tempo_milli_bpm, c,
            "music.tempo_milli_bpm")
        || !integer_field(
            L, music, "beats_per_bar", 4, 4, &p->beats_per_bar, c, "music.beats_per_bar")
        || !integer_field(L, music, "ticks_per_quarter", 96, 96, &p->ticks_per_quarter, c,
            "music.ticks_per_quarter")
        || !integer_field(L, music, "phrase_ticks", 384, BOAT_MUSIC_PHRASE_TICKS_MAX,
            &p->phrase_ticks, c, "music.phrase_ticks"))
        return 0;
    if (p->phrase_ticks % 384) {
        lua_fail(c, "music.phrase_ticks", "must contain whole 4/4 bars");
        return 0;
    }
    field(L, music, "transition_ticks");
    bool has_transition = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (!has_transition)
        p->transition_ticks = BOAT_MUSIC_DEFAULT_TRANSITION_TICKS;
    else if (!integer_field(L, music, "transition_ticks", BOAT_MUSIC_DEFAULT_TRANSITION_TICKS,
                 p->phrase_ticks, &p->transition_ticks, c, "music.transition_ticks"))
        return 0;
    else if (p->transition_ticks % 384 || p->phrase_ticks % p->transition_ticks) {
        lua_fail(c, "music.transition_ticks", "must be a whole-bar divisor of phrase_ticks");
        return 0;
    }
    if (!string_field(
            L, music, "default_mood", default_mood, sizeof(default_mood), c, "music.default_mood"))
        return 0;
    field(L, music, "parts");
    int parts = lua_absindex(L, -1);
    if (!array(L, parts, 1, 8, &p->part_count, c, "music.parts"))
        return 0;
    static const char *const part_keys[] = { "id", "voice" };
    for (unsigned i = 0; i < p->part_count; i++) {
        lua_rawgeti(L, parts, i + 1);
        BoatMusicPart *part = &p->parts[i];
        char voice[32];
        if (!fields(L, -1, part_keys, 2, c, "music.parts")
            || !string_field(L, -1, "id", part->id, sizeof(part->id), c, "music.parts.id")
            || !string_field(L, -1, "voice", voice, sizeof(voice), c, "music.parts.voice"))
            return 0;
        unsigned v = 0;
        while (v < p->voice_count && strcmp(voice, p->voices[v].id))
            v++;
        if (v == p->voice_count) {
            lua_fail(c, "music.parts.voice", "unknown bank voice");
            return 0;
        }
        part->voice = v;
        for (unsigned k = 0; k < i; k++)
            if (!strcmp(part->id, p->parts[k].id) || part->voice == p->parts[k].voice) {
                lua_fail(c, "music.parts", "duplicate part ID or shared voice");
                return 0;
            }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    field(L, music, "moods");
    int moods = lua_absindex(L, -1);
    if (!array(L, moods, 2, 8, &p->mood_count, c, "music.moods"))
        return 0;
    static const char *const mood_keys[] = { "id", "controls", "notes" };
    static const char *const control_keys[] = { "part", "gain", "brightness" };
    static const char *const note_keys[] = { "tick", "duration", "part", "note", "velocity" };
    bool found_default = false;
    for (unsigned m = 0; m < p->mood_count; m++) {
        lua_rawgeti(L, moods, m + 1);
        int mood = lua_absindex(L, -1);
        BoatMusicMood *out = &p->moods[m];
        out->first_note = p->note_count;
        if (!fields(L, mood, mood_keys, 3, c, "music.moods")
            || !string_field(L, mood, "id", out->id, sizeof(out->id), c, "music.moods.id"))
            return 0;
        for (unsigned k = 0; k < m; k++)
            if (!strcmp(out->id, p->moods[k].id)) {
                lua_fail(c, "music.moods.id", "duplicate mood ID");
                return 0;
            }
        if (!strcmp(default_mood, out->id)) {
            p->default_mood = m;
            found_default = true;
        }
        field(L, mood, "controls");
        int controls = lua_absindex(L, -1);
        unsigned count;
        if (!array(L, controls, p->part_count, p->part_count, &count, c, "music.moods.controls"))
            return 0;
        bool assigned[8] = { 0 };
        for (unsigned k = 0; k < count; k++) {
            lua_rawgeti(L, controls, k + 1);
            char part[32];
            if (!fields(L, -1, control_keys, 3, c, "music.moods.controls")
                || !string_field(L, -1, "part", part, sizeof(part), c, "music.moods.controls.part"))
                return 0;
            int index = part_index(p, part);
            if (index < 0 || assigned[index]) {
                lua_fail(c, "music.moods.controls.part", "unknown or repeated part");
                return 0;
            }
            assigned[index] = true;
            if (!control(L, -1, "gain", &out->controls[index].gain, c, "music.moods.controls.gain")
                || !control(L, -1, "brightness", &out->controls[index].brightness, c,
                    "music.moods.controls.brightness"))
                return 0;
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        field(L, mood, "notes");
        int notes = lua_absindex(L, -1);
        if (!array(L, notes, 1, BOAT_MUSIC_NOTES_MAX - p->note_count, &out->note_count, c,
                "music.moods.notes"))
            return 0;
        for (unsigned k = 0; k < out->note_count; k++) {
            lua_rawgeti(L, notes, k + 1);
            BoatMusicNote *note = &p->notes[p->note_count++];
            char part[32];
            if (!fields(L, -1, note_keys, 5, c, "music.moods.notes")
                || !string_field(L, -1, "part", part, sizeof(part), c, "music.moods.notes.part")
                || !integer_field(
                    L, -1, "tick", 0, p->phrase_ticks - 1, &note->tick, c, "music.moods.notes.tick")
                || !integer_field(L, -1, "duration", 1, p->phrase_ticks - note->tick,
                    &note->duration, c, "music.moods.notes.duration")
                || !integer_field(L, -1, "note", 12, 127, &note->note, c, "music.moods.notes.note")
                || !integer_field(
                    L, -1, "velocity", 1, 127, &note->velocity, c, "music.moods.notes.velocity"))
                return 0;
            int index = part_index(p, part);
            if (index < 0) {
                lua_fail(c, "music.moods.notes.part", "unknown part");
                return 0;
            }
            note->part = (unsigned)index;
            lua_pop(L, 1);
        }
        qsort(p->notes + out->first_note, out->note_count, sizeof(p->notes[0]), note_order);
        unsigned ends[8][128] = { { 0 } };
        for (unsigned k = 0; k < out->note_count; k++) {
            const BoatMusicNote *note = &p->notes[out->first_note + k];
            if (note->tick < ends[note->part][note->note]) {
                lua_fail(c, "music.moods.notes", "same-pitch gates overlap on one part");
                return 0;
            }
            ends[note->part][note->note] = note->tick + note->duration;
        }
        lua_pop(L, 2);
    }
    if (!found_default)
        lua_fail(c, "music.default_mood", "unknown mood");
    return 0;
}

typedef struct {
    int64_t at;
    unsigned group;
    int delta;
} Occupancy;
static int occupancy_order(const void *aa, const void *bb)
{
    const Occupancy *a = aa, *b = bb;
    return a->at < b->at ? -1 : a->at > b->at ? 1 : a->delta - b->delta;
}
static uint64_t frame_at(const BoatMusicPackage *p, unsigned tick)
{
    uint64_t denominator = (uint64_t)p->tempo_milli_bpm * p->ticks_per_quarter;
    return ((uint64_t)tick * 48000 * 60000 + denominator / 2) / denominator;
}
static bool polyphony(const BoatMusicPackage *p, BoatPluginDiagnostic *d)
{
    int64_t phrase = (int64_t)frame_at(p, p->phrase_ticks);
    unsigned grid_count = p->phrase_ticks / p->transition_ticks;
    for (unsigned part = 0; part < p->part_count; part++) {
        const BoatMusicVoice *voice = &p->voices[p->parts[part].voice];
        unsigned raw = (voice->release_ms * 256 + 500) / 1000;
        uint64_t release = ((uint64_t)raw * 48000 + 255) / 256 + 2;
        unsigned horizon = (unsigned)((release + phrase - 1) / phrase) + 1;
        unsigned slots = (horizon + 1) * grid_count;
        size_t capacity = (size_t)p->note_count * (horizon + 1) * 2;
        Occupancy *events = malloc(capacity * sizeof(*events));
        int *counts = calloc((size_t)slots * p->mood_count, sizeof(*counts));
        if (!events || !counts) {
            free(events);
            free(counts);
            fail(d, BOAT_PLUGIN_MEMORY, "main.lua", "music",
                "not enough memory to validate polyphony");
            return false;
        }
        unsigned used = 0;
        for (unsigned m = 0; m < p->mood_count; m++)
            for (unsigned i = 0; i < p->moods[m].note_count; i++) {
                const BoatMusicNote *note = &p->notes[p->moods[m].first_note + i];
                if (note->part != part)
                    continue;
                unsigned g = note->tick / p->transition_ticks;
                for (unsigned k = 0; k <= horizon; k++) {
                    int64_t start = (int64_t)frame_at(p, note->tick) - (int64_t)k * phrase;
                    int64_t end = (int64_t)(frame_at(p, note->tick + note->duration) + release)
                        - (int64_t)k * phrase;
                    if (start >= phrase || end <= 0)
                        continue;
                    if (start < 0)
                        start = 0;
                    if (end > phrase)
                        end = phrase;
                    unsigned group = (k * grid_count + g) * p->mood_count + m;
                    events[used++] = (Occupancy) { start, group, 1 };
                    events[used++] = (Occupancy) { end, group, -1 };
                }
            }
        qsort(events, used, sizeof(*events), occupancy_order);
        bool ok = true;
        for (unsigned i = 0; i < used;) {
            int64_t at = events[i].at;
            do {
                counts[events[i].group] += events[i].delta;
                i++;
            } while (i < used && events[i].at == at);
            if (at >= phrase)
                break;
            unsigned worst = 0;
            for (unsigned s = 0; s < slots; s++) {
                int maximum = 0;
                for (unsigned m = 0; m < p->mood_count; m++)
                    if (counts[s * p->mood_count + m] > maximum)
                        maximum = counts[s * p->mood_count + m];
                worst += (unsigned)maximum;
            }
            if (worst > voice->polyphony) {
                ok = false;
                break;
            }
        }
        free(events);
        free(counts);
        if (!ok) {
            fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.moods.notes",
                "release-aware transition polyphony exceeds voice '%s' capacity %u", voice->id,
                voice->polyphony);
            return false;
        }
    }
    return true;
}
typedef struct {
    char *out;
    size_t capacity, size;
    bool valid;
} Writer;
static void write_text(Writer *w, const char *format, ...)
{
    if (!w->valid)
        return;
    va_list args;
    va_start(args, format);
    size_t room = w->size < w->capacity ? w->capacity - w->size : 0;
    int n = vsnprintf(room ? w->out + w->size : NULL, room, format, args);
    va_end(args);
    if (n < 0) {
        w->valid = false;
        return;
    }
    w->size += (size_t)n;
}
static bool package_structure_valid(const BoatMusicPackage *p, BoatPluginDiagnostic *d)
{
    if (!p || !id_valid(p->cue, sizeof(p->cue)) || !id_valid(p->bank_id, sizeof(p->bank_id))
        || p->part_count < 1 || p->part_count > BOAT_MUSIC_PARTS_MAX || p->mood_count < 2
        || p->mood_count > BOAT_MUSIC_MOODS_MAX || p->default_mood >= p->mood_count
        || p->note_count < 2 || p->note_count > BOAT_MUSIC_NOTES_MAX || p->voice_count < 1
        || p->voice_count > BOAT_MUSIC_PARTS_MAX || p->tempo_milli_bpm < 40000
        || p->tempo_milli_bpm > 200000 || p->beats_per_bar != 4 || p->ticks_per_quarter != 96
        || p->phrase_ticks < 384 || p->phrase_ticks > BOAT_MUSIC_PHRASE_TICKS_MAX
        || p->phrase_ticks % 384 || p->transition_ticks < BOAT_MUSIC_DEFAULT_TRANSITION_TICKS
        || p->transition_ticks > p->phrase_ticks || p->transition_ticks % 384
        || p->phrase_ticks % p->transition_ticks) {
        fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music", "invalid music header or grid bounds");
        return false;
    }
    unsigned total_polyphony = 0;
    for (unsigned i = 0; i < p->voice_count; i++) {
        const BoatMusicVoice *voice = &p->voices[i];
        if (!id_valid(voice->id, sizeof(voice->id)) || voice->wave > BOAT_MUSIC_BOATING_BASS
            || voice->attack_ms < 4 || voice->attack_ms > 500 || voice->release_ms < 10
            || voice->release_ms > 2000 || voice->polyphony < 1 || voice->polyphony > 4
            || (voice->wave >= BOAT_MUSIC_BOATING_KEYS
                && (voice->attack_ms != (voice->wave == BOAT_MUSIC_BOATING_HUM ? 75u : 12u)
                    || voice->release_ms != 10))) {
            fail(d, BOAT_PLUGIN_SCHEMA, "bank.json", "voices", "invalid voice definition");
            return false;
        }
        for (unsigned k = 0; k < i; k++)
            if (!strcmp(voice->id, p->voices[k].id)) {
                fail(d, BOAT_PLUGIN_SCHEMA, "bank.json", "voices", "duplicate voice id");
                return false;
            }
        total_polyphony += voice->polyphony;
    }
    if (total_polyphony > 32) {
        fail(d, BOAT_PLUGIN_SCHEMA, "bank.json", "voices", "total polyphony exceeds 32");
        return false;
    }
    for (unsigned i = 0; i < p->part_count; i++) {
        if (!id_valid(p->parts[i].id, sizeof(p->parts[i].id)) || p->parts[i].voice >= p->voice_count
            || p->parts[i].voice >= BOAT_MUSIC_PARTS_MAX
            || !id_valid(p->voices[p->parts[i].voice].id, BOAT_PLUGIN_MUSIC_TEXT)) {
            fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.parts", "invalid music part");
            return false;
        }
        for (unsigned k = 0; k < i; k++)
            if (!strcmp(p->parts[i].id, p->parts[k].id) || p->parts[i].voice == p->parts[k].voice) {
                fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.parts",
                    "duplicate part ID or shared voice");
                return false;
            }
    }
    unsigned expected_note = 0;
    for (unsigned m = 0; m < p->mood_count; m++) {
        const BoatMusicMood *mood = &p->moods[m];
        if (mood->first_note != expected_note || !mood->note_count
            || !id_valid(mood->id, BOAT_PLUGIN_MUSIC_TEXT) || mood->first_note > p->note_count
            || mood->note_count > p->note_count - mood->first_note) {
            fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.moods", "invalid mood metadata");
            return false;
        }
        for (unsigned k = 0; k < m; k++)
            if (!strcmp(mood->id, p->moods[k].id)) {
                fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.moods.id", "duplicate mood id");
                return false;
            }
        expected_note += mood->note_count;
        unsigned ends[BOAT_MUSIC_PARTS_MAX][128] = { { 0 } };
        for (unsigned i = 0; i < mood->note_count; i++) {
            const BoatMusicNote *n = &p->notes[mood->first_note + i];
            if ((i && note_order(n - 1, n) >= 0) || n->part >= p->part_count
                || n->tick >= p->phrase_ticks || !n->duration
                || n->duration > p->phrase_ticks - n->tick || n->note < 12 || n->note > 127
                || n->velocity < 1 || n->velocity > 127) {
                fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.moods.notes",
                    "invalid or unsorted note");
                return false;
            }
            if (n->tick < ends[n->part][n->note]) {
                fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.moods.notes",
                    "same-pitch gates overlap on one part");
                return false;
            }
            ends[n->part][n->note] = n->tick + n->duration;
        }
    }
    if (expected_note != p->note_count) {
        fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music.moods.notes", "note count mismatch");
        return false;
    }
    return true;
}
size_t boat_music_package_canonical(const BoatMusicPackage *p, char *out, size_t capacity)
{
    if (!p || (!out && capacity) || !package_structure_valid(p, NULL))
        return 0;
    Writer w = { out, capacity, 0, true };
    write_text(&w,
        "{\"bank\":\"%s\",\"beats_per_bar\":4,\"cue\":\"%s\",\"default_mood\":\"%s\",\"moods\":[",
        p->bank_id, p->cue, p->moods[p->default_mood].id);
    for (unsigned m = 0; m < p->mood_count; m++) {
        const BoatMusicMood *mood = &p->moods[m];
        write_text(&w, "%s{\"controls\":[", m ? "," : "");
        for (unsigned i = 0; i < p->part_count; i++)
            write_text(&w, "%s{\"brightness_q16\":%u,\"gain_q16\":%u,\"part\":\"%s\"}",
                i ? "," : "", mood->controls[i].brightness, mood->controls[i].gain, p->parts[i].id);
        write_text(&w, "],\"id\":\"%s\",\"notes\":[", mood->id);
        for (unsigned i = 0; i < mood->note_count; i++) {
            const BoatMusicNote *n = &p->notes[mood->first_note + i];
            write_text(&w,
                "%s{\"duration\":%u,\"note\":%u,\"part\":\"%s\",\"tick\":%u,\"velocity\":%u}",
                i ? "," : "", n->duration, n->note, p->parts[n->part].id, n->tick, n->velocity);
        }
        write_text(&w, "]}");
    }
    write_text(&w, "],\"parts\":[");
    for (unsigned i = 0; i < p->part_count; i++)
        write_text(&w, "%s{\"id\":\"%s\",\"voice\":\"%s\"}", i ? "," : "", p->parts[i].id,
            p->voices[p->parts[i].voice].id);
    write_text(&w,
        "],\"phrase_ticks\":%u,\"tempo_milli_bpm\":%u,\"ticks_per_quarter\":96,"
        "\"transition_ticks\":%u,\"version\":1}",
        p->phrase_ticks, p->tempo_milli_bpm, p->transition_ticks);
    return w.valid ? w.size : 0;
}
BoatPluginStatus boat_music_package_validate(
    const BoatMusicPackage *package, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic local = { 0 };
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &local;
    *d = (BoatPluginDiagnostic) { 0 };
    if (!package_structure_valid(package, d) || !polyphony(package, d))
        return d->status;
    return BOAT_PLUGIN_OK;
}
BoatPluginStatus boat_music_package_decode(const BoatPluginBundle *b, const char *bank,
    size_t bank_size, BoatMusicPackage *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic local = { 0 };
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &local;
    *d = (BoatPluginDiagnostic) { 0 };
    if (!b || !out || !b->manifest || !b->source || !bank)
        return fail(d, BOAT_PLUGIN_SCHEMA, "", "", "missing package bytes or output");
    if (b->manifest_size > 4096 || b->source_size > 65536 || bank_size > 8192)
        return fail(d, BOAT_PLUGIN_LIMIT, "", "", "package exceeds manifest/source/bank limit");
    if (boat_plugin_image_is(b->source, b->source_size))
        return fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "",
            "AM1 audition accepts an entry without package modules");
    BoatMusicPackage *p = calloc(1, sizeof(*p));
    if (!p)
        return fail(d, BOAT_PLUGIN_MEMORY, "", "", "not enough memory for candidate package");
    Asset asset;
    BoatPluginStatus status = BOAT_PLUGIN_OK;
    if (!manifest(b, p, &asset, d) || !bank_decode(bank, bank_size, &asset, p, d))
        status = d->status;
    if (status == BOAT_PLUGIN_OK) {
        Decode context = { p, d, false };
        status = boat_plugin_lua_transition(b->source, b->source_size, &boat_plugin_default_limits,
            1000000, lua_decode, &context, d);
        if (status == BOAT_PLUGIN_OK && context.failed)
            status = BOAT_PLUGIN_SCHEMA;
    }
    if (status == BOAT_PLUGIN_OK && !polyphony(p, d))
        status = d->status;
    if (status == BOAT_PLUGIN_OK) {
        size_t size = boat_music_package_canonical(p, NULL, 0);
        char *canonical = size ? malloc(size + 1) : NULL;
        if (!canonical)
            status = fail(
                d, BOAT_PLUGIN_MEMORY, "main.lua", "music", "cannot allocate canonical score");
        else {
            boat_music_package_canonical(p, canonical, size + 1);
            Sha sha = sha_new();
            static const char magic[] = "proteus-music-v1";
            sha_add(&sha, magic, sizeof(magic));
            unsigned char length[4] = { (unsigned char)size, (unsigned char)(size >> 8),
                (unsigned char)(size >> 16), (unsigned char)(size >> 24) };
            sha_add(&sha, length, 4);
            sha_add(&sha, canonical, size);
            Sha bank_sha = sha_new();
            unsigned char raw[32];
            sha_add(&bank_sha, bank, bank_size);
            sha_end(&bank_sha, raw);
            sha_add(&sha, raw, 32);
            sha_end(&sha, raw);
            hex(raw, p->digest);
            free(canonical);
        }
    }
    if (status == BOAT_PLUGIN_OK)
        *out = *p;
    free(p);
    return status;
}
static BoatPluginStatus read_file(const char *directory, const char *name, char *out, size_t limit,
    size_t *size, BoatPluginDiagnostic *d)
{
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/%s", directory, name);
    if (n < 0 || (size_t)n >= sizeof(path))
        return fail(d, BOAT_PLUGIN_IO, name, "", "package path is too long");
#ifdef _WIN32
    HANDLE handle = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (handle == INVALID_HANDLE_VALUE)
        return fail(d, BOAT_PLUGIN_IO, name, "", "cannot open file");
    BY_HANDLE_FILE_INFORMATION info;
    bool regular = GetFileType(handle) == FILE_TYPE_DISK
        && GetFileInformationByHandle(handle, &info)
        && !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
    if (!regular) {
        CloseHandle(handle);
        return fail(d, BOAT_PLUGIN_IO, name, "", "must be a regular file without reparse points");
    }
    DWORD read = 0;
    bool ok = ReadFile(handle, out, (DWORD)limit, &read, NULL) != 0;
    char extra;
    DWORD beyond = 0;
    if (ok && read == limit)
        ok = ReadFile(handle, &extra, 1, &beyond, NULL) != 0;
    CloseHandle(handle);
    if (!ok)
        return fail(d, BOAT_PLUGIN_IO, name, "", "cannot read file");
    if (beyond)
        return fail(d, BOAT_PLUGIN_LIMIT, name, "", "file exceeds host byte limit");
    *size = read;
#else
    int folder = open(directory, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (folder < 0)
        return fail(
            d, BOAT_PLUGIN_IO, name, "", "cannot open package directory without following links");
    int descriptor = openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    close(folder);
    if (descriptor < 0)
        return fail(
            d, BOAT_PLUGIN_IO, name, "", "cannot open regular file without following links");
    struct stat info;
    if (fstat(descriptor, &info) != 0 || !S_ISREG(info.st_mode)) {
        close(descriptor);
        return fail(d, BOAT_PLUGIN_IO, name, "", "must be a regular file");
    }
    FILE *file = fdopen(descriptor, "rb");
    if (!file) {
        close(descriptor);
        return fail(d, BOAT_PLUGIN_IO, name, "", "cannot read file");
    }
    size_t count = fread(out, 1, limit, file);
    char extra;
    bool beyond = count == limit && fread(&extra, 1, 1, file) == 1;
    bool error = ferror(file);
    fclose(file);
    if (error)
        return fail(d, BOAT_PLUGIN_IO, name, "", "cannot read file");
    if (beyond)
        return fail(d, BOAT_PLUGIN_LIMIT, name, "", "file exceeds host byte limit");
    *size = count;
#endif
    return BOAT_PLUGIN_OK;
}
BoatPluginStatus boat_music_package_read(
    const char *directory, BoatMusicPackage *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic local = { 0 };
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &local;
    *d = (BoatPluginDiagnostic) { 0 };
    if (!directory || !out)
        return fail(d, BOAT_PLUGIN_IO, "", "", "missing directory or output");
    char *manifest_bytes = malloc(4096), *source = malloc(65536), *bank = malloc(8192);
    BoatMusicPackage *candidate = calloc(1, sizeof(*candidate));
    if (!manifest_bytes || !source || !bank || !candidate) {
        free(manifest_bytes);
        free(source);
        free(bank);
        free(candidate);
        return fail(d, BOAT_PLUGIN_MEMORY, "", "", "cannot allocate package acquisition");
    }
    size_t manifest_size = 0, source_size = 0, bank_size = 0;
    BoatPluginStatus status
        = read_file(directory, "plugin.json", manifest_bytes, 4096, &manifest_size, d);
    BoatPluginBundle bundle
        = { .manifest = manifest_bytes, .manifest_size = manifest_size, .source = source };
    Asset asset;
    if (status == BOAT_PLUGIN_OK && !manifest(&bundle, candidate, &asset, d))
        status = d->status;
    if (status == BOAT_PLUGIN_OK)
        status = read_file(directory, "main.lua", source, 65536, &source_size, d);
    if (status == BOAT_PLUGIN_OK)
        status = read_file(directory, asset.path, bank, 8192, &bank_size, d);
    if (status == BOAT_PLUGIN_OK) {
        bundle.source_size = source_size;
        status = boat_music_package_decode(&bundle, bank, bank_size, out, d);
    }
    free(manifest_bytes);
    free(source);
    free(bank);
    free(candidate);
    return status;
}

BoatPluginStatus boat_music_package_check_objective(const BoatMusicPackage *package,
    const BoatPluginObjective *objective, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic local = { 0 };
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &local;
    if (!package || package->mood_count > BOAT_MUSIC_MOODS_MAX)
        return fail(d, BOAT_PLUGIN_SCHEMA, "main.lua", "music", "invalid music package");
    const char *moods[BOAT_MUSIC_MOODS_MAX] = { 0 };
    for (unsigned i = 0; i < package->mood_count; ++i)
        moods[i] = package->moods[i].id;
    BoatPluginMusicCatalog catalog
        = { .cue = package->cue, .moods = moods, .mood_count = package->mood_count };
    return boat_plugin_objective_check_music(objective, "main.lua", &catalog, d) ? BOAT_PLUGIN_OK
                                                                                 : d->status;
}
