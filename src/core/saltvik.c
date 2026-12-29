#include "core/saltvik.h"

#include <string.h>

enum {
    END = SALTVIK_FAR_ARC + SALTVIK_FAR_LONG,
    HOME = END + SALTVIK_FAR_ARC,
    HANDOFF = 28 * BOAT_TICK_HZ / 10
};

typedef struct {
    unsigned out, back, pack, short_stop, long_stop;
} FishingTime;

static const FishingTime timing[] = {
    [SALTVIK_FAR] = { SALTVIK_FAR_ARC, SALTVIK_FAR_ARC, 180, SALTVIK_FAR_SHORT, SALTVIK_FAR_LONG },
    [SALTVIK_NEAR]
    = { SALTVIK_NEAR_ARC, 2 * SALTVIK_NEAR_ARC, 300, SALTVIK_NEAR_SHORT, SALTVIK_NEAR_LONG },
};

unsigned saltvik_daylight_ticks(uint64_t tick)
{
    unsigned now = boat_local_tick(tick);
    if (now < 6 * BOAT_HOUR_TICKS || now >= 18 * BOAT_HOUR_TICKS)
        return 0;
    return 18 * BOAT_HOUR_TICKS - now;
}

SaltvikRoutine saltvik_routine(uint64_t tick)
{
    enum { WALK = 24 * BOAT_TICK_HZ, LAMP = 30 * BOAT_TICK_HZ, NIGHT = 12 * BOAT_HOUR_TICKS };
    if (saltvik_daylight_ticks(tick))
        return (SaltvikRoutine) { .phase = SALTVIK_ABOARD };
    unsigned since_dusk = (boat_local_tick(tick) + 6 * BOAT_HOUR_TICKS) % (24 * BOAT_HOUR_TICKS);
    if (since_dusk < WALK)
        return (SaltvikRoutine) { SALTVIK_WALK_HOME, (float)since_dusk / WALK, false };
    if (since_dusk >= NIGHT - WALK)
        return (SaltvikRoutine) { SALTVIK_WALK_BACK, (float)(NIGHT - since_dusk) / WALK, false };
    return (SaltvikRoutine) { SALTVIK_INDOORS, 1, since_dusk < WALK + LAMP };
}

static bool matches(const BoatSceneService *s)
{
    return s->kind == BOAT_SERVICE_RESIDENT && !strcmp(s->vessel, "saltvik_skiff")
        && !strcmp(s->route, "saltvik_fishing") && !strcmp(s->berth, "saltvika_landing")
        && s->start_tick == SALTVIK_DEPART && s->repeat_ticks == SALTVIK_PERIOD
        && s->runs == SALTVIK_TRIPS;
}

const BoatSceneService *saltvik_service(const BoatSceneDefinition *scene)
{
    if (!scene || !scene->services_present || !scene->saltvik_service
        || scene->saltvik_service > scene->service_count)
        return NULL;
    const BoatSceneService *s = &scene->services[scene->saltvik_service - 1];
    return matches(s) ? s : NULL;
}

void saltvik_path(BoatRoutePath *out, const BoatRoutePath *base, SaltvikTrip trip)
{
    // Split the same swept circle into halves or thirds. Keep the packed motion limits.
    BoatRouteArc arc = base->pieces[0].shape.arc;
    out->count = trip.ground == SALTVIK_NEAR ? 3 : 2;
    out->loop = false;
    arc.sweep = -BOAT_TWO_PI / out->count;
    arc.duration_ticks = trip.ground == SALTVIK_NEAR ? SALTVIK_NEAR_ARC : SALTVIK_FAR_ARC;
    for (unsigned i = 0; i < out->count; ++i) {
        out->pieces[i] = (BoatRoutePathPiece) {
            .kind = BOAT_ROUTE_PATH_ARC, .shape.arc = arc, .dwell_ticks = i ? 0 : trip.dwell_ticks
        };
        arc.start_angle = remainder(arc.start_angle + arc.sweep, BOAT_TWO_PI);
    }
}

