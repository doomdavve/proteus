#include "core/boat_text.h"
#include "plugins/boat_plugin_objective.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// The objective's canonical byte codec and timer validation. Kept apart from boat_plugin_state.c
// so linking the codec never pulls in the Lua evaluator: the sandbox save uses it.

bool boat_plugin_objective_timers_valid(const BoatPluginObjective *o)
{
    if (o->timer_count > BOAT_PLUGIN_TIMERS || (!o->timers_enabled && o->timer_count))
        return false;
    for (unsigned i = 0; i < o->timer_count; ++i) {
        const BoatPluginTimer *timer = &o->timers[i];
        const char *end = memchr(timer->id, 0, sizeof(timer->id));
        if (!end || end == timer->id || timer->tick <= 0)
            return false;
        if (!boat_text_printable(timer->id, (size_t)(end - timer->id), o->places_enabled))
            return false;
        if (i
            && (o->timers[i - 1].tick > timer->tick
                || (o->timers[i - 1].tick == timer->tick
                    && strcmp(o->timers[i - 1].id, timer->id) >= 0)))
            return false;
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(o->timers[j].id, timer->id))
                return false;
    }
    return true;
}

static bool objective_put_uint(
    unsigned char *out, size_t capacity, size_t *at, uint64_t value, unsigned count)
{
    if (*at > capacity || (size_t)count > capacity - *at)
        return false;
    for (unsigned i = 0; i < count; ++i) {
        out[(*at)++] = (unsigned char)value;
        value >>= 8;
    }
    return true;
}

static bool objective_put_text(
    unsigned char *out, size_t capacity, size_t *at, const char *text, size_t limit)
{
    size_t length = 0;
    while (length < limit && text[length])
        ++length;
    if (length >= limit) // not NUL-terminated within its array
        return false;
    if (!objective_put_uint(out, capacity, at, (uint64_t)length, 1))
        return false;
    if (length > capacity - *at)
        return false;
    memcpy(out + *at, text, length);
    *at += length;
    return true;
}

static bool state_canonical(const unsigned char *bytes, unsigned size);

bool boat_plugin_objective_encode(
    const BoatPluginObjective *objective, unsigned char *out, size_t capacity, size_t *size)
{
    if (!objective || !out || !size || objective->hud_count > BOAT_PLUGIN_HUD
        || objective->timer_count > BOAT_PLUGIN_TIMERS
        || objective->state.size > BOAT_PLUGIN_STATE_BYTES
        || !boat_plugin_objective_timers_valid(objective)
        || !state_canonical(objective->state.bytes, objective->state.size))
        return false; // Never write what decode would refuse.
    unsigned char flags = (unsigned char)((objective->timers_enabled ? 1u : 0u)
        | (objective->work_enabled ? 2u : 0u) | (objective->initialized ? 4u : 0u)
        | (objective->quarantined ? 8u : 0u) | (objective->music_control_enabled ? 16u : 0u)
        | (objective->places_enabled ? 32u : 0u));
    size_t at = 0;
    if (!objective_put_uint(out, capacity, &at, (uint64_t)flags, 1)
        || !objective_put_uint(out, capacity, &at, (uint64_t)objective->state_version, 4)
        || !objective_put_uint(out, capacity, &at, (uint64_t)objective->generation, 4)
        || !objective_put_uint(out, capacity, &at, (uint64_t)objective->rng, 4)
        || !objective_put_uint(out, capacity, &at, (uint64_t)objective->acknowledged, 8)
        || !objective_put_uint(out, capacity, &at, (uint64_t)objective->tick, 8)
        || !objective_put_uint(out, capacity, &at, (uint64_t)objective->state.size, 2))
        return false;
    if (objective->state.size > capacity - at)
        return false;
    memcpy(out + at, objective->state.bytes, objective->state.size);
    at += objective->state.size;
    if (!objective_put_uint(out, capacity, &at, (uint64_t)objective->hud_count, 1))
        return false;
    for (unsigned i = 0; i < objective->hud_count; ++i) {
        if (!objective_put_text(
                out, capacity, &at, objective->hud[i].id, sizeof(objective->hud[i].id))
            || !objective_put_text(
                out, capacity, &at, objective->hud[i].label, sizeof(objective->hud[i].label))
            || !objective_put_uint(out, capacity, &at, (uint64_t)objective->hud[i].value, 8))
            return false;
    }
    if (!objective_put_uint(out, capacity, &at, (uint64_t)objective->timer_count, 1))
        return false;
    for (unsigned i = 0; i < objective->timer_count; ++i) {
        if (!objective_put_text(
                out, capacity, &at, objective->timers[i].id, sizeof(objective->timers[i].id))
            || !objective_put_uint(out, capacity, &at, (uint64_t)objective->timers[i].tick, 8))
            return false;
    }
    *size = at;
    return true;
}

