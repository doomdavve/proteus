#ifndef PROTEUS_GPU_SDL_SCENE_H
#define PROTEUS_GPU_SDL_SCENE_H

// SDL_GPU 3D waterfront scene renderer over GpuSdlDevice (RE3.2-RE3.3a).
// Renders dual directional shadow maps (near 1024x1024 + far 512x512), ray-cast sky backdrop
// (sun/moon discs & halos, cloud mask, squall clouds/rain), culled static map scenery (city,
// facades with RGBA32F facadeData window mask, roofs, ground finishes, baked AO, windows, corner
// dressing, crane, bridge), clustered RGBA32F local lights + 32-light uniform fallback, instanced
// actors/harbor/traffic/gulls/cars/lamps/boats/flags, Bayer-dithered ghost, optional props mesh,
// and overcast storm overlay. Keeps <SDL3/SDL.h> out of public headers.

#include "platform/boat_image.h"
#include "render/gpu_sdl_device.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_scene.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct GpuSdlScene GpuSdlScene;

typedef struct GpuSdlSceneStats {
    uint32_t draw_calls;
    uint32_t shadow_draw_calls;
    uint32_t instances;
    uint32_t triangles;
    uint32_t shadow_triangles;
    uint32_t tiles_drawn;
    uint32_t tiles_culled;
    uint32_t local_lights;
    uint32_t facade_records;
    bool light_clusters_active;
    bool far_shadows_active;
} GpuSdlSceneStats;

// Create scene pipelines, shadow targets, light cluster storage, shared actor meshes, and built-in
// textures on DEVICE. DEVICE must outlive the returned scene.
GpuSdlScene *gpu_sdl_scene_create(GpuSdlDevice *device);

// Release all GPU meshes, textures, pipelines and host buffers owned by SCENE. Safe on NULL.
void gpu_sdl_scene_destroy(GpuSdlScene *scene);

// Upload an optional repeating roof albedo texture (e.g. assets/textures/roof.png).
// Passing NULL restores the built-in 1x1 white fallback.
bool gpu_sdl_scene_set_roof_texture(GpuSdlScene *scene, const BoatImage *image);

// Upload static map tiles (city, facades, roofs, ground/quay, windows), facadeData RGBA32F
// texture, baked vertex AO, corner dressing boxes and crane for SCENERY.
// Passing NULL or an unready/basin scenery clears bound map geometry and returns true.
bool gpu_sdl_scene_bind_scenery(GpuSdlScene *scene, const WaterfrontScenery *scenery);

// Feature toggles and per-frame scene options (all enabled by default except HDR gain/overcast).
void gpu_sdl_scene_set_shadows_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_atmosphere_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_lighting_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_light_clusters_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_light_cluster_reference(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_ambient_occlusion_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_emissive_hdr(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_overcast(GpuSdlScene *scene, float overcast);
void gpu_sdl_scene_set_props_mesh(GpuSdlScene *scene, const Mesh3D *props_mesh);

// Render FRAME (and optional WATER_MESH) into shadow maps and DEVICE's offscreen color + depth
// targets. Must be called between gpu_sdl_device_begin_frame() and
// gpu_sdl_device_end_frame[_readback]().
bool gpu_sdl_scene_render(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, GpuSdlSceneStats *out_stats);

#endif
