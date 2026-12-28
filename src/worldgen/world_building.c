#include "worldgen/world_shape.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

// All are drawn around the origin of the frame, which is their rectangle.

enum { NAME = 64 };

// The CRC-32 of a name.
static uint32_t name_hash(const char *name)
{
    uint32_t crc = UINT32_MAX;
    for (; *name; ++name) {
        crc ^= (uint8_t)*name;
        for (int i = 0; i < 8; ++i)
            crc = crc >> 1 ^ (crc & 1 ? UINT32_C(0xEDB88320) : 0);
    }
    return ~crc;
}

static void add_window(WorldDrawing *d, SurfacePoint at, double nx, double nz, double width,
    double height, const char *name)
{
    if (d->window_count == d->window_room) {
        size_t room = d->window_room ? 2 * d->window_room : 256;
        WorldWindow *windows = realloc(d->windows, room * sizeof(*windows));
        if (!windows) {
            d->mesh->failed = true;
            return;
        }
        d->windows = windows;
        d->window_room = room;
    }
    const SiteRect *f = d->frame;
    d->windows[d->window_count++] = (WorldWindow) {
        { -(f->x + f->c * at.x - f->s * at.z), at.y, f->z + f->s * at.x + f->c * at.z },
        { -(f->c * nx - f->s * nz), 0, f->s * nx + f->c * nz },
        width,
        height,
        name_hash(name),
    };
}

typedef struct {
    double width, depth, base, wall, rise;
    SettleColour colour, roof, trim, ridge;
    const char *name;
    int windows;
    bool lean;
} House;

typedef enum { DOOR, PANE, ATTIC } Opening;

static void skirt(WorldDrawing *d, const House *h)
{
    // Stones follow the ground instead of one oversized plinth.
    for (int side = -1; side <= 1; side += 2) {
        for (int along_x = 1; along_x >= 0; --along_x) {
            double length = along_x ? h->width : h->depth;
            int pieces = (int)ceil(length / 2);
            for (int i = 0; i < pieces; ++i) {
                double offset = -length / 2 + (i + 0.5) * length / pieces;
                double x = along_x ? offset : side * h->width / 2;
                double z = along_x ? side * h->depth / 2 : offset;
                double low = fmax(0, world_ground(d, x, z) - 0.7), piece = length / pieces + 0.03;
                unsigned out = along_x ? side < 0 ? BOX_BACK_Z : BOX_FRONT_Z
                    : side < 0         ? BOX_BACK_X
                                       : BOX_FRONT_X;
                if (i == 0)
                    out |= along_x ? BOX_BACK_X : BOX_BACK_Z;
                if (i == pieces - 1)
                    out |= along_x ? BOX_FRONT_X : BOX_FRONT_Z;
                world_box_sides(d, x, z, along_x ? piece : 0.35, along_x ? 0.35 : piece, low,
                    fmax(0.15, h->base - low),
                    world_shade((SettleColour) { 119, 116, 106 }, (i + (side == 1)) % 3 * 7),
                    h->lean ? out | BOX_TOP : BOX_ALL);
            }
        }
    }
}

static SurfacePoint on_roof(const House *h, double x, double z, double top, double lift)
{
    return (SurfacePoint) { x,
        h->base + h->wall + h->rise * (1 - fabs(z) / (h->depth / 2)) + top + lift, z };
}

// A closed slab from the ridge down to the edge at FAR.
static void roof_strip(WorldDrawing *d, const House *h, double left, double right, double far,
    SettleColour colour, double lift)
{
    const double x[] = { left, right, right, left }, z[] = { 0, 0, far, far };
    SurfacePoint low[4], high[4];
    for (int i = 0; i < 4; ++i) {
        int k = far < 0 ? 3 - i : i; // Clockwise from above.
        low[k] = on_roof(h, x[i], z[i], 0, lift);
        high[k] = on_roof(h, x[i], z[i], 0.24, lift);
    }
    world_quad(d, low[0], low[1], low[2], low[3], world_shade(colour, -25));
    world_quad(d, high[3], high[2], high[1], high[0], colour);
    for (int j = 0; j < 4; ++j) {
        int k = (j + 1) % 4;
        world_quad(d, low[j], high[j], high[k], low[k], colour);
    }
}

