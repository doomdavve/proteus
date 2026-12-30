#include "render/gpu_sdl_scene_internal.h"

#include "core/boat_generated_world.h"
#include "core/boat_math.h"
#include "render/boat_flag.h"
#include "render/boat_skin.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
#include "render/waterfront_slopes.h"
#include "scenery/boat_ambient.h"
#include "scenery/boat_scenery.h"
#include "scenery/boat_water_atlas.h"
#include "scenery/building_windows.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct VertexList {
    GpuSdlVertex *vertices;
    uint32_t count;
    uint32_t capacity;
    BoatBoundingBox bounds;
    bool fixed; // The vertices are borrowed: mapped upload memory that cannot grow.
} VertexList;

typedef enum CitySurfaceClass {
    SURF_FLAT = 0,
    SURF_FACADE = 1,
    SURF_ROOF = 2,
    SURF_QUAY = 3,
} CitySurfaceClass;

typedef struct WindowSink {
    VertexList *list;
    bool ok;
} WindowSink;

// One batch being filled: every mesh outside VP is left out.
typedef struct SceneBatchBuilder {
    const GpuSdlScene *scene;
    GpuSdlInstanceBatch *batch;
    BoatMat4 vp;
    SceneBatchPhase phase;
    GpuSdlSceneStats *stats;
} SceneBatchBuilder;

static const BoatColor LAMP_LENS_COLOR = { 255, 218, 132, 255 };
static const BoatColor HEADLIGHT_LENS_COLOR = { 255, 246, 202, 255 };
static const BoatColor TAILLIGHT_LENS_COLOR = { 240, 56, 34, 255 };
static const BoatColor WATER_MAP_COLOR = { 45, 79, 104, 255 };
static const BoatColor WATER_SURFACE_COLOR = { 67, 151, 180, 255 };
static const BoatColor WHITE_COLOR = { 255, 255, 255, 255 };

static bool color_eq(BoatColor a, BoatColor b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// Static map meshes: the tile classes first, then the detail-cell classes, class by class.
static size_t tile_slot(const GpuSdlScene *scene, MapTileClass class, size_t tile)
{
    return (size_t)class * scene->tile_count + tile;
}

static size_t cell_slot(const GpuSdlScene *scene, MapCellClass class, size_t cell)
{
    return MAP_TILE_CLASSES * scene->tile_count + (size_t)class * scene->detail_cells + cell;
}

static size_t gpu_sdl_scene_map_mesh_count(const GpuSdlScene *scene)
{
    return cell_slot(scene, MAP_CELL_CLASSES, 0);
}

void gpu_sdl_scene_clear_bound_scenery(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;
    for (size_t i = 0; scene->map_meshes && i < gpu_sdl_scene_map_mesh_count(scene); ++i) {
        gpu_sdl_mesh_destroy(dev, scene->map_meshes[i]);
    }
    free(scene->map_meshes);
    scene->map_meshes = NULL;
    free(scene->map_faces);
    scene->map_faces = NULL;
    scene->scenery = NULL;
    scene->clearing_count = 0;
    scene->tile_count = 0;
    scene->detail_cells = 0;
    for (int view = 0; view < GPU_SDL_DETAIL_VIEWS; ++view) {
        free(scene->detail_far[view]);
        scene->detail_far[view] = NULL;
    }
    waterfront_window_field_destroy(&scene->window_field);
    gpu_sdl_mesh_stream_cancel(dev, &scene->window_stream);
    free(scene->window_reveal_scratch);
    scene->window_reveal_scratch = NULL;
    scene->window_reveal_capacity = 0;
    scene->window_reveal_stale = false;
    scene->window_anchored = false;
    gpu_sdl_mesh_destroy(dev, scene->window_reveal);
    scene->window_reveal = NULL;
    gpu_sdl_texture_destroy(dev, scene->facade_data_tex);
    scene->facade_data_tex = NULL;
    scene->facade_record_count = 0;
    gpu_sdl_texture_destroy(dev, scene->water_atlas_tex);
    scene->water_atlas_tex = NULL;
    gpu_sdl_texture_destroy(dev, scene->terrain_heights);
    scene->terrain_heights = NULL;
    memset(scene->water_atlas_rect, 0, sizeof(scene->water_atlas_rect));
    memset(scene->shore_foam, 0, sizeof(scene->shore_foam));
    gpu_sdl_mesh_destroy(dev, scene->map_water);
    scene->map_water = NULL;
    gpu_sdl_mesh_destroy(dev, scene->horizon_water);
    scene->horizon_water = NULL;
    gpu_sdl_mesh_destroy(dev, scene->crane);
    scene->crane = NULL;
    gpu_sdl_mesh_destroy(dev, scene->birch);
    gpu_sdl_mesh_destroy(dev, scene->birch_far);
    scene->birch = scene->birch_far = NULL;
    if (scene->woods_buffer) {
        SDL_ReleaseGPUBuffer(dev->gpu, scene->woods_buffer);
        scene->woods_buffer = NULL;
    }
    free(scene->woods);
    scene->woods = NULL;
    scene->scenery_content_key = 0;
    scene->cafe_lift = 0.0f;
    scene->has_scenery = false;
    scene->river_scenery = false;
    if (scene->water_history) {
        gpu_sdl_water_history_invalidate(scene->water_history);
    }
}

// ---------------------------------------------------------------------------
// VertexList helper for building typed map meshes (city/facades/roofs/quay/windows)
// ---------------------------------------------------------------------------

static void vlist_destroy(VertexList *list)
{
    free(list->vertices);
    *list = (VertexList) { 0 };
}

static bool vlist_reserve(VertexList *list, uint32_t extra)
{
    if (extra <= list->capacity - list->count) {
        return true;
    }
    if (list->fixed) {
        return false;
    }
    uint32_t next_cap = list->capacity ? list->capacity : 256u;
    while (next_cap - list->count < extra) {
        if (next_cap > UINT32_MAX / 2u) {
            return false;
        }
        next_cap *= 2u;
    }
    GpuSdlVertex *grown = realloc(list->vertices, (size_t)next_cap * sizeof(*grown));
    if (!grown) {
        return false;
    }
    list->vertices = grown;
    list->capacity = next_cap;
    return true;
}

static void vlist_add_point_bounds(VertexList *list, BoatVec3 p)
{
    if (list->count == 0) {
        list->bounds.min = p;
        list->bounds.max = p;
    } else {
        list->bounds.min = boat_vec3_min(list->bounds.min, p);
        list->bounds.max = boat_vec3_max(list->bounds.max, p);
    }
}

static BoatVec2 planar_uv(BoatVec3 p, BoatVec3 n)
{
    const float density = 0.04f;
    if (fabsf(n.y) > fabsf(n.x) && fabsf(n.y) > fabsf(n.z)) {
        return (BoatVec2) { p.x * density, p.z * density };
    }
    if (fabsf(n.x) > fabsf(n.z)) {
        return (BoatVec2) { p.z * density, -p.y * density };
    }
    return (BoatVec2) { p.x * density, -p.y * density };
}

static BoatVec3 tri_normal(BoatVec3 a, BoatVec3 b, BoatVec3 c)
{
    BoatVec3 cross = boat_vec3_cross(boat_vec3_sub(b, a), boat_vec3_sub(c, a));
    float len = boat_vec3_len(cross);
    return len > 1e-6f ? boat_vec3_scale(cross, 1.0f / len) : (BoatVec3) { 0.0f, 1.0f, 0.0f };
}

static bool vlist_add_triangle(VertexList *list, BoatVec3 a, BoatVec3 b, BoatVec3 c,
    BoatColor color, const unsigned char *corners)
{
    if (!vlist_reserve(list, 3)) {
        return false;
    }
    BoatVec3 n = tri_normal(a, b, c);
    BoatVec3 pts[3] = { a, b, c };
    for (int i = 0; i < 3; ++i) {
        vlist_add_point_bounds(list, pts[i]);
        BoatVec2 uv = planar_uv(pts[i], n);
        float ao = corners ? (1.0f + (float)corners[i]) : 1.0f;
        list->vertices[list->count++] = (GpuSdlVertex) {
            .position = { pts[i].x, pts[i].y, pts[i].z },
            .normal = { n.x, n.y, n.z, ao },
            .texcoord = { uv.x, uv.y },
            .color = { color.r, color.g, color.b, color.a },
        };
    }
    return true;
}

static bool vlist_add_ground_triangle(VertexList *list, BoatVec3 a, BoatVec3 b, BoatVec3 c,
    BoatColor color, int finish, const unsigned char *corners)
{
    if (!vlist_add_triangle(list, a, b, c, color, corners)) {
        return false;
    }
    for (int i = 1; i <= 3; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - (uint32_t)i];
        v->texcoord[0] = (float)finish;
        v->texcoord[1] = 0.0f;
    }
    return true;
}

// Shaded by assets/shaders/sdl/city.frag.hlsl from its shape, not its packed colour: the texture
// coordinate holds X and Z of the smoothed normal and the colour's alpha how wooded it is.
static bool vlist_add_terrain_triangle(VertexList *list, const BoatVec3 p[3],
    const WaterfrontSlopes *slopes, const Triangle3D *tri, const unsigned char *corners)
{
    if (!vlist_add_triangle(list, p[0], p[1], p[2], tri->color, corners)) {
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - 3u + (uint32_t)i];
        BoatVec3 n = slopes->normals[tri->vertices[i]];
        v->texcoord[0] = n.x;
        v->texcoord[1] = n.z;
        v->color[3] = (uint8_t)(255.0f * waterfront_slopes_woods(p[i], n) + 0.5f);
    }
    return true;
}

static bool vlist_add_facade_triangle(VertexList *list, BoatVec3 a, BoatVec3 b, BoatVec3 c,
    BoatColor source, unsigned char role, unsigned int facade_id, const unsigned char *corners)
{
    BoatVec3 edge = { c.x - a.x, 0.0f, c.z - a.z };
    float length = boat_vec3_len(edge);
    if (length < 0.001f) {
        return true;
    }
    BoatVec3 along = boat_vec3_scale(edge, 1.0f / length);
    BoatColor color = { 208, 198, 175, GPU_SDL_FACADE_PLASTER };
    if (role == BOAT_SCENERY_ROLE_WALL_BRICK) {
        color = (BoatColor) { source.r, source.g, source.b, GPU_SDL_FACADE_BRICK };
    } else if (role == BOAT_SCENERY_ROLE_WALL_PANEL) {
        color = (BoatColor) { source.r, source.g, source.b, GPU_SDL_FACADE_PANEL };
    } else if (role == BOAT_SCENERY_ROLE_WALL_PLASTER) {
        color = (BoatColor) { source.r, source.g, source.b, GPU_SDL_FACADE_PLASTER };
    } else if (source.r == 185) {
        color = (BoatColor) { 170, 104, 77, GPU_SDL_FACADE_BRICK };
    } else if (source.r == 190) {
        color = (BoatColor) { 183, 154, 108, GPU_SDL_FACADE_BRICK };
    } else if (source.r == 154) {
        color = (BoatColor) { 147, 165, 174, GPU_SDL_FACADE_PANEL };
    }
    if (!vlist_add_triangle(list, a, b, c, color, corners)) {
        return false;
    }
    BoatVec3 pts[3] = { a, b, c };
    for (int i = 0; i < 3; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - 3u + (uint32_t)i];
        v->texcoord[0] = boat_vec3_dot(boat_vec3_sub(pts[i], a), along);
        v->texcoord[1] = pts[i].y - a.y;
        v->normal[1] = (float)facade_id;
    }
    return true;
}

