#ifndef PROTEUS_BOAT_GENERATED_WORLD_H
#define PROTEUS_BOAT_GENERATED_WORLD_H

#include "core/boat_map.h"
#include "core/boat_types.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct BoatSceneDefinition;

typedef struct {
    const char *name;
    BoatVec2 position; // Navigable approach point, simulation X/Z.
    float radius; // First-arrival radius in metres.
} BoatArchipelagoPlace;

// A named place to launch from, in addition to the spawn.
typedef struct {
    const char *name; // Non-empty, unique in the world; matched ignoring case.
    BoatVec2 position; // Simulation X/Z, navigable water with hull clearance.
    float heading; // As SPAWN_HEADING.
} BoatGeneratedStart;

typedef struct {
    BoatVec3 position, normal; // Pane centre and outward normal in renderer coordinates.
    float width, height;
    uint32_t seed; // Stable room identity, shared with Outer's residential occupancy recipe.
} BoatArchipelagoWindow;

typedef struct {
    BoatVec3 position; // Lantern centre in renderer coordinates, matched to the baked tower.
    float width;
} BoatArchipelagoLantern;

typedef struct {
    BoatVec3 start, end; // Simulation X/Z, walking-surface Y; presentation reflects X.
    float period, phase;
    BoatColor coat;
    float pause; // Seconds at each destination; remainder of period is the return walk.
    bool carry;
    unsigned point_count; // Zero retains the two-endpoint shore route.
    BoatVec3 points[24]; // Surveyed simulation-space footway, including quay/ramp heights.
} BoatArchipelagoResident;

// Things of a village that the wind moves. The values are those of a world pack.
typedef enum {
    BOAT_PROP_SMOKE, // From a chimney or a pot. SIZE is how thick, 1 for a chimney.
    BOAT_PROP_FLAG, // SIZE metres of cloth.
    BOAT_PROP_WASHING, // On a line of SIZE metres along HEADING.
    BOAT_PROP_KINDS
} BoatVillagePropKind;

typedef struct {
    unsigned kind;
    BoatVec3 position; // Renderer coordinates: the top of the chimney or pole, one end of the line.
    float heading, size;
    BoatColor color, second;
    uint32_t seed;
} BoatVillageProp;

// Conservative terrain heights in centimetres, row by row from (X0, Z0) in simulation X/Z.
typedef struct {
    const unsigned short *cm; // columns * rows samples.
    int columns, rows;
    float x0, z0, step;
} BoatGeneratedGround;

// Which generation produced a snapshot. An unset field is unknown, never a default: seed 0 is a
// real seed. Compiled bakes leave everything unset because their headers do not carry it.
typedef struct {
    bool seed_set;
    uint32_t seed;
    unsigned recipe; // Generator recipe revision; 0 is unset.
    char content_sha256[65]; // Lower-case hex of the producer's content digest; "" is unset.
} BoatGeneratedIdentity;

