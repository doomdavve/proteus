#include "render/boat_minimap.h"
#include "core/boat_generated_world.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_outer.h"
#include "render/boat_glyph.h"
#include "render/boat_minimap_internal.h"
#include "scenery/boat_scenery.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TRIM BOAT_MINIMAP_TRIM
#define SUBSAMPLES 4

// Paper-chart colours, after INT 1 / S-52 day conventions, muted slightly for the game.
static const BoatColor paper = { 244, 241, 226, 255 }; // Deep water and label halos.
static const BoatColor shallow = { 160, 202, 224, 255 }; // Within NEAR_SHORE metres of land.
static const BoatColor offing = { 208, 228, 236, 255 }; // Within OFFING metres of land.
static const BoatColor land = { 228, 206, 148, 255 };
static const BoatColor built = { 200, 174, 122, 255 };
static const BoatColor coast = { 36, 38, 40, 255 };
static const BoatColor ink = { 30, 32, 36, 255 };
static const BoatColor magenta = { 172, 34, 132, 255 };
static const BoatColor pale_magenta = { 214, 140, 192, 255 };
#define PORT_RED { 200, 40, 40, 255 }
#define STARBOARD_GREEN { 32, 140, 72, 255 }
#define WHITE_MARK { 250, 250, 246, 255 }
#define BLACK_MARK { 36, 38, 40, 255 }
// Own ship: a high-visibility orange used by nothing else on the chart.
static const BoatColor own_ship_color = { 255, 112, 0, 255 };
static const BoatColor hull = { 150, 154, 160, 255 };
static const BoatColor hatch = { 204, 198, 184, 255 }; // Outside every map triangle.
#define NEAR_SHORE 50.0f
#define OFFING 150.0f

// Largest inner sizes, in scene pixels; the chart keeps the map's aspect inside them.
static const int max_size[BOAT_MINIMAP_MODES][2] = { { 0, 0 }, { 282, 120 }, { 0, 0 } };
#define CARTOON_CHART_HEIGHT 126 // The radio's caption fits below.
#define CARTOON_SEA 400.0f // Metres of open sea kept around a generated world's land.

// The crane origin's position (docs/adventure: origin_epsg4326) and the length of one minute
// there. The SWEREF 99 12 00 grid is within 0.1 degrees of true north here, so minutes are
// straight lines on the chart to well under a pixel.
#define ORIGIN_LATITUDE 57.6973921
#define ORIGIN_LONGITUDE 11.9089495
#define METRES_PER_LATITUDE_MINUTE 1856.2
#define METRES_PER_LONGITUDE_MINUTE 993.9
#define NAUTICAL_MILE 1852.0f

// Fixed waterfront features in the river's crane-origin map frame (east, north), shared by the
// river crop and the outer map; each chart label sits at the marker plus (label_dx, label_dy).
// Features outside a map's chart are left out.
typedef struct {
    const char *name;
    BoatVec2 map;
    int label_dx, label_dy;
} Landmark;

static const Landmark landmarks[] = {
    { "ERIKSBERG", { 0, 0 }, 0, -9 },
    { "NYA ALVSBORG", { -4177, -1314 }, 0, -9 },
    { "KARLATORNET", { 1811, 1385 }, -10, 8 }, // A3.5g: the outer map's upstream landmarks.
    { "LILLA BOMMEN", { 3495, 1765 }, 0, 8 },
};

// Bridge decks and their vertical clearance in metres: Älvsborgsbron (the river map's authored
// bridge above 40 m; OpenStreetMap's seamark:bridge:clearance_height) and Hisingsbron with its
// lift span down (A3.5g's axis; 12 m, 28 m lifted). The chart label sits at the deck's middle
// plus (label_dx, label_dy).
typedef struct {
    const char *name, *clearance;
    BoatVec2 ends[2];
    int label_dx, label_dy;
} Bridge;

static const Bridge bridges[] = {
    { "ALVSBORGSBRON", "VCL 45", { { -614, -197 }, { -261, -1261 } }, 35, 12 },
    { "HISINGSBRON", "VCL 12", { { 3382, 2144 }, { 3627, 1781 } }, -30, -3 },
};

// Channel marks as the outer dressing places them (OpenStreetMap seamarks, IALA A).
typedef struct {
    BoatVec2 map;
    BoatColor color;
    bool lit;
} ChartMark;

static const ChartMark chart_marks[] = {
    { { -4020, -1396 }, PORT_RED, true }, // Port lateral beacon.
    { { -3970, -1813 }, STARBOARD_GREEN, true }, // Starboard lateral beacon.
    { { -4673, -1963 }, STARBOARD_GREEN, true }, // Starboard lateral beacon.
    { { -3919, -3447 }, PORT_RED, true }, // Q R minor light, Långedrag.
    { { -4563, -1510 }, WHITE_MARK, true }, // No 30, VQ+LFl minor light.
    { { -1611, -1203 }, WHITE_MARK, true }, // Fl(2) minor light.
    { { -3708, -2773 }, BLACK_MARK, false }, // Polismästaren, isolated danger.
    { { -5267, -2935 }, WHITE_MARK, false }, // Skalskären, isolated danger.
    { { 2572, 728 }, WHITE_MARK, true }, // A3.5f upstream: Skeppsbron, Fl minor light.
    { { 2958, 1444 }, BLACK_MARK, false }, // Nr 7744, special-purpose beacon.
    { { 3123, 1529 }, BLACK_MARK, false }, // Nr 7743.
    { { 3471, 1888 }, WHITE_MARK, true }, // F minor light near Hisingsbron.
    { { 3703, 2143 }, BLACK_MARK, false }, // Nr 7746.
    { { 3915, 2190 }, BLACK_MARK, false }, // Nr 7745.
};

static BoatVec2 to_map(BoatVec2 position) { return (BoatVec2) { -position.x, position.y }; }

BoatVec2 boat_minimap_project_map(const BoatMinimapLayer *layer, BoatVec2 map)
{
    return (BoatVec2) { TRIM + (map.x - layer->north_west.x) * layer->scale,
        TRIM + (layer->north_west.y - map.y) * layer->scale };
}

