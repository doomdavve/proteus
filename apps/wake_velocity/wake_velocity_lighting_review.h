#ifndef PROTEUS_WAKE_VELOCITY_LIGHTING_REVIEW_H
#define PROTEUS_WAKE_VELOCITY_LIGHTING_REVIEW_H

#include "core/boat_types.h"
#include "platform/boat_capture.h"

#include <stdbool.h>
#include <stdint.h>

// Developer-only, opt-in audit of a running game's lighting cycle. The default game must not
// call this unless an explicit developer flag asks for it.
//
// The review keeps a bounded 18000-row buffer allocated once by begin(), records completed
// frames without allocating, and writes one CSV at end().
//
// Zero-initialize the handle before use. A NULL handle makes begin() fail; an inactive handle makes
// frame() a no-op and end() succeed without doing anything. Native only: the browser returns
// false from begin() and writes nothing.
typedef struct {
    void *state;
} WakeLightingReview;

// Opens CSV_PATH. False on invalid arguments or a file failure.
bool wake_lighting_review_begin(WakeLightingReview *review, const char *csv_path);

// Adds one completed frame. HOURS is the unwrapped presentation hour, PERIOD/RATE the clock tuning,
// CYCLE_ENABLED the current cycle state and LIGHT the direction the renderer lit the frame with.
// After 18000 rows recording stops with one stderr warning; the caller continues normally. In the
// CSV, clock_glitter_seconds is the presentation-clock diagnostic from waterfront_glitter_clock.
void wake_lighting_review_frame(WakeLightingReview *review, const BoatCaptureSample *sample,
    uint64_t tick, double hours, double period, float rate, bool cycle_enabled, BoatVec3 light);

// Writes the buffered CSV and frees the state. False if the file could not be written completely.
bool wake_lighting_review_end(WakeLightingReview *review);

#endif