typedef struct {
    const unsigned char *bytes;
    unsigned size;
    unsigned offset;
    unsigned tables;
} CanonicalWalk;

static bool canonical_read(CanonicalWalk *walk, unsigned count, uint64_t *value)
{
    if (walk->offset > walk->size || count > walk->size - walk->offset)
        return false;
    uint64_t result = 0;
    for (unsigned i = 0; i < count; ++i)
        result |= (uint64_t)walk->bytes[walk->offset++] << (i * 8);
    *value = result;
    return true;
}

static bool canonical_value(CanonicalWalk *walk, unsigned depth)
{
    if (depth > BOAT_PLUGIN_STATE_DEPTH)
        return false;
    uint64_t tag = 0;
    if (!canonical_read(walk, 1, &tag))
        return false;
    switch (tag) {
    case 't':
    case 'f':
        return true;
    case 'i': {
        uint64_t bits;
        if (!canonical_read(walk, 8, &bits))
            return false;
        (void)bits;
        return true;
    }
    case 's': {
        uint64_t length = 0;
        if (!canonical_read(walk, 2, &length) || length > 1024
            || length > walk->size - walk->offset)
            return false;
        walk->offset += (unsigned)length;
        return true;
    }
    case 'a':
    case 'r': {
        uint64_t entries = 0;
        if (!canonical_read(walk, 2, &entries) || entries > 256
            || ++walk->tables > BOAT_PLUGIN_STATE_TABLES)
            return false;
        unsigned entry_count = (unsigned)entries;
        if (tag == 'a') {
            for (unsigned i = 0; i < entry_count; ++i)
                if (!canonical_value(walk, depth + 1))
                    return false;
            return true;
        }
        char previous[64];
        bool have_previous = false;
        for (unsigned i = 0; i < entry_count; ++i) {
            uint64_t key_length = 0;
            if (!canonical_read(walk, 1, &key_length) || key_length < 1 || key_length > 63
                || key_length > walk->size - walk->offset)
                return false;
            const unsigned char *key = walk->bytes + walk->offset;
            if (memchr(key, 0, (size_t)key_length))
                return false;
            char current[64];
            memcpy(current, key, (size_t)key_length);
            current[(size_t)key_length] = 0;
            walk->offset += (unsigned)key_length;
            if (have_previous && strcmp(previous, current) >= 0)
                return false;
            memcpy(previous, current, (size_t)key_length + 1);
            have_previous = true;
            if (!canonical_value(walk, depth + 1))
                return false;
        }
        return true;
    }
    default:
        return false;
    }
}

static bool state_canonical(const unsigned char *bytes, unsigned size)
{
    if (!size)
        return true;
    if (!bytes)
        return false;
    CanonicalWalk walk = { bytes, size, 0, 0 };
    if (!canonical_value(&walk, 0))
        return false;
    return walk.offset == walk.size;
}

static bool objective_read_uint(
    const unsigned char *bytes, size_t size, size_t *at, unsigned count, uint64_t *value)
{
    if (*at > size || (size_t)count > size - *at)
        return false;
    uint64_t result = 0;
    for (unsigned i = 0; i < count; ++i)
        result |= (uint64_t)bytes[(*at)++] << (i * 8);
    *value = result;
    return true;
}

static bool objective_read_text(
    const unsigned char *bytes, size_t size, size_t *at, char *out, size_t capacity, bool letters)
{
    uint64_t length = 0;
    if (!objective_read_uint(bytes, size, at, 1, &length) || length < 1 || length >= capacity
        || length > size - *at)
        return false;
    memcpy(out, bytes + *at, (size_t)length);
    out[(size_t)length] = 0;
    if (!boat_text_printable(out, (size_t)length, letters))
        return false;
    *at += (size_t)length;
    return true;
}

