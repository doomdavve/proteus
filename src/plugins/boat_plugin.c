#include "plugins/boat_plugin.h"

#include "core/boat_cargo.h"
#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/boat_route_path.h"
#include "core/boat_schedule.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_outer.h"
#include "core/waterfront_service.h"
#include "plugins/boat_plugin_decode.h"
#include "json/boat_json.h"

#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

const BoatPluginLimits boat_plugin_default_limits = {
    .manifest_bytes = BOAT_PLUGIN_MANIFEST_MAX,
    .source_bytes = BOAT_PLUGIN_SOURCE_MAX,
    .memory_bytes = 2u << 20,
    .instructions = 1000000,
};

// Authored bounds (docs/PLUGIN_API.md): coordinates and ranges in metres, speeds in m/s.
#define COORDINATE_MAX 20000.0
#define SHELTER_RADIUS_MAX 1000.0
#define ARRIVAL_SPEED_MAX 50.0
#define EXPOSURE_RADIUS_MAX 5000.0
#define EXPOSURE_HEIGHT_MAX 5.0
#define EXPOSURE_BUILD_MAX 600.0
#define TAU 6.283185307179586

const char *boat_plugin_status_name(BoatPluginStatus status)
{
    static const char *const names[]
        = { "ok", "limit", "io", "manifest", "syntax", "runtime", "memory", "budget", "schema" };
    return (unsigned)status < sizeof(names) / sizeof(names[0]) ? names[status] : "unknown";
}

static const char *const KIND_NAMES[] = { "none", "voyage", "free", "course", "race", "match" };

BoatPluginKind boat_plugin_kind_parse(const char *kind)
{
    for (unsigned i = BOAT_PLUGIN_KIND_VOYAGE; i <= BOAT_PLUGIN_KIND_MATCH; ++i)
        if (!strcmp(KIND_NAMES[i], kind))
            return (BoatPluginKind)i;
    return BOAT_PLUGIN_KIND_NONE;
}

const char *boat_plugin_kind_name(BoatPluginKind kind)
{
    return (unsigned)kind < sizeof(KIND_NAMES) / sizeof(KIND_NAMES[0]) ? KIND_NAMES[kind] : "none";
}

static BoatPluginStatus diagnose(BoatPluginDiagnostic *d, BoatPluginStatus status, const char *file,
    const char *field, const char *format, ...)
{
    if (!d)
        return status;
    d->status = status;
    d->line = 0;
    snprintf(d->file, sizeof(d->file), "%s", file);
    snprintf(d->field, sizeof(d->field), "%s", field);
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(d->message, sizeof(d->message), format, arguments);
    va_end(arguments);
    return status;
}

static const BoatPluginLimits *bounded(const BoatPluginLimits *limits)
{
    return limits ? limits : &boat_plugin_default_limits;
}

// Manifest ------------------------------------------------------------------------------------

static const char *const MANIFEST_KEYS[]
    = { "id", "name", "api", "kind", "entry", "location", "capabilities", "state_version" };
#define MANIFEST_KEY_COUNT (sizeof(MANIFEST_KEYS) / sizeof(MANIFEST_KEYS[0]))
// Optional members; absent means none.
static const char MANIFEST_MODULES[] = "modules";
static const char MANIFEST_ASSETS[] = "assets";
static const char MANIFEST_LANGUAGES[] = "languages";

static bool identifier(const char *id)
{
    if (!(*id >= 'a' && *id <= 'z'))
        return false;
    for (; *id; ++id)
        if (!((*id >= 'a' && *id <= 'z') || (*id >= '0' && *id <= '9') || strchr("._-", *id)))
            return false;
    return true;
}

// A plain file name in the package directory: no separators, no leading dot, no "..".
static bool plain_file(const char *name)
{
    return *name && *name != '.' && !strpbrk(name, "/\\:") && !strstr(name, "..");
}

bool boat_plugin_asset_path_valid(const char *path)
{
    if (!path)
        return false;
    size_t n = strlen(path);
    if (n < 6 || n > 36 || strcmp(path + n - 5, ".json") || !strcmp(path, "plugin.json"))
        return false;
    size_t stem = n - 5;
    if (stem > 31 || path[0] < 'a' || path[0] > 'z')
        return false;
    for (size_t i = 0; i < stem; ++i)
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

static bool sha256_hex_valid(const char *text)
{
    if (strlen(text) != 64)
        return false;
    for (unsigned i = 0; i < 64; ++i)
        if (!((text[i] >= '0' && text[i] <= '9') || (text[i] >= 'a' && text[i] <= 'f')))
            return false;
    return true;
}

static bool has_escaped_member(const char *json, const jsmntok_t *tokens, int count, int object,
    const char *file, const char *field, BoatPluginDiagnostic *d)
{
    for (int i = object + 1; i < boat_json_next(tokens, count, object);
        i = boat_json_next(tokens, count, i + 1)) {
        if (tokens[i].type == JSMN_STRING
            && memchr(json + tokens[i].start, '\\', (size_t)(tokens[i].end - tokens[i].start))) {
            diagnose(d, BOAT_PLUGIN_MANIFEST, file, field, "escaped member names are not allowed");
            return true;
        }
    }
    return false;
}

BoatPluginStatus boat_plugin_parse_manifest(const char *json, size_t size,
    const BoatPluginLimits *limits, BoatPluginManifest *out, BoatPluginDiagnostic *d)
{
    const char *file = "plugin.json";
    limits = bounded(limits);
    if (d)
        *d = (BoatPluginDiagnostic) { 0 };
    if (size > limits->manifest_bytes || size > BOAT_PLUGIN_MANIFEST_MAX)
        return diagnose(d, BOAT_PLUGIN_LIMIT, file, "", "is %zu bytes; the limit is %zu", size,
            limits->manifest_bytes < BOAT_PLUGIN_MANIFEST_MAX ? limits->manifest_bytes
                                                              : (size_t)BOAT_PLUGIN_MANIFEST_MAX);
    jsmntok_t tokens[128];
    int count = boat_json_parse(json, size, tokens, 128);
    if (count < 0)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "", "is not one well-formed JSON object");
    if (has_escaped_member(json, tokens, count, 0, file, "", d))
        return BOAT_PLUGIN_MANIFEST;
    // Every member is known and appears once.
    for (int i = 1; i < count; i = boat_json_next(tokens, count, i + 1)) {
        char key[32];
        if (!boat_json_text(json, &tokens[i], key, sizeof(key)))
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "", "has an unreadable field name");
        bool known = false;
        for (size_t k = 0; k < MANIFEST_KEY_COUNT; ++k)
            known |= !strcmp(key, MANIFEST_KEYS[k]);
        known |= !strcmp(key, MANIFEST_MODULES) || !strcmp(key, MANIFEST_ASSETS)
            || !strcmp(key, MANIFEST_LANGUAGES);
        if (!known)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, key, "is not a known field");
        if (boat_json_member(json, tokens, count, 0, key) == -2)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, key, "appears more than once");
    }
    int at[MANIFEST_KEY_COUNT];
    for (size_t k = 0; k < MANIFEST_KEY_COUNT; ++k)
        if ((at[k] = boat_json_member(json, tokens, count, 0, MANIFEST_KEYS[k])) < 0)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_KEYS[k], "is missing");
    BoatPluginManifest m = { 0 };
    int api, state;
    BoatPluginKind kind;
    if (!boat_json_text(json, &tokens[at[0]], m.id, sizeof(m.id)) || !identifier(m.id))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "id",
            "must be 1-63 characters of a-z, 0-9, '.', '_' or '-', starting with a letter");
    if (!boat_json_text(json, &tokens[at[1]], m.name, sizeof(m.name)))
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, file, "name", "must be 1-63 printable ASCII characters");
    if (!boat_json_int(json, &tokens[at[2]], &api) || api != BOAT_PLUGIN_API)
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, file, "api", "must be %d, the supported API", BOAT_PLUGIN_API);
    if (!boat_json_text(json, &tokens[at[3]], m.kind, sizeof(m.kind))
        || (kind = boat_plugin_kind_parse(m.kind)) == BOAT_PLUGIN_KIND_NONE)
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, file, "kind", "must be voyage, free, course, race or match");
    if (!boat_json_text(json, &tokens[at[4]], m.entry, sizeof(m.entry)) || !plain_file(m.entry)
        || strcmp(m.entry, "main.lua"))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "entry", "must be \"main.lua\"");
    if (!boat_json_text(json, &tokens[at[5]], m.location, sizeof(m.location)))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "location", "must be a string");
    bool known_location = !strcmp(m.location, "basin") || !strcmp(m.location, "outer");
    bool location_ok = kind == BOAT_PLUGIN_KIND_VOYAGE ? !strcmp(m.location, "outer")
        : kind == BOAT_PLUGIN_KIND_COURSE              ? !strcmp(m.location, "basin")
        : kind == BOAT_PLUGIN_KIND_RACE                ? !strcmp(m.location, "outer")
        : kind == BOAT_PLUGIN_KIND_MATCH ? known_location || !strcmp(m.location, "any")
                                         : known_location || !strcmp(m.location, "archipelago");
    if (!location_ok)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "location",
            "must be any, basin or outer for match; basin, outer or archipelago for free; outer "
            "for "
            "voyage, basin for course, outer for race");
    const char *grant = kind == BOAT_PLUGIN_KIND_VOYAGE ? "voyage.define"
        : kind == BOAT_PLUGIN_KIND_FREE                 ? "free.define"
        : kind == BOAT_PLUGIN_KIND_COURSE               ? "course.define"
        : kind == BOAT_PLUGIN_KIND_RACE                 ? "race.define"
                                                        : "match.define";
    const jsmntok_t *capabilities = &tokens[at[6]];
    unsigned maximum = kind == BOAT_PLUGIN_KIND_VOYAGE ? 6 : kind == BOAT_PLUGIN_KIND_FREE ? 5 : 4;
    if (capabilities->type != JSMN_ARRAY || capabilities->size < 1
        || capabilities->size > (int)maximum)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "capabilities",
            kind == BOAT_PLUGIN_KIND_VOYAGE ? "must contain voyage.define and optional grants"
                : kind == BOAT_PLUGIN_KIND_FREE
                ? "must contain free.define and optional scene/objective/music grants"
                : "must contain one kind grant and optional scene/music grants");
    char capability[32];
    if (!boat_json_text(json, &tokens[at[6] + 1], capability, sizeof(capability))
        || strcmp(capability, grant))
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, file, "capabilities[1]", "is not granted for this kind");
    // Canonical capability order: scene.define, objective.hud (voyage/free), objective.timers
    // (voyage, requires objective.hud), music.define, music.control (requires music.define).
    int order = 0;
    for (int i = 1; i < capabilities->size; ++i) {
        char path[32];
        snprintf(path, sizeof(path), "capabilities[%u]", i + 1);
        if (!boat_json_text(json, &tokens[at[6] + i + 1], capability, sizeof(capability)))
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path, "is not a string");
        if (!strcmp(capability, "scene.define") && order == 0) {
            m.scene = true;
            order = 1;
        } else if ((kind == BOAT_PLUGIN_KIND_VOYAGE || kind == BOAT_PLUGIN_KIND_FREE)
            && !strcmp(capability, "objective.hud") && order <= 1) {
            m.objective = true;
            order = 2;
        } else if (kind == BOAT_PLUGIN_KIND_VOYAGE && !strcmp(capability, "objective.timers")
            && order == 2) {
            m.timers = true;
            order = 3;
        } else if (kind == BOAT_PLUGIN_KIND_FREE && !strcmp(m.location, "archipelago")
            && !strcmp(capability, "objective.places") && order == 0) {
            m.objective = m.places = true;
            order = 2;
        } else if (!strcmp(capability, "music.define") && order <= 3) {
            m.music_define = true;
            m.music_version = BOAT_PLUGIN_MUSIC_VERSION;
            order = 4;
        } else if (!strcmp(capability, "music.control") && order == 4) {
            m.music_control = true;
            order = 5;
        } else
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path,
                "is not granted in canonical order for this kind");
    }
    // A generated world brings its own scene, and its places differ from world to world. A package
    // for them may only talk about places.
    if (!strcmp(m.location, "archipelago")
        && (m.scene || (m.objective && !m.places) || m.music_define || m.music_control))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, "capabilities",
            "archipelago currently supports free.define and objective.places only");
    if (!boat_json_int(json, &tokens[at[7]], &state) || state < 1 || state > 65535
        || (!m.objective && state != BOAT_PLUGIN_STATE_VERSION))
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, file, "state_version", "must be an integer in 1..65535");
    int modules = boat_json_member(json, tokens, count, 0, MANIFEST_MODULES);
    if (modules >= 0) {
        const jsmntok_t *list = &tokens[modules];
        if (list->type != JSMN_ARRAY || list->size > BOAT_PLUGIN_MODULES_MAX)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_MODULES,
                "must be an array of at most %d module names", BOAT_PLUGIN_MODULES_MAX);
        for (int i = 0; i < list->size; ++i) {
            char path[32];
            snprintf(path, sizeof(path), "modules[%d]", i + 1);
            char *name = m.modules[i];
            if (tokens[modules + i + 1].type != JSMN_STRING
                || !boat_json_text(json, &tokens[modules + i + 1], name, sizeof(m.modules[i]))
                || !boat_plugin_module_name_valid(name))
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path,
                    "must be 1-3 dot-separated names of a-z, 0-9 and '_', each starting with a "
                    "letter, in at most %d bytes",
                    BOAT_PLUGIN_MODULE_NAME_MAX);
            if (!strcmp(name, "main"))
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path,
                    "must not be \"main\", the entry's own name");
            for (int j = 0; j < i; ++j)
                if (!strcmp(m.modules[j], name))
                    return diagnose(
                        d, BOAT_PLUGIN_MANIFEST, file, path, "repeats modules[%d]", j + 1);
            m.module_count = (unsigned)i + 1;
        }
    }
    int languages = boat_json_member(json, tokens, count, 0, MANIFEST_LANGUAGES);
    if (languages >= 0) {
        const jsmntok_t *list = &tokens[languages];
        if (!m.places)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_LANGUAGES,
                "requires the objective.places capability");
        if (list->type != JSMN_ARRAY || list->size < 1 || list->size > BOAT_PLUGIN_LANGUAGES_MAX)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_LANGUAGES,
                "must be an array of 1 to %d languages", BOAT_PLUGIN_LANGUAGES_MAX);
        for (int i = 0; i < list->size; ++i) {
            char path[32];
            snprintf(path, sizeof(path), "languages[%d]", i + 1);
            char *code = m.languages[i];
            if (tokens[languages + i + 1].type != JSMN_STRING
                || !boat_json_text(json, &tokens[languages + i + 1], code, sizeof(m.languages[i]))
                || code[0] < 'a' || code[0] > 'z' || code[1] < 'a' || code[1] > 'z')
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path,
                    "must be two small letters, such as \"en\"");
            for (int j = 0; j < i; ++j)
                if (!strcmp(m.languages[j], code))
                    return diagnose(
                        d, BOAT_PLUGIN_MANIFEST, file, path, "repeats languages[%d]", j + 1);
            m.language_count = (unsigned)i + 1;
        }
    }
    int assets = boat_json_member(json, tokens, count, 0, MANIFEST_ASSETS);
    if (assets >= 0 && !m.music_define)
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_ASSETS, "requires the music.define capability");
    if (assets < 0 && m.music_define)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_ASSETS,
            "is required when music.define is granted");
    if (assets >= 0) {
        static const char *const asset_keys[] = { "id", "path", "format", "bytes", "sha256" };
        const jsmntok_t *list = &tokens[assets];
        if (list->type != JSMN_ARRAY || list->size < 1 || list->size > BOAT_PLUGIN_ASSETS_MAX)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, file, MANIFEST_ASSETS,
                "must be a non-empty array of at most %d asset", BOAT_PLUGIN_ASSETS_MAX);
        int item = assets + 1;
        for (int i = 0; i < list->size; ++i, item = boat_json_next(tokens, count, item)) {
            char path[32];
            snprintf(path, sizeof(path), "assets[%d]", i + 1);
            if (tokens[item].type != JSMN_OBJECT)
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path, "must be an object");
            if (has_escaped_member(json, tokens, count, item, file, path, d))
                return BOAT_PLUGIN_MANIFEST;
            for (int k = item + 1; k < boat_json_next(tokens, count, item);
                k = boat_json_next(tokens, count, k + 1)) {
                char key[32];
                if (!boat_json_text(json, &tokens[k], key, sizeof(key)))
                    return diagnose(d, BOAT_PLUGIN_MANIFEST, file, path, "has an unreadable key");
                bool known = false;
                for (size_t ak = 0; ak < sizeof(asset_keys) / sizeof(asset_keys[0]); ++ak)
                    known |= !strcmp(key, asset_keys[ak]);
                if (!known)
                    return diagnose(
                        d, BOAT_PLUGIN_MANIFEST, file, path, "contains unknown field \"%s\"", key);
                if (boat_json_member(json, tokens, count, item, key) == -2)
                    return diagnose(
                        d, BOAT_PLUGIN_MANIFEST, file, path, "repeats field \"%s\"", key);
            }
            int field_at[5];
            for (size_t ak = 0; ak < sizeof(asset_keys) / sizeof(asset_keys[0]); ++ak)
                if ((field_at[ak] = boat_json_member(json, tokens, count, item, asset_keys[ak]))
                    < 0) {
                    char field_path[48];
                    snprintf(field_path, sizeof(field_path), "%s.%s", path, asset_keys[ak]);
                    return diagnose(d, BOAT_PLUGIN_MANIFEST, file, field_path, "is missing");
                }
            BoatPluginAsset asset = { 0 };
            char field_path[48];
            snprintf(field_path, sizeof(field_path), "%s.id", path);
            if (!boat_json_text(json, &tokens[field_at[0]], asset.id, sizeof(asset.id))
                || !identifier(asset.id))
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, field_path,
                    "must be 1-31 characters of a-z, 0-9, '.', '_' or '-', starting with a letter");
            snprintf(field_path, sizeof(field_path), "%s.path", path);
            if (!boat_json_text(json, &tokens[field_at[1]], asset.path, sizeof(asset.path))
                || !boat_plugin_asset_path_valid(asset.path))
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, field_path,
                    "must match [a-z][a-z0-9_-]{0,30}.json without reserved stems");
            snprintf(field_path, sizeof(field_path), "%s.format", path);
            if (!boat_json_text(json, &tokens[field_at[2]], asset.format, sizeof(asset.format))
                || strcmp(asset.format, BOAT_PLUGIN_ASSET_FORMAT))
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, field_path, "must be \"%s\"",
                    BOAT_PLUGIN_ASSET_FORMAT);
            snprintf(field_path, sizeof(field_path), "%s.bytes", path);
            int bytes = 0;
            if (!boat_json_int(json, &tokens[field_at[3]], &bytes) || bytes < 1
                || bytes > BOAT_PLUGIN_ASSET_BYTES_MAX)
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, field_path,
                    "must be an integer in 1..%d", BOAT_PLUGIN_ASSET_BYTES_MAX);
            asset.bytes = (unsigned)bytes;
            snprintf(field_path, sizeof(field_path), "%s.sha256", path);
            if (!boat_json_text(json, &tokens[field_at[4]], asset.sha256, sizeof(asset.sha256))
                || !sha256_hex_valid(asset.sha256))
                return diagnose(d, BOAT_PLUGIN_MANIFEST, file, field_path,
                    "must be 64 lowercase hexadecimal characters");
            for (int j = 0; j < i; ++j) {
                if (!strcmp(m.assets[j].id, asset.id))
                    return diagnose(
                        d, BOAT_PLUGIN_MANIFEST, file, path, "repeats assets[%d].id", j + 1);
                if (!strcmp(m.assets[j].path, asset.path))
                    return diagnose(
                        d, BOAT_PLUGIN_MANIFEST, file, path, "repeats assets[%d].path", j + 1);
            }
            m.assets[i] = asset;
            m.asset_count = (unsigned)i + 1;
        }
    }
    m.api = (unsigned)api;
    m.state_version = (unsigned)state;
    *out = m;
    return BOAT_PLUGIN_OK;
}

