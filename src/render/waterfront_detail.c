#include "render/waterfront_detail.h"

#include "core/boat_math.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_scene.h"
#include "scenery/boat_scenery.h"

#include <math.h>
#include <stdlib.h>

static const float WINDOW_SPACING = 4.0f; // Column spacing of the generic windows, metres.
static const float LEVEL_BAND = 0.08f;
static const float REVEAL_MARGIN = 20.0f; // A marked facade keeps its relief this much farther.
// Half the longest wall that a cell's facade list can hold, metres: a facade belongs to the cell of
// its wall's middle.
static const float REVEAL_REACH = 150.0f;

WaterfrontDetailGrid waterfront_detail_grid(const BoatMapTiles *tiles)
{
    if (tiles->columns <= 0 || tiles->rows <= 0 || tiles->tile_size <= 0.0f) {
        return (WaterfrontDetailGrid) { .cell = WATERFRONT_DETAIL_CELL, .columns = 1, .rows = 1 };
    }
    int factor = (int)fmaxf(1.0f, ceilf(tiles->tile_size / WATERFRONT_DETAIL_CELL));
    return (WaterfrontDetailGrid) {
        .origin = tiles->origin,
        .cell = tiles->tile_size / (float)factor,
        .columns = tiles->columns * factor,
        .rows = tiles->rows * factor,
    };
}

size_t waterfront_detail_cells(const WaterfrontDetailGrid *grid)
{
    return (size_t)grid->columns * (size_t)grid->rows;
}

size_t waterfront_detail_cell_of(const WaterfrontDetailGrid *grid, BoatVec3 point)
{
    int x = (int)floorf((point.x - grid->origin.x) / grid->cell);
    int z = (int)floorf((point.z - grid->origin.y) / grid->cell);
    x = x < 0 ? 0 : x >= grid->columns ? grid->columns - 1 : x;
    z = z < 0 ? 0 : z >= grid->rows ? grid->rows - 1 : z;
    return (size_t)z * (size_t)grid->columns + (size_t)x;
}

float waterfront_detail_distance(const WaterfrontDetailGrid *grid, size_t cell, BoatVec3 anchor)
{
    float low_x = grid->origin.x + (float)(cell % (size_t)grid->columns) * grid->cell;
    float low_z = grid->origin.y + (float)(cell / (size_t)grid->columns) * grid->cell;
    float dx = fmaxf(fmaxf(low_x - anchor.x, anchor.x - low_x - grid->cell), 0.0f);
    float dz = fmaxf(fmaxf(low_z - anchor.z, anchor.z - low_z - grid->cell), 0.0f);
    return sqrtf(dx * dx + dz * dz);
}

size_t waterfront_detail_select(const WaterfrontDetailGrid *grid, unsigned char *far,
    BoatVec3 anchor, float vertical_fov, float view_height)
{
    float threshold = WINDOW_SPACING * view_height / (2.0f * tanf(vertical_fov * 0.5f));
    float enter = threshold * (1.0f + LEVEL_BAND);
    float leave = threshold * (1.0f - LEVEL_BAND);
    size_t count = 0;
    for (size_t cell = 0; cell < waterfront_detail_cells(grid); ++cell) {
        float distance = waterfront_detail_distance(grid, cell, anchor);
        far[cell] = far[cell] ? distance > leave : distance > enter;
        count += far[cell];
    }
    return count;
}

WaterfrontCellChange waterfront_cell_change(
    WaterfrontCellState state, float distance, float near, float prefetch)
{
    if (state != WATERFRONT_CELL_EMPTY && distance > 2.0f * near) {
        return WATERFRONT_CELL_RELEASE;
    }
    if (state == WATERFRONT_CELL_READY) {
        return WATERFRONT_CELL_KEEP;
    }
    if (distance <= near) {
        return WATERFRONT_CELL_EXPAND;
    }
    return state == WATERFRONT_CELL_STREAMING || distance <= near + prefetch
        ? WATERFRONT_CELL_PREPARE
        : WATERFRONT_CELL_KEEP;
}

typedef struct {
    BoatVec3 low, high;
    float area;
    int r, g, b, count;
    uint32_t seed; // The first window's: the block lights as one window.
} WindowBlock;

