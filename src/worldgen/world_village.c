#include "core/boat_route_math.h"
#include "worldgen/world_random.h"
#include "worldgen/world_shape.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

// Villages with a look of their own: painted homes with steep gables, stilt cabins along a timber
// wharf, drying racks and a landmark. All stand on the plan's own parcels and docks. Drawn around
// the origin of the frame, which is their rectangle, or a dock with x across it and z along.

enum { LOOKS = 6, PAINTS = 5, ROOFS = 5, WALLS = 7, PITCHES = 4, CABINS = 4, NAME = 64 };

#define DECK SETTLE_DECK
#define HALF SETTLE_DOCK_HALF

static const SettleColour white = { 255, 249, 218 }, pine = { 187, 142, 90 }, tar = { 81, 57, 46 },
                          slate = { 64, 69, 77 };

typedef struct {
    SettleColour paint[PAINTS]; // The first is the commonest.
    SettleColour cabin[CABINS]; // One in three takes each of the last ones.
    SettleColour roof[ROOFS], trim;
    double wall[WALLS], pitch[PITCHES];
    bool church;
    Landmark landmark;
    SettleColour flag[2];
} VillageLook;

static const VillageLook looks[LOOKS] = {
    // SALTVIK: white, ochre and red under slate.
    { .paint = { { 255, 249, 218 }, { 251, 166, 49 }, { 222, 52, 37 }, { 119, 164, 170 },
          { 176, 44, 35 } },
        .cabin = { { 222, 52, 37 }, { 251, 166, 49 }, { 191, 39, 32 }, { 222, 52, 37 } },
        .roof
        = { { 64, 69, 77 }, { 112, 67, 55 }, { 85, 91, 94 }, { 169, 65, 39 }, { 64, 69, 77 } },
        .trim = { 255, 249, 218 },
        .wall = { 4.65, 7.25, 4.35, 7.5, 5.2, 4.4, 4.6 },
        .pitch = { .49, .43, .52, .45 },
        .flag = { { 222, 52, 37 }, { 255, 249, 218 } } },
    // HAMNHOLM: a harbour in blues, with a light on the wharf.
    { .paint = { { 62, 116, 168 }, { 246, 240, 216 }, { 241, 190, 72 }, { 96, 168, 176 },
          { 44, 78, 122 } },
        .cabin = { { 52, 104, 158 }, { 246, 240, 216 }, { 241, 190, 72 }, { 40, 74, 118 } },
        .roof
        = { { 188, 78, 46 }, { 72, 78, 88 }, { 204, 96, 54 }, { 188, 78, 46 }, { 92, 98, 104 } },
        .trim = { 255, 252, 236 },
        .wall = { 7.3, 4.4, 4.7, 4.3, 7.1, 4.5, 5.0 },
        .pitch = { .44, .5, .42, .47 },
        .landmark = LIGHTHOUSE,
        .flag = { { 44, 98, 168 }, { 255, 214, 84 } } },
    // KYRKVIK: the church bay, in cream and moss.
    { .paint = { { 250, 226, 158 }, { 172, 58, 44 }, { 134, 160, 104 }, { 250, 246, 230 },
          { 226, 150, 84 } },
        .cabin = { { 172, 58, 44 }, { 250, 214, 128 }, { 120, 146, 96 }, { 156, 48, 40 } },
        .roof
        = { { 58, 56, 60 }, { 74, 70, 72 }, { 128, 70, 52 }, { 58, 56, 60 }, { 104, 62, 50 } },
        .trim = { 255, 250, 232 },
        .wall = { 4.4, 4.8, 7.2, 4.5, 4.3, 5.3, 4.6 },
        .pitch = { .58, .52, .62, .55 },
        .church = true,
        .flag = { { 250, 206, 78 }, { 60, 112, 88 } } },
    // NORDVAG: red under turf, and proud of a fish.
    { .paint
        = { { 184, 46, 36 }, { 206, 66, 42 }, { 150, 40, 36 }, { 244, 236, 212 }, { 98, 72, 58 } },
        .cabin = { { 98, 72, 58 }, { 206, 66, 42 }, { 74, 58, 50 }, { 184, 46, 36 } },
        .roof = { { 112, 156, 70 }, { 96, 140, 62 }, { 128, 166, 78 }, { 112, 156, 70 },
            { 88, 128, 60 } },
        .trim = { 255, 248, 224 },
        .wall = { 4.3, 4.5, 4.2, 5.0, 4.4, 4.3, 4.7 },
        .pitch = { .42, .46, .4, .44 },
        .landmark = COD,
        .flag = { { 112, 156, 70 }, { 255, 248, 224 } } },
    // GRYTHOLM: named after a cooking pot, and painted by its cook.
    { .paint = { { 246, 150, 138 }, { 250, 196, 92 }, { 146, 200, 172 }, { 252, 242, 214 },
          { 178, 150, 196 } },
        .cabin = { { 240, 128, 70 }, { 146, 200, 172 }, { 246, 150, 138 }, { 250, 196, 92 } },
        .roof
        = { { 146, 62, 52 }, { 96, 84, 100 }, { 176, 80, 58 }, { 146, 62, 52 }, { 84, 92, 104 } },
        .trim = { 255, 252, 240 },
        .wall = { 5.2, 4.4, 7.4, 4.5, 4.8, 7.1, 4.4 },
        .pitch = { .48, .56, .5, .44 },
        .landmark = POT,
        .flag = { { 240, 128, 70 }, { 146, 200, 172 } } },
    // SKARVIK: tarred walls and yellow, like the cormorants it is named after.
    { .paint
        = { { 70, 64, 66 }, { 252, 206, 84 }, { 92, 84, 82 }, { 244, 238, 220 }, { 70, 64, 66 } },
        .cabin = { { 70, 64, 66 }, { 252, 206, 84 }, { 92, 84, 82 }, { 70, 64, 66 } },
        .roof = { { 150, 158, 160 }, { 118, 126, 130 }, { 172, 92, 56 }, { 150, 158, 160 },
            { 104, 112, 118 } },
        .trim = { 255, 250, 230 },
        .wall = { 4.5, 7.2, 4.6, 4.4, 5.1, 4.3, 7.3 },
        .pitch = { .5, .46, .54, .5 },
        .landmark = CORMORANT,
        .flag = { { 70, 64, 66 }, { 252, 206, 84 } } },
};

