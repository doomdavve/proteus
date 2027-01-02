#include "plugins/boat_plugin_state.h"
#include "core/boat_text.h"
#include "plugins/boat_plugin_lua.h"

#include "lauxlib.h"
#include "lua.h"

#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(lua_Integer) == sizeof(int64_t), "objective state requires Lua int64");

// Canonical wire tags: booleans, signed 64-bit integer, byte string, array, record.
// Integers/counts are little-endian. Empty tables are records; records sort byte-string keys.
// No floating point: state/ticks/commands preserve Lua integers without JSON conversion.
typedef struct {
    BoatPluginObjective next;
    const BoatPluginEvent *events;
    unsigned event_count, previous_version;
    const BoatPluginPlace *places;
    unsigned place_count;
    const BoatPluginTexts *texts;
    BoatPluginTransition transition;
    const void *seen[BOAT_PLUGIN_STATE_TABLES];
    unsigned seen_count;
    BoatPluginState encoded;
    unsigned offset;
    char field[64];
    bool schema;
} Transition;

static int invalid_field(lua_State *L, Transition *t, const char *field, const char *message)
{
    t->schema = true;
    snprintf(t->field, sizeof(t->field), "%s", field ? field : "");
    return luaL_error(L, "%s", message);
}

static int invalid(lua_State *L, Transition *t, const char *message)
{
    return invalid_field(L, t, "", message);
}

static void write_bytes(lua_State *L, Transition *t, const void *bytes, size_t size)
{
    if (size > BOAT_PLUGIN_STATE_BYTES - t->encoded.size)
        invalid(L, t, "state exceeds 16 KiB");
    memcpy(t->encoded.bytes + t->encoded.size, bytes, size);
    t->encoded.size += (unsigned)size;
}

static void write_uint(lua_State *L, Transition *t, uint64_t value, unsigned count)
{
    unsigned char bytes[8];
    for (unsigned i = 0; i < count; ++i) {
        bytes[i] = (unsigned char)value;
        value >>= 8;
    }
    write_bytes(L, t, bytes, count);
}

static void encode(lua_State *L, Transition *t, int index, unsigned depth)
{
    if (depth > BOAT_PLUGIN_STATE_DEPTH || !lua_checkstack(L, 8))
        invalid(L, t, "state exceeds nesting limit");
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
    case LUA_TBOOLEAN:
        write_uint(L, t, lua_toboolean(L, index) ? 't' : 'f', 1);
        return;
    case LUA_TNUMBER:
        if (!lua_isinteger(L, index))
            invalid(L, t, "state numbers must be signed 64-bit integers");
        write_uint(L, t, 'i', 1);
        write_uint(L, t, (uint64_t)lua_tointeger(L, index), 8);
        return;
    case LUA_TSTRING: {
        size_t size;
        const char *value = lua_tolstring(L, index, &size);
        if (size > 1024)
            invalid(L, t, "state string exceeds 1024 bytes");
        write_uint(L, t, 's', 1);
        write_uint(L, t, size, 2);
        write_bytes(L, t, value, size);
        return;
    }
    case LUA_TTABLE:
        break;
    default:
        invalid(L, t, "state contains an unsupported value");
    }
    if (lua_getmetatable(L, index))
        invalid(L, t, "state metatables are forbidden");
    const void *identity = lua_topointer(L, index);
    for (unsigned i = 0; i < t->seen_count; ++i)
        if (t->seen[i] == identity)
            invalid(L, t, "state contains a cycle or shared table");
    if (t->seen_count == BOAT_PLUGIN_STATE_TABLES)
        invalid(L, t, "state exceeds table limit");
    t->seen[t->seen_count++] = identity;
    unsigned entries = 0, integers = 0;
    char keys[256][64];
    lua_pushnil(L);
    while (lua_next(L, index)) {
        lua_pop(L, 1);
        if (entries == 256)
            invalid(L, t, "state table exceeds 256 entries");
        if (lua_isinteger(L, -1)) {
            if (lua_tointeger(L, -1) < 1 || lua_tointeger(L, -1) > 256)
                invalid(L, t, "state arrays require dense positive indices");
            ++integers;
        } else if (lua_type(L, -1) == LUA_TSTRING) {
            size_t size;
            const char *key = lua_tolstring(L, -1, &size);
            if (!size || size >= sizeof(keys[0]) || memchr(key, 0, size))
                invalid(L, t, "state record keys require 1..63 bytes without NUL");
            memcpy(keys[entries], key, size + 1);
        } else
            invalid(L, t, "state keys must be strings or array indices");
        ++entries;
    }
    if (integers && integers != entries)
        invalid(L, t, "state cannot mix array and record keys");
    write_uint(L, t, integers ? 'a' : 'r', 1);
    write_uint(L, t, entries, 2);
    if (!integers) {
        // Insertion sort gives canonical byte ordering independent of Lua traversal order.
        for (unsigned i = 1; i < entries; ++i) {
            char key[64];
            memcpy(key, keys[i], sizeof(key));
            unsigned j = i;
            while (j && strcmp(keys[j - 1], key) > 0) {
                memcpy(keys[j], keys[j - 1], sizeof(key));
                --j;
            }
            memcpy(keys[j], key, sizeof(key));
        }
    }
    for (unsigned i = 0; i < entries; ++i) {
        if (integers) {
            lua_rawgeti(L, index, i + 1);
            if (lua_isnil(L, -1))
                invalid(L, t, "state array has a gap");
        } else {
            size_t size = strlen(keys[i]);
            write_uint(L, t, size, 1);
            write_bytes(L, t, keys[i], size);
            lua_getfield(L, index, keys[i]);
        }
        encode(L, t, -1, depth + 1);
        lua_pop(L, 1);
    }
}

static uint64_t read_uint(lua_State *L, Transition *t, unsigned count)
{
    if (t->offset > t->next.state.size || count > t->next.state.size - t->offset)
        invalid(L, t, "truncated state checkpoint");
    uint64_t value = 0;
    for (unsigned i = 0; i < count; ++i)
        value |= (uint64_t)t->next.state.bytes[t->offset++] << (i * 8);
    return value;
}

