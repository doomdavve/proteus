#include "worldgen/settle_parts.h"

#include "core/boat_route_math.h"

#include <math.h>

#define STEP 4.0 // Between the samples of a coast.
#define DEEP (-0.03) // Highest ground under a pier.
#define SHED_GROUND 2.4 // Highest ground under a boathouse. Its floor stands on a plinth.

static const AtlasPoint sizes[SETTLE_BOATS] = { { 4.5, 1.9 }, { 5.8, 2.15 }, { 8.4, 2.65 },
    { 7.6, 2.8 }, { 8.1, 2.25 }, { 7.0, 2.35 }, { 11.0, 3.7 } };

AtlasPoint settle_boat_size(SettleBoat boat) { return sizes[boat]; }

static SiteRect dock_rect(AtlasPoint a, AtlasPoint b, double margin)
{
    return settle_rect((AtlasPoint) { (a.x + b.x) / 2, (a.z + b.z) / 2 },
        settle_distance(a, b) + 2 * margin, 2 * (SETTLE_DOCK_HALF + margin),
        atan2(b.z - a.z, b.x - a.x));
}

static void add_dock(Settler *s, AtlasPoint a, AtlasPoint b)
{
    Settlement *plan = settle_plan(s);
    plan->docks[plan->dock_count++] = (SettleLine) { a, b };
    settle_block_out(s, dock_rect(a, b, 0), SITE_DOCK);
}

static size_t find_fronts(Settler *s, SiteFrontQuery query)
{
    query.step = STEP;
    query.reserved = s->reserved;
    query.reserved_count = s->reserved_count;
    return site_front_limit(&query) > s->front_room
        ? 0
        : site_fronts(&s->brief->ground, s->shore, &query, s->fronts);
}

// Cut FRONT into docks of CHUNK samples that follow the coast. False where it bends too much.
static bool fit(const SiteFront *front, int samples, int chunk, double spread, double bend,
    double length, SettleQuay *q)
{
    *q = (SettleQuay) { .frame = settle_frame((AtlasPoint) { front->x, front->z }, front->angle) };
    double before = 0;
    for (int first = 0; first < samples - 1; first += chunk) {
        int end = first + chunk < samples - 1 ? first + chunk : samples - 1;
        double low = INFINITY, high = -INFINITY;
        for (int k = first; k <= end; ++k) {
            low = fmin(low, front->coast[k]);
            high = fmax(high, front->coast[k]);
        }
        double x = (low + high) / 2, z = first * STEP - length / 2;
        if (high - low > spread || (first && fabs(x - before) > bend))
            return false;
        q->knots[q->count++] = (AtlasPoint) { first ? (before + x) / 2 : x, z };
        before = x;
    }
    q->knots[q->count++] = (AtlasPoint) { before, (samples - 1) * STEP - length / 2 };
    return true;
}

// Straight coast is best. In a bay the wharf turns to the chord of the shore, then takes shorter
// docks, then a tighter bend.
int settle_quays(Settler *s, AtlasPoint anchor, double length, SettleQuay out[SETTLE_WHARVES])
{
    static const struct {
        bool turn;
        int chunk;
        double spread, bend;
    } ways[] = { { false, 3, 2.6, 2.2 }, { true, 3, 2.6, 2.2 }, { true, 2, 2.6, 2.2 },
        { true, 2, 3.6, 3.2 } };
    int count = 0;
    for (size_t w = 0; w < sizeof(ways) / sizeof(ways[0]) && !count; ++w) {
        SiteFrontQuery query = { .anchor = anchor,
            .fit = ways[w].turn,
            .length = length,
            .radius = 130,
            .spread = 9,
            .step = STEP };
        size_t found = find_fronts(s, query);
        int samples = (int)site_front_samples(&query);
        for (size_t n = 0; n < found && count < SETTLE_WHARVES; ++n) {
            SettleQuay *q = &out[count];
            if (!fit(
                    &s->fronts[n], samples, ways[w].chunk, ways[w].spread, ways[w].bend, length, q))
                continue;
            q->curved = ways[w].turn;
            ++count;
        }
    }
    return count;
}

double settle_quay_x(const SettleQuay *q, double z)
{
    int k = 1;
    while (k < q->count - 1 && z > q->knots[k].z)
        ++k;
    AtlasPoint a = q->knots[k - 1], b = q->knots[k];
    return a.x + (b.x - a.x) * fmin(1, fmax(0, (z - a.z) / (b.z - a.z)));
}

