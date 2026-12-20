#include "render/boat_archipelago_view.h"

#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_service.h"
#include "raymath.h"
#include "render/boat_raylib_types.h"
#include "render/saltvik_home.h"
#include "scenery/building_windows.h"

#include <math.h>

BoatViewProps boat_archipelago_lighting(double time)
{
    return (BoatViewProps) { .lighting_cycle = isfinite(time),
        .lighting_hours = BOAT_START_HOUR + time * (24.0 / BOAT_DAY_SECONDS),
        .lighting_cycle_seconds = BOAT_DAY_SECONDS };
}

static void part(WaterfrontSceneFrame *frame, Vector3 origin, float heading, Vector3 offset,
    Vector3 size, Color color, float swing)
{
    if (frame->scenery_count >= (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0])))
        return;
    offset = Vector3Transform(offset, MatrixRotateY(heading));
    int i = frame->scenery_count++;
    frame->scenery[i].transform
        = (Transform3D) { .position = boat_vec3_from_rl(Vector3Add(origin, offset)),
              .rotation = { swing, heading, 0 },
              .scale = boat_vec3_from_rl(size) };
    frame->scenery[i].color = color;
}

static BoatArchipelagoResidentPose walk_pose(
    const BoatVec3 *points, unsigned count, float progress, bool returning)
{
    BoatArchipelagoResidentPose pose = { .walking = true };
    float length = 0;
    for (unsigned i = 1; i < count; ++i)
        length += Vector3Distance(boat_vec3_to_rl(points[i - 1]), boat_vec3_to_rl(points[i]));
    float remaining = progress * length;
    for (unsigned i = 1; i < count; ++i) {
        Vector3 a = boat_vec3_to_rl(points[i - 1]), b = boat_vec3_to_rl(points[i]);
        float segment = Vector3Distance(a, b);
        if (remaining > segment && i + 1 < count) {
            remaining -= segment;
            continue;
        }
        pose.position = Vector3Lerp(a, b, segment > 0 ? Clamp(remaining / segment, 0, 1) : 0);
        pose.heading = atan2f(b.x - a.x, -(b.z - a.z)) + (returning ? PI : 0);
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
    BoatArchipelagoResidentPose pose = { .position = boat_vec3_to_rl(points[0]) };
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
        Vector3 tie = boat_vec3_to_rl(ties[end]);
        Vector3 local = Vector3Transform(
            Vector3Subtract(tie, boat_vec3_to_rl(pose.position)), MatrixRotateY(-heading));
        Vector3 attachment = boat_vec3_to_rl(boat_model_point(pose,
            (BoatVec3) { copysignf(spec->beam * .4f, local.x), spec->freeboard,
                (end ? -.3f : .3f) * spec->length }));
        Vector3 delta = Vector3Subtract(tie, attachment);
        float length = Vector3Length(delta);
        frame->harbor.lines[frame->harbor.line_count++]
            = (Transform3D) { .position = boat_vec3_from_rl(Vector3Lerp(attachment, tie, .5f)),
                  .rotation = { -asinf(delta.y / length), atan2f(delta.x, delta.z), 0 },
                  .scale = { .045f, .045f, length } };
    }
}