static float cross(BoatVec2 o, BoatVec2 a, BoatVec2 b)
{
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

// Mark the samples of a COLUMNS x ROWS grid whose centres lie in triangle A, B, C.
static void fill_triangle(
    unsigned char *mask, int columns, int rows, BoatVec2 a, BoatVec2 b, BoatVec2 c)
{
    float area = cross(a, b, c);
    if (area == 0)
        return;
    int x0 = (int)fmaxf(0, floorf(fminf(a.x, fminf(b.x, c.x))));
    int x1 = (int)fminf((float)columns - 1, ceilf(fmaxf(a.x, fmaxf(b.x, c.x))));
    int y0 = (int)fmaxf(0, floorf(fminf(a.y, fminf(b.y, c.y))));
    int y1 = (int)fminf((float)rows - 1, ceilf(fmaxf(a.y, fmaxf(b.y, c.y))));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            BoatVec2 p = { (float)x + .5f, (float)y + .5f };
            float u = cross(b, c, p) * area, v = cross(c, a, p) * area, w = cross(a, b, p) * area;
            if (u >= 0 && v >= 0 && w >= 0)
                mask[(size_t)y * columns + x] = 1;
        }
}

static void destroy_layer(BoatMinimapLayer *layer)
{
    boat_image_free(&layer->base);
    boat_image_free(&layer->frame);
    free(layer->shade);
    *layer = (BoatMinimapLayer) { 0 };
}

// Two-pass chamfer distance, in samples, from every sample to the nearest one outside the mask.
static void shore_distance(const unsigned char *mask, float *distance, int columns, int rows)
{
    const float diagonal = 1.41421356f;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x) {
            size_t i = (size_t)y * columns + x;
            float d = mask[i] ? FLT_MAX : 0;
            if (d > 0) {
                if (x > 0)
                    d = fminf(d, distance[i - 1] + 1);
                if (y > 0) {
                    d = fminf(d, distance[i - columns] + 1);
                    if (x > 0)
                        d = fminf(d, distance[i - columns - 1] + diagonal);
                    if (x < columns - 1)
                        d = fminf(d, distance[i - columns + 1] + diagonal);
                }
            }
            distance[i] = d;
        }
    for (int y = rows - 1; y >= 0; --y)
        for (int x = columns - 1; x >= 0; --x) {
            size_t i = (size_t)y * columns + x;
            float d = distance[i];
            if (x < columns - 1)
                d = fminf(d, distance[i + 1] + 1);
            if (y < rows - 1) {
                d = fminf(d, distance[i + columns] + 1);
                if (x < columns - 1)
                    d = fminf(d, distance[i + columns + 1] + diagonal);
                if (x > 0)
                    d = fminf(d, distance[i + columns - 1] + diagonal);
            }
            distance[i] = d;
        }
}

// Roofs mark built-up land: flat, non-green triangles at least 4 m above the lowest land in
// their pixel, covering a quarter of it or more. Water, terrain, trees and walls do not count.
static void built_up(const BoatMinimapLayer *layer, const Mesh3D *mesh, const unsigned char *roles,
    size_t water_count, int width, int height, unsigned char *roof, float *lowest)
{
    for (int i = 0; i < width * height; ++i)
        lowest[i] = FLT_MAX;
    BoatVec2 v[3];
    float y[3];
    for (size_t i = water_count; i < mesh->triangle_count; ++i) {
        for (int k = 0; k < 3; ++k) {
            BoatVec3 vertex = mesh->vertices[mesh->triangles[i].vertices[k]];
            v[k] = (BoatVec2) { (vertex.x - layer->north_west.x) * layer->scale,
                (layer->north_west.y - vertex.z) * layer->scale };
            y[k] = vertex.y;
        }
        float low = fminf(y[0], fminf(y[1], y[2]));
        int x0 = (int)fmaxf(0, floorf(fminf(v[0].x, fminf(v[1].x, v[2].x))));
        int x1 = (int)fminf((float)width - 1, floorf(fmaxf(v[0].x, fmaxf(v[1].x, v[2].x))));
        int y0 = (int)fmaxf(0, floorf(fminf(v[0].y, fminf(v[1].y, v[2].y))));
        int y1 = (int)fminf((float)height - 1, floorf(fmaxf(v[0].y, fmaxf(v[1].y, v[2].y))));
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px)
                lowest[py * width + px] = fminf(lowest[py * width + px], low);
    }
    int columns = width * SUBSAMPLES, rows = height * SUBSAMPLES;
    float subsample = layer->scale * SUBSAMPLES;
    for (size_t i = water_count; i < mesh->triangle_count; ++i) {
        BoatColor color = mesh->triangles[i].color;
        if (color.g > color.r + 8 && color.g >= color.b)
            continue; // Trees and lawns.
        if (roles
            && (roles[i] == BOAT_SCENERY_ROLE_BALCONY || roles[i] == BOAT_SCENERY_ROLE_CANOPY
                || roles[i] == BOAT_SCENERY_ROLE_TRIM))
            continue; // Attached architecture would fatten the footprint it hangs from.
        BoatVec3 p[3];
        for (int k = 0; k < 3; ++k)
            p[k] = mesh->vertices[mesh->triangles[i].vertices[k]];
        BoatVec3 e1 = { p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z };
        BoatVec3 e2 = { p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z };
        BoatVec3 n
            = { e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x };
        float length = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
        if (length == 0 || fabsf(n.y) < .9f * length)
            continue;
        float cx = ((p[0].x + p[1].x + p[2].x) / 3 - layer->north_west.x) * layer->scale;
        float cy = (layer->north_west.y - (p[0].z + p[1].z + p[2].z) / 3) * layer->scale;
        if (cx < 0 || cy < 0 || cx >= width || cy >= height)
            continue;
        if ((p[0].y + p[1].y + p[2].y) / 3 < lowest[(int)cy * width + (int)cx] + 4)
            continue;
        for (int k = 0; k < 3; ++k)
            v[k] = (BoatVec2) { (p[k].x - layer->north_west.x) * subsample,
                (layer->north_west.y - p[k].z) * subsample };
        fill_triangle(roof, columns, rows, v[0], v[1], v[2]);
    }
}

