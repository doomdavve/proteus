#include "render/boat_cargo_view.h"
#include "core/boat_cargo.h"
#include "core/boat_math.h"
#include "render/boat_dinghy.h"
#include "render/boat_water_mesh.h"
#include "render/waterfront.h"

#include <math.h>
#include <string.h>

static float coordinate(BoatVec3 p, int axis) { return axis == 0 ? p.x : axis == 1 ? p.y : p.z; }

static int clip(
    const BoatVec3 *input, int count, BoatVec3 *output, int axis, float edge, bool lower)
{
    int used = 0;
    BoatVec3 a = input[count - 1];
    float da = (coordinate(a, axis) - edge) * (lower ? 1 : -1);
    for (int i = 0; i < count; ++i) {
        BoatVec3 b = input[i];
        float db = (coordinate(b, axis) - edge) * (lower ? 1 : -1);
        if ((da > 0 && db < 0) || (da < 0 && db > 0))
            output[used++] = boat_vec3_lerp(a, b, da / (da - db));
        if (db >= 0)
            output[used++] = b;
        a = b;
        da = db;
    }
    return used;
}

bool boat_cargo_decal(BoatModel *out, const Mesh3D *receivers, BoatVec3 cargo,
    const BoatWater *rest_water, double now, BoatVec2 focus, BoatColor mask)
{
    const float half = .5f;
    for (size_t i = 0; i < receivers->triangle_count; ++i) {
        Triangle3D triangle = receivers->triangles[i];
        BoatVec3 p[12], q[12]; // A triangle clipped by five planes needs at most eight vertices.
        for (int j = 0; j < 3; ++j)
            p[j] = receivers->vertices[triangle.vertices[j]];
        if (fmaxf(p[0].x, fmaxf(p[1].x, p[2].x)) < cargo.x - half
            || fminf(p[0].x, fminf(p[1].x, p[2].x)) > cargo.x + half
            || fmaxf(p[0].z, fmaxf(p[1].z, p[2].z)) < cargo.z - half
            || fminf(p[0].z, fminf(p[1].z, p[2].z)) > cargo.z + half)
            continue;
        if (rest_water) {
            for (int j = 0; j < 3; ++j) {
                float distance = boat_vec2_dist((BoatVec2) { p[j].x, p[j].z }, focus);
                float fade = boat_clamp((distance - BOAT_WATER_PATCH_FULL)
                        / (BOAT_WATER_PATCH_RADIUS - BOAT_WATER_PATCH_FULL),
                    0, 1);
                fade = 1 - fade * fade * (3 - 2 * fade);
                p[j].y = boat_water_query_borrowed(rest_water, (BoatVec2) { -p[j].x, p[j].z }, now)
                             .height
                    * fade;
            }
        }
        BoatVec3 normal = boat_vec3_cross(boat_vec3_sub(p[1], p[0]), boat_vec3_sub(p[2], p[0]));
        float length = boat_vec3_len(normal);
        if (length < .000001f || normal.y < .15f * length)
            continue;
        int count = clip(p, 3, q, 0, cargo.x - half, true);
        if (!count)
            continue;
        count = clip(q, count, p, 0, cargo.x + half, false);
        if (!count)
            continue;
        count = clip(p, count, q, 2, cargo.z - half, true);
        if (!count)
            continue;
        count = clip(q, count, p, 2, cargo.z + half, false);
        if (!count)
            continue;
        count = clip(p, count, q, 1, cargo.y - BOAT_CARGO_HALF + .08f, false);
        if (count < 3)
            continue;
        BoatColor color = mask;
        if (!mask.a) {
            float gap = cargo.y - BOAT_CARGO_HALF - q[0].y;
            float factor = boat_lerp(.32f, .6f, boat_clamp(gap / 4, 0, 1));
            BoatColor albedo = rest_water || !triangle.color.a ? (BoatColor) { 45, 79, 104, 255 }
                                                               : triangle.color;
            color = (BoatColor) { (uint8_t)(albedo.r * factor), (uint8_t)(albedo.g * factor),
                (uint8_t)(albedo.b * factor), 255 };
        }
        for (int j = 0; j < count; ++j)
            q[j].y += .012f; // A small separation from the exact receiver, not a wave-height guess.
        for (int j = 1; j + 1 < count; ++j)
            boat_model_triangle(out, q[0], q[j], q[j + 1], color);
        if (out->overflow)
            return false;
    }
    return true;
}