// The skiff and its landing share the resident figure. REACH raises the hands:
// 0 at rest, 1 carrying a box, 2 hauling a line. Local +Z points towards the hands.
static Vector3 person(WaterfrontSceneFrame *frame, Vector3 position, float heading, float stride,
    Color coat, float reach, bool seated)
{
    Color trousers = { 51, 62, 70, 255 }, skin = { 186, 153, 117, 255 };
    for (int side = -1; side <= 1; side += 2) {
        if (seated) {
            part(frame, position, heading, (Vector3) { side * .15f, .72f, .17f },
                (Vector3) { .2f, .2f, .48f }, trousers, 0);
            part(frame, position, heading, (Vector3) { side * .15f, .54f, .36f },
                (Vector3) { .2f, .46f, .24f }, trousers, 0);
        } else
            part(frame, position, heading, (Vector3) { side * .15f, .4f, 0 },
                (Vector3) { .2f, .75f, .24f }, trousers, -side * stride);
    }
    part(frame, position, heading, (Vector3) { 0, 1.03f, 0 }, (Vector3) { .52f, .65f, .3f }, coat,
        0);
    Vector3 hand;
    for (int side = -1; side <= 1; side += 2) {
        float upper = -.65f * reach - side * stride * .55f * (1 - fminf(1, reach));
        float lower = upper - .18f - .37f * reach;
        Vector3 shoulder = { side * .33f, 1.29f, 0 };
        Vector3 elbow = Vector3Add(
            shoulder, Vector3Transform((Vector3) { 0, -.29f, 0 }, MatrixRotateX(upper)));
        hand = Vector3Add(elbow, Vector3Transform((Vector3) { 0, -.27f, 0 }, MatrixRotateX(lower)));
        part(frame, position, heading, Vector3Lerp(shoulder, elbow, .5f),
            (Vector3) { .16f, .31f, .18f }, coat, upper);
        part(frame, position, heading, Vector3Lerp(elbow, hand, .5f),
            (Vector3) { .14f, .29f, .16f }, coat, lower);
        part(frame, position, heading, hand, (Vector3) { .13f, .13f, .14f }, skin, lower);
    }
    part(
        frame, position, heading, (Vector3) { 0, 1.56f, 0 }, (Vector3) { .3f, .34f, .3f }, skin, 0);
    return Vector3Add(position, Vector3Transform(hand, MatrixRotateY(heading)));
}

static float ease(float t, float begin, float end)
{
    float u = Clamp((t - begin) / (end - begin), 0, 1);
    return u * u * (3 - 2 * u);
}

// A beam's long axis is local Z. Transform3D applies pitch after yaw.
static void beam(WaterfrontSceneFrame *frame, Vector3 a, Vector3 b, float width, Color color)
{
    Vector3 d = Vector3Subtract(b, a);
    float length = Vector3Length(d);
    if (length > .01f)
        part(frame, Vector3Lerp(a, b, .5f), atan2f(d.x, hypotf(d.y, d.z)), Vector3Zero(),
            (Vector3) { width, width, length }, color, atan2f(-d.y, d.z));
}

static Vector3 cast_line(
    WaterfrontSceneFrame *frame, Vector3 hand, float heading, float cast, float lift, float haul)
{
    Vector3 tip = Vector3Add(hand,
        Vector3Transform((Vector3) { 0, cast * (.48f + lift), cast * (2.65f - .5f * lift) },
            MatrixRotateY(heading)));
    Vector3 hook = { tip.x, Lerp(.08f * lift, tip.y - .48f, haul), tip.z };
    hook = Vector3Lerp(hand, hook, cast);
    beam(frame, hand, tip, .095f, (Color) { 234, 162, 68, 255 });
    beam(frame, tip, hook, .046f, (Color) { 244, 241, 210, 255 });
    part(frame, hook, 0, Vector3Zero(), Vector3Scale((Vector3) { .22f, .32f, .22f }, cast),
        (Color) { 255, 67, 24, 255 }, 0);
    return hook;
}

