#include "render/boat_archipelago_view.h"
#include "render/boat_figure.h"
#include "render/boat_flag.h"

#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_service.h"
#include "render/saltvik_home.h"
#include "scenery/boat_scenery.h"
#include "scenery/building_windows.h"

#include <math.h>
#include <string.h>

static const BoatColor gold_color = { 255, 203, 0, 255 };

double boat_archipelago_hour(double time)
{
    return BOAT_START_HOUR + time * (24.0 / BOAT_DAY_SECONDS);
}

BoatViewProps boat_archipelago_lighting(double time)
{
    return (BoatViewProps) { .lighting_cycle = isfinite(time),
        .lighting_hours = boat_archipelago_hour(time),
        .lighting_cycle_seconds = BOAT_DAY_SECONDS };
}

static float ease(float t, float begin, float end);

float boat_archipelago_night_quiet(const WaterfrontLighting *lighting)
{
    if (!lighting)
        return 0.0f;
    if (lighting->window_clock) {
        const float h = (float)lighting->window_minute / 60.0f;
        if (h >= 21.5f || h < 4.5f)
            return 1.0f;
        if (h >= 20.0f)
            return ease(h, 20.0f, 21.5f);
        if (h < 6.0f)
            return 1.0f - ease(h, 4.5f, 6.0f);
        return 0.0f;
    }
    if (lighting->window_light >= 0.75f || lighting->phase >= 0.75f)
        return 0.5f;
    return 0.0f;
}

static void part(WaterfrontSceneFrame *frame, BoatVec3 origin, float heading, BoatVec3 offset,
    BoatVec3 size, BoatColor color, float swing)
{
    boat_figure_part(frame, origin, heading, offset, size, color, swing);
}

static BoatArchipelagoResidentPose walk_pose(
    const BoatVec3 *points, unsigned count, float progress, bool returning)
{
    BoatArchipelagoResidentPose pose = { .walking = true };
    float length = 0;
    for (unsigned i = 1; i < count; ++i)
        length += boat_vec3_dist(points[i - 1], points[i]);
    float remaining = progress * length;
    for (unsigned i = 1; i < count; ++i) {
        BoatVec3 a = points[i - 1], b = points[i];
        float segment = boat_vec3_dist(a, b);
        if (remaining > segment && i + 1 < count) {
            remaining -= segment;
            continue;
        }
        pose.position
            = boat_vec3_lerp(a, b, segment > 0 ? boat_clamp(remaining / segment, 0, 1) : 0);
        pose.heading = atan2f(b.x - a.x, -(b.z - a.z)) + (returning ? BOAT_PI : 0);
        break;
    }
    return pose;
}

BoatArchipelagoResidentPose boat_archipelago_resident_pose(
    const BoatArchipelagoResident *r, double time)
{
    const BoatVec3 ends[] = { r->start, r->end };
    const BoatVec3 *points = r->point_count ? r->points : ends;
    unsigned count = r->point_count ? r->point_count : 2;
    BoatArchipelagoResidentPose pose = { .position = points[0] };
    if (!isfinite(time) || count < 2 || count > 24 || r->period <= 2 * r->pause)
        return pose;
    double clock = fmod(time + r->phase, r->period);
    if (clock < 0)
        clock += r->period;
    float walk = (r->period - 2 * r->pause) / 2;
    bool returning = clock >= 2 * r->pause + walk;
    float progress;
    if (clock < r->pause)
        progress = 0;
    else if (clock < r->pause + walk) {
        progress = (clock - r->pause) / walk;
        pose.walking = true;
    } else if (!returning)
        progress = 1;
    else {
        progress = 1 - (clock - 2 * r->pause - walk) / walk;
        pose.walking = true;
    }
    bool walking = pose.walking;
    pose = walk_pose(points, count, progress, returning);
    pose.walking = walking;
    return pose;
}

// Two baked tie lines from the hull's deck to the jetty bollards of berth index BERTH.
static void tie_hull(const BoatGeneratedWorld *world, WaterfrontSceneFrame *frame, unsigned berth,
    Transform3D pose, const BoatModelSpec *spec, float heading)
{
    const BoatVec3 *ties = berth < world->mooring_count ? world->moorings[berth] : NULL;
    for (int end = 0; ties && end < 2; ++end) {
        BoatVec3 tie = ties[end];
        BoatVec3 local
            = boat_vec3_transform(boat_vec3_sub(tie, pose.position), boat_mat4_rotate_y(-heading));
        BoatVec3 attachment = boat_model_point(pose,
            (BoatVec3) { copysignf(spec->beam * .4f, local.x), spec->freeboard,
                (end ? -.3f : .3f) * spec->length });
        BoatVec3 delta = boat_vec3_sub(tie, attachment);
        float length = boat_vec3_len(delta);
        frame->harbor.lines[frame->harbor.line_count++]
            = (Transform3D) { .position = boat_vec3_lerp(attachment, tie, .5f),
                  .rotation = { -asinf(delta.y / length), atan2f(delta.x, delta.z), 0 },
                  .scale = { .045f, .045f, length } };
    }
}

// The skiff and its landing share the resident figure. REACH raises the hands.
static BoatVec3 person(WaterfrontSceneFrame *frame, BoatVec3 position, float heading, float stride,
    BoatColor coat, float reach, bool seated)
{
    const BoatFigure figure = boat_figure_plain(coat);
    return boat_figure_draw(frame, &figure, position, heading,
        (BoatFigurePose) { .stride = stride, .reach = reach, .seated = seated });
}

static float ease(float t, float begin, float end)
{
    float u = boat_clamp((t - begin) / (end - begin), 0, 1);
    return u * u * (3 - 2 * u);
}

// A beam's long axis is local Z. Transform3D applies pitch after yaw.
static void beam(WaterfrontSceneFrame *frame, BoatVec3 a, BoatVec3 b, float width, BoatColor color)
{
    BoatVec3 d = boat_vec3_sub(b, a);
    float length = boat_vec3_len(d);
    if (length > .01f)
        part(frame, boat_vec3_lerp(a, b, .5f), atan2f(d.x, hypotf(d.y, d.z)), (BoatVec3) { 0 },
            (BoatVec3) { width, width, length }, color, atan2f(-d.y, d.z));
}

static BoatVec3 cast_line(
    WaterfrontSceneFrame *frame, BoatVec3 hand, float heading, float cast, float lift, float haul)
{
    BoatVec3 tip = boat_vec3_add(hand,
        boat_vec3_transform((BoatVec3) { 0, cast * (.48f + lift), cast * (2.65f - .5f * lift) },
            boat_mat4_rotate_y(heading)));
    BoatVec3 hook = { tip.x, boat_lerp(.08f * lift, tip.y - .48f, haul), tip.z };
    hook = boat_vec3_lerp(hand, hook, cast);
    beam(frame, hand, tip, .095f, (BoatColor) { 234, 162, 68, 255 });
    beam(frame, tip, hook, .046f, (BoatColor) { 244, 241, 210, 255 });
    part(frame, hook, 0, (BoatVec3) { 0 }, boat_vec3_scale((BoatVec3) { .22f, .32f, .22f }, cast),
        (BoatColor) { 255, 67, 24, 255 }, 0);
    return hook;
}

// Finger and rack coordinates from tools/saltvik.py relative to saltvik_landing.
// Renderer X is reflected, so the finger goes along local -X and the wharf along +Z.
static BoatVec3 landing(const BoatSceneBerth *berth, float u, float v, float height)
{
    BoatVec3 local = { -u, 1.6f + height, v };
    return boat_vec3_add((BoatVec3) { -berth->x, 0, berth->z },
        boat_vec3_transform(local, boat_mat4_rotate_y(berth->heading)));
}

// Look ahead just far enough for the walk to collect, the handoff and the reach
// up to the rail. Only the current snapshot supplies fish. Previewing a copy keeps
// the poses seekable without predicting decisions from another set of rules.
typedef struct {
    float age;
    unsigned quantity, awaiting;
} WorkCue;

static WorkCue cue(const Saltvik *preview, uint64_t tick, SaltvikAction action, float lead)
{
    for (unsigned i = saltvik_snapshot(preview)->count; i > 0; --i) {
        const SaltvikEvent *event = saltvik_event(preview, i - 1);
        if (event->action != action)
            continue;
        double age = boat_tick_seconds(tick) - boat_tick_seconds(event->tick);
        if (age >= -lead)
            return (WorkCue) { age, event->quantity, event->before.landing };
    }
    return (WorkCue) { .age = 60 };
}