static void roof(WorldDrawing *d, const House *h)
{
    const double gable = 0.7, eaves = 0.75, x0 = -h->width / 2, x1 = h->width / 2;
    for (int side = -1; side <= 1; side += 2) {
        double edge = side * (h->depth / 2 + eaves);
        roof_strip(d, h, x0 - gable, x1 + gable, edge, h->roof, 0);
        int courses = (int)ceil((h->depth / 2 + eaves) / 0.8);
        for (int row = 1; row < courses; ++row) {
            double near = side * (h->depth / 2 + eaves) * row / courses, far = near + side * 0.045;
            double left = x0 - gable + 0.26, right = x1 + gable - 0.26;
            SurfacePoint p[]
                = { on_roof(h, left, near, 0.255, 0), on_roof(h, right, near, 0.255, 0),
                      on_roof(h, right, far, 0.255, 0), on_roof(h, left, far, 0.255, 0) };
            SettleColour tile = world_shade(h->roof, -12);
            if (side > 0)
                world_quad(d, p[3], p[2], p[1], p[0], tile);
            else
                world_quad(d, p[0], p[1], p[2], p[3], tile);
        }
        const double boards[] = { x0 - gable - 0.03, x1 + gable - 0.21 };
        for (int i = 0; i < 2; ++i)
            roof_strip(d, h, boards[i], boards[i] + 0.24, edge, h->trim, 0.035);
        double eave = h->base + h->wall - h->rise * eaves / (h->depth / 2);
        world_box(d, 0, edge, h->width + 2 * gable + 0.06, 0.18, eave - 0.16, 0.34, h->trim);
    }
    world_box(d, 0, 0, h->width + 2 * gable + 0.05, 0.28, h->base + h->wall + h->rise + 0.20, 0.16,
        h->ridge);
}

// An opening in the wall at (x, z), which runs along x if ACROSS.
typedef struct {
    double x, z;
    bool across;
    int outward;
    bool lean;
} Wall;

static void panel(WorldDrawing *d, const Wall *w, double offset, double width, double height,
    double y, SettleColour colour)
{
    double out = w->outward * offset;
    const unsigned inner = w->across ? w->outward < 0 ? BOX_FRONT_Z : BOX_BACK_Z
        : w->outward < 0             ? BOX_FRONT_X
                                     : BOX_BACK_X;
    world_box_sides(d, w->across ? w->x : w->x + out, w->across ? w->z + out : w->z,
        w->across ? width : 0.09, w->across ? 0.09 : width, y, height, colour,
        w->lean ? BOX_ALL & ~inner : BOX_ALL);
}

// LIFT raises a pane to the next floor.
static void opening(
    WorldDrawing *d, House *h, double x, double z, bool across, Opening kind, double lift)
{
    static const AtlasPoint sizes[] = { { 1.45, 2.8 }, { 1.65, 1.95 }, { 1.1, 1.25 } };
    const SettleColour trim = h->trim;
    double width = sizes[kind].x, height = sizes[kind].z;
    double y
        = kind == DOOR ? h->base + 0.08 : h->base + (kind == ATTIC ? h->wall + 0.45 : 1.35 + lift);
    Wall w = { x, z, across, (across ? z : x) < 0 ? -1 : 1, h->lean };
    panel(d, &w, 0.07, width + 0.3, height + 0.28, y - 0.1, trim);
    if (kind == DOOR) {
        panel(d, &w, 0.14, width, height, y, (SettleColour) { 103, 59, 42 });
        panel(d, &w, 0.21, width - 0.25, 0.07, y + 0.65, trim);
        panel(d, &w, 0.21, width - 0.25, 0.07, y + 1.45, trim);
        return;
    }
    char name[NAME + 24];
    snprintf(name, sizeof(name), "%s/window/%d", h->name, h->windows++);
    SurfacePoint at
        = { across ? x : x + w.outward * 0.14, y + height / 2, across ? z + w.outward * 0.14 : z };
    add_window(d, at, across ? 0 : w.outward, across ? w.outward : 0, width, height, name);
    panel(d, &w, 0.21, 0.10, height, y, trim);
    panel(d, &w, 0.21, width, 0.10, y + height * 0.52, trim);
    panel(d, &w, 0.20, width + 0.42, 0.13, y - 0.14, trim);
}

