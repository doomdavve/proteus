#include "render/gpu_sdl_scene_internal.h"

#include "core/boat_math.h"
#include "render/boat_flag.h"
#include "render/boat_skin.h"
#include "render/boat_water_mesh.h"
#include "render/gpu_sdl_math.h"
#include "render/gpu_sdl_mesh.h"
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
} VertexList;

typedef enum CitySurfaceClass {
    SURF_FLAT = 0,
    SURF_FACADE = 1,
    SURF_ROOF = 2,
    SURF_QUAY = 3,
} CitySurfaceClass;

typedef struct MigratedWindowCtx {
    VertexList *list;
    bool ok;
} MigratedWindowCtx;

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

void gpu_sdl_scene_clear_bound_scenery(GpuSdlScene *scene)
{
    GpuSdlDevice *dev = scene->device;
    if (scene->tiles) {
        for (size_t i = 0; i < scene->tile_count; ++i) {
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].city);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].facades);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].roofs);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].quay);
            gpu_sdl_mesh_destroy(dev, scene->tiles[i].windows);
        }
        free(scene->tiles);
        scene->tiles = NULL;
        scene->tile_count = 0;
    }
    gpu_sdl_texture_destroy(dev, scene->facade_data_tex);
    scene->facade_data_tex = NULL;
    scene->facade_record_count = 0;
    gpu_sdl_texture_destroy(dev, scene->water_atlas_tex);
    scene->water_atlas_tex = NULL;
    memset(scene->water_atlas_rect, 0, sizeof(scene->water_atlas_rect));
    memset(scene->shore_foam, 0, sizeof(scene->shore_foam));
    gpu_sdl_mesh_destroy(dev, scene->map_water);
    scene->map_water = NULL;
    gpu_sdl_mesh_destroy(dev, scene->horizon_water);
    scene->horizon_water = NULL;
    gpu_sdl_mesh_destroy(dev, scene->corner_opaque);
    scene->corner_opaque = NULL;
    gpu_sdl_mesh_destroy(dev, scene->corner_emissive);
    scene->corner_emissive = NULL;
    gpu_sdl_mesh_destroy(dev, scene->corner_quay);
    scene->corner_quay = NULL;
    gpu_sdl_mesh_destroy(dev, scene->crane);
    scene->crane = NULL;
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

static bool build_corner_meshes(GpuSdlScene *scene, const WaterfrontScenery *scenery)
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
    VertexList opaque = { 0 };
    VertexList emissive = { 0 };
    VertexList quay = { 0 };
    bool ok = true;

    for (size_t i = 0; i < scenery->count && ok; ++i) {
        const WaterfrontCornerBox *box = &scenery->boxes[i];
        BoatColor color = box->color;
        for (int f = 0; f < 12 && ok; ++f) {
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
            if (finish != 0) {
                ok = vlist_add_ground_triangle(&quay, a, b, c, color, finish, NULL);
            } else if (box->emissive) {
                ok = vlist_add_triangle(&emissive, a, b, c, color, NULL);
            } else {
                ok = vlist_add_triangle(&opaque, a, b, c, color, NULL);
            }
        }
    }

    if (ok && opaque.count > 0) {
        scene->corner_opaque = vlist_upload(scene->device, &opaque);
        ok = scene->corner_opaque != NULL;
    }
    if (ok && emissive.count > 0) {
        scene->corner_emissive = vlist_upload(scene->device, &emissive);
        ok = scene->corner_emissive != NULL;
    }
    if (ok && quay.count > 0) {
        scene->corner_quay = vlist_upload(scene->device, &quay);
        ok = scene->corner_quay != NULL;
    }
    vlist_destroy(&opaque);
    vlist_destroy(&emissive);
    vlist_destroy(&quay);
    return ok;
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

