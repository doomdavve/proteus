/* Solo minimap: mapped locations bake a chart and the basin has none; the chart fits its
 * screen area; every voyage shelter and the destination project onto water pixels inside the
 * frame while the inland ground does not; composing marks the own ship and destination without
 * touching the neat line; and generated worlds also have a zoomed close-up round the boat.
 *
 * Review: --screenshot FILE [--mode chart|close] [--location outer]
 * [--world-pack FILE] [--time S] [--clock S] [--background SCENE.png] [--at X,Z,HEADING] [--shelter
 * N] [--scale N] writes one composition, over a 320x200 scene capture when given and nearest-scaled
 * N times, without opening a window. */
#include "platform/boat_image.h"
#include "render/boat_hud_layout.h"
#include "render/boat_minimap.h"
#include "scenery/boat_world_pack.h"
#include "support/boat_fixtures.h"
#include "support/boat_test_scenery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const BoatVoyageRoute *route_for(const BoatWorldDefinition *location)
{
    return location->id == BOAT_LOCATION_OUTER ? &boat_fixture_voyage_outer : NULL;
}

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

#define WIDTH 320
#define HEIGHT 200
#define INSTRUMENTS_TOP (HEIGHT - 46)
#define TRIM BOAT_MINIMAP_TRIM
#define OWN_SHIP ((BoatColor) { 255, 112, 0, 255 })
#define CHART_MAGENTA ((BoatColor) { 172, 34, 132, 255 })

static BoatColor pixel(const BoatImage *image, BoatVec2 p)
{
    return ((const BoatColor *)image->pixels)[(int)p.y * image->width + (int)p.x];
}