static bool vlist_add_window_quad(
    VertexList *list, const BuildingWindowFace *face, uint32_t seed, unsigned int profile)
{
    BoatColor color = face->color;
    color.a = (uint8_t)((((unsigned)color.a * 63u + 127u) / 255u) << 2u | (profile & 3u));
    if (!vlist_add_triangle(list, face->corners[0], face->corners[1], face->corners[2], color, NULL)
        || !vlist_add_triangle(
            list, face->corners[0], face->corners[2], face->corners[3], color, NULL)) {
        return false;
    }
    for (uint32_t i = 1; i <= 6; ++i) {
        GpuSdlVertex *v = &list->vertices[list->count - i];
        v->texcoord[0] = (float)(seed & 0xFFFFu);
        v->texcoord[1] = (float)(seed >> 16u);
    }
    return true;
}

static void sink_window(const BuildingWindowFace *face, uint32_t seed, unsigned profile, void *user)
{
    WindowSink *sink = user;
    sink->ok = sink->ok && vlist_add_window_quad(sink->list, face, seed, profile);
}

// Relief keeps its own colour with lit share 0, so it needs no seed.
static void sink_reveal(const BuildingWindowFace *face, uint32_t seed, unsigned profile, void *user)
{
    (void)seed;
    (void)profile;
    WindowSink *sink = user;
    BuildingWindowFace unlit = *face;
    unlit.color.a = 0;
    sink->ok = sink->ok && vlist_add_window_quad(sink->list, &unlit, 0, 0);
}

static GpuSdlMesh *vlist_upload(GpuSdlDevice *device, VertexList *list)
{
    if (list->count == 0) {
        return NULL;
    }
    uint32_t *indices = malloc((size_t)list->count * sizeof(*indices));
    if (!indices) {
        return NULL;
    }
    for (uint32_t i = 0; i < list->count; ++i) {
        indices[i] = i;
    }
    GpuSdlPackedMesh packed = {
        .vertices = list->vertices,
        .indices = indices,
        .vertex_count = list->count,
        .index_count = list->count,
        .bounds = list->bounds,
    };
    GpuSdlMesh *mesh = gpu_sdl_mesh_upload_packed(device, &packed);
    free(indices);
    return mesh;
}

// ---------------------------------------------------------------------------
// Scenery / crane / corner / facadeData binding
// ---------------------------------------------------------------------------

BoatVec3 gpu_sdl_scene_crane_point(float x, float y, float z)
{
    const float angle = 0.056f;
    return (BoatVec3) { x * cosf(angle) - z * sinf(angle), y, x * sinf(angle) + z * cosf(angle) };
}

static void append_box_triangles(BoatVec3 *verts, size_t *vcount, Triangle3D *tris, size_t *tcount,
    const BoatVec3 corners[8], BoatColor color)
{
    static const unsigned int faces[12][3] = {
        { 0, 2, 1 },
        { 0, 3, 2 },
        { 5, 7, 4 },
        { 5, 6, 7 },
        { 4, 3, 0 },
        { 4, 7, 3 },
        { 1, 6, 5 },
        { 1, 2, 6 },
        { 3, 6, 2 },
        { 3, 7, 6 },
        { 4, 1, 5 },
        { 4, 0, 1 },
    };
    unsigned int base = (unsigned int)(*vcount);
    for (int i = 0; i < 8; ++i) {
        verts[(*vcount)++] = corners[i];
    }
    for (int f = 0; f < 12; ++f) {
        tris[(*tcount)++] = (Triangle3D) {
            { base + faces[f][0], base + faces[f][1], base + faces[f][2] },
            color,
        };
    }
}

static void append_beam_box(BoatVec3 *verts, size_t *vcount, Triangle3D *tris, size_t *tcount,
    BoatVec3 a, BoatVec3 b, float width, float depth)
{
    BoatVec3 dir = boat_vec3_norm(boat_vec3_sub(b, a));
    BoatVec3 ref
        = fabsf(dir.y) > 0.9f ? (BoatVec3) { 1.0f, 0.0f, 0.0f } : (BoatVec3) { 0.0f, 1.0f, 0.0f };
    BoatVec3 right = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(ref, dir)), width * 0.5f);
    BoatVec3 up = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(dir, right)), depth * 0.5f);
    BoatVec3 corners[8];
    for (int i = 0; i < 8; ++i) {
        BoatVec3 center = i < 4 ? a : b;
        int c = i % 4;
        corners[i] = boat_vec3_add(center,
            boat_vec3_add(boat_vec3_scale(right, (c == 0 || c == 3) ? -1.0f : 1.0f),
                boat_vec3_scale(up, c < 2 ? -1.0f : 1.0f)));
    }
    append_box_triangles(verts, vcount, tris, tcount, corners, (BoatColor) { 107, 67, 62, 255 });
}

static GpuSdlMesh *build_crane_mesh(GpuSdlDevice *device, const WaterfrontScenery *scenery)
{
    BoatVec3 verts[12 * 8];
    Triangle3D tris[12 * 12];
    size_t vcount = 0;
    size_t tcount = 0;

    for (int side = -1; side <= 1; side += 2) {
        float x = (float)side;
        float sill = 1.5f;
        for (int face = -1; face <= 1; face += 2) {
            float z = (float)face;
            BoatVec3 foot = gpu_sdl_scene_crane_point(x * 49.0f, 0.0f, z * 5.0f);
            foot.y = waterfront_scenery_ground(scenery, foot.x, foot.z);
            sill += foot.y * 0.5f;
            append_beam_box(verts, &vcount, tris, &tcount, foot,
                gpu_sdl_scene_crane_point(x * 45.0f, 73.0f, z * 3.0f), 3, 3);
        }
        append_beam_box(verts, &vcount, tris, &tcount,
            gpu_sdl_scene_crane_point(x * 49.0f, sill, -5.0f),
            gpu_sdl_scene_crane_point(x * 49.0f, sill, 5.0f), 4, 4);
        append_beam_box(verts, &vcount, tris, &tcount,
            gpu_sdl_scene_crane_point(x * 47.0f, 35.0f, -4.0f),
            gpu_sdl_scene_crane_point(x * 47.0f, 35.0f, 4.0f), 2, 2);
    }
    append_beam_box(verts, &vcount, tris, &tcount, gpu_sdl_scene_crane_point(-55.0f, 76.0f, 0.0f),
        gpu_sdl_scene_crane_point(55.0f, 76.0f, 0.0f), 8, 6);
    append_beam_box(verts, &vcount, tris, &tcount, gpu_sdl_scene_crane_point(-15.0f, 81.0f, 0.0f),
        gpu_sdl_scene_crane_point(3.0f, 81.0f, 0.0f), 8, 4);
    append_beam_box(verts, &vcount, tris, &tcount, gpu_sdl_scene_crane_point(5.0f, 75.0f, 0.0f),
        gpu_sdl_scene_crane_point(5.0f, 48.0f, 0.0f), 0.4f, 0.4f);
    append_beam_box(verts, &vcount, tris, &tcount, gpu_sdl_scene_crane_point(2.0f, 48.0f, 0.0f),
        gpu_sdl_scene_crane_point(8.0f, 48.0f, 0.0f), 1.5f, 1.5f);

    Mesh3D mesh = { verts, tris, tcount };
    return gpu_sdl_mesh_upload_mesh3d(device, &mesh, NULL, 0, GPU_SDL_NORMAL_FLAT);
}

static size_t map_tile_of(const WaterfrontScenery *scenery, BoatVec3 p)
{
    return boat_map_tiles_count(&scenery->tiles) > 0
        ? boat_map_tiles_owner(&scenery->tiles, (BoatVec2) { p.x, p.z })
        : 0;
}

// Each box belongs to the tile and the detail cell holding its centre.
static bool add_corner_boxes(const GpuSdlScene *scene, const WaterfrontScenery *scenery,
    const WaterfrontDetailGrid *grid, VertexList *lists)
{
    static const unsigned int faces[12][3] = {
        { 0, 2, 1 },
        { 0, 3, 2 },
        { 5, 7, 4 },
        { 5, 6, 7 },
        { 4, 3, 0 },
        { 4, 7, 3 },
        { 1, 6, 5 },
        { 1, 2, 6 },
        { 3, 6, 2 },
        { 3, 7, 6 },
        { 4, 1, 5 },
        { 4, 0, 1 },
    };
    for (size_t i = 0; i < scenery->count; ++i) {
        const WaterfrontCornerBox *box = &scenery->boxes[i];
        BoatColor color = box->color;
        BoatVec3 center = { 0 };
        BoatVec3 low = box->vertices[0];
        BoatVec3 high = low;
        for (int v = 0; v < 8; ++v) {
            center = boat_vec3_add(center, boat_vec3_scale(box->vertices[v], 0.125f));
            low = boat_vec3_min(low, box->vertices[v]);
            high = boat_vec3_max(high, box->vertices[v]);
        }
        size_t tile = map_tile_of(scenery, center);
        size_t cell = waterfront_detail_cell_of(grid, center);
        BoatVec3 size = boat_vec3_sub(high, low);
        bool far = fmaxf(size.x, fmaxf(size.y, size.z)) >= WATERFRONT_DETAIL_SMALLEST_BOX;
        for (int f = 0; f < 12; ++f) {
            BoatVec3 a = box->vertices[faces[f][0]];
            BoatVec3 b = box->vertices[faces[f][1]];
            BoatVec3 c = box->vertices[faces[f][2]];
            BoatVec3 n = tri_normal(a, b, c);
            int finish = 0;
            if (!box->emissive && n.y > 0.95f && a.y < 3.9f) {
                if (color_eq(color, (BoatColor) { 171, 171, 158, 255 })) {
                    finish = GPU_SDL_GROUND_PAVING;
                } else if (color_eq(color, (BoatColor) { 76, 109, 73, 255 })) {
                    finish = GPU_SDL_GROUND_PLANTING;
                } else if (color_eq(color, (BoatColor) { 98, 106, 112, 255 })) {
                    finish = GPU_SDL_GROUND_ASPHALT;
                }
            }
            bool ok;
            if (finish != 0) {
                ok = vlist_add_ground_triangle(
                    &lists[tile_slot(scene, MAP_QUAY, tile)], a, b, c, color, finish, NULL);
            } else if (box->emissive) {
                ok = vlist_add_triangle(
                    &lists[tile_slot(scene, MAP_EMISSIVE, tile)], a, b, c, color, NULL);
            } else {
                ok = vlist_add_triangle(
                         &lists[cell_slot(scene, MAP_CORNER, cell)], a, b, c, color, NULL)
                    && (!far
                        || vlist_add_triangle(
                            &lists[cell_slot(scene, MAP_CORNER_FAR, cell)], a, b, c, color, NULL));
            }
            if (!ok) {
                return false;
            }
        }
    }
    return true;
}