// Finger and rack coordinates from tools/saltvik.py relative to saltvik_landing.
// Renderer X is reflected, so the finger goes along local -X and the wharf along +Z.
static Vector3 landing(const BoatSceneBerth *berth, float u, float v, float height)
{
    Vector3 local = { -u, 1.6f + height, v };
    return Vector3Add((Vector3) { -berth->x, 0, berth->z },
        Vector3Transform(local, MatrixRotateY(berth->heading)));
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

static void fish_box(WaterfrontSceneFrame *frame, Vector3 p, float angle, float height)
{
    part(frame, p, angle, Vector3Zero(), (Vector3) { .87f, .48f * height, .61f },
        (Color) { 11, 156, 207, 255 }, 0);
    part(frame, p, angle, (Vector3) { 0, .2f * height, 0 }, (Vector3) { .92f, .1f * height, .66f },
        (Color) { 116, 233, 240, 255 }, 0);
}

static Vector3 in_box(Vector3 box, float angle, unsigned slot)
{
    return Vector3Add(box,
        Vector3Transform((Vector3) { ((float)slot - 1) * .26f, .34f, 0 }, MatrixRotateY(angle)));
}

static void fish(WaterfrontSceneFrame *frame, Vector3 p, float angle, float flat, bool dry)
{
    float pitch = -PI / 2 * flat;
    Vector3 end = Vector3Transform(
        (Vector3) { 0, .28f * cosf(pitch), .28f * sinf(pitch) }, MatrixRotateY(angle));
    beam(frame, Vector3Subtract(p, end), Vector3Add(p, end), .24f,
        dry ? (Color) { 237, 139, 43, 255 } : (Color) { 221, 246, 250, 255 });
    part(frame, Vector3Add(p, end), angle, Vector3Zero(), (Vector3) { .25f, .14f, .14f },
        dry ? (Color) { 118, 54, 28, 255 } : (Color) { 64, 112, 137, 255 }, 0);
}

// A circular queue keeps other fish in place as the oldest dry batch leaves.
// Six per rail leaves room for the largest inspection setting.
static Vector3 rail(const BoatSceneBerth *berth, const SaltvikSnapshot *v, unsigned i)
{
    unsigned slot = (v->stock.collected + i) % v->config.rack;
    float x = v->config.rack <= 4 ? 10.63f + slot * .48f : 10.44f + (slot % 6) * .36f;
    return landing(berth, x, slot < 6 ? 17.25f : 17.82f, slot < 6 ? 1.24f : 2.49f);
}

static Vector3 landing_box(const BoatSceneBerth *berth, unsigned index)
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
    float walk = Clamp(t - 1.2f, 0, 17) - Clamp(t - 26.2f, 0, 17);
    float turn = 1 - 2 * ease(t, .2f, 1.2f) + 2 * ease(t, 25.2f, 26.2f);
    float reach = ease(t, -1.6f, -.4f) - ease(t, 19.2f, 20.2f);
    if (hang.age < 0)
        reach += 1 - cosf(2 * PI * hang.age);
    if (gathering) {
        // Leave after the previous walk ends. Reach the rack just before the
        // collection tick and return with the closed box.
        float c = collect.age;
        walk = 17 * Clamp((c + 15.5f) / 15, 0, 1) - Clamp(c - 2, 0, 17);
        turn = 1 - 2 * ease(c, -16.5f, -15.5f) + 2 * ease(c, 1, 2);
        reach = 2 * ease(c, -.5f, 0) - ease(c, 0, 1) - ease(c, 19, 20);
    }
    float along = Clamp(walk / 6, 0, 1), across = Clamp((walk - 6) / 11, 0, 1);
    Vector3 worker = landing(berth, 3.2f + 8.7f * along - .52f * across, 16 * across, 0);
    float direction = berth->heading + PI / 2 * (turn + ease(walk, 5.5f, 6.5f));
    float stride = walk > 0 && walk < 17 ? .34f * sinf(2 * PI * walk) : 0;
    person(frame, worker, direction, stride, GOLD, reach, false);
    part(frame, worker, direction, (Vector3) { 0, 1.74f, 0 }, (Vector3) { .38f, .19f, .38f },
        (Color) { 29, 52, 72, 255 }, 0);

    for (unsigned i = 0; i < stock.landing; ++i) {
        Vector3 p = landing_box(berth, i);
        if (i % SALTVIK_BOX == 0)
            fish_box(frame, p, berth->heading, 1);
        fish(frame, in_box(p, berth->heading, i % SALTVIK_BOX), berth->heading, 1, false);
    }
    unsigned filled = stock.drying + stock.dry;
    for (unsigned i = 0; i < filled; ++i)
        fish(frame, rail(berth, v, i), berth->heading, 0, i < stock.dry);

    Vector3 stack = landing(berth, 11.38f, 16.8f, .27f);
    part(frame, stack, berth->heading, Vector3Zero(), (Vector3) { .94f, .54f, .68f },
        (Color) { 11, 156, 207, 255 }, 0);
    Vector3 held = Vector3Add(
        worker, Vector3Transform((Vector3) { 0, .97f, .53f }, MatrixRotateY(direction)));
    if (gathering && collect.age >= 0) {
        fish_box(frame, held, direction, 1 - ease(collect.age, 19, 20));
    } else if (t >= 0 && t < 25.2f) {
        float height = 1 - ease(t, 24.2f, 25.2f);
        stack.y += .50f * height;
        // An early return leaves the box on the pier until the worker picks it up.
        Vector3 crate = Vector3Lerp(held, stack, ease(t, 18.2f, 19.2f));
        if (t < 1 && !direct_handoff(cue(preview, v->tick, SALTVIK_LAND, 0), carry))
            crate = Vector3Lerp(landing_box(berth, 0), held, ease(t, 0, 1));
        float angle = direction - PI;
        fish_box(frame, crate, angle, height);
        for (unsigned i = 0; i < stock.carried; ++i) {
            Vector3 p = in_box(crate, angle, carry.quantity - stock.carried + i);
            float lift = i == 0 && hang.age < 0 ? ease(hang.age, -1, 0) : 0;
            p = Vector3Lerp(p, rail(berth, v, filled), lift);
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
            .lift = Lerp(.5f + .5f * sinf(3 * elapsed), 1, pull),
            .pull = pull,
            .packed = age / 1.5f,
            .quantity = v->tick >= haul->tick ? haul->quantity : 0 };
    }
    return (FishingPose) { 0 };
}

