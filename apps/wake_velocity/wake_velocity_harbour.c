#include "wake_velocity/wake_velocity_harbour.h"
#include "core/boat_clock.h"
#include "core/waterfront_service.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

bool wake_harbour_option(WakeHarbour *h, const char *flag, const char *value)
{
    if (!value || !*value)
        return false;
    uint64_t n = 0;
    for (; *value; ++value) {
        if (*value < '0' || *value > '9')
            return false;
        n = n * 10 + (unsigned)(*value - '0');
        if (n > UINT32_MAX)
            return false;
    }
    if (!strcmp(flag, "--harbour-trace") && !h->trace && n <= 86400) {
        h->trace = true;
        h->seconds = (unsigned)n;
    } else if (!strcmp(flag, "--harbour-seed"))
        h->config.seed = (uint32_t)n;
    else if (!n || n > SALTVIK_CAPACITY)
        return false;
    else if (!strcmp(flag, "--harbour-ground"))
        h->config.ground = (unsigned)n;
    else if (!strcmp(flag, "--harbour-hold") && n <= SALTVIK_BOX)
        h->config.hold = (unsigned)n;
    else if (!strcmp(flag, "--harbour-landing"))
        h->config.landing = (unsigned)n;
    else if (!strcmp(flag, "--harbour-rack"))
        h->config.rack = (unsigned)n;
    else
        return false;
    ++h->options;
    return true;
}

const SaltvikEvent *wake_harbour_last(const Saltvik *sim, SaltvikActor actor)
{
    for (unsigned i = saltvik_snapshot(sim)->count; i > 0; --i) {
        const SaltvikEvent *e = saltvik_event(sim, i - 1);
        if (e->actor == actor)
            return e;
    }
    return NULL;
}

// Intent during a trip, including packing and handoff. Never preview the resolved path.
static const char *status(const Saltvik *sim)
{
    const SaltvikSnapshot *s = saltvik_snapshot(sim);
    if (s->trip.ground) {
        const SaltvikEvent *last = wake_harbour_last(sim, SALTVIK_FISHER);
        return last && (last->action == SALTVIK_CAST || last->action == SALTVIK_RETURN)
            ? saltvik_action_name(last->action)
            : "trip";
    }
    if (!s->stock.hold && s->slots == SALTVIK_TRIPS)
        return "finished";
    if (!saltvik_daylight_ticks(s->tick))
        return "resting";
    return s->stock.hold ? "unload" : "moored";
}

static unsigned local_minutes(uint64_t tick)
{
    return boat_local_tick(tick) * 60 / BOAT_HOUR_TICKS;
}

WakeHarbourState wake_harbour_state(const Saltvik *sim)
{
    const SaltvikSnapshot *s = saltvik_snapshot(sim);
    unsigned minutes = local_minutes(s->tick);
    SaltvikRoutine routine = saltvik_routine(s->tick);
    static const char *const phases[] = { [SALTVIK_ABOARD] = "aboard",
        [SALTVIK_WALK_HOME] = "walk home",
        [SALTVIK_INDOORS] = "indoors",
        [SALTVIK_WALK_BACK] = "walk back" };
    return (WakeHarbourState) { .status = status(sim),
        .routine = phases[routine.phase],
        .window_lit = routine.window_lit,
        .skipped = s->slots - s->trips - (s->trip.ground != SALTVIK_NONE),
        .hour = minutes / 60,
        .minute = minutes % 60 };
}

static void clock_fields(FILE *out, uint64_t tick)
{
    unsigned minutes = local_minutes(tick);
    fprintf(out, "\"local\":\"%02u:%02u\",\"daylight_ticks\":%u,", minutes / 60, minutes % 60,
        saltvik_daylight_ticks(tick));
}

static void stock(FILE *out, SaltvikStock s)
{
    fprintf(out,
        "{\"ground\":%u,\"near\":%u,\"far\":%u,\"hold\":%u,\"landing\":%u,\"carried\":%u,"
        "\"drying\":%u,\"dry\":%u,\"renewed\":%u,\"collected\":%u}",
        s.ground, s.near, s.far, s.hold, s.landing, s.carried, s.drying, s.dry, s.renewed,
        s.collected);
}

typedef struct {
    unsigned decisions, waits;
    unsigned fish[SALTVIK_RENEW + 1];
} Totals;

static void current(FILE *out, const Saltvik *sim)
{
    const SaltvikSnapshot *s = saltvik_snapshot(sim);
    WakeHarbourState now = wake_harbour_state(sim);
    clock_fields(out, s->tick);
    fprintf(out, "\"routine\":\"%s\",\"window_lit\":%s,", now.routine,
        now.window_lit ? "true" : "false");
    fprintf(out,
        "\"tick\":%" PRIu64 ",\"status\":\"%s\",\"active_ground\":\"%s\","
        "\"slots\":%u,\"skipped\":%u,\"trips\":%u,\"stock\":",
        s->tick, now.status, saltvik_ground_name(s->trip.ground), s->slots, now.skipped, s->trips);
    stock(out, s->stock);
}