// Voyage ---------------------------------------------------------------------------------------

typedef struct {
    BoatPluginDiagnostic *diagnostic;
    const char *file;
} Check;

static bool finite_in(
    Check *c, const char *path, double value, double low, double high, const char *units)
{
    if (isfinite(value) && value >= low && value <= high)
        return true;
    if (!isfinite(value))
        diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, path, "must be a finite number");
    else
        diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, path,
            "is %g; it must be from %g to %g %s", value, low, high, units);
    return false;
}

static bool coordinates(Check *c, const char *path, double x, double z)
{
    char at[64];
    snprintf(at, sizeof(at), "%s.x", path);
    if (!finite_in(c, at, x, -COORDINATE_MAX, COORDINATE_MAX, "m"))
        return false;
    snprintf(at, sizeof(at), "%s.z", path);
    return finite_in(c, at, z, -COORDINATE_MAX, COORDINATE_MAX, "m");
}

static bool shelter_name(const char *name)
{
    size_t n = strlen(name);
    if (name[0] == ' ' || name[n - 1] == ' ')
        return false;
    for (; *name; ++name)
        if (!((*name >= 'A' && *name <= 'Z') || (*name >= '0' && *name <= '9')
                || strchr(" .-'", *name)))
            return false;
    return true;
}

// A tour caption: the HUD font's printable ASCII without quotes or backslashes.
static bool caption_text(const char *text)
{
    size_t n = strlen(text);
    if (text[0] == ' ' || text[n - 1] == ' ')
        return false;
    for (; *text; ++text)
        if (*text < ' ' || *text > '~' || strchr("\"\\`", *text))
            return false;
    return true;
}

static bool validate(Check *c, const BoatPluginVoyageData *v)
{
    char at[64];
    unsigned last = v->shelter_count - 1;
    const char *list = v->tour ? "tour.stops" : "voyage.shelters";
    const char *root = v->tour ? "tour" : "voyage";
    for (unsigned i = 0; i < v->shelter_count; ++i) {
        const BoatPluginShelterData *s = &v->shelters[i];
        char path[48];
        snprintf(path, sizeof(path), "%s[%u]", list, i + 1);
        snprintf(at, sizeof(at), "%s.id", path);
        if (!identifier(s->id) || strchr(s->id, '.') || strchr(s->id, '-')) {
            diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at,
                "must be a-z, 0-9 or '_', starting with a letter");
            return false;
        }
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(s->id, v->shelters[j].id)) {
                diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at, "repeats %s[%u].id \"%s\"",
                    list, j + 1, s->id);
                return false;
            }
        snprintf(at, sizeof(at), "%s.name", path);
        if (!shelter_name(s->name)) {
            diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at,
                "must be upper-case A-Z, 0-9, space, '.', '-' or ''' for the HUD font");
            return false;
        }
        snprintf(at, sizeof(at), "%s.caption", path);
        if (v->tour && !caption_text(s->caption)) {
            diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at,
                "must be printable ASCII without quotes or backslashes, trimmed");
            return false;
        }
        if (!coordinates(c, path, s->x, s->z))
            return false;
        snprintf(at, sizeof(at), "%s.heading", path);
        if (!finite_in(c, at, s->heading, -TAU, TAU, "radians"))
            return false;
        snprintf(at, sizeof(at), "%s.radius", path);
        if (i == last ? s->radius != 0 : !(s->radius > 0)) {
            diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at,
                i == last ? (v->tour ? "must be 0: the last stop is reached only by arriving"
                                     : "must be 0: the destination's shelter is reached only by "
                                       "arriving")
                          : "must be greater than 0");
            return false;
        }
        if (!finite_in(c, at, s->radius, 0, SHELTER_RADIUS_MAX, "m"))
            return false;
    }
    char arrival[32], part[48];
    snprintf(arrival, sizeof(arrival), "%s.arrival", root);
    snprintf(part, sizeof(part), "%s.radius", arrival);
    if (!coordinates(c, arrival, v->arrival.x, v->arrival.z)
        || !finite_in(c, part, v->arrival.radius, 1, SHELTER_RADIUS_MAX, "m"))
        return false;
    snprintf(part, sizeof(part), "%s.max_speed", arrival);
    if (!finite_in(c, part, v->arrival.max_speed, 0.5, ARRIVAL_SPEED_MAX, "m/s"))
        return false;
    const BoatPluginShelterData *end = &v->shelters[last];
    if (hypot(end->x - v->arrival.x, end->z - v->arrival.z) > v->arrival.radius) {
        snprintf(at, sizeof(at), "%s[%u]", list, last + 1);
        diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at,
            "is the destination's and must lie inside %s", arrival);
        return false;
    }
    if (v->tour)
        return true; // Calm water: the decoder supplies no exposure.
    if (!coordinates(c, "voyage.exposure", v->exposure.x, v->exposure.z)
        || !finite_in(c, "voyage.exposure.radius", v->exposure.radius, 0, EXPOSURE_RADIUS_MAX, "m")
        || !finite_in(c, "voyage.exposure.height", v->exposure.height, 0, EXPOSURE_HEIGHT_MAX, "m")
        || !finite_in(c, "voyage.exposure.build", v->exposure.build, 0, EXPOSURE_BUILD_MAX, "s")
        || !finite_in(c, "voyage.exposed_fraction", v->exposed_fraction, 0.05, 1, "")
        || !finite_in(c, "voyage.weather_range", v->weather_range, 0, COORDINATE_MAX, "m"))
        return false;
    // Recovery must not place the boat in the exposed water.
    double exposed = v->exposure.radius * v->exposed_fraction;
    for (unsigned i = 0; i < v->shelter_count; ++i)
        if (hypot(v->shelters[i].x - v->exposure.x, v->shelters[i].z - v->exposure.z) < exposed) {
            snprintf(at, sizeof(at), "voyage.shelters[%u]", i + 1);
            diagnose(c->diagnostic, BOAT_PLUGIN_SCHEMA, c->file, at,
                "lies inside the exposed water, %.0f m from its centre", exposed);
            return false;
        }
    return true;
}

static void bind(BoatPluginVoyage *voyage)
{
    for (unsigned i = 0; i < BOAT_VOYAGE_SHELTERS; ++i) {
        bool used = i < voyage->route.shelter_count;
        voyage->route.shelters[i].name = used ? voyage->shelter_names[i] : NULL;
        voyage->route.shelters[i].caption
            = used && voyage->route.ordered ? voyage->shelter_captions[i] : NULL;
    }
}

void boat_plugin_voyage_copy(BoatPluginVoyage *destination, const BoatPluginVoyage *source)
{
    if (destination == source)
        return;
    *destination = *source;
    bind(destination);
}

static void fold(uint64_t *hash, const void *bytes, size_t size)
{
    const unsigned char *p = bytes;
    for (size_t i = 0; i < size; ++i) {
        *hash ^= p[i];
        *hash *= 1099511628211ull;
    }
}

static void value(uint64_t *hash, const char *name, float number)
{
    fold(hash, name, strlen(name));
    uint32_t bits;
    memcpy(&bits, &number, sizeof(bits));
    unsigned char bytes[4] = { (unsigned char)bits, (unsigned char)(bits >> 8),
        (unsigned char)(bits >> 16), (unsigned char)(bits >> 24) };
    fold(hash, bytes, sizeof(bytes));
}

uint64_t boat_plugin_route_digest(const BoatVoyageRoute *route)
{
    uint64_t hash = 14695981039346656037ull;
    unsigned char count = (unsigned char)route->shelter_count;
    fold(&hash, "shelters", 8);
    fold(&hash, &count, 1);
    for (unsigned i = 0; i < route->shelter_count; ++i) {
        const BoatVoyageShelter *s = &route->shelters[i];
        fold(&hash, "name", 4);
        fold(&hash, s->name, strlen(s->name) + 1);
        value(&hash, "x", s->position.x);
        value(&hash, "z", s->position.y);
        value(&hash, "heading", s->heading);
        value(&hash, "radius", s->radius);
    }
    value(&hash, "arrival.x", route->arrival_centre.x);
    value(&hash, "arrival.z", route->arrival_centre.y);
    value(&hash, "arrival.radius", route->arrival_radius);
    value(&hash, "arrival.speed", route->arrival_speed);
    value(&hash, "exposure.x", route->exposure.centre.x);
    value(&hash, "exposure.z", route->exposure.centre.y);
    value(&hash, "exposure.velocity.x", route->exposure.velocity.x);
    value(&hash, "exposure.velocity.z", route->exposure.velocity.y);
    value(&hash, "exposure.radius", route->exposure.radius);
    value(&hash, "exposure.height", route->exposure.height);
    value(&hash, "exposure.started", (float)route->exposure.started);
    value(&hash, "exposure.build", route->exposure.build);
    value(&hash, "exposed_fraction", route->exposed_fraction);
    value(&hash, "weather_range", route->weather_range);
    if (route->ordered) {
        // Tours only, so destination voyages keep their digests.
        fold(&hash, "tour", 4);
        for (unsigned i = 0; i < route->shelter_count; ++i)
            fold(&hash, route->shelters[i].caption, strlen(route->shelters[i].caption) + 1);
    }
    return hash;
}

