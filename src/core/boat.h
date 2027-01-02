#ifndef PROTEUS_BOAT_H
#define PROTEUS_BOAT_H

#include "core/boat_clock.h"
#include "core/boat_input.h"
#include "core/boat_world.h"

typedef struct {
    double x, z;
    double vx, vz;
    double wet;
} BoatWakeStern;

#define BOAT_STEP (1.0f / BOAT_TICK_HZ)
#define BOAT_LIMIT_X (BOAT_BASIN_HALF_X - 2.5f)
#define BOAT_LIMIT_Z (BOAT_BASIN_HALF_Z - 2.5f)
#define BOAT_CONTACT_RESTITUTION 0.12f
// Handling compatibility: recordings, saved bests and network peers must match it.
#define BOAT_PHYSICS_REVISION 9
// Full command travel in 0.25 seconds; engine response remains separately smoothed.
#define BOAT_THROTTLE_COMMAND_RATE 4.0f

typedef enum { BOAT_WATERBORNE, BOAT_AIRBORNE, BOAT_LANDING, BOAT_CAPSIZED } BoatMotionState;

// Physical boat state. Cosmetic particles, cloth and camera follow live in BoatPresentation;
// course progress and the clock live in BoatSession.
typedef struct {
    BoatVec2 position; // Water-plane X/Z coordinates.
    BoatVec2 velocity;
    float heading; // Zero faces north (-Z); positive turns right.
    float throttle; // Signed thrust command, -1 (reverse) through 0 (idle) to 1 (forward).
    // Actual signed propulsion after deterministic engine response, -1..1.
    float engine_response;
    // 0 is displacement running; 1 is fully planing. Horizontal handling approximation.
    float planing;
    // Physical heave relative to the rest waterline, plus bow-up pitch and local Z roll.
    float height, vertical_velocity;
    float pitch, pitch_velocity, roll, roll_velocity;
    BoatMotionState motion_state;
    float dry_time, landing_time, inverted_contact_time;
    unsigned landings; // Whole-hull flights followed by renewed water support.
    float turn_roll_load; // Filtered gain-weighted lateral acceleration, not a pose angle.
    // Smoothed 0..1 bow-entry load; feeds spray particles and wave-entry audio, not forces.
    float wave_spray;
    float wheel; // Spring-centred steering setting, -1 (full port) to 1 (full starboard).
    float engine_angle; // Radians of thrust deflection; positive pushes stern to port.
    float yaw_velocity; // Heading change in radians/second, integrated from stern torque.
    float physical_wake_time;
    BoatVec2 physical_wake_start;
} Boat;

// A hull's contact footprint: metres from the boat's position to the bow and the stern, and half
// its beam, plus its yaw inertia. Sides longer than the speedboat's are sampled every 2 m so a
// quay corner cannot slip between the ends.
typedef struct {
    float bow, stern, half_beam;
    float yaw_inertia;
} BoatHull;