static CitySurfaceClass classify_city_surface(
    BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color, unsigned char role)
{
    BoatVec3 n = tri_normal(a, b, c);
    float top = fmaxf(a.y, fmaxf(b.y, c.y));
    if (role != BOAT_SCENERY_ROLE_NONE) {
        if (role == BOAT_SCENERY_ROLE_ROOF && n.y > 0.95f) {
            return SURF_ROOF;
        }
        return waterfront_facade_role(role, a, b, c, color) ? SURF_FACADE : SURF_FLAT;
    }
    if (n.y > 0.95f) {
        return (top > 4.0f && waterfront_building_roof(color)) ? SURF_ROOF : SURF_FLAT;
    }
    if (waterfront_facade_triangle(a, b, c, color)) {
        return SURF_FACADE;
    }
    return SURF_FLAT;
}

// A birch one metre high: a pale tapered trunk under two offset, rounded crowns. The far one is a
// single crown, for cells where a tree is a few pixels.
static bool add_crown(VertexList *list, BoatVec3 centre, float radius, float half, int sides,
    BoatColor low, BoatColor high)
{
    BoatVec3 top = { centre.x, centre.y + half, centre.z };
    BoatVec3 bottom = { centre.x, centre.y - half, centre.z };
    for (int i = 0; i < sides; ++i) {
        BoatVec3 lower[2], upper[2];
        for (int k = 0; k < 2; ++k) {
            float turn = 6.2831853f * (float)(i + k) / (float)sides;
            float c = radius * cosf(turn), s = radius * sinf(turn);
            lower[k] = (BoatVec3) { centre.x + c, centre.y - 0.42f * half, centre.z + s };
            upper[k]
                = (BoatVec3) { centre.x + 0.8f * c, centre.y + 0.45f * half, centre.z + 0.8f * s };
        }
        if (!vlist_add_triangle(list, upper[1], upper[0], top, high, NULL)
            || !vlist_add_triangle(list, lower[1], lower[0], upper[0], high, NULL)
            || !vlist_add_triangle(list, lower[1], upper[0], upper[1], high, NULL)
            || !vlist_add_triangle(list, lower[0], lower[1], bottom, low, NULL)) {
            return false;
        }
    }
    return true;
}

static GpuSdlMesh *birch_mesh(GpuSdlDevice *device, bool far)
{
    static const BoatColor low = { 86, 116, 58, 255 }, high = { 128, 162, 76, 255 };
    // Closer tones: a crown of one or two pixels must not sparkle as the boat moves.
    static const BoatColor far_low = { 98, 128, 63, 255 }, far_high = { 112, 144, 69, 255 };
    static const BoatColor bark = { 232, 228, 214, 255 };
    VertexList list = { 0 };
    bool ok = far ? add_crown(&list, (BoatVec3) { 0, 0.60f, 0 }, 0.29f, 0.40f, 4, far_low, far_high)
                  : add_crown(&list, (BoatVec3) { 0.07f, 0.52f, 0.02f }, 0.26f, 0.24f, 6, low, high)
            && add_crown(&list, (BoatVec3) { -0.06f, 0.77f, -0.04f }, 0.20f, 0.23f, 5, low, high);
    for (int i = 0; ok && !far && i < 3; ++i) {
        float a = 2.0943951f * (float)i, b = 2.0943951f * (float)(i + 1);
        BoatVec3 p = { 0.035f * cosf(a), 0, 0.035f * sinf(a) };
        BoatVec3 q = { 0.035f * cosf(b), 0, 0.035f * sinf(b) };
        BoatVec3 top = { 0, 0.6f, 0 };
        ok = vlist_add_triangle(&list, q, p, top, bark, NULL);
    }
    GpuSdlMesh *mesh = ok ? vlist_upload(device, &list) : NULL;
    vlist_destroy(&list);
    return mesh;
}

static SDL_GPUBuffer *upload_instances(
    GpuSdlDevice *dev, const GpuSdlInstance *instances, size_t count)
{
    Uint32 bytes = (Uint32)(count * sizeof(*instances));
    SDL_GPUBuffer *buffer = SDL_CreateGPUBuffer(dev->gpu,
        &(SDL_GPUBufferCreateInfo) { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = bytes });
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(dev->gpu,
        &(SDL_GPUTransferBufferCreateInfo) {
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = bytes });
    void *mapped = transfer ? SDL_MapGPUTransferBuffer(dev->gpu, transfer, false) : NULL;
    bool ok = false;
    if (buffer && mapped) {
        memcpy(mapped, instances, bytes);
        SDL_UnmapGPUTransferBuffer(dev->gpu, transfer);
        SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev->gpu);
        SDL_GPUCopyPass *copy = cmd ? SDL_BeginGPUCopyPass(cmd) : NULL;
        if (copy) {
            SDL_UploadToGPUBuffer(copy,
                &(SDL_GPUTransferBufferLocation) { .transfer_buffer = transfer },
                &(SDL_GPUBufferRegion) { .buffer = buffer, .size = bytes }, false);
            SDL_EndGPUCopyPass(copy);
        }
        ok = cmd && SDL_SubmitGPUCommandBuffer(cmd) && copy;
    }
    if (transfer) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, transfer);
    }
    if (!ok) {
        gpu_sdl_device_set_error(dev, "upload stored instances");
        if (buffer) {
            SDL_ReleaseGPUBuffer(dev->gpu, buffer);
        }
        return NULL;
    }
    return buffer;
}

// Sorts the trees by detail cell, so each cell is one instanced draw.
static bool bind_woods(
    GpuSdlScene *scene, const WaterfrontDetailGrid *grid, const WaterfrontSlopes *slopes)
{
    if (slopes->tree_count == 0) {
        return true;
    }
    GpuSdlInstance *instances = malloc(slopes->tree_count * sizeof(*instances));
    scene->woods = calloc(scene->detail_cells, sizeof(*scene->woods));
    bool ok = instances && scene->woods;
    for (size_t i = 0; ok && i < slopes->tree_count; ++i) {
        ++scene->woods[waterfront_detail_cell_of(grid, slopes->trees[i].foot)].count;
    }
    uint32_t next = 0;
    for (size_t c = 0; ok && c < scene->detail_cells; ++c) {
        scene->woods[c].first = next;
        next += scene->woods[c].count;
        scene->woods[c].count = 0;
    }
    for (size_t i = 0; ok && i < slopes->tree_count; ++i) {
        const WaterfrontTree *tree = &slopes->trees[i];
        GpuSdlWoodsCell *cell = &scene->woods[waterfront_detail_cell_of(grid, tree->foot)];
        float width = tree->height * tree->spread;
        Transform3D pose = { .position = tree->foot,
            .rotation = { 0, tree->turn, 0 },
            .scale = { width, tree->height, width } };
        BoatVec3 reach = { width, tree->height, width };
        BoatVec3 low = boat_vec3_sub(tree->foot, reach), high = boat_vec3_add(tree->foot, reach);
        cell->bounds.min = cell->count ? boat_vec3_min(cell->bounds.min, low) : low;
        cell->bounds.max = cell->count ? boat_vec3_max(cell->bounds.max, high) : high;
        GpuSdlInstance *at = &instances[cell->first + cell->count++];
        *at = gpu_sdl_make_instance(gpu_sdl_mat4_transform(pose), WHITE_COLOR, false);
        at->color[0] = 0.78f + 0.44f * tree->tint;
        at->color[1] = 0.80f + 0.28f * tree->tint;
        at->color[2] = 0.86f + 0.10f * tree->tint;
    }
    if (ok) {
        scene->woods_buffer = upload_instances(scene->device, instances, slopes->tree_count);
        scene->birch = birch_mesh(scene->device, false);
        scene->birch_far = birch_mesh(scene->device, true);
        ok = scene->woods_buffer && scene->birch && scene->birch_far;
    }
    free(instances);
    return ok;
}

// Linear filtering of both bytes preserves the interpolated centimetres. Use the same
// simulation coordinates and sample centres as boat_generated_ground.
static bool bind_terrain_heights(GpuSdlScene *scene, const BoatMapDescription *map)
{
    const BoatGeneratedWorld *world = boat_generated_world(map);
    if (!world || !world->ground.cm)
        return true;
    const BoatGeneratedGround *g = &world->ground;
    size_t count = (size_t)g->columns * g->rows;
    uint8_t *pixels = calloc(count, 4);
    if (!pixels)
        return false;
    for (size_t i = 0; i < count; ++i) {
        pixels[4 * i] = (uint8_t)(g->cm[i] >> 8);
        pixels[4 * i + 1] = (uint8_t)g->cm[i];
        pixels[4 * i + 3] = 255;
    }
    BoatImage image = { .width = g->columns, .height = g->rows, .pixels = pixels };
    scene->terrain_heights = gpu_sdl_texture_upload_image(scene->device, &image, false);
    free(pixels);
    scene->terrain_rect[0] = g->x0 - 0.5f * g->step;
    scene->terrain_rect[1] = g->z0 - 0.5f * g->step;
    scene->terrain_rect[2] = 1.0f / (g->columns * g->step);
    scene->terrain_rect[3] = 1.0f / (g->rows * g->step);
    return scene->terrain_heights != NULL;
}

// The list that triangle FACE of the map is to be added to next, which is noted down.
static VertexList *face_list(
    GpuSdlScene *scene, VertexList *lists, size_t face, MapTileClass class, size_t tile)
{
    const size_t slot = tile_slot(scene, class, tile);
    scene->map_faces[face] = (struct GpuSdlMapFace) { (uint32_t)slot, lists[slot].count };
    return &lists[slot];
}

