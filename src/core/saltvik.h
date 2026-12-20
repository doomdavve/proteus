#ifndef PROTEUS_SALTVIK_H
#define PROTEUS_SALTVIK_H

#include "core/boat_scene_definition.h"
#include "core/saltvik_itinerary.h"

// The registered Saltvik service supplies departure opportunities.
// The bound service in an already validated scene, or NULL.
const BoatSceneService *saltvik_service(const BoatSceneDefinition *scene);

enum { SALTVIK_BOX = 3, SALTVIK_CAPACITY = 12, SALTVIK_HISTORY = 32, SALTVIK_OPTIONS = 3 };

typedef struct {
    uint32_t seed;
    unsigned ground, hold, landing, rack; // Capacities in fish. Hold fits one box.
} SaltvikConfig;

typedef struct {
    unsigned ground, hold, landing, carried, drying, dry;
    unsigned far, near; // Sum to ground. Far gets the extra fish for odd capacities.
    unsigned renewed, collected; // Cumulative source and sink since starting at full ground.
} SaltvikStock;

typedef enum { SALTVIK_FISHER, SALTVIK_WORKER, SALTVIK_NATURE } SaltvikActor;
typedef enum {
    SALTVIK_WAIT,
    SALTVIK_HAUL,
    SALTVIK_LAND,
    SALTVIK_CARRY,
    SALTVIK_COLLECT,
    SALTVIK_HANG,
    SALTVIK_DRY,
    SALTVIK_RENEW,
    SALTVIK_DEPART_FAR,
    SALTVIK_DEPART_NEAR,
    SALTVIK_RETURN,
    SALTVIK_CAST
} SaltvikAction;
typedef enum {
    SALTVIK_ELIGIBLE,
    SALTVIK_GROUND_EMPTY,
    SALTVIK_HOLD_FULL,
    SALTVIK_HOLD_EMPTY,
    SALTVIK_LANDING_FULL,
    SALTVIK_LANDING_EMPTY,
    SALTVIK_RACK_FULL,
    SALTVIK_NONE_DRY,
    SALTVIK_RESTING,
    SALTVIK_TOO_LATE,
    SALTVIK_UNLOAD_FIRST,
    SALTVIK_CAST_LIMIT
} SaltvikReason;

// Stable identifiers shared by consumers. Eligibility is reason == SALTVIK_ELIGIBLE.
const char *saltvik_ground_name(SaltvikGround ground);
const char *saltvik_actor_name(SaltvikActor actor);
const char *saltvik_action_name(SaltvikAction action);
const char *saltvik_reason_name(SaltvikReason reason);

typedef struct {
    SaltvikAction action;
    SaltvikReason reason;
    unsigned score, quantity;
} SaltvikOption;

typedef struct {
    uint64_t tick;
    unsigned id; // 1-based, including each decision to wait.
    SaltvikActor actor;
    SaltvikGround ground; // Chosen destination or current fishing ground.
    unsigned count; // Zero for timed effects. Otherwise options in tie-break order.
    SaltvikOption options[SALTVIK_OPTIONS];
    SaltvikAction action;
    unsigned quantity;
    SaltvikStock before, after;
} SaltvikEvent;

typedef struct {
    uint64_t tick;
    SaltvikConfig config;
    SaltvikStock stock;
    unsigned slots, trips; // Departure opportunities considered and completed returns.
    SaltvikTrip trip; // Active through handoff. Dwell becomes known at the first haul.
    unsigned count, dropped; // Recent events kept and older events evicted.
} SaltvikSnapshot;

// Caller-owned. Read via the const views below, valid until the next init or advance.
typedef struct {
    SaltvikSnapshot view;
    SaltvikEvent events[SALTVIK_HISTORY];
    uint64_t depart, haul, decide, land, work, hang, renew;
    uint64_t dry_at[SALTVIK_CAPACITY];
    uint32_t random;
} Saltvik;

SaltvikConfig saltvik_defaults(void);
// Install or replace the itinerary before the world is played. An incompatible scene
// keeps its authored services. Invalid settings leave an existing binding unchanged.
bool saltvik_bind(BoatSceneDefinition *scene, SaltvikConfig config);
// Build the open path for a nonempty slot of a bound service. BASE is its packed circle.
void saltvik_path(BoatRoutePath *out, const BoatRoutePath *base, SaltvikTrip trip);
typedef enum { SALTVIK_ABOARD, SALTVIK_WALK_HOME, SALTVIK_INDOORS, SALTVIK_WALK_BACK } SaltvikPhase;

typedef struct {
    SaltvikPhase phase;
    float progress; // Fraction of the route from boat (0) to door (1).
    bool window_lit;
} SaltvikRoutine;

// Independent of departure slots, stock and lighting overrides.
SaltvikRoutine saltvik_routine(uint64_t tick);
// Remaining work time in [06:00,18:00), zero during evening and night.
unsigned saltvik_daylight_ticks(uint64_t tick);
// Precompute the physical trips using exactly the live event loop.
bool saltvik_itinerary(SaltvikItinerary *out, SaltvikConfig config);
// Reject capacities outside 1..SALTVIK_CAPACITY or hold above SALTVIK_BOX.
bool saltvik_init(Saltvik *sim, SaltvikConfig config);
// Advance through an absolute BOAT_TICK_HZ tick, inclusive. Rewind requires a fresh init.
// Optional sink sees each event once, including events later evicted. Do not reenter.
typedef void (*SaltvikSink)(void *context, const SaltvikEvent *event);
bool saltvik_advance(Saltvik *sim, uint64_t tick, SaltvikSink sink, void *context);
const SaltvikSnapshot *saltvik_snapshot(const Saltvik *sim);
const SaltvikEvent *saltvik_event(const Saltvik *sim, unsigned oldest_index);

#endif