static bool alloc_filled_image(BoatImage *image, int width, int height, BoatColor color)
{
    if (!boat_image_alloc(image, width, height))
        return false;
    boat_image_fill(image, (BoatColorRgba) { color.r, color.g, color.b, color.a });
    return true;
}

static void set_frame_pixel(BoatImage *frame, int x, int y, BoatColor color)
{
    if (x >= 0 && y >= 0 && x < frame->width && y < frame->height)
        ((BoatColor *)frame->pixels)[y * frame->width + x] = color;
}

// The neat line: an outer and inner black line around a band of alternating black and white
// minutes, longitude along the top and bottom, latitude down the sides.
static void neat_line(BoatMinimapLayer *layer)
{
    BoatImage *frame = &layer->frame;
    for (int x = 1; x < frame->width - 1; ++x) {
        double east = layer->north_west.x + (x - TRIM + .5) / layer->scale;
        bool odd = (long)floor(ORIGIN_LONGITUDE * 60 + east / METRES_PER_LONGITUDE_MINUTE) & 1;
        set_frame_pixel(frame, x, 1, odd ? paper : ink);
        set_frame_pixel(frame, x, frame->height - 2, odd ? paper : ink);
    }
    for (int y = 1; y < frame->height - 1; ++y) {
        double north = layer->north_west.y - (y - TRIM + .5) / layer->scale;
        bool odd = (long)floor(ORIGIN_LATITUDE * 60 + north / METRES_PER_LATITUDE_MINUTE) & 1;
        set_frame_pixel(frame, 1, y, odd ? paper : ink);
        set_frame_pixel(frame, frame->width - 2, y, odd ? paper : ink);
    }
}

// Land is buff, built-up land darker, and land touching water carries the black coastline.
// Water is white offshore and blue near land; the game has no soundings, so the tints stand
// for distance from shore, not depth.
static bool bake(BoatMinimapLayer *layer, const Mesh3D *mesh, const unsigned char *roles,
    size_t water_count, const BoatGeneratedWorld *world, BoatRect extent, int max_width,
    int max_height)
{
    layer->scale = fminf(max_width / extent.width, max_height / extent.height);
    layer->north_west = (BoatVec2) { extent.x, extent.y + extent.height };
    int width = (int)ceilf(extent.width * layer->scale);
    int height = (int)ceilf(extent.height * layer->scale);
    int columns = width * SUBSAMPLES, rows = height * SUBSAMPLES;
    size_t samples = (size_t)columns * rows;
    unsigned char *mask = calloc(samples, 1), *roof = calloc(samples, 1);
    float *distance = malloc(samples * sizeof(float));
    float *lowest = malloc((size_t)width * height * sizeof(float));
    unsigned char *wet = malloc((size_t)width * height), *roofed = malloc((size_t)width * height);
    bool base_ok = alloc_filled_image(&layer->base, width, height, land);
    bool frame_ok = alloc_filled_image(&layer->frame, width + TRIM * 2, height + TRIM * 2, ink);
    bool ok = mask && roof && distance && lowest && wet && roofed && base_ok && frame_ok;
    if (ok) {
        float subsample = layer->scale * SUBSAMPLES;
        for (size_t i = 0; i < water_count; ++i) {
            BoatVec2 v[3];
            for (int k = 0; k < 3; ++k) {
                BoatVec3 vertex = mesh->vertices[mesh->triangles[i].vertices[k]];
                v[k] = (BoatVec2) { (vertex.x - layer->north_west.x) * subsample,
                    (layer->north_west.y - vertex.z) * subsample };
            }
            fill_triangle(mask, columns, rows, v[0], v[1], v[2]);
        }
        shore_distance(mask, distance, columns, rows);
        built_up(layer, mesh, roles, water_count, width, height, roof, lowest);
        // Per pixel: water (WET 1), land (0) or uncharted (2, outside every map triangle), and
        // the roof fraction, smoothed over 3x3 pixels so built-up areas read as solid tints.
        BoatColor *pixels = (BoatColor *)layer->base.pixels;
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                int count = 0, roofs = 0;
                for (int sy = 0; sy < SUBSAMPLES; ++sy)
                    for (int sx = 0; sx < SUBSAMPLES; ++sx) {
                        size_t s = (size_t)(y * SUBSAMPLES + sy) * columns + x * SUBSAMPLES + sx;
                        count += mask[s];
                        roofs += roof[s];
                    }
                int i = y * width + x;
                wet[i] = count * 2 >= SUBSAMPLES * SUBSAMPLES ? 1 : lowest[i] == FLT_MAX ? 2 : 0;
                roofed[i] = (unsigned char)roofs;
            }
        if (world) {
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    lowest[y * width + x]
                        = distance[(size_t)(y * SUBSAMPLES + SUBSAMPLES / 2) * columns
                              + x * SUBSAMPLES + SUBSAMPLES / 2]
                        / subsample;
            ok = boat_minimap_cartoon_paint(layer, world, wet, lowest);
            goto done;
        }
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                int i = y * width + x, roofs = 0, area = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (x + dx >= 0 && y + dy >= 0 && x + dx < width && y + dy < height) {
                            roofs += roofed[(y + dy) * width + x + dx];
                            area += SUBSAMPLES * SUBSAMPLES;
                        }
                size_t centre = (size_t)(y * SUBSAMPLES + SUBSAMPLES / 2) * columns + x * SUBSAMPLES
                    + SUBSAMPLES / 2;
                float metres = distance[centre] / subsample;
                if (wet[i] == 2)
                    pixels[i] = (x + y) % 4 ? paper : hatch; // Hatched: beyond the survey.
                else if (!wet[i])
                    pixels[i] = roofs * 5 >= area ? built : land;
                else
                    pixels[i] = metres < NEAR_SHORE ? shallow : metres < OFFING ? offing : paper;
            }
        // The coastline: land pixels beside water. Uncharted pixels carry none, so water cut by
        // the map's edge does not pretend to be a shore.
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                if (wet[y * width + x])
                    continue;
                bool shore = false;
                for (int d = 0; d < 4 && !shore; ++d) {
                    int nx = x + (d == 0) - (d == 1), ny = y + (d == 2) - (d == 3);
                    shore = nx >= 0 && ny >= 0 && nx < width && ny < height
                        && wet[ny * width + nx] == 1;
                }
                if (shore)
                    pixels[y * width + x] = coast;
            }
        neat_line(layer);
    }
