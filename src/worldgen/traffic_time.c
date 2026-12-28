#include "worldgen/traffic_parts.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#define APART_WANTED 150.0 // Metres between any two craft under way,
#define APART_LEAST 100.0 // or one of them goes.
#define ROUND_APART 20.0 // From a round to anything that sails, also when both are moored.

enum {
    COVER_S = 4 * 3600, // All runs together.
    PERIOD_LEAST_S = 1500,
    PERIOD_MOST_S = 7200,
    REST_S = 300,
    START_STEP_S = 10, // Between the starts to choose from.
    SEARCH_S = 4, // Between the moments looked at in the choice,
    CHECK_S = 2, // and afterwards.
    ROUND_TICKS = BOAT_TICK_HZ / 10,
    MOMENTS = PERIOD_MOST_S / CHECK_S
};

typedef struct {
    bool sailing[MOMENTS];
    AtlasPoint at[MOMENTS];
} Track;

static AtlasPoint where(const TrafficCraft *c, uint64_t tick)
{
    BoatRoutePose pose = { 0 };
    boat_route_path_evaluate_valid(&c->path, c->total_ticks, tick, &pose, NULL);
    return (AtlasPoint) { pose.x, pose.z };
}

// Where C is every STEP ticks of a period when it starts at START. A craft in its own berth is not
// sailing.
static void follow(
    const TrafficCraft *c, uint64_t start, uint64_t period, uint64_t step, Track *out)
{
    for (uint64_t k = 0; k < period / step; ++k) {
        uint64_t local = (k * step + period - start) % period;
        out->sailing[k] = local < c->total_ticks;
        if (out->sailing[k])
            out->at[k] = where(c, local);
    }
}

// The least distance over COUNT moments, with A starting SHIFT moments later.
static double nearest(const Track *a, const Track *b, size_t count, size_t shift)
{
    double least = INFINITY;
    for (size_t k = 0; k < count; ++k) {
        size_t from = (k + count - shift) % count;
        if (a->sailing[from] && b->sailing[k])
            least = fmin(
                least, boat_route_length(b->at[k].x - a->at[from].x, b->at[k].z - a->at[from].z));
    }
    return least;
}

// The earliest start that keeps the craft apart, or that keeps them farthest apart. Starts within
// each limit are tried before later ones.
static uint64_t choose_start(const Track *tracks, int32_t n, uint64_t period)
{
    static const uint64_t limits_s[] = { 300, 600, 1200, 2400 };
    const uint64_t count = period / TRAFFIC_SECONDS(SEARCH_S);
    double best = -1;
    uint64_t start = 0;
    size_t limit = 0;
    for (uint64_t s = 0; s < period / BOAT_TICK_HZ; s += START_STEP_S) {
        for (; limit < 4 && s > limits_s[limit]; ++limit)
            if (best >= APART_WANTED)
                return start;
        double least = DBL_MAX;
        for (int32_t o = 0; o < n; ++o)
            least = fmin(least, nearest(&tracks[n], &tracks[o], count, s / SEARCH_S % count));
        if (least > best) {
            best = least;
            start = TRAFFIC_SECONDS(s);
        }
    }
    return start;
}

// Takes TRACKS as room for all craft.
static void set_starts(Traffic *t, Track *tracks)
{
    uint64_t longest = 0;
    for (int32_t n = 0; n < t->craft_count; ++n)
        if (t->crafts[n].total_ticks > longest)
            longest = t->crafts[n].total_ticks;
    const bool ferry = t->craft_count && t->crafts[0].kind == TRAFFIC_FERRY;
    longest += ferry ? 0 : TRAFFIC_SECONDS(REST_S);
    if (longest < TRAFFIC_SECONDS(PERIOD_LEAST_S))
        longest = TRAFFIC_SECONDS(PERIOD_LEAST_S);
    const uint64_t minute = TRAFFIC_SECONDS(60), period = (longest + minute - 1) / minute * minute;
    t->period_ticks = period;
    t->runs = (TRAFFIC_SECONDS(COVER_S) + period - 1) / period;
    const uint64_t search = TRAFFIC_SECONDS(SEARCH_S), check = TRAFFIC_SECONDS(CHECK_S);
    for (int32_t n = 0; n < t->craft_count; ++n) {
        TrafficCraft *c = &t->crafts[n];
        follow(c, 0, period, search, &tracks[n]);
        c->start_tick = n || !ferry ? choose_start(tracks, n, period) : 0;
        c->repeat_ticks = period;
        c->runs = t->runs;
        follow(c, c->start_tick / search * search, period, search, &tracks[n]);
    }
    for (int32_t n = 0; n < t->craft_count; ++n)
        follow(&t->crafts[n], t->crafts[n].start_tick, period, check, &tracks[n]);
    t->least_m = INFINITY;
    memset(t->least, 0, sizeof(t->least));
    for (int32_t a = 0; a < t->craft_count; ++a) {
        for (int32_t b = a + 1; b < t->craft_count; ++b) {
            double least = nearest(&tracks[a], &tracks[b], period / check, 0);
            if (least < t->least_m) {
                t->least_m = least;
                memcpy(t->least[0], t->crafts[a].id, TRAFFIC_ID);
                memcpy(t->least[1], t->crafts[b].id, TRAFFIC_ID);
            }
        }
    }
}

