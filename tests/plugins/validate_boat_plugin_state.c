#include "plugins/boat_plugin_image.h"
#include "plugins/boat_plugin_state.h"
#include "support/boat_test_cases.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static const char SCRIPT[] = "local hidden = 0\n"
                             "return {\n"
                             " init = function(c) return {visits=0, draws={}}, {} end,\n"
                             " update = function(c,s) hidden=hidden+1; assert(hidden==1);\n"
                             "  for _,e in ipairs(c.events) do\n"
                             "   if e.kind=='voyage.shelter_reached' then s.visits=s.visits+1 end\n"
                             "  end\n"
                             "  s.draws={c.random(),c.tick};\n"
                             "  return s, {{kind='hud.set',generation=c.generation,\n"
                             "   id='visits',label='STOPS',value=s.visits}}\n"
                             " end,\n"
                             " migrate = function(c,s) s.version=2; return s,{} end\n"
                             "}";

static BoatPluginObjective fresh(void)
{
    return (BoatPluginObjective) { .generation = 7, .rng = 12345 };
}

static BoatPluginDiagnostic diagnostic;
static BoatPluginStatus step(BoatPluginObjective *o, const char *source,
    BoatPluginTransition action, int64_t tick, const BoatPluginEvent *events, unsigned count)
{
    BoatPluginStatus result = boat_plugin_objective_step(
        o, source, strlen(source), action, tick, events, count, NULL, &diagnostic);
    if (diagnostic.cost.leaked_bytes) {
        fprintf(stderr, "leaked Lua bytes: %zu\n", diagnostic.cost.leaked_bytes);
        return BOAT_PLUGIN_MEMORY;
    }
    return result;
}

static int deterministic_resume(void)
{
    BoatPluginObjective a = fresh(), b = fresh();
    CHECK(step(&a, SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&b, SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    for (int64_t tick = 12; tick <= 1200; tick += 12) {
        BoatPluginEvent event = { .tick = tick - 1,
            .sequence = tick / 12,
            .kind = "voyage.shelter_reached",
            .id = "shelter" };
        CHECK(step(&a, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, &event, 1) == BOAT_PLUGIN_OK);
        CHECK(step(&b, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, &event, 1) == BOAT_PLUGIN_OK);
        CHECK(boat_plugin_objective_digest(&a) == boat_plugin_objective_digest(&b));
        CHECK(a.hud_count == 1 && a.hud[0].value == tick / 12);
        if (tick == 600) { // Caller-owned checkpoint; run forward, then seek/replay in isolation.
            BoatPluginObjective checkpoint = a;
            CHECK(step(&a, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, tick + 12, NULL, 0)
                == BOAT_PLUGIN_OK);
            a = checkpoint;
        }
    }
    printf("objective_hash=%016llx lua_peak=%zu instructions=%llu\n",
        (unsigned long long)boat_plugin_objective_digest(&a), diagnostic.cost.peak_bytes,
        (unsigned long long)diagnostic.cost.instructions);
    return 0;
}

static int atomic_failures(void)
{
    const char *bodies[] = {
        "s.visits=99; c.random(); local "
        "commands={{kind='hud.set',generation=7,id='ok',label='OK',value=1},{kind='bad'}}; "
        "error('after mutations and command construction')",
        "s.visits=99; c.random(); return s, {"
        "{kind='hud.set',generation=7,id='ok',label='OK',value=1},"
        "{kind='invalid'}}",
        "s.visits=99; c.random(); return s, {"
        "{kind='hud.set',generation=7,id='ok',label='OK',value=1},"
        "{kind='hud.set',generation=7,id='ok',label='OK',value=2}}",
        "return s, {{kind='hud.set',generation=6,id='stale',label='STALE',value=1}}",
        "s.visits=99; c.random(); error(123)",
        "s.visits=99; c.random(); error({})",
        "s.visits=99; c.random(); while true do end",
        "local x={}; for i=1,1000000 do x[i]=i end; return x,{}",
    };
    for (unsigned i = 0; i < sizeof(bodies) / sizeof(bodies[0]); ++i) {
        BoatPluginObjective o = fresh();
        CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
        BoatPluginObjective before = o;
        char source[2048];
        snprintf(source, sizeof(source), "return {update=function(c,s) %s end}", bodies[i]);
        BoatPluginEvent event = { .tick = 10, .sequence = 1, .kind = "visit" };
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, &event, 1) != BOAT_PLUGIN_OK);
        CHECK(o.quarantined);
        CHECK(boat_plugin_objective_digest(&o) == boat_plugin_objective_digest(&before));
        CHECK(!memcmp(&o.state, &before.state, sizeof(o.state)));
        CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, &event, 1) != BOAT_PLUGIN_OK);
        CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_RESET, 24, NULL, 0) == BOAT_PLUGIN_OK);
        CHECK(!o.quarantined && !o.hud_count && o.rng == before.rng);
    }
    return 0;
}

static int state_contract(void)
{
    const char *bad[] = {
        "{x=0.0}",
        "{x=0/0}",
        "{x=math.huge}",
        "{x=function() end}",
        "(function() local s={} s.self=s return s end)()",
        "(function() local s={} return {s,s} end)()",
        "{[1]=1,[3]=3}",
        "{[1]=1,other=true}",
        "{[false]=1}",
        "{[string.char(0)]=1}",
        "{x=string.rep('x',1025)}",
        "(function() local s={} for i=1,17 do s={s} end return s end)()",
        "(function() local s={} for i=1,257 do s[i]=i end return s end)()",
        "(function() local s={} for i=1,20 do s[i]=string.rep('x',1024) end return s end)()",
    };
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        BoatPluginObjective o = fresh();
        char source[2048];
        snprintf(source, sizeof(source), "return {init=function() return %s, {} end}", bad[i]);
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.initialized && o.state.size == 0);
    }
    BoatPluginObjective a = fresh(), b = fresh();
    CHECK(step(&a, "return {init=function() return {z=true,a={1,-2,'x',false}},{} end}",
              BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0)
        == BOAT_PLUGIN_OK);
    CHECK(step(&b, "return {init=function() local s={a={1,-2,'x',false}} s.z=true return s,{} end}",
              BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0)
        == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_objective_digest(&a) == boat_plugin_objective_digest(&b));
    // Integer extremes and embedded NUL strings round-trip without loss.
    const char *wide
        = "return {init=function() return {lo=math.mininteger,hi=math.maxinteger,"
          "s='a'..string.char(0)..'b'},{} end, update=function(c,s) "
          "assert(s.lo==math.mininteger and s.hi==math.maxinteger and #s.s==3); return s,{} end}";
    a = fresh();
    CHECK(step(&a, wide, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&a, wide, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    return 0;
}

static int migration_checkpoint(void)
{
    BoatPluginObjective o = fresh();
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    BoatPluginObjective before = o;
    CHECK(step(&o, "return {migrate=function(c,s) s.visits=99; c.random(); error('bad') end}",
              BOAT_PLUGIN_OBJECTIVE_MIGRATE, 0, NULL, 0)
        == BOAT_PLUGIN_RUNTIME);
    CHECK(!memcmp(&o, &before, sizeof(o)));
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_MIGRATE, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(boat_plugin_objective_digest(&o) != boat_plugin_objective_digest(&before));
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    for (unsigned size = 0; size < before.state.size; ++size) {
        o = before;
        o.state.size = size;
        CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    }
    o = before;
    o.state.bytes[o.state.size++] = 'f';
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    o = before;
    o.state.bytes[0] = 0xff;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    return 0;
}

static int event_and_command_limits(void)
{
    BoatPluginObjective before = fresh(), o;
    CHECK(step(&before, SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    BoatPluginEvent events[BOAT_PLUGIN_EVENTS + 1] = { 0 };
    for (unsigned i = 0; i < BOAT_PLUGIN_EVENTS + 1; ++i)
        events[i] = (BoatPluginEvent) { .tick = 1, .sequence = i + 1, .kind = "visit" };
    o = before;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, events, BOAT_PLUGIN_EVENTS + 1)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(boat_plugin_objective_digest(&o) == boat_plugin_objective_digest(&before));
    o = before;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, events, BOAT_PLUGIN_EVENTS)
        == BOAT_PLUGIN_OK);
    CHECK(o.acknowledged == BOAT_PLUGIN_EVENTS);
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, events, 1) == BOAT_PLUGIN_SCHEMA);
    o = before;
    events[1].sequence = events[0].sequence;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, events, 2) == BOAT_PLUGIN_SCHEMA);
    o = before;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 13, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    o = before;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    const char *counts[] = { "9", "33" };
    for (unsigned i = 0; i < 2; ++i) {
        o = before;
        char source[1024];
        snprintf(source, sizeof(source),
            "return {update=function(c,s) local commands={} "
            "for i=1,%s do commands[i]={kind='hud.set',generation=7,id=tostring(i),"
            "label='TEST',value=i} end return s,commands end}",
            counts[i]);
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(boat_plugin_objective_digest(&o) == boat_plugin_objective_digest(&before));
    }
    return 0;
}

