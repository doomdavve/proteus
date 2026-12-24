#include "wake_velocity/wake_velocity_assets.h"

#include "scenery/boat_scenery.h"

bool wake_assets_installed(void) { return true; }

// Every location's: a joined room picks its own.
bool wake_assets_load_map(const BoatWorldDefinition *location, const char *assets)
{
    (void)location;
    return boat_scenery_load_all(assets);
}

void wake_assets_need_world(const char *path) { (void)path; }
