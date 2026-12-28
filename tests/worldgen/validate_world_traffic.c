#include "core/boat_clock.h"
#include "core/boat_route_math.h"
#include "support/world_fixture.h"
#include "worldgen/traffic.h"

#include <stdio.h>
#include <string.h>

static const SettleBerth *berth_of(const World *w, const Traffic *t, int32_t n)
{
    return &w->settled->plans[t->berths[n].settlement].berths[t->berths[n].berth];
}

static bool ends_with(const char *text, const char *tail)
{
    size_t length = strlen(text), end = strlen(tail);
    return length >= end && !strcmp(text + length - end, tail);
}

static int count(const Traffic *t, int kind)
{
    int found = 0;
    for (int n = 0; n < t->craft_count; ++n)
        found += t->crafts[n].kind == kind;
    return found;
}

static const TrafficDrop *drop(const Traffic *t, int reason)
{
    for (int n = 0; n < t->drop_count; ++n)
        if (t->drops[n].reason == (int32_t)reason)
            return &t->drops[n];
    return NULL;
}

static BoatRoutePoint end_of(const BoatRoutePathPiece *p)
{
    if (p->kind == BOAT_ROUTE_PATH_LINE)
        return (BoatRoutePoint) { p->shape.line.end_x, p->shape.line.end_z };
    double angle = p->shape.arc.start_angle + p->shape.arc.sweep;
    return (BoatRoutePoint) { p->shape.arc.centre_x + p->shape.arc.radius * boat_route_cos(angle),
        p->shape.arc.centre_z + p->shape.arc.radius * boat_route_sin(angle) };
}

static bool at_berth(BoatRoutePoint p, const SettleBerth *b)
{
    return hypot(p.x - b->at.x, p.z - b->at.z) < 1e-6;
}

static int check_craft(const World *w, const Traffic *t, const TrafficCraft *c)
{
    uint64_t total;
    CHECK(boat_route_path_validate(&c->path, &total) && total == c->total_ticks);
    CHECK(c->path.count <= BOAT_ROUTE_PATH_PIECES && !c->path.loop);
    CHECK(c->repeat_ticks == t->period_ticks && c->runs == t->runs);
    CHECK(c->start_tick < t->period_ticks && c->total_ticks <= t->period_ticks);
    CHECK(c->length_m > 1000 && c->least_radius_m >= 12);
    BoatRoutePose start, end;
    CHECK(boat_route_path_evaluate(&c->path, 0, &start, NULL));
    CHECK(boat_route_path_evaluate(&c->path, total, &end, NULL));
    const SettleBerth *home = berth_of(w, t, c->calls[c->call_count - 1].berth);
    CHECK(home->visitor && home->boat == c->look.boat);
    CHECK(at_berth((BoatRoutePoint) { start.x, start.z }, home));
    CHECK(at_berth((BoatRoutePoint) { end.x, end.z }, home));

    // It stays only where it calls or turns, and at sea it never leaves the player's water.
    int stays = 0;
    for (unsigned n = 0; n < c->path.count; ++n)
        stays += c->path.pieces[n].dwell_ticks > 0;
    CHECK(stays == c->call_count);
    const int64_t body = water_map_body(w->map, 0, 0);
    for (uint64_t tick = 0; tick < total; tick += BOAT_TICK_HZ) {
        CHECK(boat_route_path_evaluate(&c->path, tick, &end, NULL));
        CHECK(water_map_body(w->map, end.x, end.z) == body);
        CHECK(water_map_shore(w->map, end.x, end.z, 64) > 2);
    }
    if (c->kind == TRAFFIC_FERRY) {
        CHECK(c == t->crafts && !strcmp(c->id, "ferry_tour") && !c->start_tick);
        CHECK(c->call_count >= 2 && c->target < 0);
        for (int k = 0; k < c->call_count; ++k) {
            const TrafficCall *call = &c->calls[k];
            CHECK(ends_with(t->berths[call->berth].id, "_visit"));
            CHECK(w->settled->plans[t->berths[call->berth].settlement].role == COAST_VILLAGE);
            CHECK(!k || call->piece > c->calls[k - 1].piece);
            CHECK(at_berth(end_of(&c->path.pieces[call->piece]), berth_of(w, t, call->berth)));
            CHECK(c->path.pieces[call->piece].dwell_ticks == BOAT_TICK_HZ * 90);
        }
        CHECK(c->calls[c->call_count - 1].piece == (int32_t)c->path.count - 1);
        return 0;
    }
    CHECK(c->call_count == 1 && !c->calls[0].piece);
    CHECK(t->berths[c->calls[0].berth].settlement == c->home);
    const Settlement *from = &w->settled->plans[c->home];
    if (c->kind == TRAFFIC_FISHER) {
        CHECK(from->role == COAST_FISHING && c->target < 0);
        CHECK(water_map_shore(w->map, c->far.x, c->far.z, 100) >= 60);
        CHECK(total <= BOAT_TICK_HZ * 1800);
    } else {
        CHECK(from->role == COAST_MARINA && c->target > 0 && c->target != c->home);
        CHECK(w->settled->plans[c->target].role != COAST_FISHING);
        CHECK(total <= BOAT_TICK_HZ * 1500);
    }
    return 0;
}

