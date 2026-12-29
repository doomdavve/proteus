#include "render/waterfront.h"
#include "core/boat_math.h"
#include "core/waterfront_upstream.h"
#include "render/boat_water_mesh.h"
#include "render/waterfront_corner.h"
#include "scenery/boat_scenery.h"
#include "scenery/building_windows.h"

#include <math.h>

// The crane proxy is deliberately open. Beam dimensions are authored assumptions;
// overall placement and approximate height come from the retained OSM feature.
static BoatVec3 crane_point(float x, float y, float z)
{
    const float angle = 0.056f;
    return (BoatVec3) { x * cosf(angle) - z * sinf(angle), y, x * sinf(angle) + z * cosf(angle) };
}

static void beam(Renderer3D *r, BoatVec3 a, BoatVec3 b, float width, float depth)
{
    BoatVec3 direction = boat_vec3_norm(boat_vec3_sub(b, a));
    BoatVec3 reference
        = fabsf(direction.y) > 0.9f ? (BoatVec3) { 1, 0, 0 } : (BoatVec3) { 0, 1, 0 };
    BoatVec3 right
        = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(reference, direction)), width / 2);
    BoatVec3 up = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(direction, right)), depth / 2);
    BoatVec3 vertices[8];
    for (int i = 0; i < 8; ++i) {
        BoatVec3 center = i < 4 ? a : b;
        int corner = i % 4;
        vertices[i] = boat_vec3_add(center,
            boat_vec3_add(boat_vec3_scale(right, corner == 0 || corner == 3 ? -1 : 1),
                boat_vec3_scale(up, corner < 2 ? -1 : 1)));
    }
    const unsigned int indices[12][3] = {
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
    Triangle3D triangles[12];
    for (int i = 0; i < 12; ++i)
        triangles[i] = (Triangle3D) { { indices[i][0], indices[i][1], indices[i][2] },
            { 107, 67, 62, 255 } };
    Mesh3D mesh = { vertices, triangles, 12 };
    renderer3d_draw_mesh(r, &mesh, (Transform3D) { .scale = { 1, 1, 1 } });
}

// Each foot stands on the kit's ground; the gantry keeps its authored height.
static void crane(Renderer3D *r, const WaterfrontScenery *scenery)
{
    for (int side = -1; side <= 1; side += 2) {
        float x = (float)side, sill = 1.5f;
        for (int face = -1; face <= 1; face += 2) {
            float z = (float)face;
            BoatVec3 foot = crane_point(x * 49, 0, z * 5);
            foot.y = waterfront_scenery_ground(scenery, foot.x, foot.z);
            sill += foot.y * .5f;
            beam(r, foot, crane_point(x * 45, 73, z * 3), 3, 3);
        }
        beam(r, crane_point(x * 49, sill, -5), crane_point(x * 49, sill, 5), 4, 4);
        beam(r, crane_point(x * 47, 35, -4), crane_point(x * 47, 35, 4), 2, 2);
    }
    beam(r, crane_point(-55, 76, 0), crane_point(55, 76, 0), 8, 6);
    beam(r, crane_point(-15, 81, 0), crane_point(3, 81, 0), 8, 4);
    beam(r, crane_point(5, 75, 0), crane_point(5, 48, 0), .4f, .4f);
    beam(r, crane_point(2, 48, 0), crane_point(8, 48, 0), 1.5f, 1.5f);
}

static void glow_quad(
    Renderer3D *r, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatVec3 d, BoatColor color)
{
    BoatVec3 vertices[] = { a, b, c, d };
    Triangle3D triangles[] = { { { 0, 1, 2 }, color }, { { 0, 2, 3 }, color } };
    Mesh3D mesh = { vertices, triangles, 2 };
    renderer3d_draw_emissive_mesh(r, &mesh, (Transform3D) { .scale = { 1, 1, 1 } });
}