// The sandbox's work-site, crate and crane geometry, shared by the harness and the game (SV1e).
static const BoatColor yellow = { 241, 183, 57, 255 }, teal = { 45, 116, 127, 255 };
static const BoatColor ink = { 20, 31, 42, 255 }, green = { 99, 216, 156, 255 };

static const BoatCargoCrane *active_crane(const BoatCargoView *v)
{
    return &v->sandbox->cranes[v->sandbox->active];
}

static void box(BoatModel *m, BoatVec3 p, BoatVec3 size, BoatColor color)
{
    boat_model_box(m, p, size, color);
}

static void boat_box(BoatModel *m, const Boat *boat, BoatVec3 p, BoatVec3 size, BoatColor color)
{
    size_t first = m->mesh.triangle_count * 3;
    boat_model_box(m, p, size, color);
    for (size_t i = first; i < m->mesh.triangle_count * 3; ++i)
        m->vertices[i] = boat_pose_attachment(boat, m->vertices[i]);
}

// The scene mesh is built relative to the first site's berth, which boat_cargo_view_scene() adds
// back last.
static BoatVec3 site_vertex(const BoatCargoView *v, const BoatCargoCrane *c, BoatVec3 local)
{
    return boat_vec3_add(boat_cargo_site_direction(c, local),
        boat_vec3_sub(c->origin, v->sandbox->cranes[0].origin));
}

static void to_site(const BoatCargoView *v, BoatModel *m, size_t first, const BoatCargoCrane *c)
{
    for (size_t i = first; i < m->mesh.triangle_count * 3; ++i)
        m->vertices[i] = site_vertex(v, c, m->vertices[i]);
}

static BoatVec3 berth_point(const BoatCargoView *v, const BoatCargoCrane *c, float x, float z)
{
    BoatVec3 p = boat_cargo_site_point(c, (BoatVec3) { x, 0, z });
    p.y = boat_water_query_borrowed(
              &v->world->water, (BoatVec2) { -p.x, p.z }, boat_tick_seconds(v->tick))
              .height
        + .1f;
    return boat_vec3_sub(p, v->sandbox->cranes[0].origin);
}

static void berth_line(const BoatCargoView *v, const BoatCargoCrane *c, BoatModel *m, float ax,
    float az, float bx, float bz, BoatColor color)
{
    boat_model_beam(m, berth_point(v, c, ax, az), berth_point(v, c, bx, bz), .065f, color);
}