double world_draw_house(
    WorldDrawing *d, const SettleHouse *plan, const char *name, const HouseStyle *style)
{
    const double width = 2 * plan->rect.half_x, depth = 2 * plan->rect.half_z;
    const double x0 = -width / 2, x1 = width / 2, z0 = -depth / 2, z1 = depth / 2;
    double high = -INFINITY;
    for (int i = 0; i < 4; ++i)
        high = fmax(high, world_ground(d, i < 2 ? x0 : x1, i % 2 ? z1 : z0));
    House h = { .width = width,
        .depth = depth,
        .base = high + 0.15,
        .wall = style->wall,
        .rise = depth * style->pitch,
        .colour = plan->colour,
        .roof = style->roof,
        .trim = style->trim,
        .ridge = style->entry ? style->roof : (SettleColour) { 151, 76, 45 },
        .name = name,
        .lean = style->lean };
    const double base = h.base, wall = h.wall;
    const SettleColour trim = h.trim;
    skirt(d, &h);
    world_box(d, 0, 0, width, depth, base, wall, h.colour);
    double eave = base + wall, ridge = base + wall + h.rise;
    world_face(d, (SurfacePoint) { x0, eave, z0 }, (SurfacePoint) { x0, ridge, 0 },
        (SurfacePoint) { x0, eave, z1 }, h.colour);
    world_face(d, (SurfacePoint) { x1, eave, z0 }, (SurfacePoint) { x1, eave, z1 },
        (SurfacePoint) { x1, ridge, 0 }, h.colour);
    roof(d, &h);
    // Sparse battens suggest vertical timber.
    int battens = (int)ceil(width / 0.85);
    for (int i = 1; i < battens; ++i) {
        double x = x0 + i * width / battens;
        world_box_sides(d, x, z0 - 0.025, 0.045, 0.07, base, wall - 0.05, world_shade(h.colour, 8),
            h.lean ? BOX_BACK_Z : BOX_ALL);
        world_box_sides(d, x, z1 + 0.025, 0.045, 0.07, base, wall - 0.05, world_shade(h.colour, 8),
            h.lean ? BOX_FRONT_Z : BOX_ALL);
    }
    for (int i = 0; i < 4; ++i)
        world_box(d, i < 2 ? x0 + 0.1 : x1 - 0.1, i % 2 ? z1 - 0.1 : z0 + 0.1, 0.34, 0.34, base,
            wall + 0.08, trim);
    const double upper = 2.85;
    const bool two_floors = wall >= 7;
    for (int i = 0; i < 4; ++i) {
        double x = i < 2 ? -width * 0.27 : width * 0.27, z = i % 2 ? z1 : z0;
        opening(d, &h, x, z, true, PANE, 0);
        if (two_floors)
            opening(d, &h, x, z, true, PANE, upper);
    }
    for (int side = -1; side <= 1; side += 2) {
        double x = side < 0 ? x0 : x1;
        opening(d, &h, x, 0, false, !style->entry || style->entry == side ? DOOR : PANE, 0);
        if (two_floors)
            opening(d, &h, x, 0, false, PANE, upper);
        if (depth >= 8) {
            opening(d, &h, x, -depth * 0.29, false, PANE, 0);
            opening(d, &h, x, depth * 0.29, false, PANE, 0);
        }
        opening(d, &h, x, 0, false, ATTIC, 0);
    }
    for (int side = -1; side <= 1 && !style->entry; side += 2)
        world_box(d, side * (width / 2 + 0.35), 0, 0.7, 1.9, base - 0.35, 0.35,
            (SettleColour) { 128, 124, 112 });
    if (width >= HOUSE_CHIMNEY)
        world_box(
            d, width * 0.23, 0.7, 0.7, 0.85, ridge - 0.9, 2.0, (SettleColour) { 116, 99, 81 });
    return base;
}

