// Developer-only live lighting-cycle audit: rows are buffered and one CSV is written at the end.
#ifndef __EMSCRIPTEN__

#include "wake_velocity/wake_velocity_lighting_review.h"

#include "render/waterfront_lighting.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REVIEW_MAX_ROWS 18000

#define REVIEW_CSV_HEADER                                                                          \
    "time,serial,tick,clock_hours,canonical_hour,period,rate,cycle_enabled,active,focused,"        \
    "paused,frame_ms,interval_ms,render_ms,clock_glitter_seconds,light_x,light_y,light_z\n"

typedef struct {
    double time; // Relative to the first recorded row.
    unsigned long long serial;
    unsigned long long tick;
    double clock_hours;
    double canonical_hour;
    double period;
    float rate;
    bool cycle_enabled;
    bool active, focused, paused;
    float frame_ms, interval_ms, render_ms;
    double glitter_seconds;
    bool has_glitter;
    BoatVec3 light;
} ReviewRow;

typedef struct {
    FILE *file;
    ReviewRow *rows;
    size_t count;
    size_t capacity;
    bool first_time_set;
    double first_time;
    bool overflow_warned;
} ReviewState;

static void cell_double(FILE *file, double value)
{
    if (isfinite(value))
        fprintf(file, "%.17g", value);
}

static void cell_float9(FILE *file, float value)
{
    if (isfinite(value))
        fprintf(file, "%.9g", value);
}

static bool write_row(FILE *file, const ReviewRow *row)
{
    cell_double(file, row->time);
    fprintf(file, ",%llu,%llu,", row->serial, row->tick);
    cell_double(file, row->clock_hours);
    fputc(',', file);
    cell_double(file, row->canonical_hour);
    fputc(',', file);
    cell_double(file, row->period);
    fputc(',', file);
    cell_float9(file, row->rate);
    fprintf(file, ",%d,%d,%d,%d,", row->cycle_enabled ? 1 : 0, row->active ? 1 : 0,
        row->focused ? 1 : 0, row->paused ? 1 : 0);
    cell_float9(file, row->frame_ms);
    fputc(',', file);
    cell_float9(file, row->interval_ms);
    fputc(',', file);
    cell_float9(file, row->render_ms);
    fputc(',', file);
    if (row->has_glitter)
        cell_double(file, row->glitter_seconds);
    fputc(',', file);
    cell_float9(file, row->light.x);
    fputc(',', file);
    cell_float9(file, row->light.y);
    fputc(',', file);
    cell_float9(file, row->light.z);
    fputc('\n', file);
    return ferror(file) == 0;
}

static bool wrap_hours(double hours, double *wrapped)
{
    if (!isfinite(hours))
        return false;
    double value = fmod(hours, 24.0);
    if (value < 0)
        value += 24.0;
    if (value == 0.0)
        value = 0.0; // Fold -0.
    *wrapped = value;
    return true;
}

bool wake_lighting_review_begin(WakeLightingReview *review, const char *csv_path)
{
    if (review == NULL)
        return false;
    if (review->state != NULL)
        return false; // Call end() before starting another review.
    if (csv_path == NULL || csv_path[0] == '\0')
        return false;

    ReviewState *state = calloc(1, sizeof(*state));
    if (state == NULL)
        return false;
    state->rows = calloc(REVIEW_MAX_ROWS, sizeof(*state->rows));
    if (state->rows == NULL) {
        free(state);
        return false;
    }
    state->capacity = REVIEW_MAX_ROWS;
    state->file = fopen(csv_path, "wb");
    if (state->file == NULL) {
        free(state->rows);
        free(state);
        return false;
    }

    review->state = state;
    return true;
}

void wake_lighting_review_frame(WakeLightingReview *review, const BoatCaptureSample *sample,
    uint64_t tick, double hours, double period, float rate, bool cycle_enabled, BoatVec3 light)
{
    if (review == NULL || review->state == NULL || sample == NULL)
        return;
    ReviewState *state = review->state;
    if (state->count >= state->capacity) {
        if (!state->overflow_warned) {
            fprintf(stderr, "wake_lighting_review: %d-row capacity reached; recording stopped\n",
                REVIEW_MAX_ROWS);
            state->overflow_warned = true;
        }
        return;
    }

    if (!state->first_time_set) {
        state->first_time_set = true;
        state->first_time = sample->time;
    }

    ReviewRow *row = &state->rows[state->count++];
    memset(row, 0, sizeof(*row));
    row->time = sample->time - state->first_time;
    row->serial = sample->serial;
    row->tick = (unsigned long long)tick;
    row->clock_hours = hours;
    double canonical_hour = 0;
    row->canonical_hour = wrap_hours(hours, &canonical_hour) ? canonical_hour : NAN;
    row->period = period;
    row->rate = rate;
    row->cycle_enabled = cycle_enabled;
    row->active = sample->active;
    row->focused = sample->focused;
    row->paused = sample->paused;
    row->frame_ms = sample->frame_ms;
    row->interval_ms = sample->interval_ms;
    row->render_ms = sample->render_ms;
    row->has_glitter = waterfront_glitter_clock(hours, period, &row->glitter_seconds);

    row->light = light;
}

bool wake_lighting_review_end(WakeLightingReview *review)
{
    if (review == NULL || review->state == NULL)
        return true;
    ReviewState *state = review->state;
    review->state = NULL;

    bool ok = state->file != NULL;
    if (state->file != NULL) {
        if (fputs(REVIEW_CSV_HEADER, state->file) == EOF)
            ok = false;
        for (size_t i = 0; i < state->count; ++i) {
            if (!write_row(state->file, &state->rows[i])) {
                ok = false;
                break;
            }
        }
        if (fclose(state->file) != 0)
            ok = false;
        state->file = NULL;
    }

    free(state->rows);
    free(state);
    return ok;
}

#else // __EMSCRIPTEN__

#include "wake_velocity/wake_velocity_lighting_review.h"

bool wake_lighting_review_begin(WakeLightingReview *review, const char *csv_path)
{
    if (review != NULL)
        review->state = NULL;
    (void)csv_path;
    return false;
}

void wake_lighting_review_frame(WakeLightingReview *review, const BoatCaptureSample *sample,
    uint64_t tick, double hours, double period, float rate, bool cycle_enabled, BoatVec3 light)
{
    (void)review;
    (void)sample;
    (void)tick;
    (void)hours;
    (void)period;
    (void)rate;
    (void)cycle_enabled;
    (void)light;
}

bool wake_lighting_review_end(WakeLightingReview *review)
{
    if (review != NULL)
        review->state = NULL;
    return true;
}

#endif
