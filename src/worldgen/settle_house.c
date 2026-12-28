#include "worldgen/settle_parts.h"

#include <math.h>
#include <stdlib.h>

enum { FOOTWAY = 60, FROM_ROOT = 150 }; // The longest footways.

static int by_key(const void *a, const void *b)
{
    const SettleParcel *p = a, *q = b;
    if (p->key != q->key)
        return p->key < q->key ? -1 : 1;
    if (p->at.x != q->at.x)
        return p->at.x < q->at.x ? -1 : 1;
    return (p->at.z > q->at.z) - (p->at.z < q->at.z);
}

bool settle_add_house(Settler *s, SiteRect rect, double angle, double spacing, SettleColour colour)
{
    const SiteGround *ground = &s->brief->ground;
    Settlement *plan = settle_plan(s);
    if (plan->house_count == SETTLE_HOUSES || !settle_clear(s, rect, spacing)
        || !site_dry(ground, rect, 0.9, 3, 1))
        return false;
    double low, high;
    site_relief(ground, rect, 3, &low, &high);
    if (high - low > SETTLE_RELIEF)
        return false;
    plan->houses[plan->house_count++]
        = (SettleHouse) { .rect = rect, .angle = angle, .relief = high - low, .colour = colour };
    settle_block_out(s, rect, SITE_BUILDING);
    return true;
}

// Climb the slope: the parcels near the centre and the water first, along or across the contour.
void settle_add_houses(Settler *s, AtlasPoint centre, int count, WorldRandom *random)
{
    static const SettleColour colours[] = { { 228, 224, 205 }, { 228, 224, 205 }, { 228, 224, 205 },
        { 228, 224, 205 }, { 222, 192, 108 }, { 222, 192, 108 }, { 150, 56, 44 }, { 150, 56, 44 },
        { 150, 56, 44 }, { 196, 206, 208 }, { 216, 214, 198 }, { 216, 214, 198 } };
    int r = SETTLE_REACH / SETTLE_PARCEL, found = 0;
    for (int i = -r; i <= r; ++i) {
        for (int j = -r; j <= r; ++j) {
            double x = centre.x + i * SETTLE_PARCEL + world_between(random, -2, 2);
            double z = centre.z + j * SETTLE_PARCEL + world_between(random, -2, 2);
            double wish = world_between(random, 0, 14);
            if (!site_shore_covers(s->shore, x, z))
                continue;
            double inland = site_shore_at(s->shore, x, z);
            if (inland < 9 || inland > 160
                || site_rects_hold(s->reserved, s->reserved_count, x, z, 8))
                continue;
            AtlasPoint at = { x, z };
            s->parcels[found++]
                = (SettleParcel) { 0.8 * settle_distance(at, centre) + 0.25 * inland + wish, at };
        }
    }
    if (found)
        qsort(s->parcels, (size_t)found, sizeof(*s->parcels), by_key);
    for (int n = 0, made = 0; n < found && made < count; ++n) {
        AtlasPoint at = s->parcels[n].at;
        AtlasPoint up = site_uphill(&s->brief->ground, at.x, at.z, 12, true);
        bool along = world_unit(random) < 0.7;
        double angle = along ? atan2(up.x, -up.z) : atan2(up.z, up.x);
        double width = world_between(random, 10.5, 14.5), depth = world_between(random, 7.8, 10.0);
        SiteRect rect = settle_rect(at, width, depth, angle);
        SettleColour colour = colours[world_below(random, sizeof(colours) / sizeof(colours[0]))];
        made += site_shore_least(s->shore, rect, 6, 1) >= 7
            && settle_add_house(s, rect, angle, 5.5, colour);
    }
}

typedef struct {
    double length;
    AtlasPoint door, from;
} Link;

static AtlasPoint nearest(AtlasPoint p, AtlasPoint a, AtlasPoint b)
{
    double dx = b.x - a.x, dz = b.z - a.z;
    double t = ((p.x - a.x) * dx + (p.z - a.z) * dz) / fmax(dx * dx + dz * dz, 1e-9);
    t = fmin(1, fmax(0, t));
    return (AtlasPoint) { a.x + t * dx, a.z + t * dz };
}

// Keep the shortest footway from A-B to a door outside either gable of a house.
static void consider(const Settler *s, const SettleHouse *h, AtlasPoint a, AtlasPoint b, Link *best)
{
    for (int side = -1; side <= 1; side += 2) {
        double reach = side * (h->rect.half_x + 1.6);
        AtlasPoint door = { h->rect.x + reach * h->rect.c, h->rect.z + reach * h->rect.s };
        AtlasPoint from = nearest(door, a, b);
        double length = settle_distance(door, from);
        if (length < best->length
            && site_path_clear(&s->brief->ground, s->obstacles, s->obstacle_count, door, from, 0))
            *best = (Link) { length, door, from };
    }
}

// Join the nearest house to the network until no other can be reached.
void settle_add_paths(Settler *s, const AtlasPoint *roots, int count)
{
    Settlement *plan = settle_plan(s);
    Link best[SETTLE_HOUSES];
    for (int n = 0; n < plan->house_count; ++n) {
        best[n].length = FROM_ROOT;
        for (int k = 0; k < count; ++k)
            consider(s, &plan->houses[n], roots[k], roots[k], &best[n]);
    }
    for (;;) {
        int next = -1;
        for (int n = 0; n < plan->house_count; ++n)
            if (!plan->houses[n].joined && best[n].length < FROM_ROOT
                && (next < 0 || best[n].length < best[next].length))
                next = n;
        if (next < 0)
            break;
        SettleLine path = { best[next].from, best[next].door };
        plan->paths[plan->path_count++] = path;
        plan->houses[next].door = path.b;
        plan->houses[next].joined = true;
        for (int n = 0; n < plan->house_count; ++n) {
            if (plan->houses[n].joined)
                continue;
            // Only the roots may be farther than a footway of the network.
            Link link = { fmin(best[n].length, FOOTWAY), { 0 }, { 0 } };
            double limit = link.length;
            consider(s, &plan->houses[n], path.a, path.b, &link);
            if (link.length < limit)
                best[n] = link;
        }
    }
    plan->unjoined = plan->house_count - plan->path_count;
}
