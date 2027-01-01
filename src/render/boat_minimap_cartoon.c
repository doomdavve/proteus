#include "render/boat_minimap_internal.h"

#include "core/boat_scene_definition.h"
#include "core/waterfront_service.h"
#include "core/waterfront_traffic.h"
#include "render/boat_chart_ink.h"
#include "render/boat_glyph.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// The chart from the film of a world being made (apps/wake_velocity/wake_world_film.c), alive: the
// boats on it are where the boats are.

#define TRIM BOAT_MINIMAP_TRIM

static const BoatColor ink = { 30, 32, 36, 255 }, white = { 255, 255, 255, 255 };
static const BoatColor red = { 206, 58, 46, 255 }, yellow = { 255, 218, 83, 255 };
static const BoatColor parchment = { 226, 208, 164, 255 }, stain = { 212, 191, 145, 255 };
static const BoatColor torn = { 140, 112, 70, 255 };
static const BoatColor orange = { 255, 112, 0, 255 }, scales = { 74, 170, 116, 255 };

enum { SURF = 1, SEA }; // Shades of a layer: 0 is land, SEA and up are boat_chart_sea's.

static BoatColor land_colour(float height, float slope)
{
    static const struct {
        float below;
        unsigned char r, g, b;
    } bands[] = { { 38, 87, 130, 69 }, { 85, 110, 130, 81 }, { 160, 121, 121, 99 },
        { 300, 119, 119, 121 }, { 440, 139, 139, 141 }, { INFINITY, 240, 246, 253 } };
    int n = 0;
    while (height >= bands[n].below)
        ++n;
    return boat_chart_tone(bands[n].r, bands[n].g, bands[n].b, boat_chart_light(slope));
}

// The middle of the widest water on the chart, at least CLEAR pixels from its edges.
static void find_lair(BoatMinimapLayer *layer, int clear)
{
    int best = 4; // Any less is no home for a serpent.
    const int width = layer->base.width, height = layer->base.height;
    for (int row = clear; row < height - clear; row += 2)
        for (int column = clear; column < width - clear; column += 2) {
            int room = 0;
            for (int reach = 1; reach < 24; ++reach) {
                bool water = true;
                for (int k = 0; k < 8 && water; ++k) {
                    static const int ways[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
                        { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };
                    const int cx = column + ways[k][0] * reach, cy = row + ways[k][1] * reach;
                    if (cx >= 0 && cy >= 0 && cx < width && cy < height)
                        water = layer->shade[cy * width + cx] != 0;
                }
                if (!water)
                    break;
                room = reach;
            }
            if (room > best) {
                best = room;
                layer->lair_x = column + TRIM;
                layer->lair_y = row + TRIM;
            }
        }
}

bool boat_minimap_cartoon_paint(BoatMinimapLayer *layer, const BoatGeneratedWorld *world,
    const unsigned char *ground, const float *offshore)
{
    const int width = layer->base.width, height = layer->base.height;
    layer->shade = malloc((size_t)width * height);
    if (!layer->shade)
        return false;
    BoatColor *pixels = (BoatColor *)layer->base.pixels;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            if (ground[i] == MINIMAP_LAND) {
                const float east = layer->north_west.x + ((float)x + .5f) / layer->scale;
                const float north = layer->north_west.y - ((float)y + .5f) / layer->scale;
                const float reach = 32;
                const float rise = world->ground.cm
                    ? boat_generated_ground(
                          &world->ground, (BoatVec2) { -(east + reach), north - reach })
                        - boat_generated_ground(
                            &world->ground, (BoatVec2) { -(east - reach), north + reach })
                    : 0;
                const float up = world->ground.cm
                    ? boat_generated_ground(&world->ground, (BoatVec2) { -east, north })
                    : 0;
                pixels[i] = land_colour(up, rise);
                layer->shade[i] = 0;
                continue;
            }
            const float metres = offshore[i];
            const bool shore = ground[i] == MINIMAP_WATER
                && ((x && !ground[i - 1]) || (x + 1 < width && !ground[i + 1])
                    || (y && !ground[i - width]) || (y + 1 < height && !ground[i + width]));
            const int depth = ground[i] == MINIMAP_UNCHARTED ? 3
                : metres < 110                               ? 0
                : metres < 200                               ? 1
                : metres < 330                               ? 2
                                                             : 3;
            layer->shade[i] = (unsigned char)(shore ? SURF : SEA + depth);
            pixels[i] = shore ? boat_chart_surf(x, y, 0) : boat_chart_sea(depth, x, y, 0);
        }
    find_lair(layer, 10);
    // White paper round a black line.
    for (int y = 0; y < layer->frame.height; ++y)
        for (int x = 0; x < layer->frame.width; ++x) {
            const int edge = (int)fminf(fminf((float)x, (float)y),
                fminf((float)(layer->frame.width - 1 - x), (float)(layer->frame.height - 1 - y)));
            if (edge < TRIM)
                ((BoatColor *)layer->frame.pixels)[y * layer->frame.width + x] = edge ? ink : white;
        }
    return true;
}

