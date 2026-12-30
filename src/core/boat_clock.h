#ifndef PROTEUS_BOAT_CLOCK_H
#define PROTEUS_BOAT_CLOCK_H

#include <math.h>
#include <stdint.h>

// The float integrator step remains BOAT_STEP. Live time is derived from this integer clock.
#define BOAT_TICK_HZ 120
#define BOAT_TICK_SECONDS (1.0 / BOAT_TICK_HZ)

// The archipelago clock starts in the morning (09:00) with 60 seconds per in-game hour (12 min
// daylight, 24 min full day). Presentation overrides do not change simulation time.
#define BOAT_DAY_SECONDS 1440
#define BOAT_HOUR_TICKS (BOAT_DAY_SECONDS * BOAT_TICK_HZ / 24)
#define BOAT_DAY_TICKS ((uint64_t)24 * BOAT_HOUR_TICKS)
#define BOAT_START_HOUR 9
#define BOAT_MORNING_HOUR 7.5f

static inline unsigned boat_local_tick(uint64_t tick)
{
    const unsigned day = (unsigned)BOAT_DAY_TICKS;
    return (unsigned)(tick % day + BOAT_START_HOUR * BOAT_HOUR_TICKS) % day;
}

// Local hour of the day [0, 24) corresponding to simulation TICK.
static inline float boat_local_hour(uint64_t tick)
{
    return (float)boat_local_tick(tick) / (float)BOAT_HOUR_TICKS;
}

// The next simulation tick strictly after TICK (at least half an in-game hour ahead) whose local
// clock reads HOUR (0 to 24). Never moves the simulation clock backwards.
static inline uint64_t boat_next_hour_tick(uint64_t tick, double hour)
{
    double wrapped = fmod(hour, 24.0);
    if (wrapped < 0)
        wrapped += 24.0;
    const uint64_t target = (uint64_t)llround(wrapped * BOAT_HOUR_TICKS) % BOAT_DAY_TICKS;
    const uint64_t now = boat_local_tick(tick);
    uint64_t delta = (target + BOAT_DAY_TICKS - now) % BOAT_DAY_TICKS;
    if (delta < BOAT_HOUR_TICKS / 2)
        delta += BOAT_DAY_TICKS;
    return tick + delta;
}

// The hour of the day LATER hours after HOUR, or before it when that is negative: 0 to 24.
static inline float boat_hour_later(double hour, double later)
{
    const float h = (float)(hour + later - 24 * floor((hour + later) / 24));
    return h < 24 ? h : 0;
}

#define BOAT_TWO_PI 6.283185307179586476925

static inline double boat_tick_seconds(uint64_t tick) { return (double)tick / BOAT_TICK_HZ; }

// Reduce value to [-period/2, period/2] in double, like remainder() but cheap enough for every
// water query. The fused subtraction keeps month-long sessions within about 1e-9 of exact.
static inline double boat_reduce(double value, double period)
{
    return fma(-nearbyint(value * (1 / period)), period, value);
}

// Reduce rate * seconds to [-pi, pi] in double before narrowing. Use one phase per periodic
// component; never wrap a shared time by an arbitrary period.
static inline float boat_phase(double angular_speed, double seconds)
{
    return (float)boat_reduce(angular_speed * seconds, BOAT_TWO_PI);
}

// Same reduction for a linear coordinate on a closed route of the given length.
static inline float boat_cycle(double speed, double seconds, double length)
{
    return (float)boat_reduce(speed * seconds, length);
}

#endif
