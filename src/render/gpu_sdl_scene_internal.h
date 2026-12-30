#ifndef PROTEUS_GPU_SDL_SCENE_INTERNAL_H
#define PROTEUS_GPU_SDL_SCENE_INTERNAL_H

// Private scene structures and pass helpers shared ONLY among src/render/gpu_sdl_scene*.c.
// Never include this header from public headers or outside proteus_gpu_sdl, except in
// tests/render/validate_gpu_sdl_sea.c, which reads the water pass back.

#include "render/gpu_sdl_internal.h"
#include "render/gpu_sdl_scene.h"
#include "render/waterfront_detail.h"
#include "render/waterfront_harbor_view.h"
#include "render/waterfront_lights.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GPU_SDL_SHADOW_MAP_SIZE = 1024,
    GPU_SDL_FAR_SHADOW_MAP_SIZE = 512,
    GPU_SDL_REFLECTION_WIDTH = 160, // Until gpu_sdl_scene_set_reflection_size.
    GPU_SDL_REFLECTION_HEIGHT = 120,
    GPU_SDL_NORDIC_TILE_SIZE = 256,
    GPU_SDL_GUST_WAVES = 4,
    GPU_SDL_GLITTER_WAVES = 5,
    GPU_SDL_MAX_FALLBACK_LIGHTS = 32,
    GPU_SDL_LIGHT_CANDIDATES = WATERFRONT_LIGHTS_MAX + 128,
    GPU_SDL_QUAY_LIGHT_ID = 2000,
    GPU_SDL_GROUND_ASPHALT = 1,
    GPU_SDL_GROUND_PAVING = 2,
    GPU_SDL_GROUND_CONCRETE = 3,
    GPU_SDL_GROUND_PLANTING = 4,
    GPU_SDL_FACADE_BRICK = 1,
    GPU_SDL_FACADE_PLASTER = 2,
    GPU_SDL_FACADE_PANEL = 3,
};

#define GPU_SDL_FAR_SHADOW_COVERAGE 768.0f
#define GPU_SDL_QUAY_LIGHT_COLOR ((BoatColor) { 255, 206, 128, 255 })

