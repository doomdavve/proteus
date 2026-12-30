// Working-harbour fixture without a window: stages the session the game plays, then
// captures it with the CPU renderer or checks saving, resuming, landing shadows and work sites.
// Sites and job come from a bundled package per location.
#include "core/boat_cargo.h"
#include "core/boat_math.h"
#include "core/boat_model.h"
#include "platform/boat_assets.h"
#include "platform/boat_file.h"
#include "platform/boat_image.h"
#include "plugins/boat_plugin_catalog.h"
#include "plugins/boat_plugin_state.h"
#include "render/boat_cargo_view.h"
#include "render/boat_water_mesh.h"
#include "render/renderer3d.h"
#include "render/waterfront.h"
#include "scenery/boat_scenery.h"
#include "session/boat_sandbox_save.h"
#include "session/boat_work_save.h"
#include "session/boat_work_session.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { WIDTH = 480, HEIGHT = 300 };
static const BoatVec3 shadow_review_positions[]
    = { { .65f, 2.7f, .65f }, { .65f, 2.7f, -2.35f }, { 2.8f, 2.7f, .65f }, { -5, 2.7f, 0 },
          { .65f, 1.4f, .65f }, { .65f, 1.4f, -2.35f }, { 2.8f, 2.7f, -2.2f }, { 3.5f, 2.7f, 1 } };
static const int shadow_review_surfaces[] = { 0, 0, 1, 0, 0, 0, 1, 1 };
enum { SHADOW_REVIEW_FRAMES = 256 };
static int shadow_pixel_count(const BoatColor *pixels, int frame)
{
    int count = 0, surface = shadow_review_surfaces[frame / 32];
    for (int i = 0; i < WIDTH * HEIGHT; ++i) {
        BoatColor p = pixels[i];
        count += surface == 0 ? p.r > 120 && p.g < 8 && p.b < 8 : p.r > 120 && p.g < 8 && p.b > 120;
    }
    return count;
}

typedef struct {
    WaterfrontScenery scenery;
    BoatWaterMeshCache water;
    WaterfrontHarborModels harbor;
    WaterfrontSceneFrame frame;
} HarbourView;

static BoatCargoView view_of(const BoatWorkSession *e)
{
    return (BoatCargoView) { .sandbox = &e->sandbox,
        .boat = &e->boat,
        .world = &e->world,
        .tick = e->tick,
        .crane_view = e->crane_view };
}

static bool water_visible(void *context, BoatVec3 lo, BoatVec3 hi)
{
    return renderer3d_box_visible(context, lo, hi);
}

static bool harbour_cpu(
    HarbourView *h, Renderer3D *cpu, BoatColor *pixels, View3D camera, const BoatWorkSession *e)
{
    WaterfrontLighting light = waterfront_lighting(WATERFRONT_DAYLIGHT_DAY);
    if (!waterfront_draw_boating(cpu, &h->scenery, pixels, WIDTH, HEIGHT, camera, true,
            (WaterfrontSquall) { 0 }, &light, boat_tick_seconds(e->tick)))
        return false;
    const Mesh3D *water = boat_water_surface_visible(&h->water, e->world.definition->map,
        e->world.water, boat_tick_seconds(e->tick), water_visible, cpu);
    if (!water)
        return false;
    renderer3d_draw_emissive_mesh(cpu, water, (Transform3D) { .scale = { 1, 1, 1 } });
    waterfront_draw_traffic(cpu, &h->frame.traffic);
    return waterfront_draw_harbor(cpu, &h->harbor, &h->frame.harbor);
}