static void decode(lua_State *L, Transition *t, unsigned depth)
{
    if (depth > BOAT_PLUGIN_STATE_DEPTH || !lua_checkstack(L, 8))
        invalid(L, t, "checkpoint exceeds nesting limit");
    unsigned tag = (unsigned)read_uint(L, t, 1);
    switch (tag) {
    case 't':
    case 'f':
        lua_pushboolean(L, tag == 't');
        return;
    case 'i': {
        uint64_t bits = read_uint(L, t, 8);
        int64_t value;
        memcpy(&value, &bits, sizeof(value));
        lua_pushinteger(L, value);
        return;
    }
    case 's': {
        unsigned size = (unsigned)read_uint(L, t, 2);
        if (size > 1024 || size > t->next.state.size - t->offset)
            invalid(L, t, "invalid checkpoint string");
        lua_pushlstring(L, (const char *)t->next.state.bytes + t->offset, size);
        t->offset += size;
        return;
    }
    case 'a':
    case 'r': {
        unsigned count = (unsigned)read_uint(L, t, 2);
        if (count > 256 || ++t->seen_count > BOAT_PLUGIN_STATE_TABLES)
            invalid(L, t, "checkpoint exceeds table limits");
        lua_newtable(L);
        for (unsigned i = 0; i < count; ++i) {
            if (tag == 'r') {
                unsigned size = (unsigned)read_uint(L, t, 1);
                if (!size || size > 63 || size > t->next.state.size - t->offset)
                    invalid(L, t, "invalid checkpoint key");
                lua_pushlstring(L, (const char *)t->next.state.bytes + t->offset, size);
                t->offset += size;
            } else
                lua_pushinteger(L, i + 1);
            decode(L, t, depth + 1);
            lua_rawset(L, -3);
        }
        return;
    }
    default:
        invalid(L, t, "unknown checkpoint tag");
    }
}

static int random_integer(lua_State *L)
{
    Transition *t = lua_touserdata(L, lua_upvalueindex(1));
    uint32_t x = t->next.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    t->next.rng = x;
    lua_pushinteger(L, x);
    return 1;
}

static void integer_field(lua_State *L, const char *name, int64_t value)
{
    lua_pushinteger(L, value);
    lua_setfield(L, -2, name);
}

static void string_field(lua_State *L, const char *name, const char *value)
{
    lua_pushstring(L, value);
    lua_setfield(L, -2, name);
}

static void bounded_text(lua_State *L, Transition *t, int table, const char *key, char *out,
    size_t capacity, const char *problem)
{
    lua_getfield(L, table, key);
    size_t size = 0;
    const char *value = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &size) : NULL;
    if (!value || !size || size >= capacity)
        invalid(L, t, problem);
    // Rooms carry ASCII. Packages for places run in none, and their places have other letters.
    if (!boat_text_printable(value, size, t->next.places_enabled))
        invalid(L, t, "resource text requires printable ASCII");
    memcpy(out, value, size);
    out[size] = 0;
    lua_pop(L, 1);
}

static void command_text(lua_State *L, Transition *t, int table, const char *key, char *out)
{
    bounded_text(L, t, table, key, out, BOAT_PLUGIN_TEXT,
        "resource id/label requires 1..23 printable ASCII characters");
}

static unsigned regard_field(lua_State *L, Transition *t, int command, const char *path)
{
    unsigned regard = 0;
    lua_getfield(L, command, "regard");
    if (!lua_isnil(L, -1)) {
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0
            || lua_tointeger(L, -1) > BOAT_PLUGIN_REGARD)
            invalid_field(L, t, path, "regard must be an integer from 0 to 5");
        regard = (unsigned)lua_tointeger(L, -1);
    }
    lua_pop(L, 1);
    return regard;
}

// quay.say, quay.row and quay.close. The batch's first clears the menu; BEGUN is set after it.
static void quay_command(
    lua_State *L, Transition *t, int command, const char *path, const char *kind, bool begun)
{
    BoatPluginQuay *quay = &t->next.quay;
    const bool say = !strcmp(kind, "quay.say"), row = !strcmp(kind, "quay.row");
    if (!t->next.places_enabled)
        invalid_field(L, t, path, "quay commands require objective.places");
    if (!begun)
        *quay = (BoatPluginQuay) { 0 };
    else if (!say && !row)
        invalid_field(L, t, path, "quay.close must be the batch's only quay command");
    lua_pushnil(L);
    while (lua_next(L, command)) {
        lua_pop(L, 1);
        const char *key = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        if (strcmp(key, "kind") && strcmp(key, "generation")
            && !(say
                && (!strcmp(key, "who") || !strcmp(key, "face") || !strcmp(key, "text")
                    || !strcmp(key, "regard")))
            && !(row && (!strcmp(key, "id") || !strcmp(key, "label"))))
            invalid_field(L, t, path, "unknown command field");
    }
    if (say) {
        if (quay->text[0])
            invalid_field(L, t, path, "one quay.say per batch");
        command_text(L, t, command, "who", quay->who);
        lua_getfield(L, command, "face");
        if (!lua_isnil(L, -1))
            command_text(L, t, command, "face", quay->face);
        lua_pop(L, 1);
        bounded_text(L, t, command, "text", quay->text, sizeof(quay->text),
            "quay.say text requires 1..160 printable ASCII characters");
        quay->regard = regard_field(L, t, command, path);
    } else if (row) {
        if (quay->row_count == BOAT_PLUGIN_QUAY_ROWS)
            invalid_field(L, t, path, "quay row capacity exceeded");
        const unsigned at = quay->row_count;
        command_text(L, t, command, "id", quay->rows[at].id);
        command_text(L, t, command, "label", quay->rows[at].label);
        for (unsigned i = 0; i < at; ++i)
            if (!strcmp(quay->rows[i].id, quay->rows[at].id))
                invalid_field(L, t, path, "conflicting commands for one resource id");
        ++quay->row_count;
    }
}

static bool known_place(const Transition *t, const char *name)
{
    for (unsigned i = 0; i < t->place_count; ++i)
        if (!strcmp(t->places[i].name, name))
            return true;
    return false;
}

// place.set: what the scene and the radio make of the player's standing at one of context.places.
static void place_command(
    lua_State *L, Transition *t, int command, const char *path, char touched[BOAT_PLUGIN_TEXT])
{
    BoatPluginObjective *o = &t->next;
    if (!o->places_enabled)
        invalid_field(L, t, path, "place.set requires objective.places");
    lua_pushnil(L);
    while (lua_next(L, command)) {
        lua_pop(L, 1);
        const char *key = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        if (strcmp(key, "kind") && strcmp(key, "generation") && strcmp(key, "id")
            && strcmp(key, "regard") && strcmp(key, "radio") && strcmp(key, "goal"))
            invalid_field(L, t, path, "unknown command field");
    }
    BoatPluginStanding next = { 0 };
    command_text(L, t, command, "id", next.place);
    if (!known_place(t, next.place))
        invalid_field(L, t, path, "place.set id must be one of context.places");
    next.regard = regard_field(L, t, command, path);
    lua_getfield(L, command, "radio");
    const bool says = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (says)
        bounded_text(L, t, command, "radio", next.radio, sizeof(next.radio),
            "place.set radio requires 1..64 printable ASCII characters");
    lua_getfield(L, command, "goal");
    if (!lua_isnil(L, -1) && !lua_isboolean(L, -1))
        invalid_field(L, t, path, "place.set goal must be a boolean");
    next.goal = lua_toboolean(L, -1);
    lua_pop(L, 1);
    memcpy(touched, next.place, BOAT_PLUGIN_TEXT);

    unsigned at = 0;
    while (at < o->standing_count && strcmp(o->standings[at].place, next.place))
        ++at;
    if (next.regard || says || next.goal) {
        if (at == BOAT_PLUGIN_STANDINGS)
            invalid_field(L, t, path, "place capacity exceeded");
        o->standings[at] = next;
        o->standing_count += at == o->standing_count;
    } else if (at < o->standing_count) {
        o->standings[at] = o->standings[--o->standing_count];
        o->standings[o->standing_count] = (BoatPluginStanding) { 0 };
    }
}