static void light_box(Renderer3D *r, BoatVec3 position, BoatVec3 scale, BoatColor color)
{
    const unsigned char texel = 0;
    BoatColor palette[256] = { 0 };
    palette[240] = color;
    Material3D material = { &texel, palette, 1, 1, 1, true };
    // Navigation and street lamps are emitters: keep their authored colour even while the
    // caller darkens the shared unlit tint for wakes and gulls. The GPU draws these cubes with
    // a white emitter colour, so this also preserves the accepted night readability.
    BoatVec3 tint = r->emissive_tint;
    r->emissive_tint = (BoatVec3) { 1, 1, 1 };
    renderer3d_draw_textured_box(
        r, (Transform3D) { .position = position, .scale = scale }, &material);
    r->emissive_tint = tint;
}

// Daytime glass, toward warm occupied rooms and darkened empty ones as the window light rises.
static BoatColor window_color(unsigned int seed, const WaterfrontLighting *lighting)
{
    return waterfront_window_tint(waterfront_window_glass(seed),
        building_window_lit(BUILDING_PROFILE_RESIDENTIAL, seed, waterfront_window_minute(lighting))
            ? 1.0f
            : 0.0f,
        lighting);
}

// Windows of the land triangles of one tile, in index order.
static void windows(Renderer3D *r, const BoatMapDescription *map, const unsigned int *triangles,
    size_t count, const WaterfrontLighting *lighting)
{
    // Each imported wall starts with a triangle a,c,b (two base vertices).
    // Derive inset windows from that edge, preserving arbitrary facade orientation.
    // Rows are measured from the wall's base, which is 3.5 m in the river.
    const Mesh3D *city = map->mesh;
    const unsigned char *roles = boat_scenery_roles(map);
    for (size_t k = 0; k < count; ++k) {
        size_t i = triangles[k];
        if (boat_map_is_bridge_triangle(map, i))
            continue;
        const Triangle3D *t = &city->triangles[i];
        if (roles && roles[i] != BOAT_SCENERY_ROLE_NONE)
            continue; // Migrated building: no generic windows on its walls.
        BoatVec3 a = city->vertices[t->vertices[0]];
        BoatVec3 c = city->vertices[t->vertices[1]];
        BoatVec3 b = city->vertices[t->vertices[2]];
        if (!waterfront_window_wall(t->color, a, c, b))
            continue;
        BoatVec3 edge = boat_vec3_sub(b, a);
        float length = boat_vec3_len(edge);
        BoatVec3 along = boat_vec3_scale(edge, 1 / length);
        BoatVec3 normal = { along.z, 0, -along.x };
        if (boat_vec3_dot(normal, boat_vec3_sub(r->camera.position, a)) <= 0
            || boat_vec3_dist(r->camera.position, a) > 430)
            continue;
        for (int floor = 0; a.y + 2.5f + floor * 3.2f < c.y - 1; ++floor) {
            for (int column = 0; 2.5f + column * 4 < length - 1.5f; ++column) {
                unsigned int seed = waterfront_window_seed(i, column, floor);
                BoatColor color = window_color(seed, lighting);
                BoatVec3 p
                    = boat_vec3_add(boat_vec3_add(a, boat_vec3_scale(along, 2.5f + column * 4)),
                        boat_vec3_scale(normal, .035f));
                p.y = a.y + 1.5f + floor * 3.2f;
                BoatVec3 q = boat_vec3_add(p, boat_vec3_scale(along, floor == 0 ? 2.2f : 1.5f));
                BoatVec3 up = { 0, floor == 0 ? 1.9f : 1.5f, 0 };
                glow_quad(r, p, boat_vec3_add(p, up), boat_vec3_add(q, up), q, color);
            }
        }
    }
}

typedef struct {
    Renderer3D *r;
    const WaterfrontLighting *lighting;
    const BuildingWall *wall;
    BoatVec3 eye;
} WindowDraw;

static void draw_face(const BuildingWindowFace *face, const WindowDraw *draw)
{
    glow_quad(draw->r, face->corners[0], face->corners[1], face->corners[2], face->corners[3],
        waterfront_window_tint(face->color, face->color.a / 255.0f, draw->lighting));
}