static void event(FILE *out, const SaltvikEvent *e)
{
    // All strings are fixed identifiers from core.
    fputc('{', out);
    clock_fields(out, e->tick);
    fprintf(out,
        "\"type\":\"event\",\"id\":%u,\"tick\":%" PRIu64 ",\"actor\":\"%s\",\"ground\":\"%s\","
        "\"action\":\"%s\",\"quantity\":%u,\"options\":[",
        e->id, e->tick, saltvik_actor_name(e->actor), saltvik_ground_name(e->ground),
        saltvik_action_name(e->action), e->quantity);
    for (unsigned i = 0; i < e->count; ++i) {
        const SaltvikOption *o = &e->options[i];
        fprintf(out, "%s{\"action\":\"%s\",\"quantity\":%u,\"score\":%u,\"reason\":\"%s\"}",
            i ? "," : "", saltvik_action_name(o->action), o->quantity, o->score,
            saltvik_reason_name(o->reason));
    }
    fprintf(out, "],\"before\":");
    stock(out, e->before);
    fprintf(out, ",\"after\":");
    stock(out, e->after);
    fputs("}\n", out);
}

static void emit(void *context, const SaltvikEvent *e)
{
    Totals *t = context;
    t->decisions += e->count != 0;
    t->waits += e->action == SALTVIK_WAIT;
    if (e->action >= SALTVIK_HAUL && e->action <= SALTVIK_RENEW)
        t->fish[e->action] += e->quantity;
    event(stdout, e);
}

bool wake_harbour_trace(const WakeHarbour *h, const BoatSceneDefinition *scene)
{
    Saltvik sim;
    SaltvikConfig c = h->config;
    if (!saltvik_service(scene) || !saltvik_init(&sim, c)) {
        fprintf(stderr, "Harbour trace requires a compatible Saltvik service and capacities.\n");
        return false;
    }
    uint64_t end = (uint64_t)h->seconds * BOAT_TICK_HZ;
    printf(
        "{\"type\":\"config\",\"world\":\"lofoten\",\"hz\":%d,\"seconds\":%u,\"end_tick\":%" PRIu64
        ",\"seed\":%" PRIu32 ",\"ground\":%u,\"hold\":%u,\"landing\":%u,\"rack\":%u}\n",
        BOAT_TICK_HZ, h->seconds, end, c.seed, c.ground, c.hold, c.landing, c.rack);
    Totals totals = { 0 };
    if (!saltvik_advance(&sim, end, emit, &totals))
        return false;
    const SaltvikSnapshot *s = saltvik_snapshot(&sim);
    printf("{\"type\":\"summary\",\"events\":%u,"
           "\"decisions\":%u,\"waits\":%u,\"fish\":{",
        s->count + s->dropped, totals.decisions, totals.waits);
    for (unsigned a = SALTVIK_HAUL; a <= SALTVIK_RENEW; ++a)
        printf("%s\"%s\":%u", a == SALTVIK_HAUL ? "" : ",", saltvik_action_name(a), totals.fish[a]);
    printf("},");
    current(stdout, &sim);
    puts("}");
    if (fflush(stdout) || ferror(stdout)) {
        fprintf(stderr, "Could not write harbour trace.\n");
        return false;
    }
    return true;
}

bool wake_harbour_start(WakeHarbour *h, const BoatSceneDefinition *scene)
{
    h->enabled = saltvik_service(scene) && saltvik_init(&h->sim, h->config);
    return h->enabled || !h->inspect;
}

const Saltvik *wake_harbour_view(WakeHarbour *h, double time)
{
    if (!h->enabled)
        return NULL;
    uint64_t tick = waterfront_service_tick(time);
    const SaltvikSnapshot *s = saltvik_snapshot(&h->sim);
    if (tick < s->tick) {
        // Restart at the session's original clock offset, including a nonzero --clock.
        saltvik_init(&h->sim, h->config);
        h->selected = 0;
    }
    saltvik_advance(&h->sim, tick, NULL, NULL);
    if (h->selected && h->selected <= s->dropped)
        h->selected = s->dropped + 1;
    return &h->sim;
}

// Verbose world shots also expose exactly what the panel can inspect.
void wake_harbour_report(const Saltvik *sim)
{
    const SaltvikSnapshot *s = saltvik_snapshot(sim);
    for (unsigned i = 0; i < s->count; ++i) {
        fputs("Saltvik: ", stderr);
        event(stderr, saltvik_event(sim, i));
    }
    fprintf(stderr, "Saltvik: {\"type\":\"snapshot\",\"dropped\":%u,", s->dropped);
    current(stderr, sim);
    fputs("}\n", stderr);
}