void traffic_schedule(Router *r)
{
    Traffic *t = r->out;
    Track *tracks = malloc(TRAFFIC_CRAFT * sizeof(*tracks));
    if (!tracks) {
        r->failed = true;
        return;
    }
    for (;;) {
        set_starts(t, tracks);
        if (t->least_m >= APART_LEAST)
            break;
        int32_t gone = t->craft_count - 1;
        while (strcmp(t->crafts[gone].id, t->least[0]) && strcmp(t->crafts[gone].id, t->least[1]))
            --gone;
        TrafficDrop drop = { .kind = t->crafts[gone].kind,
            .reason = TRAFFIC_TOO_CLOSE,
            .settlement = t->crafts[gone].home,
            .metres = t->least_m };
        memcpy(drop.pair, t->least, sizeof(drop.pair));
        traffic_drop(r, drop);
        traffic_remove(r, gone);
    }
    free(tracks);
}

// Where C is at TICK, and whether it is under way. False when a ferry is away.
static bool present(const TrafficCraft *c, uint64_t tick, AtlasPoint *at, bool *sailing)
{
    uint64_t local = tick >= c->start_tick ? (tick - c->start_tick) % c->repeat_ticks : 0;
    *sailing = tick >= c->start_tick && local < c->total_ticks;
    *at = where(c, *sailing ? local : 0);
    return *sailing || c->kind != TRAFFIC_FERRY;
}

static bool add_round(Router *r, const TrafficRound *round)
{
    Traffic *t = r->out;
    if (t->craft_count == TRAFFIC_CRAFT)
        return false;
    TrafficCraft *c = &t->crafts[t->craft_count];
    BoatRoundPiece turn[2];
    turn[0]
        = boat_round_arc_from(round->berth.at, round->berth.heading, round->radius, -BOAT_ROUTE_PI);
    turn[1] = boat_round_arc_from(turn[0].end, turn[0].end_heading, round->radius, -BOAT_ROUTE_PI);
    *c = (TrafficCraft) { .kind = TRAFFIC_FISHER,
        .home = round->settlement,
        .target = -1,
        .far = turn[0].end,
        .look = round->look,
        .call_count = 1,
        .calls = { { t->berth_count, 0 } },
        .start_tick = round->start_tick,
        .repeat_ticks = round->repeat_ticks,
        .runs = t->runs * (t->period_ticks / round->repeat_ticks),
        .least_radius_m = round->radius };
    memcpy(c->id, round->id, TRAFFIC_ID);
    memcpy(c->vessel, round->vessel, TRAFFIC_ID);
    if (!boat_route_round_path(turn, 2, round->speed, &c->path))
        return false;
    c->path.pieces[0].dwell_ticks = round->dwell_ticks;
    c->length_m = boat_round_piece_length(&turn[0]) + boat_round_piece_length(&turn[1]);
    if (!boat_route_path_validate(&c->path, &c->total_ticks) || t->period_ticks % c->repeat_ticks
        || c->start_tick + c->total_ticks > c->repeat_ticks)
        return false;

    // The shore and all hulls at rest. Closer samples than on the open sea, for tight places.
    AtlasPoint size = settle_boat_size((SettleBoat)round->look.boat);
    int samples = (int)(5 * c->length_m / 2) + 1;
    for (int k = 0; k <= 2 * samples; ++k) {
        const BoatRoundPiece *p = &turn[k > samples];
        double u = (double)(k > samples ? k - samples : k) / samples;
        BoatRouteStand at = { boat_round_piece_at(p, u), boat_round_piece_heading(p, u) };
        if (boat_route_harbour_blocker(
                r->harbour, &at, (BoatRouteHull) { size.x, size.z }, (BoatRouteIgnore) { NULL, 0 })
            != BOAT_ROUTE_HARBOUR_CLEAR)
            return false;
    }
    // The others, also when this craft lies in its berth.
    double least = INFINITY;
    int32_t with = 0;
    for (uint64_t tick = 0; tick < t->period_ticks; tick += ROUND_TICKS) {
        AtlasPoint here, there;
        bool sailing, other;
        present(c, tick, &here, &sailing);
        for (int32_t n = 0; n < t->craft_count; ++n) {
            if (!present(&t->crafts[n], tick, &there, &other))
                continue;
            double metres = boat_route_length(there.x - here.x, there.z - here.z);
            if (metres <= ROUND_APART)
                return false;
            if (sailing && metres < least) {
                least = metres;
                with = n;
            }
        }
    }
    if (least < APART_LEAST)
        return false;
    if (least < t->least_m) {
        t->least_m = least;
        memcpy(t->least[0], t->crafts[with].id, TRAFFIC_ID);
        memcpy(t->least[1], c->id, TRAFFIC_ID);
    }
    ++t->craft_count;
    return true;
}

bool traffic_add_rounds(Router *r, const TrafficRound *rounds, size_t count)
{
    for (size_t n = 0; n < count; ++n)
        if (!add_round(r, &rounds[n]))
            return false;
    return true;
}
