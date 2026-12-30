#ifndef PROTEUS_GPU_SDL_UI_H
#define PROTEUS_GPU_SDL_UI_H

// SDL_GPU 2D/UI/BMFont/overlay/blur renderer implementing BoatUiCanvas (RE3.4a).
// Keeps <SDL3/SDL.h> out of public headers.

#include "core/boat_types.h"
#include "platform/boat_image.h"
#include "render/boat_screen_layout.h"
#include "render/boat_ui_canvas.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_rearview.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct GpuSdlUi GpuSdlUi;

typedef enum GpuSdlUiBlendMode {
    GPU_SDL_UI_BLEND_ALPHA = 0, // Straight alpha (SRC_ALPHA, 1-SRC_ALPHA / ONE, 1-SRC_ALPHA).
    GPU_SDL_UI_BLEND_PREMUL_ACCUM = 1, // Premultiplied HUD overlay accumulation onto (0,0,0,0).
    GPU_SDL_UI_BLEND_PREMUL_COMPOSITE = 2, // Premultiplied composite (ONE, 1-SRC_ALPHA).
    GPU_SDL_UI_BLEND_OPAQUE = 3, // Blend disabled.
    GPU_SDL_UI_BLEND_COUNT = 4,
} GpuSdlUiBlendMode;

// What the UI recorded into the latest frame's command buffer.
typedef struct GpuSdlUiStats {
    unsigned uploads; // Copy passes with geometry.
    unsigned render_passes;
} GpuSdlUiStats;

// Create/destroy the 2D/UI renderer on DEVICE (DEVICE must outlive UI).
// Automatically uploads a 1x1 white texture and the 96x48 5x7 fallback bitmap font atlas.
GpuSdlUi *gpu_sdl_ui_create(GpuSdlDevice *device);
void gpu_sdl_ui_destroy(GpuSdlUi *ui);

// Borrow GpuSdlTexture / rearview / offscreen scene / overlay targets as BoatUiTextures.
BoatUiTexture gpu_sdl_ui_wrap_texture(const GpuSdlTexture *texture);
BoatUiTexture gpu_sdl_ui_rearview_texture(const GpuSdlRearview *rearview);
BoatUiTexture gpu_sdl_ui_scene_texture(GpuSdlUi *ui);
BoatUiTexture gpu_sdl_ui_overlay_texture(const GpuSdlUi *ui);
BoatUiTexture gpu_sdl_ui_composite_texture(const GpuSdlUi *ui);

// Load an AngelCode text BMFont (.fnt) and its sibling PNG atlas onto DEVICE.
// Caller releases with gpu_sdl_ui_destroy_font().
bool gpu_sdl_ui_load_bmfont(GpuSdlUi *ui, const char *fnt_path, BoatUiFont *out_font);

// Upload the embedded 96x48 5x7 ASCII fallback font atlas onto DEVICE.
// Caller releases with gpu_sdl_ui_destroy_font().
bool gpu_sdl_ui_create_fallback_font(GpuSdlUi *ui, BoatUiFont *out_font);

// Release GPU texture and parsed metrics owned by FONT. Safe on zeroed font.
void gpu_sdl_ui_destroy_font(GpuSdlUi *ui, BoatUiFont *font);

// Borrow the built-in 5x7 fallback font created by gpu_sdl_ui_create().
const BoatUiFont *gpu_sdl_ui_default_fallback_font(const GpuSdlUi *ui);

// Set the active BoatUiFonts used by canvases returned from gpu_sdl_ui_begin_*().
// If FONTS is NULL or leaves fallback unset, the built-in 5x7 fallback font is attached.
void gpu_sdl_ui_set_fonts(GpuSdlUi *ui, const BoatUiFonts *fonts);

// --- Premultiplied HUD overlay target (320x200 or 640x400 cleared to transparent) ---
// Must be called between gpu_sdl_device_begin_frame() and gpu_sdl_device_end_frame[_readback]().
// The overlay and the two functions that take scene and overlay only record. All of it is uploaded
// and drawn together, in order, by the frame's next gpu_sdl_ui_end_composite(),
// gpu_sdl_ui_end_swapchain() or gpu_sdl_ui_end_frame_readback_composite(). Until then, keep the
// textures it uses and don't change them; without one of those calls nothing is drawn.
BoatUiCanvas *gpu_sdl_ui_begin_overlay(GpuSdlUi *ui, int overlay_width, int overlay_height);
bool gpu_sdl_ui_end_overlay(GpuSdlUi *ui);

// --- Offscreen composite target (for screenshots/readback or 1x composition) ---
BoatUiCanvas *gpu_sdl_ui_begin_composite(GpuSdlUi *ui, int width, int height, bool clear,
    BoatColor clear_color, GpuSdlUiBlendMode blend_mode);
bool gpu_sdl_ui_end_composite(GpuSdlUi *ui);

// Composite scene (optional horizontal flip, point or bilinear filtering) + premultiplied
// overlay (nearest-filtered, unflipped) into UI's internal composite target of
// TARGET_WIDTH x TARGET_HEIGHT.
bool gpu_sdl_ui_compose_scene_and_overlay(GpuSdlUi *ui, int target_width, int target_height,
    BoatRect destination, bool scene_flip_x, bool scene_filtered, bool draw_overlay,
    BoatColor clear_color);

// Present scene + optional premultiplied overlay directly to DEVICE's swapchain using LAYOUT.
bool gpu_sdl_ui_present_scene_and_overlay(GpuSdlUi *ui, const BoatScreenMetrics *layout,
    bool scene_flip_x, bool draw_overlay, BoatColor clear_color);

// Draw screen-space 2D UI directly onto DEVICE's swapchain (e.g. profiler, course/voyage HUD,
// pause menu, console). When CLEAR is false, loads existing swapchain pixels from earlier passes.
// Returns NULL if the window is minimized (no swapchain drawable); skip draws cleanly in that case.
BoatUiCanvas *gpu_sdl_ui_begin_swapchain(
    GpuSdlUi *ui, bool clear, BoatColor clear_color, int *out_width, int *out_height);
bool gpu_sdl_ui_end_swapchain(GpuSdlUi *ui);

GpuSdlUiStats gpu_sdl_ui_stats(const GpuSdlUi *ui);

// Convenience: draw 9-tap console backdrop blur on an active BoatUiCanvas via
// GPU_SDL_SHADER_CONSOLE_BLUR (automatically copies to a scratch texture if SOURCE == target).
void gpu_sdl_ui_draw_console_blur(
    BoatUiCanvas *canvas, BoatUiTexture source, BoatRect src, BoatRect dst);

// Download UI's internal composite target at end of an active frame (submits command buffer).
bool gpu_sdl_ui_end_frame_readback_composite(GpuSdlUi *ui, BoatImage *out_image);

// Download UI's internal composite target outside an active frame.
bool gpu_sdl_ui_readback_composite(GpuSdlUi *ui, BoatImage *out_image);

#endif