static void fisher_hat(WaterfrontSceneFrame *frame, Vector3 sailor, float facing)
{
    part(frame, sailor, facing, (Vector3) { 0, 1.76f, .04f }, (Vector3) { .41f, .16f, .5f }, GOLD,
        0);
}

static const Color fisher_coat = { 238, 66, 27, 255 };

static void night_walk(WaterfrontSceneFrame *frame, const BoatSceneBerth *berth,
    const WaterfrontServiceHull *hull, Transform3D pose, SaltvikRoutine routine)
{
    // One end of the boarding planks rides the gunwale, the other rests on the finger.
    Vector3 rail = boat_vec3_to_rl(
        boat_model_point(pose, (BoatVec3) { -.46f * hull->spec.beam, hull->spec.freeboard, .85f }));
    BoatVec3 start = saltvik_home_walk[0];
    Vector3 pier = landing(berth, start.x, start.z, start.y);
    for (int i = -1; i <= 1; ++i) {
        Vector3 offset
            = Vector3Transform((Vector3) { 0, -.09f, i * .18f }, MatrixRotateY(berth->heading));
        beam(frame, Vector3Add(rail, offset), Vector3Add(pier, offset), .18f,
            (Color) { 145, 105, 68, 255 });
    }
    if (routine.window_lit) {
        BoatVec3 w = saltvik_home_window;
        for (int side = -1; side <= 1; side += 2) {
            int pane = frame->scenery_count;
            part(frame, landing(berth, w.x - .015f, w.z + side * .30f, w.y), berth->heading,
                Vector3Zero(), (Vector3) { .02f, 1.22f, .46f }, (Color) { 255, 202, 97, 255 }, 0);
            if (frame->scenery_count > pane)
                frame->scenery[pane].emissive = true;
        }
    }
    if (routine.phase == SALTVIK_INDOORS)
        return;

    bool back = routine.phase == SALTVIK_WALK_BACK;
    float t = routine.progress;
    Vector3 feet;
    float heading;
    // Keep the walk along the quay independent of waves once off the ramp.
    if (t < .125f) {
        Vector3 deck = boat_vec3_to_rl(
            boat_model_point(pose, (BoatVec3) { 0, .62f * hull->spec.freeboard, .42f }));
        Vector3 a = t < .05f ? deck : rail, b = t < .05f ? rail : pier;
        feet = Vector3Lerp(a, b, t < .05f ? t / .05f : (t - .05f) / .075f);
        heading = atan2f(b.x - a.x, b.z - a.z) + (back ? PI : 0);
    } else {
        BoatArchipelagoResidentPose walk = walk_pose(saltvik_home_walk,
            sizeof(saltvik_home_walk) / sizeof(*saltvik_home_walk), (t - .125f) / .875f, back);
        feet = landing(berth, walk.position.x, walk.position.z, walk.position.y);
        heading = berth->heading + walk.heading + PI;
    }
    person(frame, feet, heading, .45f * sinf(42 * PI * t), fisher_coat, 0, false);
    fisher_hat(frame, feet, heading);
}