// A command whose only field is the id of something in the world.
static void world_command(
    lua_State *L, Transition *t, int command, const char *path, const char *kind, char *id)
{
    if (!t->next.places_enabled) {
        char problem[64];
        snprintf(problem, sizeof(problem), "%s requires objective.places", kind);
        invalid_field(L, t, path, problem);
    }
    lua_pushnil(L);
    while (lua_next(L, command)) {
        lua_pop(L, 1);
        const char *key = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        if (strcmp(key, "kind") && strcmp(key, "generation") && strcmp(key, "id"))
            invalid_field(L, t, path, "unknown command field");
    }
    command_text(L, t, command, "id", id);
}

// boat.take: the host decides whether there is room for it, and says boat.refused if not.
static void boat_command(lua_State *L, Transition *t, int command, const char *path)
{
    char id[BOAT_PLUGIN_TEXT] = { 0 };
    world_command(L, t, command, path, "boat.take", id);
    if (!strcmp(id, BOAT_PLUGIN_OWN_BOAT))
        id[0] = 0;
    memset(t->next.boat, 0, sizeof(t->next.boat));
    memcpy(t->next.boat, id, strlen(id));
}

// radio.say: a line for the boat's own radio, once.
static void radio_command(lua_State *L, Transition *t, int command, const char *path)
{
    if (!t->next.places_enabled)
        invalid_field(L, t, path, "radio.say requires objective.places");
    lua_pushnil(L);
    while (lua_next(L, command)) {
        lua_pop(L, 1);
        const char *key = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        if (strcmp(key, "kind") && strcmp(key, "generation") && strcmp(key, "text"))
            invalid_field(L, t, path, "unknown command field");
    }
    bounded_text(L, t, command, "text", t->next.radio, sizeof(t->next.radio),
        "radio.say text requires 1..64 printable ASCII characters");
}

// thing.show and thing.hide. The host knows which there are, and passes over others.
static void thing_command(lua_State *L, Transition *t, int command, const char *path, bool show,
    char touched[BOAT_PLUGIN_TEXT])
{
    BoatPluginObjective *o = &t->next;
    char id[BOAT_PLUGIN_TEXT] = { 0 };
    world_command(L, t, command, path, show ? "thing.show" : "thing.hide", id);
    memcpy(touched, id, sizeof(id));
    unsigned at = 0;
    while (at < o->thing_count && strcmp(o->things[at], id))
        ++at;
    if (show && at == o->thing_count) {
        if (at == BOAT_PLUGIN_THINGS)
            invalid_field(L, t, path, "thing capacity exceeded");
        memcpy(o->things[o->thing_count++], id, sizeof(id));
    } else if (!show && at < o->thing_count) {
        --o->thing_count;
        memmove(o->things[at], o->things[at + 1], (o->thing_count - at) * sizeof(o->things[0]));
        memset(o->things[o->thing_count], 0, sizeof(o->things[0]));
    }
}

static bool named(const char *key, const char *const *names)
{
    for (; *names; ++names)
        if (!strcmp(key, *names))
            return true;
    return false;
}

// A command of a package with objective.places that has only the fields FIELDS.
static void place_fields(lua_State *L, Transition *t, int command, const char *path,
    const char *kind, const char *const *fields)
{
    char problem[64];
    if (!t->next.places_enabled) {
        snprintf(problem, sizeof(problem), "%s requires objective.places", kind);
        invalid_field(L, t, path, problem);
    }
    lua_pushnil(L);
    while (lua_next(L, command)) {
        lua_pop(L, 1);
        const char *key = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        if (strcmp(key, "kind") && strcmp(key, "generation") && !named(key, fields))
            invalid_field(L, t, path, "unknown command field");
    }
}

// boat.lies: the place where a boat that the player is not in lies. Without one it is nowhere.
static void berth_command(
    lua_State *L, Transition *t, int command, const char *path, char touched[BOAT_PLUGIN_TEXT])
{
    static const char *const fields[] = { "id", "place", "mark", NULL };
    BoatPluginObjective *o = &t->next;
    place_fields(L, t, command, path, "boat.lies", fields);
    BoatPluginBerth next = { 0 };
    command_text(L, t, command, "id", next.id);
    lua_getfield(L, command, "place");
    const bool somewhere = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (somewhere) {
        command_text(L, t, command, "place", next.place);
        if (!known_place(t, next.place))
            invalid_field(L, t, path, "boat.lies place must be one of context.places");
    }
    lua_getfield(L, command, "mark");
    if (!lua_isnil(L, -1) && !lua_isboolean(L, -1))
        invalid_field(L, t, path, "boat.lies mark must be a boolean");
    next.mark = lua_toboolean(L, -1);
    lua_pop(L, 1);
    memcpy(touched, next.id, BOAT_PLUGIN_TEXT);

    unsigned at = 0;
    while (at < o->berth_count && strcmp(o->berths[at].id, next.id))
        ++at;
    if (somewhere) {
        if (at == BOAT_PLUGIN_BERTHS)
            invalid_field(L, t, path, "berth capacity exceeded");
        o->berths[at] = next;
        o->berth_count += at == o->berth_count;
    } else if (at < o->berth_count) {
        o->berths[at] = o->berths[--o->berth_count];
        o->berths[o->berth_count] = (BoatPluginBerth) { 0 };
    }
}

