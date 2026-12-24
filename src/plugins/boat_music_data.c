#include "plugins/boat_music_data.h"
#include "json/boat_json.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

void boat_music_sha256_raw(const void *bytes, size_t size, unsigned char out[32])
{
    Sha sha = sha_new();
    if (size)
        sha_add(&sha, bytes, size);
    sha_end(&sha, out);
}

void boat_music_sha256_hex(const void *bytes, size_t size, char out[65])
{
    unsigned char raw[32];
    boat_music_sha256_raw(bytes, size, raw);
    hex(raw, out);
}

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return 10 + (c - 'a');
    return -1;
}

bool boat_music_hex_to_raw(const char *hex_text, unsigned char out[32])
{
    if (!hex_text || !out)
        return false;
    for (unsigned i = 0; i < 32; ++i) {
        int hi = hex_nibble(hex_text[i * 2]);
        int lo = hex_nibble(hex_text[i * 2 + 1]);
        if (hi < 0 || lo < 0)
            return false;
        out[i] = (unsigned char)((hi << 4) | lo);
    }
    return hex_text[64] == '\0';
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

bool boat_music_id_valid(const char *id, size_t capacity)
{
    const char *end = memchr(id, 0, capacity);
    if (!end || end == id || id[0] < 'a' || id[0] > 'z')
        return false;
    for (const char *p = id; p < end; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || strchr("._-", *p)))
            return false;
    return true;
}

int boat_music_note_order(const void *aa, const void *bb)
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