// A window: its pane and the reveal bands on it, and within the deep range its relief too, from
// the shared generator (scenery/building_windows.h) the GPU expands the same way.
static void draw_window(const BuildingWindow *w, void *user)
{
    const WindowDraw *draw = user;
    BuildingWindowFace faces[BUILDING_WINDOW_REVEAL_MAX];
    BuildingWindow lit = *w;
    lit.occupied
        = building_window_lit(w->profile, w->seed, waterfront_window_minute(draw->lighting));
    size_t n = building_window_faces(&lit, faces);
    for (size_t i = 0; i < n; ++i)
        draw_face(&faces[i], draw);
    float dx = draw->eye.x - w->corners[0].x, dz = draw->eye.z - w->corners[0].z;
    if (dx * dx + dz * dz <= BUILDING_WINDOW_DEEP_RANGE * BUILDING_WINDOW_DEEP_RANGE) {
        n = building_window_reveal(w, draw->wall, faces);
        for (size_t i = 0; i < n; ++i)
            draw_face(&faces[i], draw);
    }
}

// Windows of the migrated buildings (their facade records, scenery/building_windows.h) near the
// camera: each wall that faces it, in view and within the generator's near range, is expanded into
// quads drawn as the generic ones are. Beyond the range the CPU view draws no windows, as for the
// generic ones.
static void facade_windows(
    Renderer3D *r, const BoatMapDescription *map, const WaterfrontLighting *lighting)
{
    size_t count = 0, facade_count = 0, style_count = 0;
    const BoatSceneryBuilding *buildings = boat_scenery_buildings(map, &count);
    const BoatSceneryFacade *facades = boat_scenery_facades(map, &facade_count);
    const BoatSceneryWindowStyle *styles = boat_scenery_window_styles(map, &style_count);
    if (!buildings || !facades || !styles)
        return;
    const BoatVec3 eye = r->camera.position;
    const float range = BUILDING_WINDOW_NEAR_RANGE;
    for (size_t b = 0; b < count; ++b) {
        const BoatSceneryBuilding *building = &buildings[b];
        if (!building->facade_count)
            continue;
        // Horizontal distance from the camera to the building's box, then the frustum.
        float dx = fmaxf(fmaxf(building->min.x - eye.x, eye.x - building->max.x), 0);
        float dz = fmaxf(fmaxf(building->min.z - eye.z, eye.z - building->max.z), 0);
        if (dx * dx + dz * dz > range * range
            || !renderer3d_box_visible(r,
                boat_vec3_sub_value(building->min, BUILDING_WINDOW_MARGIN),
                boat_vec3_add_value(building->max, BUILDING_WINDOW_MARGIN)))
            continue;
        for (size_t f = 0; f < building->facade_count; ++f) {
            const BoatSceneryFacade *facade = &facades[building->facade_first + f];
            BuildingWall wall;
            if (!building_wall(map->mesh, facade, &wall)
                || boat_vec3_dot(wall.normal, boat_vec3_sub(eye, wall.origin)) <= 0
                || boat_vec3_dist(eye, wall.origin) > range)
                continue;
            const BoatSceneryWindowStyle *style = &styles[facade->style];
            WindowDraw draw = { r, lighting, &wall, eye };
            building_windows(facade, style, &wall, draw_window, &draw);
        }
    }
}

static void waterline_details(Renderer3D *r, const WaterfrontScenery *scenery)
{
    size_t count = scenery->count;
    const WaterfrontCornerBox *boxes = scenery->boxes;
    const unsigned int faces[][3]
        = { { 0, 2, 1 }, { 0, 3, 2 }, { 5, 7, 4 }, { 5, 6, 7 }, { 4, 3, 0 }, { 4, 7, 3 },
              { 1, 6, 5 }, { 1, 2, 6 }, { 3, 6, 2 }, { 3, 7, 6 }, { 4, 1, 5 }, { 4, 0, 1 } };
    for (size_t i = 0; i < count; ++i) {
        if (!boxes[i].waterline)
            continue;
        Triangle3D triangles[12];
        for (int f = 0; f < 12; ++f)
            triangles[f]
                = (Triangle3D) { { faces[f][0], faces[f][1], faces[f][2] }, boxes[i].color };
        Mesh3D mesh = { boxes[i].vertices, triangles, 12 };
        renderer3d_draw_mesh(r, &mesh, (Transform3D) { .scale = { 1, 1, 1 } });
    }
}