static int shade_at(const BoatMinimapLayer *layer, int x, int y)
{
    return boat_minimap_inside(layer, x, y)
        ? layer->shade[(y - TRIM) * layer->base.width + x - TRIM]
        : SEA;
}

// WIDTH x HEIGHT with its middle at X, Y.
static void box(BoatMinimapLayer *layer, int x, int y, int width, int height, BoatColor color)
{
    for (int dy = 0; dy < height; ++dy)
        for (int dx = 0; dx < width; ++dx)
            boat_minimap_dot(layer, x - width / 2 + dx, y - height / 2 + dy, color);
}

static BoatVec2 at(const BoatMinimapLayer *layer, BoatVec2 simulation)
{
    return boat_minimap_project_map(layer, (BoatVec2) { -simulation.x, simulation.y });
}

// --- blank paper ------------------------------------------------------------------------------

static bool seen_pixel(const BoatMinimap *minimap, const BoatMinimapLayer *layer, int x, int y)
{
    if (!minimap->explored)
        return true;
    // boat_minimap_project_map the other way, for the middle of a pixel of the frame.
    const float east = layer->north_west.x + ((float)(x - TRIM) + .5f) / layer->scale;
    const float north = layer->north_west.y - ((float)(y - TRIM) + .5f) / layer->scale;
    return boat_explored_seen(minimap->explored, (BoatVec2) { -east, north });
}

static bool seen_place(const BoatMinimap *minimap, BoatVec2 position)
{
    return !minimap->explored || boat_explored_seen(minimap->explored, position);
}

// Over everything where nobody has been, with a torn edge.
static void draw_paper(const BoatMinimap *minimap, BoatMinimapLayer *layer, bool chart)
{
    if (!minimap->explored)
        return;
    const int right = TRIM + layer->base.width, bottom = TRIM + layer->base.height;
    for (int y = TRIM; y < bottom; ++y) {
        bool before = false; // Whether the pixel to the left is seen.
        for (int x = TRIM; x < right; ++x) {
            const bool seen = seen_pixel(minimap, layer, x, y);
            if (!seen) {
                const bool edge = before || (x + 1 < right && seen_pixel(minimap, layer, x + 1, y))
                    || (y > TRIM && seen_pixel(minimap, layer, x, y - 1))
                    || (y + 1 < bottom && seen_pixel(minimap, layer, x, y + 1));
                const unsigned grain = (unsigned)(x + layer->origin_x) * 73856093u
                    ^ (unsigned)(y + layer->origin_y) * 19349663u;
                boat_minimap_dot(layer, x, y, edge ? torn : (grain >> 7) % 11 ? parchment : stain);
            }
            before = seen;
        }
    }
    // Old charts put something where they knew nothing. It is true until somebody looks.
    static const char tale[] = "HERE BE COD";
    const int half = (int)strlen(tale) * 2 + 2;
    const int x
        = (int)fmaxf((float)(TRIM + half), fminf((float)layer->lair_x, (float)(right - half)));
    bool blank = chart && layer->lair_x;
    for (int dy = -4; dy <= 4; dy += 2)
        for (int dx = -half; dx <= half; dx += 2)
            blank = blank
                && !(boat_minimap_inside(layer, x + dx, layer->lair_y + dy)
                    && seen_pixel(minimap, layer, x + dx, layer->lair_y + dy));
    if (blank)
        boat_minimap_text(layer, tale, x, layer->lair_y - 2, torn, parchment);
}

void boat_minimap_cartoon_find(BoatMinimap *minimap, const BoatGeneratedWorld *world)
{
    for (size_t n = 0; world->places && n < world->place_count && n < BOAT_MINIMAP_KINDS; ++n)
        if (minimap->found[n] < 0 && seen_place(minimap, world->places[n].position))
            minimap->found[n] = minimap->clock;
}