bool gpu_sdl_scene_bind_scenery(GpuSdlScene *scene, const WaterfrontScenery *scenery)
{
    if (!scene) {
        return false;
    }
    gpu_sdl_scene_clear_bound_scenery(scene);
    if (!scenery || !scenery->ready || !scenery->full || !scenery->full->mesh) {
        return true;
    }

    const BoatMapDescription *map = scenery->full;
    const Mesh3D *city = map->mesh;
    const BoatMapTiles *tiles = &scenery->tiles;
    size_t tile_count = boat_map_tiles_count(tiles);
    if (tile_count == 0) {
        tile_count = 1;
    }

    const WaterfrontDetailGrid grid = waterfront_detail_grid(tiles);
    scene->tile_count = tile_count;
    scene->detail_cells = waterfront_detail_cells(&grid);
    size_t mesh_count = gpu_sdl_scene_map_mesh_count(scene);
    scene->map_meshes = calloc(mesh_count, sizeof(*scene->map_meshes));
    scene->map_faces = malloc(city->triangle_count * sizeof(*scene->map_faces));
    for (int view = 0; view < GPU_SDL_DETAIL_VIEWS; ++view) {
        scene->detail_far[view] = calloc(scene->detail_cells, 1);
    }
    VertexList *lists = calloc(mesh_count, sizeof(*lists));
    VertexList map_water_list = { 0 };
    WaterfrontSlopes slopes = { 0 };
    if (!scene->map_meshes || !scene->map_faces || !scene->detail_far[0] || !scene->detail_far[1]
        || !lists || !waterfront_window_field_init(&scene->window_field, map, &grid)
        || !waterfront_slopes_init(&slopes, map, scenery->map->ocean != NULL)) {
        goto failed;
    }

    const unsigned char *occlusion
        = boat_scenery_of(scenery->map) == map ? boat_ambient_of(scenery->map) : NULL;
    const unsigned char *roles = boat_scenery_roles(map);
    size_t record_count = 0;
    size_t style_count = 0;
    const BoatSceneryFacade *records = boat_scenery_facades(map, &record_count);
    const BoatSceneryWindowStyle *styles = boat_scenery_window_styles(map, &style_count);

    // Build RGBA32F facadeData texture for migrated buildings when float textures are supported.
    if (records && styles && record_count > 0 && record_count <= GPU_SDL_FACADE_ID_LIMIT
        && scene->device->info.rgba32f_supported) {
        float *texels = NULL;
        int ftex_w = 0;
        int ftex_h = 0;
        if (!gpu_sdl_pack_facade_data(
                records, record_count, styles, style_count, &texels, &ftex_w, &ftex_h)) {
            goto failed;
        }
        if (texels && ftex_w > 0 && ftex_h > 0) {
            scene->facade_data_tex
                = gpu_sdl_texture_create_rgba32f(scene->device, ftex_w, ftex_h, texels);
            free(texels);
            if (!scene->facade_data_tex) {
                goto failed;
            }
            scene->facade_record_count = (uint32_t)record_count;
        }
    }

    const BoatSceneryFacade *active_records = scene->facade_data_tex ? records : NULL;
    size_t next_record = 0;
    size_t facade_pair_count = 0;
    size_t prev_facade_tile = 0;

    const BoatMapDescription *surface_water = boat_water_render_map(scenery->map);
    bool separate_water = surface_water != NULL && surface_water != scenery->map;
    if (separate_water && surface_water->mesh) {
        const Mesh3D *surface = surface_water->mesh;
        for (size_t i = 0; i < surface->triangle_count; ++i) {
            const Triangle3D *tri = &surface->triangles[i];
            BoatVec3 a = surface->vertices[tri->vertices[0]];
            BoatVec3 b = surface->vertices[tri->vertices[1]];
            BoatVec3 c = surface->vertices[tri->vertices[2]];
            if (!vlist_add_triangle(&map_water_list, a, b, c, WATER_SURFACE_COLOR, NULL)) {
                goto failed;
            }
        }
    }

    for (size_t i = 0; i < city->triangle_count; ++i) {
        const Triangle3D *tri = &city->triangles[i];
        BoatVec3 a = city->vertices[tri->vertices[0]];
        BoatVec3 b = city->vertices[tri->vertices[1]];
        BoatVec3 c = city->vertices[tri->vertices[2]];
        BoatColor color = tri->color;
        scene->map_faces[i] = (struct GpuSdlMapFace) { UINT32_MAX, 0 };
        if (color.r == WATER_MAP_COLOR.r && color.g == WATER_MAP_COLOR.g
            && color.b == WATER_MAP_COLOR.b) {
            if (!separate_water
                && !vlist_add_triangle(&map_water_list, a, b, c, WATER_SURFACE_COLOR, NULL)) {
                goto failed;
            }
            continue;
        }
        const unsigned char *corners = occlusion ? &occlusion[i * 3] : NULL;
        if (i >= slopes.first && i < slopes.end) {
            BoatVec3 p[3] = { a, b, c };
            BoatVec3 middle = boat_vec3_scale(boat_vec3_add(a, boat_vec3_add(b, c)), 1.0f / 3.0f);
            if (!vlist_add_terrain_triangle(
                    &lists[tile_slot(scene, MAP_TERRAIN, map_tile_of(scenery, middle))], p, &slopes,
                    tri, corners)) {
                goto failed;
            }
            continue;
        }
        unsigned char role = roles ? roles[i] : 0;

        bool planting = (color.r == 72 && color.g == 105) || (color.r == 61 && color.g == 91);
        bool bridge = boat_map_is_bridge_triangle(map, i);
        CitySurfaceClass surf
            = (planting || bridge) ? SURF_FLAT : classify_city_surface(a, b, c, color, role);
        BoatVec3 n = tri_normal(a, b, c);
        bool road = color_eq(color, (BoatColor) { 83, 89, 99, 255 });
        bool land = color_eq(color, (BoatColor) { 135, 139, 144, 255 });
        BoatVec3 centroid
            = { (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f, (a.z + b.z + c.z) / 3.0f };
        size_t tile = map_tile_of(scenery, centroid);

        float top = fmaxf(a.y, fmaxf(b.y, c.y));
        if (n.y > 0.95f
            && (((road || land || planting) && top < 4.3f) || ((road || planting) && !bridge))) {
            int finish = planting ? GPU_SDL_GROUND_PLANTING
                                  : (road ? GPU_SDL_GROUND_ASPHALT : GPU_SDL_GROUND_CONCRETE);
            VertexList *list = face_list(scene, lists, i, MAP_QUAY, tile);
            if (!vlist_add_ground_triangle(list, a, b, c, color, finish, corners)) {
                goto failed;
            }
            continue;
        }

        if (surf == SURF_FACADE) {
            if (facade_pair_count++ % 2u != 0u) {
                tile = prev_facade_tile;
            }
            prev_facade_tile = tile;
            unsigned int facade_id = 0;
            if (active_records) {
                while (next_record < record_count && active_records[next_record].wall + 1u < i) {
                    ++next_record;
                }
                if (next_record < record_count && active_records[next_record].wall <= i) {
                    facade_id = (unsigned int)next_record + 1u;
                }
            }
            VertexList *list = face_list(scene, lists, i, MAP_FACADES, tile);
            if (!vlist_add_facade_triangle(list, a, b, c, color, role, facade_id, corners)) {
                goto failed;
            }
        } else {
            VertexList *list
                = face_list(scene, lists, i, surf == SURF_ROOF ? MAP_ROOFS : MAP_CITY, tile);
            if (!vlist_add_triangle(list, a, b, c, color, corners)) {
                goto failed;
            }
        }

        // Generic windows of unmigrated buildings, in both levels of the wall's cell.
        size_t cell = waterfront_detail_cell_of(&grid, centroid);
        WindowSink near_sink = { &lists[cell_slot(scene, MAP_WINDOWS, cell)], true };
        WindowSink far_sink = { &lists[cell_slot(scene, MAP_WINDOWS_FAR, cell)], true };
        waterfront_wall_windows(map, i, false, sink_window, &near_sink);
        waterfront_wall_windows(map, i, true, sink_window, &far_sink);
        if (!near_sink.ok || !far_sink.ok) {
            goto failed;
        }
    }
    if (!add_corner_boxes(scene, scenery, &grid, lists) || !bind_woods(scene, &grid, &slopes)) {
        goto failed;
    }
    for (size_t i = 0; i < mesh_count; ++i) {
        if (lists[i].count > 0) {
            scene->map_meshes[i] = vlist_upload(scene->device, &lists[i]);
            if (!scene->map_meshes[i]) {
                goto failed;
            }
        }
        vlist_destroy(&lists[i]);
    }
    free(lists);
    lists = NULL;
    waterfront_slopes_destroy(&slopes);

    if (map_water_list.count > 0) {
        scene->map_water = vlist_upload(scene->device, &map_water_list);
        vlist_destroy(&map_water_list);
        if (!scene->map_water) {
            gpu_sdl_scene_clear_bound_scenery(scene);
            return false;
        }
    } else {
        vlist_destroy(&map_water_list);
    }
    if (scenery->map->ocean) {
        BoatHorizon storage;
        Mesh3D sea = boat_water_horizon(&storage, scenery->map);
        scene->horizon_water
            = gpu_sdl_mesh_upload_mesh3d(scene->device, &sea, NULL, 0, GPU_SDL_NORMAL_FLAT);
        if (!scene->horizon_water || !bind_terrain_heights(scene, scenery->map)) {
            gpu_sdl_scene_clear_bound_scenery(scene);
            return false;
        }
    }

    if (scenery->river) {
        scene->crane = build_crane_mesh(scene->device, scenery);
        if (!scene->crane) {
            gpu_sdl_scene_clear_bound_scenery(scene);
            return false;
        }
        BoatVec3 cafe = waterfront_corner_position(-2.8f, 0.0f, -6.0f);
        scene->cafe_lift = waterfront_scenery_ground(scenery, cafe.x, cafe.z) - 3.5f;
    }
    const BoatWaterAtlas *atlas = boat_water_atlas_of(scenery->map);
    if (atlas) {
        if (!gpu_sdl_scene_set_water_atlas(scene, atlas)) {
            gpu_sdl_scene_clear_bound_scenery(scene);
            return false;
        }
    }
    scene->scenery_content_key = (uint64_t)(uintptr_t)scenery->map * 31u
        + (uint64_t)scenery->generation * 1000003u
        + (uint64_t)(scene->map_water ? scene->map_water->index_count : 0u) * 7u;
    scene->has_scenery = true;
    scene->scenery = scenery;
    scene->river_scenery = scenery->river;
    if (scene->water_history) {
        gpu_sdl_water_history_invalidate(scene->water_history);
    }
    return true;

failed:
    waterfront_slopes_destroy(&slopes);
    vlist_destroy(&map_water_list);
    for (size_t i = 0; lists && i < mesh_count; ++i) {
        vlist_destroy(&lists[i]);
    }
    free(lists);
    gpu_sdl_scene_clear_bound_scenery(scene);
    return false;
}

// Vertices of windows built per frame ahead of need. The largest cell (404,000) then takes 25
// frames, and a boat needs seconds to cross WATERFRONT_WINDOW_PREFETCH.
enum { WINDOW_STREAM_VERTICES = 16384, VERTICES_PER_FACE = 6 };
static const float WINDOW_JUMP = 64.0f; // Farther than this between frames is a new place, metres.

// Rebuilds the relief of the marked facades as one mesh, so the pass costs one draw however many
// facades are near.
static bool upload_window_reveal(GpuSdlScene *scene, GpuSdlUploads *uploads)
{
    if (!scene->window_reveal_stale) {
        return true;
    }
    if (!scene->window_reveal) {
        scene->window_reveal = calloc(1, sizeof(*scene->window_reveal));
        if (!scene->window_reveal) {
            return false;
        }
    }
    VertexList list
        = { .vertices = scene->window_reveal_scratch, .capacity = scene->window_reveal_capacity };
    WindowSink sink = { &list, true };
    waterfront_window_field_reveals(&scene->window_field, sink_reveal, &sink);
    scene->window_reveal_scratch = list.vertices;
    scene->window_reveal_capacity = list.capacity;
    if (!sink.ok
        || !gpu_sdl_mesh_upload_vertices(
            scene->device, uploads, scene->window_reveal, list.vertices, list.count, list.bounds)) {
        return false;
    }
    scene->window_reveal_stale = false;
    return true;
}

static bool begin_window_cell(GpuSdlScene *scene, size_t cell)
{
    WaterfrontWindowField *field = &scene->window_field;
    const unsigned first = field->cell_start[cell];
    size_t faces = waterfront_window_field_pane_count(field, first, field->cell_start[cell + 1]);
    if (faces > UINT32_MAX / VERTICES_PER_FACE
        || !gpu_sdl_mesh_stream_begin(
            scene->device, &scene->window_stream, (uint32_t)faces * VERTICES_PER_FACE)) {
        return false;
    }
    scene->window_stream_cell = cell;
    scene->window_stream_facade = first;
    field->state[cell] = WATERFRONT_CELL_STREAMING;
    return true;
}

static void cancel_window_cell(GpuSdlScene *scene)
{
    if (scene->window_stream.mesh) {
        scene->window_field.state[scene->window_stream_cell] = WATERFRONT_CELL_EMPTY;
        gpu_sdl_mesh_stream_cancel(scene->device, &scene->window_stream);
    }
}

// Builds whole facades of the streaming cell, about VERTICES of them but at least one.
static bool stream_window_cell(
    GpuSdlScene *scene, GpuSdlUploads *uploads, size_t vertices, GpuSdlSceneStats *stats)
{
    WaterfrontWindowField *field = &scene->window_field;
    GpuSdlMeshStream *stream = &scene->window_stream;
    const size_t cell = scene->window_stream_cell;
    const unsigned first = scene->window_stream_facade, last = field->cell_start[cell + 1];
    unsigned end = first;
    size_t count = 0;
    while (end < last && count < vertices) {
        count += waterfront_window_field_pane_count(field, end, end + 1) * VERTICES_PER_FACE;
        ++end;
    }
    if (count > 0) {
        GpuSdlVertex *slice
            = gpu_sdl_mesh_stream_slice(scene->device, uploads, stream, (uint32_t)count);
        if (!slice) {
            return false;
        }
        VertexList list = { .vertices = slice, .capacity = (uint32_t)count, .fixed = true };
        WindowSink sink = { &list, true };
        waterfront_window_field_panes(field, first, end, sink_window, &sink);
        // Every window has all its faces, so this only guards against drawing unwritten memory.
        memset(slice + list.count, 0, (count - list.count) * sizeof(*slice));
        gpu_sdl_mesh_stream_bound(stream, list.bounds);
        if (!sink.ok) {
            return false;
        }
    }
    scene->window_stream_facade = end;
    if (end == last) {
        GpuSdlMesh *mesh = gpu_sdl_mesh_stream_take(stream);
        if (!mesh) {
            return false;
        }
        scene->map_meshes[cell_slot(scene, MAP_FACADE_WINDOWS, cell)] = mesh;
        field->state[cell] = WATERFRONT_CELL_READY;
        ++stats->window_cells_expanded;
    }
    return true;
}

// The frame shows CELL, so what is missing of it is built and submitted before the frame. Its
// upload buffer can be as large as the cell, so the frame's own does not keep that size.
static bool finish_window_cell(GpuSdlScene *scene, size_t cell, GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    if (!scene->window_stream.mesh || scene->window_stream_cell != cell) {
        cancel_window_cell(scene);
        if (!begin_window_cell(scene, cell)) {
            return false;
        }
    }
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev->gpu);
    SDL_GPUCopyPass *copy = cmd ? SDL_BeginGPUCopyPass(cmd) : NULL;
    bool ok = copy != NULL;
    if (copy) {
        GpuSdlUploads uploads = { 0 };
        gpu_sdl_uploads_begin(&uploads, copy);
        ok = stream_window_cell(scene, &uploads, SIZE_MAX, stats);
        gpu_sdl_uploads_end(dev, &uploads);
        gpu_sdl_uploads_destroy(dev, &uploads);
        SDL_EndGPUCopyPass(copy);
    }
    if (!cmd || !SDL_SubmitGPUCommandBuffer(cmd)) {
        gpu_sdl_device_set_error(dev, "submit window upload");
        return false;
    }
    return ok;
}

