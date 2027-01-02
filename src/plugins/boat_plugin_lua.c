#include "plugins/boat_plugin_lua.h"

#include "core/boat_clock.h"
#include "plugins/boat_plugin_image.h"

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// One evaluation's Lua state: its allocator account, instruction count and decoded output.
typedef struct {
    size_t live, peak, limit;
    uint64_t instructions, budget;
    bool exhausted; // The budget ran out; the resulting error is BOAT_PLUGIN_BUDGET.
    bool invalid; // The decoder rejected a value and filled the diagnostic.
    unsigned fields;
    BoatPluginVoyageData *data;
    BoatPluginRaceData *race;
    BoatPluginFreeData *free;
    unsigned box_room; // Of FREE's cast.
    BoatPluginCourseData *course;
    BoatPluginMatchData *match;
    BoatPluginDiagnostic *diagnostic;
    // Package modules (an image source with declared modules): views into the caller's bytes.
    // File 0 is the entry. require is installed only when MODULES is set.
    BoatPluginImageFile files[BOAT_PLUGIN_MODULES_MAX + 1];
    unsigned file_count;
    bool modules;
    int loading[BOAT_PLUGIN_MODULES_MAX]; // File indexes of the modules being run, outermost first.
    unsigned depth;
    BoatPluginStatus load_status; // A module that failed to load: SYNTAX or MEMORY, else OK.
} Vm;

static unsigned lua_states;
static char module_cache; // Registry key of the per-VM module cache.

static int require_module(lua_State *L);

static void text_chunk(char *out, size_t capacity, const char *path)
{
    snprintf(out, capacity, "=%s", path);
}

unsigned boat_plugin_lua_states(void) { return lua_states; }

static void *allocate(void *context, void *block, size_t old_size, size_t size)
{
    Vm *vm = context;
    size_t old = block ? old_size : 0; // Without a block, OLD_SIZE is a type tag.
    if (size == 0) {
        free(block);
        vm->live -= old;
        return NULL;
    }
    if (size > old && size - old > vm->limit - vm->live)
        return NULL; // Lua raises a memory error, or shrinks without failing.
    void *resized = realloc(block, size);
    if (!resized)
        return NULL;
    vm->live = vm->live - old + size;
    if (vm->live > vm->peak)
        vm->peak = vm->live;
    return resized;
}

static void count(lua_State *L, lua_Debug *debug)
{
    void *context;
    lua_getallocf(L, &context);
    Vm *vm = context;
    vm->instructions += BOAT_PLUGIN_HOOK_STEP;
    if (vm->instructions > vm->budget) {
        vm->exhausted = true;
        lua_sethook(L, count, LUA_MASKCOUNT, 1); // Any further instruction fails as well.
        // The running function's own position, not its caller's (luaL_error would prefix that).
        lua_getinfo(L, "Sl", debug);
        lua_pushfstring(
            L, "%s:%d: instruction budget exhausted", debug->short_src, debug->currentline);
        lua_error(L);
    }
}

// The globals and library members a data-only definition may use. Everything else is removed,
// including load, require, pcall, metatables, string patterns, string.dump and math.random.
// io, os, debug, package, coroutine and utf8 are never compiled in.
static const char *const GLOBALS[]
    = { "assert", "error", "ipairs", "next", "pairs", "rawequal", "rawget", "rawlen", "select",
          "tonumber", "tostring", "type", "_G", "_VERSION", "string", "table", "math", NULL };
static const char *const STRING[]
    = { "byte", "char", "format", "len", "lower", "rep", "reverse", "sub", "upper", NULL };
static const char *const TABLE[] = { "concat", "insert", "pack", "remove", "sort", "unpack", NULL };
static const char *const MATH[] = { "abs", "acos", "asin", "atan", "ceil", "cos", "deg", "exp",
    "floor", "fmod", "huge", "log", "max", "maxinteger", "min", "mininteger", "modf", "pi", "rad",
    "sin", "sqrt", "tan", "tointeger", "type", "ult", NULL };

static bool listed(const char *const *names, const char *name)
{
    for (; *names; ++names)
        if (!strcmp(*names, name))
            return true;
    return false;
}

// Clear every field of the table at INDEX whose key is not in NAMES.
static void prune(lua_State *L, int index, const char *const *names)
{
    index = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, index)) {
        lua_pop(L, 1);
        if (lua_type(L, -1) != LUA_TSTRING || !listed(names, lua_tostring(L, -1))) {
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, index); // Clearing an existing field keeps the traversal valid.
        }
    }
}

// package-local require (Marina M5). The image's modules are the only thing it can load; names
// are checked against the manifest grammar and looked up among the declared modules, so no file
// is ever opened. Each module runs once per VM, in the same globals as the entry, and its result
// is cached in a registry table that Lua code cannot name. A module that returns nothing (or nil)
// is cached as true, like Lua's own require. Nesting is bounded by the declared count.

static const char *shown(const char *name, size_t size, char *out, size_t capacity)
{
    size_t n = 0;
    for (size_t i = 0; i < size && n + 1 < capacity && n < 32; ++i)
        out[n++] = (unsigned char)name[i] >= 32 && (unsigned char)name[i] < 127 ? name[i] : '?';
    out[n] = 0;
    return out;
}

static int require_failure(lua_State *L, const char *format, ...)
{
    char message[200];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);
    luaL_where(L, 1); // The Lua function that called require: "CHUNK:LINE: ".
    lua_pushstring(L, message);
    lua_concat(L, 2);
    return lua_error(L);
}

static int require_module(lua_State *L)
{
    void *context;
    lua_getallocf(L, &context);
    Vm *vm = context;
    size_t size = 0;
    const char *name = lua_type(L, 1) == LUA_TSTRING ? lua_tolstring(L, 1, &size) : NULL;
    char text[40];
    if (!name)
        return require_failure(L, "module name (a %s value) is invalid", luaL_typename(L, 1));
    if (strlen(name) != size || !boat_plugin_module_name_valid(name))
        return require_failure(L, "module name \"%s\" is invalid", shown(name, size, text, 40));
    const BoatPluginImageFile *file
        = boat_plugin_image_find(vm->files + 1, vm->file_count - 1, name);
    if (!file)
        return require_failure(L, "module '%s' is not declared in the manifest", name);
    int index = (int)(file - vm->files);
    lua_rawgetp(L, LUA_REGISTRYINDEX, &module_cache);
    int cache = lua_gettop(L);
    if (lua_getfield(L, cache, name) != LUA_TNIL)
        return 1;
    lua_pop(L, 1);
    for (unsigned i = 0; i < vm->depth; ++i) {
        if (vm->loading[i] != index)
            continue;
        char chain[160];
        size_t n = 0;
        for (unsigned j = i; j <= vm->depth; ++j) {
            const BoatPluginImageFile *step = &vm->files[j < vm->depth ? vm->loading[j] : index];
            n += (size_t)snprintf(chain + n, sizeof(chain) - n, "%s%.*s", j > i ? " -> " : "",
                (int)step->name_size, step->name);
            if (n >= sizeof(chain)) {
                n = sizeof(chain) - 1;
                break;
            }
        }
        return require_failure(L, "module cycle: %s", chain);
    }
    if (vm->depth >= BOAT_PLUGIN_MODULES_MAX)
        return require_failure(L, "modules are nested too deeply");
    char path[BOAT_PLUGIN_MODULE_NAME_MAX + 16], chunk[BOAT_PLUGIN_MODULE_NAME_MAX + 20];
    boat_plugin_module_path(name, path, sizeof(path));
    text_chunk(chunk, sizeof(chunk), path);
    int status = luaL_loadbufferx(L, file->data, file->size, chunk, "t");
    if (status != LUA_OK) {
        vm->load_status = status == LUA_ERRMEM ? BOAT_PLUGIN_MEMORY : BOAT_PLUGIN_SYNTAX;
        return lua_error(L); // The message already names the module path and line.
    }
    vm->loading[vm->depth++] = index;
    lua_call(L, 0, 1);
    --vm->depth;
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }
    lua_pushvalue(L, -1);
    lua_setfield(L, cache, name);
    return 1;
}

static int setup(lua_State *L)
{
    luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
    prune(L, -1, MATH);
    prune(L, -2, TABLE);
    prune(L, -3, STRING); // Also the strings' metatable __index.
    prune(L, -4, GLOBALS);
    void *context;
    lua_getallocf(L, &context);
    if (((Vm *)context)->modules) {
        lua_newtable(L); // The module cache, reachable only through the registry.
        lua_rawsetp(L, LUA_REGISTRYINDEX, &module_cache);
        lua_pushcfunction(L, require_module);
        lua_setglobal(L, "require");
    }
    return 0;
}

static int handler(lua_State *L)
{
    if (!lua_isstring(L, 1))
        lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
    return 1;
}

static void text(char *out, size_t capacity, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(out, capacity, format, arguments);
    va_end(arguments);
}

// Bounded "PATH.KEY" or "PATH[INDEX]" without relying on truncating formats.
static void join(char *out, size_t capacity, const char *path, const char *key)
{
    size_t n = 0;
    for (const char *p = path; *p && n + 1 < capacity; ++p)
        out[n++] = *p;
    if (*path && n + 1 < capacity)
        out[n++] = '.';
    for (const char *p = key; *p && n + 1 < capacity; ++p)
        out[n++] = *p;
    out[n] = 0;
}

static void element(char *out, size_t capacity, const char *path, unsigned index)
{
    char suffix[16];
    text(suffix, sizeof(suffix), "[%u]", index);
    size_t n = strlen(path), s = strlen(suffix);
    if (n + s >= capacity)
        n = capacity - s - 1;
    memcpy(out, path, n);
    memcpy(out + n, suffix, s + 1);
}

static bool reject(Vm *vm, const char *path, const char *format, ...)
{
    BoatPluginDiagnostic *d = vm->diagnostic;
    vm->invalid = true;
    d->status = BOAT_PLUGIN_SCHEMA;
    d->line = 0;
    text(d->field, sizeof(d->field), "%s", path);
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(d->message, sizeof(d->message), format, arguments);
    va_end(arguments);
    return false;
}

static bool only(lua_State *L, Vm *vm, int table, const char *path, const char *const *keys)
{
    lua_pushnil(L);
    while (lua_next(L, table)) {
        lua_pop(L, 1);
        if (lua_type(L, -1) != LUA_TSTRING)
            return reject(vm, path, "has a %s key; fields are named", luaL_typename(L, -1));
        if (strlen(lua_tostring(L, -1)) != lua_rawlen(L, -1))
            return reject(vm, path, "has a field name containing a NUL character");
        if (!listed(keys, lua_tostring(L, -1))) {
            char field[64];
            join(field, sizeof(field), path, lua_tostring(L, -1));
            return reject(vm, field, "is not a known field");
        }
    }
    return true;
}

// Push the raw value of TABLE's KEY and return its type; PATH receives the field's path.
static int field(lua_State *L, int table, const char *key, const char *path, char *out)
{
    join(out, 64, path, key);
    lua_pushstring(L, key);
    return lua_rawget(L, table);
}

static bool number(lua_State *L, Vm *vm, int table, const char *path, const char *key, double *out)
{
    char at[64];
    int type = field(L, table, key, path, at);
    if (type != LUA_TNUMBER)
        return reject(vm, at, type == LUA_TNIL ? "is missing" : "must be a number, not a %s",
            lua_typename(L, type));
    *out = lua_tonumber(L, -1);
    lua_pop(L, 1);
    ++vm->fields;
    return true;
}

static bool string(
    lua_State *L, Vm *vm, int table, const char *path, const char *key, char *out, size_t capacity)
{
    char at[64];
    int type = field(L, table, key, path, at);
    if (type != LUA_TSTRING)
        return reject(vm, at, type == LUA_TNIL ? "is missing" : "must be a string, not a %s",
            lua_typename(L, type));
    size_t size;
    const char *value = lua_tolstring(L, -1, &size);
    if (size == 0)
        return reject(vm, at, "must not be empty");
    if (size >= capacity)
        return reject(vm, at, "is longer than %u characters", (unsigned)capacity - 1);
    if (memchr(value, 0, size))
        return reject(vm, at, "contains a NUL character");
    memcpy(out, value, size + 1);
    lua_pop(L, 1);
    ++vm->fields;
    return true;
}

// Push TABLE's KEY, which must itself be a table holding only KEYS; returns its index or 0.
static int record(lua_State *L, Vm *vm, int table, const char *path, const char *key,
    const char *const *keys, char *at)
{
    int type = field(L, table, key, path, at);
    if (type != LUA_TTABLE) {
        reject(vm, at, type == LUA_TNIL ? "is missing" : "must be a table, not a %s",
            lua_typename(L, type));
        return 0;
    }
    int index = lua_absindex(L, -1);
    return only(L, vm, index, at, keys) ? index : 0;
}

static const char *const ROOT[]
    = { "voyage", "tour", "scene", "init", "update", "migrate", "music", NULL };
static const char *const SCENE[] = { "version", "marina", "traffic", "gulls", "work", NULL };
static const char *const WORK[] = { "sites", "boat", "boats", "notices", NULL };
static const char *const WORK_BOAT[] = { "id", "model", "length", "beam", "engines", "hull", "deck",
    "trim", "name", "cargo_deck", "berth", "handling", NULL };
static const char *const WORK_CARGO_DECK[] = { "x", "y", "z", NULL };
static const char *const WORK_BERTH[] = { "left", "right", "front", "back", NULL };
static const char *const WORK_HANDLING[]
    = { "thrust", "yaw_inertia", "support_fore", "support_across", "pitch_inertia", "roll_inertia",
          "engine_arm", "drag_linear", "drag_quadratic", "planing", "lateral_grip",
          "max_engine_angle", "wake_scale", "response", "precision_speed", NULL };
static const char *const WORK_PLANING[] = { "enter", "exit", NULL };
static const char *const NOTICES[] = { "delivered", "built", "supplied", "returned", NULL };
static const char *const WORK_SITE[]
    = { "id", "preset", "cargo", "x", "z", "heading", "hidden", NULL };
static const char *const MARINA[]
    = { "entrance", "berths", "modules", "vessels", "services", NULL };
static const char *const MARINA_VESSEL[] = { "id", "recipe", "appearance", NULL };
static const char *const MARINA_SERVICE[] = { "id", "vessel", "berth", "route", "kind",
    "dock_piece", "start_tick", "repeat_ticks", "runs", "stops", NULL };
static const char *const MARINA_STOP[] = { "berth", "dock_piece", NULL };
static const char *const TRAFFIC[] = { "vessels", NULL };
static const char *const GULLS[] = { "flocks", NULL };
static const char *const FLOCK[] = { "id", "recipe", "x", "z", "count", "seed", "phase", "radius",
    "height", "rate", "cues", NULL };
static const char *const CUE[] = { "kind", "start", "stop", "fade", "amplitude", NULL };
static const char *const VESSEL[] = { "id", "retain", "recipe", "route", "speed", "phase", "period",
    "stops", "pieces", "loop", NULL };
