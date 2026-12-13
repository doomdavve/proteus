#include "core/waterfront_harbor.h"

#include "core/waterfront_outer.h"
#include "core/waterfront_service.h"

#include "core/boat_math.h"

#include <math.h>
#include <string.h>

// Artistic berth placements beside mapped quays, not surveyed marina facilities.
// The central basin axis and the existing launch's X=12 route remain open.
static const WaterfrontBerth berths[WATERFRONT_HARBOR_BOATS] = {
    { "skiff", BOAT_MODEL_SKIFF, BOAT_SCENE_BERTH_SKIFF, BOAT_SCENE_MOORING_PONTOON,
        { -13, 0, 167 }, -BOAT_PI / 2, { 0 }, false },
    { "runabout", BOAT_MODEL_RUNABOUT, BOAT_SCENE_BERTH_RUNABOUT, BOAT_SCENE_MOORING_PONTOON,
        { -13, 0, 173 }, -BOAT_PI / 2, { 0 }, false },
    { "sailboat", BOAT_MODEL_SAILBOAT, BOAT_SCENE_BERTH_SAILBOAT, BOAT_SCENE_MOORING_PONTOON,
        { -13, 0, 179 }, -BOAT_PI / 2, { 0 }, false },
    { "cruiser", BOAT_MODEL_CRUISER, BOAT_SCENE_BERTH_CRUISER, BOAT_SCENE_MOORING_PONTOON,
        { -13, 0, 185 }, -BOAT_PI / 2, { 0 }, false },
    { "speedboat", BOAT_MODEL_SPEEDBOAT, BOAT_SCENE_BERTH_SPEEDBOAT, BOAT_SCENE_MOORING_PONTOON,
        { -13, 0, 191 }, -BOAT_PI / 2, { 0 }, false },
    { "sailboat_7m", BOAT_MODEL_SAILBOAT, BOAT_SCENE_BERTH_SAILBOAT_7M, BOAT_SCENE_MOORING_PONTOON,
        { -13, 0, 197 }, -BOAT_PI / 2, { 0 }, false },
    { "workboat", BOAT_MODEL_WORKBOAT, BOAT_SCENE_BERTH_WORKBOAT, BOAT_SCENE_MOORING_QUAY,
        { 44, 0, 35 }, -.10f, { 0 }, false },
};
static const BoatVec3 dock_center = { -20, 0, 182 };
// The user asked for a Stena Line ferry "docked right across the Eriksbergs crane" (A3.5e): an
// authored berth on the quay facing the crane, not the real terminal, clear of the race start
// and the traffic circuits, 2-7 m off the mapped bank (its bollards stand 12 m off the hull's
// quay side to reach land). Size and draught are Stena Danica's (154.89 x 28.04 m, 6.31 m); the
// height, decks and colours are read from photos. The name is a made-up line's, so the real
// company's name and logo are not reproduced. The bow points upstream, so the river side shows
// the name reading from bow to stern, as in the user's photo.
static const WaterfrontFerry ferry = { { 237, 0, -376 }, 2.865f, 155, 28, 6.3f, 34 };
static const BoatColor timber = { 154, 123, 84, 255 };
static const BoatColor rubber = { 44, 52, 55, 255 };
static const BoatColor steel = { 128, 144, 146, 255 };
static BoatModel boats[BOAT_SCENE_BERTH_RECIPES], pontoon, quay, ferry_model;
static bool initialized;

const WaterfrontBerth *waterfront_harbor_berths(void) { return berths; }
const WaterfrontFerry *waterfront_harbor_ferry(void) { return &ferry; }

unsigned waterfront_harbor_berth_count(const BoatSceneDefinition *scene)
{
    if (!scene || !scene->berths_present)
        return WATERFRONT_HARBOR_BOATS;
    return scene->berth_count < BOAT_SCENE_BERTHS ? scene->berth_count : BOAT_SCENE_BERTHS;
}

WaterfrontBerth waterfront_harbor_berth_at(const BoatSceneDefinition *scene, unsigned index)
{
    if (scene && scene->berths_present) {
        if (index >= scene->berth_count || index >= BOAT_SCENE_BERTHS)
            return (WaterfrontBerth) { 0 };
        const BoatSceneBerth *source = &scene->berths[index];
        WaterfrontBerth out = { .kind = boat_scene_berth_kind((BoatSceneBerthRecipe)source->recipe),
            .recipe = source->recipe,
            .mooring = source->mooring,
            .position = { -source->x, 0, source->z },
            .heading = source->heading,
            .empty = source->empty };
        out.appearance = source->appearance;
        memcpy(out.id, source->id, sizeof(out.id));
        return out;
    }
    return index < WATERFRONT_HARBOR_BOATS ? berths[index] : (WaterfrontBerth) { 0 };
}

BoatModelSpec waterfront_harbor_berth_spec(const WaterfrontBerth *berth)
{
    if (!berth)
        return (BoatModelSpec) { 0 };
    BoatSceneBerth source = { .recipe = berth->recipe, .appearance = berth->appearance };
    return boat_scene_berth_resolve(&source);
}

