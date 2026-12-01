#include "plugins/boat_plugin_stage.h"
#include "core/boat_scene_definition.h"
#include "core/boat_world.h"
#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin_lua.h"
#include "plugins/boat_plugin_stage_backend.h"
#include "plugins/boat_plugin_wire.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Common staging: request/reply wire framing, limits, deadlines and revision validity. Launch,
// polling, byte transfer and termination live in the CMake-selected backend.
#define BOAT_PLUGIN_STAGE_RESPONSE_MAX 229376u

// Deliberately fieldwise: network-order unsigned integers and IEEE-754 binary64 values;
// strings have bounded uint32 lengths, with no NUL on the wire.
typedef struct {
    FILE *file;
    bool reading, ok;
} Wire;
static uint64_t integer(Wire *w, uint64_t v, unsigned n)
{
    unsigned char b[8];
    if (w->reading) {
        if (fread(b, 1, n, w->file) != n)
            w->ok = false;
        else {
            v = 0;
            for (unsigned i = 0; i < n; ++i)
                v = (v << 8) | b[i];
        }
    } else {
        for (unsigned i = 0; i < n; ++i)
            b[n - i - 1] = (unsigned char)(v >> (i * 8));
        if (fwrite(b, 1, n, w->file) != n)
            w->ok = false;
    }
    return v;
}
static void string(Wire *w, char *s, size_t capacity)
{
    size_t n = (size_t)integer(w, w->reading ? 0 : strlen(s), 4);
    if (n >= capacity) {
        w->ok = false;
        return;
    }
    if (w->reading) {
        if (fread(s, 1, n, w->file) != n || memchr(s, 0, n))
            w->ok = false;
        s[n] = 0;
    } else if (fwrite(s, 1, n, w->file) != n)
        w->ok = false;
}
static void diagnostic(Wire *w, BoatPluginDiagnostic *d)
{
    d->status = (BoatPluginStatus)integer(w, (unsigned)d->status, 4);
    if ((unsigned)d->status > BOAT_PLUGIN_SCHEMA)
        w->ok = false;
    string(w, d->file, sizeof(d->file));
    d->line = (int)integer(w, (unsigned)d->line, 4);
    string(w, d->field, sizeof(d->field));
    string(w, d->message, sizeof(d->message));
    d->cost.instructions = integer(w, d->cost.instructions, 8);
    d->cost.entry_instructions = integer(w, d->cost.entry_instructions, 8);
    d->cost.callback_instructions = integer(w, d->cost.callback_instructions, 8);
    d->cost.peak_bytes = (size_t)integer(w, d->cost.peak_bytes, 8);
    d->cost.leaked_bytes = (size_t)integer(w, d->cost.leaked_bytes, 8);
    d->cost.fields = (unsigned)integer(w, d->cost.fields, 4);
}
static bool files_wire(Wire *w, BoatPluginFiles *f)
{
    f->manifest_size = (size_t)integer(w, f->manifest_size, 4);
    f->source_size = (size_t)integer(w, f->source_size, 4);
    if (f->manifest_size > BOAT_PLUGIN_MANIFEST_MAX || f->source_size > BOAT_PLUGIN_SOURCE_MAX)
        return false;
    if (w->reading) {
        w->ok &= fread(f->manifest, 1, f->manifest_size, w->file) == f->manifest_size;
        w->ok &= fread(f->source, 1, f->source_size, w->file) == f->source_size;
        int next = fgetc(w->file);
        if (next == EOF) {
            w->ok &= !ferror(w->file);
            f->asset_size = 0;
        } else {
            if (ungetc(next, w->file) == EOF)
                w->ok = false;
            f->asset_size = (size_t)integer(w, 0, 4);
            if (!f->asset_size || f->asset_size > BOAT_PLUGIN_ASSET_BYTES_MAX)
                return false;
            w->ok &= fread(f->asset, 1, f->asset_size, w->file) == f->asset_size;
            w->ok &= fgetc(w->file) == EOF && !ferror(w->file);
        }
    } else {
        if (f->asset_size > BOAT_PLUGIN_ASSET_BYTES_MAX)
            return false;
        w->ok &= fwrite(f->manifest, 1, f->manifest_size, w->file) == f->manifest_size;
        w->ok &= fwrite(f->source, 1, f->source_size, w->file) == f->source_size;
        if (f->asset_size > 0) {
            integer(w, f->asset_size, 4);
            w->ok &= fwrite(f->asset, 1, f->asset_size, w->file) == f->asset_size;
        }
    }
    return w->ok;
}