static const VillageLook *look_of(const Settlement *plan)
{
    return &looks[(plan->look - 1) % LOOKS];
}

void world_dress(Settlement *plan, int look, bool keep_houses)
{
    static const uint8_t shares[16] = { 0, 1, 2, 0, 3, 1, 0, 4, 2, 0, 1, 3, 0, 2, 1, 4 };
    plan->look = look;
    const VillageLook *l = look_of(plan);
    for (int32_t n = 0; n < plan->house_count && !keep_houses; ++n)
        plan->houses[n].colour = l->paint[shares[(n * 5 + n / 16) % 16]];
    for (int32_t n = 0; n < plan->shed_count; ++n) {
        // Grouped by hand rather than drawn from the settlement's random numbers.
        bool second = n == 1 || n == 3 || n == 7 || n == 8;
        plan->sheds[n].colour = l->cabin[second ? 1 : n % 3 ? n % 2 * 3 : 2];
    }
}

// --- what moves ------------------------------------------------------------------------------

void world_add_prop(WorldDrawing *d, WorldPropKind kind, SurfacePoint at, double angle, double size,
    SettleColour colour, SettleColour second, uint32_t seed)
{
    WorldLife *life = d->life;
    if (!life || life->prop_count == WORLD_PROPS)
        return;
    const SiteRect none = { .c = 1 }, *f = d->frame ? d->frame : &none;
    // Local +z at ANGLE, turned by the frame and then reflected.
    double lx = sin(angle), lz = cos(angle);
    life->props[life->prop_count++] = (WorldProp) { .kind = (int32_t)kind,
        .at = { -(f->x + f->c * at.x - f->s * at.z), at.y, f->z + f->s * at.x + f->c * at.z },
        .angle = atan2(-(f->c * lx - f->s * lz), f->s * lx + f->c * lz),
        .size = size,
        .colour = colour,
        .second = second,
        .seed = seed };
}

void world_add_lantern(WorldDrawing *d, SurfacePoint at, double width)
{
    WorldLife *life = d->life;
    if (!life || life->lantern_count == WORLD_LANTERNS)
        return;
    const SiteRect *f = d->frame;
    life->lanterns[life->lantern_count++] = (WorldLantern) {
        { -(f->x + f->c * at.x - f->s * at.z), at.y, f->z + f->s * at.x + f->c * at.z }, width
    };
}

static void chimney_smoke(WorldDrawing *d, SurfacePoint top, uint32_t seed)
{
    if (seed % 3)
        world_add_prop(d, WORLD_SMOKE, top, 0, 1, (SettleColour) { 250, 249, 244 },
            (SettleColour) { 236, 236, 232 }, seed);
}

static void flagpole(WorldDrawing *d, double x, double z, double base, double height,
    const VillageLook *look, uint32_t seed)
{
    world_box(d, x, z, 0.2, 0.2, base - 0.4, height + 0.4, white);
    world_box(d, x, z, 0.36, 0.36, base + height, 0.3, (SettleColour) { 244, 190, 62 });
    world_add_prop(d, WORLD_FLAG, (SurfacePoint) { x, base + height - 0.1, z }, 0, 2.4,
        look->flag[0], look->flag[1], seed);
}

// --- homes -----------------------------------------------------------------------------------

