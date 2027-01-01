#include "plugins/boat_plugin_host.h"
#include "plugins/boat_music_package.h"
#include "plugins/boat_plugin_load.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOTS (BOAT_PLUGIN_UNDO + 2)

static void accumulate_cost(BoatPluginDiagnostic *d, BoatPluginCost previous)
{
    d->cost.instructions += previous.instructions;
    d->cost.entry_instructions += previous.entry_instructions;
    d->cost.fields += previous.fields;
    d->cost.leaked_bytes += previous.leaked_bytes;
    if (previous.peak_bytes > d->cost.peak_bytes)
        d->cost.peak_bytes = previous.peak_bytes;
}

static bool load_revision(BoatPluginHost *host, const BoatPluginBundle *bundle, const char *asset,
    size_t asset_size, BoatPluginRevision *revision)
{
    BoatPluginDiagnostic *d = &host->diagnostic;
    BoatPluginStatus status;
    switch (host->kind) {
    case BOAT_PLUGIN_KIND_RACE:
        status = boat_plugin_load_race(bundle, NULL, &revision->race, d);
        break;
    case BOAT_PLUGIN_KIND_FREE:
        status = boat_plugin_load_free(bundle, NULL, &revision->free, d);
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        status = boat_plugin_load_course(bundle, NULL, &revision->course, d);
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        status = boat_plugin_load_match(bundle, NULL, &revision->match, d);
        break;
    case BOAT_PLUGIN_KIND_VOYAGE:
    default:
        status = boat_plugin_load_voyage(bundle, NULL, &revision->voyage, d);
        break;
    }
    if (status != BOAT_PLUGIN_OK)
        return false;
    BoatPluginManifest manifest;
    if (boat_plugin_parse_manifest(bundle->manifest, bundle->manifest_size, NULL, &manifest, d)
        != BOAT_PLUGIN_OK)
        return false;
    revision->manifest = manifest;
    BoatPluginCost cost = d->cost;
    switch (host->kind) {
    case BOAT_PLUGIN_KIND_RACE:
        status = boat_plugin_race_check_location(&revision->race, host->location, host->map, d);
        break;
    case BOAT_PLUGIN_KIND_FREE:
        status = boat_plugin_free_check_location(&revision->free, host->location, host->map, d);
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        status = boat_plugin_course_check_location(&revision->course, host->location, host->map, d);
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        status = boat_plugin_match_check_location(&revision->match, host->location, host->map, d);
        break;
    case BOAT_PLUGIN_KIND_VOYAGE:
    default:
        status = boat_plugin_check_location(&revision->voyage, host->location, host->map, d);
        break;
    }
    d->cost = cost; // Location validation clears diagnostics, but did not undo the Lua work.
    if (status != BOAT_PLUGIN_OK)
        return false;
    if (!manifest.music_define && asset_size) {
        *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_MANIFEST, .cost = cost };
        snprintf(d->file, sizeof(d->file), "plugin.json");
        snprintf(d->field, sizeof(d->field), "assets");
        snprintf(d->message, sizeof(d->message), "unexpected asset payload without music.define");
        return false;
    }
    BoatMusicPackage *music = NULL;
    if (manifest.music_define) {
        if (!asset || asset_size != manifest.assets[0].bytes) {
            *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_SCHEMA, .cost = cost };
            snprintf(d->file, sizeof(d->file), "%s", manifest.assets[0].path);
            snprintf(d->field, sizeof(d->field), "bytes");
            snprintf(d->message, sizeof(d->message), "missing or mismatched asset payload");
            return false;
        }
        music = calloc(1, sizeof(*music));
        if (!music) {
            *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_MEMORY, .cost = cost };
            snprintf(d->message, sizeof(d->message), "not enough memory for music package");
            return false;
        }
        status = boat_music_package_decode_manifest(&manifest, bundle, asset, asset_size, music, d);
        accumulate_cost(d, cost);
        cost = d->cost;
        if (status != BOAT_PLUGIN_OK) {
            free(music);
            return false;
        }
        revision->music = boat_plugin_music_create(music, asset, asset_size);
        if (!revision->music) {
            free(music);
            *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_MEMORY, .cost = cost };
            snprintf(d->message, sizeof(d->message), "not enough memory for music asset");
            return false;
        }
        revision->has_music = true;
    }
    bool free_objective = host->kind == BOAT_PLUGIN_KIND_FREE && revision->free.manifest.objective;
    if ((host->kind == BOAT_PLUGIN_KIND_VOYAGE && revision->voyage.manifest.objective)
        || free_objective) {
        BoatPluginObjective probe = { .generation = 1,
            .rng = 12345,
            .timers_enabled = !free_objective && revision->voyage.manifest.timers,
            .work_enabled = free_objective && !revision->free.manifest.places,
            .places_enabled = free_objective && revision->free.manifest.places,
            .music_control_enabled = revision->manifest.music_control,
            .state_version = free_objective ? revision->free.manifest.state_version
                                            : revision->voyage.manifest.state_version };
        status = boat_plugin_objective_step(&probe, bundle->source, bundle->source_size,
            BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, NULL, d);
        accumulate_cost(d, cost);
        if (status == BOAT_PLUGIN_OK && music && manifest.music_control)
            status = boat_music_package_check_objective(music, &probe, d);
        if (status != BOAT_PLUGIN_OK) {
            free(music);
            boat_plugin_revision_release(revision);
            return false;
        }
    }
    if ((host->kind == BOAT_PLUGIN_KIND_VOYAGE && revision->voyage.manifest.objective)
        || free_objective || manifest.music_define) {
        if (!boat_plugin_revision_set_source(revision, bundle->source, bundle->source_size)) {
            free(music);
            boat_plugin_revision_release(revision);
            *d = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_MEMORY, .cost = d->cost };
            snprintf(d->message, sizeof(d->message), "not enough memory for the source");
            return false;
        }
    }
    free(music);
    return true;
}