// PC query request: manifest, source and expression, each with a 32-bit length. The reply is a
// diagnostic followed by the bounded rendered text.
static void query_write(Wire *w, const char *manifest, size_t manifest_size, const char *source,
    size_t source_size, const char *expression)
{
    integer(w, manifest_size, 4);
    integer(w, source_size, 4);
    integer(w, strlen(expression), 4);
    w->ok &= fwrite(manifest, 1, manifest_size, w->file) == manifest_size;
    w->ok &= fwrite(source, 1, source_size, w->file) == source_size;
    w->ok &= fwrite(expression, 1, strlen(expression), w->file) == strlen(expression);
}

static bool query_read(Wire *w, BoatPluginFiles *f, char *expression, size_t capacity)
{
    f->manifest_size = (size_t)integer(w, 0, 4);
    f->source_size = (size_t)integer(w, 0, 4);
    size_t expression_size = (size_t)integer(w, 0, 4);
    if (f->manifest_size > BOAT_PLUGIN_MANIFEST_MAX || f->source_size > BOAT_PLUGIN_SOURCE_MAX
        || expression_size >= capacity)
        return false;
    w->ok &= fread(f->manifest, 1, f->manifest_size, w->file) == f->manifest_size;
    w->ok &= fread(f->source, 1, f->source_size, w->file) == f->source_size;
    w->ok &= fread(expression, 1, expression_size, w->file) == expression_size;
    expression[expression_size] = 0;
    w->ok &= fgetc(w->file) == EOF && !ferror(w->file);
    return w->ok;
}

int boat_plugin_query_worker(void)
{
    boat_plugin_worker_binary_stdio();
    return boat_plugin_query_worker_streams(stdin, stdout);
}

int boat_plugin_query_worker_streams(FILE *input, FILE *output)
{
    BoatPluginFiles *f = calloc(1, sizeof(*f));
    char *expression = calloc(1, BOAT_PLUGIN_QUERY_MAX);
    char *text = calloc(1, BOAT_PLUGIN_QUERY_REPLY_MAX);
    BoatPluginDiagnostic d = { .status = BOAT_PLUGIN_IO };
    Wire in = { input, true, true }, out = { output, false, true };
    if (!f || !expression || !text || !query_read(&in, f, expression, BOAT_PLUGIN_QUERY_MAX))
        goto done;
    BoatPluginManifest manifest;
    if (boat_plugin_parse_manifest(f->manifest, f->manifest_size, NULL, &manifest, &d)
        != BOAT_PLUGIN_OK)
        goto done;
    if (boat_plugin_check_source(&manifest, f->source, f->source_size, &d) != BOAT_PLUGIN_OK)
        goto done;
    boat_plugin_lua_query(f->source, f->source_size, manifest.entry, expression,
        &boat_plugin_default_limits, text, BOAT_PLUGIN_QUERY_REPLY_MAX, &d);
done:
    integer(&out, BOAT_PLUGIN_WIRE_VERSION, 4);
    diagnostic(&out, &d);
    size_t size = d.status == BOAT_PLUGIN_OK ? strlen(text) : 0;
    integer(&out, size, 4);
    if (size)
        out.ok &= fwrite(text, 1, size, output) == size;
    if (fflush(output))
        out.ok = false;
    free(text);
    free(expression);
    free(f);
    return out.ok && d.status == BOAT_PLUGIN_OK ? 0 : 1;
}

int boat_plugin_stage_worker(void)
{
    boat_plugin_worker_binary_stdio();
    return boat_plugin_stage_worker_streams(stdin, stdout);
}

