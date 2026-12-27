#ifndef PROTEUS_BOAT_LOCATION_H
#define PROTEUS_BOAT_LOCATION_H

#include "core/boat_map.h"
#include "core/boat_types.h"
#include <stdbool.h>

#define BOAT_BASIN_HALF_X 120.0f
#define BOAT_BASIN_HALF_Z 80.0f
// The chase camera's default height in every place, metres.
#define BOAT_CAMERA_HEIGHT 5.0f

typedef enum {
    BOAT_LOCATION_BASIN,
    BOAT_LOCATION_OUTER,
    BOAT_LOCATION_ARCHIPELAGO,
    BOAT_LOCATION_COUNT
} BoatLocationId;

// Immutable, process-lifetime location record. Worlds borrow it; nothing stores an active one.
// Mapped records bind their compiled water descriptions; collision caches are prepared
// from it by their owners (boat_map_init). The Eriksberg river crop (waterfront_city.h) is not a
// location: it is the river kit's layout source inside the outer map and a validator fixture.
typedef struct {
    BoatLocationId id;
    const char *name; // Command-line spelling.
    const char *title; // Player-facing spelling, upper-case ASCII.
    bool mapped; // Shoreline comes from MAP; native local actors are selected by map identity.
    const BoatMapDescription *map; // Non-NULL exactly when mapped; NULL for the basin.
    BoatVec2 half_extent; // Basin wall half-sizes in simulation X/Z; zero for mapped records.
    BoatVec2 spawn; // Free-boating start position in simulation X/Z.
    BoatVec2 fleet_spawn; // Multiplayer start area; the outer fleet starts in open river water.
    // Authored current/crossing-source placement for opt-in water tests.
    float current_center;
    BoatVec2 wake_offset;
    // A3.5j: river life upstream of the Eriksberg crop (ferries, a schooner, Hisingsbron's lift),
    // which the player collides with; copied into the world's water (BoatWater.upstream).
    bool upstream;
    // Presentation companion values; physics never reads these.
    float camera_distance; // The height is BOAT_CAMERA_HEIGHT.
    float far_plane;
    BoatColor particle_water; // Base colour that foam and spray fade from.
} BoatWorldDefinition;

const BoatWorldDefinition *boat_location(BoatLocationId id);
// NULL for an unknown name.
const BoatWorldDefinition *boat_location_find(const char *name);

#endif