// --- places ----------------------------------------------------------------------------------

typedef enum { LANDING, MARINA, VILLAGE } PlaceKind;

// The world does not say what its places are, but windows mean people and berths mean boats.
static PlaceKind kind_of(const BoatGeneratedWorld *world, BoatVec2 place)
{
    const float reach = 350;
    int windows = 0, berths = 0;
    for (size_t n = 0; world->windows && n < world->window_count; ++n) {
        const BoatVec3 p = world->windows[n].position;
        windows += hypotf(-p.x - place.x, p.z - place.y) < reach;
    }
    if (windows >= 100)
        return VILLAGE;
    for (unsigned n = 0; world->life && n < world->life->berth_count; ++n)
        berths += hypotf(world->life->berths[n].x - place.x, world->life->berths[n].z - place.y)
            < reach;
    return berths >= 4 ? MARINA : LANDING;
}

// It stands on the side of its approach that has the most land, so that the approach stays at
// its edge. GROWN is from 0 to 1: they land with a bounce.
static void draw_place(BoatMinimapLayer *layer, int x, int y, PlaceKind kind, float grown)
{
    static const int sides[4][2] = { { 0, -1 }, { 1, 0 }, { -1, 0 }, { 0, 1 } };
    const int wide = kind == LANDING ? 3 : 7, high = kind == LANDING ? 3 : 6;
    int best = -1, side = 0;
    for (int n = 0; n < 4; ++n) {
        int land = 0;
        for (int dy = -3; dy <= 3; ++dy)
            for (int dx = -3; dx <= 3; ++dx)
                land += !shade_at(layer, x + sides[n][0] * 4 + dx, y + sides[n][1] * 4 + dy);
        if (land > best) {
            best = land;
            side = n;
        }
    }
    x += sides[side][0] * (wide / 2);
    y += sides[side][1] < 0 ? -(high - 1 - high / 2) : sides[side][1] * (high / 2);
    if (grown <= 0)
        return;
    y -= (int)lroundf(4 * sinf(fminf(grown, 1) * 3.14159265f));
    box(layer, x, y, wide, high, ink);
    if (kind == LANDING) {
        boat_minimap_dot(layer, x, y, red);
        return;
    }
    box(layer, x, y - 1, 5, 1, white);
    box(layer, x, y + (kind == VILLAGE ? 0 : 1), 5, kind == VILLAGE ? 2 : 1,
        kind == VILLAGE ? red : white);
    box(layer, x, y + 1, 1, 1, kind == VILLAGE ? yellow : ink); // The door.
    if (kind == MARINA) {
        box(layer, x, y - 5, 1, 4, white); // A mast and its pennant.
        box(layer, x + 1, y - 6, 2, 1, red);
    }
}

typedef struct {
    int left, top, right, bottom;
} Box;

static bool apart(Box a, Box b)
{
    return a.right < b.left || b.right < a.left || a.bottom < b.top || b.bottom < a.top;
}

static double shown_for(const BoatMinimap *minimap)
{
    return minimap->clock > 0 ? minimap->clock - minimap->opened : 100;
}

static void draw_places(
    const BoatMinimap *minimap, BoatMinimapLayer *layer, const BoatGeneratedWorld *world)
{
    const double age = shown_for(minimap);
    const size_t count = world->places ? world->place_count : 0;
    for (size_t n = 0; n < count; ++n) {
        const BoatArchipelagoPlace *place = &world->places[n];
        if (!seen_place(minimap, place->position))
            continue;
        const double found
            = n < BOAT_MINIMAP_KINDS ? minimap->clock - fmax(minimap->found[n], 0) : age;
        const BoatVec2 p = at(layer, place->position);
        const int x = (int)floorf(p.x), y = (int)floorf(p.y);
        if (boat_minimap_inside(layer, x, y)) {
            draw_place(layer, x, y, (PlaceKind)(n < BOAT_MINIMAP_KINDS ? minimap->kinds[n] : 0),
                (float)fmin(
                    fmin((age - .1 - .06 * (double)n) / .25,
                        minimap->clock > 0 && n < BOAT_MINIMAP_KINDS && minimap->found[n] > 0
                            ? found / .25
                            : 1),
                    1));
            boat_minimap_dot(layer, x, y, ink);
        }
    }
}