int boat_plugin_stage_worker_streams(FILE *input, FILE *output)
{
    BoatPluginFiles *f = calloc(1, sizeof(*f));
    BoatPluginDecoded *decoded = calloc(1, sizeof(*decoded));
    BoatPluginRevision *revision = calloc(1, sizeof(*revision));
    BoatPluginDiagnostic d = { .status = BOAT_PLUGIN_IO };
    BoatWorldResources resources = { 0 };
    Wire in = { input, true, true }, out = { output, false, true };
    if (!f || !decoded || !revision || !files_wire(&in, f))
        goto done;
    BoatPluginBundle bundle = boat_plugin_bundle(f);
    BoatPluginManifest m;
    if (boat_plugin_parse_manifest(f->manifest, f->manifest_size, NULL, &m, &d) != BOAT_PLUGIN_OK
        || boat_plugin_check_source(&m, f->source, f->source_size, &d) != BOAT_PLUGIN_OK)
        goto done;
    BoatPluginKind kind = boat_plugin_kind_parse(m.kind);
    if (kind == BOAT_PLUGIN_KIND_NONE) {
        d.status = BOAT_PLUGIN_MANIFEST;
        snprintf(d.file, sizeof(d.file), "plugin.json");
        snprintf(d.field, sizeof(d.field), "kind");
        snprintf(d.message, sizeof(d.message), "is not a supported kind");
        goto done;
    }
    // Rooms carry their own definition as data. Browser solo has no race trial or match.
    if (boat_plugin_worker_traits.solo_kinds_only
        && (kind == BOAT_PLUGIN_KIND_RACE || kind == BOAT_PLUGIN_KIND_MATCH)) {
        d.status = BOAT_PLUGIN_MANIFEST;
        snprintf(d.file, sizeof(d.file), "plugin.json");
        snprintf(d.field, sizeof(d.field), "kind");
        snprintf(d.message, sizeof(d.message),
            "%s packages are room content; join a room instead of importing one", m.kind);
        goto done;
    }
    if (!m.music_define && f->asset_size) {
        d.status = BOAT_PLUGIN_MANIFEST;
        snprintf(d.file, sizeof(d.file), "plugin.json");
        snprintf(d.field, sizeof(d.field), "assets");
        snprintf(d.message, sizeof(d.message), "unexpected asset payload without music.define");
        goto done;
    }
    if (m.music_define && (m.asset_count != 1 || f->asset_size != m.assets[0].bytes)) {
        d.status = BOAT_PLUGIN_SCHEMA;
        snprintf(d.file, sizeof(d.file), "%s", m.asset_count ? m.assets[0].path : "plugin.json");
        snprintf(d.field, sizeof(d.field), "%s", m.asset_count ? "bytes" : "assets");
        snprintf(d.message, sizeof(d.message), "missing or mismatched asset payload");
        goto done;
    }
    decoded->kind = kind;
    decoded->manifest_size = f->manifest_size;
    memcpy(decoded->manifest, f->manifest, f->manifest_size);
    decoded->source_size = bundle.source_size;
    memcpy(decoded->source, bundle.source, bundle.source_size);
    BoatPluginStatus status;
    switch (kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        status = boat_plugin_lua_voyage(bundle.source, bundle.source_size, m.entry,
            &boat_plugin_default_limits, &decoded->voyage, &d);
        if (status == BOAT_PLUGIN_OK)
            status = boat_plugin_decode_voyage(&m, &decoded->voyage, &revision->voyage, &d);
        break;
    case BOAT_PLUGIN_KIND_RACE:
        status = boat_plugin_lua_race(bundle.source, bundle.source_size, m.entry,
            &boat_plugin_default_limits, &decoded->race, &d);
        if (status == BOAT_PLUGIN_OK)
            status = boat_plugin_decode_race(&m, &decoded->race, &revision->race, &d);
        break;
    case BOAT_PLUGIN_KIND_FREE:
        status = boat_plugin_lua_free(bundle.source, bundle.source_size, m.entry,
            &boat_plugin_default_limits, &decoded->free, &d);
        if (status == BOAT_PLUGIN_OK)
            status = boat_plugin_decode_free(&m, &decoded->free, &revision->free, &d);
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        status = boat_plugin_lua_course(bundle.source, bundle.source_size, m.entry,
            &boat_plugin_default_limits, &decoded->course, &d);
        if (status == BOAT_PLUGIN_OK)
            status = boat_plugin_decode_course(&m, &decoded->course, &revision->course, &d);
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        // A match package takes the authority's --location unless its scene fixes one; the
        // isolated worker has neither, so rooms evaluate it directly on the authority.
        status = BOAT_PLUGIN_MANIFEST;
        d.status = status;
        snprintf(d.file, sizeof(d.file), "%s", "plugin.json");
        snprintf(d.field, sizeof(d.field), "%s", "kind");
        snprintf(d.message, sizeof(d.message), "%s",
            "match packages are evaluated by the room authority, not by the worker");
        break;
    default:
        status = BOAT_PLUGIN_MANIFEST;
        break;
    }
    if (status != BOAT_PLUGIN_OK)
        goto done;
    if (m.music_define) {
        BoatPluginCost cost = d.cost;
        status = boat_music_package_decode_manifest(
            &m, &bundle, f->asset, f->asset_size, &decoded->music, &d);
        d.cost.instructions += cost.instructions;
        d.cost.entry_instructions += cost.entry_instructions;
        d.cost.fields += cost.fields;
        d.cost.leaked_bytes += cost.leaked_bytes;
        if (cost.peak_bytes > d.cost.peak_bytes)
            d.cost.peak_bytes = cost.peak_bytes;
        if (status != BOAT_PLUGIN_OK)
            goto done;
        decoded->has_music = true;
        decoded->asset_size = f->asset_size;
        memcpy(decoded->asset, f->asset, f->asset_size);
    }
    revision->manifest = m;
    if (!boat_world_resources_init(&resources, boat_location_find(m.location))) {
        d.status = BOAT_PLUGIN_MEMORY;
        goto done;
    }
    switch (kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        status = boat_plugin_check_location(
            &revision->voyage, resources.definition, &resources.map, &d);
        break;
    case BOAT_PLUGIN_KIND_RACE:
        status = boat_plugin_race_check_location(
            &revision->race, resources.definition, &resources.map, &d);
        break;
    case BOAT_PLUGIN_KIND_FREE:
        status = boat_plugin_free_check_location(
            &revision->free, resources.definition, &resources.map, &d);
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        status = boat_plugin_course_check_location(
            &revision->course, resources.definition, &resources.map, &d);
        break;
    default:
        status = BOAT_PLUGIN_MANIFEST;
        break;
    }
    if (status != BOAT_PLUGIN_OK)
        goto done;
    if ((kind == BOAT_PLUGIN_KIND_VOYAGE || kind == BOAT_PLUGIN_KIND_FREE) && m.objective) {
        BoatPluginCost cost = d.cost;
        BoatPluginObjective probe = { .generation = 1,
            .rng = 12345,
            .timers_enabled = m.timers,
            .work_enabled = kind == BOAT_PLUGIN_KIND_FREE,
            .music_control_enabled = m.music_control,
            .state_version = m.state_version };
        status = boat_plugin_objective_step(&probe, bundle.source, bundle.source_size,
            BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, &d);
        d.cost.instructions += cost.instructions;
        d.cost.entry_instructions += cost.entry_instructions;
        d.cost.fields += cost.fields;
        if (cost.peak_bytes > d.cost.peak_bytes)
            d.cost.peak_bytes = cost.peak_bytes;
        if (status == BOAT_PLUGIN_OK && decoded->has_music && m.music_control)
            boat_music_package_check_objective(&decoded->music, &probe, &d);
    }
done:
    integer(&out, BOAT_PLUGIN_WIRE_VERSION, 4);
    diagnostic(&out, &d);
    if (d.status == BOAT_PLUGIN_OK) {
        size_t size = boat_plugin_wire_size(decoded);
        unsigned char *bytes = size && size <= BOAT_PLUGIN_STAGE_RESPONSE_MAX ? malloc(size) : NULL;
        size_t written = 0;
        if (!bytes || !boat_plugin_wire_encode(decoded, bytes, size, &written) || written != size
            || fwrite(bytes, 1, size, output) != size) {
            d.status = BOAT_PLUGIN_LIMIT;
            d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_LIMIT };
            snprintf(d.message, sizeof(d.message), "encoded definition exceeds the response limit");
            out.ok = false;
        }
        free(bytes);
    }
    if (fflush(output))
        out.ok = false;
    boat_world_resources_destroy(&resources);
    free(revision);
    free(decoded);
    free(f);
    return out.ok && d.status == BOAT_PLUGIN_OK ? 0 : 1;
}