static void copy_revision(
    BoatPluginHost *host, BoatPluginRevision *out, const BoatPluginRevision *in)
{
    out->manifest = in->manifest;
    boat_plugin_revision_share(out, in);
    switch (host->kind) {
    case BOAT_PLUGIN_KIND_RACE:
        out->race = in->race;
        break;
    case BOAT_PLUGIN_KIND_FREE:
        out->free = in->free;
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        out->course = in->course;
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        out->match = in->match;
        break;
    case BOAT_PLUGIN_KIND_VOYAGE:
    default:
        boat_plugin_voyage_copy(&out->voyage, &in->voyage);
        break;
    }
}

static BoatPluginChange classify(
    const BoatPluginHost *host, const BoatPluginRevision *a, const BoatPluginRevision *b)
{
    BoatPluginChange change;
    switch (host->kind) {
    case BOAT_PLUGIN_KIND_RACE:
        change = boat_plugin_race_classify(&a->race, &b->race);
        break;
    case BOAT_PLUGIN_KIND_FREE:
        change = boat_plugin_free_classify(&a->free, &b->free);
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        change = boat_plugin_course_classify(&a->course, &b->course);
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        change = boat_plugin_match_classify(&a->match, &b->match);
        break;
    case BOAT_PLUGIN_KIND_VOYAGE:
    default:
        change = boat_plugin_classify(&a->voyage, &b->voyage);
        break;
    }
    bool voyage = host->kind == BOAT_PLUGIN_KIND_VOYAGE;
    // Preserve the existing gull-cue exemption. Appearance data must not exempt changed
    // callback source from the established migration/restart policy.
    bool cosmetic_scene = voyage && change == BOAT_PLUGIN_RENAMED && a->voyage.has_scene
        && b->voyage.has_scene
        && boat_scene_same_except_cosmetics(&a->voyage.scene, &b->voyage.scene, false);
    if (voyage && change < BOAT_PLUGIN_RESTART_VOYAGE && !cosmetic_scene
        && (a->voyage.manifest.objective || b->voyage.manifest.objective)
        && (a->voyage.manifest.objective != b->voyage.manifest.objective
            || a->voyage.manifest.timers != b->voyage.manifest.timers
            || a->voyage.manifest.music_control != b->voyage.manifest.music_control
            || a->voyage.manifest.state_version != b->voyage.manifest.state_version
            || a->source_size != b->source_size || memcmp(a->source, b->source, a->source_size)))
        change = a->voyage.manifest.objective && b->voyage.manifest.objective && b->voyage.migrates
            ? BOAT_PLUGIN_MIGRATE
            : BOAT_PLUGIN_RESTART_VOYAGE;
    if (change < BOAT_PLUGIN_LIVE
        && (a->has_music != b->has_music
            || (a->has_music && a->music && b->music
                && strcmp(a->music->package.digest, b->music->package.digest) != 0)
            || a->manifest.music_control != b->manifest.music_control))
        change = BOAT_PLUGIN_LIVE;
    return change;
}