// What speaks against a small boat in the middle of X, Y: land under it, or worse, blank paper.
static int aground(const BoatMinimap *minimap, const BoatMinimapLayer *layer, int x, int y)
{
    int land = 0;
    bool blank = false;
    for (int dy = -2; dy <= 1; ++dy)
        for (int dx = -3; dx <= 3; ++dx) {
            if (!boat_minimap_inside(layer, x + dx, y + dy))
                return 4000;
            land += !shade_at(layer, x + dx, y + dy);
            blank |= !seen_pixel(minimap, layer, x + dx, y + dy);
        }
    return blank * 2000 + land * 4; // No farther off than it must be, or it lies somewhere else.
}

// Whether BOX lies under one of NAMES, or NULL for none.
static bool named_over(const BoatMinimapLayer *layer, const BoatGeneratedWorld *world,
    const BoatMinimapName *names, Box box)
{
    for (size_t n = 0; names && n < world->place_count && n < BOAT_MINIMAP_KINDS; ++n) {
        const int half = 2 * (int)strlen(world->places[n].name) + 2;
        const int x = names[n].x - layer->origin_x, top = names[n].top - layer->origin_y;
        if (names[n].top && !apart(box, (Box) { x - half, top - 1, x + half, top + 6 }))
            return true;
    }
    return false;
}

// The player's other boats, small and in their own colours, each next to its place, on water if it
// can.
static void draw_boats(const BoatMinimap *minimap, BoatMinimapLayer *layer,
    const BoatGeneratedWorld *world, const BoatMinimapName *names)
{
    Box used[BOAT_MINIMAP_KINDS];
    unsigned count = 0;
    for (unsigned n = 0; n < minimap->boat_count && count < BOAT_MINIMAP_KINDS; ++n) {
        const BoatMinimapBoat *boat = &minimap->boats[n];
        const BoatVec2 p = at(layer, boat->place);
        const int px = (int)floorf(p.x), py = (int)floorf(p.y);
        if (!seen_place(minimap, boat->place) || !boat_minimap_inside(layer, px, py))
            continue;
        int best = INT_MAX, x = px, y = py + 5;
        for (int dy = -14; dy <= 14; ++dy)
            for (int dx = -16; dx <= 16; ++dx) {
                int off = dx * dx + 2 * dy * dy; // Rather beside it than above or below.
                const Box box = { px + dx - 4, py + dy - 3, px + dx + 4, py + dy + 2 };
                if (off < 40 || off >= best)
                    continue;
                off += aground(minimap, layer, px + dx, py + dy);
                off += 1500 * named_over(layer, world, names, box);
                if (off >= best)
                    continue;
                bool free = true;
                for (unsigned i = 0; i < count && free; ++i)
                    free = apart(box, used[i]);
                if (free) {
                    best = off;
                    x = px + dx;
                    y = py + dy;
                }
            }
        used[count++] = (Box) { x - 4, y - 3, x + 4, y + 2 };
        box(layer, x, y, 7, 1, ink);
        box(layer, x, y, 5, 1, boat->hull);
        box(layer, x, y + 1, 5, 1, ink);
        box(layer, x, y - 1, 7, 1, ink);
        box(layer, x, y - 1, 5, 1, boat->hull);
        box(layer, x - 1, y - 2, 3, 1, white);
    }
}

enum { SPOTS = 12, UNNAMED = 1000, TRIES = 400000 };

typedef struct {
    Box box;
    int x, top, cost; // UNNAMED or more: there is no such spot.
} Spot;

typedef struct {
    const Spot (*spots)[SPOTS];
    const int *order;
    int count, best_cost, tries;
    int without[BOAT_MINIMAP_KINDS]; // What it costs to leave the name out.
    int rest[BOAT_MINIMAP_KINDS + 1]; // The least that the names from here on can cost.
    int now[BOAT_MINIMAP_KINDS], best[BOAT_MINIMAP_KINDS]; // The spot of each in ORDER, or SPOTS.
} Naming;

