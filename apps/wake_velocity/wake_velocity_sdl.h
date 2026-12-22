#ifndef PROTEUS_WAKE_VELOCITY_SDL_H
#define PROTEUS_WAKE_VELOCITY_SDL_H

// Native SDL3 + SDL_GPU renderer, HUD/UI composition, gameplay screenshots, title capture,
// and windowed --demo --frames helper for wake_velocity (RE3.4b).
// Raylib-free header; keeps <SDL3/SDL.h> out of callers.
// Reusable by RE3.4c review tools (gpu_fixture, title_backdrop, harbor_review, boat_water_review).

#include "core/boat_types.h"
#include "core/boat_view_state.h"
#include "core/boat_world.h"
#include "platform/boat_image.h"
#include "render/boat_minimap.h"
#include "render/boat_presentation.h"
#include "render/boat_screen_layout.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_view.h"
#include "wake_velocity/boat_title.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct WakeSdlRenderer WakeSdlRenderer;

typedef struct WakeSdlConfig {
    const char *title;
    int logical_width; // Defaults to 320 when <= 0.
    int logical_height; // Defaults to 200 when <= 0.
    int window_width; // 0 uses logical_width * boat_resolution_window_scale(resolution).
    int window_height; // 0 uses logical_height * boat_resolution_window_scale(resolution).
    bool hidden; // True for headless screenshots; false for visible --demo windows.
    bool resizable;
    BoatResolution resolution;
    bool gpu_aa;
    bool hdr;
    bool nordic;
    float nordic_options[4];
    bool far_detail;
    float daylight;
    float hour;
    bool hour_set;
} WakeSdlConfig;

// Open an SDL3 window + SDL_GPU device + GpuSdlScene + GpuSdlRearview + GpuSdlUi + BMFonts.
// Zero raylib calls. Returns NULL and writes a diagnostic into ERROR_BUF on failure.
WakeSdlRenderer *wake_sdl_renderer_create(
    const WakeSdlConfig *config, char *error_buf, size_t error_size);

void wake_sdl_renderer_destroy(WakeSdlRenderer *renderer);

// Poll SDL3 events and track resizes. Returns false when quit has been requested.
bool wake_sdl_renderer_poll(
    WakeSdlRenderer *renderer, int *out_window_w, int *out_window_h, bool *out_minimized);

BoatScreenMetrics wake_sdl_renderer_layout(const WakeSdlRenderer *renderer);
const char *wake_sdl_renderer_label(const WakeSdlRenderer *renderer);
bool wake_sdl_renderer_hdr_active(const WakeSdlRenderer *renderer);

void wake_sdl_renderer_set_lighting(
    WakeSdlRenderer *renderer, float daylight, float hour, bool hour_set);

// Allocate/update GPU textures for BoatMinimap layers.
bool wake_sdl_renderer_init_minimap(WakeSdlRenderer *renderer, const BoatMinimap *minimap);
BoatUiTexture wake_sdl_renderer_update_minimap(
    WakeSdlRenderer *renderer, BoatMinimapMode mode, const BoatImage *chart);

BoatUiTexture wake_sdl_renderer_rearview_texture(const WakeSdlRenderer *renderer);
BoatUiTexture wake_sdl_renderer_scene_texture(const WakeSdlRenderer *renderer);

// Frame lifecycle.
bool wake_sdl_renderer_begin_frame(WakeSdlRenderer *renderer);

// Render the 3D scene (and optionally update the 112x40 rearview mirror) into offscreen targets.
bool wake_sdl_renderer_draw_scene(WakeSdlRenderer *renderer, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, bool update_rearview);

// Draw 2D HUD into the premultiplied overlay target (320x200 for low, 640x400 for 2x/high).
BoatUiCanvas *wake_sdl_renderer_begin_overlay(
    WakeSdlRenderer *renderer, int *out_width, int *out_height);
bool wake_sdl_renderer_end_overlay(WakeSdlRenderer *renderer);

// Present the offscreen 3D scene (scene_flip_x=true) + optional premultiplied HUD overlay to
// the SDL window swapchain.
bool wake_sdl_renderer_present(WakeSdlRenderer *renderer, bool draw_overlay, BoatColor clear_color);

// Draw screen-space 2D overlays directly onto the swapchain (returns NULL if minimized).
BoatUiCanvas *wake_sdl_renderer_begin_swapchain(
    WakeSdlRenderer *renderer, bool clear, BoatColor clear_color, int *out_width, int *out_height);
bool wake_sdl_renderer_end_swapchain(WakeSdlRenderer *renderer);

// Compose the offscreen 3D scene (scene_flip_x=true) + optional premultiplied HUD overlay into
// the offscreen composite target (scene_width x scene_height) for deterministic readback.
bool wake_sdl_renderer_compose_screenshot(
    WakeSdlRenderer *renderer, bool draw_overlay, BoatColor clear_color);

// Optional extra 2D overlays (course/voyage/profiler) drawn directly over the composite target
// after wake_sdl_renderer_compose_screenshot().
BoatUiCanvas *wake_sdl_renderer_begin_composite_overlay(
    WakeSdlRenderer *renderer, int *out_width, int *out_height);
bool wake_sdl_renderer_end_composite_overlay(WakeSdlRenderer *renderer);

// Submit frame without readback.
bool wake_sdl_renderer_end_frame(WakeSdlRenderer *renderer);

// Submit frame, download the offscreen composite target via SDL_DownloadFromGPUTexture, and
// write a PNG via boat_image_write_png().
bool wake_sdl_renderer_end_frame_readback_png(WakeSdlRenderer *renderer, const char *png_path);

// Monotonic clock in seconds backed by proteus_sdl_clock_now_ns().
double wake_sdl_renderer_now_seconds(void);

// Render a deterministic title screenshot (--renderer sdl --title --screenshot) without raylib.
bool wake_sdl_title_screenshot(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap);

#endif