static double terrain(const WorldDrawing *d, double x, double z)
{
    const SiteRect *f = d->frame;
    double y = land_map_height(d->land, f->x + f->c * x - f->s * z, f->z + f->s * x + f->c * z);
    return isnan(y) ? world_ground(d, x, z) : y;
}

static int entry_of(const SettleHouse *h)
{
    return h->joined
            && (h->door.x - h->rect.x) * h->rect.c + (h->door.z - h->rect.z) * h->rect.s < 0
        ? -1
        : 1;
}

// The footway ends 1.6 m outside the gable. Step down from the sill to meet it.
static double porch(
    WorldDrawing *d, double front, int entry, double base, SettleColour rail, SettleColour roof)
{
    double ground = terrain(d, front + entry * 1.6, 0);
    for (int i = 0; i < 4; ++i) {
        double x = front + entry * (0.21 + 0.42 * i);
        double top = base + (ground + 0.12 - base) * i / 4, bottom = terrain(d, x, 0) - 0.2;
        world_box(d, x, 0, 0.42, 2, bottom, top - bottom, (SettleColour) { 205, 182, 146 });
    }
    world_box(d, front + entry * 0.5, 0, 1.15, 2.45, base + 3.1, 0.24, roof);
    for (int side = -1; side <= 1; side += 2) {
        double z = side * 0.92, end = front + entry * 1.58;
        world_box(d, end, z, 0.22, 0.22, ground, 1.24, rail);
        world_slab(d,
            (SurfacePoint[]) { { front, base + 1, z - 0.12 }, { front, base + 1, z + 0.12 },
                { end, ground + 1.18, z + 0.12 }, { end, ground + 1.18, z - 0.12 } },
            0.2, rail);
    }
    return ground;
}

static bool light(SettleColour c) { return c.r + c.g + c.b > 660; }

static void home(WorldDrawing *d, const Settlement *plan, int n, const char *name)
{
    const VillageLook *look = look_of(plan);
    const SettleHouse *h = &plan->houses[n];
    const int entry = entry_of(h);
    HouseStyle style = { .wall = look->wall[n % WALLS],
        .pitch = look->pitch[n % PITCHES],
        .roof = look->roof[n % ROOFS],
        .trim = light(h->colour) ? (SettleColour) { 54, 95, 98 } : look->trim,
        .entry = entry,
        .lean = true };
    double base = world_draw_house(d, h, name, &style), front = entry * h->rect.half_x;
    porch(d, front, entry, base, style.trim, style.roof);
    WorldRandom random = world_random((uint32_t)n, (uint32_t)plan->look);
    const uint32_t seed = (uint32_t)world_draw(&random);
    if (2 * h->rect.half_x >= HOUSE_CHIMNEY)
        chimney_smoke(d,
            (SurfacePoint) { 2 * h->rect.half_x * 0.23,
                base + style.wall + 2 * h->rect.half_z * style.pitch + 1.1, 0.7 },
            seed);
    if (n % 9 == 4) {
        double x = front + entry * 2.6, z = 3.1;
        flagpole(d, x, z, terrain(d, x, z), 7.5, look, seed);
    }
}

// Two posts and a line along the wall, unless a footway passes there.
static void washing(WorldDrawing *d, const Settlement *plan, int n)
{
    const SiteRect *f = &plan->houses[n].rect;
    const double z = f->half_z + 2.2, reach = 2.7;
    AtlasPoint middle = { f->x - f->s * z, f->z + f->c * z };
    for (int32_t k = 0; k < plan->path_count; ++k)
        if (atlas_segment_distance(plan->paths[k].a, plan->paths[k].b, middle.x, middle.z)
            < reach + 1.2)
            return;
    for (int32_t k = 0; k < plan->house_count; ++k)
        if (k != n
            && hypot(plan->houses[k].rect.x - middle.x, plan->houses[k].rect.z - middle.z) < 9)
            return;
    double a = terrain(d, -reach, z), b = terrain(d, reach, z);
    if (fabs(a - b) > 1.6)
        return;
    double top = fmax(a, b) + 2.3;
    world_box(d, -reach, z, 0.2, 0.2, a - 0.4, top - a + 0.5, pine);
    world_box(d, reach, z, 0.2, 0.2, b - 0.4, top - b + 0.5, pine);
    world_add_prop(d, WORLD_WASHING, (SurfacePoint) { -reach, top, z }, BOAT_ROUTE_PI / 2,
        2 * reach, white, look_of(plan)->paint[2], (uint32_t)n * 7919 + (uint32_t)plan->look);
}