struct BoatPluginStageJob {
    char expression[BOAT_PLUGIN_QUERY_MAX];
    char query_text[BOAT_PLUGIN_QUERY_REPLY_MAX];
    FILE *input, *output;
    BoatPluginWorker *worker;
    uint64_t epoch;
    unsigned base;
    double deadline;
    bool finished, query;
};

_Static_assert(sizeof(BoatPluginStageJob) <= (80u << 10), "staging request exceeds 80 KiB");

size_t boat_plugin_stage_bytes(const BoatPluginStageJob *job) { return job ? sizeof(*job) : 0; }

static int failure(BoatPluginStageJob *j, BoatPluginHost *host, const char *reason)
{
    if (host->depth && host->epoch == j->epoch && boat_plugin_host_active(host)->number == j->base)
        boat_plugin_host_discard(host);
    host->diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_IO };
    snprintf(host->diagnostic.message, sizeof(host->diagnostic.message), "%s", reason);
    j->finished = true;
    return -1;
}

// Hand the request already written to J's input to the backend. Query and staging differ only
// in the request bytes, the worker role and the browser pin.
static BoatPluginStageJob *launch(
    BoatPluginStageJob *j, const char *executable, BoatPluginWorkerRole role)
{
    long end = ftell(j->input);
    if (end < 0)
        goto failed;
    rewind(j->input);
    const unsigned pin[3] = { j->base, (unsigned)j->epoch, (unsigned)(j->epoch >> 32) };
    j->worker = boat_plugin_worker_start(executable, role, j->input, (size_t)end, j->output, pin);
    if (!j->worker)
        goto failed;
    return j;
failed:
    boat_plugin_stage_close(j);
    return NULL;
}

