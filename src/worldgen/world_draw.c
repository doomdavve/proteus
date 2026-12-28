#include "core/boat_route_math.h"
#include "worldgen/world_shape.h"

#define PILES 5.0 // At most between the piles of a dock.
#define STRIDE 1.5 // Of a footway's strips, which follow the ground.
#define FOOTWAY 1.8

static SurfacePoint placed(const WorldDrawing *d, SurfacePoint p)
{
    const SiteRect *f = d->frame;
    if (!f)
        return p;
    return (SurfacePoint) { f->x + f->c * p.x - f->s * p.z, p.y, f->z + f->s * p.x + f->c * p.z };
}

double world_ground(const WorldDrawing *d, double x, double z)
{
    SurfacePoint p = placed(d, (SurfacePoint) { x, 0, z });
    return site_surface(d->ground, p.x, p.z);
}

void world_face(
    WorldDrawing *d, SurfacePoint a, SurfacePoint b, SurfacePoint c, SettleColour colour)
{
    world_mesh_add(d->mesh, (SurfaceFace) { { placed(d, a), placed(d, b), placed(d, c) } }, colour);
}

void world_quad(WorldDrawing *d, SurfacePoint a, SurfacePoint b, SurfacePoint c, SurfacePoint e,
    SettleColour colour)
{
    world_face(d, a, c, b, colour);
    world_face(d, a, e, c, colour);
}

void world_box(WorldDrawing *d, double x, double z, double width, double depth, double y,
    double height, SettleColour colour)
{
    world_box_sides(d, x, z, width, depth, y, height, colour, BOX_ALL);
}

void world_box_sides(WorldDrawing *d, double x, double z, double width, double depth, double y,
    double height, SettleColour colour, unsigned sides)
{
    double x0 = x - width / 2, x1 = x + width / 2, z0 = z - depth / 2, z1 = z + depth / 2;
    double top = y + height;
    SurfacePoint a = { x0, y, z0 }, b = { x1, y, z0 }, c = { x1, y, z1 }, e = { x0, y, z1 };
    SurfacePoint aa = { x0, top, z0 }, bb = { x1, top, z0 }, cc = { x1, top, z1 },
                 ee = { x0, top, z1 };
    if (sides & BOX_BACK_Z)
        world_quad(d, a, aa, bb, b, colour);
    if (sides & BOX_FRONT_X)
        world_quad(d, b, bb, cc, c, world_shade(colour, -9));
    if (sides & BOX_FRONT_Z)
        world_quad(d, c, cc, ee, e, colour);
    if (sides & BOX_BACK_X)
        world_quad(d, e, ee, aa, a, world_shade(colour, 6));
    if (sides & BOX_TOP)
        world_quad(d, aa, ee, cc, bb, world_shade(colour, 9));
}

void world_slab(WorldDrawing *d, const SurfacePoint top[4], double thickness, SettleColour colour)
{
    const SurfacePoint *p = top;
    bool turn = (p[1].x - p[0].x) * (p[2].z - p[0].z) - (p[1].z - p[0].z) * (p[2].x - p[0].x) > 0;
    SurfacePoint up[4], low[4];
    for (int i = 0; i < 4; ++i) {
        up[i] = low[i] = top[turn ? 3 - i : i];
        low[i].y -= thickness;
    }
    world_quad(d, up[0], up[1], up[2], up[3], colour);
    world_quad(d, low[3], low[2], low[1], low[0], world_shade(colour, -24));
    for (int i = 0; i < 4; ++i) {
        int j = (i + 1) % 4;
        world_quad(d, up[i], low[i], low[j], up[j], colour);
    }
}

void world_draw_dock(WorldDrawing *d, SettleLine dock)
{
    static const SettleColour deck = { 142, 119, 86 }, skirt = { 100, 83, 62 },
                              pile = { 94, 78, 59 };
    const double half = SETTLE_DOCK_HALF, top = SETTLE_DECK, low = -0.7;
    double x = dock.a.x, z = dock.a.z, ex = dock.b.x, ez = dock.b.z;
    double length = sqrt((ex - x) * (ex - x) + (ez - z) * (ez - z));
    if (!(length > 0))
        return;
    double dx = (ex - x) / length, dz = (ez - z) / length;
    SurfacePoint corner[4]
        = { { x - dz * half, top, z + dx * half }, { ex - dz * half, top, ez + dx * half },
              { ex + dz * half, top, ez - dx * half }, { x + dz * half, top, z - dx * half } };
    d->frame = NULL;
    world_quad(d, corner[0], corner[1], corner[2], corner[3], deck);
    for (int i = 0; i < 4; ++i) {
        SurfacePoint p = corner[i], q = corner[(i + 1) % 4], pp = p, qq = q;
        pp.y = qq.y = low;
        world_quad(d, qq, q, p, pp, skirt);
    }
    int steps = (int)fmax(1, ceil(length / PILES));
    for (int i = 0; i <= steps; ++i) {
        double t = (double)i / steps;
        for (int side = -1; side <= 1; side += 2)
            world_box(d, x + (ex - x) * t + side * dz * half, z + (ez - z) * t - side * dx * half,
                0.6, 0.6, low, 3.2, pile);
    }
}