bool boat_music_bank_decode(const char *bytes, size_t size, const char *file,
    unsigned expected_bytes, const char *expected_digest, BoatMusicPackage *out,
    BoatPluginDiagnostic *d)
{
    if (!bytes || !out || !file || !expected_digest) {
        fail(d, BOAT_PLUGIN_SCHEMA, "", "", "missing bank payload");
        return false;
    }
    if (size > BOAT_MUSIC_BANK_MAX) {
        fail(d, BOAT_PLUGIN_LIMIT, file, "bytes", "bank exceeds %d bytes", BOAT_MUSIC_BANK_MAX);
        return false;
    }
    boat_music_sha256_hex(bytes, size, out->bank_digest);
    if (size != expected_bytes || strcmp(out->bank_digest, expected_digest)) {
        fail(d, BOAT_PLUGIN_SCHEMA, file, "sha256",
            "bank byte count or SHA-256 does not match manifest");
        return false;
    }
    static const char *const keys[] = { "version", "format", "voices" };
    static const char *const voice_keys[]
        = { "id", "wave", "attack_ms", "release_ms", "polyphony" };
    Json j;
    if (!json_open(&j, bytes, size, file, d) || !json_fields(&j, 0, keys, 3, ""))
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
    out->voice_count = (unsigned)j.tokens[voices].size;
    int at = voices + 1;
    unsigned polyphony = 0;
    for (unsigned i = 0; i < out->voice_count; i++, at = boat_json_next(j.tokens, j.count, at)) {
        BoatMusicVoice *v = &out->voices[i];
        if (!json_fields(&j, at, voice_keys, 5, "voices")
            || !json_text(&j, at, "id", v->id, sizeof(v->id))
            || !boat_music_id_valid(v->id, sizeof(v->id))
            || !json_text(&j, at, "wave", text, sizeof(text))
            || !json_integer(&j, at, "attack_ms", 4, 500, &v->attack_ms)
            || !json_integer(&j, at, "release_ms", 10, 2000, &v->release_ms)
            || !json_integer(&j, at, "polyphony", 1, 4, &v->polyphony))
            goto bad;
        static const char *const waves[] = {
            "sine",
            "triangle",
            "saw",
            "square",
            "boating-keys",
            "boating-hum",
            "boating-bass",
            "juno-pad",
            "juno-strings",
            "sh101-bass",
            "synth-pluck",
            "analog-lead",
            "analog-brass",
            "sub-bass",
            "fm-epiano",
            "fm-bell",
            "fm-bass",
            "warm-organ",
            "drum-kit",
            "punch-kick",
            "acid-bass",
        };
        _Static_assert(sizeof(waves) / sizeof(waves[0]) == BOAT_MUSIC_WAVE_COUNT,
            "wave table must match BoatMusicWave");
        unsigned wave = 0;
        while (wave < BOAT_MUSIC_WAVE_COUNT && strcmp(text, waves[wave]))
            wave++;
        if (wave == BOAT_MUSIC_WAVE_COUNT)
            goto bad;
        v->wave = (BoatMusicWave)wave;
        if (boat_music_wave_is_boating_ref(v->wave)
            && (v->attack_ms != (v->wave == BOAT_MUSIC_BOATING_HUM ? 75u : 12u)
                || v->release_ms != 10)) {
            fail(d, BOAT_PLUGIN_SCHEMA, file, "voices",
                "boating voice recipes require their reference attack and 10 ms retirement bound");
            return false;
        }
        polyphony += v->polyphony;
        for (unsigned k = 0; k < i; k++)
            if (!strcmp(v->id, out->voices[k].id))
                goto bad;
    }
    if (polyphony > 32)
        goto bad;
    return true;
bad:
    if (!d || d->status == BOAT_PLUGIN_OK)
        fail(d, BOAT_PLUGIN_SCHEMA, file, "voices", "invalid or duplicate voice definition");
    return false;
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
    if (!p || !boat_music_id_valid(p->cue, sizeof(p->cue))
        || !boat_music_id_valid(p->bank_id, sizeof(p->bank_id)) || p->part_count < 1
        || p->part_count > BOAT_MUSIC_PARTS_MAX || p->mood_count < 2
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
        if (!boat_music_id_valid(voice->id, sizeof(voice->id))
            || !boat_music_wave_is_valid(voice->wave) || voice->attack_ms < 4
            || voice->attack_ms > 500 || voice->release_ms < 10 || voice->release_ms > 2000
            || voice->polyphony < 1 || voice->polyphony > 4
            || (boat_music_wave_is_boating_ref(voice->wave)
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
        if (!boat_music_id_valid(p->parts[i].id, sizeof(p->parts[i].id))
            || p->parts[i].voice >= p->voice_count || p->parts[i].voice >= BOAT_MUSIC_PARTS_MAX
            || !boat_music_id_valid(p->voices[p->parts[i].voice].id, BOAT_PLUGIN_MUSIC_TEXT)) {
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
            || !boat_music_id_valid(mood->id, BOAT_PLUGIN_MUSIC_TEXT)
            || mood->first_note > p->note_count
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
            if ((i && boat_music_note_order(n - 1, n) >= 0) || n->part >= p->part_count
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

bool boat_music_package_compute_digest(const BoatMusicPackage *p, const char *bank,
    size_t bank_size, char out_digest[65], BoatPluginDiagnostic *d)
{
    if (!p || !bank || !out_digest)
        return false;
    size_t size = boat_music_package_canonical(p, NULL, 0);
    char *canonical = size ? malloc(size + 1) : NULL;
    if (!canonical) {
        fail(d, BOAT_PLUGIN_MEMORY, "main.lua", "music", "cannot allocate canonical score");
        return false;
    }
    boat_music_package_canonical(p, canonical, size + 1);
    Sha sha = sha_new();
    static const char magic[] = "proteus-music-v1";
    sha_add(&sha, magic, sizeof(magic));
    unsigned char length[4] = { (unsigned char)size, (unsigned char)(size >> 8),
        (unsigned char)(size >> 16), (unsigned char)(size >> 24) };
    sha_add(&sha, length, 4);
    sha_add(&sha, canonical, size);
    unsigned char raw[32];
    boat_music_sha256_raw(bank, bank_size, raw);
    sha_add(&sha, raw, 32);
    sha_end(&sha, raw);
    hex(raw, out_digest);
    free(canonical);
    return true;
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

BoatPluginMusic *boat_plugin_music_create(
    const BoatMusicPackage *package, const char *asset, size_t asset_size)
{
    if (!package || !asset || !asset_size || asset_size > BOAT_PLUGIN_ASSET_BYTES_MAX)
        return NULL;
    BoatPluginMusic *music = calloc(1, sizeof(*music));
    if (!music)
        return NULL;
    music->refs = 1;
    music->package = *package;
    memcpy(music->asset, asset, asset_size);
    music->asset_size = asset_size;
    return music;
}

BoatPluginMusic *boat_plugin_music_retain(BoatPluginMusic *music)
{
    if (music)
        ++music->refs;
    return music;
}

void boat_plugin_music_release(BoatPluginMusic *music)
{
    if (!music)
        return;
    if (music->refs <= 1)
        free(music);
    else
        --music->refs;
}
