// Makes each mapped location's scenery pack available to boat_scenery_load_location: every pack is
// read from disk at startup. The request and poll calls served the browser's fetch, which RE5.2
// removed; they succeed at once.
#ifndef WAKE_VELOCITY_SCENERY_H
#define WAKE_VELOCITY_SCENERY_H

#include "core/boat_location.h"
#include <stdbool.h>

typedef enum { WAKE_SCENERY_PENDING, WAKE_SCENERY_READY, WAKE_SCENERY_FAILED } WakeSceneryStatus;

// Once at startup, before any session: loads every mapped pack; false when one fails.
bool wake_scenery_startup(const char *assets);
// Whether acquisition waits for a window. Always false.
bool wake_scenery_deferred(void);
// Begin acquiring LOCATION's pack (mapped, not yet loaded). False when it cannot be requested.
bool wake_scenery_request(const BoatWorldDefinition *location, const char *assets);
// The request's status; PROGRESS (0 to 1) is written while it is pending.
WakeSceneryStatus wake_scenery_poll(const BoatWorldDefinition *location, float *progress);

#endif