// A derrick, two drying racks and stacks of timber.
static void workshop(WorldDrawing *d)
{
    static const SettleColour post = { 123, 100, 70 }, rail = { 134, 111, 78 },
                              net = { 78, 92, 79 };
    double y = world_ground(d, 0, 0);
    world_box(d, 0, 0, 2.2, 2.2, y, 18, (SettleColour) { 155, 87, 47 });
    world_box(d, 5, 0, 12, 1.1, y + 17, 1.1, (SettleColour) { 166, 101, 54 });
    world_box(d, 10, 0, 0.2, 0.2, y + 7, 10, (SettleColour) { 61, 64, 60 });
    for (int z = -15; z <= 15; z += 30) {
        for (int x = -4; x <= 4; x += 8)
            world_box(d, x, z, 0.5, 0.5, world_ground(d, x, z), 5, post);
        world_box(d, 0, z, 9, 0.6, y + 4.6, 0.5, rail);
        world_box(d, 0, z, 7, 0.2, y + 2, 2.5, net);
    }
    static const AtlasPoint stacks[] = { { -9, 8 }, { -12, 8 }, { -9, 12 } };
    for (int i = 0; i < 3; ++i)
        world_box(d, stacks[i].x, stacks[i].z, 2.5, 2.5, world_ground(d, stacks[i].x, stacks[i].z),
            2, (SettleColour) { 150, 119, 75 });
}

static void footway(WorldDrawing *d, SettleLine path)
{
    AtlasPoint a = path.a, b = path.b;
    double length = sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
    if (!(length > 0))
        return;
    int count = (int)ceil(length / STRIDE);
    double dx = (b.x - a.x) / length, dz = (b.z - a.z) / length;
    for (int i = 0; i < count; ++i) {
        SurfacePoint corner[4];
        bool dry = true;
        for (int k = 0; k < 4; ++k) {
            int along = i + (k == 1 || k == 2), side = k < 2 ? -1 : 1;
            double x = a.x + dx * length * along / count - dz * side * FOOTWAY / 2;
            double z = a.z + dz * length * along / count + dx * side * FOOTWAY / 2;
            double y = land_map_height(d->land, x, z) + 0.08;
            corner[k] = (SurfacePoint) { x, y + 0.012, z };
            dry = dry && !isnan(y);
        }
        if (dry)
            world_quad(
                d, corner[0], corner[3], corner[2], corner[1], (SettleColour) { 164, 157, 136 });
    }
}

void world_draw_yards(WorldDrawing *d, const Settlement *plan)
{
    if (plan->platform_count) {
        const SettlePlatform *p = &plan->platform;
        double low, high;
        site_relief(d->ground, p->rect, 2, &low, &high);
        d->frame = &p->rect;
        world_box(d, 0, 0, p->rect.half_x * 2, p->rect.half_z * 2, low - 0.3, p->top - (low - 0.3),
            (SettleColour) { 138, 138, 132 });
    }
    for (int32_t n = 0; n < plan->prop_count; ++n) {
        const SettleProp *p = &plan->props[n];
        SiteRect frame
            = { p->at.x, p->at.z, 0, 0, boat_route_cos(p->angle), boat_route_sin(p->angle) };
        d->frame = &frame;
        if (!p->crates)
            workshop(d);
        for (int level = 0; level < p->crates; ++level)
            world_box(
                d, 0, 0, 1.1, 1.1, p->y + level * 0.62, 0.6, world_shade(p->colour, level * 8));
        d->frame = NULL;
    }
    d->frame = NULL;
    for (int32_t n = 0; n < plan->path_count; ++n)
        footway(d, plan->paths[n]);
}
