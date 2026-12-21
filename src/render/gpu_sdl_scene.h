#ifndef PROTEUS_GPU_SDL_SCENE_H
#define PROTEUS_GPU_SDL_SCENE_H

// Basic SDL_GPU 3D waterfront scene renderer over GpuSdlDevice (RE3.2).
// Renders sky backdrop (with cloud mask texture), static culled map scenery, water mesh,
// instanced props/harbor/traffic/gulls/cars/lamps, and player/rival/ghost boats with flags.
// Keeps <SDL3/SDL.h> out of public headers.

#include "platform/boat_image.h"
#include "render/gpu_sdl_device.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_scene.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct GpuSdlScene GpuSdlScene;

typedef struct GpuSdlSceneStats {
    uint32_t draw_calls;
    uint32_t instances;
    uint32_t triangles;
    uint32_t tiles_drawn;
    uint32_t tiles_culled;
} GpuSdlSceneStats;

// Create scene pipelines, shared actor meshes, and built-in textures on DEVICE.
// DEVICE must outlive the returned scene.
GpuSdlScene *gpu_sdl_scene_create(GpuSdlDevice *device);

// Release all GPU meshes, textures, pipelines and host buffers owned by SCENE. Safe on NULL.
void gpu_sdl_scene_destroy(GpuSdlScene *scene);

// Upload an optional repeating roof albedo texture (e.g. assets/textures/roof.png).
// Passing NULL restores the built-in 1x1 white fallback.
bool gpu_sdl_scene_set_roof_texture(GpuSdlScene *scene, const BoatImage *image);

// Upload static map tiles, corner dressing boxes and crane for SCENERY.
// Passing NULL or an unready/basin scenery clears bound map geometry and returns true.
bool gpu_sdl_scene_bind_scenery(GpuSdlScene *scene, const WaterfrontScenery *scenery);

// Render FRAME (and optional WATER_MESH) into DEVICE's offscreen color + depth targets.
// Must be called between gpu_sdl_device_begin_frame() and gpu_sdl_device_end_frame[_readback]().
bool gpu_sdl_scene_render(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, GpuSdlSceneStats *out_stats);

#endif