done:
    free(mask);
    free(roof);
    free(distance);
    free(lowest);
    free(wet);
    free(roofed);
    if (!ok)
        destroy_layer(layer);
    return ok;
}

// The close layer: a frame like the chart's, with a window on the sheet inside.
static bool open_window(BoatMinimap *minimap)
{
    const BoatMinimapLayer *chart = &minimap->layers[BOAT_MINIMAP_CHART];
    BoatMinimapLayer *layer = &minimap->layers[BOAT_MINIMAP_CLOSE];
    const int width = chart->base.width, height = chart->base.height;
    layer->scale = minimap->sheet.scale;
    layer->north_west = minimap->sheet.north_west;
    layer->shade = calloc((size_t)width * height, 1);
    if (!layer->shade || !boat_image_alloc(&layer->base, width, height)
        || !boat_image_alloc(&layer->frame, chart->frame.width, chart->frame.height))
        return false;
    memcpy(layer->frame.pixels, chart->frame.pixels,
        sizeof(BoatColor) * (size_t)layer->frame.width * layer->frame.height);
    return true;
}

// Put the window round simulation X/Z POSITION (or minimap->focus when pinned), at minimap->zoom
// (defaulting to BOAT_MINIMAP_CLOSER when <= 0). When following the boat, the window clamps to the
// sheet; when pinned, the center stays fixed even when zooming out, showing a dark void and a
// 1-pixel border where the world ends.
static void move_window(BoatMinimap *minimap, BoatVec2 position)
{
    static const BoatColor void_bg = { 20, 24, 30, 255 };
    static const BoatColor world_edge = { 118, 110, 94, 255 };
    const BoatMinimapLayer *sheet = &minimap->sheet;
    const BoatMinimapLayer *chart = &minimap->layers[BOAT_MINIMAP_CHART];
    BoatMinimapLayer *layer = &minimap->layers[BOAT_MINIMAP_CLOSE];
    const float z = minimap->zoom > 0
        ? fmaxf(1.0f, fminf(minimap->zoom, (float)BOAT_MINIMAP_CLOSER))
        : (float)BOAT_MINIMAP_CLOSER;
    const float step = (float)BOAT_MINIMAP_CLOSER / z;
    const int width = layer->base.width, height = layer->base.height;
    const float span_x = (float)width * step, span_y = (float)height * step;
    const BoatVec2 target = minimap->pinned ? minimap->focus : position;
    const BoatVec2 p = boat_minimap_project_map(sheet, to_map(target));
    float fx = p.x - TRIM - span_x * .5f;
    float fy = p.y - TRIM - span_y * .5f;
    if (minimap->pinned) {
        const float keep = 12.0f * step;
        fx = fmaxf(-span_x + keep, fminf(fx, (float)sheet->base.width - keep));
        fy = fmaxf(-span_y + keep, fminf(fy, (float)sheet->base.height - keep));
    } else {
        fx = fmaxf(0, fminf(fx, (float)sheet->base.width - span_x));
        fy = fmaxf(0, fminf(fy, (float)sheet->base.height - span_y));
    }
    const bool native_close = fabsf(step - 1.0f) < 1e-4f;
    if (native_close) {
        fx = floorf(fx);
        fy = floorf(fy);
    }
    const bool has_void = fx < 0 || fy < 0 || fx + span_x > (float)sheet->base.width
        || fy + span_y > (float)sheet->base.height;
    layer->scale = chart->scale * z;
    layer->north_west = (BoatVec2) { sheet->north_west.x + fx / sheet->scale,
        sheet->north_west.y - fy / sheet->scale };
    layer->origin_x = (int)floorf(fx / step);
    layer->origin_y = (int)floorf(fy / step);
    if (native_close && !has_void) {
        const int x = (int)fx, y = (int)fy;
        for (int row = 0; row < height; ++row) {
            const size_t from = (size_t)(y + row) * sheet->base.width + x, to = (size_t)row * width;
            memcpy((BoatColor *)layer->base.pixels + to,
                (const BoatColor *)sheet->base.pixels + from, sizeof(BoatColor) * (size_t)width);
            memcpy(layer->shade + to, sheet->shade + from, (size_t)width);
        }
    } else {
        BoatColor *dst = (BoatColor *)layer->base.pixels;
        const BoatColor *src = (const BoatColor *)sheet->base.pixels;
        for (int row = 0; row < height; ++row) {
            const int sy = (int)floorf(fy + ((float)row + .5f) * step);
            for (int col = 0; col < width; ++col) {
                const int sx = (int)floorf(fx + ((float)col + .5f) * step);
                const size_t to = (size_t)row * width + col;
                if (sx < 0 || sx >= sheet->base.width || sy < 0 || sy >= sheet->base.height) {
                    dst[to] = void_bg;
                    layer->shade[to] = BOAT_MINIMAP_VOID;
                } else {
                    const size_t from = (size_t)sy * sheet->base.width + sx;
                    dst[to] = src[from];
                    layer->shade[to]
                        = !native_close && sheet->shade[from] == 1 ? 2 : sheet->shade[from];
                }
            }
        }
        if (!native_close)
            for (int row = 0; row < height; ++row)
                for (int col = 0; col < width; ++col) {
                    const size_t i = (size_t)row * width + col;
                    if (layer->shade[i] < 2 || layer->shade[i] == BOAT_MINIMAP_VOID)
                        continue;
                    if ((col > 0 && !layer->shade[i - 1])
                        || (col + 1 < width && !layer->shade[i + 1])
                        || (row > 0 && !layer->shade[i - width])
                        || (row + 1 < height && !layer->shade[i + width]))
                        layer->shade[i] = 1;
                }
        if (has_void)
            for (int row = 0; row < height; ++row)
                for (int col = 0; col < width; ++col) {
                    const size_t i = (size_t)row * width + col;
                    if (layer->shade[i] != BOAT_MINIMAP_VOID)
                        continue;
                    bool border = false;
                    for (int dy = -1; dy <= 1 && !border; ++dy)
                        for (int dx = -1; dx <= 1 && !border; ++dx) {
                            const int nx = col + dx, ny = row + dy;
                            if (nx >= 0 && nx < width && ny >= 0 && ny < height)
                                border = layer->shade[(size_t)ny * width + nx] != BOAT_MINIMAP_VOID;
                        }
                    if (border)
                        dst[i] = world_edge;
                }
    }
    layer->lair_x
        = sheet->lair_x ? (int)lroundf(((float)sheet->lair_x - TRIM - fx) / step) + TRIM : 0;
    layer->lair_y
        = sheet->lair_y ? (int)lroundf(((float)sheet->lair_y - TRIM - fy) / step) + TRIM : 0;
    if (!boat_minimap_inside(layer, layer->lair_x, layer->lair_y))
        layer->lair_x = layer->lair_y = 0;
}