static void saltvik_work(const BoatSceneDefinition *life, const WaterfrontServiceHull *hull,
    Transform3D pose, const Saltvik *sim, Vector3 player, WaterfrontSceneFrame *frame)
{
    const BoatSceneService *s = &life->services[hull->service];
    const BoatSceneBerth *berth = boat_scene_find_berth(life, s->berth);
    if (!berth || Vector3DistanceSqr(landing(berth, 0, 0, 0), player) > 600 * 600)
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
    float facing = hull->heading + PI + PI / 2 * (cast + pass * (2 - turn));
    float floor = hull->spec.freeboard * .62f;
    Vector3 sailor = boat_vec3_to_rl(boat_model_point(
        pose, (BoatVec3) { -.3f * turn * pass, floor - (seated ? .37f : 0), .42f + .2f * pass }));
    SaltvikRoutine routine = saltvik_routine(tick);
    Vector3 hand = sailor;
    if (routine.phase == SALTVIK_ABOARD) {
        hand = person(frame, sailor, facing, 0, fisher_coat,
            seated ? .8f : cast * (1 + lift) + pass * (1 + ease(land.age, -1.8f, -.8f)), seated);
        fisher_hat(frame, sailor, facing);
    } else
        night_walk(frame, berth, hull, pose, routine);
    Vector3 hook = cast > 0 ? cast_line(frame, hand, facing, cast, lift, work.pull) : hand;

    // When the landing has limited space only the accepted part leaves the stern.
    Vector3 bench = boat_vec3_to_rl(boat_model_point(pose, (BoatVec3) { 0, floor + .60f, 1.27f }));
    unsigned offer = light && land.age > -2 && land.age < 0 ? land.quantity : 0;
    unsigned kept = v->stock.hold - offer;
    if (kept)
        fish_box(frame, bench, hull->heading, 1);
    for (unsigned i = 0; i < kept; ++i) {
        Vector3 p = in_box(bench, hull->heading, i);
        float pack = 1;
        if (i + work.quantity >= kept) {
            unsigned n = i + work.quantity - kept;
            pack = ease(work.packed, .16f + .1f * n, .76f + .12f * n);
            Vector3 line = hook;
            line.y -= .35f + .72f * n;
            p = Vector3Lerp(line, p, pack);
        }
        fish(frame, p, hull->heading, pack, false);
    }
    if (offer) {
        bool direct = direct_handoff(land, cue(&preview, tick, SALTVIK_CARRY, 2.8f));
        Vector3 target
            = direct ? landing(berth, 2.67f, 0, .97f) : landing_box(berth, v->stock.landing);
        Vector3 lifted = Vector3Add(
            sailor, Vector3Transform((Vector3) { 0, 1.34f, .55f }, MatrixRotateY(facing)));
        float pick = ease(land.age, -2, -.9f);
        float toss = ease(land.age, direct ? -.9f : -1.2f, 0);
        Vector3 crate = Vector3Lerp(Vector3Lerp(bench, lifted, pick), target, toss);
        crate.y += 1.55f * toss * (1 - toss);
        float angle = hull->heading - PI / 2 * turn * (direct ? 1 : 1 - toss);
        fish_box(frame, crate, angle, 1);
        for (unsigned i = 0; i < offer; ++i) {
            Vector3 p = Vector3Lerp(in_box(crate, angle, kept + i), in_box(crate, angle, i), pick);
            fish(frame, p, angle, 1, false);
        }
    }
}