// A complete box can pass straight to the worker. Split loads and older
// deliveries go through the stack on the pier, even on a shared tick.
static bool direct_handoff(WorkCue land, WorkCue carry)
{
    return !land.awaiting && land.age == carry.age && land.quantity == carry.quantity;
}

static void fish_box(WaterfrontSceneFrame *frame, BoatVec3 p, float angle, float height)
{
    part(frame, p, angle, (BoatVec3) { 0 }, (BoatVec3) { .87f, .48f * height, .61f },
        (BoatColor) { 11, 156, 207, 255 }, 0);
    part(frame, p, angle, (BoatVec3) { 0, .2f * height, 0 },
        (BoatVec3) { .92f, .1f * height, .66f }, (BoatColor) { 116, 233, 240, 255 }, 0);
}

static BoatVec3 in_box(BoatVec3 box, float angle, unsigned slot)
{
    return boat_vec3_add(box,
        boat_vec3_transform(
            (BoatVec3) { ((float)slot - 1) * .26f, .34f, 0 }, boat_mat4_rotate_y(angle)));
}

static void fish(WaterfrontSceneFrame *frame, BoatVec3 p, float angle, float flat, bool dry)
{
    float pitch = -BOAT_PI / 2 * flat;
    BoatVec3 end = boat_vec3_transform(
        (BoatVec3) { 0, .28f * cosf(pitch), .28f * sinf(pitch) }, boat_mat4_rotate_y(angle));
    beam(frame, boat_vec3_sub(p, end), boat_vec3_add(p, end), .24f,
        dry ? (BoatColor) { 237, 139, 43, 255 } : (BoatColor) { 221, 246, 250, 255 });
    part(frame, boat_vec3_add(p, end), angle, (BoatVec3) { 0 }, (BoatVec3) { .25f, .14f, .14f },
        dry ? (BoatColor) { 118, 54, 28, 255 } : (BoatColor) { 64, 112, 137, 255 }, 0);
}

// A circular queue keeps other fish in place as the oldest dry batch leaves.
// Six per rail leaves room for the largest inspection setting.
static BoatVec3 rail(const BoatSceneBerth *berth, const SaltvikSnapshot *v, unsigned i)
{
    unsigned slot = (v->stock.collected + i) % v->config.rack;
    float x = v->config.rack <= 4 ? 10.63f + slot * .48f : 10.44f + (slot % 6) * .36f;
    return landing(berth, x, slot < 6 ? 17.25f : 17.82f, slot < 6 ? 1.24f : 2.49f);
}

static BoatVec3 landing_box(const BoatSceneBerth *berth, unsigned index)
{
    unsigned box = index / SALTVIK_BOX;
    return landing(berth, 3.4f + (box % 2), -1.05f, .25f + .5f * (box / 2));
}

static void dock_work(WaterfrontSceneFrame *frame, const BoatSceneBerth *berth,
    const SaltvikSnapshot *v, const Saltvik *preview)
{
    SaltvikStock stock = v->stock;
    WorkCue carry = cue(preview, v->tick, SALTVIK_CARRY, 1.6f);
    WorkCue collect = cue(preview, v->tick, SALTVIK_COLLECT, 16.5f);
    WorkCue hang = cue(preview, v->tick, SALTVIK_HANG, 1);
    bool gathering = collect.age < 20;
    float t = carry.age;
    float walk = boat_clamp(t - 1.2f, 0, 17) - boat_clamp(t - 26.2f, 0, 17);
    float turn = 1 - 2 * ease(t, .2f, 1.2f) + 2 * ease(t, 25.2f, 26.2f);
    float reach = ease(t, -1.6f, -.4f) - ease(t, 19.2f, 20.2f);
    if (hang.age < 0)
        reach += 1 - cosf(2 * BOAT_PI * hang.age);
    if (gathering) {
        // Leave after the previous walk ends. Reach the rack just before the
        // collection tick and return with the closed box.
        float c = collect.age;
        walk = 17 * boat_clamp((c + 15.5f) / 15, 0, 1) - boat_clamp(c - 2, 0, 17);
        turn = 1 - 2 * ease(c, -16.5f, -15.5f) + 2 * ease(c, 1, 2);
        reach = 2 * ease(c, -.5f, 0) - ease(c, 0, 1) - ease(c, 19, 20);
    }
    float along = boat_clamp(walk / 6, 0, 1), across = boat_clamp((walk - 6) / 11, 0, 1);
    BoatVec3 worker = landing(berth, 3.2f + 8.7f * along - .52f * across, 16 * across, 0);
    float direction = berth->heading + BOAT_PI / 2 * (turn + ease(walk, 5.5f, 6.5f));
    float stride = walk > 0 && walk < 17 ? .34f * sinf(2 * BOAT_PI * walk) : 0;
    person(frame, worker, direction, stride, gold_color, reach, false);
    part(frame, worker, direction, (BoatVec3) { 0, 1.74f, 0 }, (BoatVec3) { .38f, .19f, .38f },
        (BoatColor) { 29, 52, 72, 255 }, 0);

    for (unsigned i = 0; i < stock.landing; ++i) {
        BoatVec3 p = landing_box(berth, i);
        if (i % SALTVIK_BOX == 0)
            fish_box(frame, p, berth->heading, 1);
        fish(frame, in_box(p, berth->heading, i % SALTVIK_BOX), berth->heading, 1, false);
    }
    unsigned filled = stock.drying + stock.dry;
    for (unsigned i = 0; i < filled; ++i)
        fish(frame, rail(berth, v, i), berth->heading, 0, i < stock.dry);

    BoatVec3 stack = landing(berth, 11.38f, 16.8f, .27f);
    part(frame, stack, berth->heading, (BoatVec3) { 0 }, (BoatVec3) { .94f, .54f, .68f },
        (BoatColor) { 11, 156, 207, 255 }, 0);
    BoatVec3 held = boat_vec3_add(
        worker, boat_vec3_transform((BoatVec3) { 0, .97f, .53f }, boat_mat4_rotate_y(direction)));
    if (gathering && collect.age >= 0) {
        fish_box(frame, held, direction, 1 - ease(collect.age, 19, 20));
    } else if (t >= 0 && t < 25.2f) {
        float height = 1 - ease(t, 24.2f, 25.2f);
        stack.y += .50f * height;
        // An early return leaves the box on the pier until the worker picks it up.
        BoatVec3 crate = boat_vec3_lerp(held, stack, ease(t, 18.2f, 19.2f));
        if (t < 1 && !direct_handoff(cue(preview, v->tick, SALTVIK_LAND, 0), carry))
            crate = boat_vec3_lerp(landing_box(berth, 0), held, ease(t, 0, 1));
        float angle = direction - BOAT_PI;
        fish_box(frame, crate, angle, height);
        for (unsigned i = 0; i < stock.carried; ++i) {
            BoatVec3 p = in_box(crate, angle, carry.quantity - stock.carried + i);
            float lift = i == 0 && hang.age < 0 ? ease(hang.age, -1, 0) : 0;
            p = boat_vec3_lerp(p, rail(berth, v, filled), lift);
            p.y += 1.3f * lift * (1 - lift);
            fish(frame, p, angle, 1 - lift, false);
        }
    }
}

typedef struct {
    float cast, lift, pull, packed;
    unsigned quantity;
} FishingPose;

// Work only during the resolved stop. The preview includes both hauls even on
// the longest stop. Stow the first catch before casting again.
static FishingPose fishing_pose(const SaltvikSnapshot *v, const Saltvik *preview, SaltvikTrip trip)
{
    if (!v->trip.ground || v->trip.ground != trip.ground)
        return (FishingPose) { 0 };
    uint64_t start = SALTVIK_DEPART + (v->slots - 1) * SALTVIK_PERIOD;
    start += trip.ground == SALTVIK_NEAR ? SALTVIK_NEAR_ARC : SALTVIK_FAR_ARC;
    uint64_t end = start + trip.dwell_ticks;
    if (v->tick < start || v->tick >= end)
        return (FishingPose) { 0 };
    for (unsigned i = 0; i < saltvik_snapshot(preview)->count; ++i) {
        const SaltvikEvent *haul = saltvik_event(preview, i);
        if (haul->action != SALTVIK_HAUL || haul->tick < start || haul->tick >= end)
            continue;
        uint64_t packed = haul->tick + 3 * BOAT_TICK_HZ / 2;
        if (v->tick >= packed) {
            start = packed;
            continue;
        }
        float elapsed = boat_tick_seconds(v->tick - start);
        float duration = boat_tick_seconds(haul->tick - start);
        float age = elapsed - duration;
        float cast = ease(elapsed, 0, fminf(1.4f, duration * .45f)) - ease(age, .55f, 1.5f);
        float pull = ease(age, -fminf(1.6f, duration * .5f), 0);
        return (FishingPose) { .cast = cast,
            .lift = boat_lerp(.5f + .5f * sinf(3 * elapsed), 1, pull),
            .pull = pull,
            .packed = age / 1.5f,
            .quantity = v->tick >= haul->tick ? haul->quantity : 0 };
    }
    return (FishingPose) { 0 };
}