// The cheapest way to name everything in ORDER with no name over another.
static void name_from(Naming *naming, int n, int cost)
{
    if (cost + naming->rest[n] >= naming->best_cost || ++naming->tries > TRIES)
        return;
    if (n == naming->count) {
        naming->best_cost = cost;
        memcpy(naming->best, naming->now, sizeof(naming->best));
        return;
    }
    const Spot *spots = naming->spots[naming->order[n]];
    for (int s = 0; s < SPOTS; ++s) {
        bool clear = spots[s].cost < UNNAMED;
        for (int k = 0; k < n && clear; ++k)
            clear = naming->now[k] == SPOTS
                || apart(spots[s].box, naming->spots[naming->order[k]][naming->now[k]].box);
        if (!clear)
            continue;
        naming->now[n] = s;
        name_from(naming, n + 1, cost + spots[s].cost);
    }
    naming->now[n] = SPOTS;
    name_from(naming, n + 1, cost + naming->without[n]);
}

void boat_minimap_cartoon_names(const BoatMinimap *minimap, const BoatMinimapLayer *layer,
    const BoatGeneratedWorld *world, BoatMinimapName names[BOAT_MINIMAP_KINDS])
{
    // Below, above, then beside it: the name's middle in half widths and pixels, and its top.
    static const struct {
        int halves, x, top, cost;
    } sides[SPOTS] = { { 0, 0, 6, 0 }, { 0, 0, -12, 1 }, { 0, 6, 6, 2 }, { 0, -6, 6, 2 },
        { 0, 6, -12, 2 }, { 0, -6, -12, 2 }, { 1, 7, -2, 2 }, { -1, -7, -2, 2 }, { 1, -3, 6, 3 },
        { -1, 3, 6, 3 }, { 1, -3, -12, 3 }, { -1, 3, -12, 3 } };
    static const int in_the_way[] = { [LANDING] = 3, [MARINA] = 15, [VILLAGE] = 20 };
    Spot spots[BOAT_MINIMAP_KINDS][SPOTS];
    int order[BOAT_MINIMAP_KINDS], named = 0;
    int count = world->places ? (int)world->place_count : 0;
    count = count < BOAT_MINIMAP_KINDS ? count : BOAT_MINIMAP_KINDS;
    for (int kind = VILLAGE; kind >= 0; --kind) {
        for (int n = 0; n < count; ++n)
            if (minimap->kinds[n] == kind)
                order[named++] = n;
    }
    for (int n = 0; n < count; ++n) {
        const BoatVec2 p = at(layer, world->places[n].position);
        const int width = boat_hud_text_width(world->places[n].name);
        const float least = TRIM + 2 + width / 2.f;
        const float most = (float)(layer->frame.width - TRIM - 2) - width / 2.f;
        names[n].top = 0;
        for (int s = 0; s < SPOTS; ++s) {
            const float wish = p.x + (float)(sides[s].halves * width) / 2 + (float)sides[s].x;
            const int x = (int)fmaxf(least, fminf(wish, most));
            const int top = (int)p.y + sides[s].top;
            Spot spot = { { x - width / 2 - 2, top - 2, x + width / 2 + 2, top + 6 }, x, top,
                sides[s].cost };
            if (!boat_minimap_inside(layer, (int)p.x, (int)p.y) || spot.box.top < TRIM
                || spot.box.bottom >= layer->frame.height - TRIM
                || (sides[s].halves && (wish < least || wish > most)))
                spot.cost = UNNAMED;
            for (int k = 0; k < count; ++k) { // Rather not over another's house.
                const BoatVec2 q = at(layer, world->places[k].position);
                const Box house = { (int)q.x - 2, (int)q.y - 2, (int)q.x + 2, (int)q.y + 2 };
                if (k != n && !apart(spot.box, house))
                    spot.cost += in_the_way[minimap->kinds[k]];
            }
            spots[n][s] = spot;
        }
    }
    Naming naming = { .spots = spots, .order = order, .count = named, .best_cost = INT_MAX };
    for (int i = named - 1; i >= 0; --i) {
        // A small landing gives way rather than have a village's house covered.
        const int kind = minimap->kinds[order[i]];
        naming.without[i] = kind == VILLAGE ? UNNAMED : kind == MARINA ? UNNAMED / 10 : 8;
        int least = naming.without[i];
        for (int s = 0; s < SPOTS; ++s)
            least = spots[order[i]][s].cost < least ? spots[order[i]][s].cost : least;
        naming.rest[i] = naming.rest[i + 1] + least;
    }
    name_from(&naming, 0, 0);
    for (int i = 0; i < named; ++i)
        if (naming.best[i] < SPOTS) {
            const Spot *spot = &spots[order[i]][naming.best[i]];
            names[order[i]].x = (short)spot->x;
            names[order[i]].top = (short)spot->top;
        }
}