static void block_add(WindowBlock *block, const BuildingWindowFace *face, float area, uint32_t seed)
{
    BoatVec3 low = boat_vec3_min(face->corners[0], face->corners[2]);
    BoatVec3 high = boat_vec3_max(face->corners[0], face->corners[2]);
    block->low = block->count ? boat_vec3_min(block->low, low) : low;
    block->high = block->count ? boat_vec3_max(block->high, high) : high;
    block->area += area;
    block->r += face->color.r;
    block->g += face->color.g;
    block->b += face->color.b;
    if (!block->count) {
        block->seed = seed;
    }
    ++block->count;
}

static void block_emit(
    const WindowBlock *block, BoatVec3 along, WaterfrontWindowFaceFn fn, void *user)
{
    BoatVec3 center = boat_vec3_scale(boat_vec3_add(block->low, block->high), 0.5f);
    float side = sqrtf(block->area);
    BoatVec3 half = boat_vec3_scale(along, side * 0.5f);
    BoatVec3 p = boat_vec3_sub(center, half);
    BoatVec3 q = boat_vec3_add(center, half);
    p.y = q.y = center.y - side * 0.5f;
    BoatVec3 up = { 0.0f, side, 0.0f };
    BuildingWindowFace face = {
        { p, boat_vec3_add(p, up), boat_vec3_add(q, up), q },
        { (uint8_t)(block->r / block->count), (uint8_t)(block->g / block->count),
            (uint8_t)(block->b / block->count), 255 },
    };
    fn(&face, block->seed, BUILDING_PROFILE_RESIDENTIAL, user);
}

void waterfront_wall_windows(
    const BoatMapDescription *map, size_t triangle, bool far, WaterfrontWindowFaceFn fn, void *user)
{
    const unsigned char *roles = boat_scenery_roles(map);
    if (boat_map_is_bridge_triangle(map, triangle)
        || (roles && roles[triangle] != BOAT_SCENERY_ROLE_NONE)) {
        return; // A migrated building has its facade records instead.
    }
    const Triangle3D *t = &map->mesh->triangles[triangle];
    BoatVec3 a = map->mesh->vertices[t->vertices[0]];
    BoatVec3 c = map->mesh->vertices[t->vertices[1]];
    BoatVec3 b = map->mesh->vertices[t->vertices[2]];
    if (!waterfront_window_wall(t->color, a, c, b)) {
        return;
    }
    BoatVec3 edge = boat_vec3_sub(b, a);
    float length = boat_vec3_len(edge);
    if (length <= 1e-4f) {
        return;
    }
    BoatVec3 along = boat_vec3_scale(edge, 1.0f / length);
    BoatVec3 normal = { along.z, 0.0f, -along.x };
    int columns = 0;
    while (2.5f + (float)columns * WINDOW_SPACING < length - 1.5f) {
        ++columns;
    }
    int floors = 0;
    while (a.y + 2.5f + (float)floors * 3.2f < c.y - 1.0f) {
        ++floors;
    }
    int step = far ? 2 : 1;
    for (int first_floor = 0; first_floor < floors; first_floor += step) {
        for (int first_column = 0; first_column < columns; first_column += step) {
            WindowBlock block = { 0 };
            for (int i = 0; i < step * step; ++i) {
                int floor = first_floor + i / step;
                int column = first_column + i % step;
                if (floor >= floors || column >= columns) {
                    continue;
                }
                unsigned int seed = waterfront_window_seed(triangle, column, floor);
                float width = floor == 0 ? 2.2f : 1.5f;
                float height = floor == 0 ? 1.9f : 1.5f;
                BoatVec3 p = boat_vec3_add(
                    boat_vec3_add(a, boat_vec3_scale(along, 2.5f + (float)column * WINDOW_SPACING)),
                    boat_vec3_scale(normal, 0.035f));
                p.y = a.y + 1.5f + (float)floor * 3.2f;
                BoatVec3 q = boat_vec3_add(p, boat_vec3_scale(along, width));
                BoatVec3 up = { 0.0f, height, 0.0f };
                BuildingWindowFace face = {
                    { p, boat_vec3_add(p, up), boat_vec3_add(q, up), q },
                    waterfront_window_glass(seed),
                };
                face.color.a = 255;
                if (far) {
                    block_add(&block, &face, width * height, seed);
                } else {
                    fn(&face, seed, BUILDING_PROFILE_RESIDENTIAL, user);
                }
            }
            if (block.count) {
                block_emit(&block, along, fn, user);
            }
        }
    }
}

