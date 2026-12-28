#ifndef PROTEUS_WORLD_MAKE_H
#define PROTEUS_WORLD_MAKE_H

#include "worldgen/terrain_mesh.h"
#include "worldgen/traffic.h"
#include "worldgen/world_style.h"

// Makes a whole world from a style and a seed. A seed has numbered candidates; the first that gets
// through every step is its world. The same input gives the same world on one machine.

// Each of the seeds 1 to 64 has a world among its first 20. The Python bake tries only seven.
enum { WORLD_CANDIDATES = 24 };

typedef enum {
    MAKE_COAST,
    MAKE_TERRAIN,
    MAKE_SETTLE,
    MAKE_TRAFFIC,
    MAKE_FINISH, // Mountains and the sea around.
    MAKE_INSPECT, // By the caller.
    MAKE_STEPS
} WorldMakeStep;

// How far it is, from 0 to 1, never less than before. False stops the work.
typedef bool (*WorldProgress)(void *context, WorldMakeStep step, double done);

typedef enum {
    MAKE_DONE,
    MAKE_BAD_INPUT,
    MAKE_NO_MEMORY,
    MAKE_STOPPED,
    MAKE_NO_WORLD // Every candidate failed: see the tries.
} WorldMakeStatus;

typedef enum {
    CANDIDATE_MADE,
    CANDIDATE_COAST, // Not accepted: too few islands, passages or harbours.
    CANDIDATE_NO_RUN, // No harbour with open water ahead.
    CANDIDATE_UNSETTLED, // See LAY.
    CANDIDATE_NO_START, // No place to begin facing the first village.
    CANDIDATE_NO_RANGE, // The land is too narrow for mountains, or they would not fit the mesh.
    CANDIDATE_OCEAN, // The sea around does not join.
    CANDIDATE_REFUSED // By the caller.
} CandidateFault;

typedef struct {
    int32_t fault, lay; // CandidateFault and WorldStatus.
} WorldCandidate;

// A place on the map, with where to arrive at it.
typedef struct {
    char name[SETTLE_NAME];
    AtlasPoint at;
    double radius;
    bool start; // Whether HEADING, in radians, is known. The first place has none.
    double heading;
} WorldPlace;

typedef struct {
    uint32_t seed;
    int32_t tried; // The last of CANDIDATES is the one made.
    WorldCandidate candidates[WORLD_CANDIDATES];
    // As the game draws it: X reflected, water first. It owns its arrays.
    TerrainMesh mesh;
    AtlasPoint spawn;
    double heading;
    int32_t place_count;
    WorldPlace places[SETTLE_PLANS]; // The first village first.
    World *world; // For its settlements and windows. The ground it was laid on is gone.
    Traffic *traffic;
} MadeWorld;

typedef enum { INSPECT_KEEP, INSPECT_REFUSE, INSPECT_NO_MEMORY } WorldInspection;

typedef struct {
    const WorldStyle *style;
    uint32_t seed;
    WorldProgress progress; // Or NULL.
    // The caller's own look at a finished world, or NULL. It can refuse one, and the next candidate
    // is tried.
    WorldInspection (*inspect)(void *context, const MadeWorld *made);
    void *context;
} WorldOrder;

// Any thread. *MADE is there after MAKE_NO_WORLD too, for its candidates. Free it with
// world_made_free, which accepts NULL.
WorldMakeStatus world_make(const WorldOrder *order, MadeWorld **made);
void world_made_free(MadeWorld *made);

#endif
