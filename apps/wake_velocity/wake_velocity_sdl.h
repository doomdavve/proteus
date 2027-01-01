#ifndef PROTEUS_WAKE_VELOCITY_SDL_H
#define PROTEUS_WAKE_VELOCITY_SDL_H

// A session's frames and gameplay screenshots on the game's window (wake_sdl_host.h): the SDL_GPU
// scene, or the CPU renderer's images, with the HUD and screens above.

#include "core/boat_types.h"
#include "core/boat_view_state.h"
#include "core/boat_world.h"
#include "platform/boat_image.h"
#include "render/boat_minimap.h"
#include "render/boat_presentation.h"
#include "render/boat_screen_layout.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_view.h"
#include "wake_velocity/wake_sdl_host.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct WakeSdlRenderer WakeSdlRenderer;

typedef struct WakeSdlConfig {
    int logical_width, logical_height;
    bool cpu; // No GPU scene: every frame comes through wake_sdl_renderer_cpu_scene.
    BoatResolution resolution; // Low with CPU.
    bool gpu_aa;
    bool hdr;
    bool nordic;
    float nordic_options[4];
    float daylight;
    float hour;
    bool hour_set;
} WakeSdlConfig;

// Draws on HOST, which must outlive it. NULL with a diagnostic in ERROR_BUF on failure.
WakeSdlRenderer *wake_sdl_renderer_create(
    WakeSdlHost *host, const WakeSdlConfig *config, char *error_buf, size_t error_size);
// Abandons an open frame and leaves the window as it is.
void wake_sdl_renderer_destroy(WakeSdlRenderer *renderer);

const char *wake_sdl_renderer_label(const WakeSdlRenderer *renderer);
// The SDL_GPU driver and the adapter's name, for reports.
void wake_sdl_renderer_device(const WakeSdlRenderer *renderer, char *out, size_t size);
bool wake_sdl_renderer_hdr_active(const WakeSdlRenderer *renderer);
// The last drawn scene's draw calls and triangles.
void wake_sdl_renderer_counts(
    const WakeSdlRenderer *renderer, unsigned *draw_calls, size_t *triangles);

// The direction the last drawn scene was lit from.
BoatVec3 wake_sdl_renderer_light(const WakeSdlRenderer *renderer);
void wake_sdl_renderer_reflection_size(const WakeSdlRenderer *renderer, int *width, int *height);

// Between frames: size the scene and its reflection for LAYOUT, which also places the presented
// frame. Failure keeps the previous targets.
bool wake_sdl_renderer_resize(WakeSdlRenderer *renderer, const BoatScreenMetrics *layout);
// --no-far-detail: draw distant scenery at its near level.
void wake_sdl_renderer_set_far_detail(WakeSdlRenderer *renderer, bool enabled);
// Update the lighting configuration on an existing renderer (used when adopting from the title).
void wake_sdl_renderer_set_lighting(
    WakeSdlRenderer *renderer, float daylight, float hour, bool hour_set);
// Graphics review: F8's water LAYER (0 shows everything) and F9's baked ambient occlusion.
void wake_sdl_renderer_set_water_layer(WakeSdlRenderer *renderer, int layer);
void wake_sdl_renderer_set_ambient_occlusion(WakeSdlRenderer *renderer, bool enabled);

// Allocate/update GPU textures for BoatMinimap layers.
bool wake_sdl_renderer_init_minimap(WakeSdlRenderer *renderer, const BoatMinimap *minimap);
BoatUiTexture wake_sdl_renderer_update_minimap(
    WakeSdlRenderer *renderer, BoatMinimapMode mode, const BoatImage *chart);

// Within the host's frame, a session draws the scene, then the HUD, then the screen.

// Render the 3D scene (and optionally update the 112x40 rearview mirror) into offscreen targets.
bool wake_sdl_renderer_draw_scene(WakeSdlRenderer *renderer, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, bool update_rearview);
// Or take the CPU renderer's FRAME, and its REARVIEW when that is shown. Their sizes are fixed.
bool wake_sdl_renderer_cpu_scene(
    WakeSdlRenderer *renderer, const BoatImage *frame, const BoatImage *rearview);

// The HUD's own grid: over the scene itself at low resolution, and a transparent layer above it
// otherwise. The returned texture is that HUD and scene at low resolution, else invalid.
BoatUiCanvas *wake_sdl_renderer_begin_hud(WakeSdlRenderer *renderer);
bool wake_sdl_renderer_end_hud(WakeSdlRenderer *renderer);
BoatUiTexture wake_sdl_renderer_frame_texture(const WakeSdlRenderer *renderer);
// The rearview mirror on a HUD canvas WIDTH wide.
void wake_sdl_renderer_draw_rearview(
    const WakeSdlRenderer *renderer, BoatUiCanvas *canvas, int width);

// Put scene and HUD on the window and draw over them in window pixels. CAPTURE draws the same
// into a target for wake_sdl_host_end_capture instead. NULL while the window is minimised.
BoatUiCanvas *wake_sdl_renderer_begin_screen(
    WakeSdlRenderer *renderer, bool capture, BoatColor clear);
bool wake_sdl_renderer_end_screen(WakeSdlRenderer *renderer);

// Compose the bare scene at its own size for --screenshot.
bool wake_sdl_renderer_compose_screenshot(WakeSdlRenderer *renderer, BoatColor clear);

#endif