static bool same(BoatColor a, BoatColor b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// Chart water is white or blue-tinted; buff land, built-up land and the black coastline are
// distinctly redder than blue.
static bool watery(BoatColor c) { return c.r > 100 && c.r < c.b + 40; }

static bool contains(BoatRect outer, BoatRect inner)
{
    return inner.x >= outer.x && inner.y >= outer.y
        && inner.x + inner.width <= outer.x + outer.width
        && inner.y + inner.height <= outer.y + outer.height;
}

// Source-over FRAME onto SCENE with its corner at LEFT, TOP.
static void draw_over(BoatImage *scene, const BoatImage *frame, int left, int top)
{
    for (int y = 0; y < frame->height; ++y)
        for (int x = 0; x < frame->width; ++x) {
            int sx = left + x, sy = top + y;
            if (sx < 0 || sy < 0 || sx >= scene->width || sy >= scene->height)
                continue;
            const uint8_t *from = frame->pixels + 4 * (y * frame->width + x);
            uint8_t *to = scene->pixels + 4 * (sy * scene->width + sx);
            for (int c = 0; c < 3; ++c)
                to[c] = (uint8_t)((from[c] * from[3] + to[c] * (255 - from[3])) / 255);
            to[3] = (uint8_t)(from[3] + to[3] * (255 - from[3]) / 255);
        }
}

static bool save_scaled(const BoatImage *scene, int scale, const char *path)
{
    BoatImage large = { 0 };
    if (!boat_image_alloc(&large, scene->width * scale, scene->height * scale))
        return false;
    for (int y = 0; y < large.height; ++y)
        for (int x = 0; x < large.width; ++x)
            memcpy(large.pixels + 4 * (y * large.width + x),
                scene->pixels + 4 * (y / scale * scene->width + x / scale), 4);
    bool ok = boat_image_save_png_file(&large, path);
    boat_image_free(&large);
    return ok;
}

// Where the game puts it.
static BoatRect placed(const BoatMinimap *minimap, BoatMinimapMode mode)
{
    BoatRect at = boat_minimap_bounds(minimap, mode);
    BoatHudLayout layout;
    boat_hud_layout_begin(&layout, WIDTH, HEIGHT, HEIGHT, false);
    boat_hud_layout_want(&layout, BOAT_HUD_MAP, (int)at.width, (int)at.height);
    boat_hud_layout_solve(&layout);
    boat_hud_layout_at(&layout, BOAT_HUD_MAP, &at);
    return at;
}

static int review(int argc, char **argv)
{
    const char *screenshot = NULL, *background = NULL;
    BoatMinimapMode mode = BOAT_MINIMAP_CHART;
    int scale = 1;
    double time = 0, clock = 0;
    float zoom = 0;
    bool pin = false;
    static BoatWorldPack pack;
    const BoatWorldDefinition *location = boat_location(BOAT_LOCATION_OUTER);
    const BoatVoyageRoute *route = route_for(location);
    BoatVec2 at = route->shelters[0].position;
    float heading = route->shelters[0].heading;
    BoatVoyage voyage;
    boat_voyage_start(&voyage, route, 0);
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--screenshot") && i + 1 < argc)
            screenshot = argv[++i];
        else if (!strcmp(argv[i], "--background") && i + 1 < argc)
            background = argv[++i];
        else if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            ++i;
            mode = !strcmp(argv[i], "close") ? BOAT_MINIMAP_CLOSE : BOAT_MINIMAP_CHART;
        } else if (!strcmp(argv[i], "--location") && i + 1 < argc) {
            location = boat_location_find(argv[++i]);
            if (!location) {
                fprintf(stderr, "Unknown location: %s\n", argv[i]);
                return 1;
            }
        } else if (!strcmp(argv[i], "--world-pack") && i + 1 < argc) {
            BoatWorldPackFailure failure;
            if (!boat_world_pack_load(&pack, argv[++i], &failure)) {
                fprintf(stderr, "Cannot load %s\n", argv[i]);
                return 1;
            }
            location = &pack.definition;
            at = location->spawn;
            heading = pack.world.spawn_heading;
        } else if (!strcmp(argv[i], "--time") && i + 1 < argc)
            time = atof(argv[++i]);
        else if (!strcmp(argv[i], "--clock") && i + 1 < argc)
            clock = atof(argv[++i]);
        else if (!strcmp(argv[i], "--zoom") && i + 1 < argc)
            zoom = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--pin"))
            pin = true;
        else if (!strcmp(argv[i], "--at") && i + 1 < argc) {
            if (sscanf(argv[++i], "%f,%f,%f", &at.x, &at.y, &heading) != 3) {
                fprintf(stderr, "--at takes X,Z,HEADING\n");
                return 1;
            }
        } else if (!strcmp(argv[i], "--scale") && i + 1 < argc)
            scale = atoi(argv[++i]) > 1 ? atoi(argv[i]) : 1;
        else if (!strcmp(argv[i], "--shelter") && i + 1 < argc)
            voyage.shelter = (unsigned)atoi(argv[++i]) % route->shelter_count;
        else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            return 1;
        }
    }
    BoatMinimap minimap;
    if (!boat_minimap_init(&minimap, location)) {
        fprintf(stderr, "No minimap for %s\n", location->name);
        return 1;
    }
    minimap.time = time;
    minimap.clock = clock;
    minimap.zoom = zoom;
    minimap.pinned = pin;
    minimap.focus = at;
    minimap.shown = mode; // Open since the clock began.
    const BoatImage *frame
        = boat_minimap_compose(&minimap, mode, route_for(location) ? &voyage : NULL, at, heading);
    BoatImage scene = { 0 };
    if (background ? !boat_image_load_png_file(background, &scene)
                   : !boat_image_alloc(&scene, WIDTH, HEIGHT)) {
        fprintf(stderr, "No scene image %s\n", background ? background : "");
        boat_minimap_destroy(&minimap);
        return 1;
    }
    if (!background)
        boat_image_fill(&scene, (BoatColorRgba) { 14, 23, 32, 255 });
    BoatRect bounds = placed(&minimap, mode);
    draw_over(&scene, frame, (int)bounds.x, (int)bounds.y);
    bool ok = save_scaled(&scene, scale, screenshot);
    boat_image_free(&scene);
    boat_minimap_destroy(&minimap);
    return ok ? 0 : 1;
}