static bool stage(BoatWorkSession *e, const char *name)
{
    if (!strcmp(name, "origin"))
        return true;
    if (!strcmp(name, "swing")) {
        e->notice = "Swing fixture. F: release, R: recover crate and boat.";
        boat_cargo_hook_toggle(&e->sandbox);
        for (int i = 0; i < 360; ++i)
            boat_work_session_tick(e, .7f, .5f, 1, (BoatInput) { 0 });
    } else if (!strcmp(name, "shadow-bow") || !strcmp(name, "shadow-water")) {
        for (int i = 0; i < 420; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        BoatVec3 p
            = !strcmp(name, "shadow-bow") ? shadow_review_positions[5] : shadow_review_positions[6];
        BoatCargoCrane *crane = &e->sandbox.cranes[e->sandbox.active];
        e->sandbox.cargo.position = boat_cargo_site_point(crane, p);
        e->sandbox.cargo.state = BOAT_CARGO_HANGING;
        e->sandbox.cargo.rotation = (BoatVec3) { 0 };
        e->sandbox.cargo.deck_contact = false;
        crane->angle = atan2f(p.x + 4, p.z - 3);
        crane->reach = hypotf(p.x + 4, p.z - 3);
        crane->rope = 5.5f - p.y - BOAT_CARGO_HALF;
    } else if (!strcmp(name, "shadow-high") || !strcmp(name, "shadow-low")) {
        if (!boat_cargo_hook_toggle(&e->sandbox))
            return false;
        e->aim = 2;
        for (int i = 0; i < 2000; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        e->aim = 0;
        float gap = !strcmp(name, "shadow-high") ? 1.2f : .2f;
        BoatCargoShadow shadow = { 0 };
        for (int i = 0; i < 900; ++i) {
            shadow = boat_cargo_shadow(&e->sandbox, &e->boat, &e->world, boat_tick_seconds(e->tick),
                BOAT_CARGO_SHADOW_DECK);
            if (shadow.count && shadow.clearance <= gap)
                break;
            boat_work_session_tick(e, 0, 0, -.5f, (BoatInput) { 0 });
        }
        return shadow.count && shadow.clearance > .05f && shadow.clearance <= gap;
    } else if (!strcmp(name, "berth-approach") || !strcmp(name, "mooring")
        || !strcmp(name, "remoor")) {
        // Explicit returning-boat review pose; subsequent capture uses the real G/tick path.
        if (!stage(e, "departure"))
            return false; // Carry a crate obtained through the actual lift/lash path.
        e->crane_view = false;
        BoatVec3 approach
            = boat_cargo_site_point(boat_work_active(e), (BoatVec3) { 1.8f, 0, 4.3f });
        e->boat.position = (BoatVec2) { -approach.x, approach.z };
        e->boat.heading = boat_work_active(e)->heading + .5f;
        e->boat.velocity = (BoatVec2) { .2f, -.8f };
        e->boat.throttle = .25f;
        e->boat.engine_response = .2f;
        boat_cargo_step(&e->sandbox, &e->boat, &e->world, boat_tick_seconds(e->tick));
        if (!strcmp(name, "berth-approach"))
            return boat_cargo_moor_status(&e->sandbox, &e->boat).reason == BOAT_CARGO_MOOR_READY;
        boat_work_moor_action(e);
        if (!e->sandbox.mooring)
            return false;
        int ticks = !strcmp(name, "mooring") ? 120 : 900;
        for (int i = 0; i < ticks && !e->sandbox.moored; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        return !strcmp(name, "mooring") ? e->sandbox.mooring
                                        : e->sandbox.moored && !e->sandbox.mooring
                && e->sandbox.cargo.state == BOAT_CARGO_SECURED;
    } else if (!strcmp(name, "crossing")) {
        // Helm review a third of the way out, slightly off the line to the guided next site.
        if (!stage(e, "departure"))
            return false;
        e->crane_view = false;
        BoatVec2 from = e->boat.position;
        BoatVec2 to = boat_cargo_berth(&e->sandbox.cranes[e->target]);
        e->boat.position = boat_vec2_lerp(from, to, .3f);
        BoatVec2 ahead = boat_vec2_sub(to, e->boat.position);
        e->boat.heading = atan2f(ahead.x, -ahead.y) + .25f;
        for (int i = 0; i < 120; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        return e->target != e->sandbox.active;
    } else if (!strcmp(name, "redelivered") || !strcmp(name, "job-reset")) {
        // S1c/S1d exactly-once review: after the counted delivery the job used the crate up and
        // supplied load 2 at the quay. Setting load 2 on the landing's pad (a pose in place of a
        // crossing) commits a native delivery there, which the job ignores: it counts load 1 at
        // the landing once and wants load 2 at the jetty. R then restarts everything together.
        if (!stage(e, "delivered") || !e->revision)
            return false;
        unsigned landing = boat_work_find_site(e, "landing");
        if (landing == e->site_count)
            return false;
        e->sandbox.cargo.state = BOAT_CARGO_FLOATING;
        e->sandbox.cargo.position
            = boat_cargo_site_point(&e->sandbox.cranes[landing], (BoatVec3) { -5, 1.6f, 0 });
        for (int i = 0; i < 600; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        const BoatCargo *c = &e->sandbox.cargo;
        BoatPluginObjective o = e->objective;
        bool once = c->state == BOAT_CARGO_PAD && c->pad == landing && c->load == 2
            && c->receivers == 1u << landing && !o.quarantined && o.acknowledged == e->sequence
            && boat_work_hud_value(e, "LANDING BUILT") == 1
            && boat_work_hud_value(e, "SUPPLIES TO JETTY / 1") == 0;
        if (!strcmp(name, "redelivered"))
            return once;
        boat_work_session_reset(e);
        for (int i = 0; i < 24; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        bool hidden = true;
        for (unsigned i = 0; i < e->site_count; ++i)
            hidden &= !e->sites[i].hidden || e->sandbox.cranes[i].hidden;
        return once && hidden && !c->delivered && c->load == 1 && e->guide == e->site_count
            && e->objective.hud_count == 1 && boat_work_hud_value(e, "CRATES TO LANDING / 1") == 0;
    } else if (!strcmp(name, "delivery-pending")) {
        // SV1c resume fixture: the core has delivered the crate but the job has not counted it
        // yet, so the delivery event is still queued and unacknowledged.
        unsigned landing = boat_work_find_site(e, "landing");
        if (!e->revision || landing == e->site_count || !stage(e, "departure"))
            return false;
        bool ok = boat_work_script_unload_at(e, landing, false, true);
        return ok && e->sandbox.cargo.delivered && e->event_count == 1
            && boat_work_hud_value(e, "LANDING BUILT") == -1;
    } else if (!strcmp(name, "capsized")) {
        // SV1c resume fixture: the crossing, then the boat capsizes with the crate lashed on.
        if (!stage(e, "crossing"))
            return false;
        e->boat.motion_state = BOAT_CAPSIZED;
        return e->sandbox.cargo.state == BOAT_CARGO_SECURED;
    } else if (!strcmp(name, "build-blocked")) {
        // S1c: a build the boat would sit inside waits, keeping the job's last checkpoint and
        // its delivery event, and happens at the first update after the boat moves clear. The
        // crate is posed onto the landing's pad; the delivery itself is the native commit.
        if (!e->revision)
            return false;
        unsigned landing = boat_work_find_site(e, "landing"),
                 quay = boat_work_find_site(e, "landing_quay");
        if (landing == e->site_count || quay == e->site_count
            || !boat_cargo_moor_toggle(&e->sandbox, &e->boat))
            return false;
        e->crane_view = false;
        e->boat.position = boat_cargo_berth(&e->sandbox.cranes[quay]);
        e->boat.heading = e->sandbox.cranes[quay].heading;
        e->sandbox.cargo.state = BOAT_CARGO_FLOATING;
        e->sandbox.cargo.position
            = boat_cargo_site_point(&e->sandbox.cranes[landing], (BoatVec3) { -5, 1.6f, 0 });
        for (int i = 0; i < 240; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        BoatPluginObjective waiting = e->objective;
        if (!e->sandbox.cargo.delivered || !e->waiting || !e->sandbox.cranes[quay].hidden
            || waiting.tick > (int64_t)e->tick - 12 || waiting.hud[0].value != 0
            || e->event_count != 1)
            return false;
        e->boat.position = boat_cargo_berth(&e->sandbox.cranes[landing]);
        e->boat.velocity = (BoatVec2) { 0 };
        for (int i = 0; i < 24; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        e->notice = "Build-blocked review fixture. R: restart from the first site.";
        return !e->waiting && !e->sandbox.cranes[quay].hidden
            && boat_work_hud_value(e, "LANDING BUILT") == 1 && !e->event_count
            && e->sandbox.source == quay;
    } else if (!strcmp(name, "landing-built")) {
        // S1c review: after the delivery, look back from the helm at the landing and the quay
        // the job built beside it.
        if (!stage(e, "delivered") || !e->revision)
            return false;
        unsigned built = boat_work_find_site(e, "landing_quay");
        if (built == e->site_count || !boat_cargo_moor_toggle(&e->sandbox, &e->boat))
            return false;
        const BoatCargoCrane *landing = boat_work_active(e), *quay = &e->sandbox.cranes[built];
        e->crane_view = false;
        BoatVec3 between = boat_vec3_lerp(boat_cargo_site_point(landing, (BoatVec3) { -2, 0, 1 }),
            boat_cargo_site_point(quay, (BoatVec3) { -2, 0, 1 }), .5f);
        BoatVec3 out = boat_cargo_site_point(landing, (BoatVec3) { 0, 0, -15 });
        BoatVec3 at = boat_vec3_add(between, boat_vec3_sub(out, landing->origin));
        e->boat.position = (BoatVec2) { -at.x, at.z };
        e->boat.heading = landing->heading + BOAT_PI;
        e->boat.velocity = (BoatVec2) { 0 };
        for (int i = 0; i < 60; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        e->notice = "Landing built review fixture. R: restart from the first site.";
        return !quay->hidden;
    } else if (!strcmp(name, "receiver-approach") || !strcmp(name, "delivered")) {
        // S1b review: carry the lashed crate to the first receiving site (an explicit pose in
        // place of the crossing), then moor and unload with that site's crane by the real path.
        unsigned receiver = boat_work_find_site(e, "landing");
        if (receiver == e->site_count || !stage(e, "departure"))
            return false;
        if (!boat_work_script_unload_at(e, receiver, !strcmp(name, "receiver-approach"), false))
            return false;
        if (!strcmp(name, "receiver-approach"))
            return true;
        // S1c/S1d: the package's job counts the delivery once, builds its hidden quay and jetty
        // and uses the crate up for load 2 on the quay's pad.
        unsigned quay = boat_work_find_site(e, "landing_quay");
        if (e->revision && quay == e->site_count)
            return false;
        char supplied[64] = "";
        if (quay < e->site_count)
            boat_work_notice_text(e, BOAT_SCENE_NOTICE_SUPPLIED, quay, supplied, sizeof(supplied));
        if (e->revision
            && (strcmp(e->notice, supplied) || e->sandbox.cargo.load != 2
                || e->sandbox.cargo.state != BOAT_CARGO_PAD || e->sandbox.cargo.pad != quay
                || e->sandbox.source != quay || e->guide != boat_work_find_site(e, "jetty")))
            return false;
        e->notice = "Delivered review fixture. R: restart from the first site.";
        for (unsigned i = 0; e->revision && i < e->site_count; ++i)
            if (e->sites[i].hidden && e->sandbox.cranes[i].hidden)
                return false;
        return !e->revision
            || (!e->objective.quarantined && !e->waiting && e->objective.hud_count == 2
                && boat_work_hud_value(e, "LANDING BUILT") == 1
                && boat_work_hud_value(e, "SUPPLIES TO JETTY / 1") == 0);
    } else if (!strcmp(name, "quay-pickup") || !strcmp(name, "jetty-approach")
        || !strcmp(name, "jetty-delivered")) {
        // S1d's second outing: from the landing, moor at the built quay beside it by the real G
        // path, where load 2 waits; lift and lash it, depart toward the job's guided jetty, then
        // moor and unload there (explicit poses in place of the two short drives).
        unsigned quay = boat_work_find_site(e, "landing_quay");
        unsigned jetty = boat_work_find_site(e, "jetty");
        if (!e->revision || quay == e->site_count || jetty == e->site_count
            || !stage(e, "delivered") || !boat_cargo_moor_toggle(&e->sandbox, &e->boat)
            || !boat_work_script_moor_at(e, quay, false))
            return false;
        if (!strcmp(name, "quay-pickup")) {
            e->notice = "Quay pickup review fixture. R: restart from the first site.";
            return e->sandbox.cargo.state == BOAT_CARGO_PAD && e->sandbox.cargo.pad == quay
                && e->sandbox.cargo.load == 2 && e->guide == jetty;
        }
        if (!boat_work_script_load_and_lash(e, 2))
            return false;
        boat_work_moor_action(e); // G: departure guidance follows the job's work.guide.
        if (e->sandbox.moored || e->target != jetty)
            return false;
        if (!boat_work_script_unload_at(e, jetty, !strcmp(name, "jetty-approach"), false))
            return false;
        if (!strcmp(name, "jetty-approach"))
            return true;
        for (int i = 0; i < 24; ++i)
            boat_work_session_tick(e, 0, 0, 0, (BoatInput) { 0 });
        e->notice = "Jetty delivered review fixture. R: restart from the first site.";
        return !e->objective.quarantined && !e->waiting && e->sandbox.cargo.load == 2
            && e->sandbox.cargo.pad == jetty && boat_work_hud_value(e, "LANDING BUILT") == 1
            && boat_work_hud_value(e, "JETTY SUPPLIED") == 1;
    } else if (!strcmp(name, "loaded-left") || !strcmp(name, "loaded-right")
        || !strcmp(name, "departure")) {
        // Exercise the real application assist, wave-posed deck, release and departure.
        if (!boat_work_script_load_and_lash(e, !strcmp(name, "loaded-right") ? 3 : 2)
            || !boat_cargo_moor_toggle(&e->sandbox, &e->boat))
            return false;
        if (!strcmp(name, "departure"))
            return true; // The user's handoff: unmoored, still operating crane controls.
        e->crane_view = false;
        e->notice = "Loaded review fixture. R: restart the hands-on lifting trial.";
        for (int i = 0; i < 600; ++i)
            boat_work_session_tick(e, 0, 0, 0,
                (BoatInput) {
                    .throttle_rate = i < 30 ? .4f : 0, .steering_rate = i > 360 ? .35f : 0 });
    }
    return true;
}

// SV1c resume check. The staged session is saved, then resumed twice, once from the record
// itself and once from its encoded and decoded bytes. Each copy then runs the same scripted
// 1200 ticks, and every tick's cargo, boat, events, objective and HUD must hash equal.
enum { RESUME_TICKS = 1200 };

#define HASH(h, value) boat_work_hash_bytes(h, &(value), sizeof(value))

static uint64_t session_hash(const BoatWorkSession *e)
{
    uint64_t h = UINT64_C(14695981039346656037);
    const BoatCargo *c = &e->sandbox.cargo;
    HASH(&h, e->tick);
    HASH(&h, c->state);
    HASH(&h, c->load);
    HASH(&h, c->delivered);
    HASH(&h, c->receivers);
    HASH(&h, c->pad);
    HASH(&h, c->position);
    HASH(&h, c->rotation);
    HASH(&h, e->boat.position);
    HASH(&h, e->boat.heading);
    HASH(&h, e->sandbox.moored);
    HASH(&h, e->sandbox.mooring);
    HASH(&h, e->sandbox.active);
    HASH(&h, e->sandbox.source);
    for (unsigned i = 0; i < e->sandbox.crane_count; ++i)
        HASH(&h, e->sandbox.cranes[i].hidden);
    HASH(&h, e->guide);
    HASH(&h, e->target);
    HASH(&h, e->sequence);
    HASH(&h, e->event_count);
    for (unsigned i = 0; i < e->event_count; ++i) {
        HASH(&h, e->events[i].tick);
        HASH(&h, e->events[i].sequence);
        HASH(&h, e->events[i].load);
        boat_work_hash_bytes(&h, e->events[i].kind, strlen(e->events[i].kind) + 1);
        boat_work_hash_bytes(&h, e->events[i].id, strlen(e->events[i].id) + 1);
    }
    uint64_t objective = boat_plugin_objective_digest(&e->objective);
    HASH(&h, objective);
    HASH(&h, e->objective.quarantined);
    return h;
}

// The same scripted actions and inputs for every copy, a function of the tick count alone.
static void resume_script(BoatWorkSession *e, unsigned i)
{
    if (i == 5 || i == 900)
        boat_work_hook_action(e);
    if (i == 300)
        boat_work_lash_action(e);
    if (i == 700)
        boat_work_moor_action(e);
    float slew = ((int)(i / 150) % 3 - 1) * .5f, reach = (int)(i / 200) % 2 ? .4f : -.4f;
    float hoist = (int)(i / 90) % 2 ? -.3f : .5f;
    boat_work_session_tick(e, slew, reach, hoist,
        (BoatInput) { .throttle_rate = i < 30 ? .4f : 0, .steering_rate = i > 360 ? .1f : 0 });
}

#define RESUME_CHECK(condition)                                                                    \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "Resume check failed at %d: %s\n", __LINE__, #condition);              \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

static bool migrate_check(BoatWorkSession *e, const unsigned char *bytes, size_t size);

static bool resume_check(BoatWorkSession *e, const char *scenario)
{
    static BoatSandboxSave record, decoded;
    static unsigned char bytes[BOAT_SANDBOX_SAVE_MAX], again[BOAT_SANDBOX_SAVE_MAX];
    static uint64_t trace[2][RESUME_TICKS];
    size_t size = 0, size_again = 0;
    RESUME_CHECK(boat_work_session_save(e, 0, &record));
    RESUME_CHECK(boat_sandbox_save_encode(&record, bytes, sizeof(bytes), &size));
    RESUME_CHECK(boat_sandbox_save_decode(bytes, size, &decoded) == BOAT_SANDBOX_SAVE_OK);
    RESUME_CHECK(boat_sandbox_save_encode(&decoded, again, sizeof(again), &size_again)
        && size == size_again && !memcmp(bytes, again, size));
    BoatSandboxIdentity now;
    boat_work_session_identity(e, &now);
    char reason[48];
    RESUME_CHECK(
        boat_sandbox_save_check(&decoded.summary.identity, &now, false, reason, sizeof(reason))
        == BOAT_SANDBOX_RESUME);
    bool is_swing = !strcmp(scenario, "swing"), is_capsized = !strcmp(scenario, "capsized");
    bool lashed = !strcmp(scenario, "departure") || !strcmp(scenario, "crossing");
    bool pending = !strcmp(scenario, "delivery-pending");
    for (unsigned pass = 0; pass < 2; ++pass) {
        RESUME_CHECK(boat_work_session_resume(e, pass ? &decoded : &record));
        const BoatCargo *c = &e->sandbox.cargo;
        const BoatCargoSnapshot *snap = &record.cargo;
        RESUME_CHECK(e->tick == record.summary.tick && c->load == snap->loads[0].load);
        RESUME_CHECK(
            c->delivered == snap->loads[0].delivered && c->receivers == snap->loads[0].receivers);
        RESUME_CHECK(c->state == BOAT_CARGO_PAD || c->state == BOAT_CARGO_SECURED);
        RESUME_CHECK(e->sandbox.moored == snap->moored && !e->sandbox.mooring);
        for (unsigned i = 0; i < e->site_count; ++i)
            RESUME_CHECK(!e->sandbox.cranes[i].hidden == snap->built[i]);
        RESUME_CHECK(boat_plugin_objective_digest(&e->objective)
            == boat_plugin_objective_digest(&record.objective));
        RESUME_CHECK(e->event_count == record.event_count && e->sequence == record.sequence);
        RESUME_CHECK(e->generation == e->objective.generation);
        if (is_swing)
            RESUME_CHECK(c->state == BOAT_CARGO_PAD && e->sandbox.moored); // Hook released.
        if (lashed)
            RESUME_CHECK(c->state == BOAT_CARGO_SECURED);
        if (!strcmp(scenario, "crossing"))
            RESUME_CHECK(!e->sandbox.moored);
        if (is_capsized)
            RESUME_CHECK(e->sandbox.moored && c->state == BOAT_CARGO_PAD
                && e->boat.motion_state != BOAT_CAPSIZED);
        if (pending)
            RESUME_CHECK(e->event_count == 1 && c->delivered
                && boat_work_hud_value(e, "LANDING BUILT") == -1);
        for (unsigned i = 0; i < RESUME_TICKS; ++i) {
            resume_script(e, i);
            trace[pass][i] = session_hash(e);
        }
        RESUME_CHECK(!e->objective.quarantined);
        // Exactly one counted delivery and one built quay, whichever side of the update the
        // save fell on.
        unsigned quay = boat_work_find_site(e, "landing_quay");
        if (pending || !strcmp(scenario, "delivered") || !strcmp(scenario, "landing-built")
            || !strcmp(scenario, "quay-pickup") || !strcmp(scenario, "jetty-delivered")) {
            RESUME_CHECK(quay < e->site_count && !e->sandbox.cranes[quay].hidden);
            RESUME_CHECK(boat_work_hud_value(e, "LANDING BUILT") == 1);
        }
        if (!strcmp(scenario, "jetty-delivered"))
            RESUME_CHECK(boat_work_hud_value(e, "JETTY SUPPLIED") == 1);
    }
    for (unsigned i = 0; i < RESUME_TICKS; ++i)
        if (trace[0][i] != trace[1][i]) {
            fprintf(stderr, "Resume check: the copies diverged at tick %u\n", i);
            return false;
        }
    printf("resume check %s: saved %zu bytes at tick %llu; %d ticks equal\n", scenario, size,
        (unsigned long long)record.summary.tick, RESUME_TICKS);
    return !pending || migrate_check(e, bytes, size);
}

// SV1i: a save written under progress format 1 loads into a package at format 2 that migrates,
// keeping its queued events unacknowledged and taking a fresh generation. A failing migration
// or a package without one refuses, leaving the session as it was. Memory only: no files.
static bool migrate_check(BoatWorkSession *e, const unsigned char *bytes, size_t size)
{
    BoatPluginRevision *next = calloc(1, sizeof(*next));
    static char source[BOAT_PLUGIN_SOURCE_MAX];
    static BoatSandboxSave record;
    RESUME_CHECK(next);
    RESUME_CHECK(boat_sandbox_save_decode(bytes, size, &record) == BOAT_SANDBOX_SAVE_OK);
    const BoatPluginRevision *original = e->revision;
    const char *callbacks[] = {
        "base.migrate = function(c, s) s.migrated = 1; return s, {} end",
        "base.migrate = function(c, s) error('no') end",
        "",
    };
    const char *reason = "";
    for (unsigned i = 0; i < 3; ++i) {
        boat_plugin_revision_release(next);
        *next = *original;
        next->text = NULL; // It gets a source of its own.
        next->music = NULL;
        next->texts = NULL;
        next->has_music = false;
        next->free.manifest.state_version = 2;
        next->free.migrates = i < 2;
        int length = snprintf(source, sizeof(source),
            "local base = (function() %.*s end)() %s return base", (int)original->source_size,
            original->source, callbacks[i]);
        RESUME_CHECK(length > 0 && (size_t)length < sizeof(source));
        RESUME_CHECK(boat_plugin_revision_set_source(next, source, (size_t)length));
        e->revision = next;
        uint64_t tick = e->tick;
        unsigned events = e->event_count;
        bool loaded = boat_work_session_load(e, bytes, size, &reason, NULL);
        if (i == 0) {
            RESUME_CHECK(loaded && e->objective.state_version == 2);
            RESUME_CHECK(e->generation == record.objective.generation + 1);
            RESUME_CHECK(e->objective.generation == e->generation);
            RESUME_CHECK(e->objective.acknowledged == record.objective.acknowledged);
            RESUME_CHECK(e->event_count == record.event_count && e->event_count == 1);
            RESUME_CHECK(e->sequence == record.sequence && !e->objective.quarantined);
            RESUME_CHECK(boat_work_hud_value(e, "LANDING BUILT") == -1);
        } else {
            RESUME_CHECK(!loaded && !strcmp(reason, "PROGRESS FORMAT CHANGED"));
            RESUME_CHECK(e->tick == tick && e->event_count == events);
        }
    }
    e->revision = original;
    boat_plugin_revision_release(next);
    free(next);
    printf("migrate check: format 1 loads at format 2 with a fresh generation; failures refuse\n");
    return true;
}

// The game loop's automatic saving driven on a virtual clock: 2 ticks per frame, no window
// and no wall time. The staged session drifts, lashes at one frame, pauses at another and
// quits; the writes must be one periodic, one milestone, one on pausing and one on quitting.
static bool autosave_check(BoatWorkSession *e, BoatWorkSave *file)
{
    enum { FRAMES = 2100, LASH = 1900, PAUSE = 2000 };
    BoatWorkFrameWatch frame = { .last = boat_work_watch(e), .was_focused = true };
    file->autosaving = true;
    unsigned count_at[FRAMES] = { 0 };
    bool paused = false;
    for (unsigned f = 0; f < FRAMES; ++f) {
        paused = f == PAUSE || f == PAUSE + 1;
        if (!paused) {
            if (f == LASH)
                boat_work_lash_action(e);
            // A gentle circle at a steady throttle keeps the boat's pose changing.
            BoatInput input = { .throttle_rate = f < 8 ? .4f : 0, .steering_rate = .3f };
            boat_work_session_tick(e, 0, 0, 0, input);
            boat_work_session_tick(e, 0, 0, 0, input);
        }
        boat_work_save_frame(e, file, &frame, paused, true, 0);
        count_at[f] = file->writes;
    }
    RESUME_CHECK(count_at[LASH - 1] == 1); // The period (3600 ticks of drift).
    RESUME_CHECK(count_at[LASH] == 2 && file->mark > 0); // The lash milestone.
    RESUME_CHECK(count_at[PAUSE - 1] == 2 && count_at[PAUSE] == 3); // Pausing.
    RESUME_CHECK(count_at[PAUSE + 1] == 3 && count_at[FRAMES - 1] == 3);
    RESUME_CHECK(boat_autosave_due(&file->autosave, e->tick, true)); // Dirty again: quitting.
    RESUME_CHECK(boat_work_save_write(e, file, 0));
    boat_autosave_written(&file->autosave, e->tick, true);
    RESUME_CHECK(!boat_autosave_due(&file->autosave, e->tick, true));
    char backup[1100];
    snprintf(backup, sizeof(backup), "%s.bak", file->path);
    RESUME_CHECK(boat_file_exists(file->path) && boat_file_exists(backup));
    printf("autosave check: writes at the period, the lash, the pause and quit; saved tick %llu\n",
        (unsigned long long)e->tick);
    return true;
}

// The flag's fixture: a session reset keeps the package's scene, so its custom notice and its
// workboat survive the reset instead of falling back to the native defaults.
static bool scene_check(BoatWorkSession *e, BoatPluginRevision *revision)
{
    if (e->world.scene != &revision->free.scene) {
        fprintf(stderr, "Scene check: the session does not use the package's scene\n");
        return false;
    }
    char *notice = revision->free.scene.work_notice[BOAT_SCENE_NOTICE_BUILT];
    snprintf(notice, sizeof(revision->free.scene.work_notice[BOAT_SCENE_NOTICE_BUILT]),
        "CUSTOM {site} DONE");
    boat_work_session_reset(e);
    if (e->world.scene != &revision->free.scene) {
        fprintf(stderr, "Scene check: a reset dropped the package's scene\n");
        return false;
    }
    char text[64], expected[64], name[sizeof(e->sites[0].id)];
    boat_work_notice_text(e, BOAT_SCENE_NOTICE_BUILT, 0, text, sizeof(text));
    snprintf(name, sizeof(name), "%s", e->sites[0].id);
    for (char *c = name; *c; ++c)
        *c = *c == '_' ? ' ' : (char)toupper((unsigned char)*c);
    snprintf(expected, sizeof(expected), "CUSTOM %s DONE", name);
    if (strcmp(text, expected)) {
        fprintf(stderr, "Scene check: notice is \"%s\", expected \"%s\"\n", text, expected);
        return false;
    }
    BoatCargoWorkboat expected_boat = boat_cargo_scene_start_boat(&revision->free.scene);
    if (!boat_cargo_workboat_equal(&e->sandbox.boat, &expected_boat)) {
        fprintf(stderr, "Scene check: the workboat is not the package's\n");
        return false;
    }
    printf("Scene check: a reset kept the package's scene, notice and workboat\n");
    return true;
}

// The whole view into PIXELS. MASK paints the landing shadow in diagnostic colours.
static bool draw(
    const BoatWorkSession *e, HarbourView *harbour, Renderer3D *cpu, BoatColor *pixels, bool mask)
{
    static BoatModel solids, water, body_decal, water_decal;
    const BoatWorldDefinition *location = e->world.definition;
    BoatCargoView view_state = view_of(e);
    size_t receiver_count = boat_cargo_view_scene(&view_state, &solids);
    Mesh3D receivers = solids.mesh;
    receivers.triangle_count = receiver_count;
    boat_model_begin(&body_decal);
    if (!boat_cargo_decal(&body_decal, &receivers, e->sandbox.cargo.position, NULL, 0,
            (BoatVec2) { 0 }, mask ? (BoatColor) { 255, 0, 0, 255 } : (BoatColor) { 0 }))
        return false;
    if (!location->mapped)
        boat_cargo_view_water(&view_state, &water);
    View3D view = boat_cargo_view_camera(&view_state, &harbour->scenery);
    view.far_plane = 240; // Bound the reference rasterizer's displaced-water work.
    for (int i = 0; i < WIDTH * HEIGHT; ++i)
        pixels[i] = (BoatColor) { 145, 173, 185, 255 };
    if (location->mapped) {
        waterfront_scene_evaluate_ground_scene(e->world.scene, boat_tick_seconds(e->tick),
            e->world.water, waterfront_kit_ground(location->map), &harbour->frame);
        harbour->frame.camera = view;
        harbour->frame.time = boat_tick_seconds(e->tick);
        harbour->frame.player_active = true;
        harbour->frame.hide_player = true;
        harbour->frame.player_water = e->world.water;
        harbour->frame.player.hull = boat_pose_hull(&e->boat);
        if (!harbour_cpu(harbour, cpu, pixels, view, e))
            return false;
    } else if (!renderer3d_begin(cpu, pixels, WIDTH, HEIGHT, view, (BoatVec3) { -1, 3, 2 })) {
        return false;
    }
    Transform3D identity = { .scale = { 1, 1, 1 } };
    if (!location->mapped)
        renderer3d_draw_emissive_mesh(cpu, &water.mesh, identity);
    cpu->light_direction = boat_vec3_norm((BoatVec3) { -1, 3, 2 });
    renderer3d_draw_mesh(cpu, &solids.mesh, identity);
    boat_model_begin(&water_decal);
    const Mesh3D *water_receiver = location->mapped ? &harbour->water.surface.mesh : &water.mesh;
    if (!boat_cargo_decal(&water_decal, water_receiver, e->sandbox.cargo.position, NULL, 0,
            (BoatVec2) { 0 }, mask ? (BoatColor) { 255, 0, 255, 255 } : (BoatColor) { 0 }))
        return false;
    renderer3d_draw_emissive_mesh(cpu, &water_decal.mesh, identity);
    renderer3d_draw_mesh(cpu, &body_decal.mesh, identity);
    return true;
}

static const char usage[]
    = "Usage: cargo_sandbox MODE [--location outer|basin] [--package ID] [--scenario NAME]\n"
      "Working-harbour fixture without a window. Play it with\n"
      "wake_velocity --package proteus.outer-work.\n"
      "Modes:\n"
      "  --screenshot FILE  draw the session with the CPU renderer\n"
      "  --survey           check every work site's water, berth, traffic and camera\n"
      "  --shadow-review    check the landing shadow over a virtual wave cycle\n"
      "                     (with --screenshot: draw the first missing one)\n"
      "  --scene-check      check that a session reset keeps the package's scene\n"
      "  --resume-check     save, resume twice and compare 1200 ticks\n"
      "  --save-now         write the save file once\n"
      "  --autosave-check   drive automatic saving on a virtual clock and check when it writes\n"
      "Options:\n"
      "  --package ID       bundled free package with scene.work sites (default: the location's)\n"
      "  --save FILE | --data-dir DIR   the save file (cargo-<package>.sav in DIR). A screenshot\n"
      "                     of the origin scenario resumes it\n"
      "  --expect resumed|rejected   fail unless the save resumed or was set aside as .rejected\n"
      "                     (a rejected file is then restored)\n"
      "  --stale-digest     with --save-now: as if written by a changed package\n"
      "Scenarios: origin swing departure loaded-left loaded-right shadow-high shadow-low\n"
      "  shadow-bow shadow-water berth-approach mooring remoor crossing receiver-approach\n"
      "  delivered landing-built redelivered job-reset build-blocked quay-pickup jetty-approach\n"
      "  jetty-delivered delivery-pending capsized\n";

int main(int argc, char **argv)
{
    bool survey = false, resume = false, save_now = false, shadow_review = false, autosave = false,
         scene_check_flag = false, stale_digest = false;
    const BoatWorldDefinition *location = boat_location(BOAT_LOCATION_OUTER);
    const char *screenshot = NULL, *scenario = "origin", *package = NULL, *save_arg = NULL,
               *data_dir = NULL, *expect = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--location") && i + 1 < argc) {
            location = boat_location_find(argv[++i]);
            if (!location)
                return 2;
        } else if (!strcmp(argv[i], "--package") && i + 1 < argc)
            package = argv[++i];
        else if (!strcmp(argv[i], "--survey"))
            survey = true;
        else if (!strcmp(argv[i], "--resume-check"))
            resume = true;
        else if (!strcmp(argv[i], "--save") && i + 1 < argc)
            save_arg = argv[++i];
        else if (!strcmp(argv[i], "--data-dir") && i + 1 < argc)
            data_dir = argv[++i];
        else if (!strcmp(argv[i], "--save-now"))
            save_now = true;
        else if (!strcmp(argv[i], "--autosave-check"))
            autosave = true;
        else if (!strcmp(argv[i], "--scene-check"))
            scene_check_flag = true;
        else if (!strcmp(argv[i], "--expect") && i + 1 < argc) {
            expect = argv[++i];
            if (strcmp(expect, "resumed") && strcmp(expect, "rejected"))
                return 2;
        } else if (!strcmp(argv[i], "--stale-digest"))
            stale_digest = true;
        else if (!strcmp(argv[i], "--shadow-review"))
            shadow_review = true;
        else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc)
            screenshot = argv[++i];
        else if (!strcmp(argv[i], "--scenario") && i + 1 < argc)
            scenario = argv[++i];
        else {
            fprintf(stderr, "%s", usage);
            return !strcmp(argv[i], "--help") ? 0 : 2;
        }
    }
    if (strcmp(scenario, "origin") && strcmp(scenario, "swing") && strcmp(scenario, "departure")
        && strcmp(scenario, "loaded-left") && strcmp(scenario, "loaded-right")
        && strcmp(scenario, "shadow-high") && strcmp(scenario, "shadow-low")
        && strcmp(scenario, "shadow-bow") && strcmp(scenario, "shadow-water")
        && strcmp(scenario, "berth-approach") && strcmp(scenario, "mooring")
        && strcmp(scenario, "remoor") && strcmp(scenario, "crossing")
        && strcmp(scenario, "receiver-approach") && strcmp(scenario, "delivered")
        && strcmp(scenario, "landing-built") && strcmp(scenario, "redelivered")
        && strcmp(scenario, "job-reset") && strcmp(scenario, "build-blocked")
        && strcmp(scenario, "quay-pickup") && strcmp(scenario, "jetty-approach")
        && strcmp(scenario, "jetty-delivered") && strcmp(scenario, "delivery-pending")
        && strcmp(scenario, "capsized"))
        return 2;
    int modes
        = survey + resume + save_now + autosave + scene_check_flag + (shadow_review || screenshot);
    if (modes != 1) {
        fprintf(stderr, "Choose one mode.\n%s", usage);
        return 2;
    }
    if (expect && (!(save_arg || data_dir) || strcmp(scenario, "origin")))
        return 2;
    if ((save_now || autosave) && !(save_arg || data_dir))
        return 2;
    if (shadow_review && strcmp(scenario, "origin")) {
        fprintf(stderr, "--shadow-review uses its own fixed virtual poses.\n");
        return 2;
    }
    static BoatWorldResources resources;
    BoatWorkSession e = { .resources = &resources, .writer = "cargo_sandbox" };
    if (!boat_world_resources_init(&resources, location))
        return 1;
    // Every location reads its bundled package; the basin's is its reference fixture.
    static BoatPluginRevision revision;
    const char *work_name = package ? package : location->name;
    const BoatPluginCatalogEntry *entry = package
        ? boat_plugin_catalog_find(package)
        : boat_plugin_catalog_work_default(location->name);
    BoatPluginDiagnostic d = { 0 };
    if (!entry || boat_plugin_kind_parse(entry->kind) != BOAT_PLUGIN_KIND_FREE
        || strcmp(entry->location, location->name)
        || !boat_plugin_catalog_decode(entry, &revision, &d) || !revision.free.has_scene
        || !revision.free.scene.work_present) {
        fprintf(stderr, "No bundled free package with scene.work sites for %s: %s\n",
            location->name, work_name);
        boat_world_resources_destroy(&resources);
        return 1;
    }
    e.world.scene = &revision.free.scene;
    e.revision = revision.free.manifest.objective ? &revision : NULL;
    e.site_count = revision.free.scene.work_count;
    memcpy(e.sites, revision.free.scene.work, sizeof(e.sites));
    boat_work_session_reset(&e);
    if (scene_check_flag) {
        bool ok = scene_check(&e, &revision);
        boat_world_resources_destroy(&resources);
        return ok ? 0 : 1;
    }
    // Which file, if any: a run uses a save only when told which one.
    static BoatWorkSave save;
    if (e.revision && (save_arg || data_dir))
        boat_work_save_path(&save, save_arg, data_dir, e.revision->free.manifest.id);
    save.stale_digest = stale_digest;
    if (expect && !save.enabled) {
        fprintf(stderr, "--expect needs a save file (--save or --data-dir).\n");
        boat_world_resources_destroy(&resources);
        return 2;
    }
    int loaded = 0;
    if (save.enabled && !strcmp(scenario, "origin") && !shadow_review && !survey && !resume
        && !autosave)
        loaded = boat_work_save_load(&e, &save);
    if (expect) {
        bool ok = (!strcmp(expect, "resumed") && loaded == 1)
            || (!strcmp(expect, "rejected") && loaded == 2);
        if (!ok) {
            fprintf(
                stderr, "--expect %s: the save did not match (load result %d)\n", expect, loaded);
            boat_world_resources_destroy(&resources);
            return 1;
        }
        if (loaded == 2) {
            // Restore the fixture so the test can repeat (ctest --repeat skips its setup).
            char aside[1200];
            snprintf(aside, sizeof(aside), "%s.rejected", save.path);
            if (rename(aside, save.path)) {
                fprintf(stderr, "--expect rejected: could not restore %s\n", save.path);
                boat_world_resources_destroy(&resources);
                return 1;
            }
        }
    }
    static HarbourView harbour;
    if (location->mapped) {
        char assets[4096];
        bool clear = boat_asset_path(assets, sizeof(assets), "")
            && boat_scenery_load_location(location, assets)
            && waterfront_scenery_bind(&harbour.scenery, location->map);
        for (unsigned i = 0; clear && i < e.site_count; ++i)
            clear
                = boat_cargo_site_clear(&resources.map, e.world.scene, e.world.water, &e.sites[i]);
        if (!clear) {
            fprintf(stderr, "Cargo work sites need their scenery pack and clear mapped water.\n");
            return 1;
        }
    }
    if (survey) {
        bool clear = true;
        for (unsigned i = 0; i < e.site_count; ++i) {
            // Each site's moored crane view, as after mooring there.
            e.sandbox.active = i;
            e.boat.position = boat_cargo_berth(boat_work_active(&e));
            e.boat.heading = boat_work_active(&e)->heading;
            BoatCargoView view_state = view_of(&e);
            View3D view = boat_cargo_view_camera(&view_state, &harbour.scenery);
            bool camera_clear = !location->mapped
                || waterfront_scenery_clear(&harbour.scenery, view.position, .45f);
            printf("cargo site: %s %s (%s%s) at %.0f,%.0f heading %.2f; water/berth/traffic "
                   "survey clear; camera %s\n",
                location->name, e.sites[i].id,
                boat_scene_work_preset_name((BoatSceneWorkPreset)e.sites[i].preset),
                e.sites[i].hidden ? ", hidden until built" : "", e.sites[i].x, e.sites[i].z,
                e.sites[i].heading, camera_clear ? "clear" : "blocked");
            clear &= camera_clear;
        }
        waterfront_scenery_destroy(&harbour.scenery);
        boat_scenery_unload();
        boat_world_resources_destroy(&resources);
        return clear ? 0 : 1;
    }
    if (!stage(&e, scenario)) {
        fprintf(stderr, "Cargo review scenario failed: %s\n", scenario);
        boat_world_resources_destroy(&resources);
        return 1;
    }
    if (autosave) {
        bool ok = save.enabled && autosave_check(&e, &save);
        waterfront_scenery_destroy(&harbour.scenery);
        boat_scenery_unload();
        boat_world_resources_destroy(&resources);
        return ok ? 0 : 1;
    }
    if (save_now) {
        bool ok = save.enabled && boat_work_save_write(&e, &save, (int64_t)time(NULL));
        printf("%s %s at tick %llu\n", ok ? "Wrote save" : "Could not write save", save.path,
            (unsigned long long)e.tick);
        waterfront_scenery_destroy(&harbour.scenery);
        boat_scenery_unload();
        boat_world_resources_destroy(&resources);
        return ok ? 0 : 1;
    }
    if (resume) {
        bool ok = resume_check(&e, scenario);
        waterfront_scenery_destroy(&harbour.scenery);
        boat_scenery_unload();
        boat_world_resources_destroy(&resources);
        return ok ? 0 : 1;
    }
    static BoatColor pixels[WIDTH * HEIGHT];
    Renderer3D cpu = { 0 };
    int result = 0, review_missing = 0, review_min = WIDTH * HEIGHT;
    for (int frame = 0; frame < (shadow_review ? SHADOW_REVIEW_FRAMES : 1); ++frame) {
        int sample = frame % 32, surface = frame / 32;
        if (shadow_review) {
            if (!sample)
                boat_work_session_reset(&e);
            for (int i = 0; i < 30; ++i)
                boat_work_session_tick(&e, 0, 0, 0, (BoatInput) { 0 });
            e.sandbox.cargo.state = BOAT_CARGO_HANGING;
            e.sandbox.cargo.deck_contact = false;
            e.sandbox.cargo.position
                = boat_cargo_site_point(boat_work_active(&e), shadow_review_positions[surface]);
            e.sandbox.cargo.rotation = (BoatVec3) { 0 };
        }
        if (!draw(&e, &harbour, &cpu, pixels, shadow_review)) {
            result = 1;
            break;
        }
        if (!shadow_review) {
            result = boat_image_write_png_rgba(screenshot, WIDTH, HEIGHT, (const uint8_t *)pixels)
                ? 0
                : 1;
            break;
        }
        int count = shadow_pixel_count(pixels, frame);
        if (count < review_min)
            review_min = count;
        if (!count) {
            printf("shadow missing: case=%d sample=%d time=%.2f\n", surface, sample,
                boat_tick_seconds(e.tick));
            if (!review_missing && screenshot)
                (void)boat_image_write_png_rgba(screenshot, WIDTH, HEIGHT, (const uint8_t *)pixels);
            ++review_missing;
        }
    }
    if (shadow_review) {
        printf("shadow review: %d/256 missing, minimum %d visible pixels\n", review_missing,
            review_min);
        result = result || review_missing ? 1 : 0;
    }
    renderer3d_destroy(&cpu);
    waterfront_scenery_destroy(&harbour.scenery);
    waterfront_harbor_models_destroy(&harbour.harbor);
    boat_water_mesh_cache_destroy(&harbour.water);
    boat_world_resources_destroy(&resources);
    boat_scenery_unload();
    return result;
}
