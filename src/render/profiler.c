#include "render/profiler.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int compare_floats(const void *left, const void *right)
{
    float a = *(const float *)left;
    float b = *(const float *)right;
    return (a > b) - (a < b);
}

static ProfileStats profile_stats(const float *samples, int next, int count)
{
    ProfileStats stats = { 0 };
    if (count == 0)
        return stats;

    float sorted[PROFILER_HISTORY_COUNT];
    stats.minimum = samples[0];
    stats.maximum = samples[0];
    for (int i = 0; i < count; ++i) {
        float sample = samples[i];
        sorted[i] = sample;
        stats.minimum = fminf(stats.minimum, sample);
        stats.maximum = fmaxf(stats.maximum, sample);
        stats.average += sample;
    }
    stats.average /= (float)count;
    qsort(sorted, (size_t)count, sizeof(sorted[0]), compare_floats);
    stats.percentile_95 = sorted[(count - 1) * 95 / 100];
    stats.percentile_99 = sorted[(count - 1) * 99 / 100];
    int latest = (next + PROFILER_HISTORY_COUNT - 1) % PROFILER_HISTORY_COUNT;
    stats.latest = samples[latest];
    return stats;
}

void profiler_add(Profiler *profiler, float frame_ms, float scene_ms, float present_ms)
{
    profiler->frame_ms[profiler->next] = frame_ms;
    profiler->scene_ms[profiler->next] = scene_ms;
    profiler->present_ms[profiler->next] = present_ms;
    profiler->next = (profiler->next + 1) % PROFILER_HISTORY_COUNT;
    if (profiler->count < PROFILER_HISTORY_COUNT)
        ++profiler->count;
}

ProfilerSnapshot profiler_snapshot_ex(const Profiler *profiler, float scene_time, VirtualSize size,
    BoatRect destination, ProfilerHostInfo host)
{
    ProfilerSnapshot snapshot = {
        .frame = profile_stats(profiler->frame_ms, profiler->next, profiler->count),
        .scene_cost = profile_stats(profiler->scene_ms, profiler->next, profiler->count),
        .present = profile_stats(profiler->present_ms, profiler->next, profiler->count),
        .scene_time = scene_time,
        .renderer_label = "CPU",
        .texture_upload_kib = size.width * size.height * (int)sizeof(BoatColor) / 1024,
        .monitor_refresh_rate = host.monitor_refresh_rate,
        .sample_count = profiler->count,
        .window_width = host.window_width,
        .window_height = host.window_height,
        .render_width = host.render_width,
        .render_height = host.render_height,
        .scale = size.width > 0 ? (int)destination.width / size.width : 0,
        .framebuffer_kib = size.width * size.height * (int)sizeof(BoatColor) / 1024,
    };
    snapshot.observed_fps = snapshot.frame.average > 0.0f ? 1000.0f / snapshot.frame.average : 0.0f;
    if (snapshot.frame.latest > 0)
        snapshot.latest_fps = 1000.0f / snapshot.frame.latest;
    if (snapshot.frame.maximum > 0)
        snapshot.low_fps = 1000.0f / snapshot.frame.maximum;
    int hz = host.target_fps > 0 ? host.target_fps : host.monitor_refresh_rate;
    snapshot.budget_ms = 1000.0f / (hz > 0 ? hz : 60);
    for (int i = 0; i < profiler->count; ++i)
        snapshot.over_budget += profiler->frame_ms[i] > snapshot.budget_ms;
    return snapshot;
}

static float clamp01(float value) { return fmaxf(0.0f, fminf(value, 1.0f)); }

static float graph_y(BoatRect bounds, float milliseconds, float maximum)
{
    float amount = clamp01(milliseconds / maximum);
    return bounds.y + bounds.height - amount * bounds.height;
}

static const BoatColor frame_color = { 255, 215, 113, 255 };
static const BoatColor scene_color = { 89, 234, 193, 255 };
static const BoatColor present_color = { 101, 185, 255, 255 };
static const BoatColor alert = { 255, 116, 100, 255 };
static const BoatColor muted = { 152, 181, 202, 255 };
static const BoatColor white = { 233, 246, 255, 255 };

