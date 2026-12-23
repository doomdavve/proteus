// Detail levels and window streaming of the static map (render/waterfront_detail.h): thresholds,
// hysteresis, and that both window levels hold the same glass area.
#include "core/boat_math.h"
#include "core/waterfront_outer.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_detail.h"
#include "scenery/boat_scenery.h"

#include <math.h>
#include <stdio.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static int check_levels(void)
{
    BoatMapTiles tiles
        = { .tile_size = 1024.0f, .origin = { -1024.0f, 0.0f }, .columns = 2, .rows = 1 };
    WaterfrontDetailGrid grid = waterfront_detail_grid(&tiles);
    CHECK(grid.columns == 4 && grid.rows == 2 && grid.cell == 512.0f);
    CHECK(waterfront_detail_cells(&grid) == 8);
    CHECK(waterfront_detail_cell_of(&grid, (BoatVec3) { -1000.0f, 0.0f, 600.0f }) == 4);
    CHECK(waterfront_detail_cell_of(&grid, (BoatVec3) { 9000.0f, 0.0f, -9000.0f }) == 3);
    CHECK(waterfront_detail_distance(&grid, 0, (BoatVec3) { -800.0f, 50.0f, 100.0f }) == 0.0f);

    // Cell 0 ends at x = -512. A 90 degree view 200 pixels high puts the threshold at 400 m.
    const float fov = 90.0f * BOAT_DEG2RAD;
    static const struct {
        float distance;
        float height;
        unsigned char far;
    } STEPS[] = {
        { 395.0f, 200.0f, 0 },
        { 425.0f, 200.0f, 0 }, // Inside the band: keeps the level it had.
        { 440.0f, 200.0f, 1 },
        { 395.0f, 200.0f, 1 },
        { 375.0f, 200.0f, 1 },
        { 360.0f, 200.0f, 0 },
        { 440.0f, 400.0f, 0 }, // Twice the pixels see twice as far.
        { 870.0f, 400.0f, 1 },
    };
    unsigned char far[8] = { 0 };
    for (size_t i = 0; i < sizeof(STEPS) / sizeof(STEPS[0]); ++i) {
        BoatVec3 anchor = { -512.0f + STEPS[i].distance, 900.0f, 256.0f };
        size_t count = waterfront_detail_select(&grid, far, anchor, fov, STEPS[i].height);
        CHECK(far[0] == STEPS[i].far);
        size_t sum = 0;
        for (size_t c = 0; c < 8; ++c) {
            sum += far[c];
        }
        CHECK(sum == count);
    }
    return 0;
}

typedef struct {
    size_t faces;
    float area;
    bool lit;
} FaceTotals;

static void total_face(const BuildingWindowFace *face, uint32_t seed, unsigned profile, void *user)
{
    (void)seed;
    (void)profile;
    FaceTotals *totals = user;
    BoatVec3 side = boat_vec3_sub(face->corners[1], face->corners[0]);
    BoatVec3 base = boat_vec3_sub(face->corners[3], face->corners[0]);
    totals->area += boat_vec3_len(boat_vec3_cross(side, base));
    totals->lit |= face->color.a > 0;
    ++totals->faces;
}

// No shipped map keeps an unmigrated building, so this is a wall of its own: 30 m by 20 m.
static int check_wall_windows(void)
{
    BoatVec3 vertices[] = { { 0.0f, 4.0f, 0.0f }, { 30.0f, 24.0f, 0.0f }, { 30.0f, 4.0f, 0.0f } };
    Triangle3D triangle = { { 0, 1, 2 }, { 166, 173, 195, 255 } };
    Mesh3D mesh = { vertices, &triangle, 1 };
    BoatMapDescription map = { .mesh = &mesh, .bridge_first_triangle = 1 };
    FaceTotals near = { 0 };
    FaceTotals far = { 0 };
    waterfront_wall_windows(&map, 0, false, total_face, &near);
    waterfront_wall_windows(&map, 0, true, total_face, &far);
    CHECK(near.faces == 7 * 6 && far.faces == 4 * 3);
    CHECK(fabsf(near.area - far.area) < 0.01f * near.area);
    return 0;
}