static void fisher_hat(WaterfrontSceneFrame *frame, BoatVec3 sailor, float facing)
{
    part(frame, sailor, facing, (BoatVec3) { 0, 1.76f, .04f }, (BoatVec3) { .41f, .16f, .5f },
        gold_color, 0);
}

static const BoatColor fisher_coat = { 238, 66, 27, 255 };

static void night_walk(WaterfrontSceneFrame *frame, const BoatSceneBerth *berth,
    const WaterfrontServiceHull *hull, Transform3D pose, SaltvikRoutine routine)
{
    // One end of the boarding planks rides the gunwale, the other rests on the finger.
    BoatVec3 rail = boat_model_point(
        pose, (BoatVec3) { -.46f * hull->spec.beam, hull->spec.freeboard, .85f });
    BoatVec3 start = saltvik_home_walk[0];
    BoatVec3 pier = landing(berth, start.x, start.z, start.y);
    for (int i = -1; i <= 1; ++i) {
        BoatVec3 offset = boat_vec3_transform(
            (BoatVec3) { 0, -.09f, i * .18f }, boat_mat4_rotate_y(berth->heading));
        beam(frame, boat_vec3_add(rail, offset), boat_vec3_add(pier, offset), .18f,
            (BoatColor) { 145, 105, 68, 255 });
    }
    if (routine.window_lit) {
        BoatVec3 w = saltvik_home_window;
        for (int side = -1; side <= 1; side += 2) {
            int pane = frame->scenery_count;
            part(frame, landing(berth, w.x - .015f, w.z + side * .30f, w.y), berth->heading,
                (BoatVec3) { 0 }, (BoatVec3) { .02f, 1.22f, .46f },
                (BoatColor) { 255, 202, 97, 255 }, 0);
            if (frame->scenery_count > pane)
                frame->scenery[pane].emissive = true;
        }
    }
    if (routine.phase == SALTVIK_INDOORS)
        return;

    bool back = routine.phase == SALTVIK_WALK_BACK;
    float t = routine.progress;
    BoatVec3 feet;
    float heading;
    // Keep the walk along the quay independent of waves once off the ramp.
    if (t < .125f) {
        BoatVec3 deck = boat_model_point(pose, (BoatVec3) { 0, .62f * hull->spec.freeboard, .42f });
        BoatVec3 a = t < .05f ? deck : rail, b = t < .05f ? rail : pier;
        feet = boat_vec3_lerp(a, b, t < .05f ? t / .05f : (t - .05f) / .075f);
        heading = atan2f(b.x - a.x, b.z - a.z) + (back ? BOAT_PI : 0);
    } else {
        BoatArchipelagoResidentPose walk = walk_pose(saltvik_home_walk,
            sizeof(saltvik_home_walk) / sizeof(*saltvik_home_walk), (t - .125f) / .875f, back);
        feet = landing(berth, walk.position.x, walk.position.z, walk.position.y);
        heading = berth->heading + walk.heading + BOAT_PI;
    }
    person(frame, feet, heading, .45f * sinf(42 * BOAT_PI * t), fisher_coat, 0, false);
    fisher_hat(frame, feet, heading);
}

static void saltvik_work(const BoatSceneDefinition *life, const WaterfrontServiceHull *hull,
    Transform3D pose, const Saltvik *sim, BoatVec3 player, WaterfrontSceneFrame *frame)
{
    const BoatSceneService *s = &life->services[hull->service];
    const BoatSceneBerth *berth = boat_scene_find_berth(life, s->berth);
    if (!berth || boat_vec3_dist_sqr(landing(berth, 0, 0, 0), player) > 600 * 600)
        return;
    const SaltvikSnapshot *v = saltvik_snapshot(sim);
    uint64_t tick = v->tick;
    Saltvik preview = *sim;
    if (tick <= UINT64_MAX - 17 * BOAT_TICK_HZ)
        saltvik_advance(&preview, tick + 17 * BOAT_TICK_HZ, NULL, NULL);
    dock_work(frame, berth, v, &preview);
    FishingPose work = { 0 };
    if (hull->owner == BOAT_OWNER_TRAVELLING && v->slots)
        work = fishing_pose(v, &preview, life->saltvik.slots[v->slots - 1]);
    float cast = work.cast, lift = work.lift;
    WorkCue land = cue(&preview, tick, SALTVIK_LAND, 2.8f);
    unsigned light = saltvik_daylight_ticks(tick);
    // Lower the arms before dusk even after the last near trip.
    float pass = ease(land.age, -2.8f, -2) - ease(land.age, -.4f, 1.2f);
    pass *= ease(boat_tick_seconds(light), 0, .45f);
    bool seated = v->slots == SALTVIK_TRIPS && !v->trip.ground && !v->stock.hold && !pass;
    float turn = ease(land.age, -1.7f, -.9f);
    float facing = hull->heading + BOAT_PI + BOAT_PI / 2 * (cast + pass * (2 - turn));
    float floor = hull->spec.freeboard * .62f;
    BoatVec3 sailor = boat_model_point(
        pose, (BoatVec3) { -.3f * turn * pass, floor - (seated ? .37f : 0), .42f + .2f * pass });
    SaltvikRoutine routine = saltvik_routine(tick);
    BoatVec3 hand = sailor;
    if (routine.phase == SALTVIK_ABOARD) {
        hand = person(frame, sailor, facing, 0, fisher_coat,
            seated ? .8f : cast * (1 + lift) + pass * (1 + ease(land.age, -1.8f, -.8f)), seated);
        fisher_hat(frame, sailor, facing);
    } else
        night_walk(frame, berth, hull, pose, routine);
    BoatVec3 hook = cast > 0 ? cast_line(frame, hand, facing, cast, lift, work.pull) : hand;

    // When the landing has limited space only the accepted part leaves the stern.
    BoatVec3 bench = boat_model_point(pose, (BoatVec3) { 0, floor + .60f, 1.27f });
    unsigned offer = light && land.age > -2 && land.age < 0 ? land.quantity : 0;
    unsigned kept = v->stock.hold - offer;
    if (kept)
        fish_box(frame, bench, hull->heading, 1);
    for (unsigned i = 0; i < kept; ++i) {
        BoatVec3 p = in_box(bench, hull->heading, i);
        float pack = 1;
        if (i + work.quantity >= kept) {
            unsigned n = i + work.quantity - kept;
            pack = ease(work.packed, .16f + .1f * n, .76f + .12f * n);
            BoatVec3 line = hook;
            line.y -= .35f + .72f * n;
            p = boat_vec3_lerp(line, p, pack);
        }
        fish(frame, p, hull->heading, pack, false);
    }
    if (offer) {
        bool direct = direct_handoff(land, cue(&preview, tick, SALTVIK_CARRY, 2.8f));
        BoatVec3 target
            = direct ? landing(berth, 2.67f, 0, .97f) : landing_box(berth, v->stock.landing);
        BoatVec3 lifted = boat_vec3_add(
            sailor, boat_vec3_transform((BoatVec3) { 0, 1.34f, .55f }, boat_mat4_rotate_y(facing)));
        float pick = ease(land.age, -2, -.9f);
        float toss = ease(land.age, direct ? -.9f : -1.2f, 0);
        BoatVec3 crate = boat_vec3_lerp(boat_vec3_lerp(bench, lifted, pick), target, toss);
        crate.y += 1.55f * toss * (1 - toss);
        float angle = hull->heading - BOAT_PI / 2 * turn * (direct ? 1 : 1 - toss);
        fish_box(frame, crate, angle, 1);
        for (unsigned i = 0; i < offer; ++i) {
            BoatVec3 p
                = boat_vec3_lerp(in_box(crate, angle, kept + i), in_box(crate, angle, i), pick);
            fish(frame, p, angle, 1, false);
        }
    }
}

// --- what the wind moves ---------------------------------------------------------------------

static const BoatVec3 wind = { .78f, 0, .62f }; // The way it blows, renderer X/Z.