typedef struct {
    double length, width, base, wall, rise, opening, front;
    SettleColour colour, dark;
} Boathouse;

static const SettleColour timber = { 222, 211, 179 };

// An open shell with a floor, whose x0 end faces the water.
static void boathouse_shell(WorldDrawing *d, const Boathouse *b)
{
    double back = b->length / 2, side = b->width / 2, post = (b->width - b->opening) / 2;
    world_box(d, 0, 0, b->length, b->width, b->base - 0.18, 0.18, (SettleColour) { 132, 109, 78 });
    world_box(d, back, 0, 0.22, b->width, b->base, b->wall, b->dark);
    world_box(d, 0, -side + 0.11, b->length, 0.22, b->base, b->wall, b->colour);
    world_box(d, 0, side - 0.11, b->length, 0.22, b->base, b->wall, b->colour);
    for (int end = -1; end <= 1; end += 2)
        world_box(d, b->front, end * (b->opening / 2 + post / 2), 0.22, post, b->base, b->wall,
            b->colour);
    world_box(d, b->front, 0, 0.22, b->opening, b->base + 3.0, b->wall - 3.0, b->colour);
}

static void boathouse_roof(WorldDrawing *d, const Boathouse *b, SettleColour roof)
{
    double x0 = -b->length / 2, x1 = b->length / 2, z0 = -b->width / 2, z1 = b->width / 2;
    double eave = b->base + b->wall, ridge = b->base + b->wall + b->rise;
    world_face(d, (SurfacePoint) { x0, eave, z0 }, (SurfacePoint) { x0, ridge, 0 },
        (SurfacePoint) { x0, eave, z1 }, b->colour);
    world_face(d, (SurfacePoint) { x1, eave, z1 }, (SurfacePoint) { x1, ridge, 0 },
        (SurfacePoint) { x1, eave, z0 }, b->colour);
    for (int end = -1; end <= 1; end += 2) {
        // The eaves of neighbours meet exactly.
        double edge = end * b->width / 2;
        world_slab(d,
            (SurfacePoint[]) { { x0 - 0.35, ridge + 0.18, 0 }, { x1 + 0.35, ridge + 0.18, 0 },
                { x1 + 0.35, eave + 0.18, edge }, { x0 - 0.35, eave + 0.18, edge } },
            0.18, roof);
        const double boards[] = { x0 - 0.38, x1 + 0.24 };
        for (int i = 0; i < 2; ++i) {
            double x = boards[i];
            world_slab(d,
                (SurfacePoint[]) { { x, ridge + 0.22, 0 }, { x + 0.14, ridge + 0.22, 0 },
                    { x + 0.14, eave + 0.22, edge }, { x, eave + 0.22, edge } },
                0.16, timber);
        }
    }
    world_box(d, 0, 0, b->length + 0.74, 0.18, ridge + 0.18, 0.12, (SettleColour) { 138, 68, 43 });
}