// A site's platform and crane, or a low non-crane timber mooring quay (CL1b).
static void site_parts(const BoatCargoView *v, BoatModel *m, unsigned index)
{
    const BoatCargoSandbox *s = v->sandbox;
    const BoatCargoCrane *crane = &s->cranes[index];
    size_t first = m->mesh.triangle_count * 3;
    if (crane->preset == BOAT_SCENE_WORK_QUAY) {
        // Low Nordic stone-and-timber mooring quay with fenders, iron bollards and a parcel bench.
        BoatColor stone = { 118, 124, 122, 255 };
        BoatColor timber = { 156, 118, 78, 255 };
        BoatColor post = { 186, 86, 54, 255 };
        box(m, (BoatVec3) { -5, -.15f, 1 }, (BoatVec3) { 2.8f, 1.55f, 6 }, stone);
        box(m, (BoatVec3) { -5, .69f, 1 }, (BoatVec3) { 2.95f, .14f, 6.1f }, timber);
        for (int i = 0; i < 4; ++i)
            box(m, (BoatVec3) { -3.52f, .52f, -1.5f + i * 1.5f }, (BoatVec3) { .09f, .28f, .55f },
                ink);
        // Two iron mooring bollards along the quay edge, aligned with the mooring lines.
        box(m, (BoatVec3) { -3.65f, .88f, -1.1f }, (BoatVec3) { .22f, .24f, .22f }, ink);
        box(m, (BoatVec3) { -3.65f, .88f, 2.2f }, (BoatVec3) { .22f, .24f, .22f }, ink);
        // Small wooden parcel bench and harbour sign post at the far end of the quay.
        box(m, (BoatVec3) { -5.4f, .96f, 0.4f }, (BoatVec3) { .85f, .4f, 1.4f },
            (BoatColor) { 126, 92, 62, 255 });
        box(m, (BoatVec3) { -5.7f, 1.65f, 3.2f }, (BoatVec3) { .14f, 1.8f, .14f }, post);
        box(m, (BoatVec3) { -5.7f, 2.35f, 3.2f }, (BoatVec3) { .55f, .32f, .16f }, yellow);
        to_site(v, m, first, crane);
        return;
    }
    bool receiving = crane->preset == BOAT_SCENE_WORK_RECEIVING_PLATFORM;
    box(m, (BoatVec3) { -5, 0, 1 }, (BoatVec3) { 3, 2, 6 }, (BoatColor) { 126, 134, 132, 255 });
    box(m, (BoatVec3) { -5, 1.01f, 0 }, (BoatVec3) { 2, .03f, 2.8f },
        receiving ? (BoatColor) { 220, 207, 144, 255 } : teal);
    for (int side = -1; receiving && side <= 1; side += 2) {
        box(m, (BoatVec3) { -5 + side * .95f, 1.03f, 0 }, (BoatVec3) { .1f, .03f, 2.8f }, yellow);
        box(m, (BoatVec3) { -5, 1.03f, side * 1.35f }, (BoatVec3) { 2, .03f, .1f }, yellow);
    }
    for (int i = 0; i < 4; ++i)
        box(m, (BoatVec3) { -3.48f, .85f, -1.5f + i * 1.5f }, (BoatVec3) { .07f, .25f, .6f },
            yellow);
    box(m, (BoatVec3) { -4, 1.3f, 3 }, (BoatVec3) { .9f, .6f, .9f }, ink);
    box(m, (BoatVec3) { -4, 3.3f, 3 }, (BoatVec3) { .35f, 4.4f, .35f }, yellow);
    BoatVec3 hook = index == s->active
        ? boat_cargo_hook(s)
        : boat_vec3_sub(boat_cargo_tip(crane), (BoatVec3) { 0, crane->rope, 0 });
    BoatVec3 tip = boat_cargo_site_local(crane, boat_cargo_tip(crane));
    hook = boat_cargo_site_local(crane, hook);
    boat_model_beam(m, (BoatVec3) { -4, 5.5f, 3 }, tip, .22f, yellow);
    boat_model_beam(m, (BoatVec3) { -4, 4.6f, 3 }, tip, .07f, ink);
    boat_model_beam(m, tip, hook, .035f, ink);
    box(m, hook, (BoatVec3) { .16f, .23f, .16f }, yellow);
    to_site(v, m, first, crane);
}

