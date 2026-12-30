#ifndef PROTEUS_GPU_SDL_SCENE_H
#define PROTEUS_GPU_SDL_SCENE_H

// SDL_GPU 3D waterfront scene renderer over GpuSdlDevice (RE3.2-RE3.3c).
// Renders wake-stamp field (RGBA16F + 1x1 float-blend self-probe + RGBA8 fallback), 60 Hz
// ping-pong water history PDE + 512^2 RGBA8 shore mask, dual directional shadow maps (near 1024^2
// + far 512^2), planar water reflection (160x120 RGBA8 + depth, 20% FOV overscan), ray-cast sky
// backdrop, culled static map scenery (city, facades with RGBA32F facadeData window mask, roofs,
// ground finishes, baked AO), opaque-to-water depth copy (LOADOP_LOAD pass resume), full classic
// & Nordic water (waterPatchPass 0/1/2, waterAtlas, sceneDepth, reflections, dusk streaks, dual
// shadows, clustered local lights), emissive windows/corners, bridge, instanced harbor/traffic/
// actors/gulls/cars/lamps/boats/flags, crane, Bayer-dithered ghost, optional props mesh, overcast
// storm overlay, HDR RGBA16F + 3-level bloom + WaterfrontGrade post composite (with RGBA8
// fallback), and 4x4 supersampled AA downsample. Keeps <SDL3/SDL.h> out of public headers.

#include "core/boat_types.h"
#include "platform/boat_image.h"
#include "render/gpu_sdl_device.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_grade.h"
#include "render/waterfront_scene.h"
#include "scenery/boat_water_atlas.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GPU_SDL_BLOOM_LEVELS = 3, // Half, quarter and eighth size (clamped >= 1).
    GPU_SDL_AA_SCALE = 4, // 4x4 supersampled box-average AA.
};

typedef struct GpuSdlScene GpuSdlScene;

typedef struct GpuSdlRenderModeConfig {
    bool hdr_requested;
    bool aa_requested;
    bool rgba16f_supported;
    bool float_blending_supported;
    bool force_rgba8_fallback;
} GpuSdlRenderModeConfig;

typedef struct GpuSdlRenderModeResolved {
    bool hdr_active;
    bool aa_active;
    bool rgba8_hdr_fallback;
    float detail_scale;
} GpuSdlRenderModeResolved;

typedef struct GpuSdlSceneStats {
    uint32_t draw_calls;
    uint32_t shadow_draw_calls;
    uint32_t reflection_draw_calls;
    uint32_t water_draw_calls;
    uint32_t post_draw_calls;
    uint32_t instances;
    uint32_t triangles;
    uint32_t shadow_triangles;
    uint32_t tiles_drawn; // Static map meshes of the opaque main pass.
    uint32_t tiles_culled;
    uint32_t detail_far_cells; // Cells the main view draws at the far level.
    uint32_t window_cells; // Cells holding the window quads of migrated buildings.
    uint32_t window_cells_expanded;
    uint32_t window_vertices_streamed; // Built ahead this frame, for cells not yet needed.
    uint32_t window_cells_released;
    uint32_t window_reveal_triangles;
    uint32_t local_lights;
    uint32_t facade_records;
    uint32_t wake_pieces;
    uint32_t wake_outside;
    uint32_t wake_crowd;
    uint32_t history_substeps;
    bool light_clusters_active;
    bool far_shadows_active;
    bool reflections_active;
    bool scene_depth_active;
    bool nordic_active;
    bool wake_stamp_float_blending;
    bool wake_stamp_rgba16f;
    bool water_history_rgba16f;
    bool hdr_active;
    bool aa_active;
    bool rgba8_hdr_fallback;
} GpuSdlSceneStats;

// Pure display-free HDR / 4x4 AA mutual-exclusion & RGBA8 fallback policy.
// When both AA and HDR are requested, 4x4 AA takes precedence (hdr_active = false, aa_active =
// true, detail_scale = 4.0).
GpuSdlRenderModeResolved gpu_sdl_resolve_render_mode(const GpuSdlRenderModeConfig *cfg);

// Compute bloom level LEVEL (0..GPU_SDL_BLOOM_LEVELS-1) dimensions: W>>(LEVEL+1), H>>(LEVEL+1)
// clamped to >= 1.
void gpu_sdl_bloom_level_size(
    int logical_width, int logical_height, int level, int *out_width, int *out_height);

// Create scene pipelines, shadow/reflection/wake-stamp/water-history targets, light cluster
// storage, shared actor meshes, and built-in textures on DEVICE. DEVICE must outlive the scene.
GpuSdlScene *gpu_sdl_scene_create(GpuSdlDevice *device);

// Release all GPU meshes, textures, pipelines and host buffers owned by SCENE. Safe on NULL.
void gpu_sdl_scene_destroy(GpuSdlScene *scene);