// The nearest in yellow.
static void draw_names(const BoatMinimap *minimap, BoatMinimapLayer *layer,
    const BoatGeneratedWorld *world, BoatVec2 position, bool close)
{
    const BoatMinimapName *names = close ? minimap->close_names : minimap->names;
    const double age = shown_for(minimap);
    size_t count = world->places ? world->place_count : 0, nearest = BOAT_MINIMAP_KINDS;
    count = count < BOAT_MINIMAP_KINDS ? count : BOAT_MINIMAP_KINDS;
    float least = INFINITY;
    for (size_t n = 0; n < count; ++n) {
        const BoatVec2 p = world->places[n].position;
        const float away = hypotf(p.x - position.x, p.y - position.y);
        if (away < least && seen_place(minimap, p)) {
            least = away;
            nearest = n;
        }
    }
    for (size_t n = 0; n < count; ++n) {
        const BoatVec2 p = at(layer, world->places[n].position);
        if (names[n].top && age >= .3 + .06 * (double)n
            && boat_minimap_inside(layer, (int)floorf(p.x), (int)floorf(p.y))
            && seen_place(minimap, world->places[n].position))
            boat_minimap_text(layer, world->places[n].name, names[n].x - layer->origin_x,
                names[n].top - layer->origin_y, n == nearest ? yellow : white, ink);
    }
}

// --- boats -----------------------------------------------------------------------------------

static void draw_wake(BoatMinimapLayer *layer, BoatVec3 p, int behind)
{
    const BoatVec2 q = boat_minimap_project_map(layer, (BoatVec2) { p.x, p.z });
    const int x = (int)floorf(q.x), y = (int)floorf(q.y);
    if (shade_at(layer, x, y))
        boat_minimap_dot(layer, x, y, behind < 7 ? white : (BoatColor) { 172, 210, 216, 255 });
}

static void draw_craft(BoatMinimapLayer *layer, BoatVec3 p, bool moored, unsigned number)
{
    static const BoatColor hulls[]
        = { { 255, 246, 214, 255 }, { 255, 196, 84, 255 }, { 240, 116, 92, 255 } };
    const BoatVec2 q = boat_minimap_project_map(layer, (BoatVec2) { p.x, p.z });
    const int x = (int)floorf(q.x), y = (int)floorf(q.y);
    if (!moored)
        box(layer, x, y, 5, 4, ink);
    box(layer, x, y, moored ? 2 : 3, moored ? 1 : 2, hulls[number % 3]);
}

static void draw_crafts(BoatMinimapLayer *layer, const BoatSceneDefinition *life, double time)
{
    enum { WAKE = 11 };
    const double apart_by = 1 / (double)layer->scale / 7; // Seconds for a pixel, about.
    for (unsigned n = 0; life && life->services_present && n < life->vessel_count; ++n) {
        WaterfrontServiceHull hull;
        for (int behind = WAKE; behind > 0; --behind)
            if (time > behind * apart_by
                && waterfront_service_hull(life, n, time - behind * apart_by, &hull)
                && hull.owner == BOAT_OWNER_TRAVELLING)
                draw_wake(layer, hull.position, behind);
        if (waterfront_service_hull(life, n, time, &hull))
            draw_craft(layer, hull.position, hull.owner == BOAT_OWNER_MOORED, n);
    }
    // Craft that only go round and call nowhere.
    for (unsigned n = 0; life && life->traffic_present && n < life->traffic.actor_count
        && n < WATERFRONT_TRAFFIC_ALL;
        ++n) {
        if (waterfront_service_for_route(life, n) >= 0)
            continue;
        for (int behind = WAKE; behind > 0; --behind)
            draw_wake(layer,
                waterfront_traffic_motion_routes(&life->traffic, (int)n, time - behind * apart_by)
                    .position,
                behind);
        draw_craft(layer, waterfront_traffic_motion_routes(&life->traffic, (int)n, time).position,
            false, n);
    }
}

static void draw_track(const BoatMinimap *minimap, BoatMinimapLayer *layer, bool close)
{
    for (int n = 0; n < minimap->trail_count; ++n) {
        const BoatVec2 p = at(layer, minimap->trail[n]);
        const int x = (int)floorf(p.x), y = (int)floorf(p.y);
        if (shade_at(layer, x, y) && (close || (n & 1)))
            boat_minimap_dot(layer, x, y, yellow);
    }
}