static void add_migrated_window_cb(const BuildingWindow *w, void *user)
{
    MigratedWindowCtx *ctx = user;
    BuildingWindowFace faces[BUILDING_WINDOW_FACES_MAX];
    BuildingWindow potential = *w;
    potential.occupied = true;
    size_t n = building_window_faces(&potential, faces);
    for (size_t i = 0; i < n; ++i) {
        ctx->ok = ctx->ok && vlist_add_window_quad(ctx->list, &faces[i], w->seed, w->profile);
    }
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

    scene->tiles = calloc(tile_count, sizeof(*scene->tiles));
    VertexList *city_lists = calloc(tile_count, sizeof(*city_lists));
    VertexList *facade_lists = calloc(tile_count, sizeof(*facade_lists));
    VertexList *roof_lists = calloc(tile_count, sizeof(*roof_lists));
    VertexList *quay_lists = calloc(tile_count, sizeof(*quay_lists));
    VertexList *win_lists = calloc(tile_count, sizeof(*win_lists));
    VertexList map_water_list = { 0 };
    if (!scene->tiles || !city_lists || !facade_lists || !roof_lists || !quay_lists || !win_lists) {
        free(city_lists);
        free(facade_lists);
        free(roof_lists);
        free(quay_lists);
        free(win_lists);
        gpu_sdl_scene_clear_bound_scenery(scene);
        return false;
    }
    scene->tile_count = tile_count;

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
        if (color.r == WATER_MAP_COLOR.r && color.g == WATER_MAP_COLOR.g
            && color.b == WATER_MAP_COLOR.b) {
            if (!separate_water
                && !vlist_add_triangle(&map_water_list, a, b, c, WATER_SURFACE_COLOR, NULL)) {
                goto failed;
            }
            continue;
        }
        const unsigned char *corners = occlusion ? &occlusion[i * 3] : NULL;
        unsigned char role = roles ? roles[i] : 0;

        bool planting = (color.r == 72 && color.g == 105) || (color.r == 61 && color.g == 91);
        bool bridge = boat_map_is_bridge_triangle(map, i);
        CitySurfaceClass surf
            = (planting || bridge) ? SURF_FLAT : classify_city_surface(a, b, c, color, role);
        BoatVec3 n = tri_normal(a, b, c);
        bool road = color_eq(color, (BoatColor) { 83, 89, 99, 255 });
        bool land = color_eq(color, (BoatColor) { 135, 139, 144, 255 });
        float cx = (a.x + b.x + c.x) / 3.0f;
        float cz = (a.z + b.z + c.z) / 3.0f;
        size_t tile = boat_map_tiles_count(tiles) > 0
            ? boat_map_tiles_owner(tiles, (BoatVec2) { cx, cz })
            : 0;
        if (tile >= tile_count) {
            tile = tile_count - 1;
        }

        float top = fmaxf(a.y, fmaxf(b.y, c.y));
        if (n.y > 0.95f
            && (((road || land || planting) && top < 4.3f) || ((road || planting) && !bridge))) {
            int finish = planting ? GPU_SDL_GROUND_PLANTING
                                  : (road ? GPU_SDL_GROUND_ASPHALT : GPU_SDL_GROUND_CONCRETE);
            if (!vlist_add_ground_triangle(&quay_lists[tile], a, b, c, color, finish, corners)) {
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
            if (!vlist_add_facade_triangle(
                    &facade_lists[tile], a, b, c, color, role, facade_id, corners)) {
                goto failed;
            }
        } else if (surf == SURF_ROOF) {
            if (!vlist_add_triangle(&roof_lists[tile], a, b, c, color, corners)) {
                goto failed;
            }
        } else {
            if (!vlist_add_triangle(&city_lists[tile], a, b, c, color, corners)) {
                goto failed;
            }
        }

        // Generic windows for legacy (unmigrated) buildings.
        if (!bridge && (!roles || roles[i] == BOAT_SCENERY_ROLE_NONE)) {
            BoatVec3 wa = city->vertices[tri->vertices[0]];
            BoatVec3 wc = city->vertices[tri->vertices[1]];
            BoatVec3 wb = city->vertices[tri->vertices[2]];
            if (waterfront_window_wall(color, wa, wc, wb)) {
                BoatVec3 edge = boat_vec3_sub(wb, wa);
                float len = boat_vec3_len(edge);
                if (len > 1e-4f) {
                    BoatVec3 along = boat_vec3_scale(edge, 1.0f / len);
                    BoatVec3 wnorm = { along.z, 0.0f, -along.x };
                    int cols = 0;
                    while (2.5f + (float)cols * 4.0f < len - 1.5f) {
                        ++cols;
                    }
                    int floors = 0;
                    while (wa.y + 2.5f + (float)floors * 3.2f < wc.y - 1.0f) {
                        ++floors;
                    }
                    for (int fl = 0; fl < floors; ++fl) {
                        for (int col = 0; col < cols; ++col) {
                            unsigned int seed = waterfront_window_seed(i, col, fl);
                            BoatColor glass = waterfront_window_glass(seed);
                            glass.a = 255;
                            BoatVec3 p = boat_vec3_add(
                                boat_vec3_add(wa, boat_vec3_scale(along, 2.5f + (float)col * 4.0f)),
                                boat_vec3_scale(wnorm, 0.035f));
                            p.y = wa.y + 1.5f + (float)fl * 3.2f;
                            float w = fl == 0 ? 2.2f : 1.5f;
                            float h = fl == 0 ? 1.9f : 1.5f;
                            BoatVec3 q = boat_vec3_add(p, boat_vec3_scale(along, w));
                            BoatVec3 up = { 0.0f, h, 0.0f };
                            BuildingWindowFace face = {
                                { p, boat_vec3_add(p, up), boat_vec3_add(q, up), q },
                                glass,
                            };
                            if (!vlist_add_window_quad(
                                    &win_lists[tile], &face, seed, BUILDING_PROFILE_RESIDENTIAL)) {
                                goto failed;
                            }
                        }
                    }
                }
            }
        }
    }

    // Fallback when migrated buildings exist but facadeData float texture is unavailable:
    // expand migrated facades into window quads directly.
    if (records && styles && record_count > 0 && !scene->facade_data_tex) {
        for (size_t i = 0; i < record_count; ++i) {
            BuildingWall wall;
            if (!building_wall(city, &records[i], &wall)) {
                continue;
            }
            BoatVec3 mid = boat_vec3_scale(boat_vec3_add(wall.origin, wall.end), 0.5f);
            size_t tile = boat_map_tiles_count(tiles) > 0
                ? boat_map_tiles_owner(tiles, (BoatVec2) { mid.x, mid.z })
                : 0;
            if (tile >= tile_count) {
                tile = tile_count - 1;
            }
            MigratedWindowCtx ctx = { .list = &win_lists[tile], .ok = true };
            building_windows(
                &records[i], &styles[records[i].style], &wall, add_migrated_window_cb, &ctx);
            if (!ctx.ok) {
                goto failed;
            }
        }
    }

    const BoatVec3 grow = { 0.1f, 0.1f, 0.1f };
    for (size_t t = 0; t < tile_count; ++t) {
        if (boat_map_tiles_count(tiles) > 0) {
            const BoatMapTile *tile = &tiles->tiles[t];
            scene->tiles[t].bounds = (BoatBoundingBox) {
                boat_vec3_sub(tile->land_min, grow),
                boat_vec3_add(tile->land_max, grow),
            };
        } else {
            scene->tiles[t].bounds = (BoatBoundingBox) {
                { -1e6f, -1e6f, -1e6f },
                { 1e6f, 1e6f, 1e6f },
            };
        }
        if (city_lists[t].count > 0) {
            scene->tiles[t].city = vlist_upload(scene->device, &city_lists[t]);
            if (!scene->tiles[t].city) {
                goto failed;
            }
        }
        if (facade_lists[t].count > 0) {
            scene->tiles[t].facades = vlist_upload(scene->device, &facade_lists[t]);
            if (!scene->tiles[t].facades) {
                goto failed;
            }
        }
        if (roof_lists[t].count > 0) {
            scene->tiles[t].roofs = vlist_upload(scene->device, &roof_lists[t]);
            if (!scene->tiles[t].roofs) {
                goto failed;
            }
        }
        if (quay_lists[t].count > 0) {
            scene->tiles[t].quay = vlist_upload(scene->device, &quay_lists[t]);
            if (!scene->tiles[t].quay) {
                goto failed;
            }
        }
        if (win_lists[t].count > 0) {
            scene->tiles[t].windows = vlist_upload(scene->device, &win_lists[t]);
            if (!scene->tiles[t].windows) {
                goto failed;
            }
        }
    }

    for (size_t t = 0; t < tile_count; ++t) {
        vlist_destroy(&city_lists[t]);
        vlist_destroy(&facade_lists[t]);
        vlist_destroy(&roof_lists[t]);
        vlist_destroy(&quay_lists[t]);
        vlist_destroy(&win_lists[t]);
    }
    free(city_lists);
    free(facade_lists);
    free(roof_lists);
    free(quay_lists);
    free(win_lists);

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
        if (!scene->horizon_water) {
            gpu_sdl_scene_clear_bound_scenery(scene);
            return false;
        }
    }

    if (!build_corner_meshes(scene, scenery)) {
        gpu_sdl_scene_clear_bound_scenery(scene);
        return false;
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
    scene->river_scenery = scenery->river;
    if (scene->water_history) {
        gpu_sdl_water_history_invalidate(scene->water_history);
    }
    return true;

failed:
    vlist_destroy(&map_water_list);
    for (size_t t = 0; t < tile_count; ++t) {
        vlist_destroy(&city_lists[t]);
        vlist_destroy(&facade_lists[t]);
        vlist_destroy(&roof_lists[t]);
        vlist_destroy(&quay_lists[t]);
        vlist_destroy(&win_lists[t]);
    }
    free(city_lists);
    free(facade_lists);
    free(roof_lists);
    free(quay_lists);
    free(win_lists);
    gpu_sdl_scene_clear_bound_scenery(scene);
    return false;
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
    case MESH_CORNER_OPAQUE:
        return scene->corner_opaque;
    case MESH_CORNER_EMISSIVE:
        return scene->corner_emissive;
    case MESH_CORNER_QUAY:
        return scene->corner_quay;
    case MESH_CRANE:
        return scene->crane;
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
    if (mesh_id >= MESH_DYNAMIC_TILE_BASE) {
        uint32_t rel = mesh_id - MESH_DYNAMIC_TILE_BASE;
        size_t tile_idx = (size_t)(rel / TILE_MESH_STRIDE);
        uint32_t kind = rel % TILE_MESH_STRIDE;
        if (tile_idx < scene->tile_count) {
            switch (kind) {
            case 0:
                return scene->tiles[tile_idx].city;
            case 1:
                return scene->tiles[tile_idx].facades;
            case 2:
                return scene->tiles[tile_idx].roofs;
            case 3:
                return scene->tiles[tile_idx].quay;
            case 4:
                return scene->tiles[tile_idx].windows;
            default:
                break;
            }
        }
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

static bool sync_harbor_custom_models(GpuSdlScene *scene, SDL_GPUCopyPass *copy_pass,
    const WaterfrontHarborFrame *harbor, SDL_GPUTransferBuffer **transfers, int *transfer_count,
    int transfer_cap)
{
    WaterfrontHarborModels candidate;
    if (!waterfront_harbor_models_prepare(&candidate, &scene->harbor_models, harbor)) {
        return false;
    }
    for (unsigned i = 0; i < BOAT_SCENE_BERTHS; ++i) {
        if (candidate.boats[i] == scene->harbor_models.boats[i]) {
            continue;
        }
        gpu_sdl_mesh_destroy(scene->device, scene->harbor_custom[i]);
        scene->harbor_custom[i] = NULL;
        if (candidate.boats[i]) {
            GpuSdlPackedMesh packed = { 0 };
            if (!gpu_sdl_pack_mesh3d(
                    &candidate.boats[i]->mesh, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed)) {
                waterfront_harbor_models_discard(&candidate, &scene->harbor_models);
                return false;
            }
            scene->harbor_custom[i] = calloc(1, sizeof(*scene->harbor_custom[i]));
            SDL_GPUTransferBuffer *tb = NULL;
            bool ok = scene->harbor_custom[i] && *transfer_count < transfer_cap
                && gpu_sdl_mesh_upload_in_copy_pass(
                    scene->device, copy_pass, scene->harbor_custom[i], &packed, &tb);
            gpu_sdl_packed_mesh_free(&packed);
            if (!ok) {
                gpu_sdl_mesh_destroy(scene->device, scene->harbor_custom[i]);
                scene->harbor_custom[i] = NULL;
                waterfront_harbor_models_discard(&candidate, &scene->harbor_models);
                return false;
            }
            if (tb) {
                transfers[(*transfer_count)++] = tb;
            }
        }
    }
    waterfront_harbor_models_commit(&scene->harbor_models, &candidate);
    return true;
}

static bool upload_flag_in_copy_pass(GpuSdlScene *scene, SDL_GPUCopyPass *copy_pass,
    GpuSdlMesh *target, const BoatFlagSurface *surface, unsigned int skin,
    SDL_GPUTransferBuffer **transfers, int *transfer_count, int transfer_cap)
{
    BoatFlagMesh storage;
    Mesh3D source = boat_flag_skin_mesh(surface, skin, &storage);
    GpuSdlPackedMesh packed = { 0 };
    if (!gpu_sdl_pack_mesh3d(&source, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed)) {
        return false;
    }
    SDL_GPUTransferBuffer *tb = NULL;
    bool ok = *transfer_count < transfer_cap
        && gpu_sdl_mesh_upload_in_copy_pass(scene->device, copy_pass, target, &packed, &tb);
    gpu_sdl_packed_mesh_free(&packed);
    if (ok && tb) {
        transfers[(*transfer_count)++] = tb;
    }
    return ok;
}

static bool batch_add_boat(GpuSdlInstanceBatch *batch, GpuSdlPassKind pass_kind, Transform3D hull,
    Transform3D cabin, Transform3D engine, unsigned int skin, uint32_t flag_mesh_id, bool has_flag,
    const WaterfrontPlayerParticle *particles, int particle_count, BoatColor tint, bool emissive)
{
    unsigned int idx = boat_skin_index(skin);
    if (!gpu_sdl_batch_add_pass(
            batch, MESH_PLAYER_HULL_BASE + idx, TEX_WHITE, true, pass_kind, hull, tint, emissive)
        || !gpu_sdl_batch_add_pass(batch, MESH_PLAYER_CABIN_BASE + idx, TEX_WHITE, true, pass_kind,
            cabin, tint, emissive)) {
        return false;
    }
    if (boat_skin_outboards(idx)) {
        for (int side = -1; side <= 1; side += 2) {
            Transform3D pose = boat_skin_outboard_pose(hull, engine, side);
            if (!gpu_sdl_batch_add_pass(batch, MESH_PLAYER_ENGINE_BASE + idx, TEX_WHITE, true,
                    pass_kind, pose, tint, emissive)) {
                return false;
            }
        }
    }
    if (has_flag) {
        if (!gpu_sdl_batch_add_matrix_pass(batch, flag_mesh_id, TEX_WHITE, true, pass_kind,
                boat_mat4_identity(), tint, emissive)) {
            return false;
        }
    }
    for (int i = 0; i < particle_count; ++i) {
        if (!gpu_sdl_batch_add_pass(batch, MESH_UNIT_CUBE, TEX_WHITE, true, pass_kind,
                particles[i].transform, particles[i].color, false)) {
            return false;
        }
    }
    return true;
}

static bool build_scene_batch(GpuSdlScene *scene, GpuSdlInstanceBatch *batch,
    const WaterfrontSceneFrame *frame, BoatMat4 cull_vp, SceneBatchPhase phase,
    GpuSdlSceneStats *stats)
{
    gpu_sdl_batch_reset(batch);
    BoatMat4 identity = boat_mat4_identity();
    bool shadow_pass = (phase == SCENE_PHASE_SHADOW);
    bool reflection_pass = (phase == SCENE_PHASE_REFLECTION);
    bool opaque_phase = (phase == SCENE_PHASE_OPAQUE);
    bool post_water_phase = (phase == SCENE_PHASE_POST_WATER);
    bool include_opaque_map = opaque_phase || reflection_pass || shadow_pass;
    bool include_emissive_map = post_water_phase || reflection_pass;
    bool include_post_life = post_water_phase || reflection_pass || shadow_pass;

    // 1. Static map scenery (back-face culled, frustum-culled per tile outside shadow pass).
    if (!frame->boating_basin && scene->has_scenery) {
        if (include_opaque_map || include_emissive_map) {
            for (size_t t = 0; t < scene->tile_count; ++t) {
                const GpuSdlMapTile *tile = &scene->tiles[t];
                if (!tile->city && !tile->facades && !tile->roofs && !tile->quay
                    && !tile->windows) {
                    continue;
                }
                if (!shadow_pass && !gpu_sdl_box_in_view(cull_vp, tile->bounds)) {
                    if (opaque_phase && stats) {
                        stats->tiles_culled++;
                    }
                    continue;
                }
                if (opaque_phase && stats) {
                    stats->tiles_drawn++;
                }
                uint32_t base_id = MESH_DYNAMIC_TILE_BASE + (uint32_t)(t * TILE_MESH_STRIDE);
                if (include_opaque_map) {
                    if (tile->city
                        && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 0, TEX_WHITE, false,
                            GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
                        return false;
                    }
                    if (tile->facades
                        && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 1, TEX_WHITE, false,
                            shadow_pass ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_FACADE, identity,
                            WHITE_COLOR, false)) {
                        return false;
                    }
                    if (tile->roofs
                        && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 2, TEX_ROOF, false,
                            GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
                        return false;
                    }
                    if (tile->quay
                        && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 3, TEX_WHITE, false,
                            shadow_pass ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_GROUND, identity,
                            WHITE_COLOR, false)) {
                        return false;
                    }
                }
                if (include_emissive_map && tile->windows
                    && !gpu_sdl_batch_add_matrix_pass(batch, base_id + 4, TEX_WHITE, false,
                        GPU_SDL_PASS_WINDOW, identity, WHITE_COLOR, true)) {
                    return false;
                }
            }
        }
        if (include_opaque_map) {
            if (scene->corner_quay
                && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CORNER_QUAY, TEX_WHITE, false,
                    shadow_pass ? GPU_SDL_PASS_STANDARD : GPU_SDL_PASS_GROUND, identity,
                    WHITE_COLOR, false)) {
                return false;
            }
            if (scene->corner_opaque
                && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CORNER_OPAQUE, TEX_WHITE, false,
                    GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
                return false;
            }
        }
        if (include_emissive_map && scene->corner_emissive
            && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CORNER_EMISSIVE, TEX_WHITE, false,
                GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, true)) {
            return false;
        }
        if (include_post_life && scene->river_scenery && frame->bridge.scale.x > 0.0f) {
            if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, false, frame->bridge,
                    frame->bridge_color, false)) {
                return false;
            }
        }
    }

    // 2. Instanced frame scenery cubes (basin walls/boxes before water; archipelago emissives
    //    after water).
    for (int i = 0; i < frame->scenery_count; ++i) {
        bool em = frame->scenery[i].emissive;
        if (shadow_pass && em) {
            continue;
        }
        if (opaque_phase && !frame->boating_basin && em) {
            continue;
        }
        if (post_water_phase && (frame->boating_basin || !em)) {
            continue;
        }
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, !frame->boating_basin,
                frame->scenery[i].transform, frame->scenery[i].color, em)) {
            return false;
        }
    }

    if (!include_post_life) {
        return true;
    }

    // 3. Harbor & traffic (drawn after water in main pass; also in reflection & shadow).
    if (!frame->boating_basin) {
        if (!frame->map_only || frame->harbor.berth_count > 0) {
            if (!shadow_pass) {
                BoatVec3 dusk_lenses[32];
                int nfix = gpu_sdl_scene_gather_dusk_fixtures(frame, dusk_lenses, 32);
                for (int i = 0; i < nfix; ++i) {
                    Transform3D lt = {
                        .position = dusk_lenses[i],
                        .scale = { 0.7f, 0.32f, 0.7f },
                    };
                    if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, lt,
                            GPU_SDL_QUAY_LIGHT_COLOR, true)) {
                        return false;
                    }
                }
            }
            const WaterfrontHarborFrame *h = &frame->harbor;
            if (h->modules_authored) {
                for (int i = 0; i < h->module_count; ++i) {
                    if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
                            h->modules[i].pose, (BoatColor) { 154, 123, 84, 255 }, false)) {
                        return false;
                    }
                }
            } else if (!frame->map_only) {
                if (!gpu_sdl_batch_add(
                        batch, MESH_HARBOR_QUAY, TEX_WHITE, true, h->quay, WHITE_COLOR, false)
                    || !gpu_sdl_batch_add(
                        batch, MESH_HARBOR_PONTOON, TEX_WHITE, true, h->pontoon, WHITE_COLOR, false)
                    || !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, h->gangway,
                        (BoatColor) { 154, 123, 84, 255 }, false)) {
                    return false;
                }
            }
            if (!h->omit_ferry && !frame->map_only) {
                if (!gpu_sdl_batch_add(
                        batch, MESH_HARBOR_FERRY, TEX_WHITE, true, h->ferry, WHITE_COLOR, false)) {
                    return false;
                }
            }
            for (int i = 0; i < h->berth_count && i < BOAT_SCENE_BERTHS; ++i) {
                if (!h->visible[i]) {
                    continue;
                }
                uint32_t mid = scene->harbor_custom[i]
                    ? (MESH_HARBOR_CUSTOM_BASE + (uint32_t)i)
                    : (MESH_HARBOR_RECIPE_BASE
                          + (uint32_t)(h->recipes[i] < BOAT_SCENE_BERTH_RECIPES ? h->recipes[i]
                                                                                : 0));
                if (!gpu_sdl_batch_add(
                        batch, mid, TEX_WHITE, true, h->boats[i], WHITE_COLOR, false)) {
                    return false;
                }
            }
            for (int i = 0; i < h->line_count && i < WATERFRONT_HARBOR_LINES; ++i) {
                if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, h->lines[i],
                        (BoatColor) { 169, 153, 113, 255 }, false)) {
                    return false;
                }
            }
        }

        const WaterfrontTrafficFrame *tr = &frame->traffic;
        for (int i = 0; i < tr->vessel_count && i < WATERFRONT_TRAFFIC_ALL; ++i) {
            if (tr->hidden[i]) {
                continue;
            }
            uint32_t slot = tr->mesh[i] < WATERFRONT_TRAFFIC_MESH_SLOTS ? tr->mesh[i] : 0;
            if (!gpu_sdl_batch_add(batch, MESH_TRAFFIC_BASE + slot, TEX_WHITE, true,
                    tr->vessels[i].pose, WHITE_COLOR, false)) {
                return false;
            }
        }
        if (!shadow_pass) {
            static const BoatColor nav_colors[WATERFRONT_TRAFFIC_LIGHTS] = {
                { 222, 70, 52, 255 },
                { 72, 191, 139, 255 },
                { 235, 223, 188, 255 },
            };
            for (int i = 0; i < tr->vessel_count && i < WATERFRONT_TRAFFIC_ALL; ++i) {
                if (tr->hidden[i]) {
                    continue;
                }
                float s = i >= 3 ? 0.32f : 0.18f;
                for (int l = 0; l < WATERFRONT_TRAFFIC_LIGHTS; ++l) {
                    Transform3D t = { .position = tr->vessels[i].lights[l], .scale = { s, s, s } };
                    if (!gpu_sdl_batch_add(
                            batch, MESH_UNIT_CUBE, TEX_WHITE, true, t, nav_colors[l], true)) {
                        return false;
                    }
                }
            }
        }
        if (tr->lift && scene->lift_span) {
            if (!gpu_sdl_batch_add(
                    batch, MESH_LIFT_SPAN, TEX_WHITE, true, tr->lift_pose, WHITE_COLOR, false)) {
                return false;
            }
        }
        // Traffic wake planes only enter the main post-water pass (excluded from
        // shadow/reflection).
        if (post_water_phase) {
            for (int i = 0; i < tr->wake_count && i < WATERFRONT_TRAFFIC_WAKE_CAPACITY; ++i) {
                if (!gpu_sdl_batch_add(batch, MESH_UNIT_PLANE, TEX_WHITE, true, tr->wakes[i].pose,
                        tr->wakes[i].color, true)) {
                    return false;
                }
            }
        }
    }

    // 4. Gulls grouped by part.
    BoatColor gull_color = {
        (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.unlit.x * 255.0f)),
        (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.unlit.y * 255.0f)),
        (uint8_t)fminf(255.0f, fmaxf(0.0f, frame->lighting.unlit.z * 255.0f)),
        255,
    };
    for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part) {
        for (int i = 0; i < frame->gull_count && i < WATERFRONT_HARBOR_GULLS; ++i) {
            if (!gpu_sdl_batch_add(batch, MESH_GULL_BASE + (uint32_t)part, TEX_WHITE, true,
                    frame->gulls[i][part], gull_color, true)) {
                return false;
            }
        }
    }

    // 5. Street lamps and cars (poles/bodies cast shadows; lenses in main & reflection).
    for (int i = 0; i < frame->lamp_count && i < WATERFRONT_MAX_LAMPS; ++i) {
        const WaterfrontLampState *lamp = &frame->lamps[i];
        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, lamp->pole,
                (BoatColor) { 58, 66, 79, 255 }, false)) {
            return false;
        }
        if (!shadow_pass
            && !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
                (Transform3D) { .position = lamp->lens, .scale = { 0.85f, 0.38f, 0.85f } },
                LAMP_LENS_COLOR, true)) {
            return false;
        }
    }
    if (!frame->player_active && !frame->boating_basin && !frame->map_only) {
        for (int i = 0; i < WATERFRONT_CAR_COUNT; ++i) {
            const WaterfrontCarState *car = &frame->cars[i];
            if (car->body.scale.x <= 0.0f) {
                continue;
            }
            if (!gpu_sdl_batch_add(
                    batch, MESH_UNIT_CUBE, TEX_WHITE, true, car->body, car->color, false)
                || !gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, car->cabin,
                    (BoatColor) { 49, 65, 81, 255 }, false)) {
                return false;
            }
            if (!shadow_pass) {
                for (int end = 0; end < 2; ++end) {
                    for (int side = 0; side < 2; ++side) {
                        Transform3D lt = {
                            .position = car->lenses[end][side],
                            .scale = { 0.48f, 0.34f, 0.48f },
                        };
                        if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true, lt,
                                end ? HEADLIGHT_LENS_COLOR : TAILLIGHT_LENS_COLOR, true)) {
                            return false;
                        }
                    }
                }
            }
        }
    }

    // 6. Player, rival, and ghost boats (ghost only in main post-water pass).
    if (frame->player_active) {
        const WaterfrontPlayerState *p = &frame->player;
        if (!frame->hide_player) {
            if (!batch_add_boat(batch, GPU_SDL_PASS_STANDARD, p->hull, p->cabin, p->engine, p->skin,
                    MESH_PLAYER_FLAG, scene->player_flag->index_count > 0, p->particles,
                    p->particle_count, WHITE_COLOR, false)) {
                return false;
            }
        } else {
            for (int i = 0; i < p->particle_count; ++i) {
                if (!gpu_sdl_batch_add(batch, MESH_UNIT_CUBE, TEX_WHITE, true,
                        p->particles[i].transform, p->particles[i].color, false)) {
                    return false;
                }
            }
        }
        for (int i = 0; i < frame->rival_count && i < WATERFRONT_RIVALS; ++i) {
            const WaterfrontRivalState *r = &frame->rivals[i];
            if (!batch_add_boat(batch, GPU_SDL_PASS_STANDARD, r->hull, r->cabin, r->engine, r->skin,
                    MESH_RIVAL_FLAG_BASE + (uint32_t)i, scene->rival_flags[i]->index_count > 0,
                    r->particles, r->particle_count, WHITE_COLOR, false)) {
                return false;
            }
        }
    }

    // 7. Crane & crane lights (after life in main pass, matching renderer_gpu.c).
    if (!frame->boating_basin && scene->has_scenery) {
        if (scene->crane
            && !gpu_sdl_batch_add_matrix_pass(batch, MESH_CRANE, TEX_WHITE, false,
                GPU_SDL_PASS_STANDARD, identity, WHITE_COLOR, false)) {
            return false;
        }
        if (post_water_phase && scene->river_scenery) {
            static const BoatVec3 crane_lens_pos[3] = {
                { -42.0f, 75.0f, -5.0f },
                { 5.0f, 75.0f, -5.0f },
                { 40.0f, 75.0f, -5.0f },
            };
            static const BoatColor crane_lens_col[3] = {
                { 255, 114, 62, 255 },
                { 122, 145, 255, 255 },
                { 255, 86, 44, 255 },
            };
            for (int i = 0; i < 3; ++i) {
                Transform3D t = {
                    .position = gpu_sdl_scene_crane_point(
                        crane_lens_pos[i].x, crane_lens_pos[i].y, crane_lens_pos[i].z),
                    .scale = { i == 1 ? 0.95f : 1.15f, 0.4f, 0.65f },
                };
                if (!gpu_sdl_batch_add(
                        batch, MESH_UNIT_CUBE, TEX_WHITE, true, t, crane_lens_col[i], true)) {
                    return false;
                }
            }
        }
    }

    // 8. Ghost boat and optional work-harbour props mesh (main post-water pass only).
    if (post_water_phase && frame->ghost_opacity > 0.0f) {
        if (!batch_add_boat(batch, GPU_SDL_PASS_GHOST, frame->ghost_hull, frame->ghost_cabin,
                frame->ghost_engine, frame->ghost_skin, MESH_GHOST_FLAG,
                scene->ghost_flag->index_count > 0, NULL, 0, WHITE_COLOR, true)) {
            return false;
        }
    }
    if (post_water_phase && scene->props_mesh && scene->props_mesh->index_count > 0) {
        // The caller has lit these colours; undo the gain an HDR target gives unlit surfaces.
        float gain
            = gpu_sdl_scene_hdr_active(scene) ? 1.0f + 0.35f * frame->lighting.window_light : 1.0f;
        uint8_t level = (uint8_t)(255.0f / gain + 0.5f);
        BoatColor tint = { level, level, level, 255 };
        if (!gpu_sdl_batch_add_matrix(batch, MESH_PROPS, TEX_WHITE, true, identity, tint, true)) {
            return false;
        }
    }
    return true;
}