BoatModelSpec waterfront_harbor_spec(int index)
{
    return index >= 0 && index < WATERFRONT_HARBOR_BOATS
        ? waterfront_harbor_berth_spec(&berths[index])
        : (BoatModelSpec) { 0 };
}

// Five-row pixel capitals, as the cafe's KAFFE sign; '#' is a filled cell, '|' ends a row.
static const char *glyph(char c)
{
    switch (c) {
    case 'V':
        return "#...#|#...#|.#.#.|.#.#.|..#..";
    case 'G':
        return "###|#..|#.#|#.#|###";
    case 'E':
        return "###|#..|##.|#..|###";
    case 'N':
        return "#..#|##.#|#.##|#..#|#..#";
    case 'A':
        return ".#.|#.#|###|#.#|#.#";
    case 'L':
        return "#..|#..|#..|#..|###";
    case 'I':
        return "#|#|#|#|#";
    default:
        return "..|..|..|..|..";
    }
}

// Lettering on one hull side (SIDE: +1 river, -1 quay), reading from bow to stern as seen from
// that side. Cells are CELL metres; the text starts at local z = START and rows run down from TOP.
// Each run of filled cells is one outward panel just off the hull.
static void lettering(
    BoatModel *m, const char *text, int side, float start, float top, float cell, BoatColor color)
{
    float x = side * (ferry.beam * .5f + .05f);
    float column = 0;
    for (const char *c = text; *c; ++c) {
        int row = 0, at = 0, width = 0, run = -1;
        for (const char *q = glyph(*c);; ++q) {
            if (*q == '#' && run < 0)
                run = at;
            if (*q != '#' && run >= 0) {
                float y0 = top - (row + 1) * cell, y1 = top - row * cell;
                float z0 = start + side * (column + run) * cell;
                float z1 = start + side * (column + at) * cell;
                if (z0 > z1) {
                    float swap = z0;
                    z0 = z1;
                    z1 = swap;
                }
                if (side > 0)
                    boat_model_quad(m, (BoatVec3) { x, y0, z0 }, (BoatVec3) { x, y1, z0 },
                        (BoatVec3) { x, y1, z1 }, (BoatVec3) { x, y0, z1 }, color);
                else
                    boat_model_quad(m, (BoatVec3) { x, y0, z0 }, (BoatVec3) { x, y0, z1 },
                        (BoatVec3) { x, y1, z1 }, (BoatVec3) { x, y1, z0 }, color);
                run = -1;
            }
            if (!*q)
                break;
            if (*q == '|') {
                ++row;
                at = 0;
                continue;
            }
            if (++at > width)
                width = at;
        }
        column += width + 1;
    }
}

// Blocky ro-pax: bow at local -z, waterline at y = 0, river side +x.
static void build_ferry(BoatModel *m)
{
    const BoatColor white = { 236, 238, 240, 255 }, navy = { 27, 49, 104, 255 };
    const BoatColor antifouling = { 118, 46, 40, 255 }, glass = { 38, 52, 66, 255 };
    const BoatColor green = { 73, 168, 82, 255 }, orange = { 228, 112, 34, 255 };
    float l = ferry.length, b = ferry.beam, d = ferry.draft;
    boat_model_begin(m);
    // Hull: a square stern, a parallel body and a bow stepped narrower toward the stem.
    static const float bow_widths[] = { .86f, .7f, .52f, .32f, .14f };
    for (int i = 0; i < 6; ++i) {
        float front = -l * .5f + 30 - i * 5, back = i ? front + 5 : l * .5f;
        float width = i ? b * bow_widths[i - 1] : b;
        float z = (front + back) * .5f, length = back - front;
        boat_model_box(m, (BoatVec3) { 0, (-d - .5f) * .5f, z },
            (BoatVec3) { width, d - .5f, length }, antifouling);
        boat_model_box(m, (BoatVec3) { 0, 1.5f, z }, (BoatVec3) { width, 4, length }, navy);
        boat_model_box(m, (BoatVec3) { 0, 7.25f, z }, (BoatVec3) { width, 7.5f, length }, white);
    }
    // The car deck's stern door, and the name in navy on both sides with the green wave aft.
    boat_model_box(m, (BoatVec3) { 0, 7, l * .5f + .05f }, (BoatVec3) { 16, 6, .14f }, glass);
    for (int side = -1; side <= 1; side += 2) {
        lettering(m, "VINGA LINE", side, side > 0 ? -38 : 22, 10.2f, 1.2f, navy);
        for (int stripe = 0; stripe < 2; ++stripe) {
            float z = 26 + stripe * 2.4f;
            boat_model_beam(m, (BoatVec3) { side * (b * .5f + .08f), 4.6f, z },
                (BoatVec3) { side * (b * .5f + .08f), 10.4f, z + 9 }, 1.1f, green);
        }
    }
    // Superstructure tiers (bottom, top, front, back, inset) with window bands, the bridge
    // forward with its wings, lifeboats, a funnel aft and a mast.
    static const float tiers[][5]
        = { { 11, 17, -48, 58, 2 }, { 17, 22.5f, -44, 46, 4 }, { 22.5f, 27, -44, 10, 6 } };
    for (int i = 0; i < 3; ++i) {
        const float *t = tiers[i];
        float z = (t[2] + t[3]) * .5f, length = t[3] - t[2];
        boat_model_box(m, (BoatVec3) { 0, (t[0] + t[1]) * .5f, z },
            (BoatVec3) { b - t[4], t[1] - t[0], length }, white);
        boat_model_box(m, (BoatVec3) { 0, t[0] + (t[1] - t[0]) * .55f, z },
            (BoatVec3) { b - t[4] + .2f, 1.3f, length - 1 }, glass);
    }
    boat_model_box(m, (BoatVec3) { 0, 25, -44.2f }, (BoatVec3) { b + 1, 2.6f, 3 }, white);
    boat_model_box(m, (BoatVec3) { 0, 25.3f, -45.8f }, (BoatVec3) { b + 1.2f, 1.2f, .3f }, glass);
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 3; ++i)
            boat_model_box(m, (BoatVec3) { side * (b * .5f - .6f), 18.6f, -20 + i * 22 },
                (BoatVec3) { 2.4f, 2.2f, 8.5f }, orange);
    boat_model_box(m, (BoatVec3) { 0, 28.5f, 32 }, (BoatVec3) { 6, 9, 9 }, white);
    boat_model_box(m, (BoatVec3) { 0, 33.4f, 32 }, (BoatVec3) { 6.2f, 1.2f, 9.2f }, navy);
    boat_model_beam(m, (BoatVec3) { 0, 27, -36 }, (BoatVec3) { 0, ferry.height, -36 }, .5f, white);
}

