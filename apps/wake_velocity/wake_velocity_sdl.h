#ifndef PROTEUS_WAKE_VELOCITY_SDL_H
#define PROTEUS_WAKE_VELOCITY_SDL_H

// Native SDL3 + SDL_GPU window and renderer of wake_velocity: the session's frames, gameplay
// screenshots and the title capture (docs/RAYLIB_EXIT_PLAN.md).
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

typedef struct ProteusSdlShell ProteusSdlShell;
typedef struct WakeSdlRenderer WakeSdlRenderer;

typedef struct WakeSdlConfig {
    const char *title;
    int logical_width; // Defaults to 320 when <= 0.
    int logical_height; // Defaults to 200 when <= 0.
    int window_width; // 0 uses logical_width * boat_resolution_window_scale(resolution).
    int window_height; // 0 uses logical_height * boat_resolution_window_scale(resolution).
    bool hidden; // For screenshots and performance reports.
    bool resizable;
    BoatResolution resolution;
    bool gpu_aa;
    bool hdr;
    bool nordic;
    float nordic_options[4];
    float daylight;
    float hour;
    bool hour_set;
} WakeSdlConfig;

// Open an SDL3 window + SDL_GPU device + GpuSdlScene + GpuSdlRearview + GpuSdlUi + BMFonts.
// Zero raylib calls. Returns NULL and writes a diagnostic into ERROR_BUF on failure.
WakeSdlRenderer *wake_sdl_renderer_create(
    const WakeSdlConfig *config, char *error_buf, size_t error_size);

void wake_sdl_renderer_destroy(WakeSdlRenderer *renderer);

// The window, for the application's input (wake_window_use_sdl), and the loaded fonts.
ProteusSdlShell *wake_sdl_renderer_shell(WakeSdlRenderer *renderer);
const BoatUiFonts *wake_sdl_renderer_fonts(const WakeSdlRenderer *renderer);
const char *wake_sdl_renderer_label(const WakeSdlRenderer *renderer);
// The SDL_GPU driver and the adapter's name, for reports.
void wake_sdl_renderer_device(const WakeSdlRenderer *renderer, char *out, size_t size);
bool wake_sdl_renderer_hdr_active(const WakeSdlRenderer *renderer);
// The last drawn scene's draw calls and triangles.
void wake_sdl_renderer_counts(
    const WakeSdlRenderer *renderer, unsigned *draw_calls, size_t *triangles);

void wake_sdl_renderer_reflection_size(const WakeSdlRenderer *renderer, int *width, int *height);

// Between frames: size the scene and its reflection for LAYOUT, which also places the presented
// frame. Failure keeps the previous targets.
bool wake_sdl_renderer_resize(WakeSdlRenderer *renderer, const BoatScreenMetrics *layout);
// Between frames: present in step with the display, or at once.
bool wake_sdl_renderer_set_vsync(WakeSdlRenderer *renderer, bool vsync);

// --no-far-detail: draw distant scenery at its near level.
void wake_sdl_renderer_set_far_detail(WakeSdlRenderer *renderer, bool enabled);
// Graphics review: F8's water LAYER (0 shows everything) and F9's baked ambient occlusion.
void wake_sdl_renderer_set_water_layer(WakeSdlRenderer *renderer, int layer);
void wake_sdl_renderer_set_ambient_occlusion(WakeSdlRenderer *renderer, bool enabled);

// Allocate/update GPU textures for BoatMinimap layers.
bool wake_sdl_renderer_init_minimap(WakeSdlRenderer *renderer, const BoatMinimap *minimap);
BoatUiTexture wake_sdl_renderer_update_minimap(
    WakeSdlRenderer *renderer, BoatMinimapMode mode, const BoatImage *chart);
BoatUiTexture wake_sdl_renderer_rearview_texture(const WakeSdlRenderer *renderer);

// A frame draws the scene, then the HUD, then the screen, and ends. Destroying the renderer
// abandons an open frame.
bool wake_sdl_renderer_begin_frame(WakeSdlRenderer *renderer);

// Render the 3D scene (and optionally update the 112x40 rearview mirror) into offscreen targets.
bool wake_sdl_renderer_draw_scene(WakeSdlRenderer *renderer, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, bool update_rearview);

// The HUD's own grid: over the scene itself at low resolution, and a transparent layer above it
// otherwise. The returned texture is that HUD and scene at low resolution, else invalid.
BoatUiCanvas *wake_sdl_renderer_begin_hud(WakeSdlRenderer *renderer);
bool wake_sdl_renderer_end_hud(WakeSdlRenderer *renderer);
BoatUiTexture wake_sdl_renderer_frame_texture(const WakeSdlRenderer *renderer);

// Put scene and HUD on the window and draw over them in window pixels. CAPTURE draws the same
// into a target for wake_sdl_renderer_end_capture instead. NULL while the window is minimised.
BoatUiCanvas *wake_sdl_renderer_begin_screen(
    WakeSdlRenderer *renderer, bool capture, BoatColor clear);
bool wake_sdl_renderer_end_screen(WakeSdlRenderer *renderer);

// Submit the frame and wait until the next may start. True without an open frame.
bool wake_sdl_renderer_end_frame(WakeSdlRenderer *renderer);
// Submit the frame and write the captured screen, or the composed screenshot, as a PNG.
bool wake_sdl_renderer_end_capture(WakeSdlRenderer *renderer, const char *png_path);

// Compose the bare scene at its own size for --screenshot.
bool wake_sdl_renderer_compose_screenshot(WakeSdlRenderer *renderer, BoatColor clear);

// Render a deterministic title screenshot (--renderer sdl --title --screenshot) without raylib.
bool wake_sdl_title_screenshot(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap);

#endif
