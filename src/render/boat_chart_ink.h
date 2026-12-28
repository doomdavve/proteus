#ifndef PROTEUS_BOAT_CHART_INK_H
#define PROTEUS_BOAT_CHART_INK_H

#include "core/boat_types.h"

// The colours of a cartoon chart, shared by the film of a world being made and the chart of a
// generated world: a few flat tones, a lit side to every hill, surf that runs and a sea that
// glints. X and Y are pixels of the chart and CLOCK is in seconds.
enum { BOAT_CHART_SEA_SHADES = 4 };

BoatColor boat_chart_tone(int r, int g, int b, double light);
// SHADE 0 is by the shore, BOAT_CHART_SEA_SHADES - 1 the open sea.
BoatColor boat_chart_sea(int shade, int x, int y, double clock);
BoatColor boat_chart_surf(int x, int y, double clock); // On water beside land.
// How lit the land is that rises SLOPE metres from two pixels up and left to two down and right.
double boat_chart_light(double slope);

#endif