static bool copy(BoatImage *to, const BoatImage *from)
{
    if (!to->pixels && !boat_image_alloc(to, from->width, from->height))
        return false;
    memcpy(to->pixels, from->pixels, (size_t)from->width * (size_t)from->height * 4);
    return true;
}

static int changed(const BoatImage *a, const BoatImage *b)
{
    int count = 0;
    for (int i = 0; i < a->width * a->height; ++i)
        count += memcmp(a->pixels + 4 * i, b->pixels + 4 * i, 4) != 0;
    return count;
}

// The close layer: the chart's frame, the boat in its middle, every place where it belongs, and at
// the world's corners a window that stays on the sheet.
static int close_up(BoatMinimap *minimap, const BoatGeneratedWorld *world)
{
    const BoatRect chart = boat_minimap_bounds(minimap, BOAT_MINIMAP_CHART);
    const BoatRect close = boat_minimap_bounds(minimap, BOAT_MINIMAP_CLOSE);
    CHECK(chart.width == close.width && chart.height == close.height);
    CHECK(boat_minimap_can_zoom(minimap));
    const BoatMinimapLayer *layer = &minimap->layers[BOAT_MINIMAP_CLOSE];
    const BoatMinimapLayer *sheet = &minimap->sheet;
    CHECK(fabsf(layer->scale / minimap->layers[BOAT_MINIMAP_CHART].scale - BOAT_MINIMAP_CLOSER)
        < .001f);
    int centred = 0;
    for (size_t n = 0; n < world->place_count; ++n) {
        const BoatVec2 position = world->places[n].position;
        CHECK(boat_minimap_compose(minimap, BOAT_MINIMAP_CLOSE, NULL, position, 0));
        const BoatVec2 p = boat_minimap_project(minimap, BOAT_MINIMAP_CLOSE, position);
        CHECK(p.x >= TRIM && p.y >= TRIM && p.x < close.width - TRIM && p.y < close.height - TRIM);
        // It lies in water. A small landing may have less of it than a pixel.
        const int x = (int)p.x - TRIM, y = (int)p.y - TRIM;
        CHECK(layer->shade[y * layer->base.width + x] || !minimap->kinds[n]);
        centred += abs((int)p.x - (int)close.width / 2) <= 1
            && abs((int)p.y - (int)close.height / 2) <= 1;
        CHECK(minimap->close_names[n].top > 0);
    }
    CHECK(centred > 0);
    const BoatRect all = minimap->extent;
    for (int corner = 0; corner < 4; ++corner) {
        const BoatVec2 out = { all.x + (corner & 1 ? all.width + 500 : -500),
            all.y + (corner & 2 ? all.height + 500 : -500) };
        CHECK(boat_minimap_compose(minimap, BOAT_MINIMAP_CLOSE, NULL, out, 0));
        // East is to the right, and simulation X runs west; north is up.
        CHECK(layer->origin_x == (corner & 1 ? 0 : sheet->base.width - layer->base.width));
        CHECK(layer->origin_y == (corner & 2 ? 0 : sheet->base.height - layer->base.height));
    }
    // Continuous zoom, pinned focus, and project/unproject round-trip.
    {
        const BoatVec2 target = { all.x + all.width * .5f, all.y + all.height * .5f };
        const BoatVec2 boat = world->places[0].position;
        minimap->zoom = 2.2f;
        minimap->pinned = true;
        minimap->focus = target;
        CHECK(boat_minimap_compose(minimap, BOAT_MINIMAP_CLOSE, NULL, boat, 0));
        CHECK(fabsf(layer->scale / minimap->layers[BOAT_MINIMAP_CHART].scale - 2.2f) < .001f);
        const BoatVec2 pt = boat_minimap_project(minimap, BOAT_MINIMAP_CLOSE, target);
        CHECK(fabsf(pt.x - close.width * .5f) <= 1.5f && fabsf(pt.y - close.height * .5f) <= 1.5f);
        const BoatVec2 back = boat_minimap_unproject(minimap, BOAT_MINIMAP_CLOSE, pt);
        CHECK(fabsf(back.x - target.x) < 1e-2f && fabsf(back.y - target.y) < 1e-2f);
        const BoatVec2 pc = boat_minimap_project(minimap, BOAT_MINIMAP_CHART, boat);
        const BoatVec2 back_c = boat_minimap_unproject(minimap, BOAT_MINIMAP_CHART, pc);
        CHECK(fabsf(back_c.x - boat.x) < 1e-2f && fabsf(back_c.y - boat.y) < 1e-2f);
        // Zooming all the way out to 1x while pinned on an edge keeps the center fixed and shows
        // nothingness beyond the world boundary.
        minimap->zoom = 1.0f;
        minimap->pinned = true;
        minimap->focus = boat;
        CHECK(boat_minimap_compose(minimap, BOAT_MINIMAP_CLOSE, NULL, boat, 0));
        const BoatVec2 pb = boat_minimap_project(minimap, BOAT_MINIMAP_CLOSE, boat);
        CHECK(fabsf(pb.x - close.width * .5f) <= 1.5f && fabsf(pb.y - close.height * .5f) <= 1.5f);
        minimap->zoom = 0;
        minimap->pinned = false;
    }
    return 0;
}