static bool start_with(BoatPluginHost *host, const BoatWorldDefinition *location,
    const BoatMap *map, const BoatPluginBundle *bundle, const char *asset, size_t asset_size)
{
    // Clear in place: a compound literal duplicates the revision history on the stack.
    memset(host, 0, sizeof(*host));
    host->location = location;
    host->map = map;
    BoatPluginManifest manifest;
    if (boat_plugin_parse_manifest(
            bundle->manifest, bundle->manifest_size, NULL, &manifest, &host->diagnostic)
        != BOAT_PLUGIN_OK)
        return false;
    host->kind = boat_plugin_kind_parse(manifest.kind);
    BoatPluginRevision revision = { 0 };
    if (!load_revision(host, bundle, asset, asset_size, &revision)) {
        boat_plugin_revision_release(&revision);
        return false;
    }
    copy_revision(host, &host->slots[0], &revision);
    boat_plugin_revision_release(&revision);
    host->slots[0].number = host->numbered = 1;
    host->depth = 1;
    return true;
}

bool boat_plugin_host_start(BoatPluginHost *host, const BoatWorldDefinition *location,
    const BoatMap *map, const BoatPluginBundle *bundle)
{
    return start_with(host, location, map, bundle, NULL, 0);
}

bool boat_plugin_host_start_files(BoatPluginHost *host, const BoatWorldDefinition *location,
    const BoatMap *map, const BoatPluginFiles *files)
{
    if (!files)
        return false;
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    return start_with(host, location, map, &bundle, files->asset, files->asset_size);
}

void boat_plugin_host_destroy(BoatPluginHost *host)
{
    if (!host)
        return;
    for (unsigned i = 0; i < SLOTS; ++i)
        boat_plugin_revision_release(&host->slots[i]);
    memset(host, 0, sizeof(*host));
}

bool boat_plugin_host_start_decoded(BoatPluginHost *host, const BoatWorldDefinition *location,
    const BoatMap *map, const BoatPluginRevision *revision)
{
    memset(host, 0, sizeof(*host));
    host->kind = boat_plugin_kind_parse(revision->manifest.kind);
    if (host->kind == BOAT_PLUGIN_KIND_NONE)
        return false;
    host->location = location;
    host->map = map;
    copy_revision(host, &host->slots[0], revision);
    host->slots[0].number = host->numbered = 1;
    host->depth = 1;
    host->diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    return true;
}

BoatPluginHostMemory boat_plugin_host_memory(const BoatPluginHost *host)
{
    BoatPluginHostMemory memory = { .reserved_bytes = sizeof(*host) };
    for (unsigned slot = 0; slot < SLOTS; ++slot) {
        bool live = host->held && slot == host->held_slot;
        for (unsigned i = 0; i < host->depth; ++i)
            live |= host->history[i] == slot;
        if (live) {
            ++memory.retained_revisions;
            memory.retained_source_bytes += host->slots[slot].source_size;
            if (host->kind == BOAT_PLUGIN_KIND_FREE)
                memory.retained_cast_bytes += boat_cast_bytes(&host->slots[slot].free.cast);
        }
    }
    return memory;
}

static unsigned active_slot(const BoatPluginHost *host) { return host->history[host->depth - 1]; }

const BoatPluginRevision *boat_plugin_host_active(const BoatPluginHost *host)
{
    return &host->slots[active_slot(host)];
}

const BoatPluginRevision *boat_plugin_host_held(const BoatPluginHost *host)
{
    return host->held ? &host->slots[host->held_slot] : NULL;
}

void boat_plugin_host_discard(BoatPluginHost *host) { host->held = host->undo = false; }

// A slot neither in the history nor holding a staged candidate.
static unsigned free_slot(const BoatPluginHost *host)
{
    for (unsigned slot = 0;; ++slot) {
        bool used = host->held && !host->undo && slot == host->held_slot;
        for (unsigned i = 0; i < host->depth; ++i)
            used |= host->history[i] == slot;
        if (!used)
            return slot; // SLOTS exceeds the history by one, so one is always free.
    }
}

static bool stage_with(
    BoatPluginHost *host, const BoatPluginBundle *bundle, const char *asset, size_t asset_size)
{
    BoatPluginRevision candidate = { 0 };
    if (!load_revision(host, bundle, asset, asset_size, &candidate)) {
        boat_plugin_revision_release(&candidate);
        boat_plugin_host_discard(host);
        return false;
    }
    bool ok = boat_plugin_host_stage_decoded(
        host, &candidate, boat_plugin_host_active(host)->number, host->epoch);
    boat_plugin_revision_release(&candidate);
    return ok;
}

bool boat_plugin_host_stage(BoatPluginHost *host, const BoatPluginBundle *bundle)
{
    return stage_with(host, bundle, NULL, 0);
}