// One evaluated mesh for both renderers, including rope, cargo and support markers.
size_t boat_cargo_view_scene(const BoatCargoView *v, BoatModel *m)
{
    const BoatCargoSandbox *s = v->sandbox;
    BoatVec3 origin = s->cranes[0].origin;
    BoatCargo cargo = s->cargo;
    cargo.position = boat_vec3_sub(cargo.position, origin);
    const BoatCargo *c = &cargo;
    boat_model_begin(m);
    for (unsigned i = 0; i < s->crane_count; ++i)
        if (!s->cranes[i].hidden)
            site_parts(v, m, i);

    Boat local_boat = *v->boat;
    local_boat.position = boat_vec2_sub(local_boat.position, boat_cargo_berth(&s->cranes[0]));
    const Boat *b = &local_boat;
    if (s->boat.model == BOAT_SCENE_WORK_MODEL_FLAT_DECK) {
        boat_box(m, b, (BoatVec3) { 0, .18f, 0 }, (BoatVec3) { 2.6f, .85f, 4.6f }, teal);
        boat_box(m, b, (BoatVec3) { 0, .69f, 0 }, (BoatVec3) { 2.6f, .12f, 3.8f },
            (BoatColor) { 176, 151, 106, 255 });
        boat_box(m, b, (BoatVec3) { 0, 1.05f, -1.95f }, (BoatVec3) { 1.1f, .8f, .45f }, ink);
        boat_box(m, b, (BoatVec3) { 0, .45f, 2.4f }, (BoatVec3) { .5f, .7f, .5f }, ink);
        for (int side = -1; side <= 1; side += 2) {
            boat_box(
                m, b, (BoatVec3) { side * 1.32f, .35f, -.9f }, (BoatVec3) { .14f, .45f, .6f }, ink);
            boat_box(
                m, b, (BoatVec3) { side * 1.32f, .35f, 1.1f }, (BoatVec3) { .14f, .45f, .6f }, ink);
            if (s->boat.has_deck)
                boat_box(m, b, boat_cargo_deck_aim_point(side < 0 ? 2 : 3),
                    (BoatVec3) { .85f, .025f, .85f }, (BoatColor) { 220, 207, 144, 255 });
        }
        if (s->moored) {
            boat_model_beam(m, site_vertex(v, active_crane(v), (BoatVec3) { -3.4f, 1, -1 }),
                boat_pose_attachment(b, (BoatVec3) { -1.25f, .8f, -1 }), .04f, yellow);
            boat_model_beam(m, site_vertex(v, active_crane(v), (BoatVec3) { -3.4f, 1, 1.5f }),
                boat_pose_attachment(b, (BoatVec3) { -1.25f, .8f, 1.5f }), .04f, yellow);
        }
    } else {
        static BoatModel hull_mesh; // Large; view evaluation is single-threaded.
        if (boat_model_generate(&hull_mesh, s->boat.visual)) {
            for (size_t i = 0; i < hull_mesh.mesh.triangle_count; ++i) {
                Triangle3D t = hull_mesh.mesh.triangles[i];
                boat_model_triangle(m, boat_pose_attachment(b, hull_mesh.vertices[t.vertices[0]]),
                    boat_pose_attachment(b, hull_mesh.vertices[t.vertices[1]]),
                    boat_pose_attachment(b, hull_mesh.vertices[t.vertices[2]]), t.color);
            }
        }
        if (s->moored) {
            float quay_y = active_crane(v)->preset == BOAT_SCENE_WORK_QUAY ? .86f : 1.0f;
            float line_x = -s->boat.hull.half_beam;
            float line_y = s->boat.visual.freeboard > 0 ? s->boat.visual.freeboard : .65f;
            float fore_z = fminf(1.0f, s->boat.hull.bow * .6f);
            float aft_z = fminf(1.5f, s->boat.hull.stern * .65f);
            boat_model_beam(m,
                site_vertex(v, active_crane(v), (BoatVec3) { -3.55f, quay_y, -1.1f }),
                boat_pose_attachment(b, (BoatVec3) { line_x, line_y, -fore_z }), .04f, yellow);
            boat_model_beam(m, site_vertex(v, active_crane(v), (BoatVec3) { -3.55f, quay_y, 2.2f }),
                boat_pose_attachment(b, (BoatVec3) { line_x, line_y, aft_z }), .04f, yellow);
        }
    }
    if (s->parcel.carried) {
        // CL1b: a tied parcel resting neatly on the forward skiff bench (or flat-deck bow).
        float py = s->boat.has_deck
            ? s->boat.deck_y + .17f
            : (s->boat.visual.freeboard > 0 ? s->boat.visual.freeboard * .72f : .48f) + .16f;
        float pz = s->boat.has_deck ? -.7f : -.55f;
        boat_box(m, b, (BoatVec3) { 0, py, pz }, (BoatVec3) { .48f, .32f, .40f },
            (BoatColor) { 205, 152, 86, 255 });
        boat_box(m, b, (BoatVec3) { 0, py, pz }, (BoatVec3) { .50f, .05f, .07f }, yellow);
        boat_box(m, b, (BoatVec3) { 0, py, pz }, (BoatVec3) { .07f, .34f, .42f }, yellow);
    }
    size_t receivers = m->mesh.triangle_count;
    if (s->has_crate) {
        size_t start = receivers * 3;
        box(m, (BoatVec3) { 0 }, (BoatVec3) { .8f, .8f, .8f },
            c->state == BOAT_CARGO_SECURED ? green : (BoatColor) { 196, 111, 59, 255 });
        box(m, (BoatVec3) { 0, -.32f, 0 }, (BoatVec3) { .92f, .12f, .92f },
            (BoatColor) { 116, 78, 50, 255 });
        box(m, (BoatVec3) { 0, .05f, -.405f }, (BoatVec3) { .18f, .45f, .025f }, yellow);
        BoatMat4 rotation = boat_mat4_rotate_xyz(c->rotation);
        for (size_t i = start; i < m->mesh.triangle_count * 3; ++i)
            m->vertices[i]
                = boat_vec3_add(c->position, boat_vec3_transform(m->vertices[i], rotation));
        if (c->state == BOAT_CARGO_SECURED) {
            for (int side = -1; side <= 1; side += 2)
                boat_model_beam(m, boat_pose_attachment(b, (BoatVec3) { side * 1.2f, .78f, .65f }),
                    (BoatVec3) { c->position.x, c->position.y + .43f, c->position.z }, .04f, ink);
        }
    }
    BoatCargoMoorStatus berth = boat_cargo_moor_status(s, v->boat);
    for (unsigned i = 0; i < s->crane_count; ++i) {
        const BoatCargoCrane *crane = &s->cranes[i];
        if (crane->hidden)
            continue;
        BoatColor berth_color = berth.site == i && berth.reason == BOAT_CARGO_MOOR_READY
            ? green
            : (BoatColor) { 178, 220, 220, 255 };
        // The outline marks the actual final hull pose; the bow arrow faces the site heading.
        bool flat = s->boat.model == BOAT_SCENE_WORK_MODEL_FLAT_DECK;
        float bx = flat ? 1.45f : s->boat.hull.half_beam + .15f;
        float bfront = flat ? -2.45f : -(s->boat.hull.bow + .15f);
        float bback = flat ? 2.45f : s->boat.hull.stern + .15f;
        berth_line(v, crane, m, -bx, bfront, bx, bfront, berth_color);
        berth_line(v, crane, m, -bx, bback, bx, bback, berth_color);
        berth_line(v, crane, m, -bx, bfront, -bx, bback, berth_color);
        berth_line(v, crane, m, bx, bfront, bx, bback, berth_color);
        berth_line(v, crane, m, 0, bfront - .75f, -.5f, bfront - .15f, berth_color);
        berth_line(v, crane, m, 0, bfront - .75f, .5f, bfront - .15f, berth_color);
        berth_line(v, crane, m, 0, bfront - .75f, 0, bfront + .25f, berth_color);
        // Turning references and a berth approach, away from the work surface.
        size_t first = m->mesh.triangle_count * 3;
        for (int side = -1; side <= 1; side += 2) {
            box(m, (BoatVec3) { side * 11, .35f, -18 }, (BoatVec3) { .5f, .8f, .5f }, yellow);
        }
        to_site(v, m, first, crane);
    }
    for (size_t i = 0; i < m->mesh.triangle_count * 3; ++i)
        m->vertices[i] = boat_vec3_add(m->vertices[i], origin);
    return receivers;
}