BoatPluginStatus boat_plugin_decode_voyage(const BoatPluginManifest *manifest,
    const BoatPluginVoyageData *data, BoatPluginVoyage *out, BoatPluginDiagnostic *d)
{
    if (data->tour
            ? data->shelter_count < 3 || data->shelter_count > BOAT_VOYAGE_SHELTERS
            : data->shelter_count < 2 || data->shelter_count > BOAT_VOYAGE_DESTINATION_SHELTERS)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry,
            data->tour ? "tour.stops" : "voyage.shelters",
            data->tour ? "requires 3..%d stops" : "requires 2..%d shelters",
            data->tour ? BOAT_VOYAGE_SHELTERS : BOAT_VOYAGE_DESTINATION_SHELTERS);
    if (data->callbacks != manifest->objective)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "init/update",
            "callbacks require objective.hud and that capability requires both callbacks");
    if (data->has_scene && !manifest->scene)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene",
            "requires the scene.define capability");
    if (boat_plugin_take_music(manifest, data->has_music, d) != BOAT_PLUGIN_OK)
        return d->status;
    if (data->has_scene && data->scene.version != BOAT_SCENE_VERSION)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene.version",
            "must be %d, the supported scene schema", BOAT_SCENE_VERSION);
    if (data->has_scene && data->scene.work_present)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene.work",
            "is only supported by free packages");
    Check check = { d, manifest->entry };
    if (!validate(&check, data))
        return BOAT_PLUGIN_SCHEMA;

    BoatPluginVoyage candidate = { .manifest = *manifest, .migrates = data->migrates };
    if (data->has_scene) {
        candidate.has_scene = true;
        candidate.scene = data->scene;
        BoatSceneDiagnostic scene;
        if (!boat_scene_validate(&candidate.scene, &scene))
            return diagnose(
                d, BOAT_PLUGIN_SCHEMA, manifest->entry, scene.field, "%s", scene.message);
        candidate.scene_digest = boat_scene_digest(&candidate.scene);
    }
    BoatVoyageRoute *route = &candidate.route;
    route->shelter_count = data->shelter_count;
    route->ordered = data->tour;
    for (unsigned i = 0; i < data->shelter_count; ++i) {
        const BoatPluginShelterData *s = &data->shelters[i];
        memcpy(candidate.shelter_ids[i], s->id, sizeof(s->id));
        memcpy(candidate.shelter_names[i], s->name, sizeof(s->name));
        if (data->tour)
            memcpy(candidate.shelter_captions[i], s->caption, sizeof(s->caption));
        route->shelters[i].position = (BoatVec2) { (float)s->x, (float)s->z };
        route->shelters[i].heading = (float)s->heading;
        route->shelters[i].radius = (float)s->radius;
    }
    bind(&candidate);
    route->arrival_centre = (BoatVec2) { (float)data->arrival.x, (float)data->arrival.z };
    route->arrival_radius = (float)data->arrival.radius;
    route->arrival_speed = (float)data->arrival.max_speed;
    // Stationary rough water; the voyage sets STARTED.
    route->exposure = (BoatStorm) { .centre = { (float)data->exposure.x, (float)data->exposure.z },
        .radius = (float)data->exposure.radius,
        .height = (float)data->exposure.height,
        .build = (float)data->exposure.build };
    route->exposed_fraction = (float)data->exposed_fraction;
    route->weather_range = (float)data->weather_range;
    candidate.digest = boat_plugin_route_digest(route);
    boat_plugin_voyage_copy(out, &candidate);
    BoatPluginCost cost = d->cost;
    *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK, .cost = cost };
    return BOAT_PLUGIN_OK;
}

// Staging -------------------------------------------------------------------------------------

static bool same_point(BoatVec2 a, BoatVec2 b) { return a.x == b.x && a.y == b.y; }

// Authored berth geometry is checked on the compiled map. The margins match the native contact
// envelope (0.45 m lateral/0.9 m longitudinal) and add a small map-water margin.
static void berth_box(const BoatSceneBerth *b, BoatModelSpec spec, BoatVec2 *length, BoatVec2 *beam,
    BoatVec2 *centre, float *half_length, float *half_beam)
{
    *length = (BoatVec2) { sinf(b->heading), -cosf(b->heading) };
    *beam = (BoatVec2) { cosf(b->heading), sinf(b->heading) };
    *centre = (BoatVec2) { b->x, b->z };
    *half_length = spec.length * .5f + .9f;
    *half_beam = spec.beam * .5f + .45f;
}

static bool box_water(const BoatMap *map, BoatVec2 centre, BoatVec2 length, BoatVec2 beam,
    float half_length, float half_beam, float clearance)
{
    for (int end = -1; end <= 1; ++end)
        for (int side = -1; side <= 1; ++side) {
            BoatVec2 p = { centre.x + length.x * end * half_length + beam.x * side * half_beam,
                centre.y + length.y * end * half_length + beam.y * side * half_beam };
            if (!boat_map_water(map, p, clearance))
                return false;
        }
    return true;
}

static float box_extent(
    BoatVec2 axis, BoatVec2 length, BoatVec2 beam, float half_length, float half_beam)
{
    return half_length * fabsf(axis.x * length.x + axis.y * length.y)
        + half_beam * fabsf(axis.x * beam.x + axis.y * beam.y);
}

static bool box_overlap(BoatVec2 a, BoatVec2 al, BoatVec2 ab, float ahl, float ahb, BoatVec2 b,
    BoatVec2 bl, BoatVec2 bb, float bhl, float bhb, float margin)
{
    const BoatVec2 axes[] = { al, ab, bl, bb };
    BoatVec2 delta = { b.x - a.x, b.y - a.y };
    for (int i = 0; i < 4; ++i) {
        float reach = box_extent(axes[i], al, ab, ahl, ahb) + box_extent(axes[i], bl, bb, bhl, bhb)
            + margin;
        if (fabsf(delta.x * axes[i].x + delta.y * axes[i].y) > reach)
            return false;
    }
    return true;
}

static bool box_contains(BoatVec2 centre, BoatVec2 length, BoatVec2 beam, float half_length,
    float half_beam, BoatVec2 point, float margin)
{
    BoatVec2 delta = { point.x - centre.x, point.y - centre.y };
    return fabsf(delta.x * length.x + delta.y * length.y) < half_length + margin
        && fabsf(delta.x * beam.x + delta.y * beam.y) < half_beam + margin;
}

static bool circle_box_overlap(BoatVec2 point, double radius, BoatVec2 centre, BoatVec2 length,
    BoatVec2 beam, float half_length, float half_beam)
{
    double x = (double)point.x - centre.x, z = (double)point.y - centre.y;
    double along = fmax(fabs(x * length.x + z * length.y) - half_length, 0);
    double across = fmax(fabs(x * beam.x + z * beam.y) - half_beam, 0);
    return hypot(along, across) <= radius;
}

static void module_box(const BoatSceneModule *m, BoatVec2 *length, BoatVec2 *beam, BoatVec2 *centre,
    float *half_length, float *half_beam)
{
    WaterfrontModuleSpec spec = (WaterfrontModuleSpec) { m->length, m->width, m->deck_height };
    *length = (BoatVec2) { sinf(m->heading), -cosf(m->heading) };
    *beam = (BoatVec2) { cosf(m->heading), sinf(m->heading) };
    *centre = (BoatVec2) { m->x, m->z };
    *half_length = spec.length * .5f;
    *half_beam = spec.beam * .5f;
}

static bool module_surface(const BoatMap *map, const BoatSceneModule *m)
{
    bool water = m->kind != BOAT_SCENE_MODULE_QUAY;
    if (boat_map_water(map, (BoatVec2) { m->x, m->z }, 0) != water)
        return false;
    float c = cosf(m->heading), s = sinf(m->heading);
    const BoatVec3 *vertices = map->description->mesh->vertices;
    for (size_t i = 0; i < map->shore_count; ++i) {
        BoatVec2 edge[2];
        unsigned indices[2] = { map->shore[i].a, map->shore[i].b };
        for (unsigned j = 0; j < 2; ++j) {
            float dx = -vertices[indices[j]].x - m->x;
            float dz = vertices[indices[j]].z - m->z;
            edge[j] = (BoatVec2) { dx * c + dz * s, -dx * s + dz * c };
        }
        if (boat_map_polygon_near_rect(edge, 2, (BoatVec2) { -m->width * .5f, -m->length * .5f },
                (BoatVec2) { m->width * .5f, m->length * .5f }, .05f))
            return false;
    }
    return true;
}

static BoatPluginStatus check_scene_modules(const BoatSceneDefinition *scene, const char *entry,
    const BoatVoyageRoute *route, const BoatWorldDefinition *location, const BoatMap *map,
    BoatPluginDiagnostic *d)
{
    BoatVec2 centre[BOAT_SCENE_MODULES], length[BOAT_SCENE_MODULES], beam[BOAT_SCENE_MODULES];
    float half_length[BOAT_SCENE_MODULES], half_beam[BOAT_SCENE_MODULES];
    bool solid[BOAT_SCENE_MODULES] = { false };
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        char path[32];
        snprintf(path, sizeof(path), "scene.marina.modules[%u]", i + 1);
        if (m->kind == BOAT_SCENE_MODULE_GANGWAY) {
            const BoatSceneModule *target = boat_scene_find_module(scene, m->attaches);
            if (!target)
                return diagnose(
                    d, BOAT_PLUGIN_SCHEMA, entry, path, "attaches to a missing pontoon");
            BoatVec2 landing = { target->x + target->width * .5f * cosf(target->heading),
                target->z + target->width * .5f * sinf(target->heading) };
            float span = hypotf(m->anchor_x - landing.x, m->anchor_z - landing.y);
            if (span < BOAT_SCENE_GANGWAY_MIN_LENGTH || span > BOAT_SCENE_GANGWAY_MAX_LENGTH
                || fabsf(span - m->length) > .05f)
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "gangway span %.1f m is outside 2..20 m", span);
            if (boat_map_water(map, (BoatVec2) { m->anchor_x, m->anchor_z }, 0))
                return diagnose(
                    d, BOAT_PLUGIN_SCHEMA, entry, path, "gangway shore anchor is not land");
            if (!boat_map_water(map, landing, 0))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path, "gangway landing is not water");
            BoatVec2 delta = { m->anchor_x - landing.x, m->anchor_z - landing.y };
            if (fabsf(delta.x * -sinf(target->heading) + delta.y * cosf(target->heading)) > .01f
                || delta.x * cosf(target->heading) + delta.y * sinf(target->heading) <= 0)
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "gangway must approach perpendicular to the target's shore-side edge");
            centre[i]
                = (BoatVec2) { (m->anchor_x + landing.x) * .5f, (m->anchor_z + landing.y) * .5f };
            length[i] = (BoatVec2) { delta.x / span, delta.y / span };
            beam[i] = (BoatVec2) { -length[i].y, length[i].x };
            half_length[i] = span * .5f;
            half_beam[i] = m->width * .5f;
        } else
            module_box(m, &length[i], &beam[i], &centre[i], &half_length[i], &half_beam[i]);
        solid[i] = true;
        if (box_contains(
                centre[i], length[i], beam[i], half_length[i], half_beam[i], location->spawn, 4))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path, "blocks spawn and restart");
        for (unsigned j = 0; route && j < route->shelter_count; ++j)
            if (box_contains(centre[i], length[i], beam[i], half_length[i], half_beam[i],
                    route->shelters[j].position, 4))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path, "blocks a recovery shelter");
        if (scene->entrance_present
            && box_contains(centre[i], length[i], beam[i], half_length[i], half_beam[i],
                (BoatVec2) { scene->entrance_x, scene->entrance_z }, scene->entrance_width * .5f))
            return diagnose(
                d, BOAT_PLUGIN_SCHEMA, entry, path, "blocks the declared marina entrance");
        if (m->kind != BOAT_SCENE_MODULE_GANGWAY && !module_surface(map, m))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "module footprint crosses shore or lacks its required land/water support");
        if (m->kind == BOAT_SCENE_MODULE_QUAY) {
            // Outer terrain is the same compiled bilinear lattice used by presentation.
            // Require a 30 cm cap above every sampled support point; shore coverage is exact.
            unsigned rows = (unsigned)ceilf(m->length * 2), columns = (unsigned)ceilf(m->width * 2);
            for (unsigned row = 0; row <= rows; ++row)
                for (unsigned col = 0; col <= columns; ++col) {
                    float u = m->length * ((float)row / rows - .5f);
                    float v = m->width * ((float)col / columns - .5f);
                    float x = m->x + length[i].x * u + beam[i].x * v;
                    float z = m->z + length[i].y * u + beam[i].y * v;
                    float ground = location->id == BOAT_LOCATION_OUTER
                        ? waterfront_outer_ground(-x, z)
                        : 3.5f;
                    if (ground + .3f > m->deck_height + .001f)
                        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                            "deck must clear its land support by at least .3 m");
                }
        }
        for (unsigned b = 0; b < scene->berth_count; ++b) {
            const BoatSceneBerth *berth = &scene->berths[b];
            BoatModelSpec spec = boat_scene_berth_resolve(berth);
            BoatVec2 bc, bl, bb;
            float bhl, bhb;
            berth_box(berth, spec, &bl, &bb, &bc, &bhl, &bhb);
            if (box_overlap(centre[i], length[i], beam[i], half_length[i], half_beam[i], bc, bl, bb,
                    bhl, bhb, .3f))
                return diagnose(
                    d, BOAT_PLUGIN_SCHEMA, entry, path, "overlaps scene.marina.berths[%u]", b + 1);
        }
    }
    for (unsigned b = 0; b < scene->berth_count; ++b) {
        const BoatSceneBerth *berth = &scene->berths[b];
        if (berth->mooring != BOAT_SCENE_MOORING_PONTOON)
            continue;
        float best = INFINITY;
        for (unsigned i = 0; i < scene->module_count; ++i) {
            const BoatSceneModule *m = &scene->modules[i];
            if (m->kind == BOAT_SCENE_MODULE_GANGWAY || m->kind == BOAT_SCENE_MODULE_QUAY)
                continue;
            best = fminf(best, boat_scene_module_distance(m, berth->x, berth->z));
        }
        if (best > 20) {
            char path[32];
            snprintf(path, sizeof(path), "scene.marina.berths[%u]", b + 1);
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "mooring is pontoon but no authored pontoon is within rope reach");
        }
    }
    for (unsigned i = 0; i < scene->module_count; ++i)
        for (unsigned j = i + 1; j < scene->module_count; ++j) {
            if (!solid[i] || !solid[j])
                continue;
            char path[32];
            snprintf(path, sizeof(path), "scene.marina.modules[%u]", j + 1);
            bool joined = !strcmp(scene->modules[j].attaches, scene->modules[i].id)
                || !strcmp(scene->modules[i].attaches, scene->modules[j].id);
            bool near = box_overlap(centre[i], length[i], beam[i], half_length[i], half_beam[i],
                centre[j], length[j], beam[j], half_length[j], half_beam[j], .02f);
            bool penetrates = box_overlap(centre[i], length[i], beam[i], half_length[i],
                half_beam[i], centre[j], length[j], beam[j], half_length[j], half_beam[j], -.02f);
            if (joined && !near)
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "attachment must meet its parent's boundary");
            if (penetrates || (near && !joined))
                return diagnose(
                    d, BOAT_PLUGIN_SCHEMA, entry, path, "overlaps scene.marina.modules[%u]", i + 1);
        }
    return BOAT_PLUGIN_OK;
}

