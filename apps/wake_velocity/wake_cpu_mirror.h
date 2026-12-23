#ifndef WAKE_CPU_MIRROR_H
#define WAKE_CPU_MIRROR_H
// The rearview mirror's image under --renderer cpu, at up to 30 Hz of simulated time like the GPU
// scene's own (render/gpu_sdl_rearview.h). Zero-initialize; set the light before the first update.

#include "platform/boat_image.h"
#include "render/boat_view.h"
#include "render/gpu_sdl_rearview.h"
#include "render/renderer3d.h"

#include <stdbool.h>

typedef struct {
    Renderer3D renderer;
    BoatCpuView view; // Its daylight and hour are the mirror's.
    GpuSdlRearviewCache cache;
    BoatColor pixels[GPU_SDL_REARVIEW_WIDTH * GPU_SDL_REARVIEW_HEIGHT];
} WakeCpuMirror;

bool wake_cpu_mirror_update(WakeCpuMirror *mirror, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, const BoatRivals *rivals);
BoatImage wake_cpu_mirror_image(WakeCpuMirror *mirror); // Borrowed.
void wake_cpu_mirror_destroy(WakeCpuMirror *mirror);

#endif