// boat.show and boat.hide. The host knows which boats there are, and passes over others.
static void afloat_command(lua_State *L, Transition *t, int command, const char *path, bool show,
    char touched[BOAT_PLUGIN_TEXT])
{
    static const char *const shows[] = { "id", "how", "berth", "now", "near", NULL };
    static const char *const hides[] = { "id", NULL };
    BoatPluginObjective *o = &t->next;
    BoatPluginBoat next = { .order = { .errand = BOAT_CAST_LIES } };
    place_fields(L, t, command, path, show ? "boat.show" : "boat.hide", show ? shows : hides);
    command_text(L, t, command, "id", next.id);
    memcpy(touched, next.id, sizeof(next.id));
    lua_getfield(L, command, "how");
    if (!lua_isnil(L, -1)) {
        const char *how = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        unsigned e = BOAT_CAST_LIES;
        while (e < BOAT_CAST_ERRANDS && strcmp(how, boat_cast_errand_name((BoatCastErrand)e)))
            ++e;
        if (e == BOAT_CAST_ERRANDS)
            invalid_field(L, t, path, "boat.show how must be lies, follows or sails");
        next.order.errand = (unsigned char)e;
    }
    lua_getfield(L, command, "berth");
    if (!lua_isnil(L, -1)) {
        const lua_Integer berth = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : 0;
        if (berth < 1 || berth > BOAT_CAST_BERTHS || next.order.errand == BOAT_CAST_SAILS)
            invalid_field(L, t, path, "boat.show berth is 1 to 4, for one that lies or follows");
        next.order.into = next.order.errand == BOAT_CAST_FOLLOWS;
        next.order.berth = (unsigned char)(berth - 1);
    }
    lua_getfield(L, command, "now");
    if (!lua_isnil(L, -1) && !lua_isboolean(L, -1))
        invalid_field(L, t, path, "boat.show now must be true or false");
    next.order.now = lua_toboolean(L, -1);
    lua_getfield(L, command, "near");
    if (!lua_isnil(L, -1)) {
        const lua_Integer radius = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : 0;
        if (radius < 1 || radius > 250)
            invalid_field(L, t, path, "boat.show near must be 1 to 250 whole metres");
        next.near = (unsigned)radius;
    }
    lua_pop(L, 4);
    unsigned at = 0;
    while (at < o->boat_count && strcmp(o->boats[at].id, next.id))
        ++at;
    if (show) {
        if (at == BOAT_PLUGIN_BOATS)
            invalid_field(L, t, path, "boat capacity exceeded");
        o->boats[at] = next;
        o->boat_count += at == o->boat_count;
    } else if (at < o->boat_count) {
        --o->boat_count;
        memmove(&o->boats[at], &o->boats[at + 1], (o->boat_count - at) * sizeof(o->boats[0]));
        o->boats[o->boat_count] = (BoatPluginBoat) { 0 };
    }
}

// hour.hold and hour.release.
static void hour_command(lua_State *L, Transition *t, int command, const char *path, bool hold)
{
    static const char *const holds[] = { "hour", "over", NULL };
    static const char *const releases[] = { "over", NULL };
    place_fields(L, t, command, path, hold ? "hour.hold" : "hour.release", hold ? holds : releases);
    BoatHourWish next = { .held = hold, .over = 6 };
    if (hold) {
        const int type = lua_getfield(L, command, "hour");
        const double hour = lua_tonumber(L, -1);
        if (type != LUA_TNUMBER || !(hour >= 0 && hour < 24))
            invalid_field(L, t, path, "hour.hold hour must be a number from 0, below 24");
        next.hour = (float)hour;
        lua_pop(L, 1);
    }
    const int type = lua_getfield(L, command, "over");
    const double over = lua_tonumber(L, -1);
    if (type != LUA_TNIL) {
        if (type != LUA_TNUMBER || !(over >= 0 && over <= BOAT_PLUGIN_HOUR_OVER))
            invalid_field(L, t, path, "over must be 0 to 60 seconds");
        next.over = (float)over;
    }
    lua_pop(L, 1);
    t->next.hour = next;
}

// day.sleep: ask the host to advance the world clock to morning with an optional rorbu caption.
static void sleep_command(lua_State *L, Transition *t, int command, const char *path)
{
    static const char *const fields[] = { "hour", "caption", NULL };
    place_fields(L, t, command, path, "day.sleep", fields);
    BoatPluginSleep next = { .requested = true };
    const int type = lua_getfield(L, command, "hour");
    const double hour = lua_tonumber(L, -1);
    if (type != LUA_TNUMBER || !(hour >= 0 && hour < 24))
        invalid_field(L, t, path, "day.sleep hour must be a number from 0, below 24");
    next.hour = (float)hour;
    lua_pop(L, 1);
    lua_getfield(L, command, "caption");
    const bool has_caption = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (has_caption)
        bounded_text(L, t, command, "caption", next.caption, sizeof(next.caption),
            "day.sleep caption requires 1..64 printable ASCII characters");
    t->next.sleep = next;
}

// pilot.hold and pilot.release: whether Pip may steer, and why not.
static void pilot_command(lua_State *L, Transition *t, int command, const char *path, bool hold)
{
    static const char *const holds[] = { "text", NULL };
    place_fields(
        L, t, command, path, hold ? "pilot.hold" : "pilot.release", hold ? holds : holds + 1);
    memset(t->next.pilot_held, 0, sizeof(t->next.pilot_held));
    if (hold)
        bounded_text(L, t, command, "text", t->next.pilot_held, sizeof(t->next.pilot_held),
            "pilot.hold text requires 1..64 printable ASCII characters");
}

static void command_music_id(
    lua_State *L, Transition *t, int table, const char *cmd_path, const char *key, char *out)
{
    char field_path[64];
    snprintf(field_path, sizeof(field_path), "%s.%s", cmd_path, key);
    lua_getfield(L, table, key);
    size_t size = 0;
    const char *value = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &size) : NULL;
    if (!value || !size || size >= BOAT_PLUGIN_MUSIC_TEXT || memchr(value, 0, size))
        invalid_field(L, t, field_path,
            "music id requires 1..31 characters of a-z, 0-9, '.', '_' or '-' starting with a-z");
    memcpy(out, value, size);
    out[size] = 0;
    if (!boat_plugin_music_id_valid(out, BOAT_PLUGIN_MUSIC_TEXT))
        invalid_field(L, t, field_path,
            "music id requires 1..31 characters of a-z, 0-9, '.', '_' or '-' starting with a-z");
    lua_pop(L, 1);
}