static bool site_camera_clear(const BoatCargoView *v, BoatVec3 p)
{
    for (unsigned i = 0; i < v->sandbox->crane_count; ++i) {
        const BoatCargoCrane *crane = &v->sandbox->cranes[i];
        if (crane->hidden)
            continue;
        BoatVec3 q = boat_cargo_site_local(crane, p);
        if (q.x > -7 && q.x < -3 && q.z > -2.5f && q.z < 4.5f && q.y < 1.5f)
            return false;
        if (q.x > -4.6f && q.x < -3.4f && q.z > 2.4f && q.z < 3.6f && q.y < 6)
            return false;
        BoatVec3 a = boat_cargo_site_point(crane, (BoatVec3) { -4, 5.5f, 3 });
        BoatVec3 b = boat_cargo_tip(crane), axis = boat_vec3_sub(b, a);
        float t
            = boat_clamp(boat_vec3_dot(boat_vec3_sub(p, a), axis) / boat_vec3_len_sqr(axis), 0, 1);
        if (boat_vec3_dist(p, boat_vec3_add(a, boat_vec3_scale(axis, t))) <= .6f)
            return false;
    }
    return true;
}

View3D boat_cargo_view_camera(const BoatCargoView *v, const WaterfrontScenery *scenery)
{
    BoatVec3 centre = boat_cargo_site_point(active_crane(v), (BoatVec3) { -2, 2.2f, 1 });
    BoatVec3 eye = boat_cargo_site_point(active_crane(v), (BoatVec3) { 8.5f, 9, 12 });
    if (!v->crane_view) {
        centre = boat_pose_attachment(v->boat, (BoatVec3) { 0, 1, 0 });
        eye = boat_vec3_add(
            centre, (BoatVec3) { sinf(v->boat->heading) * 13, 9, cosf(v->boat->heading) * 13 });
    }
    if (v->world->definition->mapped) {
        BoatVec3 safe = centre;
        for (int i = 1; i <= 80; ++i) {
            BoatVec3 p = boat_vec3_lerp(centre, eye, i / 80.0f);
            if (!site_camera_clear(v, p) || !waterfront_scenery_clear(scenery, p, .45f)
                || !waterfront_harbor_camera_clear_scene(v->world->scene, p, .45f)
                || !waterfront_traffic_camera_clear_scene(
                    v->world->scene, p, boat_tick_seconds(v->tick), .45f))
                break;
            safe = p;
        }
        eye = boat_vec3_dist(safe, centre) > .05f ? safe
                                                  : boat_vec3_add(centre, (BoatVec3) { 0, .6f, 0 });
    }
    return (View3D) { eye, centre, { 0, 1, 0 }, 55 * BOAT_DEG2RAD, .1f,
        v->world->definition->mapped ? 4500 : 240 };
}