// Metres per second, along the unit vector above. A light breeze: a flag points the way that its
// boat goes only while the wind from behind is the faster, and the dinghy does 4.6 m/s at most.
#define DAY_WIND 2.0f
#define NIGHT_WIND .25f // The villages lie in shelter.

BoatVec3 boat_archipelago_breeze(const BoatWorldDefinition *location, double hour)
{
    if (!location || !location->mapped || !boat_generated_world(location->map) || !isfinite(hour))
        return (BoatVec3) { 0 };
    float h = (float)fmod(hour, 24);
    h += h < 0 ? 24 : 0;
    const float day = ease(h, 5, 8) * (1 - ease(h, 18, 21));
    return boat_vec3_scale(wind, boat_lerp(NIGHT_WIND, DAY_WIND, day));
}

// How hard it blows in FRAME, from 0 to 1 for the wind of the day.
static float blowing(const WaterfrontSceneFrame *frame)
{
    return boat_clamp(boat_vec3_len(frame->breeze) / DAY_WIND, 0, 1);
}

static bool near(BoatVec3 p, BoatVec3 player, float range)
{
    float dx = p.x - player.x, dz = p.z - player.z;
    return dx * dx + dz * dz < range * range;
}

// Fat puffs that rise, drift and shrink away.
static void smoke(WaterfrontSceneFrame *frame, const BoatVillageProp *p, double time)
{
    enum { PUFFS = 5 };
    const float life = 6.5f, size = p->size;
    float clock = (float)fmod(time + p->seed % 97 * .31, life) / life;
    const float lean = 3.6f * blowing(frame);
    for (int i = 0; i < PUFFS; ++i) {
        float age = fmodf(clock + (float)i / PUFFS, 1), drift = lean * age * age * size;
        float wobble = sinf(age * 7 + (float)(p->seed % 13)) * .25f * size;
        BoatVec3 at = { p->position.x + wind.x * drift + wind.z * wobble,
            p->position.y + 4.6f * age * sqrtf(size),
            p->position.z + wind.z * drift - wind.x * wobble };
        float wide = size * (.4f + 1.15f * age) * (1 - ease(age, .72f, 1));
        if (wide > .05f)
            part(frame, at, p->seed % 7 * .4f + age, (BoatVec3) { 0 },
                (BoatVec3) { wide, wide * .85f, wide }, i % 2 ? p->second : p->color, 0);
    }
}

// A Nordic cross, made of upright pieces of cloth that swing more towards the free end, each lower
// than the one before when there is little wind. With an edge to the cross its proportions are
// Norway's, and otherwise those of the boat's own flag.
void boat_archipelago_flag(WaterfrontSceneFrame *frame, BoatVec3 top, float size,
    const BoatColor colors[BOAT_CAST_FLAG_COLORS], uint32_t seed, double time)
{
    enum { FIELD, EDGE, CROSS, BANDS = 5 };
    static const struct {
        float length;
        int color; // Of the whole height, but for the bands that cross it.
    } plain[]
        = { { 2.5f / 16, FIELD }, { 2.5f / 16, FIELD }, { 2 / 16.f, CROSS }, { 2.25f / 16, FIELD },
              { 2.25f / 16, FIELD }, { 2.25f / 16, FIELD }, { 2.25f / 16, FIELD } },
        edged[] = { { 3 / 22.f, FIELD }, { 3 / 22.f, FIELD }, { 1 / 22.f, EDGE },
            { 2 / 22.f, CROSS }, { 1 / 22.f, EDGE }, { 3 / 22.f, FIELD }, { 3 / 22.f, FIELD },
            { 3 / 22.f, FIELD }, { 3 / 22.f, FIELD } };
    const bool edge = memcmp(&colors[FIELD], &colors[EDGE], sizeof(*colors)) != 0;
    const float cross = edge ? .125f : .2f, rim = edge ? .0625f : 0;
    const float tall = size * (edge ? 16 / 22.f : .625f);
    if (!isfinite(time))
        return;
    float clock = (float)fmod(time + seed % 31, 200 * BOAT_PI);
    const BoatVec3 air = boat_vec3_add(boat_flag_wind(top, time), frame->breeze);
    const float speed = hypotf(air.x, air.z), downwind = atan2f(air.x, air.z);
    // The droop that the cloth of boat_flag settles at in a steady wind of this speed.
    const float still = fmaxf(speed, .1f);
    const float droop = atanf(1.85f / still + 1.5f / (still * still * still)), reach = cosf(droop),
                fall = sinf(droop);
    const float flap = boat_clamp(speed / 9, .1f, 1), slack = 1 - reach;
    float out = 0;
    BoatVec3 at = top;
    at.y -= tall / 2;
    const int pieces = edge ? sizeof(edged) / sizeof(edged[0]) : sizeof(plain) / sizeof(plain[0]);
    for (int i = 0; i < pieces; ++i) {
        const float share = edge ? edged[i].length : plain[i].length, length = share * size;
        const int color = edge ? edged[i].color : plain[i].color;
        // Cloth that hangs lies in folds.
        float yaw = downwind + sinf(clock * 5 - out * 5.2f) * (.14f + .56f * out) * flap
            + sinf(out * 14 + .6f * sinf(clock * .7f)) * slack;
        const float along = length * reach;
        const float wide = fmaxf(along + .02f * size, .25f * size * slack); // A fold's.
        BoatVec3 step = { sinf(yaw) * along, -length * fall, cosf(yaw) * along };
        BoatVec3 middle = boat_vec3_add(at, boat_vec3_scale(step, .5f));
        // Down the piece: its own colour, the edge, the cross, the edge and its own colour again.
        const float outer = .5f - cross / 2 - rim;
        const float heights[BANDS] = { outer, rim, cross, rim, outer };
        const int bands[BANDS] = { color, EDGE, CROSS, EDGE, color };
        float from = -.5f;
        for (int b = 0; b < BANDS;) {
            const int painted = bands[b];
            float height = 0;
            for (; b < BANDS && (bands[b] == painted || heights[b] == 0); ++b)
                height += heights[b];
            part(frame, middle, yaw, (BoatVec3) { 0, tall * (from + height / 2), 0 },
                (BoatVec3) { .07f, tall * height, wide }, colors[painted], 0);
            from += height;
        }
        at = boat_vec3_add(at, step);
        out += share;
    }
}

// The village's own two colours, unless the cast has others for this spot.
static void flag(
    WaterfrontSceneFrame *frame, const BoatVillageProp *p, const BoatCastView *cast, double time)
{
    const BoatColor own[BOAT_CAST_FLAG_COLORS] = { p->color, p->color, p->second };
    const BoatColor *colors = own;
    for (unsigned i = 0; cast && cast->cast && i < cast->cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->cast->flags[i];
        if (cast->flags >> i & 1
            && hypotf(p->position.x + f->spot.x, p->position.z - f->spot.z) < f->reach)
            colors = f->colors;
    }
    boat_archipelago_flag(frame, p->position, p->size, colors, p->seed, time);
}

// Shirts, sheets and one pair of long johns, kicking.
static void washing(WaterfrontSceneFrame *frame, const BoatVillageProp *p, double time)
{
    static const BoatColor cloth[] = { { 250, 246, 232, 255 }, { 96, 160, 206, 255 },
        { 250, 204, 84, 255 }, { 236, 132, 120, 255 }, { 134, 184, 120, 255 } };
    enum { ITEMS = 5 };
    float clock = (float)fmod(time + p->seed % 53, 200 * BOAT_PI);
    const float blows = blowing(frame);
    BoatVec3 along = { sinf(p->heading), 0, cosf(p->heading) };
    part(frame, boat_vec3_add(p->position, boat_vec3_scale(along, p->size / 2)), p->heading,
        (BoatVec3) { 0 }, (BoatVec3) { .05f, .05f, p->size }, p->color, 0);
    for (int i = 0; i < ITEMS; ++i) {
        // Cloth hangs across the line, so its swing is about the line's own direction.
        float swing = blows * (.22f + .3f * sinf(clock * 2.6f + i * .9f)),
              yaw = p->heading + BOAT_PI / 2;
        BoatVec3 peg = boat_vec3_add(
            p->position, boat_vec3_scale(along, p->size * (.12f + .19f * (float)i)));
        const bool johns = i == (int)(p->seed % ITEMS);
        const float tall = johns ? .5f : .8f + .25f * (float)((p->seed + (unsigned)i) % 3);
        const BoatColor color = johns ? p->second : cloth[(p->seed / 5 + (unsigned)i) % 5];
        BoatVec3 hang = { 0, -tall / 2 * cosf(swing), -tall / 2 * sinf(swing) };
        part(frame, peg, yaw, hang, (BoatVec3) { .78f, tall, .06f }, color, swing);
        for (int leg = -1; leg <= 1 && johns; leg += 2) {
            float kick = swing * 1.3f + blows * leg * .25f * sinf(clock * 4 + i);
            BoatVec3 hip = { leg * .22f, -tall * cosf(swing), -tall * sinf(swing) };
            part(frame, peg, yaw,
                boat_vec3_add(hip, (BoatVec3) { 0, -.4f * cosf(kick), -.4f * sinf(kick) }),
                (BoatVec3) { .28f, .85f, .07f }, color, kick);
        }
    }
}

