#ifndef PROTEUS_GPU_SDL_DEVICE_H
#define PROTEUS_GPU_SDL_DEVICE_H

// SDL_GPU device, swapchain presentation, offscreen targets and readback (RE3.2).
// Keeps <SDL3/SDL.h> out of public headers; callers pass ProteusSdlShell *.

#include "platform/boat_image.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct ProteusSdlShell ProteusSdlShell;
typedef struct GpuSdlDevice GpuSdlDevice;

enum {
    GPU_SDL_DEFAULT_WIDTH = 320,
    GPU_SDL_DEFAULT_HEIGHT = 200,
};

typedef enum GpuSdlShaderFormatBits {
    GPU_SDL_SHADER_MSL = 1u << 0,
    GPU_SDL_SHADER_SPIRV = 1u << 1,
    GPU_SDL_SHADER_DXIL = 1u << 2,
    GPU_SDL_SHADER_WGSL = 1u << 3, // Browser.
} GpuSdlShaderFormatBits;

typedef struct GpuSdlDeviceConfig {
    int logical_width; // Defaults to 320 when <= 0.
    int logical_height; // Defaults to 200 when <= 0.
    bool debug_mode; // Enable backend GPU validation layers when supported.
    bool present_flip_x; // Default horizontal mirror flag for swapchain presentation.
    const char *shader_dir; // Optional directory of compiled SDL shaders (NULL = default probe).
} GpuSdlDeviceConfig;

typedef struct GpuSdlDeviceInfo {
    char driver[32];
    char device_name[128];
    uint32_t shader_formats; // Bitmask of GpuSdlShaderFormatBits.
    bool depth32_supported;
    bool scene_depth_supported;
    bool rgba16f_supported;
    bool rgba32f_supported;
    bool immediate_present_supported;
} GpuSdlDeviceInfo;

// Create an SDL_GPU device, claim SHELL's window, and allocate offscreen color/depth targets.
// On failure returns NULL and writes a human-readable diagnostic to ERROR_BUF (if non-NULL).
GpuSdlDevice *gpu_sdl_device_create(
    ProteusSdlShell *shell, const GpuSdlDeviceConfig *config, char *error_buf, size_t error_size);

// Release all GPU resources and unclaim the window. Safe on NULL.
void gpu_sdl_device_destroy(GpuSdlDevice *device);

// Recreate offscreen color and depth targets to LOGICAL_WIDTH x LOGICAL_HEIGHT.
// Must not be called while a frame is active.
bool gpu_sdl_device_resize_targets(GpuSdlDevice *device, int logical_width, int logical_height);

GpuSdlDeviceInfo gpu_sdl_device_info(const GpuSdlDevice *device);
void gpu_sdl_device_logical_size(const GpuSdlDevice *device, int *width, int *height);
const char *gpu_sdl_device_error(const GpuSdlDevice *device);

// CPU wall time inside the SDL calls. Reset at begin_frame, zero for skipped calls.
typedef struct {
    float acquire_ms, submit_ms, swapchain_wait_ms;
} GpuSdlPresentTimes;
GpuSdlPresentTimes gpu_sdl_device_present_times(const GpuSdlDevice *device);

// Begin a frame by acquiring a GPU command buffer.
bool gpu_sdl_device_begin_frame(GpuSdlDevice *device);

// Present the offscreen color target to the claimed window's swapchain using centered integer
// scaling and nearest-neighbour filtering (top-left origin; optional horizontal FLIP_X).
// If the window is minimized (NULL swapchain texture), skips cleanly and returns true.
bool gpu_sdl_device_present(GpuSdlDevice *device, bool flip_x);

// Present in step with the display (the default) or at once. Without immediate presentation the
// swapchain replaces waiting frames instead, or keeps the display's pace. Not during a frame.
bool gpu_sdl_device_set_vsync(GpuSdlDevice *device, bool vsync);
// Block until the GPU can take another presented frame, so that the caller reads its input after
// that wait and not before it.
void gpu_sdl_device_wait_swapchain(GpuSdlDevice *device);

// Submit the current frame's command buffer without readback.
bool gpu_sdl_device_end_frame(GpuSdlDevice *device);

// Download the offscreen color target into OUT_IMAGE (top-left RGBA8), submit with a fence,
// wait for completion, and copy pixels into OUT_IMAGE (allocating/resizing as needed).
bool gpu_sdl_device_end_frame_readback(GpuSdlDevice *device, BoatImage *out_image);

#endif