static bool fishing_circle(const BoatRoutePath *path, const BoatSceneBerth *berth)
{
    if (!berth || path->count != 2 || path->loop)
        return false;
    for (unsigned i = 0; i < 2; ++i) {
        const BoatRoutePathPiece *p = &path->pieces[i];
        if (p->kind != BOAT_ROUTE_PATH_ARC || p->shape.arc.radius != 22
            || p->shape.arc.sweep != -BOAT_TWO_PI / 2
            || p->shape.arc.duration_ticks != SALTVIK_FAR_ARC
            || p->dwell_ticks != (i ? 0 : SALTVIK_FAR_LONG))
            return false;
    }
    const BoatServiceBerthPose pose = { berth->x, berth->z, berth->heading };
    const BoatServiceDefinition resident = { .kind = BOAT_SERVICE_RESIDENT };
    const SaltvikTrip variants[]
        = { { SALTVIK_FAR, SALTVIK_FAR_SHORT }, { SALTVIK_FAR, SALTVIK_FAR_LONG },
              { SALTVIK_NEAR, SALTVIK_NEAR_SHORT }, { SALTVIK_NEAR, SALTVIK_NEAR_LONG } };
    for (unsigned i = 0; i < sizeof(variants) / sizeof(*variants); ++i) {
        BoatRoutePath trip;
        saltvik_path(&trip, path, variants[i]);
        if (boat_service_validate(&resident, &trip, pose, NULL) != BOAT_SERVICE_OK)
            return false;
    }
    return true;
}

bool saltvik_bind(BoatSceneDefinition *scene, SaltvikConfig config)
{
    if (!scene)
        return false;
    if (!scene->services_present) {
        scene->saltvik_service = 0;
        return false;
    }
    for (unsigned i = 0; i < scene->service_count; ++i) {
        const BoatSceneService *s = &scene->services[i];
        if (!matches(s))
            continue;
        int route = boat_scene_find_route(scene, s->route);
        const BoatSceneVessel *v = boat_scene_find_vessel(scene, s->vessel);
        if (route < 0 || !v || v->recipe != BOAT_SCENE_BERTH_SKIFF
            || !fishing_circle(
                &scene->traffic.actors[route].open_path, boat_scene_find_berth(scene, s->berth)))
            break;
        if (!saltvik_itinerary(&scene->saltvik, config))
            return false;
        scene->saltvik_service = i + 1;
        return true;
    }
    scene->saltvik_service = 0;
    return false;
}

const char *saltvik_ground_name(SaltvikGround ground)
{
    static const char *const names[] = { "none", "far", "near" };
    return (unsigned)ground < sizeof(names) / sizeof(*names) ? names[ground] : "unknown";
}

const char *saltvik_actor_name(SaltvikActor actor)
{
    static const char *const names[] = { "fisher", "dockworker", "nature" };
    return (unsigned)actor < sizeof(names) / sizeof(*names) ? names[actor] : "unknown";
}

const char *saltvik_action_name(SaltvikAction action)
{
    static const char *const names[] = { "wait", "haul", "land", "carry", "collect", "hang", "dry",
        "renew", "depart_far", "depart_near", "return", "cast" };
    return (unsigned)action < sizeof(names) / sizeof(*names) ? names[action] : "unknown";
}