bool boat_plugin_host_stage_files(BoatPluginHost *host, const BoatPluginFiles *files)
{
    if (!files)
        return false;
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    return stage_with(host, &bundle, files->asset, files->asset_size);
}

bool boat_plugin_host_stage_decoded(
    BoatPluginHost *host, const BoatPluginRevision *candidate, unsigned base, uint64_t epoch)
{
    if (host->epoch != epoch || boat_plugin_host_active(host)->number != base)
        return false;
    const BoatPluginRevision *active = boat_plugin_host_active(host);
    host->change = classify(host, active, candidate);
    // A candidate identical to the one already held keeps its number.
    const BoatPluginRevision *held = boat_plugin_host_held(host);
    bool repeated = held && !host->undo && classify(host, held, candidate) == BOAT_PLUGIN_UNCHANGED;
    boat_plugin_host_discard(host);
    if (host->change == BOAT_PLUGIN_UNCHANGED || host->change == BOAT_PLUGIN_INCOMPATIBLE)
        return true;
    unsigned slot = free_slot(host);
    BoatPluginRevision *revision = &host->slots[slot];
    unsigned number = repeated ? held->number : ++host->numbered;
    copy_revision(host, revision, candidate);
    revision->number = number;
    host->held = true;
    host->held_slot = slot;
    host->base = active->number;
    return true;
}

bool boat_plugin_host_undo(BoatPluginHost *host)
{
    boat_plugin_host_discard(host);
    if (host->depth < 2)
        return false;
    unsigned slot = host->history[host->depth - 2];
    host->change = classify(host, boat_plugin_host_active(host), &host->slots[slot]);
    host->diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    host->held = host->undo = true;
    host->held_slot = slot;
    host->base = boat_plugin_host_active(host)->number;
    return true;
}

const BoatPluginRevision *boat_plugin_host_commit(BoatPluginHost *host)
{
    if (!host->held || host->base != boat_plugin_host_active(host)->number) {
        boat_plugin_host_discard(host);
        return NULL;
    }
    ++host->epoch;
    if (host->undo) {
        --host->depth; // The previous revision is active again.
    } else {
        if (host->depth == BOAT_PLUGIN_UNDO + 1) {
            memmove(host->history, host->history + 1, (host->depth - 1) * sizeof(host->history[0]));
            --host->depth;
        }
        host->history[host->depth++] = host->held_slot;
    }
    boat_plugin_host_discard(host);
    host->diagnostic = (BoatPluginDiagnostic) { .status = BOAT_PLUGIN_OK };
    return boat_plugin_host_active(host);
}

void boat_plugin_watch_start(BoatPluginWatch *watch, uint64_t key, double now)
{
    *watch = (BoatPluginWatch) {
        .next_poll = now + BOAT_PLUGIN_POLL, .changed = now, .seen = key, .staged = key
    };
}

bool boat_plugin_watch_due(BoatPluginWatch *watch, double now)
{
    if (now < watch->next_poll)
        return false;
    watch->next_poll = now + BOAT_PLUGIN_POLL;
    return true;
}

bool boat_plugin_watch_settled(BoatPluginWatch *watch, uint64_t key, double now)
{
    if (key != watch->seen) {
        watch->seen = key;
        watch->changed = now;
        return false;
    }
    if (key == watch->staged || now - watch->changed < BOAT_PLUGIN_SETTLE)
        return false;
    watch->staged = key;
    return true;
}

void boat_plugin_watch_staged(BoatPluginWatch *watch, uint64_t key)
{
    watch->seen = watch->staged = key;
}

static void fold(uint64_t *hash, const void *bytes, size_t size)
{
    const unsigned char *p = bytes;
    for (size_t i = 0; i < size; ++i) {
        *hash ^= p[i];
        *hash *= 1099511628211ull;
    }
}

uint64_t boat_plugin_read_key(
    BoatPluginStatus status, const BoatPluginFiles *files, const BoatPluginDiagnostic *diagnostic)
{
    uint64_t hash = 14695981039346656037ull;
    unsigned char code = (unsigned char)status;
    fold(&hash, &code, 1);
    if (status == BOAT_PLUGIN_OK) {
        uint64_t sizes[3] = { files->manifest_size, files->source_size, files->asset_size };
        fold(&hash, sizes, sizeof(sizes));
        fold(&hash, files->manifest, files->manifest_size);
        fold(&hash, files->source, files->source_size);
        if (files->asset_size)
            fold(&hash, files->asset, files->asset_size);
    } else {
        fold(&hash, diagnostic->file, strlen(diagnostic->file));
        fold(&hash, diagnostic->message, strlen(diagnostic->message));
    }
    return hash;
}