#define OPEN_PATH_SAMPLE_TICKS 12
#define OPEN_PATH_SAMPLE_BUDGET 1800 // ceil(ticks / 12): three minutes at 120 Hz.
#define OPEN_PATH_TRAFFIC_BUDGET 200000

static bool traffic_speed_bound(const WaterfrontRouteActor *a, double *speed);

// A POINTS route has <=64 geometric pieces and <=8 stops. Reserve gamma_128
// for positive length/duration accumulation, quotient and float dwell conversion:
// gamma_n = n*epsilon/(1-n*epsilon). Convert the relative timing allowance to
// distance with the speed bound, in addition to the validator's .02 s mismatch.
// The 1.1 m minimum and .1 m absolute reserve cover bounded local coordinate,
// join and libm rounding on the supported float builds; no bitwise repeat is claimed.
static double traffic_wrap_margin(const WaterfrontRouteActor *actor, double speed)
{
    double relative = 128 * FLT_EPSILON / (1 - 128 * FLT_EPSILON);
    return fmax(1.1, (.02 + relative * actor->period) * speed + .1);
}

// Only POINTS wraps time itself by the declared period. The older ellipse/circuit
// evaluators wrap an angle/distance product; rounding their period would invent a repeat
// contract. Require an exact tick representation, never a nearest-tick approximation.
static bool traffic_repeat_ticks(const WaterfrontRouteActor *actor, uint64_t *ticks)
{
    double scaled = actor->period * BOAT_TICK_HZ;
    if (actor->shape != WATERFRONT_ROUTE_POINTS || !isfinite(scaled) || scaled < 1
        || scaled > WATERFRONT_ROUTE_MAX_PERIOD * BOAT_TICK_HZ || floor(scaled) != scaled)
        return false;
    *ticks = (uint64_t)scaled;
    return actor->period == (double)*ticks * BOAT_TICK_SECONDS;
}

static BoatPluginStatus check_loop_schedule(const BoatSceneDefinition *scene, const char *entry,
    unsigned actor, const WaterfrontRouteDefinition *routes, int other, uint64_t ticks,
    double path_speed, double path_radius, double speed, unsigned *work, BoatPluginDiagnostic *d)
{
    const WaterfrontRouteDefinition *definition = routes ? routes : waterfront_route_defaults();
    const WaterfrontRouteActor *obstacle = &definition->actors[other];
    char field[48];
    snprintf(field, sizeof(field), "scene.traffic.vessels[%u]", actor + 1);
    uint64_t periods[2] = { ticks, 0 }, common;
    if (scene->traffic.actors[actor].period != (double)ticks * BOAT_TICK_SECONDS
        || !traffic_repeat_ticks(obstacle, &periods[1]))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field,
            "unsupported exact-tick schedule for traffic vessel %s", obstacle->id);
    // Each sample evaluates both actors, including the closing boundary sample.
    uint64_t samples = (OPEN_PATH_TRAFFIC_BUDGET - *work) / 2;
    uint64_t limit = samples > 1 ? (samples - 1) * OPEN_PATH_SAMPLE_TICKS : 0;
    if (!boat_schedule_common_period(periods, 2, limit, &common))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field,
            "common traffic schedule exceeds work budget or overflows");
    BoatModelSpec spec = waterfront_traffic_spec_routes(routes, other);
    // A native path is held between integer ticks. Add one full tick of path travel
    // as well as the nearest-sample bound. POINTS permits at most .02 s of geometric
    // wrap mismatch (<= .8 m at the validated 40 m/s cap); the separate seam
    // allowance includes float arithmetic without treating a jump as continuous motion.
    double radius = path_radius + hypot((double)spec.length * .5 + .5, (double)spec.beam * .5 + .5)
        + .05 * (path_speed + speed) + path_speed * BOAT_TICK_SECONDS
        + traffic_wrap_margin(obstacle, speed);
    uint64_t intervals = common / OPEN_PATH_SAMPLE_TICKS + (common % OPEN_PATH_SAMPLE_TICKS != 0);
    for (uint64_t i = 0; i <= intervals; ++i) {
        uint64_t tick = i * OPEN_PATH_SAMPLE_TICKS;
        if (tick > common)
            tick = common;
        *work += 2;
        double time = (double)tick * BOAT_TICK_SECONDS;
        WaterfrontVesselMotion a
            = waterfront_traffic_motion_routes(&scene->traffic, (int)actor, time);
        WaterfrontVesselMotion b = waterfront_traffic_motion_routes(routes, other, time);
        double distance
            = hypot((double)a.position.x - b.position.x, (double)a.position.z - b.position.z);
        if (!isfinite(distance) || distance <= radius)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field,
                "loop timetable crosses traffic vessel %s", obstacle->id);
    }
    return BOAT_PLUGIN_OK;
}

// Spatial separation is sufficient even for incompatible periods. Overlap requests
// a simultaneous bounded schedule proof instead of being treated as a collision.
static BoatPluginStatus check_loop_path_traffic(const BoatSceneDefinition *scene, const char *entry,
    unsigned actor, const WaterfrontRouteDefinition *routes, int other, uint64_t ticks,
    double path_speed, double path_radius, unsigned *work, BoatPluginDiagnostic *d)
{
    const WaterfrontRouteDefinition *definition = routes ? routes : waterfront_route_defaults();
    const WaterfrontRouteActor *obstacle = &definition->actors[other];
    char field[48];
    snprintf(field, sizeof(field), "scene.traffic.vessels[%u]", actor + 1);
    double speed;
    if (!traffic_speed_bound(obstacle, &speed))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "cannot bound traffic vessel %s speed",
            obstacle->id);
    uint64_t count = ticks / 60 + (ticks % 60 != 0) + 1;
    unsigned samples = (unsigned)ceil(obstacle->period / 2) + 1;
    if (count > (OPEN_PATH_TRAFFIC_BUDGET - *work) / (samples + 1))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "loop survey exceeds work budget");
    BoatModelSpec spec = waterfront_traffic_spec_routes(routes, other);
    double radius = path_radius + hypot((double)spec.length * .5 + .5, (double)spec.beam * .5 + .5)
        + .25 * path_speed + speed + traffic_wrap_margin(obstacle, speed);
    for (uint64_t i = 0; i < count; ++i) {
        uint64_t tick = i * 60;
        if (tick > ticks)
            tick = ticks;
        BoatRoutePose pose;
        ++*work;
        if (!boat_route_path_evaluate(&scene->traffic.actors[actor].open_path, tick, &pose, NULL))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "cannot evaluate loop path");
        for (unsigned j = 0; j < samples; ++j) {
            ++*work;
            double time = fmin(2.0 * j, obstacle->period);
            WaterfrontVesselMotion m = waterfront_traffic_motion_routes(routes, other, time);
            double distance = hypot(pose.x + m.position.x, pose.z - m.position.z);
            if (!isfinite(distance) || distance <= radius)
                return check_loop_schedule(scene, entry, actor, routes, other, ticks, path_speed,
                    path_radius, speed, work, d);
        }
    }
    return BOAT_PLUGIN_OK;
}

// The centre-speed bound is independent of hull heading. The dock circuit is continuous only
// at its native 14 m radius. Implicit-speed point loops use an overestimate of
// their rounded geometry length; stopped point routes declare their cruise speed.
static bool traffic_speed_bound(const WaterfrontRouteActor *a, double *speed)
{
    if (!isfinite(a->period) || a->period <= 0 || a->period > WATERFRONT_ROUTE_MAX_PERIOD)
        return false;
    if (a->shape == WATERFRONT_ROUTE_ELLIPSE)
        *speed = 2 * 3.14159265358979323846 * fmax(a->long_radius, a->short_radius) / a->period;
    else if (a->shape == WATERFRONT_ROUTE_DOCK_CIRCUIT && fabs(a->turn_radius - 14) < .001)
        *speed = a->speed;
    else if (a->shape == WATERFRONT_ROUTE_POINTS && a->speed > 0) {
        if (a->stop_count && !waterfront_route_stop_ramps_separate(a))
            return false;
        *speed = a->speed;
    } else if (a->shape == WATERFRONT_ROUTE_POINTS && a->point_count >= 3
        && a->point_count <= WATERFRONT_ROUTE_POINT_CAPACITY && !a->stop_count) {
        double length = 0;
        for (unsigned i = 0; i < a->point_count; ++i) {
            const WaterfrontRoutePoint *p = &a->points[i];
            const WaterfrontRoutePoint *q = &a->points[(i + 1) % a->point_count];
            if (!isfinite(p->x) || !isfinite(p->z) || !isfinite(p->radius) || p->radius < 0)
                return false;
            length += hypot((double)p->x - q->x, (double)p->z - q->z)
                + 3.14159265358979323846 * p->radius;
        }
        *speed = length / a->period;
    } else
        return false;
    return isfinite(*speed) && *speed > 0 && *speed <= 40;
}

// Survey against one periodic actor during the finite path and a complete period after its
// endpoint. Circle envelopes remove any dependence on hull orientation; the Lipschitz margin
// covers travel to the nearest sample. This is independent of other actors' periods.
static BoatPluginStatus check_open_path_traffic(const BoatSceneDefinition *scene, const char *entry,
    unsigned actor, const WaterfrontRouteDefinition *other_routes, int other, uint64_t ticks,
    double path_speed, double path_radius, unsigned *work, BoatPluginDiagnostic *d)
{
    const WaterfrontRouteDefinition *definition
        = other_routes ? other_routes : waterfront_route_defaults();
    const WaterfrontRouteActor *obstacle = &definition->actors[other];
    char field[48];
    snprintf(field, sizeof(field), "scene.traffic.vessels[%u]", actor + 1);
    double speed;
    if (!traffic_speed_bound(obstacle, &speed))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "cannot bound traffic vessel %s speed",
            obstacle->id);
    BoatModelSpec spec = waterfront_traffic_spec_routes(other_routes, other);
    double other_radius = hypot((double)spec.length * .5 + .5, (double)spec.beam * .5 + .5);
    uint64_t intervals = ticks / OPEN_PATH_SAMPLE_TICKS + (ticks % OPEN_PATH_SAMPLE_TICKS != 0);
    unsigned tail = (unsigned)ceil(obstacle->period);
    if (2 * (intervals + tail + 2) > OPEN_PATH_TRAFFIC_BUDGET - *work)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "traffic survey exceeds work budget");
    *work += 2 * ((unsigned)intervals + tail + 2);
    double finish = (double)ticks * BOAT_TICK_SECONDS;
    for (uint64_t i = 0; i <= intervals + tail + 1; ++i) {
        bool after = i > intervals;
        uint64_t tick = after ? ticks : i * OPEN_PATH_SAMPLE_TICKS;
        if (tick > ticks)
            tick = ticks;
        double offset = after ? fmin((double)(i - intervals - 1), obstacle->period) : 0;
        double time = after ? finish + offset : (double)tick * BOAT_TICK_SECONDS;
        BoatRoutePose pose;
        if (!boat_route_path_evaluate(&scene->traffic.actors[actor].open_path, tick, &pose, NULL))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "cannot evaluate open path");
        WaterfrontVesselMotion m = waterfront_traffic_motion_routes(other_routes, other, time);
        double margin
            = after ? .5 * speed : .05 * (path_speed + speed) + path_speed * BOAT_TICK_SECONDS;
        double distance = hypot(pose.x + m.position.x, pose.z - m.position.z);
        // Legacy point/circuit periods can differ from their geometric loop by up to .02 s;
        // at the 40 m/s speed cap a wrap can therefore jump up to .8 m, before
        // the additional float arithmetic allowance.
        if (!isfinite(distance)
            || distance
                <= path_radius + other_radius + margin + traffic_wrap_margin(obstacle, speed))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field,
                after ? "terminal pose crosses traffic vessel %s"
                      : "open path crosses traffic vessel %s",
                obstacle->id);
    }
    return BOAT_PLUGIN_OK;
}

// M4: a service vessel may touch its own pier or quay while it docks, and nothing else. The dock
// window is the path piece that holds the stay (visitor) or the first and last pieces (resident).
typedef struct {
    unsigned count; // Windows in use: one per stop, or a resident's first and last pieces.
    int module[BOAT_SERVICE_MAX_STOPS + 1]; // The module exempt in each window, or -1.
    uint64_t begin[BOAT_SERVICE_MAX_STOPS + 1], end[BOAT_SERVICE_MAX_STOPS + 1]; // Half-open.
} DockExemption;

static uint64_t piece_ticks_of(const BoatRoutePathPiece *p)
{
    return p->kind == BOAT_ROUTE_PATH_LINE ? p->shape.line.duration_ticks
                                           : p->shape.arc.duration_ticks;
}

// The pier or quay module nearest BERTH within rope reach, or -1.
static int dock_module(const BoatSceneDefinition *scene, const BoatSceneBerth *berth)
{
    int found = -1;
    float best = 20; // Rope reach, as for berth mooring.
    for (unsigned m = 0; m < scene->module_count; ++m) {
        if (scene->modules[m].kind == BOAT_SCENE_MODULE_GANGWAY)
            continue;
        float distance = boat_scene_module_distance(&scene->modules[m], berth->x, berth->z);
        if (distance < best) {
            best = distance;
            found = (int)m;
        }
    }
    return found;
}