static const char *const STOP[] = { "id", "dwell", NULL };
static const char *const ENTRANCE[] = { "x", "z", "width", NULL };
static const char *const BERTH[]
    = { "id", "recipe", "x", "z", "heading", "mooring", "appearance", "empty", NULL };
static const char *const APPEARANCE[]
    = { "length", "beam", "mast_height", "hull", "deck", "trim", "name", NULL };
static const char *const MODULE[]
    = { "id", "kind", "x", "z", "heading", "length", "width", "deck_height", "attaches", NULL };
static const char *const GANGWAY[]
    = { "id", "kind", "anchor", "attaches", "length", "width", "deck_height", NULL };
static const char *const ANCHOR[] = { "x", "z", NULL };
static const char *const VOYAGE[]
    = { "shelters", "arrival", "exposure", "exposed_fraction", "weather_range", NULL };
static const char *const SHELTER[] = { "id", "name", "x", "z", "heading", "radius", NULL };
static const char *const TOUR[] = { "stops", "arrival", NULL };
static const char *const TOUR_STOP[]
    = { "id", "name", "caption", "x", "z", "heading", "radius", NULL };
static const char *const ARRIVAL[] = { "x", "z", "radius", "max_speed", NULL };
static const char *const EXPOSURE[] = { "x", "z", "radius", "height", "build", NULL };

// The shelters (a tour's stops) are a sequence: integer keys exactly 1..n.
static bool shelters(lua_State *L, Vm *vm, int voyage)
{
    bool tour = vm->data->tour;
    unsigned capacity = tour ? BOAT_VOYAGE_SHELTERS : BOAT_VOYAGE_DESTINATION_SHELTERS;
    char at[64];
    int type = field(L, voyage, tour ? "stops" : "shelters", tour ? "tour" : "voyage", at);
    if (type != LUA_TTABLE)
        return reject(vm, at, type == LUA_TNIL ? "is missing" : "must be a table, not a %s",
            lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length < (tour ? 3u : 2u) || length > capacity)
        return reject(vm, at, "must list %u to %u %s, not %llu", tour ? 3u : 2u, capacity,
            tour ? "stops" : "shelters", (unsigned long long)length);
    vm->data->shelter_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatPluginShelterData *s = &vm->data->shelters[i];
        char path[64];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int shelter = lua_absindex(L, -1);
        if (!only(L, vm, shelter, path, tour ? TOUR_STOP : SHELTER)
            || !string(L, vm, shelter, path, "id", s->id, sizeof(s->id))
            || !string(L, vm, shelter, path, "name", s->name, sizeof(s->name))
            || (tour && !string(L, vm, shelter, path, "caption", s->caption, sizeof(s->caption)))
            || !number(L, vm, shelter, path, "x", &s->x)
            || !number(L, vm, shelter, path, "z", &s->z)
            || !number(L, vm, shelter, path, "heading", &s->heading)
            || !number(L, vm, shelter, path, "radius", &s->radius))
            return false;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

static bool scene_appearance(lua_State *L, Vm *vm, int entry, const char *path, BoatSceneBerth *b)
{
    char at[64], key[64];
    int type = field(L, entry, "appearance", path, at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table");
    int appearance = lua_absindex(L, -1);
    if (!only(L, vm, appearance, at, APPEARANCE))
        return false;
    float *dimensions[]
        = { &b->appearance.length, &b->appearance.beam, &b->appearance.mast_height };
    for (unsigned i = 0; i < 3; ++i) {
        type = field(L, appearance, APPEARANCE[i], at, key);
        if (type != LUA_TNIL) {
            if (type != LUA_TNUMBER || !isfinite(lua_tonumber(L, -1))
                || !((float)lua_tonumber(L, -1) > 0))
                return reject(vm, key, "must be a positive finite number of metres");
            if (i == 2 && b->recipe != BOAT_SCENE_BERTH_SAILBOAT
                && b->recipe != BOAT_SCENE_BERTH_SAILBOAT_7M)
                return reject(vm, key, "this recipe has no mast");
            *dimensions[i] = (float)lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
    }
    BoatColor *colors[] = { &b->appearance.hull, &b->appearance.deck, &b->appearance.trim };
    for (unsigned i = 0; i < 3; ++i) {
        type = field(L, appearance, APPEARANCE[i + 3], at, key);
        if (type != LUA_TNIL) {
            if (type != LUA_TTABLE || lua_rawlen(L, -1) != 3)
                return reject(vm, key, "must be a dense RGB triple of integers 0..255");
            int color = lua_absindex(L, -1);
            unsigned entries = 0;
            lua_pushnil(L);
            while (lua_next(L, color)) {
                if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || lua_tointeger(L, -2) > 3
                    || !lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0
                    || lua_tointeger(L, -1) > 255)
                    return reject(vm, key, "must be a dense RGB triple of integers 0..255");
                ++entries;
                lua_pop(L, 1);
            }
            if (entries != 3)
                return reject(vm, key, "must have exactly three RGB channels");
            unsigned char rgb[3];
            for (unsigned c = 0; c < 3; ++c) {
                lua_rawgeti(L, color, c + 1);
                rgb[c] = (unsigned char)lua_tointeger(L, -1);
                lua_pop(L, 1);
            }
            *colors[i] = (BoatColor) { rgb[0], rgb[1], rgb[2], 255 };
        }
        lua_pop(L, 1);
    }
    type = field(L, appearance, "name", at, key);
    lua_pop(L, 1);
    if (type != LUA_TNIL
        && !string(L, vm, appearance, at, "name", b->appearance.name, sizeof(b->appearance.name)))
        return false;
    // Validate before canonicalizing, so explicit unsupported mast fields cannot disappear.
    boat_scene_berth_canonicalize(b);
    lua_pop(L, 1);
    return true;
}

// L2.2 marina berths. The list is dense 0..32; every field is copied, and names are resolved
// against the native registry before the Lua state closes.
static bool scene_berths(lua_State *L, Vm *vm, int marina, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, marina, "berths", "scene.marina", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length > BOAT_SCENE_BERTHS)
        return reject(vm, at, "must list 0 to %d berths, not %llu", BOAT_SCENE_BERTHS,
            (unsigned long long)length);
    s->berths_present = true;
    s->berth_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatSceneBerth *b = &s->berths[i];
        char path[64], recipe[24], mooring[24];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        double x, z, heading;
        if (!only(L, vm, entry, path, BERTH)
            || !string(L, vm, entry, path, "id", b->id, sizeof(b->id))
            || !string(L, vm, entry, path, "recipe", recipe, sizeof(recipe))
            || !string(L, vm, entry, path, "mooring", mooring, sizeof(mooring))
            || !number(L, vm, entry, path, "x", &x) || !number(L, vm, entry, path, "z", &z)
            || !number(L, vm, entry, path, "heading", &heading))
            return false;
        b->x = (float)x;
        b->z = (float)z;
        b->heading = (float)heading;
        BoatSceneBerthRecipe r;
        BoatSceneMooring m;
        if (!boat_scene_berth_recipe_from_name(recipe, &r)) {
            char field[64];
            join(field, sizeof(field), path, "recipe");
            return reject(vm, field, "is not a registered berth recipe");
        }
        if (!boat_scene_mooring_from_name(mooring, &m)) {
            char field[64];
            join(field, sizeof(field), path, "mooring");
            return reject(vm, field, "must be pontoon or none");
        }
        b->recipe = (unsigned char)r;
        b->mooring = (unsigned char)m;
        if (!scene_appearance(L, vm, entry, path, b))
            return false;
        char empty_at[64];
        int empty = field(L, entry, "empty", path, empty_at);
        if (empty != LUA_TNIL && empty != LUA_TBOOLEAN)
            return reject(vm, empty_at, "must be a boolean, not a %s", lua_typename(L, empty));
        b->empty = lua_toboolean(L, -1);
        lua_pop(L, 2);
    }
    lua_pop(L, 1);
    return true;
}

// M4: marina.vessels and marina.services, dense lists of at most BOAT_SCENE_VESSELS/SERVICES.
// Returns the list's stack index (to pop) or 0 when the key is absent; sets FAILED on error.
static int dense_list(lua_State *L, Vm *vm, int marina, const char *key, unsigned capacity,
    const char *noun, char *list_path, lua_Unsigned *length, bool *failed)
{
    int type = field(L, marina, key, "scene.marina", list_path);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return 0;
    }
    *failed = true;
    if (type != LUA_TTABLE) {
        reject(vm, list_path, "must be a table, not a %s", lua_typename(L, type));
        return 0;
    }
    int list = lua_absindex(L, -1);
    *length = lua_rawlen(L, list);
    lua_Unsigned entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > *length) {
            reject(vm, list_path, "must be a list numbered from 1 without gaps");
            return 0;
        }
        ++entries;
    }
    if (entries != *length) {
        reject(vm, list_path, "must be a list numbered from 1 without gaps");
        return 0;
    }
    if (*length > capacity) {
        reject(vm, list_path, "must list 0 to %u %s, not %llu", capacity, noun,
            (unsigned long long)*length);
        return 0;
    }
    *failed = false;
    return list;
}