static void commands(lua_State *L, Transition *t, int list)
{
    if (!lua_istable(L, list))
        invalid_field(L, t, "commands", "commands must be a dense list");
    size_t count = lua_rawlen(L, list), entries = 0;
    if (count > BOAT_PLUGIN_COMMANDS)
        invalid_field(L, t, "commands", "command capacity exceeded");
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > count)
            invalid_field(L, t, "commands", "commands must be a dense list");
        ++entries;
    }
    if (entries != count)
        invalid_field(L, t, "commands", "command list has gaps");
    t->next.command_count = (unsigned)count;
    memset(t->next.commands, 0, sizeof(t->next.commands));
    memset(t->next.radio, 0, sizeof(t->next.radio));
    t->next.sleep = (BoatPluginSleep) { 0 };
    char touched[BOAT_PLUGIN_COMMANDS][BOAT_PLUGIN_TEXT];
    // Separate ID namespaces: HUD rows, timers, each work/cargo command kind, and music.request.
    int space[BOAT_PLUGIN_COMMANDS];
    unsigned supplies = 0, guides = 0, parcels = 0, musics = 0;
    bool quays = false, closed = false;
    for (unsigned i = 0; i < count; ++i) {
        char cmd_path[32], field_path[64];
        snprintf(cmd_path, sizeof(cmd_path), "commands[%u]", i + 1);
        lua_rawgeti(L, list, i + 1);
        if (!lua_istable(L, -1))
            invalid_field(L, t, cmd_path, "command must be a record");
        int command = lua_absindex(L, -1);
        lua_getfield(L, command, "kind");
        size_t kind_len = 0;
        const char *kind = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &kind_len) : "";
        bool set = !strcmp(kind, "timer.set"), cancel = !strcmp(kind, "timer.cancel");
        bool timer = set || cancel;
        bool remove = !strcmp(kind, "hud.remove");
        bool enable = !strcmp(kind, "work.enable"), supply = !strcmp(kind, "cargo.supply");
        bool guide = !strcmp(kind, "work.guide");
        bool parcel_give = !strcmp(kind, "parcel.give");
        bool parcel_clear = !strcmp(kind, "parcel.clear");
        bool parcel = parcel_give || parcel_clear;
        bool work = enable || supply || guide || parcel;
        bool music = !strcmp(kind, "music.request");
        bool closing = !strcmp(kind, "quay.close");
        bool quay = closing || !strcmp(kind, "quay.say") || !strcmp(kind, "quay.row");
        bool place = !strcmp(kind, "place.set"), take = !strcmp(kind, "boat.take");
        bool lying = !strcmp(kind, "boat.lies");
        bool showing = !strcmp(kind, "thing.show");
        bool thing = showing || !strcmp(kind, "thing.hide");
        bool radio = !strcmp(kind, "radio.say");
        bool sending = !strcmp(kind, "boat.show");
        bool afloat = sending || !strcmp(kind, "boat.hide");
        bool holding = !strcmp(kind, "hour.hold");
        bool hour = holding || !strcmp(kind, "hour.release");
        bool sleep = !strcmp(kind, "day.sleep");
        bool keeping = !strcmp(kind, "pilot.hold");
        bool pilot = keeping || !strcmp(kind, "pilot.release");
        bool world = place || take || lying || thing || radio || afloat || hour || sleep || pilot;
        if (kind_len != strlen(kind)
            || (!timer && !remove && !work && !music && !quay && !world
                && strcmp(kind, "hud.set"))) {
            snprintf(field_path, sizeof(field_path), "%s.kind", cmd_path);
            invalid_field(L, t, field_path, "unsupported command kind");
        }
        if (timer && !t->next.timers_enabled)
            invalid_field(L, t, cmd_path, "timer commands require objective.timers");
        if (work && !t->next.work_enabled)
            invalid_field(L, t, cmd_path,
                enable            ? "work.enable requires a free package with scene.work"
                    : supply      ? "cargo.supply requires a free package with scene.work"
                    : guide       ? "work.guide requires a free package with scene.work"
                    : parcel_give ? "parcel.give requires a free package with scene.work"
                                  : "parcel.clear requires a free package with scene.work");
        if (music && !t->next.music_control_enabled)
            invalid_field(L, t, cmd_path, "music.request requires music.control");
        // One crate, one guidance target, one parcel action and one music request per batch.
        if ((supply && supplies++) || (guide && guides++))
            invalid_field(L, t, cmd_path, "one cargo.supply and one work.guide per batch");
        if (parcel && parcels++)
            invalid_field(L, t, cmd_path, "one parcel command per batch");
        if (music && musics++)
            invalid_field(L, t, cmd_path, "one music.request per batch");
        BoatPluginCommand *intent = &t->next.commands[i];
        snprintf(intent->kind, sizeof(intent->kind), "%s", kind);
        intent->generation = t->next.generation;
        lua_pop(L, 1);
        if (quay || world) {
            touched[i][0] = 0;
            space[i] = lying ? 16
                : pilot      ? 15
                : sleep      ? 14
                : hour       ? 13
                : afloat     ? 12
                : radio      ? 11
                : thing      ? 10
                : take       ? 9
                : place      ? 8
                             : 7;
            if (take) {
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 9)
                        invalid_field(L, t, cmd_path, "one boat.take per batch");
                boat_command(L, t, command, cmd_path);
            } else if (lying) {
                berth_command(L, t, command, cmd_path, touched[i]);
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 16 && !strcmp(touched[j], touched[i]))
                        invalid_field(L, t, cmd_path, "conflicting commands for one resource id");
            } else if (radio) {
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 11)
                        invalid_field(L, t, cmd_path, "one radio.say per batch");
                radio_command(L, t, command, cmd_path);
            } else if (hour) {
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 13)
                        invalid_field(L, t, cmd_path, "one hour command per batch");
                hour_command(L, t, command, cmd_path, holding);
            } else if (pilot) {
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 15)
                        invalid_field(L, t, cmd_path, "one pilot command per batch");
                pilot_command(L, t, command, cmd_path, keeping);
            } else if (sleep) {
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 14)
                        invalid_field(L, t, cmd_path, "one day.sleep per batch");
                sleep_command(L, t, command, cmd_path);
            } else if (afloat) {
                afloat_command(L, t, command, cmd_path, sending, touched[i]);
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 12 && !strcmp(touched[j], touched[i]))
                        invalid_field(L, t, cmd_path, "conflicting commands for one resource id");
            } else if (thing) {
                thing_command(L, t, command, cmd_path, showing, touched[i]);
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 10 && !strcmp(touched[j], touched[i]))
                        invalid_field(L, t, cmd_path, "conflicting commands for one resource id");
            } else if (place) {
                place_command(L, t, command, cmd_path, touched[i]);
                for (unsigned j = 0; j < i; ++j)
                    if (space[j] == 8 && !strcmp(touched[j], touched[i]))
                        invalid_field(L, t, cmd_path, "conflicting commands for one resource id");
            } else {
                if (closed)
                    invalid_field(
                        L, t, cmd_path, "quay.close must be the batch's only quay command");
                quay_command(L, t, command, cmd_path, kind, quays);
                quays = true;
                closed = closing;
            }
            lua_getfield(L, command, "generation");
            if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) != t->next.generation) {
                snprintf(field_path, sizeof(field_path), "%s.generation", cmd_path);
                invalid_field(L, t, field_path, "stale resource generation");
            }
            lua_pop(L, 2);
            continue;
        }
        lua_pushnil(L);
        while (lua_next(L, command)) {
            lua_pop(L, 1);
            size_t key_len = 0;
            const char *key = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &key_len) : "";
            bool allowed = lua_type(L, -1) == LUA_TSTRING && key_len == strlen(key)
                && (!strcmp(key, "kind") || !strcmp(key, "generation")
                    || (music ? (!strcmp(key, "cue") || !strcmp(key, "mood"))
                              : (!strcmp(key, "id")
                                    || (timer ? (set && !strcmp(key, "tick"))
                                              : (!remove && !work
                                                    && (!strcmp(key, "label")
                                                        || !strcmp(key, "value")))))));
            if (!allowed) {
                if (lua_type(L, -1) == LUA_TSTRING && key_len == strlen(key) && key_len < 32)
                    snprintf(field_path, sizeof(field_path), "%s.%s", cmd_path, key);
                else
                    snprintf(field_path, sizeof(field_path), "%s", cmd_path);
                invalid_field(L, t, field_path, "unknown command field");
            }
        }
        lua_getfield(L, command, "generation");
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) != t->next.generation) {
            snprintf(field_path, sizeof(field_path), "%s.generation", cmd_path);
            invalid_field(L, t, field_path, "stale resource generation");
        }
        lua_pop(L, 1);
        if (music) {
            space[i] = 6;
            touched[i][0] = 0;
            command_music_id(L, t, command, cmd_path, "cue", intent->cue);
            command_music_id(L, t, command, cmd_path, "mood", intent->mood);
            lua_pop(L, 1);
            continue;
        }
        BoatPluginHud hud = { 0 };
        command_text(L, t, command, "id", hud.id);
        space[i] = timer ? 1 : enable ? 2 : supply ? 3 : guide ? 4 : parcel ? 5 : 0;
        for (unsigned j = 0; j < i; ++j)
            if (space[j] == space[i] && !strcmp(touched[j], hud.id))
                invalid_field(L, t, cmd_path, "conflicting commands for one resource id");
        memcpy(intent->id, hud.id, sizeof(hud.id));
        memcpy(touched[i], hud.id, sizeof(hud.id));
        if (work) {
            lua_pop(L, 1);
            continue;
        }
        if (timer) {
            int64_t due = 0;
            if (set) {
                lua_getfield(L, command, "tick");
                if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) <= t->next.tick)
                    invalid(L, t, "timer tick must be an integer after the current tick");
                due = lua_tointeger(L, -1);
                intent->value = due;
                lua_pop(L, 1);
            }
            unsigned slot = 0;
            while (slot < t->next.timer_count && strcmp(t->next.timers[slot].id, hud.id))
                ++slot;
            if (slot < t->next.timer_count) {
                --t->next.timer_count;
                memmove(t->next.timers + slot, t->next.timers + slot + 1,
                    (t->next.timer_count - slot) * sizeof(t->next.timers[0]));
            }
            if (set) {
                if (t->next.timer_count == BOAT_PLUGIN_TIMERS)
                    invalid(L, t, "timer capacity exceeded");
                // Canonical order defines simultaneous delivery, independent of command order.
                slot = 0;
                while (slot < t->next.timer_count
                    && (t->next.timers[slot].tick < due
                        || (t->next.timers[slot].tick == due
                            && strcmp(t->next.timers[slot].id, hud.id) < 0)))
                    ++slot;
                memmove(t->next.timers + slot + 1, t->next.timers + slot,
                    (t->next.timer_count - slot) * sizeof(t->next.timers[0]));
                t->next.timers[slot] = (BoatPluginTimer) { .tick = due };
                memcpy(t->next.timers[slot].id, hud.id, sizeof(hud.id));
                ++t->next.timer_count;
            }
            memset(t->next.timers + t->next.timer_count, 0,
                (BOAT_PLUGIN_TIMERS - t->next.timer_count) * sizeof(t->next.timers[0]));
            lua_pop(L, 1);
            continue;
        }
        if (remove) {
            unsigned slot = 0;
            while (slot < t->next.hud_count && strcmp(t->next.hud[slot].id, hud.id))
                ++slot;
            if (slot < t->next.hud_count) {
                --t->next.hud_count;
                memmove(t->next.hud + slot, t->next.hud + slot + 1,
                    (t->next.hud_count - slot) * sizeof(t->next.hud[0]));
                memset(t->next.hud + t->next.hud_count, 0, sizeof(t->next.hud[0]));
            }
            lua_pop(L, 1);
            continue;
        }
        command_text(L, t, command, "label", hud.label);
        lua_getfield(L, command, "value");
        if (!lua_isinteger(L, -1))
            invalid(L, t, "HUD value must be an integer");
        hud.value = lua_tointeger(L, -1);
        intent->value = hud.value;
        memcpy(intent->label, hud.label, sizeof(hud.label));
        lua_pop(L, 1);
        unsigned slot = 0;
        while (slot < t->next.hud_count && strcmp(t->next.hud[slot].id, hud.id))
            ++slot;
        if (slot == BOAT_PLUGIN_HUD)
            invalid(L, t, "HUD capacity exceeded");
        if (slot == t->next.hud_count)
            ++t->next.hud_count;
        t->next.hud[slot] = hud;
        lua_pop(L, 1);
    }
}

