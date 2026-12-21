#ifndef PROTEUS_GPU_SDL_REARVIEW_H
#define PROTEUS_GPU_SDL_REARVIEW_H

// SDL_GPU rear-view mirror target (112x40 RGBA8 + depth + optional scene_depth) with <=30 Hz
// virtual-time cadence gating (RE3.3c). Keeps <SDL3/SDL.h> out of public headers.

#include "core/boat_world.h"
#include "platform/boat_image.h"
#include "render/boat_presentation.h"
#include "render/boat_view.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_scene.h"
#include "render/waterfront_scene.h"

#include <stdbool.h>
#include <stdint.h>

enum {
    GPU_SDL_REARVIEW_WIDTH = 112,
    GPU_SDL_REARVIEW_HEIGHT = 40,
    GPU_SDL_REARVIEW_TOP = 4,
    GPU_SDL_REARVIEW_BOTTOM = GPU_SDL_REARVIEW_TOP + GPU_SDL_REARVIEW_HEIGHT + 2,
    GPU_SDL_REARVIEW_HZ = 30,
};

typedef struct GpuSdlRearview GpuSdlRearview;

// Cache invalidation key driven exclusively by virtual/simulation time (never wall clock).
typedef struct GpuSdlRearviewKey {
    const void *location;
    uint64_t generation;
    float daylight;
    float hour;
    bool hour_set;
    double time;
} GpuSdlRearviewKey;

typedef struct GpuSdlRearviewCache {
    bool sampled;
    const void *location;
    uint64_t generation;
    float daylight;
    float hour;
    bool hour_set;
    double sampled_time;
} GpuSdlRearviewCache;

// Pure display-free <=30 Hz cadence check matching src/render/boat_rearview.c.
bool gpu_sdl_rearview_should_update(const GpuSdlRearviewCache *cache, const GpuSdlRearviewKey *key);
void gpu_sdl_rearview_record_sample(GpuSdlRearviewCache *cache, const GpuSdlRearviewKey *key);

// Allocate the 112x40 RGBA8 color target, 112x40 depth target, and (when supported) 112x40
// scene_depth copy target on DEVICE. DEVICE must outlive the rearview mirror.
GpuSdlRearview *gpu_sdl_rearview_create(GpuSdlDevice *device);
void gpu_sdl_rearview_destroy(GpuSdlRearview *rearview);

// Reset the 30 Hz cache so the next update always re-renders.
void gpu_sdl_rearview_invalidate(GpuSdlRearview *rearview);

// True once at least one rearview frame has been rendered.
bool gpu_sdl_rearview_sampled(const GpuSdlRearview *rearview);

// Opaque texture handle for RE3.4 2D/HUD composition (112x40 RGBA8, point-filtered).
// Returns NULL if REARVIEW is NULL or has not been sampled yet.
const GpuSdlTexture *gpu_sdl_rearview_texture(const GpuSdlRearview *rearview);

// Render a caller-evaluated rear-camera WaterfrontSceneFrame into the 112x40 RGBA8 rearview target
// (forcing supersampled=0, hdr=0, emissive_hdr=0) when KEY triggers a <=30 Hz update.
// Must be called between gpu_sdl_device_begin_frame() and gpu_sdl_device_end_frame[_readback]().
// Sets *OUT_RENDERED (if non-NULL) to true when a GPU render actually occurred, false when cached.
bool gpu_sdl_rearview_render_frame(GpuSdlRearview *rearview, GpuSdlScene *scene,
    const WaterfrontSceneFrame *rear_frame, const Mesh3D *water_mesh, const GpuSdlRearviewKey *key,
    bool *out_rendered);

// Evaluate BoatCamera { .rear_view = true } from VIEW/PRESENTATION/WORLD/RIVALS and update the
// 112x40 RGBA8 rearview target at <=30 Hz using virtual simulation time.
// Must be called between gpu_sdl_device_begin_frame() and gpu_sdl_device_end_frame[_readback]().
bool gpu_sdl_rearview_update(GpuSdlRearview *rearview, GpuSdlScene *scene,
    const BoatViewState *view, const BoatPresentation *presentation, const BoatWorld *world,
    const BoatRivals *rivals, const Mesh3D *water_mesh, float daylight, float hour, bool hour_set,
    bool *out_rendered);

// Download the 112x40 RGBA8 rearview color target into OUT_IMAGE.
// Must be called outside an active frame (after gpu_sdl_device_end_frame[_readback]()).
bool gpu_sdl_rearview_readback(GpuSdlRearview *rearview, BoatImage *out_image);

#endif