static DockExemption dock_exemption(const BoatSceneDefinition *scene, unsigned actor)
{
    DockExemption x = { 0 };
    int service = waterfront_service_for_route(scene, actor);
    if (service < 0)
        return x;
    const BoatSceneService *sv = &scene->services[service];
    const BoatRoutePath *path = &scene->traffic.actors[actor].open_path;
    if (!path->count)
        return x;
    uint64_t start[BOAT_ROUTE_PATH_PIECES + 1] = { 0 };
    for (unsigned i = 0; i < path->count; ++i)
        start[i + 1] = start[i] + piece_ticks_of(&path->pieces[i]) + path->pieces[i].dwell_ticks;
    BoatServiceDefinition def = boat_scene_service_definition(sv);
    unsigned stops = boat_service_stop_count(&def);
    for (unsigned k = 0; k < stops; ++k) {
        const BoatSceneBerth *berth
            = boat_scene_find_berth(scene, boat_scene_service_stop_berth(sv, k));
        unsigned piece = sv->kind == BOAT_SERVICE_VISITOR ? boat_service_stop_piece(&def, k) : 0;
        if (!berth || piece >= path->count)
            continue;
        x.module[x.count] = dock_module(scene, berth);
        x.begin[x.count] = start[piece];
        x.end[x.count++] = start[piece + 1];
        if (sv->kind == BOAT_SERVICE_RESIDENT) {
            x.module[x.count] = x.module[0];
            x.begin[x.count] = start[path->count - 1];
            x.end[x.count++] = start[path->count];
        }
    }
    return x;
}

static bool dock_exempt(const DockExemption *x, unsigned module, uint64_t tick)
{
    for (unsigned i = 0; i < x->count; ++i)
        if (x->module[i] == (int)module && tick >= x->begin[i] && tick < x->end[i])
            return true;
    return false;
}

// One authored path craft's hull at an absolute simulation tick, as the world shows it: a
// service vessel follows its service (absent outside its window); any other path rests at its end.
typedef struct {
    bool present;
    BoatVec2 centre, length, beam;
    float half_length, half_beam;
} PathHull;

static PathHull path_hull_at(const BoatSceneDefinition *scene, unsigned actor, uint64_t tick)
{
    PathHull h = { 0 };
    const WaterfrontRouteActor *a = &scene->traffic.actors[actor];
    BoatModelSpec spec;
    BoatRoutePose pose;
    int service = waterfront_service_for_route(scene, actor);
    if (service >= 0) {
        unsigned v = 0;
        while (v < scene->vessel_count
            && strcmp(scene->vessels[v].id, scene->services[service].vessel))
            ++v;
        WaterfrontServiceHull hull;
        if (!waterfront_service_hull(scene, v, (double)tick * BOAT_TICK_SECONDS, &hull))
            return h;
        spec = hull.spec;
        pose = (BoatRoutePose) { -hull.position.x, hull.position.z, hull.heading, 0 };
    } else {
        spec = waterfront_traffic_spec_routes(&scene->traffic, (int)actor);
        if (!boat_route_path_evaluate(&a->open_path, tick, &pose, NULL))
            return h;
    }
    h.present = true;
    h.centre = (BoatVec2) { (float)pose.x, (float)pose.z };
    h.length = (BoatVec2) { sinf((float)pose.heading), -cosf((float)pose.heading) };
    h.beam = (BoatVec2) { cosf((float)pose.heading), sinf((float)pose.heading) };
    h.half_length = spec.length * .5f + .5f;
    h.half_beam = spec.beam * .5f + .5f;
    return h;
}

// Window in which actor ACTOR can move or appear, in absolute ticks; every tick outside it the
// craft is static (a service resident at its berth, a path at its end) or absent.
static bool path_window(const BoatSceneDefinition *scene, unsigned actor, uint64_t *first,
    uint64_t *last, double *speed)
{
    const BoatRoutePath *path = &scene->traffic.actors[actor].open_path;
    uint64_t total;
    if (!boat_route_path_validate(path, &total))
        return false;
    *speed = 0;
    for (unsigned p = 0; p < path->count; ++p) {
        const BoatRoutePathPiece *piece = &path->pieces[p];
        *speed = fmax(*speed,
            piece->kind == BOAT_ROUTE_PATH_LINE ? piece->shape.line.max_speed
                                                : piece->shape.arc.max_speed);
    }
    int service = waterfront_service_for_route(scene, actor);
    uint64_t start = service >= 0 ? scene->services[service].start_tick : 0;
    *first = service >= 0 && scene->services[service].kind == BOAT_SERVICE_VISITOR ? start : 0;
    *last = start + total;
    return true;
}

// Exact pairwise clearance of two authored path craft, including service windows. The sampled
// interval reaches from the first tick both can be present to the last tick either moves; after
// it both are static, which the final sample covers.
static BoatPluginStatus check_path_pair(const BoatSceneDefinition *scene, const char *entry,
    unsigned a, unsigned b, BoatPluginDiagnostic *d)
{
    uint64_t first_a, last_a, first_b, last_b;
    double speed_a, speed_b;
    char field[48];
    snprintf(field, sizeof(field), "scene.traffic.vessels[%u]", b + 1);
    if (!path_window(scene, a, &first_a, &last_a, &speed_a)
        || !path_window(scene, b, &first_b, &last_b, &speed_b))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field, "has an invalid or non-finite path");
    uint64_t lo = first_a > first_b ? first_a : first_b, hi = last_a > last_b ? last_a : last_b;
    if (hi < lo)
        lo = hi;
    uint64_t intervals
        = (hi - lo) / OPEN_PATH_SAMPLE_TICKS + ((hi - lo) % OPEN_PATH_SAMPLE_TICKS != 0);
    if (intervals > OPEN_PATH_SAMPLE_BUDGET)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field,
            "shares %llu ticks with scene.traffic.vessels[%u], beyond the %d-sample survey budget",
            (unsigned long long)(hi - lo), a + 1, OPEN_PATH_SAMPLE_BUDGET);
    float margin
        = .3f + (float)(.5 * OPEN_PATH_SAMPLE_TICKS * BOAT_TICK_SECONDS * (speed_a + speed_b));
    for (uint64_t i = 0; i <= intervals; ++i) {
        uint64_t tick = lo + i * OPEN_PATH_SAMPLE_TICKS;
        if (tick > hi)
            tick = hi;
        PathHull ha = path_hull_at(scene, a, tick), hb = path_hull_at(scene, b, tick);
        if (ha.present && hb.present
            && box_overlap(ha.centre, ha.length, ha.beam, ha.half_length, ha.half_beam, hb.centre,
                hb.length, hb.beam, hb.half_length, hb.half_beam, margin))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, field,
                "crosses scene.traffic.vessels[%u] near tick %llu", a + 1,
                (unsigned long long)tick);
    }
    return BOAT_PLUGIN_OK;
}

static BoatPluginStatus check_scene_open_path(const BoatSceneDefinition *scene, const char *entry,
    const BoatMap *map, unsigned actor, BoatPluginDiagnostic *d)
{
    const WaterfrontRouteActor *a = &scene->traffic.actors[actor];
    char path[48];
    snprintf(path, sizeof(path), "scene.traffic.vessels[%u]", actor + 1);
    uint64_t total_ticks = 0;
    if (!boat_route_path_validate(&a->open_path, &total_ticks))
        return diagnose(
            d, BOAT_PLUGIN_SCHEMA, entry, path, "has an invalid or non-finite open path");
    uint64_t intervals
        = total_ticks / OPEN_PATH_SAMPLE_TICKS + (total_ticks % OPEN_PATH_SAMPLE_TICKS != 0);
    if (intervals > OPEN_PATH_SAMPLE_BUDGET)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
            "open path spans %llu ticks and needs %llu samples at %d-tick intervals, beyond the "
            "%d-sample three-minute survey budget",
            (unsigned long long)total_ticks, (unsigned long long)(intervals + 1),
            OPEN_PATH_SAMPLE_TICKS, OPEN_PATH_SAMPLE_BUDGET);
    // Each validated piece's max_speed bounds its translation speed; the path-wide bound also
    // covers every intermediate sample and any dwell at an endpoint.
    double speed_bound = 0;
    for (unsigned p = 0; p < a->open_path.count; ++p) {
        const BoatRoutePathPiece *piece = &a->open_path.pieces[p];
        double max_speed = piece->kind == BOAT_ROUTE_PATH_LINE ? piece->shape.line.max_speed
                                                               : piece->shape.arc.max_speed;
        if (!isfinite(max_speed) || max_speed <= 0 || max_speed > 40)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "open path piece %u needs a speed bound in (0, 40] m/s", p + 1);
        speed_bound = fmax(speed_bound, max_speed);
    }
    BoatModelSpec spec = waterfront_traffic_spec_routes(&scene->traffic, (int)actor);
    int service = waterfront_service_for_route(scene, actor);
    if (service >= 0) { // The vessel's own customized hull is what travels.
        const BoatSceneVessel *vessel
            = boat_scene_find_vessel(scene, scene->services[service].vessel);
        if (vessel)
            spec = boat_scene_vessel_resolve(vessel);
    }
    const DockExemption dock = dock_exemption(scene, actor);
    // Enclose the travelling hull, then inflate by half a sample interval of travel and a small
    // numerical margin. Double arithmetic plus the finite check keeps the cast to the map query's
    // float radius well defined.
    double interval_seconds = (double)OPEN_PATH_SAMPLE_TICKS * BOAT_TICK_SECONDS;
    double radius = hypot((double)spec.length * .5 + .5, (double)spec.beam * .5 + .5)
        + .5 * interval_seconds * speed_bound + .1;
    float hull_radius = (float)radius;
    if (!isfinite(radius) || !isfinite(hull_radius))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path, "open path sweep radius is not finite");
    BoatVec2 berth_centre[BOAT_SCENE_BERTHS], berth_length[BOAT_SCENE_BERTHS],
        berth_beam[BOAT_SCENE_BERTHS];
    float berth_hl[BOAT_SCENE_BERTHS], berth_hb[BOAT_SCENE_BERTHS];
    for (unsigned b = 0; b < scene->berth_count; ++b) {
        BoatModelSpec bs = boat_scene_berth_resolve(&scene->berths[b]);
        berth_box(&scene->berths[b], bs, &berth_length[b], &berth_beam[b], &berth_centre[b],
            &berth_hl[b], &berth_hb[b]);
    }
    BoatVec2 module_centre[BOAT_SCENE_MODULES], module_length[BOAT_SCENE_MODULES],
        module_beam[BOAT_SCENE_MODULES];
    float module_hl[BOAT_SCENE_MODULES], module_hb[BOAT_SCENE_MODULES];
    for (unsigned m = 0; m < scene->module_count; ++m) {
        const BoatSceneModule *item = &scene->modules[m];
        if (item->kind == BOAT_SCENE_MODULE_GANGWAY) {
            const BoatSceneModule *target = boat_scene_find_module(scene, item->attaches);
            if (!target)
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path, "gangway target is missing");
            BoatVec2 landing = { target->x + target->width * .5f * cosf(target->heading),
                target->z + target->width * .5f * sinf(target->heading) };
            BoatVec2 delta = { item->anchor_x - landing.x, item->anchor_z - landing.y };
            float span = hypotf(delta.x, delta.y);
            if (!isfinite(span) || span < BOAT_SCENE_GANGWAY_MIN_LENGTH)
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path, "gangway span is invalid");
            module_centre[m] = (BoatVec2) { (item->anchor_x + landing.x) * .5f,
                (item->anchor_z + landing.y) * .5f };
            module_length[m] = (BoatVec2) { delta.x / span, delta.y / span };
            module_beam[m] = (BoatVec2) { -module_length[m].y, module_length[m].x };
            module_hl[m] = span * .5f;
            module_hb[m] = item->width * .5f;
        } else
            module_box(item, &module_length[m], &module_beam[m], &module_centre[m], &module_hl[m],
                &module_hb[m]);
    }
    for (uint64_t sample = 0; sample <= intervals; ++sample) {
        uint64_t tick = sample * OPEN_PATH_SAMPLE_TICKS;
        if (tick > total_ticks)
            tick = total_ticks;
        BoatRoutePose pose;
        double yaw_rate = 0;
        if (!boat_route_path_evaluate(&a->open_path, tick, &pose, &yaw_rate) || !isfinite(pose.x)
            || !isfinite(pose.z))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "open path cannot be evaluated at tick %llu", (unsigned long long)tick);
        // Open-path poses are already in simulation X/Z; the map query takes that space directly.
        BoatVec2 centre = { (float)pose.x, (float)pose.z };
        if (!isfinite(centre.x) || !isfinite(centre.y))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "open path pose at tick %llu is not finite", (unsigned long long)tick);
        if (!boat_map_water(map, centre, hull_radius))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "swept hull is not open water of the compiled map");
        for (unsigned b = 0; b < scene->berth_count; ++b)
            if (!scene->berths[b].empty
                && circle_box_overlap(centre, hull_radius, berth_centre[b], berth_length[b],
                    berth_beam[b], berth_hl[b], berth_hb[b]))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "swept hull crosses scene.marina.berths[%u]", b + 1);
        for (unsigned m = 0; m < scene->module_count; ++m)
            if (!dock_exempt(&dock, m, tick)
                && circle_box_overlap(centre, hull_radius, module_centre[m], module_length[m],
                    module_beam[m], module_hl[m], module_hb[m]))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "swept hull crosses scene.marina.modules[%u]", m + 1);
        // Also cover compiled defaults and the permanent ferry when a scene does not replace
        // them. This shared contact query uses conservative water-plane excursion envelopes.
        if (waterfront_harbor_contact_height_scene(
                scene, centre, hull_radius, -INFINITY, INFINITY, (BoatWater) { 0 }, 0, NULL))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "swept hull crosses a marina or ferry contact envelope");
    }
    unsigned work = 0;
    for (int i = 0; i < WATERFRONT_TRAFFIC_ALL; ++i)
        if ((a->open_path.loop ? check_loop_path_traffic : check_open_path_traffic)(
                scene, entry, actor, NULL, i, total_ticks, speed_bound, radius, &work, d)
            != BOAT_PLUGIN_OK)
            return d->status;
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i) {
        if (i == actor || scene->traffic.actors[i].retain != 0xff
            || scene->traffic.actors[i].shape == WATERFRONT_ROUTE_OPEN_PATH)
            continue; // Authored paths are checked against each other exactly, below.
        if ((a->open_path.loop ? check_loop_path_traffic : check_open_path_traffic)(scene, entry,
                actor, &scene->traffic, (int)i, total_ticks, speed_bound, radius, &work, d)
            != BOAT_PLUGIN_OK)
            return d->status;
    }
    return BOAT_PLUGIN_OK;
}