// context.text(NAME, ...) and, with ORIGINAL, context.original: the line NAME with its {1} to {9}
// filled in, or nil when there is none. A blank without its argument is an error.
static int text_line(lua_State *L)
{
    const Transition *t = lua_touserdata(L, lua_upvalueindex(1));
    const char *name = luaL_checkstring(L, 1);
    const char *line
        = boat_plugin_texts_line(t->texts, name, lua_toboolean(L, lua_upvalueindex(2)));
    if (!line) {
        lua_pushnil(L);
        return 1;
    }
    char out[1024];
    size_t size = 0;
    while (*line) {
        const char *piece = line;
        size_t length = 1;
        if (*line == '{') {
            piece = luaL_checklstring(L, line[1] - '0' + 1, &length);
            line += 2;
        }
        ++line;
        if (length > sizeof(out) - size)
            return luaL_error(L, "the line '%s' is too long when filled in", name);
        memcpy(out + size, piece, length);
        size += length;
    }
    lua_pushlstring(L, out, size);
    return 1;
}

static int transition(lua_State *L)
{
    Transition *t = lua_touserdata(L, 1);
    if (!lua_istable(L, 2))
        return invalid(L, t, "objective entry must return a callback table");
    const char *name = t->transition == BOAT_PLUGIN_OBJECTIVE_UPDATE ? "update"
        : t->transition == BOAT_PLUGIN_OBJECTIVE_MIGRATE             ? "migrate"
                                                                     : "init";
    lua_getfield(L, 2, name);
    if (!lua_isfunction(L, -1))
        return invalid(L, t, "objective callback is missing");
    lua_newtable(L);
    integer_field(L, "tick", t->next.tick);
    integer_field(L, "generation", t->next.generation);
    integer_field(L, "state_version", t->next.state_version ? t->next.state_version : 1);
    if (t->transition == BOAT_PLUGIN_OBJECTIVE_MIGRATE)
        integer_field(L, "previous_state_version", t->previous_version);
    lua_pushlightuserdata(L, t);
    lua_pushcclosure(L, random_integer, 1);
    lua_setfield(L, -2, "random");
    for (int original = 0; t->texts && original < 2; ++original) {
        lua_pushlightuserdata(L, t);
        lua_pushboolean(L, original);
        lua_pushcclosure(L, text_line, 2);
        lua_setfield(L, -2, original ? "original" : "text");
    }
    lua_newtable(L);
    for (unsigned i = 0; i < t->event_count; ++i) {
        const BoatPluginEvent *event = &t->events[i];
        lua_newtable(L);
        integer_field(L, "tick", event->tick);
        integer_field(L, "sequence", event->sequence);
        if (event->load)
            integer_field(L, "load", event->load);
        if (event->crew)
            integer_field(L, "crew", event->crew);
        if (event->metres)
            integer_field(L, "metres", event->metres);
        string_field(L, "kind", event->kind);
        string_field(L, "id", event->id);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "events");
    if (t->next.places_enabled) {
        lua_pushboolean(L, t->next.story);
        lua_setfield(L, -2, "story");
        if (t->next.clock_hour_set)
            integer_field(L, "hour", (int64_t)(t->next.clock_hour % 24));
        lua_newtable(L);
        for (unsigned i = 0; i < t->place_count; ++i) {
            const BoatPluginPlace *place = &t->places[i];
            lua_newtable(L);
            string_field(L, "name", place->name);
            integer_field(L, "east", place->east);
            integer_field(L, "north", place->north);
            integer_field(L, "people", place->people);
            lua_pushboolean(L, place->seen);
            lua_setfield(L, -2, "seen");
            lua_rawseti(L, -2, i + 1);
        }
        lua_setfield(L, -2, "places");
    }
    if (t->next.timers_enabled) {
        lua_newtable(L);
        unsigned due = 0;
        if (t->transition == BOAT_PLUGIN_OBJECTIVE_UPDATE)
            while (due < t->next.timer_count && t->next.timers[due].tick <= t->next.tick) {
                lua_newtable(L);
                integer_field(L, "tick", t->next.timers[due].tick);
                string_field(L, "id", t->next.timers[due].id);
                lua_rawseti(L, -2, due + 1);
                ++due;
            }
        lua_setfield(L, -2, "timers");
        t->next.timer_count -= due;
        memmove(
            t->next.timers, t->next.timers + due, t->next.timer_count * sizeof(t->next.timers[0]));
        memset(t->next.timers + t->next.timer_count, 0,
            (BOAT_PLUGIN_TIMERS - t->next.timer_count) * sizeof(t->next.timers[0]));
    }
    bool with_state = t->transition == BOAT_PLUGIN_OBJECTIVE_UPDATE
        || t->transition == BOAT_PLUGIN_OBJECTIVE_MIGRATE;
    if (with_state) {
        decode(L, t, 0);
        t->seen_count = 0;
        encode(L, t, -1, 0);
        if (t->offset != t->next.state.size || t->encoded.size != t->next.state.size
            || memcmp(t->encoded.bytes, t->next.state.bytes, t->encoded.size))
            return invalid(L, t, "checkpoint is not canonical");
        t->encoded.size = 0;
        t->seen_count = 0;
    }
    lua_call(L, with_state ? 2 : 1, 2);
    encode(L, t, -2, 0);
    commands(L, t, lua_absindex(L, -1));
    t->next.state = t->encoded;
    if (t->event_count)
        t->next.acknowledged = t->events[t->event_count - 1].sequence;
    t->next.initialized = true;
    t->next.quarantined = false;
    return 0;
}

