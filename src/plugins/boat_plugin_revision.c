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

void boat_plugin_revision_retain(const BoatPluginRevision *revision)
{
    boat_plugin_music_retain(revision->music);
    boat_plugin_texts_retain(revision->texts);
    if (revision->text)
        ++revision->text->refs;
}

void boat_plugin_revision_release(BoatPluginRevision *revision)
{
    if (!revision)
        return;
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
    destination->music = source->music;
    destination->has_music = source->has_music;
    destination->texts = source->texts;
    destination->text = source->text;
    destination->source = source->source;
    destination->source_size = source->source_size;
}
