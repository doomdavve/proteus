#ifndef PROTEUS_SALTVIK_HOME_H
#define PROTEUS_SALTVIK_HOME_H

#include "core/boat_types.h"

// Saltvik cabin 6 in landing() coordinates, Y relative to the deck. The layout
// test checks these points against the dressed planks, steps, door and glass.
// Join the moving skiff to the first point at the outer edge of the finger.
static const BoatVec3 saltvik_home_walk[] = {
    { 2.6f, 0.0f, 0.85f },
    { 11.9f, 0.0f, 0.85f },
    { 11.9f, 0.0f, -16.2177f },
    { 13.1f, 0.0f, -16.2177f },
    { 13.25f, 0.2f, -16.2177f },
    { 13.55f, 0.4f, -16.2177f },
    { 13.85f, 0.6f, -16.2177f },
    { 13.95f, 0.6f, -16.2177f },
};

// Outer glass face toward -X. The 1.08 by 1.27 m sash has a 0.12 m mullion.
static const BoatVec3 saltvik_home_window = { 13.97f, 2.32f, -14.2405f };

#endif