// L3.2: sample every authored craft over the combined river timetable. The hull envelope is
// inflated by half a sample step of travel, so a thin diagonal cannot slip between samples.
static BoatPluginStatus check_scene_traffic(const BoatSceneDefinition *scene, const char *entry,
    const BoatMap *map, BoatPluginDiagnostic *d)
{
    if (!scene->traffic_present || !scene->traffic.actor_count)
        return BOAT_PLUGIN_OK;
    // Open paths use their own bounded static and moving-traffic surveys.
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i)
        if (scene->traffic.actors[i].shape == WATERFRONT_ROUTE_OPEN_PATH
            && check_scene_open_path(scene, entry, map, i, d) != BOAT_PLUGIN_OK)
            return d->status;
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i)
        for (unsigned j = i + 1; j < scene->traffic.actor_count; ++j)
            if (scene->traffic.actors[i].shape == WATERFRONT_ROUTE_OPEN_PATH
                && scene->traffic.actors[j].shape == WATERFRONT_ROUTE_OPEN_PATH
                && check_path_pair(scene, entry, i, j, d) != BOAT_PLUGIN_OK)
                return d->status;
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i) {
        unsigned char shape = scene->traffic.actors[i].shape;
        if (shape == WATERFRONT_ROUTE_OPEN_LEG) {
            char path[48];
            snprintf(path, sizeof(path), "scene.traffic.vessels[%u]", i + 1);
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "uses the internal %s route shape, which packages cannot carry",
                waterfront_route_shape_name((WaterfrontRouteShape)shape));
        }
    }
    const double step = .25, horizon = 4160; // The four river periods repeat together here.
    int samples = (int)(horizon / step);
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i) {
        const WaterfrontRouteActor *a = &scene->traffic.actors[i];
        // Retained actors keep their compiled schedule; authored craft are sampled against them
        // below, so a retained actor never needs its own full sweep.
        if (a->retain != 0xff || a->shape == WATERFRONT_ROUTE_OPEN_PATH)
            continue;
        BoatModelSpec spec = waterfront_traffic_spec_routes(&scene->traffic, (int)i);
        char path[48];
        snprintf(path, sizeof(path), "scene.traffic.vessels[%u]", i + 1);
        for (int s = 0; s <= samples; ++s) {
            double time = s * step;
            WaterfrontVesselMotion m
                = waterfront_traffic_motion_routes(&scene->traffic, (int)i, time);
            float speed = boat_vec3_len(m.velocity);
            float margin = .5f + speed * (float)step * .5f;
            // Route positions are renderer X/Z; the map and marina are simulation X/Z.
            BoatVec2 centre = { -m.position.x, m.position.z };
            BoatVec2 length = { sinf(m.heading), -cosf(m.heading) };
            BoatVec2 beam = { cosf(m.heading), sinf(m.heading) };
            float half_length = spec.length * .5f + margin;
            float half_beam = spec.beam * .5f + margin;
            // An authored craft needs new map/marina clearance and must clear retained craft.
            if (!box_water(map, centre, length, beam, half_length, half_beam, .5f))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "swept hull is not open water of the compiled map");
            if (scene->entrance_present
                && box_contains(centre, length, beam, half_length, half_beam,
                    (BoatVec2) { scene->entrance_x, scene->entrance_z }, .5f))
                return diagnose(
                    d, BOAT_PLUGIN_SCHEMA, entry, path, "crosses the declared marina entrance");
            for (unsigned b = 0; b < scene->berth_count; ++b) {
                const BoatSceneBerth *berth = &scene->berths[b];
                BoatModelSpec bs = boat_scene_berth_resolve(berth);
                BoatVec2 bc, bl, bb;
                float bhl, bhb;
                berth_box(berth, bs, &bl, &bb, &bc, &bhl, &bhb);
                if (box_overlap(
                        centre, length, beam, half_length, half_beam, bc, bl, bb, bhl, bhb, .3f))
                    return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                        "crosses scene.marina.berths[%u]", b + 1);
            }
            for (unsigned m = 0; m < scene->module_count; ++m) {
                if (scene->modules[m].kind == BOAT_SCENE_MODULE_GANGWAY)
                    continue;
                BoatVec2 mc, ml, mb;
                float mhl, mhb;
                module_box(&scene->modules[m], &ml, &mb, &mc, &mhl, &mhb);
                if (box_overlap(
                        centre, length, beam, half_length, half_beam, mc, ml, mb, mhl, mhb, .3f))
                    return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                        "crosses scene.marina.modules[%u]", m + 1);
            }
            for (unsigned j = i + 1; j < scene->traffic.actor_count; ++j) {
                // Two retained compiled actors keep their existing relative schedules.
                if (scene->traffic.actors[j].retain != 0xff
                    || scene->traffic.actors[j].shape == WATERFRONT_ROUTE_OPEN_PATH)
                    continue;
                BoatModelSpec os = waterfront_traffic_spec_routes(&scene->traffic, (int)j);
                WaterfrontVesselMotion om
                    = waterfront_traffic_motion_routes(&scene->traffic, (int)j, time);
                BoatVec2 oc = { -om.position.x, om.position.z };
                BoatVec2 ol = { sinf(om.heading), -cosf(om.heading) };
                BoatVec2 ob = { cosf(om.heading), sinf(om.heading) };
                if (box_overlap(centre, length, beam, half_length, half_beam, oc, ol, ob,
                        os.length * .5f + .5f, os.beam * .5f + .5f, .3f))
                    return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                        "crosses scene.traffic.vessels[%u]", j + 1);
            }
            // Compare against the compiled service as well: a present list replaces it only
            // after proving that the retained timetable does not intersect the authored craft.
            for (int j = 0; a->retain == 0xff && j < WATERFRONT_TRAFFIC_ALL; ++j) {
                BoatModelSpec os = waterfront_traffic_spec(j);
                WaterfrontVesselMotion om = waterfront_traffic_motion(j, time);
                BoatVec2 oc = { -om.position.x, om.position.z };
                BoatVec2 ol = { sinf(om.heading), -cosf(om.heading) };
                BoatVec2 ob = { cosf(om.heading), sinf(om.heading) };
                if (box_overlap(centre, length, beam, half_length, half_beam, oc, ol, ob,
                        os.length * .5f + .5f, os.beam * .5f + .5f, .3f))
                    return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                        "crosses compiled traffic vessel %d", j + 1);
            }
        }
        (void)a;
    }
    return BOAT_PLUGIN_OK;
}

static BoatPluginStatus check_scene_location(const BoatSceneDefinition *scene, bool has_scene,
    const char *entry, const BoatVoyageRoute *route, const BoatWorldDefinition *location,
    const BoatMap *map, BoatPluginDiagnostic *d)
{
    if (!has_scene
        || (!scene->berths_present && !scene->modules_present && !scene->traffic_present))
        return BOAT_PLUGIN_OK;
    if (!location->mapped)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "scene marina requires a mapped location");
    if (!map)
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, entry, "location", "scene marina requires the location's map");
    if (scene->entrance_present
        && !boat_map_water(
            map, (BoatVec2) { scene->entrance_x, scene->entrance_z }, scene->entrance_width * .5f))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, "scene.marina.entrance",
            "is not open water with half its declared width clear");
    BoatVec2 centre[BOAT_SCENE_BERTHS], length[BOAT_SCENE_BERTHS], beam[BOAT_SCENE_BERTHS];
    float half_length[BOAT_SCENE_BERTHS], half_beam[BOAT_SCENE_BERTHS];
    for (unsigned i = 0; i < scene->berth_count; ++i) {
        const BoatSceneBerth *b = &scene->berths[i];
        BoatModelSpec spec = boat_scene_berth_resolve(b);
        berth_box(b, spec, &length[i], &beam[i], &centre[i], &half_length[i], &half_beam[i]);
        char path[32];
        snprintf(path, sizeof(path), "scene.marina.berths[%u]", i + 1);
        if (!box_water(map, centre[i], length[i], beam[i], half_length[i], half_beam[i], .5f))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                "hull and mooring excursion are not open water of the %s map", location->name);
        if (scene->entrance_present
            && box_contains(centre[i], length[i], beam[i], half_length[i], half_beam[i],
                (BoatVec2) { scene->entrance_x, scene->entrance_z }, .5f))
            return diagnose(
                d, BOAT_PLUGIN_SCHEMA, entry, path, "overlaps the declared marina entrance");
        // The compiled spawn and every recovery shelter must offer a usable restart.
        if (box_contains(
                centre[i], length[i], beam[i], half_length[i], half_beam[i], location->spawn, 4))
            return diagnose(
                d, BOAT_PLUGIN_SCHEMA, entry, path, "blocks the location's spawn and restart");
        for (unsigned s = 0; route && s < route->shelter_count; ++s)
            if (box_contains(centre[i], length[i], beam[i], half_length[i], half_beam[i],
                    route->shelters[s].position, 4))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "blocks voyage.shelters[%u] and its recovery", s + 1);
    }
    for (unsigned i = 0; i < scene->berth_count; ++i)
        for (unsigned j = i + 1; j < scene->berth_count; ++j) {
            char path[32];
            snprintf(path, sizeof(path), "scene.marina.berths[%u]", j + 1);
            if (box_overlap(centre[i], length[i], beam[i], half_length[i], half_beam[i], centre[j],
                    length[j], beam[j], half_length[j], half_beam[j], .45f))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, entry, path,
                    "overlaps scene.marina.berths[%u] with no hull clearance", i + 1);
        }
    if (scene->modules_present
        && check_scene_modules(scene, entry, route, location, map, d) != BOAT_PLUGIN_OK)
        return d->status;
    if (check_scene_traffic(scene, entry, map, d) != BOAT_PLUGIN_OK)
        return d->status;
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_check_location(const BoatPluginVoyage *voyage,
    const BoatWorldDefinition *location, const BoatMap *map, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic scratch;
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &scratch;
    const char *file = voyage->manifest.entry;
    if (strcmp(voyage->manifest.location, location->name) != 0)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "is \"%s\"; this session is at \"%s\"", voyage->manifest.location, location->name);
    const BoatVoyageRoute *route = &voyage->route;
    const char *list = route->ordered ? "tour.stops" : "voyage.shelters";
    // A tour starts at its first stop; a destination voyage at the location's start.
    if (!route->ordered && !same_point(route->shelters[0].position, location->spawn))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, file, "voyage.shelters[1]",
            "must be the location's start, x = %g, z = %g", location->spawn.x, location->spawn.y);
    // Room for the hull at a shelter, and more for arriving and turning in the harbour. A tour
    // stop may lie in a canal, where the boat recovers facing along it, so it needs room for the
    // beam (GH5: the Rosenlund narrows are 11 m wide); a tour's pier arrival needs a shelter's.
    float stop_clear = route->ordered ? 4 : 8;
    for (unsigned i = 0; i < route->shelter_count; ++i)
        if (!boat_map_water(map, route->shelters[i].position, stop_clear)) {
            char at[32];
            snprintf(at, sizeof(at), "%s[%u]", list, i + 1);
            return diagnose(d, BOAT_PLUGIN_SCHEMA, file, at,
                "is not open water of the %s map with %.0f m clear", location->name, stop_clear);
        }
    float arrival_clear = route->ordered ? 8 : 20;
    if (!boat_map_water(map, route->arrival_centre, arrival_clear))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, file,
            route->ordered ? "tour.arrival" : "voyage.arrival",
            "is not open water of the %s map with %.0f m clear", location->name, arrival_clear);
    if (check_scene_location(&voyage->scene, voyage->has_scene, file, route, location, map, d)
        != BOAT_PLUGIN_OK)
        return d->status;
    BoatPluginCost cost = d->cost;
    *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK, .cost = cost };
    return BOAT_PLUGIN_OK;
}

const char *boat_plugin_change_name(BoatPluginChange change)
{
    static const char *const names[] = { "unchanged", "renamed", "live", "migrate objective",
        "restart voyage", "restart session", "incompatible" };
    return (unsigned)change < sizeof(names) / sizeof(names[0]) ? names[change] : "unknown";
}

static bool same_storm(BoatStorm a, BoatStorm b)
{
    return same_point(a.centre, b.centre) && same_point(a.velocity, b.velocity)
        && a.radius == b.radius && a.height == b.height && a.started == b.started
        && a.build == b.build;
}

static bool scene_has_open_route(const BoatSceneDefinition *scene)
{
    if (!scene->traffic_present)
        return false;
    for (unsigned i = 0; i < scene->traffic.actor_count; ++i)
        if (scene->traffic.actors[i].shape == WATERFRONT_ROUTE_OPEN_PATH)
            return true;
    return false;
}

// M4: a service timetable (who uses which berth along which route, and when) is a schedule edit.
static bool same_services(const BoatSceneDefinition *a, const BoatSceneDefinition *b)
{
    if (a->service_count != b->service_count)
        return false;
    for (unsigned i = 0; i < a->service_count; ++i) {
        const BoatSceneService *x = &a->services[i], *y = &b->services[i];
        if (strncmp(x->id, y->id, sizeof(x->id)) || strncmp(x->vessel, y->vessel, sizeof(x->vessel))
            || strncmp(x->berth, y->berth, sizeof(x->berth))
            || strncmp(x->route, y->route, sizeof(x->route)) || x->kind != y->kind
            || x->dock_piece != y->dock_piece || x->start_tick != y->start_tick
            || x->repeat_ticks != y->repeat_ticks || x->runs != y->runs
            || x->later_count != y->later_count)
            return false;
        for (unsigned k = 0; k < x->later_count && k < BOAT_SERVICE_MAX_STOPS - 1; ++k)
            if (strncmp(x->later[k].berth, y->later[k].berth, sizeof(x->later[k].berth))
                || x->later[k].dock_piece != y->later[k].dock_piece)
                return false;
    }
    return true;
}