void waterfront_draw_traffic(Renderer3D *r, const WaterfrontTrafficFrame *frame)
{
    static const BoatVec3 vertices[]
        = { { -.5f, 0, -.5f }, { -.5f, 0, .5f }, { .5f, 0, .5f }, { .5f, 0, -.5f } };
    for (int i = 0; i < frame->wake_count; ++i) {
        const WaterfrontTrafficWake *wake = &frame->wakes[i];
        Triangle3D triangles[] = { { { 0, 1, 2 }, wake->color }, { { 0, 2, 3 }, wake->color } };
        Mesh3D mesh = { vertices, triangles, 2 };
        renderer3d_draw_emissive_mesh(r, &mesh, wake->pose);
    }
    const BoatColor colors[]
        = { { 222, 70, 52, 255 }, { 72, 191, 139, 255 }, { 235, 223, 188, 255 } };
    for (int i = 0; i < frame->vessel_count; ++i) {
        if (frame->hidden[i])
            continue;
        const WaterfrontVesselState *vessel = &frame->vessels[i];
        renderer3d_draw_mesh(r, waterfront_traffic_mesh_slot(frame->mesh[i]), vessel->pose);
        float size = i >= 3 ? .32f : .18f;
        for (int light = 0; light < WATERFRONT_TRAFFIC_LIGHTS; ++light)
            light_box(r, vessel->lights[light], (BoatVec3) { size, size, size }, colors[light]);
    }
    if (frame->lift)
        renderer3d_draw_mesh(r, waterfront_upstream_span_mesh(), frame->lift_pose);
}

bool waterfront_draw_harbor(
    Renderer3D *r, WaterfrontHarborModels *models, const WaterfrontHarborFrame *frame)
{
    WaterfrontHarborModels candidate;
    models->mirror_lettering = true;
    if (!waterfront_harbor_models_prepare(&candidate, models, frame))
        return false;
    waterfront_harbor_models_commit(models, &candidate);
    if (frame->modules_authored) {
        for (int i = 0; i < frame->module_count; ++i) {
            const WaterfrontModuleFrame *m = &frame->modules[i];
            if (m->kind == BOAT_SCENE_MODULE_GANGWAY)
                renderer3d_draw_box(r, m->pose, (BoatColor) { 154, 123, 84, 255 });
            else
                renderer3d_draw_box(r, m->pose, (BoatColor) { 154, 123, 84, 255 });
        }
    } else {
        renderer3d_draw_mesh(r, waterfront_harbor_quay_mesh(), frame->quay);
        renderer3d_draw_mesh(r, waterfront_harbor_pontoon_mesh(), frame->pontoon);
        renderer3d_draw_box(r, frame->gangway, (BoatColor) { 154, 123, 84, 255 });
    }
    if (!frame->omit_ferry)
        renderer3d_draw_mesh(r, waterfront_harbor_ferry_mesh(), frame->ferry);
    for (int i = 0; i < frame->berth_count; ++i)
        if (frame->visible[i])
            renderer3d_draw_mesh(
                r, waterfront_harbor_models_mesh(models, (unsigned)i), frame->boats[i]);
    for (int i = 0; i < frame->line_count; ++i)
        renderer3d_draw_box(r, frame->lines[i], (BoatColor) { 169, 153, 113, 255 });
    return true;
}

// The triangles of LIST outside every clearing, in order.
static void land(
    Renderer3D *r, const WaterfrontScenery *scenery, const unsigned int *list, size_t count)
{
    const Mesh3D *city = scenery->full->mesh;
    size_t first = 0;
    for (size_t i = 0; scenery->clearing_count > 0 && i < count; ++i) {
        const unsigned int *v = city->triangles[list[i]].vertices;
        bool held = false;
        for (int k = 0; k < scenery->clearing_count; ++k)
            held = held
                || waterfront_clearing_holds(&scenery->clearings[k], city->vertices[v[0]],
                    city->vertices[v[1]], city->vertices[v[2]]);
        if (!held)
            continue;
        if (i > first)
            renderer3d_draw_mesh_triangles(r, city, &list[first], i - first);
        first = i + 1;
    }
    if (count > first)
        renderer3d_draw_mesh_triangles(r, city, &list[first], count - first);
}