typedef struct CityFrameUniforms {
    float ambient_color_occ[4];
    float directional_color_intensity[4];
    float directional_direction_shadows[4];
    float light_view_projection[16];
    float far_light_view_projection[16];
    float far_shadow_atmo_refl[4];
    float camera_position_fog_start[4];
    float fog_color_fog_end[4];
    float fog_emissive_ghost_win_light[4];
    float window_lit_minute[4];
    float window_dark_mask[4];
    float window_mean[4];
    float window_anchor_range_local_cnt[4];
    float light_cluster_layout[4];
    int32_t light_cluster_params[4];
    float local_light_pos_radius[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
    float local_light_color_intensity[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
    float local_light_direction[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
    float local_light_cone[GPU_SDL_MAX_FALLBACK_LIGHTS][4];
} CityFrameUniforms;

typedef enum SceneBatchPhase {
    SCENE_PHASE_OPAQUE = 0,
    SCENE_PHASE_POST_WATER = 1,
    SCENE_PHASE_REFLECTION = 2,
    SCENE_PHASE_SHADOW = 3,
    SCENE_PHASE_FAR_SHADOW = 4,
    SCENE_PHASE_COUNT,
} SceneBatchPhase;

// One render target (main or rear view). All pointers are borrowed for this call.
// Upload fills the batch offsets, simulation resolves history, and the depth
// copy and water pass use the same pair of uploaded meshes.
typedef struct GpuSdlScenePasses {
    SDL_GPUCommandBuffer *cmd;
    const WaterfrontSceneFrame *frame;
    const GpuSdlRenderTarget *target;
    float aspect;
    BoatMat4 vp, near_light_vp, far_light_vp, refl_vp;
    View3D refl_cam;
    bool shadows_active, far_shadows_active, reflections_active;
    bool scene_depth_active, nordic_active;
    bool has_object_wakes, history_active;
    uint32_t batch_offsets[SCENE_PHASE_COUNT];
    const GpuSdlMesh *flat_water, *near_water;
} GpuSdlScenePasses;

// Views that hold their own detail levels between frames.
enum {
    GPU_SDL_DETAIL_MAIN,
    GPU_SDL_DETAIL_REFLECTION,
    GPU_SDL_DETAIL_VIEWS,
};

enum {
    TEX_WHITE = 0,
    TEX_ROOF = 1,
};

// Static map meshes per render tile, and per detail cell (render/waterfront_detail.h).
typedef enum MapTileClass {
    MAP_CITY,
    MAP_FACADES,
    MAP_ROOFS,
    MAP_QUAY,
    MAP_EMISSIVE,
    MAP_TERRAIN, // Mountain land (render/waterfront_slopes.h), with a shaded surface.
    MAP_TILE_CLASSES,
} MapTileClass;

typedef enum MapCellClass {
    MAP_CORNER,
    MAP_CORNER_FAR,
    MAP_WINDOWS,
    MAP_WINDOWS_FAR,
    MAP_FACADE_WINDOWS, // Quads of the migrated buildings near the anchor; come and go.
    MAP_CELL_CLASSES,
} MapCellClass;

enum {
    MESH_UNIT_CUBE = 0,
    MESH_UNIT_PLANE,
    MESH_HARBOR_QUAY,
    MESH_HARBOR_PONTOON,
    MESH_HARBOR_FERRY,
    MESH_LIFT_SPAN,
    MESH_PLAYER_FLAG,
    MESH_GHOST_FLAG,
    MESH_WATER,
    MESH_PROPS,
    MESH_WINDOW_REVEAL,
    MESH_CRANE,
    MESH_BIRCH,
    MESH_BIRCH_FAR,
    MESH_PLAYER_HULL_BASE,
    MESH_PLAYER_CABIN_BASE = MESH_PLAYER_HULL_BASE + BOAT_SKIN_COUNT,
    MESH_PLAYER_ENGINE_BASE = MESH_PLAYER_CABIN_BASE + BOAT_SKIN_COUNT,
    MESH_GULL_BASE = MESH_PLAYER_ENGINE_BASE + BOAT_SKIN_COUNT,
    MESH_HARBOR_RECIPE_BASE = MESH_GULL_BASE + WATERFRONT_GULL_PARTS,
    MESH_HARBOR_CUSTOM_BASE = MESH_HARBOR_RECIPE_BASE + BOAT_SCENE_BERTH_RECIPES,
    MESH_TRAFFIC_BASE = MESH_HARBOR_CUSTOM_BASE + WATERFRONT_HARBOR_HULLS,
    MESH_RIVAL_FLAG_BASE = MESH_TRAFFIC_BASE + WATERFRONT_TRAFFIC_MESH_SLOTS,
    MESH_DYNAMIC_TILE_BASE = MESH_RIVAL_FLAG_BASE + WATERFRONT_RIVALS,
};

typedef struct GpuSdlWoodsCell {
    uint32_t first, count; // In woods_buffer.
    BoatBoundingBox bounds;
} GpuSdlWoodsCell;

struct GpuSdlScene {
    GpuSdlDevice *device;

    SDL_GPUGraphicsPipeline *sky_pipeline;
    SDL_GPUGraphicsPipeline *shadow_cull_back_pipeline;
    SDL_GPUGraphicsPipeline *shadow_cull_none_pipeline;
    SDL_GPUGraphicsPipeline *city_cull_back_pipeline;
    SDL_GPUGraphicsPipeline *city_cull_none_pipeline;
    SDL_GPUGraphicsPipeline *water_pipeline;
    SDL_GPUGraphicsPipeline *overcast_pipeline;

    SDL_GPUGraphicsPipeline *sky_hdr_pipeline;
    SDL_GPUGraphicsPipeline *city_cull_back_hdr_pipeline;
    SDL_GPUGraphicsPipeline *city_cull_none_hdr_pipeline;
    SDL_GPUGraphicsPipeline *water_hdr_pipeline;
    SDL_GPUGraphicsPipeline *overcast_hdr_pipeline;
    SDL_GPUGraphicsPipeline *post_hdr_replace_pipeline;
    SDL_GPUGraphicsPipeline *post_hdr_add_pipeline;
    SDL_GPUGraphicsPipeline *post_ldr_pipeline;
    SDL_GPUGraphicsPipeline *downsample_pipeline;
    bool hdr_pipelines_ready;

    SDL_GPUTexture *near_shadow_tex;
    SDL_GPUTexture *far_shadow_tex;
    SDL_GPUTexture *reflection_color_tex;
    SDL_GPUTexture *reflection_depth_tex;
    int reflection_width;
    int reflection_height;

    SDL_GPUTexture *hdr_color_tex;
    SDL_GPUTexture *bloom_tex[GPU_SDL_BLOOM_LEVELS];
    int hdr_width;
    int hdr_height;
    int bloom_width[GPU_SDL_BLOOM_LEVELS];
    int bloom_height[GPU_SDL_BLOOM_LEVELS];

    SDL_GPUTexture *ldr_post_tex;
    int ldr_post_width;
    int ldr_post_height;

    SDL_GPUTexture *aa_color_tex;
    SDL_GPUTexture *aa_depth_tex;
    SDL_GPUTexture *aa_scene_depth_tex;
    int aa_width;
    int aa_height;

    GpuSdlTexture *white_tex;
    GpuSdlTexture *dummy_rgba32f_tex;
    GpuSdlTexture *sky_mask_tex;
    GpuSdlTexture *roof_tex;
    GpuSdlTexture *facade_data_tex;
    GpuSdlTexture *light_clusters_tex;
    GpuSdlTexture *water_atlas_tex;
    GpuSdlTexture *terrain_heights;
    float terrain_rect[4];
    GpuSdlTexture *default_nordic_tex;
    GpuSdlTexture *custom_nordic_tex;

    float water_atlas_rect[4];
    float shore_foam[2];

    GpuSdlWakeStamp *wake_stamp;
    GpuSdlWaterHistory *water_history;

    WaterfrontLightClusters *light_clusters;
    float *light_texels;
    int light_rows;
    bool light_clusters_active;
    WaterfrontLight fallback_lights[GPU_SDL_MAX_FALLBACK_LIGHTS];
    int fallback_light_ids[GPU_SDL_MAX_FALLBACK_LIGHTS];
    int fallback_light_count;

    GpuSdlMesh *unit_cube;
    GpuSdlMesh *unit_plane;
    GpuSdlMesh *player_hull[BOAT_SKIN_COUNT];
    GpuSdlMesh *player_cabin[BOAT_SKIN_COUNT];
    GpuSdlMesh *player_engine[BOAT_SKIN_COUNT];
    GpuSdlMesh *gull[WATERFRONT_GULL_PARTS];
    GpuSdlMesh *harbor_quay;
    GpuSdlMesh *harbor_pontoon;
    GpuSdlMesh *harbor_ferry;
    GpuSdlMesh *harbor_recipe[BOAT_SCENE_BERTH_RECIPES];
    GpuSdlMesh *harbor_custom[WATERFRONT_HARBOR_HULLS];
    WaterfrontHarborModels harbor_models;
    GpuSdlMesh *traffic[WATERFRONT_TRAFFIC_MESH_SLOTS];
    GpuSdlMesh *lift_span;

    GpuSdlMesh *player_flag;
    GpuSdlMesh *rival_flags[WATERFRONT_RIVALS];
    GpuSdlMesh *ghost_flag;
    GpuSdlMesh *water_mesh;
    GpuSdlMesh *props_mesh;

    GpuSdlMesh **map_meshes; // By MapTileClass and tile, then MapCellClass and detail cell.
    // Where each triangle of SCENERY's mesh went: its map mesh and first index, so that clearings
    // can leave it out. A MESH of UINT32_MAX is one that they cannot, such as water.
    struct GpuSdlMapFace {
        uint32_t mesh, first;
    } *map_faces;
    const WaterfrontScenery *scenery; // Borrowed while it is bound.
    WaterfrontClearing clearings[WATERFRONT_CLEARINGS]; // What the meshes leave out now.
    int clearing_count;
    size_t tile_count;
    size_t detail_cells;
    unsigned char *detail_far[GPU_SDL_DETAIL_VIEWS]; // Per cell: this view draws the far level.
    WaterfrontWindowField window_field;
    // The cell whose windows are being built, and the next of its facades.
    GpuSdlMeshStream window_stream;
    BoatVec3 window_anchor; // Of the previous frame, once there is one.
    bool window_anchored;
    size_t window_stream_cell;
    unsigned window_stream_facade;
    GpuSdlMesh *window_reveal;
    GpuSdlVertex *window_reveal_scratch;
    uint32_t window_reveal_capacity;
    bool window_reveal_stale;
    GpuSdlMesh *basin_water; // The harbour basin's flat surface; its waves are the near patch.
    GpuSdlMesh *map_water;
    GpuSdlMesh *horizon_water;
    GpuSdlMesh *crane;
    GpuSdlMesh *birch, *birch_far;
    SDL_GPUBuffer *woods_buffer; // Tree instances in cell order, written once per map.
    GpuSdlWoodsCell *woods; // Per detail cell.
    uint32_t facade_record_count;
    uint64_t scenery_content_key;
    float cafe_lift;
    bool has_scenery;
    bool river_scenery;

    bool detail_enabled;
    bool shadows_enabled;
    bool atmosphere_enabled;
    bool lighting_enabled;
    bool light_clusters_enabled;
    bool light_cluster_reference;
    bool ambient_occlusion_enabled;
    bool emissive_hdr;
    bool reflections_enabled;
    bool scene_depth_enabled;
    bool water_atlas_enabled;
    bool far_water_enabled;
    bool wake_stamp_enabled;
    bool water_history_enabled;
    bool nordic_enabled;
    bool force_rgba8_fallback;
    bool hdr_requested;
    bool aa_requested;
    WaterfrontGrade grade;
    float nordic_options[4];
    float overcast;
    const Mesh3D *pending_props;
    uint64_t water_revision; // Of the caller's water mesh; 0 when unknown.
    const Mesh3D *uploaded_water; // What water_mesh holds, with its revision.
    uint64_t uploaded_water_revision;

    GpuSdlInstanceBatch batches[SCENE_PHASE_COUNT];
    SDL_GPUBuffer *instance_buffer;
    uint32_t instance_buffer_bytes;
    GpuSdlUploads uploads; // Of the frame's copy pass.
};

// Geometry, scenery binding, mesh/texture resolution, and per-frame batch upload.
void gpu_sdl_scene_clear_bound_scenery(GpuSdlScene *scene);
BoatVec3 gpu_sdl_scene_crane_point(float x, float y, float z);
const GpuSdlMesh *gpu_sdl_scene_resolve_mesh(const GpuSdlScene *scene, uint32_t mesh_id);
const GpuSdlTexture *gpu_sdl_scene_resolve_texture(const GpuSdlScene *scene, uint32_t texture_id);
bool gpu_sdl_scene_prepare_and_upload_frame(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, const Mesh3D *water_mesh, BoatMat4 vp, BoatMat4 refl_vp,
    BoatMat4 near_light_vp, BoatMat4 far_light_vp, bool reflections_active, bool shadows_active,
    bool far_shadows_active, bool has_object_wakes, bool emissive_hdr,
    uint32_t out_batch_offsets[SCENE_PHASE_COUNT], GpuSdlSceneStats *stats);
// Before the frame's first pass: the detail level of every cell in the main view (MAIN_HEIGHT
// presented pixels) and the reflection, and the window quads and relief near the anchor.
bool gpu_sdl_scene_select_detail(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    float main_height, float reflection_fov, GpuSdlSceneStats *stats);

// Shadows, local lighting, sky, city batch draw, and overcast overlay.
bool gpu_sdl_scene_create_shadow_targets(GpuSdlScene *scene);
int gpu_sdl_scene_gather_dusk_fixtures(
    const WaterfrontSceneFrame *frame, BoatVec3 *lenses, int capacity);
void gpu_sdl_scene_prepare_lights(GpuSdlScene *scene, const WaterfrontSceneFrame *frame);
CityFrameUniforms gpu_sdl_scene_build_city_frame_uniforms(const GpuSdlScene *scene,
    const WaterfrontSceneFrame *frame, BoatVec3 camera_pos, BoatMat4 near_light_vp,
    BoatMat4 far_light_vp, bool shadows_active, bool far_shadows_active, bool reflection_pass,
    bool emissive_hdr, int target_width);
void gpu_sdl_scene_draw_sky(GpuSdlScene *scene, SDL_GPURenderPass *pass, SDL_GPUCommandBuffer *cmd,
    const View3D *cam, const WaterfrontSceneFrame *frame, float aspect, bool target_is_hdr,
    uint32_t *draw_calls, uint32_t *triangles);
void gpu_sdl_scene_draw_city_batch(GpuSdlScene *scene, SDL_GPURenderPass *pass,
    SDL_GPUCommandBuffer *cmd, const GpuSdlInstanceBatch *batch, uint32_t base_instance,
    BoatMat4 vp, const CityFrameUniforms *frame_u, const WaterfrontSceneFrame *frame,
    bool force_cull_none, bool target_is_hdr, uint32_t *draw_calls, uint32_t *instances,
    uint32_t *triangles);
bool gpu_sdl_scene_run_shadow_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    SDL_GPUTexture *shadow_tex, BoatMat4 light_vp, SceneBatchPhase phase, uint32_t base_instance,
    GpuSdlSceneStats *stats);
void gpu_sdl_scene_draw_overcast(GpuSdlScene *scene, SDL_GPURenderPass *pass,
    SDL_GPUCommandBuffer *cmd, bool target_is_hdr, GpuSdlSceneStats *stats);

// Planar reflections, wake-stamp & water-history simulation, depth copy, and water pass.
bool gpu_sdl_scene_create_reflection_targets(GpuSdlScene *scene, int width, int height);
GpuSdlTexture *gpu_sdl_scene_create_default_nordic_tile(GpuSdlDevice *dev);
bool gpu_sdl_scene_advance_water_sim(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, bool has_object_wakes, bool *out_history_active,
    GpuSdlSceneStats *stats);
bool gpu_sdl_scene_run_reflection_pass(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, const View3D *refl_cam, BoatMat4 refl_vp, float aspect,
    BoatMat4 near_light_vp, BoatMat4 far_light_vp, bool shadows_active, bool far_shadows_active,
    uint32_t refl_base_instance, GpuSdlSceneStats *stats);
bool gpu_sdl_scene_copy_scene_depth(GpuSdlScene *scene, const GpuSdlScenePasses *passes);
void gpu_sdl_scene_draw_water(GpuSdlScene *scene, SDL_GPURenderPass *pass,
    const GpuSdlScenePasses *passes, GpuSdlSceneStats *stats);

// HDR, bloom, RGBA8 grade fallback, and 4x4 AA targets and post passes.
void gpu_sdl_scene_destroy_hdr_targets(GpuSdlScene *scene);
bool gpu_sdl_scene_ensure_hdr_targets(GpuSdlScene *scene, int width, int height);
void gpu_sdl_scene_destroy_ldr_post_target(GpuSdlScene *scene);
bool gpu_sdl_scene_ensure_ldr_post_target(GpuSdlScene *scene, int width, int height);
void gpu_sdl_scene_destroy_aa_targets(GpuSdlScene *scene);
bool gpu_sdl_scene_ensure_aa_targets(GpuSdlScene *scene, int logical_width, int logical_height);
GpuSdlRenderModeResolved gpu_sdl_scene_resolve_mode(const GpuSdlScene *scene);
bool gpu_sdl_scene_run_post_composite(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd, bool use_aa,
    bool use_hdr, bool use_ldr_grade, GpuSdlSceneStats *stats);

#endif