BoatPluginStageJob *boat_plugin_stage_start(
    const char *executable, const BoatPluginHost *host, const BoatPluginFiles *files, double now)
{
    if (!isfinite(now) || !files || (boat_plugin_worker_traits.needs_executable && !executable)
        || (!boat_plugin_worker_traits.launch_receipt && !host->depth))
        return NULL;
    BoatPluginStageJob *j = calloc(1, sizeof(*j));
    if (!j)
        return NULL;
    j->epoch = host->epoch;
    j->base = host->depth ? boat_plugin_host_active(host)->number : 0;
    j->deadline = now + boat_plugin_worker_traits.deadline;
    j->input = tmpfile();
    j->output = tmpfile();
    if (!j->input || !j->output)
        goto failed;
    Wire in = { j->input, false, true };
    if (!files_wire(&in, (BoatPluginFiles *)files) || fflush(j->input))
        goto failed;
    return launch(j, executable, BOAT_PLUGIN_WORKER_STAGE);
failed:
    boat_plugin_stage_close(j);
    return NULL;
}

int boat_plugin_stage_poll(BoatPluginStageJob *j, BoatPluginHost *host, double now)
{
    if (!j || j->finished)
        return -1;
    if (!isfinite(now) || now >= j->deadline)
        return failure(j, host, "isolated staging deadline");
    if (host->epoch != j->epoch
        || (host->depth ? boat_plugin_host_active(host)->number : 0) != j->base)
        return failure(j, host, "stale staging base revision");
    const char *reason = "worker poll failed";
    BoatPluginWorkerState state = boat_plugin_worker_poll(j->worker, j->output, &reason);
    if (state == BOAT_PLUGIN_WORKER_RUNNING)
        return 0;
    if (state != BOAT_PLUGIN_WORKER_SUCCEEDED && state != BOAT_PLUGIN_WORKER_FAILED)
        return failure(j, host, reason);
    bool success = state == BOAT_PLUGIN_WORKER_SUCCEEDED;
    j->finished = true;
    // Fixed maximum response even if a broken worker writes more.
    if (fseek(j->output, 0, SEEK_END) || ftell(j->output) > (long)BOAT_PLUGIN_STAGE_RESPONSE_MAX)
        return failure(j, host, "worker output exceeds limit");
    long end = ftell(j->output);
    rewind(j->output);
    Wire out = { j->output, true, true };
    if (integer(&out, 0, 4) != BOAT_PLUGIN_WIRE_VERSION)
        out.ok = false;
    BoatPluginDiagnostic d = { 0 };
    diagnostic(&out, &d);
    long at = ftell(j->output);
    size_t wire_size = at >= 0 && end >= at ? (size_t)(end - at) : 0;
    unsigned char *wire
        = wire_size && wire_size <= BOAT_PLUGIN_STAGE_RESPONSE_MAX ? malloc(wire_size) : NULL;
    if (wire && fread(wire, 1, wire_size, j->output) != wire_size)
        wire_size = 0;
    if (!out.ok || fgetc(j->output) != EOF || ferror(j->output)
        || (d.status == BOAT_PLUGIN_OK) != success) {
        free(wire);
        return failure(j, host, "invalid isolated worker response");
    }
    host->diagnostic = d;
    if (!success) {
        free(wire);
        boat_plugin_host_discard(host);
        return -1;
    }
    BoatPluginDecoded *decoded = calloc(1, sizeof(*decoded));
    BoatPluginRevision *r = calloc(1, sizeof(*r));
    bool ok = wire && decoded && r && boat_plugin_wire_decode(wire, wire_size, decoded, &d)
        && boat_plugin_decoded_revision(decoded, r, &d);
    free(wire);
    if (ok && decoded->kind != host->kind)
        ok = false;
    if (ok) {
        switch (decoded->kind) {
        case BOAT_PLUGIN_KIND_VOYAGE:
            ok = boat_plugin_check_location(&r->voyage, host->location, host->map, &d)
                == BOAT_PLUGIN_OK;
            break;
        case BOAT_PLUGIN_KIND_RACE:
            ok = boat_plugin_race_check_location(&r->race, host->location, host->map, &d)
                == BOAT_PLUGIN_OK;
            break;
        case BOAT_PLUGIN_KIND_FREE:
            ok = boat_plugin_free_check_location(&r->free, host->location, host->map, &d)
                == BOAT_PLUGIN_OK;
            break;
        case BOAT_PLUGIN_KIND_COURSE:
            ok = boat_plugin_course_check_location(&r->course, host->location, host->map, &d)
                == BOAT_PLUGIN_OK;
            break;
        case BOAT_PLUGIN_KIND_MATCH:
            ok = boat_plugin_match_check_location(&r->match, host->location, host->map, &d)
                == BOAT_PLUGIN_OK;
            break;
        default:
            ok = false;
            break;
        }
    }
    // A receipt belongs only to this request/host epoch; the public host never accepts a digest
    // or caller-supplied revision as evidence. No Lua runs in this completion path.
    if (ok && !host->depth && !j->base && !j->epoch) {
        // Browser launch consumes a prepared worker receipt; there is no launch-time Lua VM.
        ok = boat_plugin_host_start_decoded(host, host->location, host->map, r);
    } else if (ok)
        ok = boat_plugin_host_stage_decoded(host, r, j->base, j->epoch);
    else {
        boat_plugin_host_discard(host);
        host->diagnostic = d;
    }
    free(decoded);
    boat_plugin_revision_release(r);
    free(r);
    return ok ? 1 : -1;
}