static void initialize(void)
{
    if (initialized)
        return;
    initialized = true;
    for (int i = 0; i < BOAT_SCENE_BERTH_RECIPES; ++i)
        boat_model_generate(&boats[i], boat_scene_berth_spec((BoatSceneBerthRecipe)i));
    boat_model_begin(&pontoon);
    boat_model_box(&pontoon, (BoatVec3) { 0, .26f, 0 }, (BoatVec3) { 2.1f, .7f, 37 }, rubber);
    // Individual broad planks and exposed dark floats, rather than a featureless slab.
    for (int i = 0; i < 56; ++i)
        boat_model_box(&pontoon, (BoatVec3) { 0, .65f, -18.15f + i * .66f },
            (BoatVec3) { 2.35f, .12f, .62f }, timber);
    for (int i = 0; i < 3; ++i) {
        float z = -12 + i * 12;
        boat_model_box(
            &pontoon, (BoatVec3) { 4.6f, .35f, z }, (BoatVec3) { 7, .45f, .85f }, rubber);
        boat_model_box(
            &pontoon, (BoatVec3) { 4.6f, .65f, z }, (BoatVec3) { 7.25f, .12f, 1 }, timber);
        boat_model_box(
            &pontoon, (BoatVec3) { 7.8f, .83f, z }, (BoatVec3) { .14f, .26f, .14f }, steel);
        boat_model_box(
            &pontoon, (BoatVec3) { 7.8f, .99f, z }, (BoatVec3) { .16f, .10f, .34f }, steel);
    }
    for (int i = 0; i < 7; ++i) {
        float z = -18 + i * 6;
        boat_model_box(
            &pontoon, (BoatVec3) { 1.05f, .87f, z }, (BoatVec3) { .14f, .35f, .14f }, steel);
        boat_model_box(
            &pontoon, (BoatVec3) { 1.05f, 1.04f, z }, (BoatVec3) { .16f, .10f, .38f }, steel);
    }
    build_ferry(&ferry_model);
    boat_model_begin(&quay);
    // East quay working berth: grounded gear, a coiled hose and an equipment stack. Vertices are
    // local to (50, 3.5, 35), so an authored quay can move and rotate the recipe.
    for (int i = 0; i < 3; ++i)
        boat_model_box(&quay, (BoatVec3) { .7f, .35f + i * .48f, 2.8f },
            (BoatVec3) { 1.4f, .46f, 1.1f }, (BoatColor) { 156, 112, 64, 255 });
    boat_model_box(&quay, (BoatVec3) { -.4f, .55f, -3 }, (BoatVec3) { .85f, 1.1f, .85f },
        (BoatColor) { 57, 102, 111, 255 });
    for (int i = 0; i < 12; ++i) {
        float a = i * BOAT_PI / 6, b = (i + 1) * BOAT_PI / 6;
        boat_model_beam(&quay, (BoatVec3) { .8f * cosf(a), .10f, -1 + .8f * sinf(a) },
            (BoatVec3) { .8f * cosf(b), .10f, -1 + .8f * sinf(b) }, .11f, rubber);
    }
    for (int i = 0; i < 2; ++i) {
        float z = -5 + i * 10;
        float x = -2.73f - .099f * (5 + z);
        boat_model_box(&quay, (BoatVec3) { x, .25f, z }, (BoatVec3) { .4f, .5f, .4f }, steel);
        boat_model_box(&quay, (BoatVec3) { x, .5f, z }, (BoatVec3) { .7f, .12f, .4f }, steel);
    }
}

