// The hour the light shows, on a virtual clock: over to a wished one, and back to the world's own.
#include "core/boat_hour.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "hour check failed at %d: %s\n", __LINE__, #condition);                \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static BoatHourHold hold;
static double now, shown;

static double clock_hours(void) { return 12 + now * 24 / 900; }

// SECONDS with WISH, never going faster than MOST hours a second, or the other way than SIGN.
static void pass(BoatHourWish wish, double seconds, double most, int sign)
{
    for (double end = now + seconds; now < end - 1e-9;) {
        now += 1. / 60;
        const double next = clock_hours() + boat_hour_follow(&hold, wish, clock_hours(), now);
        CHECK(fabs(next - shown) < most / 60);
        CHECK((next - shown) * sign >= -1e-9);
        shown = next;
    }
}

static double wrapped(void) { return fmod(fmod(shown, 24) + 24, 24); }

int main(void)
{
    const BoatHourWish none = { 0 }, evening = { true, 22, 6 }, dawn = { true, 5, 6 };
    shown = clock_hours();
    pass(none, 60, .1, 1); // The clock's own.
    CHECK(shown == clock_hours());
    pass(evening, 3, 5, 1);
    CHECK(wrapped() > 14 && wrapped() < 21.9); // On the way.
    pass(evening, 3.1, 5, 1);
    CHECK(fabs(wrapped() - 22) < 1e-6);
    pass(evening, 500, .001, 1); // And there it stays, while the clock goes past it.
    pass(dawn, 6.1, 5, 1); // On through the night.
    CHECK(fabs(wrapped() - 5) < 1e-6);
    // Only a little back, instead of round the clock.
    const BoatHourWish earlier = { true, 3, 4 };
    pass(earlier, 4.1, 2, -1);
    CHECK(fabs(wrapped() - 3) < 1e-6);
    // Released, it is the clock's own again, which has gone on in the meantime.
    const BoatHourWish free = { .over = 5 };
    for (int i = 0; i < 310; ++i) {
        now += 1. / 60;
        shown = clock_hours() + boat_hour_follow(&hold, free, clock_hours(), now);
    }
    CHECK(shown == clock_hours());
    // The first one that is seen is there at once, however long it would take.
    hold = (BoatHourHold) { 0 };
    shown = clock_hours() + boat_hour_follow(&hold, evening, clock_hours(), now);
    CHECK(fabs(wrapped() - 22) < 1e-6);
    // A clock that is put back in the middle of a change does not hold the light up.
    boat_hour_follow(&hold, dawn, clock_hours(), now);
    now -= 200;
    shown = clock_hours() + boat_hour_follow(&hold, dawn, clock_hours(), now);
    CHECK(fabs(wrapped() - 5) < 1e-6);
    CHECK(boat_hour_follow(&hold, dawn, NAN, now) == 0);
    puts("boat hour: over, held, a little back and released");
    return 0;
}