static void village_props(const BoatGeneratedWorld *world, double time, BoatVec3 player,
    const BoatCastView *cast, float quiet, WaterfrontSceneFrame *frame)
{
    static const float ranges[BOAT_PROP_KINDS] = { 420, 300, 180 };
    if (!isfinite(time))
        return;
    for (size_t i = 0; world->props && i < world->prop_count; ++i) {
        const BoatVillageProp *p = &world->props[i];
        if (p->kind >= BOAT_PROP_KINDS || !near(p->position, player, ranges[p->kind]))
            continue;
        if (p->kind == BOAT_PROP_SMOKE)
            smoke(frame, p, time);
        else if (p->kind == BOAT_PROP_FLAG)
            flag(frame, p, cast, time);
        else if (quiet < 0.35f) // Washing lines are brought indoors for the night.
            washing(frame, p, time);
    }
}

// How much a boat that passes at SPEED, DISTANCE away, makes people look up: 0 to 1. Those who
// know it (REGARD from 0 to 1) see it from twice as far, and do not wait for it to hurry.
static float interest(float distance, float speed, float regard)
{
    return ease(110 * (1 + regard) - distance, 0, 45)
        * ease(speed, boat_lerp(1.5f, .8f, regard), boat_lerp(6, 2.5f, regard));
}

// As boat_calls counts them: people belong to the nearest place, within 350 m.
static float regard_at(BoatStandings standings, BoatVec3 home)
{
    float least = 350, regard = 0;
    for (size_t i = 0; i < standings.count; ++i) {
        const BoatPlaceStanding *p = &standings.places[i];
        const float away = hypotf(home.x - p->position.x, home.z - p->position.y);
        if (away < least) {
            least = away;
            regard = (float)p->regard / BOAT_PLACE_REGARD;
        }
    }
    return boat_clamp(regard, 0, 1);
}

static void residents(const BoatGeneratedWorld *world, double time, BoatVec3 player,
    BoatVec3 velocity, BoatStandings standings, float quiet, WaterfrontSceneFrame *frame)
{
    const float speed = hypotf(velocity.x, velocity.z);
    for (size_t i = 0; world->residents && i < world->resident_count; ++i) {
        if (quiet > 0.0f) {
            if (quiet >= 0.95f)
                continue;
            const float stay = (float)(((uint32_t)(i + 1) * 2654435761u) >> 24) / 256.0f;
            if (stay < quiet)
                continue;
        }
        const BoatArchipelagoResident *r = &world->residents[i];
        BoatArchipelagoResidentPose pose = boat_archipelago_resident_pose(r, time);
        BoatVec3 position = pose.position;
        position.x = -position.x;
        if (!near(position, player, 600))
            continue;
        float heading = pose.heading + BOAT_PI; // Their faces are where a boat has its stern.
        float stride = pose.walking ? (float)sin(remainder(time, 120) * 5 + i) * .32f : 0;
        float clock = isfinite(time) ? (float)remainder(time, 40 * BOAT_PI) + (float)i * 1.7f : 0;
        float dx = player.x - position.x, dz = player.z - position.z;
        const float regard = regard_at(standings, r->start);
        float look = interest(hypotf(dx, dz), speed, regard);
        if (!pose.walking) // Turn to the boat, the short way round.
            heading += look * remainderf(atan2f(dx, dz) - heading, 2 * BOAT_PI);
        // A boat at full speed has them hopping on the spot, and a friend's at half of that.
        float hop = pose.walking
            ? 0
            : look * ease(speed, boat_lerp(11, 5, regard), boat_lerp(17, 9, regard));
        position.y += hop * .42f * fabsf(sinf(clock * 5));
        float wave = r->carry ? 0 : look * (2.65f + .4f * sinf(clock * 9));
        const BoatFigure figure = boat_figure_plain(r->coat);
        boat_figure_draw(frame, &figure, position, heading,
            (BoatFigurePose) { .stride = stride,
                .reach = r->carry ? 1 : hop * (1.6f + .4f * sinf(clock * 9)),
                .wave = wave });
        if (r->carry)
            part(frame, position, heading, (BoatVec3) { 0, 1.05f, .48f },
                (BoatVec3) { .65f, .45f, .45f }, (BoatColor) { 151, 116, 71, 255 }, 0);
    }
}

void boat_archipelago_evaluate(const BoatGeneratedWorld *world, BoatWater water, double time,
    BoatVec3 player, BoatVec3 velocity, const Saltvik *saltvik, BoatStandings standings,
    const BoatCastView *cast, WaterfrontSceneFrame *frame)
{
    const BoatSceneDefinition *life = world->life;
    // The baked piers supply static collision. Borrow only authored hull recipes and poses;
    // the Gothenburg ferry, quay and furniture do not belong to this local marina.
    frame->harbor.modules_authored = true;
    frame->harbor.omit_ferry = true;
    // Hull slots: static (non-empty) berths in order, then M4 service vessels, as the harbor frame
    // does. A vessel keeps its slot while absent so renderer models stay indexed consistently.
    const BoatSceneService *pilot
        = saltvik && saltvik_snapshot(saltvik)->tick == waterfront_service_tick(time)
        ? saltvik_service(life)
        : NULL;
    int slot = 0;
    for (unsigned i = 0; i < life->berth_count; ++i) {
        WaterfrontBerth berth = waterfront_harbor_berth_at(life, i);
        if (berth.empty)
            continue;
        BoatModelSpec spec = waterfront_harbor_berth_spec(&berth);
        frame->harbor.recipes[slot] = berth.recipe;
        frame->harbor.specs[slot] = spec;
        frame->harbor.visible[slot] = true;
        frame->harbor.boats[slot]
            = boat_water_pose(water, time, berth.position, berth.heading, spec.length, spec.beam);
        tie_hull(world, frame, i, frame->harbor.boats[slot], &spec, berth.heading);
        ++slot;
    }
    for (unsigned v = 0;
        life->services_present && v < life->vessel_count && slot < BOAT_SCENE_BERTHS; ++v, ++slot) {
        const BoatSceneVessel *vessel = &life->vessels[v];
        frame->harbor.recipes[slot] = vessel->recipe;
        frame->harbor.specs[slot] = boat_scene_vessel_resolve(vessel);
        WaterfrontServiceHull hull;
        if (!waterfront_service_hull(life, v, time, &hull)) {
            frame->harbor.boats[slot] = (Transform3D) { .scale = { 1, 1, 1 } };
            continue;
        }
        frame->harbor.visible[slot] = true;
        frame->harbor.boats[slot] = boat_water_pose(
            water, time, hull.position, hull.heading, hull.spec.length, hull.spec.beam);
        if (pilot == &life->services[hull.service])
            saltvik_work(life, &hull, frame->harbor.boats[slot], saltvik, player, frame);
        if (hull.owner == BOAT_OWNER_MOORED) {
            const BoatSceneBerth *berth = boat_scene_find_berth(life, hull.berth);
            if (berth)
                tie_hull(world, frame, (unsigned)(berth - life->berths), frame->harbor.boats[slot],
                    &hull.spec, hull.heading);
        }
    }
    frame->harbor.berth_count = slot;
    const float quiet = boat_archipelago_night_quiet(&frame->lighting);
    waterfront_traffic_evaluate_scene(life, water, time, &frame->traffic);
    waterfront_boating_gulls_scene(life, time, player, velocity, frame);
    if (quiet > 0.0f && frame->gull_count > 0) {
        const int keep = (int)lroundf((float)frame->gull_count * (1.0f - quiet));
        frame->gull_count = keep > 0 ? keep : 0;
    }
    for (int i = 0; i < frame->gull_count; ++i) {
        BoatVec3 p = frame->gulls[i][0].position;
        float lift
            = fmaxf(0, boat_generated_ground(&world->ground, (BoatVec2) { -p.x, p.z }) + 4 - p.y);
        for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part)
            frame->gulls[i][part].position.y += lift;
    }
    residents(world, time, player, velocity, standings, quiet, frame);
    village_props(world, time, player, cast, quiet, frame);
}