static bool ensure_instance_storage(GpuSdlDevice *dev, SDL_GPUBuffer **buf, uint32_t *buf_bytes,
    SDL_GPUTransferBuffer **tb, uint32_t *tb_bytes, uint32_t bytes)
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
    if (bytes > *tb_bytes) {
        uint32_t cap = *tb_bytes ? *tb_bytes : 16384u;
        while (cap < bytes) {
            if (cap > UINT32_MAX / 2u) {
                cap = bytes;
                break;
            }
            cap *= 2u;
        }
        SDL_GPUTransferBufferCreateInfo tinfo
            = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = cap };
        SDL_GPUTransferBuffer *nt = SDL_CreateGPUTransferBuffer(dev->gpu, &tinfo);
        if (!nt) {
            gpu_sdl_device_set_error(dev, "create instance transfer buffer");
            return false;
        }
        if (*tb) {
            SDL_ReleaseGPUTransferBuffer(dev->gpu, *tb);
        }
        *tb = nt;
        *tb_bytes = cap;
    }
    return true;
}

static bool upload_combined_instances(GpuSdlScene *scene, SDL_GPUCopyPass *copy,
    const GpuSdlInstanceBatch *const batches[4], uint32_t out_offsets[4])
{
    uint64_t total_inst = 0;
    for (int i = 0; i < 4; ++i) {
        out_offsets[i] = (uint32_t)total_inst;
        total_inst += batches[i] ? batches[i]->instance_count : 0u;
    }
    if (total_inst == 0) {
        return true;
    }
    uint64_t bytes64 = total_inst * sizeof(GpuSdlInstance);
    if (bytes64 > UINT32_MAX
        || !ensure_instance_storage(scene->device, &scene->instance_buffer,
            &scene->instance_buffer_bytes, &scene->instance_transfer,
            &scene->instance_transfer_bytes, (uint32_t)bytes64)) {
        return false;
    }
    uint32_t bytes = (uint32_t)bytes64;
    uint8_t *mapped = SDL_MapGPUTransferBuffer(scene->device->gpu, scene->instance_transfer, true);
    if (!mapped) {
        gpu_sdl_device_set_error(scene->device, "map combined instance transfer buffer");
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (batches[i] && batches[i]->instance_count > 0) {
            memcpy(mapped + (size_t)out_offsets[i] * sizeof(GpuSdlInstance), batches[i]->instances,
                (size_t)batches[i]->instance_count * sizeof(GpuSdlInstance));
        }
    }
    SDL_UnmapGPUTransferBuffer(scene->device->gpu, scene->instance_transfer);
    SDL_UploadToGPUBuffer(copy,
        &(SDL_GPUTransferBufferLocation) {
            .transfer_buffer = scene->instance_transfer, .offset = 0 },
        &(SDL_GPUBufferRegion) { .buffer = scene->instance_buffer, .offset = 0, .size = bytes },
        true);
    return true;
}