// The pixels of COLOUR, and their middle.
static int coloured(const BoatImage *image, BoatColor colour, BoatVec2 *middle)
{
    int count = 0;
    *middle = (BoatVec2) { 0 };
    for (int y = 0; y < image->height; ++y)
        for (int x = 0; x < image->width; ++x)
            if (same(pixel(image, (BoatVec2) { (float)x, (float)y }), colour)) {
                ++count;
                middle->x += (float)x;
                middle->y += (float)y;
            }
    if (count)
        *middle = (BoatVec2) { middle->x / (float)count, middle->y / (float)count };
    return count;
}

static const BoatColor hulls[] = { { 251, 1, 2, 255 }, { 1, 252, 3, 255 }, { 2, 3, 253, 255 } };
enum { HULLS = 3, HULL = 10 }; // Pixels of a whole mark in its own colour.

// Put PLACE RIGHT and DOWN pixels from the middle of the chart at ZOOM, and compose it with the
// player at BOAT.
static const BoatImage *panned(
    BoatMinimap *minimap, float zoom, BoatVec2 place, float right, float down, BoatVec2 boat)
{
    const float scale = minimap->layers[BOAT_MINIMAP_CHART].scale * zoom;
    minimap->zoom = zoom;
    minimap->pinned = true;
    minimap->focus = (BoatVec2) { place.x + right / scale, place.y + down / scale };
    return boat_minimap_compose(minimap, BOAT_MINIMAP_CLOSE, NULL, boat, .7f);
}