void boat_archipelago_evaluate(const BoatGeneratedWorld *world, BoatWater water, double time,
    Vector3 player, Vector3 velocity, const Saltvik *saltvik, WaterfrontSceneFrame *frame)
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
    waterfront_traffic_evaluate_scene(life, water, time, &frame->traffic);
    waterfront_boating_gulls_scene(life, time, player, velocity, frame);
    for (int i = 0; i < frame->gull_count; ++i) {
        BoatVec3 p = frame->gulls[i][0].position;
        float lift
            = fmaxf(0, boat_generated_ground(&world->ground, (BoatVec2) { -p.x, p.z }) + 4 - p.y);
        for (int part = 0; part < WATERFRONT_GULL_PARTS; ++part)
            frame->gulls[i][part].position.y += lift;
    }
    for (size_t i = 0; world->residents && i < world->resident_count; ++i) {
        const BoatArchipelagoResident *r = &world->residents[i];
        BoatArchipelagoResidentPose pose = boat_archipelago_resident_pose(r, time);
        Vector3 position = pose.position;
        position.x = -position.x;
        if (Vector3DistanceSqr(position, player) > 600 * 600)
            continue;
        float heading = pose.heading;
        float stride = pose.walking ? (float)sin(remainder(time, 120) * 5 + i) * .32f : 0;
        person(frame, position, heading, stride, boat_color_to_rl(r->coat), r->carry, false);
        if (r->carry)
            part(frame, position, heading, (Vector3) { 0, 1.05f, .48f },
                (Vector3) { .65f, .45f, .45f }, (Color) { 151, 116, 71, 255 }, 0);
    }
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
    float rotation = (float)remainder(time, 8) * (2 * PI / 8);
    for (size_t lamp = 0; lamp < count; ++lamp) {
        for (int face = 0; face < 4; ++face) {
            if (frame->scenery_count >= (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0])))
                return;
            float angle = face * PI / 2;
            float gain = .4f + .6f * powf(fmaxf(0, cosf(angle - rotation)), 12);
            int i = frame->scenery_count++;
            frame->scenery[i].transform = (Transform3D) { .position
                = boat_vec3_from_rl(Vector3Add(boat_vec3_to_rl(lamps[lamp].position),
                    (Vector3) { sinf(angle) * (lamps[lamp].width / 2 + .035f), 0,
                        cosf(angle) * (lamps[lamp].width / 2 + .035f) })),
                .rotation = { 0, angle, 0 },
                .scale = { lamps[lamp].width, 2.6f, .04f } };
            frame->scenery[i].color = (Color) { 255 * gain, 228 * gain, 156 * gain, 255 };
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
        Color glass = boat_color_to_rl(building_window_glass(w->seed));
        for (int pane = 0; pane < 3; ++pane) {
            if (frame->scenery_count >= (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0])))
                return;
            Vector3 position = boat_vec3_to_rl(w->position);
            float width = w->width, height = w->height;
            Color tint = glass;
            if (pane) {
                position = Vector3Add(position, Vector3Scale(boat_vec3_to_rl(w->normal), .055f));
                position.y += (pane == 1 ? .25f : -.28f) * w->height;
                width -= .08f;
                height *= pane == 1 ? .42f : .40f;
                float shade = pane == 1 ? 1.2f : .8f;
                tint = (Color) { Clamp(glass.r * shade, 0, 255), Clamp(glass.g * shade, 0, 255),
                    Clamp(glass.b * shade, 0, 255), 255 };
            }
            int i = frame->scenery_count++;
            frame->scenery[i].transform = (Transform3D) { .position = boat_vec3_from_rl(position),
                .scale = { w->normal.x ? .09f : width, height, w->normal.x ? width : .09f } };
            if (w->normal.x && w->normal.z) // A turned facade (pilot bakes): yaw the pane.
                frame->scenery[i].transform
                    = (Transform3D) { .position = boat_vec3_from_rl(position),
                          .rotation = { 0, atan2f(w->normal.x, w->normal.z), 0 },
                          .scale = { width, height, .09f } };
            frame->scenery[i].color = waterfront_window_tint(tint, lit, &frame->lighting);
            frame->scenery[i].emissive = true;
        }
    }
}
