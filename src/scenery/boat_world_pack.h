#ifndef PROTEUS_BOAT_WORLD_PACK_H
#define PROTEUS_BOAT_WORLD_PACK_H

// Loads a world pack (docs/PROCEDURAL_WORLD.md#world-pack-format) into an open generated world. A
// pack is untrusted: its hash detects damage and authenticates nothing. Drawing thread only.
#include "core/boat_generated_world.h"
#include "core/boat_location.h"
#include "core/boat_scene_definition.h"
#include "core/boat_world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOAT_WORLD_PACK_BYTES (32u << 20) // Largest file.
// Most work one load may cost, in core/boat_work.h's units. docs/PROCEDURAL_WORLD.md#work-budget
// has the measurements behind it.
#define BOAT_WORLD_PACK_WORK UINT64_C(800000000)

typedef enum {
    BOAT_WORLD_PACK_OK,
    BOAT_WORLD_PACK_FILE, // "missing", "not_a_file", "unreadable" or "size" (before reading).
    BOAT_WORLD_PACK_FORMAT, // RULE is the one of docs/PROCEDURAL_WORLD.md#validity.
    BOAT_WORLD_PACK_LIFE, // "routes", "flocks" or "services": the core's own validators.
    BOAT_WORLD_PACK_OPEN, // Load state, terrain_patch, terrain_mesh, scenery or collision.
    BOAT_WORLD_PACK_CHECK, // RULE is a boat_world_check violation, the first of VIOLATIONS.
    BOAT_WORLD_PACK_MEMORY,
    // The pack costs more than BOAT_WORLD_PACK_WORK. RULE is the step that was spending: "inflate",
    // "index" or one of boat_world_check; TEXT starts with its item in brackets.
    BOAT_WORLD_PACK_BUDGET
} BoatWorldPackStage;

// Why a pack was refused. RULE is stable text; TAG is the section ("" for the header, the table or
// the world as a whole) and OFFSET the byte in the file where the refused item starts.
typedef struct {
    BoatWorldPackStage stage;
    char rule[32];
    char tag[5];
    uint64_t offset;
    size_t violations;
    uint64_t work; // Spent until then.
    char text[224];
} BoatWorldPackFailure;

// One loaded world and everything it points to. Caller-owned and fixed in memory: zero it before
// its first load, and free or move it only once boat_world_pack_leave has returned true. Read the
// members; only the functions below write them.
typedef struct {
    BoatGeneratedWorld world; // Identity from the pack; open.
    BoatWorldDefinition definition; // The Skerry Reach location with this world's map and spawn.
    BoatWorldResources resources; // Ready; sessions borrow them.
    unsigned terrain_version; // Explicit runtime overlay, zero for an ordinary load.
    char coast_recipe[24];
    BoatMapDescription map, surface;
    BoatOceanLimit ocean; // What map.ocean points to, for a pack with open sea round it.
    Mesh3D water, surface_mesh, scenery;
    BoatSceneDefinition life;
    void *arena; // Everything else, in one block.
    size_t arena_bytes;
    uint64_t work; // Spent by the load.
} BoatWorldPack;

// The format's rules alone, as tools/world_pack.py applies them: opens nothing. FAILURE may be NULL
// in every function here.
// The budget is the only exception: it also bounds the decoding here.
bool boat_world_pack_verify(const void *bytes, size_t size, BoatWorldPackFailure *failure);
// The same for a regular file of at most BOAT_WORLD_PACK_BYTES.
bool boat_world_pack_verify_file(const char *path, BoatWorldPackFailure *failure);
// Fill PACK, which must be zeroed or left, with a checked world: the format, the core's route,
// flock and service validators, then open, scenery, collision map and boat_world_check, which must
// find nothing. Version 1 packs carry no water atlas or ambient occlusion; boat_world_pack_load
// also loads the optional water_atlas.bin beside the file (tools/water_atlas_bake --pack). True:
// the world is open and ready. False: PACK is zeroed (untouched if it was loaded) and nothing is
// open or allocated. BYTES are not kept.
bool boat_world_pack_load_bytes(
    BoatWorldPack *pack, const void *bytes, size_t size, BoatWorldPackFailure *failure);
// The same with another work budget than BOAT_WORLD_PACK_WORK, for tests and measurements.
bool boat_world_pack_load_work(BoatWorldPack *pack, const void *bytes, size_t size, uint64_t limit,
    BoatWorldPackFailure *failure);
// The same from a regular file of at most BOAT_WORLD_PACK_BYTES.
bool boat_world_pack_load(BoatWorldPack *pack, const char *path, BoatWorldPackFailure *failure);
// Native solo trial. Apply the explicit TERRAIN sidecar before opening the world.
// A missing or mismatched sidecar fails the load. NULL selects an ordinary load.
bool boat_world_pack_load_terrain(
    BoatWorldPack *pack, const char *path, const char *terrain, BoatWorldPackFailure *failure);
// Give a loaded PACK's definition its own command-line and player-facing spelling, borrowed until
// it is left. Loading copies Skerry Reach's.
void boat_world_pack_name(BoatWorldPack *pack, const char *name, const char *title);
// Return the resources, release the scenery and its sidecars, close the world and free everything,
// in that order; PACK is zeroed. False, changing nothing, while a view, chart or other resources
// borrow the world. Sessions borrow PACK's resources uncounted: destroy them first. True for a
// PACK that is not loaded.
bool boat_world_pack_leave(BoatWorldPack *pack);

// One line for a player or a log, without the file's name.
void boat_world_pack_failure_text(const BoatWorldPackFailure *failure, char *text, size_t size);

#endif
