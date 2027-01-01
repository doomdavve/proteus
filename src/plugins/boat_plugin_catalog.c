#include "plugins/boat_plugin_catalog.h"

#include "plugins/boat_plugin_wire.h"

#include <stdlib.h>
#include <string.h>

const BoatPluginCatalogEntry *boat_plugin_catalog_at(unsigned index)
{
    return index < boat_plugin_catalog_count ? &boat_plugin_catalog_table[index] : NULL;
}

const BoatPluginCatalogEntry *boat_plugin_catalog_find(const char *id)
{
    if (!id)
        return NULL;
    for (unsigned i = 0; i < boat_plugin_catalog_count; ++i)
        if (!strcmp(boat_plugin_catalog_table[i].id, id))
            return &boat_plugin_catalog_table[i];
    return NULL;
}

const BoatPluginCatalogEntry *boat_plugin_catalog_default(BoatPluginKind kind, const char *location)
{
    const char *id = NULL;
    if (!location || (!strcmp(location, "archipelago") && kind != BOAT_PLUGIN_KIND_FREE))
        return NULL;
    if (kind == BOAT_PLUGIN_KIND_FREE)
        id = !strcmp(location, "basin")        ? BOAT_PLUGIN_DEFAULT_BASIN_FREE
            : !strcmp(location, "outer")       ? "proteus.outer-free"
            : !strcmp(location, "archipelago") ? BOAT_PLUGIN_DEFAULT_ARCHIPELAGO_FREE
                                               : NULL;
    else if (kind == BOAT_PLUGIN_KIND_VOYAGE && !strcmp(location, "outer"))
        id = BOAT_PLUGIN_DEFAULT_OUTER_VOYAGE;
    else if (kind == BOAT_PLUGIN_KIND_COURSE && !strcmp(location, "basin"))
        id = BOAT_PLUGIN_DEFAULT_BASIN_COURSE;
    else if (kind == BOAT_PLUGIN_KIND_RACE && !strcmp(location, "outer"))
        id = BOAT_PLUGIN_DEFAULT_RACE;
    else if (kind == BOAT_PLUGIN_KIND_MATCH)
        id = BOAT_PLUGIN_DEFAULT_MATCH;
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find(id);
    if (!entry || boat_plugin_kind_parse(entry->kind) != kind)
        return NULL;
    // A match package without a scene serves every location.
    bool any = kind == BOAT_PLUGIN_KIND_MATCH && !strcmp(entry->location, "any");
    if (!any && strcmp(entry->location, location))
        return NULL;
    return entry;
}

const BoatPluginCatalogEntry *boat_plugin_catalog_work_default(const char *location)
{
    if (!location)
        return NULL;
    const char *id = !strcmp(location, "basin") ? BOAT_PLUGIN_DEFAULT_BASIN_WORK
        : !strcmp(location, "outer")            ? BOAT_PLUGIN_DEFAULT_OUTER_WORK
                                                : NULL;
    const BoatPluginCatalogEntry *entry = boat_plugin_catalog_find(id);
    if (!entry || strcmp(entry->location, location))
        return NULL;
    return entry;
}

bool boat_plugin_catalog_decode(const BoatPluginCatalogEntry *entry, BoatPluginRevision *revision,
    BoatPluginDiagnostic *diagnostic)
{
    if (!entry || !entry->wire || !entry->wire_size)
        return false;
    BoatPluginDecoded *decoded = malloc(sizeof(*decoded));
    if (!decoded)
        return false;
    bool ok = boat_plugin_wire_decode(entry->wire, entry->wire_size, decoded, diagnostic);
    if (ok
        && (boat_plugin_kind_parse(entry->kind) != decoded->kind
            || strcmp(entry->id, decoded->parsed.id)))
        ok = false;
    if (ok)
        ok = boat_plugin_decoded_revision(decoded, revision, diagnostic);
    boat_plugin_decoded_release(decoded);
    free(decoded);
    if (ok && entry->text_count) {
        revision->texts = boat_plugin_texts_create(&entry->texts[0], NULL, diagnostic);
        if (!revision->texts) {
            boat_plugin_revision_release(revision);
            ok = false;
        }
    }
    return ok;
}

bool boat_plugin_catalog_language(
    const BoatPluginCatalogEntry *entry, BoatPluginRevision *revision, const char *language)
{
    for (unsigned i = 0; i < entry->text_count; ++i)
        if (!strcmp(entry->texts[i].language, language)) {
            BoatPluginTexts *texts
                = boat_plugin_texts_create(&entry->texts[0], i ? &entry->texts[i] : NULL, NULL);
            if (!texts)
                return false;
            boat_plugin_texts_release(revision->texts);
            revision->texts = texts;
            return true;
        }
    return false;
}
