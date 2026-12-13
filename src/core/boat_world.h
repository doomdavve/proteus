#ifndef PROTEUS_BOAT_WORLD_H
#define PROTEUS_BOAT_WORLD_H

#include "core/boat_generated_world.h"
#include "core/boat_location.h"
#include "core/boat_scene_definition.h"
#include "core/boat_water.h"

// Caller-owned physical resources of one location: its definition and, when mapped, the
// collision map prepared from its description. Worlds, sessions, fleets and all their copies
// borrow it read-only; create it before them and destroy it after the last borrower. Never
// shallow-copy an initialized owner; borrow it by pointer.
typedef struct {
    const BoatWorldDefinition *definition;
    BoatMap map; // Ready exactly when the definition is mapped.
    uint64_t generation; // The run-time world it borrows; 0 for any other location.
} BoatWorldResources;

// False, leaving RESOURCES zeroed, for a missing definition, a mapped flag that disagrees with
// the map description, a closed run-time world, or a map that cannot be prepared. The basin
// allocates nothing.
bool boat_world_resources_init(
    BoatWorldResources *resources, const BoatWorldDefinition *definition);
// The same, spending the collision index from WORK (boat_map_init_work).
bool boat_world_resources_init_work(
    BoatWorldResources *resources, const BoatWorldDefinition *definition, BoatWork *work);
// Safe on a zeroed, failed or already destroyed owner.
void boat_world_resources_destroy(BoatWorldResources *resources);
bool boat_world_resources_ready(const BoatWorldResources *resources);

// Where a free run begins and where a reset returns: a generated world's spawn or one of its
// named starts. Position and heading are in the simulation's frame.
typedef struct {
    const char *name; // The chosen start's name (borrowed from the world); NULL for the spawn.
    BoatVec2 position;
    float heading;
} BoatLaunch;

// Hull clearance in metres a start needs from shore, the routing radius of player craft.
#define BOAT_START_CLEARANCE 6.0f
// Whether START is finite, on navigable water of RESOURCES' map with BOAT_START_CLEARANCE.
bool boat_world_start_valid(const BoatWorldResources *resources, const BoatGeneratedStart *start);
// Why a start is refused (BOAT_START_OK when it is not), for the caller to report.
typedef enum {
    BOAT_START_OK,
    BOAT_START_UNNAMED,
    BOAT_START_NOT_FINITE,
    BOAT_START_NO_WORLD, // RESOURCES are not ready or not a mapped location.
    BOAT_START_NOT_WATER // Not navigable with BOAT_START_CLEARANCE.
} BoatStartReason;
BoatStartReason boat_world_start_reason(
    const BoatWorldResources *resources, const BoatGeneratedStart *start);
const char *boat_start_reason_text(BoatStartReason reason);
// Check every named start of RESOURCES' generated world. Writes up to CAPACITY refused starts to
// REFUSED (any may be NULL with CAPACITY 0) and returns how many are refused in all; 0 for a
// world with none or a map that is not generated.
typedef struct {
    const char *name;
    BoatStartReason reason;
} BoatStartRefusal;
size_t boat_world_refused_starts(
    const BoatWorldResources *resources, BoatStartRefusal *refused, size_t capacity);
// Choose a launch in RESOURCES' generated world: NAME (matched ignoring case) or, for NULL or
// "", the spawn. False, leaving OUT untouched, for an unknown name or a world that is not
// generated. A start that is not valid water falls back to the spawn: OUT is the spawn and
// *REJECTED (if not NULL) its name, else NULL. The compiled world's spawn is trusted.
bool boat_world_launch(
    const BoatWorldResources *resources, const char *name, BoatLaunch *out, const char **rejected);

// One physical environment. Assignment clones it: the water history is held by value and the
// resources, arcade wake objects are borrowed, never owned or freed here.
typedef struct {
    const BoatWorldDefinition *definition; // Always resources->definition.
    const BoatWorldResources *resources; // Shoreline queries use resources->map.
    const struct BoatCombat *combat; // Optional presentation view; simulation uses fleet state.
    BoatWater water; // Settings plus the legacy D3 trail history that boats publish into.
    // L1.3: the accepted authored scene, borrowed until the session rebinds or exits. NULL keeps
    // every compiled marina default. Physics and presentation read this same pointer.
    const BoatSceneDefinition *scene;
} BoatWorld;

// RESOURCES must be ready.
void boat_world_init(BoatWorld *world, const BoatWorldResources *resources, BoatWater water);
// Start over with WATER, keeping the borrowed resources.
void boat_world_restart(BoatWorld *world, BoatWater water);
// True when the surface moves: ambient/scripted/D3/object sources.
bool boat_world_displaced(const BoatWorld *world);
// Study water with the definition's current and crossing-source placement.
BoatWater boat_world_test_water(
    const BoatWorldDefinition *definition, bool waves, bool current, bool crossing);

#endif