// What select_detail left for the frame's copy pass.
static bool upload_windows(GpuSdlScene *scene, GpuSdlUploads *uploads, GpuSdlSceneStats *stats)
{
    if (!scene->window_field.map) {
        return true;
    }
    if (!upload_window_reveal(scene, uploads)) {
        return false;
    }
    if (scene->window_stream.mesh) {
        const uint32_t before = scene->window_stream.filled, size = scene->window_stream.capacity;
        if (!stream_window_cell(scene, uploads, WINDOW_STREAM_VERTICES, stats)) {
            return false;
        }
        stats->window_vertices_streamed
            = (scene->window_stream.mesh ? scene->window_stream.filled : size) - before;
    }
    stats->window_reveal_triangles
        = scene->window_reveal ? scene->window_reveal->index_count / 3 : 0;
    for (size_t cell = 0; cell < scene->detail_cells; ++cell) {
        stats->window_cells += scene->window_field.state[cell] == WATERFRONT_CELL_READY;
    }
    return true;
}

bool gpu_sdl_scene_select_detail(GpuSdlScene *scene, const WaterfrontSceneFrame *frame,
    float main_height, float reflection_fov, GpuSdlSceneStats *stats)
{
    if (frame->boating_basin || !scene->has_scenery) {
        return true;
    }
    // The followed boat while playing, so orbiting the camera around it changes nothing.
    BoatVec3 anchor = frame->player_active ? frame->camera.target : frame->camera.position;
    const WaterfrontDetailGrid *grid = &scene->window_field.grid;
    if (scene->detail_enabled) {
        stats->detail_far_cells
            = (uint32_t)waterfront_detail_select(grid, scene->detail_far[GPU_SDL_DETAIL_MAIN],
                anchor, frame->camera.vertical_fov, main_height);
        waterfront_detail_select(grid, scene->detail_far[GPU_SDL_DETAIL_REFLECTION], anchor,
            reflection_fov, (float)scene->reflection_height);
    }
    if (!scene->window_field.map) {
        return true;
    }
    if (waterfront_window_field_select_reveals(&scene->window_field, anchor)) {
        scene->window_reveal_stale = true;
    }
    bool ok = true;
    bool always = scene->facade_data_tex == NULL;
    // A new place is complete in its first frame; there was no way there to build it on.
    const bool jumped = !scene->window_anchored
        || boat_vec3_len(boat_vec3_sub(anchor, scene->window_anchor)) > WINDOW_JUMP;
    scene->window_anchor = anchor;
    scene->window_anchored = true;
    size_t next = scene->detail_cells;
    float next_distance = INFINITY;
    for (size_t cell = 0; ok && cell < scene->detail_cells; ++cell) {
        unsigned char *state = &scene->window_field.state[cell];
        WaterfrontCellChange change
            = waterfront_window_field_change(&scene->window_field, cell, anchor, always);
        if (change == WATERFRONT_CELL_PREPARE && jumped) {
            change = WATERFRONT_CELL_EXPAND;
        }
        switch (change) {
        case WATERFRONT_CELL_EXPAND:
            ok = finish_window_cell(scene, cell, stats);
            break;
        case WATERFRONT_CELL_PREPARE: {
            float distance = waterfront_detail_distance(grid, cell, anchor);
            if (distance < next_distance) {
                next = cell;
                next_distance = distance;
            }
            break;
        }
        case WATERFRONT_CELL_RELEASE: {
            if (*state == WATERFRONT_CELL_STREAMING) {
                cancel_window_cell(scene);
                break;
            }
            GpuSdlMesh **mesh = &scene->map_meshes[cell_slot(scene, MAP_FACADE_WINDOWS, cell)];
            gpu_sdl_mesh_destroy(scene->device, *mesh);
            *mesh = NULL;
            *state = WATERFRONT_CELL_EMPTY;
            ++stats->window_cells_released;
            break;
        }
        case WATERFRONT_CELL_KEEP:
            break;
        }
    }
    // One cell at a time, the nearest first; the copy pass fills it.
    if (ok && !scene->window_stream.mesh && next < scene->detail_cells) {
        ok = begin_window_cell(scene, next);
    }
    return ok;
}

// ---------------------------------------------------------------------------
// Mesh / texture resolution and dynamic copy-pass helpers
// ---------------------------------------------------------------------------

const GpuSdlMesh *gpu_sdl_scene_resolve_mesh(const GpuSdlScene *scene, uint32_t mesh_id)
{
    switch (mesh_id) {
    case MESH_UNIT_CUBE:
        return scene->unit_cube;
    case MESH_UNIT_PLANE:
        return scene->unit_plane;
    case MESH_HARBOR_QUAY:
        return scene->harbor_quay;
    case MESH_HARBOR_PONTOON:
        return scene->harbor_pontoon;
    case MESH_HARBOR_FERRY:
        return scene->harbor_ferry;
    case MESH_LIFT_SPAN:
        return scene->lift_span;
    case MESH_PLAYER_FLAG:
        return scene->player_flag;
    case MESH_GHOST_FLAG:
        return scene->ghost_flag;
    case MESH_WATER:
        return scene->water_mesh;
    case MESH_PROPS:
        return scene->props_mesh;
    case MESH_WINDOW_REVEAL:
        return scene->window_reveal;
    case MESH_CRANE:
        return scene->crane;
    case MESH_BIRCH:
        return scene->birch;
    case MESH_BIRCH_FAR:
        return scene->birch_far;
    default:
        break;
    }
    if (mesh_id >= MESH_PLAYER_HULL_BASE && mesh_id < MESH_PLAYER_CABIN_BASE) {
        return scene->player_hull[mesh_id - MESH_PLAYER_HULL_BASE];
    }
    if (mesh_id >= MESH_PLAYER_CABIN_BASE && mesh_id < MESH_PLAYER_ENGINE_BASE) {
        return scene->player_cabin[mesh_id - MESH_PLAYER_CABIN_BASE];
    }
    if (mesh_id >= MESH_PLAYER_ENGINE_BASE && mesh_id < MESH_GULL_BASE) {
        return scene->player_engine[mesh_id - MESH_PLAYER_ENGINE_BASE];
    }
    if (mesh_id >= MESH_GULL_BASE && mesh_id < MESH_HARBOR_RECIPE_BASE) {
        return scene->gull[mesh_id - MESH_GULL_BASE];
    }
    if (mesh_id >= MESH_HARBOR_RECIPE_BASE && mesh_id < MESH_HARBOR_CUSTOM_BASE) {
        return scene->harbor_recipe[mesh_id - MESH_HARBOR_RECIPE_BASE];
    }
    if (mesh_id >= MESH_HARBOR_CUSTOM_BASE && mesh_id < MESH_TRAFFIC_BASE) {
        return scene->harbor_custom[mesh_id - MESH_HARBOR_CUSTOM_BASE];
    }
    if (mesh_id >= MESH_TRAFFIC_BASE && mesh_id < MESH_RIVAL_FLAG_BASE) {
        return scene->traffic[mesh_id - MESH_TRAFFIC_BASE];
    }
    if (mesh_id >= MESH_RIVAL_FLAG_BASE && mesh_id < MESH_DYNAMIC_TILE_BASE) {
        return scene->rival_flags[mesh_id - MESH_RIVAL_FLAG_BASE];
    }
    if (mesh_id >= MESH_DYNAMIC_TILE_BASE
        && mesh_id - MESH_DYNAMIC_TILE_BASE < gpu_sdl_scene_map_mesh_count(scene)) {
        return scene->map_meshes[mesh_id - MESH_DYNAMIC_TILE_BASE];
    }
    return NULL;
}

