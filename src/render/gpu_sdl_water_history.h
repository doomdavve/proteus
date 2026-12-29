#ifndef PROTEUS_GPU_SDL_WATER_HISTORY_H
#define PROTEUS_GPU_SDL_WATER_HISTORY_H

// SDL_GPU 60 Hz ping-pong foam history and damped explicit ripple PDE with 512^2 RGBA8 shore mask
// and 512^2 RGBA16F (or RGBA8 encoded fallback) state targets for proteus_gpu_sdl (RE3.3b).
// Keeps <SDL3/SDL.h> out of public headers.

#include "core/boat_coast.h"
#include "core/boat_types.h"
#include "core/boat_water.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_mesh.h"
#include "render/gpu_sdl_wake_stamp.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GPU_SDL_WATER_HISTORY_SIZE = 512,
    GPU_SDL_WATER_HISTORY_HZ = 60,
    GPU_SDL_WATER_HISTORY_CATCH_UP = 4,
    GPU_SDL_WATER_HISTORY_PREROLL = 60,
    GPU_SDL_WATER_HISTORY_BLOCK = 16,
    GPU_SDL_WATER_HISTORY_HULLS = 8,
    GPU_SDL_WATER_HISTORY_CONTACTS = 12,
    GPU_SDL_WATER_HISTORY_SOURCES = 16,
};

#define GPU_SDL_WATER_HISTORY_SPACING 0.25f
#define GPU_SDL_WATER_HISTORY_JUMP 0.5
#define GPU_SDL_WATER_HISTORY_TELEPORT 32.0f
#define GPU_SDL_WATER_HISTORY_FADE 8.0f

typedef struct GpuSdlWaterHistoryTuning {
    float foam_half_life;
    float foam_seed_gain;
    BoatVec2 foam_drift;
    float ripple_speed;
    float ripple_half_life;
    float ripple_limit;
    float ripple_slope_gain;
    float bow_impulse;
    float contact_impulse;
    float rain_rate;
    float rain_impulse;
} GpuSdlWaterHistoryTuning;

typedef struct GpuSdlWaterHistoryInput {
    double time;
    uint64_t content;
    BoatVec2 centre;
    int hull_count;
    BoatVec3 hulls[GPU_SDL_WATER_HISTORY_HULLS];
    int contact_count;
    BoatVec2 contacts[GPU_SDL_WATER_HISTORY_CONTACTS];
    float rain[4]; // Squall centre X/Z, radius, grown (0..1); zero means no rain.
    const GpuSdlMesh *map_water; // NULL keeps every texel open (e.g. basin).
    const GpuSdlWakeStamp *stamp; // Optional active wake stamp seeding crest foam.
    float shore_foam;
    float swell_scale;
    const BoatCoast *coast;
    const BoatCoast *coast_next;
    float coast_blend;
    BoatSwellWind swell_wind;
} GpuSdlWaterHistoryInput;

typedef struct GpuSdlWaterHistory GpuSdlWaterHistory;

GpuSdlWaterHistoryTuning gpu_sdl_water_history_default_tuning(void);

GpuSdlWaterHistory *gpu_sdl_water_history_create(
    GpuSdlDevice *device, bool float_targets, bool force_rgba8_fallback);

void gpu_sdl_water_history_destroy(GpuSdlWaterHistory *history);

void gpu_sdl_water_history_invalidate(GpuSdlWaterHistory *history);

// Switch between RGBA16F (when float targets supported) and deterministic RGBA8 encoded fallback.
// Must not be called while a frame is active.
bool gpu_sdl_water_history_set_force_rgba8(GpuSdlWaterHistory *history, bool force_rgba8);

bool gpu_sdl_water_history_is_rgba16f(const GpuSdlWaterHistory *history);
bool gpu_sdl_water_history_valid(const GpuSdlWaterHistory *history);
float gpu_sdl_water_history_slope_gain(const GpuSdlWaterHistory *history);
void gpu_sdl_water_history_rect(const GpuSdlWaterHistory *history, float rect[4]);

// Decode parameters for water.frag.hlsl: h = (texel.g - offset_scale[0]) * offset_scale[1].
// RGBA16F returns {0.0, 1.0}; RGBA8 returns {128/255, ripple_limit * 255/127}.
void gpu_sdl_water_history_decode_params(
    const GpuSdlWaterHistory *history, float out_offset_scale[2]);

int gpu_sdl_water_history_last_substeps(const GpuSdlWaterHistory *history);

#endif
