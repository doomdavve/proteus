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
    if (!json_text(&j, 0, "id", p->id, sizeof(p->id)) || !boat_music_id_valid(p->id, sizeof(p->id))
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
        || !boat_music_id_valid(p->bank_id, sizeof(p->bank_id))
        || !json_text(&j, at, "path", a->path, sizeof(a->path))
        || !boat_plugin_asset_path_valid(a->path)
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
    if (!boat_music_id_valid(out, cap))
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

static int lua_decode_music_table(lua_State *L, int music, Decode *c)
{
    BoatMusicPackage *p = c->p;
    static const char *const music_keys[] = { "version", "cue", "bank", "tempo_milli_bpm",
        "beats_per_bar", "ticks_per_quarter", "phrase_ticks", "parts", "moods", "default_mood" };
    static const char *const music_optional[] = { "transition_ticks" };
    unsigned n;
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
        qsort(p->notes + out->first_note, out->note_count, sizeof(p->notes[0]),
            boat_music_note_order);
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

static int lua_decode(lua_State *L)
{
    Decode *c = lua_touserdata(L, 1);
    static const char *const root_keys[] = { "free", "music" };
    static const char *const free_keys[] = { "version" };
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
    return lua_decode_music_table(L, music, c);
}

static int lua_decode_music_only(lua_State *L)
{
    Decode *c = lua_touserdata(L, 1);
    if (lua_type(L, 2) != LUA_TTABLE)
        return lua_fail(c, "music", "entry must return a table"), 0;
    field(L, 2, "music");
    if (lua_isnil(L, -1))
        return lua_fail(c, "music", "is required when music.define is granted"), 0;
    int music = lua_absindex(L, -1);
    return lua_decode_music_table(L, music, c);
}

static BoatPluginStatus decode_common(const BoatPluginBundle *b, const char *bank, size_t bank_size,
    const char *asset_path, unsigned asset_bytes, const char *asset_digest, BoatMusicPackage *p,
    int (*callback)(lua_State *), BoatPluginDiagnostic *d)
{
    BoatPluginStatus status = BOAT_PLUGIN_OK;
    if (!boat_music_bank_decode(bank, bank_size, asset_path, asset_bytes, asset_digest, p, d))
        status = d->status;
    if (status == BOAT_PLUGIN_OK) {
        Decode context = { p, d, false };
        status = boat_plugin_lua_transition(
            b->source, b->source_size, &boat_plugin_default_limits, 1000000, callback, &context, d);
        if (status == BOAT_PLUGIN_OK && context.failed)
            status = BOAT_PLUGIN_SCHEMA;
    }
    if (status == BOAT_PLUGIN_OK)
        status = boat_music_package_validate(p, d);
    if (status == BOAT_PLUGIN_OK
        && !boat_music_package_compute_digest(p, bank, bank_size, p->digest, d))
        status = d->status;
    return status;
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
    if (!manifest(b, p, &asset, d))
        status = d->status;
    else
        status = decode_common(
            b, bank, bank_size, asset.path, asset.bytes, asset.digest, p, lua_decode, d);
    if (status == BOAT_PLUGIN_OK)
        *out = *p;
    free(p);
    return status;
}

BoatPluginStatus boat_music_package_decode_manifest(const BoatPluginManifest *m,
    const BoatPluginBundle *b, const char *bank, size_t bank_size, BoatMusicPackage *out,
    BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic local = { 0 };
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &local;
    *d = (BoatPluginDiagnostic) { 0 };
    if (!m || !b || !out || !b->manifest || !b->source || !bank)
        return fail(d, BOAT_PLUGIN_SCHEMA, "", "", "missing package bytes or output");
    if (!m->music_define || m->asset_count != 1)
        return fail(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "assets",
            "music.define requires exactly one bank asset");
    if (b->manifest_size > BOAT_PLUGIN_MANIFEST_MAX || b->source_size > BOAT_PLUGIN_SOURCE_MAX
        || bank_size > BOAT_PLUGIN_ASSET_BYTES_MAX)
        return fail(d, BOAT_PLUGIN_LIMIT, "", "", "package exceeds manifest/source/bank limit");
    BoatMusicPackage *p = calloc(1, sizeof(*p));
    if (!p)
        return fail(d, BOAT_PLUGIN_MEMORY, "", "", "not enough memory for candidate package");
    snprintf(p->id, sizeof(p->id), "%s", m->id);
    snprintf(p->name, sizeof(p->name), "%s", m->name);
    snprintf(p->bank_id, sizeof(p->bank_id), "%s", m->assets[0].id);
    BoatPluginStatus status = decode_common(b, bank, bank_size, m->assets[0].path,
        m->assets[0].bytes, m->assets[0].sha256, p, lua_decode_music_only, d);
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
