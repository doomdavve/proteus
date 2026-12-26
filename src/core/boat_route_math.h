#ifndef PROTEUS_BOAT_ROUTE_MATH_H
#define PROTEUS_BOAT_ROUTE_MATH_H

#include <math.h>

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

#endif