static bool scene_vessels(lua_State *L, Vm *vm, int marina, BoatSceneDefinition *s)
{
    char at[64];
    lua_Unsigned length = 0;
    bool failed = false;
    int list
        = dense_list(L, vm, marina, "vessels", BOAT_SCENE_VESSELS, "vessels", at, &length, &failed);
    if (!list)
        return !failed;
    s->services_present = true;
    s->vessel_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatSceneVessel *v = &s->vessels[i];
        char path[64], recipe[24];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        if (!only(L, vm, entry, path, MARINA_VESSEL)
            || !string(L, vm, entry, path, "id", v->id, sizeof(v->id))
            || !string(L, vm, entry, path, "recipe", recipe, sizeof(recipe)))
            return false;
        BoatSceneBerthRecipe r;
        if (!boat_scene_berth_recipe_from_name(recipe, &r)) {
            char field_at[64];
            join(field_at, sizeof(field_at), path, "recipe");
            return reject(vm, field_at, "is not a registered berth recipe");
        }
        v->recipe = (unsigned char)r;
        BoatSceneBerth hull = { .recipe = v->recipe };
        if (!scene_appearance(L, vm, entry, path, &hull))
            return false;
        v->appearance = hull.appearance;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

static bool whole_number(lua_State *L, Vm *vm, int entry, const char *path, const char *key,
    double limit, double lowest, double *out)
{
    if (!number(L, vm, entry, path, key, out))
        return false;
    if (*out != floor(*out) || !(*out >= lowest) || !(*out <= limit)) {
        char at[64];
        join(at, sizeof(at), path, key);
        return reject(vm, at, "must be a whole number from %.0f to %.0f", lowest, limit);
    }
    return true;
}

// G4a: a visitor's later calls, `stops = { { berth = "...", dock_piece = n }, ... }`, in path order
// after the first call (`berth`, `dock_piece`). At most BOAT_SERVICE_MAX_STOPS - 1 entries.
static bool service_stops(
    lua_State *L, Vm *vm, int entry, const char *path, BoatServiceKind kind, BoatSceneService *v)
{
    char at[64];
    int type = field(L, entry, "stops", path, at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    if (kind != BOAT_SERVICE_VISITOR)
        return reject(vm, at, "applies only to a visitor");
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length > BOAT_SERVICE_MAX_STOPS - 1)
        return reject(vm, at, "must list 0 to %d later calls, not %llu", BOAT_SERVICE_MAX_STOPS - 1,
            (unsigned long long)length);
    v->later_count = (unsigned)length;
    for (unsigned k = 0; k < length; ++k) {
        char item[64];
        element(item, sizeof(item), at, k + 1);
        lua_rawgeti(L, list, k + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, item, "must be a table, not a %s", luaL_typename(L, -1));
        int stop = lua_absindex(L, -1);
        double dock;
        if (!only(L, vm, stop, item, MARINA_STOP)
            || !string(L, vm, stop, item, "berth", v->later[k].berth, sizeof(v->later[k].berth))
            || !whole_number(
                L, vm, stop, item, "dock_piece", BOAT_ROUTE_PATH_WIRE_PIECES, 1, &dock))
            return false;
        v->later[k].dock_piece = (unsigned)dock - 1;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

static bool scene_services(lua_State *L, Vm *vm, int marina, BoatSceneDefinition *s)
{
    char at[64];
    lua_Unsigned length = 0;
    bool failed = false;
    int list = dense_list(
        L, vm, marina, "services", BOAT_SCENE_SERVICES, "services", at, &length, &failed);
    if (!list)
        return !failed;
    s->services_present = true;
    s->service_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatSceneService *v = &s->services[i];
        char path[64], kind[24];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        double dock = 1, start = 0;
        if (!only(L, vm, entry, path, MARINA_SERVICE)
            || !string(L, vm, entry, path, "id", v->id, sizeof(v->id))
            || !string(L, vm, entry, path, "vessel", v->vessel, sizeof(v->vessel))
            || !string(L, vm, entry, path, "berth", v->berth, sizeof(v->berth))
            || !string(L, vm, entry, path, "route", v->route, sizeof(v->route))
            || !string(L, vm, entry, path, "kind", kind, sizeof(kind))
            || !whole_number(L, vm, entry, path, "start_tick", 4294967295.0, 0, &start))
            return false;
        BoatServiceKind k;
        char field_at[64];
        if (!strcmp(kind, "resident"))
            k = BOAT_SERVICE_RESIDENT;
        else if (!strcmp(kind, "visitor"))
            k = BOAT_SERVICE_VISITOR;
        else {
            join(field_at, sizeof(field_at), path, "kind");
            return reject(vm, field_at, "must be resident or visitor");
        }
        // The path piece holding the stay, numbered from 1 like the Lua pieces list.
        char dock_at[64];
        int dock_type = field(L, entry, "dock_piece", path, dock_at);
        lua_pop(L, 1);
        if (k == BOAT_SERVICE_VISITOR || dock_type != LUA_TNIL) {
            if (k == BOAT_SERVICE_RESIDENT)
                return reject(vm, dock_at, "applies only to a visitor");
            if (!whole_number(
                    L, vm, entry, path, "dock_piece", BOAT_ROUTE_PATH_WIRE_PIECES, 1, &dock))
                return false;
        }
        v->kind = (unsigned char)k;
        v->dock_piece = (unsigned)dock - 1;
        v->start_tick = (uint32_t)start;
        // Optional repeat: RUNS (2 to 256) runs of the path, REPEAT_TICKS apart.
        char repeat_at[64];
        double repeat = 0, runs = 0;
        int repeat_type = field(L, entry, "repeat_ticks", path, repeat_at);
        lua_pop(L, 1);
        int runs_type = field(L, entry, "runs", path, repeat_at);
        lua_pop(L, 1);
        if (repeat_type != LUA_TNIL || runs_type != LUA_TNIL) {
            if (!whole_number(L, vm, entry, path, "repeat_ticks", 4294967295.0, 1, &repeat)
                || !whole_number(L, vm, entry, path, "runs", BOAT_SERVICE_MAX_RUNS, 2, &runs))
                return false;
            v->repeat_ticks = (uint32_t)repeat;
            v->runs = (unsigned)runs;
        }
        if (!service_stops(L, vm, entry, path, k, v))
            return false;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

static bool scene_entrance(lua_State *L, Vm *vm, int marina, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, marina, "entrance", "scene.marina", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int entrance = lua_absindex(L, -1);
    double x, z, width;
    if (!only(L, vm, entrance, at, ENTRANCE) || !number(L, vm, entrance, at, "x", &x)
        || !number(L, vm, entrance, at, "z", &z) || !number(L, vm, entrance, at, "width", &width))
        return false;
    s->entrance_x = (float)x;
    s->entrance_z = (float)z;
    s->entrance_width = (float)width;
    s->entrance_present = true;
    lua_pop(L, 1);
    return true;
}

static bool scene_modules(lua_State *L, Vm *vm, int marina, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, marina, "modules", "scene.marina", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length > BOAT_SCENE_MODULES)
        return reject(vm, at, "must list 0 to %d modules, not %llu", BOAT_SCENE_MODULES,
            (unsigned long long)length);
    s->modules_present = true;
    s->module_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatSceneModule *m = &s->modules[i];
        char path[64], kind[24];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        char kind_path[64];
        if (field(L, entry, "kind", path, kind_path) != LUA_TSTRING) {
            reject(vm, kind_path, "must be a string");
            return false;
        }
        size_t kind_size;
        const char *kind_text = lua_tolstring(L, -1, &kind_size);
        if (kind_size >= sizeof(kind)) {
            reject(vm, kind_path, "is longer than %u characters", (unsigned)sizeof(kind) - 1);
            return false;
        }
        memcpy(kind, kind_text, kind_size + 1);
        lua_pop(L, 1);
        BoatSceneModuleKind k;
        if (!boat_scene_module_kind_from_name(kind, &k)) {
            reject(vm, kind_path, "is not a registered module kind");
            return false;
        }
        m->kind = (unsigned char)k;
        double length_m, width_m, deck_m;
        if (!number(L, vm, entry, path, "length", &length_m)
            || !number(L, vm, entry, path, "width", &width_m)
            || !number(L, vm, entry, path, "deck_height", &deck_m))
            return false;
        m->length = (float)length_m;
        m->width = (float)width_m;
        m->deck_height = (float)deck_m;
        if (k == BOAT_SCENE_MODULE_GANGWAY) {
            if (!only(L, vm, entry, path, GANGWAY)
                || !string(L, vm, entry, path, "id", m->id, sizeof(m->id))
                || !string(L, vm, entry, path, "attaches", m->attaches, sizeof(m->attaches)))
                return false;
            char anchor_path[64];
            int anchor_type = field(L, entry, "anchor", path, anchor_path);
            if (anchor_type != LUA_TTABLE)
                return reject(
                    vm, anchor_path, "must be a table, not a %s", lua_typename(L, anchor_type));
            int anchor = lua_absindex(L, -1);
            double x, z;
            if (!only(L, vm, anchor, anchor_path, ANCHOR)
                || !number(L, vm, anchor, anchor_path, "x", &x)
                || !number(L, vm, anchor, anchor_path, "z", &z))
                return false;
            m->anchor_x = (float)x;
            m->anchor_z = (float)z;
            m->x = (float)x;
            m->z = (float)z;
            m->heading = 0;
            lua_pop(L, 1);
        } else {
            double x, z, heading;
            if (!only(L, vm, entry, path, MODULE)
                || !string(L, vm, entry, path, "id", m->id, sizeof(m->id))
                || !number(L, vm, entry, path, "x", &x) || !number(L, vm, entry, path, "z", &z)
                || !number(L, vm, entry, path, "heading", &heading))
                return false;
            m->x = (float)x;
            m->z = (float)z;
            m->heading = (float)heading;
            char attach_path[64];
            int attach_type = field(L, entry, "attaches", path, attach_path);
            lua_pop(L, 1);
            if (attach_type != LUA_TNIL
                && !string(L, vm, entry, path, "attaches", m->attaches, sizeof(m->attaches)))
                return false;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

// Decode a nonnegative integer count/tick without narrowing silently.
static bool unsigned_value(
    lua_State *L, Vm *vm, int table, const char *path, const char *key, double high, unsigned *out)
{
    double value;
    if (!number(L, vm, table, path, key, &value))
        return false;
    if (!(value >= 0) || value > high || value != (double)(unsigned)value) {
        char at[64];
        join(at, sizeof(at), path, key);
        return reject(vm, at, "must be an integer in 0..%u", (unsigned)high);
    }
    *out = (unsigned)value;
    return true;
}

// L4.2: bounded gull flocks and cue intervals. Cue envelopes are evaluated natively from the
// session tick; no spawn/despawn callback or timer state is created here.
static bool scene_gulls(lua_State *L, Vm *vm, int scene, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, scene, "gulls", "scene", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int gulls = lua_absindex(L, -1);
    if (!only(L, vm, gulls, at, GULLS))
        return false;
    char list_path[64];
    type = field(L, gulls, "flocks", at, list_path);
    if (type != LUA_TTABLE)
        return reject(vm, list_path, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, list_path, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, list_path, "must be a list numbered from 1 without gaps");
    if (length > WATERFRONT_FLOCKS)
        return reject(vm, list_path, "must list 0 to %d flocks, not %llu", WATERFRONT_FLOCKS,
            (unsigned long long)length);
    s->gulls_present = true;
    s->gulls.flock_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        WaterfrontFlock *f = &s->gulls.flocks[i];
        char path[64], recipe[WATERFRONT_FLOCK_TEXT];
        element(path, sizeof(path), list_path, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        double x, z, phase, radius, height, rate;
        char recipe_path[64];
        join(recipe_path, sizeof(recipe_path), path, "recipe");
        if (!only(L, vm, entry, path, FLOCK)
            || !string(L, vm, entry, path, "id", f->id, sizeof(f->id))
            || !string(L, vm, entry, path, "recipe", recipe, sizeof(recipe))
            || !number(L, vm, entry, path, "x", &x) || !number(L, vm, entry, path, "z", &z)
            || !number(L, vm, entry, path, "phase", &phase)
            || !number(L, vm, entry, path, "radius", &radius)
            || !number(L, vm, entry, path, "height", &height)
            || !number(L, vm, entry, path, "rate", &rate))
            return false;
        WaterfrontFlockRecipe r;
        if (!waterfront_flock_recipe_from_name(recipe, &r))
            return reject(vm, recipe_path, "is not a registered flock recipe");
        f->recipe = (unsigned char)r;
        f->x = (float)x;
        f->z = (float)z;
        f->phase = (float)phase;
        f->radius = (float)radius;
        f->height = (float)height;
        f->rate = (float)rate;
        f->follow_actor = -1;
        f->implicit_cues = false;
        if (!unsigned_value(L, vm, entry, path, "count", WATERFRONT_FLOCK_BIRDS, &f->count)
            || !unsigned_value(L, vm, entry, path, "seed", 4294967295.0, &f->seed))
            return false;
        char cues_path[64];
        join(cues_path, sizeof(cues_path), path, "cues");
        int cues_type = field(L, entry, "cues", path, cues_path);
        if (cues_type == LUA_TNIL) {
            lua_pop(L, 1);
            f->cue_count = 0;
            lua_pop(L, 1);
            continue;
        }
        if (cues_type != LUA_TTABLE)
            return reject(vm, cues_path, "must be a table, not a %s", lua_typename(L, cues_type));
        int cues = lua_absindex(L, -1);
        lua_Unsigned cue_count = lua_rawlen(L, cues);
        if (cue_count > WATERFRONT_FLOCK_CUES)
            return reject(vm, cues_path, "must list 0 to %d cues, not %llu", WATERFRONT_FLOCK_CUES,
                (unsigned long long)cue_count);
        f->cue_count = (unsigned)cue_count;
        for (unsigned c = 0; c < cue_count; ++c) {
            WaterfrontFlockCue *cue = &f->cues[c];
            char cue_path[64], kind_path[64], kind[16];
            element(cue_path, sizeof(cue_path), cues_path, c + 1);
            lua_rawgeti(L, cues, c + 1);
            if (lua_type(L, -1) != LUA_TTABLE)
                return reject(vm, cue_path, "must be a table, not a %s", luaL_typename(L, -1));
            int item = lua_absindex(L, -1);
            join(kind_path, sizeof(kind_path), cue_path, "kind");
            if (!only(L, vm, item, cue_path, CUE)
                || !string(L, vm, item, cue_path, "kind", kind, sizeof(kind))
                || !unsigned_value(L, vm, item, cue_path, "start", 4294967295.0, &cue->start_tick)
                || !unsigned_value(L, vm, item, cue_path, "stop", 4294967295.0, &cue->end_tick)
                || !number(L, vm, item, cue_path, "amplitude", &x))
                return false;
            if (!strcmp(kind, "feeding"))
                cue->kind = WATERFRONT_FLOCK_CUE_FEEDING;
            else if (!strcmp(kind, "alarm"))
                cue->kind = WATERFRONT_FLOCK_CUE_ALARM;
            else
                return reject(vm, kind_path, "must be feeding or alarm");
            cue->amplitude = (float)x;
            char fade_path[64];
            join(fade_path, sizeof(fade_path), cue_path, "fade");
            int fade_type = field(L, item, "fade", cue_path, fade_path);
            if (fade_type == LUA_TNIL) {
                lua_pop(L, 1);
                cue->fade_ticks = 0;
            } else {
                lua_pop(L, 1);
                if (!unsigned_value(L, vm, item, cue_path, "fade", 4294967295.0, &cue->fade_ticks))
                    return false;
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 2); // cues list and flock entry
    }
    lua_pop(L, 2); // flocks list and gulls table
    return true;
}

// L3.3: ordered stop overrides for a registered stopped route. IDs must match the preset's
// named pier anchors in order; an omitted dwell leaves that stop on the shared remainder.
static bool scene_stops(
    lua_State *L, Vm *vm, int entry, const char *path, WaterfrontRouteActor *v, char *out)
{
    int type = field(L, entry, "stops", path, out);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, out, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, out, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, out, "must be a list numbered from 1 without gaps");
    if ((int)length != (int)v->stop_count)
        return reject(vm, out, "must list all %u stops of route %s", v->stop_count, v->id);
    for (unsigned i = 0; i < length; ++i) {
        char stop_path[64], id[WATERFRONT_ROUTE_TEXT];
        element(stop_path, sizeof(stop_path), out, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, stop_path, "must be a table, not a %s", luaL_typename(L, -1));
        int stop = lua_absindex(L, -1);
        if (!only(L, vm, stop, stop_path, STOP)
            || !string(L, vm, stop, stop_path, "id", id, sizeof(id)))
            return false;
        if (strcmp(id, v->stops[i].id))
            return reject(vm, stop_path, "must name the route's stop %s", v->stops[i].id);
        char dwell_path[64];
        int dwell_type = field(L, stop, "dwell", stop_path, dwell_path);
        if (dwell_type == LUA_TNIL) {
            lua_pop(L, 1);
            v->stops[i].dwell = -1;
        } else {
            lua_pop(L, 1);
            double dwell;
            if (!number(L, vm, stop, stop_path, "dwell", &dwell) || !(dwell >= 0))
                return reject(vm, dwell_path, "must be zero or positive seconds");
            v->stops[i].dwell = (float)dwell;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

// L3.2: a present vessel list replaces all travelling craft. Entries either retain a
// registered native actor or select a registered route and override its timetable.
static bool open_ticks(lua_State *L, Vm *vm, int table, const char *path, const char *key,
    unsigned minimum, uint64_t *out)
{
    char at[64];
    int type = field(L, table, key, path, at);
    if (type != LUA_TNUMBER || !lua_isinteger(L, -1))
        return reject(vm, at, "must be an integer number of ticks");
    lua_Integer value = lua_tointeger(L, -1);
    lua_pop(L, 1);
    if (value < (lua_Integer)minimum || value > 21600)
        return reject(vm, at, "must be %u..21600 ticks", minimum);
    ++vm->fields;
    *out = (uint64_t)value;
    return true;
}

static bool scene_open_path(
    lua_State *L, Vm *vm, int entry, const char *path, WaterfrontRouteActor *actor)
{
    static const char *const vessel_keys[] = { "id", "recipe", "route", "pieces", "loop", NULL };
    static const char *const line_keys[] = { "kind", "x0", "z0", "x1", "z1", "ticks", "dwell",
        "max_speed", "max_acceleration", NULL };
    static const char *const arc_keys[] = { "kind", "x", "z", "radius", "start_angle", "sweep",
        "ticks", "dwell", "max_speed", "max_acceleration", NULL };
    if (!only(L, vm, entry, path, vessel_keys))
        return false;
    char at[64];
    int loop_type = field(L, entry, "loop", path, at);
    if (loop_type != LUA_TNIL && loop_type != LUA_TBOOLEAN)
        return reject(vm, at, "must be a boolean");
    actor->open_path.loop = loop_type == LUA_TBOOLEAN && lua_toboolean(L, -1);
    lua_pop(L, 1);
    int type = field(L, entry, "pieces", path, at);
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a list of route pieces");
    int list = lua_absindex(L, -1);
    lua_Unsigned count = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > count)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != count || count < 1 || count > BOAT_ROUTE_PATH_WIRE_PIECES)
        return reject(vm, at, "must contain 1..%d route pieces", BOAT_ROUTE_PATH_WIRE_PIECES);
    actor->open_path.count = (unsigned)count;
    for (unsigned i = 0; i < count; ++i) {
        char part_path[64], kind[16];
        element(part_path, sizeof(part_path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (!lua_istable(L, -1))
            return reject(vm, part_path, "must be a table");
        int table = lua_absindex(L, -1);
        if (!string(L, vm, table, part_path, "kind", kind, sizeof(kind)))
            return false;
        bool line = !strcmp(kind, "line");
        if (!line && strcmp(kind, "arc"))
            return reject(vm, part_path, "kind must be line or arc");
        if (!only(L, vm, table, part_path, line ? line_keys : arc_keys))
            return false;
        BoatRoutePathPiece *p = &actor->open_path.pieces[i];
        uint64_t ticks;
        double speed, acceleration;
        if (!open_ticks(L, vm, table, part_path, "ticks", 1, &ticks)
            || !open_ticks(L, vm, table, part_path, "dwell", 0, &p->dwell_ticks)
            || !number(L, vm, table, part_path, "max_speed", &speed)
            || !number(L, vm, table, part_path, "max_acceleration", &acceleration))
            return false;
        if (line) {
            BoatRouteLeg *l = &p->shape.line;
            p->kind = BOAT_ROUTE_PATH_LINE;
            l->duration_ticks = ticks;
            l->tick_seconds = BOAT_TICK_SECONDS;
            l->max_speed = speed;
            l->max_acceleration = acceleration;
            if (!number(L, vm, table, part_path, "x0", &l->start_x)
                || !number(L, vm, table, part_path, "z0", &l->start_z)
                || !number(L, vm, table, part_path, "x1", &l->end_x)
                || !number(L, vm, table, part_path, "z1", &l->end_z))
                return false;
        } else {
            BoatRouteArc *a = &p->shape.arc;
            p->kind = BOAT_ROUTE_PATH_ARC;
            a->duration_ticks = ticks;
            a->tick_seconds = BOAT_TICK_SECONDS;
            a->max_speed = speed;
            a->max_acceleration = acceleration;
            if (!number(L, vm, table, part_path, "x", &a->centre_x)
                || !number(L, vm, table, part_path, "z", &a->centre_z)
                || !number(L, vm, table, part_path, "radius", &a->radius)
                || !number(L, vm, table, part_path, "start_angle", &a->start_angle)
                || !number(L, vm, table, part_path, "sweep", &a->sweep))
                return false;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    uint64_t total;
    if (!boat_route_path_validate(&actor->open_path, &total))
        return reject(vm, at, "contains invalid, disconnected or excessive route pieces");
    for (unsigned i = 0; i < actor->open_path.count; ++i) {
        const BoatRoutePathPiece *p = &actor->open_path.pieces[i];
        double speed
            = p->kind == BOAT_ROUTE_PATH_LINE ? p->shape.line.max_speed : p->shape.arc.max_speed;
        if (speed > 40)
            return reject(vm, at, "piece speed bounds must not exceed 40 m/s");
        actor->speed = fmaxf(actor->speed, (float)speed);
    }
    actor->shape = WATERFRONT_ROUTE_OPEN_PATH;
    actor->retain = 0xff;
    actor->period = (double)total * BOAT_TICK_SECONDS;
    return true;
}

static bool scene_traffic(lua_State *L, Vm *vm, int scene, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, scene, "traffic", "scene", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int traffic = lua_absindex(L, -1);
    if (!only(L, vm, traffic, at, TRAFFIC))
        return false;
    char list_path[64];
    type = field(L, traffic, "vessels", at, list_path);
    if (type != LUA_TTABLE)
        return reject(vm, list_path, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, list_path, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, list_path, "must be a list numbered from 1 without gaps");
    if (length > WATERFRONT_ROUTE_ACTORS)
        return reject(vm, list_path, "must list 0 to %d vessels, not %llu", WATERFRONT_ROUTE_ACTORS,
            (unsigned long long)length);
    s->traffic_present = true;
    s->traffic.actor_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        WaterfrontRouteActor *v = &s->traffic.actors[i];
        char path[64], id[WATERFRONT_ROUTE_TEXT], route[WATERFRONT_ROUTE_TEXT],
            recipe[WATERFRONT_ROUTE_TEXT], retained[WATERFRONT_ROUTE_TEXT];
        element(path, sizeof(path), list_path, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        if (!only(L, vm, entry, path, VESSEL) || !string(L, vm, entry, path, "id", id, sizeof(id)))
            return false;
        char retain_path[64];
        int retain_type = field(L, entry, "retain", path, retain_path);
        if (retain_type != LUA_TNIL) {
            lua_pop(L, 1);
            if (!string(L, vm, entry, path, "retain", retained, sizeof(retained)))
                return false;
            if (!waterfront_route_preset(retained, v))
                return reject(vm, retain_path, "is not a registered route actor");
            v->retain = 0xff;
            const WaterfrontRouteDefinition *defaults = waterfront_route_defaults();
            for (unsigned d = 0; d < defaults->actor_count; ++d)
                if (!strcmp(defaults->actors[d].id, retained))
                    v->retain = (unsigned char)d;
            if (!strcmp(retained, "alvsnabben"))
                v->retain = WATERFRONT_TRAFFIC_VESSELS; // The first compiled upstream ferry.
            memcpy(v->id, id, sizeof(id));
            // A retain entry may override its named stop dwells; the route and motion stay
            // the compiled actor's own.
            if (!only(L, vm, entry, path, (const char *const[]) { "id", "retain", "stops", NULL }))
                return false;
            char stops_path[64];
            join(stops_path, sizeof(stops_path), path, "stops");
            if (!scene_stops(L, vm, entry, path, v, stops_path))
                return false;
        } else {
            double speed, phase, period;
            char route_path[64], recipe_path[64];
            join(route_path, sizeof(route_path), path, "route");
            join(recipe_path, sizeof(recipe_path), path, "recipe");
            if (!string(L, vm, entry, path, "route", route, sizeof(route))
                || !string(L, vm, entry, path, "recipe", recipe, sizeof(recipe)))
                return false;
            if (!strcmp(route, "open")) {
                WaterfrontCraftRecipe r;
                if (!waterfront_route_recipe_from_name(recipe, &r))
                    return reject(vm, recipe_path, "is not a registered craft recipe");
                if (!scene_open_path(L, vm, entry, path, v))
                    return false;
                v->recipe = (unsigned char)r;
                memcpy(v->id, id, sizeof(id));
                lua_pop(L, 1);
                continue;
            }
            if (!only(L, vm, entry, path,
                    (const char *const[]) {
                        "id", "recipe", "route", "speed", "phase", "period", "stops", NULL }))
                return false;
            if (!number(L, vm, entry, path, "speed", &speed)
                || !number(L, vm, entry, path, "phase", &phase)
                || !number(L, vm, entry, path, "period", &period))
                return false;
            if (!(speed > 0) || !(period > 0)) {
                char speed_path[64], period_path[64];
                join(speed_path, sizeof(speed_path), path, "speed");
                join(period_path, sizeof(period_path), path, "period");
                return reject(
                    vm, !(speed > 0) ? speed_path : period_path, "must be greater than zero");
            }
            if (!waterfront_route_preset(route, v))
                return reject(vm, route_path, "is not a registered route");
            WaterfrontCraftRecipe r;
            if (!waterfront_route_recipe_from_name(recipe, &r))
                return reject(vm, recipe_path, "is not a registered craft recipe");
            v->recipe = (unsigned char)r;
            v->speed = (float)speed;
            v->phase = (float)phase;
            v->period = period;
            memcpy(v->id, id, sizeof(id));
            char stops_path[64];
            join(stops_path, sizeof(stops_path), path, "stops");
            if (!scene_stops(L, vm, entry, path, v, stops_path))
                return false;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 2); // vessels list and traffic table
    return true;
}

static bool scene_marina(lua_State *L, Vm *vm, int scene, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, scene, "marina", "scene", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int marina = lua_absindex(L, -1);
    if (!only(L, vm, marina, at, MARINA) || !scene_entrance(L, vm, marina, s)
        || !scene_berths(L, vm, marina, s) || !scene_modules(L, vm, marina, s)
        || !scene_vessels(L, vm, marina, s) || !scene_services(L, vm, marina, s))
        return false;
    lua_pop(L, 1);
    return true;
}

static bool optional_rgb(
    lua_State *L, Vm *vm, int table, const char *path, const char *key, BoatColor *out)
{
    char at[64];
    int type = field(L, table, key, path, at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE || lua_rawlen(L, -1) != 3)
        return reject(vm, at, "must be a dense RGB triple of integers 0..255");
    int color = lua_absindex(L, -1);
    unsigned entries = 0;
    lua_pushnil(L);
    while (lua_next(L, color)) {
        if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || lua_tointeger(L, -2) > 3
            || !lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0 || lua_tointeger(L, -1) > 255)
            return reject(vm, at, "must be a dense RGB triple of integers 0..255");
        ++entries;
        lua_pop(L, 1);
    }
    if (entries != 3)
        return reject(vm, at, "must have exactly three RGB channels");
    unsigned char rgb[3];
    for (unsigned c = 0; c < 3; ++c) {
        lua_rawgeti(L, color, c + 1);
        rgb[c] = (unsigned char)lua_tointeger(L, -1);
        lua_pop(L, 1);
    }
    *out = (BoatColor) { rgb[0], rgb[1], rgb[2], 255 };
    lua_pop(L, 1);
    return true;
}

static bool optional_positive(
    lua_State *L, Vm *vm, int table, const char *path, const char *key, float *out)
{
    char at[64];
    int type = field(L, table, key, path, at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TNUMBER || !isfinite(lua_tonumber(L, -1)) || !((float)lua_tonumber(L, -1) > 0))
        return reject(vm, at, "must be a positive finite number");
    *out = (float)lua_tonumber(L, -1);
    lua_pop(L, 1);
    return true;
}

// The optional list PARENT.boats of the table at OWNER.
static bool work_boats(lua_State *L, Vm *vm, int owner, const char *parent,
    BoatSceneWorkBoat boats[BOAT_SCENE_WORK_BOATS], unsigned *count)
{
    char at[64];
    int type = field(L, owner, "boats", parent, at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length < 1 || length > BOAT_SCENE_WORK_BOATS)
        return reject(vm, at, "must list 1 to %d boats, not %llu", BOAT_SCENE_WORK_BOATS,
            (unsigned long long)length);
    *count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatSceneWorkBoat *b = &boats[i];
        *b = (BoatSceneWorkBoat) { .engines = -1 };
        char path[64], model[24], sub_at[64];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        if (!only(L, vm, entry, path, WORK_BOAT)
            || !string(L, vm, entry, path, "id", b->id, sizeof(b->id))
            || !string(L, vm, entry, path, "model", model, sizeof(model)))
            return false;
        BoatSceneWorkModel m;
        if (!boat_scene_work_model_from_name(model, &m)) {
            join(sub_at, sizeof(sub_at), path, "model");
            return reject(vm, sub_at, "is not a registered boat model");
        }
        b->model = (unsigned char)m;
        if (!optional_positive(L, vm, entry, path, "length", &b->length)
            || !optional_positive(L, vm, entry, path, "beam", &b->beam)
            || !optional_rgb(L, vm, entry, path, "hull", &b->hull_color)
            || !optional_rgb(L, vm, entry, path, "deck", &b->deck_color)
            || !optional_rgb(L, vm, entry, path, "trim", &b->trim_color))
            return false;
        type = field(L, entry, "engines", path, sub_at);
        if (type != LUA_TNIL) {
            if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0 || lua_tointeger(L, -1) > 2)
                return reject(vm, sub_at, "must be an integer 0, 1 or 2");
            b->engines = (signed char)lua_tointeger(L, -1);
        }
        lua_pop(L, 1);
        type = field(L, entry, "name", path, sub_at);
        lua_pop(L, 1);
        if (type != LUA_TNIL && !string(L, vm, entry, path, "name", b->name, sizeof(b->name)))
            return false;
        type = field(L, entry, "cargo_deck", path, sub_at);
        if (type != LUA_TNIL) {
            if (type != LUA_TTABLE)
                return reject(vm, sub_at, "must be a table, not a %s", lua_typename(L, type));
            int deck = lua_absindex(L, -1);
            double dx, dy, dz;
            if (!only(L, vm, deck, sub_at, WORK_CARGO_DECK)
                || !number(L, vm, deck, sub_at, "x", &dx) || !number(L, vm, deck, sub_at, "y", &dy)
                || !number(L, vm, deck, sub_at, "z", &dz))
                return false;
            b->has_deck = true;
            b->deck_x = (float)dx;
            b->deck_y = (float)dy;
            b->deck_z = (float)dz;
        }
        lua_pop(L, 1);
        type = field(L, entry, "berth", path, sub_at);
        if (type != LUA_TNIL) {
            if (type != LUA_TTABLE)
                return reject(vm, sub_at, "must be a table, not a %s", lua_typename(L, type));
            int berth = lua_absindex(L, -1);
            double bl, br, bf, bb;
            if (!only(L, vm, berth, sub_at, WORK_BERTH)
                || !number(L, vm, berth, sub_at, "left", &bl)
                || !number(L, vm, berth, sub_at, "right", &br)
                || !number(L, vm, berth, sub_at, "front", &bf)
                || !number(L, vm, berth, sub_at, "back", &bb))
                return false;
            b->has_berth = true;
            b->berth_left = (float)bl;
            b->berth_right = (float)br;
            b->berth_front = (float)bf;
            b->berth_back = (float)bb;
        }
        lua_pop(L, 1);
        type = field(L, entry, "handling", path, sub_at);
        if (type != LUA_TNIL) {
            if (type != LUA_TTABLE)
                return reject(vm, sub_at, "must be a table, not a %s", lua_typename(L, type));
            int h = lua_absindex(L, -1);
            if (!only(L, vm, h, sub_at, WORK_HANDLING)
                || !optional_positive(L, vm, h, sub_at, "thrust", &b->thrust)
                || !optional_positive(L, vm, h, sub_at, "yaw_inertia", &b->yaw_inertia)
                || !optional_positive(L, vm, h, sub_at, "support_fore", &b->support_fore)
                || !optional_positive(L, vm, h, sub_at, "support_across", &b->support_across)
                || !optional_positive(L, vm, h, sub_at, "pitch_inertia", &b->pitch_inertia)
                || !optional_positive(L, vm, h, sub_at, "roll_inertia", &b->roll_inertia)
                || !optional_positive(L, vm, h, sub_at, "engine_arm", &b->engine_arm)
                || !optional_positive(L, vm, h, sub_at, "drag_linear", &b->drag_linear)
                || !optional_positive(L, vm, h, sub_at, "drag_quadratic", &b->drag_quadratic)
                || !optional_positive(L, vm, h, sub_at, "lateral_grip", &b->lateral_grip)
                || !optional_positive(L, vm, h, sub_at, "max_engine_angle", &b->max_engine_angle)
                || !optional_positive(L, vm, h, sub_at, "wake_scale", &b->wake_scale)
                || !optional_positive(L, vm, h, sub_at, "response", &b->response)
                || !optional_positive(L, vm, h, sub_at, "precision_speed", &b->precision_speed))
                return false;
            char planing_at[64];
            int pt = field(L, h, "planing", sub_at, planing_at);
            if (pt == LUA_TBOOLEAN) {
                b->planing_mode = lua_toboolean(L, -1) ? BOAT_SCENE_PLANING_ENABLED
                                                       : BOAT_SCENE_PLANING_DISPLACEMENT;
            } else if (pt == LUA_TTABLE) {
                int ptable = lua_absindex(L, -1);
                double enter, exit_speed;
                if (!only(L, vm, ptable, planing_at, WORK_PLANING)
                    || !number(L, vm, ptable, planing_at, "enter", &enter)
                    || !number(L, vm, ptable, planing_at, "exit", &exit_speed))
                    return false;
                b->planing_mode = BOAT_SCENE_PLANING_ENABLED;
                b->planing_enter = (float)enter;
                b->planing_exit = (float)exit_speed;
            } else if (pt != LUA_TNIL) {
                return reject(vm, planing_at, "must be a boolean or {enter, exit}, not a %s",
                    lua_typename(L, pt));
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

// S1a/S1b/CL1a: optional work sites and boat catalogue.
static bool scene_work(lua_State *L, Vm *vm, int scene, BoatSceneDefinition *s)
{
    char at[64];
    int type = field(L, scene, "work", "scene", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int work = lua_absindex(L, -1);
    if (!only(L, vm, work, at, WORK))
        return false;
    type = field(L, work, "sites", "scene.work", at);
    if (type != LUA_TTABLE)
        return reject(vm, at, type == LUA_TNIL ? "is missing" : "must be a table, not a %s",
            lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length < 1 || length > BOAT_SCENE_WORK_SITES)
        return reject(vm, at, "must list 1 to %d sites, not %llu", BOAT_SCENE_WORK_SITES,
            (unsigned long long)length);
    s->work_present = true;
    s->work_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        BoatSceneWorkSite *w = &s->work[i];
        char path[64], preset[24], cargo[24];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int entry = lua_absindex(L, -1);
        double x, z, heading;
        if (!only(L, vm, entry, path, WORK_SITE)
            || !string(L, vm, entry, path, "id", w->id, sizeof(w->id))
            || !string(L, vm, entry, path, "preset", preset, sizeof(preset))
            || !number(L, vm, entry, path, "x", &x) || !number(L, vm, entry, path, "z", &z)
            || !number(L, vm, entry, path, "heading", &heading))
            return false;
        w->x = (float)x;
        w->z = (float)z;
        w->heading = (float)heading;
        char hidden_at[64];
        int hidden = field(L, entry, "hidden", path, hidden_at);
        if (hidden != LUA_TNIL && hidden != LUA_TBOOLEAN)
            return reject(vm, hidden_at, "must be a boolean, not a %s", lua_typename(L, hidden));
        w->hidden = lua_toboolean(L, -1);
        lua_pop(L, 1);
        BoatSceneWorkPreset p;
        BoatSceneCargoPreset c = BOAT_SCENE_CARGO_PARCEL;
        char field_at[64];
        if (!boat_scene_work_preset_from_name(preset, &p)) {
            join(field_at, sizeof(field_at), path, "preset");
            return reject(vm, field_at, "is not a registered work-site preset");
        }
        int cargo_type = field(L, entry, "cargo", path, field_at);
        lua_pop(L, 1);
        if (cargo_type != LUA_TNIL || p != BOAT_SCENE_WORK_QUAY) {
            if (!string(L, vm, entry, path, "cargo", cargo, sizeof(cargo)))
                return false;
            if (!boat_scene_cargo_preset_from_name(cargo, &c)) {
                join(field_at, sizeof(field_at), path, "cargo");
                return reject(vm, field_at, "is not a registered cargo preset");
            }
        }
        w->preset = (unsigned char)p;
        w->cargo = (unsigned char)c;
        lua_pop(L, 1);
    }
    s->work_boat = BOAT_SCENE_WORKBOAT_FLAT_DECK;
    if (!work_boats(L, vm, work, "scene.work", s->work_boats, &s->work_boat_count))
        return false;
    char boat_at[64];
    int boat = field(L, work, "boat", "scene.work", boat_at);
    if (boat != LUA_TNIL) {
        if (boat != LUA_TSTRING)
            return reject(vm, boat_at, "must be a string, not a %s", lua_typename(L, boat));
        const char *name = lua_tostring(L, -1);
        if (s->work_boat_count) {
            int found = boat_scene_find_work_boat(s, name);
            if (found < 0)
                return reject(vm, boat_at, "is not listed in scene.work.boats");
            s->work_boat_start = (unsigned)found;
        } else {
            BoatSceneWorkboat wb;
            if (!boat_scene_workboat_from_name(name, &wb))
                return reject(vm, boat_at, "is not a registered workboat preset");
            s->work_boat = (unsigned char)wb;
        }
    }
    lua_pop(L, 1);
    // F3: optional per-notice templates; an absent key keeps the native text.
    char notices_at[64];
    int notices_type = field(L, work, "notices", "scene.work", notices_at);
    if (notices_type != LUA_TNIL) {
        if (notices_type != LUA_TTABLE)
            return reject(
                vm, notices_at, "must be a table, not a %s", lua_typename(L, notices_type));
        int notices = lua_absindex(L, -1);
        if (!only(L, vm, notices, notices_at, NOTICES))
            return false;
        for (unsigned i = 0; i < BOAT_SCENE_NOTICES; ++i) {
            const char *key = boat_scene_notice_key((BoatSceneNotice)i);
            char at[64];
            int type = field(L, notices, key, notices_at, at);
            lua_pop(L, 1);
            if (type == LUA_TNIL)
                continue;
            if (!string(
                    L, vm, notices, notices_at, key, s->work_notice[i], sizeof(s->work_notice[i])))
                return false;
            if (!boat_scene_notice_valid(s->work_notice[i]))
                return reject(vm, at,
                    "must be 1-63 printable characters with at most the {site} token and no %");
        }
    }
    lua_pop(L, 1);
    lua_pop(L, 2);
    return true;
}

// Read an optional scene table at SCENE_KEY of the table at ROOT. Absent means no scene.
static bool read_scene(lua_State *L, Vm *vm, int root, BoatSceneDefinition *s, bool *has_scene)
{
    *has_scene = false;
    lua_pushstring(L, "scene");
    int scene_type = lua_rawget(L, root);
    if (scene_type == LUA_TTABLE) {
        int scene = lua_absindex(L, -1);
        double version;
        if (!only(L, vm, scene, "scene", SCENE)
            || !number(L, vm, scene, "scene", "version", &version) || !scene_marina(L, vm, scene, s)
            || !scene_traffic(L, vm, scene, s) || !scene_gulls(L, vm, scene, s)
            || !scene_work(L, vm, scene, s))
            return false;
        *has_scene = true;
        s->version = version == (double)BOAT_SCENE_VERSION ? BOAT_SCENE_VERSION : 0;
    } else if (scene_type != LUA_TNIL) {
        reject(vm, "scene", "must be a table, not a %s", lua_typename(L, scene_type));
        return false;
    }
    lua_pop(L, 1);
    return true;
}

// Copy the definition at index 2 into the data, using raw access only: no metamethod runs.
static int decode(lua_State *L)
{
    Vm *vm = lua_touserdata(L, 1);
    BoatPluginVoyageData *d = vm->data;
    if (lua_type(L, 2) != LUA_TTABLE) {
        reject(vm, "", "the entry must return a table, not a %s", luaL_typename(L, 2));
        return 0;
    }
    char at[64], part[64];
    if (!only(L, vm, 2, "", ROOT))
        return 0;
    lua_getfield(L, 2, "init");
    lua_getfield(L, 2, "update");
    d->callbacks = !lua_isnil(L, -1) || !lua_isnil(L, -2);
    if (d->callbacks && (!lua_isfunction(L, -1) || !lua_isfunction(L, -2))) {
        reject(vm, "init/update", "both objective callbacks must be functions");
        return 0;
    }
    lua_pop(L, 2);
    lua_getfield(L, 2, "migrate");
    d->migrates = !lua_isnil(L, -1);
    if (d->migrates && (!d->callbacks || !lua_isfunction(L, -1))) {
        reject(vm, "migrate", "requires init/update and must be a function");
        return 0;
    }
    lua_pop(L, 1);
    // L1.2 accepts only the versioned scene envelope. Later tasks add marina fields here and
    // validate them with the same copied-data rules.
    if (!read_scene(L, vm, 2, &d->scene, &d->has_scene))
        return 0;
    lua_getfield(L, 2, "music");
    d->has_music = !lua_isnil(L, -1);
    lua_pop(L, 1);
    // Exactly one of a destination voyage and a tour.
    lua_getfield(L, 2, "tour");
    lua_getfield(L, 2, "voyage");
    d->tour = !lua_isnil(L, -2);
    bool both = d->tour && !lua_isnil(L, -1);
    lua_pop(L, 2);
    if (both) {
        reject(vm, "tour", "a package returns either voyage or tour, not both");
        return 0;
    }
    int voyage = d->tour ? record(L, vm, 2, "", "tour", TOUR, at)
                         : record(L, vm, 2, "", "voyage", VOYAGE, at);
    if (!voyage || !shelters(L, vm, voyage))
        return 0;
    int arrival = record(L, vm, voyage, at, "arrival", ARRIVAL, part);
    if (!arrival || !number(L, vm, arrival, part, "x", &d->arrival.x)
        || !number(L, vm, arrival, part, "z", &d->arrival.z)
        || !number(L, vm, arrival, part, "radius", &d->arrival.radius)
        || !number(L, vm, arrival, part, "max_speed", &d->arrival.max_speed))
        return 0;
    if (d->tour) {
        // Calm water: no exposure or weather.
        d->exposed_fraction = 1;
        return 0;
    }
    int exposure = record(L, vm, voyage, at, "exposure", EXPOSURE, part);
    if (!exposure || !number(L, vm, exposure, part, "x", &d->exposure.x)
        || !number(L, vm, exposure, part, "z", &d->exposure.z)
        || !number(L, vm, exposure, part, "radius", &d->exposure.radius)
        || !number(L, vm, exposure, part, "height", &d->exposure.height)
        || !number(L, vm, exposure, part, "build", &d->exposure.build))
        return 0;
    if (number(L, vm, voyage, at, "exposed_fraction", &d->exposed_fraction))
        number(L, vm, voyage, at, "weather_range", &d->weather_range);
    return 0;
}

// A Lua error message, "CHUNK:LINE: text" when it has a position. An error raised inside a package
// module carries "modules/PATH:LINE:" and names that module as the file instead of the entry.
static void failure(
    BoatPluginDiagnostic *d, BoatPluginStatus status, const char *chunk, const char *message)
{
    d->status = status;
    d->line = 0;
    d->field[0] = 0;
    size_t n = strlen(chunk);
    if (message && !strncmp(message, "modules/", 8)) {
        const char *colon = strchr(message, ':');
        if (colon && (size_t)(colon - message) < sizeof(d->file)) {
            chunk = message;
            n = (size_t)(colon - message);
        }
    }
    text(d->file, sizeof(d->file), "%.*s", (int)n, chunk);
    if (message && !strncmp(message, chunk, n) && message[n] == ':') {
        const char *p = message + n + 1;
        int line = 0;
        while (*p >= '0' && *p <= '9' && line < 10000000)
            line = line * 10 + *p++ - '0';
        if (p > message + n + 1 && *p == ':') {
            d->line = line;
            message = p + 1 + (p[1] == ' ');
        }
    }
    text(d->message, sizeof(d->message), "%s", message ? message : "unknown error");
}

static const char *const RACE_ROOT[] = { "race", "music", NULL };
static const char *const RACE[]
    = { "start", "gates", "grid", "source", "storm", "rules", "scene", NULL };
static const char *const GATE[] = { BOAT_PLUGIN_GATE_FIELDS, NULL };
static const char *const POINT[] = { "x", "z", NULL };
static const char *const SOURCE[] = { BOAT_PLUGIN_SOURCE_FIELDS, NULL };
static const char *const STORM[] = { BOAT_PLUGIN_STORM_FIELDS, NULL };
static const char *const RULES[] = { BOAT_PLUGIN_RULE_FIELDS, NULL };

static bool numbers(
    lua_State *L, Vm *vm, int table, const char *path, const char *const *keys, double *out)
{
    if (!only(L, vm, table, path, keys))
        return false;
    for (unsigned i = 0; keys[i]; ++i)
        if (!number(L, vm, table, path, keys[i], &out[i]))
            return false;
    return true;
}

static bool numeric_record(lua_State *L, Vm *vm, int parent, const char *path, const char *key,
    const char *const *keys, double *out)
{
    char at[64];
    int table = record(L, vm, parent, path, key, keys, at);
    if (!table || !numbers(L, vm, table, at, keys, out))
        return false;
    lua_pop(L, 1);
    return true;
}

static bool numeric_list(lua_State *L, Vm *vm, int parent, const char *path, const char *key,
    const char *const *keys, double *out, unsigned stride, unsigned min, unsigned max,
    unsigned *count_out)
{
    char at[64];
    if (field(L, parent, key, path, at) != LUA_TTABLE)
        return reject(vm, at, "must be a dense list");
    int list = lua_absindex(L, -1);
    size_t count = lua_rawlen(L, list), entries = 0;
    if (count < min || count > max)
        return reject(vm, at, "requires %u..%u entries", min, max);
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > count)
            return reject(vm, at, "must be a dense list without extra keys");
        ++entries;
    }
    if (entries != count)
        return reject(vm, at, "must be a dense list without gaps");
    for (unsigned i = 0; i < count; ++i) {
        char path[64];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table");
        if (!numbers(L, vm, lua_absindex(L, -1), path, keys, out + i * stride))
            return false;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    *count_out = (unsigned)count;
    return true;
}

static int decode_race(lua_State *L)
{
    Vm *vm = lua_touserdata(L, 1);
    if (lua_type(L, 2) != LUA_TTABLE) {
        reject(vm, "", "the entry must return a table");
        return 0;
    }
    char at[64];
    if (!only(L, vm, 2, "", RACE_ROOT))
        return 0;
    int race = record(L, vm, 2, "", "race", RACE, at);
    BoatPluginRaceData *d = vm->race;
    unsigned grid_count;
    if (!race || !numeric_record(L, vm, race, "race", "start", GATE, d->start)
        || !numeric_list(L, vm, race, "race", "gates", GATE, &d->gates[0][0], 5, 1, BOAT_RACE_GATES,
            &d->gate_count)
        || !numeric_list(L, vm, race, "race", "grid", POINT, &d->grid[0][0], 2, BOAT_FLEET_SLOTS,
            BOAT_FLEET_SLOTS, &grid_count)
        || !numeric_record(L, vm, race, "race", "source", SOURCE, d->source)
        || !numeric_record(L, vm, race, "race", "storm", STORM, d->storm)
        || !numeric_record(L, vm, race, "race", "rules", RULES, d->rules))
        return 0;
    if (!read_scene(L, vm, race, &d->scene, &d->has_scene))
        return 0;
    lua_getfield(L, 2, "music");
    d->has_music = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return 0;
}

static const char *const MATCH_ROOT[] = { "match", "music", NULL };
static const char *const MATCH[] = { "version", "rules", "combat", "scene", NULL };
static const char *const MATCH_RULES[] = { BOAT_PLUGIN_MATCH_RULE_FIELDS, NULL };
static const char *const MATCH_COMBAT[] = { BOAT_PLUGIN_COMBAT_FIELDS, NULL };

static int decode_match(lua_State *L)
{
    Vm *vm = lua_touserdata(L, 1);
    if (lua_type(L, 2) != LUA_TTABLE) {
        reject(vm, "", "the entry must return a table");
        return 0;
    }
    char at[64];
    if (!only(L, vm, 2, "", MATCH_ROOT))
        return 0;
    int match = record(L, vm, 2, "", "match", MATCH, at);
    BoatPluginMatchData *d = vm->match;
    if (!match || !number(L, vm, match, at, "version", &d->version)
        || !numeric_record(L, vm, match, "match", "rules", MATCH_RULES, d->rules)
        || !numeric_record(L, vm, match, "match", "combat", MATCH_COMBAT, d->combat))
        return 0;
    if (!read_scene(L, vm, match, &d->scene, &d->has_scene))
        return 0;
    lua_getfield(L, 2, "music");
    d->has_music = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return 0;
}

static const char *const FREE_ROOT[] = { "free", "init", "update", "migrate", "music", NULL };
static const char *const FREE[] = { "version", "scene", "marks", "boats", "cast", NULL };
static const char *const MARK[] = { "id", "name", "x", "z", "radius", NULL };

// P5a: optional free.marks, a list numbered from 1 without gaps.
static bool free_marks(lua_State *L, Vm *vm, int free, BoatPluginFreeData *d)
{
    char at[64];
    int type = field(L, free, "marks", "free", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    int list = lua_absindex(L, -1);
    lua_Unsigned length = lua_rawlen(L, list), entries = 0;
    lua_pushnil(L);
    while (lua_next(L, list)) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1
            || (lua_Unsigned)lua_tointeger(L, -1) > length)
            return reject(vm, at, "must be a list numbered from 1 without gaps");
        ++entries;
    }
    if (entries != length)
        return reject(vm, at, "must be a list numbered from 1 without gaps");
    if (length < 1 || length > BOAT_MARKS_MAX)
        return reject(vm, at, "must list 1 to %d marks, not %llu", BOAT_MARKS_MAX,
            (unsigned long long)length);
    d->mark_count = (unsigned)length;
    for (unsigned i = 0; i < length; ++i) {
        char path[64];
        element(path, sizeof(path), at, i + 1);
        lua_rawgeti(L, list, i + 1);
        if (lua_type(L, -1) != LUA_TTABLE)
            return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
        int mark = lua_absindex(L, -1);
        if (!only(L, vm, mark, path, MARK)
            || !string(L, vm, mark, path, "id", d->marks[i].id, sizeof(d->marks[i].id))
            || !string(L, vm, mark, path, "name", d->marks[i].name, sizeof(d->marks[i].name))
            || !number(L, vm, mark, path, "x", &d->marks[i].x)
            || !number(L, vm, mark, path, "z", &d->marks[i].z)
            || !number(L, vm, mark, path, "radius", &d->marks[i].radius))
            return false;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

static const char *const CAST[] = { "people", "things", "flags", "boats", NULL };
static const char *const CAST_PERSON[] = { "id", "place", "name", "x", "y", "z", "heading",
    "manner", "hidden", "coat", "trousers", "skin", "wide", "tall", "size", "head", "body", "hand",
    "aboard", "sinks", "hours", NULL };
static const char *const CAST_THING[] = { "id", "place", "x", "y", "z", "heading", "hidden",
    "boxes", "clears", "aboard", "sinks", "hours", NULL };
static const char *const CAST_BOAT[] = { "id", "model", "length", "beam", "engines", "name", "hull",
    "deck", "trim", "boxes", "hidden", "sails", "berths", "route", NULL };
static const char *const CAST_BERTH[] = { "place", "x", "z", "heading", "by", NULL };
static const char *const CAST_ROUTE[] = { "points", "speed", "rest", "hour", NULL };
static const char *const CAST_FLAG[]
    = { "place", "x", "y", "z", "tall", "size", "reach", "field", "edge", "cross", NULL };

// The optional list KEY of OWNER, left on the stack with its length; 0 for none.
static bool cast_list(lua_State *L, Vm *vm, int owner, const char *path, const char *key,
    unsigned most, char at[64], unsigned *length)
{
    const int type = field(L, owner, key, path, at);
    *length = 0;
    if (type == LUA_TNIL)
        return true;
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    const lua_Unsigned count = lua_rawlen(L, -1);
    if (count > most)
        return reject(vm, at, "must list at most %u, not %llu", most, (unsigned long long)count);
    *length = (unsigned)count;
    return true;
}

// The numbers of the list on top of the stack: exactly COUNT.
static bool cast_numbers(lua_State *L, double *out, unsigned count)
{
    bool fits = lua_type(L, -1) == LUA_TTABLE && lua_rawlen(L, -1) == count;
    for (unsigned k = 0; fits && k < count; ++k) {
        fits = lua_rawgeti(L, -1, k + 1) == LUA_TNUMBER;
        out[k] = lua_tonumber(L, -1);
        lua_pop(L, 1);
    }
    return fits;
}

static bool cast_box_same(const BoatCastBox *a, const BoatCastBox *b)
{
    return a->base.x == b->base.x && a->base.y == b->base.y && a->base.z == b->base.z
        && a->size.x == b->size.x && a->size.y == b->size.y && a->size.z == b->size.z
        && a->lean == b->lean && a->color.r == b->color.r && a->color.g == b->color.g
        && a->color.b == b->color.b && a->glows == b->glows;
}

// The list that was read last is kept once if the same one was there before: somebody may be in the
// cast several times.
static void cast_share(BoatCast *cast, BoatCastBoxes *list)
{
    for (unsigned at = 0; list->count && at + list->count <= list->first; ++at) {
        unsigned same = 0;
        while (same < list->count
            && cast_box_same(&cast->boxes[at + same], &cast->boxes[list->first + same]))
            ++same;
        if (same == list->count) {
            cast->box_count = list->first;
            list->first = (unsigned short)at;
            return;
        }
    }
}

// Boxes are { x, y, z, wide, tall, deep, { r, g, b }, lean in degrees, "glows" }, the last two
// optional.
static bool cast_boxes(lua_State *L, Vm *vm, int owner, const char *path, const char *key,
    BoatCast *cast, BoatCastBoxes *out)
{
    char at[64], one[64];
    unsigned count;
    if (!cast_list(L, vm, owner, path, key, BOAT_CAST_BOXES - cast->box_count, at, &count))
        return false;
    const unsigned needed = cast->box_count + count;
    if (needed > vm->box_room) { // Twice as many each time, so that many lists are not many copies.
        const unsigned twice = needed < BOAT_CAST_BOXES / 2 ? needed * 2 : BOAT_CAST_BOXES;
        if (!boat_cast_box_room(cast, twice))
            return reject(vm, at, "takes more memory than there is");
        vm->box_room = twice;
    }
    out->first = (unsigned short)cast->box_count;
    out->count = (unsigned short)count;
    for (unsigned i = 0; i < count; ++i) {
        BoatCastBox *box = &cast->boxes[cast->box_count++];
        element(one, sizeof(one), at, i + 1);
        if (lua_rawgeti(L, -1, i + 1) != LUA_TTABLE)
            return reject(vm, one, "must be a table, not a %s", luaL_typename(L, -1));
        double v[8] = { 0 };
        lua_Unsigned size = lua_rawlen(L, -1);
        bool glows = false;
        if (size == 9) {
            glows = lua_rawgeti(L, -1, 9) == LUA_TSTRING && !strcmp(lua_tostring(L, -1), "glows");
            lua_pop(L, 1);
            size = glows ? 8 : 0;
        }
        bool fits = size == 7 || size == 8;
        for (unsigned k = 0; fits && k < size; ++k) {
            if (k == 6)
                continue;
            fits = lua_rawgeti(L, -1, k + 1) == LUA_TNUMBER;
            v[k] = lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        unsigned char rgb[3] = { 0 };
        fits = fits && lua_rawgeti(L, -1, 7) == LUA_TTABLE && lua_rawlen(L, -1) == 3;
        for (unsigned k = 0; fits && k < 3; ++k) {
            lua_rawgeti(L, -1, k + 1);
            fits = lua_isinteger(L, -1) && lua_tointeger(L, -1) >= 0 && lua_tointeger(L, -1) < 256;
            rgb[k] = (unsigned char)lua_tointeger(L, -1);
            lua_pop(L, 1);
        }
        if (!fits)
            return reject(vm, one,
                "must be { x, y, z, wide, tall, deep, { r, g, b } }, an optional lean, and an "
                "optional "
                "\"glows\" after it");
        lua_pop(L, 2);
        *box = (BoatCastBox) { .base = { (float)v[0], (float)v[1], (float)v[2] },
            .size = { (float)v[3], (float)v[4], (float)v[5] },
            .lean = (float)(v[7] * 3.14159265358979 / 180),
            .color = { rgb[0], rgb[1], rgb[2], 255 },
            .glows = glows };
        vm->fields += (unsigned)size;
    }
    cast_share(cast, out);
    lua_pop(L, 1);
    return true;
}

static bool cast_spot(lua_State *L, Vm *vm, int entry, const char *path, BoatCastSpot *out)
{
    double x, y, z, heading;
    if (!number(L, vm, entry, path, "x", &x) || !number(L, vm, entry, path, "y", &y)
        || !number(L, vm, entry, path, "z", &z) || !number(L, vm, entry, path, "heading", &heading))
        return false;
    // Degrees, as --start has them.
    *out = (BoatCastSpot) { (float)x, (float)y, (float)z,
        (float)(remainder(heading, 360) * 3.14159265358979 / 180) };
    return true;
}

static bool cast_flagged(
    lua_State *L, Vm *vm, int entry, const char *path, const char *key, bool *out)
{
    char at[64];
    const int type = field(L, entry, key, path, at);
    if (type != LUA_TNIL && type != LUA_TBOOLEAN)
        return reject(vm, at, "must be a boolean, not a %s", lua_typename(L, type));
    *out = lua_toboolean(L, -1);
    lua_pop(L, 1);
    return true;
}

// Whether an entry stays away until thing.show or boat.show.
static bool cast_hidden(lua_State *L, Vm *vm, int entry, const char *path, bool *out)
{
    return cast_flagged(L, vm, entry, path, "hidden", out);
}

// Either a place, or a boat with, optionally, how much it sinks under this.
static bool cast_place(lua_State *L, Vm *vm, int entry, const char *path,
    char place[BOAT_CAST_TEXT], char aboard[BOAT_CAST_TEXT], float *sinks)
{
    char at[64];
    const int type = field(L, entry, "aboard", path, at);
    lua_pop(L, 1);
    if (type == LUA_TNIL)
        return string(L, vm, entry, path, "place", place, BOAT_CAST_TEXT);
    const int both = field(L, entry, "place", path, at);
    lua_pop(L, 1);
    if (both != LUA_TNIL)
        return reject(vm, at, "is left out for what is aboard a boat");
    return string(L, vm, entry, path, "aboard", aboard, BOAT_CAST_TEXT)
        && optional_positive(L, vm, entry, path, "sinks", sinks);
}

// Optional { from, to }: whole hours of the day.
static bool cast_hours(lua_State *L, Vm *vm, int entry, const char *path, BoatCastHours *out)
{
    char at[64];
    double v[2] = { 0 };
    const int type = field(L, entry, "hours", path, at);
    if (type != LUA_TNIL
        && (!cast_numbers(L, v, 2) || !(v[0] >= 0 && v[0] < 24 && v[1] >= 0 && v[1] < 24)
            || v[0] != floor(v[0]) || v[1] != floor(v[1]) || v[0] == v[1]))
        return reject(vm, at, "must be { from, to }, two different whole hours from 0 to 23");
    *out = (BoatCastHours) { (unsigned char)v[0], (unsigned char)v[1] };
    lua_pop(L, 1);
    return true;
}

static bool cast_person(lua_State *L, Vm *vm, const char *path, BoatCast *cast)
{
    const int entry = lua_absindex(L, -1);
    BoatCastPerson *p = &cast->people[cast->person_count++];
    *p = (BoatCastPerson) { .coat = { 44, 98, 168, 255 },
        .trousers = { 51, 62, 70, 255 },
        .skin = { 186, 153, 117, 255 },
        .wide = 1,
        .tall = 1,
        .size = 1 };
    char manner[BOAT_CAST_TEXT];
    if (!only(L, vm, entry, path, CAST_PERSON)
        || !string(L, vm, entry, path, "id", p->id, sizeof(p->id))
        || !cast_place(L, vm, entry, path, p->place, p->aboard, &p->sinks)
        || !string(L, vm, entry, path, "name", p->name, sizeof(p->name))
        || !string(L, vm, entry, path, "manner", manner, sizeof(manner))
        || !cast_spot(L, vm, entry, path, &p->spot))
        return false;
    unsigned m = 0;
    while (m < BOAT_CAST_MANNERS && strcmp(manner, boat_cast_manner_name((BoatCastManner)m)))
        ++m;
    if (m == BOAT_CAST_MANNERS) {
        char at[64];
        join(at, sizeof(at), path, "manner");
        return reject(vm, at,
            "must be waits, stirs, polishes, practises, fishes, conducts, chats, stands, sits, "
            "sleeps, rows or dances");
    }
    p->manner = (BoatCastManner)m;
    return cast_hidden(L, vm, entry, path, &p->hidden) && cast_hours(L, vm, entry, path, &p->hours)
        && optional_rgb(L, vm, entry, path, "coat", &p->coat)
        && optional_rgb(L, vm, entry, path, "trousers", &p->trousers)
        && optional_rgb(L, vm, entry, path, "skin", &p->skin)
        && optional_positive(L, vm, entry, path, "wide", &p->wide)
        && optional_positive(L, vm, entry, path, "tall", &p->tall)
        && optional_positive(L, vm, entry, path, "size", &p->size)
        && cast_boxes(L, vm, entry, path, "head", cast, &p->head)
        && cast_boxes(L, vm, entry, path, "body", cast, &p->body)
        && cast_boxes(L, vm, entry, path, "hand", cast, &p->hand);
}

// The optional space that a thing clears: { x, y, z, wide, tall, deep }.
static bool cast_clears(lua_State *L, Vm *vm, int entry, const char *path, BoatCastThing *t)
{
    char at[64];
    unsigned count;
    if (!cast_list(L, vm, entry, path, "clears", 6, at, &count))
        return false;
    const bool none = lua_isnil(L, -1);
    double v[6] = { 0 };
    bool fits = none || count == 6;
    for (unsigned k = 0; fits && k < count; ++k) {
        fits = lua_rawgeti(L, -1, k + 1) == LUA_TNUMBER;
        v[k] = lua_tonumber(L, -1);
        lua_pop(L, 1);
    }
    if (!fits || (!none && !(v[3] > 0)))
        return reject(vm, at, "must be { x, y, z, wide, tall, deep }");
    t->clears.base = (BoatVec3) { (float)v[0], (float)v[1], (float)v[2] };
    t->clears.size = (BoatVec3) { (float)v[3], (float)v[4], (float)v[5] };
    vm->fields += count;
    lua_pop(L, 1);
    return true;
}

static bool cast_thing(lua_State *L, Vm *vm, const char *path, BoatCast *cast)
{
    const int entry = lua_absindex(L, -1);
    BoatCastThing *t = &cast->things[cast->thing_count++];
    *t = (BoatCastThing) { 0 };
    if (!only(L, vm, entry, path, CAST_THING)
        || !string(L, vm, entry, path, "id", t->id, sizeof(t->id))
        || !cast_place(L, vm, entry, path, t->place, t->aboard, &t->sinks)
        || !cast_spot(L, vm, entry, path, &t->spot))
        return false;
    return cast_hidden(L, vm, entry, path, &t->hidden) && cast_hours(L, vm, entry, path, &t->hours)
        && cast_clears(L, vm, entry, path, t)
        && cast_boxes(L, vm, entry, path, "boxes", cast, &t->boxes);
}

static bool cast_berths(lua_State *L, Vm *vm, int entry, const char *path, BoatCastBoat *b)
{
    char at[64], one[64];
    if (!cast_list(L, vm, entry, path, "berths", BOAT_CAST_BERTHS, at, &b->berth_count))
        return false;
    if (!b->berth_count)
        return reject(vm, at, "must list 1 to %d berths", BOAT_CAST_BERTHS);
    for (unsigned i = 0; i < b->berth_count; ++i) {
        element(one, sizeof(one), at, i + 1);
        if (lua_rawgeti(L, -1, i + 1) != LUA_TTABLE)
            return reject(vm, one, "must be a table, not a %s", luaL_typename(L, -1));
        const int berth = lua_absindex(L, -1);
        double x, z, heading;
        if (!only(L, vm, berth, one, CAST_BERTH)
            || !string(L, vm, berth, one, "place", b->berths[i].place, sizeof(b->berths[i].place))
            || !number(L, vm, berth, one, "x", &x) || !number(L, vm, berth, one, "z", &z)
            || !number(L, vm, berth, one, "heading", &heading))
            return false;
        b->berths[i].position = (BoatVec2) { (float)x, (float)z };
        b->berths[i].heading = (float)(remainder(heading, 360) * 3.14159265358979 / 180);
        char by[64];
        const int type = field(L, berth, "by", one, by);
        double point[2];
        if (type != LUA_TNIL && (type != LUA_TTABLE || !cast_numbers(L, point, 2)))
            return reject(vm, by, "must be { x, z }");
        if (type != LUA_TNIL) {
            b->berths[i].round = true;
            b->berths[i].by = (BoatVec2) { (float)point[0], (float)point[1] };
        }
        lua_pop(L, 2);
    }
    lua_pop(L, 1);
    return true;
}

// Optional { points = { { x, z }, ... }, speed, rest, hour }.
static bool cast_route(lua_State *L, Vm *vm, int entry, const char *path, BoatCastBoat *b)
{
    char at[64], list[64], one[64];
    const int type = field(L, entry, "route", path, at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    const int route = lua_absindex(L, -1);
    b->route.speed = 4;
    b->route.rest = 60;
    if (!only(L, vm, route, at, CAST_ROUTE)
        || !optional_positive(L, vm, route, at, "speed", &b->route.speed)
        || !optional_positive(L, vm, route, at, "rest", &b->route.rest)
        || !optional_positive(L, vm, route, at, "hour", &b->route.hour)
        || !cast_list(L, vm, route, at, "points", BOAT_CAST_ROUTE, list, &b->route.count))
        return false;
    if (b->route.count < 2)
        return reject(vm, list, "must list 2 to %d points", BOAT_CAST_ROUTE);
    for (unsigned i = 0; i < b->route.count; ++i) {
        double v[2] = { 0 };
        element(one, sizeof(one), list, i + 1);
        lua_rawgeti(L, -1, i + 1);
        if (!cast_numbers(L, v, 2))
            return reject(vm, one, "must be { x, z }");
        b->route.points[i] = (BoatVec2) { (float)v[0], (float)v[1] };
        lua_pop(L, 1);
        vm->fields += 2;
    }
    lua_pop(L, 2);
    return true;
}

// The look is a recipe with changes, as in scene.work.boats.
static bool cast_boat(lua_State *L, Vm *vm, const char *path, BoatCast *cast)
{
    const int entry = lua_absindex(L, -1);
    BoatCastBoat *b = &cast->boats[cast->boat_count++];
    *b = (BoatCastBoat) { 0 };
    BoatSceneWorkBoat look = { .engines = -1 };
    char model[BOAT_CAST_TEXT], at[64];
    BoatSceneWorkModel m;
    if (!only(L, vm, entry, path, CAST_BOAT)
        || !string(L, vm, entry, path, "id", b->id, sizeof(b->id))
        || !string(L, vm, entry, path, "model", model, sizeof(model)))
        return false;
    if (!boat_scene_work_model_from_name(model, &m) || m == BOAT_SCENE_WORK_MODEL_FLAT_DECK) {
        join(at, sizeof(at), path, "model");
        return reject(vm, at, "must be skiff, runabout, cruiser, sailboat, workboat or speedboat");
    }
    look.model = (unsigned char)m;
    if (!optional_positive(L, vm, entry, path, "length", &look.length)
        || !optional_positive(L, vm, entry, path, "beam", &look.beam)
        || !optional_rgb(L, vm, entry, path, "hull", &look.hull_color)
        || !optional_rgb(L, vm, entry, path, "deck", &look.deck_color)
        || !optional_rgb(L, vm, entry, path, "trim", &look.trim_color))
        return false;
    int type = field(L, entry, "engines", path, at);
    if (type != LUA_TNIL) {
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0 || lua_tointeger(L, -1) > 2)
            return reject(vm, at, "must be an integer 0, 1 or 2");
        look.engines = (signed char)lua_tointeger(L, -1);
    }
    lua_pop(L, 1);
    type = field(L, entry, "name", path, at);
    lua_pop(L, 1);
    if (type != LUA_TNIL && !string(L, vm, entry, path, "name", look.name, sizeof(look.name)))
        return false;
    b->look = boat_cast_look(&look);
    return cast_hidden(L, vm, entry, path, &b->hidden)
        && cast_flagged(L, vm, entry, path, "sails", &b->sails)
        && cast_boxes(L, vm, entry, path, "boxes", cast, &b->boxes)
        && cast_berths(L, vm, entry, path, b) && cast_route(L, vm, entry, path, b);
}

static bool cast_flag(lua_State *L, Vm *vm, const char *path, BoatCast *cast)
{
    static const char *const keys[BOAT_CAST_FLAG_COLORS] = { "field", "edge", "cross" };
    const int entry = lua_absindex(L, -1);
    BoatCastFlag *f = &cast->flags[cast->flag_count++];
    *f = (BoatCastFlag) { .size = 2.4f };
    double x, y, z;
    if (!only(L, vm, entry, path, CAST_FLAG)
        || !string(L, vm, entry, path, "place", f->place, sizeof(f->place))
        || !number(L, vm, entry, path, "x", &x) || !number(L, vm, entry, path, "y", &y)
        || !number(L, vm, entry, path, "z", &z)
        || !optional_positive(L, vm, entry, path, "tall", &f->tall)
        || !optional_positive(L, vm, entry, path, "size", &f->size)
        || !optional_positive(L, vm, entry, path, "reach", &f->reach))
        return false;
    f->spot = (BoatCastSpot) { (float)x, (float)y, (float)z, 0 };
    for (int k = 0; k < BOAT_CAST_FLAG_COLORS; ++k) {
        char at[64];
        const int type = field(L, entry, keys[k], path, at);
        lua_pop(L, 1);
        if (type != LUA_TTABLE)
            return reject(vm, at, "must be a dense RGB triple of integers 0..255");
        if (!optional_rgb(L, vm, entry, path, keys[k], &f->colors[k]))
            return false;
    }
    return true;
}

static bool free_cast(lua_State *L, Vm *vm, int free, BoatCast *cast)
{
    char at[64], list[64], path[64];
    const int type = field(L, free, "cast", "free", at);
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return true;
    }
    if (type != LUA_TTABLE)
        return reject(vm, at, "must be a table, not a %s", lua_typename(L, type));
    const int owner = lua_absindex(L, -1);
    if (!only(L, vm, owner, at, CAST))
        return false;
    static const struct {
        const char *key;
        unsigned most;
        bool (*read)(lua_State *, Vm *, const char *, BoatCast *);
    } lists[]
        = { { "people", BOAT_CAST_PEOPLE, cast_person }, { "things", BOAT_CAST_THINGS, cast_thing },
              { "flags", BOAT_CAST_FLAGS, cast_flag }, { "boats", BOAT_CAST_BOATS, cast_boat } };
    enum { LISTS = sizeof(lists) / sizeof(lists[0]) };
    unsigned counts[LISTS];
    for (size_t k = 0; k < LISTS; ++k) {
        if (!cast_list(L, vm, owner, at, lists[k].key, lists[k].most, list, &counts[k]))
            return false;
        lua_pop(L, 1);
    }
    if (!boat_cast_create(cast, counts[0], counts[1], counts[2], counts[3], 0))
        return reject(vm, at, "takes more memory than there is");
    for (size_t k = 0; k < LISTS; ++k) {
        unsigned count;
        if (!cast_list(L, vm, owner, at, lists[k].key, lists[k].most, list, &count))
            return false;
        for (unsigned i = 0; i < count; ++i) {
            element(path, sizeof(path), list, i + 1);
            if (lua_rawgeti(L, -1, i + 1) != LUA_TTABLE)
                return reject(vm, path, "must be a table, not a %s", luaL_typename(L, -1));
            if (!lists[k].read(L, vm, path, cast))
                return false;
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    (void)boat_cast_box_room(cast, cast->box_count); // No more than it holds, if that can be had.
    return true;
}

static const char *const COURSE_ROOT[] = { "course", "music", NULL };
static const char *const COURSE[] = { "start", "gates", NULL };
static const char *const COURSE_START[] = { "x", "z", "heading", NULL };
static const char *const COURSE_GATE[] = { "x", "z", "half_width", NULL };

static int decode_free(lua_State *L)
{
    Vm *vm = lua_touserdata(L, 1);
    if (lua_type(L, 2) != LUA_TTABLE) {
        reject(vm, "", "the entry must return a table");
        return 0;
    }
    char at[64];
    if (!only(L, vm, 2, "", FREE_ROOT))
        return 0;
    BoatPluginFreeData *d = vm->free;
    lua_getfield(L, 2, "init");
    lua_getfield(L, 2, "update");
    d->callbacks = !lua_isnil(L, -1) || !lua_isnil(L, -2);
    if (d->callbacks && (!lua_isfunction(L, -1) || !lua_isfunction(L, -2))) {
        reject(vm, "init/update", "both objective callbacks must be functions");
        return 0;
    }
    lua_pop(L, 2);
    lua_getfield(L, 2, "migrate");
    d->migrates = !lua_isnil(L, -1);
    if (d->migrates && (!d->callbacks || !lua_isfunction(L, -1))) {
        reject(vm, "migrate", "requires init/update and must be a function");
        return 0;
    }
    lua_pop(L, 1);
    int free = record(L, vm, 2, "", "free", FREE, at);
    if (!free || !number(L, vm, free, at, "version", &d->version))
        return 0;
    if (!read_scene(L, vm, free, &d->scene, &d->has_scene))
        return 0;
    if (!free_marks(L, vm, free, d))
        return 0;
    if (!work_boats(L, vm, free, "free", d->boats, &d->boat_count))
        return 0;
    if (!free_cast(L, vm, free, &d->cast))
        return 0;
    lua_getfield(L, 2, "music");
    d->has_music = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return 0;
}

static int decode_course(lua_State *L)
{
    Vm *vm = lua_touserdata(L, 1);
    if (lua_type(L, 2) != LUA_TTABLE) {
        reject(vm, "", "the entry must return a table");
        return 0;
    }
    char at[64];
    if (!only(L, vm, 2, "", COURSE_ROOT))
        return 0;
    int course = record(L, vm, 2, "", "course", COURSE, at);
    BoatPluginCourseData *d = vm->course;
    unsigned gate_count;
    if (!course || !numeric_record(L, vm, course, "course", "start", COURSE_START, d->start)
        || !numeric_list(L, vm, course, "course", "gates", COURSE_GATE, &d->gates[0][0], 3,
            BOAT_COURSE_GATES, BOAT_COURSE_GATES, &gate_count))
        return 0;
    d->gate_count = gate_count;
    lua_getfield(L, 2, "music");
    d->has_music = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return 0;
}

// Split SOURCE into the entry text and, for an image that declares modules, the modules require
// serves. Raw entry text has no modules (and no require). A malformed image is a syntax failure.
static bool open_source(Vm *vm, const char *source, size_t size, const char *chunk,
    const char **entry, size_t *entry_size)
{
    *entry = source;
    *entry_size = size;
    vm->modules = false;
    vm->file_count = 0;
    if (!boat_plugin_image_is(source, size))
        return true;
    if (!boat_plugin_image_unpack(source, size, vm->files, &vm->file_count)) {
        failure(vm->diagnostic, BOAT_PLUGIN_SYNTAX, chunk, "malformed package source image");
        return false;
    }
    *entry = vm->files[0].data;
    *entry_size = vm->files[0].size;
    vm->modules = vm->file_count > 1;
    return true;
}

// The status of a failed protected call, given what the VM saw.
static BoatPluginStatus failed_status(const Vm *vm, int status)
{
    return vm->exhausted                    ? BOAT_PLUGIN_BUDGET
        : vm->load_status != BOAT_PLUGIN_OK ? vm->load_status
        : status == LUA_ERRMEM              ? BOAT_PLUGIN_MEMORY
                                            : BOAT_PLUGIN_RUNTIME;
}

static BoatPluginStatus run(
    lua_State *L, Vm *vm, const char *source, size_t size, const char *chunk)
{
    BoatPluginDiagnostic *d = vm->diagnostic;
    const char *entry;
    size_t entry_size;
    if (!open_source(vm, source, size, chunk, &entry, &entry_size))
        return d->status;
    lua_pushcfunction(L, setup);
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        failure(d, BOAT_PLUGIN_MEMORY, chunk, "not enough memory to open the libraries");
        return d->status;
    }
    char name[24];
    text(name, sizeof(name), "=%s", chunk);
    lua_pushcfunction(L, handler);
    int status = luaL_loadbufferx(L, entry, entry_size, name, "t");
    if (status != LUA_OK) {
        failure(d, status == LUA_ERRMEM ? BOAT_PLUGIN_MEMORY : BOAT_PLUGIN_SYNTAX, chunk,
            lua_tostring(L, -1));
        return d->status;
    }
    lua_sethook(L, count, LUA_MASKCOUNT, BOAT_PLUGIN_HOOK_STEP);
    status = lua_pcall(L, 0, 1, -2);
    lua_sethook(L, NULL, 0, 0);
    if (status != LUA_OK) {
        failure(d, failed_status(vm, status), chunk, lua_tostring(L, -1));
        return d->status;
    }
    int result = lua_gettop(L);
    lua_pushcfunction(L,
        vm->race         ? decode_race
            : vm->free   ? decode_free
            : vm->course ? decode_course
            : vm->match  ? decode_match
                         : decode);
    lua_pushlightuserdata(L, vm);
    lua_pushvalue(L, result);
    status = lua_pcall(L, 2, 0, 0);
    if (status != LUA_OK) {
        failure(d, BOAT_PLUGIN_MEMORY, chunk, "not enough memory to decode the definition");
        return d->status;
    }
    if (vm->invalid) {
        text(d->file, sizeof(d->file), "%s", chunk);
        return d->status;
    }
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_lua_voyage(const char *source, size_t size, const char *chunk,
    const BoatPluginLimits *limits, BoatPluginVoyageData *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginVoyageData data = { 0 };
    Vm vm = { .limit = limits->memory_bytes,
        .budget = limits->instructions,
        .data = &data,
        .diagnostic = diagnostic };
    BoatPluginStatus status;
    lua_State *L = lua_newstate(allocate, &vm);
    if (!L) {
        failure(diagnostic, BOAT_PLUGIN_MEMORY, chunk, "not enough memory for a Lua state");
        status = BOAT_PLUGIN_MEMORY;
    } else {
        ++lua_states;
        status = run(L, &vm, source, size, chunk);
        lua_close(L);
    }
    diagnostic->cost = (BoatPluginCost) { .instructions = vm.instructions,
        .entry_instructions = vm.instructions,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live,
        .fields = vm.fields };
    if (status == BOAT_PLUGIN_OK)
        *out = data;
    return status;
}

BoatPluginStatus boat_plugin_lua_race(const char *source, size_t size, const char *chunk,
    const BoatPluginLimits *limits, BoatPluginRaceData *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginRaceData data = { 0 };
    Vm vm = { .limit = limits->memory_bytes,
        .budget = limits->instructions,
        .race = &data,
        .diagnostic = diagnostic };
    BoatPluginStatus status;
    lua_State *L = lua_newstate(allocate, &vm);
    if (!L) {
        failure(diagnostic, BOAT_PLUGIN_MEMORY, chunk, "not enough memory for a Lua state");
        status = BOAT_PLUGIN_MEMORY;
    } else {
        ++lua_states;
        status = run(L, &vm, source, size, chunk);
        lua_close(L);
    }
    diagnostic->cost = (BoatPluginCost) { .instructions = vm.instructions,
        .entry_instructions = vm.instructions,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live,
        .fields = vm.fields };
    if (status == BOAT_PLUGIN_OK)
        *out = data;
    return status;
}

BoatPluginStatus boat_plugin_lua_free(const char *source, size_t size, const char *chunk,
    const BoatPluginLimits *limits, BoatPluginFreeData *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginFreeData data = { 0 };
    Vm vm = { .limit = limits->memory_bytes,
        .budget = limits->instructions,
        .free = &data,
        .diagnostic = diagnostic };
    BoatPluginStatus status;
    lua_State *L = lua_newstate(allocate, &vm);
    if (!L) {
        failure(diagnostic, BOAT_PLUGIN_MEMORY, chunk, "not enough memory for a Lua state");
        status = BOAT_PLUGIN_MEMORY;
    } else {
        ++lua_states;
        status = run(L, &vm, source, size, chunk);
        lua_close(L);
    }
    diagnostic->cost = (BoatPluginCost) { .instructions = vm.instructions,
        .entry_instructions = vm.instructions,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live,
        .fields = vm.fields };
    if (status == BOAT_PLUGIN_OK)
        *out = data;
    else
        boat_cast_release(&data.cast);
    return status;
}

BoatPluginStatus boat_plugin_lua_course(const char *source, size_t size, const char *chunk,
    const BoatPluginLimits *limits, BoatPluginCourseData *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginCourseData data = { 0 };
    Vm vm = { .limit = limits->memory_bytes,
        .budget = limits->instructions,
        .course = &data,
        .diagnostic = diagnostic };
    BoatPluginStatus status;
    lua_State *L = lua_newstate(allocate, &vm);
    if (!L) {
        failure(diagnostic, BOAT_PLUGIN_MEMORY, chunk, "not enough memory for a Lua state");
        status = BOAT_PLUGIN_MEMORY;
    } else {
        ++lua_states;
        status = run(L, &vm, source, size, chunk);
        lua_close(L);
    }
    diagnostic->cost = (BoatPluginCost) { .instructions = vm.instructions,
        .entry_instructions = vm.instructions,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live,
        .fields = vm.fields };
    if (status == BOAT_PLUGIN_OK)
        *out = data;
    return status;
}

BoatPluginStatus boat_plugin_lua_match(const char *source, size_t size, const char *chunk,
    const BoatPluginLimits *limits, BoatPluginMatchData *out, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginMatchData data = { 0 };
    Vm vm = { .limit = limits->memory_bytes,
        .budget = limits->instructions,
        .match = &data,
        .diagnostic = diagnostic };
    BoatPluginStatus status;
    lua_State *L = lua_newstate(allocate, &vm);
    if (!L) {
        failure(diagnostic, BOAT_PLUGIN_MEMORY, chunk, "not enough memory for a Lua state");
        status = BOAT_PLUGIN_MEMORY;
    } else {
        ++lua_states;
        status = run(L, &vm, source, size, chunk);
        lua_close(L);
    }
    diagnostic->cost = (BoatPluginCost) { .instructions = vm.instructions,
        .entry_instructions = vm.instructions,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live,
        .fields = vm.fields };
    if (status == BOAT_PLUGIN_OK)
        *out = data;
    return status;
}

typedef struct {
    char *out;
    size_t capacity, size;
    bool truncated;
} Render;

static void render_put(Render *r, const char *text, size_t size)
{
    if (r->truncated)
        return;
    if (size >= r->capacity - r->size) {
        r->truncated = true;
        return;
    }
    memcpy(r->out + r->size, text, size);
    r->size += size;
}

static void render_text(Render *r, const char *text) { render_put(r, text, strlen(text)); }

static void render_string(Render *r, const char *text, size_t size)
{
    render_text(r, "\"");
    for (size_t i = 0; i < size && i < 96 && !r->truncated; ++i) {
        char escape[8], c = text[i];
        if (c == '"' || c == '\\') {
            escape[0] = '\\';
            escape[1] = c;
            render_put(r, escape, 2);
        } else if (c == '\n') {
            render_text(r, "\\n");
        } else if (c == '\r') {
            render_text(r, "\\r");
        } else if (c == '\t') {
            render_text(r, "\\t");
        } else if ((unsigned char)c < 32 || (unsigned char)c == 127) {
            snprintf(escape, sizeof(escape), "\\%03u", (unsigned char)c);
            render_text(r, escape);
        } else {
            render_put(r, &c, 1);
        }
    }
    if (size > 96 || r->truncated) {
        r->truncated = false;
        render_text(r, "...");
    }
    render_text(r, "\"");
}

static bool plain_key(const char *key)
{
    if (!((*key >= 'a' && *key <= 'z') || (*key >= 'A' && *key <= 'Z') || *key == '_'))
        return false;
    for (; *key; ++key)
        if (!((*key >= 'a' && *key <= 'z') || (*key >= 'A' && *key <= 'Z')
                || (*key >= '0' && *key <= '9') || *key == '_'))
            return false;
    return true;
}

static void render_value(lua_State *L, int index, int depth, Render *r)
{
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
    case LUA_TNIL:
        render_text(r, "nil");
        return;
    case LUA_TBOOLEAN:
        render_text(r, lua_toboolean(L, index) ? "true" : "false");
        return;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index)) {
            char number[32];
            snprintf(number, sizeof(number), "%lld", (long long)lua_tointeger(L, index));
            render_text(r, number);
        } else {
            char number[48];
            snprintf(number, sizeof(number), "%.14g", lua_tonumber(L, index));
            render_text(r, number);
        }
        return;
    case LUA_TSTRING: {
        size_t size;
        const char *text = lua_tolstring(L, index, &size);
        render_string(r, text, size);
        return;
    }
    case LUA_TFUNCTION:
        render_text(r, "<function>");
        return;
    case LUA_TUSERDATA:
        render_text(r, "<userdata>");
        return;
    case LUA_TTHREAD:
        render_text(r, "<thread>");
        return;
    case LUA_TTABLE:
        break;
    default:
        render_text(r, "<value>");
        return;
    }
    if (depth >= 4) {
        render_text(r, "{ ... }");
        return;
    }
    render_text(r, "{ ");
    unsigned entries = 0;
    bool more = false;
    lua_pushnil(L);
    while (lua_next(L, index)) {
        if (entries == 12) {
            more = true;
            lua_pop(L, 2);
            break;
        }
        if (entries++)
            render_text(r, ", ");
        int key = lua_absindex(L, -2), value = lua_absindex(L, -1);
        if (lua_type(L, key) == LUA_TSTRING) {
            const char *name = lua_tostring(L, key);
            if (plain_key(name)) {
                render_text(r, name);
            } else {
                render_text(r, "[");
                render_value(L, key, depth + 1, r);
                render_text(r, "]");
            }
        } else {
            render_text(r, "[");
            render_value(L, key, depth + 1, r);
            render_text(r, "]");
        }
        render_text(r, " = ");
        render_value(L, value, depth + 1, r);
        lua_pop(L, 1);
    }
    render_text(r, more ? ", ... }" : " }");
}

BoatPluginStatus boat_plugin_lua_query(const char *source, size_t size, const char *chunk,
    const char *expression, const BoatPluginLimits *limits, char *out, size_t capacity,
    BoatPluginDiagnostic *diagnostic)
{
    limits = limits ? limits : &boat_plugin_default_limits;
    *diagnostic = (BoatPluginDiagnostic) { 0 };
    out[0] = 0;
    Vm vm = {
        .limit = limits->memory_bytes, .budget = limits->instructions, .diagnostic = diagnostic
    };
    const char *entry;
    size_t entry_size;
    if (!open_source(&vm, source, size, "main.lua", &entry, &entry_size))
        return diagnostic->status;
    lua_State *L = lua_newstate(allocate, &vm);
    if (!L) {
        failure(diagnostic, BOAT_PLUGIN_MEMORY, chunk, "not enough memory for a Lua state");
        return BOAT_PLUGIN_MEMORY;
    }
    ++lua_states;
    BoatPluginStatus status = BOAT_PLUGIN_OK;
    lua_pushcfunction(L, setup);
    int lua_status = lua_pcall(L, 0, 0, 0);
    if (lua_status == LUA_OK)
        lua_status = luaL_loadbufferx(L, entry, entry_size, "=main.lua", "t");
    if (lua_status != LUA_OK)
        failure(diagnostic, lua_status == LUA_ERRMEM ? BOAT_PLUGIN_MEMORY : BOAT_PLUGIN_SYNTAX,
            "main.lua", lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string error");
    else {
        lua_sethook(L, count, LUA_MASKCOUNT, BOAT_PLUGIN_HOOK_STEP);
        lua_status = lua_pcall(L, 0, 1, 0);
        lua_sethook(L, NULL, 0, 0);
        if (lua_status != LUA_OK)
            failure(diagnostic, failed_status(&vm, lua_status), "main.lua",
                lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string error");
        else {
            lua_setglobal(L, "def");
            char text[BOAT_PLUGIN_QUERY_MAX + 8];
            snprintf(text, sizeof(text), "return %s", expression);
            int loaded = luaL_loadbufferx(L, text, strlen(text), "=console", "t");
            if (loaded != LUA_OK)
                failure(diagnostic, loaded == LUA_ERRMEM ? BOAT_PLUGIN_MEMORY : BOAT_PLUGIN_SYNTAX,
                    "console",
                    lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string error");
            else {
                vm.instructions = 0;
                vm.budget = BOAT_PLUGIN_CALLBACK_INSTRUCTIONS;
                lua_sethook(L, count, LUA_MASKCOUNT, BOAT_PLUGIN_HOOK_STEP);
                lua_status = lua_pcall(L, 0, 1, 0);
                lua_sethook(L, NULL, 0, 0);
                if (lua_status != LUA_OK)
                    failure(diagnostic, failed_status(&vm, lua_status), "console",
                        lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string error");
                else {
                    Render render = { .out = out, .capacity = capacity };
                    render_value(L, -1, 0, &render);
                    out[render.size] = 0;
                }
            }
        }
    }
    if (status == BOAT_PLUGIN_OK)
        status = diagnostic->status;
    diagnostic->cost = (BoatPluginCost) { .instructions = vm.instructions,
        .entry_instructions = vm.instructions,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live,
        .fields = vm.fields };
    lua_close(L);
    return status;
}

BoatPluginStatus boat_plugin_lua_transition(const char *source, size_t size,
    const BoatPluginLimits *limits, uint64_t callback_budget, int (*callback)(lua_State *),
    void *context, BoatPluginDiagnostic *diagnostic)
{
    Vm vm = {
        .limit = limits->memory_bytes, .budget = limits->instructions, .diagnostic = diagnostic
    };
    const char *entry;
    size_t entry_size;
    if (!open_source(&vm, source, size, "main.lua", &entry, &entry_size))
        return diagnostic->status;
    lua_State *L = lua_newstate(allocate, &vm);
    int status = LUA_ERRMEM;
    uint64_t entry_instructions = 0;
    bool callback_started = false;
    if (L) {
        ++lua_states;
        lua_pushcfunction(L, setup);
        status = lua_pcall(L, 0, 0, 0);
        if (status == LUA_OK)
            status = luaL_loadbufferx(L, entry, entry_size, "=main.lua", "t");
        if (status != LUA_OK)
            failure(diagnostic, status == LUA_ERRMEM ? BOAT_PLUGIN_MEMORY : BOAT_PLUGIN_SYNTAX,
                "main.lua",
                lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string Lua error");
        else {
            lua_sethook(L, count, LUA_MASKCOUNT, BOAT_PLUGIN_HOOK_STEP);
            status = lua_pcall(L, 0, 1, 0);
            entry_instructions = vm.instructions;
            if (status == LUA_OK) {
                callback_started = true;
                vm.instructions = 0;
                vm.budget = callback_budget < limits->instructions ? callback_budget
                                                                   : limits->instructions;
                // Reset the hook counter so each phase gets its own instruction allowance.
                lua_sethook(L, count, LUA_MASKCOUNT, BOAT_PLUGIN_HOOK_STEP);
                lua_pushcfunction(L, callback);
                lua_pushlightuserdata(L, context);
                lua_pushvalue(L, 1);
                status = lua_pcall(L, 2, 0, 0);
            }
            lua_sethook(L, NULL, 0, 0);
            if (status != LUA_OK)
                failure(diagnostic, failed_status(&vm, status), "main.lua",
                    lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string Lua error");
        }
        lua_close(L);
    } else
        failure(diagnostic, BOAT_PLUGIN_MEMORY, "main.lua", "not enough memory for a Lua state");
    diagnostic->cost = (BoatPluginCost) { .instructions
        = entry_instructions + (callback_started ? vm.instructions : 0),
        .entry_instructions = entry_instructions,
        .callback_instructions = callback_started ? vm.instructions : 0,
        .peak_bytes = vm.peak,
        .leaked_bytes = vm.live };
    return status == LUA_OK ? BOAT_PLUGIN_OK : diagnostic->status;
}