const Mesh3D *waterfront_harbor_recipe_mesh(unsigned recipe)
{
    if (recipe >= BOAT_SCENE_BERTH_RECIPES)
        return NULL;
    initialize();
    return &boats[recipe].mesh;
}

const Mesh3D *waterfront_harbor_boat_mesh(int index)
{
    if (index < 0 || index >= WATERFRONT_HARBOR_BOATS)
        return NULL;
    return waterfront_harbor_recipe_mesh(berths[index].recipe);
}
const Mesh3D *waterfront_harbor_pontoon_mesh(void)
{
    initialize();
    return &pontoon.mesh;
}
const Mesh3D *waterfront_harbor_quay_mesh(void)
{
    initialize();
    return &quay.mesh;
}

const Mesh3D *waterfront_harbor_ferry_mesh(void)
{
    initialize();
    return &ferry_model.mesh;
}

BoatVec3 waterfront_harbor_attachment(Transform3D pose, BoatVec3 local)
{
    return boat_model_point(pose, local);
}

static Transform3D segment(BoatVec3 a, BoatVec3 b, float width)
{
    BoatVec3 forward = boat_vec3_norm(boat_vec3_sub(b, a));
    BoatVec3 reference = fabsf(forward.y) > .9f ? (BoatVec3) { 1, 0, 0 } : (BoatVec3) { 0, 1, 0 };
    BoatVec3 right = boat_vec3_norm(boat_vec3_cross(reference, forward));
    BoatVec3 up = boat_vec3_cross(forward, right);
    BoatMat4 r = { .m0 = right.x,
        .m1 = right.y,
        .m2 = right.z,
        .m4 = up.x,
        .m5 = up.y,
        .m6 = up.z,
        .m8 = forward.x,
        .m9 = forward.y,
        .m10 = forward.z,
        .m15 = 1 };
    return (Transform3D) { .position = boat_vec3_scale(boat_vec3_add(a, b), .5f),
        .rotation = boat_model_rotation(r),
        .scale = { width, width, boat_vec3_dist(a, b) } };
}

static void mooring(WaterfrontHarborFrame *frame, BoatVec3 a, BoatVec3 b)
{
    BoatVec3 middle = boat_vec3_scale(boat_vec3_add(a, b), .5f);
    middle.y -= .18f;
    frame->lines[frame->line_count++] = segment(a, middle, .055f);
    frame->lines[frame->line_count++] = segment(middle, b, .055f);
}

void waterfront_harbor_evaluate(BoatWater water, double time, WaterfrontHarborFrame *frame)
{
    waterfront_harbor_evaluate_scene(NULL, water, time, NULL, frame);
}

void waterfront_harbor_evaluate_ground(
    BoatWater water, double time, float (*ground)(float x, float z), WaterfrontHarborFrame *frame)
{
    waterfront_harbor_evaluate_scene(NULL, water, time, ground, frame);
}

static int module_index(const BoatSceneDefinition *scene, const char *id)
{
    const BoatSceneModule *module = boat_scene_find_module(scene, id);
    return module ? (int)(module - scene->modules) : -1;
}

static int nearest_pontoon(const BoatSceneDefinition *scene, BoatVec3 position)
{
    int best = -1;
    float distance = INFINITY;
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        if (m->kind == BOAT_SCENE_MODULE_GANGWAY || m->kind == BOAT_SCENE_MODULE_QUAY)
            continue;
        float d = boat_scene_module_distance(m, -position.x, position.z);
        if (d < distance) {
            distance = d;
            best = (int)i;
        }
    }
    return best;
}

// Floating assemblies are anchored in X/Z and share their root's heave. Keeping them level
// gives an exact rigid join at every time, including direct/reverse seeks.
static Transform3D module_pose(
    const BoatSceneDefinition *scene, unsigned index, BoatWater water, double time)
{
    const BoatSceneModule *m = &scene->modules[index], *root = m;
    for (unsigned n = 0; root->attaches[0] && n < scene->module_count; ++n) {
        const BoatSceneModule *parent = boat_scene_find_module(scene, root->attaches);
        if (!parent || parent->kind == BOAT_SCENE_MODULE_GANGWAY)
            break;
        root = parent;
    }
    float heave = 0;
    if (m->kind != BOAT_SCENE_MODULE_QUAY) {
        Transform3D wave = boat_water_pose(water, time, (BoatVec3) { -root->x, 0, root->z },
            root->heading, root->length, root->width);
        heave = wave.position.y;
    }
    float bottom = m->kind == BOAT_SCENE_MODULE_QUAY ? 0 : -.3f;
    return (Transform3D) { .position = { -m->x, heave + (m->deck_height + bottom) * .5f, m->z },
        .rotation = { 0, m->heading, 0 },
        .scale = { m->width, m->deck_height - bottom, m->length } };
}

static BoatVec3 module_landing(
    const BoatSceneDefinition *scene, unsigned index, BoatWater water, double time)
{
    const BoatSceneModule *m = &scene->modules[index];
    Transform3D pose = module_pose(scene, index, water, time);
    return (BoatVec3) { -m->x - m->width * .5f * cosf(m->heading),
        pose.position.y + pose.scale.y * .5f, m->z - m->width * .5f * sinf(m->heading) };
}

