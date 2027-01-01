#include "plugins/boat_plugin_revision.h"

#include <stdlib.h>
#include <string.h>

struct BoatPluginText {
    unsigned refs;
    char bytes[];
};

static void text_release(BoatPluginText *text)
{
    if (text && !--text->refs)
        free(text);
}

bool boat_plugin_revision_set_source(BoatPluginRevision *revision, const char *source, size_t size)
{
    BoatPluginText *text = NULL;
    if (size) {
        text = malloc(sizeof(*text) + size);
        if (!text)
            return false;
        text->refs = 1;
        memcpy(text->bytes, source, size);
    }
    text_release(revision->text);
    revision->text = text;
    revision->source = text ? text->bytes : "";
    revision->source_size = size;
    return true;
}

// The record of another kind has something else where a cast would be.
static bool has_cast(const BoatPluginRevision *revision)
{
    return boat_plugin_kind_parse(revision->manifest.kind) == BOAT_PLUGIN_KIND_FREE;
}

void boat_plugin_revision_retain(const BoatPluginRevision *revision)
{
    if (has_cast(revision))
        boat_cast_retain(&revision->free.cast);
    boat_plugin_music_retain(revision->music);
    boat_plugin_texts_retain(revision->texts);
    if (revision->text)
        ++revision->text->refs;
}

void boat_plugin_revision_release(BoatPluginRevision *revision)
{
    if (!revision)
        return;
    if (has_cast(revision))
        boat_cast_release(&revision->free.cast);
    boat_plugin_music_release(revision->music);
    revision->music = NULL;
    revision->has_music = false;
    boat_plugin_texts_release(revision->texts);
    revision->texts = NULL;
    text_release(revision->text);
    revision->text = NULL;
    revision->source = NULL;
    revision->source_size = 0;
}

void boat_plugin_revision_share(BoatPluginRevision *destination, const BoatPluginRevision *source)
{
    if (destination == source)
        return;
    boat_plugin_revision_retain(source); // First, in case both hold the same.
    boat_plugin_revision_release(destination);
    if (has_cast(source))
        destination->free.cast = source->free.cast;
    destination->music = source->music;
    destination->has_music = source->has_music;
    destination->texts = source->texts;
    destination->text = source->text;
    destination->source = source->source;
    destination->source_size = source->source_size;
}
