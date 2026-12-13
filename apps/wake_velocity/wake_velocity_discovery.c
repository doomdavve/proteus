#include "wake_velocity/wake_velocity_discovery.h"

#include "core/boat_generated_world.h"

const char *wake_discovery_update(
    WakeDiscovery *discovery, const BoatMapDescription *map, BoatVec2 position, double now)
{
    const BoatGeneratedWorld *world = boat_generated_world(map);
    if (!world)
        return NULL;
    const BoatArchipelagoPlace *places = world->places;
    size_t count = places ? world->place_count : 0;
    // Recovering the boat rewinds the session clock, but does not erase the trip's visits.
    if (now < discovery->previous_time)
        discovery->notice = 0;
    discovery->previous_time = now;
    for (size_t i = 0; i < count && i < 32; ++i) {
        uint32_t bit = UINT32_C(1) << i;
        float dx = position.x - places[i].position.x;
        float dz = position.y - places[i].position.y;
        if (!(discovery->visited & bit)
            && dx * dx + dz * dz <= places[i].radius * places[i].radius) {
            discovery->visited |= bit;
            discovery->notice = (unsigned)i + 1;
            discovery->until = now + 6;
            break;
        }
    }
    return discovery->notice && discovery->notice <= count && now < discovery->until
        ? places[discovery->notice - 1].name
        : NULL;
}