static void evaluate_modules(const BoatSceneDefinition *scene, BoatWater water, double time,
    float (*ground)(float x, float z), WaterfrontHarborFrame *frame)
{
    frame->module_count = (int)scene->module_count;
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        if (m->kind != BOAT_SCENE_MODULE_GANGWAY)
            frame->modules[i]
                = (WaterfrontModuleFrame) { m->kind, module_pose(scene, i, water, time) };
    }
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        if (m->kind != BOAT_SCENE_MODULE_GANGWAY)
            continue;
        int target = module_index(scene, m->attaches);
        if (target < 0)
            continue;
        BoatVec3 landing = module_landing(scene, (unsigned)target, water, time);
        BoatVec3 shore = { -m->anchor_x, (ground ? ground(-m->anchor_x, m->anchor_z) : 3.5f) + .07f,
            m->anchor_z };
        frame->modules[i] = (WaterfrontModuleFrame) { m->kind, segment(shore, landing, m->width) };
        frame->modules[i].pose.scale.y = .18f;
        for (int side = -1; side <= 1; side += 2) {
            BoatVec3 a = shore, b = landing;
            a.y += .95f;
            b.y += .95f;
            a.z += side * .64f;
            b.z += side * .64f;
            frame->lines[frame->line_count++] = segment(a, b, .065f);
            frame->lines[frame->line_count++]
                = segment(boat_vec3_sub(a, (BoatVec3) { 0, .95f, 0 }), a, .065f);
            frame->lines[frame->line_count++]
                = segment(boat_vec3_sub(b, (BoatVec3) { 0, .95f, 0 }), b, .065f);
        }
    }
}

// Ropes from a hull's rail to the nearest authored (or compiled) pontoon/quay, for a hull at POSE.
static void moor_hull(const BoatSceneDefinition *scene, bool authored, bool authored_modules,
    unsigned compiled, float quay_lift, const WaterfrontBerth *berth, const BoatModelSpec *spec,
    Transform3D pose, WaterfrontHarborFrame *frame)
{
    for (int end = -1; end <= 1; end += 2) {
        BoatVec3 attachment = waterfront_harbor_attachment(pose,
            (BoatVec3) { spec->beam * .39f, spec->freeboard + .10f, end * spec->length * .24f });
        BoatVec3 anchor;
        if (!authored_modules && !authored && compiled < 6) {
            anchor = waterfront_harbor_attachment(frame->pontoon,
                end > 0 ? (BoatVec3) { 1.05f, 1.04f, -18 + (int)compiled * 6 }
                        : (BoatVec3) { 7.8f, 1.04f, -12 + ((int)compiled / 2) * 12 });
        } else if (!authored_modules && !authored) {
            float z = 35 + end * 5;
            anchor = (BoatVec3) { 47.27f - .099f * (z - 30), 4.02f + quay_lift, z };
        } else if (berth->mooring == BOAT_SCENE_MOORING_PONTOON) {
            if (authored_modules) {
                int pier = nearest_pontoon(scene, berth->position);
                if (pier < 0)
                    continue;
                WaterfrontModuleSpec ps = (WaterfrontModuleSpec) { scene->modules[pier].length,
                    scene->modules[pier].width, scene->modules[pier].deck_height };
                Transform3D pose = frame->modules[pier].pose;
                BoatVec3 local = boat_vec3_transform(boat_vec3_sub(berth->position, pose.position),
                    boat_mat4_invert(boat_mat4_rotate_xyz(pose.rotation)));
                float reach = fmaxf(0, ps.length * .5f - .2f);
                float deck = pose.scale.y * .5f;
                pose.scale = (BoatVec3) { 1, 1, 1 };
                anchor = waterfront_harbor_attachment(pose,
                    (BoatVec3) { local.x < 0 ? -ps.beam * .5f : ps.beam * .5f, deck,
                        boat_clamp(local.z + end * 2, -reach, reach) });
            } else {
                float reach = 37 * .5f - 1;
                float local
                    = boat_clamp(berth->position.z - dock_center.z + end * 2, -reach, reach);
                anchor = waterfront_harbor_attachment(
                    frame->pontoon, (BoatVec3) { 1.05f, 1.04f, local });
            }
        } else {
            continue;
        }
        mooring(frame, attachment, anchor);
    }
}

