#include "core/saltvik.h"
#include "core/boat_clock.h"

#include <string.h>

// Service-relative milestones in the registered pack and its handoff animation.
enum {
    DEPART = 48 * BOAT_TICK_HZ,
    BEGIN = 2765,
    END = 4445,
    HOME = 7210,
    PERIOD = 120 * BOAT_TICK_HZ,
    HANDOFF = 28 * BOAT_TICK_HZ / 10
};

const BoatSceneService *saltvik_service(const BoatSceneDefinition *scene)
{
    if (!scene || !scene->services_present)
        return NULL;
    int route = boat_scene_find_route(scene, "saltvik_fishing");
    if (route < 0)
        return NULL;
    const BoatRoutePath *path = &scene->traffic.actors[route].open_path;
    uint64_t begin, end, total;
    if (!boat_service_dock_interval(path, 0, &begin, &end) || begin != BEGIN || end != END
        || !boat_route_path_validate(path, &total) || total != HOME)
        return NULL;
    for (unsigned i = 0; i < scene->service_count; ++i) {
        const BoatSceneService *s = &scene->services[i];
        if (s->kind == BOAT_SERVICE_RESIDENT && !strcmp(s->vessel, "saltvik_skiff")
            && !strcmp(s->route, "saltvik_fishing") && !strcmp(s->berth, "saltvik_landing")
            && s->start_tick == DEPART && s->repeat_ticks == PERIOD && s->runs == SALTVIK_TRIPS)
            return s;
    }
    return NULL;
}

const char *saltvik_actor_name(SaltvikActor actor)
{
    static const char *const names[] = { "fisher", "dockworker", "nature" };
    return (unsigned)actor < sizeof(names) / sizeof(*names) ? names[actor] : "unknown";
}

const char *saltvik_action_name(SaltvikAction action)
{
    static const char *const names[]
        = { "wait", "haul", "land", "carry", "collect", "hang", "dry", "renew" };
    return (unsigned)action < sizeof(names) / sizeof(*names) ? names[action] : "unknown";
}

const char *saltvik_reason_name(SaltvikReason reason)
{
    static const char *const names[] = { "eligible", "ground_empty", "hold_full", "hold_empty",
        "landing_full", "landing_empty", "rack_full", "none_dry" };
    return (unsigned)reason < sizeof(names) / sizeof(*names) ? names[reason] : "unknown";
}

SaltvikConfig saltvik_defaults(void)
{
    return (SaltvikConfig) { .seed = 2, .ground = 7, .hold = 3, .landing = 4, .rack = 4 };
}

bool saltvik_init(Saltvik *sim, SaltvikConfig config)
{
    if (!sim || !config.ground || config.ground > SALTVIK_CAPACITY || !config.hold
        || config.hold > SALTVIK_BOX || !config.landing || config.landing > SALTVIK_CAPACITY
        || !config.rack || config.rack > SALTVIK_CAPACITY)
        return false;
    *sim = (Saltvik) { .view = { .config = config, .stock.ground = config.ground },
        .random = config.seed,
        .haul = DEPART + END - 9 * BOAT_TICK_HZ / 2,
        .land = DEPART + HOME + HANDOFF,
        .work = DEPART + HOME + HANDOFF,
        .renew = 2 * PERIOD };
    return true;
}

const SaltvikSnapshot *saltvik_snapshot(const Saltvik *sim) { return &sim->view; }

const SaltvikEvent *saltvik_event(const Saltvik *sim, unsigned oldest_index)
{
    if (oldest_index >= sim->view.count)
        return NULL;
    return &sim->events[(sim->view.dropped + oldest_index) % SALTVIK_HISTORY];
}

static unsigned smaller(unsigned a, unsigned b) { return a < b ? a : b; }

// Score available quantities at the source. A blocked option cannot beat waiting.
static void offer(SaltvikEvent *e, SaltvikAction action, unsigned quantity, SaltvikReason blocked,
    unsigned priority)
{
    e->options[e->count++] = (SaltvikOption) { .action = action,
        .quantity = quantity,
        .score = quantity * priority,
        .reason = quantity ? SALTVIK_ELIGIBLE : blocked };
}

static void choose(SaltvikEvent *e)
{
    e->options[e->count++] = (SaltvikOption) { .action = SALTVIK_WAIT, .score = 1 };
    const SaltvikOption *best = NULL;
    for (unsigned i = 0; i < e->count; ++i) {
        const SaltvikOption *o = &e->options[i];
        if (o->reason == SALTVIK_ELIGIBLE && (!best || o->score > best->score))
            best = o;
    }
    e->action = best->action;
    e->quantity = best->quantity;
}