BoatPluginStageJob *boat_plugin_query_start(const char *executable, const char *manifest,
    size_t manifest_size, const char *source, size_t source_size, const char *expression,
    double now)
{
    if ((boat_plugin_worker_traits.needs_executable && !executable) || !manifest || !source
        || !expression || !isfinite(now) || manifest_size > BOAT_PLUGIN_MANIFEST_MAX
        || source_size > BOAT_PLUGIN_SOURCE_MAX || strlen(expression) >= BOAT_PLUGIN_QUERY_MAX)
        return NULL;
    BoatPluginStageJob *j = calloc(1, sizeof(*j));
    if (!j)
        return NULL;
    j->query = true;
    snprintf(j->expression, sizeof(j->expression), "%s", expression);
    j->deadline = now + boat_plugin_worker_traits.deadline;
    j->input = tmpfile();
    j->output = tmpfile();
    if (!j->input || !j->output)
        goto failed;
    Wire in = { j->input, false, true };
    query_write(&in, manifest, manifest_size, source, source_size, j->expression);
    if (!in.ok || fflush(j->input))
        goto failed;
    return launch(j, executable, BOAT_PLUGIN_WORKER_QUERY);
failed:
    boat_plugin_stage_close(j);
    return NULL;
}

// Read one completed query reply from OUTPUT. Both the native child and the browser worker
// produce the same wire, so this is the one parser.
static int query_parse(
    FILE *output, bool success, char *text, size_t capacity, BoatPluginDiagnostic *result)
{
    if (fseek(output, 0, SEEK_END) || ftell(output) > (long)BOAT_PLUGIN_QUERY_REPLY_MAX + 8192)
        return -1;
    long end = ftell(output);
    rewind(output);
    Wire out = { output, true, true };
    if (integer(&out, 0, 4) != BOAT_PLUGIN_WIRE_VERSION)
        out.ok = false;
    BoatPluginDiagnostic d = { 0 };
    diagnostic(&out, &d);
    long at = ftell(output);
    size_t size = at >= 0 && end >= at ? (size_t)(end - at) : 0;
    unsigned char *bytes = size ? malloc(size) : NULL;
    if (bytes && fread(bytes, 1, size, output) != size)
        size = 0;
    size_t reported = size >= 4
        ? (size_t)bytes[0] << 24 | (size_t)bytes[1] << 16 | (size_t)bytes[2] << 8 | (size_t)bytes[3]
        : 0;
    if (!out.ok || fgetc(output) != EOF || ferror(output) || (d.status == BOAT_PLUGIN_OK) != success
        || reported + 4 != size || reported >= capacity
        || reported >= BOAT_PLUGIN_QUERY_REPLY_MAX) {
        free(bytes);
        return -1;
    }
    if (reported)
        memcpy(text, bytes + 4, reported);
    text[reported] = 0;
    free(bytes);
    if (result)
        *result = d;
    return success ? 1 : -1;
}

