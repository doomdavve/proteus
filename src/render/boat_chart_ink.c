#include "render/boat_chart_ink.h"

#include <math.h>

BoatColor boat_chart_tone(int r, int g, int b, double light)
{
    return (BoatColor) { (uint8_t)fmin(r * light, 255), (uint8_t)fmin(g * light, 255),
        (uint8_t)fmin(b * light, 255), 255 };
}

BoatColor boat_chart_sea(int shade, int x, int y, double clock)
{
    static const BoatColor shades[BOAT_CHART_SEA_SHADES] = { { 64, 134, 156, 255 },
        { 48, 112, 142, 255 }, { 38, 94, 126, 255 }, { 32, 80, 112, 255 } };
    const unsigned mix = (unsigned)(x * 73 + y * 179) ^ (unsigned)(y * 31);
    if ((mix + (unsigned)(clock * 3)) % 97 == 0)
        return (BoatColor) { 96, 160, 184, 255 }; // A glint.
    return shades[shade];
}

BoatColor boat_chart_surf(int x, int y, double clock)
{
    return (x * 3 + y * 5 + (int)(clock * 5)) % 7 < 2 ? (BoatColor) { 226, 240, 236, 255 }
                                                      : (BoatColor) { 104, 172, 184, 255 };
}

double boat_chart_light(double slope)
{
    return slope < -2.5 ? .74 : slope < -.4 ? .9 : slope < 1.2 ? 1 : 1.14;
}