static BoatPluginStatus step(BoatPluginObjective *objective, const char *source, size_t size,
    BoatPluginTransition action, int64_t tick, const BoatPluginEvent *events, unsigned event_count,
    const BoatPluginLimits *limits, const BoatPluginPlace *places, unsigned place_count,
    const BoatPluginTexts *texts, BoatPluginDiagnostic *diagnostic, unsigned previous_version)
{
    BoatPluginDiagnostic local = { 0 };
    if (!diagnostic)
        diagnostic = &local;
    *diagnostic = (BoatPluginDiagnostic) { 0 };
    if (!limits)
        limits = &boat_plugin_default_limits;
    bool reset = action == BOAT_PLUGIN_OBJECTIVE_RESET;
    bool init = action == BOAT_PLUGIN_OBJECTIVE_INIT;
    const char *error = NULL;
    if (!objective || !source || size > BOAT_PLUGIN_SOURCE_MAX || size > limits->source_bytes)
        error = "invalid objective or source size";
    else if (limits->memory_bytes > boat_plugin_default_limits.memory_bytes
        || limits->instructions > boat_plugin_default_limits.instructions)
        error = "transition budgets cannot exceed host limits";
    else if (action < BOAT_PLUGIN_OBJECTIVE_INIT || action > BOAT_PLUGIN_OBJECTIVE_RESET || tick < 0
        || objective->state_version > 65535 || !objective->generation || !objective->rng
        || objective->hud_count > BOAT_PLUGIN_HUD || !boat_plugin_objective_timers_valid(objective)
        || objective->state.size > BOAT_PLUGIN_STATE_BYTES || objective->acknowledged < 0
        || objective->tick < 0)
        error = "invalid checkpoint or transition";
    else if ((!init && !reset && !objective->initialized) || (init && objective->initialized))
        error = "transition requires the appropriate initialized state";
    else if (objective->quarantined && !reset && action != BOAT_PLUGIN_OBJECTIVE_MIGRATE)
        error = "objective is quarantined; reset or migrate explicitly";
    else if (tick < objective->tick
        || (action == BOAT_PLUGIN_OBJECTIVE_UPDATE && (tick <= objective->tick || tick % 12)))
        error = "update requires a later 12-tick boundary";
    else if (event_count > BOAT_PLUGIN_EVENTS || (event_count && !events)
        || ((init || reset || action == BOAT_PLUGIN_OBJECTIVE_MIGRATE) && event_count))
        error = "invalid event batch or event capacity exceeded";
    for (unsigned i = 0; !error && i < objective->hud_count; ++i)
        if (!memchr(objective->hud[i].id, 0, sizeof(objective->hud[i].id))
            || !memchr(objective->hud[i].label, 0, sizeof(objective->hud[i].label)))
            error = "invalid HUD checkpoint text";
    int64_t sequence = objective ? objective->acknowledged : 0;
    int64_t previous_tick = 0;
    for (unsigned i = 0; !error && i < event_count; ++i) {
        const BoatPluginEvent *event = &events[i];
        if (event->tick < previous_tick || event->tick > tick || event->sequence <= sequence
            || !memchr(event->kind, 0, sizeof(event->kind))
            || !memchr(event->id, 0, sizeof(event->id)))
            error = "events must be ordered, bounded and newer than acknowledgment";
        previous_tick = event->tick;
        sequence = event->sequence;
    }
    if (error) {
        diagnostic->status = BOAT_PLUGIN_SCHEMA;
        snprintf(diagnostic->message, sizeof(diagnostic->message), "%s", error);
        if (objective && !init && !reset && action != BOAT_PLUGIN_OBJECTIVE_MIGRATE)
            objective->quarantined = true;
        return diagnostic->status;
    }
    Transition t = { .next = *objective,
        .events = events,
        .event_count = event_count,
        .places = places,
        .place_count = place_count,
        .texts = texts,
        .transition = action,
        .previous_version = previous_version };
    t.next.tick = tick;
    if (init || reset) {
        t.next.state = (BoatPluginState) { 0 };
        t.next.timer_count = 0;
        memset(t.next.timers, 0, sizeof(t.next.timers));
        t.next.hud_count = 0;
        memset(t.next.hud, 0, sizeof(t.next.hud));
        t.next.quay = (BoatPluginQuay) { 0 };
        t.next.standing_count = 0;
        memset(t.next.boat, 0, sizeof(t.next.boat));
        t.next.thing_count = 0;
        memset(t.next.things, 0, sizeof(t.next.things));
        t.next.boat_count = 0;
        memset(t.next.boats, 0, sizeof(t.next.boats));
        t.next.hour = (BoatHourWish) { 0 };
        t.next.sleep = (BoatPluginSleep) { 0 };
        memset(t.next.standings, 0, sizeof(t.next.standings));
    }
    BoatPluginStatus status = boat_plugin_lua_transition(source, size, limits,
        action == BOAT_PLUGIN_OBJECTIVE_MIGRATE ? BOAT_PLUGIN_MIGRATION_INSTRUCTIONS
                                                : BOAT_PLUGIN_CALLBACK_INSTRUCTIONS,
        transition, &t, diagnostic);
    if (t.schema) {
        status = diagnostic->status = BOAT_PLUGIN_SCHEMA;
        if (t.field[0])
            snprintf(diagnostic->field, sizeof(diagnostic->field), "%s", t.field);
    }
    if (status == BOAT_PLUGIN_OK)
        *objective = t.next;
    else if (action != BOAT_PLUGIN_OBJECTIVE_MIGRATE)
        objective->quarantined = true;
    return status;
}