static int check_berths(const World *w, const Traffic *t)
{
    int total = 0;
    for (int s = 0; s < w->settled->count; ++s)
        total += w->settled->plans[s].berth_count;
    CHECK(t->berth_count == total);
    for (int n = 0; n < t->berth_count; ++n) {
        const char *id = t->berths[n].id;
        CHECK(id[0] >= 'a' && id[0] <= 'z');
        bool guest = ends_with(id, "_visit") || ends_with(id, "_dock");
        CHECK(guest == berth_of(w, t, n)->visitor);
        for (int k = 0; k < n; ++k)
            CHECK(strcmp(id, t->berths[k].id));
    }
    return 0;
}

// Two craft under way are never near each other, in any run.
static int check_apart(const Traffic *t)
{
    double least = INFINITY;
    for (uint64_t tick = 0; tick < t->period_ticks; tick += BOAT_TICK_HZ * 2) {
        BoatRoutePose at[TRAFFIC_CRAFT];
        bool sails[TRAFFIC_CRAFT];
        for (int n = 0; n < t->craft_count; ++n) {
            const TrafficCraft *c = &t->crafts[n];
            uint64_t local = (tick + t->period_ticks - c->start_tick) % t->period_ticks;
            sails[n] = local < c->total_ticks;
            CHECK(boat_route_path_evaluate(&c->path, local, &at[n], NULL));
            for (int k = 0; k < n; ++k)
                if (sails[n] && sails[k])
                    least = fmin(least, hypot(at[n].x - at[k].x, at[n].z - at[k].z));
        }
    }
    CHECK(t->craft_count < 2 || fabs(least - t->least_m) < 1e-6);
    CHECK(t->least_m >= 100 && t->period_ticks * t->runs >= (uint64_t)BOAT_TICK_HZ * 4 * 3600);
    return 0;
}

static int check_gulls(const World *w, const Traffic *t)
{
    CHECK(t->flock_count == 4);
    CHECK(ends_with(t->flocks[0].id, "_gulls") && t->flocks[0].follow < 0);
    CHECK(!strcmp(t->flocks[1].id, "fishing_followers"));
    CHECK(t->crafts[t->flocks[1].follow].kind == TRAFFIC_FISHER);
    CHECK(!strcmp(t->flocks[3].id, "boathouse_gulls"));
    AtlasPoint middle = w->settled->plans[0].centre;
    CHECK(hypot(t->flocks[2].x - middle.x, t->flocks[2].z - middle.z) < 200);
    return 0;
}

static int check_rounds(const World *w, const WorldBrief *brief, const Traffic *plain)
{
    int fisher = 0;
    while (plain->crafts[fisher].kind != TRAFFIC_FISHER)
        ++fisher;
    TrafficRound round = { .id = "round",
        .vessel = "skiff",
        .settlement = 1,
        .berth = { { 0, 0 }, 0.5 },
        .radius = 15,
        .speed = 3,
        .dwell_ticks = BOAT_TICK_HZ * 14,
        .start_tick = BOAT_TICK_HZ * 10,
        .repeat_ticks = plain->period_ticks / 4,
        .look = { .boat = SETTLE_SKIFF } };
    Traffic *t = NULL;
    // Somewhere near the start there is a place for it. The planned craft do not change.
    for (int n = 0; n < 49 && !t; ++n) {
        round.berth.at = (BoatRoutePoint) { 100 * (n % 7 - 3), 100 * (n / 7 - 3) };
        TrafficStatus status = world_traffic(w, brief, &round, 1, &t);
        CHECK(status == (t ? TRAFFIC_DONE : TRAFFIC_BAD_ROUND));
    }
    CHECK(t && t->craft_count == plain->craft_count + 1);
    for (int n = 0; n < plain->craft_count; ++n)
        CHECK(!memcmp(&t->crafts[n].path, &plain->crafts[n].path, sizeof(BoatRoutePath)));
    const TrafficCraft *c = &t->crafts[t->craft_count - 1];
    CHECK(!strcmp(c->id, "round") && c->calls[0].berth == t->berth_count && c->path.count == 2);
    CHECK(c->runs == 4 * t->runs && c->start_tick == round.start_tick);
    CHECK(fabs(c->length_m - 2 * BOAT_ROUTE_PI * 15) < 1e-9);
    traffic_free(t);

    const TrafficRound good = round;
    round.repeat_ticks -= 7; // Not a part of the period.
    CHECK(world_traffic(w, brief, &round, 1, &t) == TRAFFIC_BAD_ROUND && !t);
    round = good;
    round.berth.at
        = (BoatRoutePoint) { w->settled->plans[0].centre.x, w->settled->plans[0].centre.z };
    CHECK(world_traffic(w, brief, &round, 1, &t) == TRAFFIC_BAD_ROUND && !t);
    round = good;
    BoatRoutePoint far = plain->crafts[fisher].far; // In the way of the boat there.
    round.berth.at = far;
    CHECK(world_traffic(w, brief, &round, 1, &t) == TRAFFIC_BAD_ROUND && !t);
    round = good;
    round.radius = NAN;
    CHECK(world_traffic(w, brief, &round, 1, &t) == TRAFFIC_BAD_INPUT && !t);
    return 0;
}