// The house nearest the middle of the village.
static int church_of(const Settlement *plan)
{
    double x = 0, z = 0, least = INFINITY;
    int best = -1;
    if (!plan->look || !look_of(plan)->church)
        return -1;
    for (int32_t n = 0; n < plan->house_count; ++n) {
        x += plan->houses[n].rect.x / plan->house_count;
        z += plan->houses[n].rect.z / plan->house_count;
    }
    for (int32_t n = 0; n < plan->house_count; ++n) {
        double far = hypot(plan->houses[n].rect.x - x, plan->houses[n].rect.z - z);
        if (far < least) {
            least = far;
            best = (int)n;
        }
    }
    return best;
}

static void church(WorldDrawing *d, const SettleHouse *plan, const char *name)
{
    SettleHouse h = *plan;
    h.colour = (SettleColour) { 255, 252, 240 };
    const SettleColour dark = { 52, 56, 64 }, gold = { 250, 200, 70 };
    const int entry = entry_of(&h);
    const HouseStyle style = { .wall = 5.6,
        .pitch = 0.8,
        .roof = dark,
        .trim = { 214, 218, 214 },
        .entry = entry,
        .lean = true };
    double base = world_draw_house(d, &h, name, &style);
    const double wide = 3.6, x = entry * (h.rect.half_x - 1.2), front = x + entry * wide / 2;
    double low = fmin(terrain(d, front, -wide / 2), terrain(d, front, wide / 2)) - 0.5;
    const double top = base + 13.5;
    world_box(d, x, 0, wide, wide, low, top - low, h.colour);
    world_box(d, x, 0, wide + 0.5, wide + 0.5, top, 0.4, dark);
    world_box(d, front + entry * 0.05, 0, 0.12, 1.5, base, 2.9, (SettleColour) { 126, 52, 40 });
    for (int side = -1; side <= 1; side += 2) { // The belfry's shutters and a clock.
        world_box(d, x, side * (wide / 2 + 0.03), 1.3, 0.1, top - 3, 2.2, dark);
        world_box(d, x + side * (wide / 2 + 0.03), 0, 0.1, 1.3, top - 3, 2.2, dark);
    }
    world_box(d, front + entry * 0.06, 0, 0.12, 1.6, top - 5.6, 1.6, gold);
    world_box(d, front + entry * 0.13, 0, 0.12, 0.2, top - 4.9, 0.8, dark);
    const double h2 = wide / 2 + 0.1, spire = top + 9;
    SurfacePoint tip = { x, spire, 0 },
                 corner[4] = { { x - h2, top + 0.4, -h2 }, { x + h2, top + 0.4, -h2 },
                     { x + h2, top + 0.4, h2 }, { x - h2, top + 0.4, h2 } };
    for (int i = 0; i < 4; ++i)
        world_face(d, corner[i], tip, corner[(i + 1) % 4], world_shade(dark, i * 6));
    world_box(d, x, 0, 0.16, 0.16, spire - 0.5, 2.4, gold);
    world_box(d, x, 0, 0.16, 1.1, spire + 0.9, 0.2, gold);
    porch(d, front, entry, base, style.trim, dark);
}

// --- stilt cabins ----------------------------------------------------------------------------

typedef struct {
    double x, z;
    int side; // Of a side wall, or 0 for the front.
} Sash;

static void sash_panel(WorldDrawing *d, Sash s, double y, double offset, double width,
    double height, SettleColour colour)
{
    if (s.side)
        world_box(d, s.x, s.z + s.side * offset, width, 0.1, y - height / 2, height, colour);
    else
        world_box(d, s.x - offset, s.z, 0.1, width, y - height / 2, height, colour);
}

// A chunky painted surround and mullion, with static blue glass.
static void sash(WorldDrawing *d, Sash s, double y)
{
    sash_panel(d, s, y, 0.07, 1.48, 1.68, white);
    sash_panel(d, s, y, 0.13, 1.08, 1.27, (SettleColour) { 55, 102, 127 });
    sash_panel(d, s, y, 0.19, 0.12, 1.3, white);
}