// The player's other boats: each whole beside the next, in its colour and by its place, at every
// zoom and pan, under no name and no arrow; and cut by the frame when their place goes off it.
static int other_boats(BoatMinimap *minimap, const BoatGeneratedWorld *world)
{
    static const float zooms[] = { 1, 1.4f, 1.8f, 2, 2.7f, 3.5f, 4 };
    const BoatRect frame = boat_minimap_bounds(minimap, BOAT_MINIMAP_CLOSE);
    const BoatVec2 away = { minimap->extent.x, minimap->extent.y };
    BoatMinimapBoat boats[HULLS];
    BoatVec2 m, first[HULLS];
    int moved = 0, cuts = 0;
    minimap->boats = boats;
    for (size_t n = 0; n < world->place_count; ++n) {
        const BoatVec2 place = world->places[n].position;
        for (int i = 0; i < HULLS; ++i)
            boats[i] = (BoatMinimapBoat) { place, hulls[i] };
        minimap->boat_count = HULLS;
        // The whole world, as N opens it, and following the boat, as Z does.
        for (int mode = BOAT_MINIMAP_CHART; mode <= BOAT_MINIMAP_CLOSE; ++mode) {
            minimap->zoom = mode == BOAT_MINIMAP_CLOSE ? BOAT_MINIMAP_CLOSER : 1;
            minimap->pinned = false;
            const BoatImage *now = boat_minimap_compose(minimap, mode, NULL, place, .7f);
            const BoatVec2 p = boat_minimap_project(minimap, mode, place);
            for (int i = 0; i < HULLS; ++i) {
                CHECK(coloured(now, hulls[i], &m) == HULL);
                CHECK(fabsf(m.x - p.x) < 22 && fabsf(m.y - p.y) < 20);
            }
        }
        for (unsigned z = 0; z < sizeof(zooms) / sizeof(zooms[0]); ++z) {
            const BoatImage *now = panned(minimap, zooms[z], place, 0, 0, away);
            BoatVec2 p = boat_minimap_project(minimap, BOAT_MINIMAP_CLOSE, place);
            for (int i = 0; i < HULLS; ++i) {
                CHECK(coloured(now, hulls[i], &m) == HULL);
                CHECK(fabsf(m.x - p.x) < 22 && fabsf(m.y - p.y) < 20);
                first[i] = (BoatVec2) { m.x - floorf(p.x), m.y - floorf(p.y) };
            }
            // They move with the chart, and make way only for a name that comes in at its edge.
            static const BoatVec2 pans[] = { { 7, 5 }, { -13.4f, 9.7f }, { 11.5f, -14.2f } };
            for (int k = 0; k < 3; ++k) {
                now = panned(minimap, zooms[z], place, pans[k].x, pans[k].y, away);
                p = boat_minimap_project(minimap, BOAT_MINIMAP_CLOSE, place);
                for (int i = 0; i < HULLS; ++i) {
                    CHECK(coloured(now, hulls[i], &m) == HULL);
                    moved += fabsf(m.x - floorf(p.x) - first[i].x) > .01f
                        || fabsf(m.y - floorf(p.y) - first[i].y) > .01f;
                }
            }
            // Off the left edge, and the upper: as the place goes the marks go, and none stays.
            for (int side = 0; side < 2; ++side) {
                const float half = (side ? frame.height : frame.width) * .5f;
                int cut = 0;
                for (float off = -10; off < 24; off += 4) {
                    now = panned(minimap, zooms[z], place, side ? 0 : -half - off,
                        side ? -half - off : 0, away);
                    p = boat_minimap_project(minimap, BOAT_MINIMAP_CLOSE, place);
                    const float in = (side ? p.y : p.x) - TRIM;
                    for (int i = 0; i < HULLS; ++i) {
                        const int count = coloured(now, hulls[i], &m);
                        cut += count > 0 && count < HULL;
                        CHECK(count <= HULL && (in > -24 || !count));
                    }
                }
                cuts += cut > 0;
            }
        }
        minimap->boat_count = 0;
        CHECK(!coloured(panned(minimap, 1.8f, place, 0, 0, away), hulls[0], &m));
    }
    CHECK(moved <= 4 && cuts > 100);
    // Where nobody has been there are none, and a boat that is moved is not left behind.
    static BoatExplored nowhere;
    CHECK(boat_explored_init(&nowhere, minimap->extent));
    boats[0].place = world->places[0].position;
    minimap->boat_count = 1;
    minimap->explored = &nowhere;
    CHECK(!coloured(panned(minimap, 1, boats[0].place, 0, 0, away), hulls[0], &m));
    minimap->explored = NULL;
    CHECK(coloured(panned(minimap, 4, boats[0].place, 0, 0, away), hulls[0], &m) == HULL);
    boats[0].place = world->places[1].position;
    CHECK(!coloured(panned(minimap, 4, world->places[0].position, 0, 0, away), hulls[0], &m));
    minimap->boats = NULL;
    minimap->boat_count = 0;
    minimap->zoom = 0;
    minimap->pinned = false;
    return 0;
}