void waterfront_harbor_evaluate_scene(const BoatSceneDefinition *scene, BoatWater water,
    double time, float (*ground)(float x, float z), WaterfrontHarborFrame *frame)
{
    *frame = (WaterfrontHarborFrame) { 0 };
    bool authored = scene && scene->berths_present;
    bool authored_modules = scene && scene->modules_present;
    frame->modules_authored = authored_modules;
    unsigned count = waterfront_harbor_berth_count(scene);
    // The quay gear stands around (50, 35); the river kit's ground is 3.5 m.
    float quay_lift = ground ? ground(50, 35) - 3.5f : 0;
    if (!authored_modules) {
        frame->pontoon = boat_water_pose(water, time, dock_center, 0, 37, 2.1f);
        BoatVec3 shore = { -34.1f, 3.57f, 182 };
        if (ground)
            shore.y += ground(shore.x, shore.z) - 3.5f;
        // The quay recipe's mesh is local to its footing; the pose carries the ground height.
        frame->quay
            = (Transform3D) { .position = { 50, 3.5f + quay_lift, 35 }, .scale = { 1, 1, 1 } };
        BoatVec3 landing = waterfront_harbor_attachment(frame->pontoon, (BoatVec3) { -1, .74f, 0 });
        frame->gangway = segment(shore, landing, 1.5f);
        frame->gangway.scale.y = .18f;
        for (int side = -1; side <= 1; side += 2) {
            BoatVec3 a = shore, b = landing;
            a.y += .95f;
            b.y += .95f;
            a.z += side * .64f;
            b.z += side * .64f;
            frame->lines[frame->line_count++] = segment(a, b, .065f);
            frame->lines[frame->line_count++]
                = segment(boat_vec3_sub(a, (BoatVec3) { 0, .95f, 0 }), a, .065f);
            frame->lines[frame->line_count++]
                = segment(boat_vec3_sub(b, (BoatVec3) { 0, .95f, 0 }), b, .065f);
        }
    } else
        evaluate_modules(scene, water, time, ground, frame);
    // Hull slots: static (non-empty) berths in order, then M4 vessels. A vessel keeps its slot
    // while absent, so renderer models stay indexed consistently; VISIBLE says whether to draw.
    int slot = 0;
    for (unsigned i = 0; i < count; ++i) {
        WaterfrontBerth berth = waterfront_harbor_berth_at(scene, i);
        if (berth.empty)
            continue;
        BoatModelSpec spec = waterfront_harbor_berth_spec(&berth);
        frame->recipes[slot] = berth.recipe;
        frame->specs[slot] = spec;
        frame->visible[slot] = true;
        frame->boats[slot]
            = boat_water_pose(water, time, berth.position, berth.heading, spec.length, spec.beam);
        moor_hull(scene, authored, authored_modules, i, quay_lift, &berth, &spec,
            frame->boats[slot], frame);
        ++slot;
    }
    for (unsigned v = 0;
        scene && scene->services_present && v < scene->vessel_count && slot < BOAT_SCENE_BERTHS;
        ++v, ++slot) {
        const BoatSceneVessel *vessel = &scene->vessels[v];
        frame->recipes[slot] = vessel->recipe;
        frame->specs[slot] = boat_scene_vessel_resolve(vessel);
        WaterfrontServiceHull hull;
        if (!waterfront_service_hull(scene, v, time, &hull)) {
            frame->boats[slot] = (Transform3D) { .scale = { 1, 1, 1 } };
            continue;
        }
        frame->visible[slot] = true;
        frame->boats[slot] = boat_water_pose(
            water, time, hull.position, hull.heading, hull.spec.length, hull.spec.beam);
        if (hull.owner == BOAT_OWNER_MOORED) {
            const BoatSceneBerth *source = boat_scene_find_berth(scene, hull.berth);
            WaterfrontBerth berth = { .mooring = source->mooring,
                .position = { -source->x, 0, source->z },
                .heading = source->heading };
            moor_hull(scene, authored, authored_modules, BOAT_SCENE_BERTHS, quay_lift, &berth,
                &hull.spec, frame->boats[slot], frame);
        }
    }
    frame->berth_count = slot;
    // The ferry rides the water averaged over its length. Bow, stern and two spring lines run
    // from its quay-side deck edge to bollards on the quay, set on the ground there.
    frame->ferry
        = boat_water_pose(water, time, ferry.position, ferry.heading, ferry.length, ferry.beam);
    Transform3D rest = { .position = ferry.position,
        .rotation = boat_model_rotation(boat_mat4_rotate_y(ferry.heading)),
        .scale = { 1, 1, 1 } };
    static const float line_z[WATERFRONT_FERRY_LINES][2]
        = { { -70, -82 }, { -30, -12 }, { 30, 12 }, { 70, 82 } };
    for (int i = 0; i < WATERFRONT_FERRY_LINES; ++i) {
        BoatVec3 deck = waterfront_harbor_attachment(
            frame->ferry, (BoatVec3) { -ferry.beam * .5f + 1, 11.2f, line_z[i][0] });
        BoatVec3 bollard = waterfront_harbor_attachment(
            rest, (BoatVec3) { -ferry.beam * .5f - 12, 0, line_z[i][1] });
        bollard.y = (ground ? ground(bollard.x, bollard.z) : 3.5f) + .4f;
        mooring(frame, deck, bollard);
    }
}