const char *saltvik_reason_name(SaltvikReason reason)
{
    static const char *const names[]
        = { "eligible", "ground_empty", "hold_full", "hold_empty", "landing_full", "landing_empty",
              "rack_full", "none_dry", "resting", "too_late", "unload_first", "cast_limit" };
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
    *sim = (Saltvik) { .view = { .config = config,
                           .stock = { .ground = config.ground,
                               .far = (config.ground + 1) / 2,
                               .near = config.ground / 2 } },
        .random = config.seed,
        .depart = SALTVIK_DEPART,
        .work = SALTVIK_DEPART + HOME + HANDOFF,
        .renew = 2 * SALTVIK_PERIOD };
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

// Intent changes no stock. Only a transfer carries a quantity.
static void intent(SaltvikEvent *e, SaltvikAction action, unsigned score, SaltvikReason reason)
{
    e->options[e->count++] = (SaltvikOption) {
        .action = action, .reason = reason, .score = reason == SALTVIK_ELIGIBLE ? score : 0
    };
}

static void choose(SaltvikEvent *e)
{
    const SaltvikOption *best = NULL;
    for (unsigned i = 0; i < e->count; ++i) {
        const SaltvikOption *o = &e->options[i];
        if (o->reason == SALTVIK_ELIGIBLE && (!best || o->score > best->score))
            best = o;
    }
    e->action = best->action;
    e->quantity = best->quantity;
}

static void destination(const SaltvikSnapshot *v, SaltvikEvent *e, SaltvikGround ground)
{
    const FishingTime *t = &timing[ground];
    unsigned light = saltvik_daylight_ticks(e->tick);
    const SaltvikStock *s = &v->stock;
    unsigned supply = ground == SALTVIK_FAR ? s->far : s->near;
    unsigned space = v->config.landing - s->landing;
    SaltvikReason reason = !light                             ? SALTVIK_RESTING
        : light <= t->out + t->short_stop + t->back + HANDOFF ? SALTVIK_TOO_LATE
        : s->hold                                             ? SALTVIK_UNLOAD_FIRST
        : !space                                              ? SALTVIK_LANDING_FULL
        : !supply                                             ? SALTVIK_GROUND_EMPTY
                                                              : SALTVIK_ELIGIBLE;
    // Prefer a box the landing can accept, then a richer ground. A growing queue favours waiting.
    unsigned load = smaller(supply, smaller(v->config.hold, space));
    intent(e, ground == SALTVIK_FAR ? SALTVIK_DEPART_FAR : SALTVIK_DEPART_NEAR, 3 * load + supply,
        reason);
}

static void depart(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikSnapshot *v = &sim->view;
    destination(v, e, SALTVIK_FAR);
    destination(v, e, SALTVIK_NEAR);
    intent(e, SALTVIK_WAIT, 1 + v->stock.landing, SALTVIK_ELIGIBLE);
    choose(e);
    ++v->slots;
    sim->depart = v->slots < SALTVIK_TRIPS ? e->tick + SALTVIK_PERIOD : 0;
    if (e->action == SALTVIK_WAIT)
        return;
    e->ground = e->action == SALTVIK_DEPART_FAR ? SALTVIK_FAR : SALTVIK_NEAR;
    v->trip.ground = e->ground;
    const FishingTime *t = &timing[e->ground];
    sim->haul = e->tick + t->out + t->short_stop - t->pack;
}

static void haul(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikSnapshot *v = &sim->view;
    SaltvikStock *s = &v->stock;
    unsigned *supply = e->ground == SALTVIK_FAR ? &s->far : &s->near;
    sim->random = sim->random * 1664525u + 1013904223u;
    unsigned catch = 1 + (sim->random >> 16) % SALTVIK_BOX;
    offer(e, SALTVIK_HAUL, smaller(smaller(*supply, catch), v->config.hold - s->hold),
        !*supply ? SALTVIK_GROUND_EMPTY : SALTVIK_HOLD_FULL, 2);
    intent(e, SALTVIK_WAIT, 1, SALTVIK_ELIGIBLE);
    choose(e);
    *supply -= e->quantity;
    s->ground -= e->quantity;
    s->hold += e->quantity;
    sim->haul = 0;
    sim->decide = e->tick;
}

static void decide_return(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikSnapshot *v = &sim->view;
    const SaltvikStock *s = &v->stock;
    const FishingTime *t = &timing[e->ground];
    unsigned supply = e->ground == SALTVIK_FAR ? s->far : s->near;
    unsigned room = v->config.hold - s->hold;
    unsigned extra = t->long_stop - t->short_stop;
    unsigned home = t->pack + t->back + HANDOFF;
    SaltvikReason reason = v->trip.dwell_ticks            ? SALTVIK_CAST_LIMIT
        : !room                                           ? SALTVIK_HOLD_FULL
        : !supply                                         ? SALTVIK_GROUND_EMPTY
        : saltvik_daylight_ticks(e->tick) <= home + extra ? SALTVIK_TOO_LATE
                                                          : SALTVIK_ELIGIBLE;
    intent(e, SALTVIK_RETURN, s->hold + s->landing, SALTVIK_ELIGIBLE);
    intent(e, SALTVIK_CAST, 3 * smaller(room, supply), reason);
    choose(e);
    sim->decide = 0;
    if (e->action == SALTVIK_CAST) {
        v->trip.dwell_ticks = t->long_stop;
        sim->haul = e->tick + extra;
    } else {
        if (!v->trip.dwell_ticks)
            v->trip.dwell_ticks = t->short_stop;
        sim->land = e->tick + home;
    }
}

static void land(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikSnapshot *v = &sim->view;
    SaltvikStock *s = &v->stock;
    offer(e, SALTVIK_LAND, smaller(s->hold, v->config.landing - s->landing),
        !s->hold ? SALTVIK_HOLD_EMPTY : SALTVIK_LANDING_FULL, 2);
    intent(e, SALTVIK_WAIT, 1, SALTVIK_ELIGIBLE);
    choose(e);
    s->hold -= e->quantity;
    s->landing += e->quantity;
    if (v->trip.ground)
        ++v->trips;
    v->trip = (SaltvikTrip) { 0 };
    // Retry while tied up, even after the last slot. Let the fisher sleep until dawn.
    sim->land = 0;
    if (s->hold) {
        sim->land = e->tick + SALTVIK_PERIOD;
        if (saltvik_routine(sim->land).phase != SALTVIK_ABOARD)
            sim->land
                += (30 * BOAT_HOUR_TICKS - boat_local_tick(sim->land)) % (24 * BOAT_HOUR_TICKS)
                + HANDOFF;
    }
}

static void fisher(Saltvik *sim, SaltvikEvent *e)
{
    e->actor = SALTVIK_FISHER;
    e->ground = sim->view.trip.ground;
    if (e->tick == sim->depart)
        depart(sim, e);
    else if (e->tick == sim->haul)
        haul(sim, e);
    else if (e->tick == sim->decide)
        decide_return(sim, e);
    else
        land(sim, e);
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
    intent(e, SALTVIK_WAIT, 1, SALTVIK_ELIGIBLE);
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
    sim->work = sim->depart || sim->land || sim->view.trip.ground || s->landing || s->carried
            || s->drying || s->dry
        ? sim->work + SALTVIK_PERIOD / 2
        : 0;
}

static void timed_effect(Saltvik *sim, SaltvikEvent *e)
{
    SaltvikStock *s = &sim->view.stock;
    e->actor = SALTVIK_NATURE;
    if (e->tick == sim->renew) {
        e->action = SALTVIK_RENEW;
        e->quantity = smaller(4, sim->view.config.ground - s->ground);
        // Refill in pairs where possible, giving any spare renewal to the depleted ground.
        unsigned near_space = sim->view.config.ground / 2 - s->near;
        unsigned far_space = sim->view.config.ground - s->ground - near_space;
        unsigned far = smaller((e->quantity + 1) / 2, far_space);
        unsigned near = smaller(e->quantity - far, near_space);
        s->near += near;
        s->far += e->quantity - near;
        s->ground += e->quantity;
        s->renewed += e->quantity;
        sim->renew = sim->depart || sim->haul || s->ground < sim->view.config.ground
            ? sim->renew + 2 * SALTVIK_PERIOD
            : 0;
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
        next = earlier(next, earlier(sim->depart, sim->decide));
        next = earlier(next, sim->renew);
        for (unsigned i = 0; i < v->config.rack; ++i)
            next = earlier(next, sim->dry_at[i]);
        if (!next || next > tick)
            break;
        v->tick = next;
        unsigned index = v->count + v->dropped;
        SaltvikEvent e = { .tick = next, .id = index + 1, .before = v->stock };
        if (next == sim->depart || next == sim->haul || next == sim->decide || next == sim->land)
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

bool saltvik_itinerary(SaltvikItinerary *out, SaltvikConfig config)
{
    Saltvik sim;
    if (!out || !saltvik_init(&sim, config))
        return false;
    for (unsigned i = 0; i < SALTVIK_TRIPS; ++i) {
        saltvik_advance(&sim, sim.depart, NULL, NULL);
        // The decision immediately after the first haul fixes the entire stop.
        if (sim.haul)
            saltvik_advance(&sim, sim.haul, NULL, NULL);
        out->slots[i] = sim.view.trip;
    }
    return true;
}
