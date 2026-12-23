#ifndef PROTEUS_TOOLS_REVIEW_SDL_HOST_H
#define PROTEUS_TOOLS_REVIEW_SDL_HOST_H

// Shared native SDL_GPU host for visual/benchmark review tools (RE3.4c).
// Raylib-free and omits <SDL3/SDL.h> so review tools can compile both legacy GL and SDL_GPU paths.

#if !defined(__EMSCRIPTEN__)

#include "core/boat_world.h"
#include "platform/boat_image.h"
#include "platform/frame_pacer.h"
#include "platform/sdl_shell.h"
#include "render/boat_presentation.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_view.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_rearview.h"
#include "render/gpu_sdl_scene.h"
#include "render/gpu_sdl_ui.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_scene.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct ReviewSdlConfig {
    const char *title;
    int width;
    int height;
    int window_width;
    int window_height;
    bool hidden;
    bool resizable;
    bool present_flip_x;
    bool with_scene;
    bool with_ui;
    bool with_rearview;
    bool aa;
    bool hdr;
    bool nordic;
} ReviewSdlConfig;

typedef struct ReviewSdlHost {
    ProteusSdlShell shell;
    GpuSdlDevice *device;
    GpuSdlScene *scene;
    GpuSdlRearview *rearview;
    GpuSdlUi *ui;
    WaterfrontScenery scenery;
    const BoatMapDescription *bound_map;
    uint64_t bound_generation;
    BoatWaterMeshCache water_cache;
    FramePacer pacer; // Used by the canvas loop only.
    bool initialized;
    char error[256];
} ReviewSdlHost;

bool review_sdl_host_init(ReviewSdlHost *host, const ReviewSdlConfig *cfg);
void review_sdl_host_destroy(ReviewSdlHost *host);

bool review_sdl_host_resize(ReviewSdlHost *host, int width, int height);
bool review_sdl_host_bind_map(ReviewSdlHost *host, const BoatMapDescription *map);

const Mesh3D *review_sdl_host_water_mesh(
    ReviewSdlHost *host, const BoatWorld *world, BoatVec2 boat_position);

bool review_sdl_host_prepare_world_frame(ReviewSdlHost *host, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, float daylight, float hour, bool hour_set, WaterfrontSceneFrame *out_frame,
    const Mesh3D **out_water_mesh);

bool review_sdl_host_draw_world(ReviewSdlHost *host, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, float daylight, float hour, bool hour_set, GpuSdlSceneStats *out_stats);

bool review_sdl_host_capture_frame_image(ReviewSdlHost *host, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, bool flip_x, BoatImage *out_image, GpuSdlSceneStats *out_stats);

bool review_sdl_host_capture_world_image(ReviewSdlHost *host, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera,
    const BoatRivals *rivals, const BoatViewState *ghost, const BoatFlag *ghost_flag,
    float ghost_opacity, float daylight, float hour, bool hour_set, bool flip_x,
    BoatImage *out_image, GpuSdlSceneStats *out_stats);

// One frame of 2D drawing (needs with_ui) on a canvas of the configured width x height, shown in
// the window at the largest whole-number scale and paced to the display. NULL on failure: see
// error.
BoatUiCanvas *review_sdl_host_begin_canvas(ReviewSdlHost *host, BoatColor clear);
bool review_sdl_host_end_canvas(ReviewSdlHost *host);
// The last finished canvas.
bool review_sdl_host_save_canvas(ReviewSdlHost *host, const char *path);

bool review_sdl_host_poll(ReviewSdlHost *host, ProteusSdlFrameEvents *out_events);
double review_sdl_host_now_seconds(void);

#endif // !defined(__EMSCRIPTEN__)

#endif