bool boat_minimap_init(BoatMinimap *minimap, const BoatWorldDefinition *location)
{
    *minimap = (BoatMinimap) { 0 };
    const BoatMapDescription *map
        = location && location->mapped ? boat_scenery_drawn(location->map) : NULL;
    if (!map || !map->mesh)
        return false;
    const Mesh3D *mesh = map->mesh;
    size_t water_count = boat_map_leading_water(mesh);
    if (!water_count)
        return false;
    float west = FLT_MAX, east = -FLT_MAX, south = FLT_MAX, north = -FLT_MAX;
    for (size_t i = 0; i < mesh->triangle_count; ++i)
        for (int k = 0; k < 3; ++k) {
            BoatVec3 v = mesh->vertices[mesh->triangles[i].vertices[k]];
            west = fminf(west, v.x);
            east = fmaxf(east, v.x);
            south = fminf(south, v.z);
            north = fmaxf(north, v.z);
        }
    const BoatGeneratedWorld *world = boat_generated_world(location->map);
    if (world) { // Its ocean is wide and empty.
        float l = FLT_MAX, r = -FLT_MAX, b = FLT_MAX, t = -FLT_MAX;
        for (size_t i = water_count; i < mesh->triangle_count; ++i)
            for (int k = 0; k < 3; ++k) {
                BoatVec3 v = mesh->vertices[mesh->triangles[i].vertices[k]];
                l = fminf(l, v.x), r = fmaxf(r, v.x);
                b = fminf(b, v.z), t = fmaxf(t, v.z);
            }
        if (l < r && b < t) {
            west = fmaxf(west, l - CARTOON_SEA), east = fminf(east, r + CARTOON_SEA);
            south = fmaxf(south, b - CARTOON_SEA), north = fminf(north, t + CARTOON_SEA);
        }
        boat_minimap_cartoon_places(minimap, world);
    }
    BoatRect extent = { west, south, east - west, north - south };
    minimap->extent = (BoatRect) { -east, south, extent.width, extent.height };
    if (!bake(&minimap->layers[BOAT_MINIMAP_CHART], mesh, boat_scenery_roles(map), water_count,
            world, extent, max_size[BOAT_MINIMAP_CHART][0],
            world ? CARTOON_CHART_HEIGHT : max_size[BOAT_MINIMAP_CHART][1])) {
        boat_minimap_destroy(minimap);
        return false;
    }
    if (world) {
        if (!bake(&minimap->sheet, mesh, boat_scenery_roles(map), water_count, world, extent,
                max_size[BOAT_MINIMAP_CHART][0] * BOAT_MINIMAP_CLOSER,
                CARTOON_CHART_HEIGHT * BOAT_MINIMAP_CLOSER)
            || !open_window(minimap)) {
            boat_minimap_destroy(minimap);
            return false;
        }
        const BoatMinimapLayer *chart = &minimap->layers[BOAT_MINIMAP_CHART];
        BoatMinimapLayer mid = {
            .scale = chart->scale * 2.0f,
            .north_west = chart->north_west,
            .frame = { .width = chart->base.width * 2 + 2 * TRIM,
                .height = chart->base.height * 2 + 2 * TRIM },
        };
        boat_minimap_cartoon_names(minimap, chart, world, minimap->names);
        boat_minimap_cartoon_names(minimap, &mid, world, minimap->mid_names);
        boat_minimap_cartoon_names(minimap, &minimap->sheet, world, minimap->close_names);
        boat_image_free(&minimap->sheet.frame);
    }
    if (!boat_generated_borrow(location->map->generation)) {
        boat_minimap_destroy(minimap);
        return false;
    }
    minimap->generation = location->map->generation;
    minimap->location = location;
    return true;
}

void boat_minimap_destroy(BoatMinimap *minimap)
{
    for (int mode = BOAT_MINIMAP_CHART; mode < BOAT_MINIMAP_MODES; ++mode)
        destroy_layer(&minimap->layers[mode]);
    destroy_layer(&minimap->sheet);
    boat_generated_return(minimap->generation);
    *minimap = (BoatMinimap) { 0 };
}

bool boat_minimap_ready(const BoatMinimap *minimap) { return minimap->location != NULL; }

bool boat_minimap_can_zoom(const BoatMinimap *minimap)
{
    return boat_minimap_ready(minimap) && minimap->sheet.shade != NULL;
}