int boat_plugin_query_poll(
    BoatPluginStageJob *j, char *text, size_t capacity, BoatPluginDiagnostic *result, double now)
{
    if (!j || !j->query || !text)
        return -1;
    if (!isfinite(now) || now >= j->deadline) {
        j->finished = true;
        if (result && boat_plugin_worker_traits.query_deadline_message) {
            result->status = BOAT_PLUGIN_IO;
            snprintf(result->message, sizeof(result->message), "worker deadline exceeded");
        }
        return -1;
    }
    const char *reason = NULL;
    BoatPluginWorkerState state = boat_plugin_worker_poll(j->worker, j->output, &reason);
    if (state == BOAT_PLUGIN_WORKER_RUNNING)
        return 0;
    j->finished = true;
    if (state != BOAT_PLUGIN_WORKER_SUCCEEDED && state != BOAT_PLUGIN_WORKER_FAILED)
        return -1;
    return query_parse(j->output, state == BOAT_PLUGIN_WORKER_SUCCEEDED, text, capacity, result);
}

void boat_plugin_stage_close(BoatPluginStageJob *j)
{
    if (!j)
        return;
    // The backend kills/reaps or terminates a live worker before the files it writes are closed.
    boat_plugin_worker_close(j->worker);
    if (j->input)
        fclose(j->input);
    if (j->output)
        fclose(j->output);
    free(j);
}