const GpuSdlTexture *gpu_sdl_scene_resolve_texture(const GpuSdlScene *scene, uint32_t texture_id)
{
    if (texture_id == TEX_ROOF && scene->roof_tex) {
        return scene->roof_tex;
    }
    return scene->white_tex;
}

static bool sync_harbor_custom_models(GpuSdlScene *scene, const WaterfrontHarborFrame *harbor)
{
    WaterfrontHarborModels candidate;
    if (!waterfront_harbor_models_prepare(&candidate, &scene->harbor_models, harbor)) {
        return false;
    }
    for (unsigned i = 0; i < WATERFRONT_HARBOR_HULLS; ++i) {
        if (candidate.boats[i] == scene->harbor_models.boats[i]) {
            continue;
        }
        gpu_sdl_mesh_destroy(scene->device, scene->harbor_custom[i]);
        scene->harbor_custom[i] = NULL;
        if (candidate.boats[i]) {
            scene->harbor_custom[i] = calloc(1, sizeof(*scene->harbor_custom[i]));
            if (!scene->harbor_custom[i]
                || !gpu_sdl_mesh_upload_flat(scene->device, &scene->uploads,
                    scene->harbor_custom[i], &candidate.boats[i]->mesh)) {
                gpu_sdl_mesh_destroy(scene->device, scene->harbor_custom[i]);
                scene->harbor_custom[i] = NULL;
                waterfront_harbor_models_discard(&candidate, &scene->harbor_models);
                return false;
            }
        }
    }
    waterfront_harbor_models_commit(&scene->harbor_models, &candidate);
    return true;
}

static bool upload_flag(
    GpuSdlScene *scene, GpuSdlMesh *target, const BoatFlagSurface *surface, unsigned int skin)
{
    BoatFlagMesh storage;
    Mesh3D source = boat_flag_skin_mesh(surface, skin, &storage);
    return gpu_sdl_mesh_upload_flat(scene->device, &scene->uploads, target, &source);
}

// Adds static map mesh MESH_ID, if it exists and meets the view.
static bool add_map_mesh(SceneBatchBuilder *b, uint32_t mesh_id, uint32_t texture_id,
    GpuSdlPassKind pass_kind, bool emissive)
{
    const GpuSdlMesh *mesh = gpu_sdl_scene_resolve_mesh(b->scene, mesh_id);
    if (!mesh || mesh->index_count == 0) {
        return true;
    }
    // Grown slightly so that rounding never culls a visible edge.
    const BoatVec3 grow = { 0.05f, 0.05f, 0.05f };
    BoatBoundingBox bounds
        = { boat_vec3_sub(mesh->bounds.min, grow), boat_vec3_add(mesh->bounds.max, grow) };
    bool visible = gpu_sdl_box_in_view(b->vp, bounds);
    if (b->phase == SCENE_PHASE_OPAQUE) {
        ++*(visible ? &b->stats->tiles_drawn : &b->stats->tiles_culled);
    }
    return !visible
        || gpu_sdl_batch_add_matrix_pass(b->batch, mesh_id, texture_id, false, pass_kind,
            boat_mat4_identity(), WHITE_COLOR, emissive);
}

static bool add_tile_class(SceneBatchBuilder *b, MapTileClass class, uint32_t texture_id,
    GpuSdlPassKind pass_kind, bool emissive)
{
    for (size_t t = 0; t < b->scene->tile_count; ++t) {
        if (!add_map_mesh(b, MESH_DYNAMIC_TILE_BASE + (uint32_t)tile_slot(b->scene, class, t),
                texture_id, pass_kind, emissive)) {
            return false;
        }
    }
    return true;
}

static bool cell_is_far(const SceneBatchBuilder *b, size_t cell)
{
    if (!b->scene->detail_enabled || b->phase == SCENE_PHASE_SHADOW) {
        return false;
    }
    // The far map's 1.5 m texels cannot hold the small boxes the far level drops.
    if (b->phase == SCENE_PHASE_FAR_SHADOW) {
        return true;
    }
    int view = b->phase == SCENE_PHASE_REFLECTION ? GPU_SDL_DETAIL_REFLECTION : GPU_SDL_DETAIL_MAIN;
    return b->scene->detail_far[view][cell] != 0;
}

// Each cell's NEAR meshes or its FAR ones.
static bool add_cell_class(SceneBatchBuilder *b, MapCellClass near, MapCellClass far,
    GpuSdlPassKind pass_kind, bool emissive)
{
    for (size_t c = 0; c < b->scene->detail_cells; ++c) {
        size_t slot = cell_slot(b->scene, cell_is_far(b, c) ? far : near, c);
        if (!add_map_mesh(
                b, MESH_DYNAMIC_TILE_BASE + (uint32_t)slot, TEX_WHITE, pass_kind, emissive)) {
            return false;
        }
    }
    return true;
}

// Adds one moving or placed mesh, two-sided unless CULL_BACK, if it meets the view.
static bool add_object_pass(SceneBatchBuilder *b, uint32_t mesh_id, GpuSdlPassKind pass_kind,
    bool cull_back, Transform3D transform, BoatColor color, bool emissive)
{
    const GpuSdlMesh *mesh = gpu_sdl_scene_resolve_mesh(b->scene, mesh_id);
    BoatMat4 model = gpu_sdl_mat4_transform(transform);
    if (!mesh || !gpu_sdl_box_in_view(gpu_sdl_mat4_mvp(model, b->vp), mesh->bounds)) {
        return true;
    }
    return gpu_sdl_batch_add_matrix_pass(
        b->batch, mesh_id, TEX_WHITE, !cull_back, pass_kind, model, color, emissive);
}

static bool add_object(
    SceneBatchBuilder *b, uint32_t mesh_id, Transform3D transform, BoatColor color, bool emissive)
{
    return add_object_pass(b, mesh_id, GPU_SDL_PASS_STANDARD, false, transform, color, emissive);
}

// Surface foam takes shadows but casts no solid slab and has no reflection; airborne spray does.
static bool add_particles(
    SceneBatchBuilder *b, const WaterfrontPlayerParticle *particles, int particle_count)
{
    for (int i = 0; i < particle_count; ++i) {
        if ((b->phase == SCENE_PHASE_POST_WATER || particles[i].spray)
            && !add_object(b, MESH_UNIT_CUBE, particles[i].transform, particles[i].color, false)) {
            return false;
        }
    }
    return true;
}

static bool add_boat(SceneBatchBuilder *b, GpuSdlPassKind pass_kind, Transform3D hull,
    Transform3D cabin, Transform3D engine, unsigned int skin, uint32_t flag_mesh_id, bool emissive)
{
    unsigned int idx = boat_skin_index(skin);
    if (!add_object_pass(
            b, MESH_PLAYER_HULL_BASE + idx, pass_kind, false, hull, WHITE_COLOR, emissive)
        || !add_object_pass(
            b, MESH_PLAYER_CABIN_BASE + idx, pass_kind, false, cabin, WHITE_COLOR, emissive)) {
        return false;
    }
    for (int side = -1; boat_skin_outboards(idx) && side <= 1; side += 2) {
        if (!add_object_pass(b, MESH_PLAYER_ENGINE_BASE + idx, pass_kind, false,
                boat_skin_outboard_pose(hull, engine, side), WHITE_COLOR, emissive)) {
            return false;
        }
    }
    const GpuSdlMesh *flag = gpu_sdl_scene_resolve_mesh(b->scene, flag_mesh_id);
    return !flag || flag->index_count == 0
        || gpu_sdl_batch_add_matrix_pass(b->batch, flag_mesh_id, TEX_WHITE, true, pass_kind,
            boat_mat4_identity(), WHITE_COLOR, emissive);
}

static bool is_shadow(const SceneBatchBuilder *b)
{
    return b->phase == SCENE_PHASE_SHADOW || b->phase == SCENE_PHASE_FAR_SHADOW;
}

static bool add_woods(SceneBatchBuilder *b)
{
    const GpuSdlScene *scene = b->scene;
    for (size_t c = 0; scene->woods && c < scene->detail_cells; ++c) {
        const GpuSdlWoodsCell *cell = &scene->woods[c];
        // Trees are too small for the far shadow map's 1.5 m texels.
        if (cell->count == 0 || b->phase == SCENE_PHASE_FAR_SHADOW
            || !gpu_sdl_box_in_view(b->vp, cell->bounds)) {
            continue;
        }
        if (!gpu_sdl_batch_add_stored(b->batch, cell_is_far(b, c) ? MESH_BIRCH_FAR : MESH_BIRCH,
                TEX_WHITE, cell->first, cell->count)) {
            return false;
        }
    }
    return true;
}

static bool add_map_surfaces(SceneBatchBuilder *b)
{
    bool shadow = is_shadow(b);
    return add_tile_class(b, MAP_CITY, TEX_WHITE, GPU_SDL_PASS_STANDARD, false)
        && add_tile_class(
            b, MAP_TERRAIN, TEX_WHITE, shadow ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_TERRAIN, false)
        && add_woods(b)
        && add_tile_class(
            b, MAP_FACADES, TEX_WHITE, shadow ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_FACADE, false)
        && add_tile_class(b, MAP_ROOFS, TEX_ROOF, GPU_SDL_PASS_STANDARD, false)
        && add_tile_class(
            b, MAP_QUAY, TEX_WHITE, shadow ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_GROUND, false)
        && add_cell_class(b, MAP_CORNER, MAP_CORNER_FAR, GPU_SDL_PASS_STANDARD, false);
}

static bool add_map_lights(SceneBatchBuilder *b)
{
    return add_cell_class(b, MAP_WINDOWS, MAP_WINDOWS_FAR, GPU_SDL_PASS_WINDOW, true)
        && add_cell_class(b, MAP_FACADE_WINDOWS, MAP_FACADE_WINDOWS, GPU_SDL_PASS_WINDOW, true)
        && add_map_mesh(b, MESH_WINDOW_REVEAL, TEX_WHITE, GPU_SDL_PASS_WINDOW, true)
        && add_tile_class(b, MAP_EMISSIVE, TEX_WHITE, GPU_SDL_PASS_STANDARD, true);
}

static bool add_scenery_cubes(SceneBatchBuilder *b, const WaterfrontSceneFrame *frame)
{
    // The basin's own walls are closed boxes; its shadow pass draws them two-sided.
    bool cull_back = frame->boating_basin && !is_shadow(b);
    for (int i = 0; i < frame->scenery_count; ++i) {
        if (!add_object_pass(b, MESH_UNIT_CUBE, GPU_SDL_PASS_STANDARD, cull_back,
                frame->scenery[i].transform, frame->scenery[i].color, frame->scenery[i].emissive)) {
            return false;
        }
    }
    return true;
}