// One complete generated world, filled from compiled headers or from arrays loaded or generated
// at run time. It holds data only: no files, allocation or collision index.
//
// Ownership: the caller owns this struct and everything it points to; the snapshot borrows all of
// it and frees nothing. A shallow copy is another view of the same storage.
//
// Linkage: MAP->generated must point back here. Consumers reach the world through that link, never
// by comparing addresses, so set it again in every copy of a description: a copied map whose link
// still names another world's snapshot is not a generated map. WATER_SURFACE leaves it NULL.
//
// Lifetime: fill it completely, then treat it and its storage as immutable and fixed in memory.
// Two live worlds must not share MAP or LIFE. A world whose storage will be freed or refilled must
// be opened before use and closed before that (boat_generated_world_open below). Its
// storage must outlive everything built from it, in this order: BoatWorldDefinition (whose map is
// MAP), BoatWorldResources (the collision index, still owned as in core/boat_world.h), then
// worlds, sessions and views. Destroy in reverse. The compiled snapshot lives for the process and
// is never opened or closed.
typedef struct BoatGeneratedWorld {
    BoatGeneratedIdentity identity;
    const BoatMapDescription *map; // Navigation water, shared by collision and scenery checks.
    // Presentation water: MAP's leading triangles, then sea below solid decks. Not for navigation.
    const BoatMapDescription *water_surface;
    const struct BoatSceneDefinition *life; // Native local life: berths, vessels, services.
    BoatVec2 spawn; // Free-boating start, simulation X/Z.
    float spawn_heading; // Path convention: forward is (sin, -cos).
    BoatGeneratedGround ground;
    const BoatArchipelagoPlace *places; // Stable order, home first.
    size_t place_count;
    const BoatVec3 (*moorings)[2]; // Two renderer-space tie points per LIFE berth, by index.
    size_t mooring_count;
    // Optional lists: only the first COUNT entries may be read, and the pointer may be NULL at 0.
    const BoatArchipelagoWindow *windows;
    size_t window_count;
    const BoatArchipelagoLantern *lanterns;
    size_t lantern_count;
    const BoatArchipelagoResident *residents;
    size_t resident_count;
    const BoatVillageProp *props;
    size_t prop_count;
    // Named starts besides SPAWN; zero or NULL means only the spawn. A start is checked when it
    // is chosen (boat_world_launch), never trusted.
    const BoatGeneratedStart *starts;
    size_t start_count;
} BoatGeneratedWorld;

// What the people of a place make of the player: for the scene and the radio.
typedef struct {
    const char *name;
    BoatVec2 position; // As the place's.
    unsigned regard; // 0, a stranger, to BOAT_PLACE_REGARD.
    const char *radio; // Pip's words on the way in, or NULL for his own.
    bool goal; // Where the player is on the way to.
} BoatPlaceStanding;
#define BOAT_PLACE_REGARD 5

typedef struct {
    const BoatPlaceStanding *places; // Every place that may be somebody's home.
    size_t count;
} BoatStandings;

// The generated world MAP is the navigation water of, or NULL (no map, or any other map).
const BoatGeneratedWorld *boat_generated_world(const BoatMapDescription *map);

// Run-time worlds. Opening gives the world a generation, and everything that keeps MAP's address
// across calls keeps the generation beside it, so a later world at the same address is a new one.
// Who counts: boat_world_resources_init, the scenery, atlas and ambient slots, WaterfrontScenery,
// WaterfrontGpuScene and BoatMinimap borrow on load or bind and return on destroy or unbind.
// Sessions and their copies borrow the resources, which must outlive them, so they count through
// them. Who checks: close, and boat_scenery_release for the packs. Generation 0 (compiled maps) is
// never counted: a borrow always succeeds and nothing has to be returned. Not thread-safe: use
// run-time worlds from the thread that draws.
#define BOAT_GENERATED_WORLDS 4 // Open at once.

// Number WORLD's two maps, MAP and SURFACE, which it must already link to (and MAP back to it).
// False, changing nothing, for a missing or wrong link, a world that is open already, or
// BOAT_GENERATED_WORLDS open worlds.
bool boat_generated_world_open(
    const BoatGeneratedWorld *world, BoatMapDescription *map, BoatMapDescription *surface);
// False, changing nothing, while anything borrows WORLD or it is not open; its storage must then
// stay. True: nothing holds it, its generation is retired, and the caller may free or refill it.
bool boat_generated_world_close(const BoatGeneratedWorld *world);
// Borrow or return a generation. Borrowing fails for a closed one; returning 0 or a closed one
// does nothing.
bool boat_generated_borrow(uint64_t generation);
void boat_generated_return(uint64_t generation);
unsigned boat_generated_borrows(uint64_t generation);

// Bilinear height in metres at a simulation X/Z position; zero outside the table.
float boat_generated_ground(const BoatGeneratedGround *ground, BoatVec2 position);

#endif