// Local x points uphill. Closed cabins stand back a little and every open work bay is kept clear.
// Cabin 6 of Saltvik is the fisher's home. Its front sash has static glass, so that the game can
// light it by whether anyone is in: see src/render/saltvik_home.h and the Saltvik layout test.
static void cabin(WorldDrawing *d, const Settlement *plan, int n)
{
    static const double inset[] = { .58, .92, .42, .62 }, recess[] = { .6, 1.5, .15, .95 },
                        walls[] = { 4.65, 3.65, 4.05, 3.45, 4.1 };
    const SettleShed *shed = &plan->sheds[n];
    const bool bay = shed->open_bay;
    const SettleColour paint = shed->colour;
    const double wide = 2 * shed->rect.half_z, opening = fmin(5.4, wide - 2);
    const double half = wide / 2 - (bay ? .16 : inset[n % 4]), back = shed->rect.half_x;
    const double front = -back + (bay ? 0 : recess[n % 4]), base = fmax(shed->floor, 2.2);
    const double wall = walls[(n + plan->look - 1) % 5], eave = base + wall;
    const double peak = eave + half * (n % 3 ? .88 : .99);
    const double length = back - front, mid = (front + back) / 2;

    // Floor joists and two rows of piles, with steps up from the wharf.
    world_box(d, 0, 0, back * 2, 2 * half, base - .3, .3, pine);
    for (int s = -1; s <= 1; s += 2)
        for (int i = -1; i <= 1; ++i)
            world_box(d, i * (back - .24), s * (half - .28), .46, .46, -.2, base, tar);
    double door = bay || n % 2 == 0 ? 0 : -1.32;
    for (int i = 0; i < 3; ++i)
        world_box(d, -back - .75 + .3 * i, door, .3, bay ? opening : 2.2, DECK,
            (base - DECK) * (i + 1) / 3, pine);

    world_box(
        d, back - .1, 0, .2, 2 * half, base, wall, bay ? (SettleColour) { 59, 39, 36 } : paint);
    for (int s = -1; s <= 1; s += 2) {
        world_box(d, mid, s * (half - .1), length, .2, base, wall, paint);
        world_box(d, front + .07, s * (half - .12), .36, .34, base, wall, white);
        for (int i = -1; i <= 1 && !bay; i += 2)
            sash(d, (Sash) { mid + i * 1.9, s * half, s }, base + 1.82);
    }
    if (bay) {
        for (int s = -1; s <= 1; s += 2) {
            world_box(d, front + .1, s * (half + opening / 2) / 2, .2, half - opening / 2, base,
                wall, paint);
            world_box(d, front - .06, s * (opening / 2 + .12), .18, .24, base, 3.18, white);
        }
        world_box(d, front + .1, 0, .2, opening, base + 3, wall - 3, paint);
        world_box(d, front - .06, 0, .18, opening + .48, base + 3, .22, white);
    } else {
        world_box(d, front + .1, 0, .2, 2 * half, base, wall, paint);
        world_box(d, front - .06, door, .14, 1.6, base, 2.72, white);
        world_box(d, front - .14, door, .12, 1.22, base, 2.5, (SettleColour) { 36, 80, 77 });
        if (door) {
            sash(d, (Sash) { front, 1.13, 0 }, base + 1.72);
            world_box(d, front - .45, door, 1.12, 2.15, base + 2.78, .24, slate);
        } else {
            for (int s = -1; s <= 1; s += 2)
                sash(d, (Sash) { front, s * (half / 2 + .41), 0 }, base + 1.72);
        }
        world_box(d, mid + 1, .84, .72, .78, peak - 1.4, 2.65, tar);
        chimney_smoke(d, (SurfacePoint) { mid + 1, peak + 1.25, .84 },
            (uint32_t)(n * 31 + plan->look * 7 + 1));
    }
    for (int end = 0; end < 2; ++end) {
        double x = end ? back : front;
        SurfacePoint a = { x, eave, -half }, b = { x, peak, 0 }, c = { x, eave, half };
        world_face(d, end ? c : a, b, end ? a : c, paint);
    }
    sash(d, (Sash) { front, 0, 0 }, eave + .6);
    for (int s = -1; s <= 1; s += 2) {
        double edge = s * (half + .15);
        for (int i = 0; i < 2; ++i) {
            double x0 = i ? front - .51 : front - .34, x1 = i ? front - .34 : back + .3;
            world_slab(d,
                (SurfacePoint[]) { { x0, peak + .28, 0 }, { x1, peak + .28, 0 },
                    { x1, eave + .1, edge }, { x0, eave + .1, edge } },
                i ? .4 : .28, i ? white : slate);
        }
    }
}

// --- docks -----------------------------------------------------------------------------------

// A pair of crossed trestles carrying rows of stockfish.
static void rack(WorldDrawing *d, double z, double scale)
{
    for (int i = 0; i < 2; ++i) {
        double x = i ? .3 : -1.35;
        for (int side = -1; side <= 1; side += 2) {
            double foot = z + side * 1.87 * scale, tip = z - side * .28 * scale;
            double top = DECK + 4.7 * scale;
            world_slab(d,
                (SurfacePoint[]) { { x - .14, DECK, foot }, { x + .14, DECK, foot },
                    { x + .14, top, tip }, { x - .14, top, tip } },
                .56, pine);
        }
    }
    world_box(d, -.52, z, 2.48, .25, DECK + 3.96 * scale, .26, pine);
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; ++k) {
            double h = k ? 2.87 : 1.62, rail = z + s * (1.87 - h * .46) * scale;
            world_box(d, -.52, rail, 2.48, .22, DECK + h * scale, .22, pine);
            for (int i = 0; i < 4; ++i)
                world_box(d, i * .48 - 1.27, rail + s * .13, .25, .26, DECK + (h - .84) * scale,
                    .92 * scale,
                    i % 2 ? (SettleColour) { 230, 202, 144 } : (SettleColour) { 194, 164, 107 });
        }
    }
}

