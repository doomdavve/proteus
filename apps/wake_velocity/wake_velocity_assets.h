#ifndef WAKE_VELOCITY_ASSETS_H
#define WAKE_VELOCITY_ASSETS_H
// Where the maps come from. A native game has every one on disk; a browser downloads a place's
// when it is chosen, which these calls wait for.

#include "core/boat_world.h"

#include <stdbool.h>

// Every map is on disk, so their files can be read before one is chosen.
bool wake_assets_installed(void);
// Load the scenery a session at LOCATION needs from the directory ASSETS. False without it; the
// cause is boat_scenery_last_cause.
bool wake_assets_load_map(const BoatWorldDefinition *location, const char *assets);
// Have the world pack PATH and the files beside it ready to be read, or missing.
void wake_assets_need_world(const char *path);

#endif