// Take the world's harbours away one thing at a time. Each time the craft that remain are fine.
static int check_drops(const World *w, const WorldBrief *brief)
{
    SettleWorld *all = w->settled;
    const SettleWorld kept = *all;
    Traffic *t;

    // One village alone has no ferry, and a marina without free berths sends nobody out.
    int villages = 0;
    for (int s = 0; s < all->count; ++s)
        if (all->plans[s].role == COAST_VILLAGE && villages++)
            all->plans[s].berth_count = 0;
        else if (all->plans[s].role == COAST_MARINA)
            all->plans[s].berth_count = 0;
    CHECK(villages > 1 && world_traffic(w, brief, NULL, 0, &t) == TRAFFIC_DONE);
    CHECK(drop(t, TRAFFIC_NO_SECOND_VILLAGE)->from == 0 && !count(t, TRAFFIC_FERRY));
    CHECK(!count(t, TRAFFIC_LEISURE) && drop(t, TRAFFIC_FEWER)->count == 0);
    CHECK(count(t, TRAFFIC_FISHER) && !t->crafts[0].start_tick);
    traffic_free(t);
    *all = kept;

    // Nobody sails when no berth is free. There are still gulls over the start.
    for (int s = 0; s < all->count; ++s)
        for (int b = 0; b < all->plans[s].berth_count; ++b)
            all->plans[s].berths[b].visitor = false;
    CHECK(world_traffic(w, brief, NULL, 0, &t) == TRAFFIC_DONE);
    CHECK(!t->craft_count && isinf(t->least_m) && t->runs && t->flock_count == 2);
    CHECK(drop(t, TRAFFIC_NO_BERTH)->kind == TRAFFIC_FISHER);
    CHECK(drop(t, TRAFFIC_NO_SECOND_VILLAGE)->from == -1);
    traffic_free(t);
    *all = kept;

    // A boat moored across the ferry's berth at home closes every leg.
    for (int s = 0; s < all->count; ++s) {
        Settlement *p = &all->plans[s];
        for (int b = 0; p->role == COAST_VILLAGE && b < p->berth_count; ++b) {
            if (!p->berths[b].visitor || p->berth_count == SETTLE_BERTHS)
                continue;
            SettleBerth *block = &p->berths[p->berth_count++];
            *block = p->berths[b];
            block->visitor = false;
            block->heading += BOAT_ROUTE_PI / 2;
            break;
        }
    }
    CHECK(world_traffic(w, brief, NULL, 0, &t) == TRAFFIC_DONE && !count(t, TRAFFIC_FERRY));
    CHECK(drop(t, TRAFFIC_NO_LEG)->voyage.fault == VOYAGE_UNPLANNED);
    CHECK(drop(t, TRAFFIC_NO_VILLAGE_PAIR) && !drop(t, TRAFFIC_NO_SECOND_VILLAGE));
    traffic_free(t);
    *all = kept;
    return 0;
}

int main(void)
{
    static SettleFixture f;
    WorldBrief brief;
    CHECK(settle_fixture(&f, 25) && world_brief(&f, 170, &brief));
    World *w;
    CHECK(world_lay(&brief, &w) == WORLD_DONE);
    Traffic *t, *again;
    CHECK(world_traffic(w, &brief, NULL, 0, &t) == TRAFFIC_DONE);
    CHECK(count(t, TRAFFIC_FERRY) == 1 && count(t, TRAFFIC_FISHER) == 2);
    CHECK(count(t, TRAFFIC_LEISURE) == 2 && !t->drop_count);
    for (int n = 0; n < t->craft_count; ++n)
        if (check_craft(w, t, &t->crafts[n]))
            return 1;
    if (check_berths(w, t) || check_apart(t) || check_gulls(w, t))
        return 1;
    CHECK(world_traffic(w, &brief, NULL, 0, &again) == TRAFFIC_DONE);
    CHECK(!memcmp(t, again, sizeof(*t)));
    traffic_free(again);
    if (check_rounds(w, &brief, t) || check_drops(w, &brief))
        return 1;
    CHECK(world_traffic(NULL, &brief, NULL, 0, &again) == TRAFFIC_BAD_INPUT && !again);
    traffic_free(t);
    traffic_free(NULL);
    world_free(w);
    world_brief_free(&brief);
    free(f.ground);
    coast_place_free(&f.place);
    coast_free(&f.coast);
    puts("world_traffic=ok");
    return 0;
}