bool boat_plugin_objective_decode(
    const unsigned char *bytes, size_t size, BoatPluginObjective *objective)
{
    if (!objective)
        return false;
    BoatPluginObjective next = { 0 };
    if (!size) {
        *objective = next;
        return true;
    }
    if (!bytes)
        return false;
    size_t at = 0;
    uint64_t flags = 0, state_version = 0, generation = 0, rng = 0, acknowledged = 0, tick = 0;
    if (!objective_read_uint(bytes, size, &at, 1, &flags) || (flags & ~UINT64_C(63))
        || !objective_read_uint(bytes, size, &at, 4, &state_version)
        || !objective_read_uint(bytes, size, &at, 4, &generation)
        || !objective_read_uint(bytes, size, &at, 4, &rng)
        || !objective_read_uint(bytes, size, &at, 8, &acknowledged)
        || !objective_read_uint(bytes, size, &at, 8, &tick))
        return false;
    if (!state_version || state_version > 65535)
        return false;
    next.timers_enabled = (flags & 1) != 0;
    next.work_enabled = (flags & 2) != 0;
    next.initialized = (flags & 4) != 0;
    next.quarantined = (flags & 8) != 0;
    next.music_control_enabled = (flags & 16) != 0;
    next.places_enabled = (flags & 32) != 0;
    next.state_version = (unsigned)state_version;
    next.generation = (uint32_t)generation;
    next.rng = (uint32_t)rng;
    memcpy(&next.acknowledged, &acknowledged, sizeof(next.acknowledged));
    memcpy(&next.tick, &tick, sizeof(next.tick));
    uint64_t state_size = 0;
    if (!objective_read_uint(bytes, size, &at, 2, &state_size)
        || state_size > BOAT_PLUGIN_STATE_BYTES || state_size > size - at)
        return false;
    memcpy(next.state.bytes, bytes + at, (size_t)state_size);
    next.state.size = (unsigned)state_size;
    at += (size_t)state_size;
    uint64_t hud_count = 0;
    if (!objective_read_uint(bytes, size, &at, 1, &hud_count) || hud_count > BOAT_PLUGIN_HUD)
        return false;
    next.hud_count = (unsigned)hud_count;
    for (unsigned i = 0; i < next.hud_count; ++i) {
        if (!objective_read_text(
                bytes, size, &at, next.hud[i].id, sizeof(next.hud[i].id), next.places_enabled)
            || !objective_read_text(bytes, size, &at, next.hud[i].label, sizeof(next.hud[i].label),
                next.places_enabled))
            return false;
        uint64_t value = 0;
        if (!objective_read_uint(bytes, size, &at, 8, &value))
            return false;
        memcpy(&next.hud[i].value, &value, sizeof(next.hud[i].value));
    }
    uint64_t timer_count = 0;
    if (!objective_read_uint(bytes, size, &at, 1, &timer_count) || timer_count > BOAT_PLUGIN_TIMERS)
        return false;
    next.timer_count = (unsigned)timer_count;
    for (unsigned i = 0; i < next.timer_count; ++i) {
        if (!objective_read_text(bytes, size, &at, next.timers[i].id, sizeof(next.timers[i].id),
                next.places_enabled))
            return false;
        uint64_t due = 0;
        if (!objective_read_uint(bytes, size, &at, 8, &due))
            return false;
        memcpy(&next.timers[i].tick, &due, sizeof(next.timers[i].tick));
    }
    if (at != size || !boat_plugin_objective_timers_valid(&next)
        || !state_canonical(next.state.bytes, next.state.size))
        return false;
    *objective = next;
    return true;
}

static void hash_bytes(uint64_t *hash, const void *bytes, size_t size)
{
    const unsigned char *p = bytes;
    for (size_t i = 0; i < size; ++i)
        *hash = (*hash ^ p[i]) * UINT64_C(1099511628211);
}

static void hash_integer(uint64_t *hash, uint64_t value)
{
    for (unsigned i = 0; i < 8; ++i) {
        unsigned char byte = (unsigned char)value;
        hash_bytes(hash, &byte, 1);
        value >>= 8;
    }
}

