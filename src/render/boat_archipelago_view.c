#include "render/boat_archipelago_view.h"

#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_service.h"
#include "raymath.h"
#include "render/boat_raylib_types.h"
#include "scenery/building_windows.h"

#include <math.h>
#include <string.h>

BoatViewProps boat_archipelago_lighting(double time)
{
    return (BoatViewProps) { .lighting_cycle = isfinite(time),
        .lighting_hours = 12 + time * (24.0 / 900),
        .lighting_cycle_seconds = 900 };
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
    Color coat, float reach)
{
    Color trousers = { 51, 62, 70, 255 }, skin = { 186, 153, 117, 255 };
    part(frame, position, heading, (Vector3) { -.15f, .4f, 0 }, (Vector3) { .2f, .75f, .24f },
        trousers, stride);
    part(frame, position, heading, (Vector3) { .15f, .4f, 0 }, (Vector3) { .2f, .75f, .24f },
        trousers, -stride);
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

// Lift three fish off the line into the box, then hang them one by one on the near
// rail. While the worker returns, the fish settle back against the baked stockfish.
static void saltvik_catch(WaterfrontSceneFrame *frame, const BoatSceneBerth *berth, Vector3 hook,
    Vector3 crate, float angle, float caught, float home)
{
    float dry = ease(home, 37, 51);
    for (int i = 0; i < 3; ++i) {
        float size = ease(caught, -4.5f + .5f * i, -4 + .5f * i) - dry;
        if (size <= 0)
            continue;
        float pack = ease(caught, -3.2f + .6f * i, -1.5f + .6f * i);
        Vector3 line = hook;
        line.y -= .35f + .53f * i;
        Vector3 fish = Vector3Add(
            crate, Vector3Transform((Vector3) { (i - 1) * .25f, .32f, 0 }, MatrixRotateY(angle)));
        fish = Vector3Lerp(line, fish, pack);
        float rail = ease(home, 23 + i, 24 + i);
        // Keep the silvery bodies clear of the stockfish until they start drying.
        Vector3 rack = landing(berth, 10.63f + i * .48f, 17.25f + .27f * dry, 1.24f);
        fish = Vector3Lerp(fish, rack, rail);
        fish.y += 1.3f * rail * (1 - rail);
        float pitch = -PI / 2 * pack * (1 - rail);
        Vector3 axis
            = Vector3Transform((Vector3) { 0, cosf(pitch), sinf(pitch) }, MatrixRotateY(angle));
        Vector3 end = Vector3Scale(axis, .28f * size);
        beam(frame, Vector3Subtract(fish, end), Vector3Add(fish, end), .24f * size,
            (Color) { 221, 246, 250, 255 });
        part(frame, Vector3Add(fish, end), home >= 26 ? berth->heading : angle, Vector3Zero(),
            Vector3Scale((Vector3) { .25f, .14f, .14f }, size), (Color) { 64, 112, 137, 255 }, 0);
    }
}

static void saltvik_work(const BoatSceneDefinition *life, const WaterfrontServiceHull *hull,
    Transform3D pose, double time, Vector3 player, WaterfrontSceneFrame *frame)
{
    const BoatSceneService *s = &life->services[hull->service];
    if (s->kind != BOAT_SERVICE_RESIDENT || strcmp(s->vessel, "saltvik_skiff")
        || strcmp(s->route, "saltvik_fishing") || strcmp(s->berth, "saltvik_landing"))
        return;
    const BoatSceneBerth *berth = boat_scene_find_berth(life, s->berth);
    int route = boat_scene_find_route(life, s->route);
    if (!berth || route < 0 || Vector3DistanceSqr(landing(berth, 0, 0, 0), player) > 600 * 600)
        return;
    const BoatRoutePath *path = &life->traffic.actors[route].open_path;
    uint64_t begin, end, total;
    if (!boat_service_dock_interval(path, 0, &begin, &end)
        || !boat_route_path_validate(path, &total))
        return;
    BoatServiceDefinition service = boat_scene_service_definition(s);
    uint64_t tick = waterfront_service_tick(time);
    uint64_t start = boat_service_run_start(&service, tick);
    // Clamp before the first departure and let the last run settle at rest indefinitely.
    double seconds = boat_tick_seconds(tick > start ? tick - start : 0);
    // Signed seconds from the start of fishing, end of fishing and return to berth.
    float fishing = seconds - boat_tick_seconds(begin);
    float caught = seconds - boat_tick_seconds(end);
    float home = seconds - boat_tick_seconds(total);

    // Pay out the line at the fishing stop. Lift and swing the catch in over the stern.
    float cast = ease(fishing, 0, 1.4f) - ease(caught, -2.6f, -.8f);
    float haul = ease(caught, -4.5f, -2.6f);
    float lift = cast > 0 ? Lerp(.5f + .5f * sinf(3 * fishing), 1, haul) : 0;
    float pass = ease(home, 0, .8f) - ease(home, 2.4f, 4);
    float turn = ease(home, 1.1f, 1.9f);
    float facing = hull->heading + PI + PI / 2 * (cast + pass * (2 - turn));
    float floor = hull->spec.freeboard * .62f;
    Vector3 sailor = boat_vec3_to_rl(
        boat_model_point(pose, (BoatVec3) { -.3f * turn * pass, floor, .42f + .2f * pass }));
    Vector3 hand = person(frame, sailor, facing, 0, (Color) { 238, 66, 27, 255 },
        cast * (1 + lift) + pass * (1 + ease(home, 1, 2)));
    part(frame, sailor, facing, (Vector3) { 0, 1.76f, .04f }, (Vector3) { .41f, .16f, .5f }, GOLD,
        0);
    Vector3 hook = cast > 0 ? cast_line(frame, hand, facing, cast, lift, haul) : hand;

    // Turn with the load before setting off. Retrace the same two walks empty-handed.
    float walk = Clamp(home - 4, 0, 17) - Clamp(home - 29, 0, 17);
    float along = Clamp(walk / 6, 0, 1), across = Clamp((walk - 6) / 11, 0, 1);
    Vector3 worker = landing(berth, 3.2f + 8.7f * along - .52f * across, 16 * across, 0);
    float direction = berth->heading
        + PI / 2 * (1 - 2 * ease(home, 3, 4) + ease(walk, 5.5f, 6.5f) + 2 * ease(home, 28, 29));
    float stride = walk > 0 && walk < 17 ? .34f * sinf(2 * PI * walk) : 0;
    float carry = ease(home, 1.2f, 2.4f) - ease(home, 22, 23);
    float hang = home > 23 && home < 26 ? .5f - .5f * cosf(2 * PI * (home - 23)) : 0;
    person(frame, worker, direction, stride, GOLD, carry + 2 * hang);
    part(frame, worker, direction, (Vector3) { 0, 1.74f, 0 }, (Vector3) { .38f, .19f, .38f },
        (Color) { 29, 52, 72, 255 }, 0);

    // Nest empty boxes under the trestle. One bright box travels from bench to hands
    // to stack. Move it through the handoff even if a seek skips the entire voyage.
    Vector3 stack = landing(berth, 11.38f, 16.8f, .27f);
    Color blue = { 11, 156, 207, 255 };
    part(frame, stack, berth->heading, Vector3Zero(), (Vector3) { .94f, .54f, .68f }, blue, 0);
    float box = ease(fishing, 1, 3) - ease(home, 27, 28);
    if (fishing <= 1 || home >= 51)
        return;
    Vector3 bench = boat_vec3_to_rl(
        boat_model_point(pose, (BoatVec3) { 0, floor + .36f + .24f * box, 1.27f }));
    Vector3 held = Vector3Add(
        worker, Vector3Transform((Vector3) { 0, .97f, .53f }, MatrixRotateY(direction)));
    float pick = ease(home, .8f, 1.9f);
    Vector3 lifted
        = Vector3Add(sailor, Vector3Transform((Vector3) { 0, 1.34f, .55f }, MatrixRotateY(facing)));
    float toss = ease(home, 1.9f, 2.8f);
    Vector3 crate = Vector3Lerp(Vector3Lerp(bench, lifted, pick), held, toss);
    crate.y += 1.55f * toss * (1 - toss);
    Vector3 set = stack;
    set.y += .50f * box;
    float put = ease(home, 21, 22);
    crate = Vector3Lerp(crate, set, put);
    float angle = Lerp(hull->heading - PI / 2 * turn, direction - PI, toss);
    if (box > 0) {
        part(frame, crate, angle, Vector3Zero(), (Vector3) { .87f, .48f * box, .61f }, blue, 0);
        part(frame, crate, angle, (Vector3) { 0, .2f * box, 0 },
            (Vector3) { .92f, .1f * box, .66f }, (Color) { 116, 233, 240, 255 }, 0);
    }
    saltvik_catch(frame, berth, hook, crate, angle, caught, home);
}

void boat_archipelago_evaluate(const BoatGeneratedWorld *world, BoatWater water, double time,
    Vector3 player, Vector3 velocity, WaterfrontSceneFrame *frame)
{
    const BoatSceneDefinition *life = world->life;
    // The baked piers supply static collision. Borrow only authored hull recipes and poses;
    // the Gothenburg ferry, quay and furniture do not belong to this local marina.
    frame->harbor.modules_authored = true;
    frame->harbor.omit_ferry = true;
    // Hull slots: static (non-empty) berths in order, then M4 service vessels, as the harbor frame
    // does. A vessel keeps its slot while absent so renderer models stay indexed consistently.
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
        saltvik_work(life, &hull, frame->harbor.boats[slot], time, player, frame);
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
        person(frame, position, heading, stride, boat_color_to_rl(r->coat), r->carry);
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