// The cabins along a dock: their number, the width of each and where they end along it.
typedef struct {
    int count;
    double width, end;
} Row;

static double dock_length(SettleLine k)
{
    double dx = k.b.x - k.a.x, dz = k.b.z - k.a.z;
    return sqrt(dx * dx + dz * dz);
}

static SiteRect dock_frame(SettleLine k)
{
    double length = dock_length(k);
    return (SiteRect) { k.a.x, k.a.z, 0, 0, (k.b.z - k.a.z) / length, -(k.b.x - k.a.x) / length };
}

static AtlasPoint in_frame(const SiteRect *f, AtlasPoint p)
{
    double x = p.x - f->x, z = p.z - f->z;
    return (AtlasPoint) { f->c * x + f->s * z, -f->s * x + f->c * z };
}

static Row row_of(const Settlement *plan, SettleLine dock)
{
    const SiteRect f = dock_frame(dock);
    Row row = { 0 };
    for (int32_t n = 0; n < plan->shed_count; ++n) {
        const SiteRect *shed = &plan->sheds[n].rect;
        AtlasPoint at = in_frame(&f, (AtlasPoint) { shed->x, shed->z });
        if (fabs(at.x - HALF - shed->half_x) > .1 || at.z < 0 || at.z > dock_length(dock))
            continue;
        ++row.count;
        row.width = 2 * shed->half_z;
        row.end = fmax(row.end, at.z + shed->half_z);
    }
    return row;
}

static void timber_dock(WorldDrawing *d, SettleLine dock, bool wharf, bool finger)
{
    static const SettleColour planks[] = { { 187, 142, 90 }, { 175, 132, 93 }, { 189, 147, 107 } };
    const double length = dock_length(dock) - (finger ? HALF : 0);
    if (wharf) // Recess the shaded bank behind the braces, where the hillside meets the deck.
        world_box(
            d, 0, length / 2, 2.32, length - 1.1, -.7, DECK + .54, (SettleColour) { 54, 68, 67 });
    world_box(d, 0, length / 2, HALF * 2, length, DECK - .32, .3, tar);
    int count = (int)ceil(length / .52);
    for (int i = 0; i < count; ++i) {
        double a = i * length / count, b = (i + 1) * length / count;
        world_quad(d, (SurfacePoint) { -HALF, DECK, a }, (SurfacePoint) { -HALF, DECK, b },
            (SurfacePoint) { HALF, DECK, b }, (SurfacePoint) { HALF, DECK, a }, planks[i % 3]);
    }
    int spans = (int)ceil(length / 4.6);
    for (int i = 0; i <= spans; ++i) {
        double z = .32 + i * (length - .64) / spans;
        const bool bollard = i % 2 == 0 && !wharf;
        for (int s = -1; s <= 1; s += 2) {
            double x = s * (HALF - .31), top = DECK + (bollard ? .82 : .08);
            world_box(d, x, z, .5, .5, -.4, top + .4, tar);
            if (bollard)
                world_box(d, x, z, .54, .54, top, .2, white);
            if (i < spans)
                world_slab(d,
                    (SurfacePoint[]) { { x - .14, .2, z }, { x + .14, .2, z },
                        { x + .14, 1.46, z + 1.5 }, { x - .14, 1.46, z + 1.5 } },
                    .34, pine);
        }
    }
}

void world_draw_jetty(WorldDrawing *d, SettleLine dock, bool wharf)
{
    const SiteRect frame = dock_frame(dock);
    d->frame = &frame;
    timber_dock(d, dock, false, wharf);
    d->frame = NULL;
}

// Whether the deck around Z along dock K is free of the other docks' ends.
static bool apron_free(const Settlement *plan, int32_t k, double z, double half)
{
    const SiteRect f = dock_frame(plan->docks[k]);
    if (z - half < 0 || z + half > dock_length(plan->docks[k]))
        return false;
    for (int32_t n = 0; n < plan->dock_count; ++n) {
        AtlasPoint end = in_frame(&f, plan->docks[n].b);
        if (n != k && fabs(end.x) < HALF + 1 && fabs(end.z - z) < half + HALF)
            return false;
    }
    return true;
}

// Along the wharf past the cabins, or -1 where there is no room.
static double landmark_at(const Settlement *plan, int32_t k, Row row)
{
    for (double z = row.end + LANDMARK_HALF + .4; z < dock_length(plan->docks[k]); z += .5)
        if (apron_free(plan, k, z, LANDMARK_HALF))
            return z;
    return -1;
}

