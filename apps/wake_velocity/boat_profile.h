#ifndef PROTEUS_BOAT_PROFILE_H
#define PROTEUS_BOAT_PROFILE_H

#include "render/boat_ui_canvas.h"

#include <stdbool.h>

enum { BOAT_PROFILE_HISTORY = 240 };

// Inclusive timings: simulation includes physics ticks and in-loop course/replay work;
// course/replay also measures input and ghost evaluation outside simulation. Frame wall includes
// every measured section, including present/wait. Never add parent and child totals together.
typedef struct {
    float frame_ms, simulation_ms, physics_ms, physics_max_ms;
    float course_replay_ms, audio_ms, snapshot_render_ms, present_ms;
    float pacer_ms, swap_ms, compose_ms; // Nested in present_ms alongside UI composition.
    float discarded_active_ms;
    unsigned int ticks;
    bool paused;
} BoatFrameMetrics;

typedef struct {
    BoatFrameMetrics frames[BOAT_PROFILE_HISTORY];
    int next, count;
} BoatProfile;

typedef struct {
    float latest, mean, p50, p95, p99, maximum;
} BoatMetricStats;

enum { BOAT_PROFILE_ROWS = 10 };
typedef struct {
    BoatMetricStats rows[BOAT_PROFILE_ROWS];
} BoatProfileSnapshot;

void boat_profile_add(BoatProfile *profile, BoatFrameMetrics frame);
BoatMetricStats boat_profile_stats(const BoatProfile *profile, float (*select)(BoatFrameMetrics));
BoatMetricStats boat_metric_stats(const float *values, int count);
// Whole-run reports: sorts VALUES in place, with no history bound. Percentiles use sorted index
// floor((count - 1) * percentile / 100); latest is the last value before sorting.
BoatMetricStats boat_metric_stats_sort(float *values, int count);
float boat_metric_frame(BoatFrameMetrics frame);
float boat_metric_simulation(BoatFrameMetrics frame);
float boat_metric_physics(BoatFrameMetrics frame);
float boat_metric_physics_max(BoatFrameMetrics frame);
float boat_metric_course_replay(BoatFrameMetrics frame);
float boat_metric_audio(BoatFrameMetrics frame);
float boat_metric_compose(BoatFrameMetrics frame);
float boat_metric_pacer(BoatFrameMetrics frame);
float boat_metric_swap(BoatFrameMetrics frame);
float boat_metric_discarded(BoatFrameMetrics frame);
float boat_metric_ticks(BoatFrameMetrics frame);
float boat_profile_discarded_seconds(double raw_delta, bool active);
BoatProfileSnapshot boat_profile_snapshot(const BoatProfile *profile);
void boat_profile_draw_canvas(
    BoatUiCanvas *canvas, const BoatProfileSnapshot *snapshot, int x, int y);

#endif