static int check_window_field(const BoatMapDescription *map, const BoatMapTiles *tiles)
{
    WaterfrontDetailGrid grid = waterfront_detail_grid(tiles);
    WaterfrontWindowField field;
    CHECK(waterfront_window_field_init(&field, map, &grid));
    CHECK(field.map == map && field.facade_count > 0);
    size_t cells = waterfront_detail_cells(&grid);
    CHECK(field.cell_start[cells] == field.facade_count);

    size_t count = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(map, &count);
    size_t cell = 0;
    while (field.cell_start[cell] == field.cell_start[cell + 1]) {
        ++cell;
    }
    float low_x = grid.origin.x + (float)(cell % (size_t)grid.columns) * grid.cell;
    float mid_z = grid.origin.y + ((float)(cell / (size_t)grid.columns) + 0.5f) * grid.cell;
    static const struct {
        float distance;
        bool ready, always;
        WaterfrontWindowChange change;
    } STEPS[] = {
        { 520.0f, false, false, WATERFRONT_WINDOWS_EXPAND },
        { 535.0f, false, false, WATERFRONT_WINDOWS_KEEP },
        { 535.0f, false, true, WATERFRONT_WINDOWS_EXPAND },
        { 850.0f, true, false, WATERFRONT_WINDOWS_KEEP },
        { 870.0f, true, false, WATERFRONT_WINDOWS_RELEASE },
        { 870.0f, true, true, WATERFRONT_WINDOWS_KEEP },
    };
    for (size_t i = 0; i < sizeof(STEPS) / sizeof(STEPS[0]); ++i) {
        field.ready[cell] = STEPS[i].ready;
        CHECK(waterfront_window_field_change(&field, cell,
                  (BoatVec3) { low_x - STEPS[i].distance, 0.0f, mid_z }, STEPS[i].always)
            == STEPS[i].change);
    }

    size_t panes = 0;
    for (unsigned k = field.cell_start[cell]; k < field.cell_start[cell + 1]; ++k) {
        panes += building_window_count(&facades[field.cell_facades[k]]);
    }
    FaceTotals pane_faces = { 0 };
    waterfront_window_field_cell(&field, cell, total_face, &pane_faces);
    CHECK(pane_faces.faces >= panes && pane_faces.faces <= panes * BUILDING_WINDOW_FACES_MAX);
    CHECK(pane_faces.lit);

    // Relief starts 40 m from a wall and stays until 60 m.
    unsigned facade = field.cell_facades[field.cell_start[cell]];
    BuildingWall wall;
    CHECK(building_wall(map->mesh, &facades[facade], &wall));
    BoatVec3 middle = boat_vec3_scale(boat_vec3_add(wall.origin, wall.end), 0.5f);
    static const struct {
        float distance;
        unsigned char marked;
    } WALK[] = { { 45.0f, 0 }, { 39.0f, 1 }, { 58.0f, 1 }, { 62.0f, 0 }, { 45.0f, 0 } };
    for (size_t i = 0; i < sizeof(WALK) / sizeof(WALK[0]); ++i) {
        BoatVec3 anchor = boat_vec3_add(middle, boat_vec3_scale(wall.normal, WALK[i].distance));
        waterfront_window_field_select_reveals(&field, anchor);
        CHECK(field.reveal[facade] == WALK[i].marked);
        CHECK(!waterfront_window_field_select_reveals(&field, anchor));
        FaceTotals relief = { 0 };
        waterfront_window_field_reveals(&field, total_face, &relief);
        CHECK(!relief.lit && (!WALK[i].marked || relief.faces > 0));
    }
    // Far away every mark goes, including those of cells out of reach.
    waterfront_window_field_select_reveals(&field, (BoatVec3) { 1e6f, 0.0f, 1e6f });
    for (size_t i = 0; i < field.facade_count; ++i) {
        CHECK(!field.reveal[i]);
    }
    waterfront_window_field_destroy(&field);
    return 0;
}

int main(void)
{
    if (check_levels() || check_wall_windows()) {
        return 1;
    }
    WaterfrontScenery outer = { 0 };
    CHECK(boat_scenery_load_all(PROTEUS_SOURCE_DIR "/assets/"));
    CHECK(waterfront_scenery_init(&outer, &waterfront_outer_map));
    CHECK(check_window_field(outer.full, &outer.tiles) == 0);
    waterfront_scenery_destroy(&outer);
    puts("waterfront_detail=ok");
    return 0;
}