uint64_t boat_plugin_objective_digest(const BoatPluginObjective *objective)
{
    if (!objective || objective->state.size > BOAT_PLUGIN_STATE_BYTES
        || objective->hud_count > BOAT_PLUGIN_HUD || !boat_plugin_objective_timers_valid(objective))
        return 0;
    for (unsigned i = 0; i < objective->hud_count; ++i)
        if (!memchr(objective->hud[i].id, 0, sizeof(objective->hud[i].id))
            || !memchr(objective->hud[i].label, 0, sizeof(objective->hud[i].label)))
            return 0;
    uint64_t hash = UINT64_C(14695981039346656037);
    hash_integer(&hash, objective->state.size);
    hash_bytes(&hash, objective->state.bytes, objective->state.size);
    hash_integer(&hash, objective->hud_count);
    for (unsigned i = 0; i < objective->hud_count; ++i) {
        hash_bytes(&hash, objective->hud[i].id, strlen(objective->hud[i].id) + 1);
        hash_bytes(&hash, objective->hud[i].label, strlen(objective->hud[i].label) + 1);
        hash_integer(&hash, (uint64_t)objective->hud[i].value);
    }
    hash_integer(&hash, objective->rng);
    hash_integer(&hash, (uint64_t)objective->acknowledged);
    hash_integer(&hash, (uint64_t)objective->tick);
    if (objective->state_version > 1)
        hash_integer(&hash, objective->state_version);
    hash_integer(&hash, objective->generation);
    hash_integer(&hash, objective->initialized);
    if (objective->work_enabled)
        hash_bytes(&hash, "work", 4);
    if (objective->places_enabled) {
        const BoatPluginQuay *quay = &objective->quay;
        if (quay->row_count > BOAT_PLUGIN_QUAY_ROWS)
            return 0;
        hash_bytes(&hash, "places", 6);
        hash_bytes(&hash, quay->who, sizeof(quay->who));
        if (quay->face[0])
            hash_bytes(&hash, quay->face, sizeof(quay->face));
        hash_bytes(&hash, quay->text, sizeof(quay->text));
        hash_integer(&hash, quay->regard);
        hash_integer(&hash, quay->row_count);
        for (unsigned i = 0; i < quay->row_count; ++i) {
            hash_bytes(&hash, quay->rows[i].id, sizeof(quay->rows[i].id));
            hash_bytes(&hash, quay->rows[i].label, sizeof(quay->rows[i].label));
        }
        if (objective->standing_count > BOAT_PLUGIN_STANDINGS)
            return 0;
        for (unsigned i = 0; i < objective->standing_count; ++i) {
            const BoatPluginStanding *s = &objective->standings[i];
            hash_bytes(&hash, s->place, sizeof(s->place));
            hash_integer(&hash, s->regard);
            hash_bytes(&hash, s->radio, sizeof(s->radio));
            if (s->goal)
                hash_integer(&hash, 1);
        }
        if (objective->boat[0])
            hash_bytes(&hash, objective->boat, sizeof(objective->boat));
        if (objective->berth_count > BOAT_PLUGIN_BERTHS)
            return 0;
        for (unsigned i = 0; i < objective->berth_count; ++i) {
            const BoatPluginBerth *b = &objective->berths[i];
            hash_bytes(&hash, b->id, sizeof(b->id));
            hash_bytes(&hash, b->place, sizeof(b->place));
            hash_integer(&hash, b->mark);
        }
        if (objective->thing_count > BOAT_PLUGIN_THINGS)
            return 0;
        for (unsigned i = 0; i < objective->thing_count; ++i)
            hash_bytes(&hash, objective->things[i], sizeof(objective->things[i]));
        if (objective->boat_count > BOAT_PLUGIN_BOATS)
            return 0;
        for (unsigned i = 0; i < objective->boat_count; ++i) {
            const BoatPluginBoat *b = &objective->boats[i];
            hash_bytes(&hash, b->id, sizeof(b->id));
            hash_integer(&hash,
                (uint64_t)b->near << 32 | (uint64_t)b->order.into << 24
                    | (uint64_t)b->order.errand << 16 | (uint64_t)b->order.berth << 8
                    | b->order.now);
        }
        if (objective->hour.held) {
            uint32_t bits;
            hash_bytes(&hash, "hour", 4);
            memcpy(&bits, &objective->hour.hour, sizeof(bits));
            hash_integer(&hash, bits);
        }
        if (objective->pilot_held[0]) {
            hash_bytes(&hash, "pilot", 5);
            hash_bytes(&hash, objective->pilot_held, sizeof(objective->pilot_held));
        }
        if (objective->sleep.requested) {
            uint32_t bits;
            hash_bytes(&hash, "sleep", 5);
            memcpy(&bits, &objective->sleep.hour, sizeof(bits));
            hash_integer(&hash, bits);
            hash_bytes(&hash, objective->sleep.caption, sizeof(objective->sleep.caption));
        }
        if (objective->radio[0])
            hash_bytes(&hash, objective->radio, sizeof(objective->radio));
    }
    if (objective->timers_enabled) {
        hash_bytes(&hash, "timers", 6);
        hash_integer(&hash, objective->timer_count);
        for (unsigned i = 0; i < objective->timer_count; ++i) {
            hash_bytes(&hash, objective->timers[i].id, strlen(objective->timers[i].id) + 1);
            hash_integer(&hash, (uint64_t)objective->timers[i].tick);
        }
    }
    if (objective->music_control_enabled)
        hash_bytes(&hash, "music", 5);
    return hash;
}