static void fisher(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikSnapshot *v = &sim->view;
    SaltvikStock *s = &v->stock;
    e->actor = SALTVIK_FISHER;
    if (e->tick == sim->haul) {
        // One draw per offshore opportunity, even with a full hold.
        sim->random = sim->random * 1664525u + 1013904223u;
        unsigned catch = 1 + (sim->random >> 16) % SALTVIK_BOX;
        offer(e, SALTVIK_HAUL, smaller(smaller(s->ground, catch), v->config.hold - s->hold),
            !s->ground ? SALTVIK_GROUND_EMPTY : SALTVIK_HOLD_FULL, 2);
        choose(e);
        s->ground -= e->quantity;
        s->hold += e->quantity;
        sim->haul = v->trips + 1 < SALTVIK_TRIPS ? sim->haul + PERIOD : 0;
    } else {
        offer(e, SALTVIK_LAND, smaller(s->hold, v->config.landing - s->landing),
            !s->hold ? SALTVIK_HOLD_EMPTY : SALTVIK_LANDING_FULL, 2);
        choose(e);
        s->hold -= e->quantity;
        s->landing += e->quantity;
        // A final backlog can still be unloaded while tied up.
        if (v->trips < SALTVIK_TRIPS)
            ++v->trips;
        sim->land = v->trips < SALTVIK_TRIPS || s->hold ? sim->land + PERIOD : 0;
    }
}

static void worker(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikStock *s = &sim->view.stock;
    e->actor = SALTVIK_WORKER;
    unsigned space = sim->view.config.rack - s->drying - s->dry;
    // Prefer a fresh fish to a dry one, but clear a large ready batch before a small load.
    offer(e, SALTVIK_CARRY, smaller(s->landing, smaller(SALTVIK_BOX, space)),
        !s->landing ? SALTVIK_LANDING_EMPTY : SALTVIK_RACK_FULL, 3);
    offer(e, SALTVIK_COLLECT, smaller(s->dry, SALTVIK_BOX), SALTVIK_NONE_DRY, 2);
    choose(e);
    if (e->action == SALTVIK_CARRY) {
        s->landing -= e->quantity;
        s->carried = e->quantity;
        sim->hang = e->tick + 24 * BOAT_TICK_HZ - HANDOFF;
    } else if (e->action == SALTVIK_COLLECT) {
        s->dry -= e->quantity;
        s->collected += e->quantity;
    }
    // A round trip takes under a minute. Stop polling once the last delivery clears.
    sim->work
        = sim->land || s->landing || s->carried || s->drying || s->dry ? sim->work + PERIOD / 2 : 0;
}

static void timed_effect(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikStock *s = &sim->view.stock;
    e->actor = SALTVIK_NATURE;
    if (e->tick == sim->renew) {
        e->action = SALTVIK_RENEW;
        e->quantity = smaller(4, sim->view.config.ground - s->ground);
        s->ground += e->quantity;
        s->renewed += e->quantity;
        sim->renew = sim->haul || s->ground < sim->view.config.ground ? sim->renew + 2 * PERIOD : 0;
    } else if (e->tick == sim->hang) {
        // Space reserved by CARRY. No other worker can fill these places en route.
        e->actor = SALTVIK_WORKER;
        e->action = SALTVIK_HANG;
        e->quantity = 1;
        s->drying++;
        s->carried--;
        sim->hang = s->carried ? sim->hang + BOAT_TICK_HZ : 0;
        for (unsigned i = 0; i < sim->view.config.rack; ++i)
            if (!sim->dry_at[i]) {
                sim->dry_at[i] = e->tick + 180 * BOAT_TICK_HZ;
                break;
            }
    } else {
        e->action = SALTVIK_DRY;
        e->quantity = 1;
        s->drying--;
        s->dry++;
        for (unsigned i = 0; i < sim->view.config.rack; ++i)
            if (sim->dry_at[i] == e->tick) {
                sim->dry_at[i] = 0;
                break;
            }
    }
}

static uint64_t earlier(uint64_t a, uint64_t b) { return !a || (b && b < a) ? b : a; }

bool saltvik_advance(Saltvik *sim, uint64_t tick, SaltvikSink sink, void *context)
{
    if (!sim || tick < sim->view.tick)
        return false;
    SaltvikSnapshot *v = &sim->view;
    for (;;) {
        // Zero marks an inactive timer. Process the handoff before the worker at that tick.
        uint64_t next = earlier(earlier(sim->haul, sim->land), earlier(sim->work, sim->hang));
        next = earlier(next, sim->renew);
        for (unsigned i = 0; i < v->config.rack; ++i)
            next = earlier(next, sim->dry_at[i]);
        if (!next || next > tick)
            break;
        v->tick = next;
        unsigned index = v->count + v->dropped;
        SaltvikEvent e = { .tick = next, .id = index + 1, .before = v->stock };
        if (next == sim->haul || next == sim->land)
            fisher(sim, &e);
        else if (next == sim->work)
            worker(sim, &e);
        else
            timed_effect(sim, &e);
        e.after = v->stock;
        sim->events[index % SALTVIK_HISTORY] = e;
        if (v->count == SALTVIK_HISTORY)
            v->dropped++;
        else
            v->count++;
        if (sink)
            sink(context, &e);
    }
    v->tick = tick;
    return true;
}