// Engine and hull handling: forward thrust, optional larger hull, and optional hull-dynamics
// overrides. Any zero/false override keeps the speedboat's literals bit-for-bit, so courses,
// rooms, recordings and bests stay unchanged under BOAT_PHYSICS_REVISION.
typedef struct {
    float thrust;
    const BoatHull *hull; // NULL: the speedboat's 3.6 x 1.5 m footprint.
    // Optional hull-dynamics overrides (CL1a); zero keeps the speedboat's literals.
    float support_fore; // Longitudinal buoyancy support half-span (m); 0 -> 1.4.
    float support_across; // Lateral buoyancy support half-span (m); 0 -> 0.65.
    float pitch_inertia; // Normalized pitch inertia; 0 -> 2.0.
    float roll_inertia; // Normalized roll inertia; 0 -> 0.45.
    float engine_arm; // Propulsion/rudder lever arm aft of origin (m); 0 -> BOAT_ENGINE_ARM.
    float drag_linear; // Linear forward drag; 0 -> 0.22.
    float drag_quadratic; // Quadratic forward drag; 0 -> 0.025.
    float planing_enter; // Forward speed to enter plane (m/s); 0 -> 6.5.
    float planing_exit; // Forward speed to drop off plane (m/s); 0 -> 5.0.
    float lateral_grip; // Multiplier on hull lateral grip; 0 -> 1.0.
    float max_engine_angle; // Maximum outboard deflection (rad); 0 -> 0.55.
    float wake_scale; // How high its wake objects are, and the legacy wake's speed; 0 -> 1.0.
    // How many times as fast the wheel, the engine and the hull's horizontal forces answer; the top
    // speed, the waves and the leaps stay. 0 -> 1.0.
    float response;
    float precision_speed; // S4 hook: optional forward speed cap (m/s); 0 -> inactive.
    bool displacement; // True disables planing (rowing skiffs, heavy workboats, barges).
    bool precision_active; // S4 hook: when true and precision_speed > 0, caps forward speed.
    bool open_rail; // Let a steep rising sea roll this hull past the arcade turn guard.
    // LV1: physical mooring pin shared by authority and prediction; zero/false keeps free sailing.
    bool moored;
    BoatVec2 moor_position;
    float moor_heading;
    bool moor_seated; // Hold the pin exactly: the crew stepped into a boat that already lay there.
} BoatHandling;
// How much higher than the speedboat's its wake is: 1 where HANDLING does not say.
float boat_handling_wake(const BoatHandling *handling);
extern const BoatHandling boat_handling_speedboat;
extern const BoatHandling boat_handling_explorer;
extern const BoatHandling boat_handling_cabin;
extern const BoatHandling boat_handling_grodan;

// Basin spawn at time zero; boat_reset_location() uses a definition's spawn instead.
void boat_reset(Boat *boat);
void boat_reset_location(Boat *boat, const BoatWorldDefinition *definition);
// Advance one fixed tick ending at world time NOW; the caller owns the clock (BoatSession).
// Translation starts from the position given, so callers sweep gates from it.
// Only WORLD's water history is written. Opposite steering unwinds the wheel three times faster.
void boat_step(Boat *boat, BoatWorld *world, double now, BoatInput input);
// boat_step() with HANDLING instead of the speedboat's.
void boat_step_handling(
    Boat *boat, BoatWorld *world, double now, BoatInput input, const BoatHandling *handling);
// Planar contact between two dynamic hulls whose transformed vertical intervals overlap:
// the separating-axis normal pushing A away from B, its penetration depth and both lever arms
// to the shared contact point.
typedef struct {
    BoatVec2 normal, arm_a, arm_b;
    float depth;
} BoatPairContact;
bool boat_pair_contact(const Boat *a, const Boat *b, BoatPairContact *contact);
// Relative normal speed of the two contact points; negative while approaching.
float boat_pair_speed(const Boat *a, const Boat *b, BoatPairContact contact);
// Normal impulse that changes the relative contact speed by CHANGE. Positive normalized masses
// also scale yaw inertia.
float boat_pair_impulse(BoatPairContact contact, float mass_a, float mass_b, float change);
// Apply IMPULSE (A along the normal, B opposite) and SEPARATION times the depth-plus-margin
// shift, split by inverse mass. The arms stay those of the contact.
void boat_pair_apply(Boat *a, float mass_a, Boat *b, float mass_b, BoatPairContact contact,
    float impulse, float separation);
// One-shot mutual planar impulse/separation for two dynamic hulls with vertical overlap.
// No allocation or route ownership. BoatFleet uses the helpers above in a simultaneous solver.
bool boat_collide_pair(Boat *a, float mass_a, Boat *b, float mass_b);
// True when no hull sample touches the world's shoreline or basin wall at TIME.
bool boat_hull_clear(const Boat *boat, const BoatWorld *world, double time);
// The same for the hull that HANDLING gives the boat.
bool boat_handling_clear(
    const Boat *boat, const BoatWorld *world, const BoatHandling *handling, double time);
// True when SCENE's authored berths, modules and travelling craft leave the hull MARGIN metres
// clear at TIME. The world's own scene is ignored: this asks about a candidate revision before
// it is installed, so a live edit can wait for clear water instead of displacing the boat.
bool boat_scene_clear(const Boat *boat, const BoatWorld *world, const BoatSceneDefinition *scene,
    double time, float margin);
BoatWakeStern boat_wake_stern(const Boat *boat, const BoatWorld *world, double time);

#endif