BoatPluginChange boat_plugin_classify(
    const BoatPluginVoyage *active, const BoatPluginVoyage *candidate)
{
    const BoatPluginManifest *m = &active->manifest, *n = &candidate->manifest;
    if (strcmp(m->id, n->id) || strcmp(m->kind, n->kind) || strcmp(m->location, n->location)
        || m->api != n->api)
        return BOAT_PLUGIN_INCOMPATIBLE;
    const BoatVoyageRoute *a = &active->route, *b = &candidate->route;
    if (!same_storm(a->exposure, b->exposure) || a->weather_range != b->weather_range)
        return BOAT_PLUGIN_RESTART_SESSION;
    if ((scene_has_open_route(&active->scene) || scene_has_open_route(&candidate->scene))
        && waterfront_route_digest(&active->scene.traffic)
            != waterfront_route_digest(&candidate->scene.traffic))
        return BOAT_PLUGIN_RESTART_SESSION;
    if (!same_services(&active->scene, &candidate->scene))
        return BOAT_PLUGIN_RESTART_SESSION;
    // Scene layout edits install live between ticks; gull cues and berth colors/names are cosmetic.
    // Flock layout, berth, module, entrance and travelling-craft changes all take the live path;
    // the application waits for the hull to clear the candidate envelopes before installing.
    bool cosmetic_scene = false, live = false;
    bool scene_a = active->has_scene && boat_scene_has_content(&active->scene);
    bool scene_b = candidate->has_scene && boat_scene_has_content(&candidate->scene);
    if (scene_a || scene_b) {
        if (!scene_a || !scene_b) {
            live = true;
        } else if (active->scene_digest != candidate->scene_digest) {
            if (boat_scene_same_except_cosmetics(&active->scene, &candidate->scene, true))
                cosmetic_scene = true;
            else
                live = true;
        }
    }
    bool same = a->shelter_count == b->shelter_count && a->ordered == b->ordered
        && same_point(a->arrival_centre, b->arrival_centre)
        && a->arrival_radius == b->arrival_radius && a->arrival_speed == b->arrival_speed
        && a->exposed_fraction == b->exposed_fraction;
    for (unsigned i = 0; same && i < a->shelter_count; ++i) {
        const BoatVoyageShelter *s = &a->shelters[i], *t = &b->shelters[i];
        same = !strcmp(active->shelter_ids[i], candidate->shelter_ids[i])
            && same_point(s->position, t->position) && s->heading == t->heading
            && s->radius == t->radius;
    }
    if (!same)
        live = true;
    bool renamed = strcmp(m->name, n->name) != 0;
    unsigned common = a->shelter_count < b->shelter_count ? a->shelter_count : b->shelter_count;
    for (unsigned i = 0; i < common; ++i)
        renamed |= strcmp(active->shelter_names[i], candidate->shelter_names[i]) != 0
            || strcmp(active->shelter_captions[i], candidate->shelter_captions[i]) != 0;
    return live                     ? BOAT_PLUGIN_LIVE
        : renamed || cosmetic_scene ? BOAT_PLUGIN_RENAMED
                                    : BOAT_PLUGIN_UNCHANGED;
}

// PD1 free and course kinds -------------------------------------------------------------------

// PD2: the shared scene capability rule for kinds that may author a scene.
BoatPluginStatus boat_plugin_take_scene(const BoatPluginManifest *manifest, bool has_scene,
    const BoatSceneDefinition *scene, bool *out_has_scene, BoatSceneDefinition *out_scene,
    uint64_t *out_digest, BoatPluginDiagnostic *d)
{
    *out_has_scene = false;
    *out_digest = 0;
    if (!has_scene) {
        if (manifest->scene)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene",
                "the scene.define capability requires a scene table");
        return BOAT_PLUGIN_OK;
    }
    if (!manifest->scene)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene",
            "requires the scene.define capability");
    if (scene->version != BOAT_SCENE_VERSION)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene.version",
            "must be %d, the supported scene schema", BOAT_SCENE_VERSION);
    // S1a: work sites run only in the native cargo sandbox, from a free package.
    if (scene->work_present && strcmp(manifest->kind, "free"))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "scene.work",
            "is only supported by free packages");
    BoatSceneDiagnostic check;
    if (!boat_scene_validate(scene, &check))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, check.field, "%s", check.message);
    *out_has_scene = true;
    *out_scene = *scene;
    *out_digest = boat_scene_digest(scene);
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_take_music(
    const BoatPluginManifest *manifest, bool has_music, BoatPluginDiagnostic *diagnostic)
{
    if (has_music && !manifest->music_define)
        return diagnose(diagnostic, BOAT_PLUGIN_MANIFEST, "plugin.json", "capabilities",
            "music requires the music.define capability");
    if (manifest->music_define && !has_music)
        return diagnose(diagnostic, BOAT_PLUGIN_SCHEMA, manifest->entry, "music",
            "is required when music.define is granted");
    return BOAT_PLUGIN_OK;
}

static unsigned boats_called(const BoatPluginFreeData *data, const char *id)
{
    unsigned count = 0;
    for (unsigned i = 0; i < data->boat_count; ++i)
        count += !strcmp(data->boats[i].id, id);
    for (unsigned i = 0; i < data->cast.boat_count; ++i)
        count += !strcmp(data->cast.boats[i].id, id);
    return count;
}

// The id of somebody or something that is not aboard exactly one boat, or NULL.
static const char *stray_aboard(const BoatPluginFreeData *data)
{
    const BoatCast *cast = &data->cast;
    for (unsigned i = 0; i < cast->person_count; ++i)
        if (cast->people[i].aboard[0] && boats_called(data, cast->people[i].aboard) != 1)
            return cast->people[i].id;
    for (unsigned i = 0; i < cast->thing_count; ++i)
        if (cast->things[i].aboard[0] && boats_called(data, cast->things[i].aboard) != 1)
            return cast->things[i].id;
    return NULL;
}

BoatPluginStatus boat_plugin_decode_free(const BoatPluginManifest *manifest,
    const BoatPluginFreeData *data, BoatPluginFree *out, BoatPluginDiagnostic *d)
{
    if (!(data->version == 1))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.version",
            "must be 1, the supported free schema");
    if (data->callbacks != manifest->objective)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "init/update",
            "callbacks require objective.hud and that capability requires both callbacks");
    if (boat_plugin_take_music(manifest, data->has_music, d) != BOAT_PLUGIN_OK)
        return d->status;
    BoatPluginFree candidate = { .manifest = *manifest, .migrates = data->migrates, .digest = 0 };
    if (boat_plugin_take_scene(manifest, data->has_scene, &data->scene, &candidate.has_scene,
            &candidate.scene, &candidate.scene_digest, d)
        != BOAT_PLUGIN_OK)
        return BOAT_PLUGIN_SCHEMA;
    // P5a: marks belong to a room objective; they need the callbacks and exclude work sites.
    if (data->mark_count) {
        if (!manifest->objective)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.marks",
                "requires the objective.hud capability and init/update");
        if (candidate.scene.work_present)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.marks",
                "cannot be combined with scene.work sites");
        candidate.marks.count = data->mark_count;
        for (unsigned i = 0; i < data->mark_count && i < BOAT_MARKS_MAX; ++i) {
            BoatMark *m = &candidate.marks.items[i];
            memcpy(m->id, data->marks[i].id, sizeof(m->id));
            memcpy(m->name, data->marks[i].name, sizeof(m->name));
            m->x = (float)data->marks[i].x;
            m->z = (float)data->marks[i].z;
            m->radius = (float)data->marks[i].radius;
        }
        BoatMarkDiagnostic check;
        if (!boat_marks_validate(&candidate.marks, &check)) {
            char field[80];
            snprintf(field, sizeof(field), "free.%s", check.field);
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, field, "%s", check.message);
        }
    }
    // S1c: a free objective is the job of its package's work sites, which the cargo sandbox
    // hosts, (P5a) the room objective over its marks,
    // or the talk at a generated world's places.
    if (manifest->places && candidate.marks.count)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.marks",
            "cannot be combined with objective.places");
    if (manifest->objective && !manifest->places && !candidate.scene.work_present
        && !candidate.marks.count)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "init/update",
            "free objectives require scene.work sites or free.marks");
    if (data->boat_count) {
        if (!manifest->places)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.boats",
                "requires the objective.places capability");
        BoatSceneDiagnostic check;
        if (!boat_scene_work_boats_validate(data->boats, data->boat_count, "free.boats", &check))
            return diagnose(
                d, BOAT_PLUGIN_SCHEMA, manifest->entry, check.field, "%s", check.message);
        for (unsigned i = 0; i < data->boat_count; ++i)
            if (!strcmp(data->boats[i].id, BOAT_PLUGIN_OWN_BOAT))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.boats",
                    "the id \"own\" is the player's own boat");
        candidate.boat_count = data->boat_count;
        memcpy(candidate.boats, data->boats, sizeof(candidate.boats));
    }
    const bool cast = data->cast.person_count || data->cast.thing_count || data->cast.flag_count
        || data->cast.boat_count;
    if (cast) {
        const char *why = "";
        if (!manifest->places)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.cast",
                "requires the objective.places capability");
        if (!boat_cast_validate(&data->cast, &why))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.cast", "%s", why);
        const char *stray = stray_aboard(data);
        if (stray)
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "free.cast",
                "%s is aboard no boat of free.cast.boats or free.boats, or of both", stray);
        candidate.cast = data->cast;
        boat_cast_retain(&candidate.cast); // Nothing below fails.
    }
    candidate.digest = candidate.scene_digest;
    if (cast)
        candidate.digest ^= boat_cast_digest(&candidate.cast);
    if (candidate.boat_count)
        candidate.digest ^= boat_scene_work_boats_digest(candidate.boats, candidate.boat_count);
    if (candidate.marks.count)
        candidate.digest ^= boat_marks_digest(&candidate.marks);
    *out = candidate;
    BoatPluginCost cost = d->cost;
    *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK, .cost = cost };
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_decode_course(const BoatPluginManifest *manifest,
    const BoatPluginCourseData *data, BoatPluginCourse *out, BoatPluginDiagnostic *d)
{
    Check check = { d, manifest->entry };
    if (boat_plugin_take_music(manifest, data->has_music, d) != BOAT_PLUGIN_OK)
        return d->status;
    if (data->gate_count != BOAT_COURSE_GATES)
        return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, "course.gates",
            "requires exactly %d gates", BOAT_COURSE_GATES);
    if (!coordinates(&check, "course.start", data->start[0], data->start[1])
        || !finite_in(&check, "course.start.heading", data->start[2], -TAU, TAU, "radians"))
        return BOAT_PLUGIN_SCHEMA;
    BoatPluginCourse candidate = { .manifest = *manifest };
    candidate.course.start = (BoatVec2) { (float)data->start[0], (float)data->start[1] };
    candidate.course.heading = (float)data->start[2];
    float last_y = candidate.course.start.y;
    for (unsigned i = 0; i < BOAT_COURSE_GATES; ++i) {
        char path[32], at[64];
        snprintf(path, sizeof(path), "course.gates[%u]", i + 1);
        if (!coordinates(&check, path, data->gates[i][0], data->gates[i][1]))
            return BOAT_PLUGIN_SCHEMA;
        snprintf(at, sizeof(at), "%s.half_width", path);
        if (!finite_in(&check, at, data->gates[i][2], 4, 500, "m"))
            return BOAT_PLUGIN_SCHEMA;
        BoatCourseGate *gate = &candidate.course.gates[i];
        gate->centre = (BoatVec2) { (float)data->gates[i][0], (float)data->gates[i][1] };
        gate->half_width = (float)data->gates[i][2];
        // The swept crossing runs southward; gates must lie ahead of the start and in order.
        if (!(gate->centre.y < last_y - 1))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, manifest->entry, path,
                "must lie at least 1 m south of the previous line");
        last_y = gate->centre.y;
    }
    candidate.digest = boat_course_digest(&candidate.course);
    *out = candidate;
    BoatPluginCost cost = d->cost;
    *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK, .cost = cost };
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_check_source(
    const BoatPluginManifest *manifest, const char *source, size_t size, BoatPluginDiagnostic *d)
{
    bool image = boat_plugin_image_is(source, size);
    if (!image) {
        if (manifest->module_count)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "modules",
                "declares %u module%s but the package source is not a module image",
                manifest->module_count, manifest->module_count == 1 ? "" : "s");
        return BOAT_PLUGIN_OK;
    }
    BoatPluginImageFile files[BOAT_PLUGIN_MODULES_MAX + 1];
    unsigned count = 0;
    if (!boat_plugin_image_unpack(source, size, files, &count))
        return diagnose(
            d, BOAT_PLUGIN_SYNTAX, manifest->entry, "", "malformed package source image");
    if (!manifest->module_count)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "modules",
            "declares no modules but the package source is a module image");
    if (files[0].name_size != strlen(manifest->entry)
        || memcmp(files[0].name, manifest->entry, files[0].name_size))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "entry",
            "is not the entry file the module image carries");
    bool same = count == 1 + manifest->module_count;
    for (unsigned i = 0; same && i < manifest->module_count; ++i)
        same = files[1 + i].name_size == strlen(manifest->modules[i])
            && !memcmp(files[1 + i].name, manifest->modules[i], files[1 + i].name_size);
    if (!same)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "modules",
            "do not match the modules in the package source image (names and order must agree)");
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_bundle_manifest(const BoatPluginBundle *bundle,
    const BoatPluginLimits *limits, BoatPluginKind kind, BoatPluginManifest *manifest,
    BoatPluginDiagnostic *d)
{
    limits = bounded(limits);
    BoatPluginStatus status
        = boat_plugin_parse_manifest(bundle->manifest, bundle->manifest_size, limits, manifest, d);
    if (status != BOAT_PLUGIN_OK)
        return status;
    if (boat_plugin_kind_parse(manifest->kind) != kind)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "kind", "requires a %s host",
            boat_plugin_kind_name(kind));
    if (bundle->source_size > limits->source_bytes || bundle->source_size > BOAT_PLUGIN_SOURCE_MAX)
        return diagnose(d, BOAT_PLUGIN_LIMIT, manifest->entry, "", "is %zu bytes; the limit is %zu",
            bundle->source_size,
            limits->source_bytes < BOAT_PLUGIN_SOURCE_MAX ? limits->source_bytes
                                                          : (size_t)BOAT_PLUGIN_SOURCE_MAX);
    return boat_plugin_check_source(manifest, bundle->source, bundle->source_size, d);
}