// A generated world's chart: clear of the radio's caption, framed, and alive.
static int cartoon(const char *path)
{
    static BoatWorldPack pack;
    CHECK(boat_world_pack_load(&pack, path, NULL));
    BoatMinimap minimap;
    CHECK(boat_minimap_init(&minimap, &pack.definition));
    const BoatVec2 spawn = pack.definition.spawn;
    BoatRect chart = placed(&minimap, BOAT_MINIMAP_CHART);
    CHECK(chart.y >= 0 && chart.y + chart.height <= INSTRUMENTS_TOP - 14);
    CHECK(minimap.layers[BOAT_MINIMAP_CHART].lair_x > 0);
    // Every village and marina has its name on the chart, beside it and over no other name.
    const BoatGeneratedWorld *world = boat_generated_world(pack.definition.map);
    for (size_t n = 0; n < world->place_count; ++n) {
        const BoatVec2 p
            = boat_minimap_project(&minimap, BOAT_MINIMAP_CHART, world->places[n].position);
        const int wide = 4 * (int)strlen(world->places[n].name) + 3;
        CHECK(minimap.names[n].top > 0 || !minimap.kinds[n]);
        if (!minimap.names[n].top)
            continue;
        CHECK(fabsf((float)minimap.names[n].top + 2 - p.y) <= 12);
        CHECK(fabsf((float)minimap.names[n].x - p.x) <= (float)wide / 2 + 8);
        for (size_t k = 0; k < n; ++k) {
            if (!minimap.names[k].top)
                continue;
            const int other = 4 * (int)strlen(world->places[k].name) + 3;
            CHECK(abs(minimap.names[n].top - minimap.names[k].top) > 8
                || 2 * abs(minimap.names[n].x - minimap.names[k].x)
                    >= wide + other - 2); // Halves are rounded.
        }
    }
    CHECK(close_up(&minimap, world) == 0);
    CHECK(other_boats(&minimap, world) == 0);
    for (int mode = BOAT_MINIMAP_CHART; mode <= BOAT_MINIMAP_CLOSE; ++mode) {
        BoatImage rest = { 0 }, was = { 0 };
        minimap.trail_count = 0;
        minimap.clock = 0;
        minimap.time = 300;
        CHECK(copy(&rest, boat_minimap_compose(&minimap, mode, NULL, spawn, 0)));
        // At rest and with nothing changed, the same picture.
        CHECK(!changed(&rest, boat_minimap_compose(&minimap, mode, NULL, spawn, 0)));
        minimap.time = 420; // Only the world's craft have moved.
        const int craft = changed(&rest, boat_minimap_compose(&minimap, mode, NULL, spawn, 0));
        CHECK(craft > 0 && craft < 400);
        minimap.time = 300;
        CHECK(!changed(&rest, boat_minimap_compose(&minimap, mode, NULL, spawn, 0)));
        // Houses are not there at once when it opens.
        minimap.clock = 5;
        CHECK(!boat_minimap_compose(&minimap, BOAT_MINIMAP_HIDDEN, NULL, spawn, 0));
        CHECK(copy(&was, boat_minimap_compose(&minimap, mode, NULL, spawn, 0)));
        minimap.clock = 8;
        const BoatImage *now = boat_minimap_compose(&minimap, mode, NULL, spawn, 0);
        CHECK(changed(&was, now) > 0);
        // The track is kept, hidden or not, and bounded. A boat off the chart breaks nothing.
        for (int i = 0; i < 4 * BOAT_MINIMAP_TRAIL; ++i)
            boat_minimap_compose(
                &minimap, BOAT_MINIMAP_HIDDEN, NULL, (BoatVec2) { spawn.x + 50.f * i, 0 }, 0);
        CHECK(minimap.trail_count > BOAT_MINIMAP_TRAIL / 2
            && minimap.trail_count <= BOAT_MINIMAP_TRAIL);
        for (minimap.clock = 0; minimap.clock < 80; minimap.clock += .5) {
            now = boat_minimap_compose(&minimap, mode, NULL, (BoatVec2) { 1e6f, -1e6f }, 1);
            for (int y = 0; y < now->height; ++y)
                for (int x = 0; x < now->width; ++x)
                    if (x < TRIM || y < TRIM || x >= now->width - TRIM || y >= now->height - TRIM)
                        CHECK(same(pixel(now, (BoatVec2) { (float)x, (float)y }),
                            pixel(&rest, (BoatVec2) { (float)x, (float)y })));
        }
        boat_image_free(&rest);
        boat_image_free(&was);
    }
    // Unseen, it is paper but for the boat and its track. Looking round uncovers the same chart.
    static BoatExplored explored;
    CHECK(boat_explored_init(&explored, minimap.extent));
    BoatImage whole = { 0 }, blank = { 0 };
    minimap.trail_count = 0;
    minimap.clock = 0;
    minimap.time = 300;
    CHECK(copy(&whole, boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, spawn, 0)));
    minimap.explored = &explored;
    CHECK(copy(&blank, boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, spawn, 0)));
    const int all = whole.width * whole.height, hidden = changed(&whole, &blank);
    CHECK(hidden > all * 8 / 10);
    CHECK(boat_explored_look(&explored, spawn));
    const int left
        = changed(&whole, boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, spawn, 0));
    CHECK(left < hidden && left > all / 2);
    for (float z = minimap.extent.y; z < minimap.extent.y + minimap.extent.height; z += 300)
        for (float x = minimap.extent.x; x < minimap.extent.x + minimap.extent.width; x += 300)
            boat_explored_look(&explored, (BoatVec2) { x, z });
    CHECK(changed(&whole, boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, spawn, 0)) == 0);
    fprintf(stderr, "chart %d x %d, %.0f x %.0f m, blank %d, first look leaves %d\n", whole.width,
        whole.height, minimap.extent.width, minimap.extent.height, hidden, left);
    boat_image_free(&whole);
    boat_image_free(&blank);
    boat_minimap_destroy(&minimap);
    CHECK(boat_world_pack_leave(&pack));
    return 0;
}