// Draw one crisp 3x5 block letter on the water-facing front of a visitor quay sign.
// Facing the sign from the water, viewer-left is local +X and viewer-right is local -X.
static void sign_letter(WaterfrontSceneFrame *frame, BoatVec3 origin, float heading, float center_x,
    float center_y, char ch)
{
    static const BoatColor white = { 250, 250, 246, 255 };
    const float w = 0.30f, h = 0.56f, s = 0.085f, z = 0.085f;
    const float left = center_x + w * 0.5f - s * 0.5f;
    const float right = center_x - w * 0.5f + s * 0.5f;
    const float top = center_y + h * 0.5f - s * 0.5f;
    const float bot = center_y - h * 0.5f + s * 0.5f;
    switch (ch) {
    case 'G':
        part(frame, origin, heading, (BoatVec3) { center_x, top, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, bot, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { left, center_y, z }, (BoatVec3) { s, h, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { right, center_y - h * 0.22f, z },
            (BoatVec3) { s, h * 0.56f, 0.04f }, white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x - w * 0.16f, center_y, z },
            (BoatVec3) { w * 0.55f, s, 0.04f }, white, 0);
        break;
    case 'U':
        part(frame, origin, heading, (BoatVec3) { left, center_y, z }, (BoatVec3) { s, h, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { right, center_y, z }, (BoatVec3) { s, h, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, bot, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        break;
    case 'E':
        part(frame, origin, heading, (BoatVec3) { left, center_y, z }, (BoatVec3) { s, h, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, top, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x + w * 0.06f, center_y, z },
            (BoatVec3) { w * 0.85f, s, 0.04f }, white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, bot, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        break;
    case 'S':
        part(frame, origin, heading, (BoatVec3) { center_x, top, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, center_y, z },
            (BoatVec3) { w, s, 0.04f }, white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, bot, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { left, center_y + h * 0.25f, z },
            (BoatVec3) { s, h * 0.5f, 0.04f }, white, 0);
        part(frame, origin, heading, (BoatVec3) { right, center_y - h * 0.25f, z },
            (BoatVec3) { s, h * 0.5f, 0.04f }, white, 0);
        break;
    case 'T':
        part(frame, origin, heading, (BoatVec3) { center_x, top, z }, (BoatVec3) { w, s, 0.04f },
            white, 0);
        part(frame, origin, heading, (BoatVec3) { center_x, center_y, z },
            (BoatVec3) { s, h, 0.04f }, white, 0);
        break;
    default:
        break;
    }
}

// Bow and stern lines from BOAT's cleats to the bollards of Q. HULL is beam, freeboard and length.
static void moor_lines(
    WaterfrontSceneFrame *frame, const BoatVisitorQuay *q, const Boat *boat, BoatVec3 hull)
{
    const BoatVec3 ties[2] = {
        { -q->bollards[0].x, q->bollards[0].y + 0.44f, q->bollards[0].z },
        { -q->bollards[1].x, q->bollards[1].y + 0.44f, q->bollards[1].z },
    };
    const BoatVec3 quay_mid = boat_vec3_lerp(ties[0], ties[1], 0.5f);
    const BoatVec3 centre = { -boat->position.x, boat->height, boat->position.y };
    // Determine which side of the boat (local +X or -X in boat pose) faces the quay.
    const BoatVec3 rel_q = boat_vec3_sub(quay_mid, centre);
    const BoatVec3 local_q = boat_vec3_transform(rel_q, boat_mat4_rotate_y(-boat->heading));
    const float gunwale_x = copysignf(hull.x * 0.45f, local_q.x);
    const BoatVec3 cleats[2] = {
        boat_pose_attachment(boat, (BoatVec3) { gunwale_x, hull.y, -hull.z * 0.34f }),
        boat_pose_attachment(boat, (BoatVec3) { gunwale_x, hull.y, hull.z * 0.34f }),
    };
    // Pair bow with the nearer bollard so the two ropes never cross in either mooring direction.
    const bool swap
        = boat_vec3_dist_sqr(cleats[0], ties[1]) < boat_vec3_dist_sqr(cleats[0], ties[0]);
    // One of two boats in line shares the bollard between them, clear of the other's deck.
    const int nearer
        = boat_vec3_dist_sqr(centre, ties[1]) < boat_vec3_dist_sqr(centre, ties[0]) ? 1 : 0;
    const bool shared = fabsf(local_q.z) > 2.5f;
    for (int end = 0; end < 2 && frame->harbor.line_count < WATERFRONT_HARBOR_LINES; ++end) {
        const BoatVec3 tie = ties[shared ? nearer : swap ? 1 - end : end];
        const BoatVec3 delta = boat_vec3_sub(tie, cleats[end]);
        const float length = boat_vec3_len(delta);
        if (length > 0.05f && length < 20.0f) {
            frame->harbor.lines[frame->harbor.line_count++]
                = (Transform3D) { .position = boat_vec3_lerp(cleats[end], tie, 0.5f),
                      .rotation
                      = { atan2f(-delta.y, delta.z), atan2f(delta.x, hypotf(delta.y, delta.z)), 0 },
                      .scale = { 0.055f, 0.055f, length } };
        }
    }
}

void boat_archipelago_moorings_evaluate(const BoatMooringView *mooring, const BoatCastView *cast,
    const Boat *player_boat, double time, WaterfrontSceneFrame *frame)
{
    if (!mooring || !mooring->quays || !mooring->quay_count || !player_boat || !frame)
        return;
    const BoatVec3 player
        = { -player_boat->position.x, player_boat->height, player_boat->position.y };
    static const BoatColor iron_dark = { 54, 58, 66, 255 };
    static const BoatColor iron_mid = { 74, 78, 86, 255 };
    static const BoatColor brass = { 206, 168, 76, 255 };
    static const BoatColor fender_white = { 244, 242, 234, 255 };
    static const BoatColor fender_navy = { 34, 78, 138, 255 };
    static const BoatColor hemp = { 184, 164, 122, 255 };
    static const BoatColor post_wood = { 104, 76, 50, 255 };
    static const BoatColor sign_blue = { 28, 92, 168, 255 };
    static const BoatColor sign_white = { 248, 248, 244, 255 };

    for (unsigned i = 0; i < mooring->quay_count; ++i) {
        const BoatVisitorQuay *q = &mooring->quays[i];
        if (!q->valid)
            continue;
        const BoatVec3 wall_r = { -q->wall.x, q->deck_y, q->wall.y };
        if (!near(wall_r, player, 420.0f))
            continue;
        // Renderer-space heading facing from the quay out over the water (+outward).
        const float face_heading = atan2f(-q->outward.x, q->outward.y);

        // Two mooring bollards on the quay deck with brass caps.
        for (int b = 0; b < 2; ++b) {
            const BoatVec3 bp = { -q->bollards[b].x, q->bollards[b].y, q->bollards[b].z };
            part(frame, bp, face_heading, (BoatVec3) { 0, 0.05f, 0 },
                (BoatVec3) { 0.42f, 0.10f, 0.42f }, iron_dark, 0);
            part(frame, bp, face_heading, (BoatVec3) { 0, 0.30f, 0 },
                (BoatVec3) { 0.24f, 0.46f, 0.24f }, iron_mid, 0);
            part(frame, bp, face_heading, (BoatVec3) { 0, 0.56f, 0 },
                (BoatVec3) { 0.36f, 0.11f, 0.36f }, brass, 0);
        }

        // Three hanging white-and-navy fenders along the timber quay face.
        static const float fender_offsets[3] = { -2.8f, 0.0f, 2.8f };
        for (int f = 0; f < 3; ++f) {
            const BoatVec2 fp = boat_vec2_add(
                boat_vec2_add(q->wall, boat_vec2_scale(q->tangent, fender_offsets[f])),
                boat_vec2_scale(q->outward, 0.16f));
            const BoatVec3 base = { -fp.x, 0.0f, fp.y };
            const float mid_y = fmaxf(0.55f, q->deck_y - 0.72f);
            part(frame, base, face_heading, (BoatVec3) { 0, q->deck_y - 0.22f, -0.06f },
                (BoatVec3) { 0.05f, 0.46f, 0.05f }, hemp, 0);
            part(frame, base, face_heading, (BoatVec3) { 0, mid_y, 0 },
                (BoatVec3) { 0.26f, 0.66f, 0.26f }, fender_white, 0);
            part(frame, base, face_heading, (BoatVec3) { 0, mid_y + 0.34f, 0 },
                (BoatVec3) { 0.28f, 0.11f, 0.28f }, fender_navy, 0);
            part(frame, base, face_heading, (BoatVec3) { 0, mid_y - 0.34f, 0 },
                (BoatVec3) { 0.28f, 0.11f, 0.28f }, fender_navy, 0);
        }

        // Readable blue-and-white GUEST signboard on two timber posts.
        const BoatVec3 sp = { -q->sign.x, q->sign.y, q->sign.z };
        const float board_y = 2.08f, board_w = 2.62f, board_h = 1.10f;
        for (int s = -1; s <= 1; s += 2)
            part(frame, sp, face_heading, (BoatVec3) { s * 1.02f, 1.18f, -0.02f },
                (BoatVec3) { 0.14f, 2.36f, 0.14f }, post_wood, 0);
        part(frame, sp, face_heading, (BoatVec3) { 0, board_y, 0 },
            (BoatVec3) { board_w, board_h, 0.12f }, sign_blue, 0);
        // White perimeter frame proud on the water-facing front.
        part(frame, sp, face_heading, (BoatVec3) { 0, board_y + board_h * 0.5f - 0.045f, 0.065f },
            (BoatVec3) { board_w, 0.08f, 0.035f }, sign_white, 0);
        part(frame, sp, face_heading, (BoatVec3) { 0, board_y - board_h * 0.5f + 0.045f, 0.065f },
            (BoatVec3) { board_w, 0.08f, 0.035f }, sign_white, 0);
        for (int s = -1; s <= 1; s += 2)
            part(frame, sp, face_heading,
                (BoatVec3) { s * (board_w * 0.5f - 0.045f), board_y, 0.065f },
                (BoatVec3) { 0.08f, board_h, 0.035f }, sign_white, 0);
        static const char word[] = "GUEST";
        for (int l = 0; l < 5; ++l)
            sign_letter(frame, sp, face_heading, (2.0f - (float)l) * 0.44f, board_y, word[l]);
        // Small brass/amber quay lantern atop the left signboard post: glows warmly at dusk/night
        // via boat_cast_glow so visitor quays stay welcoming and legible in the dark.
        part(frame, sp, face_heading, (BoatVec3) { 1.02f, 2.66f, -0.02f },
            (BoatVec3) { 0.28f, 0.08f, 0.28f }, iron_dark, 0);
        {
            const int lamp = frame->scenery_count;
            part(frame, sp, face_heading, (BoatVec3) { 1.02f, 2.50f, -0.02f },
                (BoatVec3) { 0.19f, 0.24f, 0.19f }, (BoatColor) { 255, 206, 110, 255 }, 0);
            if (frame->scenery_count > lamp)
                frame->scenery[lamp].glows = true;
        }
    }

    for (unsigned i = 0; i < mooring->left_count; ++i) {
        const int quay = mooring->left[i].quay;
        const float beam = mooring->left[i].beam;
        if (quay >= 0 && (unsigned)quay < mooring->quay_count && mooring->quays[quay].valid)
            moor_lines(frame, &mooring->quays[quay], &mooring->left[i].boat,
                (BoatVec3) { beam, fmaxf(.35f, beam * .24f), mooring->left[i].length });
    }

    // Active mooring lines and walking greeter at the moored visitor quay.
    if (!mooring->moored || mooring->moored_quay < 0
        || (unsigned)mooring->moored_quay >= mooring->quay_count)
        return;
    const BoatVisitorQuay *q = &mooring->quays[mooring->moored_quay];
    if (!q->valid)
        return;

    moor_lines(frame, q, player_boat,
        (BoatVec3) { mooring->hull_beam, mooring->hull_freeboard, mooring->hull_length });

    // Walking / greeting villager on the quay beside the boat.
    if (!mooring->greeter_active)
        return;
    const BoatVec3 start_r = { -q->greet_start.x, q->greet_start.y, q->greet_start.z };
    const BoatVec3 stand_r = { -q->greet_stand.x, q->greet_stand.y, q->greet_stand.z };
    const float u = ease(mooring->greeter_progress, 0.0f, 1.0f);
    const BoatVec3 pos = boat_vec3_lerp(start_r, stand_r, u);
    const float clock = isfinite(time) ? (float)remainder(time, 40 * BOAT_PI) : 0.0f;
    const float to_boat = atan2f(player.x - pos.x, player.z - pos.z);
    const BoatVec3 walk_d = boat_vec3_sub(stand_r, start_r);
    const float walk_len = hypotf(walk_d.x, walk_d.z);
    float heading = to_boat;
    if (walk_len > 0.4f && u < 0.99f) {
        const float walk_hdg = atan2f(walk_d.x, walk_d.z);
        const float turn_t = ease(mooring->greeter_progress, 0.72f, 1.0f);
        heading = walk_hdg + turn_t * remainderf(to_boat - walk_hdg, 2 * BOAT_PI);
    }
    const bool walking = mooring->greeter_progress < 0.98f && walk_len > 0.4f;
    BoatFigurePose gpose = {
        .stride = walking ? 0.36f * sinf(mooring->greeter_progress * 14.0f) : 0.0f,
        .wave = ease(mooring->greeter_progress, 0.55f, 1.0f) * (2.55f + 0.35f * sinf(clock * 7.5f)),
        .nod = !walking ? 0.04f * (1.0f + sinf(clock * 2.4f)) : 0.0f,
    };
    BoatFigure fig = boat_figure_plain(mooring->greeter_coat);
    if (mooring->greeter_cast_index >= 0 && cast && cast->cast
        && (unsigned)mooring->greeter_cast_index < cast->cast->person_count)
        fig = boat_figure_of(cast->cast, &cast->cast->people[mooring->greeter_cast_index]);
    boat_figure_draw(frame, &fig, pos, heading, gpose);
}

void boat_archipelago_lanterns_evaluate(
    const BoatGeneratedWorld *world, double time, WaterfrontSceneFrame *frame)
{
    const WaterfrontLighting *light = &frame->lighting;
    bool night = light->window_clock
        ? light->window_minute >= 18 * 60 || light->window_minute < 6 * 60
        : light->phase >= .75f;
    if (!night || !isfinite(time))
        return;
    size_t count = world->lanterns ? world->lantern_count : 0;
    const BoatArchipelagoLantern *lamps = world->lanterns;
    float rotation = (float)remainder(time, 8) * (2 * BOAT_PI / 8);
    for (size_t lamp = 0; lamp < count; ++lamp) {
        for (int face = 0; face < 4; ++face) {
            if (frame->scenery_count >= (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0])))
                return;
            float angle = face * BOAT_PI / 2;
            float gain = .4f + .6f * powf(fmaxf(0, cosf(angle - rotation)), 12);
            int i = frame->scenery_count++;
            frame->scenery[i].transform
                = (Transform3D) { .position = boat_vec3_add(lamps[lamp].position,
                                      (BoatVec3) { sinf(angle) * (lamps[lamp].width / 2 + .035f), 0,
                                          cosf(angle) * (lamps[lamp].width / 2 + .035f) }),
                      .rotation = { 0, angle, 0 },
                      .scale = { lamps[lamp].width, 2.6f, .04f } };
            frame->scenery[i].color = (BoatColor) { (uint8_t)(255 * gain), (uint8_t)(228 * gain),
                (uint8_t)(156 * gain), 255 };
            frame->scenery[i].emissive = true;
        }
    }
}

void boat_archipelago_windows_evaluate(const BoatGeneratedWorld *world, WaterfrontSceneFrame *frame)
{
    size_t count = world->windows ? world->window_count : 0;
    const BoatArchipelagoWindow *windows = world->windows;
    for (size_t window = 0; window < count; ++window) {
        const BoatArchipelagoWindow *w = &windows[window];
        float dx = w->position.x - frame->camera.position.x;
        float dz = w->position.z - frame->camera.position.z;
        if (dx * dx + dz * dz > BUILDING_WINDOW_NEAR_RANGE * BUILDING_WINDOW_NEAR_RANGE)
            continue;
        float lit = building_window_lit(BUILDING_PROFILE_RESIDENTIAL, w->seed,
                        waterfront_window_minute(&frame->lighting))
            ? 1.0f
            : 0.0f;
        BoatColor glass = building_window_glass(w->seed);
        for (int pane = 0; pane < 3; ++pane) {
            if (frame->scenery_count >= (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0])))
                return;
            BoatVec3 position = w->position;
            float width = w->width, height = w->height;
            BoatColor tint = glass;
            if (pane) {
                position = boat_vec3_add(position, boat_vec3_scale(w->normal, .055f));
                position.y += (pane == 1 ? .25f : -.28f) * w->height;
                width -= .08f;
                height *= pane == 1 ? .42f : .40f;
                float shade = pane == 1 ? 1.2f : .8f;
                tint = (BoatColor) { (uint8_t)boat_clamp(glass.r * shade, 0, 255),
                    (uint8_t)boat_clamp(glass.g * shade, 0, 255),
                    (uint8_t)boat_clamp(glass.b * shade, 0, 255), 255 };
            }
            int i = frame->scenery_count++;
            frame->scenery[i].transform = (Transform3D) { .position = position,
                .scale = { w->normal.x ? .09f : width, height, w->normal.x ? width : .09f } };
            if (w->normal.x && w->normal.z) // A turned facade (pilot bakes): yaw the pane.
                frame->scenery[i].transform = (Transform3D) { .position = position,
                    .rotation = { 0, atan2f(w->normal.x, w->normal.z), 0 },
                    .scale = { width, height, .09f } };
            frame->scenery[i].color = waterfront_window_tint(tint, lit, &frame->lighting);
            frame->scenery[i].emissive = true;
        }
    }
}

typedef struct {
    BoatVec3 position;
    float heading; // Renderer yaw: local +Z faces outward along the sash normal.
    uint32_t seed;
} RorbuWindow;

static bool color_is(BoatColor c, uint8_t r, uint8_t g, uint8_t b)
{
    return c.r == r && c.g == g && c.b == b;
}

static bool rorbu_lit(uint32_t seed, const WaterfrontLighting *lighting)
{
    // Cozy fishing-village occupancy: ~55% of rorbu windows glow through the evening and ~35%
    // remain softly lit through the small hours so harbours read warmly from the water at night.
    const uint32_t h = (seed ^ (seed >> 16)) * 2654435761u;
    const unsigned bucket = (h >> 24) & 31u;
    const int minute = waterfront_window_minute(lighting);
    if (minute < 0)
        return bucket < 16u;
    const int m = minute % 1440;
    if (m >= 17 * 60 && m < 22 * 60 + 30)
        return bucket < 18u; // Evening: ~56% lit.
    if (m >= 22 * 60 + 30 || m < 5 * 60 + 30)
        return bucket < 11u; // Deep night: ~34% stay lit.
    if (m >= 5 * 60 + 30 && m < 7 * 60 + 30)
        return bucket < 14u; // Early morning: ~44% lit.
    return false;
}

static bool near_saltvik_home(const BoatGeneratedWorld *world, BoatVec3 p)
{
    if (!world || !world->life)
        return false;
    const BoatSceneService *s = saltvik_service(world->life);
    const BoatSceneBerth *berth = s ? boat_scene_find_berth(world->life, s->berth) : NULL;
    if (!berth)
        return false;
    const BoatVec3 home
        = landing(berth, saltvik_home_window.x, saltvik_home_window.z, saltvik_home_window.y);
    return boat_vec3_dist_sqr(p, home) < 1.5f * 1.5f;
}

void boat_archipelago_rorbu_windows_evaluate(
    const BoatGeneratedWorld *world, WaterfrontSceneFrame *frame)
{
    enum { MAX_RORBU_WINDOWS = 1024 };
    static const BoatMapDescription *cached_scenery;
    static uint64_t cached_generation;
    static size_t cached_tris;
    static RorbuWindow cached[MAX_RORBU_WINDOWS];
    static unsigned cached_count;

    if (!world || !world->map || !frame || frame->lighting.window_light <= 0.01f)
        return;
    const BoatMapDescription *scenery = boat_scenery_drawn(world->map);
    if (!scenery || !scenery->mesh || !scenery->mesh->triangles
        || scenery->mesh->triangle_count < 20)
        return;
    const uint64_t generation = boat_map_generation(world->map);
    if (scenery != cached_scenery || generation != cached_generation
        || scenery->mesh->triangle_count != cached_tris) {
        cached_scenery = scenery;
        cached_generation = generation;
        cached_tris = scenery->mesh->triangle_count;
        cached_count = 0;
        const Mesh3D *m = scenery->mesh;
        // world_village.c::sash emits each rorbu window glass box (10 triangles, BOX_ALL, base RGB
        // 55/102/127, front-X 46/93/118, back-X 61/108/133, top 64/111/136) followed immediately
        // by its white centre mullion box (10 triangles) 0.06 m outward along the facade normal.
        for (size_t t = 0; t + 20 <= m->triangle_count && cached_count < MAX_RORBU_WINDOWS; ++t) {
            if (!color_is(m->triangles[t].color, 55, 102, 127)
                || !color_is(m->triangles[t + 2].color, 46, 93, 118)
                || !color_is(m->triangles[t + 4].color, 55, 102, 127)
                || !color_is(m->triangles[t + 6].color, 61, 108, 133)
                || !color_is(m->triangles[t + 8].color, 64, 111, 136))
                continue;
            BoatVec3 g_min = { 1e9f, 1e9f, 1e9f }, g_max = { -1e9f, -1e9f, -1e9f };
            BoatVec3 g_sum = { 0 }, m_sum = { 0 };
            for (size_t k = 0; k < 10; ++k) {
                for (int v = 0; v < 3; ++v) {
                    const BoatVec3 p = m->vertices[m->triangles[t + k].vertices[v]];
                    g_min.x = fminf(g_min.x, p.x);
                    g_min.y = fminf(g_min.y, p.y);
                    g_min.z = fminf(g_min.z, p.z);
                    g_max.x = fmaxf(g_max.x, p.x);
                    g_max.y = fmaxf(g_max.y, p.y);
                    g_max.z = fmaxf(g_max.z, p.z);
                    g_sum = boat_vec3_add(g_sum, p);
                }
            }
            const float h = g_max.y - g_min.y;
            const float span = fmaxf(g_max.x - g_min.x, g_max.z - g_min.z);
            if (h < 1.05f || h > 1.48f || span < 0.85f || span > 1.50f)
                continue;
            for (size_t k = 10; k < 20; ++k)
                for (int v = 0; v < 3; ++v)
                    m_sum = boat_vec3_add(m_sum, m->vertices[m->triangles[t + k].vertices[v]]);
            const BoatVec3 gc = boat_vec3_scale(g_sum, 1.0f / 30.0f);
            const BoatVec3 mc = boat_vec3_scale(m_sum, 1.0f / 30.0f);
            const float dx = mc.x - gc.x, dz = mc.z - gc.z;
            const float dist = hypotf(dx, dz);
            if (dist < 0.02f || dist > 0.14f)
                continue;
            const float nx = dx / dist, nz = dz / dist;
            const BoatVec3 pos
                = { gc.x + nx * 0.055f, (g_min.y + g_max.y) * 0.5f, gc.z + nz * 0.055f };
            if (near_saltvik_home(world, pos)) {
                t += 19;
                continue;
            }
            const uint32_t qx = (uint32_t)(int32_t)lroundf(pos.x * 4.0f);
            const uint32_t qy = (uint32_t)(int32_t)lroundf(pos.y * 4.0f);
            const uint32_t qz = (uint32_t)(int32_t)lroundf(pos.z * 4.0f);
            const uint32_t seed = (qx * 73856093u) ^ (qy * 19349663u) ^ (qz * 83492791u);
            cached[cached_count++]
                = (RorbuWindow) { .position = pos, .heading = atan2f(nx, nz), .seed = seed };
            t += 19;
        }
    }

    const BoatColor warm
        = waterfront_window_tint((BoatColor) { 55, 102, 127, 255 }, 1.0f, &frame->lighting);
    const int limit = (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0]));
    for (unsigned i = 0; i < cached_count; ++i) {
        const RorbuWindow *w = &cached[i];
        const float dx = w->position.x - frame->camera.position.x;
        const float dz = w->position.z - frame->camera.position.z;
        if (dx * dx + dz * dz > BUILDING_WINDOW_NEAR_RANGE * BUILDING_WINDOW_NEAR_RANGE)
            continue;
        if (!rorbu_lit(w->seed, &frame->lighting))
            continue;
        for (int side = -1; side <= 1; side += 2) {
            if (frame->scenery_count >= limit)
                return;
            const int pane = frame->scenery_count;
            part(frame, w->position, w->heading, (BoatVec3) { side * 0.29f, 0.0f, 0.0f },
                (BoatVec3) { 0.44f, 1.20f, 0.024f }, warm, 0.0f);
            if (frame->scenery_count > pane)
                frame->scenery[pane].emissive = true;
        }
    }
}
