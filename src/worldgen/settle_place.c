#include "worldgen/settle_parts.h"

#include <math.h>

enum { FINGERS = 3 };

typedef void (*Moorings)(Settler *s, const SettleQuay *q, WorldRandom *random);

static SettleBoat pick(WorldRandom *random, const SettleBoat *pool, int count)
{
    return pool[world_below(random, count)];
}

static SettleBoat pick_sail(WorldRandom *random)
{
    static const SettleBoat pool[] = { SETTLE_SAILBOAT, SETTLE_SAILBOAT_7M, SETTLE_SAILBOAT,
        SETTLE_SAILBOAT_7M, SETTLE_CRUISER };
    return pick(random, pool, 5);
}

static SettleBoat pick_motor(WorldRandom *random)
{
    static const SettleBoat pool[]
        = { SETTLE_CRUISER, SETTLE_SPEEDBOAT, SETTLE_RUNABOUT, SETTLE_CRUISER, SETTLE_SPEEDBOAT };
    return pick(random, pool, 5);
}

static SettleBoat pick_small(WorldRandom *random)
{
    static const SettleBoat pool[]
        = { SETTLE_SKIFF, SETTLE_RUNABOUT, SETTLE_SKIFF, SETTLE_SAILBOAT_7M };
    return pick(random, pool, 4);
}

void settle_paint(Settlement *plan, WorldRandom random)
{
    static const struct {
        int count;
        SettleColour pairs[3][2]; // Hull and trim.
    } paints[SETTLE_BOATS] = {
        { 3,
            { { { 196, 62, 46 }, { 232, 224, 200 } }, { { 58, 104, 96 }, { 226, 214, 180 } },
                { { 218, 210, 186 }, { 60, 70, 82 } } } },
        { 3,
            { { { 181, 66, 49 }, { 234, 222, 190 } }, { { 232, 230, 222 }, { 40, 80, 120 } },
                { { 52, 82, 118 }, { 232, 224, 200 } } } },
        { 3,
            { { { 236, 234, 226 }, { 45, 72, 109 } }, { { 226, 222, 208 }, { 150, 52, 44 } },
                { { 44, 70, 104 }, { 232, 226, 206 } } } },
        { 3,
            { { { 238, 236, 228 }, { 42, 82, 113 } }, { { 232, 226, 208 }, { 120, 40, 34 } },
                { { 214, 218, 220 }, { 60, 70, 76 } } } },
        { 2, { { { 225, 228, 221 }, { 203, 62, 40 } }, { { 40, 62, 92 }, { 230, 230, 222 } } } },
        { 3,
            { { { 229, 223, 203 }, { 75, 117, 108 } }, { { 236, 234, 226 }, { 160, 56, 46 } },
                { { 226, 218, 190 }, { 48, 76, 110 } } } },
        { 3,
            { { { 43, 83, 90 }, { 222, 158, 58 } }, { { 120, 52, 44 }, { 214, 206, 180 } },
                { { 70, 76, 80 }, { 222, 158, 58 } } } },
    };
    for (int n = 0; n < plan->berth_count; ++n) {
        SettleBerth *b = &plan->berths[n];
        const SettleColour *pair
            = paints[b->boat].pairs[world_below(&random, paints[b->boat].count)];
        bool fishing = plan->role == COAST_FISHING && b->boat == SETTLE_WORKBOAT;
        b->hull = fishing ? (SettleColour) { 203, 151, 53 } : pair[0];
        b->trim = fishing ? (SettleColour) { 70, 62, 45 } : pair[1];
    }
}

// Behind the middle of a row of sheds.
static AtlasPoint yard(const SettleRow *row)
{
    return settle_at(
        &row->frame, row->x + SETTLE_DOCK_HALF + row->depth + 1.5, row->z + row->length / 2);
}