static int budgets_and_wide_time(void)
{
    BoatPluginObjective o = fresh();
    BoatPluginLimits limits = boat_plugin_default_limits;
    limits.memory_bytes = 1;
    CHECK(boat_plugin_objective_step(&o, SCRIPT, strlen(SCRIPT), BOAT_PLUGIN_OBJECTIVE_INIT, 0,
              NULL, 0, &limits, &diagnostic)
        == BOAT_PLUGIN_MEMORY);
    CHECK(!diagnostic.cost.leaked_bytes);
    o = fresh();
    limits = boat_plugin_default_limits;
    limits.instructions = 100;
    const char *loop = "return {init=function() while true do end end}";
    CHECK(boat_plugin_objective_step(
              &o, loop, strlen(loop), BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0, &limits, &diagnostic)
        == BOAT_PLUGIN_BUDGET);
    CHECK(!diagnostic.cost.leaked_bytes);
    o = fresh();
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    int64_t tick = INT64_C(9007199254741008); // > 2^53, divisible by 12.
    CHECK(tick % 12 == 0);
    BoatPluginEvent event = { .tick = tick, .sequence = INT64_MAX, .kind = "visit" };
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, &event, 1) == BOAT_PLUGIN_OK);
    CHECK(o.tick == tick && o.acknowledged == INT64_MAX);
    printf("callback_peak=%zu instructions=%llu\n", diagnostic.cost.peak_bytes,
        (unsigned long long)diagnostic.cost.instructions);
    return 0;
}

static int timer_capabilities(void)
{
    const char *caps[] = {
        "\"voyage.define\",\"objective.hud\",\"objective.timers\"",
        "\"voyage.define\",\"objective.timers\"",
        "\"voyage.define\",\"objective.hud\",\"objective.hud\"",
        "\"voyage.define\",\"objective.hud\",\"unknown\"",
        "\"race.define\",\"objective.hud\",\"objective.timers\"",
        "\"voyage.define\",\"objective.hud\",\"objective.timers\",\"objective.timers\"",
    };
    for (unsigned i = 0; i < sizeof(caps) / sizeof(caps[0]); ++i) {
        char json[1024];
        snprintf(json, sizeof(json),
            "{\"id\":\"test.timers\",\"name\":\"Timers\",\"api\":1,\"kind\":\"%s\","
            "\"entry\":\"main.lua\",\"location\":\"%s\",\"capabilities\":[%s],\"state_version\":1}",
            i == 4 ? "race" : "voyage", "outer", caps[i]);
        BoatPluginManifest manifest = { 0 };
        BoatPluginStatus status
            = boat_plugin_parse_manifest(json, strlen(json), NULL, &manifest, &diagnostic);
        CHECK(status == (i == 0 ? BOAT_PLUGIN_OK : BOAT_PLUGIN_MANIFEST));
        if (!i)
            CHECK(manifest.objective && manifest.timers);
    }
    return 0;
}

static const char TIMER_SCRIPT[]
    = "return {init=function(c) return {fired=0}, {"
      "{kind='timer.set',generation=c.generation,id='z',tick=c.tick+13},"
      "{kind='timer.set',generation=c.generation,id='a',tick=c.tick+13}} end,"
      "update=function(c,s) "
      "if #c.timers>0 then assert(#c.timers==2 and c.timers[1].id=='a' "
      "and c.timers[2].id=='z' and c.timers[1].tick==13); s.fired=s.fired+2 end;"
      "return s, {{kind='hud.set',generation=c.generation,id='a',label='FIRED',value=s.fired}} end,"
      "migrate=function(c,s) assert(#c.timers==0); return s,{} end}";