static void boathouse_doors(WorldDrawing *d, const Boathouse *b, bool open)
{
    double front = b->front, base = b->base, opening = b->opening;
    if (open) { // Folded against the outer posts.
        for (int end = -1; end <= 1; end += 2) {
            double z = end * (b->width / 2 - 0.65);
            world_box(d, front - 0.26, z, 0.14, 0.7, base + 0.05, 2.88, b->dark);
            world_box(d, front - 0.35, z, 0.08, 0.58, base + 0.65, 0.12, timber);
        }
        return;
    }
    SettleColour door = world_shade(b->colour, -25);
    for (int leaf = -1; leaf <= 1; leaf += 2) {
        double z = leaf * opening / 4;
        world_box(d, front - 0.17, z, 0.14, opening / 2 - 0.04, base + 0.06, 2.87, door);
        world_box(d, front - 0.26, z, 0.1, opening / 2 - 0.22, base + 0.6, 0.13, timber);
        world_box(d, front - 0.26, z, 0.1, opening / 2 - 0.22, base + 2.3, 0.13, timber);
        for (int i = -1; i <= 1; ++i)
            world_box(
                d, front - 0.25, z + i * 0.7, 0.06, 0.055, base + 0.1, 2.8, world_shade(door, 12));
    }
    world_box(d, front - 0.32, 0, 0.1, 0.1, base + 0.1, 2.9, timber);
}

static void boathouse(WorldDrawing *d, const SettleShed *shed)
{
    Boathouse b = { .length = 2 * shed->rect.half_x,
        .width = 2 * shed->rect.half_z,
        .base = shed->floor,
        .wall = 3.6,
        .colour = shed->colour };
    b.rise = b.width * 0.2625;
    b.opening = fmin(5.4, b.width - 2);
    b.front = -b.length / 2;
    b.dark = (SettleColour) { (uint8_t)(shed->colour.r * 0.58), (uint8_t)(shed->colour.g * 0.58),
        (uint8_t)(shed->colour.b * 0.58) };
    double low, high, floor = shed->floor - 0.18;
    site_relief(d->ground, shed->rect, 2, &low, &high);
    if (floor - (low - 0.35) > 0.05)
        world_box(d, 0, 0, b.length, b.width, low - 0.35, floor - (low - 0.35),
            (SettleColour) { 112, 108, 100 });
    boathouse_shell(d, &b);
    boathouse_roof(
        d, &b, shed->hall ? (SettleColour) { 110, 118, 124 } : (SettleColour) { 169, 83, 49 });
    for (int end = -1; end <= 1; end += 2)
        world_box(d, b.front - 0.16, end * (b.opening / 2 + 0.12), 0.14, 0.2, b.base, 3.12, timber);
    world_box(d, b.front - 0.16, 0, 0.14, b.opening + 0.44, b.base + 3.0, 0.18, timber);
    boathouse_doors(d, &b, shed->open_bay);
}

void world_draw_buildings(WorldDrawing *d, const Settlement *plan)
{
    if (plan->look) {
        world_draw_village(d, plan);
        return;
    }
    char place[sizeof(plan->name)] = { 0 }, name[NAME];
    for (size_t i = 0; i + 1 < sizeof(place) && plan->name[i]; ++i)
        place[i] = (char)tolower((unsigned char)plan->name[i]);
    for (int32_t n = 0; n < plan->house_count; ++n) {
        snprintf(name, sizeof(name), "archipelago/%s/house/%d", place, (int)n);
        d->frame = &plan->houses[n].rect;
        const bool small = 2 * plan->houses[n].rect.half_x < 11;
        const bool low = 2 * plan->houses[n].rect.half_x < 12;
        const HouseStyle style = { .wall = small ? 3.8 : 4.4,
            .pitch = 0.42,
            .roof = low ? (SettleColour) { 177, 91, 53 } : (SettleColour) { 187, 98, 58 },
            .trim = { 225, 220, 197 } };
        world_draw_house(d, &plan->houses[n], name, &style);
    }
    for (int32_t n = 0; n < plan->shed_count; ++n) {
        d->frame = &plan->sheds[n].rect;
        boathouse(d, &plan->sheds[n]);
    }
    d->frame = NULL;
}
