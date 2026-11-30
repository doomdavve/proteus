#ifndef PROTEUS_BOAT_GENERATED_WORLD_H
#define PROTEUS_BOAT_GENERATED_WORLD_H

#include "core/boat_map.h"
#include "raylib.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct BoatSceneDefinition;

typedef struct {
    const char *name;
    Vector2 position; // Navigable approach point, simulation X/Z.
    float radius; // First-arrival radius in metres.
} BoatArchipelagoPlace;

typedef struct {
    Vector3 position, normal; // Pane centre and outward normal in renderer coordinates.
    float width, height;
    uint32_t seed; // Stable room identity, shared with Outer's residential occupancy recipe.
} BoatArchipelagoWindow;

typedef struct {
    Vector3 position; // Lantern centre in renderer coordinates, matched to the baked tower.
    float width;
} BoatArchipelagoLantern;

typedef struct {
    Vector3 start, end; // Simulation X/Z, walking-surface Y; presentation reflects X.
    float period, phase;
    Color coat;
    float pause; // Seconds at each destination; remainder of period is the return walk.
    bool carry;
    unsigned point_count; // Zero retains the two-endpoint shore route.
    Vector3 points[24]; // Surveyed simulation-space footway, including quay/ramp heights.
} BoatArchipelagoResident;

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
// Caches still key on MAP's address, so two live worlds must not share MAP or LIFE. Its
// storage must outlive everything built from it, in this order: BoatWorldDefinition (whose map is
// MAP), BoatWorldResources (the collision index, still owned as in core/boat_world.h), then
// worlds, sessions and views. Destroy in reverse. The compiled snapshot lives for the process.
typedef struct BoatGeneratedWorld {
    BoatGeneratedIdentity identity;
    const BoatMapDescription *map; // Navigation water, shared by collision and scenery checks.
    // Presentation water: MAP's leading triangles, then sea below solid decks. Not for navigation.
    const BoatMapDescription *water_surface;
    const struct BoatSceneDefinition *life; // Native local life: berths, vessels, services.
    Vector2 spawn; // Free-boating start, simulation X/Z.
    float spawn_heading; // Path convention: forward is (sin, -cos).
    BoatGeneratedGround ground;
    const BoatArchipelagoPlace *places; // Stable order, home first.
    size_t place_count;
    const Vector3 (*moorings)[2]; // Two renderer-space tie points per LIFE berth, by index.
    size_t mooring_count;
    // Optional lists: only the first COUNT entries may be read, and the pointer may be NULL at 0.
    const BoatArchipelagoWindow *windows;
    size_t window_count;
    const BoatArchipelagoLantern *lanterns;
    size_t lantern_count;
    const BoatArchipelagoResident *residents;
    size_t resident_count;
} BoatGeneratedWorld;

// The generated world MAP is the navigation water of, or NULL (no map, or any other map).
const BoatGeneratedWorld *boat_generated_world(const BoatMapDescription *map);
// Bilinear height in metres at a simulation X/Z position; zero outside the table.
float boat_generated_ground(const BoatGeneratedGround *ground, Vector2 position);

#endif