bool waterfront_window_field_init(
    WaterfrontWindowField *field, const BoatMapDescription *map, const WaterfrontDetailGrid *grid)
{
    *field = (WaterfrontWindowField) { .grid = *grid };
    size_t count = 0;
    size_t styles = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(map, &count);
    if (!facades || !boat_scenery_window_styles(map, &styles) || count == 0) {
        return true;
    }
    size_t cells = waterfront_detail_cells(grid);
    unsigned *cell_of = malloc(count * sizeof(*cell_of));
    unsigned *fill = calloc(cells, sizeof(*fill));
    field->cell_start = calloc(cells + 1, sizeof(*field->cell_start));
    field->cell_facades = malloc(count * sizeof(*field->cell_facades));
    field->cell_overhang = calloc(cells, sizeof(*field->cell_overhang));
    field->cell_reveals = calloc(cells, sizeof(*field->cell_reveals));
    field->state = calloc(cells, 1);
    field->reveal = calloc(count, 1);
    bool ok = cell_of && fill && field->cell_start && field->cell_facades && field->cell_overhang
        && field->cell_reveals && field->state && field->reveal;
    for (size_t i = 0; ok && i < count; ++i) {
        BuildingWall wall;
        ok = building_wall(map->mesh, &facades[i], &wall);
        if (ok) {
            BoatVec3 middle = boat_vec3_scale(boat_vec3_add(wall.origin, wall.end), 0.5f);
            cell_of[i] = (unsigned)waterfront_detail_cell_of(grid, middle);
            ++field->cell_start[cell_of[i] + 1];
            // A wall is a line, so an end is its farthest point from the square.
            float *overhang = &field->cell_overhang[cell_of[i]];
            *overhang = fmaxf(*overhang, waterfront_detail_distance(grid, cell_of[i], wall.origin));
            *overhang = fmaxf(*overhang, waterfront_detail_distance(grid, cell_of[i], wall.end));
        }
    }
    if (ok) {
        for (size_t c = 0; c < cells; ++c) {
            field->cell_start[c + 1] += field->cell_start[c];
        }
        for (size_t i = 0; i < count; ++i) {
            field->cell_facades[field->cell_start[cell_of[i]] + fill[cell_of[i]]++] = (unsigned)i;
        }
        field->map = map;
        field->facade_count = count;
    }
    free(cell_of);
    free(fill);
    if (!ok) {
        waterfront_window_field_destroy(field);
    }
    return ok;
}

void waterfront_window_field_destroy(WaterfrontWindowField *field)
{
    free(field->cell_start);
    free(field->cell_facades);
    free(field->cell_overhang);
    free(field->cell_reveals);
    free(field->state);
    free(field->reveal);
    *field = (WaterfrontWindowField) { 0 };
}

WaterfrontCellChange waterfront_window_field_change(
    const WaterfrontWindowField *field, size_t cell, BoatVec3 anchor, bool always)
{
    if (!field->map || field->cell_start[cell] == field->cell_start[cell + 1]) {
        return WATERFRONT_CELL_KEEP;
    }
    WaterfrontCellState state = (WaterfrontCellState)field->state[cell];
    if (always) {
        return state == WATERFRONT_CELL_READY ? WATERFRONT_CELL_KEEP : WATERFRONT_CELL_EXPAND;
    }
    float distance = fmaxf(
        0.0f, waterfront_detail_distance(&field->grid, cell, anchor) - field->cell_overhang[cell]);
    return waterfront_cell_change(
        state, distance, BUILDING_WINDOW_NEAR_RANGE, WATERFRONT_WINDOW_PREFETCH);
}

static float wall_distance(const BuildingWall *wall, BoatVec3 anchor)
{
    float ex = wall->end.x - wall->origin.x;
    float ez = wall->end.z - wall->origin.z;
    float t = ((anchor.x - wall->origin.x) * ex + (anchor.z - wall->origin.z) * ez)
        / (ex * ex + ez * ez);
    t = boat_clamp(t, 0.0f, 1.0f);
    return hypotf(anchor.x - (wall->origin.x + ex * t), anchor.z - (wall->origin.z + ez * t));
}

