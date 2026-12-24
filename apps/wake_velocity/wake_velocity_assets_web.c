#include "wake_velocity/wake_velocity_assets.h"

#include "core/waterfront_outer.h"
#include "scenery/boat_scenery.h"

#include <emscripten.h>
#include <stdio.h>
#include <string.h>

// Downloads the files the page lists under the asset directory NAME, unless it has them already
// (web/shell.js). A failure shows as a missing file.
// clang-format off
EM_ASYNC_JS(void, download, (const char *name), { await Module.downloadAssets(UTF8ToString(name)); })
// clang-format on

bool wake_assets_installed(void) { return false; }

bool wake_assets_load_map(const BoatWorldDefinition *location, const char *assets)
{
    if (location->mapped) {
        char name[128];
        snprintf(name, sizeof(name), "geometry/%s/", location->name);
        download(name);
        if (waterfront_kit_ground(location->map))
            download("geometry/river/"); // It lays out the river kit (boat_scenery_load_location).
    }
    return boat_scenery_load_location(location, assets);
}

void wake_assets_need_world(const char *path)
{
    const char *name = strstr(path, "worlds/"), *end = strrchr(path, '/');
    char directory[512];
    if (!name || end < name || (size_t)(end - name) + 2 > sizeof(directory))
        return; // Not one of the page's.
    snprintf(directory, sizeof(directory), "%.*s/", (int)(end - name), name);
    download(directory);
}