void boat_cargo_view_water(const BoatCargoView *v, BoatModel *m)
{
    // A small finite basin patch. Water queries share the physical ambient/player wakes.
    boat_model_begin(m);
    float cx = -v->boat->position.x, cz = v->boat->position.y;
    for (int z = -10; z < 10; ++z)
        for (int x = -10; x < 10; ++x) {
            BoatVec3 p[4] = { { cx + x * 5, 0, cz + z * 5 }, { cx + x * 5, 0, cz + (z + 1) * 5 },
                { cx + (x + 1) * 5, 0, cz + (z + 1) * 5 }, { cx + (x + 1) * 5, 0, cz + z * 5 } };
            for (int i = 0; i < 4; ++i)
                p[i].y = boat_water_query_borrowed(
                    &v->world->water, (BoatVec2) { -p[i].x, p[i].z }, boat_tick_seconds(v->tick))
                             .height;
            boat_model_quad(m, p[0], p[1], p[2], p[3],
                (x + z) % 2 ? (BoatColor) { 45, 107, 122, 255 }
                            : (BoatColor) { 48, 113, 127, 255 });
        }
}

WaterfrontLighting boat_cargo_view_work_lighting(WaterfrontLighting light)
{
    light.cpu_ambient = fmaxf(light.cpu_ambient, .8f * boat_clamp(light.window_light, 0, 1));
    return light;
}