int main(int argc, char **argv)
{
    test_scenery_load();
    if (argc == 2) {
        CHECK(cartoon(argv[1]) == 0);
        printf("boat_minimap=ok\n");
        return 0;
    }
    if (argc > 1)
        return review(argc, argv);

    BoatMinimap minimap;
    CHECK(!boat_minimap_init(&minimap, boat_location(BOAT_LOCATION_BASIN)));
    CHECK(!boat_minimap_ready(&minimap));
    CHECK(!boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, (BoatVec2) { 0 }, 0));
    boat_minimap_destroy(&minimap);

    const BoatLocationId mapped[] = { BOAT_LOCATION_OUTER };
    for (size_t m = 0; m < sizeof(mapped) / sizeof(*mapped); ++m) {
        const BoatWorldDefinition *location = boat_location(mapped[m]);
        CHECK(boat_minimap_init(&minimap, location));
        CHECK(boat_minimap_ready(&minimap));
        CHECK(!boat_minimap_can_zoom(&minimap));
        CHECK(!boat_minimap_compose(&minimap, BOAT_MINIMAP_CLOSE, NULL, location->spawn, 0));
        BoatRect scene = { 0, 0, WIDTH, HEIGHT };
        BoatRect chart = placed(&minimap, BOAT_MINIMAP_CHART);
        CHECK(contains(scene, chart));
        CHECK(chart.y + chart.height <= INSTRUMENTS_TOP && chart.height > 60);
        BoatRect hidden = placed(&minimap, BOAT_MINIMAP_HIDDEN);
        CHECK(hidden.width == 0 && hidden.height == 0);
        CHECK(!boat_minimap_compose(&minimap, BOAT_MINIMAP_HIDDEN, NULL, location->spawn, 0));

        {
            const BoatMinimapMode mode = BOAT_MINIMAP_CHART;
            const BoatMinimapLayer *layer = &minimap.layers[mode];
            // The spawn lies in water; inland Hisingen, north of the crane, does not.
            BoatVec2 spawn = boat_minimap_project(&minimap, mode, location->spawn);
            CHECK(watery(pixel(&layer->base, (BoatVec2) { spawn.x - TRIM, spawn.y - TRIM })));
            BoatVec2 inland = boat_minimap_project(&minimap, mode, (BoatVec2) { 0, 700 });
            CHECK(!watery(pixel(&layer->base, (BoatVec2) { inland.x - TRIM, inland.y - TRIM })));
            if (route_for(location)) {
                const BoatVoyageRoute *route = route_for(location);
                for (unsigned i = 0; i < route->shelter_count; ++i) {
                    BoatVec2 p = boat_minimap_project(&minimap, mode, route->shelters[i].position);
                    CHECK(p.x >= TRIM && p.y >= TRIM && p.x < layer->frame.width - TRIM
                        && p.y < layer->frame.height - TRIM);
                    CHECK(watery(pixel(&layer->base, (BoatVec2) { p.x - TRIM, p.y - TRIM })));
                }
            }
        }

        BoatVoyage voyage = { 0 };
        if (route_for(location))
            boat_voyage_start(&voyage, route_for(location), 0);
        {
            const BoatMinimapMode mode = BOAT_MINIMAP_CHART;
            BoatImage trim = { 0 };
            CHECK(boat_image_alloc(
                &trim, minimap.layers[mode].frame.width, minimap.layers[mode].frame.height));
            memcpy(trim.pixels, minimap.layers[mode].frame.pixels,
                (size_t)trim.width * (size_t)trim.height * 4);
            const BoatImage *frame
                = boat_minimap_compose(&minimap, mode, &voyage, location->spawn, 0);
            CHECK(frame == &minimap.layers[mode].frame);
            // Marks never cover the trim.
            for (int y = 0; y < frame->height; ++y)
                for (int x = 0; x < frame->width; ++x)
                    if (x < TRIM || y < TRIM || x >= frame->width - TRIM
                        || y >= frame->height - TRIM)
                        CHECK(same(pixel(frame, (BoatVec2) { (float)x, (float)y }),
                            pixel(&trim, (BoatVec2) { (float)x, (float)y })));
            boat_image_free(&trim);
            // The own ship is orange; heading 0 points south, so its heading line runs down
            // the frame past the ring.
            BoatVec2 boat = boat_minimap_project(&minimap, mode, location->spawn);
            CHECK(same(pixel(frame, boat), OWN_SHIP));
            CHECK(same(pixel(frame, (BoatVec2) { boat.x, boat.y + 4 }), OWN_SHIP));
            CHECK(!same(pixel(frame, (BoatVec2) { boat.x + 4, boat.y + 4 }), OWN_SHIP));
            if (route_for(location)) {
                const BoatVoyageRoute *route = route_for(location);
                BoatVec2 goal = boat_minimap_project(&minimap, mode, route->arrival_centre);
                CHECK(same(pixel(frame, goal), CHART_MAGENTA));
            }
        }
        boat_minimap_destroy(&minimap);
        CHECK(!boat_minimap_ready(&minimap));
    }
    printf("boat_minimap=ok\n");
    return 0;
}