bool gpu_sdl_scene_prepare_and_upload_frame(GpuSdlScene *scene, SDL_GPUCommandBuffer *cmd,
    const WaterfrontSceneFrame *frame, const Mesh3D *water_mesh, BoatMat4 vp, BoatMat4 refl_vp,
    BoatMat4 near_light_vp, bool reflections_active, bool shadows_active, bool has_object_wakes,
    uint32_t out_batch_offsets[4], GpuSdlSceneStats *stats)
{
    GpuSdlDevice *dev = scene->device;
    SDL_GPUTransferBuffer *transient[BOAT_SCENE_BERTHS + WATERFRONT_RIVALS + 16];
    int transient_count = 0;
    const int transient_cap = (int)(sizeof(transient) / sizeof(transient[0]));

    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        gpu_sdl_device_set_error(dev, "begin scene copy pass");
        return false;
    }

    bool copy_ok = true;
    if (!frame->boating_basin && (!frame->map_only || frame->harbor.berth_count > 0)) {
        copy_ok = sync_harbor_custom_models(
            scene, copy, &frame->harbor, transient, &transient_count, transient_cap);
    }
    if (copy_ok && frame->player_active && !frame->hide_player) {
        copy_ok = upload_flag_in_copy_pass(scene, copy, scene->player_flag, &frame->player.flag,
            frame->player.skin, transient, &transient_count, transient_cap);
    }
    for (int i = 0;
        copy_ok && frame->player_active && i < frame->rival_count && i < WATERFRONT_RIVALS; ++i) {
        copy_ok
            = upload_flag_in_copy_pass(scene, copy, scene->rival_flags[i], &frame->rivals[i].flag,
                frame->rivals[i].skin, transient, &transient_count, transient_cap);
    }
    if (copy_ok && frame->ghost_opacity > 0.0f) {
        copy_ok = upload_flag_in_copy_pass(scene, copy, scene->ghost_flag, &frame->ghost_flag,
            frame->ghost_skin, transient, &transient_count, transient_cap);
    }
    if (copy_ok && water_mesh && water_mesh->triangle_count > 0) {
        GpuSdlPackedMesh packed_water = { 0 };
        copy_ok = gpu_sdl_pack_mesh3d(water_mesh, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed_water);
        if (copy_ok) {
            SDL_GPUTransferBuffer *tb = NULL;
            copy_ok = transient_count < transient_cap
                && gpu_sdl_mesh_upload_in_copy_pass(
                    dev, copy, scene->water_mesh, &packed_water, &tb);
            gpu_sdl_packed_mesh_free(&packed_water);
            if (copy_ok && tb) {
                transient[transient_count++] = tb;
            }
        }
    } else if (scene->water_mesh) {
        scene->water_mesh->index_count = 0;
        scene->water_mesh->vertex_count = 0;
    }
    if (copy_ok && scene->pending_props && scene->pending_props->triangle_count > 0) {
        GpuSdlPackedMesh packed_props = { 0 };
        copy_ok = gpu_sdl_pack_mesh3d(
            scene->pending_props, NULL, 0, GPU_SDL_NORMAL_FLAT, &packed_props);
        if (copy_ok) {
            SDL_GPUTransferBuffer *tb = NULL;
            copy_ok = transient_count < transient_cap
                && gpu_sdl_mesh_upload_in_copy_pass(
                    dev, copy, scene->props_mesh, &packed_props, &tb);
            gpu_sdl_packed_mesh_free(&packed_props);
            if (copy_ok && tb) {
                transient[transient_count++] = tb;
            }
        }
    } else if (scene->props_mesh) {
        scene->props_mesh->index_count = 0;
        scene->props_mesh->vertex_count = 0;
    }

    if (copy_ok && scene->light_clusters_active && scene->light_rows > 0) {
        SDL_GPUTransferBuffer *ltb = NULL;
        copy_ok = transient_count < transient_cap
            && gpu_sdl_texture_upload_rgba32f_rows_in_copy_pass(
                dev, copy, scene->light_clusters_tex, scene->light_texels, scene->light_rows, &ltb);
        if (copy_ok && ltb) {
            transient[transient_count++] = ltb;
        }
    }

    if (copy_ok && scene->wake_stamp && has_object_wakes) {
        SDL_GPUTransferBuffer *rtb = NULL;
        SDL_GPUTransferBuffer *qtb = NULL;
        copy_ok = (transient_count + 2 <= transient_cap)
            && gpu_sdl_wake_stamp_upload_in_copy_pass(scene->wake_stamp, copy, &rtb, &qtb);
        if (copy_ok && rtb) {
            transient[transient_count++] = rtb;
        }
        if (copy_ok && qtb) {
            transient[transient_count++] = qtb;
        }
    }

    if (copy_ok) {
        copy_ok
            = build_scene_batch(scene, &scene->opaque_batch, frame, vp, SCENE_PHASE_OPAQUE, stats)
            && build_scene_batch(
                scene, &scene->post_water_batch, frame, vp, SCENE_PHASE_POST_WATER, NULL);
    }
    if (copy_ok && reflections_active) {
        copy_ok = build_scene_batch(
            scene, &scene->reflection_batch, frame, refl_vp, SCENE_PHASE_REFLECTION, NULL);
    } else {
        gpu_sdl_batch_reset(&scene->reflection_batch);
    }
    if (copy_ok && shadows_active) {
        copy_ok = build_scene_batch(
            scene, &scene->shadow_batch, frame, near_light_vp, SCENE_PHASE_SHADOW, NULL);
    } else {
        gpu_sdl_batch_reset(&scene->shadow_batch);
    }

    if (copy_ok) {
        const GpuSdlInstanceBatch *batches[4] = {
            &scene->opaque_batch,
            &scene->post_water_batch,
            &scene->reflection_batch,
            &scene->shadow_batch,
        };
        copy_ok = upload_combined_instances(scene, copy, batches, out_batch_offsets);
    }

    SDL_EndGPUCopyPass(copy);
    for (int i = 0; i < transient_count; ++i) {
        SDL_ReleaseGPUTransferBuffer(dev->gpu, transient[i]);
    }
    return copy_ok;
}
