#ifndef PROTEUS_BOAT_PRESENTATION_H
#define PROTEUS_BOAT_PRESENTATION_H

#include "core/boat.h"
#include "core/boat_math.h"
#include "render/boat_flag.h"

#include <math.h>

#define BOAT_WATER_PARTICLES 384
#define BOAT_COAST_SPLASH_PARTICLES 256

typedef struct {
    BoatVec2 position, velocity;
    float height, lift;
    float age, lifetime, size;
    bool spray, wash;
    float variation; // Stable birth variation; independent of the front-spray sequence.
} BoatWaterParticle;

// Cosmetic per-boat state: particles, flag cloth and camera follow. Stepped on the same fixed
// ticks as physics, immediately after the boat; physics never reads it. Zero is a reset.
typedef struct {
    BoatFlag flag; // Visual cloth only; never contributes forces to the hull.
    // Hours that the light shown is ahead of the archipelago's clock: the wind follows the light.
    double light_ahead;
    float camera_heading; // Smoothed follow direction; replays record it as a view value.
    BoatWaterParticle water[BOAT_WATER_PARTICLES];
    BoatWaterParticle coast_splash[BOAT_COAST_SPLASH_PARTICLES];
    unsigned int next_particle, next_coast_splash, emission, wake_emission;
    float wake_distance, spray_time, propeller_time, coast_splash_time;
    // Last landing: 0..1 strength from the fall speed, seconds since touchdown and a serial
    // that advances once per landing (splash and slap). Replays reset it.
    float landing_strength, landing_age;
    unsigned landing_serial;
    unsigned seen_landings; // Boat landing count + 1; zero until the first step.
    float fall_speed; // Downward speed after the previous tick, before any touchdown.
} BoatPresentation;

// One tick of the camera follow toward HEADING. Pure and header-only: the presentation steps it,
// and the time trial's authority recorder (apps/wake_velocity/wake_velocity_course.c) keeps its own
// copy of the value without linking presentation code (L2), so replay bytes match.
static inline float boat_camera_follow(float camera_heading, float heading)
{
    float camera_delta = remainderf(heading - camera_heading, 2 * BOAT_PI);
    return remainderf(camera_heading + camera_delta * (1 - expf(-6 * BOAT_STEP)), 2 * BOAT_PI);
}

void boat_presentation_reset(BoatPresentation *presentation);
// Follow BOAT after its physics tick ending at NOW. Reads BOAT and WORLD; writes neither. Spray
// leaves the side of HANDLING's hull; NULL is the speedboat.
void boat_presentation_step(BoatPresentation *presentation, const Boat *boat,
    const BoatHandling *handling, const BoatWorld *world, double now);
// The wind that the boat's flag feels, for everything else that the wind moves.
BoatVec3 boat_presentation_breeze(
    const BoatPresentation *presentation, const BoatWorldDefinition *location, double time);
// Advance only the cloth; replay views rebuild it from sampled poses.
void boat_presentation_step_flag(BoatFlag *flag, const Boat *boat, double time);

#endif