static const BoatMinimapLayer *layer_for(const BoatMinimap *minimap, BoatMinimapMode mode)
{
    if (!boat_minimap_ready(minimap) || mode <= BOAT_MINIMAP_HIDDEN || mode >= BOAT_MINIMAP_MODES)
        return NULL;
    return minimap->layers[mode].frame.pixels ? &minimap->layers[mode] : NULL;
}

BoatRect boat_minimap_bounds(const BoatMinimap *minimap, BoatMinimapMode mode)
{
    const BoatMinimapLayer *layer = layer_for(minimap, mode);
    return layer ? (BoatRect) { 0, 0, (float)layer->frame.width, (float)layer->frame.height }
                 : (BoatRect) { 0 };
}

BoatVec2 boat_minimap_project(const BoatMinimap *minimap, BoatMinimapMode mode, BoatVec2 position)
{
    const BoatMinimapLayer *layer = layer_for(minimap, mode);
    return layer ? boat_minimap_project_map(layer, to_map(position)) : (BoatVec2) { 0 };
}

BoatVec2 boat_minimap_unproject(const BoatMinimap *minimap, BoatMinimapMode mode, BoatVec2 pixel)
{
    const BoatMinimapLayer *layer = layer_for(minimap, mode);
    if (!layer || layer->scale <= 0)
        return (BoatVec2) { 0 };
    const BoatVec2 map = {
        layer->north_west.x + (pixel.x - TRIM) / layer->scale,
        layer->north_west.y - (pixel.y - TRIM) / layer->scale,
    };
    return (BoatVec2) { -map.x, map.y };
}

bool boat_minimap_inside(const BoatMinimapLayer *layer, int x, int y)
{
    return x >= TRIM && y >= TRIM && x < layer->frame.width - TRIM
        && y < layer->frame.height - TRIM;
}

// Symbols never cover the neat line.
void boat_minimap_dot(BoatMinimapLayer *layer, int x, int y, BoatColor color)
{
    if (boat_minimap_inside(layer, x, y))
        ((BoatColor *)layer->frame.pixels)[y * layer->frame.width + x] = color;
}

static void square(BoatMinimapLayer *layer, int x, int y, int radius, BoatColor color)
{
    for (int dy = -radius; dy <= radius; ++dy)
        for (int dx = -radius; dx <= radius; ++dx)
            boat_minimap_dot(layer, x + dx, y + dy, color);
}

void boat_minimap_line(BoatMinimapLayer *layer, BoatVec2 from, BoatVec2 to, BoatColor color)
{
    int steps = (int)ceilf(fmaxf(fabsf(to.x - from.x), fabsf(to.y - from.y)));
    for (int i = 0; i <= steps; ++i) {
        float t = steps ? (float)i / steps : 0;
        boat_minimap_dot(layer, (int)floorf(from.x + (to.x - from.x) * t),
            (int)floorf(from.y + (to.y - from.y) * t), color);
    }
}

// Five-by-five symbols, rows of five-bit masks with the highest bit leftmost.
static void symbol(
    BoatMinimapLayer *layer, const unsigned char rows[5], int x, int y, BoatColor color)
{
    for (int row = 0; row < 5; ++row)
        for (int col = 0; col < 5; ++col)
            if (rows[row] & (16 >> col))
                boat_minimap_dot(layer, x - 2 + col, y - 2 + row, color);
}

// Chart lettering: dark or magenta capitals on a knocked-out paper halo, kept inside the frame.
void boat_minimap_text(BoatMinimapLayer *layer, const char *string, int centre, int top,
    BoatColor color, BoatColor halo)
{
    int width = boat_hud_text_width(string);
    int left = centre - width / 2;
    left = (int)fmaxf(TRIM + 1, fminf((float)left, (float)(layer->frame.width - TRIM - 1 - width)));
    top = (int)fmaxf(TRIM + 1, fminf((float)top, (float)(layer->frame.height - TRIM - 6)));
    for (int pass = 0; pass < 2; ++pass) {
        const char *rest = string;
        int x = left;
        for (BoatHudLetter c; boat_hud_letter(&rest, &c); x += c.width + 1)
            for (int row = -2; row < 5; ++row)
                for (int col = 0; col < c.width; ++col) {
                    const unsigned bits = row >= 0 ? c.rows[row] : row == -2 ? c.above : 0;
                    const bool inked = bits >> (c.width - 1 - col) & 1;
                    if (inked && pass)
                        boat_minimap_dot(layer, x + col, top + row, color);
                    else if (inked)
                        square(layer, x + col, top + row, 1, halo);
                }
    }
}

static void text(BoatMinimapLayer *layer, const char *string, int centre, int top, BoatColor color)
{
    boat_minimap_text(layer, string, centre, top, color, paper);
}

// The caution-area limit: a dashed magenta circle.
static void dashed_circle(BoatMinimapLayer *layer, BoatVec2 centre, float radius, BoatColor color)
{
    int steps = (int)fmaxf(16, ceilf(radius * 6.2831853f));
    for (int i = 0; i < steps; ++i) {
        if ((i / 2) % 2)
            continue;
        float angle = i * 6.2831853f / steps;
        boat_minimap_dot(layer, (int)floorf(centre.x + cosf(angle) * radius),
            (int)floorf(centre.y + sinf(angle) * radius), color);
    }
}

void boat_minimap_ring(BoatMinimapLayer *layer, int x, int y, int radius, BoatColor color)
{
    for (int dy = -radius; dy <= radius; ++dy)
        for (int dx = -radius; dx <= radius; ++dx) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            if (fabsf(d - radius) < .5f)
                boat_minimap_dot(layer, x + dx, y + dy, color);
        }
}

// ECDIS own ship: two concentric rings with a heading line from them, distinct from the single
// ring of a conspicuous landmark, in orange to stand out from the chart. No halo: the chart
// shows through between the strokes.
static void own_ship(BoatMinimapLayer *layer, BoatVec2 centre, float heading, float length)
{
    // Simulation forward (sin, -cos) is map (-sin, -cos): east is -X, north is +Z; rows run south.
    BoatVec2 forward = { -sinf(heading), cosf(heading) };
    int x = (int)floorf(centre.x), y = (int)floorf(centre.y);
    BoatVec2 from = { (float)x + .5f, (float)y + .5f };
    BoatVec2 to = { from.x + forward.x * length, from.y + forward.y * length };
    boat_minimap_ring(layer, x, y, 3, own_ship_color);
    boat_minimap_ring(layer, x, y, 1, own_ship_color);
    boat_minimap_line(layer, from, to, own_ship_color);
    boat_minimap_dot(layer, x, y, own_ship_color);
}