static int timers_delivery(void)
{
    BoatPluginObjective a = fresh();
    a.timers_enabled = true;
    CHECK(step(&a, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(a.timer_count == 2 && !strcmp(a.timers[0].id, "a"));
    CHECK(step(&a, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(a.timer_count == 2 && a.hud[0].value == 0);
    BoatPluginObjective b = a;
    // A migration preserves pending timers, even when their deadlines pass at its boundary.
    CHECK(step(&a, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_MIGRATE, 13, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(a.timer_count == 2);
    BoatPluginEvent e = { .tick = 20, .sequence = 1, .kind = "native" };
    CHECK(step(&a, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, &e, 1) == BOAT_PLUGIN_OK);
    CHECK(step(&b, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, &e, 1) == BOAT_PLUGIN_OK);
    CHECK(a.timer_count == 0 && a.hud[0].value == 2 && a.acknowledged == 1);
    CHECK(boat_plugin_objective_digest(&a) == boat_plugin_objective_digest(&b));
    CHECK(step(&a, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 36, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(a.hud[0].value == 2); // One shot; native acknowledgment is independent.
    // Exact integer deadlines beyond double precision; dispatch after a skipped boundary.
    a = fresh();
    a.timers_enabled = true;
    int64_t start = INT64_C(9007199254741008);
    CHECK(step(&a, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, start, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(a.timers[0].tick == start + 13);
    const char *wide = "return {update=function(c,s) assert(c.timers[1].tick==9007199254741021); "
                       "return s,{} end}";
    CHECK(step(&a, wide, BOAT_PLUGIN_OBJECTIVE_UPDATE, start + 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!a.timer_count);
    return 0;
}

static int timers_atomicity(void)
{
    BoatPluginObjective before = fresh(), o;
    before.timers_enabled = true;
    CHECK(step(&before, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    const char *bad[] = {
        "{kind='timer.set',generation=7,id='new',tick=25},{kind='bad'}",
        "{kind='timer.cancel',generation=7,id='z'},{kind='timer.set',generation=7,id='z',tick=25}",
        "{kind='timer.set',generation=6,id='new',tick=25}",
        "{kind='timer.set',generation=7,id='new',tick=24}",
        "{kind='timer.set',generation=7,id='new',tick=25.0}",
        "{kind='timer.set',generation=7,id='new',tick=-1}",
        "{kind='timer.cancel',generation=7,id='z',tick=25}",
        "{kind='timer.set',generation=7,id='new',tick=25,label='bad'}",
    };
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        o = before;
        char source[1024];
        snprintf(source, sizeof(source),
            "return {update=function(c,s) s.fired=99; c.random(); return s,{%s} end}", bad[i]);
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(o.quarantined && o.timer_count == 2);
        CHECK(boat_plugin_objective_digest(&o) == boat_plugin_objective_digest(&before));
    }
    o = before;
    CHECK(step(&o, "return {update=function(c,s) assert(#c.timers==2); error('after due') end}",
              BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0)
        == BOAT_PLUGIN_RUNTIME);
    CHECK(o.timer_count == 2);
    CHECK(step(&o, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_MIGRATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.timer_count == 2 && !o.quarantined);
    CHECK(step(&o, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 36, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.timer_count && o.hud[0].value == 2);
    // Reset retires every old timer before init constructs replacements.
    o = before;
    CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_RESET, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.timer_count);
    o = fresh();
    CHECK(step(&o, TIMER_SCRIPT, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    CHECK(!o.timer_count && !o.initialized); // No capability grant.
    return 0;
}

static int timers_capacity_and_checkpoint(void)
{
    const char *full
        = "return {init=function(c) local cmds={} for i=1,16 do "
          "cmds[i]={kind='timer.set',generation=c.generation,id=tostring(i),tick=120} end "
          "return {},cmds end}";
    BoatPluginObjective o = fresh();
    o.timers_enabled = true;
    CHECK(step(&o, full, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.timer_count == BOAT_PLUGIN_TIMERS);
    BoatPluginObjective before = o;
    CHECK(step(&o,
              "return {update=function(c,s) return s, {"
              "{kind='timer.set',generation=7,id='overflow',tick=120}} end}",
              BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(boat_plugin_objective_digest(&o) == boat_plugin_objective_digest(&before));
    o = before;
    CHECK(step(&o,
              "return {update=function(c,s) return s, {"
              "{kind='timer.cancel',generation=7,id='1'},"
              "{kind='timer.cancel',generation=7,id='absent'},"
              "{kind='timer.set',generation=7,id='new',tick=100},"
              "{kind='timer.set',generation=7,id='2',tick=101}} end}",
              BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0)
        == BOAT_PLUGIN_OK);
    CHECK(o.timer_count == 16 && !strcmp(o.timers[0].id, "new") && o.timers[1].tick == 101);
    // Re-arm a just-delivered timer in the same transaction.
    CHECK(step(&o,
              "return {update=function(c,s) assert(#c.timers==2); return s, {"
              "{kind='timer.set',generation=7,id='new',tick=math.maxinteger}} end}",
              BOAT_PLUGIN_OBJECTIVE_UPDATE, 108, NULL, 0)
        == BOAT_PLUGIN_OK);
    CHECK(o.timer_count == 15 && o.timers[14].tick == INT64_MAX);
    for (unsigned i = 0; i < 6; ++i) {
        o = before;
        if (i == 0)
            o.timer_count = BOAT_PLUGIN_TIMERS + 1;
        if (i == 1)
            o.timers_enabled = false;
        if (i == 2)
            o.timers[0].tick = 0;
        if (i == 3)
            memset(o.timers[0].id, 'a', sizeof(o.timers[0].id));
        if (i == 4)
            o.timers[1] = o.timers[0];
        if (i == 5)
            o.timers[0].tick = 121; // Unsorted checkpoint.
        CHECK(!boat_plugin_objective_digest(&o));
        CHECK(step(&o, SCRIPT, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    }
    return 0;
}

static int schema_timer_retirement(void)
{
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.timers_enabled = true;
    const char *init = "return {init=function(c) return {n=1},"
                       "{{kind='timer.set',generation=c.generation,id='keep',tick=24},"
                       "{kind='timer.set',generation=c.generation,id='drop',tick=36}} end}";
    CHECK(step(&o, init, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    const char *migrate
        = "return {migrate=function(c,s) "
          "assert(c.previous_state_version==1 and c.state_version==2 and #c.timers==0); "
          "return s,{{kind='timer.cancel',generation=c.generation,id='drop'}} end}";
    CHECK(boat_plugin_objective_migrate(&o, migrate, strlen(migrate), 2, 8, true, 12, &diagnostic)
        == BOAT_PLUGIN_OK);
    CHECK(o.timer_count == 1 && !strcmp(o.timers[0].id, "keep") && o.timers[0].tick == 24);
    CHECK(o.generation == 8 && o.state_version == 2 && o.command_count == 1);
    BoatPluginObjective before = o;
    const char *bad = "return {migrate=function(c,s) c.random(); error('reject') end}";
    CHECK(boat_plugin_objective_migrate(&o, bad, strlen(bad), 3, 9, false, 12, &diagnostic)
        == BOAT_PLUGIN_RUNTIME);
    CHECK(!memcmp(&o, &before, sizeof(o)));
    const char *drop = "return {migrate=function(c,s) assert(c.previous_state_version==2 "
                       "and c.state_version==3 and c.timers==nil); return s,{} end}";
    CHECK(boat_plugin_objective_migrate(&o, drop, strlen(drop), 3, 9, false, 12, &diagnostic)
        == BOAT_PLUGIN_OK);
    CHECK(!o.timers_enabled && !o.timer_count && o.generation == 9 && o.state_version == 3);
    before = o;
    CHECK(boat_plugin_objective_migrate(&o, drop, strlen(drop), 0, 10, false, 12, &diagnostic)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(!memcmp(&o, &before, sizeof(o)));
    return 0;
}

static int independent_budgets(void)
{
    // Entry spends more than a callback is allowed, without borrowing its allowance.
    const char *source = "local n=0; for i=1,60000 do n=n+1 end; return {"
                         "init=function(c) return {},{} end,"
                         "update=function(c,s) for i=1,60000 do n=n+1 end; return s,{} end,"
                         "migrate=function(c,s) for i=1,60000 do n=n+1 end; return s,{} end}";
    BoatPluginObjective o = fresh();
    CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(diagnostic.cost.entry_instructions > BOAT_PLUGIN_CALLBACK_INSTRUCTIONS);
    CHECK(diagnostic.cost.callback_instructions < BOAT_PLUGIN_CALLBACK_INSTRUCTIONS);
    BoatPluginObjective before = o;
    CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_BUDGET);
    CHECK(diagnostic.cost.callback_instructions
        <= BOAT_PLUGIN_CALLBACK_INSTRUCTIONS + BOAT_PLUGIN_HOOK_STEP);
    CHECK(boat_plugin_objective_digest(&o) == boat_plugin_objective_digest(&before));
    CHECK(o.quarantined);
    o = before;
    CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_MIGRATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(diagnostic.cost.callback_instructions > BOAT_PLUGIN_CALLBACK_INSTRUCTIONS);
    CHECK(diagnostic.cost.instructions
        == diagnostic.cost.entry_instructions + diagnostic.cost.callback_instructions);
    before = o;
    CHECK(step(&o, "return {migrate=function(c,s) while true do end end}",
              BOAT_PLUGIN_OBJECTIVE_MIGRATE, 12, NULL, 0)
        == BOAT_PLUGIN_BUDGET);
    CHECK(!memcmp(&o, &before, sizeof(o)));
    CHECK(diagnostic.cost.callback_instructions
        <= BOAT_PLUGIN_MIGRATION_INSTRUCTIONS + BOAT_PLUGIN_HOOK_STEP);
    CHECK(step(&o, "while true do end", BOAT_PLUGIN_OBJECTIVE_MIGRATE, 12, NULL, 0)
        == BOAT_PLUGIN_BUDGET);
    CHECK(diagnostic.cost.entry_instructions > boat_plugin_default_limits.instructions);
    CHECK(!diagnostic.cost.callback_instructions && !diagnostic.cost.leaked_bytes);
    CHECK(!memcmp(&o, &before, sizeof(o)));
    return 0;
}

// Marina M5 W2: every callback transition runs in a fresh VM that reloads the image, so a module's
// functions are available to init/update/migrate, loaded lazily or at the top, and a failure in a
// module names it.
static BoatPluginStatus step_image(BoatPluginObjective *o, const char *entry, const char *module,
    BoatPluginTransition action, int64_t tick)
{
    static char image[BOAT_PLUGIN_SOURCE_MAX];
    BoatPluginImageFile files[2]
        = { { "main.lua", 8, entry, strlen(entry) }, { "m", 1, module, strlen(module) } };
    size_t size;
    if (!boat_plugin_image_pack(files, 2, image, sizeof(image), &size))
        return BOAT_PLUGIN_MANIFEST;
    BoatPluginStatus status
        = boat_plugin_objective_step(o, image, size, action, tick, NULL, 0, NULL, &diagnostic);
    if (diagnostic.cost.leaked_bytes) {
        fprintf(stderr, "leaked Lua bytes: %zu\n", diagnostic.cost.leaked_bytes);
        return BOAT_PLUGIN_MEMORY;
    }
    return status;
}

static int module_callbacks(void)
{
    const char *module = "local m = { calls = 0 }\n"
                         "function m.inc(n) m.calls = m.calls + 1; return n + 1 end\n"
                         "function m.fail() error('module failure') end\n"
                         "return m";
    const char *entry
        = "local top = require('m')\n"
          "return {\n"
          " init = function(c) return {n=top.inc(0)}, {} end,\n"
          " update = function(c,s)\n"
          "  assert(require('m') == top and top.calls == 0, 'fresh module per evaluation')\n"
          "  if s.n >= 7 then require('m').fail() end\n"
          "  s.n = top.inc(s.n); return s, {} end,\n"
          " migrate = function(c,s) s.n = require('m').inc(s.n); return s,{} end }";
    BoatPluginObjective o = fresh();
    CHECK(step_image(&o, entry, module, BOAT_PLUGIN_OBJECTIVE_INIT, 0) == BOAT_PLUGIN_OK);
    CHECK(step_image(&o, entry, module, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12) == BOAT_PLUGIN_OK);
    CHECK(step_image(&o, entry, module, BOAT_PLUGIN_OBJECTIVE_MIGRATE, 12) == BOAT_PLUGIN_OK);
    // The call counter restarts in every evaluation: the assert above holds on each step.
    for (int64_t tick = 24; tick <= 60; tick += 12)
        CHECK(step_image(&o, entry, module, BOAT_PLUGIN_OBJECTIVE_UPDATE, tick) == BOAT_PLUGIN_OK);
    CHECK(step_image(&o, entry, module, BOAT_PLUGIN_OBJECTIVE_UPDATE, 72) == BOAT_PLUGIN_RUNTIME);
    CHECK(!strcmp(diagnostic.file, "modules/m.lua") && diagnostic.line == 3);
    CHECK(strstr(diagnostic.message, "module failure") && o.quarantined);
    // A module that spends the callback allowance reports itself.
    const char *spin = "return { inc = function(n) while true do end end }";
    const char *spinner = "local m = require('m')\n"
                          "return { init = function(c) return {}, {} end,\n"
                          " update = function(c,s) m.inc(1); return s, {} end }";
    o = fresh();
    CHECK(step_image(&o, spinner, spin, BOAT_PLUGIN_OBJECTIVE_INIT, 0) == BOAT_PLUGIN_OK);
    CHECK(step_image(&o, spinner, spin, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12) == BOAT_PLUGIN_BUDGET);
    CHECK(!strcmp(diagnostic.file, "modules/m.lua") && diagnostic.line == 1);
    return 0;
}

// S1c: work.enable records a build intent only under the host's work grant. Its fields are
// exact, one batch names a site once, and HUD/timer IDs live in separate namespaces.
static int work_commands(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,"
          "update=function(c,s) return s, {{kind='work.enable',generation=c.generation,"
          "id='quay'},{kind='hud.set',generation=c.generation,id='quay',label='BUILT',value=1}}"
          " end}";
    BoatPluginObjective o = fresh();
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    BoatPluginObjective denied = o;
    CHECK(step(&denied, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    CHECK(denied.quarantined && strstr(diagnostic.message, "work.enable requires"));
    o.work_enabled = true;
    uint64_t before = boat_plugin_objective_digest(&o);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.command_count == 2 && !strcmp(o.commands[0].kind, "work.enable"));
    CHECK(!strcmp(o.commands[0].id, "quay") && !o.commands[0].value && o.hud_count == 1);
    CHECK(boat_plugin_objective_digest(&o) != before);
    static const char *const invalid[] = {
        "{kind='work.enable',generation=c.generation,id='quay',value=1}",
        "{kind='work.enable',generation=c.generation}",
        ("{kind='work.enable',generation=c.generation,id='quay'},"
         "{kind='work.enable',generation=c.generation,id='quay'}"),
        "{kind='work.enable',generation=0,id='quay'}",
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        char source[256];
        snprintf(
            source, sizeof(source), "return {update=function(c,s) return s, {%s} end}", invalid[i]);
        BoatPluginObjective rejected = o;
        CHECK(step(&rejected, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0)
            == BOAT_PLUGIN_SCHEMA);
        CHECK(rejected.quarantined && rejected.tick == o.tick && rejected.command_count == 2);
    }
    return 0;
}

// S1d: cargo.supply and work.guide ride the same grant, each at most once per batch and in its
// own ID namespace (one batch may enable, supply and guide the same site). Cargo events carry
// their load number; other events omit the field.
static int supply_commands(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,"
          "update=function(c,s) local e=c.events[1] return s, {"
          "{kind='work.enable',generation=c.generation,id='quay'},"
          "{kind='cargo.supply',generation=c.generation,id='quay'},"
          "{kind='work.guide',generation=c.generation,id='quay'},"
          "{kind='hud.set',generation=c.generation,id='load',label='LOAD',value=e.load or -1}}"
          " end}";
    BoatPluginObjective o = fresh();
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    BoatPluginEvent cargo = { .tick = 11, .sequence = 1, .kind = "cargo.delivered", .id = "a" };
    cargo.load = 2;
    BoatPluginObjective denied = o;
    CHECK(step(&denied, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, &cargo, 1) == BOAT_PLUGIN_SCHEMA);
    CHECK(denied.quarantined && strstr(diagnostic.message, "requires a free package"));
    o.work_enabled = true;
    BoatPluginObjective plain = o;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, &cargo, 1) == BOAT_PLUGIN_OK);
    CHECK(o.command_count == 4 && !strcmp(o.commands[1].kind, "cargo.supply"));
    CHECK(!strcmp(o.commands[2].kind, "work.guide") && !strcmp(o.commands[2].id, "quay"));
    CHECK(o.hud_count == 1 && o.hud[0].value == 2);
    BoatPluginEvent visit = { .tick = 11, .sequence = 1, .kind = "visit", .id = "a" };
    CHECK(step(&plain, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, &visit, 1) == BOAT_PLUGIN_OK);
    CHECK(plain.hud_count == 1 && plain.hud[0].value == -1);
    static const char *const invalid[] = {
        ("{kind='cargo.supply',generation=c.generation,id='a'},"
         "{kind='cargo.supply',generation=c.generation,id='b'}"),
        ("{kind='work.guide',generation=c.generation,id='a'},"
         "{kind='work.guide',generation=c.generation,id='b'}"),
        ("{kind='parcel.give',generation=c.generation,id='a'},"
         "{kind='parcel.clear',generation=c.generation,id='b'}"),
        ("{kind='parcel.give',generation=c.generation,id='a',value=1}"),
        "{kind='cargo.supply',generation=c.generation,id='a',value=1}",
        "{kind='work.guide',generation=c.generation}",
        "{kind='cargo.supply',generation=0,id='a'}",
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        char source[256];
        snprintf(
            source, sizeof(source), "return {update=function(c,s) return s, {%s} end}", invalid[i]);
        BoatPluginObjective rejected = o;
        CHECK(step(&rejected, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0)
            == BOAT_PLUGIN_SCHEMA);
        CHECK(rejected.quarantined && rejected.tick == o.tick && rejected.command_count == 4);
    }
    // CL1b: parcel.give and parcel.clear require work_enabled and accept one per batch.
    {
        static const char parcel_script[]
            = "return {init=function(c) return {}, {} end,"
              "update=function(c,s) return s, {"
              "{kind='parcel.give',generation=c.generation,id='home'}} end}";
        BoatPluginObjective p = fresh();
        CHECK(step(&p, parcel_script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
        BoatPluginObjective no_grant = p;
        CHECK(step(&no_grant, parcel_script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0)
            == BOAT_PLUGIN_SCHEMA);
        CHECK(no_grant.quarantined && strstr(diagnostic.message, "parcel.give requires"));
        p.work_enabled = true;
        CHECK(step(&p, parcel_script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
        CHECK(p.command_count == 1 && !strcmp(p.commands[0].kind, "parcel.give")
            && !strcmp(p.commands[0].id, "home"));
    }
    return 0;
}

static int music_control_capabilities(void)
{
    static const struct {
        const char *kind, *location, *caps;
        unsigned state_version;
        BoatPluginStatus status;
        const char *field;
    } cases[] = {
        { "voyage", "outer",
            "\"voyage.define\",\"scene.define\",\"objective.hud\",\"objective.timers\","
            "\"music.define\",\"music.control\"",
            3, BOAT_PLUGIN_OK, "" },
        { "voyage", "outer", "\"voyage.define\",\"objective.hud\",\"music.define\"", 2,
            BOAT_PLUGIN_OK, "" },
        { "free", "outer", "\"free.define\",\"music.define\",\"music.control\"", 1, BOAT_PLUGIN_OK,
            "" },
        { "free", "outer", "\"free.define\",\"objective.hud\",\"music.define\",\"music.control\"",
            5, BOAT_PLUGIN_OK, "" },
        { "race", "outer", "\"race.define\",\"music.define\",\"music.control\"", 1, BOAT_PLUGIN_OK,
            "" },
        { "match", "any", "\"match.define\",\"music.define\",\"music.control\"", 1, BOAT_PLUGIN_OK,
            "" },
        { "course", "basin", "\"course.define\",\"music.define\",\"music.control\"", 1,
            BOAT_PLUGIN_OK, "" },
        { "voyage", "outer", "\"voyage.define\",\"music.control\"", 1, BOAT_PLUGIN_MANIFEST,
            "capabilities[2]" },
        { "free", "outer", "\"free.define\",\"music.control\",\"music.define\"", 1,
            BOAT_PLUGIN_MANIFEST, "capabilities[2]" },
        { "voyage", "outer", "\"voyage.define\",\"music.define\",\"objective.hud\"", 1,
            BOAT_PLUGIN_MANIFEST, "capabilities[3]" },
        { "free", "outer", "\"free.define\",\"music.define\",\"music.control\"", 2,
            BOAT_PLUGIN_MANIFEST, "state_version" },
        { "free", "archipelago", "\"free.define\",\"music.define\"", 1, BOAT_PLUGIN_MANIFEST,
            "capabilities" },
        { "free", "outer", "\"free.define\",\"objective.places\"", 1, BOAT_PLUGIN_MANIFEST,
            "capabilities[2]" },
        { "free", "archipelago", "\"free.define\",\"objective.places\",\"objective.hud\"", 1,
            BOAT_PLUGIN_MANIFEST, "capabilities[3]" },
    };
    static const char test_assets[]
        = ",\"assets\":[{\"id\":\"instruments\",\"path\":\"bank.json\","
          "\"format\":\"proteus.synth-bank.v1\",\"bytes\":10,"
          "\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}]";
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char json[1024];
        snprintf(json, sizeof(json),
            "{\"id\":\"test.music\",\"name\":\"Music\",\"api\":1,\"kind\":\"%s\","
            "\"entry\":\"main.lua\",\"location\":\"%s\",\"capabilities\":[%s],\"state_version\":%"
            "u%s}",
            cases[i].kind, cases[i].location, cases[i].caps, cases[i].state_version,
            strstr(cases[i].caps, "\"music.define\"") ? test_assets : "");
        BoatPluginManifest manifest = { 0 };
        BoatPluginStatus status
            = boat_plugin_parse_manifest(json, strlen(json), NULL, &manifest, &diagnostic);
        CHECK(status == cases[i].status);
        if (status == BOAT_PLUGIN_OK) {
            CHECK(manifest.music_define && manifest.music_version == BOAT_PLUGIN_MUSIC_VERSION);
            CHECK(manifest.state_version == cases[i].state_version);
        } else {
            CHECK(!strcmp(diagnostic.file, "plugin.json")
                && !strcmp(diagnostic.field, cases[i].field));
        }
    }
    return 0;
}

// objective.places: what a callback sees of the world, and the menu it may put on the quay.
static int quay_menu(void)
{
    static const char script[]
        = "local g\n"
          "local function say(t) return {kind='quay.say',generation=g,who='AGDA',text=t,regard=4} "
          "end\n"
          "local function row(i) return {kind='quay.row',generation=g,id=i,label='L'} end\n"
          "return {init=function(c) return {}, {} end,"
          "update=function(c,s) g=c.generation;"
          " if c.tick==12 then local p=c.places[2];"
          "  assert(#c.places==2 and p.name=='B' and p.east==-5 and p.north==7 and p.people==3"
          "   and p.seen and not c.places[1].seen);"
          "  return s,{row('a'),say('Hm.'),row('b')} end;"
          " if c.tick==24 then return s,{} end;"
          " if c.tick==36 then return s,{say(('x'):rep(160))} end;"
          " return s,{{kind='quay.close',generation=g}} end}";
    static const BoatPluginPlace places[] = { { "A", 1, 2, 0, false }, { "B", -5, 7, 3, true } };
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    const uint64_t empty = boat_plugin_objective_digest(&o);
    for (int64_t tick = 12; tick <= 48; tick += 12) {
        CHECK(boat_plugin_objective_step_places(&o, script, strlen(script),
                  BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, NULL, 0, places, 2, NULL, &diagnostic)
            == BOAT_PLUGIN_OK);
        if (tick <= 24) // It stays until something else is said.
            CHECK(o.quay.regard == 4 && !strcmp(o.quay.who, "AGDA") && !strcmp(o.quay.text, "Hm.")
                && o.quay.row_count == 2 && !strcmp(o.quay.rows[1].id, "b")
                && boat_plugin_objective_digest(&o) != empty);
        else
            CHECK(!o.quay.row_count && strlen(o.quay.text) == (tick == 36 ? 160 : 0));
    }

    // The record keeps the grant, and not the menu.
    static unsigned char bytes[BOAT_PLUGIN_STATE_BYTES + 4096];
    size_t size = 0;
    BoatPluginObjective kept;
    o.state_version = 1; // As every package's; the fixture leaves it unset.
    CHECK(boat_plugin_objective_encode(&o, bytes, sizeof(bytes), &size)
        && boat_plugin_objective_decode(bytes, size, &kept));
    CHECK(kept.places_enabled && kept.tick == 48 && !kept.quay.text[0]);

    static const char *const wrong[] = {
        "{kind='quay.say',generation=c.generation,who='A',text=('x'):rep(161)}",
        "{kind='quay.say',generation=c.generation,who='A',text=''}",
        "{kind='quay.say',generation=c.generation,text='x'}",
        "{kind='quay.say',generation=c.generation,who='A',text='x',id='y'}",
        "{kind='quay.say',generation=c.generation+1,who='A',text='x'}",
        "{kind='quay.row',generation=c.generation,id='a'}",
        "{kind='quay.row',generation=c.generation,id='a',label='A',boat='own'}",
        "{kind='quay.say',generation=c.generation,who='A',text='x',boat='b'}",
        "{kind='quay.row',generation=c.generation,id='a',label='A'},"
        "{kind='quay.row',generation=c.generation,id='a',label='B'}",
        "{kind='quay.close',generation=c.generation},"
        "{kind='quay.say',generation=c.generation,who='A',text='x'}",
        "{kind='quay.say',generation=c.generation,who='A',text='x'},"
        "{kind='quay.close',generation=c.generation}",
        "{kind='quay.say',generation=c.generation,who='A',text='x'},"
        "{kind='quay.say',generation=c.generation,who='A',text='y'}",
        "{kind='quay.close',generation=c.generation,id='x'}",
        "{kind='quay.say',generation=c.generation,who='A',text='x',regard=6}",
        "{kind='quay.say',generation=c.generation,who='A',text='x',regard='x'}",
        "table.unpack(rows)",
    };
    for (unsigned i = 0; i <= sizeof(wrong) / sizeof(*wrong); ++i) {
        const bool denied = i == sizeof(wrong) / sizeof(*wrong); // A good command, no grant.
        char source[1024];
        snprintf(source, sizeof(source),
            "return {init=function(c) local rows={} for i=1,7 do rows[i]={kind='quay.row',"
            "generation=c.generation,id='r'..i,label='R'} end return {}, {%s} end,"
            "update=function(c,s) return s,{} end}",
            denied ? "rows[1]" : wrong[i]);
        o = fresh();
        o.places_enabled = !denied;
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.initialized && !o.quay.row_count && !o.quay.text[0]);
    }
    CHECK(strstr(diagnostic.message, "objective.places"));
    return 0;
}

// place.set replaces what was set for a place, and nothing else.
static int place_standing(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,update=function(c,s)"
          " local function set(i,r,w,g) return {kind='place.set',generation=c.generation,id=i,"
          "regard=r,radio=w,goal=g} end;"
          " if c.tick==12 then return s,{set('A',5),set('B',nil,('x'):rep(64))} end;"
          " if c.tick==24 then return s,{set('A')} end;"
          " if c.tick==48 then return s,{set('A',nil,nil,true)} end;"
          " if c.tick==60 then return s,{set('A',nil,nil,false)} end;"
          " return s,{} end}";
    static const BoatPluginPlace places[] = { { "A", 1, 2, 0, false }, { "B", -5, 7, 3, true } };
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    uint64_t digest = boat_plugin_objective_digest(&o);
    for (int64_t tick = 12; tick <= 36; tick += 12) {
        CHECK(boat_plugin_objective_step_places(&o, script, strlen(script),
                  BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, NULL, 0, places, 2, NULL, &diagnostic)
            == BOAT_PLUGIN_OK);
        CHECK(boat_plugin_objective_digest(&o) != digest);
        digest = boat_plugin_objective_digest(&o);
        const BoatPluginStanding *last = &o.standings[o.standing_count - 1];
        CHECK(o.standing_count == (tick == 12 ? 2u : 1u) && !strcmp(last->place, "B")
            && !last->regard && strlen(last->radio) == 64);
        if (tick == 12)
            CHECK(!strcmp(o.standings[0].place, "A") && o.standings[0].regard == 5
                && !o.standings[0].radio[0] && !o.standings[0].goal);
    }
    for (int64_t tick = 48; tick <= 60; tick += 12) { // Being the goal is enough to be kept.
        CHECK(boat_plugin_objective_step_places(&o, script, strlen(script),
                  BOAT_PLUGIN_OBJECTIVE_UPDATE, tick, NULL, 0, places, 2, NULL, &diagnostic)
            == BOAT_PLUGIN_OK);
        CHECK(o.standing_count == (tick == 48 ? 2u : 1u) && !o.standings[0].goal);
        if (tick == 48)
            CHECK(!strcmp(o.standings[1].place, "A") && o.standings[1].goal);
    }
    static const char *const wrong[] = { "id='C',regard=1", "regard=1", "id='A',regard=6",
        "id='A',regard=1.5", "id='A',radio=''", "id='A',radio=('x'):rep(65)", "id='A',who='x'",
        "id='A',goal=1", "id='A'},{kind='place.set',generation=c.generation,id='A',regard=1",
        "id='A',regard=1" };
    const unsigned count = sizeof(wrong) / sizeof(*wrong);
    for (unsigned i = 0; i < count; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {} end,update=function(c,s) return s,"
            "{{kind='place.set',generation=c.generation,%s}} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = true;
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
        o.places_enabled = i + 1 < count; // The last one is right, but not granted.
        CHECK(boat_plugin_objective_step_places(&o, source, strlen(source),
                  BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0, places, 2, NULL, &diagnostic)
            == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.standing_count);
    }
    CHECK(strstr(diagnostic.message, "objective.places"));
    return 0;
}

// thing.show brings something out until thing.hide.
static int village_things(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,update=function(c,s) local t={};"
          " local function add(k,i) t[#t+1]={kind=k,generation=c.generation,id=i} end;"
          " if c.tick==12 then add('thing.show','bowl') add('thing.show','bell') end;"
          " if c.tick==24 then add('thing.show','bell') add('thing.hide','bowl')"
          " add('thing.hide','cod') end;"
          " if c.tick==36 then for i=1,63 do add('thing.show','x'..i) end end;"
          " if c.tick==48 then add('thing.show','bowl') end;"
          " return s,t end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.thing_count == 2 && !strcmp(o.things[0], "bowl") && !strcmp(o.things[1], "bell"));
    const uint64_t digest = boat_plugin_objective_digest(&o);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.thing_count == 1 && !strcmp(o.things[0], "bell") && !o.things[1][0]);
    CHECK(boat_plugin_objective_digest(&o) != digest);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 36, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 48, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    CHECK(o.thing_count == BOAT_PLUGIN_THINGS && strstr(diagnostic.message, "capacity"));
    static const char *const wrong[] = { "", "id=1", "id='a',at=1",
        "id='a'},{kind='thing.hide',generation=c.generation,id='a'", "id='a'" };
    for (unsigned i = 0; i < 5; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{kind='thing.show',generation=c.generation,%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i < 4; // The last one is right, but not granted.
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    }
    CHECK(strstr(diagnostic.message, "thing.show requires objective.places"));
    return 0;
}

// boat.show sends a boat until boat.hide, and hour.hold has the light until hour.release.
static int village_fleet(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,update=function(c,s) local t={};"
          " local function add(k,v) v.kind=k v.generation=c.generation t[#t+1]=v end;"
          " if c.tick==12 then add('boat.show',{id='a',how='follows'}) add('boat.show',{id='b',"
          "berth=3,now=true,near=80}) add('hour.hold',{hour=22}) end;"
          " if c.tick==24 then add('boat.show',{id='b',how='follows',berth=2}) "
          "add('boat.hide',{id='a'})"
          " add('boat.hide',{id='c'}) add('hour.release',{over=9}) end;"
          " if c.tick==36 then for i=1,63 do add('boat.show',{id='x'..i,how='sails'}) end end;"
          " if c.tick==48 then add('boat.show',{id='a'}) end;"
          " return s,t end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.boat_count == 2 && !strcmp(o.boats[0].id, "a") && o.hour.held && o.hour.hour == 22
        && o.hour.over == 6);
    CHECK(o.boats[0].order.errand == BOAT_CAST_FOLLOWS && !o.boats[0].order.now);
    CHECK(o.boats[1].order.errand == BOAT_CAST_LIES && o.boats[1].order.berth == 2
        && o.boats[1].order.now && o.boats[1].near == 80);
    const uint64_t digest = boat_plugin_objective_digest(&o);
    o.boats[1].near = 0;
    CHECK(boat_plugin_objective_digest(&o) != digest);
    o.boats[1].near = 80;
    o.boats[1].order.berth = 1;
    CHECK(boat_plugin_objective_digest(&o) != digest);
    o.boats[1].order.berth = 2;
    o.hour.hour = 21;
    CHECK(boat_plugin_objective_digest(&o) != digest);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.boat_count == 1 && !strcmp(o.boats[0].id, "b") && !o.boats[1].id[0]);
    CHECK(o.boats[0].order.errand == BOAT_CAST_FOLLOWS && o.boats[0].order.into);
    CHECK(o.boats[0].order.berth == 1 && !o.boats[0].near && !o.hour.held && o.hour.over == 9);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 36, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.boat_count == BOAT_PLUGIN_BOATS);
    CHECK(o.boats[1].order.errand == BOAT_CAST_SAILS && !o.boats[1].order.into);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 48, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    CHECK(o.boat_count == BOAT_PLUGIN_BOATS && strstr(diagnostic.message, "capacity"));
    static const char *const wrong[] = { "'boat.show'", "'boat.show',id='a',how='flies'",
        "'boat.show',id='a',berth=0", "'boat.show',id='a',berth=5",
        "'boat.show',id='a',how='sails',berth=1", "'boat.show',id='a',now=1",
        "'boat.show',id='a',near=0", "'boat.show',id='a',near=251", "'boat.show',id='a',near=1.5",
        "'boat.show',id='a',to='b'", "'boat.hide',id='a',how='lies'",
        "'boat.hide',id='a'},{kind='boat.show',generation=c.generation,id='a'", "'hour.hold'",
        "'hour.hold',hour=24", "'hour.hold',hour=-1", "'hour.hold',hour=2,over=61",
        "'hour.release',hour=2", "'hour.release'},{kind='hour.hold',generation=c.generation,hour=2",
        "'boat.show',id='a'", "'hour.release'" };
    const unsigned count = sizeof(wrong) / sizeof(*wrong);
    for (unsigned i = 0; i < count; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{generation=c.generation,kind=%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i + 2 < count; // The last two are right, but not granted.
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.boat_count && !o.hour.held);
    }
    CHECK(strstr(diagnostic.message, "hour.release requires objective.places"));
    return 0;
}

// pilot.hold keeps Pip from steering until pilot.release.
static int village_wheel(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {{kind='pilot.hold',generation=c.generation,"
          "text='Not with soup.'}} end,update=function(c,s) if c.tick==24 then return s,"
          "{{kind='pilot.release',generation=c.generation}} end return s,{} end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!strcmp(o.pilot_held, "Not with soup."));
    const uint64_t digest = boat_plugin_objective_digest(&o);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.pilot_held[0] && boat_plugin_objective_digest(&o) != digest);
    static const char *const wrong[] = { "'pilot.hold'", "'pilot.hold',text=''",
        "'pilot.hold',text='a',id='b'", "'pilot.release',text='a'",
        "'pilot.release'},{kind='pilot.hold',generation=c.generation,text='a'", "'pilot.release'" };
    const unsigned count = sizeof(wrong) / sizeof(*wrong);
    for (unsigned i = 0; i < count; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{generation=c.generation,kind=%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i + 1 < count; // The last one is right, but not granted.
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.pilot_held[0]);
    }
    CHECK(strstr(diagnostic.message, "pilot.release requires objective.places"));
    return 0;
}

// radio.say is there after its own batch, and gone after the next.
static int village_radio(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,update=function(c,s) local t={};"
          " if c.tick==12 then t[1]={kind='radio.say',generation=c.generation,text=('x'):rep(64)}"
          " end return s,t end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(strlen(o.radio) == 64);
    const uint64_t digest = boat_plugin_objective_digest(&o);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.radio[0] && boat_plugin_objective_digest(&o) != digest);
    static const char *const wrong[] = { "", "text=''", "text=('x'):rep(65)", "text='a',id='b'",
        "text='a'},{kind='radio.say',generation=c.generation,text='b'", "text='a'" };
    for (unsigned i = 0; i < 6; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{kind='radio.say',generation=c.generation,%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i < 5; // The last one is right, but not granted.
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    }
    CHECK(strstr(diagnostic.message, "radio.say requires objective.places"));
    return 0;
}

// LV3: day.sleep requests a morning clock jump and context.hour reports the local hour when set.
static int village_sleep(void)
{
    static const char script[]
        = "return {init=function(c) return {seen_hour = c.hour or -1}, {} end,"
          "update=function(c,s) local t={};"
          " if c.tick==12 then t[1]={kind='day.sleep',generation=c.generation,hour=7.5,"
          "caption='Warm rorbu bunk till dawn.'} end;"
          " if c.tick==24 then t[1]={kind='day.sleep',generation=c.generation,hour=6} end;"
          " s.seen_hour = c.hour or -1; return s,t end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.sleep.requested);
    o.clock_hour_set = true;
    o.clock_hour = 22;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.sleep.requested && o.sleep.hour == 7.5f
        && !strcmp(o.sleep.caption, "Warm rorbu bunk till dawn."));
    const uint64_t digest = boat_plugin_objective_digest(&o);
    // Transient sleep does not break the byte codec and clears on the next batch without it.
    unsigned char bytes[2048];
    size_t size = 0;
    BoatPluginObjective decoded = { 0 };
    CHECK(boat_plugin_objective_encode(&o, bytes, sizeof(bytes), &size)
        && boat_plugin_objective_decode(bytes, size, &decoded));
    CHECK(!decoded.sleep.requested && decoded.places_enabled);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.sleep.requested && o.sleep.hour == 6.0f && !o.sleep.caption[0]);
    CHECK(boat_plugin_objective_digest(&o) != digest);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 36, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.sleep.requested);
    static const char *const wrong[]
        = { "", "hour=-1", "hour=24", "hour='7'", "hour=7.5,caption=''", "hour=7.5,extra=1",
              "hour=7.5},{kind='day.sleep',generation=c.generation,hour=8", "hour=7.5" };
    for (unsigned i = 0; i < 8; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{kind='day.sleep',generation=c.generation,%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i < 7; // The last one is right, but not granted.
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.sleep.requested);
    }
    CHECK(strstr(diagnostic.message, "day.sleep requires objective.places"));
    return 0;
}

// boat.take names the boat the package wants the player in; "own" is their own.
static int village_boat(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,update=function(c,s) local t={};"
          " if c.tick<36 then t[1]={kind='boat.take',generation=c.generation,"
          "id=c.tick==12 and 'plan_b' or 'own'} end return s,t end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!strcmp(o.boat, "plan_b"));
    const uint64_t digest = boat_plugin_objective_digest(&o);
    snprintf(o.boat, sizeof(o.boat), "plan_c");
    CHECK(boat_plugin_objective_digest(&o) != digest);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.boat[0]);
    static const char *const wrong[] = { "", "id=1", "id='a',at=1",
        "id='a'},{kind='boat.take',generation=c.generation,id='b'", "id='a'" };
    for (unsigned i = 0; i < 5; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{kind='boat.take',generation=c.generation,%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i < 4; // The last one is right, but not granted.
        CHECK(step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.boat[0]);
    }
    CHECK(strstr(diagnostic.message, "objective.places"));
    return 0;
}

static BoatPluginStatus berth_step(
    BoatPluginObjective *o, const char *source, BoatPluginTransition action, int64_t tick)
{
    static const BoatPluginPlace places[]
        = { { "NORTH QUAY", 1, 2, 12, true }, { "EAST QUAY", -5, 7, 3, true } };
    return boat_plugin_objective_step_places(
        o, source, strlen(source), action, tick, NULL, 0, places, 2, NULL, &diagnostic);
}

// boat.lies tells where the boats lie that the player is not in, each in one place or nowhere.
static int boat_berths(void)
{
    static const char script[]
        = "return {init=function(c) return {}, {} end,update=function(c,s)"
          " local function lies(id,place,mark) return {kind='boat.lies',generation=c.generation,"
          "id=id,place=place,mark=mark} end"
          " if c.tick==12 then return s,{lies('own','NORTH QUAY',true),lies('plan_b','EAST QUAY')}"
          " elseif c.tick==24 then return s,{lies('own','EAST QUAY')}"
          " elseif c.tick==36 then return s,{lies('own')} end return s,{} end}";
    BoatPluginObjective o = fresh();
    o.state_version = 1;
    o.places_enabled = true;
    CHECK(berth_step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0) == BOAT_PLUGIN_OK);
    CHECK(!o.berth_count);
    CHECK(berth_step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12) == BOAT_PLUGIN_OK);
    CHECK(o.berth_count == 2 && !strcmp(o.berths[0].id, "own") && o.berths[0].mark
        && !strcmp(o.berths[0].place, "NORTH QUAY") && !strcmp(o.berths[1].id, "plan_b")
        && !strcmp(o.berths[1].place, "EAST QUAY") && !o.berths[1].mark);
    const uint64_t digest = boat_plugin_objective_digest(&o);
    o.berths[1].mark = true;
    CHECK(boat_plugin_objective_digest(&o) != digest);
    o.berths[1].mark = false;
    CHECK(boat_plugin_objective_digest(&o) == digest);
    CHECK(berth_step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24) == BOAT_PLUGIN_OK);
    CHECK(o.berth_count == 2 && !strcmp(o.berths[0].place, "EAST QUAY") && !o.berths[0].mark);
    CHECK(berth_step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 36) == BOAT_PLUGIN_OK);
    CHECK(o.berth_count == 1 && !strcmp(o.berths[0].id, "plan_b"));
    CHECK(berth_step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 48) == BOAT_PLUGIN_OK);
    CHECK(o.berth_count == 1); // Until told otherwise.

    static const char *const wrong[] = { "", "id=1", "id='a',place='NOWHERE'", "id='a',place=1",
        "id='a',place='EAST QUAY',mark=1", "id='a',place='EAST QUAY',at=1",
        "id='a',place='EAST QUAY'},{kind='boat.lies',generation=c.generation,id='a'",
        "id='a',place='EAST QUAY'" };
    for (unsigned i = 0; i < 8; ++i) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) return {}, {{kind='boat.lies',generation=c.generation,%s}} "
            "end,update=function(c,s) return s,{} end}",
            wrong[i]);
        o = fresh();
        o.places_enabled = i < 7; // The last one is right, but not granted.
        CHECK(berth_step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0) == BOAT_PLUGIN_SCHEMA);
        CHECK(!o.berth_count);
    }
    CHECK(strstr(diagnostic.message, "objective.places"));

    // All of free.boats and their own have a place, and no more.
    for (int more = 0; more < 2; ++more) {
        char source[512];
        snprintf(source, sizeof(source),
            "return {init=function(c) local t={} for i=1,%d do t[i]={kind='boat.lies',"
            "generation=c.generation,id='b'..i,place='EAST QUAY'} end return {},t end,"
            "update=function(c,s) return s,{} end}",
            BOAT_PLUGIN_BERTHS + more);
        o = fresh();
        o.places_enabled = true;
        CHECK(berth_step(&o, source, BOAT_PLUGIN_OBJECTIVE_INIT, 0)
            == (more ? BOAT_PLUGIN_SCHEMA : BOAT_PLUGIN_OK));
        CHECK(o.berth_count == (more ? 0 : BOAT_PLUGIN_BERTHS));
    }
    return 0;
}

static int music_requests(void)
{
    static const char cue31[] = "c234567890123456789012345678901";
    static const char mood31[] = "m234567890123456789012345678901";
    CHECK(strlen(cue31) == 31 && strlen(mood31) == 31);
    static const char script[]
        = "return {"
          "init=function(c) return {mood='harbour'}, {"
          "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='harbour'}} end,"
          "update=function(c,s) s.mood='open-water'; return s, {"
          "{kind='hud.set',generation=c.generation,id='mood',label='MOOD',value=1},"
          "{kind='music.request',generation=c.generation,"
          "cue='c234567890123456789012345678901',mood='m234567890123456789012345678901'}} end,"
          "migrate=function(c,s) return s, {"
          "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='harbour'}} end}";
    BoatPluginObjective o = fresh();
    BoatPluginObjective denied = o;
    CHECK(step(&denied, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_SCHEMA);
    CHECK(!denied.initialized && !denied.command_count && !strcmp(diagnostic.file, "main.lua")
        && !strcmp(diagnostic.field, "commands[1]") && strstr(diagnostic.message, "music.control"));
    o.music_control_enabled = true;
    uint64_t before_init_digest = boat_plugin_objective_digest(&o);
    CHECK(before_init_digest);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_INIT, 0, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.command_count == 1 && !strcmp(o.commands[0].kind, "music.request")
        && !strcmp(o.commands[0].cue, "a-little-boat") && !strcmp(o.commands[0].mood, "harbour")
        && !o.commands[0].id[0] && !o.commands[0].label[0] && !o.commands[0].value);
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_UPDATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.command_count == 2 && !strcmp(o.commands[1].kind, "music.request")
        && !strcmp(o.commands[1].cue, cue31) && !strcmp(o.commands[1].mood, mood31)
        && o.hud_count == 1);
    const char *moods[] = { "harbour", mood31 };
    BoatPluginMusicCatalog catalog = { .cue = cue31, .moods = moods, .mood_count = 2 };
    CHECK(boat_plugin_objective_check_music(&o, "main.lua", &catalog, &diagnostic));
    // Unknown cue or mood IDs fail with structured diagnostics and leave active state untouched.
    BoatPluginMusicCatalog wrong_cue = { .cue = "other-cue", .moods = moods, .mood_count = 2 };
    CHECK(!boat_plugin_objective_check_music(&o, "main.lua", &wrong_cue, &diagnostic));
    CHECK(diagnostic.status == BOAT_PLUGIN_SCHEMA && !strcmp(diagnostic.file, "main.lua")
        && !strcmp(diagnostic.field, "commands[2].cue"));
    const char *only_harbour[] = { "harbour" };
    BoatPluginMusicCatalog wrong_mood = { .cue = cue31, .moods = only_harbour, .mood_count = 1 };
    CHECK(!boat_plugin_objective_check_music(&o, "main.lua", &wrong_mood, &diagnostic));
    CHECK(diagnostic.status == BOAT_PLUGIN_SCHEMA && !strcmp(diagnostic.file, "main.lua")
        && !strcmp(diagnostic.field, "commands[2].mood"));

    // Invalid music.request forms: missing/malformed/non-string/extra/duplicate/stale generation.
    static const struct {
        const char *cmds, *field;
    } bad[] = {
        { "{kind='music.request',generation=c.generation,mood='harbour'}", "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat'}",
            "commands[1].mood" },
        { "{kind='music.request',generation=c.generation,cue=123,mood='harbour'}",
            "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood=true}",
            "commands[1].mood" },
        { "{kind='music.request',generation=c.generation,cue={},mood='harbour'}",
            "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,cue='',mood='harbour'}",
            "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,"
          "cue='c2345678901234567890123456789012',mood='harbour'}",
            "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',"
          "mood='m2345678901234567890123456789012'}",
            "commands[1].mood" },
        { "{kind='music.request',generation=c.generation,cue='BadCue',mood='harbour'}",
            "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='1mood'}",
            "commands[1].mood" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='a/b'}",
            "commands[1].mood" },
        { "{kind='music.request',generation=c.generation,cue='a'..string.char(0)..'b',mood='ok'}",
            "commands[1].cue" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='harbour',"
          "id='x'}",
            "commands[1].id" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='harbour',"
          "value=1}",
            "commands[1].value" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='harbour',"
          "extra=1}",
            "commands[1].extra" },
        { "{kind='music.request',generation=0,cue='a-little-boat',mood='harbour'}",
            "commands[1].generation" },
        { "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='harbour'},"
          "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='open-water'}",
            "commands[2]" },
        { "{kind='hud.set',generation=c.generation,id='ok',label='OK',value=1},"
          "{kind='music.request',generation=c.generation,cue='a-little-boat',mood='bad mood'}",
            "commands[2].mood" },
    };
    BoatPluginObjective committed = o;
    uint64_t committed_digest = boat_plugin_objective_digest(&committed);
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        BoatPluginObjective rejected = committed;
        char source[1024];
        snprintf(source, sizeof(source),
            "return {update=function(c,s) s.mood='mutated'; c.random(); return s,{%s} end}",
            bad[i].cmds);
        CHECK(step(&rejected, source, BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0)
            == BOAT_PLUGIN_SCHEMA);
        CHECK(rejected.quarantined);
        CHECK(boat_plugin_objective_digest(&rejected) == committed_digest);
        CHECK(!memcmp(&rejected.state, &committed.state, sizeof(committed.state)));
        CHECK(rejected.command_count == committed.command_count);
        CHECK(!strcmp(diagnostic.file, "main.lua") && !strcmp(diagnostic.field, bad[i].field));
    }
    // Non-music commands reject music fields.
    BoatPluginObjective rejected = committed;
    CHECK(step(&rejected,
              "return {update=function(c,s) return s,{{kind='hud.set',generation=c.generation,"
              "id='x',label='X',value=1,cue='a-little-boat'}} end}",
              BOAT_PLUGIN_OBJECTIVE_UPDATE, 24, NULL, 0)
        == BOAT_PLUGIN_SCHEMA);
    CHECK(rejected.quarantined && !strcmp(diagnostic.field, "commands[1].cue"));
    CHECK(boat_plugin_objective_digest(&rejected) == committed_digest);
    // Migration may emit music.request too.
    o = committed;
    CHECK(step(&o, script, BOAT_PLUGIN_OBJECTIVE_MIGRATE, 12, NULL, 0) == BOAT_PLUGIN_OK);
    CHECK(o.command_count == 1 && !strcmp(o.commands[0].mood, "harbour"));
    return 0;
}

static const TestCase cases[] = {
    TEST_CASE(music_control_capabilities),
    TEST_CASE(quay_menu),
    TEST_CASE(place_standing),
    TEST_CASE(village_boat),
    TEST_CASE(boat_berths),
    TEST_CASE(village_things),
    TEST_CASE(village_fleet),
    TEST_CASE(village_radio),
    TEST_CASE(village_wheel),
    TEST_CASE(village_sleep),
    TEST_CASE(music_requests),
    TEST_CASE(work_commands),
    TEST_CASE(supply_commands),
    TEST_CASE(independent_budgets),
    TEST_CASE(module_callbacks),
    TEST_CASE(schema_timer_retirement),
    TEST_CASE(timer_capabilities),
    TEST_CASE(timers_delivery),
    TEST_CASE(timers_atomicity),
    TEST_CASE(timers_capacity_and_checkpoint),
    TEST_CASE(deterministic_resume),
    TEST_CASE(atomic_failures),
    TEST_CASE(state_contract),
    TEST_CASE(migration_checkpoint),
    TEST_CASE(event_and_command_limits),
    TEST_CASE(budgets_and_wide_time),
};

int main(int argc, char **argv)
{
    return test_cases_main(cases, TEST_CASE_COUNT(cases), argc, argv);
}
