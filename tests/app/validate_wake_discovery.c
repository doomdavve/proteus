#include "core/boat_archipelago.h"
#include "core/waterfront_outer.h"
#include "wake_velocity/wake_velocity_discovery.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void second_world(void)
{
    // Positions no Skerry Reach place can share: far from the shipped bake's islands.
    static const BoatArchipelagoPlace own[]
        = { { "BRYGGAN", { 9000, 9000 }, 40 }, { "UDDEN", { 9500, 8000 }, 40 } };
    BoatGeneratedWorld world = { .places = own, .place_count = 2 };
    BoatMapDescription map = { .generated = &world };
    world.map = &map;
    const BoatMapDescription *skerry = boat_archipelago_world.map;
    BoatVec2 home = boat_archipelago_world.places[0].position;
    WakeDiscovery trip = { 0 };
    // Skerry Reach's own home is nothing here, and this world's place is nothing there.
    assert(!wake_discovery_update(&trip, &map, home, 0));
    assert(!trip.visited);
    assert(!wake_discovery_update(&trip, skerry, own[0].position, 0));
    const char *name = wake_discovery_update(&trip, &map, own[0].position, 1);
    assert(name && !strcmp(name, "BRYGGAN") && trip.visited == 1);
    name = wake_discovery_update(&trip, &map, own[1].position, 2);
    assert(name && !strcmp(name, "UDDEN") && trip.visited == 3);
    // A map that is no generated world, a copied map still naming another snapshot, and NULL.
    BoatMapDescription copy = map;
    WakeDiscovery none = { 0 };
    assert(!wake_discovery_update(&none, &copy, own[0].position, 0));
    assert(!wake_discovery_update(&none, NULL, own[0].position, 0));
    assert(!none.visited);

    // No places: zero count with a NULL array, and a count with a NULL array, discover nothing.
    BoatGeneratedWorld empty = { 0 }, missing = { .place_count = 5 };
    BoatMapDescription empty_map = { .generated = &empty }, missing_map = { .generated = &missing };
    empty.map = &empty_map;
    missing.map = &missing_map;
    WakeDiscovery quiet = { 0 };
    assert(!wake_discovery_update(&quiet, &empty_map, (BoatVec2) { 0, 0 }, 0));
    assert(!wake_discovery_update(&quiet, &missing_map, (BoatVec2) { 0, 0 }, 1));
    assert(!quiet.visited && !quiet.notice);
    // A notice from a larger world does not read past a smaller one.
    WakeDiscovery stale = { .notice = 7, .until = 100 };
    assert(!wake_discovery_update(&stale, &map, (BoatVec2) { 0, 0 }, 1));

    // Only the first 32 places can be remembered; the 33rd never reads or sets a bit.
    static BoatArchipelagoPlace many[33];
    static char names[33][8];
    for (int i = 0; i < 33; ++i) {
        snprintf(names[i], sizeof(names[i]), "P%d", i);
        many[i] = (BoatArchipelagoPlace) { names[i], { (float)i * 1000, 5000 }, 10 };
    }
    BoatGeneratedWorld big = { .places = many, .place_count = 33 };
    BoatMapDescription big_map = { .generated = &big };
    big.map = &big_map;
    WakeDiscovery all = { 0 };
    for (int i = 0; i < 32; ++i) {
        name = wake_discovery_update(&all, &big_map, many[i].position, 10.0 * (i + 1));
        assert(name && !strcmp(name, names[i]));
    }
    assert(all.visited == UINT32_MAX);
    assert(!wake_discovery_update(&all, &big_map, many[32].position, 400));
    assert(all.visited == UINT32_MAX);
}

int main(void)
{
    const BoatArchipelagoPlace *places = boat_archipelago_world.places;
    size_t count = boat_archipelago_world.place_count;
    const BoatMapDescription *skerry = boat_archipelago_world.map;
    assert(count >= 3 && count <= 16);
    WakeDiscovery trip = { 0 };
    assert(!wake_discovery_update(&trip, &waterfront_outer_map, places[0].position, 0));
    assert(!trip.visited);
    const char *name = wake_discovery_update(&trip, skerry, places[0].position, 0);
    assert(name && !strcmp(name, places[0].name));
    assert(trip.visited == 1);
    assert(wake_discovery_update(&trip, skerry, places[0].position, 5.99));
    assert(!wake_discovery_update(&trip, skerry, places[0].position, 6));
    // Leaving and returning to home never retriggers its notice on the same trip.
    BoatVec2 sea = { 100000, 100000 };
    assert(!wake_discovery_update(&trip, skerry, sea, 8));
    assert(!wake_discovery_update(&trip, skerry, places[0].position, 10));
    // A distinct destination is found, while time rewind/recovery retains the visited set.
    name = wake_discovery_update(&trip, skerry, places[1].position, 15);
    assert(name && !strcmp(name, places[1].name));
    assert((trip.visited & 3) == 3);
    assert(!wake_discovery_update(&trip, skerry, places[0].position, 0));
    assert((trip.visited & 3) == 3);
    WakeDiscovery next_trip = { 0 };
    assert(wake_discovery_update(&next_trip, skerry, places[0].position, 0));
    second_world();
    puts("wake_discovery=ok");
    return 0;
}