// A bridge's two deck lines, or with LABEL its chart name and clearance. Labels are drawn
// first, so the upstream symbols, a few pixels apart on the chart, stay visible over them.
static void bridge(BoatMinimapLayer *layer, const Bridge *deck, bool label)
{
    BoatVec2 a = boat_minimap_project_map(layer, deck->ends[0]),
             b = boat_minimap_project_map(layer, deck->ends[1]);
    float length = hypotf(b.x - a.x, b.y - a.y);
    if (length < 1 || !boat_minimap_inside(layer, (int)a.x, (int)a.y)
        || !boat_minimap_inside(layer, (int)b.x, (int)b.y))
        return;
    if (label) {
        // Älvsborgsbron's sits on the south-east bank, clear of the river's symbols and the
        // scale bar.
        int x = (int)((a.x + b.x) / 2) + deck->label_dx;
        int y = (int)((a.y + b.y) / 2) + deck->label_dy;
        text(layer, deck->name, x, y, ink);
        text(layer, deck->clearance, x, y + 6, ink);
        return;
    }
    BoatVec2 side = { -(b.y - a.y) / length, (b.x - a.x) / length };
    for (int s = -1; s <= 1; s += 2)
        boat_minimap_line(layer, (BoatVec2) { a.x + side.x * s, a.y + side.y * s },
            (BoatVec2) { b.x + side.x * s, b.y + side.y * s }, ink);
}