static void draw_profiler_graph(
    BoatUiCanvas *canvas, const Profiler *profiler, BoatRect bounds, float budget)
{
    boat_ui_canvas_fill_rect(canvas, bounds, (BoatColor) { 4, 11, 20, 255 });
    float maximum = budget * 1.5f;
    for (int i = 0; i < profiler->count; ++i)
        maximum = fmaxf(maximum, profiler->frame_ms[i] * 1.1f);

    for (int i = 1; i < 8; ++i)
        boat_ui_canvas_fill_rect_i(canvas, (int)(bounds.x + bounds.width * i / 8), (int)bounds.y, 1,
            (int)bounds.height, (BoatColor) { 22, 38, 51, 255 });
    int target = (int)graph_y(bounds, budget, maximum);
    for (int x = (int)bounds.x; x < bounds.x + bounds.width - 4; x += 8)
        boat_ui_canvas_fill_rect_i(canvas, x, target, 4, 1, alert);

    int first = profiler->count == PROFILER_HISTORY_COUNT ? profiler->next : 0;
    BoatVec2 previous_frame = { 0 };
    BoatVec2 previous_scene = { 0 };
    BoatVec2 previous_present = { 0 };
    for (int i = 0; i < profiler->count; ++i) {
        int index = (first + i) % PROFILER_HISTORY_COUNT;
        float x = bounds.x + bounds.width - 1
            - (float)(profiler->count - 1 - i) * (bounds.width - 3.0f)
                / (float)(PROFILER_HISTORY_COUNT - 1);
        BoatVec2 frame = { x, graph_y(bounds, profiler->frame_ms[index], maximum) };
        BoatVec2 scene = { x, graph_y(bounds, profiler->scene_ms[index], maximum) };
        BoatVec2 present = { x, graph_y(bounds, profiler->present_ms[index], maximum) };
        if (i > 0) {
            boat_ui_canvas_draw_line(canvas, previous_frame, frame, 1.0f, frame_color);
            boat_ui_canvas_draw_line(canvas, previous_scene, scene, 1.0f, scene_color);
            boat_ui_canvas_draw_line(canvas, previous_present, present, 1.0f, present_color);
        }
        if (profiler->frame_ms[index] > budget)
            boat_ui_canvas_fill_rect_i(canvas, (int)x - 1, (int)bounds.y + 2, 1, 4, alert);
        previous_frame = frame;
        previous_scene = scene;
        previous_present = present;
    }

    boat_ui_canvas_stroke_rect(canvas, bounds, 1, (BoatColor) { 47, 74, 94, 255 });
}

static void readout(BoatUiCanvas *canvas, int x, const char *label, float value, BoatColor color)
{
    char text[24];
    boat_ui_canvas_fallback_text(canvas, label, x, 44, 8, muted);
    snprintf(text, sizeof(text), "%.0f", value);
    boat_ui_canvas_fallback_text(canvas, text, x, 59, value >= 9999.5f ? 16 : 24, color);
}

void profiler_draw_canvas(
    BoatUiCanvas *canvas, const Profiler *profiler, const ProfilerSnapshot *s, VirtualSize size)
{
    if (!canvas || !profiler || !s)
        return;
    char line[128];
    boat_ui_canvas_fill_rect_i(canvas, 12, 12, 432, 284, (BoatColor) { 6, 16, 28, 240 });
    boat_ui_canvas_stroke_rect_i(canvas, 12, 12, 432, 284, (BoatColor) { 47, 74, 94, 255 });
    boat_ui_canvas_fill_rect_i(canvas, 12, 12, 432, 22, (BoatColor) { 21, 44, 61, 255 });
    boat_ui_canvas_fill_rect_i(canvas, 12, 12, 3, 22, scene_color);
    snprintf(line, sizeof(line), "F3  /  FRAME TIMING     %.18s  %.1fs",
        s->scene_label ? s->scene_label : "", s->scene_time);
    boat_ui_canvas_fallback_text(canvas, line, 24, 20, 8, white);
    snprintf(line, sizeof(line), "%3d / %d FRAMES", s->sample_count, PROFILER_HISTORY_COUNT);
    boat_ui_canvas_fallback_text(canvas, line, 336, 20, 8, muted);

    readout(canvas, 24, "FPS NOW", s->latest_fps, white);
    readout(canvas, 130, "FPS LOW", s->low_fps, s->over_budget ? alert : scene_color);
    readout(canvas, 236, "FPS AVG", s->observed_fps, muted);
    readout(
        canvas, 342, "OVER BUDGET", (float)s->over_budget, s->over_budget ? alert : scene_color);
    snprintf(line, sizeof(line), "%.32s  /  %d Hz", s->renderer_label ? s->renderer_label : "",
        s->monitor_refresh_rate);
    boat_ui_canvas_fallback_text(canvas, line, 24, 92, 8, muted);
    snprintf(line, sizeof(line), "- -  %.2f ms BUDGET", s->budget_ms);
    boat_ui_canvas_fallback_text(canvas, line, 312, 92, 8, alert);
    draw_profiler_graph(canvas, profiler, (BoatRect) { 24, 107, 408, 94 }, s->budget_ms);

    boat_ui_canvas_fallback_text(canvas,
        "MILLISECONDS           NOW      MEAN       P95       P99       MAX", 24, 211, 8, muted);
    const ProfileStats rows[] = { s->frame, s->scene_cost, s->present };
    const char *names[] = { "Frame wall", "Render submit", "Present/wait" };
    const BoatColor colors[] = { frame_color, scene_color, present_color };
    for (int i = 0; i < 3; ++i) {
        ProfileStats row = rows[i];
        snprintf(line, sizeof(line), "%-16s%10.2f%10.2f%10.2f%10.2f%10.2f", names[i], row.latest,
            row.average, row.percentile_95, row.percentile_99, row.maximum);
        boat_ui_canvas_fallback_text(canvas, line, 24, 226 + i * 14, 8, colors[i]);
    }
    snprintf(line, sizeof(line), "%dx%d @%dx  WIN %dx%d  OUT %dx%d  FB %d KiB  UP %d KiB",
        size.width, size.height, s->scale, s->window_width, s->window_height, s->render_width,
        s->render_height, s->framebuffer_kib, s->texture_upload_kib);
    boat_ui_canvas_fallback_text(canvas, line, 24, 276, 8, muted);
}