// Conservative OBBs use rest poses, padded by 0.45 m for modest wave attitude and fenders.
static bool obstacle(
    BoatVec2 p, BoatVec2 center, BoatVec2 half, float yaw, float clearance, BoatVec2 *normal)
{
    BoatVec2 delta = boat_vec2_sub(p, center);
    BoatVec2 q
        = { cosf(yaw) * delta.x - sinf(yaw) * delta.y, sinf(yaw) * delta.x + cosf(yaw) * delta.y };
    half.x += clearance;
    half.y += clearance;
    if (fabsf(q.x) >= half.x || fabsf(q.y) >= half.y)
        return false;
    BoatVec2 n = half.x - fabsf(q.x) < half.y - fabsf(q.y) ? (BoatVec2) { q.x < 0 ? -1 : 1, 0 }
                                                           : (BoatVec2) { 0, q.y < 0 ? -1 : 1 };
    if (normal)
        *normal
            = (BoatVec2) { cosf(yaw) * n.x + sinf(yaw) * n.y, -sinf(yaw) * n.x + cosf(yaw) * n.y };
    return true;
}

bool waterfront_harbor_contact(BoatVec2 position, float clearance, BoatVec2 *normal)
{
    return waterfront_harbor_contact_height(
        position, clearance, -INFINITY, INFINITY, (BoatWater) { 0 }, 0, normal);
}

bool waterfront_harbor_contact_height(BoatVec2 position, float clearance, float bottom, float top,
    BoatWater water, double time, BoatVec2 *normal)
{
    return waterfront_harbor_contact_height_scene(
        NULL, position, clearance, bottom, top, water, time, normal);
}

// The docked ferry, compiled pontoon and quay/land fittings. P is renderer X/Z; the normal is
// renderer-oriented and the caller converts it once. Authored hulls are deliberately excluded.
static bool fixtures_contact(BoatVec2 p, float clearance, float bottom, float top, BoatWater water,
    double time, bool default_dock, BoatVec2 *normal)
{
    BoatVec2 world_normal;
    bool hit = obstacle(p, (BoatVec2) { ferry.position.x, ferry.position.z },
        (BoatVec2) { ferry.beam * .5f + .45f, ferry.length * .5f + .9f }, ferry.heading, clearance,
        &world_normal);
    if (hit && (isfinite(bottom) || isfinite(top))) {
        Transform3D pose
            = boat_water_pose(water, time, ferry.position, ferry.heading, ferry.length, ferry.beam);
        hit = bottom <= pose.position.y + ferry.height && top >= pose.position.y - ferry.draft;
    }
    if (!default_dock) {
        if (hit && normal)
            *normal = world_normal;
        return hit;
    }
    bool dock_overlap = fabsf(p.x - dock_center.x) < 12 + clearance
        && fabsf(p.y - dock_center.z) < 21 + clearance;
    if (dock_overlap && (isfinite(bottom) || isfinite(top))) {
        Transform3D pose = boat_water_pose(water, time, dock_center, 0, 37, 2.1f);
        float low, high;
        boat_model_vertical_bounds(
            (BoatModelSpec) { .length = 37, .beam = 2.35f, .draft = .4f, .freeboard = .2f }, pose,
            &low, &high);
        dock_overlap = bottom <= high && top >= low;
    }
    if (!hit && dock_overlap)
        hit = obstacle(p, (BoatVec2) { dock_center.x, dock_center.z }, (BoatVec2) { 1.6f, 19 }, 0,
            clearance, &world_normal);
    for (int i = 0; i < 3 && !hit && dock_overlap; ++i)
        hit = obstacle(p, (BoatVec2) { dock_center.x + 4.6f, dock_center.z - 12 + i * 12 },
            (BoatVec2) { 4.1f, 1 }, 0, clearance, &world_normal);
    if (!hit && bottom <= 4.5f && top >= -.5f)
        hit = obstacle(
            p, (BoatVec2) { -27.55f, 182 }, (BoatVec2) { 7.0f, 1.1f }, 0, clearance, &world_normal);
    if (hit && normal)
        *normal = world_normal;
    return hit;
}

// Authored pontoons/quays. P is renderer X/Z and the returned normal is renderer-oriented.
static bool module_contact(const BoatSceneDefinition *scene, BoatVec2 p, float clearance,
    float bottom, float top, BoatWater water, double time, BoatVec2 *normal)
{
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        Transform3D pose;
        float high, low;
        if (m->kind == BOAT_SCENE_MODULE_GANGWAY) {
            int target = module_index(scene, m->attaches);
            if (target < 0)
                continue;
            BoatVec3 landing = module_landing(scene, (unsigned)target, water, time);
            BoatVec3 shore = { -m->anchor_x,
                (water.upstream ? waterfront_outer_ground(-m->anchor_x, m->anchor_z) : 3.5f) + .07f,
                m->anchor_z };
            float dx = landing.x - shore.x, dz = landing.z - shore.z;
            float span2 = dx * dx + dz * dz;
            float along = span2 > 0
                ? boat_clamp(((p.x - shore.x) * dx + (p.y - shore.z) * dz) / span2, 0, 1)
                : 0;
            float height = boat_lerp(shore.y, landing.y, along);
            pose = segment(shore, landing, m->width);
            pose.rotation.y = atan2f(dx, dz);
            pose.scale.z = sqrtf(span2);
            low = height - .2f;
            high = height + 1; // Include the drawn handrails.
        } else {
            pose = module_pose(scene, i, water, time);
            low = pose.position.y - pose.scale.y * .5f;
            high = pose.position.y + pose.scale.y * .5f;
        }
        // Include excursion and a little edge clearance, with the same authored footprint.
        if (bottom <= high + .25f && top >= low - .25f
            && obstacle(p, (BoatVec2) { pose.position.x, pose.position.z },
                (BoatVec2) { pose.scale.x * .5f, pose.scale.z * .5f }, pose.rotation.y, clearance,
                normal))
            return true;
    }
    return false;
}