// Charted marks: a pile in the mark's colour outlined in black, with a magenta flare if lit.
static void marks(BoatMinimapLayer *layer)
{
    for (size_t i = 0; i < sizeof(chart_marks) / sizeof(chart_marks[0]); ++i) {
        BoatVec2 p = boat_minimap_project_map(layer, chart_marks[i].map);
        int x = (int)floorf(p.x), y = (int)floorf(p.y);
        if (!boat_minimap_inside(layer, x, y))
            continue;
        for (int dy = -2; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                boat_minimap_dot(layer, x + dx, y + dy, ink);
        boat_minimap_dot(layer, x, y - 1, chart_marks[i].color);
        boat_minimap_dot(layer, x, y, chart_marks[i].color);
        if (chart_marks[i].lit) {
            boat_minimap_dot(layer, x + 2, y - 2, magenta);
            boat_minimap_dot(layer, x + 2, y - 3, magenta);
        }
    }
}

// A room's objective marks: a named magenta circle at the mark's true radius with a centre dot.
static void room_marks(BoatMinimapLayer *layer, const BoatMarkSet *set)
{
    for (unsigned i = 0; set && i < set->count; ++i) {
        const BoatMark *mark = &set->items[i];
        BoatVec2 centre = boat_minimap_project_map(layer, to_map((BoatVec2) { mark->x, mark->z }));
        int x = (int)floorf(centre.x), y = (int)floorf(centre.y);
        if (!boat_minimap_inside(layer, x, y))
            continue;
        float radius = fmaxf(2.5f, mark->radius * layer->scale);
        dashed_circle(layer, centre, radius, magenta);
        square(layer, x, y, 1, magenta);
        text(layer, mark->name, x, y + (int)radius + 3, magenta);
    }
}

static void scale_bar(BoatMinimapLayer *layer)
{
    bool half = NAUTICAL_MILE * layer->scale > 80;
    int length = (int)lroundf(NAUTICAL_MILE * (half ? .5f : 1) * layer->scale);
    int x = layer->frame.width - TRIM - 5 - length, y = layer->frame.height - TRIM - 4;
    for (int i = -1; i <= length + 1; ++i)
        for (int dy = -1; dy <= 2; ++dy)
            boat_minimap_dot(layer, x + i, y + dy, ink);
    // Alternating cables (tenths of a mile).
    for (int i = 0; i < length; ++i)
        if ((int)floorf(i * (half ? 5.0f : 10.0f) / length) % 2 == 0)
            boat_minimap_dot(layer, x + i, y, paper), boat_minimap_dot(layer, x + i, y + 1, paper);
    text(layer, half ? "0.5 NM" : "1 NM", x + length / 2, y - 8, ink);
}

// A small magenta compass rose with its north arrow.
static void compass(BoatMinimapLayer *layer)
{
    int x = TRIM + 8, y = TRIM + 13;
    boat_minimap_ring(layer, x, y, 5, magenta);
    for (int i = 1; i <= 7; ++i)
        boat_minimap_dot(layer, x, y - i + 1, magenta);
    boat_minimap_dot(layer, x - 1, y - 4, magenta);
    boat_minimap_dot(layer, x + 1, y - 4, magenta);
    for (int i = -3; i <= 3; ++i)
        boat_minimap_dot(layer, x + i, y, magenta);
    boat_minimap_dot(layer, x, y + 3, magenta);
    text(layer, "N", x, y - 12, magenta);
}

static void ferry(BoatMinimapLayer *layer)
{
    const WaterfrontFerry *f = waterfront_harbor_ferry();
    BoatVec2 centre = boat_minimap_project_map(layer, (BoatVec2) { f->position.x, f->position.z });
    if (!boat_minimap_inside(layer, (int)centre.x, (int)centre.y))
        return;
    // The hull's long axis, from the renderer heading (bow along renderer (sin, cos)).
    BoatVec2 along = { sinf(f->heading), -cosf(f->heading) };
    float half = fmaxf(1, f->length * .5f * layer->scale);
    float beam = fmaxf(1, f->beam * layer->scale);
    BoatVec2 side = { -along.y, along.x };
    // The hull at its charted length and beam, light grey inside an ink outline.
    for (int pass = 0; pass < 2; ++pass)
        for (float w = -beam * .5f - (pass ? 0 : 1); w <= beam * .5f + (pass ? 0 : 1); w += .5f)
            boat_minimap_line(layer,
                (BoatVec2) { centre.x - along.x * (half + !pass) + side.x * w,
                    centre.y - along.y * (half + !pass) + side.y * w },
                (BoatVec2) { centre.x + along.x * (half + !pass) + side.x * w,
                    centre.y + along.y * (half + !pass) + side.y * w },
                pass ? hull : ink);
    text(layer, "FERRY", (int)centre.x - 14, (int)centre.y + 3, ink);
}

// The track: a point each time the boat has gone some way.
static void follow(BoatMinimap *minimap, BoatVec2 position)
{
    enum { ALL = BOAT_MINIMAP_TRAIL };
    BoatVec2 *trail = minimap->trail;
    const int count = minimap->trail_count;
    if (count && hypotf(position.x - trail[count - 1].x, position.y - trail[count - 1].y) < 40)
        return;
    if (count == ALL)
        memmove(trail, trail + 2, (ALL - 2) * sizeof(*trail)); // By two: every other one shows.
    minimap->trail_count = count == ALL ? ALL - 1 : count + 1;
    trail[minimap->trail_count - 1] = position;
}

const BoatImage *boat_minimap_compose(BoatMinimap *minimap, BoatMinimapMode mode,
    const BoatVoyage *voyage, BoatVec2 position, float heading)
{
    const BoatGeneratedWorld *world
        = boat_minimap_ready(minimap) ? boat_generated_world(minimap->location->map) : NULL;
    if (boat_minimap_ready(minimap))
        follow(minimap, position);
    if (world)
        boat_minimap_cartoon_find(minimap, world);
    if (minimap->shown != mode)
        minimap->opened = minimap->clock;
    minimap->shown = mode;
    if (!layer_for(minimap, mode))
        return NULL;
    BoatMinimapLayer *layer = &minimap->layers[mode];
    if (mode == BOAT_MINIMAP_CLOSE)
        move_window(minimap, position);
    BoatColor *frame = (BoatColor *)layer->frame.pixels;
    const BoatColor *base = (const BoatColor *)layer->base.pixels;
    for (int y = 0; y < layer->base.height; ++y)
        memcpy(&frame[(y + TRIM) * layer->frame.width + TRIM], &base[y * layer->base.width],
            sizeof(BoatColor) * (size_t)layer->base.width);

    if (world) {
        boat_minimap_cartoon_compose(minimap, mode, world, position, heading);
        room_marks(layer, minimap->room_marks);
        return &layer->frame;
    }
    if (waterfront_map_has_river_kit(minimap->location->map)) {
        for (size_t i = 0; i < sizeof(bridges) / sizeof(bridges[0]); ++i)
            bridge(layer, &bridges[i], true);
        for (size_t i = 0; i < sizeof(landmarks) / sizeof(landmarks[0]); ++i) {
            BoatVec2 p = boat_minimap_project_map(layer, landmarks[i].map);
            int x = (int)floorf(p.x), y = (int)floorf(p.y);
            if (boat_minimap_inside(layer, x, y))
                text(layer, landmarks[i].name, x + landmarks[i].label_dx, y + landmarks[i].label_dy,
                    ink);
        }
        for (size_t i = 0; i < sizeof(bridges) / sizeof(bridges[0]); ++i)
            bridge(layer, &bridges[i], false);
        ferry(layer);
        marks(layer);
        room_marks(layer, minimap->room_marks);
        for (size_t i = 0; i < sizeof(landmarks) / sizeof(landmarks[0]); ++i) {
            BoatVec2 p = boat_minimap_project_map(layer, landmarks[i].map);
            int x = (int)floorf(p.x), y = (int)floorf(p.y);
            if (!boat_minimap_inside(layer, x, y))
                continue;
            // Conspicuous object: a ring with its position dot.
            boat_minimap_ring(layer, x, y, 2, ink);
            boat_minimap_dot(layer, x, y, ink);
        }
    }
    if (!waterfront_map_has_river_kit(minimap->location->map))
        room_marks(layer, minimap->room_marks);
    const BoatVoyageRoute *route = voyage ? voyage->route : NULL;
    if (route) {
        if (route->exposure.radius > 0) {
            BoatVec2 centre = boat_minimap_project_map(layer, to_map(route->exposure.centre));
            float radius = route->exposure.radius * route->exposed_fraction * layer->scale;
            dashed_circle(layer, centre, radius, magenta);
            text(layer, "EXPOSED", (int)centre.x, (int)(centre.y - radius) - 7, magenta);
        }
        // Anchorages: the recovery shelter in full magenta, the others pale. A tour marks its
        // next stop instead.
        static const unsigned char anchor[5] = { 0x04, 0x0e, 0x04, 0x15, 0x0e };
        unsigned destination = route->shelter_count - 1;
        unsigned marked = route->ordered ? boat_voyage_next(voyage) : voyage->shelter;
        for (unsigned i = 0; i < destination; ++i) {
            BoatVec2 p = boat_minimap_project_map(layer, to_map(route->shelters[i].position));
            int x = (int)floorf(p.x), y = (int)floorf(p.y);
            symbol(layer, anchor, x, y, i == marked ? magenta : pale_magenta);
        }
        // The destination as a route waypoint: a magenta ring, filled once arrived.
        BoatVec2 p = boat_minimap_project_map(layer, to_map(route->arrival_centre));
        int x = (int)floorf(p.x), y = (int)floorf(p.y);
        boat_minimap_ring(layer, x, y, 3, magenta);
        square(layer, x, y, voyage->arrived ? 2 : 0, magenta);
        text(layer, boat_voyage_destination(route), x, y + 6, magenta);
    }
    scale_bar(layer);
    compass(layer);
    own_ship(layer, boat_minimap_project_map(layer, to_map(position)), heading, 9);
    return &layer->frame;
}