static bool add_harbor(SceneBatchBuilder *b, const WaterfrontSceneFrame *frame)
{
    static const BoatColor TIMBER = { 154, 123, 84, 255 };
    const WaterfrontHarborFrame *h = &frame->harbor;
    if (b->phase == SCENE_PHASE_POST_WATER) {
        BoatVec3 lenses[32];
        int count = gpu_sdl_scene_gather_dusk_fixtures(frame, lenses, 32);
        for (int i = 0; i < count; ++i) {
            Transform3D lens = { .position = lenses[i], .scale = { 0.7f, 0.32f, 0.7f } };
            if (!add_object(b, MESH_UNIT_CUBE, lens, GPU_SDL_QUAY_LIGHT_COLOR, true)) {
                return false;
            }
        }
    }
    if (h->modules_authored) {
        for (int i = 0; i < h->module_count; ++i) {
            if (!add_object(b, MESH_UNIT_CUBE, h->modules[i].pose, TIMBER, false)) {
                return false;
            }
        }
    } else if (!frame->map_only
        && (!add_object(b, MESH_HARBOR_QUAY, h->quay, WHITE_COLOR, false)
            || !add_object(b, MESH_HARBOR_PONTOON, h->pontoon, WHITE_COLOR, false)
            || !add_object(b, MESH_UNIT_CUBE, h->gangway, TIMBER, false))) {
        return false;
    }
    if (!h->omit_ferry && !frame->map_only
        && !add_object(b, MESH_HARBOR_FERRY, h->ferry, WHITE_COLOR, false)) {
        return false;
    }
    for (int i = 0; i < h->berth_count && i < WATERFRONT_HARBOR_HULLS; ++i) {
        if (!h->visible[i]) {
            continue;
        }
        uint32_t recipe = h->recipes[i] < BOAT_SCENE_BERTH_RECIPES ? h->recipes[i] : 0;
        uint32_t mesh_id = b->scene->harbor_custom[i] ? MESH_HARBOR_CUSTOM_BASE + (uint32_t)i
                                                      : MESH_HARBOR_RECIPE_BASE + recipe;
        if (!add_object(b, mesh_id, h->boats[i], WHITE_COLOR, false)) {
            return false;
        }
    }
    for (int i = 0; i < h->line_count && i < WATERFRONT_HARBOR_LINES; ++i) {
        if (!add_object(
                b, MESH_UNIT_CUBE, h->lines[i], (BoatColor) { 169, 153, 113, 255 }, false)) {
            return false;
        }
    }
    return true;
}

static bool add_traffic(SceneBatchBuilder *b, const WaterfrontTrafficFrame *traffic)
{
    static const BoatColor NAV_COLORS[WATERFRONT_TRAFFIC_LIGHTS] = {
        { 222, 70, 52, 255 },
        { 72, 191, 139, 255 },
        { 235, 223, 188, 255 },
    };
    // Hulls first and then every light cube, so the cubes form one instanced run.
    for (int i = 0; i < traffic->vessel_count && i < WATERFRONT_TRAFFIC_ALL; ++i) {
        uint32_t slot = traffic->mesh[i] < WATERFRONT_TRAFFIC_MESH_SLOTS ? traffic->mesh[i] : 0;
        if (!traffic->hidden[i]
            && !add_object(
                b, MESH_TRAFFIC_BASE + slot, traffic->vessels[i].pose, WHITE_COLOR, false)) {
            return false;
        }
    }
    for (int i = 0; !is_shadow(b) && i < traffic->vessel_count && i < WATERFRONT_TRAFFIC_ALL; ++i) {
        float s = i >= 3 ? 0.32f : 0.18f;
        for (int l = 0; !traffic->hidden[i] && l < WATERFRONT_TRAFFIC_LIGHTS; ++l) {
            Transform3D light = { .position = traffic->vessels[i].lights[l], .scale = { s, s, s } };
            if (!add_object(b, MESH_UNIT_CUBE, light, NAV_COLORS[l], true)) {
                return false;
            }
        }
    }
    if (traffic->lift && !add_object(b, MESH_LIFT_SPAN, traffic->lift_pose, WHITE_COLOR, false)) {
        return false;
    }
    for (int i = 0; b->phase == SCENE_PHASE_POST_WATER && i < traffic->wake_count
        && i < WATERFRONT_TRAFFIC_WAKE_CAPACITY;
        ++i) {
        if (!add_object(
                b, MESH_UNIT_PLANE, traffic->wakes[i].pose, traffic->wakes[i].color, false)) {
            return false;
        }
    }
    return true;
}

static bool add_gulls(SceneBatchBuilder *b, const WaterfrontSceneFrame *frame)
{
    BoatVec3 unlit = frame->lighting.unlit; // Gulls are self-coloured.
    BoatColor color = {
        (uint8_t)boat_clamp(unlit.x * 255.0f, 0.0f, 255.0f),
        (uint8_t)boat_clamp(unlit.y * 255.0f, 0.0f, 255.0f),
        (uint8_t)boat_clamp(unlit.z * 255.0f, 0.0f, 255.0f),
        255,
    };
    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part) {
        for (int i = 0; i < frame->gull_count && i < WATERFRONT_HARBOR_GULLS; ++i) {
            if (!add_object(
                    b, MESH_GULL_BASE + (uint32_t)part, frame->gulls[i][part], color, true)) {
                return false;
            }
        }
    }
    return true;
}

static bool add_street(SceneBatchBuilder *b, const WaterfrontSceneFrame *frame)
{
    bool lenses = b->phase == SCENE_PHASE_POST_WATER;
    for (int i = 0; i < frame->lamp_count && i < WATERFRONT_MAX_LAMPS; ++i) {
        const WaterfrontLampState *lamp = &frame->lamps[i];
        Transform3D lens = { .position = lamp->lens, .scale = { 0.85f, 0.38f, 0.85f } };
        if (!add_object(b, MESH_UNIT_CUBE, lamp->pole, (BoatColor) { 58, 66, 79, 255 }, false)
            || (lenses && !add_object(b, MESH_UNIT_CUBE, lens, LAMP_LENS_COLOR, true))) {
            return false;
        }
    }
    if (frame->player_active || frame->boating_basin || frame->map_only) {
        return true;
    }
    for (int i = 0; i < WATERFRONT_CAR_COUNT; ++i) {
        const WaterfrontCarState *car = &frame->cars[i];
        if (car->body.scale.x <= 0.0f) {
            continue;
        }
        if (!add_object(b, MESH_UNIT_CUBE, car->body, car->color, false)
            || !add_object(b, MESH_UNIT_CUBE, car->cabin, (BoatColor) { 49, 65, 81, 255 }, false)) {
            return false;
        }
        for (int l = 0; lenses && l < 4; ++l) {
            Transform3D lens = {
                .position = car->lenses[l / 2][l % 2],
                .scale = { 0.48f, 0.34f, 0.48f },
            };
            if (!add_object(b, MESH_UNIT_CUBE, lens,
                    l / 2 ? HEADLIGHT_LENS_COLOR : TAILLIGHT_LENS_COLOR, true)) {
                return false;
            }
        }
    }
    return true;
}

static bool add_boats(SceneBatchBuilder *b, const WaterfrontSceneFrame *frame)
{
    if (!frame->player_active) {
        return true;
    }
    const WaterfrontPlayerState *p = &frame->player;
    if (!frame->hide_player
        && !add_boat(b, GPU_SDL_PASS_STANDARD, p->hull, p->cabin, p->engine, p->skin,
            MESH_PLAYER_FLAG, false)) {
        return false;
    }
    if (!add_particles(b, p->particles, p->particle_count)) {
        return false;
    }
    for (int i = 0; i < frame->rival_count && i < WATERFRONT_RIVALS; ++i) {
        const WaterfrontRivalState *r = &frame->rivals[i];
        if (!add_boat(b, GPU_SDL_PASS_STANDARD, r->hull, r->cabin, r->engine, r->skin,
                MESH_RIVAL_FLAG_BASE + (uint32_t)i, false)
            || !add_particles(b, r->particles, r->particle_count)) {
            return false;
        }
    }
    return true;
}

static bool add_crane_lights(SceneBatchBuilder *b)
{
    static const struct {
        BoatVec3 position, scale;
        BoatColor color;
    } LIGHTS[] = {
        { { -42.0f, 75.0f, -5.0f }, { 1.3f, 0.45f, 0.7f }, { 255, 92, 48, 255 } },
        { { 5.0f, 75.0f, -5.0f }, { 0.85f, 0.85f, 0.85f }, { 122, 145, 255, 255 } },
        { { 40.0f, 75.0f, -5.0f }, { 1.15f, 0.4f, 0.65f }, { 255, 86, 44, 255 } },
    };
    for (size_t i = 0; i < sizeof(LIGHTS) / sizeof(LIGHTS[0]); ++i) {
        BoatVec3 at = LIGHTS[i].position;
        Transform3D lens = {
            .position = gpu_sdl_scene_crane_point(at.x, at.y, at.z),
            .scale = LIGHTS[i].scale,
        };
        if (!add_object(b, MESH_UNIT_CUBE, lens, LIGHTS[i].color, true)) {
            return false;
        }
    }
    return true;
}

// The opaque phase holds what the water sees through its scene depth: the map, or the basin's
// walls. Everything else follows the water.
static bool build_scene_batch(GpuSdlScene *scene, const WaterfrontSceneFrame *frame, BoatMat4 vp,
    SceneBatchPhase phase, bool emissive_hdr, GpuSdlSceneStats *stats)
{
    SceneBatchBuilder builder = { scene, &scene->batches[phase], vp, phase, stats };
    SceneBatchBuilder *b = &builder;
    bool map = !frame->boating_basin && scene->has_scenery;
    bool post_water = phase == SCENE_PHASE_POST_WATER;

    if (!post_water
        && ((map && !add_map_surfaces(b))
            || (frame->boating_basin && !add_scenery_cubes(b, frame)))) {
        return false;
    }
    if (phase == SCENE_PHASE_OPAQUE) {
        return true;
    }
    if (map && !is_shadow(b) && !add_map_lights(b)) {
        return false;
    }
    if (map && scene->river_scenery
        && !add_object_pass(b, MESH_UNIT_CUBE, GPU_SDL_PASS_STANDARD, true, frame->bridge,
            frame->bridge_color, false)) {
        return false;
    }
    if (!frame->boating_basin
        && (!add_scenery_cubes(b, frame)
            || ((!frame->map_only || frame->harbor.berth_count > 0) && !add_harbor(b, frame))
            || !add_traffic(b, &frame->traffic))) {
        return false;
    }
    if (!add_gulls(b, frame) || !add_street(b, frame) || !add_boats(b, frame)) {
        return false;
    }
    if (map && !add_map_mesh(b, MESH_CRANE, TEX_WHITE, GPU_SDL_PASS_STANDARD, false)) {
        return false;
    }
    if (!post_water) {
        return true;
    }
    if (map && scene->river_scenery && !add_crane_lights(b)) {
        return false;
    }
    if (frame->ghost_opacity > 0.0f
        && !add_boat(b, GPU_SDL_PASS_GHOST, frame->ghost_hull, frame->ghost_cabin,
            frame->ghost_engine, frame->ghost_skin, MESH_GHOST_FLAG, true)) {
        return false;
    }
    if (scene->props_mesh && scene->props_mesh->index_count > 0) {
        // The caller has lit these colours; undo the gain an HDR target gives unlit surfaces.
        float gain = emissive_hdr ? 1.0f + 0.35f * frame->lighting.window_light : 1.0f;
        uint8_t level = (uint8_t)(255.0f / gain + 0.5f);
        BoatColor tint = { level, level, level, 255 };
        if (!gpu_sdl_batch_add_matrix(
                b->batch, MESH_PROPS, TEX_WHITE, true, boat_mat4_identity(), tint, true)) {
            return false;
        }
    }
    return true;
}