double settle_quay_length(const SettleQuay *q) { return q->knots[q->count - 1].z - q->knots[0].z; }

// The most seaward x of the wharf's face between two places.
static double face(const SettleQuay *q, double from, double to)
{
    double x = fmin(settle_quay_x(q, from), settle_quay_x(q, to));
    for (int k = 0; k < q->count; ++k)
        if (q->knots[k].z >= from && q->knots[k].z <= to)
            x = fmin(x, q->knots[k].x);
    return x - SETTLE_DOCK_HALF;
}

bool settle_add_quay(Settler *s, const SettleQuay *q)
{
    SettleLine docks[SETTLE_KNOTS];
    int count = q->count - 1;
    for (int k = 0; k < count; ++k) {
        AtlasPoint a = q->knots[k], b = q->knots[k + 1];
        double run = settle_distance(a, b), dx = (b.x - a.x) / run, dz = (b.z - a.z) / run;
        // Run past the shared knots, so that the outer corner of a bend is decked.
        double before = k ? 0.5 : 0, after = k < count - 1 ? 0.5 : 0;
        docks[k] = (SettleLine) { settle_at(&q->frame, a.x - dx * before, a.z - dz * before),
            settle_at(&q->frame, b.x + dx * after, b.z + dz * after) };
        if (!settle_clear(s, dock_rect(docks[k].a, docks[k].b, 0.2), 0))
            return false;
    }
    for (int k = 0; k < count; ++k)
        add_dock(s, docks[k].a, docks[k].b);
    return true;
}

// Moor a boat at AT with its bow along (FX, FZ), tied to the dock's line at CLEAT.
static bool moor(Settler *s, AtlasPoint at, AtlasPoint cleat, double fx, double fz, SettleBoat boat,
    bool visitor)
{
    Settlement *plan = settle_plan(s);
    double length = sizes[boat].x, reach = 0.3 * length;
    SiteRect hull = settle_rect(at, length + 0.6, sizes[boat].z + 0.5, atan2(fz, fx));
    if (s->berths == SETTLE_ALL_BERTHS || plan->berth_count == SETTLE_BERTHS
        || !site_wet(&s->brief->ground, hull, 0.03, 1.5, 0.5) || !settle_clear(s, hull, 0.15))
        return false;
    settle_block_out(s, hull, SITE_OTHER);
    ++s->berths;
    plan->berths[plan->berth_count++] = (SettleBerth) { .at = at,
        .aft = { cleat.x - fx * reach, cleat.z - fz * reach },
        .bow = { cleat.x + fx * reach, cleat.z + fz * reach },
        .heading = atan2(fx, -fz),
        .boat = (int32_t)boat,
        .visitor = visitor };
    return true;
}

// A pier from (X, Z) out to sea with boats on both sides, the first GAP from the shore and all
// CLEAR of the deck. Returns how many found room; without any there is no pier.
static int add_pier(Settler *s, const SettleFrame *f, double x, double z, const SettleSlots *slots,
    double gap, double clear, bool visitor)
{
    double tip = INFINITY;
    for (int side = 0; side < 2; ++side) {
        double end = x - SETTLE_DOCK_HALF - 0.4 - gap;
        for (int n = 0; n < slots->count[side]; ++n)
            end -= sizes[slots->boats[side][n]].x + 0.8;
        tip = fmin(tip, end + 1);
    }
    AtlasPoint outer = settle_at(f, tip, z), root = settle_at(f, x, z);
    if (settle_plan(s)->dock_count == SETTLE_LINES
        || site_height(&s->brief->ground, outer.x, outer.z) > -0.1
        || !settle_clear(s, dock_rect(outer, root, 0.3), 0)
        || !settle_open(s, (SettleLine) { outer, root }))
        return 0;
    for (double at = x - 3; at > tip; at -= 2) {
        AtlasPoint p = settle_at(f, at, z);
        if (site_height(&s->brief->ground, p.x, p.z) > DEEP)
            return 0;
    }
    SettleMark mark = settle_mark(s);
    add_dock(s, outer, root);
    int made = 0;
    for (int side = 0; side < 2; ++side) {
        double end = x - SETTLE_DOCK_HALF - 0.4 - gap;
        for (int n = 0; n < slots->count[side]; ++n) {
            SettleBoat boat = slots->boats[side][n];
            double off = SETTLE_DOCK_HALF + clear + sizes[boat].z / 2;
            double at = end - sizes[boat].x / 2 - 0.3;
            made += moor(s, settle_at(f, at, side ? z + off : z - off), settle_at(f, at, z), -f->c,
                -f->s, boat, visitor);
            end -= sizes[boat].x + 0.8;
        }
    }
    if (!made)
        settle_return(s, mark);
    return made;
}