void world_draw_village_dock(WorldDrawing *d, const Settlement *plan, int32_t k)
{
    const SettleLine dock = plan->docks[k];
    const Row row = row_of(plan, dock);
    const VillageLook *look = look_of(plan);
    const SiteRect frame = dock_frame(dock);
    const double length = dock_length(dock);
    d->frame = &frame;
    timber_dock(d, dock, row.count, !row.count);
    if (row.count) {
        // A small rack at the near end leaves the first doorway visible. On the longest row the
        // second one fits between two cabins, clear of the finger's end.
        rack(d, 1.56, .76);
        double landmark = look->landmark ? landmark_at(plan, k, row) : -1;
        if (row.count == 6)
            rack(d, 2 + 3 * row.width, 1);
        else if (landmark < 0 && apron_free(plan, k, length - 3, 1.9))
            rack(d, length - 3, 1);
        if (landmark >= 0)
            world_draw_landmark(
                d, look->landmark, landmark, (uint32_t)plan->look * 101 + (uint32_t)k);
        flagpole(
            d, -HALF + .35, length - .5, DECK, 8, look, (uint32_t)plan->look * 13 + (uint32_t)k);
    }
    d->frame = NULL;
}

void world_draw_village(WorldDrawing *d, const Settlement *plan)
{
    char place[sizeof(plan->name)] = { 0 }, name[NAME];
    for (size_t i = 0; i + 1 < sizeof(place) && plan->name[i]; ++i)
        place[i] = (char)tolower((unsigned char)plan->name[i]);
    const int holy = church_of(plan);
    for (int32_t n = 0; n < plan->house_count; ++n) {
        snprintf(name, sizeof(name), "archipelago/%s/house/%d", place, (int)n);
        d->frame = &plan->houses[n].rect;
        if (n == holy) {
            church(d, &plan->houses[n], name);
            continue;
        }
        home(d, plan, (int)n, name);
        if (n % 3 == 1)
            washing(d, plan, (int)n);
    }
    for (int32_t n = 0; n < plan->shed_count; ++n) {
        d->frame = &plan->sheds[n].rect;
        cabin(d, plan, (int)n);
    }
    d->frame = NULL;
}

// --- residents -------------------------------------------------------------------------------

enum { WALKERS = 9, CORNERS = 8 };

static const SettleColour coats[] = { { 238, 66, 27 }, { 255, 203, 0 }, { 44, 98, 168 },
    { 96, 168, 96 }, { 232, 120, 150 }, { 250, 246, 230 }, { 110, 74, 140 }, { 24, 140, 150 } };

static double apart(AtlasPoint a, AtlasPoint b) { return hypot(a.x - b.x, a.z - b.z); }

static void add_resident(WorldDrawing *d, WorldResident *r, WorldRandom *random)
{
    WorldLife *life = d->life;
    if (!life || life->resident_count == WORLD_RESIDENTS)
        return;
    double length = 0;
    for (int32_t i = 1; i < r->count; ++i)
        length += apart((AtlasPoint) { r->points[i - 1].x, r->points[i - 1].z },
            (AtlasPoint) { r->points[i].x, r->points[i].z });
    r->pause = world_between(random, 8, 26);
    r->period = 2 * r->pause + 2 * length / world_between(random, 1.0, 1.5);
    r->phase = world_between(random, 0, r->period);
    r->coat = coats[world_below(random, sizeof(coats) / sizeof(coats[0]))];
    life->residents[life->resident_count++] = *r;
}

// From the door of path FIRST along the network towards the water. Returns the corners.
static int route_down(const Settlement *plan, int32_t first, AtlasPoint corners[CORNERS])
{
    bool used[SETTLE_PATHS] = { 0 };
    const AtlasPoint water = plan->dock_count ? plan->docks[0].a : plan->centre;
    int count = 0;
    corners[count++] = plan->paths[first].b;
    corners[count++] = plan->paths[first].a;
    used[first] = true;
    double length = apart(corners[0], corners[1]);
    while (count < CORNERS && length < 70) {
        AtlasPoint at = corners[count - 1];
        int32_t next = -1;
        AtlasPoint to = { 0 };
        double least = apart(at, water);
        for (int32_t k = 0; k < plan->path_count; ++k) {
            const SettleLine *p = &plan->paths[k];
            if (used[k] || atlas_segment_distance(p->a, p->b, at.x, at.z) > .1)
                continue;
            for (int end = 0; end < 2; ++end) {
                AtlasPoint e = end ? p->b : p->a;
                if (apart(e, water) < least - 1) {
                    least = apart(e, water);
                    next = k;
                    to = e;
                }
            }
        }
        if (next < 0)
            break;
        used[next] = true;
        length += apart(at, to);
        corners[count++] = to;
    }
    return count;
}

