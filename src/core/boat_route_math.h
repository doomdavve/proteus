#ifndef PROTEUS_BOAT_ROUTE_MATH_H
#define PROTEUS_BOAT_ROUTE_MATH_H

#include "core/boat_route_search.h"

#include <math.h>

#define BOAT_ROUTE_PI 3.14159265358979323846

// Sine and cosine for planned routes. Compilers join sin(a) and cos(a) into one call that may round
// the last bit differently, depending on the optimization. Calls through these stay apart, so every
// build gives the same routes (and those of the Python references in test_archipelago_exact.py).
static inline double boat_route_sin(double angle)
{
    double (*const volatile apart)(double) = sin;
    return apart(angle);
}

static inline double boat_route_cos(double angle)
{
    double (*const volatile apart)(double) = cos;
    return apart(angle);
}

// ANGLE between -pi and pi.
static inline double boat_route_wrap(double angle)
{
    return atan2(boat_route_sin(angle), boat_route_cos(angle));
}

static inline double boat_route_distance(BoatRoutePoint a, BoatRoutePoint b)
{
    double dx = b.x - a.x, dz = b.z - a.z;
    return sqrt(dx * dx + dz * dz); // Exact by IEEE 754, unlike hypot.
}

static inline double boat_route_heading(BoatRoutePoint from, BoatRoutePoint to)
{
    return atan2(to.x - from.x, -(to.z - from.z));
}

// METRES ahead of AT.
static inline BoatRoutePoint boat_route_ahead(BoatRoutePoint at, double heading, double metres)
{
    return (BoatRoutePoint) { at.x + metres * boat_route_sin(heading),
        at.z - metres * boat_route_cos(heading) };
}

#endif
