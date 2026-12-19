#include "core/saltvik.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static bool same(SaltvikStock a, SaltvikStock b)
{
    return a.ground == b.ground && a.hold == b.hold && a.landing == b.landing
        && a.carried == b.carried && a.drying == b.drying && a.dry == b.dry
        && a.renewed == b.renewed && a.collected == b.collected;
}

static void compare(const SaltvikEvent *a, const SaltvikEvent *b)
{
    CHECK(a && b && a->id == b->id && a->tick == b->tick && a->actor == b->actor
        && a->action == b->action && a->quantity == b->quantity && a->count == b->count
        && same(a->before, b->before) && same(a->after, b->after));
    for (unsigned i = 0; i < a->count; ++i) {
        const SaltvikOption *x = &a->options[i], *y = &b->options[i];
        CHECK(x->action == y->action && x->reason == y->reason && x->score == y->score
            && x->quantity == y->quantity);
    }
}

typedef struct {
    SaltvikConfig config;
    SaltvikEvent events[2048];
    unsigned count;
} Trace;

static void record(void *context, const SaltvikEvent *e)
{
    Trace *trace = context;
    SaltvikConfig c = trace->config;
    SaltvikStock s = e->after;
    CHECK(e->id == trace->count + 1 && e->count <= SALTVIK_OPTIONS);
    CHECK(trace->count < sizeof(trace->events) / sizeof(*trace->events));
    if (trace->count) {
        const SaltvikEvent *prev = &trace->events[trace->count - 1];
        CHECK(prev->tick <= e->tick && same(prev->after, e->before));
    }
    CHECK(s.ground <= c.ground && s.hold <= c.hold && s.landing <= c.landing
        && s.carried <= SALTVIK_BOX && s.drying + s.dry + s.carried <= c.rack);
    CHECK(c.ground + s.renewed
        == s.ground + s.hold + s.landing + s.carried + s.drying + s.dry + s.collected);
    if (e->count) {
        const SaltvikOption *best = NULL;
        for (unsigned i = 0; i < e->count; ++i) {
            const SaltvikOption *o = &e->options[i];
            if (o->reason == SALTVIK_ELIGIBLE) {
                if (!best || o->score > best->score)
                    best = o;
            } else
                CHECK(!o->score && !o->quantity);
        }
        CHECK(best && best->action == e->action && best->quantity == e->quantity);
    }
    trace->events[trace->count++] = *e;
}

static void replay(SaltvikConfig c)
{
    static Trace first, second;
    first.count = second.count = 0;
    first.config = second.config = c;
    Saltvik a, b, quiet;
    CHECK(saltvik_init(&a, c) && saltvik_init(&b, c) && saltvik_init(&quiet, c));
    CHECK(saltvik_advance(&a, UINT64_MAX, record, &first));
    for (uint64_t t = 0; t < 1800000; t += 997) {
        CHECK(saltvik_advance(&b, t, record, &second));
        CHECK(saltvik_advance(&quiet, t, NULL, NULL));
        CHECK(same(saltvik_snapshot(&b)->stock, saltvik_snapshot(&quiet)->stock));
    }
    CHECK(saltvik_advance(&b, UINT64_MAX, record, &second));
    CHECK(saltvik_advance(&quiet, UINT64_MAX, NULL, NULL));
    CHECK(!saltvik_advance(&b, 0, record, &second));
    CHECK(saltvik_advance(&b, UINT64_MAX, record, &second));
    CHECK(first.count == second.count);
    for (unsigned i = 0; i < first.count; ++i)
        compare(&first.events[i], &second.events[i]);
    const SaltvikSnapshot *v = saltvik_snapshot(&quiet);
    CHECK(v->tick == UINT64_MAX && v->trips == SALTVIK_TRIPS);
    CHECK(v->stock.collected
        && same(v->stock,
            (SaltvikStock) {
                .ground = c.ground, .collected = v->stock.renewed, .renewed = v->stock.renewed }));
    CHECK(v->count == SALTVIK_HISTORY && v->dropped + v->count == first.count);
    for (unsigned i = 0; i < v->count; ++i)
        compare(saltvik_event(&quiet, i), &first.events[v->dropped + i]);
    CHECK(!saltvik_event(&quiet, v->count));
}