// Upload an optional repeating roof albedo texture (e.g. assets/textures/roof.png).
// Passing NULL restores the built-in 1x1 white fallback.
bool gpu_sdl_scene_set_roof_texture(GpuSdlScene *scene, const BoatImage *image);

// Upload an optional water atlas (shore distance/depth/shelter/chop). Passing NULL clears it.
// Binding map scenery also auto-loads boat_water_atlas_of(scenery->map) when available.
bool gpu_sdl_scene_set_water_atlas(GpuSdlScene *scene, const BoatWaterAtlas *atlas);

// Upload an optional mipmapped Nordic ripple tile image. Passing NULL restores the built-in
// procedural 256x256 mipmapped Nordic tile.
bool gpu_sdl_scene_set_nordic_tile(GpuSdlScene *scene, const BoatImage *image);

// Upload static map tiles (city, facades, roofs, ground/quay, windows), map water mesh,
// waterAtlas (if loaded), facadeData RGBA32F texture, baked vertex AO, corner dressing boxes and
// crane for SCENERY. Passing NULL or an unready/basin scenery clears bound map geometry.
bool gpu_sdl_scene_bind_scenery(GpuSdlScene *scene, const WaterfrontScenery *scenery);

// Feature toggles and per-frame scene options.
// Off, distant scenery keeps its near level (render/waterfront_detail.h); for comparison.
void gpu_sdl_scene_set_detail_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_shadows_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_atmosphere_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_lighting_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_light_clusters_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_light_cluster_reference(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_ambient_occlusion_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_emissive_hdr(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_overcast(GpuSdlScene *scene, float overcast);
// Revision of the water mesh passed to render (BoatWaterMeshCache.patch_revision). The same mesh
// pointer at the same revision is not uploaded again; 0, the default, uploads every frame.
void gpu_sdl_scene_set_water_revision(GpuSdlScene *scene, uint64_t revision);
// Extra geometry over the scene, in colours the caller has already lit.
void gpu_sdl_scene_set_props_mesh(GpuSdlScene *scene, const Mesh3D *props_mesh);

// HDR (RGBA16F + 3-level bloom + WaterfrontGrade), 4x4 AA supersampling, and grade controls.
// HDR and 4x4 AA are mutually exclusive (4x4 AA takes precedence when both are requested). Returns
// whether the requested mode is currently active.
bool gpu_sdl_scene_set_hdr_enabled(GpuSdlScene *scene, bool enabled);
bool gpu_sdl_scene_hdr_enabled(const GpuSdlScene *scene);
bool gpu_sdl_scene_hdr_active(const GpuSdlScene *scene);
size_t gpu_sdl_scene_hdr_bytes(const GpuSdlScene *scene);

bool gpu_sdl_scene_set_aa_enabled(GpuSdlScene *scene, bool enabled);
bool gpu_sdl_scene_aa_enabled(const GpuSdlScene *scene);
bool gpu_sdl_scene_aa_active(const GpuSdlScene *scene);

void gpu_sdl_scene_set_grade(GpuSdlScene *scene, WaterfrontGrade grade);
WaterfrontGrade gpu_sdl_scene_grade(const GpuSdlScene *scene);
void gpu_sdl_scene_set_bloom_strength(GpuSdlScene *scene, float strength);
float gpu_sdl_scene_bloom_strength(const GpuSdlScene *scene);

// Water, reflection, wake-stamp, water-history, Nordic, and RGBA8 fallback controls.
void gpu_sdl_scene_set_reflections_enabled(GpuSdlScene *scene, bool enabled);
// Resize the planar reflection (160x120 at first); failure keeps it. Not while a frame is active.
bool gpu_sdl_scene_set_reflection_size(GpuSdlScene *scene, int width, int height);
void gpu_sdl_scene_reflection_size(const GpuSdlScene *scene, int *width, int *height);
void gpu_sdl_scene_set_scene_depth_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_water_atlas_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_far_water_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_wake_stamp_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_water_history_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_nordic_enabled(GpuSdlScene *scene, bool enabled);
void gpu_sdl_scene_set_nordic_options(GpuSdlScene *scene, const float options[4]);

// Force deterministic RGBA8 fallback targets for HDR, wake_stamp and water_history (for testing
// fallback parity on RGBA16F-capable hardware). Must not be called while a frame is active.
bool gpu_sdl_scene_set_force_rgba8_fallback(GpuSdlScene *scene, bool force);

// Render FRAME (and optional WATER_MESH) into wake stamp, water history, shadow maps, planar
// reflection, and DEVICE's offscreen color + depth targets (through HDR bloom/grade or 4x4 AA
// downsample when active, with opaque-to-water depth copy and LOADOP_LOAD pass resume). Must be
// called between gpu_sdl_device_begin_frame() and gpu_sdl_device_end_frame[_readback]().
bool gpu_sdl_scene_render(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    const Mesh3D *water_mesh, GpuSdlSceneStats *out_stats);

#endif