bool settle_add_pier(Settler *s, const SettleFrame *f, double x, double z, SettleSlots slots)
{
    return add_pier(s, f, x, z, &slots, 0, 0.4, false) > 0;
}

// A long pier for craft that come in bow first. Its berths lie far out, so that there is open water
// behind them for an approach along an arc. All of them or nothing.
bool settle_add_landing(Settler *s, const SettleQuay *q, SettleSlots slots)
{
    static const double places[] = { 0.92, 0.08, 0.5, 0.72, 0.28 };
    for (size_t n = 0; n < sizeof(places) / sizeof(places[0]); ++n) {
        double z = q->knots[0].z + settle_quay_length(q) * places[n];
        SettleMark mark = settle_mark(s);
        if (add_pier(s, &q->frame, settle_quay_x(q, z), z, &slots, 38, 1.25, true)
            == slots.count[0] + slots.count[1])
            return true;
        settle_return(s, mark);
    }
    return false;
}

void settle_add_alongside(Settler *s, const SettleQuay *q, double z, SettleBoat boat)
{
    z += sizes[boat].x / 2 + 0.4;
    double x = face(q, z - sizes[boat].x / 2, z + sizes[boat].x / 2);
    moor(s, settle_at(&q->frame, x - 0.4 - sizes[boat].z / 2, z), settle_at(&q->frame, x + 0.2, z),
        -q->frame.s, q->frame.c, boat, false);
}

SettleQuay settle_row_quay(const SettleRow *row)
{
    return (SettleQuay) { .frame = row->frame,
        .knots = { { row->x, row->z }, { row->x, row->z + row->length } },
        .count = 2 };
}

bool settle_add_row(Settler *s, AtlasPoint anchor, int count, double extra, double radius,
    const AtlasPoint *toward, bool turn, bool mixed, WorldRandom *random, SettleRow *row)
{
    static const SettleColour colours[] = { { 147, 56, 44 }, { 160, 62, 46 }, { 132, 50, 41 },
        { 150, 60, 45 }, { 147, 56, 44 }, { 181, 150, 70 }, { 104, 132, 119 } };
    Settlement *plan = settle_plan(s);
    double width = world_between(random, 7.0, 8.2), depth = world_between(random, 9.0, 10.5);
    double length = count * width + 4 + extra;
    size_t found = find_fronts(s,
        (SiteFrontQuery) { .anchor = anchor,
            .toward = toward ? *toward : (AtlasPoint) { 0 },
            .facing = toward,
            .fit = turn,
            .length = length,
            .radius = radius,
            .spread = 3 });
    for (size_t n = 0; n < found; ++n) {
        const SiteFront *front = &s->fronts[n];
        SettleFrame f = settle_frame((AtlasPoint) { front->x, front->z }, front->angle);
        double z = -length / 2, floor = SETTLE_DECK + 0.02;
        AtlasPoint a = settle_at(&f, front->middle, z),
                   b = settle_at(&f, front->middle, z + length);
        SiteRect rects[SETTLE_SHEDS];
        int k = 0;
        for (; k < count; ++k) {
            double low, high;
            rects[k] = settle_rect(settle_at(&f, front->middle + SETTLE_DOCK_HALF + depth / 2,
                                       z + 2 + (k + 0.5) * width),
                depth, width, f.angle);
            site_relief(&s->brief->ground, rects[k], 2.5, &low, &high);
            if (high > SHED_GROUND || !site_dry(&s->brief->ground, rects[k], 0.12, 2.5, 0.1)
                || !settle_clear(s, rects[k], 0.6))
                break;
            floor
                = fmax(floor, high + 0.05); // One floor for the row, level with the deck or above.
        }
        if (k < count || !settle_clear(s, dock_rect(a, b, 0.2), 0)
            || !settle_open(s, (SettleLine) { a, b }))
            continue;
        add_dock(s, a, b);
        for (k = 0; k < count; ++k) {
            plan->sheds[plan->shed_count++] = (SettleShed) { .rect = rects[k],
                .angle = f.angle,
                .floor = floor,
                .open_bay = k % 3 == 1,
                .colour = colours[world_below(random, mixed ? 7 : 5)] };
            settle_block_out(s, rects[k], SITE_BUILDING);
        }
        *row = (SettleRow) { f, front->middle, z, length, depth };
        return true;
    }
    return false;
}
