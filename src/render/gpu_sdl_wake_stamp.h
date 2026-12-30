#ifndef PROTEUS_GPU_SDL_WAKE_STAMP_H
#define PROTEUS_GPU_SDL_WAKE_STAMP_H

// SDL_GPU object-wake record uploader, 1x1 float-blend self-probe, and 1024^2 additive wake stamp
// field (RGBA16F primary + RGBA8 fallback) for proteus_gpu_sdl (RE3.3b).
// Keeps <SDL3/SDL.h> out of public headers.

#include "render/gpu_sdl_device.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GPU_SDL_WAKE_STAMP_SIZE = 1024,
    GPU_SDL_WAKE_STAMP_PIECES = 256,
};

#define GPU_SDL_WAKE_STAMP_SPACING 0.25f

typedef struct GpuSdlWakeStamp GpuSdlWakeStamp;

// Create wake-stamp pipelines, run the 1x1 RGBA16F additive float-blend self-probe, and allocate
// the SIZE x SIZE stamp target (RGBA16F when supported and !FORCE_RGBA8_FALLBACK, else RGBA8).
GpuSdlWakeStamp *gpu_sdl_wake_stamp_create(
    GpuSdlDevice *device, int size, float spacing, bool force_rgba8_fallback);

void gpu_sdl_wake_stamp_destroy(GpuSdlWakeStamp *stamp);

bool gpu_sdl_wake_stamp_resize(GpuSdlWakeStamp *stamp, int size, float spacing);

// Switch between RGBA16F (when probed & supported) and deterministic RGBA8 fallback.
// Must not be called while a frame is active.
bool gpu_sdl_wake_stamp_set_force_rgba8(GpuSdlWakeStamp *stamp, bool force_rgba8);

// True if the 1x1 RGBA16F ONE+ONE signed float-blend self-probe passed on this device.
bool gpu_sdl_wake_stamp_float_blending_supported(const GpuSdlWakeStamp *stamp);

// True if the active stamp target is RGBA16F (signed heights/slopes/foam); false for RGBA8
// fallback (non-negative crest foam for water_history; water shader uses analytic objectWake).
bool gpu_sdl_wake_stamp_is_rgba16f(const GpuSdlWakeStamp *stamp);

bool gpu_sdl_wake_stamp_valid(const GpuSdlWakeStamp *stamp);

// Sampled area for water & water_history shaders: origin X/Z, 1/extent, half-texel UV guard.
void gpu_sdl_wake_stamp_rect(const GpuSdlWakeStamp *stamp, float rect[4]);

int gpu_sdl_wake_stamp_pieces(const GpuSdlWakeStamp *stamp);
int gpu_sdl_wake_stamp_crowd(const GpuSdlWakeStamp *stamp); // Pieces of BoatWakeCrowd.
int gpu_sdl_wake_stamp_outside(const GpuSdlWakeStamp *stamp);
int gpu_sdl_wake_stamp_count(const GpuSdlWakeStamp *stamp);
int gpu_sdl_wake_stamp_players(const GpuSdlWakeStamp *stamp);
float gpu_sdl_wake_stamp_life(const GpuSdlWakeStamp *stamp);
float gpu_sdl_wake_stamp_traffic_life(const GpuSdlWakeStamp *stamp);

#endif