static bool music_fail(
    BoatPluginDiagnostic *d, const char *file, const char *field, const char *format, ...)
{
    if (!d)
        return false;
    *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_SCHEMA };
    snprintf(d->file, sizeof(d->file), "%s", file && file[0] ? file : "main.lua");
    snprintf(d->field, sizeof(d->field), "%s", field ? field : "");
    va_list args;
    va_start(args, format);
    vsnprintf(d->message, sizeof(d->message), format, args);
    va_end(args);
    return false;
}

bool boat_plugin_music_id_valid(const char *id, size_t capacity)
{
    if (!id || capacity < 2 || capacity > BOAT_PLUGIN_MUSIC_TEXT)
        return false;
    const char *end = memchr(id, 0, capacity);
    if (!end || end == id || id[0] < 'a' || id[0] > 'z')
        return false;
    for (const char *p = id; p < end; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || strchr("._-", *p)))
            return false;
    return true;
}

bool boat_plugin_objective_check_music(const BoatPluginObjective *objective, const char *file,
    const BoatPluginMusicCatalog *catalog, BoatPluginDiagnostic *diagnostic)
{
    if (!objective || objective->command_count > BOAT_PLUGIN_COMMANDS)
        return music_fail(diagnostic, file, "commands", "invalid objective command batch");
    unsigned requests = 0;
    for (unsigned i = 0; i < objective->command_count; ++i) {
        const BoatPluginCommand *cmd = &objective->commands[i];
        if (!memchr(cmd->kind, 0, sizeof(cmd->kind)))
            return music_fail(diagnostic, file, "commands", "malformed command kind");
        if (strcmp(cmd->kind, "music.request"))
            continue;
        char path[32], at[64];
        snprintf(path, sizeof(path), "commands[%u]", i + 1);
        if (!objective->music_control_enabled)
            return music_fail(diagnostic, file, path, "music.request requires music.control");
        if (requests++)
            return music_fail(diagnostic, file, path, "one music.request per batch");
        if (cmd->generation != objective->generation) {
            snprintf(at, sizeof(at), "%s.generation", path);
            return music_fail(diagnostic, file, at, "stale resource generation");
        }
        if (cmd->id[0] || cmd->label[0] || cmd->value)
            return music_fail(diagnostic, file, path, "unexpected fields on music.request");
        if (!boat_plugin_music_id_valid(cmd->cue, sizeof(cmd->cue))) {
            snprintf(at, sizeof(at), "%s.cue", path);
            return music_fail(diagnostic, file, at, "malformed music cue id");
        }
        if (!boat_plugin_music_id_valid(cmd->mood, sizeof(cmd->mood))) {
            snprintf(at, sizeof(at), "%s.mood", path);
            return music_fail(diagnostic, file, at, "malformed music mood id");
        }
        if (!catalog || !catalog->cue
            || !boat_plugin_music_id_valid(catalog->cue, BOAT_PLUGIN_MUSIC_TEXT)
            || strcmp(cmd->cue, catalog->cue)) {
            snprintf(at, sizeof(at), "%s.cue", path);
            return music_fail(diagnostic, file, at, "unknown music cue \"%s\"", cmd->cue);
        }
        bool found = false;
        for (unsigned m = 0; m < catalog->mood_count && catalog->moods; ++m)
            if (catalog->moods[m] && !strcmp(catalog->moods[m], cmd->mood)) {
                found = true;
                break;
            }
        if (!found) {
            snprintf(at, sizeof(at), "%s.mood", path);
            return music_fail(diagnostic, file, at, "unknown music mood \"%s\"", cmd->mood);
        }
    }
    if (diagnostic)
        *diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    return true;
}