static BoatPluginStatus check_work_sites(const BoatPluginFree *free,
    const BoatWorldDefinition *location, const BoatMap *map, BoatPluginDiagnostic *d)
{
    const BoatSceneDefinition *scene = &free->scene;
    const char *file = free->manifest.entry;
    if (!location->mapped) {
        // An unmapped basin has no map to survey: keep every registered envelope and its restart
        // margin inside the walls and leave the spawn open.
        for (unsigned i = 0; i < scene->work_count; ++i) {
            const BoatSceneWorkSite *site = &scene->work[i];
            char path[32];
            snprintf(path, sizeof(path), "scene.work.sites[%u]", i + 1);
            if (!(fabsf(site->x) + 16 < location->half_extent.x
                    && fabsf(site->z) + 16 < location->half_extent.y))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path,
                    "lies too close to the edge of the %s basin", location->name);
            for (unsigned j = 0; j < i; ++j)
                if (!boat_cargo_sites_apart(&scene->work[j], site))
                    return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path,
                        "overlaps the envelope of scene.work.sites[%u]", j + 1);
        }
        return BOAT_PLUGIN_OK;
    }
    if (!map)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "scene.work requires a mapped location");
    for (unsigned i = 0; i < scene->work_count; ++i) {
        const BoatSceneWorkSite *site = &scene->work[i];
        char path[32];
        snprintf(path, sizeof(path), "scene.work.sites[%u]", i + 1);
        // The registered envelope plus a 4 m restart margin.
        if (boat_cargo_site_near(site, location->spawn, 4))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path, "blocks the location's spawn");
        for (unsigned j = 0; j < i; ++j)
            if (!boat_cargo_sites_apart(&scene->work[j], site))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path,
                    "overlaps the envelope of scene.work.sites[%u]", j + 1);
        // The sandbox's gentle water heaves moored hulls the same way during the survey.
        if (!boat_cargo_site_clear(map, scene, boat_water_gentle(), site))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path,
                "platform, approach or crane sweep is not clear of the %s map, berths, "
                "modules or traffic",
                location->name);
    }
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_free_check_location(const BoatPluginFree *free,
    const BoatWorldDefinition *location, const BoatMap *map, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic scratch;
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &scratch;
    if (!location || strcmp(free->manifest.location, location->name))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "is \"%s\"; this session is at \"%s\"", free->manifest.location,
            location ? location->name : "none");
    if (free->has_scene && free->scene.work_present
        && check_work_sites(free, location, map, d) != BOAT_PLUGIN_OK)
        return d->status;
    if (check_scene_location(
            &free->scene, free->has_scene, free->manifest.entry, NULL, location, map, d)
        != BOAT_PLUGIN_OK)
        return d->status;
    if (free->marks.count) {
        if (location->mapped && !map)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
                "free.marks requires the location's map");
        BoatMarkDiagnostic check;
        if (!boat_marks_check_map(
                &free->marks, location->mapped ? map : NULL, location->half_extent, &check)) {
            char field[80];
            snprintf(field, sizeof(field), "free.%s", check.field);
            return diagnose(
                d, BOAT_PLUGIN_SCHEMA, free->manifest.entry, field, "%s", check.message);
        }
    }
    d->status = BOAT_PLUGIN_OK;
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_course_check_location(const BoatPluginCourse *course,
    const BoatWorldDefinition *location, const BoatMap *map, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic scratch;
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &scratch;
    const char *file = course->manifest.entry;
    if (!location || strcmp(course->manifest.location, location->name))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "is \"%s\"; this session is at \"%s\"", course->manifest.location,
            location ? location->name : "none");
    if (!location->mapped) {
        float x = location->half_extent.x, z = location->half_extent.y;
        if (!(fabsf(course->course.start.x) < x && fabsf(course->course.start.y) < z))
            return diagnose(d, BOAT_PLUGIN_SCHEMA, file, "course.start",
                "must lie inside the %s basin", location->name);
        for (int i = 0; i < BOAT_COURSE_GATES; ++i) {
            const BoatCourseGate *g = &course->course.gates[i];
            char path[32];
            snprintf(path, sizeof(path), "course.gates[%d]", i + 1);
            if (!(fabsf(g->centre.x - g->half_width) < x && fabsf(g->centre.x + g->half_width) < x
                    && fabsf(g->centre.y) < z))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path, "must lie inside the %s basin",
                    location->name);
        }
        d->status = BOAT_PLUGIN_OK;
        return BOAT_PLUGIN_OK;
    }
    if (!map)
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "requires a prepared %s map", location->name);
    if (!boat_map_water(map, course->course.start, 5))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, file, "course.start",
            "is not open water of the %s map", location->name);
    for (int i = 0; i < BOAT_COURSE_GATES; ++i) {
        const BoatCourseGate *g = &course->course.gates[i];
        char path[32];
        snprintf(path, sizeof(path), "course.gates[%d]", i + 1);
        for (int side = -1; side <= 1; ++side) {
            BoatVec2 p = { g->centre.x + side * g->half_width, g->centre.y };
            if (!boat_map_water(map, p, side ? 0 : 5))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path,
                    "is not open water of the %s map", location->name);
        }
    }
    d->status = BOAT_PLUGIN_OK;
    return BOAT_PLUGIN_OK;
}

BoatPluginChange boat_plugin_free_classify(
    const BoatPluginFree *active, const BoatPluginFree *candidate)
{
    if (strcmp(active->manifest.id, candidate->manifest.id)
        || strcmp(active->manifest.kind, candidate->manifest.kind)
        || strcmp(active->manifest.location, candidate->manifest.location)
        || active->manifest.api != candidate->manifest.api)
        return BOAT_PLUGIN_INCOMPATIBLE;
    if (active->digest != candidate->digest)
        return BOAT_PLUGIN_RESTART_SESSION;
    return strcmp(active->manifest.name, candidate->manifest.name) ? BOAT_PLUGIN_RENAMED
                                                                   : BOAT_PLUGIN_UNCHANGED;
}

BoatPluginChange boat_plugin_course_classify(
    const BoatPluginCourse *active, const BoatPluginCourse *candidate)
{
    if (strcmp(active->manifest.id, candidate->manifest.id)
        || strcmp(active->manifest.kind, candidate->manifest.kind)
        || strcmp(active->manifest.location, candidate->manifest.location)
        || active->manifest.api != candidate->manifest.api)
        return BOAT_PLUGIN_INCOMPATIBLE;
    if (active->digest != candidate->digest)
        return BOAT_PLUGIN_RESTART_SESSION;
    return strcmp(active->manifest.name, candidate->manifest.name) ? BOAT_PLUGIN_RENAMED
                                                                   : BOAT_PLUGIN_UNCHANGED;
}

// PD2 match kind -------------------------------------------------------------------------------

static void match_hash(uint64_t *hash, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    for (unsigned i = 0; i < 8; ++i) {
        *hash ^= (bits >> (8 * i)) & 255;
        *hash *= 1099511628211ull;
    }
}

uint64_t boat_plugin_match_digest(const BoatMatchRules *rules, const BoatCombatRules *combat)
{
    uint64_t hash = 14695981039346656037ull;
    const double match[] = { (double)rules->round_ticks, (double)rules->intermission_ticks,
        (double)rules->credit_ticks, (double)rules->grace_ticks, (double)rules->respawn_ticks,
        (double)rules->skip_ticks, rules->contact_impulse, rules->wake_height, rules->min_players };
    const double values[] = { combat->health, combat->damage, combat->bullet_speed,
        combat->bullet_range, combat->grenade_distance, combat->wave_height, combat->wave_speed,
        combat->wave_range, combat->cannon_pressure, combat->pressure_recovery,
        combat->torpedo_damage, combat->torpedo_speed, combat->torpedo_range,
        (double)combat->torpedo_ticks, (double)combat->arming_ticks, (double)combat->torpedo_ammo,
        (double)combat->fire_ticks, (double)combat->heat_ticks, (double)combat->cool_ticks,
        (double)combat->grenade_ticks, (double)combat->splash_ticks, (double)combat->fuse_ticks,
        (double)combat->grace_ticks };
    for (size_t i = 0; i < sizeof(match) / sizeof(*match); ++i)
        match_hash(&hash, match[i]);
    for (size_t i = 0; i < sizeof(values) / sizeof(*values); ++i)
        match_hash(&hash, values[i]);
    return hash;
}

BoatPluginStatus boat_plugin_decode_match(const BoatPluginManifest *manifest,
    const BoatPluginMatchData *data, BoatPluginMatch *out, BoatPluginDiagnostic *d)
{
    const char *file = manifest->entry;
    if (data->version != 1)
        return diagnose(
            d, BOAT_PLUGIN_SCHEMA, file, "match.version", "must be 1, the supported match schema");
    if (boat_plugin_take_music(manifest, data->has_music, d) != BOAT_PLUGIN_OK)
        return d->status;
    static const double low[] = { 1, 0, 1, 0, 0, 0, 0, 0, 1 };
    static const double high[]
        = { 432000, 432000, 432000, 432000, 432000, 432000, 1e5, 100, BOAT_FLEET_SLOTS };
    static const unsigned integer[] = { 1, 1, 1, 1, 1, 1, 0, 0, 1 };
    static const char *const match_names[] = { BOAT_PLUGIN_MATCH_RULE_FIELDS };
    for (unsigned i = 0; i < 9; ++i) {
        if (!isfinite(data->rules[i]) || data->rules[i] < low[i] || data->rules[i] > high[i]
            || (integer[i] && floor(data->rules[i]) != data->rules[i])) {
            char path[64];
            snprintf(path, sizeof(path), "match.rules.%s", match_names[i]);
            return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path, "is outside the match envelope");
        }
    }
    static const char *const combat_names[] = { BOAT_PLUGIN_COMBAT_FIELDS };
    static const double combat_low[]
        = { 1, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 };
    static const double combat_high[] = { 1e5, 1e5, 1e4, 1e4, 1e4, 100, 1e4, 1e4, 100, 100, 1e5,
        1e4, 1e4, 432000, 432000, 432000, 432000, 432000, 432000, 432000, 432000, 432000, 432000 };
    for (unsigned i = 0; i < 23; ++i) {
        bool whole = i >= 13;
        if (!isfinite(data->combat[i]) || data->combat[i] < combat_low[i]
            || data->combat[i] > combat_high[i]
            || (whole && floor(data->combat[i]) != data->combat[i])) {
            char path[64];
            snprintf(path, sizeof(path), "match.combat.%s", combat_names[i]);
            return diagnose(d, BOAT_PLUGIN_SCHEMA, file, path, "is outside the combat envelope");
        }
    }
    BoatPluginMatch candidate = { .manifest = *manifest };
    candidate.rules = (BoatMatchRules) { .round_ticks = (uint64_t)data->rules[0],
        .intermission_ticks = (uint64_t)data->rules[1],
        .credit_ticks = (uint64_t)data->rules[2],
        .grace_ticks = (uint64_t)data->rules[3],
        .respawn_ticks = (uint64_t)data->rules[4],
        .skip_ticks = (uint64_t)data->rules[5],
        .contact_impulse = (float)data->rules[6],
        .wake_height = (float)data->rules[7],
        .min_players = (unsigned)data->rules[8] };
    if (candidate.rules.skip_ticks > candidate.rules.respawn_ticks)
        return diagnose(
            d, BOAT_PLUGIN_SCHEMA, file, "match.rules.skip_ticks", "must not exceed respawn_ticks");
    candidate.combat = (BoatCombatRules) { .health = (float)data->combat[0],
        .damage = (float)data->combat[1],
        .bullet_speed = (float)data->combat[2],
        .bullet_range = (float)data->combat[3],
        .grenade_distance = (float)data->combat[4],
        .wave_height = (float)data->combat[5],
        .wave_speed = (float)data->combat[6],
        .wave_range = (float)data->combat[7],
        .cannon_pressure = (float)data->combat[8],
        .pressure_recovery = (float)data->combat[9],
        .torpedo_damage = (float)data->combat[10],
        .torpedo_speed = (float)data->combat[11],
        .torpedo_range = (float)data->combat[12],
        .torpedo_ticks = (uint32_t)data->combat[13],
        .arming_ticks = (uint32_t)data->combat[14],
        .torpedo_ammo = (uint32_t)data->combat[15],
        .fire_ticks = (uint32_t)data->combat[16],
        .heat_ticks = (uint32_t)data->combat[17],
        .cool_ticks = (uint32_t)data->combat[18],
        .grenade_ticks = (uint32_t)data->combat[19],
        .splash_ticks = (uint32_t)data->combat[20],
        .fuse_ticks = (uint32_t)data->combat[21],
        .grace_ticks = (uint32_t)data->combat[22] };
    BoatMatch native;
    if (!boat_match_init(&native, &candidate.rules))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, file, "match.rules", "invalid native match rules");
    if (boat_plugin_take_scene(manifest, data->has_scene, &data->scene, &candidate.has_scene,
            &candidate.scene, &candidate.scene_digest, d)
        != BOAT_PLUGIN_OK)
        return BOAT_PLUGIN_SCHEMA;
    if (candidate.has_scene && !strcmp(manifest->location, "any"))
        return diagnose(d, BOAT_PLUGIN_SCHEMA, file, "scene",
            "a scene fixes the location; the manifest cannot say any");
    candidate.digest = boat_plugin_match_digest(&candidate.rules, &candidate.combat);
    *out = candidate;
    BoatPluginCost cost = d->cost;
    *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK, .cost = cost };
    return BOAT_PLUGIN_OK;
}

BoatPluginStatus boat_plugin_match_check_location(const BoatPluginMatch *match,
    const BoatWorldDefinition *location, const BoatMap *map, BoatPluginDiagnostic *diagnostic)
{
    BoatPluginDiagnostic scratch;
    BoatPluginDiagnostic *d = diagnostic ? diagnostic : &scratch;
    if (!location)
        return diagnose(
            d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location", "requires a compiled location");
    bool any = !strcmp(match->manifest.location, "any");
    if (!any && strcmp(match->manifest.location, location->name))
        return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
            "is \"%s\"; this room is at \"%s\"", match->manifest.location, location->name);
    if (match->has_scene) {
        if (any || !map)
            return diagnose(d, BOAT_PLUGIN_MANIFEST, "plugin.json", "location",
                "a scene requires a fixed location and its prepared map");
        for (unsigned i = 0; i < match->scene.berth_count; ++i) {
            const BoatSceneBerth *b = &match->scene.berths[i];
            char path[64];
            snprintf(path, sizeof(path), "scene.marina.berths[%u]", i + 1);
            if (!boat_map_water(
                    map, (BoatVec2) { b->x, b->z }, (int)ceilf(boat_scene_berth_resolve(b).length)))
                return diagnose(d, BOAT_PLUGIN_SCHEMA, match->manifest.entry, path,
                    "is not open water of the %s map", location->name);
        }
    }
    d->status = BOAT_PLUGIN_OK;
    return BOAT_PLUGIN_OK;
}

BoatPluginChange boat_plugin_match_classify(
    const BoatPluginMatch *active, const BoatPluginMatch *candidate)
{
    if (strcmp(active->manifest.id, candidate->manifest.id)
        || strcmp(active->manifest.kind, candidate->manifest.kind)
        || strcmp(active->manifest.location, candidate->manifest.location)
        || active->manifest.api != candidate->manifest.api)
        return BOAT_PLUGIN_INCOMPATIBLE;
    if (active->digest != candidate->digest || active->scene_digest != candidate->scene_digest)
        return BOAT_PLUGIN_RESTART_SESSION;
    return strcmp(active->manifest.name, candidate->manifest.name) ? BOAT_PLUGIN_RENAMED
                                                                   : BOAT_PLUGIN_UNCHANGED;
}