// The water that the player has sailed, a little lighter. A lane is no wider than a pixel of the
// whole world, so look in a few places of each.
static void draw_sailed(const BoatMinimap *minimap, BoatMinimapLayer *layer)
{
    BoatColor *frame = (BoatColor *)layer->frame.pixels;
    for (int y = TRIM; y < TRIM + layer->base.height; ++y)
        for (int x = TRIM; x < TRIM + layer->base.width; ++x) {
            bool sailed = false;
            for (int n = 0; n < 4 && !sailed && shade_at(layer, x, y); ++n) {
                const float east = layer->north_west.x
                    + ((float)(x - TRIM) + .25f + .5f * (float)(n & 1)) / layer->scale;
                const float north = layer->north_west.y
                    - ((float)(y - TRIM) + .25f + .5f * (float)(n >> 1)) / layer->scale;
                sailed = boat_explored_seen(minimap->sailed, (BoatVec2) { -east, north });
            }
            if (!sailed)
                continue;
            BoatColor *c = &frame[y * layer->frame.width + x];
            c->r = (unsigned char)(c->r + (200 - c->r) * 3 / 10);
            c->g = (unsigned char)(c->g + (240 - c->g) * 3 / 10);
            c->b = (unsigned char)(c->b + (226 - c->b) * 3 / 10);
        }
}

// The way that Pip would steer, in dots that run along it.
static void draw_way(const BoatMinimap *minimap, BoatMinimapLayer *layer)
{
    const float gap = 4;
    float next = fmodf((float)fmod(minimap->clock, 1000) * 4, gap), gone = 0;
    for (unsigned n = 1; n < minimap->way_count; ++n) {
        const BoatVec2 a = at(layer, minimap->way[n - 1]), b = at(layer, minimap->way[n]);
        const float length = hypotf(b.x - a.x, b.y - a.y);
        for (; next < gone + length; next += gap) {
            const float t = (next - gone) / length;
            const int x = (int)floorf(a.x + (b.x - a.x) * t);
            const int y = (int)floorf(a.y + (b.y - a.y) * t);
            if (boat_minimap_inside(layer, x, y))
                boat_minimap_dot(layer, x, y, orange);
        }
        gone += length;
    }
}

static void draw_bound(
    const BoatMinimap *minimap, BoatMinimapLayer *layer, const BoatGeneratedWorld *world)
{
    for (size_t n = 0; world->places && n < world->place_count; ++n) {
        if (strcmp(world->places[n].name, minimap->bound)
            || !seen_place(minimap, world->places[n].position))
            continue;
        const BoatVec2 p = at(layer, world->places[n].position);
        const int x = (int)floorf(p.x), y = (int)floorf(p.y);
        const int radius = 5 + (fmod(minimap->clock, 1) < .5);
        if (boat_minimap_inside(layer, x, y)) {
            boat_minimap_ring(layer, x, y, radius, orange);
            boat_minimap_ring(layer, x, y, radius + 1, ink);
        }
    }
}

// Off the chart it waits at the edge.
static void draw_player(
    BoatMinimapLayer *layer, BoatVec2 position, float heading, double clock, bool chart)
{
    const BoatVec2 p = at(layer, position);
    const int low = TRIM + 3;
    const int x = (int)fmaxf((float)low, fminf(floorf(p.x), (float)(layer->frame.width - 1 - low)));
    const int y
        = (int)fmaxf((float)low, fminf(floorf(p.y), (float)(layer->frame.height - 1 - low)));
    const double pulse = fmod(clock, 1.6) / 1.6;
    if (chart && clock > 0 && pulse < .75)
        boat_minimap_ring(layer, x, y, 5 + (int)(pulse * 7), pulse < .4 ? white : yellow);
    // Forward (sin, -cos) is east -sin and, down the rows, cos: an arrowhead with a black edge.
    const float ahead_x = -sinf(heading), ahead_y = cosf(heading);
    const float length = chart ? 5 : 4, half = chart ? 3 : 2.5f;
    for (int pass = 0; pass < 2; ++pass)
        for (int dy = -8; dy <= 8; ++dy)
            for (int dx = -8; dx <= 8; ++dx) {
                const float along = (float)dx * ahead_x + (float)dy * ahead_y;
                const float across = fabsf((float)dx * ahead_y - (float)dy * ahead_x);
                const float edge = pass ? 0 : 1.2f;
                if (along >= -half - edge && along <= length + edge
                    && across <= (length - along) * half / (length + half) + edge)
                    boat_minimap_dot(layer, x + dx, y + dy,
                        !pass                     ? ink
                            : along < 1.2f - half ? white
                                                  : orange);
            }
}