bool waterfront_window_field_select_reveals(WaterfrontWindowField *field, BoatVec3 anchor)
{
    if (!field->map) {
        return false;
    }
    size_t count = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(field->map, &count);
    const float reach = BUILDING_WINDOW_DEEP_RANGE + REVEAL_MARGIN + REVEAL_REACH;
    bool changed = false;
    for (size_t cell = 0; cell < waterfront_detail_cells(&field->grid); ++cell) {
        bool near = waterfront_detail_distance(&field->grid, cell, anchor) <= reach;
        if (!near && !field->cell_reveals[cell]) {
            continue; // Keeps the pass off the city's whole facade list.
        }
        for (unsigned k = field->cell_start[cell]; k < field->cell_start[cell + 1]; ++k) {
            unsigned i = field->cell_facades[k];
            BuildingWall wall;
            float distance
                = near && i < count && building_wall(field->map->mesh, &facades[i], &wall)
                ? wall_distance(&wall, anchor)
                : INFINITY;
            float range = BUILDING_WINDOW_DEEP_RANGE + (field->reveal[i] ? REVEAL_MARGIN : 0.0f);
            unsigned char marked = distance <= range;
            if (marked != field->reveal[i]) {
                field->reveal[i] = marked;
                field->cell_reveals[cell] += marked ? 1u : -1u;
                changed = true;
            }
        }
    }
    return changed;
}

typedef struct {
    WaterfrontWindowFaceFn fn;
    void *user;
    const BuildingWall *wall;
} FaceSink;

static void emit_pane(const BuildingWindow *window, void *user)
{
    const FaceSink *sink = user;
    BuildingWindowFace faces[BUILDING_WINDOW_FACES_MAX];
    BuildingWindow potential = *window;
    potential.occupied = true; // The lit share of every face; the shader applies the schedule.
    size_t count = building_window_faces(&potential, faces);
    for (size_t i = 0; i < count; ++i) {
        sink->fn(&faces[i], window->seed, window->profile, sink->user);
    }
}

static void emit_reveal(const BuildingWindow *window, void *user)
{
    const FaceSink *sink = user;
    BuildingWindowFace faces[BUILDING_WINDOW_REVEAL_MAX];
    size_t count = building_window_reveal(window, sink->wall, faces);
    for (size_t i = 0; i < count; ++i) {
        sink->fn(&faces[i], window->seed, window->profile, sink->user);
    }
}

static void emit_facade(const WaterfrontWindowField *field, size_t index, BuildingWindowFn emit,
    WaterfrontWindowFaceFn fn, void *user)
{
    size_t count = 0;
    size_t styles = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(field->map, &count);
    const BoatSceneryWindowStyle *style = boat_scenery_window_styles(field->map, &styles);
    BuildingWall wall;
    if (index < count && building_wall(field->map->mesh, &facades[index], &wall)) {
        FaceSink sink = { fn, user, &wall };
        building_windows(&facades[index], &style[facades[index].style], &wall, emit, &sink);
    }
}

size_t waterfront_window_field_pane_count(
    const WaterfrontWindowField *field, unsigned first, unsigned end)
{
    size_t count = 0;
    const BoatSceneryFacade *facades = boat_scenery_facades(field->map, &count);
    size_t windows = 0;
    for (unsigned k = first; k < end; ++k) {
        windows += building_window_count(&facades[field->cell_facades[k]]);
    }
    return windows * BUILDING_WINDOW_FACES_MAX;
}

void waterfront_window_field_panes(const WaterfrontWindowField *field, unsigned first, unsigned end,
    WaterfrontWindowFaceFn fn, void *user)
{
    for (unsigned k = first; k < end; ++k) {
        emit_facade(field, field->cell_facades[k], emit_pane, fn, user);
    }
}

void waterfront_window_field_reveals(
    const WaterfrontWindowField *field, WaterfrontWindowFaceFn fn, void *user)
{
    for (size_t i = 0; i < field->facade_count; ++i) {
        if (field->reveal[i]) {
            emit_facade(field, i, emit_reveal, fn, user);
        }
    }
}