BoatPluginStatus boat_plugin_objective_step(BoatPluginObjective *objective, const char *source,
    size_t size, BoatPluginTransition action, int64_t tick, const BoatPluginEvent *events,
    unsigned event_count, const BoatPluginLimits *limits, BoatPluginDiagnostic *diagnostic)
{
    return step(objective, source, size, action, tick, events, event_count, limits, NULL, 0, NULL,
        diagnostic, objective && objective->state_version ? objective->state_version : 1);
}

BoatPluginStatus boat_plugin_objective_step_places(BoatPluginObjective *objective,
    const char *source, size_t size, BoatPluginTransition action, int64_t tick,
    const BoatPluginEvent *events, unsigned event_count, const BoatPluginPlace *places,
    unsigned place_count, const BoatPluginTexts *texts, BoatPluginDiagnostic *diagnostic)
{
    return step(objective, source, size, action, tick, events, event_count, NULL, places,
        places ? place_count : 0, texts, diagnostic,
        objective && objective->state_version ? objective->state_version : 1);
}

BoatPluginStatus boat_plugin_objective_migrate(BoatPluginObjective *objective, const char *source,
    size_t size, unsigned version, unsigned generation, bool timers, int64_t tick,
    BoatPluginDiagnostic *diagnostic)
{
    return boat_plugin_objective_migrate_texts(
        objective, source, size, version, generation, timers, tick, NULL, diagnostic);
}

BoatPluginStatus boat_plugin_objective_migrate_texts(BoatPluginObjective *objective,
    const char *source, size_t size, unsigned version, unsigned generation, bool timers,
    int64_t tick, const BoatPluginTexts *texts, BoatPluginDiagnostic *diagnostic)
{
    if (!objective || !version || version > 65535 || generation <= objective->generation) {
        if (diagnostic) {
            *diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_SCHEMA };
            snprintf(diagnostic->message, sizeof(diagnostic->message),
                "invalid migration schema or generation");
        }
        return BOAT_PLUGIN_SCHEMA;
    }
    BoatPluginObjective next = *objective;
    unsigned previous = next.state_version ? next.state_version : 1;
    next.state_version = version;
    next.generation = generation;
    next.timers_enabled = timers;
    if (!timers) {
        next.timer_count = 0;
        memset(next.timers, 0, sizeof(next.timers));
    }
    BoatPluginStatus status = step(&next, source, size, BOAT_PLUGIN_OBJECTIVE_MIGRATE, tick, NULL,
        0, NULL, NULL, 0, texts, diagnostic, previous);
    if (status == BOAT_PLUGIN_OK)
        *objective = next;
    return status;
}

bool boat_plugin_hud_compose(const BoatPluginHudOwner *owners, unsigned owner_count,
    BoatPluginHudRow *rows, unsigned capacity, unsigned *count)
{
    unsigned total = 0;
    if (!count || owner_count > BOAT_PLUGIN_HUD || (owner_count && !owners))
        return false;
    for (unsigned i = 0; i < owner_count; ++i) {
        const BoatPluginHudOwner *o = &owners[i];
        if (!o->owner || !o->owner[0] || strlen(o->owner) >= sizeof(rows[0].owner) || !o->objective
            || o->objective->hud_count > BOAT_PLUGIN_HUD
            || o->objective->hud_count > capacity - total)
            return false;
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(o->owner, owners[j].owner))
                return false;
        total += o->objective->hud_count;
    }
    if (total && !rows)
        return false;
    total = 0;
    for (unsigned i = 0; i < owner_count; ++i)
        for (unsigned j = 0; j < owners[i].objective->hud_count; ++j) {
            BoatPluginHudRow *row = &rows[total++];
            memset(row, 0, sizeof(*row));
            snprintf(row->owner, sizeof(row->owner), "%s", owners[i].owner);
            row->row = owners[i].objective->hud[j];
        }
    *count = total;
    return true;
}