BoatColor boat_cargo_view_lit(
    const WaterfrontLighting *light, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color)
{
    BoatVec3 normal = boat_vec3_norm(boat_vec3_cross(boat_vec3_sub(b, a), boat_vec3_sub(c, a)));
    float brightness = light->cpu_ambient
        + light->cpu_direct
            * fmaxf(0, boat_vec3_dot(normal, waterfront_lighting_light_direction(light)));
    color.r = (unsigned char)(color.r * boat_clamp(brightness * light->cpu_tint.x, 0, 1));
    color.g = (unsigned char)(color.g * boat_clamp(brightness * light->cpu_tint.y, 0, 1));
    color.b = (unsigned char)(color.b * boat_clamp(brightness * light->cpu_tint.z, 0, 1));
    return color;
}

static void tied_parcel(BoatModel *m, const Boat *boat, BoatVec3 at, float size)
{
    const BoatColor string = { 112, 72, 38, 255 };
    boat_box(m, boat, at, (BoatVec3) { .62f * size, .44f * size, .52f * size },
        (BoatColor) { 205, 152, 86, 255 });
    boat_box(m, boat, at, (BoatVec3) { .64f * size, .46f * size, .07f * size }, string);
    boat_box(m, boat, at, (BoatVec3) { .07f * size, .46f * size, .54f * size }, string);
}

void boat_cargo_view_dinghy(BoatModel *m, const Boat *boat, double time, bool parcel)
{
    boat_dinghy(m, boat, time);
    if (parcel) // On the forward bench beside Pip, clear of the stowed oar.
        tied_parcel(m, boat, (BoatVec3) { .29f, .53f, -.82f }, .56f);
}

void boat_cargo_view_fishing(BoatModel *m, const Boat *boat, double time, bool parcel)
{
    boat_fishing(m, boat, time);
    if (parcel)
        tied_parcel(m, boat, (BoatVec3) { .34f, .81f, 2.26f }, 1);
}

void boat_cargo_view_moored(BoatModel *m, const Boat *boat, const BoatCargoWorkboat *workboat)
{
    // As made, one for each boat that a package can lend, as they may all lie at one quay. Large;
    // view evaluation is single-threaded.
    static struct {
        BoatModel hull;
        BoatModelSpec spec;
    } made[BOAT_SCENE_WORK_BOATS];
    static unsigned count, next;
    unsigned at = 0;
    while (at < count && !boat_model_spec_equal(&made[at].spec, &workboat->visual))
        ++at;
    if (at == count) {
        at = next;
        next = (next + 1) % BOAT_SCENE_WORK_BOATS;
        count += count < BOAT_SCENE_WORK_BOATS;
        // The picture is mirrored, so her name is too.
        boat_model_generate_oriented(&made[at].hull, workboat->visual, true);
        made[at].spec = workboat->visual;
    }
    const BoatModel *hull = &made[at].hull;
    for (size_t i = 0; i < hull->mesh.triangle_count; ++i) {
        const Triangle3D t = hull->mesh.triangles[i];
        boat_model_triangle(m, boat_pose_attachment(boat, hull->vertices[t.vertices[0]]),
            boat_pose_attachment(boat, hull->vertices[t.vertices[1]]),
            boat_pose_attachment(boat, hull->vertices[t.vertices[2]]), t.color);
    }
}

void boat_cargo_view_boat(
    BoatModel *m, const Boat *boat, const BoatCargoWorkboat *workboat, bool parcel)
{
    BoatVec3 at = { 0, .95f, .75f };
    float size = 1;
    boat_model_begin(m);
    if (workboat) {
        boat_cargo_view_moored(m, boat, workboat);
        size = workboat->visual.beam / 1.5f; // As much more as there is room for.
        at = (BoatVec3) { 0, workboat->visual.freeboard + .22f * size,
            workboat->visual.length * .28f };
    }
    if (parcel)
        tied_parcel(m, boat, at, size);
}