bool settle_village(Settler *s, const SettleSite *site, int houses, bool large, WorldRandom random)
{
    AtlasPoint shore = site->shore;
    AtlasPoint up = site_uphill(&s->brief->ground, shore.x, shore.z, 10, false);
    AtlasPoint centre = { shore.x + up.x * 45, shore.z + up.z * 45 };
    SettleRow rows[2];
    int count = 0;
    for (int n = 0; n < 2; ++n)
        for (int sheds = (large ? 6 : 4) - n; sheds > 2; --sheds)
            if (settle_add_row(s, shore, sheds, n ? 4 : 14, 150, &centre, false, false, &random,
                    &rows[count])) {
                ++count;
                break;
            }
    if (count) {
        // A pier for four boats, one for two, and a landing for a visitor.
        const SettleRow *first = &rows[0], *second = &rows[count - 1];
        SettleSlots big = { { 2, 2 },
            { { pick_small(&random), pick_small(&random) },
                { pick_sail(&random), pick_sail(&random) } } };
        settle_add_pier(s, &first->frame, first->x, first->z + 0.3 * first->length, big);
        settle_add_pier(s, &second->frame, second->x,
            second->z + (count > 1 ? 0.5 : 0.66) * second->length,
            (SettleSlots) { { 1, 1 }, { { SETTLE_SKIFF }, { SETTLE_SAILBOAT_7M } } });
        SettleQuay quay = settle_row_quay(first);
        settle_add_landing(s, &quay, (SettleSlots) { { 0, 1 }, { { 0 }, { SETTLE_WORKBOAT } } });
    }
    settle_add_houses(s, centre, houses, &random);
    AtlasPoint roots[2] = { { shore.x + up.x * 6, shore.z + up.z * 6 } }; // Without a wharf.
    for (int n = 0; n < count; ++n)
        roots[n] = yard(&rows[n]);
    settle_add_paths(s, roots, count ? count : 1);
    return true;
}

// Take the wharf that gives the most berths. Leaves nothing behind without one.
static bool add_harbour(Settler *s, const SettleSite *site, double length, Moorings moorings,
    WorldRandom random, SettleQuay *quay)
{
    SettleQuay quays[SETTLE_WHARVES];
    int count = settle_quays(s, site->shore, length, quays), best = -1, most = 0;
    SettleMark mark = settle_mark(s);
    for (int n = 0; n < count; ++n) {
        WorldRandom draws = random;
        if (settle_add_quay(s, &quays[n]))
            moorings(s, &quays[n], &draws);
        int berths = settle_plan(s)->berth_count;
        settle_return(s, mark);
        if (berths > most) {
            best = n;
            most = berths;
        }
    }
    if (best < 0)
        return false;
    *quay = quays[best];
    settle_add_quay(s, quay);
    moorings(s, quay, &random);
    double low = INFINITY, high = -INFINITY;
    for (int k = 0; k < quay->count; ++k) {
        low = fmin(low, quay->knots[k].x);
        high = fmax(high, quay->knots[k].x);
    }
    settle_plan(s)->wharf = (SettleWharf) { quay->frame.angle, high - low, settle_quay_length(quay),
        quay->count - 1, quay->curved };
    return true;
}

static void marina_moorings(Settler *s, const SettleQuay *q, WorldRandom *random)
{
    for (int k = 0; k < FINGERS; ++k) {
        double z = q->knots[0].z + 4 + k * 13.5;
        // The landing needs the last outer place.
        SettleSlots slots = { { 2, k < FINGERS - 1 ? 2 : 1 },
            { { pick_sail(random), pick_sail(random) },
                { pick_motor(random), pick_motor(random) } } };
        settle_add_pier(s, &q->frame, settle_quay_x(q, z), z, slots);
    }
    settle_add_landing(
        s, q, (SettleSlots) { { 1, 1 }, { { SETTLE_CRUISER }, { SETTLE_WORKBOAT } } });
}

bool settle_marina(Settler *s, const SettleSite *site, WorldRandom random)
{
    SettleQuay q;
    if (!add_harbour(s, site, 8 + (FINGERS - 1) * 13.5 + 17, marina_moorings, random, &q))
        return false;
    // A service building behind the wharf, and a lane to it.
    static const double ahead[] = { 10.5, 14.5, 18.5, 24.5 }, aside[] = { 0, 6, -6, 12, -12 };
    double z = q.knots[0].z + settle_quay_length(&q) / 2;
    double x = settle_quay_x(&q, z) + SETTLE_DOCK_HALF;
    for (int n = 0; n < 20; ++n) {
        double at = z + aside[n % 5];
        SiteRect rect
            = settle_rect(settle_at(&q.frame, x + ahead[n / 5] + 7, at), 14, 9, q.frame.angle);
        if (settle_add_house(s, rect, q.frame.angle, 3, (SettleColour) { 228, 224, 205 })) {
            AtlasPoint root = settle_at(&q.frame, x + 1.2, at);
            settle_add_paths(s, &root, 1);
            break;
        }
    }
    return true;
}

static void fishing_moorings(Settler *s, const SettleQuay *q, WorldRandom *random)
{
    (void)random;
    double z = q->knots[0].z;
    settle_add_pier(s, &q->frame, settle_quay_x(q, z + 6.5), z + 6.5,
        (SettleSlots) { { 2, 2 },
            { { SETTLE_WORKBOAT, SETTLE_WORKBOAT }, { SETTLE_WORKBOAT, SETTLE_CRUISER } } });
    settle_add_alongside(s, q, z + 13.5, SETTLE_WORKBOAT);
    settle_add_landing(
        s, q, (SettleSlots) { { 1, 1 }, { { SETTLE_WORKBOAT }, { SETTLE_WORKBOAT } } });
}