static void first_trip(void)
{
    SaltvikConfig c = saltvik_defaults();
    Saltvik sim;
    CHECK(saltvik_init(&sim, c));
    CHECK(saltvik_advance(&sim, 9664, NULL, NULL) && !saltvik_event(&sim, 0));
    CHECK(saltvik_advance(&sim, 9665, NULL, NULL));
    const SaltvikEvent *e = saltvik_event(&sim, 0);
    CHECK(e->action == SALTVIK_HAUL && e->quantity == 3 && e->actor == SALTVIK_FISHER);
    CHECK(saltvik_advance(&sim, 13306, NULL, NULL));
    CHECK(saltvik_event(&sim, 1)->action == SALTVIK_LAND);
    CHECK(saltvik_event(&sim, 2)->action == SALTVIK_CARRY);
    CHECK(saltvik_snapshot(&sim)->stock.carried == 3);
    for (unsigned i = 0; i < 3; ++i) {
        CHECK(saltvik_advance(&sim, 15850 + i * 120, NULL, NULL));
        CHECK(saltvik_snapshot(&sim)->stock.drying == i + 1);
    }
    CHECK(saltvik_advance(&sim, 37449, NULL, NULL) && !saltvik_snapshot(&sim)->stock.dry);
    CHECK(saltvik_advance(&sim, 37450, NULL, NULL) && saltvik_snapshot(&sim)->stock.dry == 1);
    c.seed = 1;
    CHECK(saltvik_init(&sim, c) && saltvik_advance(&sim, 9665, NULL, NULL));
    CHECK(saltvik_event(&sim, 0)->quantity == 2);
}

static void blocked(void)
{
    SaltvikConfig c = saltvik_defaults();
    c.rack = 1;
    Saltvik sim;
    CHECK(saltvik_init(&sim, c) && saltvik_advance(&sim, 20506, NULL, NULL));
    const SaltvikEvent *e = saltvik_event(&sim, 4);
    CHECK(e->actor == SALTVIK_WORKER && e->action == SALTVIK_WAIT);
    CHECK(e->options[0].reason == SALTVIK_RACK_FULL && e->options[1].reason == SALTVIK_NONE_DRY);
    CHECK(same(e->before, e->after) && e->after.landing == 2);
    CHECK(saltvik_advance(&sim, 42106, NULL, NULL));
    CHECK(saltvik_snapshot(&sim)->stock.collected == 1);
    CHECK(saltvik_advance(&sim, 49306, NULL, NULL));
    CHECK(saltvik_snapshot(&sim)->stock.carried == 1);
    c.ground = 1;
    CHECK(saltvik_init(&sim, c) && saltvik_advance(&sim, 24065, NULL, NULL));
    e = saltvik_event(&sim, saltvik_snapshot(&sim)->count - 1);
    CHECK(e->action == SALTVIK_WAIT && e->options[0].reason == SALTVIK_GROUND_EMPTY);
    CHECK(saltvik_advance(&sim, 28800, NULL, NULL) && saltvik_snapshot(&sim)->stock.ground == 1);
    c.hold = c.landing = 1;
    replay(c);
}

int main(void)
{
    SaltvikConfig c = saltvik_defaults();
    Saltvik sim;
    CHECK(!saltvik_init(&sim, (SaltvikConfig) { 0 }));
    c.hold = SALTVIK_BOX + 1;
    CHECK(!saltvik_init(&sim, c));
    c.hold = SALTVIK_BOX;
    c.rack = SALTVIK_CAPACITY + 1;
    CHECK(!saltvik_init(&sim, c));
    CHECK(!strcmp(saltvik_actor_name(SALTVIK_WORKER), "dockworker"));
    CHECK(!strcmp(saltvik_action_name(SALTVIK_LAND), "land"));
    CHECK(!strcmp(saltvik_reason_name(SALTVIK_RACK_FULL), "rack_full"));
    first_trip();
    blocked();
    replay(saltvik_defaults());
    c.ground = c.rack = c.landing = SALTVIK_CAPACITY;
    replay(c);
    c.rack = c.landing = 1;
    replay(c);
    return 0;
}