static void walker(WorldDrawing *d, const Settlement *plan, int32_t path, WorldRandom *random)
{
    AtlasPoint corners[CORNERS];
    const int count = route_down(plan, path, corners);
    double total = 0;
    for (int i = 1; i < count; ++i)
        total += apart(corners[i - 1], corners[i]);
    if (total < 6)
        return;
    WorldResident r = { .count = 0 };
    const int spare = WORLD_WALK - count;
    for (int i = 0; i < count; ++i) {
        // Follow the ground between the corners too.
        int pieces = i ? 1 + (int)(spare * apart(corners[i - 1], corners[i]) / total) : 1;
        for (int k = 1; k <= pieces; ++k) {
            AtlasPoint a = corners[i ? i - 1 : 0], b = corners[i];
            double t = (double)k / pieces, x = a.x + (b.x - a.x) * t, z = a.z + (b.z - a.z) * t;
            double y = land_map_height(d->land, x, z);
            if (isnan(y))
                return;
            r.points[r.count++] = (SurfacePoint) { x, y + .1, z };
        }
    }
    r.carry = world_below(random, 4) == 0;
    add_resident(d, &r, random);
}

static void pacer(WorldDrawing *d, SettleLine dock, double x, double from, double to, bool carry,
    WorldRandom *random)
{
    const SiteRect f = dock_frame(dock);
    WorldResident r = { .count = 2, .carry = carry };
    for (int i = 0; i < 2; ++i) {
        double z = i ? to : from;
        r.points[i] = (SurfacePoint) { f.x + f.c * x - f.s * z, DECK, f.z + f.s * x + f.c * z };
    }
    add_resident(d, &r, random);
}

static bool open_ground(const Settlement *plan, double x, double z, double margin)
{
    for (int32_t n = 0; n < plan->house_count; ++n)
        if (site_rect_holds(plan->houses[n].rect, x, z, margin))
            return false;
    for (int32_t n = 0; n < plan->shed_count; ++n)
        if (site_rect_holds(plan->sheds[n].rect, x, z, margin))
            return false;
    return true;
}

// Potters about before house N, on its side towards the water.
static bool gardener(WorldDrawing *d, const Settlement *plan, int32_t n, WorldRandom *random)
{
    enum { STEPS = 6 };
    const SiteRect *f = &plan->houses[n].rect;
    AtlasPoint water = in_frame(f, plan->dock_count ? plan->docks[0].a : plan->centre);
    const double out = (water.z < 0 ? -1 : 1) * (f->half_z + 2.2);
    WorldResident r = { .count = STEPS + 1 };
    for (int i = 0; i <= STEPS; ++i) {
        double u = f->half_x * (2.0 * i / STEPS - 1);
        double x = f->x + f->c * u - f->s * out, z = f->z + f->s * u + f->c * out;
        double y = land_map_height(d->land, x, z);
        if (isnan(y) || y < .8 || !open_ground(plan, x, z, .8))
            return false;
        r.points[i] = (SurfacePoint) { x, y + .1, z };
    }
    add_resident(d, &r, random);
    return true;
}

void world_draw_residents(WorldDrawing *d, const Settlement *plan)
{
    WorldRandom random = world_random((uint32_t)plan->look + 1, (uint32_t)plan->rank + 77);
    if (!plan->look) { // One person looks after the boats of a harbour.
        if (plan->role != COAST_BOATHOUSE && plan->dock_count)
            pacer(d, plan->docks[plan->dock_count - 1], 0, 1.2, 9, false, &random);
        return;
    }
    const int32_t before = d->life ? d->life->resident_count : 0;
    int32_t doors = 0;
    for (int32_t n = 0; n < plan->path_count; ++n)
        for (int32_t k = 0; k < plan->house_count; ++k)
            if (plan->houses[k].joined && apart(plan->houses[k].door, plan->paths[n].b) < .1) {
                if (doors++ % (plan->house_count / WALKERS + 1) == 0)
                    walker(d, plan, n, &random);
                break;
            }
    // Steep ground may have few footways.
    int32_t about = d->life ? d->life->resident_count - before : WALKERS;
    for (int32_t n = 0; n < plan->house_count && about < WALKERS - 2; n += 3)
        about += !plan->houses[n].joined && gardener(d, plan, n, &random);
    for (int32_t k = 0, rows = 0; k < plan->dock_count; ++k) {
        const SettleLine dock = plan->docks[k];
        const Row row = row_of(plan, dock);
        const double length = dock_length(dock);
        // Saltvik's second wharf and its short finger belong to the fisher and the worker.
        const bool taken = plan->look == 1 && rows++ == 1 && row.count;
        if (row.count && !taken) // Between the racks.
            pacer(d, dock, -1.1, 4.4, 2 + (row.count == 6 ? 3 : row.count) * row.width - 2.6, k % 2,
                &random);
        else if (length > 14)
            pacer(d, dock, 0, 1.2, fmin(13, length - 6), false, &random);
    }
}
