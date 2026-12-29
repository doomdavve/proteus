#include "core/boat_hour.h"

#include <math.h>

static double ease(double t)
{
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

// Hours from one hour to another: on, or a little back.
static double way(double from, double to)
{
    double on = fmod(to - from, 24);
    if (on < 0)
        on += 24;
    return on >= 24 - BOAT_HOUR_BACK ? on - 24 : on;
}

// How far along the change is, 0 to 1.
static double along(const BoatHourHold *hold, double time)
{
    return hold->wish.over > 0 ? ease((time - hold->since) / hold->wish.over) : 1;
}

static double shift(const BoatHourHold *hold, double clock, double time)
{
    if (hold->wish.held)
        return hold->from + hold->way * along(hold, time) - clock;
    return hold->way * (1 - along(hold, time));
}

double boat_hour_follow(BoatHourHold *hold, BoatHourWish wish, double clock, double time)
{
    if (!isfinite(clock) || !isfinite(time))
        return 0;
    if (time < hold->since) // The clock was put back: what was to change has done so.
        hold->since = time - hold->wish.over;
    const bool changed
        = wish.held != hold->wish.held || (wish.held && wish.hour != hold->wish.hour);
    if (changed) {
        const double shown = clock + shift(hold, clock, time);
        if (!hold->followed)
            wish.over = 0;
        hold->since = time;
        hold->from = shown;
        // Released, it is WAY ahead of the clock, and less and less.
        hold->way = wish.held ? way(shown, wish.hour) : -way(shown, clock);
        hold->wish = wish;
    }
    hold->followed = true;
    return shift(hold, clock, time);
}