// A hall of LENGTH x WIDTH, straight behind X or a little farther back.
static void add_hall(Settler *s, const SettleFrame *f, double x, double z, double length,
    double width, SettleColour colour)
{
    const SiteGround *ground = &s->brief->ground;
    for (int back = 0; back <= 8; back += 4) {
        SiteRect rect
            = settle_rect(settle_at(f, x + back + length / 2, z), length, width, f->angle);
        double low, high;
        site_relief(ground, rect, 2.5, &low, &high);
        if (high - low > 2.6 || !site_dry(ground, rect, 0.3, 2.5, 0.2)
            || !settle_clear(s, rect, 1.2))
            continue;
        Settlement *plan = settle_plan(s);
        plan->sheds[plan->shed_count++] = (SettleShed) { .rect = rect,
            .angle = f->angle,
            .floor = fmax(SETTLE_DECK + 0.02, high + 0.05),
            .hall = true,
            .colour = colour };
        settle_block_out(s, rect, SITE_BUILDING);
        return;
    }
}

bool settle_fishing(Settler *s, const SettleSite *site, WorldRandom random)
{
    SettleQuay q;
    if (!add_harbour(s, site, 3 * 12.2 + 16, fishing_moorings, random, &q))
        return false;
    const SiteGround *ground = &s->brief->ground;
    const SettleFrame *f = &q.frame;
    Settlement *plan = settle_plan(s);
    double z = q.knots[0].z, length = settle_quay_length(&q), x = -INFINITY, low, high;
    for (int k = 0; k < q.count; ++k)
        x = fmax(x, q.knots[k].x);
    x += SETTLE_DOCK_HALF;

    // A paved apron, a fish hall and a net loft, a yard with a derrick, and crates.
    enum { APRON = 8, CRATES = 18 };
    double top = SETTLE_DECK + 0.02;
    SiteRect apron
        = settle_rect(settle_at(f, x + APRON / 2, z + length / 2), APRON, length, f->angle);
    if (site_dry(ground, apron, 0.3, 3, 0)) {
        site_relief(ground, apron, 3, &low, &high);
        top = fmax(top, high + 0.05);
        plan->platform = (SettlePlatform) { apron, f->angle, top };
        plan->platform_count = 1;
        settle_block_out(s, apron, SITE_OTHER);
    }
    add_hall(s, f, x + APRON, z + 0.30 * length, 24, 14, (SettleColour) { 176, 182, 184 });
    add_hall(s, f, x + APRON, z + 0.74 * length, 14, 10, (SettleColour) { 160, 150, 130 });
    for (int ahead = 24; ahead <= 30; ahead += 6) {
        AtlasPoint at = settle_at(f, x + APRON + ahead, z + length / 2);
        SiteRect rect = settle_rect(at, SETTLE_YARD_X, SETTLE_YARD_Z, f->angle);
        site_relief(ground, rect, 3, &low, &high);
        if (high - low <= 3 && site_dry(ground, rect, 0.3, 3, 0) && settle_clear(s, rect, 0.5)) {
            plan->props[plan->prop_count++] = (SettleProp) { .at = at, .angle = f->angle };
            settle_block_out(s, rect, SITE_OTHER);
            break;
        }
    }
    static const SettleColour colours[]
        = { { 196, 118, 52 }, { 70, 104, 122 }, { 150, 150, 140 }, { 186, 168, 96 } };
    for (int k = 0; k < CRATES; ++k)
        plan->props[plan->prop_count++] = (SettleProp) { .at
            = settle_at(f, x + 1.2 + k % 3 * 1.6, z + 3 + fmod(k * 3.1, length - 6)),
            .angle = f->angle,
            .y = top,
            .crates = 1 + k % 3,
            .colour = colours[k % 4] };
    return true;
}

// Straight shore first, then a gentle bay.
bool settle_boathouses(Settler *s, const SettleSite *site, WorldRandom random)
{
    SettleRow row;
    bool made = false;
    for (int way = 0; way < 4 && !made; ++way)
        made = settle_add_row(
            s, site->shore, way % 2 ? 3 : 5, 0, 90, NULL, way > 1, true, &random, &row);
    if (!made)
        return false;
    SettleBoat boat = world_below(&random, 2) ? SETTLE_RUNABOUT : SETTLE_SKIFF;
    settle_add_pier(s, &row.frame, row.x, row.z + row.length / 2,
        (SettleSlots) { { 1, 0 }, { { boat }, { 0 } } });
    return true;
}