bool waterfront_draw_boating(Renderer3D *r, const WaterfrontScenery *scenery, BoatColor *pixels,
    int width, int height, View3D camera, bool omit_water, WaterfrontSquall squall,
    const WaterfrontLighting *lighting, double time)
{
    if (!scenery->ready || !scenery->map)
        return false;
    waterfront_sky_draw_at(pixels, width, height, camera, squall, lighting, time);
    if (!renderer3d_begin(
            r, pixels, width, height, camera, waterfront_lighting_light_direction(lighting)))
        return false;
    r->ambient = lighting->cpu_ambient;
    r->diffuse = lighting->cpu_direct;
    r->tint = lighting->cpu_tint;
    // Flat water first, then the land of each tile in view; land triangles keep their index
    // order within a tile. Windows below follow the same tiles. Window quads stand 3.5 cm
    // off their wall, so the test grows each tile's box by more than that.
    const BoatMapTiles *tiles = &scenery->tiles;
    const Mesh3D *city = scenery->full->mesh;
    if (scenery->map->ocean) {
        BoatHorizon storage;
        Mesh3D sea = boat_water_horizon(&storage, scenery->map);
        Transform3D identity = { .scale = { 1, 1, 1 } };
        if (omit_water) {
            // Match displaced water's level-surface shade at the seam.
            for (size_t i = 0; i < sea.triangle_count; ++i)
                storage.triangles[i].color = (BoatColor) { 42, 75, 98, 255 };
            BoatVec3 tint = r->emissive_tint;
            r->emissive_tint = lighting->water;
            renderer3d_draw_emissive_mesh(r, &sea, identity);
            r->emissive_tint = tint;
        } else {
            BoatVec3 tint = r->tint;
            r->tint = boat_vec3_mul(tint, lighting->water);
            renderer3d_draw_mesh(r, &sea, identity);
            r->tint = tint;
        }
    }
    if (!omit_water) {
        Mesh3D water = *city;
        water.triangle_count = tiles->water_count;
        const BoatMapDescription *surface = boat_water_render_map(scenery->map);
        if (surface != scenery->map)
            water = *surface->mesh;
        // Apply the frame water light once with the normal CPU ambient/direct/tint shading.
        // The same ordering is used by the basin's flat-water block.
        BoatVec3 tint = r->tint;
        r->tint = boat_vec3_mul(tint, lighting->water);
        renderer3d_draw_mesh(r, &water, (Transform3D) { .scale = { 1, 1, 1 } });
        r->tint = tint;
    }
    const BoatVec3 grow = { .1f, .1f, .1f };
    size_t count = boat_map_tiles_count(tiles);
    for (size_t t = 0; t < count; ++t) {
        const BoatMapTile *tile = &tiles->tiles[t];
        if (tile->land_count
            && renderer3d_box_visible(
                r, boat_vec3_sub(tile->land_min, grow), boat_vec3_add(tile->land_max, grow)))
            land(r, scenery, &tiles->land[tile->land_first], tile->land_count);
    }
    if (scenery->river) {
        static WaterfrontSceneFrame frame; // Large (hundreds of KB); drawing is single-threaded.
        waterfront_scene_evaluate(0, (BoatWater) { 0 }, &frame);
        renderer3d_draw_box(r, frame.bridge, frame.bridge_color);
    }
    waterline_details(r, scenery);
    for (size_t t = 0; t < count; ++t) {
        const BoatMapTile *tile = &tiles->tiles[t];
        if (tile->land_count
            && renderer3d_box_visible(
                r, boat_vec3_sub(tile->land_min, grow), boat_vec3_add(tile->land_max, grow)))
            windows(r, scenery->full, &tiles->land[tile->land_first], tile->land_count, lighting);
    }
    facade_windows(r, scenery->full, lighting);
    if (scenery->river)
        crane(r, scenery);
    return true;
}
