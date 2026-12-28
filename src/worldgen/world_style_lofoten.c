#include "worldgen/world_style.h"

#include "worldgen/lofoten_style.h"

WorldStyle world_style_choose(
    const WorldStyle *base, StyleMountains mountains, StyleVillages villages)
{
    // By role. The start's harbour may come on top, and SETTLE_PLANS holds them all.
    static const int32_t few[COAST_ROLES] = { 2, 1, 1, 6 }, many[COAST_ROLES] = { 6, 6, 3, 16 };
    enum { LOW_TOP = 300 };
    WorldStyle style = *base;
    if (mountains == STYLE_NO_MOUNTAINS)
        style.range = (RangePlacement) { 0 };
    else if (mountains == STYLE_LOW_MOUNTAINS && style.range.top > LOW_TOP)
        style.range.top = LOW_TOP;
    for (int role = 0; role < COAST_ROLES && villages != STYLE_SOME_VILLAGES; ++role)
        style.quota[role] = villages == STYLE_FEW_VILLAGES ? few[role] : many[role];
    return style;
}