static bool module_camera(
    const BoatSceneDefinition *scene, BoatVec3 p, float clearance, BoatWater water, double time)
{
    // Camera API has no clock: cover the supported vertical wave excursion conservatively.
    if (module_contact(scene, (BoatVec2) { p.x, p.z }, clearance, p.y - clearance - 2,
            p.y + clearance + 2, water, time, NULL))
        return false;
    // This clock-free API also covers the outer terrain's fixed gangway endpoints.
    water.upstream = true;
    return !module_contact(scene, (BoatVec2) { p.x, p.z }, clearance, p.y - clearance - 2,
        p.y + clearance + 2, water, time, NULL);
}

bool waterfront_harbor_berths_contact_height_scene(const BoatSceneDefinition *scene,
    BoatVec2 position, float clearance, float bottom, float top, BoatWater water, double time,
    BoatVec2 *normal)
{
    BoatVec2 p = { -position.x, position.y }, world_normal;
    bool hit = false;
    unsigned count = waterfront_harbor_berth_count(scene);
    for (unsigned i = 0; i < count && !hit; ++i) {
        WaterfrontBerth berth = waterfront_harbor_berth_at(scene, i);
        if (berth.empty)
            continue;
        BoatModelSpec s = waterfront_harbor_berth_spec(&berth);
        hit = obstacle(p, (BoatVec2) { berth.position.x, berth.position.z },
            (BoatVec2) { s.beam * .5f + .45f, s.length * .5f + .9f }, berth.heading, clearance,
            &world_normal);
        if (hit && (isfinite(bottom) || isfinite(top))) {
            Transform3D pose
                = boat_water_pose(water, time, berth.position, berth.heading, s.length, s.beam);
            float low, high;
            boat_model_vertical_bounds(s, pose, &low, &high);
            hit = bottom <= high && top >= low;
        }
    }
    if (hit && normal)
        *normal = (BoatVec2) { -world_normal.x, world_normal.y };
    return hit;
}

bool waterfront_harbor_contact_height_scene(const BoatSceneDefinition *scene, BoatVec2 position,
    float clearance, float bottom, float top, BoatWater water, double time, BoatVec2 *normal)
{
    if (waterfront_harbor_berths_contact_height_scene(
            scene, position, clearance, bottom, top, water, time, normal))
        return true;
    BoatVec2 p = { -position.x, position.y }, world_normal;
    bool hit = false;
    bool authored_modules = scene && scene->modules_present;
    if (!hit && authored_modules)
        hit = module_contact(scene, p, clearance, bottom, top, water, time, &world_normal);
    if (!hit)
        hit = fixtures_contact(
            p, clearance, bottom, top, water, time, !authored_modules, &world_normal);
    if (hit && normal)
        *normal = (BoatVec2) { -world_normal.x, world_normal.y };
    return hit;
}

bool waterfront_harbor_camera_clear(BoatVec3 p, float clearance)
{
    return waterfront_harbor_camera_clear_scene(NULL, p, clearance);
}

bool waterfront_harbor_camera_clear_scene(
    const BoatSceneDefinition *scene, BoatVec3 p, float clearance)
{
    unsigned count = waterfront_harbor_berth_count(scene);
    for (unsigned i = 0; i < count; ++i) {
        WaterfrontBerth berth = waterfront_harbor_berth_at(scene, i);
        if (berth.empty)
            continue;
        BoatModelSpec s = waterfront_harbor_berth_spec(&berth);
        float top = fmaxf(s.mast_height, s.freeboard + s.cabin_height + .8f);
        if (p.y < top + clearance && p.y > -s.draft - clearance
            && obstacle((BoatVec2) { p.x, p.z }, (BoatVec2) { berth.position.x, berth.position.z },
                (BoatVec2) { s.beam * .5f + .5f, s.length * .5f + 1 }, berth.heading, clearance,
                NULL))
            return false;
    }
    if (p.y < ferry.height + clearance && p.y > -ferry.draft - clearance
        && obstacle((BoatVec2) { p.x, p.z }, (BoatVec2) { ferry.position.x, ferry.position.z },
            (BoatVec2) { ferry.beam * .5f + .5f, ferry.length * .5f + 1 }, ferry.heading, clearance,
            NULL))
        return false;
    if (scene && scene->modules_present) {
        if (!module_camera(scene, p, clearance, (BoatWater) { 0 }, 0))
            return false;
    } else if (p.y < 4.5f + clearance && p.y > -.5f - clearance
        && fixtures_contact((BoatVec2) { p.x, p.z }, clearance, -INFINITY, INFINITY,
            (BoatWater) { 0 }, 0, true, NULL))
        return false;
    return true;
}