// --- monsters --------------------------------------------------------------------------------

// Now and then something looks up from the widest water. It is not mentioned anywhere.
static void draw_serpent(BoatMinimapLayer *layer, double clock)
{
    int x = layer->lair_x;
    const int y = layer->lair_y;
    const double age = fmod(clock, 38) - 9, stay = 7;
    if (age < 0 || age > stay || !x)
        return;
    const int up = (int)lround(fmin(1, fmin(age, stay - age)) * 4); // Pixels above the water.
    x += (int)(age * 1.2) - 4;
    for (int part = 0; part < 4; ++part) {
        const int bob = (int)lround(sin(clock * 4 - part * 1.4) * .8);
        const int high = up - (part ? 1 + part / 2 : 0) + bob, left = x - part * 4;
        for (int k = 0; k < high; ++k)
            for (int dx = 0; dx < (part ? 3 : 2); ++dx)
                if (shade_at(layer, left + dx, y - k) && (dx != 1 || !part || k + 1 >= high))
                    boat_minimap_dot(layer, left + dx, y - k, scales);
        if (high > 0 && shade_at(layer, left - 1, y + 1))
            for (int dx = -1; dx < 4; ++dx)
                boat_minimap_dot(layer, left + dx, y + 1, white);
        if (!part && high > 2) { // A snout and an eye.
            boat_minimap_dot(layer, left + 2, y - high + 1, scales);
            boat_minimap_dot(layer, left + 3, y - high + 1, scales);
            boat_minimap_dot(layer, left + 1, y - high + 1, ink);
        }
    }
}

// --- all of it -------------------------------------------------------------------------------

static void draw_water(const BoatMinimapLayer *layer, double clock)
{
    BoatColor *frame = (BoatColor *)layer->frame.pixels;
    for (int y = 0; y < layer->base.height; ++y)
        for (int x = 0; x < layer->base.width; ++x) {
            const int shade = layer->shade[y * layer->base.width + x];
            const int across = x + layer->origin_x, down = y + layer->origin_y;
            if (shade)
                frame[(y + TRIM) * layer->frame.width + x + TRIM] = shade == SURF
                    ? boat_chart_surf(across, down, clock)
                    : boat_chart_sea(shade - SEA, across, down, clock);
        }
}

void boat_minimap_cartoon_places(BoatMinimap *minimap, const BoatGeneratedWorld *world)
{
    for (size_t n = 0; world->places && n < world->place_count && n < BOAT_MINIMAP_KINDS; ++n)
        minimap->kinds[n] = (unsigned char)kind_of(world, world->places[n].position);
    for (int n = 0; n < BOAT_MINIMAP_KINDS; ++n)
        minimap->found[n] = -1;
}

void boat_minimap_cartoon_compose(BoatMinimap *minimap, BoatMinimapMode mode,
    const BoatGeneratedWorld *world, BoatVec2 position, float heading)
{
    BoatMinimapLayer *layer = &minimap->layers[mode];
    const bool chart = mode != BOAT_MINIMAP_CORNER, close = mode == BOAT_MINIMAP_CLOSE;
    draw_water(layer, minimap->clock);
    if (chart)
        draw_serpent(layer, minimap->clock);
    if (chart && minimap->sailed)
        draw_sailed(minimap, layer);
    draw_crafts(layer, world->life, minimap->time);
    draw_paper(minimap, layer, chart);
    draw_track(minimap, layer, close);
    if (chart && minimap->way)
        draw_way(minimap, layer);
    draw_places(minimap, layer, world);
    draw_boats(minimap, layer, world,
        !chart      ? NULL
            : close ? minimap->close_names
                    : minimap->names);
    if (chart && minimap->bound)
        draw_bound(minimap, layer, world);
    if (chart)
        draw_names(minimap, layer, world, position, close);
    draw_player(layer, position, heading, minimap->clock, chart);
}