static bool ensure_instance_storage(
    GpuSdlDevice *dev, SDL_GPUBuffer **buf, uint32_t *buf_bytes, uint32_t bytes)
{
    if (bytes > *buf_bytes) {
        uint32_t cap = *buf_bytes ? *buf_bytes : 16384u;
        while (cap < bytes) {
            if (cap > UINT32_MAX / 2u) {
                cap = bytes;
                break;
            }
            cap *= 2u;
        }
        SDL_GPUBufferCreateInfo binfo = { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = cap };
        SDL_GPUBuffer *nb = SDL_CreateGPUBuffer(dev->gpu, &binfo);
        if (!nb) {
            gpu_sdl_device_set_error(dev, "create instance vertex buffer");
            return false;
        }
        if (*buf) {
            SDL_ReleaseGPUBuffer(dev->gpu, *buf);
        }
        *buf = nb;
        *buf_bytes = cap;
    }
    return true;
}

static bool upload_combined_instances(GpuSdlScene *scene,
    const GpuSdlInstanceBatch *const batches[SCENE_PHASE_COUNT],
    uint32_t out_offsets[SCENE_PHASE_COUNT])
{
    uint64_t total_inst = 0;
    for (int i = 0; i < SCENE_PHASE_COUNT; ++i) {
        out_offsets[i] = (uint32_t)total_inst;
        total_inst += batches[i] ? batches[i]->instance_count : 0u;
    }
    if (total_inst == 0) {
        return true;
    }
    uint64_t bytes64 = total_inst * sizeof(GpuSdlInstance);
    if (bytes64 > UINT32_MAX
        || !ensure_instance_storage(scene->device, &scene->instance_buffer,
            &scene->instance_buffer_bytes, (uint32_t)bytes64)) {
        return false;
    }
    uint8_t *room = gpu_sdl_uploads_to_buffer(
        scene->device, &scene->uploads, scene->instance_buffer, bytes64);
    if (!room) {
        return false;
    }
    for (int i = 0; i < SCENE_PHASE_COUNT; ++i) {
        if (batches[i] && batches[i]->instance_count > 0) {
            memcpy(room + (size_t)out_offsets[i] * sizeof(GpuSdlInstance), batches[i]->instances,
                (size_t)batches[i]->instance_count * sizeof(GpuSdlInstance));
        }
    }
    return true;
}

static bool held(const WaterfrontClearing *clearings, int count, const Mesh3D *mesh, size_t face)
{
    const unsigned int *v = mesh->triangles[face].vertices;
    for (int i = 0; i < count; ++i) {
        if (waterfront_clearing_holds(
                &clearings[i], mesh->vertices[v[0]], mesh->vertices[v[1]], mesh->vertices[v[2]])) {
            return true;
        }
    }
    return false;
}

// Leave out what FRAME's clearings hold, and bring back what they no longer do: such a triangle has
// its three indices rewritten, equal or in order. Nearly every frame there is nothing to do.
static bool sync_clearings(GpuSdlScene *scene, SDL_GPUCopyPass *copy,
    const WaterfrontSceneFrame *frame, SDL_GPUTransferBuffer **transfer)
{
    const int count = frame->clearing_count;
    bool same = count == scene->clearing_count;
    for (int i = 0; same && i < count; ++i) {
        const WaterfrontClearing *a = &frame->clearings[i], *b = &scene->clearings[i];
        same = !memcmp(&a->origin, &b->origin, sizeof(a->origin)) && a->heading == b->heading
            && !memcmp(&a->low, &b->low, sizeof(a->low))
            && !memcmp(&a->high, &b->high, sizeof(a->high));
    }
    *transfer = NULL;
    if (same || !scene->scenery) {
        return true;
    }
    const Mesh3D *mesh = scene->scenery->full->mesh;
    size_t changed = 0, room = 0;
    uint32_t *faces = NULL; // Twice their number, plus one when it is left out now.
    for (size_t i = 0; i < mesh->triangle_count; ++i) {
        if (scene->map_faces[i].mesh == UINT32_MAX) {
            continue;
        }
        const bool now = held(frame->clearings, count, mesh, i);
        if (now == held(scene->clearings, scene->clearing_count, mesh, i)) {
            continue;
        }
        if (changed == room) {
            room = room ? 2 * room : 256;
            uint32_t *grown = realloc(faces, room * sizeof(*faces));
            if (!grown) {
                free(faces);
                return false;
            }
            faces = grown;
        }
        faces[changed++] = (uint32_t)i << 1 | now;
    }
    bool ok = true;
    if (changed) {
        SDL_GPUDevice *gpu = scene->device->gpu;
        const uint32_t bytes = 3 * sizeof(uint32_t);
        *transfer = SDL_CreateGPUTransferBuffer(gpu,
            &(SDL_GPUTransferBufferCreateInfo) {
                .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (uint32_t)changed * bytes });
        uint32_t *indices = *transfer ? SDL_MapGPUTransferBuffer(gpu, *transfer, false) : NULL;
        ok = indices != NULL;
        for (size_t i = 0; ok && i < 3 * changed; ++i) {
            const uint32_t face = faces[i / 3];
            indices[i] = scene->map_faces[face >> 1].first + (face & 1 ? 0 : (uint32_t)(i % 3));
        }
        if (ok) {
            SDL_UnmapGPUTransferBuffer(gpu, *transfer);
        }
        for (size_t i = 0; ok && i < changed; ++i) {
            const struct GpuSdlMapFace *face = &scene->map_faces[faces[i] >> 1];
            SDL_UploadToGPUBuffer(copy,
                &(SDL_GPUTransferBufferLocation) {
                    .transfer_buffer = *transfer, .offset = (uint32_t)i * bytes },
                &(SDL_GPUBufferRegion) { .buffer = scene->map_meshes[face->mesh]->index_buffer,
                    .offset = face->first * (uint32_t)sizeof(uint32_t),
                    .size = bytes },
                false);
        }
        free(faces);
    }
    if (ok) {
        memcpy(scene->clearings, frame->clearings, sizeof(scene->clearings));
        scene->clearing_count = count;
    }
    return ok;
}

bool gpu_sdl_scene_prepare_and_upload_frame(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, const Mesh3D *water_mesh, BoatMat4 vp, BoatMat4 refl_vp,
    BoatMat4 near_light_vp, BoatMat4 far_light_vp, bool reflections_active, bool shadows_active,
    bool far_shadows_active, bool has_object_wakes, bool emissive_hdr,
    uint32_t out_batch_offsets[SCENE_PHASE_COUNT], GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        gpu_sdl_device_set_error(dev, "begin scene copy pass");
        return false;
    }

    GpuSdlUploads *uploads = &scene->uploads;
    gpu_sdl_uploads_begin(uploads, copy);
    SDL_GPUTransferBuffer *clearings = NULL; // Rare, and one copy per face.
    bool copy_ok = sync_clearings(scene, copy, frame, &clearings);
    copy_ok = copy_ok && upload_windows(scene, uploads, stats);
    if (copy_ok && !frame->boating_basin && (!frame->map_only || frame->harbor.berth_count > 0)) {
        copy_ok = sync_harbor_custom_models(scene, &frame->harbor);
    }
    if (copy_ok && frame->player_active && !frame->hide_player) {
        copy_ok = upload_flag(scene, scene->player_flag, &frame->player.flag, frame->player.skin);
    }
    for (int i = 0;
        copy_ok && frame->player_active && i < frame->rival_count && i < WATERFRONT_RIVALS; ++i) {
        copy_ok = upload_flag(
            scene, scene->rival_flags[i], &frame->rivals[i].flag, frame->rivals[i].skin);
    }
    if (copy_ok && frame->ghost_opacity > 0.0f) {
        copy_ok = upload_flag(scene, scene->ghost_flag, &frame->ghost_flag, frame->ghost_skin);
    }
    bool water_current = scene->water_revision != 0 && scene->uploaded_water == water_mesh
        && scene->uploaded_water_revision == scene->water_revision;
    if (copy_ok && water_mesh && water_mesh->triangle_count > 0 && !water_current) {
        scene->uploaded_water = NULL;
        copy_ok = gpu_sdl_mesh_upload_flat(dev, uploads, scene->water_mesh, water_mesh);
        if (copy_ok) {
            scene->uploaded_water = water_mesh;
            scene->uploaded_water_revision = scene->water_revision;
        }
    } else if (scene->water_mesh && !water_current) {
        scene->uploaded_water = NULL;
        scene->water_mesh->index_count = 0;
        scene->water_mesh->vertex_count = 0;
    }
    if (copy_ok && scene->pending_props && scene->pending_props->triangle_count > 0) {
        copy_ok = gpu_sdl_mesh_upload_flat(dev, uploads, scene->props_mesh, scene->pending_props);
    } else if (scene->props_mesh) {
        scene->props_mesh->index_count = 0;
        scene->props_mesh->vertex_count = 0;
    }

    if (copy_ok && scene->light_clusters_active && scene->light_rows > 0) {
        copy_ok = gpu_sdl_texture_upload_rgba32f_rows(
            dev, uploads, scene->light_clusters_tex, scene->light_texels, scene->light_rows);
    }

    if (copy_ok && scene->wake_stamp && has_object_wakes) {
        copy_ok = gpu_sdl_wake_stamp_upload(scene->wake_stamp, uploads);
    }

    const BoatMat4 views[SCENE_PHASE_COUNT] = { vp, vp, refl_vp, near_light_vp, far_light_vp };
    const bool active[SCENE_PHASE_COUNT]
        = { true, true, reflections_active, shadows_active, far_shadows_active };
    const GpuSdlInstanceBatch *batches[SCENE_PHASE_COUNT];
    for (int phase = 0; phase < SCENE_PHASE_COUNT; ++phase) {
        batches[phase] = &scene->batches[phase];
        gpu_sdl_batch_reset(&scene->batches[phase]);
        if (copy_ok && active[phase]) {
            copy_ok = build_scene_batch(
                scene, frame, views[phase], (SceneBatchPhase)phase, emissive_hdr, stats);
        }
    }
    copy_ok = copy_ok && upload_combined_instances(scene, batches, out_batch_offsets);

    gpu_sdl_uploads_end(dev, uploads);
    SDL_EndGPUCopyPass(copy);
    if (clearings) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, clearings);
    }
    return copy_ok;
}
