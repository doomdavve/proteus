// What the title asks about the fetched servers, native and in the browser.
#include "wake_velocity/wake_velocity_servers.h"

#include <stdio.h>

int wake_servers_count(void) { return (int)wake_servers_list()->count; }

bool wake_servers_compatible(int index, int protocol, int physics)
{
    const BoatDirectoryList *list = wake_servers_list();
    return index >= 0 && (unsigned)index < list->count && list->entries[index].protocol == protocol
        && list->entries[index].physics == physics;
}

void wake_servers_text(int index, WakeServerField field, char *out, size_t size)
{
    const BoatDirectoryList *list = wake_servers_list();
    const char *value = "";
    if (index >= 0 && (unsigned)index < list->count) {
        const BoatDirectoryEntry *entry = &list->entries[index];
        value = field == WAKE_SERVER_NAME      ? entry->name
            : field == WAKE_SERVER_DESCRIPTION ? entry->description
                                               : entry->address;
    }
    snprintf(out, size, "%s", value);
}
